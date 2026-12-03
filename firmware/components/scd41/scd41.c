/* Libreria SCD41: stato, errori, prima lettura scartata, FRC, statistiche sopra il driver Sensirion.
 * Le attese del datasheet (stop 500 ms, FRC 400 ms, persist 800 ms, ...) sono dentro il driver Sensirion
 * (scd4x_i2c.c) e passano da sensirion_i2c_hal_sleep_usec() del nostro HAL. */
#include "scd41.h"

#include <string.h>

#include "scd4x_i2c.h"
#include "sensirion_common.h"
#include "sensirion_i2c.h"
#include "scd41_hal.h"

#define SCD41_DEFAULT_ADDR 0x62

struct scd41 {
    bool          used;
    uint8_t       address;
    scd41_state_t state;
    bool          first_pending;   /* la prossima lettura riuscita e' la prima dopo uno start */
    uint32_t      crc_errors;
};

/* Il driver Sensirion ha indirizzo e buffer statici: una sola istanza. */
static struct scd41 s_dev;

/* ---- errori ---- */

static esp_err_t map_error(scd41_handle_t h, int16_t e)
{
    switch (e) {
    case NO_ERROR:
        return ESP_OK;
    case CRC_ERROR:
        h->crc_errors++;
        return ESP_ERR_INVALID_CRC;
    case I2C_NACK_ERROR:
        return ESP_ERR_INVALID_RESPONSE;
    case SCD41_HAL_ERR_TIMEOUT:
        return ESP_ERR_TIMEOUT;
    case BYTE_NUM_ERROR:
        return ESP_ERR_INVALID_ARG;
    default:
        return ESP_FAIL;
    }
}

/* Controlla handle e stato; ESP_OK se il comando e' ammesso. */
static esp_err_t enter(scd41_handle_t h, scd41_cmd_t cmd)
{
    if (h == NULL || !h->used) {
        return ESP_ERR_INVALID_ARG;
    }
    return scd41_state_check(h->state, cmd);
}

static esp_err_t finish(scd41_handle_t h, scd41_cmd_t cmd, int16_t drv_err)
{
    esp_err_t err = map_error(h, drv_err);
    if (err == ESP_OK) {
        h->state = scd41_state_after(h->state, cmd);
    }
    return err;
}

/* ---- apertura ---- */

esp_err_t scd41_init(const scd41_config_t *cfg, scd41_handle_t *out)
{
    if (out == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    uint8_t addr = (cfg != NULL && cfg->address != 0) ? cfg->address : SCD41_DEFAULT_ADDR;
    esp_err_t err = scd41_hal_open(addr);
    if (err != ESP_OK) {
        return err;
    }
    scd4x_init(addr);

    scd41_handle_t h = &s_dev;
    memset(h, 0, sizeof(*h));
    h->used = true;
    h->address = addr;
    h->state = SCD41_STATE_IDLE;

    int16_t e = scd4x_stop_periodic_measurement();
    if (e != NO_ERROR) {
        /* forse il sensore e' in power down (nessuna conferma alla stop): lo si sveglia e si riprova una volta */
        scd41_hal_expect_nack(true);
        scd4x_wake_up();
        scd41_hal_expect_nack(false);
        e = scd4x_stop_periodic_measurement();
    }
    err = map_error(h, e);
    if (err != ESP_OK) {
        h->used = false;
        return err;
    }
    *out = h;
    return ESP_OK;
}

scd41_state_t scd41_get_state(scd41_handle_t h)
{
    return (h != NULL) ? h->state : SCD41_STATE_IDLE;
}

/* ---- solo idle ---- */

esp_err_t scd41_get_serial(scd41_handle_t h, uint64_t *serial)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    if (err != ESP_OK || serial == NULL) {
        return err != ESP_OK ? err : ESP_ERR_INVALID_ARG;
    }
    uint16_t words[3] = {0};
    /* il driver 1.2.0 copia i 6 byte grezzi (big endian): si ricompongono dai byte, non dalle word */
    err = map_error(h, scd4x_get_serial_number(words, 3));
    if (err == ESP_OK) {
        *serial = scd41_serial_from_bytes((const uint8_t *)words);
    }
    return err;
}

esp_err_t scd41_get_variant(scd41_handle_t h, uint16_t *variant)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    if (err != ESP_OK || variant == NULL) {
        return err != ESP_OK ? err : ESP_ERR_INVALID_ARG;
    }
    return map_error(h, scd4x_get_sensor_variant_raw(variant));
}

esp_err_t scd41_self_test(scd41_handle_t h, uint16_t *result)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    if (err != ESP_OK || result == NULL) {
        return err != ESP_OK ? err : ESP_ERR_INVALID_ARG;
    }
    return map_error(h, scd4x_perform_self_test(result));
}

