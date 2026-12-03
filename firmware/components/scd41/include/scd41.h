/* Libreria SCD41 (Sensirion): API di alto livello sopra il driver embedded-i2c-scd4x v1.2.0 e un HAL su i2c_bus.
 * Stato del sensore tracciato, prima lettura scartata, errori esp_err_t, statistiche.
 * Single shot escluso (backlog B-01). NON thread-safe: il driver Sensirion usa buffer e indirizzo statici,
 * quindi c'e' una sola istanza e le chiamate vanno serializzate dal chiamante.
 * Documentazione: kb/scd41/libreria-scd41.md */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "scd41_logic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct scd41 *scd41_handle_t;

typedef struct {
    uint8_t address;          /* indirizzo I2C a 7 bit; 0 = 0x62 */
} scd41_config_t;

typedef enum {
    SCD41_MODE_PERIODIC = 0,  /* una misura ogni 5 s */
    SCD41_MODE_LOW_POWER,     /* una misura ogni 30 s */
} scd41_mode_t;

typedef struct {
    uint16_t co2_ppm;
    float    temperature_c;
    float    humidity_pct;
    bool     discarded;       /* true: prima lettura dopo uno start, da non usare */
} scd41_measurement_t;

typedef struct {
    uint32_t transactions;
    uint32_t nack;
    uint32_t timeout;
    uint32_t crc_errors;
} scd41_stats_t;

/* Corrispondenza degli errori: ESP_ERR_INVALID_STATE (comando non ammesso nello stato), ESP_ERR_INVALID_ARG,
 * ESP_ERR_TIMEOUT (bus), ESP_ERR_INVALID_RESPONSE (NACK), ESP_ERR_INVALID_CRC, ESP_FAIL (altro errore di bus o
 * FRC fallita), ESP_ERR_NOT_SUPPORTED (solo ASC target, se il sensore risponde NACK). */

/* Apre il device (HAL), poi stop_periodic_measurement + 500 ms: stato = idle. cfg puo' essere NULL.
 * Se lo stop riceve NACK (sensore in power down) prova wake_up e ripete lo stop una volta. */
esp_err_t scd41_init(const scd41_config_t *cfg, scd41_handle_t *out);
scd41_state_t scd41_get_state(scd41_handle_t h);

/* Solo idle */
esp_err_t scd41_get_serial(scd41_handle_t h, uint64_t *serial);
esp_err_t scd41_get_variant(scd41_handle_t h, uint16_t *variant);   /* word grezza; 0x1xxx = SCD41 */
esp_err_t scd41_self_test(scd41_handle_t h, uint16_t *result);      /* ~10 s; 0 = ok */
esp_err_t scd41_start(scd41_handle_t h, scd41_mode_t mode);         /* idle -> misura */

/* Misura (e stop anche in idle) */
esp_err_t scd41_stop(scd41_handle_t h);                             /* + 500 ms; stato = idle */
esp_err_t scd41_data_ready(scd41_handle_t h, bool *ready);
esp_err_t scd41_read(scd41_handle_t h, scd41_measurement_t *m);

/* Parametri in RAM: solo idle (pressione anche in misura) */
esp_err_t scd41_set_temperature_offset(scd41_handle_t h, float celsius);
esp_err_t scd41_get_temperature_offset(scd41_handle_t h, float *celsius);
esp_err_t scd41_set_altitude(scd41_handle_t h, uint16_t meters);
esp_err_t scd41_get_altitude(scd41_handle_t h, uint16_t *meters);
esp_err_t scd41_set_ambient_pressure(scd41_handle_t h, uint32_t pascal);
esp_err_t scd41_get_ambient_pressure(scd41_handle_t h, uint32_t *pascal);
esp_err_t scd41_set_asc_enabled(scd41_handle_t h, bool enabled);
esp_err_t scd41_get_asc_enabled(scd41_handle_t h, bool *enabled);
esp_err_t scd41_set_asc_target(scd41_handle_t h, uint16_t ppm);     /* ESP_ERR_NOT_SUPPORTED se NACK */
esp_err_t scd41_get_asc_target(scd41_handle_t h, uint16_t *ppm);
esp_err_t scd41_set_asc_periods(scd41_handle_t h, uint16_t initial_h, uint16_t standard_h);   /* multipli di 4 h */
esp_err_t scd41_get_asc_periods(scd41_handle_t h, uint16_t *initial_h, uint16_t *standard_h);

/* Solo idle. FRC: 0xFFFF dal sensore -> ESP_FAIL. Il chiamante deve aver misurato >= 3 min e fatto stop (+500 ms). */
esp_err_t scd41_forced_recalibration(scd41_handle_t h, uint16_t target_ppm, int16_t *correction_ppm);
esp_err_t scd41_persist_settings(scd41_handle_t h);                 /* scrive l'EEPROM, + 800 ms */
esp_err_t scd41_reinit(scd41_handle_t h);                           /* + 30 ms */
esp_err_t scd41_factory_reset(scd41_handle_t h);                    /* + 1200 ms */

/* Power management. power_down: solo idle. wake_up: da power down (o idle); ACK ignorato, + 30 ms, poi
 * verifica leggendo il seriale (ESP_ERR_INVALID_RESPONSE o simili se il sensore non risponde). */
esp_err_t scd41_power_down(scd41_handle_t h);
esp_err_t scd41_wake_up(scd41_handle_t h);

void scd41_get_stats(scd41_handle_t h, scd41_stats_t *stats);
void scd41_reset_stats(scd41_handle_t h);

#ifdef __cplusplus
}
#endif
