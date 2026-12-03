/* Task di misura (solo board): unico proprietario dell'SCD41 (D2 della spec 002).
 * Ciclo: controllo di data_ready ogni ~1 s, lettura, snapshot, media del periodo. Comandi dal resto del firmware
 * tramite coda (FRC, pressione, factory reset, riapplicazione della configurazione). Recupero I2C dopo 3 errori,
 * stato fault con nuovo tentativo ogni 60 s, watchdog (TWDT). Logica decisionale pura: measure_logic.c.
 * Dettagli: kb/firmware/misura.md */
#include "measure.h"
#include "measure_priv.h"
#include "measure_logic.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"

#include "config.h"
#include "evlog.h"
#include "i2c_bus.h"
#include "scd41.h"

static const char *TAG = "measure";

#define TASK_STACK        4096
#define TASK_PRIO         6
#define QUEUE_LEN         8
#define MAX_AVG_CBS       4
#define PRESSURE_HPA_MIN  700
#define PRESSURE_HPA_MAX  1200
#define FRC_PPM_MIN       400
#define FRC_PPM_MAX       2000

typedef enum { CMD_REAPPLY, CMD_FRC, CMD_PRESSURE, CMD_FACTORY_RESET } cmd_type_t;

typedef struct {
    cmd_type_t type;
    uint32_t seq;      /* 0 = nessuna risposta attesa */
    uint16_t arg;
} cmd_t;

typedef struct {
    SemaphoreHandle_t sem;
    uint32_t seq;
    esp_err_t err;
    int16_t correction;
} reply_t;

/* ---- stato ---- */

static QueueHandle_t s_queue;
static SemaphoreHandle_t s_snap_mtx;    /* protegge s_snap e s_last_avg */
static SemaphoreHandle_t s_reply_mtx;   /* protegge s_reply (breve) */
static SemaphoreHandle_t s_api_mtx;     /* serializza i chiamanti bloccanti */
static reply_t s_reply;
static uint32_t s_seq;

static measure_snapshot_t s_snap;
static measure_avg_t s_last_avg;

static struct { measure_avg_cb_t cb; void *ctx; } s_cbs[MAX_AVG_CBS];
static size_t s_ncbs;

/* usate solo dal task */
static scd41_handle_t s_h;
static node_config_t s_cfg;                 /* statica: non pesa sullo stack del task */
static scd41_mode_t s_mode;
static measure_acc_t s_acc;
static uint32_t s_cons_errs;
static int64_t s_last_poll_ms;
static int64_t s_last_attempt_ms;
static uint32_t s_pressure_hpa;             /* 0 = nessuna */
static scd41_stats_t s_stats_base;          /* statistiche delle istanze precedenti (scd41_init le azzera) */
static struct { bool active; uint32_t seq; uint16_t target; } s_frc;

static uint32_t s_sim_left;                 /* errori simulati (debug), sotto s_sim_mux */
static portMUX_TYPE s_sim_mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool s_wdt_stall;           /* debug wdt */

int64_t measure_now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

/* ---- snapshot ---- */

static void snap_lock(void) { xSemaphoreTake(s_snap_mtx, portMAX_DELAY); }
static void snap_unlock(void) { xSemaphoreGive(s_snap_mtx); }

static void snap_set_state(measure_sensor_state_t st)
{
    snap_lock();
    s_snap.state = st;
    snap_unlock();
}

static void snap_update_counters(void)
{
    scd41_stats_t cur = {0};
    if (s_h != NULL) {
        scd41_get_stats(s_h, &cur);
    }
    snap_lock();
    s_snap.stats.transactions = s_stats_base.transactions + cur.transactions;
    s_snap.stats.nack = s_stats_base.nack + cur.nack;
    s_snap.stats.timeout = s_stats_base.timeout + cur.timeout;
    s_snap.stats.crc_errors = s_stats_base.crc_errors + cur.crc_errors;
    s_snap.consecutive_errors = s_cons_errs;
    s_snap.period_samples = measure_acc_samples(&s_acc);
    snap_unlock();
}

void measure_get_snapshot(measure_snapshot_t *out)
{
    snap_lock();
    *out = s_snap;
    snap_unlock();
}

measure_sensor_state_t measure_sensor_state(void)
{
    snap_lock();
    measure_sensor_state_t st = s_snap.state;
    snap_unlock();
    return st;
}