esp_err_t scd41_start(scd41_handle_t h, scd41_mode_t mode)
{
    esp_err_t err = enter(h, SCD41_CMD_START);
    if (err != ESP_OK) {
        return err;
    }
    if (mode != SCD41_MODE_PERIODIC && mode != SCD41_MODE_LOW_POWER) {
        return ESP_ERR_INVALID_ARG;
    }
    int16_t e = (mode == SCD41_MODE_LOW_POWER) ? scd4x_start_low_power_periodic_measurement()
                                               : scd4x_start_periodic_measurement();
    err = finish(h, SCD41_CMD_START, e);
    if (err == ESP_OK) {
        h->first_pending = true;
    }
    return err;
}

/* ---- misura ---- */

esp_err_t scd41_stop(scd41_handle_t h)
{
    esp_err_t err = enter(h, SCD41_CMD_STOP);
    if (err != ESP_OK) {
        return err;
    }
    err = finish(h, SCD41_CMD_STOP, scd4x_stop_periodic_measurement());
    if (err == ESP_OK) {
        h->first_pending = false;
    }
    return err;
}

esp_err_t scd41_data_ready(scd41_handle_t h, bool *ready)
{
    esp_err_t err = enter(h, SCD41_CMD_DATA_READY);
    if (err != ESP_OK || ready == NULL) {
        return err != ESP_OK ? err : ESP_ERR_INVALID_ARG;
    }
    uint16_t raw = 0;
    err = map_error(h, scd4x_get_data_ready_status_raw(&raw));
    if (err == ESP_OK) {
        *ready = scd41_data_ready_from_raw(raw);
    }
    return err;
}

esp_err_t scd41_read(scd41_handle_t h, scd41_measurement_t *m)
{
    esp_err_t err = enter(h, SCD41_CMD_READ);
    if (err != ESP_OK || m == NULL) {
        return err != ESP_OK ? err : ESP_ERR_INVALID_ARG;
    }
    uint16_t co2 = 0, t = 0, rh = 0;
    err = map_error(h, scd4x_read_measurement_raw(&co2, &t, &rh));
    if (err != ESP_OK) {
        return err;
    }
    m->co2_ppm = co2;
    m->temperature_c = scd41_raw_to_temperature(t);
    m->humidity_pct = scd41_raw_to_humidity(rh);
    m->discarded = h->first_pending;
    h->first_pending = false;
    return ESP_OK;
}

/* ---- parametri in RAM ---- */

esp_err_t scd41_set_temperature_offset(scd41_handle_t h, float celsius)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    if (err != ESP_OK) {
        return err;
    }
    uint16_t raw;
    err = scd41_temp_offset_to_raw(celsius, &raw);
    return err != ESP_OK ? err : map_error(h, scd4x_set_temperature_offset_raw(raw));
}

esp_err_t scd41_get_temperature_offset(scd41_handle_t h, float *celsius)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    if (err != ESP_OK || celsius == NULL) {
        return err != ESP_OK ? err : ESP_ERR_INVALID_ARG;
    }
    uint16_t raw = 0;
    err = map_error(h, scd4x_get_temperature_offset_raw(&raw));
    if (err == ESP_OK) {
        *celsius = scd41_raw_to_temp_offset(raw);
    }
    return err;
}

esp_err_t scd41_set_altitude(scd41_handle_t h, uint16_t meters)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    if (err != ESP_OK) {
        return err;
    }
    return scd41_altitude_valid(meters) ? map_error(h, scd4x_set_sensor_altitude(meters)) : ESP_ERR_INVALID_ARG;
}

esp_err_t scd41_get_altitude(scd41_handle_t h, uint16_t *meters)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    if (err != ESP_OK || meters == NULL) {
        return err != ESP_OK ? err : ESP_ERR_INVALID_ARG;
    }
    return map_error(h, scd4x_get_sensor_altitude(meters));
}

esp_err_t scd41_set_ambient_pressure(scd41_handle_t h, uint32_t pascal)
{
    esp_err_t err = enter(h, SCD41_CMD_PRESSURE);
    if (err != ESP_OK) {
        return err;
    }
    uint16_t raw;
    err = scd41_pressure_to_raw(pascal, &raw);
    return err != ESP_OK ? err : map_error(h, scd4x_set_ambient_pressure_raw(raw));
}

esp_err_t scd41_get_ambient_pressure(scd41_handle_t h, uint32_t *pascal)
{
    esp_err_t err = enter(h, SCD41_CMD_PRESSURE);
    if (err != ESP_OK || pascal == NULL) {
        return err != ESP_OK ? err : ESP_ERR_INVALID_ARG;
    }
    uint16_t raw = 0;
    err = map_error(h, scd4x_get_ambient_pressure_raw(&raw));
    if (err == ESP_OK) {
        *pascal = scd41_raw_to_pressure(raw);
    }
    return err;
}

esp_err_t scd41_set_asc_enabled(scd41_handle_t h, bool enabled)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    return err != ESP_OK ? err : map_error(h, scd4x_set_automatic_self_calibration_enabled(enabled ? 1 : 0));
}

