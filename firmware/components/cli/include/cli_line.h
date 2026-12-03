/* Logica pura della CLI: lettura delle righe e prefisso dei log. Nessuna dipendenza da IDF. */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Lunghezza massima di una riga di comando, terminatore escluso. */
#define CLI_LINE_MAX 256

typedef enum {
    CLI_LINE_NONE,     /* carattere consumato, nessun evento */
    CLI_LINE_READY,    /* riga completa e non vuota disponibile in buf */
    CLI_LINE_TOO_LONG, /* la riga superava CLI_LINE_MAX ed e' stata scartata fino al newline */
} cli_line_event_t;

typedef struct {
    char buf[CLI_LINE_MAX + 1];
    size_t len;
    bool discarding; /* riga troppo lunga: si scartano i caratteri fino al newline */
} cli_line_t;

void cli_line_init(cli_line_t *lr);

/* Consuma un carattere. '\n' e '\r' terminano la riga (quindi "\r\n" produce anche una riga vuota,
 * che viene ignorata). Le righe vuote o di soli spazi non generano eventi. Con CLI_LINE_READY,
 * lr->buf contiene la riga terminata da NUL fino alla prossima chiamata. */
cli_line_event_t cli_line_feed(cli_line_t *lr, char c);

/* Prefissa con "# " ogni riga di `in` (messaggio di log); aggiunge il newline finale se manca.
 * Scrive in `out` (max `out_size` byte, NUL incluso, troncando se serve) e restituisce la lunghezza. */
size_t cli_log_prefix(const char *in, char *out, size_t out_size);

#ifdef __cplusplus
}
#endif
