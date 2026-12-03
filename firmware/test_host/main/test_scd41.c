/* Test della libreria scd41 sul PC: logica pura (CRC, conversioni, stati) e libreria con HAL finto. */
#include <math.h>
#include <stdint.h>

#include "fake_hal.h"
#include "scd41.h"
#include "scd41_logic.h"
#include "unity.h"

#define CMD_START      0x21B1
#define CMD_STOP       0x3F86
#define CMD_READ       0xEC05
#define CMD_FRC        0x362F
#define CMD_SET_ALT    0x2427
#define CMD_SET_OFFSET 0x241D
#define CMD_SET_PRESS  0xE000
#define CMD_ASC_SET_T  0x243A
#define CMD_ASC_GET_T  0x233F
#define CMD_POWER_DOWN 0x36E0
#define CMD_WAKE_UP    0x36F6

static scd41_handle_t s_h;

/* Azzera il HAL finto, apre la libreria (stop + 500 ms) e svuota il registro: parte da idle. */
static void begin(void)
{
    fake_hal_reset();
    s_h = NULL;
    TEST_ASSERT_EQUAL(ESP_OK, scd41_init(NULL, &s_h));
    TEST_ASSERT_NOT_NULL(s_h);
    fake_hal_reset();
}

static void queue1(uint16_t w) { fake_hal_queue_words(&w, 1); }

/* ---- logica pura ---- */

static void test_scd41_crc8(void)
{
    const uint8_t beef[2] = {0xBE, 0xEF};
    TEST_ASSERT_EQUAL_HEX8(0x92, scd41_crc8(beef, 2));
    const uint8_t offs[2] = {0x07, 0xE6};     /* esempio della KB: 5,4 C -> 0x07E6, CRC 0x48 */
    TEST_ASSERT_EQUAL_HEX8(0x48, scd41_crc8(offs, 2));
}

static void test_scd41_conversioni(void)
{
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -45.0f, scd41_raw_to_temperature(0));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 25.0f, scd41_raw_to_temperature(26214));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 130.0f, scd41_raw_to_temperature(65535));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, scd41_raw_to_humidity(0));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 50.0f, scd41_raw_to_humidity(32768));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 100.0f, scd41_raw_to_humidity(65535));

    uint16_t raw = 0;
    TEST_ASSERT_EQUAL(ESP_OK, scd41_temp_offset_to_raw(5.4f, &raw));
    TEST_ASSERT_EQUAL_HEX16(0x07E6, raw);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 5.4f, scd41_raw_to_temp_offset(0x07E6));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, scd41_temp_offset_to_raw(-0.5f, &raw));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, scd41_temp_offset_to_raw(175.0f, &raw));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, scd41_temp_offset_to_raw(NAN, &raw));

    TEST_ASSERT_EQUAL(ESP_OK, scd41_pressure_to_raw(101300, &raw));
    TEST_ASSERT_EQUAL_UINT16(1013, raw);
    TEST_ASSERT_EQUAL_UINT32(101300, scd41_raw_to_pressure(1013));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, scd41_pressure_to_raw(69999, &raw));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, scd41_pressure_to_raw(120001, &raw));

    TEST_ASSERT_FALSE(scd41_data_ready_from_raw(0x0000));
    TEST_ASSERT_FALSE(scd41_data_ready_from_raw(0x8000));   /* gli 11 bit bassi sono 0 */
    TEST_ASSERT_TRUE(scd41_data_ready_from_raw(0x8001));
    TEST_ASSERT_TRUE(scd41_data_ready_from_raw(0x07FF));

    TEST_ASSERT_TRUE(scd41_altitude_valid(0));
    TEST_ASSERT_TRUE(scd41_altitude_valid(3000));
    TEST_ASSERT_FALSE(scd41_altitude_valid(3001));
    TEST_ASSERT_TRUE(scd41_asc_period_valid(44));
    TEST_ASSERT_FALSE(scd41_asc_period_valid(45));

    const uint8_t ser[6] = {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC};
    TEST_ASSERT_TRUE(scd41_serial_from_bytes(ser) == 0x123456789ABCULL);
}

