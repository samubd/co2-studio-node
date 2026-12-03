/* Ring buffer degli eventi (puro): sovrascrive la voce piu' vecchia a buffer pieno. */
#include "evlog_ring.h"

#include <string.h>

void evlog_ring_init(evlog_ring_t *r)
{
    memset(r, 0, sizeof(*r));
}

void evlog_ring_push(evlog_ring_t *r, uint32_t t_ms, const char *text)
{
    evlog_entry_t *e = &r->entries[r->next];
    e->t_ms = t_ms;
    memset(e->text, 0, sizeof(e->text));
    if (text != NULL) {
        size_t n = strlen(text);
        if (n > EVLOG_TEXT_MAX) {
            n = EVLOG_TEXT_MAX;
        }
        memcpy(e->text, text, n);
    }
    r->next = (r->next + 1) % EVLOG_CAPACITY;
    if (r->count < EVLOG_CAPACITY) {
        r->count++;
    }
}

size_t evlog_ring_count(const evlog_ring_t *r)
{
    return r != NULL ? r->count : 0;
}

bool evlog_ring_get(const evlog_ring_t *r, size_t i, evlog_entry_t *out)
{
    if (r == NULL || out == NULL || i >= r->count) {
        return false;
    }
    /* la piu' vecchia sta a next - count (modulo capacita') */
    size_t idx = (r->next + EVLOG_CAPACITY - r->count + i) % EVLOG_CAPACITY;
    *out = r->entries[idx];
    return true;
}
