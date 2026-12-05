/* Costruzione e riconoscimento dei topic (puro). Tabella dei topic: specs/003-mqtt/design.md. */
#include <stdio.h>
#include <string.h>

#include "mqttnode.h"

#define BASE_MAX 64 /* come mqtt.base_topic in config_schema */

typedef struct {
    mqttnode_cmd_t cmd;
    const char *name;
} cmd_name_t;

static const cmd_name_t s_cmds[] = {
    { MQTTNODE_CMD_SET, "set" },
    { MQTTNODE_CMD_AMBIENT_PRESSURE, "ambient_pressure" },
    { MQTTNODE_CMD_FRC, "frc" },
    { MQTTNODE_CMD_REBOOT, "reboot" },
    { MQTTNODE_CMD_OTA, "ota" },
    { MQTTNODE_CMD_SENSOR_FACTORY_RESET, "sensor_factory_reset" },
    { MQTTNODE_CMD_GET_CONFIG, "get_config" },
};

static const char *const s_sensors[MQTTNODE_SENSOR_COUNT] = { "co2", "temperature", "humidity" };

const char *mqttnode_cmd_name(mqttnode_cmd_t cmd)
{
    for (size_t i = 0; i < sizeof(s_cmds) / sizeof(s_cmds[0]); i++) {
        if (s_cmds[i].cmd == cmd) {
            return s_cmds[i].name;
        }
    }
    return NULL;
}

const char *mqttnode_sensor_name(mqttnode_sensor_t sensor)
{
    return ((unsigned)sensor < MQTTNODE_SENSOR_COUNT) ? s_sensors[sensor] : NULL;
}

static bool base_ok(const char *base)
{
    return base != NULL && base[0] != '\0' && strlen(base) <= BASE_MAX;
}

/* "<prefix>/<a>[/<b>]" in buf; -1 (e buf vuoto) se non ci sta o gli argomenti non sono validi. */
static int build(char *buf, size_t n, const char *prefix, const char *a, const char *b)
{
    if (buf != NULL && n > 0) {
        buf[0] = '\0';
    }
    if (buf == NULL || n == 0 || a == NULL) {
        return -1;
    }
    int w = (b != NULL) ? snprintf(buf, n, "%s/%s/%s", prefix, a, b) : snprintf(buf, n, "%s/%s", prefix, a);
    if (w < 0 || (size_t)w >= n) {
        buf[0] = '\0';
        return -1;
    }
    return w;
}

static int base_topic(char *buf, size_t n, const char *base, const char *a, const char *b)
{
    if (!base_ok(base)) {
        if (buf != NULL && n > 0) {
            buf[0] = '\0';
        }
        return -1;
    }
    return build(buf, n, base, a, b);
}

int mqttnode_topic_status(char *buf, size_t n, const char *base) { return base_topic(buf, n, base, "status", NULL); }
int mqttnode_topic_telemetry(char *buf, size_t n, const char *base) { return base_topic(buf, n, base, "telemetry", NULL); }
int mqttnode_topic_config(char *buf, size_t n, const char *base) { return base_topic(buf, n, base, "config", NULL); }
int mqttnode_topic_set(char *buf, size_t n, const char *base) { return base_topic(buf, n, base, "set", NULL); }
int mqttnode_topic_set_result(char *buf, size_t n, const char *base) { return base_topic(buf, n, base, "set", "result"); }

int mqttnode_topic_cmd(char *buf, size_t n, const char *base, mqttnode_cmd_t cmd)
{
    const char *name = mqttnode_cmd_name(cmd);
    if (cmd == MQTTNODE_CMD_SET) {
        return mqttnode_topic_set(buf, n, base);
    }
    if (name == NULL) {
        if (buf != NULL && n > 0) {
            buf[0] = '\0';
        }
        return -1;
    }
    char tail[40];
    snprintf(tail, sizeof(tail), "cmd/%s", name);
    return base_topic(buf, n, base, tail, NULL);
}

int mqttnode_topic_cmd_result(char *buf, size_t n, const char *base, mqttnode_cmd_t cmd)
{
    const char *name = mqttnode_cmd_name(cmd);
    if (cmd == MQTTNODE_CMD_SET) {
        return mqttnode_topic_set_result(buf, n, base);
    }
    if (name == NULL) {
        if (buf != NULL && n > 0) {
            buf[0] = '\0';
        }
        return -1;
    }
    char tail[48];
    snprintf(tail, sizeof(tail), "cmd/%s/result", name);
    return base_topic(buf, n, base, tail, NULL);
}

int mqttnode_topic_discovery(char *buf, size_t n, const char *device_id, mqttnode_sensor_t sensor)
{
    const char *s = mqttnode_sensor_name(sensor);
    if (s == NULL || device_id == NULL || device_id[0] == '\0' || strlen(device_id) > MQTTNODE_DEVICE_ID_MAX) {
        if (buf != NULL && n > 0) {
            buf[0] = '\0';
        }
        return -1;
    }
    if (buf == NULL || n == 0) {
        return -1;
    }
    buf[0] = '\0';
    int w = snprintf(buf, n, "homeassistant/sensor/%s/%s/config", device_id, s);
    if (w < 0 || (size_t)w >= n) {
        buf[0] = '\0';
        return -1;
    }
    return w;
}

mqttnode_cmd_t mqttnode_topic_classify(const char *base, const char *topic, size_t topic_len)
{
    if (!base_ok(base) || topic == NULL) {
        return MQTTNODE_CMD_UNKNOWN;
    }
    size_t bl = strlen(base);
    if (topic_len <= bl + 1 || memcmp(topic, base, bl) != 0 || topic[bl] != '/') {
        return MQTTNODE_CMD_UNKNOWN;
    }
    const char *rest = topic + bl + 1;
    size_t rl = topic_len - bl - 1;
    if (rl == 3 && memcmp(rest, "set", 3) == 0) {
        return MQTTNODE_CMD_SET;
    }
    if (rl > 4 && memcmp(rest, "cmd/", 4) == 0) {
        rest += 4;
        rl -= 4;
        for (size_t i = 0; i < sizeof(s_cmds) / sizeof(s_cmds[0]); i++) {
            if (s_cmds[i].cmd != MQTTNODE_CMD_SET && strlen(s_cmds[i].name) == rl &&
                memcmp(rest, s_cmds[i].name, rl) == 0) {
                return s_cmds[i].cmd;
            }
        }
    }
    return MQTTNODE_CMD_UNKNOWN;
}
