/* Schema della configurazione: tabella delle chiavi, parse e validazione, format, diff. Puro, nessuna IDF. */
#include "config_schema.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    K_TEXT,     /* testo libero senza caratteri di controllo, lunghezza max = size - 1 */
    K_HOSTNAME, /* [a-z0-9-], 1..size-1 */
    K_IPV4,     /* IPv4 o vuoto */
    K_TOPIC,    /* non vuoto, senza + e # */
    K_U16,      /* intero senza segno in [lo, hi] */
    K_PERIOD_H, /* multiplo di 4 in [lo, hi] */
    K_MODE,     /* periodic | low_power */
    K_FLOAT,    /* decimale in [lo, hi] */
    K_BOOL,     /* true | false | 1 | 0 */
} kind_t;

typedef struct {
    const char *name;
    kind_t kind;
    size_t off;
    size_t size; /* dimensione del campo in byte */
    long lo, hi; /* per K_U16, K_PERIOD_H; K_FLOAT usa lo/hi come interi (gradi) */
    uint32_t group;
    bool secret;
} key_t_;

#define F(field) offsetof(node_config_t, field), sizeof(((node_config_t *)0)->field)

/* L'ordine e' quello di `config get` e della tabella del design. */
static const key_t_ s_keys[] = {
    { "wifi.ssid",                    K_TEXT,     F(wifi_ssid),            0, 0,     CFG_GROUP_NETWORK,   false },
    { "wifi.password",                K_TEXT,     F(wifi_password),        0, 0,     CFG_GROUP_NETWORK,   true  },
    { "net.hostname",                 K_HOSTNAME, F(net_hostname),         0, 0,     CFG_GROUP_NETWORK,   false },
    { "net.ip",                       K_IPV4,     F(net_ip),               0, 0,     CFG_GROUP_NETWORK,   false },
    { "net.netmask",                  K_IPV4,     F(net_netmask),          0, 0,     CFG_GROUP_NETWORK,   false },
    { "net.gateway",                  K_IPV4,     F(net_gateway),          0, 0,     CFG_GROUP_NETWORK,   false },
    { "net.dns",                      K_IPV4,     F(net_dns),              0, 0,     CFG_GROUP_NETWORK,   false },
    { "mqtt.host",                    K_TEXT,     F(mqtt_host),            0, 0,     CFG_GROUP_NETWORK,   false },
    { "mqtt.port",                    K_U16,      F(mqtt_port),            1, 65535, CFG_GROUP_NETWORK,   false },
    { "mqtt.username",                K_TEXT,     F(mqtt_username),        0, 0,     CFG_GROUP_NETWORK,   false },
    { "mqtt.password",                K_TEXT,     F(mqtt_password),        0, 0,     CFG_GROUP_NETWORK,   true  },
    { "mqtt.base_topic",              K_TOPIC,    F(mqtt_base_topic),      0, 0,     CFG_GROUP_NETWORK,   false },
    { "sensor.measure_mode",          K_MODE,     F(measure_mode),         0, 0,     CFG_GROUP_SENSOR,    false },
    { "sensor.temp_offset_c",         K_FLOAT,    F(temp_offset_c),        0, 20,    CFG_GROUP_SENSOR,    false },
    { "sensor.altitude_m",            K_U16,      F(altitude_m),           0, 3000,  CFG_GROUP_SENSOR,    false },
    { "sensor.asc_enabled",           K_BOOL,     F(asc_enabled),          0, 0,     CFG_GROUP_SENSOR,    false },
    { "sensor.asc_target_ppm",        K_U16,      F(asc_target_ppm),       400, 1000, CFG_GROUP_SENSOR,   false },
    { "sensor.asc_initial_period_h",  K_PERIOD_H, F(asc_initial_period_h), 4, 2000,  CFG_GROUP_SENSOR,    false },
    { "sensor.asc_standard_period_h", K_PERIOD_H, F(asc_standard_period_h), 4, 2000, CFG_GROUP_SENSOR,    false },
    { "telemetry.publish_interval_s", K_U16,      F(publish_interval_s),   30, 3600, CFG_GROUP_TELEMETRY, false },
    { "ha.discovery",                 K_BOOL,     F(ha_discovery),         0, 0,     CFG_GROUP_HA,        false },
};

#define KEY_COUNT (sizeof(s_keys) / sizeof(s_keys[0]))

static const key_t_ *find_key(const char *name)
{
    if (name == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < KEY_COUNT; i++) {
        if (strcmp(s_keys[i].name, name) == 0) {
            return &s_keys[i];
        }
    }
    return NULL;
}

static void set_err(const char **err, const char *msg)
{
    if (err != NULL) {
        *err = msg;
    }
}

size_t cfg_schema_key_count(void)
{
    return KEY_COUNT;
}

const char *cfg_schema_key_name(size_t i)
{
    return i < KEY_COUNT ? s_keys[i].name : NULL;
}

/* ------------------------------------------------------------------------------------------ default */