static void test_scd41_frc_decode(void)
{
    int16_t c = 99;
    TEST_ASSERT_EQUAL(ESP_FAIL, scd41_frc_decode(0xFFFF, &c));
    TEST_ASSERT_EQUAL_INT16(99, c);                      /* su errore l'uscita non cambia */
    TEST_ASSERT_EQUAL(ESP_OK, scd41_frc_decode(0x8000, &c));
    TEST_ASSERT_EQUAL_INT16(0, c);
    TEST_ASSERT_EQUAL(ESP_OK, scd41_frc_decode(0x8000 + 25, &c));
    TEST_ASSERT_EQUAL_INT16(25, c);
    TEST_ASSERT_EQUAL(ESP_OK, scd41_frc_decode(0x8000 - 30, &c));
    TEST_ASSERT_EQUAL_INT16(-30, c);
}

static void test_scd41_sleep_ticks(void)
{
    /* tick da 10 ms: arrotondamento per eccesso + 1 tick, cosi' l'attesa non e' mai piu' corta */
    TEST_ASSERT_EQUAL_UINT32(2, scd41_sleep_ticks(1000, 10000));
    TEST_ASSERT_EQUAL_UINT32(2, scd41_sleep_ticks(10000, 10000));
    TEST_ASSERT_EQUAL_UINT32(3, scd41_sleep_ticks(10001, 10000));
    TEST_ASSERT_EQUAL_UINT32(51, scd41_sleep_ticks(500000, 10000));
    TEST_ASSERT_EQUAL_UINT32(1001, scd41_sleep_ticks(10000000, 10000));
}

static void test_scd41_tabella_stati(void)
{
    TEST_ASSERT_EQUAL(ESP_OK, scd41_state_check(SCD41_STATE_IDLE, SCD41_CMD_START));
    TEST_ASSERT_EQUAL(ESP_OK, scd41_state_check(SCD41_STATE_IDLE, SCD41_CMD_IDLE_ONLY));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_state_check(SCD41_STATE_IDLE, SCD41_CMD_READ));
    TEST_ASSERT_EQUAL(ESP_OK, scd41_state_check(SCD41_STATE_MEASURING, SCD41_CMD_READ));
    TEST_ASSERT_EQUAL(ESP_OK, scd41_state_check(SCD41_STATE_MEASURING, SCD41_CMD_DATA_READY));
    TEST_ASSERT_EQUAL(ESP_OK, scd41_state_check(SCD41_STATE_MEASURING, SCD41_CMD_STOP));
    TEST_ASSERT_EQUAL(ESP_OK, scd41_state_check(SCD41_STATE_MEASURING, SCD41_CMD_PRESSURE));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_state_check(SCD41_STATE_MEASURING, SCD41_CMD_IDLE_ONLY));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_state_check(SCD41_STATE_MEASURING, SCD41_CMD_START));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_state_check(SCD41_STATE_MEASURING, SCD41_CMD_POWER_DOWN));
    TEST_ASSERT_EQUAL(ESP_OK, scd41_state_check(SCD41_STATE_POWER_DOWN, SCD41_CMD_WAKE_UP));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_state_check(SCD41_STATE_POWER_DOWN, SCD41_CMD_IDLE_ONLY));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_state_check(SCD41_STATE_POWER_DOWN, SCD41_CMD_STOP));
    TEST_ASSERT_EQUAL(SCD41_STATE_MEASURING, scd41_state_after(SCD41_STATE_IDLE, SCD41_CMD_START));
    TEST_ASSERT_EQUAL(SCD41_STATE_IDLE, scd41_state_after(SCD41_STATE_MEASURING, SCD41_CMD_STOP));
    TEST_ASSERT_EQUAL(SCD41_STATE_POWER_DOWN, scd41_state_after(SCD41_STATE_IDLE, SCD41_CMD_POWER_DOWN));
    TEST_ASSERT_EQUAL(SCD41_STATE_IDLE, scd41_state_after(SCD41_STATE_POWER_DOWN, SCD41_CMD_WAKE_UP));
    TEST_ASSERT_EQUAL(SCD41_STATE_MEASURING, scd41_state_after(SCD41_STATE_MEASURING, SCD41_CMD_PRESSURE));
}

/* ---- libreria con HAL finto ---- */

static void test_scd41_init_stop_e_attesa(void)
{
    fake_hal_reset();
    scd41_handle_t h = NULL;
    TEST_ASSERT_EQUAL(ESP_OK, scd41_init(NULL, &h));
    TEST_ASSERT_EQUAL(SCD41_STATE_IDLE, scd41_get_state(h));
    int w = fake_hal_find_write(CMD_STOP, 0);
    TEST_ASSERT_TRUE(w >= 0);
    const fake_ev_t *e = fake_hal_event(w + 1);
    TEST_ASSERT_NOT_NULL(e);
    TEST_ASSERT_EQUAL(FAKE_EV_SLEEP, e->kind);
    TEST_ASSERT_EQUAL_UINT32(500000, e->usec);
}

