/* HAL finto per i test di scd41 sul PC: sostituisce il bus I2C, registra scritture, letture e attese in ordine
 * e risponde con i dati messi in coda (con CRC corretto, a meno che non si chieda il contrario). */
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum { FAKE_EV_WRITE, FAKE_EV_READ, FAKE_EV_SLEEP } fake_ev_kind_t;

typedef struct {
    fake_ev_kind_t kind;
    uint8_t  len;
    uint8_t  data[16];
    uint32_t usec;          /* solo FAKE_EV_SLEEP: attesa richiesta */
} fake_ev_t;

void fake_hal_reset(void);
/* Accoda la risposta alla prossima lettura: `n` word, ognuna seguita dal suo CRC. */
void fake_hal_queue_words(const uint16_t *words, int n);
/* Come sopra, ma il CRC dell'ultima word e' sbagliato. */
void fake_hal_queue_words_bad_crc(const uint16_t *words, int n);
/* Le scritture che iniziano con questo comando ricevono NACK (anche le letture di rimando non avvengono). */
void fake_hal_nack_command(uint16_t cmd);
int  fake_hal_event_count(void);
const fake_ev_t *fake_hal_event(int i);
/* Indice della prima scrittura col comando dato a partire da `from`, -1 se manca. */
int  fake_hal_find_write(uint16_t cmd, int from);
int  fake_hal_count_writes(uint16_t cmd);