void cfg_schema_defaults(node_config_t *c, const char *device_id)
{
    memset(c, 0, sizeof(*c));
    if (device_id == NULL) {
        device_id = "";
    }
    snprintf(c->net_hostname, sizeof(c->net_hostname), "%s", device_id);
    snprintf(c->mqtt_base_topic, sizeof(c->mqtt_base_topic), "co2/%s", device_id);
    c->mqtt_port = 1883;
    c->measure_mode = CFG_MODE_LOW_POWER;
    c->temp_offset_c = 4.0f;
    c->altitude_m = 0;
    c->asc_enabled = true;
    c->asc_target_ppm = 420;
    c->asc_initial_period_h = 44;
    c->asc_standard_period_h = 156;
    c->publish_interval_s = 300;
    c->ha_discovery = false;
}

/* ------------------------------------------------------------------------------------------ parse */

static bool has_control_chars(const char *s)
{
    for (; *s; s++) {
        unsigned char ch = (unsigned char)*s;
        if (ch < 0x20 || ch == 0x7f) {
            return true;
        }
    }
    return false;
}

/* Solo cifre, almeno una, niente segno ne' spazi; false se oltre 9 cifre (nessun overflow). */
static bool parse_uint(const char *s, long *out)
{
    if (*s == '\0') {
        return false;
    }
    long v = 0;
    size_t digits = 0;
    for (; *s; s++) {
        if (*s < '0' || *s > '9' || ++digits > 9) {
            return false;
        }
        v = v * 10 + (*s - '0');
    }
    *out = v;
    return true;
}

/* IPv4 decimale puntato: 4 ottetti da 1 a 3 cifre, 0..255. */
static bool valid_ipv4(const char *s)
{
    int octets = 0;
    while (true) {
        int digits = 0;
        int v = 0;
        while (*s >= '0' && *s <= '9') {
            v = v * 10 + (*s - '0');
            digits++;
            s++;
            if (digits > 3) {
                return false;
            }
        }
        if (digits == 0 || v > 255) {
            return false;
        }
        octets++;
        if (*s == '.') {
            if (octets == 4) {
                return false;
            }
            s++;
            continue;
        }
        return *s == '\0' && octets == 4;
    }
}

