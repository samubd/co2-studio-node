/* Test dello schema della configurazione: default, tipi, range, vincoli fra chiavi, format, diff dei gruppi. */
#include <stdio.h>
#include <string.h>

#include "unity.h"

#include "config_schema.h"

static node_config_t s_c;

static void fresh(void)
{
    cfg_schema_defaults(&s_c, "co2-a1b2c3");
}

static void ok(const char *k, const char *v)
{
    const char *err = NULL;
    char msg[96];
    snprintf(msg, sizeof(msg), "set %s=%s doveva riuscire", k, v);
    TEST_ASSERT_TRUE_MESSAGE(cfg_schema_set(&s_c, k, v, &err), msg);
}

static void bad(const char *k, const char *v)
{
    node_config_t before = s_c;
    const char *err = NULL;
    char msg[96];
    snprintf(msg, sizeof(msg), "set %s=%s doveva fallire", k, v);
    TEST_ASSERT_FALSE_MESSAGE(cfg_schema_set(&s_c, k, v, &err), msg);
    TEST_ASSERT_NOT_NULL(err);
    TEST_ASSERT_NULL(strchr(err, ' '));
    TEST_ASSERT_EQUAL_MEMORY(&before, &s_c, sizeof(before)); /* nessuna modifica */
}

static void test_default(void)
{
    fresh();
    TEST_ASSERT_EQUAL_STRING("", s_c.wifi_ssid);
    TEST_ASSERT_EQUAL_STRING("", s_c.wifi_password);
    TEST_ASSERT_EQUAL_STRING("co2-a1b2c3", s_c.net_hostname);
    TEST_ASSERT_EQUAL_STRING("", s_c.net_ip);
    TEST_ASSERT_EQUAL_STRING("", s_c.net_netmask);
    TEST_ASSERT_EQUAL_STRING("", s_c.net_gateway);
    TEST_ASSERT_EQUAL_STRING("", s_c.net_dns);
    TEST_ASSERT_EQUAL_STRING("", s_c.mqtt_host);
    TEST_ASSERT_EQUAL_UINT16(1883, s_c.mqtt_port);
    TEST_ASSERT_EQUAL_STRING("", s_c.mqtt_username);
    TEST_ASSERT_EQUAL_STRING("", s_c.mqtt_password);
    TEST_ASSERT_EQUAL_STRING("co2/co2-a1b2c3", s_c.mqtt_base_topic);
    TEST_ASSERT_EQUAL(CFG_MODE_LOW_POWER, s_c.measure_mode);
    TEST_ASSERT_EQUAL_FLOAT(4.0f, s_c.temp_offset_c);
    TEST_ASSERT_EQUAL_UINT16(0, s_c.altitude_m);
    TEST_ASSERT_TRUE(s_c.asc_enabled);
    TEST_ASSERT_EQUAL_UINT16(420, s_c.asc_target_ppm);
    TEST_ASSERT_EQUAL_UINT16(44, s_c.asc_initial_period_h);
    TEST_ASSERT_EQUAL_UINT16(156, s_c.asc_standard_period_h);
    TEST_ASSERT_EQUAL_UINT16(300, s_c.publish_interval_s);
    TEST_ASSERT_FALSE(s_c.ha_discovery);
    const char *err = NULL;
    TEST_ASSERT_TRUE(cfg_schema_validate(&s_c, &err)); /* i default sono validi */
}

static void test_tabella_chiavi(void)
{
    TEST_ASSERT_EQUAL_UINT(21, cfg_schema_key_count());
    TEST_ASSERT_EQUAL_STRING("wifi.ssid", cfg_schema_key_name(0));
    TEST_ASSERT_EQUAL_STRING("ha.discovery", cfg_schema_key_name(20));
    TEST_ASSERT_NULL(cfg_schema_key_name(21));
    /* ogni chiave della tabella si puo' formattare */
    fresh();
    char buf[80];
    for (size_t i = 0; i < cfg_schema_key_count(); i++) {
        TEST_ASSERT_GREATER_OR_EQUAL(0, cfg_schema_format(&s_c, cfg_schema_key_name(i), buf, sizeof(buf), false));
    }
}

