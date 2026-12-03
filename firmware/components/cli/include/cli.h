/* CLI a righe sulla console USB CDC: un comando per riga, risposta `chiave=valore` ... `OK` | `ERR <codice> <msg>`.
 * Protocollo: kb/firmware/cli-protocollo.md */
#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Codici d'errore del protocollo. 10 e oltre: errori hardware, definiti dai componenti. */
#define CLI_ERR_UNKNOWN_COMMAND 1
#define CLI_ERR_INVALID_ARGS    2
#define CLI_ERR_LINE_TOO_LONG   3
#define CLI_ERR_HW_BASE         10

/* Esito di un handler: code 0 = OK, altrimenti `ERR <code> <msg>` (msg senza spazi; NULL -> "error"). */
typedef struct {
    int code;
    const char *msg;
} cli_result_t;

#define CLI_OK ((cli_result_t){ .code = 0, .msg = NULL })
#define CLI_ERR(c, m) ((cli_result_t){ .code = (c), .msg = (m) })

/* Handler di un comando. argv[0] e' il nome del comando. Le righe di dati si emettono con cli_print(). */
typedef cli_result_t (*cli_handler_t)(int argc, char **argv);

/* Inizializza esp_console e registra `help` e `ping`. Idempotente. */
esp_err_t cli_init(void);

/* Registra un comando (dopo cli_init). ESP_ERR_INVALID_STATE se non inizializzata o nome duplicato,
 * ESP_ERR_NO_MEM se la tabella e' piena, ESP_ERR_INVALID_ARG per parametri non validi. */
esp_err_t cli_register(const char *name, const char *help, cli_handler_t handler);

/* Emette una riga di dati (tipicamente `chiave=valore`); il newline e' aggiunto dalla CLI. */
void cli_print(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* Destinazione delle righe in uscita (default: stdout). Serve ai test sul PC. */
typedef void (*cli_writer_t)(const char *line, void *ctx);
void cli_set_writer(cli_writer_t writer, void *ctx);

/* Esegue una riga completa (senza newline) ed emette la risposta. Le righe vuote sono ignorate. */
void cli_process_line(const char *line);

/* Consuma un carattere in ingresso (line reader + dispatch + ERR 3). Azzera lo stato con cli_reset(). */
void cli_feed(char c);
void cli_reset(void);

/* Solo su hardware (cli_port.c): cli_init(), hook dei log con prefisso "# ", stdin bloccante e task di
 * lettura che alimenta cli_feed(). Non esiste nel target linux. */
esp_err_t cli_start(void);

#ifdef __cplusplus
}
#endif
