/* Accesso interno al ring (con mutex) per il comando CLI. */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "evlog_ring.h"

size_t evlog_priv_count(void);
bool evlog_priv_get(size_t i, evlog_entry_t *out);
void evlog_priv_clear(void);
