#include "fake_hal.h"

#include <string.h>

#include "scd41_hal.h"
#include "scd41_logic.h"
#include "sensirion_common.h"
#include "sensirion_i2c.h"
#include "sensirion_i2c_hal.h"

#define MAX_EV   128
#define MAX_RESP 16

typedef struct {
    uint8_t len;
    uint8_t data[18];
} resp_t;

static fake_ev_t s_ev[MAX_EV];
static int s_nev;
static resp_t s_resp[MAX_RESP];
static int s_nresp, s_resp_head;
static bool s_nack_cmd_set;
static uint16_t s_nack_cmd;
static scd41_hal_stats_t s_stats;
static bool s_expect_nack;

static void add_event(fake_ev_kind_t kind, const uint8_t *data, uint8_t len, uint32_t usec)
{
    if (s_nev >= MAX_EV) {
        return;
    }
    fake_ev_t *e = &s_ev[s_nev++];
    e->kind = kind;
    e->len = len > sizeof(e->data) ? sizeof(e->data) : len;
    if (data != NULL) {
        memcpy(e->data, data, e->len);
    }
    e->usec = usec;
}

void fake_hal_reset(void)
{
    s_nev = 0;
    s_nresp = 0;
    s_resp_head = 0;
    s_nack_cmd_set = false;
    s_expect_nack = false;
    memset(&s_stats, 0, sizeof(s_stats));
}

static void queue(const uint16_t *words, int n, bool bad_crc)
{
    if (s_nresp >= MAX_RESP || n > 6) {
        return;
    }
    resp_t *r = &s_resp[s_nresp++];
    r->len = 0;
    for (int i = 0; i < n; i++) {
        r->data[r->len++] = (uint8_t)(words[i] >> 8);
        r->data[r->len++] = (uint8_t)words[i];
        uint8_t crc = scd41_crc8(&r->data[r->len - 2], 2);
        if (bad_crc && i == n - 1) {
            crc ^= 0x5A;
        }
        r->data[r->len++] = crc;
    }
}

void fake_hal_queue_words(const uint16_t *words, int n) { queue(words, n, false); }
void fake_hal_queue_words_bad_crc(const uint16_t *words, int n) { queue(words, n, true); }

void fake_hal_nack_command(uint16_t cmd)
{
    s_nack_cmd_set = true;
    s_nack_cmd = cmd;
}

int fake_hal_event_count(void) { return s_nev; }
const fake_ev_t *fake_hal_event(int i) { return (i >= 0 && i < s_nev) ? &s_ev[i] : NULL; }

int fake_hal_find_write(uint16_t cmd, int from)
{
    for (int i = from < 0 ? 0 : from; i < s_nev; i++) {
        if (s_ev[i].kind == FAKE_EV_WRITE && s_ev[i].len >= 2 &&
            (((uint16_t)s_ev[i].data[0] << 8) | s_ev[i].data[1]) == cmd) {
            return i;
        }
    }
    return -1;
}

int fake_hal_count_writes(uint16_t cmd)
{
    int n = 0;
    for (int i = fake_hal_find_write(cmd, 0); i >= 0; i = fake_hal_find_write(cmd, i + 1)) {
        n++;
    }
    return n;
}

/* ---- sensirion_i2c_hal.h ---- */

int16_t sensirion_i2c_hal_select_bus(uint8_t bus_idx) { return bus_idx == 0 ? NO_ERROR : NOT_IMPLEMENTED_ERROR; }
void sensirion_i2c_hal_init(void) {}
void sensirion_i2c_hal_free(void) {}

int8_t sensirion_i2c_hal_write(uint8_t address, const uint8_t *data, uint8_t count)
{
    (void)address;
    s_stats.transactions++;
    add_event(FAKE_EV_WRITE, data, count, 0);
    if (s_nack_cmd_set && count >= 2 && (((uint16_t)data[0] << 8) | data[1]) == s_nack_cmd) {
        if (!s_expect_nack) {
            s_stats.nack++;
        }
        return I2C_NACK_ERROR;
    }
    return NO_ERROR;
}

int8_t sensirion_i2c_hal_read(uint8_t address, uint8_t *data, uint8_t count)
{
    (void)address;
    s_stats.transactions++;
    add_event(FAKE_EV_READ, NULL, count, 0);
    if (s_resp_head >= s_nresp) {          /* niente in coda: il sensore non risponde */
        s_stats.nack++;
        return I2C_NACK_ERROR;
    }
    const resp_t *r = &s_resp[s_resp_head++];
    if (r->len != count) {
        return I2C_BUS_ERROR;
    }
    memcpy(data, r->data, count);
    return NO_ERROR;
}

void sensirion_i2c_hal_sleep_usec(uint32_t useconds)
{
    add_event(FAKE_EV_SLEEP, NULL, 0, useconds);
}

/* ---- scd41_hal.h ---- */

esp_err_t scd41_hal_open(uint8_t address) { (void)address; return ESP_OK; }
void scd41_hal_close(void) {}
void scd41_hal_get_stats(scd41_hal_stats_t *stats) { *stats = s_stats; }
void scd41_hal_reset_stats(void) { memset(&s_stats, 0, sizeof(s_stats)); }
void scd41_hal_expect_nack(bool expect) { s_expect_nack = expect; }
