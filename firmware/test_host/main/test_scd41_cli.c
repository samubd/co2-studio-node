/* Test sul PC della logica pura dei comandi `scd`: parsing, mappatura degli errori, formattazione. */
#include <string.h>

#include "scd41_cli_args.h"
#include "unity.h"

#define MAXA 6

/* Costruisce argv da una riga separata da spazi (max MAXA argomenti). */
static bool parse_line(const char *line, scd41_cli_args_t *out)
{
    static char buf[128];
    char *argv[MAXA];
    int argc = 0;
    strncpy(buf, line, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    for (char *p = strtok(buf, " "); p != NULL && argc < MAXA; p = strtok(NULL, " ")) {
        argv[argc++] = p;
    }
    return scd41_cli_parse(argc, argv, out);
}

static void expect_cmd(const char *line, scd41_cli_cmd_t cmd)
{
    scd41_cli_args_t a;
    TEST_ASSERT_TRUE_MESSAGE(parse_line(line, &a), line);
    TEST_ASSERT_EQUAL_MESSAGE(cmd, a.cmd, line);
}

static void expect_bad(const char *line)
{
    scd41_cli_args_t a;
    TEST_ASSERT_FALSE_MESSAGE(parse_line(line, &a), line);
}

static void test_scd_cli_comandi_senza_argomenti(void)
{
    expect_cmd("scd state", SCD41_CLI_STATE);
    expect_cmd("scd stop", SCD41_CLI_STOP);
    expect_cmd("scd serial", SCD41_CLI_SERIAL);
    expect_cmd("scd variant", SCD41_CLI_VARIANT);
    expect_cmd("scd selftest", SCD41_CLI_SELFTEST);
    expect_cmd("scd ready", SCD41_CLI_READY);
    expect_cmd("scd read", SCD41_CLI_READ);
    expect_cmd("scd powerdown", SCD41_CLI_POWERDOWN);
    expect_cmd("scd wakeup", SCD41_CLI_WAKEUP);
    expect_cmd("scd reinit", SCD41_CLI_REINIT);
    expect_cmd("scd stats", SCD41_CLI_STATS);
    expect_cmd("scd pressure", SCD41_CLI_PRESSURE_GET);
    expect_bad("scd stop now");
    expect_bad("scd serial x");
    expect_bad("scd reinit 1");
}

static void test_scd_cli_sconosciuti_e_mancanti(void)
{
    expect_bad("scd");
    expect_bad("scd foo");
    expect_bad("scd Stop");
    scd41_cli_args_t a;
    TEST_ASSERT_FALSE(scd41_cli_parse(0, NULL, &a));
    char *argv[1] = { (char *)"scd" };
    TEST_ASSERT_FALSE(scd41_cli_parse(1, argv, NULL));
}

static void test_scd_cli_start(void)
{
    scd41_cli_args_t a;
    TEST_ASSERT_TRUE(parse_line("scd start periodic", &a));
    TEST_ASSERT_EQUAL(SCD41_CLI_START, a.cmd);
    TEST_ASSERT_EQUAL(SCD41_MODE_PERIODIC, a.mode);
    TEST_ASSERT_TRUE(parse_line("scd start lowpower", &a));
    TEST_ASSERT_EQUAL(SCD41_MODE_LOW_POWER, a.mode);
    expect_bad("scd start");
    expect_bad("scd start fast");
    expect_bad("scd start periodic x");
}

static void test_scd_cli_watch(void)
{
    scd41_cli_args_t a;
    TEST_ASSERT_TRUE(parse_line("scd watch 1", &a));
    TEST_ASSERT_EQUAL(SCD41_CLI_WATCH, a.cmd);
    TEST_ASSERT_EQUAL_UINT32(1, a.value);
    TEST_ASSERT_TRUE(parse_line("scd watch 1000", &a));
    TEST_ASSERT_EQUAL_UINT32(1000, a.value);
    expect_bad("scd watch");
    expect_bad("scd watch 0");
    expect_bad("scd watch 1001");
    expect_bad("scd watch -1");
    expect_bad("scd watch abc");
    expect_bad("scd watch 5x");
    expect_bad("scd watch 99999999999999999999");
    expect_bad("scd watch 2 3");
}

static void test_scd_cli_get(void)
{
    scd41_cli_args_t a;
    TEST_ASSERT_TRUE(parse_line("scd get temp_offset", &a));
    TEST_ASSERT_EQUAL(SCD41_CLI_GET, a.cmd);
    TEST_ASSERT_EQUAL(SCD41_CLI_PARAM_TEMP_OFFSET, a.param);
    TEST_ASSERT_TRUE(parse_line("scd get altitude", &a));
    TEST_ASSERT_EQUAL(SCD41_CLI_PARAM_ALTITUDE, a.param);
    TEST_ASSERT_TRUE(parse_line("scd get asc_enabled", &a));
    TEST_ASSERT_EQUAL(SCD41_CLI_PARAM_ASC_ENABLED, a.param);
    TEST_ASSERT_TRUE(parse_line("scd get asc_target", &a));
    TEST_ASSERT_EQUAL(SCD41_CLI_PARAM_ASC_TARGET, a.param);
    TEST_ASSERT_TRUE(parse_line("scd get asc_initial_period", &a));
    TEST_ASSERT_EQUAL(SCD41_CLI_PARAM_ASC_INITIAL_PERIOD, a.param);
    TEST_ASSERT_TRUE(parse_line("scd get asc_standard_period", &a));
    TEST_ASSERT_EQUAL(SCD41_CLI_PARAM_ASC_STANDARD_PERIOD, a.param);
    expect_bad("scd get");
    expect_bad("scd get foo");
    expect_bad("scd get altitude 5");
}

static void test_scd_cli_set_valori(void)
{
    scd41_cli_args_t a;
    TEST_ASSERT_TRUE(parse_line("scd set temp_offset 4.5", &a));
    TEST_ASSERT_EQUAL(SCD41_CLI_SET, a.cmd);
    TEST_ASSERT_EQUAL(SCD41_CLI_PARAM_TEMP_OFFSET, a.param);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 4.5f, a.fvalue);
    TEST_ASSERT_TRUE(parse_line("scd set temp_offset 0", &a));
    TEST_ASSERT_TRUE(parse_line("scd set temp_offset 174.9", &a));
    expect_bad("scd set temp_offset 175");
    expect_bad("scd set temp_offset -1");
    expect_bad("scd set temp_offset abc");
    expect_bad("scd set temp_offset nan");
    expect_bad("scd set temp_offset inf");
    expect_bad("scd set temp_offset 4.5x");
    expect_bad("scd set temp_offset");

    TEST_ASSERT_TRUE(parse_line("scd set altitude 0", &a));
    TEST_ASSERT_TRUE(parse_line("scd set altitude 3000", &a));
    TEST_ASSERT_EQUAL_UINT32(3000, a.value);
    expect_bad("scd set altitude 3001");
    expect_bad("scd set altitude -5");
    expect_bad("scd set altitude 1.5");

    TEST_ASSERT_TRUE(parse_line("scd set asc_enabled 1", &a));
    TEST_ASSERT_EQUAL_UINT32(1, a.value);
    TEST_ASSERT_TRUE(parse_line("scd set asc_enabled 0", &a));
    expect_bad("scd set asc_enabled 2");
    expect_bad("scd set asc_enabled on");

    TEST_ASSERT_TRUE(parse_line("scd set asc_target 400", &a));
    TEST_ASSERT_EQUAL_UINT32(400, a.value);
    expect_bad("scd set asc_target 65536");
    expect_bad("scd set asc_target x");

    TEST_ASSERT_TRUE(parse_line("scd set asc_initial_period 156", &a));
    TEST_ASSERT_EQUAL(SCD41_CLI_PARAM_ASC_INITIAL_PERIOD, a.param);
    TEST_ASSERT_TRUE(parse_line("scd set asc_standard_period 148", &a));
    expect_bad("scd set asc_initial_period 150");   /* non multiplo di 4 */
    expect_bad("scd set asc_standard_period 65540"); /* oltre uint16 */
    expect_bad("scd set foo 1");
    expect_bad("scd set altitude 1 2");
}

