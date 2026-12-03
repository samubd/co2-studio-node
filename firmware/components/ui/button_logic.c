#include "button_logic.h"

#include <string.h>

void btn_logic_init(btn_logic_t *b)
{
    memset(b, 0, sizeof(*b));
}

btn_event_t btn_logic_update(btn_logic_t *b, bool pressed, int64_t t_ms)
{
    if (pressed == b->stable) {
        b->run = 0;   /* una lettura uguale allo stato accettato annulla il candidato (rimbalzo) */
    } else if (++b->run >= BTN_DEBOUNCE_READS) {
        b->run = 0;
        b->stable = pressed;
        if (pressed) {
            b->press_ms = t_ms;
            b->waiting = false;
            b->cancelled = false;
            return BTN_EV_NONE;
        }
        btn_event_t ev = BTN_EV_NONE;
        int64_t held = t_ms - b->press_ms;
        if (!b->cancelled && held >= BTN_WAIT_MS && held <= BTN_CANCEL_MS) {
            ev = BTN_EV_RESET;
        }
        b->waiting = false;
        b->cancelled = false;
        return ev;
    }

    if (b->stable && !b->cancelled) {
        int64_t held = t_ms - b->press_ms;
        if (held > BTN_CANCEL_MS) {
            b->cancelled = true;
            b->waiting = false;
            return BTN_EV_CANCELLED;
        }
        if (held >= BTN_WAIT_MS && !b->waiting) {
            b->waiting = true;
            return BTN_EV_WAIT_RESET;
        }
    }
    return BTN_EV_NONE;
}

bool btn_logic_waiting(const btn_logic_t *b)
{
    return b->waiting;
}
