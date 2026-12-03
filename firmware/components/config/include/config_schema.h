/* Schema della configurazione: struct, tabella delle chiavi, validazione, formattazione, diff per gruppi.
 * Logica pura (nessuna dipendenza da IDF): compilata anche sul PC. Chiavi: kb/firmware/configurazione-nvs.md */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { CFG_MODE_PERIODIC = 0, CFG_MODE_LOW_POWER = 1 } cfg_measure_mode_t;

typedef struct {
    char wifi_ssid[33], wifi_password[65];
    char net_hostname[33], net_ip[16], net_netmask[16], net_gateway[16], net_dns[16];
    char mqtt_host[65];
    uint16_t mqtt_port;
    char mqtt_username[33], mqtt_password[65], mqtt_base_topic[65];
    cfg_measure_mode_t measure_mode;
    float temp_offset_c;
    uint16_t altitude_m;
    bool asc_enabled;
    uint16_t asc_target_ppm, asc_initial_period_h, asc_standard_period_h, publish_interval_s;
    bool ha_discovery;
} node_config_t;

#define CFG_GROUP_SENSOR    0x01u /* sensor.* */
#define CFG_GROUP_TELEMETRY 0x02u /* telemetry.* */
#define CFG_GROUP_NETWORK   0x04u /* wifi.*, net.*, mqtt.* */
#define CFG_GROUP_HA        0x08u /* ha.* */

/* Valori di default; device_id (es. "co2-a1b2c3") da' hostname e base topic. */
void cfg_schema_defaults(node_config_t *c, const char *device_id);

/* Imposta una chiave dal testo, validando tipo e range. In caso di errore c non cambia e *err (se non NULL)
 * punta a un motivo breve senza spazi: unknown_key, invalid_value, out_of_range, too_long. */
bool cfg_schema_set(node_config_t *c, const char *key, const char *value, const char **err);

/* Vincoli fra chiavi (IP statico completo, intervallo di pubblicazione multiplo di 30 o 5, campi obbligatori). */
bool cfg_schema_validate(const node_config_t *c, const char **err);

/* Scrive il valore della chiave in buf (come snprintf: restituisce la lunghezza completa, buf troncato se
 * piccolo); <0 se la chiave e' ignota. Con mask_secrets i segreti non vuoti escono come "***". */
int cfg_schema_format(const node_config_t *c, const char *key, char *buf, size_t n, bool mask_secrets);

size_t cfg_schema_key_count(void);
const char *cfg_schema_key_name(size_t i); /* NULL fuori range */

/* Maschera dei gruppi (CFG_GROUP_*) con almeno una chiave diversa fra a e b. */
uint32_t cfg_schema_diff_groups(const node_config_t *a, const node_config_t *b);

/* Elenco dei gruppi separati da virgola ("sensor,network"), "none" se la maschera e' 0. */
int cfg_schema_groups_str(uint32_t groups, char *buf, size_t n);

#ifdef __cplusplus
}
#endif
