/* Comandi `info` e `reboot` della CLI. */
#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Registra `info` e `reboot` (dopo cli_start()). */
esp_err_t sysinfo_cli_register(void);

#ifdef __cplusplus
}
#endif
