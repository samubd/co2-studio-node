/* Test della parte pura di mqttnode (spec 003 T1): topic, `set`, JSON in uscita, payload dei comandi.
 * Valori finti: nessun host, SSID o credenziale reale. */
#include <stdio.h>
#include <string.h>

#include "unity.h"
#include "cJSON.h"

#include "mqttnode.h"
#include "mqttnode_conn.h"

#define BASE "co2/co2-a1b2c3"
#define DEVID "co2-a1b2c3"

static node_config_t s_cur, s_out;

static void fresh(void)
{
    cfg_schema_defaults(&s_cur, DEVID);
    s_out = s_cur;
}

/* ------------------------------------------------------------------------------------------ topic */

static void check_topic(int (*fn)(char *, size_t, const char *), const char *expected)
{
    char b[MQTTNODE_TOPIC_MAX];
    int n = fn(b, sizeof(b), BASE);
    TEST_ASSERT_EQUAL_INT((int)strlen(expected), n);
    TEST_ASSERT_EQUAL_STRING(expected, b);
}

static void test_topic_fissi(void)
{
    check_topic(mqttnode_topic_status, BASE "/status");
    check_topic(mqttnode_topic_telemetry, BASE "/telemetry");
    check_topic(mqttnode_topic_config, BASE "/config");
    check_topic(mqttnode_topic_set, BASE "/set");
    check_topic(mqttnode_topic_set_result, BASE "/set/result");
}

static void test_topic_comandi(void)
{
    char b[MQTTNODE_TOPIC_MAX];
    TEST_ASSERT_GREATER_THAN(0, mqttnode_topic_cmd(b, sizeof(b), BASE, MQTTNODE_CMD_AMBIENT_PRESSURE));
    TEST_ASSERT_EQUAL_STRING(BASE "/cmd/ambient_pressure", b);
    mqttnode_topic_cmd(b, sizeof(b), BASE, MQTTNODE_CMD_FRC);
    TEST_ASSERT_EQUAL_STRING(BASE "/cmd/frc", b);
    mqttnode_topic_cmd(b, sizeof(b), BASE, MQTTNODE_CMD_REBOOT);
    TEST_ASSERT_EQUAL_STRING(BASE "/cmd/reboot", b);
    mqttnode_topic_cmd(b, sizeof(b), BASE, MQTTNODE_CMD_OTA);
    TEST_ASSERT_EQUAL_STRING(BASE "/cmd/ota", b);
    mqttnode_topic_cmd(b, sizeof(b), BASE, MQTTNODE_CMD_SENSOR_FACTORY_RESET);
    TEST_ASSERT_EQUAL_STRING(BASE "/cmd/sensor_factory_reset", b);
    mqttnode_topic_cmd(b, sizeof(b), BASE, MQTTNODE_CMD_GET_CONFIG);
    TEST_ASSERT_EQUAL_STRING(BASE "/cmd/get_config", b);
    mqttnode_topic_cmd(b, sizeof(b), BASE, MQTTNODE_CMD_SET);
    TEST_ASSERT_EQUAL_STRING(BASE "/set", b);

    mqttnode_topic_cmd_result(b, sizeof(b), BASE, MQTTNODE_CMD_FRC);
    TEST_ASSERT_EQUAL_STRING(BASE "/cmd/frc/result", b);
    mqttnode_topic_cmd_result(b, sizeof(b), BASE, MQTTNODE_CMD_SENSOR_FACTORY_RESET);
    TEST_ASSERT_EQUAL_STRING(BASE "/cmd/sensor_factory_reset/result", b);
    mqttnode_topic_cmd_result(b, sizeof(b), BASE, MQTTNODE_CMD_SET);
    TEST_ASSERT_EQUAL_STRING(BASE "/set/result", b);

    TEST_ASSERT_EQUAL_INT(-1, mqttnode_topic_cmd(b, sizeof(b), BASE, MQTTNODE_CMD_UNKNOWN));
    TEST_ASSERT_EQUAL_STRING("", b);
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_topic_cmd_result(b, sizeof(b), BASE, MQTTNODE_CMD_UNKNOWN));
}

static void test_topic_discovery(void)
{
    char b[MQTTNODE_TOPIC_MAX];
    TEST_ASSERT_GREATER_THAN(0, mqttnode_topic_discovery(b, sizeof(b), DEVID, MQTTNODE_SENSOR_CO2));
    TEST_ASSERT_EQUAL_STRING("homeassistant/sensor/" DEVID "/co2/config", b);
    mqttnode_topic_discovery(b, sizeof(b), DEVID, MQTTNODE_SENSOR_TEMPERATURE);
    TEST_ASSERT_EQUAL_STRING("homeassistant/sensor/" DEVID "/temperature/config", b);
    mqttnode_topic_discovery(b, sizeof(b), DEVID, MQTTNODE_SENSOR_HUMIDITY);
    TEST_ASSERT_EQUAL_STRING("homeassistant/sensor/" DEVID "/humidity/config", b);
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_topic_discovery(b, sizeof(b), DEVID, MQTTNODE_SENSOR_COUNT));
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_topic_discovery(b, sizeof(b), "", MQTTNODE_SENSOR_CO2));
}

static void test_topic_troncamento(void)
{
    /* buffer piccolo: errore esplicito, stringa vuota, nessuna scrittura oltre n (sentinella) */
    char b[16 + 4];
    memset(b, 'X', sizeof(b));
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_topic_status(b, 16, BASE));
    TEST_ASSERT_EQUAL_STRING("", b);
    for (int i = 16; i < 20; i++) {
        TEST_ASSERT_EQUAL_CHAR('X', b[i]);
    }
    /* esattamente la lunghezza + NUL ci sta; uno in meno no */
    char ok[sizeof(BASE "/status")];
    TEST_ASSERT_EQUAL_INT((int)strlen(BASE "/status"), mqttnode_topic_status(ok, sizeof(ok), BASE));
    char ko[sizeof(BASE "/status") - 1];
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_topic_status(ko, sizeof(ko), BASE));
    /* n = 0 e buffer NULL non crashano */
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_topic_status(b, 0, BASE));
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_topic_status(NULL, 0, BASE));
}

