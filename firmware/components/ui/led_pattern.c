#include "led_pattern.h"

/* `n` lampi da LED_FLASH_MS con passo LED_FLASH_STEP_MS all'inizio di un periodo di 2 s. */
#define LED_FLASH_MS      100u
#define LED_FLASH_STEP_MS 250u
#define LED_GROUP_MS      2000u

static bool flashes(uint32_t t_ms, unsigned n)
{
    uint32_t p = t_ms % LED_GROUP_MS;
    for (unsigned i = 0; i < n; i++) {
        uint32_t start = i * LED_FLASH_STEP_MS;
        if (p >= start && p < start + LED_FLASH_MS) {
            return true;
        }
    }
    return false;
}

bool led_pattern_level(const led_cond_t *c, uint32_t t_ms)
{
    if (c->reset_pending) {
        return (t_ms % 100u) < 50u;   /* 10 Hz */
    }
    if (c->sensor_fault) {
        return flashes(t_ms, 3);
    }
    switch (c->state) {
    case LED_STATE_UNPROVISIONED:
        return flashes(t_ms, 2);
    case LED_STATE_WIFI_CONNECTING:
        return (t_ms % 1000u) < 500u;   /* 1 Hz, 500/500 */
    case LED_STATE_RUNNING:
        return (t_ms % 10000u) < 50u;   /* lampo di 50 ms ogni 10 s */
    case LED_STATE_INIT:
    default:
        return false;
    }
}
