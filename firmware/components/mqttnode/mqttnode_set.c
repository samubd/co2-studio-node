/* `set`: JSON -> modifiche tutto o niente su una copia della configurazione (puro). Mappa delle chiavi: D4. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mqttnode.h"
#include "mqttnode_priv.h"

typedef enum { T_NUM, T_BOOL, T_MODE } jtype_t;

typedef struct {
    const char *json_key;
    const char *cfg_key;
    jtype_t type;
} setkey_t;

static const setkey_t s_keys[] = {
    { "measure_mode", "sensor.measure_mode", T_MODE },
    { "temp_offset_c", "sensor.temp_offset_c", T_NUM },
    { "altitude_m", "sensor.altitude_m", T_NUM },
    { "asc_enabled", "sensor.asc_enabled", T_BOOL },
    { "asc_target_ppm", "sensor.asc_target_ppm", T_NUM },
    { "publish_interval_s", "telemetry.publish_interval_s", T_NUM },
    { "ha_discovery", "ha.discovery", T_BOOL },
};

static bool is_network_key(const char *k)
{
    return strncmp(k, "wifi.", 5) == 0 || strncmp(k, "net.", 4) == 0 || strncmp(k, "mqtt.", 5) == 0;
}

bool mqttnode_set_apply(const node_config_t *cur, const char *json, size_t len, node_config_t *out,
                        uint32_t *changed_groups, const char **err)
{
    cJSON *root = mqttnode_parse_payload(json, len, err);
    if (root == NULL) {
        return false;
    }
    bool ok = false;
    if (!cJSON_IsObject(root)) {
        mqttnode_set_err(err, "not_an_object");
        goto done;
    }
    if (root->child == NULL) {
        mqttnode_set_err(err, "empty");
        goto done;
    }

    node_config_t tmp = *cur;
    for (const cJSON *it = root->child; it != NULL; it = it->next) {
        const char *key = it->string != NULL ? it->string : "";
        const setkey_t *k = NULL;
        for (size_t i = 0; i < sizeof(s_keys) / sizeof(s_keys[0]); i++) {
            if (strcmp(s_keys[i].json_key, key) == 0) {
                k = &s_keys[i];
                break;
            }
        }
        if (k == NULL) {
            mqttnode_set_err(err, is_network_key(key) ? "network_key_forbidden" : "unknown_key");
            goto done;
        }
        char text[32];
        const char *value = text;
        switch (k->type) {
        case T_NUM:
            if (!cJSON_IsNumber(it)) {
                mqttnode_set_err(err, "invalid_type");
                goto done;
            }
            snprintf(text, sizeof(text), "%.15g", it->valuedouble);
            break;
        case T_BOOL:
            if (!cJSON_IsBool(it)) {
                mqttnode_set_err(err, "invalid_type");
                goto done;
            }
            value = cJSON_IsTrue(it) ? "true" : "false";
            break;
        case T_MODE:
            if (!cJSON_IsString(it) || it->valuestring == NULL) {
                mqttnode_set_err(err, "invalid_type");
                goto done;
            }
            value = it->valuestring;
            break;
        }
        if (!cfg_schema_set(&tmp, k->cfg_key, value, err)) {
            goto done;
        }
    }
    if (!cfg_schema_validate(&tmp, err)) {
        goto done;
    }
    *out = tmp;
    if (changed_groups != NULL) {
        *changed_groups = cfg_schema_diff_groups(cur, &tmp);
    }
    ok = true;
done:
    cJSON_Delete(root);
    return ok;
}