static void test_chiave_ignota(void)
{
    fresh();
    bad("foo.bar", "1");
    bad("", "1");
    char buf[16];
    TEST_ASSERT_LESS_THAN(0, cfg_schema_format(&s_c, "foo.bar", buf, sizeof(buf), false));
    const char *err = NULL;
    TEST_ASSERT_FALSE(cfg_schema_set(&s_c, "foo.bar", "1", &err));
    TEST_ASSERT_EQUAL_STRING("unknown_key", err);
}

static void test_stringhe_e_lunghezze(void)
{
    fresh();
    ok("wifi.ssid", "Rete di prova");
    TEST_ASSERT_EQUAL_STRING("Rete di prova", s_c.wifi_ssid);
    ok("wifi.ssid", "");
    TEST_ASSERT_EQUAL_STRING("", s_c.wifi_ssid);
    char s32[40], s33[40], s64[80], s65[80];
    memset(s32, 'a', 32); s32[32] = 0;
    memset(s33, 'a', 33); s33[33] = 0;
    memset(s64, 'b', 64); s64[64] = 0;
    memset(s65, 'b', 65); s65[65] = 0;
    ok("wifi.ssid", s32);
    bad("wifi.ssid", s33);
    ok("wifi.password", s64);
    bad("wifi.password", s65);
    ok("mqtt.host", s64);
    bad("mqtt.host", s65);
    ok("mqtt.username", s32);
    bad("mqtt.username", s33);
    ok("mqtt.password", s64);
    bad("mqtt.password", s65);
    bad("wifi.ssid", "a\nb"); /* niente caratteri di controllo */
    const char *err = NULL;
    TEST_ASSERT_FALSE(cfg_schema_set(&s_c, "wifi.ssid", s33, &err));
    TEST_ASSERT_EQUAL_STRING("too_long", err);
}

static void test_hostname(void)
{
    fresh();
    ok("net.hostname", "nodo-1");
    ok("net.hostname", "a");
    char h[40];
    memset(h, 'x', 32); h[32] = 0;
    ok("net.hostname", h);
    memset(h, 'x', 33); h[33] = 0;
    bad("net.hostname", h);
    bad("net.hostname", "");
    bad("net.hostname", "Nodo");
    bad("net.hostname", "no_do");
    bad("net.hostname", "no do");
    bad("net.hostname", "nodo.local");
}

static void test_ipv4(void)
{
    fresh();
    ok("net.ip", "192.168.1.50");
    ok("net.ip", "0.0.0.0");
    ok("net.ip", "255.255.255.255");
    ok("net.ip", "");
    bad("net.ip", "256.1.1.1");
    bad("net.ip", "1.2.3");
    bad("net.ip", "1.2.3.4.5");
    bad("net.ip", "a.b.c.d");
    bad("net.ip", "1.2.3.");
    bad("net.ip", "1..3.4");
    bad("net.ip", " 1.2.3.4");
    bad("net.ip", "1.2.3.4 ");
    bad("net.ip", "1.2.3.-4");
    ok("net.netmask", "255.255.255.0");
    ok("net.gateway", "192.168.1.1");
    ok("net.dns", "8.8.8.8");
    bad("net.dns", "dns.google");
}

static void test_ip_statico_parziale(void)
{
    const char *err = NULL;
    fresh();
    TEST_ASSERT_TRUE(cfg_schema_validate(&s_c, &err)); /* nessuno: DHCP */
    ok("net.ip", "192.168.1.50");
    TEST_ASSERT_FALSE(cfg_schema_validate(&s_c, &err)); /* solo ip */
    TEST_ASSERT_NOT_NULL(err);
    ok("net.netmask", "255.255.255.0");
    TEST_ASSERT_FALSE(cfg_schema_validate(&s_c, &err)); /* ip + netmask */
    ok("net.gateway", "192.168.1.1");
    TEST_ASSERT_TRUE(cfg_schema_validate(&s_c, &err)); /* tutti e tre */
    ok("net.dns", "1.1.1.1");
    TEST_ASSERT_TRUE(cfg_schema_validate(&s_c, &err)); /* il dns e' indipendente */
    ok("net.ip", "");
    TEST_ASSERT_FALSE(cfg_schema_validate(&s_c, &err)); /* netmask e gateway senza ip */
    ok("net.netmask", "");
    ok("net.gateway", "");
    TEST_ASSERT_TRUE(cfg_schema_validate(&s_c, &err));
    ok("net.gateway", "192.168.1.1");
    TEST_ASSERT_FALSE(cfg_schema_validate(&s_c, &err)); /* solo gateway */
}

