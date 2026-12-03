/* Test della logica pura di netmgr (backoff) e ui (pulsante con debounce, pattern del LED). */
#include "unity.h"

#include "backoff.h"
#include "button_logic.h"
#include "led_pattern.h"

/* ---- backoff ---- */

static void test_backoff_sequenza(void)
{
    TEST_ASSERT_EQUAL_UINT32(0, backoff_delay_s(0));
    TEST_ASSERT_EQUAL_UINT32(5, backoff_delay_s(1));
    TEST_ASSERT_EQUAL_UINT32(10, backoff_delay_s(2));
    TEST_ASSERT_EQUAL_UINT32(30, backoff_delay_s(3));
    TEST_ASSERT_EQUAL_UINT32(60, backoff_delay_s(4));
    TEST_ASSERT_EQUAL_UINT32(60, backoff_delay_s(5));
}

static void test_backoff_per_sempre(void)
{
    TEST_ASSERT_EQUAL_UINT32(60, backoff_delay_s(100));
    TEST_ASSERT_EQUAL_UINT32(60, backoff_delay_s(1000000));
    TEST_ASSERT_EQUAL_UINT32(60, backoff_delay_s(0xFFFFFFFFu));
}

/* ---- pulsante ---- */

static btn_logic_t s_b;
static int s_ev[8];   /* conteggio per tipo di evento */
static int64_t s_t;

static void bt_reset(void)
{
    btn_logic_init(&s_b);
    for (int i = 0; i < 8; i++) {
        s_ev[i] = 0;
    }
    s_t = 0;
}

/* Tiene la lettura `pressed` per `ms` (tick da 20 ms), contando gli eventi. */
static void hold(bool pressed, int ms)
{
    for (int i = 0; i < ms / 20; i++) {
        s_t += 20;
        s_ev[btn_logic_update(&s_b, pressed, s_t)]++;
    }
}

static void test_pulsante_sotto_5s_ignorato(void)
{
    bt_reset();
    hold(false, 200);
    hold(true, 4000);
    hold(false, 200);
    TEST_ASSERT_EQUAL_INT(0, s_ev[BTN_EV_WAIT_RESET]);
    TEST_ASSERT_EQUAL_INT(0, s_ev[BTN_EV_RESET]);
    TEST_ASSERT_EQUAL_INT(0, s_ev[BTN_EV_CANCELLED]);
    TEST_ASSERT_FALSE(btn_logic_waiting(&s_b));
}

static void test_pulsante_5s_attesa_poi_reset_al_rilascio(void)
{
    bt_reset();
    hold(false, 200);
    hold(true, 4900);
    TEST_ASSERT_EQUAL_INT(0, s_ev[BTN_EV_WAIT_RESET]);
    hold(true, 300);   /* ~5,2 s */
    TEST_ASSERT_EQUAL_INT(1, s_ev[BTN_EV_WAIT_RESET]);
    TEST_ASSERT_TRUE(btn_logic_waiting(&s_b));
    TEST_ASSERT_EQUAL_INT(0, s_ev[BTN_EV_RESET]);   /* il reset scatta solo al rilascio */
    hold(true, 3000);
    TEST_ASSERT_EQUAL_INT(1, s_ev[BTN_EV_WAIT_RESET]);   /* una volta sola */
    hold(false, 200);
    TEST_ASSERT_EQUAL_INT(1, s_ev[BTN_EV_RESET]);
    TEST_ASSERT_FALSE(btn_logic_waiting(&s_b));
}

static void test_pulsante_rilascio_a_14s_resetta(void)
{
    bt_reset();
    hold(true, 14000);
    hold(false, 200);
    TEST_ASSERT_EQUAL_INT(1, s_ev[BTN_EV_RESET]);
    TEST_ASSERT_EQUAL_INT(0, s_ev[BTN_EV_CANCELLED]);
}

static void test_pulsante_oltre_15s_annullato(void)
{
    bt_reset();
    hold(true, 15200);
    TEST_ASSERT_EQUAL_INT(1, s_ev[BTN_EV_WAIT_RESET]);
    TEST_ASSERT_EQUAL_INT(1, s_ev[BTN_EV_CANCELLED]);
    TEST_ASSERT_FALSE(btn_logic_waiting(&s_b));   /* il LED torna normale */
    hold(true, 5000);
    hold(false, 200);
    TEST_ASSERT_EQUAL_INT(0, s_ev[BTN_EV_RESET]);   /* il rilascio dopo l'annullamento non resetta */
    TEST_ASSERT_EQUAL_INT(1, s_ev[BTN_EV_CANCELLED]);
}

