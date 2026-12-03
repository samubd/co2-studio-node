/* Ring buffer degli eventi: 50 voci {t_ms, testo <= 60}, la piu' vecchia si sovrascrive. Logica pura. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EVLOG_CAPACITY 50
#define EVLOG_TEXT_MAX 60

typedef struct {
    uint32_t t_ms;
    char text[EVLOG_TEXT_MAX + 1];
} evlog_entry_t;

typedef struct {
    evlog_entry_t entries[EVLOG_CAPACITY];
    size_t next;  /* indice della prossima scrittura */
    size_t count; /* voci valide, <= EVLOG_CAPACITY */
} evlog_ring_t;

void evlog_ring_init(evlog_ring_t *r);
/* Aggiunge una voce (testo troncato a EVLOG_TEXT_MAX, NULL = vuoto); a buffer pieno sovrascrive la piu' vecchia. */
void evlog_ring_push(evlog_ring_t *r, uint32_t t_ms, const char *text);
size_t evlog_ring_count(const evlog_ring_t *r);
/* i = 0 e' la voce piu' vecchia. false se i >= count o argomenti nulli. */
bool evlog_ring_get(const evlog_ring_t *r, size_t i, evlog_entry_t *out);

#ifdef __cplusplus
}
#endif
