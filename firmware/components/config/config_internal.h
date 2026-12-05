/* Interfaccia fra config_store.c e config_cli.c (non pubblica). */
#pragma once

#include "config.h"

/* Imposta una chiave nella copia pending (tipo e range). */
bool config_store_set(const char *key, const char *value, const char **err);
void config_store_pending_get(node_config_t *out);
/* Validazione fra chiavi + NVS + scambio, tutto o niente. Su successo *changed = gruppi cambiati.
 * Su errore *err = motivo (validazione) e il valore restituito e' ESP_ERR_INVALID_ARG; altri errori = NVS. */
esp_err_t config_store_save(uint32_t *changed, const char **err);
void config_store_discard(void);
/* Cancella il namespace "cfg". */
esp_err_t config_store_erase(void);
/* Esegue gli hook di riavvio registrati (config_register_reboot_hook). */
void config_store_run_reboot_hooks(void);
