/* mqttnode, parte pura: topic, validazione di `set`, JSON in uscita, parsing dei payload dei comandi.
 * Nessuna dipendenza da esp-mqtt, FreeRTOS o NVS: compilata anche sul PC. Topic, mappa di `set` e codici d'errore:
 * kb/firmware/mqtt-configurazione.md */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "config_schema.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------------------------------- limiti */

#define MQTTNODE_TOPIC_MAX        128 /* buffer consigliato per un topic (NUL compreso) */
#define MQTTNODE_DEVICE_ID_MAX    32  /* lunghezza massima di device_id (senza NUL) */
#define MQTTNODE_OTA_URL_MAX      255 /* lunghezza massima dell'URL dell'OTA (senza NUL) */
#define MQTTNODE_PAYLOAD_MAX      1024 /* payload in ingresso oltre questa lunghezza: errore too_long */
#define MQTTNODE_JSON_MAX         512 /* buffer consigliato per telemetria, config e risultati */
#define MQTTNODE_DISCOVERY_MAX    768 /* buffer consigliato per un payload di discovery */

/* Profondita' massima di annidamento ([ e {) ammessa nei payload in ingresso: i nostri sono oggetti piatti. Oltre,
 * invalid_json senza chiamare cJSON (la ricorsione di cJSON farebbe esplodere lo stack del task MQTT). */
#define MQTTNODE_JSON_MAX_DEPTH 4

/* true se la profondita' di [ e { fuori dalle stringhe (con \" e \) non supera MQTTNODE_JSON_MAX_DEPTH. */
bool mqttnode_json_depth_ok(const char *payload, size_t len);

/* ---------------------------------------------------------------------------------------- topic */

typedef enum {
    MQTTNODE_CMD_UNKNOWN = 0,
    MQTTNODE_CMD_SET,
    MQTTNODE_CMD_AMBIENT_PRESSURE,
    MQTTNODE_CMD_FRC,
    MQTTNODE_CMD_REBOOT,
    MQTTNODE_CMD_OTA,
    MQTTNODE_CMD_SENSOR_FACTORY_RESET,
    MQTTNODE_CMD_GET_CONFIG,
} mqttnode_cmd_t;

typedef enum { MQTTNODE_SENSOR_CO2 = 0, MQTTNODE_SENSOR_TEMPERATURE, MQTTNODE_SENSOR_HUMIDITY, MQTTNODE_SENSOR_COUNT } mqttnode_sensor_t;

/* Costruiscono il topic in buf. Restituiscono la lunghezza (senza NUL), oppure -1 se buf e' troppo piccolo,
 * base/device_id e' vuoto o troppo lungo (base oltre 64 caratteri, device_id oltre MQTTNODE_DEVICE_ID_MAX) o il comando
 * non ha un topic. In caso di errore buf (se n > 0) e' una stringa vuota: nessun overflow, nessun topic parziale. */
int mqttnode_topic_status(char *buf, size_t n, const char *base);
int mqttnode_topic_telemetry(char *buf, size_t n, const char *base);
int mqttnode_topic_config(char *buf, size_t n, const char *base);
int mqttnode_topic_set(char *buf, size_t n, const char *base);
int mqttnode_topic_set_result(char *buf, size_t n, const char *base);
int mqttnode_topic_cmd(char *buf, size_t n, const char *base, mqttnode_cmd_t cmd);        /* <base>/cmd/<nome> (SET: <base>/set) */
int mqttnode_topic_cmd_result(char *buf, size_t n, const char *base, mqttnode_cmd_t cmd); /* <base>/cmd/<nome>/result (SET: <base>/set/result) */
int mqttnode_topic_discovery(char *buf, size_t n, const char *device_id, mqttnode_sensor_t sensor);

/* Nome del comando ("frc", "ota", ...; "set" per SET), NULL per UNKNOWN. Nome del sensore: "co2", "temperature", "humidity". */
const char *mqttnode_cmd_name(mqttnode_cmd_t cmd);
const char *mqttnode_sensor_name(mqttnode_sensor_t sensor);

/* Riconosce un topic in ingresso (non NUL-terminato, come in esp-mqtt). Solo i topic di ingresso sono comandi:
 * `<base>/set`, `<base>/cmd/<nome>`; `set/result`, `cmd/<nome>/result` e tutto il resto sono UNKNOWN. */
mqttnode_cmd_t mqttnode_topic_classify(const char *base, const char *topic, size_t topic_len);

/* Decisione sui messaggi in ingresso gia' riconosciuti come comando (set o comandi cmd): i retained non si eseguono mai
 * (un `reboot` retained riavvierebbe il nodo a ogni connessione). Un retained non vuoto si ignora e il suo topic si
 * cancella (payload vuoto retained); un retained vuoto e' la cancellazione stessa e si ignora in silenzio (niente eco).
 * Un messaggio non retained, anche vuoto (reboot, get_config), si esegue. */
