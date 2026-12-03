/* Estensioni nostre del HAL del driver Sensirion (sensirion_i2c_hal.h): apertura del device e statistiche.
 * Implementate da sensirion_i2c_hal.c (su board) o da un HAL finto (test sul PC). */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Codice di errore del HAL (oltre a quelli di sensirion_i2c.h: 2 = errore di bus, 3 = NACK): timeout del bus. */
#define SCD41_HAL_ERR_TIMEOUT 5

typedef struct {
    uint32_t transactions;   /* chiamate a sensirion_i2c_hal_read / _write */
    uint32_t nack;           /* indirizzo o dati non confermati dal sensore */
    uint32_t timeout;        /* timeout del bus */
} scd41_hal_stats_t;

/* Aggiunge il device (a 100 kHz) al bus i2c_bus, inizializzandolo se serve. Idempotente. */
esp_err_t scd41_hal_open(uint8_t address);
void      scd41_hal_close(void);
void      scd41_hal_get_stats(scd41_hal_stats_t *stats);
void      scd41_hal_reset_stats(void);
/* Con true un NACK in scrittura non viene contato (il wake_up non riceve ACK per datasheet). */
void      scd41_hal_expect_nack(bool expect);

#ifdef __cplusplus
}
#endif
