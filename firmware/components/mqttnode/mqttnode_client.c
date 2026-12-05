/* Client MQTT del nodo (spec 003 T2). Il task di esp-mqtt gestisce solo gli eventi di connessione e smista i
 * messaggi in ingresso in una coda; un task di lavoro dedicato esegue set, comandi, telemetria e discovery. La FRC
 * (fino a diversi minuti) gira in un task proprio, mai nel task di esp-mqtt ne' nel task di lavoro.
 * Nessun segreto nel log. Topic, payload ed esiti: kb/firmware/mqtt-*.md */
#include "mqttnode_client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "esp_app_desc.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "mqtt_client.h"

#include "config.h"
#include "evlog.h"
#include "measure.h"
#include "mqttnode.h"
#include "mqttnode_conn.h"
#include "netmgr.h"

#define QUEUE_LEN         8
#define WORKER_STACK      6144
#define FRC_STACK         3584
#define FRC_TIMEOUT_MS    420000u /* >= 185 s di misura attiva + FRC */
#define FLUSH_REBOOT_MS   1500
#define FLUSH_CLEAN_MS    3000
#define CLEAN_WAIT_MS     4000 /* attesa dell'hook: pulizia (max 3 s) + margine */
#define KEEPALIVE_S       60
#define BUFFER_BYTES      1024

static const char *TAG = "mqttnode";

typedef enum {
    W_LINK_UP, W_LINK_DOWN, W_RECONNECT, W_TELEMETRY, W_CMD, W_HA_SYNC, W_PUBLISH_CONFIG,
    W_RESULT, /* esito di un comando eseguito altrove (FRC): cmd + data = JSON */
    W_CLEAN   /* pulizia dei retained e stop pulito; flag = solo se base_topic e' cambiato */
} wtype_t;

typedef struct {
    wtype_t type;
    mqttnode_cmd_t cmd;
    char *data; /* payload del comando (malloc), NULL se assente */
    size_t len;
    bool flag; /* W_HA_SYNC: true = alla connessione */
    mqttnode_telemetry_t tel;
} witem_t;

/* Regola sul client: s_client si legge e si scrive SOLO dal task di lavoro (start, stop, destroy, reconnect, publish,
 * flush). Il task di esp-mqtt usa solo ev->client dentro i suoi eventi (valido finche' il task gira: stop e destroy
 * lo attendono). Gli altri task (FRC, hook di riavvio, timer, Wi-Fi) accodano un lavoro: nessun mutex attorno al
 * client, quindi nessun deadlock col task di esp-mqtt. */
static QueueHandle_t s_queue;
static SemaphoreHandle_t s_clean_sem; /* l'hook di riavvio aspetta il worker (max CLEAN_WAIT_MS) */
static SemaphoreHandle_t s_mu; /* protegge s_conn e s_retry_armed */
static esp_mqtt_client_handle_t s_client;
static mqttnode_conn_t s_conn;
static esp_timer_handle_t s_retry_timer;
static bool s_retry_armed;
static bool s_config_sent;
static volatile bool s_shutting_down;
static volatile bool s_frc_busy;
static char s_base[65]; /* base topic usato dalla connessione corrente */
static char s_device_id[32];
static char s_last_reason[16] = "chiuso";

/* Buffer del solo task di lavoro (un task: nessuna concorrenza). */
static node_config_t s_cfg_cur, s_cfg_new;
static char s_json[MQTTNODE_JSON_MAX];
static char s_disc[MQTTNODE_DISCOVERY_MAX];

/* ------------------------------------------------------------------------------------------------ utilita' */

static bool lock(void)
{
    return xSemaphoreTake(s_mu, portMAX_DELAY) == pdTRUE;
}

static void unlock(void)
{
    xSemaphoreGive(s_mu);
}

static bool connected(void)
{
    lock();
    bool c = mqttnode_conn_can_publish(&s_conn);
    unlock();
    return c;
}

/* Solo dal task di lavoro. */
static int publish(const char *topic, const char *data, int len, int qos, bool retain)
{
    if (s_client == NULL) {
        return -1;
    }
    return esp_mqtt_client_publish(s_client, topic, data, len, qos, retain ? 1 : 0);
}