static void test_mqtt(void)
{
    fresh();
    ok("mqtt.port", "1");
    ok("mqtt.port", "65535");
    ok("mqtt.port", "1883");
    bad("mqtt.port", "0");
    bad("mqtt.port", "65536");
    bad("mqtt.port", "-1");
    bad("mqtt.port", "abc");
    bad("mqtt.port", "18x");
    bad("mqtt.port", "");
    ok("mqtt.base_topic", "casa/studio/co2");
    bad("mqtt.base_topic", "casa/+/co2");
    bad("mqtt.base_topic", "casa/#");
    bad("mqtt.base_topic", "");
    char t[80];
    memset(t, 't', 64); t[64] = 0;
    ok("mqtt.base_topic", t);
    memset(t, 't', 65); t[65] = 0;
    bad("mqtt.base_topic", t);
}

static void test_measure_mode(void)
{
    fresh();
    ok("sensor.measure_mode", "periodic");
    TEST_ASSERT_EQUAL(CFG_MODE_PERIODIC, s_c.measure_mode);
    ok("sensor.measure_mode", "low_power");
    TEST_ASSERT_EQUAL(CFG_MODE_LOW_POWER, s_c.measure_mode);
    bad("sensor.measure_mode", "Periodic");
    bad("sensor.measure_mode", "fast");
    bad("sensor.measure_mode", "");
}

static void test_temp_offset(void)
{
    fresh();
    ok("sensor.temp_offset_c", "0");
    TEST_ASSERT_EQUAL_FLOAT(0.0f, s_c.temp_offset_c);
    ok("sensor.temp_offset_c", "20.0");
    TEST_ASSERT_EQUAL_FLOAT(20.0f, s_c.temp_offset_c);
    ok("sensor.temp_offset_c", "4.5");
    TEST_ASSERT_EQUAL_FLOAT(4.5f, s_c.temp_offset_c);
    bad("sensor.temp_offset_c", "-0.1");
    bad("sensor.temp_offset_c", "20.1");
    bad("sensor.temp_offset_c", "abc");
    bad("sensor.temp_offset_c", "4.0x");
    bad("sensor.temp_offset_c", "");
    bad("sensor.temp_offset_c", "nan");
}

static void test_altitude(void)
{
    fresh();
    ok("sensor.altitude_m", "0");
    ok("sensor.altitude_m", "3000");
    TEST_ASSERT_EQUAL_UINT16(3000, s_c.altitude_m);
    bad("sensor.altitude_m", "3001");
    bad("sensor.altitude_m", "5000");
    bad("sensor.altitude_m", "-1");
    bad("sensor.altitude_m", "12.5");
}

static void test_booleani(void)
{
    fresh();
    ok("sensor.asc_enabled", "false");
    TEST_ASSERT_FALSE(s_c.asc_enabled);
    ok("sensor.asc_enabled", "true");
    TEST_ASSERT_TRUE(s_c.asc_enabled);
    ok("sensor.asc_enabled", "0");
    TEST_ASSERT_FALSE(s_c.asc_enabled);
    ok("sensor.asc_enabled", "1");
    TEST_ASSERT_TRUE(s_c.asc_enabled);
    bad("sensor.asc_enabled", "yes");
    bad("sensor.asc_enabled", "TRUE");
    bad("sensor.asc_enabled", "2");
    bad("sensor.asc_enabled", "");
    ok("ha.discovery", "true");
    TEST_ASSERT_TRUE(s_c.ha_discovery);
    ok("ha.discovery", "0");
    TEST_ASSERT_FALSE(s_c.ha_discovery);
    bad("ha.discovery", "on");
}

