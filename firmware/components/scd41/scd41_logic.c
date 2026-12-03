#include "scd41_logic.h"

#include "sensirion_i2c.h"

uint8_t scd41_crc8(const uint8_t *data, uint16_t len)
{
    return sensirion_i2c_generate_crc(data, len);   /* un'unica implementazione: quella del driver Sensirion */
}

float scd41_raw_to_temperature(uint16_t raw)
{
    return -45.0f + 175.0f * (float)raw / 65535.0f;
}

float scd41_raw_to_humidity(uint16_t raw)
{
    return 100.0f * (float)raw / 65535.0f;
}

bool scd41_data_ready_from_raw(uint16_t raw)
{
    return (raw & 0x07FFu) != 0;
}

esp_err_t scd41_temp_offset_to_raw(float celsius, uint16_t *raw)
{
    if (raw == NULL || !(celsius >= 0.0f) || !(celsius < 175.0f)) {   /* !(..) rifiuta anche NaN */
        return ESP_ERR_INVALID_ARG;
    }
    *raw = (uint16_t)(celsius * 65535.0f / 175.0f + 0.5f);
    return ESP_OK;
}

float scd41_raw_to_temp_offset(uint16_t raw)
{
    return 175.0f * (float)raw / 65535.0f;
}

esp_err_t scd41_pressure_to_raw(uint32_t pascal, uint16_t *raw)
{
    if (raw == NULL || pascal < 70000u || pascal > 120000u) {
        return ESP_ERR_INVALID_ARG;
    }
    *raw = (uint16_t)((pascal + 50u) / 100u);
    return ESP_OK;
}

uint32_t scd41_raw_to_pressure(uint16_t raw)
{
    return (uint32_t)raw * 100u;
}

bool scd41_altitude_valid(uint16_t meters)
{
    return meters <= 3000u;
}

bool scd41_asc_period_valid(uint16_t hours)
{
    return (hours % 4u) == 0u;
}

esp_err_t scd41_frc_decode(uint16_t raw, int16_t *correction_ppm)
{
    if (raw == 0xFFFFu) {
        return ESP_FAIL;
    }
    if (correction_ppm != NULL) {
        *correction_ppm = (int16_t)((int32_t)raw - 0x8000);
    }
    return ESP_OK;
}

uint64_t scd41_serial_from_bytes(const uint8_t bytes[6])
{
    uint64_t v = 0;
    for (int i = 0; i < 6; i++) {
        v = (v << 8) | bytes[i];
    }
    return v;
}

uint32_t scd41_sleep_ticks(uint32_t usec, uint32_t tick_us)
{
    return (usec + tick_us - 1u) / tick_us + 1u;
}

esp_err_t scd41_state_check(scd41_state_t state, scd41_cmd_t cmd)
{
    switch (state) {
    case SCD41_STATE_IDLE:
        return (cmd == SCD41_CMD_READ || cmd == SCD41_CMD_DATA_READY) ? ESP_ERR_INVALID_STATE : ESP_OK;
    case SCD41_STATE_MEASURING:
        switch (cmd) {
        case SCD41_CMD_READ:
        case SCD41_CMD_DATA_READY:
        case SCD41_CMD_STOP:
        case SCD41_CMD_PRESSURE:
            return ESP_OK;
        default:
            return ESP_ERR_INVALID_STATE;
        }
    case SCD41_STATE_POWER_DOWN:
        return (cmd == SCD41_CMD_WAKE_UP) ? ESP_OK : ESP_ERR_INVALID_STATE;
    }
    return ESP_ERR_INVALID_STATE;
}

scd41_state_t scd41_state_after(scd41_state_t state, scd41_cmd_t cmd)
{
    switch (cmd) {
    case SCD41_CMD_START:      return SCD41_STATE_MEASURING;
    case SCD41_CMD_STOP:       return SCD41_STATE_IDLE;
    case SCD41_CMD_POWER_DOWN: return SCD41_STATE_POWER_DOWN;
    case SCD41_CMD_WAKE_UP:    return SCD41_STATE_IDLE;
    default:                   return state;
    }
}

const char *scd41_state_name(scd41_state_t state)
{
    switch (state) {
    case SCD41_STATE_IDLE:       return "idle";
    case SCD41_STATE_MEASURING:  return "measuring";
    case SCD41_STATE_POWER_DOWN: return "power_down";
    }
    return "?";
}
