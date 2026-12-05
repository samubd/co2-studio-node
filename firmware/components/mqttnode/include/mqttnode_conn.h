/* Macchina a stati della connessione MQTT (logica pura, testata sul PC): stato, contatori e ritardo di
 * riconnessione col backoff di netmgr (5, 10, 30, poi 60 s). Nessuna dipendenza da esp-mqtt o FreeRTOS.
 * Uso e topic: kb/firmware/mqtt-telemetria.md */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { MQTTNODE_ST_DISABLED = 0, MQTTNODE_ST_CONNECTING, MQTTNODE_ST_CONNECTED } mqttnode_state_t;

typedef struct {
    mqttnode_state_t state;
    uint32_t failures;   /* fallimenti consecutivi dall'ultima connessione riuscita */
    uint32_t reconnects; /* connessioni riuscite dopo la prima dall'avvio */
    bool ever_connected;
} mqttnode_conn_t;

void mqttnode_conn_init(mqttnode_conn_t *c); /* DISABLED, contatori a zero */
void mqttnode_conn_begin(mqttnode_conn_t *c); /* link su e client avviato: CONNECTING, fallimenti a zero */
void mqttnode_conn_stop(mqttnode_conn_t *c);  /* link giu' o MQTT spento: DISABLED */

/* Connessione riuscita. true se e' la prima dall'avvio (serve a pubblicare `config` una volta sola). */
bool mqttnode_conn_on_connected(mqttnode_conn_t *c);

/* Connessione caduta o tentativo fallito: torna in CONNECTING, conta il fallimento e restituisce l'attesa in
 * secondi prima del prossimo tentativo (backoff_delay_s); *attempt = numero del prossimo tentativo (1 = primo
 * dopo il primo fallimento). Con stato DISABLED non fa nulla e restituisce 0 (nessun tentativo da programmare). */
uint32_t mqttnode_conn_on_lost(mqttnode_conn_t *c, uint32_t *attempt);

/* Decisione "pubblica o scarta": la telemetria si pubblica solo da CONNECTED. */
bool mqttnode_conn_can_publish(const mqttnode_conn_t *c);

const char *mqttnode_conn_state_name(mqttnode_state_t s); /* disabled, connecting, connected */

#ifdef __cplusplus
}
#endif
