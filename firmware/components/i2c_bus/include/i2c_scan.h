/* Logica pura del bus I2C (testata sul PC): validazione della frequenza, scansione degli indirizzi,
 * formato delle righe di risposta. Nessuna dipendenza da IDF oltre a esp_err.h. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define I2C_FREQ_STANDARD_HZ  100000
#define I2C_FREQ_FAST_HZ      400000

/* Indirizzi a 7 bit non riservati (0x00..0x07 e 0x78..0x7F sono riservati). */
#define I2C_SCAN_ADDR_FIRST   0x08
#define I2C_SCAN_ADDR_LAST    0x77
#define I2C_SCAN_MAX          (I2C_SCAN_ADDR_LAST - I2C_SCAN_ADDR_FIRST + 1)

/* true se hz e' una frequenza ammessa (100000 o 400000). */
bool i2c_freq_valid(uint32_t hz);

/* Legge una frequenza decimale (solo cifre, niente segno, spazi o suffissi) e la valida.
 * true e *hz valorizzato se la stringa e' un numero ammesso; false altrimenti (*hz invariato). */
bool i2c_freq_parse(const char *s, uint32_t *hz);

typedef struct {
    uint8_t addrs[I2C_SCAN_MAX];
    size_t count;
} i2c_scan_result_t;

/* Probe di un indirizzo: ESP_OK = risponde, ESP_ERR_NOT_FOUND = nessuna risposta (NACK),
 * qualunque altro codice = errore del bus. */
typedef esp_err_t (*i2c_scan_probe_fn)(uint8_t addr, void *ctx);

/* Prova gli indirizzi 0x08..0x77 in ordine crescente. Si ferma al primo errore del bus (restituito:
 * `out` contiene gli indirizzi trovati fino a quel punto). ESP_OK a scansione completa. */
esp_err_t i2c_scan_run(i2c_scan_probe_fn probe, void *ctx, i2c_scan_result_t *out);

/* Scrive "addr=0x62" (due cifre esadecimali minuscole). Restituisce la lunghezza, 0 se buf e' troppo piccolo. */
size_t i2c_scan_format_addr(char *buf, size_t size, uint8_t addr);

#ifdef __cplusplus
}
#endif
