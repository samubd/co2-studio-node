/* Firmware del nodo (spec 002). Macchina a stati INIT -> UNPROVISIONED | WIFI_CONNECTING -> RUNNING, comando
 * `status`, applicazione dei cambi di configurazione di rete (D4), registrazione di task e comandi CLI.
 * Stati e Wi-Fi: kb/firmware/macchina-a-stati.md */
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "esp_attr.h"

#include "cli.h"
#include "config.h"
#include "evlog.h"
#include "i2c_bus.h"
#include "measure.h"
#include "mqttnode_client.h"
#include "netmgr.h"
#include "sysinfo.h"
#include "sysinfo_fmt.h"
#include "ui.h"

#define RESTART_DELAY_MS 300 /* gli script attendono 1 s dopo l'OK prima di chiudere la porta */

typedef enum { NODE_INIT, NODE_UNPROVISIONED, NODE_WIFI_CONNECTING, NODE_RUNNING } node_state_t;

/* Nomi identici a `status` e agli eventi `stato: <da> -> <a>`. */
static const char *const STATE_NAMES[] = { "init", "unprovisioned", "wifi_connecting", "running" };
static const led_state_t LED_STATES[] = { LED_STATE_INIT, LED_STATE_UNPROVISIONED, LED_STATE_WIFI_CONNECTING,
                                          LED_STATE_RUNNING };

static node_state_t s_state = NODE_INIT;
static SemaphoreHandle_t s_state_mutex;
static esp_timer_handle_t s_restart_timer;

/* Motivo del riavvio del boot precedente, in RTC (sopravvive ai riavvii software e da watchdog): serve a sapere,
 * dal log, che cosa e' successo mentre nessuno leggeva la console. */
#define PREV_MAGIC 0x50524556u
static RTC_NOINIT_ATTR uint32_t s_prev_magic;
static RTC_NOINIT_ATTR int32_t s_prev_reason;

static void log_boot_events(void)
{
    int reason = (int)esp_reset_reason();
    evlog_add("boot reset_reason=%s", sysinfo_reset_reason_name(reason)); /* primo evento */
    if (s_prev_magic == PREV_MAGIC) {
        evlog_add("boot prev_reset_reason=%s", sysinfo_reset_reason_name((int)s_prev_reason));
    }
    s_prev_magic = PREV_MAGIC;
    s_prev_reason = reason;
}

