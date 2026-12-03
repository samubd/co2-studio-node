/* Gestione della rete: Wi-Fi STA, hostname, IP statico facoltativo, riconnessione con backoff, mDNS.
 * Dettagli: kb/firmware/wifi-e-provisioning.md */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Chiamata dal contesto degli eventi Wi-Fi/IP: up=true quando il nodo ottiene l'IP, up=false alla caduta di un
 * collegamento che era attivo (non a ogni tentativo fallito). */
typedef void (*netmgr_link_cb_t)(bool up, void *ctx);

/* Inizializza esp_netif, event loop e Wi-Fi, applica hostname e IP statico da `config`, avvia la STA e il primo
 * tentativo subito. Dopo ogni fallimento o caduta riprova col backoff (5, 10, 30, poi 60 s per sempre), con
 * l'evento `wifi: tentativo <n> fra <s> s`. mDNS parte all'ottenimento dell'IP. Idempotente (una sola volta). */
esp_err_t netmgr_start(netmgr_link_cb_t cb, void *ctx);

/* IP corrente in buf (>= 16 byte); false se non connesso (buf = ""). */
bool netmgr_get_ip(char *buf, size_t len);

/* RSSI dell'AP in dBm; false se non connesso. */
bool netmgr_get_rssi(int *dbm);

/* Quante volte il collegamento e' stato ripristinato dopo la prima connessione dall'avvio. */
uint32_t netmgr_reconnects(void);

/* Solo per i test (`debug wifi_drop`): disconnessione forzata. La riconnessione segue il backoff normale. */
esp_err_t netmgr_debug_drop(void);

#ifdef __cplusplus
}
#endif