typedef enum { MQTTNODE_IN_EXECUTE = 0, MQTTNODE_IN_IGNORE_CLEAR, MQTTNODE_IN_IGNORE_SILENT } mqttnode_in_action_t;
mqttnode_in_action_t mqttnode_incoming_action(bool retain, size_t payload_len);

/* ---------------------------------------------------------------------------------------- set */

/* Codici d'errore stabili (senza spazi) restituiti in *err e in {"ok":false,"error":"..."}:
 *   invalid_json          payload non e' JSON valido (o vuoto)
 *   too_long              payload oltre MQTTNODE_PAYLOAD_MAX byte
 *   not_an_object         il JSON non e' un oggetto
 *   empty                 oggetto senza chiavi
 *   network_key_forbidden chiave wifi.*, net.*, mqtt.*: solo da USB
 *   unknown_key           chiave non ammessa
 *   invalid_type          tipo JSON sbagliato (stringa al posto di numero, bool al posto di numero, ...)
 *   invalid_value, out_of_range, too_long    da cfg_schema_set
 *   interval_not_multiple_of_30, interval_not_multiple_of_5, ...    da cfg_schema_validate */

/* Applica il JSON di `set` a una copia di cur. Tutto o niente: true solo se ogni chiave e' valida e la configurazione
 * risultante e' coerente; allora *out e' la nuova configurazione e *changed_groups i gruppi cambiati (CFG_GROUP_*, 0 se
 * nulla e' cambiato), pronti per il `save` della parte su board. Con false *out e *changed_groups non cambiano.
 * Chiavi ammesse: measure_mode, temp_offset_c, altitude_m, asc_enabled, asc_target_ppm, publish_interval_s, ha_discovery. */
bool mqttnode_set_apply(const node_config_t *cur, const char *json, size_t len, node_config_t *out,
                        uint32_t *changed_groups, const char **err);

/* ---------------------------------------------------------------------------------------- JSON in uscita */

typedef struct {
    float co2_ppm, temperature_c, humidity_rh;
    uint16_t samples;
    int rssi_dbm;
    uint32_t uptime_s;
} mqttnode_telemetry_t;

/* Tutte scrivono un testo JSON NUL-terminato in buf e restituiscono la lunghezza, oppure -1 se non ci sta (buf vuoto). */
int mqttnode_json_telemetry(char *buf, size_t n, const mqttnode_telemetry_t *t);
/* Configurazione senza segreti: device_id, hostname, base_topic e le chiavi di `set`, piu' i periodi ASC (sola lettura).
 * Esclusi wifi.ssid, wifi.password, mqtt.host, mqtt.username, mqtt.password e l'IP statico. */
int mqttnode_json_config(char *buf, size_t n, const node_config_t *c, const char *device_id);
int mqttnode_json_ok(char *buf, size_t n);                                                   /* {"ok":true} */
int mqttnode_json_ok_int(char *buf, size_t n, const char *key, int value);                   /* {"ok":true,"<key>":<n>} */
int mqttnode_json_ok_str(char *buf, size_t n, const char *key, const char *value);           /* {"ok":true,"<key>":"<s>"} */
int mqttnode_json_error(char *buf, size_t n, const char *error);                             /* {"ok":false,"error":"<e>"} */
/* Payload di discovery di Home Assistant per un sensore; fw_version finisce in device.sw_version. */
int mqttnode_json_discovery(char *buf, size_t n, mqttnode_sensor_t sensor, const char *base, const char *device_id,
                            const char *fw_version);

/* ---------------------------------------------------------------------------------------- payload dei comandi */

/* Solo validazione, nessuna azione. Errori (in *err): invalid_json, not_an_object, missing_field, invalid_type,
 * out_of_range, confirm_required, invalid_url, too_long. */
bool mqttnode_parse_ambient_pressure(const char *payload, size_t len, uint16_t *hpa, const char **err); /* numero 700-1200, arrotondato */
bool mqttnode_parse_frc(const char *payload, size_t len, uint16_t *target_ppm, const char **err);       /* {"target_ppm":400..2000} */
bool mqttnode_parse_sensor_factory_reset(const char *payload, size_t len, const char **err);            /* {"confirm":true} */
bool mqttnode_parse_ota(const char *payload, size_t len, char *url, size_t url_n, const char **err);    /* {"url":"http(s)://..."}; url_n >= MQTTNODE_OTA_URL_MAX+1 */

#ifdef __cplusplus
}
#endif
