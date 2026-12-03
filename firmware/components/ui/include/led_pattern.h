/* Pattern del LED di stato (logica pura, testata sul PC): livello del LED dato t_ms e condizione.
 * Tabella e priorita': specs/002-nodo-base/design.md, "LED (GPIO15)". */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LED_STATE_INIT = 0,        /* spento */
    LED_STATE_UNPROVISIONED,
    LED_STATE_WIFI_CONNECTING,
    LED_STATE_RUNNING,
} led_state_t;

typedef struct {
    bool reset_pending;   /* BOOT premuto da >= 5 s */
    bool sensor_fault;
    led_state_t state;
} led_cond_t;

/* true = LED acceso al tempo t_ms. Priorita': reset in attesa (10 Hz), sensore in fault (3 lampi ogni 2 s),
 * UNPROVISIONED (2 lampi ogni 2 s), WIFI_CONNECTING (1 Hz 500/500), RUNNING (lampo di 50 ms ogni 10 s). */
bool led_pattern_level(const led_cond_t *c, uint32_t t_ms);

#ifdef __cplusplus
}
#endif
