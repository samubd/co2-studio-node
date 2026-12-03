#include "i2c_scan.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

bool i2c_freq_valid(uint32_t hz)
{
    return hz == I2C_FREQ_STANDARD_HZ || hz == I2C_FREQ_FAST_HZ;
}

bool i2c_freq_parse(const char *s, uint32_t *hz)
{
    if (s == NULL || hz == NULL || s[0] < '0' || s[0] > '9') {   /* niente segno, spazi o stringa vuota */
        return false;
    }
    char *end = NULL;
    errno = 0;
    unsigned long v = strtoul(s, &end, 10);
    if (errno != 0 || *end != '\0' || v > UINT32_MAX || !i2c_freq_valid((uint32_t)v)) {
        return false;
    }
    *hz = (uint32_t)v;
    return true;
}

esp_err_t i2c_scan_run(i2c_scan_probe_fn probe, void *ctx, i2c_scan_result_t *out)
{
    if (probe == NULL || out == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    out->count = 0;
    for (unsigned addr = I2C_SCAN_ADDR_FIRST; addr <= I2C_SCAN_ADDR_LAST; addr++) {
        esp_err_t err = probe((uint8_t)addr, ctx);
        if (err == ESP_OK) {
            out->addrs[out->count++] = (uint8_t)addr;
        } else if (err != ESP_ERR_NOT_FOUND) {
            return err;
        }
    }
    return ESP_OK;
}

size_t i2c_scan_format_addr(char *buf, size_t size, uint8_t addr)
{
    if (buf == NULL) {
        return 0;
    }
    int n = snprintf(buf, size, "addr=0x%02x", (unsigned)addr);
    if (n < 0 || (size_t)n >= size) {
        return 0;
    }
    return (size_t)n;
}
