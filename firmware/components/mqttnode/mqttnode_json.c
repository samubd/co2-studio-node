/* JSON in uscita (puro): telemetria, configurazione senza segreti, esiti, discovery di Home Assistant. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "mqttnode.h"
#include "mqttnode_priv.h"

/* Stampa root in buf (senza spazi) e lo libera. Lunghezza, o -1 se non ci sta / root e' NULL. */
static int finish(cJSON *root, char *buf, size_t n)
{
    if (buf != NULL && n > 0) {
        buf[0] = '\0';
    }
    if (root == NULL) {
        return -1;
    }
    int r = -1;
    if (buf != NULL && n > 1 && n <= 0x7fffffff && cJSON_PrintPreallocated(root, buf, (int)n, false)) {
        r = (int)strlen(buf);
    } else if (buf != NULL && n > 0) {
        buf[0] = '\0';
    }
    cJSON_Delete(root);
    return r;
}

static double round_to(double v, double scale)
{
    return round(v * scale) / scale;
}

int mqttnode_json_telemetry(char *buf, size_t n, const mqttnode_telemetry_t *t)
{
    if (t == NULL || !isfinite(t->co2_ppm) || !isfinite(t->temperature_c) || !isfinite(t->humidity_rh)) {
        return finish(NULL, buf, n);
    }
    cJSON *r = cJSON_CreateObject();
    if (r == NULL || !cJSON_AddNumberToObject(r, "co2_ppm", round(t->co2_ppm)) ||
        !cJSON_AddNumberToObject(r, "temperature_c", round_to(t->temperature_c, 10)) ||
        !cJSON_AddNumberToObject(r, "humidity_rh", round_to(t->humidity_rh, 10)) ||
        !cJSON_AddNumberToObject(r, "samples", t->samples) || !cJSON_AddNumberToObject(r, "rssi_dbm", t->rssi_dbm) ||
        !cJSON_AddNumberToObject(r, "uptime_s", (double)t->uptime_s)) {
        cJSON_Delete(r);
        r = NULL;
    }
    return finish(r, buf, n);
}

int mqttnode_json_config(char *buf, size_t n, const node_config_t *c, const char *device_id)
{
    if (c == NULL || device_id == NULL) {
        return finish(NULL, buf, n);
    }
    cJSON *r = cJSON_CreateObject();
    if (r == NULL || !cJSON_AddStringToObject(r, "device_id", device_id) ||
        !cJSON_AddStringToObject(r, "hostname", c->net_hostname) ||
        !cJSON_AddStringToObject(r, "base_topic", c->mqtt_base_topic) ||
        !cJSON_AddStringToObject(r, "measure_mode", c->measure_mode == CFG_MODE_PERIODIC ? "periodic" : "low_power") ||
        !cJSON_AddNumberToObject(r, "temp_offset_c", round_to(c->temp_offset_c, 100)) ||
        !cJSON_AddNumberToObject(r, "altitude_m", c->altitude_m) ||
        !cJSON_AddBoolToObject(r, "asc_enabled", c->asc_enabled) ||
        !cJSON_AddNumberToObject(r, "asc_target_ppm", c->asc_target_ppm) ||
        !cJSON_AddNumberToObject(r, "asc_initial_period_h", c->asc_initial_period_h) ||
        !cJSON_AddNumberToObject(r, "asc_standard_period_h", c->asc_standard_period_h) ||
        !cJSON_AddNumberToObject(r, "publish_interval_s", c->publish_interval_s) ||
        !cJSON_AddBoolToObject(r, "ha_discovery", c->ha_discovery)) {
        cJSON_Delete(r);
        r = NULL;
    }
    return finish(r, buf, n);
}

static cJSON *ok_object(void)
{
    cJSON *r = cJSON_CreateObject();
    if (r != NULL && !cJSON_AddBoolToObject(r, "ok", true)) {
        cJSON_Delete(r);
        r = NULL;
    }
    return r;
}

int mqttnode_json_ok(char *buf, size_t n)
{
    return finish(ok_object(), buf, n);
}

int mqttnode_json_ok_int(char *buf, size_t n, const char *key, int value)
{
    cJSON *r = key != NULL ? ok_object() : NULL;
    if (r != NULL && !cJSON_AddNumberToObject(r, key, value)) {
        cJSON_Delete(r);
        r = NULL;
    }
    return finish(r, buf, n);
}

