/* Test della logica pura di board (parsing di `led`) e sysinfo (MAC, nomi di reset_reason). */
#include <string.h>

#include "unity.h"

#include "board_led_args.h"
#include "sysinfo_fmt.h"
#include "esp_system.h"

static bool parse(board_led_cmd_t *c, int argc, const char *a1, const char *a2)
{
    char *argv[3] = { (char *)"led", (char *)a1, (char *)a2 };
    return board_led_parse(argc, argv, c);
}

static void test_led_on_off(void)
{
    board_led_cmd_t c;
    TEST_ASSERT_TRUE(parse(&c, 2, "on", NULL));
    TEST_ASSERT_EQUAL(BOARD_LED_MODE_ON, c.mode);
    TEST_ASSERT_TRUE(parse(&c, 2, "off", NULL));
    TEST_ASSERT_EQUAL(BOARD_LED_MODE_OFF, c.mode);
    TEST_ASSERT_FALSE(parse(&c, 3, "on", "5"));
}

static void test_led_blink_default_e_periodo(void)
{
    board_led_cmd_t c;
    TEST_ASSERT_TRUE(parse(&c, 2, "blink", NULL));
    TEST_ASSERT_EQUAL(BOARD_LED_MODE_BLINK, c.mode);
    TEST_ASSERT_EQUAL_UINT32(500, c.period_ms);
    TEST_ASSERT_TRUE(parse(&c, 3, "blink", "200"));
    TEST_ASSERT_EQUAL_UINT32(200, c.period_ms);
}

static void test_led_blink_limiti(void)
{
    board_led_cmd_t c;
    TEST_ASSERT_TRUE(parse(&c, 3, "blink", "50"));
    TEST_ASSERT_TRUE(parse(&c, 3, "blink", "5000"));
    TEST_ASSERT_FALSE(parse(&c, 3, "blink", "49"));
    TEST_ASSERT_FALSE(parse(&c, 3, "blink", "5001"));
    TEST_ASSERT_FALSE(parse(&c, 3, "blink", "1"));
    TEST_ASSERT_FALSE(parse(&c, 3, "blink", "0"));
}

static void test_led_argomenti_errati(void)
{
    board_led_cmd_t c;
    TEST_ASSERT_FALSE(parse(&c, 1, NULL, NULL));
    TEST_ASSERT_FALSE(parse(&c, 2, "foo", NULL));
    TEST_ASSERT_FALSE(parse(&c, 3, "blink", "abc"));
    TEST_ASSERT_FALSE(parse(&c, 3, "blink", "100x"));
    TEST_ASSERT_FALSE(parse(&c, 3, "blink", "-100"));
    TEST_ASSERT_FALSE(parse(&c, 3, "blink", ""));
    TEST_ASSERT_FALSE(parse(&c, 3, "blink", "99999999999999999999"));
}

static void test_led_nomi_stato(void)
{
    TEST_ASSERT_EQUAL_STRING("on", board_led_mode_name(BOARD_LED_MODE_ON));
    TEST_ASSERT_EQUAL_STRING("off", board_led_mode_name(BOARD_LED_MODE_OFF));
    TEST_ASSERT_EQUAL_STRING("blink", board_led_mode_name(BOARD_LED_MODE_BLINK));
}

static void test_mac(void)
{
    const uint8_t mac[6] = { 0x84, 0xF7, 0x03, 0xD7, 0xB7, 0x78 };
    char out[18];
    sysinfo_format_mac(mac, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("84:f7:03:d7:b7:78", out);
}

static void test_reset_reason(void)
{
    TEST_ASSERT_EQUAL_STRING("poweron", sysinfo_reset_reason_name(ESP_RST_POWERON));
    TEST_ASSERT_EQUAL_STRING("sw", sysinfo_reset_reason_name(ESP_RST_SW));
    TEST_ASSERT_EQUAL_STRING("panic", sysinfo_reset_reason_name(ESP_RST_PANIC));
    TEST_ASSERT_EQUAL_STRING("usb", sysinfo_reset_reason_name(ESP_RST_USB));
    TEST_ASSERT_EQUAL_STRING("brownout", sysinfo_reset_reason_name(ESP_RST_BROWNOUT));
    TEST_ASSERT_EQUAL_STRING("unknown", sysinfo_reset_reason_name(999));
}

void run_board_tests(void)
{
    RUN_TEST(test_led_on_off);
    RUN_TEST(test_led_blink_default_e_periodo);
    RUN_TEST(test_led_blink_limiti);
    RUN_TEST(test_led_argomenti_errati);
    RUN_TEST(test_led_nomi_stato);
    RUN_TEST(test_mac);
    RUN_TEST(test_reset_reason);
}
