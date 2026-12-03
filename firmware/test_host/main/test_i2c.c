/* Test della logica pura di i2c_bus: validazione della frequenza, scansione, formato di `addr=0x..`. */
#include <string.h>

#include "unity.h"

#include "i2c_scan.h"

static void test_freq_valide(void)
{
    uint32_t hz = 0;
    TEST_ASSERT_TRUE(i2c_freq_parse("100000", &hz));
    TEST_ASSERT_EQUAL_UINT32(100000, hz);
    TEST_ASSERT_TRUE(i2c_freq_parse("400000", &hz));
    TEST_ASSERT_EQUAL_UINT32(400000, hz);
    TEST_ASSERT_TRUE(i2c_freq_valid(100000));
    TEST_ASSERT_TRUE(i2c_freq_valid(400000));
}

static void test_freq_non_valide(void)
{
    uint32_t hz = 7;
    const char *bad[] = { "12345", "0", "", "-100000", "+100000", " 100000", "100000 ", "100000x", "abc",
                          "0x186a0", "1e5", "400000000000000000000", "4294967296" };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        TEST_ASSERT_FALSE_MESSAGE(i2c_freq_parse(bad[i], &hz), bad[i]);
    }
    TEST_ASSERT_EQUAL_UINT32(7, hz);   /* invariato */
    TEST_ASSERT_FALSE(i2c_freq_parse(NULL, &hz));
    TEST_ASSERT_FALSE(i2c_freq_parse("100000", NULL));
    TEST_ASSERT_FALSE(i2c_freq_valid(0));
    TEST_ASSERT_FALSE(i2c_freq_valid(1000000));
}

typedef struct {
    unsigned calls;
    uint8_t present[2];
    uint8_t fail_at;   /* 0 = mai */
    uint8_t first, last;
} fake_t;

static esp_err_t fake_probe(uint8_t addr, void *ctx)
{
    fake_t *f = ctx;
    if (f->calls == 0) {
        f->first = addr;
    }
    f->calls++;
    f->last = addr;
    if (f->fail_at != 0 && addr == f->fail_at) {
        return ESP_ERR_TIMEOUT;
    }
    return (addr == f->present[0] || addr == f->present[1]) ? ESP_OK : ESP_ERR_NOT_FOUND;
}

static void test_scan_vuota(void)
{
    fake_t f = { .present = { 0, 0 } };
    i2c_scan_result_t r;
    TEST_ASSERT_EQUAL(ESP_OK, i2c_scan_run(fake_probe, &f, &r));
    TEST_ASSERT_EQUAL_UINT(0, r.count);
    TEST_ASSERT_EQUAL_UINT(112, f.calls);
    TEST_ASSERT_EQUAL_UINT8(0x08, f.first);
    TEST_ASSERT_EQUAL_UINT8(0x77, f.last);
}

static void test_scan_trova_in_ordine(void)
{
    fake_t f = { .present = { 0x62, 0x08 } };
    i2c_scan_result_t r;
    TEST_ASSERT_EQUAL(ESP_OK, i2c_scan_run(fake_probe, &f, &r));
    TEST_ASSERT_EQUAL_UINT(2, r.count);
    TEST_ASSERT_EQUAL_UINT8(0x08, r.addrs[0]);
    TEST_ASSERT_EQUAL_UINT8(0x62, r.addrs[1]);
}

static void test_scan_estremi(void)
{
    fake_t f = { .present = { 0x77, 0x07 } };   /* 0x07 e' riservato: non va provato */
    i2c_scan_result_t r;
    TEST_ASSERT_EQUAL(ESP_OK, i2c_scan_run(fake_probe, &f, &r));
    TEST_ASSERT_EQUAL_UINT(1, r.count);
    TEST_ASSERT_EQUAL_UINT8(0x77, r.addrs[0]);
}

static void test_scan_errore_del_bus(void)
{
    fake_t f = { .present = { 0x10, 0 }, .fail_at = 0x20 };
    i2c_scan_result_t r;
    TEST_ASSERT_EQUAL(ESP_ERR_TIMEOUT, i2c_scan_run(fake_probe, &f, &r));
    TEST_ASSERT_EQUAL_UINT8(0x20, f.last);   /* si ferma subito */
    TEST_ASSERT_EQUAL_UINT(1, r.count);
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, i2c_scan_run(NULL, &f, &r));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, i2c_scan_run(fake_probe, &f, NULL));
}

static void test_format_addr(void)
{
    char b[16];
    TEST_ASSERT_EQUAL_UINT(9, i2c_scan_format_addr(b, sizeof(b), 0x62));
    TEST_ASSERT_EQUAL_STRING("addr=0x62", b);
    TEST_ASSERT_EQUAL_UINT(9, i2c_scan_format_addr(b, sizeof(b), 0x0a));
    TEST_ASSERT_EQUAL_STRING("addr=0x0a", b);
    TEST_ASSERT_EQUAL_UINT(0, i2c_scan_format_addr(b, 5, 0x62));   /* buffer troppo piccolo */
    TEST_ASSERT_EQUAL_UINT(0, i2c_scan_format_addr(NULL, 16, 0x62));
}

void run_i2c_tests(void)
{
    RUN_TEST(test_freq_valide);
    RUN_TEST(test_freq_non_valide);
    RUN_TEST(test_scan_vuota);
    RUN_TEST(test_scan_trova_in_ordine);
    RUN_TEST(test_scan_estremi);
    RUN_TEST(test_scan_errore_del_bus);
    RUN_TEST(test_format_addr);
}
