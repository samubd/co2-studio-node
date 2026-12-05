/* Parsing e validazione dei payload dei comandi cmd (puro): nessuna azione. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "mqttnode.h"
#include "mqttnode_priv.h"

void mqttnode_set_err(const char **err, const char *msg)
{
    if (err != NULL) {
        *err = msg;
    }
}

mqttnode_in_action_t mqttnode_incoming_action(bool retain, size_t payload_len)
{
    if (!retain) {
        return MQTTNODE_IN_EXECUTE;
    }
    return payload_len == 0 ? MQTTNODE_IN_IGNORE_SILENT : MQTTNODE_IN_IGNORE_CLEAR;
}

bool mqttnode_json_depth_ok(const char *payload, size_t len)
{
    unsigned depth = 0;
    bool in_str = false;
    for (size_t i = 0; i < len; i++) {
        char c = payload[i];
        if (in_str) {
            if (c == '\\') {
                i++; /* salta il carattere protetto (backslash-virgolette o backslash-backslash) */
            } else if (c == '"') {
                in_str = false;
            }
        } else if (c == '"') {
            in_str = true;
        } else if (c == '[' || c == '{') {
            if (++depth > MQTTNODE_JSON_MAX_DEPTH) {
                return false;
            }
        } else if ((c == ']' || c == '}') && depth > 0) {
            depth--;
        }
    }
    return true;
}

cJSON *mqttnode_parse_payload(const char *payload, size_t len, const char **err)
{
    if (payload == NULL || len == 0) {
        mqttnode_set_err(err, "invalid_json");
        return NULL;
    }
    if (len > MQTTNODE_PAYLOAD_MAX) {
        mqttnode_set_err(err, "too_long");
        return NULL;
    }
    if (memchr(payload, '\0', len) != NULL) {
        mqttnode_set_err(err, "invalid_json");
        return NULL;
    }
    if (!mqttnode_json_depth_ok(payload, len)) { /* difesa dello stack del task MQTT: prima di cJSON */
        mqttnode_set_err(err, "invalid_json");
        return NULL;
    }
    char *copy = malloc(len + 1);
    if (copy == NULL) {
        mqttnode_set_err(err, "invalid_json");
        return NULL;
    }
    memcpy(copy, payload, len);
    copy[len] = '\0';
    cJSON *j = cJSON_ParseWithOpts(copy, NULL, 1);
    free(copy);
    if (j == NULL) {
        mqttnode_set_err(err, "invalid_json");
    }
    return j;
}

bool mqttnode_parse_ambient_pressure(const char *payload, size_t len, uint16_t *hpa, const char **err)
{
    cJSON *j = mqttnode_parse_payload(payload, len, err);
    if (j == NULL) {
        return false;
    }
    bool ok = false;
    if (!cJSON_IsNumber(j)) {
        mqttnode_set_err(err, "invalid_type");
    } else {
        double r = round(j->valuedouble);
        if (!(r >= 700.0 && r <= 1200.0)) {
            mqttnode_set_err(err, "out_of_range");
        } else {
            *hpa = (uint16_t)r;
            ok = true;
        }
    }
    cJSON_Delete(j);
    return ok;
}

bool mqttnode_parse_frc(const char *payload, size_t len, uint16_t *target_ppm, const char **err)
{
    cJSON *j = mqttnode_parse_payload(payload, len, err);
    if (j == NULL) {
        return false;
    }
    bool ok = false;
    if (!cJSON_IsObject(j)) {
        mqttnode_set_err(err, "not_an_object");
    } else {
        const cJSON *t = cJSON_GetObjectItemCaseSensitive(j, "target_ppm");
        if (t == NULL) {
            mqttnode_set_err(err, "missing_field");
        } else if (!cJSON_IsNumber(t) || t->valuedouble != floor(t->valuedouble)) {
            mqttnode_set_err(err, "invalid_type");
        } else if (t->valuedouble < 400.0 || t->valuedouble > 2000.0) {
            mqttnode_set_err(err, "out_of_range");
        } else {
            *target_ppm = (uint16_t)t->valuedouble;
            ok = true;
        }
    }
    cJSON_Delete(j);
    return ok;
}

bool mqttnode_parse_sensor_factory_reset(const char *payload, size_t len, const char **err)
{
    if (payload == NULL || len == 0) {
        mqttnode_set_err(err, "confirm_required");
        return false;
    }
    cJSON *j = mqttnode_parse_payload(payload, len, err);
    if (j == NULL) {
        return false;
    }
    bool ok = cJSON_IsObject(j) && cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(j, "confirm"));
    if (!ok) {
        mqttnode_set_err(err, "confirm_required");
    }
    cJSON_Delete(j);
    return ok;
}

static bool url_ok(const char *u)
{
    const char *host;
    if (strncmp(u, "http://", 7) == 0) {
        host = u + 7;
    } else if (strncmp(u, "https://", 8) == 0) {
        host = u + 8;
    } else {
        return false;
    }
    if (*host == '\0' || *host == '/' || *host == ':') {
        return false; /* host mancante */
    }
    for (const char *p = u; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c <= 0x20 || c == 0x7f) {
            return false;
        }
    }
    return true;
}

bool mqttnode_parse_ota(const char *payload, size_t len, char *url, size_t url_n, const char **err)
{
    cJSON *j = mqttnode_parse_payload(payload, len, err);
    if (j == NULL) {
        return false;
    }
    bool ok = false;
    if (!cJSON_IsObject(j)) {
        mqttnode_set_err(err, "not_an_object");
    } else {
        const cJSON *u = cJSON_GetObjectItemCaseSensitive(j, "url");
        if (u == NULL) {
            mqttnode_set_err(err, "missing_field");
        } else if (!cJSON_IsString(u) || u->valuestring == NULL) {
            mqttnode_set_err(err, "invalid_type");
        } else if (strlen(u->valuestring) > MQTTNODE_OTA_URL_MAX) {
            mqttnode_set_err(err, "too_long");
        } else if (!url_ok(u->valuestring)) {
            mqttnode_set_err(err, "invalid_url");
        } else if (url == NULL || url_n < strlen(u->valuestring) + 1) {
            mqttnode_set_err(err, "too_long");
        } else {
            memcpy(url, u->valuestring, strlen(u->valuestring) + 1);
            ok = true;
        }
    }
    cJSON_Delete(j);
    return ok;
}