static void test_topic_base_limite(void)
{
    char base64[65], base65[66], b[MQTTNODE_TOPIC_MAX];
    memset(base64, 'a', 64);
    base64[64] = '\0';
    memset(base65, 'a', 65);
    base65[65] = '\0';
    /* base al massimo (64) + il suffisso piu' lungo ci sta nel buffer consigliato */
    TEST_ASSERT_GREATER_THAN(0, mqttnode_topic_cmd_result(b, sizeof(b), base64, MQTTNODE_CMD_SENSOR_FACTORY_RESET));
    TEST_ASSERT_LESS_THAN(MQTTNODE_TOPIC_MAX, (int)strlen(b) + 1);
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_topic_status(b, sizeof(b), base65));
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_topic_status(b, sizeof(b), ""));
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_topic_status(b, sizeof(b), NULL));
    char longid[MQTTNODE_DEVICE_ID_MAX + 2];
    memset(longid, 'd', sizeof(longid));
    longid[sizeof(longid) - 1] = '\0';
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_topic_discovery(b, sizeof(b), longid, MQTTNODE_SENSOR_CO2));
}

static mqttnode_cmd_t cls(const char *topic)
{
    return mqttnode_topic_classify(BASE, topic, strlen(topic));
}

static void test_riconoscimento_topic(void)
{
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_SET, cls(BASE "/set"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_AMBIENT_PRESSURE, cls(BASE "/cmd/ambient_pressure"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_FRC, cls(BASE "/cmd/frc"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_REBOOT, cls(BASE "/cmd/reboot"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_OTA, cls(BASE "/cmd/ota"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_SENSOR_FACTORY_RESET, cls(BASE "/cmd/sensor_factory_reset"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_GET_CONFIG, cls(BASE "/cmd/get_config"));
    /* uscite, altri nodi, prefissi, suffissi: sconosciuti */
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_UNKNOWN, cls(BASE "/set/result"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_UNKNOWN, cls(BASE "/cmd/frc/result"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_UNKNOWN, cls(BASE "/cmd/nope"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_UNKNOWN, cls(BASE "/cmd/"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_UNKNOWN, cls(BASE "/cmd/frcx"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_UNKNOWN, cls(BASE "/status"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_UNKNOWN, cls(BASE "/telemetry"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_UNKNOWN, cls(BASE));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_UNKNOWN, cls("co2/co2-ffffff/set"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_UNKNOWN, cls(BASE "x/set"));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_UNKNOWN, cls(""));
    /* topic non NUL-terminato: conta la lunghezza, non il NUL */
    const char raw[] = BASE "/cmd/frc/result";
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_FRC, mqttnode_topic_classify(BASE, raw, strlen(BASE "/cmd/frc")));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_UNKNOWN, mqttnode_topic_classify(NULL, raw, 5));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_CMD_UNKNOWN, mqttnode_topic_classify(BASE, NULL, 5));
}

static void test_nomi(void)
{
    TEST_ASSERT_EQUAL_STRING("frc", mqttnode_cmd_name(MQTTNODE_CMD_FRC));
    TEST_ASSERT_EQUAL_STRING("set", mqttnode_cmd_name(MQTTNODE_CMD_SET));
    TEST_ASSERT_NULL(mqttnode_cmd_name(MQTTNODE_CMD_UNKNOWN));
    TEST_ASSERT_EQUAL_STRING("humidity", mqttnode_sensor_name(MQTTNODE_SENSOR_HUMIDITY));
    TEST_ASSERT_NULL(mqttnode_sensor_name(MQTTNODE_SENSOR_COUNT));
}

/* ------------------------------------------------------------------------------------------ set */

static bool apply(const char *json, uint32_t *groups, const char **err)
{
    s_out = s_cur;
    return mqttnode_set_apply(&s_cur, json, strlen(json), &s_out, groups, err);
}

/* Fallimento: errore atteso, uscita e gruppi intatti (tutto o niente). */
static void apply_fails(const char *json, const char *expected_err)
{
    fresh();
    node_config_t before_out = s_out;
    uint32_t groups = 0xAAu;
    const char *err = NULL;
    char msg[160];
    snprintf(msg, sizeof(msg), "set %s doveva fallire", json);
    TEST_ASSERT_FALSE_MESSAGE(apply(json, &groups, &err), msg);
    TEST_ASSERT_NOT_NULL(err);
    snprintf(msg, sizeof(msg), "set %s: errore '%s', atteso '%s'", json, err, expected_err);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(expected_err, err, msg);
    TEST_ASSERT_NULL(strchr(err, ' '));
    TEST_ASSERT_EQUAL_UINT32(0xAAu, groups);
    TEST_ASSERT_EQUAL_MEMORY(&before_out, &s_out, sizeof(s_out));
}

static void test_set_una_chiave(void)
{
    fresh();
    uint32_t g = 0;
    const char *err = NULL;
    TEST_ASSERT_TRUE(apply("{\"altitude_m\": 120}", &g, &err));
    TEST_ASSERT_EQUAL_UINT16(120, s_out.altitude_m);
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_SENSOR, g);
    /* l'ingresso non cambia: la modifica e' su una copia */
    TEST_ASSERT_EQUAL_UINT16(0, s_cur.altitude_m);
}

static void test_set_piu_chiavi(void)
{
    fresh();
    uint32_t g = 0;
    const char *err = NULL;
    const char *j = "{\"measure_mode\":\"periodic\",\"temp_offset_c\":2.5,\"asc_enabled\":false,"
                    "\"asc_target_ppm\":410,\"publish_interval_s\":60,\"ha_discovery\":true}";
    TEST_ASSERT_TRUE(apply(j, &g, &err));
    TEST_ASSERT_EQUAL_INT(CFG_MODE_PERIODIC, s_out.measure_mode);
    TEST_ASSERT_EQUAL_FLOAT(2.5f, s_out.temp_offset_c);
    TEST_ASSERT_FALSE(s_out.asc_enabled);
    TEST_ASSERT_EQUAL_UINT16(410, s_out.asc_target_ppm);
    TEST_ASSERT_EQUAL_UINT16(60, s_out.publish_interval_s);
    TEST_ASSERT_TRUE(s_out.ha_discovery);
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_SENSOR | CFG_GROUP_TELEMETRY | CFG_GROUP_HA, g);
}

static void test_set_gruppi_e_nessun_cambiamento(void)
{
    fresh();
    uint32_t g = 0xFFu;
    const char *err = NULL;
    TEST_ASSERT_TRUE(apply("{\"publish_interval_s\":600}", &g, &err));
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_TELEMETRY, g);
    TEST_ASSERT_TRUE(apply("{\"ha_discovery\":true}", &g, &err));
    TEST_ASSERT_EQUAL_UINT32(CFG_GROUP_HA, g);
    /* stesso valore dei default: ok, nessun gruppo cambiato */
    TEST_ASSERT_TRUE(apply("{\"altitude_m\":0,\"publish_interval_s\":300}", &g, &err));
    TEST_ASSERT_EQUAL_UINT32(0, g);
    /* err e groups facoltativi */
    TEST_ASSERT_TRUE(mqttnode_set_apply(&s_cur, "{\"altitude_m\":5}", 16, &s_out, NULL, NULL));
}

static void test_set_json_non_valido(void)
{
    apply_fails("", "invalid_json");
    apply_fails("   ", "invalid_json");
    apply_fails("{altitude_m:1}", "invalid_json");
    apply_fails("{\"altitude_m\":1", "invalid_json");
    apply_fails("{\"altitude_m\":1} x", "invalid_json");
    apply_fails("[1,2]", "not_an_object");
    apply_fails("42", "not_an_object");
    apply_fails("\"altitude_m\"", "not_an_object");
    apply_fails("null", "not_an_object");
    apply_fails("{}", "empty");
}

static void test_set_chiave_ignota(void)
{
    apply_fails("{\"foo\":1}", "unknown_key");
    apply_fails("{\"altitude_m\":100,\"foo\":1}", "unknown_key"); /* tutto o niente: altitude_m non si applica */
    apply_fails("{\"retain_telemetry\":true}", "unknown_key");    /* eliminata da ADR-0004 */
    apply_fails("{\"asc_initial_period_h\":44}", "unknown_key");  /* solo CLI */
    apply_fails("{\"sensor.altitude_m\":100}", "unknown_key");    /* solo i nomi brevi */
    apply_fails("{\"ha.discovery\":true}", "unknown_key");
    apply_fails("{\"\":1}", "unknown_key");
}

static void test_set_chiavi_di_rete(void)
{
    apply_fails("{\"wifi.ssid\":\"RETE-FINTA\"}", "network_key_forbidden");
    apply_fails("{\"wifi.password\":\"x\"}", "network_key_forbidden");
    apply_fails("{\"net.ip\":\"192.0.2.10\"}", "network_key_forbidden");
    apply_fails("{\"net.hostname\":\"x\"}", "network_key_forbidden");
    apply_fails("{\"mqtt.host\":\"broker.finto.test\"}", "network_key_forbidden");
    apply_fails("{\"mqtt.base_topic\":\"altro\"}", "network_key_forbidden");
    apply_fails("{\"altitude_m\":100,\"mqtt.password\":\"x\"}", "network_key_forbidden");
}

static void test_set_tipo_sbagliato(void)
{
    apply_fails("{\"altitude_m\":\"100\"}", "invalid_type");
    apply_fails("{\"altitude_m\":true}", "invalid_type");
    apply_fails("{\"altitude_m\":null}", "invalid_type");
    apply_fails("{\"altitude_m\":[1]}", "invalid_type");
    apply_fails("{\"temp_offset_c\":\"2.5\"}", "invalid_type");
    apply_fails("{\"publish_interval_s\":false}", "invalid_type");
    apply_fails("{\"asc_target_ppm\":\"420\"}", "invalid_type");
    apply_fails("{\"asc_enabled\":1}", "invalid_type");
    apply_fails("{\"asc_enabled\":\"true\"}", "invalid_type");
    apply_fails("{\"ha_discovery\":0}", "invalid_type");
    apply_fails("{\"measure_mode\":1}", "invalid_type");
    apply_fails("{\"measure_mode\":true}", "invalid_type");
    apply_fails("{\"measure_mode\":{\"a\":1}}", "invalid_type");
}

static void test_set_valore_non_valido_o_fuori_range(void)
{
    apply_fails("{\"altitude_m\":3001}", "out_of_range");
    apply_fails("{\"altitude_m\":100000}", "out_of_range");
    apply_fails("{\"altitude_m\":12.5}", "invalid_value");   /* non intero */
    apply_fails("{\"altitude_m\":-1}", "invalid_value");
    apply_fails("{\"temp_offset_c\":21}", "out_of_range");
    apply_fails("{\"temp_offset_c\":-1}", "invalid_value");
    apply_fails("{\"asc_target_ppm\":399}", "out_of_range");
    apply_fails("{\"asc_target_ppm\":1001}", "out_of_range");
    apply_fails("{\"publish_interval_s\":29}", "out_of_range");
    apply_fails("{\"publish_interval_s\":3601}", "out_of_range");
    apply_fails("{\"measure_mode\":\"single_shot\"}", "invalid_value");
    apply_fails("{\"measure_mode\":\"\"}", "invalid_value");
    apply_fails("{\"altitude_m\":3001,\"asc_enabled\":false}", "out_of_range"); /* asc_enabled non si applica */
    /* limiti inclusi accettati */
    fresh();
    const char *err = NULL;
    TEST_ASSERT_TRUE(apply("{\"altitude_m\":3000,\"temp_offset_c\":20,\"asc_target_ppm\":1000}", NULL, &err));
    TEST_ASSERT_TRUE(apply("{\"altitude_m\":0,\"temp_offset_c\":0,\"asc_target_ppm\":400}", NULL, &err));
}

static void test_set_vincolo_incrociato(void)
{
    /* default: low power, 300 s. 45 non e' multiplo di 30 */
    apply_fails("{\"publish_interval_s\":45}", "interval_not_multiple_of_30");
    /* in periodic 45 e' multiplo di 5; lo stesso JSON con measure_mode low_power no */
    fresh();
    const char *err = NULL;
    TEST_ASSERT_TRUE(apply("{\"measure_mode\":\"periodic\",\"publish_interval_s\":45}", NULL, &err));
    apply_fails("{\"measure_mode\":\"low_power\",\"publish_interval_s\":45}", "interval_not_multiple_of_30");
    /* passare a low power con un intervallo corrente multiplo di 5 ma non di 30: nulla applicato */
    fresh();
    s_cur.measure_mode = CFG_MODE_PERIODIC;
    s_cur.publish_interval_s = 35;
    s_out = s_cur;
    node_config_t snapshot = s_out;
    uint32_t g = 0x55u;
    const char *j = "{\"measure_mode\":\"low_power\",\"altitude_m\":7}";
    TEST_ASSERT_FALSE(mqttnode_set_apply(&s_cur, j, strlen(j), &s_out, &g, &err));
    TEST_ASSERT_EQUAL_STRING("interval_not_multiple_of_30", err);
    TEST_ASSERT_EQUAL_UINT32(0x55u, g);
    TEST_ASSERT_EQUAL_MEMORY(&snapshot, &s_out, sizeof(s_out));
}

static void test_set_non_tocca_i_segreti(void)
{
    fresh();
    snprintf(s_cur.wifi_password, sizeof(s_cur.wifi_password), "%s", "SEGRETO-FINTO");
    snprintf(s_cur.mqtt_host, sizeof(s_cur.mqtt_host), "%s", "broker.finto.test");
    const char *err = NULL;
    TEST_ASSERT_TRUE(apply("{\"altitude_m\":10}", NULL, &err));
    TEST_ASSERT_EQUAL_STRING("SEGRETO-FINTO", s_out.wifi_password);
    TEST_ASSERT_EQUAL_STRING("broker.finto.test", s_out.mqtt_host);
    TEST_ASSERT_EQUAL_UINT32(0, cfg_schema_diff_groups(&s_cur, &s_out) & CFG_GROUP_NETWORK);
}

/* ------------------------------------------------------------------------------------------ JSON in uscita */

static void test_json_telemetria(void)
{
    mqttnode_telemetry_t t = { .co2_ppm = 742.4f, .temperature_c = 22.43f, .humidity_rh = 48.17f,
                               .samples = 10, .rssi_dbm = -58, .uptime_s = 86420 };
    char b[MQTTNODE_JSON_MAX];
    int n = mqttnode_json_telemetry(b, sizeof(b), &t);
    TEST_ASSERT_EQUAL_INT((int)strlen(b), n);
    TEST_ASSERT_EQUAL_STRING("{\"co2_ppm\":742,\"temperature_c\":22.4,\"humidity_rh\":48.2,"
                             "\"samples\":10,\"rssi_dbm\":-58,\"uptime_s\":86420}", b);
    /* arrotondamento al ppm intero e al decimo */
    t.co2_ppm = 742.6f;
    t.temperature_c = 22.46f;
    mqttnode_json_telemetry(b, sizeof(b), &t);
    cJSON *j = cJSON_Parse(b);
    TEST_ASSERT_NOT_NULL(j);
    TEST_ASSERT_EQUAL_DOUBLE(743.0, cJSON_GetObjectItem(j, "co2_ppm")->valuedouble);
    TEST_ASSERT_EQUAL_DOUBLE(22.5, cJSON_GetObjectItem(j, "temperature_c")->valuedouble);
    cJSON_Delete(j);
    /* non ci sta */
    char piccolo[20];
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_json_telemetry(piccolo, sizeof(piccolo), &t));
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_json_telemetry(b, sizeof(b), NULL));
}

static void test_json_config_senza_segreti(void)
{
    fresh();
    snprintf(s_cur.wifi_ssid, sizeof(s_cur.wifi_ssid), "%s", "RETE-FINTA");
    snprintf(s_cur.wifi_password, sizeof(s_cur.wifi_password), "%s", "SEGRETO-WIFI-FINTO");
    snprintf(s_cur.mqtt_host, sizeof(s_cur.mqtt_host), "%s", "broker.finto.test");
    snprintf(s_cur.mqtt_username, sizeof(s_cur.mqtt_username), "%s", "utente-finto");
    snprintf(s_cur.mqtt_password, sizeof(s_cur.mqtt_password), "%s", "SEGRETO-MQTT-FINTO");
    snprintf(s_cur.net_ip, sizeof(s_cur.net_ip), "%s", "192.0.2.77");
    char b[MQTTNODE_JSON_MAX];
    int n = mqttnode_json_config(b, sizeof(b), &s_cur, DEVID);
    TEST_ASSERT_GREATER_THAN(0, n);
    TEST_ASSERT_EQUAL_INT((int)strlen(b), n);
    TEST_ASSERT_NULL(strstr(b, "SEGRETO"));
    TEST_ASSERT_NULL(strstr(b, "password"));
    TEST_ASSERT_NULL(strstr(b, "RETE-FINTA"));
    TEST_ASSERT_NULL(strstr(b, "broker.finto"));
    TEST_ASSERT_NULL(strstr(b, "utente-finto"));
    TEST_ASSERT_NULL(strstr(b, "192.0.2.77"));
    cJSON *j = cJSON_Parse(b);
    TEST_ASSERT_NOT_NULL(j);
    TEST_ASSERT_EQUAL_STRING(DEVID, cJSON_GetObjectItem(j, "device_id")->valuestring);
    TEST_ASSERT_EQUAL_STRING(DEVID, cJSON_GetObjectItem(j, "hostname")->valuestring);
    TEST_ASSERT_EQUAL_STRING("co2/" DEVID, cJSON_GetObjectItem(j, "base_topic")->valuestring);
    TEST_ASSERT_EQUAL_STRING("low_power", cJSON_GetObjectItem(j, "measure_mode")->valuestring);
    TEST_ASSERT_EQUAL_DOUBLE(4.0, cJSON_GetObjectItem(j, "temp_offset_c")->valuedouble);
    TEST_ASSERT_EQUAL_DOUBLE(0, cJSON_GetObjectItem(j, "altitude_m")->valuedouble);
    TEST_ASSERT_TRUE(cJSON_IsTrue(cJSON_GetObjectItem(j, "asc_enabled")));
    TEST_ASSERT_EQUAL_DOUBLE(420, cJSON_GetObjectItem(j, "asc_target_ppm")->valuedouble);
    TEST_ASSERT_EQUAL_DOUBLE(44, cJSON_GetObjectItem(j, "asc_initial_period_h")->valuedouble);
    TEST_ASSERT_EQUAL_DOUBLE(156, cJSON_GetObjectItem(j, "asc_standard_period_h")->valuedouble);
    TEST_ASSERT_EQUAL_DOUBLE(300, cJSON_GetObjectItem(j, "publish_interval_s")->valuedouble);
    TEST_ASSERT_TRUE(cJSON_IsFalse(cJSON_GetObjectItem(j, "ha_discovery")));
    cJSON_Delete(j);
    char piccolo[40];
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_json_config(piccolo, sizeof(piccolo), &s_cur, DEVID));
}

static void test_json_config_rientra_in_set(void)
{
    /* i valori della config pubblicata sono accettati da `set` (stesse chiavi e tipi), tranne device_id/hostname/
     * base_topic/periodi ASC che sono sola lettura */
    fresh();
    char b[MQTTNODE_JSON_MAX];
    mqttnode_json_config(b, sizeof(b), &s_cur, DEVID);
    cJSON *j = cJSON_Parse(b);
    TEST_ASSERT_NOT_NULL(j);
    cJSON_DeleteItemFromObject(j, "device_id");
    cJSON_DeleteItemFromObject(j, "hostname");
    cJSON_DeleteItemFromObject(j, "base_topic");
    cJSON_DeleteItemFromObject(j, "asc_initial_period_h");
    cJSON_DeleteItemFromObject(j, "asc_standard_period_h");
    char *txt = cJSON_PrintUnformatted(j);
    TEST_ASSERT_NOT_NULL(txt);
    const char *err = NULL;
    uint32_t g = 1;
    TEST_ASSERT_TRUE(apply(txt, &g, &err));
    TEST_ASSERT_EQUAL_UINT32(0, g);
    cJSON_free(txt);
    cJSON_Delete(j);
}

static void test_json_esiti(void)
{
    char b[MQTTNODE_JSON_MAX];
    TEST_ASSERT_EQUAL_INT(11, mqttnode_json_ok(b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("{\"ok\":true}", b);
    mqttnode_json_ok_int(b, sizeof(b), "correction_ppm", -12);
    TEST_ASSERT_EQUAL_STRING("{\"ok\":true,\"correction_ppm\":-12}", b);
    mqttnode_json_ok_str(b, sizeof(b), "version", "0.3.0");
    TEST_ASSERT_EQUAL_STRING("{\"ok\":true,\"version\":\"0.3.0\"}", b);
    int n = mqttnode_json_error(b, sizeof(b), "out_of_range");
    TEST_ASSERT_EQUAL_INT((int)strlen(b), n);
    TEST_ASSERT_EQUAL_STRING("{\"ok\":false,\"error\":\"out_of_range\"}", b);
    /* virgolette nel messaggio: JSON ancora valido */
    mqttnode_json_error(b, sizeof(b), "bad \"x\"");
    cJSON *j = cJSON_Parse(b);
    TEST_ASSERT_NOT_NULL(j);
    TEST_ASSERT_EQUAL_STRING("bad \"x\"", cJSON_GetObjectItem(j, "error")->valuestring);
    cJSON_Delete(j);
    char piccolo[8];
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_json_ok(piccolo, sizeof(piccolo)));
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_json_error(piccolo, sizeof(piccolo), "out_of_range"));
}

static const char *str_of(cJSON *j, const char *k)
{
    cJSON *it = cJSON_GetObjectItem(j, k);
    TEST_ASSERT_NOT_NULL_MESSAGE(it, k);
    TEST_ASSERT_TRUE_MESSAGE(cJSON_IsString(it), k);
    return it->valuestring;
}

static void check_discovery(mqttnode_sensor_t s, const char *name, const char *cls_, const char *unit, const char *tmpl)
{
    char b[MQTTNODE_DISCOVERY_MAX];
    int n = mqttnode_json_discovery(b, sizeof(b), s, "co2/" DEVID, DEVID, "0.3.0-test");
    TEST_ASSERT_GREATER_THAN(0, n);
    TEST_ASSERT_EQUAL_INT((int)strlen(b), n);
    cJSON *j = cJSON_Parse(b);
    TEST_ASSERT_NOT_NULL(j);
    char uid[64];
    snprintf(uid, sizeof(uid), DEVID "_%s", name);
    TEST_ASSERT_EQUAL_STRING(uid, str_of(j, "unique_id"));
    TEST_ASSERT_EQUAL_STRING("co2/" DEVID "/telemetry", str_of(j, "state_topic"));
    TEST_ASSERT_EQUAL_STRING(tmpl, str_of(j, "value_template"));
    TEST_ASSERT_EQUAL_STRING("co2/" DEVID "/status", str_of(j, "availability_topic"));
    TEST_ASSERT_EQUAL_STRING("online", str_of(j, "payload_available"));
    TEST_ASSERT_EQUAL_STRING("offline", str_of(j, "payload_not_available"));
    TEST_ASSERT_EQUAL_STRING(cls_, str_of(j, "device_class"));
    TEST_ASSERT_EQUAL_STRING(unit, str_of(j, "unit_of_measurement"));
    TEST_ASSERT_EQUAL_STRING("measurement", str_of(j, "state_class"));
    TEST_ASSERT_TRUE(strlen(str_of(j, "name")) > 0);
    cJSON *dev = cJSON_GetObjectItem(j, "device");
    TEST_ASSERT_TRUE(cJSON_IsObject(dev));
    cJSON *ids = cJSON_GetObjectItem(dev, "identifiers");
    TEST_ASSERT_TRUE(cJSON_IsArray(ids));
    TEST_ASSERT_EQUAL_INT(1, cJSON_GetArraySize(ids));
    TEST_ASSERT_EQUAL_STRING(DEVID, cJSON_GetArrayItem(ids, 0)->valuestring);
    TEST_ASSERT_EQUAL_STRING("SCD41 + S2 mini", str_of(dev, "model"));
    TEST_ASSERT_EQUAL_STRING("0.3.0-test", str_of(dev, "sw_version"));
    TEST_ASSERT_EQUAL_STRING(DEVID, str_of(dev, "name"));
    cJSON_Delete(j);
}

static void test_json_discovery(void)
{
    check_discovery(MQTTNODE_SENSOR_CO2, "co2", "carbon_dioxide", "ppm", "{{ value_json.co2_ppm }}");
    check_discovery(MQTTNODE_SENSOR_TEMPERATURE, "temperature", "temperature", "\xc2\xb0" "C", "{{ value_json.temperature_c }}");
    check_discovery(MQTTNODE_SENSOR_HUMIDITY, "humidity", "humidity", "%", "{{ value_json.humidity_rh }}");
}

static void test_json_discovery_limiti(void)
{
    char b[MQTTNODE_DISCOVERY_MAX], piccolo[64];
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_json_discovery(piccolo, sizeof(piccolo), MQTTNODE_SENSOR_CO2, "co2/" DEVID, DEVID, "1"));
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_json_discovery(b, sizeof(b), MQTTNODE_SENSOR_COUNT, "co2/" DEVID, DEVID, "1"));
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_json_discovery(b, sizeof(b), MQTTNODE_SENSOR_CO2, "", DEVID, "1"));
    TEST_ASSERT_EQUAL_INT(-1, mqttnode_json_discovery(b, sizeof(b), MQTTNODE_SENSOR_CO2, "co2/" DEVID, "", "1"));
    /* con base di 64 caratteri il buffer consigliato basta ancora */
    char base64[65];
    memset(base64, 'a', 64);
    base64[64] = '\0';
    TEST_ASSERT_GREATER_THAN(0, mqttnode_json_discovery(b, sizeof(b), MQTTNODE_SENSOR_TEMPERATURE, base64, DEVID, "0.3.0-test"));
}

