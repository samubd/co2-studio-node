/* Configurazione persistente del nodo (NVS) con copia "corrente" e "pending". Chiavi, CLI e blob NVS:
 * kb/firmware/configurazione-nvs.md. Schema e validazione (puri): config_schema.h */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "config_schema.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Calcola il device_id, apre NVS (namespace "cfg") e carica la configurazione; default se assente o di
 * versione diversa (con evento nel log). nvs_flash_init() va chiamata prima. */
esp_err_t config_init(void);

/* Copia della configurazione corrente (quella applicata, non la pending). */
void config_get(node_config_t *out);

/* "co2-" + ultimi 3 byte del MAC Wi-Fi STA in esadecimale minuscolo. Stringa statica. */
const char *config_device_id(void);

/* true se wifi.ssid non e' vuoto. */
bool config_is_provisioned(void);

/* Callback chiamate dopo un `save` riuscito con la maschera dei gruppi cambiati (CFG_GROUP_*), nel contesto
 * del chiamante di save (task CLI), fuori dal mutex. Fino a 4. */
typedef void (*config_change_cb_t)(uint32_t changed_groups, void *ctx);
esp_err_t config_register_change_cb(config_change_cb_t cb, void *ctx);

/* Sostituisce la copia pending con *c e la salva (stesso percorso di `config save`: validazione, NVS, callback di
 * cambio). Le modifiche pending non ancora salvate da USB vanno perse. ESP_ERR_INVALID_ARG con *err = motivo se la
 * configurazione non e' coerente, altro errore se la scrittura NVS fallisce. *changed = gruppi cambiati (CFG_GROUP_*). */
esp_err_t config_save_config(const node_config_t *c, uint32_t *changed, const char **err);

/* Hook chiamati da config_reset_and_reboot() prima del riavvio (dopo la cancellazione NVS), nel contesto del
 * chiamante (CLI o task del pulsante). Servono a ripulire cio' che sta fuori dalla NVS (retained MQTT, REQ-003-11);
 * possono bloccare per pochi secondi. Fino a 2. */
typedef void (*config_reboot_hook_t)(void);
esp_err_t config_register_reboot_hook(config_reboot_hook_t hook);

/* Cancella il namespace di configurazione in NVS e riavvia dopo ~200 ms (evento `config: reset, riavvio`). Stessa
 * funzione di `config reset --confirm` e del pulsante BOOT. ESP_ERR_INVALID_STATE se il timer
 * del riavvio non parte, altro errore se la cancellazione NVS fallisce. */
esp_err_t config_reset_and_reboot(void);

/* Registra `config get|set|setx|save|discard|reset` (dopo cli_start()). */
esp_err_t config_cli_register(void);

#ifdef __cplusplus
}
#endif