static void test_asc(void)
{
    fresh();
    ok("sensor.asc_target_ppm", "400");
    ok("sensor.asc_target_ppm", "1000");
    bad("sensor.asc_target_ppm", "399");
    bad("sensor.asc_target_ppm", "1001");
    ok("sensor.asc_initial_period_h", "4");
    ok("sensor.asc_initial_period_h", "2000");
    ok("sensor.asc_standard_period_h", "156");
    bad("sensor.asc_initial_period_h", "0");
    bad("sensor.asc_initial_period_h", "2004");
    bad("sensor.asc_initial_period_h", "6");
    bad("sensor.asc_standard_period_h", "157");
    bad("sensor.asc_standard_period_h", "2");
    bad("sensor.asc_standard_period_h", "abc");
}

static void test_publish_interval_range(void)
{
    fresh();
    ok("telemetry.publish_interval_s", "30");
    ok("telemetry.publish_interval_s", "3600");
    bad("telemetry.publish_interval_s", "29");
    bad("telemetry.publish_interval_s", "3601");
    bad("telemetry.publish_interval_s", "0");
    bad("telemetry.publish_interval_s", "x");
}

static void test_publish_interval_multiplo(void)
{
    const char *err = NULL;
    fresh();
    /* low power: multiplo di 30 */
    ok("sensor.measure_mode", "low_power");
    ok("telemetry.publish_interval_s", "60");
    TEST_ASSERT_TRUE(cfg_schema_validate(&s_c, &err));
    ok("telemetry.publish_interval_s", "45"); /* ok per il tipo (30..3600), non per la modalita' */
    TEST_ASSERT_FALSE(cfg_schema_validate(&s_c, &err));
    TEST_ASSERT_NOT_NULL(err);
    ok("telemetry.publish_interval_s", "35");
    TEST_ASSERT_FALSE(cfg_schema_validate(&s_c, &err));
    /* periodic: multiplo di 5 */
    ok("sensor.measure_mode", "periodic");
    ok("telemetry.publish_interval_s", "35");
    TEST_ASSERT_TRUE(cfg_schema_validate(&s_c, &err));
    ok("telemetry.publish_interval_s", "45");
    TEST_ASSERT_TRUE(cfg_schema_validate(&s_c, &err));
    ok("telemetry.publish_interval_s", "32");
    TEST_ASSERT_FALSE(cfg_schema_validate(&s_c, &err));
    /* cambio di modalita' con intervallo non piu' compatibile */
    ok("telemetry.publish_interval_s", "35");
    ok("sensor.measure_mode", "low_power");
    TEST_ASSERT_FALSE(cfg_schema_validate(&s_c, &err));
    ok("telemetry.publish_interval_s", "3600");
    TEST_ASSERT_TRUE(cfg_schema_validate(&s_c, &err));
}

static void test_validate_vuoti(void)
{
    const char *err = NULL;
    fresh();
    s_c.mqtt_base_topic[0] = '\0';
    TEST_ASSERT_FALSE(cfg_schema_validate(&s_c, &err));
    fresh();
    s_c.net_hostname[0] = '\0';
    TEST_ASSERT_FALSE(cfg_schema_validate(&s_c, &err));
}