static bool valid_hostname(const char *s, size_t max)
{
    size_t n = strlen(s);
    if (n == 0 || n > max) {
        return false;
    }
    for (; *s; s++) {
        bool okc = (*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '-';
        if (!okc) {
            return false;
        }
    }
    return true;
}

static bool parse_bool(const char *s, bool *out)
{
    if (strcmp(s, "true") == 0 || strcmp(s, "1") == 0) {
        *out = true;
        return true;
    }
    if (strcmp(s, "false") == 0 || strcmp(s, "0") == 0) {
        *out = false;
        return true;
    }
    return false;
}

static bool set_text(const key_t_ *k, uint8_t *field, const char *v, const char **err)
{
    size_t max = k->size - 1;
    if (has_control_chars(v)) {
        set_err(err, "invalid_value");
        return false;
    }
    if (strlen(v) > max) {
        set_err(err, "too_long");
        return false;
    }
    memset(field, 0, k->size);
    memcpy(field, v, strlen(v));
    return true;
}

bool cfg_schema_set(node_config_t *c, const char *key, const char *value, const char **err)
{
    const key_t_ *k = find_key(key);
    if (k == NULL) {
        set_err(err, "unknown_key");
        return false;
    }
    if (value == NULL) {
        value = "";
    }
    uint8_t *field = (uint8_t *)c + k->off;

    switch (k->kind) {
    case K_TEXT:
        return set_text(k, field, value, err);

    case K_HOSTNAME:
        if (strlen(value) > k->size - 1) {
            set_err(err, "too_long");
            return false;
        }
        if (!valid_hostname(value, k->size - 1)) {
            set_err(err, "invalid_value");
            return false;
        }
        return set_text(k, field, value, err);

    case K_IPV4:
        if (value[0] != '\0' && !valid_ipv4(value)) {
            set_err(err, "invalid_value");
            return false;
        }
        return set_text(k, field, value, err);

    case K_TOPIC:
        if (value[0] == '\0' || strpbrk(value, "+#") != NULL) {
            set_err(err, "invalid_value");
            return false;
        }
        return set_text(k, field, value, err);

    case K_U16:
    case K_PERIOD_H: {
        long v;
        if (!parse_uint(value, &v)) {
            set_err(err, "invalid_value");
            return false;
        }
        if (v < k->lo || v > k->hi) {
            set_err(err, "out_of_range");
            return false;
        }
        if (k->kind == K_PERIOD_H && (v % 4) != 0) {
            set_err(err, "invalid_value");
            return false;
        }
        uint16_t u = (uint16_t)v;
        memcpy(field, &u, sizeof(u));
        return true;
    }

    case K_MODE: {
        cfg_measure_mode_t m;
        if (strcmp(value, "periodic") == 0) {
            m = CFG_MODE_PERIODIC;
        } else if (strcmp(value, "low_power") == 0) {
            m = CFG_MODE_LOW_POWER;
        } else {
            set_err(err, "invalid_value");
            return false;
        }
        memcpy(field, &m, sizeof(m));
        return true;
    }

    case K_FLOAT: {
        /* solo [0-9] e al piu' un punto: niente segno, esponente, nan o inf */
        size_t digits = 0, dots = 0;
        for (const char *p = value; *p; p++) {
            if (*p == '.') {
                dots++;
            } else if (*p >= '0' && *p <= '9') {
                digits++;
            } else {
                digits = 0;
                dots = 2;
                break;
            }
        }
        if (digits == 0 || dots > 1 || strlen(value) > 12) {
            set_err(err, "invalid_value");
            return false;
        }
        float f = strtof(value, NULL);
        if (f < (float)k->lo || f > (float)k->hi) {
            set_err(err, "out_of_range");
            return false;
        }
        memcpy(field, &f, sizeof(f));
        return true;
    }

    case K_BOOL: {
        bool b;
        if (!parse_bool(value, &b)) {
            set_err(err, "invalid_value");
            return false;
        }
        *(bool *)field = b;
        return true;
    }
    }
    set_err(err, "invalid_value");
    return false;
}

/* ------------------------------------------------------------------------------------------ validate */

bool cfg_schema_validate(const node_config_t *c, const char **err)
{
    if (c->net_hostname[0] == '\0') {
        set_err(err, "hostname_empty");
        return false;
    }
    if (c->mqtt_base_topic[0] == '\0') {
        set_err(err, "base_topic_empty");
        return false;
    }
    bool ip = c->net_ip[0] != '\0';
    bool nm = c->net_netmask[0] != '\0';
    bool gw = c->net_gateway[0] != '\0';
    if (!(ip == nm && nm == gw)) {
        set_err(err, "static_ip_incomplete");
        return false;
    }
    unsigned step = (c->measure_mode == CFG_MODE_LOW_POWER) ? 30u : 5u;
    if (c->publish_interval_s % step != 0) {
        set_err(err, c->measure_mode == CFG_MODE_LOW_POWER ? "interval_not_multiple_of_30"
                                                           : "interval_not_multiple_of_5");
        return false;
    }
    return true;
}

/* ------------------------------------------------------------------------------------------ format */

int cfg_schema_format(const node_config_t *c, const char *key, char *buf, size_t n, bool mask_secrets)
{
    const key_t_ *k = find_key(key);
    if (k == NULL) {
        return -1;
    }
    const uint8_t *field = (const uint8_t *)c + k->off;
    switch (k->kind) {
    case K_TEXT:
    case K_HOSTNAME:
    case K_IPV4:
    case K_TOPIC:
        if (k->secret && mask_secrets && field[0] != '\0') {
            return snprintf(buf, n, "***");
        }
        return snprintf(buf, n, "%s", (const char *)field);
    case K_U16:
    case K_PERIOD_H: {
        uint16_t u;
        memcpy(&u, field, sizeof(u));
        return snprintf(buf, n, "%u", (unsigned)u);
    }
    case K_MODE: {
        cfg_measure_mode_t m;
        memcpy(&m, field, sizeof(m));
        return snprintf(buf, n, "%s", m == CFG_MODE_PERIODIC ? "periodic" : "low_power");
    }
    case K_FLOAT: {
        float f;
        memcpy(&f, field, sizeof(f));
        return snprintf(buf, n, "%.1f", (double)f);
    }
    case K_BOOL:
        return snprintf(buf, n, "%s", *(const bool *)field ? "true" : "false");
    }
    return -1;
}

/* ------------------------------------------------------------------------------------------ diff */

static bool field_differs(const key_t_ *k, const node_config_t *a, const node_config_t *b)
{
    const uint8_t *fa = (const uint8_t *)a + k->off;
    const uint8_t *fb = (const uint8_t *)b + k->off;
    switch (k->kind) {
    case K_TEXT:
    case K_HOSTNAME:
    case K_IPV4:
    case K_TOPIC:
        return strncmp((const char *)fa, (const char *)fb, k->size) != 0;
    default:
        return memcmp(fa, fb, k->size) != 0;
    }
}

uint32_t cfg_schema_diff_groups(const node_config_t *a, const node_config_t *b)
{
    uint32_t g = 0;
    for (size_t i = 0; i < KEY_COUNT; i++) {
        if (field_differs(&s_keys[i], a, b)) {
            g |= s_keys[i].group;
        }
    }
    return g;
}

int cfg_schema_groups_str(uint32_t groups, char *buf, size_t n)
{
    static const struct {
        uint32_t bit;
        const char *name;
    } names[] = {
        { CFG_GROUP_SENSOR, "sensor" },
        { CFG_GROUP_TELEMETRY, "telemetry" },
        { CFG_GROUP_NETWORK, "network" },
        { CFG_GROUP_HA, "ha" },
    };
    if (n == 0) {
        return 0;
    }
    buf[0] = '\0';
    size_t len = 0;
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (groups & names[i].bit) {
            int w = snprintf(buf + len, n - len, "%s%s", len ? "," : "", names[i].name);
            if (w < 0 || (size_t)w >= n - len) {
                return (int)len;
            }
            len += (size_t)w;
        }
    }
    if (len == 0) {
        snprintf(buf, n, "none");
        len = strlen(buf);
    }
    return (int)len;
}