/* ------------------------------------------------------------------------------------------ comandi */

static bool pressure(const char *p, uint16_t *v, const char **err)
{
    return mqttnode_parse_ambient_pressure(p, strlen(p), v, err);
}

static void test_cmd_pressione(void)
{
    uint16_t v = 0;
    const char *err = NULL;
    TEST_ASSERT_TRUE(pressure("1013", &v, &err));
    TEST_ASSERT_EQUAL_UINT16(1013, v);
    TEST_ASSERT_TRUE(pressure(" 1013.4 \n", &v, &err));
    TEST_ASSERT_EQUAL_UINT16(1013, v);
    TEST_ASSERT_TRUE(pressure("1013.5", &v, &err));
    TEST_ASSERT_EQUAL_UINT16(1014, v);
    TEST_ASSERT_TRUE(pressure("700", &v, &err));
    TEST_ASSERT_EQUAL_UINT16(700, v);
    TEST_ASSERT_TRUE(pressure("1200", &v, &err));
    TEST_ASSERT_EQUAL_UINT16(1200, v);
    v = 55;
    TEST_ASSERT_FALSE(pressure("699", &v, &err));
    TEST_ASSERT_EQUAL_STRING("out_of_range", err);
    TEST_ASSERT_FALSE(pressure("699.4", &v, &err));
    TEST_ASSERT_EQUAL_STRING("out_of_range", err);
    TEST_ASSERT_FALSE(pressure("1201", &v, &err));
    TEST_ASSERT_EQUAL_STRING("out_of_range", err);
    TEST_ASSERT_FALSE(pressure("-5", &v, &err));
    TEST_ASSERT_EQUAL_STRING("out_of_range", err);
    TEST_ASSERT_FALSE(pressure("1e9", &v, &err));
    TEST_ASSERT_EQUAL_STRING("out_of_range", err);
    TEST_ASSERT_FALSE(pressure("abc", &v, &err));
    TEST_ASSERT_EQUAL_STRING("invalid_json", err);
    TEST_ASSERT_FALSE(pressure("", &v, &err));
    TEST_ASSERT_EQUAL_STRING("invalid_json", err);
    TEST_ASSERT_FALSE(pressure("\"1013\"", &v, &err));
    TEST_ASSERT_EQUAL_STRING("invalid_type", err);
    TEST_ASSERT_FALSE(pressure("{\"hpa\":1013}", &v, &err));
    TEST_ASSERT_EQUAL_STRING("invalid_type", err);
    TEST_ASSERT_FALSE(pressure("true", &v, &err));
    TEST_ASSERT_EQUAL_STRING("invalid_type", err);
    TEST_ASSERT_EQUAL_UINT16(55, v); /* mai scritto in caso di errore */
}

