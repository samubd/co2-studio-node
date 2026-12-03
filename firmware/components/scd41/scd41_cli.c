/* Comandi `scd ...` della CLI sopra la libreria scd41 (solo board).
 * Init pigro: la libreria si apre al primo comando `scd` (la board parte anche senza sensore); se l'apertura
 * fallisce il comando risponde con l'errore e il successivo ritenta.
 * Argomenti ed errori: scd41_cli_args.c (puro, testato sul PC). Protocollo: kb/firmware/cli-comandi-scd.md */
#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"

#include "cli.h"
#include "scd41.h"
#include "scd41_cli.h"
#include "scd41_cli_args.h"

#define WATCH_POLL_MS         250
#define WATCH_TIMEOUT_PERIODIC_MS   15000
#define WATCH_TIMEOUT_LOWPOWER_MS   70000

static scd41_handle_t s_h;
static scd41_mode_t s_mode = SCD41_MODE_PERIODIC;   /* modalita' dell'ultimo `start` riuscito */
static bool s_persist_locked;                       /* dopo il primo persist riuscito, fino al riavvio */

static cli_result_t to_result(esp_err_t err, const char *state_msg, const char *fail_msg)
{
    scd41_cli_error_t e = scd41_cli_map_error(err, state_msg, fail_msg);
    return e.code == 0 ? CLI_OK : CLI_ERR(e.code, e.msg);
}

/* Messaggio per ESP_ERR_INVALID_STATE: in power down il comando non e' ammesso per quel motivo. */
static const char *state_msg(const char *default_msg)
{
    return (s_h != NULL && scd41_get_state(s_h) == SCD41_STATE_POWER_DOWN) ? "power_down" : default_msg;
}

static esp_err_t ensure_open(void)
{
    if (s_h != NULL) {
        return ESP_OK;
    }
    scd41_handle_t h = NULL;
    esp_err_t err = scd41_init(NULL, &h);   /* stop + 500 ms: il sensore puo' essere ancora in misura */
    if (err == ESP_OK) {
        s_h = h;
    }
    return err;
}

/* ---- get / set ---- */

