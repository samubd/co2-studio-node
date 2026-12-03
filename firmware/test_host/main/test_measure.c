/* Test della logica pura del task di misura: media del periodo (measure_avg) e decisioni (measure_logic). */
#include "unity.h"

#include "measure_avg.h"
#include "measure_logic.h"

static measure_acc_t s_a;

/* ---- media ---- */

static void test_media_tre_campioni(void)
{
    measure_acc_reset(&s_a, 1000, 30);
    TEST_ASSERT_TRUE(measure_acc_add(&s_a, false, 400.0f, 20.0f, 40.0f));
    TEST_ASSERT_TRUE(measure_acc_add(&s_a, false, 500.0f, 21.0f, 50.0f));
    TEST_ASSERT_TRUE(measure_acc_add(&s_a, false, 600.0f, 22.0f, 60.0f));
    TEST_ASSERT_EQUAL_UINT32(3, measure_acc_samples(&s_a));
    measure_avg_t r = measure_acc_close(&s_a, 31000);
    TEST_ASSERT_TRUE(r.valid);
    TEST_ASSERT_EQUAL_UINT16(3, r.samples);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 500.0f, r.co2_ppm);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 21.0f, r.temperature_c);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 50.0f, r.humidity_rh);
    TEST_ASSERT_EQUAL_INT64(31000, r.t_ms);
    TEST_ASSERT_EQUAL_UINT32(0, measure_acc_samples(&s_a));   /* periodo successivo vuoto */
}

static void test_media_scarta_la_prima_lettura(void)
{
    measure_acc_reset(&s_a, 0, 30);
    TEST_ASSERT_FALSE(measure_acc_add(&s_a, true, 9999.0f, 99.0f, 99.0f));
    TEST_ASSERT_TRUE(measure_acc_add(&s_a, false, 450.0f, 20.0f, 30.0f));
    TEST_ASSERT_TRUE(measure_acc_add(&s_a, false, 550.0f, 22.0f, 40.0f));
    measure_avg_t r = measure_acc_close(&s_a, 30000);
    TEST_ASSERT_EQUAL_UINT16(2, r.samples);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 500.0f, r.co2_ppm);
}

static void test_media_periodo_vuoto(void)
{
    measure_acc_reset(&s_a, 0, 30);
    measure_acc_add(&s_a, true, 1.0f, 1.0f, 1.0f);   /* solo scarti */
    measure_avg_t r = measure_acc_close(&s_a, 30000);
    TEST_ASSERT_FALSE(r.valid);
    TEST_ASSERT_EQUAL_UINT16(0, r.samples);
}

static void test_chiusura_a_tempo(void)
{
    measure_acc_reset(&s_a, 5000, 30);
    TEST_ASSERT_FALSE(measure_acc_due(&s_a, 5000));
    TEST_ASSERT_FALSE(measure_acc_due(&s_a, 34999));
    TEST_ASSERT_TRUE(measure_acc_due(&s_a, 35000));
    TEST_ASSERT_TRUE(measure_acc_due(&s_a, 36000));
}

static void test_periodo_successivo_allineato(void)
{
    measure_acc_reset(&s_a, 0, 30);
    measure_acc_add(&s_a, false, 500.0f, 20.0f, 40.0f);
    measure_acc_close(&s_a, 30500);                      /* chiusa con 500 ms di ritardo */
    TEST_ASSERT_FALSE(measure_acc_due(&s_a, 59999));     /* il successivo scade a 60000, non a 60500 */
    TEST_ASSERT_TRUE(measure_acc_due(&s_a, 60000));
}

static void test_salto_di_tempo_una_sola_chiusura(void)
{
    measure_acc_reset(&s_a, 0, 30);
    measure_acc_add(&s_a, false, 500.0f, 20.0f, 40.0f);
    TEST_ASSERT_TRUE(measure_acc_due(&s_a, 100000));
    measure_avg_t r = measure_acc_close(&s_a, 100000);
    TEST_ASSERT_TRUE(r.valid);
    TEST_ASSERT_FALSE(measure_acc_due(&s_a, 100000));    /* niente chiusure a raffica */
    TEST_ASSERT_FALSE(measure_acc_due(&s_a, 119999));
    TEST_ASSERT_TRUE(measure_acc_due(&s_a, 120000));     /* start = 90000, scade a 120000 */
}

static void test_chiusura_forzata_riparte_da_ora(void)
{
    measure_acc_reset(&s_a, 0, 30);
    measure_acc_add(&s_a, false, 500.0f, 20.0f, 40.0f);
    measure_acc_close(&s_a, 10000);                      /* non scaduto */
    TEST_ASSERT_FALSE(measure_acc_due(&s_a, 39999));
    TEST_ASSERT_TRUE(measure_acc_due(&s_a, 40000));
}

