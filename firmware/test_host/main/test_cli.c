/* Test della CLI: line reader, formato OK/ERR, dispatch, help, prefisso dei log. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "unity.h"

#include "cli.h"
#include "cli_line.h"

/* Uscita catturata: le righe emesse dalla CLI, ognuna terminata da '\n'. */
static char s_out[4096];

static void capture(const char *line, void *ctx)
{
    (void)ctx;
    strlcat(s_out, line, sizeof(s_out));
    strlcat(s_out, "\n", sizeof(s_out));
}

static cli_result_t cmd_data(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    cli_print("a=%d", 1);
    cli_print("b=%s", "due");
    return CLI_OK;
}

static cli_result_t cmd_hw(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return CLI_ERR(CLI_ERR_HW_BASE, "i2c_error");
}

static cli_result_t cmd_hw_nomsg(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return CLI_ERR(11, NULL);
}

static cli_result_t cmd_argc(int argc, char **argv)
{
    cli_print("argc=%d", argc);
    for (int i = 0; i < argc; i++) {
        cli_print("argv%d=%s", i, argv[i]);
    }
    return CLI_OK;
}

static void begin(void)
{
    TEST_ASSERT_EQUAL(ESP_OK, cli_init());
    cli_set_writer(capture, NULL);
    cli_reset();
    s_out[0] = '\0';
}

static void feed(const char *s)
{
    for (; *s; s++) {
        cli_feed(*s);
    }
}

static void register_test_commands(void)
{
    static bool done;
    if (done) {
        return;
    }
    done = true;
    TEST_ASSERT_EQUAL(ESP_OK, cli_register("data", "dati", cmd_data));
    TEST_ASSERT_EQUAL(ESP_OK, cli_register("hw", "errore hw", cmd_hw));
    TEST_ASSERT_EQUAL(ESP_OK, cli_register("hw2", "errore hw senza messaggio", cmd_hw_nomsg));
    TEST_ASSERT_EQUAL(ESP_OK, cli_register("args", "stampa argv", cmd_argc));
}

static void test_riga_vuota(void)
{
    begin();
    feed("\n");
    feed("\r\n");
    feed("   \n");
    feed("\n\n\n");
    TEST_ASSERT_EQUAL_STRING("", s_out);
}

static void test_comando_sconosciuto(void)
{
    begin();
    feed("pippo\n");
    TEST_ASSERT_EQUAL_STRING("ERR 1 unknown_command\n", s_out);
}

static void test_argomenti_errati(void)
{
    begin();
    feed("ping extra\n");
    TEST_ASSERT_EQUAL_STRING("ERR 2 invalid_arguments\n", s_out);
}

static void test_riga_troppo_lunga(void)
{
    char longline[201];
    memset(longline, 'a', 200);
    longline[200] = '\0';
    begin();
    feed(longline);
    feed("\n");
    feed("ping\n");
    TEST_ASSERT_EQUAL_STRING("ERR 3 line_too_long\nOK\n", s_out);
}

static void test_riga_troppo_lunga_crlf(void)
{
    char longline[301];
    memset(longline, 'x', 300);
    longline[300] = '\0';
    begin();
    feed(longline);
    feed("\r\n");
    feed("ping\r\n");
    TEST_ASSERT_EQUAL_STRING("ERR 3 line_too_long\nOK\n", s_out);
}

static void test_limite_128_caratteri(void)
{
    char line[200];
    memset(line, 'a', 128);
    line[128] = '\0';
    begin();
    feed(line);
    feed("\n");
    TEST_ASSERT_EQUAL_STRING("ERR 1 unknown_command\n", s_out); /* 128 sono ammessi */

    begin();
    memset(line, 'a', 129);
    line[129] = '\0';
    feed(line);
    feed("\n");
    TEST_ASSERT_EQUAL_STRING("ERR 3 line_too_long\n", s_out); /* 129 no */
}

static void test_crlf(void)
{
    begin();
    feed("ping\r\n");
    TEST_ASSERT_EQUAL_STRING("OK\n", s_out);
}

static void test_solo_cr(void)
{
    begin();
    feed("ping\r");
    TEST_ASSERT_EQUAL_STRING("OK\n", s_out);
}

static void test_ping(void)
{
    begin();
    feed("ping\n");
    TEST_ASSERT_EQUAL_STRING("OK\n", s_out);
}

static void test_help(void)
{
    begin();
    register_test_commands();
    feed("help\n");
    TEST_ASSERT_EQUAL_STRING("cmd=help\ncmd=ping\ncmd=data\ncmd=hw\ncmd=hw2\ncmd=args\nOK\n", s_out);
}

static void test_dati_poi_ok(void)
{
    begin();
    register_test_commands();
    feed("data\n");
    TEST_ASSERT_EQUAL_STRING("a=1\nb=due\nOK\n", s_out);
}

static void test_errore_hardware(void)
{
    begin();
    register_test_commands();
    feed("hw\n");
    feed("hw2\n");
    TEST_ASSERT_EQUAL_STRING("ERR 10 i2c_error\nERR 11 error\n", s_out);
}

static void test_argv(void)
{
    begin();
    register_test_commands();
    feed("args uno \"due tre\"\n");
    TEST_ASSERT_EQUAL_STRING("argc=3\nargv0=args\nargv1=uno\nargv2=due tre\nOK\n", s_out);
}

static void test_registrazione_non_valida(void)
{
    begin();
    register_test_commands();
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, cli_register("ping", "x", cmd_data));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, cli_register(NULL, "x", cmd_data));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, cli_register("zzz", "x", NULL));
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, cli_register("con spazio", "x", cmd_data));
}

static void test_righe_consecutive(void)
{
    begin();
    feed("ping\npippo\nping\n");
    TEST_ASSERT_EQUAL_STRING("OK\nERR 1 unknown_command\nOK\n", s_out);
}

static void test_prefisso_log(void)
{
    char out[128];
    size_t n = cli_log_prefix("I (12) tag: ciao\n", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("# I (12) tag: ciao\n", out);
    TEST_ASSERT_EQUAL(strlen(out), n);

    cli_log_prefix("riga1\nriga2\n", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("# riga1\n# riga2\n", out);

    cli_log_prefix("senza newline", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("# senza newline\n", out);

    cli_log_prefix("a\r\nb\n", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("# a\n# b\n", out);

    cli_log_prefix("", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("", out);
}

static void test_prefisso_log_troncato(void)
{
    char out[10];
    size_t n = cli_log_prefix("0123456789abcdef\n", out, sizeof(out));
    TEST_ASSERT_EQUAL(9, n);
    TEST_ASSERT_EQUAL_STRING("# 0123456", out);
}

void run_cli_tests(void)
{
    RUN_TEST(test_riga_vuota);
    RUN_TEST(test_comando_sconosciuto);
    RUN_TEST(test_argomenti_errati);
    RUN_TEST(test_riga_troppo_lunga);
    RUN_TEST(test_riga_troppo_lunga_crlf);
    RUN_TEST(test_limite_128_caratteri);
    RUN_TEST(test_crlf);
    RUN_TEST(test_solo_cr);
    RUN_TEST(test_ping);
    RUN_TEST(test_help);
    RUN_TEST(test_dati_poi_ok);
    RUN_TEST(test_errore_hardware);
    RUN_TEST(test_argv);
    RUN_TEST(test_registrazione_non_valida);
    RUN_TEST(test_righe_consecutive);
    RUN_TEST(test_prefisso_log);
    RUN_TEST(test_prefisso_log_troncato);
}