static cli_result_t do_get(scd41_cli_param_t p)
{
    const char *name = scd41_cli_param_name(p);
    esp_err_t err;
    switch (p) {
    case SCD41_CLI_PARAM_TEMP_OFFSET: {
        float v = 0;
        if ((err = scd41_get_temperature_offset(s_h, &v)) == ESP_OK) {
            cli_print("%s=%.2f", name, (double)v);
        }
        break;
    }
    case SCD41_CLI_PARAM_ALTITUDE: {
        uint16_t v = 0;
        if ((err = scd41_get_altitude(s_h, &v)) == ESP_OK) {
            cli_print("%s=%u", name, (unsigned)v);
        }
        break;
    }
    case SCD41_CLI_PARAM_ASC_ENABLED: {
        bool v = false;
        if ((err = scd41_get_asc_enabled(s_h, &v)) == ESP_OK) {
            cli_print("%s=%d", name, v ? 1 : 0);
        }
        break;
    }
    case SCD41_CLI_PARAM_ASC_TARGET: {
        uint16_t v = 0;
        if ((err = scd41_get_asc_target(s_h, &v)) == ESP_OK) {
            cli_print("%s=%u", name, (unsigned)v);
        }
        break;
    }
    case SCD41_CLI_PARAM_ASC_INITIAL_PERIOD:
    case SCD41_CLI_PARAM_ASC_STANDARD_PERIOD: {
        uint16_t init_h = 0, std_h = 0;
        if ((err = scd41_get_asc_periods(s_h, &init_h, &std_h)) == ESP_OK) {
            cli_print("%s=%u", name, (unsigned)(p == SCD41_CLI_PARAM_ASC_INITIAL_PERIOD ? init_h : std_h));
        }
        break;
    }
    default:
        return CLI_ERR(SCD41_CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    return to_result(err, state_msg("not_idle"), NULL);
}

static cli_result_t do_set(const scd41_cli_args_t *a)
{
    esp_err_t err;
    switch (a->param) {
    case SCD41_CLI_PARAM_TEMP_OFFSET:
        err = scd41_set_temperature_offset(s_h, a->fvalue);
        break;
    case SCD41_CLI_PARAM_ALTITUDE:
        err = scd41_set_altitude(s_h, (uint16_t)a->value);
        break;
    case SCD41_CLI_PARAM_ASC_ENABLED:
        err = scd41_set_asc_enabled(s_h, a->value != 0);
        break;
    case SCD41_CLI_PARAM_ASC_TARGET:
        err = scd41_set_asc_target(s_h, (uint16_t)a->value);
        break;
    case SCD41_CLI_PARAM_ASC_INITIAL_PERIOD:
    case SCD41_CLI_PARAM_ASC_STANDARD_PERIOD: {
        /* la libreria imposta i due periodi insieme: si legge l'altro e si riscrivono entrambi */
        uint16_t init_h = 0, std_h = 0;
        err = scd41_get_asc_periods(s_h, &init_h, &std_h);
        if (err == ESP_OK) {
            if (a->param == SCD41_CLI_PARAM_ASC_INITIAL_PERIOD) {
                init_h = (uint16_t)a->value;
            } else {
                std_h = (uint16_t)a->value;
            }
            err = scd41_set_asc_periods(s_h, init_h, std_h);
        }
        break;
    }
    default:
        return CLI_ERR(SCD41_CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    if (err == ESP_OK) {
        do_get(a->param);   /* risposta `<param>=<valore>` riletta dal sensore */
    }
    return to_result(err, state_msg("not_idle"), NULL);
}

/* ---- watch ---- */

static cli_result_t do_watch(uint32_t n)
{
    if (scd41_get_state(s_h) != SCD41_STATE_MEASURING) {
        return CLI_ERR(SCD41_CLI_ERR_STATE, state_msg("not_measuring"));
    }
    const int64_t timeout_ms = (s_mode == SCD41_MODE_LOW_POWER) ? WATCH_TIMEOUT_LOWPOWER_MS : WATCH_TIMEOUT_PERIODIC_MS;
    const int64_t t0 = esp_timer_get_time();
    char line[96];
    for (uint32_t i = 0; i < n; i++) {
        const int64_t wait_start = esp_timer_get_time();
        bool ready = false;
        for (;;) {
            esp_err_t err = scd41_data_ready(s_h, &ready);
            if (err != ESP_OK) {
                return to_result(err, "not_measuring", NULL);
            }
            if (ready) {
                break;
            }
            if ((esp_timer_get_time() - wait_start) / 1000 >= timeout_ms) {
                return CLI_ERR(SCD41_CLI_ERR_BUS, "timeout");
            }
            vTaskDelay(pdMS_TO_TICKS(WATCH_POLL_MS));
        }
        scd41_measurement_t m;
        esp_err_t err = scd41_read(s_h, &m);
        if (err != ESP_OK) {
            return to_result(err, "not_measuring", NULL);
        }
        scd41_cli_format_watch(line, sizeof(line), (uint32_t)((esp_timer_get_time() - t0) / 1000), &m);
        cli_print("%s", line);
    }
    return CLI_OK;
}

/* ---- dispatch ---- */

static cli_result_t cmd_scd(int argc, char **argv)
{
    scd41_cli_args_t a;
    if (!scd41_cli_parse(argc, argv, &a)) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    esp_err_t err = ensure_open();
    if (err != ESP_OK) {
        return to_result(err, NULL, NULL);
    }

    switch (a.cmd) {
    case SCD41_CLI_STATE:
        cli_print("state=%s", scd41_cli_state_name(scd41_get_state(s_h), s_mode));
        return CLI_OK;
    case SCD41_CLI_STOP:
        return to_result(scd41_stop(s_h), state_msg("not_measuring"), NULL);
    case SCD41_CLI_SERIAL: {
        uint64_t serial = 0;
        err = scd41_get_serial(s_h, &serial);
        if (err == ESP_OK) {
            char buf[20];
            scd41_cli_format_serial(buf, sizeof(buf), serial);
            cli_print("serial=%s", buf);
        }
        return to_result(err, state_msg("not_idle"), NULL);
    }
    case SCD41_CLI_VARIANT: {
        uint16_t v = 0;
        err = scd41_get_variant(s_h, &v);
        if (err == ESP_OK) {
            cli_print("variant=0x%04x", (unsigned)v);
        }
        return to_result(err, state_msg("not_idle"), NULL);
    }
    case SCD41_CLI_SELFTEST: {
        uint16_t r = 0;
        err = scd41_self_test(s_h, &r);   /* ~10 s */
        if (err == ESP_OK) {
            cli_print("result=0x%04x", (unsigned)r);
        }
        return to_result(err, state_msg("not_idle"), NULL);
    }
    case SCD41_CLI_START:
        err = scd41_start(s_h, a.mode);
        if (err == ESP_OK) {
            s_mode = a.mode;
        }
        return to_result(err, state_msg("not_idle"), NULL);
    case SCD41_CLI_READY: {
        bool ready = false;
        err = scd41_data_ready(s_h, &ready);
        if (err == ESP_OK) {
            cli_print("ready=%d", ready ? 1 : 0);
        }
        return to_result(err, state_msg("not_measuring"), NULL);
    }
    case SCD41_CLI_READ: {
        scd41_measurement_t m;
        err = scd41_read(s_h, &m);
        if (err == ESP_OK) {
            cli_print("co2_ppm=%u", (unsigned)m.co2_ppm);
            cli_print("temp_c=%.2f", (double)m.temperature_c);
            cli_print("rh_pct=%.2f", (double)m.humidity_pct);
            cli_print("discarded=%d", m.discarded ? 1 : 0);
        }
        return to_result(err, state_msg("not_measuring"), NULL);
    }
    case SCD41_CLI_WATCH:
        return do_watch(a.value);
    case SCD41_CLI_GET:
        return do_get(a.param);
    case SCD41_CLI_SET:
        return do_set(&a);
    case SCD41_CLI_PRESSURE_GET: {
        uint32_t pa = 0;
        err = scd41_get_ambient_pressure(s_h, &pa);
        if (err == ESP_OK) {
            cli_print("pressure_hpa=%u", (unsigned)(pa / 100u));
        }
        return to_result(err, state_msg("not_idle"), NULL);
    }
    case SCD41_CLI_PRESSURE_SET:
        err = scd41_set_ambient_pressure(s_h, a.value);
        if (err == ESP_OK) {
            cli_print("pressure_hpa=%u", (unsigned)(a.value / 100u));
        }
        return to_result(err, state_msg("not_idle"), NULL);
    case SCD41_CLI_POWERDOWN:
        return to_result(scd41_power_down(s_h), state_msg("not_idle"), NULL);
    case SCD41_CLI_WAKEUP:
        return to_result(scd41_wake_up(s_h), state_msg("not_idle"), NULL);
    case SCD41_CLI_REINIT:
        return to_result(scd41_reinit(s_h), state_msg("not_idle"), NULL);
    case SCD41_CLI_PERSIST:
        if (s_persist_locked) {
            return CLI_ERR(SCD41_CLI_ERR_STATE, "persist_locked");
        }
        err = scd41_persist_settings(s_h);
        if (err == ESP_OK) {
            s_persist_locked = true;
        }
        return to_result(err, state_msg("not_idle"), NULL);
    case SCD41_CLI_FRC: {
        int16_t corr = 0;
        err = scd41_forced_recalibration(s_h, (uint16_t)a.value, &corr);
        if (err == ESP_OK) {
            cli_print("correction_ppm=%d", (int)corr);
        }
        return to_result(err, state_msg("not_idle"), "frc_failed");
    }
    case SCD41_CLI_FACTORY_RESET:
        return to_result(scd41_factory_reset(s_h), state_msg("not_idle"), NULL);
    case SCD41_CLI_STATS: {
        scd41_stats_t st;
        scd41_get_stats(s_h, &st);
        cli_print("transactions=%u", (unsigned)st.transactions);
        cli_print("nack=%u", (unsigned)st.nack);
        cli_print("timeout=%u", (unsigned)st.timeout);
        cli_print("crc_errors=%u", (unsigned)st.crc_errors);
        return CLI_OK;
    }
    case SCD41_CLI_STATS_RESET:
        scd41_reset_stats(s_h);
        return CLI_OK;
    }
    return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
}

esp_err_t scd41_cli_register(void)
{
    return cli_register("scd",
                        "scd state|stop|serial|variant|selftest|start periodic|lowpower|ready|read|watch <n>|"
                        "get|set <param> [v]|pressure [hPa]|powerdown|wakeup|reinit|persist --confirm|frc <ppm>|"
                        "factory-reset --confirm|stats [reset]",
                        cmd_scd);
}
