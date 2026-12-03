/* Logica pura della libreria scd41 (nessun accesso al bus): CRC, conversioni, macchina a stati.
 * Compilata anche sul PC (target linux) per i test unitari. Dettagli: kb/scd41/libreria-scd41.md */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- CRC-8 (polinomio 0x31, init 0xFF): scd41_crc8((uint8_t[]){0xBE, 0xEF}, 2) == 0x92 ---- */
uint8_t scd41_crc8(const uint8_t *data, uint16_t len);

/* ---- Conversioni (kb/scd41/conversioni.md) ---- */
float    scd41_raw_to_temperature(uint16_t raw);       /* -45 + 175 * raw / 65535 [C] */
float    scd41_raw_to_humidity(uint16_t raw);          /* 100 * raw / 65535 [%] */
bool     scd41_data_ready_from_raw(uint16_t raw);      /* (raw & 0x7FF) != 0 */
/* Offset di temperatura [C] <-> word del sensore (celsius * 65535 / 175). 0 <= celsius < 175, altrimenti ESP_ERR_INVALID_ARG. */
esp_err_t scd41_temp_offset_to_raw(float celsius, uint16_t *raw);
float    scd41_raw_to_temp_offset(uint16_t raw);
/* Pressione [Pa] <-> word (hPa). Validi 70000..120000 Pa, altrimenti ESP_ERR_INVALID_ARG. */
esp_err_t scd41_pressure_to_raw(uint32_t pascal, uint16_t *raw);
uint32_t scd41_raw_to_pressure(uint16_t raw);
/* Altitudine valida 0..3000 m. */
bool     scd41_altitude_valid(uint16_t meters);
/* Periodi ASC: ore, multipli di 4 (datasheet). */
bool     scd41_asc_period_valid(uint16_t hours);
/* Risposta della FRC: 0xFFFF -> ESP_FAIL (sensore non in misura prima del comando); altrimenti correzione = raw - 0x8000. */
esp_err_t scd41_frc_decode(uint16_t raw, int16_t *correction_ppm);
/* Numero seriale a 48 bit da 6 byte grezzi big endian (come li lascia scd4x_get_serial_number). */
uint64_t scd41_serial_from_bytes(const uint8_t bytes[6]);

/* Tick di FreeRTOS da attendere perche' passino ALMENO `usec`: arrotondamento per eccesso piu' un tick (il primo
 * tick puo' scadere subito). tick_us = durata di un tick (10000 con CONFIG_FREERTOS_HZ=100). */
uint32_t scd41_sleep_ticks(uint32_t usec, uint32_t tick_us);

/* ---- Macchina a stati ---- */
typedef enum {
    SCD41_STATE_IDLE = 0,
    SCD41_STATE_MEASURING,
    SCD41_STATE_POWER_DOWN,
} scd41_state_t;

typedef enum {
    SCD41_CMD_START = 0,         /* start periodic / low power */
    SCD41_CMD_STOP,
    SCD41_CMD_READ,
    SCD41_CMD_DATA_READY,
    SCD41_CMD_PRESSURE,          /* set/get ambient pressure: ammessi anche in misura */
    SCD41_CMD_IDLE_ONLY,         /* tutti gli altri: serial, variant, self test, set/get parametri, FRC, persist, reinit, factory reset, power down */
    SCD41_CMD_POWER_DOWN,
    SCD41_CMD_WAKE_UP,
} scd41_cmd_t;

/* ESP_OK se il comando e' ammesso nello stato, ESP_ERR_INVALID_STATE altrimenti. */
esp_err_t scd41_state_check(scd41_state_t state, scd41_cmd_t cmd);
/* Stato dopo che il comando e' riuscito. */
scd41_state_t scd41_state_after(scd41_state_t state, scd41_cmd_t cmd);
const char *scd41_state_name(scd41_state_t state);

#ifdef __cplusplus
}
#endif