static void test_scd41_comando_solo_idle_in_misura(void)
{
    begin();
    TEST_ASSERT_EQUAL(ESP_OK, scd41_start(s_h, SCD41_MODE_PERIODIC));
    TEST_ASSERT_EQUAL(SCD41_STATE_MEASURING, scd41_get_state(s_h));
    TEST_ASSERT_EQUAL(1, fake_hal_count_writes(CMD_START));
    int before = fake_hal_event_count();

    uint16_t u16 = 0;
    uint64_t u64 = 0;
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_set_altitude(s_h, 100));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_set_temperature_offset(s_h, 2.0f));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_set_asc_enabled(s_h, true));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_get_serial(s_h, &u64));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_get_variant(s_h, &u16));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_self_test(s_h, &u16));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_forced_recalibration(s_h, 420, NULL));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_persist_settings(s_h));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_reinit(s_h));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_factory_reset(s_h));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_power_down(s_h));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_start(s_h, SCD41_MODE_LOW_POWER));
    TEST_ASSERT_EQUAL_INT(before, fake_hal_event_count());      /* rifiutati prima di toccare il bus */

    TEST_ASSERT_EQUAL(ESP_OK, scd41_set_ambient_pressure(s_h, 101300));   /* ammessa anche in misura */
    TEST_ASSERT_EQUAL(1, fake_hal_count_writes(CMD_SET_PRESS));

    TEST_ASSERT_EQUAL(ESP_OK, scd41_stop(s_h));
    TEST_ASSERT_EQUAL(SCD41_STATE_IDLE, scd41_get_state(s_h));
    TEST_ASSERT_EQUAL(ESP_OK, scd41_set_altitude(s_h, 100));
    TEST_ASSERT_EQUAL(1, fake_hal_count_writes(CMD_SET_ALT));
}

static void test_scd41_sequenza_frc(void)
{
    begin();
    TEST_ASSERT_EQUAL(ESP_OK, scd41_start(s_h, SCD41_MODE_PERIODIC));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_forced_recalibration(s_h, 420, NULL));   /* in misura: no */
    TEST_ASSERT_EQUAL(0, fake_hal_count_writes(CMD_FRC));

    TEST_ASSERT_EQUAL(ESP_OK, scd41_stop(s_h));
    queue1(0xFFFF);
    int16_t corr = 123;
    TEST_ASSERT_EQUAL(ESP_FAIL, scd41_forced_recalibration(s_h, 420, &corr));     /* 0xFFFF = errore */
    TEST_ASSERT_EQUAL_INT16(123, corr);

    /* ordine: stop, attesa 500 ms, FRC col target 420 (0x01A4) + CRC, attesa 400 ms, lettura */
    int stop = fake_hal_find_write(CMD_STOP, 0);
    TEST_ASSERT_TRUE(stop >= 0);
    TEST_ASSERT_EQUAL(FAKE_EV_SLEEP, fake_hal_event(stop + 1)->kind);
    TEST_ASSERT_EQUAL_UINT32(500000, fake_hal_event(stop + 1)->usec);
    int frc = fake_hal_find_write(CMD_FRC, stop);
    TEST_ASSERT_EQUAL_INT(stop + 2, frc);
    const fake_ev_t *w = fake_hal_event(frc);
    TEST_ASSERT_EQUAL_UINT8(5, w->len);
    TEST_ASSERT_EQUAL_HEX8(0x01, w->data[2]);
    TEST_ASSERT_EQUAL_HEX8(0xA4, w->data[3]);
    TEST_ASSERT_EQUAL_HEX8(scd41_crc8(&w->data[2], 2), w->data[4]);
    TEST_ASSERT_EQUAL(FAKE_EV_SLEEP, fake_hal_event(frc + 1)->kind);
    TEST_ASSERT_EQUAL_UINT32(400000, fake_hal_event(frc + 1)->usec);
    TEST_ASSERT_EQUAL(FAKE_EV_READ, fake_hal_event(frc + 2)->kind);

    queue1(0x8000 + 17);      /* risposta valida: correzione +17 ppm */
    TEST_ASSERT_EQUAL(ESP_OK, scd41_forced_recalibration(s_h, 420, &corr));
    TEST_ASSERT_EQUAL_INT16(17, corr);
}

