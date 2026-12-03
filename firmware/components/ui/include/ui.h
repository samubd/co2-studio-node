/* Interfaccia utente: pulsante BOOT (reset della configurazione) e LED di stato, in un task da 20 ms.
 * Dettagli: kb/firmware/led-e-pulsante.md */
#pragma once

#include "esp_err.h"
#include "led_pattern.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Configura pulsante e LED e crea il task `ui` (priorita' 4). Dopo config_init(), evlog_init() e
 * measure_start() (lo stato del sensore dice se il LED segnala il fault). */
esp_err_t ui_start(void);

/* Stato del nodo per il pattern del LED. Chiamabile da qualunque task. */
void ui_set_state(led_state_t state);

#ifdef __cplusplus
}
#endif