static void test_scd_cli_pressure(void)
{
    scd41_cli_args_t a;
    TEST_ASSERT_TRUE(parse_line("scd pressure 1013", &a));
    TEST_ASSERT_EQUAL(SCD41_CLI_PRESSURE_SET, a.cmd);
    TEST_ASSERT_EQUAL_UINT32(101300, a.value);   /* Pa */
    TEST_ASSERT_TRUE(parse_line("scd pressure 700", &a));
    TEST_ASSERT_EQUAL_UINT32(70000, a.value);
    TEST_ASSERT_TRUE(parse_line("scd pressure 1200", &a));
    TEST_ASSERT_EQUAL_UINT32(120000, a.value);
    expect_bad("scd pressure 699");
    expect_bad("scd pressure 1201");
    expect_bad("scd pressure abc");
    expect_bad("scd pressure 1013 1");
}

static void test_scd_cli_confirm(void)
{
    expect_cmd("scd persist --confirm", SCD41_CLI_PERSIST);
    expect_cmd("scd factory-reset --confirm", SCD41_CLI_FACTORY_RESET);
    expect_bad("scd persist");
    expect_bad("scd factory-reset");
    expect_bad("scd persist confirm");
    expect_bad("scd persist --confirm x");
    expect_bad("scd factory-reset --yes");
}

static void test_scd_cli_frc(void)
{
    scd41_cli_args_t a;
    TEST_ASSERT_TRUE(parse_line("scd frc 420", &a));
    TEST_ASSERT_EQUAL(SCD41_CLI_FRC, a.cmd);
    TEST_ASSERT_EQUAL_UINT32(420, a.value);
    TEST_ASSERT_TRUE(parse_line("scd frc 400", &a));
    TEST_ASSERT_TRUE(parse_line("scd frc 2000", &a));
    expect_bad("scd frc");
    expect_bad("scd frc 399");
    expect_bad("scd frc 2001");
    expect_bad("scd frc abc");
}