static bool frc(const char *p, uint16_t *v, const char **err)
{
    return mqttnode_parse_frc(p, strlen(p), v, err);
}

static void test_cmd_frc(void)
{
    uint16_t v = 0;
    const char *err = NULL;
    TEST_ASSERT_TRUE(frc("{\"target_ppm\": 420}", &v, &err));
    TEST_ASSERT_EQUAL_UINT16(420, v);
    TEST_ASSERT_TRUE(frc("{\"target_ppm\":400}", &v, &err));
    TEST_ASSERT_EQUAL_UINT16(400, v);
    TEST_ASSERT_TRUE(frc("{\"target_ppm\":2000,\"altro\":1}", &v, &err));
    TEST_ASSERT_EQUAL_UINT16(2000, v);
    v = 77;
    TEST_ASSERT_FALSE(frc("{\"target_ppm\":399}", &v, &err));
    TEST_ASSERT_EQUAL_STRING("out_of_range", err);
    TEST_ASSERT_FALSE(frc("{\"target_ppm\":2001}", &v, &err));
    TEST_ASSERT_EQUAL_STRING("out_of_range", err);
    TEST_ASSERT_FALSE(frc("{\"target_ppm\":-400}", &v, &err));
    TEST_ASSERT_EQUAL_STRING("out_of_range", err);
    TEST_ASSERT_FALSE(frc("{\"target_ppm\":420.5}", &v, &err));
    TEST_ASSERT_EQUAL_STRING("invalid_type", err); /* deve essere intero */
    TEST_ASSERT_FALSE(frc("{\"target_ppm\":\"420\"}", &v, &err));
    TEST_ASSERT_EQUAL_STRING("invalid_type", err);
    TEST_ASSERT_FALSE(frc("{\"target_ppm\":true}", &v, &err));
    TEST_ASSERT_EQUAL_STRING("invalid_type", err);
    TEST_ASSERT_FALSE(frc("{}", &v, &err));
    TEST_ASSERT_EQUAL_STRING("missing_field", err);
    TEST_ASSERT_FALSE(frc("{\"ppm\":420}", &v, &err));
    TEST_ASSERT_EQUAL_STRING("missing_field", err);
    TEST_ASSERT_FALSE(frc("420", &v, &err));
    TEST_ASSERT_EQUAL_STRING("not_an_object", err);
    TEST_ASSERT_FALSE(frc("{target_ppm:420}", &v, &err));
    TEST_ASSERT_EQUAL_STRING("invalid_json", err);
    TEST_ASSERT_FALSE(frc("", &v, &err));
    TEST_ASSERT_EQUAL_STRING("invalid_json", err);
    TEST_ASSERT_EQUAL_UINT16(77, v);
}