static void test_scd41_prima_lettura_scartata(void)
{
    begin();
    scd41_measurement_t m;
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_read(s_h, &m));   /* in idle non si legge */
    TEST_ASSERT_EQUAL(ESP_OK, scd41_start(s_h, SCD41_MODE_PERIODIC));
    const uint16_t frame[3] = {600, 26214, 32768};
    for (int i = 0; i < 3; i++) {
        fake_hal_queue_words(frame, 3);
    }
    TEST_ASSERT_EQUAL(ESP_OK, scd41_read(s_h, &m));
    TEST_ASSERT_TRUE(m.discarded);
    TEST_ASSERT_EQUAL_UINT16(600, m.co2_ppm);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 25.0f, m.temperature_c);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 50.0f, m.humidity_pct);
    TEST_ASSERT_EQUAL(ESP_OK, scd41_read(s_h, &m));
    TEST_ASSERT_FALSE(m.discarded);

    /* dopo stop + start la prima torna da scartare, anche in low power */
    TEST_ASSERT_EQUAL(ESP_OK, scd41_stop(s_h));
    TEST_ASSERT_EQUAL(ESP_OK, scd41_start(s_h, SCD41_MODE_LOW_POWER));
    TEST_ASSERT_EQUAL(ESP_OK, scd41_read(s_h, &m));
    TEST_ASSERT_TRUE(m.discarded);
}

static void test_scd41_asc_target_nack_non_supportato(void)
{
    begin();
    fake_hal_nack_command(CMD_ASC_SET_T);
    TEST_ASSERT_EQUAL(ESP_ERR_NOT_SUPPORTED, scd41_set_asc_target(s_h, 420));
    fake_hal_nack_command(CMD_ASC_GET_T);
    uint16_t ppm = 0;
    TEST_ASSERT_EQUAL(ESP_ERR_NOT_SUPPORTED, scd41_get_asc_target(s_h, &ppm));

    /* se il sensore risponde, set e get funzionano */
    begin();
    TEST_ASSERT_EQUAL(ESP_OK, scd41_set_asc_target(s_h, 420));
    queue1(420);
    TEST_ASSERT_EQUAL(ESP_OK, scd41_get_asc_target(s_h, &ppm));
    TEST_ASSERT_EQUAL_UINT16(420, ppm);
}

static void test_scd41_parametri_e_argomenti(void)
{
    begin();
    TEST_ASSERT_EQUAL(ESP_OK, scd41_set_temperature_offset(s_h, 2.0f));
    const fake_ev_t *w = fake_hal_event(fake_hal_find_write(CMD_SET_OFFSET, 0));
    TEST_ASSERT_EQUAL_HEX8(0x02, w->data[2]);                 /* 2,0 C -> 749 = 0x02ED */
    TEST_ASSERT_EQUAL_HEX8(0xED, w->data[3]);
    TEST_ASSERT_EQUAL_HEX8(scd41_crc8(&w->data[2], 2), w->data[4]);

    int before = fake_hal_event_count();
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, scd41_set_altitude(s_h, 3001));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, scd41_set_asc_periods(s_h, 45, 156));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, scd41_set_ambient_pressure(s_h, 50000));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, scd41_set_temperature_offset(s_h, -1.0f));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, scd41_set_altitude(NULL, 100));
    TEST_ASSERT_EQUAL_INT(before, fake_hal_event_count());

    float off = 0;
    queue1(749);
    TEST_ASSERT_EQUAL(ESP_OK, scd41_get_temperature_offset(s_h, &off));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 2.0f, off);
    bool asc = false;
    queue1(1);
    TEST_ASSERT_EQUAL(ESP_OK, scd41_get_asc_enabled(s_h, &asc));
    TEST_ASSERT_TRUE(asc);
}

