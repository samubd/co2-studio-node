/* Temporizzazione del pulsante BOOT con debounce (logica pura, testata sul PC).
 * Ingresso: lettura (premuto si'/no) e t_ms a ogni tick (20 ms). Una variazione e' accettata dopo
 * BTN_DEBOUNCE_READS letture uguali consecutive; la durata e' misurata fra le due variazioni accettate.
 * Dettagli: kb/firmware/led-e-pulsante.md */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BTN_DEBOUNCE_READS 3
#define BTN_WAIT_MS        5000   /* da qui: attesa reset */
#define BTN_CANCEL_MS      15000  /* oltre: annullato */

typedef enum {
    BTN_EV_NONE = 0,
    BTN_EV_WAIT_RESET,  /* premuto da >= 5 s: il LED lampeggia veloce */
    BTN_EV_CANCELLED,   /* premuto da > 15 s: annullato */
    BTN_EV_RESET,       /* rilasciato fra 5 e 15 s: cancellare la configurazione */
} btn_event_t;

typedef struct {
    bool stable;        /* stato accettato (true = premuto) */
    uint8_t run;        /* letture consecutive diverse dallo stato accettato */
    int64_t press_ms;   /* t_ms dell'accettazione della pressione */
    bool waiting;       /* attesa reset segnalata e non annullata */
    bool cancelled;
} btn_logic_t;

void btn_logic_init(btn_logic_t *b);

/* Una lettura. Restituisce l'evento che scatta in questo tick (al piu' uno). */
btn_event_t btn_logic_update(btn_logic_t *b, bool pressed, int64_t t_ms);

/* true fra l'evento WAIT_RESET e il rilascio o l'annullamento (il LED lampeggia veloce). */
bool btn_logic_waiting(const btn_logic_t *b);

#ifdef __cplusplus
}
#endif