static void publish_result(mqttnode_cmd_t cmd, const char *json)
{
    char t[MQTTNODE_TOPIC_MAX];
    if (mqttnode_topic_cmd_result(t, sizeof(t), s_base, cmd) > 0) {
        publish(t, json, (int)strlen(json), 1, false);
    }
}

static void publish_status(const char *payload)
{
    char t[MQTTNODE_TOPIC_MAX];
    if (mqttnode_topic_status(t, sizeof(t), s_base) > 0) {
        publish(t, payload, (int)strlen(payload), 1, true);
    }
}

static void publish_config(void)
{
    config_get(&s_cfg_cur);
    int n = mqttnode_json_config(s_json, sizeof(s_json), &s_cfg_cur, s_device_id);
    memset(&s_cfg_cur, 0, sizeof(s_cfg_cur));
    char t[MQTTNODE_TOPIC_MAX];
    if (n > 0 && mqttnode_topic_config(t, sizeof(t), s_base) > 0) {
        publish(t, s_json, n, 1, false);
    }
}

/* Aspetta che l'outbox si svuoti (QoS 1 confermati) per al massimo ms. */
static void flush_outbox(uint32_t ms)
{
    TickType_t t0 = xTaskGetTickCount();
    while (s_client != NULL && esp_mqtt_client_get_outbox_size(s_client) > 0 &&
           (xTaskGetTickCount() - t0) < pdMS_TO_TICKS(ms)) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

static bool post(witem_t *it)
{
    if (s_queue == NULL || xQueueSend(s_queue, it, 0) != pdTRUE) {
        free(it->data);
        return false;
    }
    return true;
}

static void post_simple(wtype_t type, bool flag)
{
    witem_t it = { .type = type, .flag = flag };
    post(&it);
}

/* ------------------------------------------------------------------------------------------------ discovery */

static void discovery_publish(bool on)
{
    const char *fw = esp_app_get_description()->version;
    for (int i = 0; i < MQTTNODE_SENSOR_COUNT; i++) {
        char t[MQTTNODE_TOPIC_MAX];
        if (mqttnode_topic_discovery(t, sizeof(t), s_device_id, (mqttnode_sensor_t)i) <= 0) {
            continue;
        }
        if (on) {
            int n = mqttnode_json_discovery(s_disc, sizeof(s_disc), (mqttnode_sensor_t)i, s_base, s_device_id, fw);
            if (n > 0) {
                publish(t, s_disc, n, 1, true);
            }
        } else {
            publish(t, "", 0, 1, true); /* payload vuoto retained: cancella */
        }
    }
}

static void ha_sync(bool on_connect)
{
    config_get(&s_cfg_cur);
    bool on = s_cfg_cur.ha_discovery;
    memset(&s_cfg_cur, 0, sizeof(s_cfg_cur));
    if (on) {
        discovery_publish(true);
    } else if (!on_connect) {
        discovery_publish(false);
    }
}

/* ------------------------------------------------------------------------------------------------ pulizia e riavvio */

/* Cancella i retained di status e discovery e si disconnette. Solo se connesso. Solo dal task di lavoro. */
static void clean_retained_and_stop(void)
{
    if (!connected() || s_client == NULL) {
        return;
    }
    s_shutting_down = true;
    publish_status("");
    discovery_publish(false);
    flush_outbox(FLUSH_CLEAN_MS);
    esp_mqtt_client_stop(s_client); /* invia DISCONNECT: niente LWT */
    evlog_add("mqtt: retained cancellati");
}

/* Chiamata dal task del chiamante (CLI, pulsante): accoda la pulizia al worker e aspetta (max CLEAN_WAIT_MS). */
static void request_clean(bool only_if_base_changed)
{
    if (s_queue == NULL || s_clean_sem == NULL || !connected()) {
        return; /* non connesso: il riavvio parte subito */
    }
    xSemaphoreTake(s_clean_sem, 0); /* svuota un eventuale give tardivo */
    witem_t it = { .type = W_CLEAN, .flag = only_if_base_changed };
    if (post(&it)) {
        xSemaphoreTake(s_clean_sem, pdMS_TO_TICKS(CLEAN_WAIT_MS));
    }
}

static void reset_hook(void)
{
    request_clean(false);
}

void mqttnode_on_network_change(void)
{
    request_clean(true);
}

/* Nel worker: W_CLEAN. */
static void do_clean(bool only_if_base_changed)
{
    bool go = true;
    if (only_if_base_changed) {
        node_config_t *c = malloc(sizeof(*c));
        go = false;
        if (c != NULL) {
            config_get(c);
            go = s_base[0] != '\0' && strcmp(c->mqtt_base_topic, s_base) != 0;
            memset(c, 0, sizeof(*c));
            free(c);
        }
    }
    if (go) {
        clean_retained_and_stop();
    }
    xSemaphoreGive(s_clean_sem);
}

/* ------------------------------------------------------------------------------------------------ comandi */

static const char *frc_error_name(esp_err_t e)
{
    switch (e) {
    case ESP_ERR_INVALID_ARG:
        return "out_of_range";
    case ESP_ERR_INVALID_STATE:
        return "sensor_fault";
    case ESP_ERR_NOT_FINISHED:
        return "busy";
    case ESP_ERR_TIMEOUT:
        return "timeout";
    default:
        return "frc_failed";
    }
}

static void frc_task(void *arg)
{
    uint16_t target = (uint16_t)(uintptr_t)arg;
    int16_t corr = 0;
    char json[96];
    esp_err_t e = measure_frc(target, &corr, FRC_TIMEOUT_MS);
    if (e == ESP_OK) {
        mqttnode_json_ok_int(json, sizeof(json), "correction_ppm", corr);
        evlog_add("mqtt: cmd frc ok");
    } else {
        mqttnode_json_error(json, sizeof(json), frc_error_name(e));
        evlog_add("mqtt: cmd frc %s", frc_error_name(e));
    }
    /* il risultato lo pubblica il worker: il client non si tocca da questo task */
    witem_t it = { .type = W_RESULT, .cmd = MQTTNODE_CMD_FRC, .data = strdup(json) };
    if (it.data != NULL) {
        it.len = strlen(it.data);
        post(&it);
    }
    s_frc_busy = false;
    vTaskDelete(NULL);
}

static void reply(mqttnode_cmd_t cmd, bool ok, const char *err)
{
    int n = ok ? mqttnode_json_ok(s_json, sizeof(s_json)) : mqttnode_json_error(s_json, sizeof(s_json), err);
    (void)n;
    publish_result(cmd, s_json);
    evlog_add("mqtt: cmd %s %s", mqttnode_cmd_name(cmd), ok ? "ok" : err);
}

static void do_set(const char *data, size_t len)
{
    uint32_t groups = 0;
    const char *err = NULL;
    char t[MQTTNODE_TOPIC_MAX];
    bool ok;
    config_get(&s_cfg_cur);
    ok = mqttnode_set_apply(&s_cfg_cur, data, len, &s_cfg_new, &groups, &err);
    if (ok && groups != 0) {
        uint32_t saved = 0;
        esp_err_t e = config_save_config(&s_cfg_new, &saved, &err);
        if (e != ESP_OK) {
            ok = false;
            if (e != ESP_ERR_INVALID_ARG || err == NULL) {
                err = "nvs_error";
            }
        }
    }
    memset(&s_cfg_cur, 0, sizeof(s_cfg_cur));
    memset(&s_cfg_new, 0, sizeof(s_cfg_new));
    if (ok) {
        char gs[40];
        cfg_schema_groups_str(groups, gs, sizeof(gs));
        evlog_add("mqtt: set ok %s", gs);
        mqttnode_json_ok(s_json, sizeof(s_json));
    } else {
        evlog_add("mqtt: set errore %s", err != NULL ? err : "invalid_json");
        mqttnode_json_error(s_json, sizeof(s_json), err != NULL ? err : "invalid_json");
    }
    if (mqttnode_topic_set_result(t, sizeof(t), s_base) > 0) {
        publish(t, s_json, (int)strlen(s_json), 1, false);
    }
    if (ok) {
        publish_config();
    }
}

static void do_reboot(void)
{
    reply(MQTTNODE_CMD_REBOOT, true, NULL);
    s_shutting_down = true;
    publish_status("offline"); /* la disconnessione pulita non fa partire l'LWT */
    flush_outbox(FLUSH_REBOOT_MS);
    if (s_client != NULL) {
        esp_mqtt_client_stop(s_client);
    }
    fflush(stdout);
    esp_restart();
}

static void do_cmd(mqttnode_cmd_t cmd, const char *data, size_t len, bool oversize)
{
    const char *err = NULL;
    if (oversize) { /* messaggio frammentato dal client: oltre il buffer */
        if (cmd == MQTTNODE_CMD_SET) {
            evlog_add("mqtt: set errore too_long");
            char t[MQTTNODE_TOPIC_MAX];
            mqttnode_json_error(s_json, sizeof(s_json), "too_long");
            if (mqttnode_topic_set_result(t, sizeof(t), s_base) > 0) {
                publish(t, s_json, (int)strlen(s_json), 1, false);
            }
        } else {
            reply(cmd, false, "too_long");
        }
        return;
    }
    switch (cmd) {
    case MQTTNODE_CMD_SET:
        do_set(data, len);
        break;
    case MQTTNODE_CMD_AMBIENT_PRESSURE: {
        uint16_t hpa;
        if (!mqttnode_parse_ambient_pressure(data, len, &hpa, &err)) {
            reply(cmd, false, err);
        } else if (measure_set_pressure(hpa) != ESP_OK) {
            reply(cmd, false, "sensor_error");
        } else {
            reply(cmd, true, NULL);
        }
        break;
    }
    case MQTTNODE_CMD_FRC: {
        uint16_t target;
        if (!mqttnode_parse_frc(data, len, &target, &err)) {
            reply(cmd, false, err);
        } else if (s_frc_busy) {
            reply(cmd, false, "busy");
        } else {
            s_frc_busy = true;
            if (xTaskCreate(frc_task, "mqttfrc", FRC_STACK, (void *)(uintptr_t)target, 4, NULL) != pdPASS) {
                s_frc_busy = false;
                reply(cmd, false, "no_memory");
            }
        }
        break;
    }
    case MQTTNODE_CMD_REBOOT:
        do_reboot();
        break;
    case MQTTNODE_CMD_SENSOR_FACTORY_RESET:
        if (!mqttnode_parse_sensor_factory_reset(data, len, &err)) {
            reply(cmd, false, err);
        } else if (measure_sensor_factory_reset() != ESP_OK) {
            reply(cmd, false, "sensor_error");
        } else {
            reply(cmd, true, NULL);
        }
        break;
    case MQTTNODE_CMD_GET_CONFIG:
        publish_config();
        evlog_add("mqtt: cmd get_config ok");
        break;
    case MQTTNODE_CMD_OTA:
        reply(cmd, false, "not_implemented"); /* T3 */
        break;
    default:
        break;
    }
}

/* ------------------------------------------------------------------------------------------------ client */

static void retry_timer_cb(void *arg)
{
    (void)arg;
    post_simple(W_RECONNECT, false);
}

/* Connessione persa o tentativo fallito (task di esp-mqtt). Un solo evento per volta: ERROR e DISCONNECTED
 * arrivano spesso insieme. */
static void on_lost(const char *reason)
{
    lock();
    bool was_connected = mqttnode_conn_can_publish(&s_conn);
    uint32_t attempt = 0;
    uint32_t delay = 0;
    bool arm = false;
    if (s_conn.state != MQTTNODE_ST_DISABLED && (was_connected || !s_retry_armed)) {
        delay = mqttnode_conn_on_lost(&s_conn, &attempt);
        s_retry_armed = true;
        arm = true;
    }
    unlock();
    if (!arm || s_shutting_down) {
        return;
    }
    evlog_add("mqtt: disconnesso %s", reason);
    evlog_add("mqtt: tentativo %u fra %u s", (unsigned)attempt, (unsigned)delay);
    esp_timer_stop(s_retry_timer);
    esp_timer_start_once(s_retry_timer, (uint64_t)delay * 1000000ULL);
}

static void mqtt_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    esp_mqtt_event_handle_t ev = data;
    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED: {
        lock();
        bool first = mqttnode_conn_on_connected(&s_conn);
        s_retry_armed = false;
        unlock();
        evlog_add("mqtt: connesso");
        esp_mqtt_topic_t subs[6];
        char tb[6][MQTTNODE_TOPIC_MAX];
        static const mqttnode_cmd_t cmds[6] = { MQTTNODE_CMD_SET,       MQTTNODE_CMD_AMBIENT_PRESSURE,
                                                MQTTNODE_CMD_FRC,       MQTTNODE_CMD_REBOOT,
                                                MQTTNODE_CMD_OTA,       MQTTNODE_CMD_SENSOR_FACTORY_RESET };
        int ns = 0;
        for (int i = 0; i < 6; i++) {
            if (mqttnode_topic_cmd(tb[ns], sizeof(tb[ns]), s_base, cmds[i]) > 0) {
                subs[ns].filter = tb[ns];
                subs[ns].qos = 1;
                ns++;
            }
        }
        /* get_config: settimo ingresso, sottoscritto a parte (l'array e' di 6) */
        esp_mqtt_client_subscribe_multiple(ev->client, subs, ns);
        char tg[MQTTNODE_TOPIC_MAX];
        if (mqttnode_topic_cmd(tg, sizeof(tg), s_base, MQTTNODE_CMD_GET_CONFIG) > 0) {
            esp_mqtt_client_subscribe_single(ev->client, tg, 1);
        }
        char ts[MQTTNODE_TOPIC_MAX];
        if (mqttnode_topic_status(ts, sizeof(ts), s_base) > 0) { /* dal task di esp-mqtt: solo ev->client */
            esp_mqtt_client_publish(ev->client, ts, "online", 6, 1, 1);
        }
        post_simple(W_HA_SYNC, true);
        if (first && !s_config_sent) {
            s_config_sent = true;
            post_simple(W_PUBLISH_CONFIG, false);
        }
        break;
    }
    case MQTT_EVENT_DISCONNECTED:
        on_lost(s_last_reason);
        strlcpy(s_last_reason, "chiuso", sizeof(s_last_reason));
        break;
    case MQTT_EVENT_ERROR:
        if (ev->error_handle != NULL) {
            switch (ev->error_handle->error_type) {
            case MQTT_ERROR_TYPE_TCP_TRANSPORT:
                strlcpy(s_last_reason, "tcp", sizeof(s_last_reason));
                break;
            case MQTT_ERROR_TYPE_CONNECTION_REFUSED:
                strlcpy(s_last_reason, "rifiutato", sizeof(s_last_reason));
                break;
            default:
                strlcpy(s_last_reason, "errore", sizeof(s_last_reason));
                break;
            }
        }
        break;
    case MQTT_EVENT_DATA: {
        if (ev->current_data_offset != 0) { /* frammenti successivi di un messaggio gia' scartato */
            break;
        }
        mqttnode_cmd_t cmd = mqttnode_topic_classify(s_base, ev->topic, (size_t)ev->topic_len);
        if (cmd == MQTTNODE_CMD_UNKNOWN) {
            break;
        }
        /* Comandi retained: mai eseguiti (un `reboot` retained riavvierebbe il nodo a ogni connessione). */
        mqttnode_in_action_t act = mqttnode_incoming_action(ev->retain != 0, (size_t)ev->total_data_len);
        if (act == MQTTNODE_IN_IGNORE_SILENT) {
            break; /* payload vuoto retained: e' la cancellazione stessa, nessuna eco */
        }
        if (act == MQTTNODE_IN_IGNORE_CLEAR) {
            evlog_add("mqtt: ignorato retained %s", mqttnode_cmd_name(cmd));
            char tc[MQTTNODE_TOPIC_MAX];
            if ((size_t)ev->topic_len < sizeof(tc)) {
                memcpy(tc, ev->topic, (size_t)ev->topic_len);
                tc[ev->topic_len] = '\0';
                esp_mqtt_client_publish(ev->client, tc, "", 0, 1, 1); /* cancella il retained */
            }
            break;
        }
        witem_t it = { .type = W_CMD, .cmd = cmd };
        if (ev->total_data_len > ev->data_len) {
            it.flag = true; /* oversize: il lavoro risponde too_long */
        } else if (ev->data_len > 0) {
            it.data = malloc((size_t)ev->data_len + 1);
            if (it.data == NULL) {
                break;
            }
            memcpy(it.data, ev->data, (size_t)ev->data_len);
            it.data[ev->data_len] = '\0';
            it.len = (size_t)ev->data_len;
        }
        if (!post(&it)) {
            evlog_add("mqtt: cmd %s coda_piena", mqttnode_cmd_name(cmd));
        }
        break;
    }
    default:
        break;
    }
}