void measure_get_last_avg(measure_avg_t *out)
{
    snap_lock();
    *out = s_last_avg;
    snap_unlock();
}

esp_err_t measure_register_avg_cb(measure_avg_cb_t cb, void *ctx)
{
    if (cb == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t err = ESP_ERR_NO_MEM;
    snap_lock();
    if (s_ncbs < MAX_AVG_CBS) {
        s_cbs[s_ncbs].cb = cb;
        s_cbs[s_ncbs].ctx = ctx;
        s_ncbs++;
        err = ESP_OK;
    }
    snap_unlock();
    return err;
}

/* ---- risposte ai chiamanti ---- */

static void reply_to(uint32_t seq, esp_err_t err, int16_t correction)
{
    if (seq == 0) {
        return;
    }
    xSemaphoreTake(s_reply_mtx, portMAX_DELAY);
    if (s_reply.seq == seq) {
        s_reply.err = err;
        s_reply.correction = correction;
        xSemaphoreGive(s_reply.sem);
    }
    xSemaphoreGive(s_reply_mtx);
}

/* Invia un comando e attende l'esito. Un chiamante che scade non vede la risposta tardiva (numero di sequenza). */
static esp_err_t call(cmd_type_t type, uint16_t arg, uint32_t timeout_ms, int16_t *correction)
{
    if (s_queue == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (xSemaphoreTake(s_api_mtx, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    xSemaphoreTake(s_reply.sem, 0);   /* scarta una risposta rimasta */
    xSemaphoreTake(s_reply_mtx, portMAX_DELAY);
    if (++s_seq == 0) {
        s_seq = 1;
    }
    s_reply.seq = s_seq;
    xSemaphoreGive(s_reply_mtx);

    cmd_t c = { .type = type, .seq = s_seq, .arg = arg };
    esp_err_t err;
    if (xQueueSend(s_queue, &c, 0) != pdTRUE) {
        err = ESP_ERR_NO_MEM;
    } else if (xSemaphoreTake(s_reply.sem, pdMS_TO_TICKS(timeout_ms)) == pdTRUE) {
        err = s_reply.err;
        if (correction != NULL) {
            *correction = s_reply.correction;
        }
    } else {
        err = ESP_ERR_TIMEOUT;
    }
    xSemaphoreTake(s_reply_mtx, portMAX_DELAY);
    s_reply.seq = 0;
    xSemaphoreGive(s_reply_mtx);
    xSemaphoreGive(s_api_mtx);
    return err;
}

esp_err_t measure_frc(uint16_t target_ppm, int16_t *correction_ppm, uint32_t timeout_ms)
{
    if (target_ppm < FRC_PPM_MIN || target_ppm > FRC_PPM_MAX) {
        return ESP_ERR_INVALID_ARG;
    }
    return call(CMD_FRC, target_ppm, timeout_ms, correction_ppm);
}

esp_err_t measure_set_pressure(uint16_t hpa)
{
    if (hpa < PRESSURE_HPA_MIN || hpa > PRESSURE_HPA_MAX) {
        return ESP_ERR_INVALID_ARG;
    }
    return call(CMD_PRESSURE, hpa, 10000, NULL);
}

esp_err_t measure_sensor_factory_reset(void)
{
    return call(CMD_FACTORY_RESET, 0, 15000, NULL);
}

/* ---- sensore ---- */

static void accumulate_stats_base(void)
{
    if (s_h != NULL) {
        scd41_stats_t cur;
        scd41_get_stats(s_h, &cur);
        s_stats_base.transactions += cur.transactions;
        s_stats_base.nack += cur.nack;
        s_stats_base.timeout += cur.timeout;
        s_stats_base.crc_errors += cur.crc_errors;
    }
}

/* Parametri della NVS in RAM del sensore (mai persist_settings). Il sensore e' in idle. */
static esp_err_t apply_params(void)
{
    esp_err_t err;
    if ((err = scd41_set_temperature_offset(s_h, s_cfg.temp_offset_c)) != ESP_OK) {
        return err;
    }
    if ((err = scd41_set_altitude(s_h, s_cfg.altitude_m)) != ESP_OK) {
        return err;
    }
    if ((err = scd41_set_asc_enabled(s_h, s_cfg.asc_enabled)) != ESP_OK) {
        return err;
    }
    err = scd41_set_asc_target(s_h, s_cfg.asc_target_ppm);
    if (err == ESP_ERR_NOT_SUPPORTED) {
        evlog_add("sensore: asc_target non supportato");
    } else if (err != ESP_OK) {
        return err;
    }
    return scd41_set_asc_periods(s_h, s_cfg.asc_initial_period_h, s_cfg.asc_standard_period_h);
}

/* Avvia la misura nella modalita' configurata e azzera periodo, errori e tempo di funzionamento. */
static esp_err_t start_measuring(void)
{
    esp_err_t err = scd41_start(s_h, s_mode);
    if (err != ESP_OK) {
        return err;
    }
    if (s_pressure_hpa != 0) {
        err = scd41_set_ambient_pressure(s_h, s_pressure_hpa * 100u);
        if (err != ESP_OK) {
            return err;
        }
    }
    int64_t now = measure_now_ms();
    measure_acc_reset(&s_acc, now, s_cfg.publish_interval_s);
    measure_errs_reset(&s_cons_errs);
    snap_lock();
    s_snap.run_start_ms = now;
    s_snap.low_power = (s_cfg.measure_mode == CFG_MODE_LOW_POWER);
    s_snap.interval_s = s_cfg.publish_interval_s;
    snap_unlock();
    snap_update_counters();
    return ESP_OK;
}

/* full = true: init (stop) + reinit + parametri + start (avvio e recupero); false: stop + parametri + start. */
static esp_err_t setup_sensor(bool full)
{
    config_get(&s_cfg);
    s_mode = (s_cfg.measure_mode == CFG_MODE_LOW_POWER) ? SCD41_MODE_LOW_POWER : SCD41_MODE_PERIODIC;

    portENTER_CRITICAL(&s_sim_mux);
    bool sim = (s_sim_left > 0);
    portEXIT_CRITICAL(&s_sim_mux);
    if (sim) {
        return ESP_FAIL;   /* errore di bus simulato (debug sensor_fail) */
    }
    esp_err_t err;
    if (full || s_h == NULL) {
        accumulate_stats_base();
        err = scd41_init(NULL, &s_h);   /* stop + 500 ms */
        if (err != ESP_OK) {
            return err;
        }
        if ((err = scd41_reinit(s_h)) != ESP_OK) {
            return err;
        }
    } else if ((err = scd41_stop(s_h)) != ESP_OK) {
        return err;
    }
    if ((err = apply_params()) != ESP_OK) {
        return err;
    }
    return start_measuring();
}

static void enter_fault(void)
{
    if (measure_sensor_state() != MEASURE_SENSOR_FAULT) {
        evlog_add("sensore: fault");
    }
    snap_set_state(MEASURE_SENSOR_FAULT);
    s_last_attempt_ms = measure_now_ms();
    if (s_frc.active) {
        reply_to(s_frc.seq, ESP_ERR_INVALID_STATE, 0);
        s_frc.active = false;
    }
    snap_update_counters();
}

/* Recupero: evento, reset del bus, reinizializzazione completa. Se fallisce: fault. */
static void recover(void)
{
    evlog_add("sensore: recupero");
    snap_lock();
    s_snap.recoveries++;
    snap_unlock();
    i2c_bus_recover();
    esp_err_t err = setup_sensor(true);
    if (err == ESP_OK) {
        measure_errs_reset(&s_cons_errs);
        snap_update_counters();
    } else {
        ESP_LOGW(TAG, "recupero fallito: %s", esp_err_to_name(err));
        enter_fault();
    }
}

/* Tentativo periodico in stato fault. */
static void fault_retry(void)
{
    s_last_attempt_ms = measure_now_ms();
    i2c_bus_recover();
    esp_err_t err = setup_sensor(true);
    if (err == ESP_OK) {
        evlog_add("sensore: ok");
        snap_set_state(MEASURE_SENSOR_OK);
        snap_update_counters();
    } else {
        ESP_LOGW(TAG, "tentativo fallito: %s", esp_err_to_name(err));
    }
}

/* ---- ciclo di lettura ---- */

static void close_period(int64_t now)
{
    measure_avg_t avg = measure_acc_close(&s_acc, now);
    if (!avg.valid) {
        evlog_add("media: periodo vuoto");
        return;
    }
    snap_lock();
    s_last_avg = avg;
    measure_avg_cb_t cbs[MAX_AVG_CBS];
    void *ctxs[MAX_AVG_CBS];
    size_t n = s_ncbs;
    for (size_t i = 0; i < n; i++) {
        cbs[i] = s_cbs[i].cb;
        ctxs[i] = s_cbs[i].ctx;
    }
    snap_unlock();
    for (size_t i = 0; i < n; i++) {
        cbs[i](&avg, ctxs[i]);
    }
}

static void poll_sensor(bool sim_fail)
{
    bool ready = false;
    scd41_measurement_t m = {0};
    esp_err_t err;
    if (sim_fail) {
        err = ESP_FAIL;
    } else {
        err = scd41_data_ready(s_h, &ready);
        if (err == ESP_OK && ready) {
            err = scd41_read(s_h, &m);
        }
    }
    bool need_recovery = measure_errs_note(&s_cons_errs, err == ESP_OK);

    if (err == ESP_OK && ready && !m.discarded) {
        int64_t now = measure_now_ms();
        snap_lock();
        s_snap.has_reading = true;
        s_snap.co2_ppm = m.co2_ppm;
        s_snap.temperature_c = m.temperature_c;
        s_snap.humidity_rh = m.humidity_pct;
        s_snap.reading_t_ms = now;
        if (s_snap.state == MEASURE_SENSOR_STARTING) {
            s_snap.state = MEASURE_SENSOR_OK;
        }
        snap_unlock();
        measure_acc_add(&s_acc, false, (float)m.co2_ppm, m.temperature_c, m.humidity_pct);
    }
    snap_update_counters();
    if (need_recovery) {
        recover();
    }
}

/* FRC (D5): chiamata quando la misura e' attiva da >= 3 min. stop, FRC, start, periodo azzerato. */
static void do_frc(void)
{
    int16_t corr = 0;
    uint32_t seq = s_frc.seq;
    uint16_t target = s_frc.target;
    s_frc.active = false;

    esp_err_t err = scd41_stop(s_h);
    if (err == ESP_OK) {
        err = scd41_forced_recalibration(s_h, target, &corr);
    }
    if (err == ESP_OK) {
        evlog_add("frc: correzione %d", (int)corr);
    } else {
        evlog_add("frc: fallita");
    }
    /* In ogni caso si riparte con la misura (se il sensore e' in idle). */
    esp_err_t e2 = ESP_OK;
    if (scd41_get_state(s_h) == SCD41_STATE_IDLE) {
        e2 = start_measuring();
    }
    reply_to(seq, err == ESP_OK ? ESP_OK : ESP_FAIL, corr);
    if (e2 != ESP_OK || scd41_get_state(s_h) != SCD41_STATE_MEASURING) {
        recover();
    }
}

/* ---- comandi dalla coda ---- */

static void handle_cmd(const cmd_t *c)
{
    bool fault = (measure_sensor_state() == MEASURE_SENSOR_FAULT);
    switch (c->type) {
    case CMD_REAPPLY:
        if (fault) {
            break;   /* il prossimo tentativo rilegge la configurazione */
        }
        if (setup_sensor(false) != ESP_OK) {
            enter_fault();
        } else {
            snap_update_counters();
        }
        break;
    case CMD_PRESSURE:
        s_pressure_hpa = c->arg;
        if (fault) {
            reply_to(c->seq, ESP_ERR_INVALID_STATE, 0);   /* sara' applicata al prossimo avvio */
        } else {
            reply_to(c->seq, scd41_set_ambient_pressure(s_h, (uint32_t)c->arg * 100u), 0);
        }
        break;
    case CMD_FRC:
        if (fault) {
            reply_to(c->seq, ESP_ERR_INVALID_STATE, 0);
        } else if (s_frc.active) {
            reply_to(c->seq, ESP_ERR_NOT_FINISHED, 0);
        } else {
            s_frc.active = true;
            s_frc.seq = c->seq;
            s_frc.target = c->arg;
        }
        break;
    case CMD_FACTORY_RESET:
        if (fault) {
            reply_to(c->seq, ESP_ERR_INVALID_STATE, 0);
            break;
        }
        {
            esp_err_t err = scd41_stop(s_h);
            if (err == ESP_OK) {
                err = scd41_factory_reset(s_h);
            }
            evlog_add("sensore: factory reset %s", err == ESP_OK ? "ok" : "fallito");
            reply_to(c->seq, err, 0);
            if (setup_sensor(true) != ESP_OK) {
                enter_fault();
            }
        }
        break;
    }
}

/* Un giro di controllo (circa ogni 1 s): errori simulati, FRC in attesa, lettura, chiusura del periodo. */
static void slot(void)
{
    s_last_poll_ms = measure_now_ms();
    portENTER_CRITICAL(&s_sim_mux);
    bool sim = measure_sim_consume(&s_sim_left);
    portEXIT_CRITICAL(&s_sim_mux);

    if (measure_sensor_state() == MEASURE_SENSOR_FAULT) {
        if (measure_retry_due(s_last_poll_ms, s_last_attempt_ms)) {
            fault_retry();
        }
        return;
    }

    if (s_frc.active) {
        int64_t run_ms = s_last_poll_ms - s_snap.run_start_ms;   /* scritto solo da questo task */
        if (measure_frc_wait_ms(run_ms < 0 ? 0 : (uint32_t)run_ms) == 0) {
            do_frc();
            return;
        }
    }

    poll_sensor(sim);
    if (measure_sensor_state() == MEASURE_SENSOR_FAULT) {
        return;
    }
    int64_t now = measure_now_ms();
    if (measure_acc_due(&s_acc, now)) {
        close_period(now);
        snap_update_counters();
    }
}

static void on_config_change(uint32_t groups, void *ctx)
{
    (void)ctx;
    if ((groups & (CFG_GROUP_SENSOR | CFG_GROUP_TELEMETRY)) == 0 || s_queue == NULL) {
        return;
    }
    cmd_t c = { .type = CMD_REAPPLY };
    if (xQueueSend(s_queue, &c, 0) != pdTRUE) {
        evlog_add("misura: coda piena");
    }
}

static void measure_task(void *arg)
{
    (void)arg;
    esp_err_t werr = esp_task_wdt_add(NULL);
    if (werr != ESP_OK) {
        ESP_LOGW(TAG, "TWDT: %s", esp_err_to_name(werr));
    }

    snap_set_state(MEASURE_SENSOR_STARTING);
    esp_err_t err = setup_sensor(true);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "avvio fallito: %s", esp_err_to_name(err));
        enter_fault();
    }
    ESP_LOGI(TAG, "stack libero (minimo): %u byte", (unsigned)uxTaskGetStackHighWaterMark(NULL));

    for (;;) {
        if (!s_wdt_stall) {
            esp_task_wdt_reset();
        }
        uint32_t wait = measure_poll_wait_ms(measure_now_ms(), s_last_poll_ms);
        TickType_t ticks = pdMS_TO_TICKS(wait) + (wait > 0 ? 1 : 0);   /* arrotondato per eccesso */
        cmd_t c;
        if (xQueueReceive(s_queue, &c, ticks) == pdTRUE) {
            handle_cmd(&c);
            continue;
        }
        if (measure_poll_wait_ms(measure_now_ms(), s_last_poll_ms) == 0) {
            slot();
        }
    }
}

esp_err_t measure_start(void)
{
    if (s_queue != NULL) {
        return ESP_OK;
    }
    s_snap_mtx = xSemaphoreCreateMutex();
    s_reply_mtx = xSemaphoreCreateMutex();
    s_api_mtx = xSemaphoreCreateMutex();
    s_reply.sem = xSemaphoreCreateBinary();
    s_queue = xQueueCreate(QUEUE_LEN, sizeof(cmd_t));
    if (!s_snap_mtx || !s_reply_mtx || !s_api_mtx || !s_reply.sem || !s_queue) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t err = config_register_change_cb(on_config_change, NULL);
    if (err != ESP_OK) {
        return err;
    }
    if (xTaskCreate(measure_task, "measure", TASK_STACK, NULL, TASK_PRIO, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

#ifdef CONFIG_NODE_DEBUG_CMDS
void measure_debug_sensor_fail(uint32_t n)
{
    portENTER_CRITICAL(&s_sim_mux);
    s_sim_left = n;
    portEXIT_CRITICAL(&s_sim_mux);
}

void measure_debug_wdt_stall(void)
{
    evlog_add("debug: wdt");
    s_wdt_stall = true;
}
#endif
