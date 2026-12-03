/* Registrazione del comando `scd` nella CLI (solo board). Protocollo: kb/firmware/cli-comandi-scd.md */
#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Registra `scd` (dopo cli_start()). La libreria si apre al primo comando, non qui. */
esp_err_t scd41_cli_register(void);

#ifdef __cplusplus
}
#endif