static void test_pulsante_dopo_annullamento_nuova_pressione_valida(void)
{
    bt_reset();
    hold(true, 16000);
    hold(false, 200);
    hold(true, 6000);
    hold(false, 200);
    TEST_ASSERT_EQUAL_INT(1, s_ev[BTN_EV_RESET]);
}

static void test_pulsante_rimbalzi_all_inizio(void)
{
    bt_reset();
    hold(false, 200);
    /* rimbalzi: 1-2 letture alternate prima di stabilizzarsi */
    hold(true, 20);
    hold(false, 20);
    hold(true, 40);
    hold(false, 20);
    hold(true, 4960);   /* la pressione e' accettata alla 3a lettura: ancora meno di 5 s */
    TEST_ASSERT_EQUAL_INT(0, s_ev[BTN_EV_WAIT_RESET]);
    hold(true, 200);
    TEST_ASSERT_EQUAL_INT(1, s_ev[BTN_EV_WAIT_RESET]);
    hold(false, 200);
    TEST_ASSERT_EQUAL_INT(1, s_ev[BTN_EV_RESET]);
}

static void test_pulsante_rimbalzi_alla_fine(void)
{
    bt_reset();
    hold(true, 6000);
    /* rilascio con rimbalzi: il pulsante torna a "premuto" per 1-2 letture, poi si stacca */
    hold(false, 20);
    hold(true, 20);
    hold(false, 40);
    hold(true, 40);
    TEST_ASSERT_EQUAL_INT(0, s_ev[BTN_EV_RESET]);   /* mai 3 letture uguali: ancora premuto */
    hold(false, 200);
    TEST_ASSERT_EQUAL_INT(1, s_ev[BTN_EV_RESET]);   /* un solo reset */
}

static void test_pulsante_disturbo_breve_ignorato(void)
{
    bt_reset();
    hold(false, 100);
    hold(true, 40);   /* 2 letture: non basta */
    hold(false, 5000);
    TEST_ASSERT_FALSE(s_b.stable);
    TEST_ASSERT_EQUAL_INT(0, s_ev[BTN_EV_WAIT_RESET]);
    TEST_ASSERT_EQUAL_INT(0, s_ev[BTN_EV_RESET]);
}

static void test_pulsante_glitch_a_meta_non_e_un_rilascio(void)
{
    bt_reset();
    hold(true, 6000);
    hold(false, 40);   /* glitch di 2 letture a meta' pressione */
    hold(true, 6000);
    TEST_ASSERT_EQUAL_INT(1, s_ev[BTN_EV_WAIT_RESET]);
    TEST_ASSERT_EQUAL_INT(0, s_ev[BTN_EV_RESET]);
    TEST_ASSERT_TRUE(btn_logic_waiting(&s_b));
}

/* ---- LED ---- */

static const led_cond_t C_UNPROV = { false, false, LED_STATE_UNPROVISIONED };
static const led_cond_t C_CONN = { false, false, LED_STATE_WIFI_CONNECTING };
static const led_cond_t C_RUN = { false, false, LED_STATE_RUNNING };

/* Conta i fronti di salita in `span_ms` a passo 10 ms; ms_on = tempo totale acceso. */
static int led_count(const led_cond_t *c, uint32_t from, uint32_t span_ms, uint32_t *ms_on)
{
    int rises = 0;
    bool prev = led_pattern_level(c, from - 10);
    *ms_on = 0;
    for (uint32_t t = from; t < from + span_ms; t += 10) {
        bool l = led_pattern_level(c, t);
        if (l && !prev) {
            rises++;
        }
        if (l) {
            *ms_on += 10;
        }
        prev = l;
    }
    return rises;
}

static void test_led_init_spento(void)
{
    led_cond_t c = { false, false, LED_STATE_INIT };
    uint32_t on;
    TEST_ASSERT_EQUAL_INT(0, led_count(&c, 10, 20000, &on));
    TEST_ASSERT_EQUAL_UINT32(0, on);
}

static void test_led_unprovisioned_due_lampi_ogni_2s(void)
{
    uint32_t on;
    TEST_ASSERT_EQUAL_INT(2, led_count(&C_UNPROV, 2000, 2000, &on));
    TEST_ASSERT_TRUE(on > 0 && on <= 300);   /* lampi brevi */
    TEST_ASSERT_EQUAL_INT(10, led_count(&C_UNPROV, 20000, 10000, &on));   /* 5 periodi x 2 lampi */
}

static void test_led_connecting_1hz(void)
{
    uint32_t on;
    TEST_ASSERT_EQUAL_INT(10, led_count(&C_CONN, 1000, 10000, &on));
    TEST_ASSERT_UINT32_WITHIN(20, 5000, on);   /* 500/500 */
    TEST_ASSERT_TRUE(led_pattern_level(&C_CONN, 1000));
    TEST_ASSERT_FALSE(led_pattern_level(&C_CONN, 1500));
}