int mqttnode_json_ok_str(char *buf, size_t n, const char *key, const char *value)
{
    cJSON *r = (key != NULL && value != NULL) ? ok_object() : NULL;
    if (r != NULL && !cJSON_AddStringToObject(r, key, value)) {
        cJSON_Delete(r);
        r = NULL;
    }
    return finish(r, buf, n);
}

int mqttnode_json_error(char *buf, size_t n, const char *error)
{
    cJSON *r = error != NULL ? cJSON_CreateObject() : NULL;
    if (r != NULL && (!cJSON_AddBoolToObject(r, "ok", false) || !cJSON_AddStringToObject(r, "error", error))) {
        cJSON_Delete(r);
        r = NULL;
    }
    return finish(r, buf, n);
}

typedef struct {
    const char *name, *device_class, *unit, *tmpl;
} sensor_meta_t;

static const sensor_meta_t s_meta[MQTTNODE_SENSOR_COUNT] = {
    { "CO2", "carbon_dioxide", "ppm", "{{ value_json.co2_ppm }}" },
    { "Temperature", "temperature", "\xc2\xb0" "C", "{{ value_json.temperature_c }}" },
    { "Humidity", "humidity", "%", "{{ value_json.humidity_rh }}" },
};

int mqttnode_json_discovery(char *buf, size_t n, mqttnode_sensor_t sensor, const char *base, const char *device_id,
                            const char *fw_version)
{
    char state[MQTTNODE_TOPIC_MAX], avail[MQTTNODE_TOPIC_MAX], uid[MQTTNODE_DEVICE_ID_MAX + 16];
    const char *sname = mqttnode_sensor_name(sensor);
    if (sname == NULL || device_id == NULL || device_id[0] == '\0' || strlen(device_id) > MQTTNODE_DEVICE_ID_MAX ||
        fw_version == NULL || mqttnode_topic_telemetry(state, sizeof(state), base) < 0 ||
        mqttnode_topic_status(avail, sizeof(avail), base) < 0) {
        return finish(NULL, buf, n);
    }
    const sensor_meta_t *m = &s_meta[sensor];
    snprintf(uid, sizeof(uid), "%s_%s", device_id, sname);

    cJSON *r = cJSON_CreateObject();
    cJSON *dev = cJSON_CreateObject();
    cJSON *ids = cJSON_CreateArray();
    bool ok = r != NULL && dev != NULL && ids != NULL;
    if (ok) {
        cJSON *id = cJSON_CreateString(device_id);
        if (id == NULL) {
            ok = false;
        } else {
            cJSON_AddItemToArray(ids, id);
        }
    }
    if (ok) {
        cJSON_AddItemToObject(dev, "identifiers", ids); /* ora e' di dev */
        ids = NULL;
        ok = cJSON_AddStringToObject(dev, "name", device_id) && cJSON_AddStringToObject(dev, "model", "SCD41 + S2 mini") &&
             cJSON_AddStringToObject(dev, "sw_version", fw_version);
    }
    if (ok) {
        ok = cJSON_AddStringToObject(r, "name", m->name) && cJSON_AddBoolToObject(r, "has_entity_name", true) &&
             cJSON_AddStringToObject(r, "unique_id", uid) && cJSON_AddStringToObject(r, "state_topic", state) &&
             cJSON_AddStringToObject(r, "value_template", m->tmpl) &&
             cJSON_AddStringToObject(r, "availability_topic", avail) &&
             cJSON_AddStringToObject(r, "payload_available", "online") &&
             cJSON_AddStringToObject(r, "payload_not_available", "offline") &&
             cJSON_AddStringToObject(r, "device_class", m->device_class) &&
             cJSON_AddStringToObject(r, "unit_of_measurement", m->unit) &&
             cJSON_AddStringToObject(r, "state_class", "measurement");
    }
    if (ok) {
        cJSON_AddItemToObject(r, "device", dev);
        dev = NULL;
    }
    cJSON_Delete(ids);
    cJSON_Delete(dev);
    if (!ok) {
        cJSON_Delete(r);
        r = NULL;
    }
    return finish(r, buf, n);
}
