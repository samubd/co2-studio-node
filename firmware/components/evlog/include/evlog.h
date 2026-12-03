/* Log degli ultimi 50 eventi in RAM, con uptime in ms. Comando CLI `log`. Dettagli: kb/firmware/logging.md */
#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Crea il mutex. Idempotente. */
esp_err_t evlog_init(void);

/* Aggiunge un evento (printf, troncato a 60 caratteri) e lo copia su ESP_LOGI. Chiamabile anche prima di
 * evlog_init(). Non passare segreti. */
void evlog_add(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* Registra `log` e `log clear` (dopo cli_start()). */
esp_err_t evlog_cli_register(void);

#ifdef __cplusplus
}
#endif