static bool sfr(const char *p, const char **err)
{
    return mqttnode_parse_sensor_factory_reset(p, strlen(p), err);
}

static void test_cmd_factory_reset(void)
{
    const char *err = NULL;
    TEST_ASSERT_TRUE(sfr("{\"confirm\":true}", &err));
    TEST_ASSERT_TRUE(sfr(" { \"confirm\" : true } ", &err));
    TEST_ASSERT_FALSE(sfr("{\"confirm\":false}", &err));
    TEST_ASSERT_EQUAL_STRING("confirm_required", err);
    TEST_ASSERT_FALSE(sfr("{\"confirm\":\"true\"}", &err));
    TEST_ASSERT_EQUAL_STRING("confirm_required", err);
    TEST_ASSERT_FALSE(sfr("{\"confirm\":1}", &err));
    TEST_ASSERT_EQUAL_STRING("confirm_required", err);
    TEST_ASSERT_FALSE(sfr("{}", &err));
    TEST_ASSERT_EQUAL_STRING("confirm_required", err);
    TEST_ASSERT_FALSE(sfr("", &err)); /* payload vuoto: mai un reset implicito */
    TEST_ASSERT_EQUAL_STRING("confirm_required", err);
    TEST_ASSERT_FALSE(sfr("true", &err));
    TEST_ASSERT_EQUAL_STRING("confirm_required", err);
    TEST_ASSERT_FALSE(sfr("{confirm:true}", &err));
    TEST_ASSERT_EQUAL_STRING("invalid_json", err);
}

