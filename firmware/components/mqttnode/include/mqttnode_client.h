/* Client MQTT del nodo (solo board): connessione con backoff, LWT, telemetria, set, config, comandi cmd, discovery,
 * pulizia dei retained. Task di lavoro dedicato: il task di esp-mqtt non esegue mai azioni lunghe (FRC).
 * Dettagli: kb/firmware/mqtt-telemetria.md, mqtt-comandi.md, home-assistant-discovery.md */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Crea coda e task di lavoro, si iscrive a media del periodo, cambi di configurazione e hook di riavvio.
 * Non si connette: lo fa mqttnode_link(true). Dopo config_init(), evlog_init() e measure_start(). */
esp_err_t mqttnode_start(void);

/* Stato del Wi-Fi/IP (da netmgr, vale RUNNING): up=true avvia il client (se mqtt.host non e' vuoto), up=false lo
 * ferma. Non blocca: accoda il lavoro. */
void mqttnode_link(bool up);

/* "disabled", "connecting" o "connected" (campo `mqtt=` di `status`). */
const char *mqttnode_state_name(void);

/* Connessioni ripristinate dopo la prima dall'avvio (campo `mqtt_reconnects=`). */
uint32_t mqttnode_reconnects(void);

/* Da chiamare prima del riavvio dovuto a un cambio dei parametri di rete: se mqtt.base_topic e' cambiato e il
 * client e' connesso, cancella status e discovery col vecchio topic (max 3 s) e si disconnette in modo pulito. */
void mqttnode_on_network_change(void);

#ifdef __cplusplus
}
#endif