static void test_led_running_lampo_50ms_ogni_10s(void)
{
    uint32_t on;
    TEST_ASSERT_EQUAL_INT(3, led_count(&C_RUN, 10000, 30000, &on));
    TEST_ASSERT_UINT32_WITHIN(10, 150, on);   /* 3 lampi da 50 ms */
    TEST_ASSERT_TRUE(led_pattern_level(&C_RUN, 20000));
    TEST_ASSERT_FALSE(led_pattern_level(&C_RUN, 20060));
    TEST_ASSERT_FALSE(led_pattern_level(&C_RUN, 25000));
}

static void test_led_fault_tre_lampi_ogni_2s(void)
{
    led_cond_t c = { false, true, LED_STATE_RUNNING };
    uint32_t on;
    TEST_ASSERT_EQUAL_INT(3, led_count(&c, 4000, 2000, &on));
    TEST_ASSERT_TRUE(on > 0 && on <= 450);
}

static void test_led_reset_pending_10hz(void)
{
    led_cond_t c = { true, false, LED_STATE_RUNNING };
    uint32_t on;
    TEST_ASSERT_EQUAL_INT(10, led_count(&c, 1000, 1000, &on));
    TEST_ASSERT_UINT32_WITHIN(20, 500, on);
}

static void test_led_priorita(void)
{
    uint32_t on1, on2;
    /* reset in attesa batte il fault e tutti gli stati */
    led_cond_t all = { true, true, LED_STATE_UNPROVISIONED };
    led_cond_t only_reset = { true, false, LED_STATE_RUNNING };
    for (uint32_t t = 0; t < 3000; t += 10) {
        TEST_ASSERT_EQUAL(led_pattern_level(&only_reset, t), led_pattern_level(&all, t));
    }
    /* fault batte gli stati */
    led_cond_t f_unprov = { false, true, LED_STATE_UNPROVISIONED };
    led_cond_t f_run = { false, true, LED_STATE_RUNNING };
    led_cond_t f_conn = { false, true, LED_STATE_WIFI_CONNECTING };
    for (uint32_t t = 0; t < 4000; t += 10) {
        TEST_ASSERT_EQUAL(led_pattern_level(&f_run, t), led_pattern_level(&f_unprov, t));
        TEST_ASSERT_EQUAL(led_pattern_level(&f_run, t), led_pattern_level(&f_conn, t));
    }
    /* fault (3 lampi) distinto da UNPROVISIONED (2 lampi) */
    TEST_ASSERT_EQUAL_INT(3, led_count(&f_unprov, 4000, 2000, &on1));
    TEST_ASSERT_EQUAL_INT(2, led_count(&C_UNPROV, 4000, 2000, &on2));
}

static void test_led_periodico(void)
{
    /* il pattern dipende solo da t_ms modulo il periodo */
    for (uint32_t t = 0; t < 2000; t += 10) {
        TEST_ASSERT_EQUAL(led_pattern_level(&C_UNPROV, t), led_pattern_level(&C_UNPROV, t + 2000));
        TEST_ASSERT_EQUAL(led_pattern_level(&C_CONN, t), led_pattern_level(&C_CONN, t + 1000));
    }
}

void run_netmgr_ui_tests(void)
{
    RUN_TEST(test_backoff_sequenza);
    RUN_TEST(test_backoff_per_sempre);
    RUN_TEST(test_pulsante_sotto_5s_ignorato);
    RUN_TEST(test_pulsante_5s_attesa_poi_reset_al_rilascio);
    RUN_TEST(test_pulsante_rilascio_a_14s_resetta);
    RUN_TEST(test_pulsante_oltre_15s_annullato);
    RUN_TEST(test_pulsante_dopo_annullamento_nuova_pressione_valida);
    RUN_TEST(test_pulsante_rimbalzi_all_inizio);
    RUN_TEST(test_pulsante_rimbalzi_alla_fine);
    RUN_TEST(test_pulsante_disturbo_breve_ignorato);
    RUN_TEST(test_pulsante_glitch_a_meta_non_e_un_rilascio);
    RUN_TEST(test_led_init_spento);
    RUN_TEST(test_led_unprovisioned_due_lampi_ogni_2s);
    RUN_TEST(test_led_connecting_1hz);
    RUN_TEST(test_led_running_lampo_50ms_ogni_10s);
    RUN_TEST(test_led_fault_tre_lampi_ogni_2s);
    RUN_TEST(test_led_reset_pending_10hz);
    RUN_TEST(test_led_priorita);
    RUN_TEST(test_led_periodico);
}
