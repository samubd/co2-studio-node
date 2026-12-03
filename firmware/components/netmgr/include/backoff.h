/* Backoff della riconnessione Wi-Fi (logica pura, testata sul PC). Dettagli: kb/firmware/wifi-e-provisioning.md */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BACKOFF_MAX_S 60u

/* Attesa in secondi prima del prossimo tentativo, dato il numero di fallimenti consecutivi:
 * 1 -> 5, 2 -> 10, 3 -> 30, 4 e oltre -> 60 (per sempre). 0 fallimenti -> 0 (subito). */
uint32_t backoff_delay_s(uint32_t failures);

#ifdef __cplusplus
}
#endif
