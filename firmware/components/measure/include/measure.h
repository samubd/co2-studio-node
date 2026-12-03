/* Task di misura: unico proprietario dell'SCD41. Ciclo di lettura, media del periodo, coda dei comandi (FRC,
 * pressione, factory reset), recupero I2C, watchdog. Dettagli: kb/firmware/misura.md */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "measure_avg.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Chiamata a ogni fine periodo con una media valida (non per i periodi vuoti), dal task di misura. */
typedef void (*measure_avg_cb_t)(const measure_avg_t *avg, void *ctx);

typedef enum { MEASURE_SENSOR_STARTING, MEASURE_SENSOR_OK, MEASURE_SENSOR_FAULT } measure_sensor_state_t;

/* Crea il task (priorita' 6, stack 4096), si iscrive ai cambi di configurazione (sensor, telemetry).
 * Dopo config_init(), evlog_init() e i2c_bus_init(). */
esp_err_t measure_start(void);

/* Fino a 4 callback. */
esp_err_t measure_register_avg_cb(measure_avg_cb_t cb, void *ctx);

/* Ultima media chiusa (valid=false se nessuna ancora). */
void measure_get_last_avg(measure_avg_t *out);

measure_sensor_state_t measure_sensor_state(void);

/* FRC bloccante: attende l'esito fino a timeout_ms. Il task la esegue quando la misura e' attiva da >= 3 min.
 * ESP_ERR_INVALID_ARG (target fuori 400..2000), ESP_ERR_INVALID_STATE (sensore in fault), ESP_ERR_NOT_FINISHED
 * (un'altra FRC e' in attesa), ESP_ERR_TIMEOUT, ESP_FAIL (FRC fallita). */
esp_err_t measure_frc(uint16_t target_ppm, int16_t *correction_ppm, uint32_t timeout_ms);

/* Pressione ambiente in hPa (700..1200), riapplicata dopo ogni reinizializzazione. */
esp_err_t measure_set_pressure(uint16_t hpa);

/* Factory reset del sensore (cancella la EEPROM del sensore!), poi reinizializzazione. */
esp_err_t measure_sensor_factory_reset(void);

/* Registra `sensor`, `sensor frc <ppm>`, `telemetry` e, con CONFIG_NODE_DEBUG_CMDS, `debug` (dopo cli_start()). */
esp_err_t measure_cli_register(void);

/* Estensione del comando `debug` per sottocomandi di altri moduli (es. `debug wifi_drop`, registrato da main):
 * ext(argc, argv) con argv[0] = "debug"; true = sottocomando riconosciuto ed eseguito (risposta OK). */
typedef bool (*measure_debug_ext_t)(int argc, char **argv);
void measure_cli_set_debug_ext(measure_debug_ext_t ext);

#ifdef __cplusplus
}
#endif
