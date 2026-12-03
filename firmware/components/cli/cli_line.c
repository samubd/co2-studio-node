#include "cli_line.h"

void cli_line_init(cli_line_t *lr)
{
    lr->len = 0;
    lr->discarding = false;
    lr->buf[0] = '\0';
}

static bool is_blank(const char *s)
{
    for (; *s; s++) {
        if (*s != ' ' && *s != '\t') {
            return false;
        }
    }
    return true;
}

cli_line_event_t cli_line_feed(cli_line_t *lr, char c)
{
    if (c == '\n' || c == '\r') {
        cli_line_event_t ev = CLI_LINE_NONE;
        if (lr->discarding) {
            ev = CLI_LINE_TOO_LONG; /* una sola volta per riga */
        } else {
            lr->buf[lr->len] = '\0';
            if (lr->len > 0 && !is_blank(lr->buf)) {
                ev = CLI_LINE_READY;
            }
        }
        /* buf resta valido fino alla prossima chiamata: len e discarding si azzerano subito, i dati no */
        lr->len = 0;
        lr->discarding = false;
        return ev;
    }
    if (lr->discarding) {
        return CLI_LINE_NONE;
    }
    if (lr->len >= CLI_LINE_MAX) {
        lr->discarding = true;
        lr->len = 0;
        return CLI_LINE_NONE;
    }
    lr->buf[lr->len++] = c;
    return CLI_LINE_NONE;
}

size_t cli_log_prefix(const char *in, char *out, size_t out_size)
{
    size_t n = 0;
    if (out_size == 0) {
        return 0;
    }
#define PUT(ch)                      \
    do {                             \
        if (n + 1 < out_size) {      \
            out[n++] = (ch);         \
        }                            \
    } while (0)

    bool at_start = true;
    for (; *in; in++) {
        if (*in == '\r') {
            continue;
        }
        if (at_start) {
            PUT('#');
            PUT(' ');
            at_start = false;
        }
        PUT(*in);
        if (*in == '\n') {
            at_start = true;
        }
    }
    if (!at_start) {
        PUT('\n'); /* manca il newline finale */
    }
#undef PUT
    out[n] = '\0';
    return n;
}