static void test_format(void)
{
    char buf[80];
    fresh();
    ok("wifi.ssid", "Rete di prova");
    ok("wifi.password", "segreta");
    ok("mqtt.password", "altra");
    TEST_ASSERT_EQUAL(13, cfg_schema_format(&s_c, "wifi.ssid", buf, sizeof(buf), true));
    TEST_ASSERT_EQUAL_STRING("Rete di prova", buf);
    TEST_ASSERT_EQUAL(3, cfg_schema_format(&s_c, "wifi.password", buf, sizeof(buf), true));
    TEST_ASSERT_EQUAL_STRING("***", buf);
    TEST_ASSERT_EQUAL(7, cfg_schema_format(&s_c, "wifi.password", buf, sizeof(buf), false));
    TEST_ASSERT_EQUAL_STRING("segreta", buf);
    TEST_ASSERT_EQUAL(3, cfg_schema_format(&s_c, "mqtt.password", buf, sizeof(buf), true));
    TEST_ASSERT_EQUAL_STRING("***", buf);
    /* un segreto vuoto non si maschera */
    ok("mqtt.password", "");
    TEST_ASSERT_EQUAL(0, cfg_schema_format(&s_c, "mqtt.password", buf, sizeof(buf), true));
    TEST_ASSERT_EQUAL_STRING("", buf);
    /* gli altri tipi */
    cfg_schema_format(&s_c, "mqtt.port", buf, sizeof(buf), true);
    TEST_ASSERT_EQUAL_STRING("1883", buf);
    cfg_schema_format(&s_c, "sensor.measure_mode", buf, sizeof(buf), true);
    TEST_ASSERT_EQUAL_STRING("low_power", buf);
    ok("sensor.measure_mode", "periodic");
    cfg_schema_format(&s_c, "sensor.measure_mode", buf, sizeof(buf), true);
    TEST_ASSERT_EQUAL_STRING("periodic", buf);
    cfg_schema_format(&s_c, "sensor.temp_offset_c", buf, sizeof(buf), true);
    TEST_ASSERT_EQUAL_STRING("4.0", buf);
    cfg_schema_format(&s_c, "sensor.asc_enabled", buf, sizeof(buf), true);
    TEST_ASSERT_EQUAL_STRING("true", buf);
    cfg_schema_format(&s_c, "ha.discovery", buf, sizeof(buf), true);
    TEST_ASSERT_EQUAL_STRING("false", buf);
    cfg_schema_format(&s_c, "telemetry.publish_interval_s", buf, sizeof(buf), true);
    TEST_ASSERT_EQUAL_STRING("300", buf);
    cfg_schema_format(&s_c, "mqtt.base_topic", buf, sizeof(buf), true);
    TEST_ASSERT_EQUAL_STRING("co2/co2-a1b2c3", buf);
    /* buffer piccolo: troncato ma terminato, lunghezza completa */
    char small[5];
    TEST_ASSERT_EQUAL(14, cfg_schema_format(&s_c, "mqtt.base_topic", small, sizeof(small), true));
    TEST_ASSERT_EQUAL_STRING("co2/", small);
}

static void test_format_roundtrip(void)
{
    /* format (senza maschera) -> set su un'altra copia = stessi valori, per ogni chiave */
    fresh();
    ok("wifi.ssid", "Rete di prova");
    ok("wifi.password", "pw");
    ok("net.ip", "10.0.0.2");
    ok("net.netmask", "255.0.0.0");
    ok("net.gateway", "10.0.0.1");
    ok("net.dns", "10.0.0.1");
    ok("mqtt.host", "broker.local");
    ok("mqtt.port", "8883");
    ok("sensor.measure_mode", "periodic");
    ok("sensor.temp_offset_c", "3.5");
    ok("sensor.altitude_m", "120");
    ok("telemetry.publish_interval_s", "35");
    ok("ha.discovery", "true");
    node_config_t b;
    cfg_schema_defaults(&b, "co2-a1b2c3");
    for (size_t i = 0; i < cfg_schema_key_count(); i++) {
        char v[80];
        const char *k = cfg_schema_key_name(i);
        cfg_schema_format(&s_c, k, v, sizeof(v), false);
        const char *err = NULL;
        char msg[64];
        snprintf(msg, sizeof(msg), "roundtrip %s", k);
        TEST_ASSERT_TRUE_MESSAGE(cfg_schema_set(&b, k, v, &err), msg);
    }
    TEST_ASSERT_EQUAL_UINT32(0, cfg_schema_diff_groups(&s_c, &b));
}

