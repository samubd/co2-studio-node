/* Dispatch dei comandi (esp_console) e formato delle risposte. Nessun I/O specifico della board:
 * compila anche per il target linux (test_host). */
#include "cli.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "esp_console.h"

#include "cli_line.h"

#define CLI_MAX_COMMANDS 32
#define CLI_MAX_ARGS     16
#define CLI_PRINT_MAX    192

typedef struct {
    const char *name;
    cli_handler_t handler;
} cli_cmd_t;

static cli_cmd_t s_cmds[CLI_MAX_COMMANDS];
static size_t s_ncmds;
static bool s_inited;

static cli_line_t s_line;
static cli_result_t s_result; /* esito dell'ultimo handler, riletto da cli_process_line() */

static cli_writer_t s_writer;
static void *s_writer_ctx;

static void default_writer(const char *line, void *ctx)
{
    (void)ctx;
    printf("%s\n", line);
}

static void emit(const char *line)
{
    (s_writer ? s_writer : default_writer)(line, s_writer_ctx);
}

void cli_set_writer(cli_writer_t writer, void *ctx)
{
    s_writer = writer;
    s_writer_ctx = ctx;
}

void cli_print(const char *fmt, ...)
{
    char buf[CLI_PRINT_MAX];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    emit(buf);
}

/* esp_console chiama questa funzione con il contesto registrato (la voce della tabella). */
static int dispatch(void *context, int argc, char **argv)
{
    const cli_cmd_t *cmd = context;
    s_result = cmd->handler(argc, argv);
    return s_result.code;
}

static cli_result_t cmd_help(int argc, char **argv)
{
    (void)argv;
    if (argc != 1) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    for (size_t i = 0; i < s_ncmds; i++) {
        cli_print("cmd=%s", s_cmds[i].name);
    }
    return CLI_OK;
}

static cli_result_t cmd_ping(int argc, char **argv)
{
    (void)argv;
    if (argc != 1) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    return CLI_OK;
}

esp_err_t cli_register(const char *name, const char *help, cli_handler_t handler)
{
    if (name == NULL || name[0] == '\0' || handler == NULL || strpbrk(name, " \t\"'\\") != NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!s_inited) {
        return ESP_ERR_INVALID_STATE;
    }
    for (size_t i = 0; i < s_ncmds; i++) {
        if (strcmp(s_cmds[i].name, name) == 0) {
            return ESP_ERR_INVALID_STATE;
        }
    }
    if (s_ncmds >= CLI_MAX_COMMANDS) {
        return ESP_ERR_NO_MEM;
    }
    cli_cmd_t *slot = &s_cmds[s_ncmds];
    slot->name = name;
    slot->handler = handler;

    const esp_console_cmd_t desc = {
        .command = name,
        .help = help ? help : "",
        .hint = NULL,
        .func_w_context = dispatch,
        .context = slot,
    };
    esp_err_t err = esp_console_cmd_register(&desc);
    if (err == ESP_OK) {
        s_ncmds++;
    }
    return err;
}

esp_err_t cli_init(void)
{
    if (s_inited) {
        return ESP_OK;
    }
    esp_console_config_t cfg = ESP_CONSOLE_CONFIG_DEFAULT();
    cfg.max_cmdline_length = CLI_LINE_MAX + 1;
    cfg.max_cmdline_args = CLI_MAX_ARGS;
    esp_err_t err = esp_console_init(&cfg);
    if (err != ESP_OK) {
        return err;
    }
    s_inited = true;
    cli_line_init(&s_line);
    err = cli_register("help", "elenca i comandi", cmd_help);
    if (err == ESP_OK) {
        err = cli_register("ping", "verifica che la CLI risponda", cmd_ping);
    }
    return err;
}

static void respond(cli_result_t r)
{
    if (r.code == 0) {
        emit("OK");
    } else {
        char buf[CLI_PRINT_MAX];
        snprintf(buf, sizeof(buf), "ERR %d %s", r.code, r.msg ? r.msg : "error");
        emit(buf);
    }
}

void cli_process_line(const char *line)
{
    s_result = CLI_OK;
    int ret = 0;
    esp_err_t err = esp_console_run(line, &ret);
    switch (err) {
    case ESP_OK:
        respond(s_result);
        break;
    case ESP_ERR_NOT_FOUND:
        respond(CLI_ERR(CLI_ERR_UNKNOWN_COMMAND, "unknown_command"));
        break;
    case ESP_ERR_INVALID_ARG:
        /* riga di soli spazi o vuota: nessuna risposta */
        break;
    default:
        respond(CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments"));
        break;
    }
    fflush(stdout);
}

void cli_reset(void)
{
    cli_line_init(&s_line);
}

void cli_feed(char c)
{
    switch (cli_line_feed(&s_line, c)) {
    case CLI_LINE_READY:
        cli_process_line(s_line.buf);
        break;
    case CLI_LINE_TOO_LONG:
        respond(CLI_ERR(CLI_ERR_LINE_TOO_LONG, "line_too_long"));
        fflush(stdout);
        break;
    default:
        break;
    }
}