static void test_scd_cli_stats(void)
{
    expect_cmd("scd stats reset", SCD41_CLI_STATS_RESET);
    expect_bad("scd stats foo");
    expect_bad("scd stats reset x");
}

static void check_err(esp_err_t e, int code, const char *msg)
{
    scd41_cli_error_t r = scd41_cli_map_error(e, NULL, NULL);
    TEST_ASSERT_EQUAL(code, r.code);
    if (msg == NULL) {
        TEST_ASSERT_NULL(r.msg);
    } else {
        TEST_ASSERT_EQUAL_STRING(msg, r.msg);
    }
}

static void test_scd_cli_mappa_errori(void)
{
    check_err(ESP_OK, 0, NULL);
    check_err(ESP_ERR_INVALID_RESPONSE, 11, "nack");
    check_err(ESP_ERR_TIMEOUT, 11, "timeout");
    check_err(ESP_ERR_INVALID_CRC, 12, "crc");
    check_err(ESP_ERR_NOT_SUPPORTED, 15, "not_supported");
    check_err(ESP_ERR_INVALID_ARG, 2, "invalid_arguments");
    check_err(ESP_ERR_INVALID_STATE, 14, "invalid_state");
    check_err(ESP_FAIL, 13, "bus_error");
    check_err(ESP_ERR_NO_MEM, 13, "error");

    scd41_cli_error_t r = scd41_cli_map_error(ESP_ERR_INVALID_STATE, "not_idle", "frc_failed");
    TEST_ASSERT_EQUAL(14, r.code);
    TEST_ASSERT_EQUAL_STRING("not_idle", r.msg);
    r = scd41_cli_map_error(ESP_FAIL, "not_idle", "frc_failed");
    TEST_ASSERT_EQUAL(13, r.code);
    TEST_ASSERT_EQUAL_STRING("frc_failed", r.msg);
}

static void test_scd_cli_formati(void)
{
    char buf[96];
    TEST_ASSERT_EQUAL(14, scd41_cli_format_serial(buf, sizeof(buf), 0xABCDEF012345ULL));
    TEST_ASSERT_EQUAL_STRING("0xabcdef012345", buf);
    scd41_cli_format_serial(buf, sizeof(buf), 0x1ULL);
    TEST_ASSERT_EQUAL_STRING("0x000000000001", buf);

    const scd41_measurement_t m = { .co2_ppm = 523, .temperature_c = 24.567f, .humidity_pct = 41.2f, .discarded = true };
    scd41_cli_format_watch(buf, sizeof(buf), 5012, &m);
    TEST_ASSERT_EQUAL_STRING("t_ms=5012 co2_ppm=523 temp_c=24.57 rh_pct=41.20 discarded=1", buf);
    const scd41_measurement_t m2 = { .co2_ppm = 1000, .temperature_c = -3.0f, .humidity_pct = 99.999f, .discarded = false };
    scd41_cli_format_watch(buf, sizeof(buf), 0, &m2);
    TEST_ASSERT_EQUAL_STRING("t_ms=0 co2_ppm=1000 temp_c=-3.00 rh_pct=100.00 discarded=0", buf);

    TEST_ASSERT_EQUAL_STRING("temp_offset", scd41_cli_param_name(SCD41_CLI_PARAM_TEMP_OFFSET));
    TEST_ASSERT_EQUAL_STRING("asc_standard_period", scd41_cli_param_name(SCD41_CLI_PARAM_ASC_STANDARD_PERIOD));
    TEST_ASSERT_EQUAL_STRING("idle", scd41_cli_state_name(SCD41_STATE_IDLE, SCD41_MODE_LOW_POWER));
    TEST_ASSERT_EQUAL_STRING("periodic", scd41_cli_state_name(SCD41_STATE_MEASURING, SCD41_MODE_PERIODIC));
    TEST_ASSERT_EQUAL_STRING("low_power", scd41_cli_state_name(SCD41_STATE_MEASURING, SCD41_MODE_LOW_POWER));
    TEST_ASSERT_EQUAL_STRING("power_down", scd41_cli_state_name(SCD41_STATE_POWER_DOWN, SCD41_MODE_PERIODIC));
}

void run_scd41_cli_tests(void)
{
    RUN_TEST(test_scd_cli_comandi_senza_argomenti);
    RUN_TEST(test_scd_cli_sconosciuti_e_mancanti);
    RUN_TEST(test_scd_cli_start);
    RUN_TEST(test_scd_cli_watch);
    RUN_TEST(test_scd_cli_get);
    RUN_TEST(test_scd_cli_set_valori);
    RUN_TEST(test_scd_cli_pressure);
    RUN_TEST(test_scd_cli_confirm);
    RUN_TEST(test_scd_cli_frc);
    RUN_TEST(test_scd_cli_stats);
    RUN_TEST(test_scd_cli_mappa_errori);
    RUN_TEST(test_scd_cli_formati);
}