static void nvs_start(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

static node_state_t get_state(void)
{
    xSemaphoreTake(s_state_mutex, portMAX_DELAY);
    node_state_t s = s_state;
    xSemaphoreGive(s_state_mutex);
    return s;
}

static void set_state(node_state_t next)
{
    xSemaphoreTake(s_state_mutex, portMAX_DELAY);
    node_state_t prev = s_state;
    s_state = next;
    xSemaphoreGive(s_state_mutex);
    if (prev != next) {
        evlog_add("stato: %s -> %s", STATE_NAMES[prev], STATE_NAMES[next]);
        ui_set_state(LED_STATES[next]);
    }
}

static void restart_cb(void *arg)
{
    (void)arg;
    fflush(stdout);
    esp_restart();
}

/* Riavvio dopo RESTART_DELAY_MS: lascia il tempo di emettere `OK` al comando che l'ha causato. */
static void schedule_restart(void)
{
    if (s_restart_timer == NULL) {
        const esp_timer_create_args_t targs = { .callback = restart_cb, .name = "restart" };
        if (esp_timer_create(&targs, &s_restart_timer) != ESP_OK) {
            evlog_add("riavvio: timer non creato");
            return;
        }
    }
    esp_timer_start_once(s_restart_timer, RESTART_DELAY_MS * 1000ULL);
}

/* Dal contesto degli eventi Wi-Fi/IP. */
static void on_link(bool up, void *ctx)
{
    (void)ctx;
    set_state(up ? NODE_RUNNING : NODE_WIFI_CONNECTING);
    mqttnode_link(up); /* il client MQTT segue il Wi-Fi (non blocca: accoda) */
}

/* D4: callback di `config save` (task CLI). Solo il gruppo rete ci riguarda; il resto e' a caldo in `measure`. */
static void on_config_change(uint32_t groups, void *ctx)
{
    (void)ctx;
    if ((groups & CFG_GROUP_NETWORK) == 0) {
        return;
    }
    if (get_state() == NODE_UNPROVISIONED && config_is_provisioned()) {
        /* primo SSID: il Wi-Fi parte senza riavvio */
        set_state(NODE_WIFI_CONNECTING);
        if (netmgr_start(on_link, NULL) != ESP_OK) {
            evlog_add("wifi: avvio fallito, riavvio");
            schedule_restart();
        }
        return;
    }
    evlog_add("config: rete cambiata, riavvio");
    mqttnode_on_network_change(); /* se base_topic e' cambiato: pulizia dei retained (max 3 s) */
    schedule_restart();
}

static cli_result_t cmd_status(int argc, char **argv)
{
    (void)argv;
    if (argc != 1) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    char ip[16] = "";
    char rssi[8] = "";
    int dbm;
    if (netmgr_get_ip(ip, sizeof(ip)) && netmgr_get_rssi(&dbm)) {
        snprintf(rssi, sizeof(rssi), "%d", dbm);
    }
    char hostname[33];
    {
        node_config_t c;
        config_get(&c);
        strlcpy(hostname, c.net_hostname, sizeof(hostname));
        memset(&c, 0, sizeof(c));
    }
    static const char *const SENSOR_NAMES[] = { "starting", "ok", "fault" };
    cli_print("state=%s device_id=%s hostname=%s ip=%s rssi_dbm=%s uptime_s=%lld heap_free=%u heap_min=%u "
              "wifi_reconnects=%u sensor=%s mqtt=%s mqtt_reconnects=%u",
              STATE_NAMES[get_state()], config_device_id(), hostname, ip, rssi,
              (long long)(esp_timer_get_time() / 1000000LL), (unsigned)esp_get_free_heap_size(),
              (unsigned)esp_get_minimum_free_heap_size(), (unsigned)netmgr_reconnects(),
              SENSOR_NAMES[measure_sensor_state()], mqttnode_state_name(), (unsigned)mqttnode_reconnects());
    return CLI_OK;
}

#ifdef CONFIG_NODE_DEBUG_CMDS
/* Sottocomandi di `debug` che appartengono a main: `debug wifi_drop`. */
static bool debug_ext(int argc, char **argv)
{
    return argc == 2 && strcmp(argv[1], "wifi_drop") == 0 && netmgr_debug_drop() == ESP_OK;
}
#endif

void app_main(void)
{
    printf("# co2-studio-node node %s\n", esp_app_get_description()->version);
    fflush(stdout);

    nvs_start();
    ESP_ERROR_CHECK(evlog_init());
    log_boot_events();
    s_state_mutex = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_state_mutex != NULL ? ESP_OK : ESP_ERR_NO_MEM);

    ESP_ERROR_CHECK(config_init());
    ESP_ERROR_CHECK(config_register_change_cb(on_config_change, NULL));
    ESP_ERROR_CHECK(cli_start());
    ESP_ERROR_CHECK(config_cli_register());
    ESP_ERROR_CHECK(evlog_cli_register());
    ESP_ERROR_CHECK(sysinfo_cli_register());   /* info, reboot */
    ESP_ERROR_CHECK(cli_register("status", "stato, rete, uptime, heap, sensore", cmd_status));

    ESP_ERROR_CHECK(i2c_bus_init());
    ESP_ERROR_CHECK(measure_start());
    ESP_ERROR_CHECK(measure_cli_register());   /* sensor, telemetry, debug */
#ifdef CONFIG_NODE_DEBUG_CMDS
    measure_cli_set_debug_ext(debug_ext);
#endif
    ESP_ERROR_CHECK(mqttnode_start());          /* client MQTT: parte con il Wi-Fi (on_link) */
    ESP_ERROR_CHECK(ui_start());

    if (config_is_provisioned()) {
        set_state(NODE_WIFI_CONNECTING);
        if (netmgr_start(on_link, NULL) != ESP_OK) {
            evlog_add("wifi: avvio fallito");
        }
    } else {
        set_state(NODE_UNPROVISIONED);
    }

    /* La CLI gira nel suo task: il task principale non ha altro da fare. */
    vTaskDelete(NULL);
}