static void client_stop_destroy(void)
{
    esp_timer_stop(s_retry_timer);
    if (s_client != NULL) {
        esp_mqtt_client_stop(s_client);
        esp_mqtt_client_destroy(s_client);
        s_client = NULL;
    }
    lock();
    mqttnode_conn_stop(&s_conn);
    s_retry_armed = false;
    unlock();
}

static void client_start(void)
{
    node_config_t *c = malloc(sizeof(*c));
    if (c == NULL) {
        return;
    }
    config_get(c);
    if (c->mqtt_host[0] == '\0') {
        evlog_add("mqtt: disabilitato (host vuoto)");
        memset(c, 0, sizeof(*c));
        free(c);
        return;
    }
    strlcpy(s_base, c->mqtt_base_topic, sizeof(s_base));
    char lwt[MQTTNODE_TOPIC_MAX];
    static char s_lwt_topic[MQTTNODE_TOPIC_MAX]; /* esp-mqtt copia le stringhe, ma resta valido per sicurezza */
    if (mqttnode_topic_status(lwt, sizeof(lwt), s_base) <= 0) {
        evlog_add("mqtt: base_topic non valido");
        memset(c, 0, sizeof(*c));
        free(c);
        return;
    }
    strlcpy(s_lwt_topic, lwt, sizeof(s_lwt_topic));
    esp_mqtt_client_config_t mc = {
        .broker.address.hostname = c->mqtt_host,
        .broker.address.port = c->mqtt_port,
        .broker.address.transport = MQTT_TRANSPORT_OVER_TCP,
        .credentials.client_id = s_device_id,
        .credentials.username = c->mqtt_username[0] != '\0' ? c->mqtt_username : NULL,
        .credentials.authentication.password = c->mqtt_password[0] != '\0' ? c->mqtt_password : NULL,
        .session.keepalive = KEEPALIVE_S,
        .session.protocol_ver = MQTT_PROTOCOL_V_3_1_1,
        .session.last_will.topic = s_lwt_topic,
        .session.last_will.msg = "offline",
        .session.last_will.msg_len = 7,
        .session.last_will.qos = 1,
        .session.last_will.retain = 1,
        .network.disable_auto_reconnect = true,
        .buffer.size = BUFFER_BYTES,
        .buffer.out_size = BUFFER_BYTES,
    };
    s_shutting_down = false;
    s_client = esp_mqtt_client_init(&mc); /* copia le stringhe */
    memset(c, 0, sizeof(*c));
    free(c);
    if (s_client == NULL) {
        evlog_add("mqtt: init fallita");
        return;
    }
    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, mqtt_event, NULL);
    lock();
    mqttnode_conn_begin(&s_conn);
    s_retry_armed = false;
    unlock();
    if (esp_mqtt_client_start(s_client) != ESP_OK) {
        evlog_add("mqtt: avvio fallito");
        esp_mqtt_client_destroy(s_client);
        s_client = NULL;
        lock();
        mqttnode_conn_stop(&s_conn);
        unlock();
    }
}

