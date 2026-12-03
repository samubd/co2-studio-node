/* Test del ring buffer degli eventi: vuoto, pieno, giro, ordine, troncamento. */
#include <stdio.h>
#include <string.h>

#include "unity.h"

#include "evlog_ring.h"

static evlog_ring_t s_r;

static void push_n(int from, int to)
{
    for (int i = from; i <= to; i++) {
        char t[16];
        snprintf(t, sizeof(t), "ev%d", i);
        evlog_ring_push(&s_r, (uint32_t)(i * 10), t);
    }
}

static void test_vuoto(void)
{
    evlog_ring_init(&s_r);
    evlog_entry_t e;
    TEST_ASSERT_EQUAL_UINT(0, evlog_ring_count(&s_r));
    TEST_ASSERT_FALSE(evlog_ring_get(&s_r, 0, &e));
}

static void test_ordine_dal_piu_vecchio(void)
{
    evlog_ring_init(&s_r);
    push_n(1, 3);
    evlog_entry_t e;
    TEST_ASSERT_EQUAL_UINT(3, evlog_ring_count(&s_r));
    TEST_ASSERT_TRUE(evlog_ring_get(&s_r, 0, &e));
    TEST_ASSERT_EQUAL_UINT32(10, e.t_ms);
    TEST_ASSERT_EQUAL_STRING("ev1", e.text);
    TEST_ASSERT_TRUE(evlog_ring_get(&s_r, 2, &e));
    TEST_ASSERT_EQUAL_STRING("ev3", e.text);
    TEST_ASSERT_FALSE(evlog_ring_get(&s_r, 3, &e));
}

static void test_pieno_esatto(void)
{
    evlog_ring_init(&s_r);
    push_n(1, EVLOG_CAPACITY);
    evlog_entry_t e;
    TEST_ASSERT_EQUAL_UINT(EVLOG_CAPACITY, evlog_ring_count(&s_r));
    TEST_ASSERT_TRUE(evlog_ring_get(&s_r, 0, &e));
    TEST_ASSERT_EQUAL_STRING("ev1", e.text);
    TEST_ASSERT_TRUE(evlog_ring_get(&s_r, EVLOG_CAPACITY - 1, &e));
    TEST_ASSERT_EQUAL_STRING("ev50", e.text);
    TEST_ASSERT_FALSE(evlog_ring_get(&s_r, EVLOG_CAPACITY, &e));
}

static void test_giro(void)
{
    evlog_ring_init(&s_r);
    push_n(1, 51); /* ev1 sovrascritto */
    evlog_entry_t e;
    TEST_ASSERT_EQUAL_UINT(EVLOG_CAPACITY, evlog_ring_count(&s_r));
    TEST_ASSERT_TRUE(evlog_ring_get(&s_r, 0, &e));
    TEST_ASSERT_EQUAL_STRING("ev2", e.text);
    TEST_ASSERT_EQUAL_UINT32(20, e.t_ms);
    TEST_ASSERT_TRUE(evlog_ring_get(&s_r, EVLOG_CAPACITY - 1, &e));
    TEST_ASSERT_EQUAL_STRING("ev51", e.text);
}

static void test_giro_multiplo(void)
{
    evlog_ring_init(&s_r);
    push_n(1, 175); /* 3 giri e mezzo */
    evlog_entry_t e;
    TEST_ASSERT_EQUAL_UINT(EVLOG_CAPACITY, evlog_ring_count(&s_r));
    for (size_t i = 0; i < EVLOG_CAPACITY; i++) {
        char t[16];
        snprintf(t, sizeof(t), "ev%d", 126 + (int)i);
        TEST_ASSERT_TRUE(evlog_ring_get(&s_r, i, &e));
        TEST_ASSERT_EQUAL_STRING(t, e.text);
    }
}

static void test_troncamento(void)
{
    evlog_ring_init(&s_r);
    char lungo[100];
    memset(lungo, 'a', 99);
    lungo[99] = '\0';
    evlog_ring_push(&s_r, 1, lungo);
    evlog_entry_t e;
    TEST_ASSERT_TRUE(evlog_ring_get(&s_r, 0, &e));
    TEST_ASSERT_EQUAL_UINT(60, strlen(e.text));
    /* esattamente 60 resta intero */
    lungo[60] = '\0';
    evlog_ring_push(&s_r, 2, lungo);
    TEST_ASSERT_TRUE(evlog_ring_get(&s_r, 1, &e));
    TEST_ASSERT_EQUAL_UINT(60, strlen(e.text));
    TEST_ASSERT_EQUAL_STRING(lungo, e.text);
    /* testo vuoto e NULL non rompono */
    evlog_ring_push(&s_r, 3, "");
    evlog_ring_push(&s_r, 4, NULL);
    TEST_ASSERT_EQUAL_UINT(4, evlog_ring_count(&s_r));
    TEST_ASSERT_TRUE(evlog_ring_get(&s_r, 2, &e));
    TEST_ASSERT_EQUAL_STRING("", e.text);
}

static void test_get_argomenti(void)
{
    evlog_ring_init(&s_r);
    push_n(1, 2);
    TEST_ASSERT_FALSE(evlog_ring_get(&s_r, 0, NULL));
    TEST_ASSERT_EQUAL_UINT(0, evlog_ring_count(NULL));
}

static void test_reinit_svuota(void)
{
    evlog_ring_init(&s_r);
    push_n(1, 60);
    evlog_ring_init(&s_r);
    TEST_ASSERT_EQUAL_UINT(0, evlog_ring_count(&s_r));
    push_n(1, 1);
    evlog_entry_t e;
    TEST_ASSERT_TRUE(evlog_ring_get(&s_r, 0, &e));
    TEST_ASSERT_EQUAL_STRING("ev1", e.text);
}

void run_evlog_tests(void)
{
    RUN_TEST(test_vuoto);
    RUN_TEST(test_ordine_dal_piu_vecchio);
    RUN_TEST(test_pieno_esatto);
    RUN_TEST(test_giro);
    RUN_TEST(test_giro_multiplo);
    RUN_TEST(test_troncamento);
    RUN_TEST(test_get_argomenti);
    RUN_TEST(test_reinit_svuota);
}