esp_err_t scd41_get_asc_enabled(scd41_handle_t h, bool *enabled)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    if (err != ESP_OK || enabled == NULL) {
        return err != ESP_OK ? err : ESP_ERR_INVALID_ARG;
    }
    uint16_t raw = 0;
    err = map_error(h, scd4x_get_automatic_self_calibration_enabled(&raw));
    if (err == ESP_OK) {
        *enabled = (raw != 0);
    }
    return err;
}

/* Il comando dell'ASC target non e' nel datasheet v1.5 (Q-06): un NACK significa "non supportato". */
static esp_err_t asc_target_error(esp_err_t err)
{
    return err == ESP_ERR_INVALID_RESPONSE ? ESP_ERR_NOT_SUPPORTED : err;
}

esp_err_t scd41_set_asc_target(scd41_handle_t h, uint16_t ppm)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    return err != ESP_OK ? err : asc_target_error(map_error(h, scd4x_set_automatic_self_calibration_target(ppm)));
}

esp_err_t scd41_get_asc_target(scd41_handle_t h, uint16_t *ppm)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    if (err != ESP_OK || ppm == NULL) {
        return err != ESP_OK ? err : ESP_ERR_INVALID_ARG;
    }
    return asc_target_error(map_error(h, scd4x_get_automatic_self_calibration_target(ppm)));
}

esp_err_t scd41_set_asc_periods(scd41_handle_t h, uint16_t initial_h, uint16_t standard_h)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    if (err != ESP_OK) {
        return err;
    }
    if (!scd41_asc_period_valid(initial_h) || !scd41_asc_period_valid(standard_h)) {
        return ESP_ERR_INVALID_ARG;
    }
    err = map_error(h, scd4x_set_automatic_self_calibration_initial_period(initial_h));
    return err != ESP_OK ? err : map_error(h, scd4x_set_automatic_self_calibration_standard_period(standard_h));
}

esp_err_t scd41_get_asc_periods(scd41_handle_t h, uint16_t *initial_h, uint16_t *standard_h)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    if (err != ESP_OK || initial_h == NULL || standard_h == NULL) {
        return err != ESP_OK ? err : ESP_ERR_INVALID_ARG;
    }
    err = map_error(h, scd4x_get_automatic_self_calibration_initial_period(initial_h));
    return err != ESP_OK ? err : map_error(h, scd4x_get_automatic_self_calibration_standard_period(standard_h));
}

/* ---- calibrazione, EEPROM, reset ---- */

esp_err_t scd41_forced_recalibration(scd41_handle_t h, uint16_t target_ppm, int16_t *correction_ppm)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    if (err != ESP_OK) {
        return err;
    }
    uint16_t raw = 0;
    err = map_error(h, scd4x_perform_forced_recalibration(target_ppm, &raw));
    return err != ESP_OK ? err : scd41_frc_decode(raw, correction_ppm);
}

esp_err_t scd41_persist_settings(scd41_handle_t h)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    return err != ESP_OK ? err : map_error(h, scd4x_persist_settings());
}

esp_err_t scd41_reinit(scd41_handle_t h)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    return err != ESP_OK ? err : map_error(h, scd4x_reinit());
}

esp_err_t scd41_factory_reset(scd41_handle_t h)
{
    esp_err_t err = enter(h, SCD41_CMD_IDLE_ONLY);
    return err != ESP_OK ? err : map_error(h, scd4x_perform_factory_reset());
}

/* ---- power management ---- */

esp_err_t scd41_power_down(scd41_handle_t h)
{
    esp_err_t err = enter(h, SCD41_CMD_POWER_DOWN);
    return err != ESP_OK ? err : finish(h, SCD41_CMD_POWER_DOWN, scd4x_power_down());
}

esp_err_t scd41_wake_up(scd41_handle_t h)
{
    esp_err_t err = enter(h, SCD41_CMD_WAKE_UP);
    if (err != ESP_OK) {
        return err;
    }
    scd41_hal_expect_nack(true);      /* il sensore non conferma il wake_up: l'esito del driver e' ignorato */
    scd4x_wake_up();                  /* include l'attesa di 30 ms */
    scd41_hal_expect_nack(false);
    uint16_t words[3] = {0};
    err = map_error(h, scd4x_get_serial_number(words, 3));   /* verifica del risveglio */
    if (err == ESP_OK) {
        h->state = scd41_state_after(h->state, SCD41_CMD_WAKE_UP);
    }
    return err;
}

/* ---- statistiche ---- */

void scd41_get_stats(scd41_handle_t h, scd41_stats_t *stats)
{
    if (stats == NULL) {
        return;
    }
    scd41_hal_stats_t hs;
    scd41_hal_get_stats(&hs);
    stats->transactions = hs.transactions;
    stats->nack = hs.nack;
    stats->timeout = hs.timeout;
    stats->crc_errors = (h != NULL) ? h->crc_errors : 0;
}

void scd41_reset_stats(scd41_handle_t h)
{
    scd41_hal_reset_stats();
    if (h != NULL) {
        h->crc_errors = 0;
    }
}