/* ------------------------------------------------------------------------------------------------ task di lavoro */

static void worker(void *arg)
{
    (void)arg;
    witem_t it;
    for (;;) {
        if (xQueueReceive(s_queue, &it, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        switch (it.type) {
        case W_LINK_UP:
            if (s_client == NULL) {
                client_start();
            }
            break;
        case W_LINK_DOWN:
            if (s_client != NULL) {
                bool was = connected();
                client_stop_destroy();
                if (was) {
                    evlog_add("mqtt: disconnesso wifi");
                }
            }
            break;
        case W_RECONNECT: {
            lock();
            s_retry_armed = false;
            bool wait = s_conn.state == MQTTNODE_ST_CONNECTING;
            unlock();
            if (wait && s_client != NULL && !s_shutting_down) {
                esp_mqtt_client_reconnect(s_client);
            }
            break;
        }
        case W_TELEMETRY:
            if (connected()) {
                char t[MQTTNODE_TOPIC_MAX];
                int n = mqttnode_json_telemetry(s_json, sizeof(s_json), &it.tel);
                if (n > 0 && mqttnode_topic_telemetry(t, sizeof(t), s_base) > 0) {
                    publish(t, s_json, n, 0, false);
                }
            } else {
                evlog_add("telemetria: scartata (mqtt non connesso)");
            }
            break;
        case W_CMD:
            if (connected()) {
                do_cmd(it.cmd, it.data, it.len, it.flag);
            }
            break;
        case W_HA_SYNC:
            if (connected()) {
                ha_sync(it.flag);
            }
            break;
        case W_PUBLISH_CONFIG:
            if (connected()) {
                publish_config();
            }
            break;
        case W_RESULT:
            if (it.data != NULL) {
                publish_result(it.cmd, it.data);
            }
            break;
        case W_CLEAN:
            do_clean(it.flag);
            break;
        }
        free(it.data);
        it.data = NULL;
    }
}

/* ------------------------------------------------------------------------------------------------ callback e API */

/* Media del periodo (task di misura): non blocca, la pubblicazione e' del task di lavoro. */
static void on_avg(const measure_avg_t *avg, void *ctx)
{
    (void)ctx;
    if (!connected()) {
        evlog_add("telemetria: scartata (mqtt non connesso)");
        return;
    }
    int dbm = 0;
    if (!netmgr_get_rssi(&dbm)) {
        dbm = 0;
    }
    witem_t it = { .type = W_TELEMETRY };
    it.tel.co2_ppm = avg->co2_ppm;
    it.tel.temperature_c = avg->temperature_c;
    it.tel.humidity_rh = avg->humidity_rh;
    it.tel.samples = avg->samples;
    it.tel.rssi_dbm = dbm;
    it.tel.uptime_s = (uint32_t)(esp_timer_get_time() / 1000000LL);
    if (!post(&it)) {
        evlog_add("telemetria: scartata (coda piena)");
    }
}

/* Cambio di configurazione (qualunque origine): la discovery segue ha.discovery. */
static void on_config_change(uint32_t groups, void *ctx)
{
    (void)ctx;
    if ((groups & CFG_GROUP_HA) != 0) {
        post_simple(W_HA_SYNC, false);
    }
}

esp_err_t mqttnode_start(void)
{
    if (s_queue != NULL) {
        return ESP_OK;
    }
    s_mu = xSemaphoreCreateMutex();
    s_queue = xQueueCreate(QUEUE_LEN, sizeof(witem_t));
    s_clean_sem = xSemaphoreCreateBinary();
    if (s_mu == NULL || s_queue == NULL || s_clean_sem == NULL) {
        return ESP_ERR_NO_MEM;
    }
    mqttnode_conn_init(&s_conn);
    strlcpy(s_device_id, config_device_id(), sizeof(s_device_id));
    const esp_timer_create_args_t targs = { .callback = retry_timer_cb, .name = "mqttretry" };
    esp_err_t err = esp_timer_create(&targs, &s_retry_timer);
    if (err != ESP_OK) {
        return err;
    }
    if (xTaskCreate(worker, "mqttw", WORKER_STACK, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    err = measure_register_avg_cb(on_avg, NULL);
    if (err == ESP_OK) {
        err = config_register_change_cb(on_config_change, NULL);
    }
    if (err == ESP_OK) {
        err = config_register_reboot_hook(reset_hook);
    }
    ESP_LOGI(TAG, "avviato");
    return err;
}

void mqttnode_link(bool up)
{
    post_simple(up ? W_LINK_UP : W_LINK_DOWN, false);
}

const char *mqttnode_state_name(void)
{
    if (s_mu == NULL) {
        return mqttnode_conn_state_name(MQTTNODE_ST_DISABLED);
    }
    lock();
    mqttnode_state_t st = s_conn.state;
    unlock();
    return mqttnode_conn_state_name(st);
}

uint32_t mqttnode_reconnects(void)
{
    if (s_mu == NULL) {
        return 0;
    }
    lock();
    uint32_t n = s_conn.reconnects;
    unlock();
    return n;
}
