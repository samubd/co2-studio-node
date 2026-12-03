/* Comando CLI `log`: un evento per riga dalla piu' vecchia (t_ms=<n> msg=<testo>); `log clear` svuota. */
#include "evlog.h"
#include "evlog_priv.h"

#include <string.h>

#include "cli.h"

static cli_result_t cmd_log(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "clear") == 0) {
        evlog_priv_clear();
        return CLI_OK;
    }
    if (argc != 1) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    size_t n = evlog_priv_count();
    for (size_t i = 0; i < n; i++) {
        evlog_entry_t e;
        if (!evlog_priv_get(i, &e)) {
            break;
        }
        cli_print("t_ms=%u msg=%s", (unsigned)e.t_ms, e.text);
    }
    return CLI_OK;
}

esp_err_t evlog_cli_register(void)
{
    return cli_register("log", "ultimi eventi (log clear: svuota)", cmd_log);
}
