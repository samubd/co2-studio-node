/* Bus I2C master del progetto (SDA GPIO33, SCL GPIO35) su driver/i2c_master.h.
 * Pensato per essere riusato dal driver dell'SCD41 (spec 001): handle del bus, aggiunta di device,
 * cambio di frequenza. Dettagli: kb/firmware/i2c.md */
#pragma once

#include <stdint.h>
#include "esp_err.h"
#include "driver/i2c_master.h"
#include "i2c_scan.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Crea il bus a 100 kHz sui pin di board_pins.h, con le pull-up interne attive (solo riserva: quelle vere sono
 * sul modulo del sensore). Idempotente. */
esp_err_t i2c_bus_init(void);

/* Handle del bus, NULL se i2c_bus_init() non e' stata chiamata. */
i2c_master_bus_handle_t i2c_bus_get_handle(void);

/* Frequenza corrente (Hz): 100000 o 400000. */
uint32_t i2c_bus_get_freq(void);

/* Imposta 100000 o 400000 (ESP_ERR_INVALID_ARG altrimenti). Nel driver IDF la frequenza e' una proprieta' del
 * device, non del bus: vale per i device aggiunti DOPO la chiamata (e per i2c_bus_probe_at_freq); gli handle gia'
 * creati mantengono la frequenza con cui sono nati. */
esp_err_t i2c_bus_set_freq(uint32_t hz);

/* Aggiunge un device a 7 bit alla frequenza corrente. Il chiamante lo rimuove con i2c_master_bus_rm_device(). */
esp_err_t i2c_bus_add_device(uint8_t addr, i2c_master_dev_handle_t *out);

/* Probe con i2c_master_probe(): ESP_OK, ESP_ERR_NOT_FOUND (NACK) o altro errore (ESP_ERR_TIMEOUT = bus bloccato).
 * ATTENZIONE: in IDF v6.1.1 la probe gira SEMPRE a 100 kHz, qualunque sia la frequenza impostata. */
esp_err_t i2c_bus_probe(uint8_t addr);

/* Come la probe (solo indirizzo + W, nessun dato, poi STOP) ma alla frequenza corrente, tramite un device
 * temporaneo. Stessi codici di ritorno (NACK -> ESP_ERR_NOT_FOUND). */
esp_err_t i2c_bus_probe_at_freq(uint8_t addr);

/* Libera il bus dopo un errore (i2c_master_bus_reset). */
esp_err_t i2c_bus_recover(void);

/* Registra il comando `i2c scan|freq` nella CLI (dopo cli_start()); inizializza il bus se serve. */
esp_err_t i2c_bus_cli_register(void);

#ifdef __cplusplus
}
#endif