static void test_reset_del_periodo(void)
{
    measure_acc_reset(&s_a, 0, 30);
    measure_acc_add(&s_a, false, 800.0f, 20.0f, 40.0f);
    measure_acc_reset(&s_a, 20000, 60);                  /* cambio di configurazione, FRC, riavvio della misura */
    TEST_ASSERT_EQUAL_UINT32(0, measure_acc_samples(&s_a));
    TEST_ASSERT_FALSE(measure_acc_due(&s_a, 79999));
    TEST_ASSERT_TRUE(measure_acc_due(&s_a, 80000));
    measure_avg_t r = measure_acc_close(&s_a, 80000);
    TEST_ASSERT_FALSE(r.valid);                          /* i campioni di prima non ci sono piu */
}

static void test_media_molti_campioni_precisione(void)
{
    measure_acc_reset(&s_a, 0, 300);
    for (int i = 0; i < 60; i++) {
        measure_acc_add(&s_a, false, 1000.0f + (float)(i % 2), 22.5f, 45.5f);
    }
    measure_avg_t r = measure_acc_close(&s_a, 300000);
    TEST_ASSERT_EQUAL_UINT16(60, r.samples);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 1000.5f, r.co2_ppm);
}

/* ---- decisioni ---- */

static void test_errori_consecutivi_recupero_al_terzo(void)
{
    uint32_t c = 0;
    TEST_ASSERT_FALSE(measure_errs_note(&c, false));
    TEST_ASSERT_FALSE(measure_errs_note(&c, false));
    TEST_ASSERT_TRUE(measure_errs_note(&c, false));
    TEST_ASSERT_EQUAL_UINT32(3, c);
    measure_errs_reset(&c);
    TEST_ASSERT_EQUAL_UINT32(0, c);
}

static void test_errori_un_successo_azzera(void)
{
    uint32_t c = 0;
    measure_errs_note(&c, false);
    measure_errs_note(&c, false);
    TEST_ASSERT_FALSE(measure_errs_note(&c, true));
    TEST_ASSERT_EQUAL_UINT32(0, c);
    TEST_ASSERT_FALSE(measure_errs_note(&c, false));
    TEST_ASSERT_FALSE(measure_errs_note(&c, false));
    TEST_ASSERT_TRUE(measure_errs_note(&c, false));
}

static void test_attesa_frc(void)
{
    TEST_ASSERT_EQUAL_UINT32(180000, measure_frc_wait_ms(0));
    TEST_ASSERT_EQUAL_UINT32(120000, measure_frc_wait_ms(60000));
    TEST_ASSERT_EQUAL_UINT32(1, measure_frc_wait_ms(179999));
    TEST_ASSERT_EQUAL_UINT32(0, measure_frc_wait_ms(180000));
    TEST_ASSERT_EQUAL_UINT32(0, measure_frc_wait_ms(500000));
}

static void test_ritentativo_in_fault(void)
{
    TEST_ASSERT_FALSE(measure_retry_due(59999, 0));
    TEST_ASSERT_TRUE(measure_retry_due(60000, 0));
    TEST_ASSERT_FALSE(measure_retry_due(100000, 90000));
    TEST_ASSERT_TRUE(measure_retry_due(150000, 90000));
}

static void test_attesa_residua_poll(void)
{
    TEST_ASSERT_EQUAL_UINT32(1000, measure_poll_wait_ms(5000, 5000));
    TEST_ASSERT_EQUAL_UINT32(400, measure_poll_wait_ms(5600, 5000));
    TEST_ASSERT_EQUAL_UINT32(0, measure_poll_wait_ms(6000, 5000));
    TEST_ASSERT_EQUAL_UINT32(0, measure_poll_wait_ms(9000, 5000));
    TEST_ASSERT_EQUAL_UINT32(1000, measure_poll_wait_ms(1000, 5000));   /* orologio indietro: mai oltre 1 s */
}

static void test_errori_simulati(void)
{
    uint32_t left = 2;
    TEST_ASSERT_TRUE(measure_sim_consume(&left));
    TEST_ASSERT_TRUE(measure_sim_consume(&left));
    TEST_ASSERT_FALSE(measure_sim_consume(&left));
    TEST_ASSERT_EQUAL_UINT32(0, left);
}

void run_measure_tests(void)
{
    RUN_TEST(test_media_tre_campioni);
    RUN_TEST(test_media_scarta_la_prima_lettura);
    RUN_TEST(test_media_periodo_vuoto);
    RUN_TEST(test_chiusura_a_tempo);
    RUN_TEST(test_periodo_successivo_allineato);
    RUN_TEST(test_salto_di_tempo_una_sola_chiusura);
    RUN_TEST(test_chiusura_forzata_riparte_da_ora);
    RUN_TEST(test_reset_del_periodo);
    RUN_TEST(test_media_molti_campioni_precisione);
    RUN_TEST(test_errori_consecutivi_recupero_al_terzo);
    RUN_TEST(test_errori_un_successo_azzera);
    RUN_TEST(test_attesa_frc);
    RUN_TEST(test_ritentativo_in_fault);
    RUN_TEST(test_attesa_residua_poll);
    RUN_TEST(test_errori_simulati);
}