static void test_diff_gruppi(void)
{
    node_config_t a, b;
    cfg_schema_defaults(&a, "co2-a1b2c3");
    b = a;
    TEST_ASSERT_EQUAL_UINT32(0, cfg_schema_diff_groups(&a, &b));

    s_c = a;
    ok("sensor.altitude_m", "120");
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_SENSOR, cfg_schema_diff_groups(&a, &s_c));
    s_c = a;
    ok("sensor.temp_offset_c", "5.0");
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_SENSOR, cfg_schema_diff_groups(&a, &s_c));
    s_c = a;
    ok("sensor.measure_mode", "periodic");
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_SENSOR, cfg_schema_diff_groups(&a, &s_c));
    s_c = a;
    ok("sensor.asc_enabled", "false");
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_SENSOR, cfg_schema_diff_groups(&a, &s_c));
    s_c = a;
    ok("telemetry.publish_interval_s", "600");
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_TELEMETRY, cfg_schema_diff_groups(&a, &s_c));
    s_c = a;
    ok("wifi.ssid", "x");
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_NETWORK, cfg_schema_diff_groups(&a, &s_c));
    s_c = a;
    ok("net.hostname", "altro");
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_NETWORK, cfg_schema_diff_groups(&a, &s_c));
    s_c = a;
    ok("mqtt.port", "8883");
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_NETWORK, cfg_schema_diff_groups(&a, &s_c));
    s_c = a;
    ok("ha.discovery", "true");
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_HA, cfg_schema_diff_groups(&a, &s_c));
    /* piu' gruppi insieme */
    s_c = a;
    ok("sensor.altitude_m", "10");
    ok("wifi.password", "p");
    ok("ha.discovery", "true");
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_SENSOR | CFG_GROUP_NETWORK | CFG_GROUP_HA, cfg_schema_diff_groups(&a, &s_c));
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_SENSOR | CFG_GROUP_NETWORK | CFG_GROUP_HA, cfg_schema_diff_groups(&s_c, &a));
    /* byte residui dopo il NUL in una stringa non contano */
    b = a;
    memset(b.wifi_ssid, 'z', sizeof(b.wifi_ssid));
    b.wifi_ssid[0] = '\0';
    TEST_ASSERT_EQUAL_UINT32(0, cfg_schema_diff_groups(&a, &b));
}

static void test_gruppi_testo(void)
{
    char buf[48];
    cfg_schema_groups_str(0, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("none", buf);
    cfg_schema_groups_str(CFG_GROUP_SENSOR, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("sensor", buf);
    cfg_schema_groups_str(CFG_GROUP_SENSOR | CFG_GROUP_NETWORK, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("sensor,network", buf);
    cfg_schema_groups_str(0x0F, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("sensor,telemetry,network,ha", buf);
}

static void test_set_fallito_non_modifica(void)
{
    fresh();
    node_config_t before = s_c;
    const char *err = NULL;
    TEST_ASSERT_FALSE(cfg_schema_set(&s_c, "sensor.altitude_m", "5000", &err));
    TEST_ASSERT_EQUAL_STRING("out_of_range", err);
    TEST_ASSERT_FALSE(cfg_schema_set(&s_c, "sensor.altitude_m", "abc", &err));
    TEST_ASSERT_EQUAL_STRING("invalid_value", err);
    TEST_ASSERT_EQUAL_MEMORY(&before, &s_c, sizeof(before));
    /* err facoltativo */
    TEST_ASSERT_FALSE(cfg_schema_set(&s_c, "sensor.altitude_m", "abc", NULL));
}

void run_config_schema_tests(void)
{
    RUN_TEST(test_default);
    RUN_TEST(test_tabella_chiavi);
    RUN_TEST(test_chiave_ignota);
    RUN_TEST(test_stringhe_e_lunghezze);
    RUN_TEST(test_hostname);
    RUN_TEST(test_ipv4);
    RUN_TEST(test_ip_statico_parziale);
    RUN_TEST(test_mqtt);
    RUN_TEST(test_measure_mode);
    RUN_TEST(test_temp_offset);
    RUN_TEST(test_altitude);
    RUN_TEST(test_booleani);
    RUN_TEST(test_asc);
    RUN_TEST(test_publish_interval_range);
    RUN_TEST(test_publish_interval_multiplo);
    RUN_TEST(test_validate_vuoti);
    RUN_TEST(test_format);
    RUN_TEST(test_format_roundtrip);
    RUN_TEST(test_diff_gruppi);
    RUN_TEST(test_gruppi_testo);
    RUN_TEST(test_set_fallito_non_modifica);
}