static bool ota(const char *p, char *url, size_t n, const char **err)
{
    return mqttnode_parse_ota(p, strlen(p), url, n, err);
}

static void test_cmd_ota(void)
{
    char url[MQTTNODE_OTA_URL_MAX + 1];
    const char *err = NULL;
    TEST_ASSERT_TRUE(ota("{\"url\":\"http://192.0.2.10:8000/node.bin\"}", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("http://192.0.2.10:8000/node.bin", url);
    TEST_ASSERT_TRUE(ota("{\"url\":\"https://host.finto.test/fw/node.bin\"}", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("https://host.finto.test/fw/node.bin", url);
    strcpy(url, "invariato");
    TEST_ASSERT_FALSE(ota("{\"url\":\"ftp://host.finto.test/node.bin\"}", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("invalid_url", err);
    TEST_ASSERT_FALSE(ota("{\"url\":\"file:///etc/passwd\"}", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("invalid_url", err);
    TEST_ASSERT_FALSE(ota("{\"url\":\"host.finto.test/node.bin\"}", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("invalid_url", err);
    TEST_ASSERT_FALSE(ota("{\"url\":\"http://\"}", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("invalid_url", err);
    TEST_ASSERT_FALSE(ota("{\"url\":\"https:///node.bin\"}", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("invalid_url", err);
    TEST_ASSERT_FALSE(ota("{\"url\":\"http://host.finto.test/a b.bin\"}", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("invalid_url", err);
    TEST_ASSERT_FALSE(ota("{\"url\":\"HTTP://host.finto.test/x\"}", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("invalid_url", err); /* schema solo minuscolo */
    TEST_ASSERT_FALSE(ota("{\"url\":\"\"}", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("invalid_url", err);
    TEST_ASSERT_FALSE(ota("{\"url\":5}", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("invalid_type", err);
    TEST_ASSERT_FALSE(ota("{}", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("missing_field", err);
    TEST_ASSERT_FALSE(ota("\"http://host.finto.test/x\"", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("not_an_object", err);
    TEST_ASSERT_FALSE(ota("non json", url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("invalid_json", err);
    TEST_ASSERT_EQUAL_STRING("invariato", url); /* url intatto in caso di errore */
}

static void test_cmd_ota_lunghezza(void)
{
    char json[MQTTNODE_OTA_URL_MAX + 64], url[MQTTNODE_OTA_URL_MAX + 1], u[MQTTNODE_OTA_URL_MAX + 8];
    const char *err = NULL;
    /* esattamente MQTTNODE_OTA_URL_MAX caratteri: ok */
    memset(u, 'a', sizeof(u));
    memcpy(u, "http://h/", 9);
    u[MQTTNODE_OTA_URL_MAX] = '\0';
    snprintf(json, sizeof(json), "{\"url\":\"%s\"}", u);
    TEST_ASSERT_TRUE(ota(json, url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_INT(MQTTNODE_OTA_URL_MAX, (int)strlen(url));
    /* uno in piu': too_long */
    u[MQTTNODE_OTA_URL_MAX] = 'a';
    u[MQTTNODE_OTA_URL_MAX + 1] = '\0';
    snprintf(json, sizeof(json), "{\"url\":\"%s\"}", u);
    TEST_ASSERT_FALSE(ota(json, url, sizeof(url), &err));
    TEST_ASSERT_EQUAL_STRING("too_long", err);
    /* buffer del chiamante troppo piccolo: too_long, nessun overflow */
    char piccolo[16 + 4];
    memset(piccolo, 'X', sizeof(piccolo));
    TEST_ASSERT_FALSE(ota("{\"url\":\"http://192.0.2.10:8000/node.bin\"}", piccolo, 16, &err));
    TEST_ASSERT_EQUAL_STRING("too_long", err);
    for (int i = 16; i < 20; i++) {
        TEST_ASSERT_EQUAL_CHAR('X', piccolo[i]);
    }
}

static void test_profondita_json(void)
{
    char deep[600];
    memset(deep, '[', 500);
    deep[500] = '\0';
    TEST_ASSERT_FALSE(mqttnode_json_depth_ok(deep, strlen(deep)));
    const char *err = NULL;
    uint16_t hpa;
    TEST_ASSERT_FALSE(mqttnode_parse_ambient_pressure(deep, strlen(deep), &hpa, &err));
    TEST_ASSERT_EQUAL_STRING("invalid_json", err);
    node_config_t cur, out;
    uint32_t g;
    cfg_schema_defaults(&cur, "co2-a1b2c3");
    TEST_ASSERT_FALSE(mqttnode_set_apply(&cur, deep, strlen(deep), &out, &g, &err));
    TEST_ASSERT_EQUAL_STRING("invalid_json", err);

    const char *flat = "{\"asc_enabled\":true}";
    TEST_ASSERT_TRUE(mqttnode_json_depth_ok(flat, strlen(flat)));
    TEST_ASSERT_TRUE(mqttnode_set_apply(&cur, flat, strlen(flat), &out, &g, &err));
    const char *strpar = "{\"url\":\"http://x/[[[[[[\"}";
    TEST_ASSERT_TRUE(mqttnode_json_depth_ok(strpar, strlen(strpar)));
    const char *esc = "{\"a\":\"\\\"[[[[[[\\\\\"}"; /* "\"[[[[[[\\" : virgolette e backslash dentro la stringa */
    TEST_ASSERT_TRUE(mqttnode_json_depth_ok(esc, strlen(esc)));
    const char *at = "[[[[1]]]]";
    TEST_ASSERT_TRUE(mqttnode_json_depth_ok(at, strlen(at)));
    const char *over = "[[[[[1]]]]]";
    TEST_ASSERT_FALSE(mqttnode_json_depth_ok(over, strlen(over)));
    const char *mix = "{\"a\":[{\"b\":[1]}]}"; /* profondita' 4 */
    TEST_ASSERT_TRUE(mqttnode_json_depth_ok(mix, strlen(mix)));
}

static void test_conn_backoff_e_stati(void)
{
    mqttnode_conn_t c;
    mqttnode_conn_init(&c);
    TEST_ASSERT_EQUAL_STRING("disabled", mqttnode_conn_state_name(c.state));
    TEST_ASSERT_FALSE(mqttnode_conn_can_publish(&c));
    uint32_t att = 99;
    TEST_ASSERT_EQUAL_UINT32(0, mqttnode_conn_on_lost(&c, &att)); /* disabilitato: nessun tentativo */
    TEST_ASSERT_EQUAL_UINT32(0, att);
    mqttnode_conn_begin(&c);
    TEST_ASSERT_EQUAL_STRING("connecting", mqttnode_conn_state_name(c.state));
    TEST_ASSERT_FALSE(mqttnode_conn_can_publish(&c));
    static const uint32_t exp[] = { 5, 10, 30, 60, 60, 60 };
    for (uint32_t i = 0; i < 6; i++) {
        TEST_ASSERT_EQUAL_UINT32(exp[i], mqttnode_conn_on_lost(&c, &att));
        TEST_ASSERT_EQUAL_UINT32(i + 1, att);
        TEST_ASSERT_FALSE(mqttnode_conn_can_publish(&c));
    }
    TEST_ASSERT_TRUE(mqttnode_conn_on_connected(&c)); /* prima connessione */
    TEST_ASSERT_TRUE(mqttnode_conn_can_publish(&c));
    TEST_ASSERT_EQUAL_STRING("connected", mqttnode_conn_state_name(c.state));
    TEST_ASSERT_EQUAL_UINT32(0, c.reconnects);
    TEST_ASSERT_EQUAL_UINT32(5, mqttnode_conn_on_lost(&c, &att)); /* il backoff riparte da 5 */
    TEST_ASSERT_EQUAL_UINT32(1, att);
    TEST_ASSERT_FALSE(mqttnode_conn_on_connected(&c));
    TEST_ASSERT_EQUAL_UINT32(1, c.reconnects);
    mqttnode_conn_stop(&c); /* link giu' */
    TEST_ASSERT_EQUAL_STRING("disabled", mqttnode_conn_state_name(c.state));
    TEST_ASSERT_EQUAL_UINT32(1, c.reconnects); /* il contatore sopravvive */
    mqttnode_conn_begin(&c);
    TEST_ASSERT_FALSE(mqttnode_conn_on_connected(&c)); /* non e' piu' la prima */
    TEST_ASSERT_EQUAL_UINT32(2, c.reconnects);
}

static void test_azione_in_ingresso_retained(void)
{
    TEST_ASSERT_EQUAL(MQTTNODE_IN_EXECUTE, mqttnode_incoming_action(false, 0));  /* reboot / get_config vuoti */
    TEST_ASSERT_EQUAL(MQTTNODE_IN_EXECUTE, mqttnode_incoming_action(false, 20));
    TEST_ASSERT_EQUAL(MQTTNODE_IN_IGNORE_CLEAR, mqttnode_incoming_action(true, 1));
    TEST_ASSERT_EQUAL(MQTTNODE_IN_IGNORE_CLEAR, mqttnode_incoming_action(true, 1024));
    TEST_ASSERT_EQUAL(MQTTNODE_IN_IGNORE_SILENT, mqttnode_incoming_action(true, 0)); /* la cancellazione: niente eco */
}

void run_mqttnode_tests(void)
{
    RUN_TEST(test_topic_fissi);
    RUN_TEST(test_topic_comandi);
    RUN_TEST(test_topic_discovery);
    RUN_TEST(test_topic_troncamento);
    RUN_TEST(test_topic_base_limite);
    RUN_TEST(test_riconoscimento_topic);
    RUN_TEST(test_nomi);
    RUN_TEST(test_set_una_chiave);
    RUN_TEST(test_set_piu_chiavi);
    RUN_TEST(test_set_gruppi_e_nessun_cambiamento);
    RUN_TEST(test_set_json_non_valido);
    RUN_TEST(test_set_chiave_ignota);
    RUN_TEST(test_set_chiavi_di_rete);
    RUN_TEST(test_set_tipo_sbagliato);
    RUN_TEST(test_set_valore_non_valido_o_fuori_range);
    RUN_TEST(test_set_vincolo_incrociato);
    RUN_TEST(test_set_non_tocca_i_segreti);
    RUN_TEST(test_json_telemetria);
    RUN_TEST(test_json_config_senza_segreti);
    RUN_TEST(test_json_config_rientra_in_set);
    RUN_TEST(test_json_esiti);
    RUN_TEST(test_json_discovery);
    RUN_TEST(test_json_discovery_limiti);
    RUN_TEST(test_cmd_pressione);
    RUN_TEST(test_cmd_frc);
    RUN_TEST(test_cmd_factory_reset);
    RUN_TEST(test_cmd_ota);
    RUN_TEST(test_cmd_ota_lunghezza);
    RUN_TEST(test_profondita_json);
    RUN_TEST(test_conn_backoff_e_stati);
    RUN_TEST(test_azione_in_ingresso_retained);
}
