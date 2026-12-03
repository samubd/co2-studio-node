/* Comandi CLI del task di misura (solo board): sensor, sensor frc <ppm>, sensor factory_reset --confirm, telemetry, debug.
 * Formati: contratto in specs/002-nodo-base/design.md, descrizione in kb/firmware/misura.md */
#include "measure.h"
#include "measure_priv.h"
#include "measure_logic.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "cli.h"

#define CLI_ERR_FRC_FAILED   13
#define CLI_ERR_SENSOR_FAULT 14
#define CLI_ERR_TIMEOUT      15
#define CLI_ERR_FRC_BUSY     16
#define CLI_ERR_FACTORY_RESET_FAILED 17

/* FRC: attesa dei 3 min + esecuzione (~1 s) + margine. */
#define FRC_CALL_TIMEOUT_MS  (MEASURE_FRC_MIN_RUN_MS + 20000u)

static const char *state_name(measure_sensor_state_t s)
{
    switch (s) {
    case MEASURE_SENSOR_OK:
        return "ok";
    case MEASURE_SENSOR_FAULT:
        return "fault";
    default:
        return "starting";
    }
}

static bool parse_uint(const char *s, long lo, long hi, long *out)
{
    if (s == NULL || *s == '\0') {
        return false;
    }
    char *end = NULL;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || *end != '\0' || v < lo || v > hi) {
        return false;
    }
    *out = v;
    return true;
}

static cli_result_t sensor_show(void)
{
    measure_snapshot_t s;
    measure_get_snapshot(&s);
    int64_t now = measure_now_ms();
    int64_t age = s.has_reading ? now - s.reading_t_ms : -1;
    long running_s = (s.state != MEASURE_SENSOR_FAULT && s.run_start_ms > 0) ? (long)((now - s.run_start_ms) / 1000) : 0;
    cli_print("state=%s mode=%s co2_ppm=%u temp_c=%.2f rh_pct=%.2f age_ms=%lld running_s=%ld",
              state_name(s.state), s.low_power ? "low_power" : "periodic", (unsigned)s.co2_ppm,
              (double)s.temperature_c, (double)s.humidity_rh, (long long)age, running_s);
    cli_print("transactions=%u nack=%u timeout=%u crc_errors=%u recoveries=%u consecutive_errors=%u",
              (unsigned)s.stats.transactions, (unsigned)s.stats.nack, (unsigned)s.stats.timeout,
              (unsigned)s.stats.crc_errors, (unsigned)s.recoveries, (unsigned)s.consecutive_errors);
    return CLI_OK;
}

static cli_result_t sensor_frc(const char *arg)
{
    long ppm;
    if (!parse_uint(arg, 400, 2000, &ppm)) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    int16_t corr = 0;
    esp_err_t err = measure_frc((uint16_t)ppm, &corr, FRC_CALL_TIMEOUT_MS);
    switch (err) {
    case ESP_OK:
        cli_print("correction_ppm=%d", (int)corr);
        return CLI_OK;
    case ESP_ERR_INVALID_ARG:
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    case ESP_ERR_INVALID_STATE:
        return CLI_ERR(CLI_ERR_SENSOR_FAULT, "sensor_fault");
    case ESP_ERR_NOT_FINISHED:
        return CLI_ERR(CLI_ERR_FRC_BUSY, "frc_busy");
    case ESP_ERR_TIMEOUT:
        return CLI_ERR(CLI_ERR_TIMEOUT, "timeout");
    default:
        return CLI_ERR(CLI_ERR_FRC_FAILED, "frc_failed");
    }
}

/* Scrive nella EEPROM del sensore: richiede --confirm esplicito. */
static cli_result_t sensor_factory_reset(int argc, char **argv)
{
    if (argc != 3 || strcmp(argv[2], "--confirm") != 0) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "confirm_required");
    }
    switch (measure_sensor_factory_reset()) {
    case ESP_OK:
        return CLI_OK;
    case ESP_ERR_INVALID_STATE:
        return CLI_ERR(CLI_ERR_SENSOR_FAULT, "sensor_fault");
    case ESP_ERR_TIMEOUT:
        return CLI_ERR(CLI_ERR_TIMEOUT, "timeout");
    default:
        return CLI_ERR(CLI_ERR_FACTORY_RESET_FAILED, "factory_reset_failed");
    }
}

static cli_result_t cmd_sensor(int argc, char **argv)
{
    if (argc == 1) {
        return sensor_show();
    }
    if (argc == 3 && strcmp(argv[1], "frc") == 0) {
        return sensor_frc(argv[2]);
    }
    if (argc >= 2 && strcmp(argv[1], "factory_reset") == 0) {
        return sensor_factory_reset(argc, argv);
    }
    return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
}

static cli_result_t cmd_telemetry(int argc, char **argv)
{
    (void)argv;
    if (argc != 1) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    measure_avg_t a;
    measure_get_last_avg(&a);
    measure_snapshot_t s;
    measure_get_snapshot(&s);
    long age_s = a.valid ? (long)((measure_now_ms() - a.t_ms) / 1000) : -1;
    cli_print("valid=%d co2_ppm=%.1f temperature_c=%.2f humidity_rh=%.2f samples=%u age_s=%ld interval_s=%u period_samples=%u",
              a.valid ? 1 : 0, (double)a.co2_ppm, (double)a.temperature_c, (double)a.humidity_rh,
              (unsigned)a.samples, age_s, (unsigned)s.interval_s, (unsigned)s.period_samples);
    return CLI_OK;
}

#ifdef CONFIG_NODE_DEBUG_CMDS
static measure_debug_ext_t s_debug_ext;

static cli_result_t cmd_debug(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "sensor_fail") == 0) {
        long n;
        if (!parse_uint(argv[2], 0, 100000, &n)) {
            return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
        }
        measure_debug_sensor_fail((uint32_t)n);
        return CLI_OK;
    }
    if (argc == 2 && strcmp(argv[1], "wdt") == 0) {
        measure_debug_wdt_stall();
        return CLI_OK;
    }
    if (s_debug_ext != NULL && s_debug_ext(argc, argv)) {
        return CLI_OK;
    }
    return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
}
#endif

void measure_cli_set_debug_ext(measure_debug_ext_t ext)
{
#ifdef CONFIG_NODE_DEBUG_CMDS
    s_debug_ext = ext;
#else
    (void)ext;
#endif
}

esp_err_t measure_cli_register(void)
{
    esp_err_t err = cli_register("sensor", "sensor | sensor frc <ppm> | sensor factory_reset --confirm", cmd_sensor);
    if (err != ESP_OK) {
        return err;
    }
    err = cli_register("telemetry", "ultima media del periodo", cmd_telemetry);
#ifdef CONFIG_NODE_DEBUG_CMDS
    if (err == ESP_OK) {
        err = cli_register("debug", "debug sensor_fail <n> | wdt | wifi_drop", cmd_debug);
    }
#endif
    return err;
}