static void test_scd41_statistiche_crc_nack(void)
{
    begin();
    TEST_ASSERT_EQUAL(ESP_OK, scd41_start(s_h, SCD41_MODE_PERIODIC));     /* 1 transazione */
    const uint16_t frame[3] = {500, 1000, 2000};
    fake_hal_queue_words_bad_crc(frame, 3);
    scd41_measurement_t m;
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_CRC, scd41_read(s_h, &m));          /* scrittura + lettura */
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_RESPONSE, scd41_read(s_h, &m));     /* niente in coda: NACK */

    scd41_stats_t st;
    scd41_get_stats(s_h, &st);
    TEST_ASSERT_EQUAL_UINT32(5, st.transactions);
    TEST_ASSERT_EQUAL_UINT32(1, st.crc_errors);
    TEST_ASSERT_EQUAL_UINT32(1, st.nack);
    TEST_ASSERT_EQUAL_UINT32(0, st.timeout);

    /* l'errore non consuma la marcatura "prima lettura" */
    fake_hal_queue_words(frame, 3);
    TEST_ASSERT_EQUAL(ESP_OK, scd41_read(s_h, &m));
    TEST_ASSERT_TRUE(m.discarded);

    scd41_reset_stats(s_h);
    scd41_get_stats(s_h, &st);
    TEST_ASSERT_EQUAL_UINT32(0, st.transactions);
    TEST_ASSERT_EQUAL_UINT32(0, st.crc_errors);
    TEST_ASSERT_EQUAL_UINT32(0, st.nack);
}

static void test_scd41_serial_e_variante(void)
{
    begin();
    const uint16_t ser[3] = {0x1234, 0x5678, 0x9ABC};
    fake_hal_queue_words(ser, 3);
    uint64_t serial = 0;
    TEST_ASSERT_EQUAL(ESP_OK, scd41_get_serial(s_h, &serial));
    TEST_ASSERT_TRUE(serial == 0x123456789ABCULL);
    queue1(0x1234);
    uint16_t variant = 0;
    TEST_ASSERT_EQUAL(ESP_OK, scd41_get_variant(s_h, &variant));
    TEST_ASSERT_EQUAL_HEX16(0x1234, variant);
}

static void test_scd41_power_down_e_wake_up(void)
{
    begin();
    TEST_ASSERT_EQUAL(ESP_OK, scd41_power_down(s_h));
    TEST_ASSERT_EQUAL(SCD41_STATE_POWER_DOWN, scd41_get_state(s_h));
    uint64_t serial;
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_get_serial(s_h, &serial));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, scd41_stop(s_h));

    /* senza risposta al seriale il risveglio non e' verificato: si resta in power down */
    fake_hal_nack_command(CMD_WAKE_UP);       /* il sensore non conferma il wake_up */
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_RESPONSE, scd41_wake_up(s_h));
    TEST_ASSERT_EQUAL(SCD41_STATE_POWER_DOWN, scd41_get_state(s_h));

    const uint16_t ser[3] = {0x0001, 0x0002, 0x0003};
    fake_hal_queue_words(ser, 3);
    TEST_ASSERT_EQUAL(ESP_OK, scd41_wake_up(s_h));
    TEST_ASSERT_EQUAL(SCD41_STATE_IDLE, scd41_get_state(s_h));

    /* attesa di 30 ms dopo il wake_up */
    int w = fake_hal_find_write(CMD_WAKE_UP, 0);
    TEST_ASSERT_TRUE(w >= 0);
    TEST_ASSERT_EQUAL(FAKE_EV_SLEEP, fake_hal_event(w + 1)->kind);
    TEST_ASSERT_EQUAL_UINT32(30000, fake_hal_event(w + 1)->usec);

    /* il NACK atteso del wake_up non e' un errore da contare: solo quello della verifica fallita */
    scd41_stats_t st;
    scd41_get_stats(s_h, &st);
    TEST_ASSERT_EQUAL_UINT32(1, st.nack);
}

void run_scd41_tests(void)
{
    RUN_TEST(test_scd41_crc8);
    RUN_TEST(test_scd41_conversioni);
    RUN_TEST(test_scd41_frc_decode);
    RUN_TEST(test_scd41_sleep_ticks);
    RUN_TEST(test_scd41_tabella_stati);
    RUN_TEST(test_scd41_init_stop_e_attesa);
    RUN_TEST(test_scd41_comando_solo_idle_in_misura);
    RUN_TEST(test_scd41_sequenza_frc);
    RUN_TEST(test_scd41_prima_lettura_scartata);
    RUN_TEST(test_scd41_asc_target_nack_non_supportato);
    RUN_TEST(test_scd41_parametri_e_argomenti);
    RUN_TEST(test_scd41_statistiche_crc_nack);
    RUN_TEST(test_scd41_serial_e_variante);
    RUN_TEST(test_scd41_power_down_e_wake_up);
}
