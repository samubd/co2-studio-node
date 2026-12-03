/* Parsing degli argomenti, mappatura degli errori e formattazione dei comandi `scd` (logica pura, testata sul PC).
 * I comandi veri e propri sono in scd41_cli.c (solo board). Protocollo: kb/firmware/cli-comandi-scd.md */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "scd41.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Codici d'errore del protocollo (1-3 sono in cli.h; qui si ripete solo il 2 per non dipendere dalla CLI). */
#define SCD41_CLI_ERR_INVALID_ARGS   2
#define SCD41_CLI_ERR_BUS            11   /* NACK o timeout */
#define SCD41_CLI_ERR_CRC            12
#define SCD41_CLI_ERR_DEVICE         13   /* altri errori del driver o del sensore */
#define SCD41_CLI_ERR_STATE          14   /* comando non ammesso nello stato attuale */
#define SCD41_CLI_ERR_NOT_SUPPORTED  15

#define SCD41_CLI_WATCH_MAX     1000
#define SCD41_CLI_PRESSURE_MIN_HPA   700
#define SCD41_CLI_PRESSURE_MAX_HPA   1200
#define SCD41_CLI_FRC_MIN_PPM        400
#define SCD41_CLI_FRC_MAX_PPM        2000

typedef enum {
    SCD41_CLI_STATE = 0,
    SCD41_CLI_STOP,
    SCD41_CLI_SERIAL,
    SCD41_CLI_VARIANT,
    SCD41_CLI_SELFTEST,
    SCD41_CLI_START,
    SCD41_CLI_READY,
    SCD41_CLI_READ,
    SCD41_CLI_WATCH,
    SCD41_CLI_GET,
    SCD41_CLI_SET,
    SCD41_CLI_PRESSURE_GET,
    SCD41_CLI_PRESSURE_SET,
    SCD41_CLI_POWERDOWN,
    SCD41_CLI_WAKEUP,
    SCD41_CLI_REINIT,
    SCD41_CLI_PERSIST,
    SCD41_CLI_FRC,
    SCD41_CLI_FACTORY_RESET,
    SCD41_CLI_STATS,
    SCD41_CLI_STATS_RESET,
} scd41_cli_cmd_t;

typedef enum {
    SCD41_CLI_PARAM_TEMP_OFFSET = 0,
    SCD41_CLI_PARAM_ALTITUDE,
    SCD41_CLI_PARAM_ASC_ENABLED,
    SCD41_CLI_PARAM_ASC_TARGET,
    SCD41_CLI_PARAM_ASC_INITIAL_PERIOD,
    SCD41_CLI_PARAM_ASC_STANDARD_PERIOD,
} scd41_cli_param_t;

typedef struct {
    scd41_cli_cmd_t   cmd;
    scd41_mode_t      mode;     /* START */
    scd41_cli_param_t param;    /* GET, SET */
    uint32_t          value;    /* WATCH: n; SET: valore intero; PRESSURE_SET: Pa; FRC: ppm */
    float             fvalue;   /* SET temp_offset: gradi C */
} scd41_cli_args_t;

/* argv[0] = "scd". true se la riga e' valida (sintassi, intervalli, `--confirm`); altrimenti false -> ERR 2. */
bool scd41_cli_parse(int argc, char **argv, scd41_cli_args_t *out);

typedef struct {
    int code;           /* 0 = OK */
    const char *msg;    /* token snake_case, NULL se code == 0 */
} scd41_cli_error_t;

/* Mappa l'esito della libreria. state_msg: messaggio per ESP_ERR_INVALID_STATE (NULL -> "invalid_state");
 * fail_msg: messaggio per ESP_FAIL (NULL -> "bus_error"). ESP_ERR_INVALID_ARG -> ERR 2. */
scd41_cli_error_t scd41_cli_map_error(esp_err_t err, const char *state_msg, const char *fail_msg);

const char *scd41_cli_param_name(scd41_cli_param_t p);
/* "idle" | "periodic" | "low_power" | "power_down" */
const char *scd41_cli_state_name(scd41_state_t state, scd41_mode_t mode);
/* "0x" + 12 cifre esadecimali minuscole. Restituisce i caratteri scritti (come snprintf). */
int scd41_cli_format_serial(char *buf, size_t len, uint64_t serial);
/* "t_ms=<ms> co2_ppm=<n> temp_c=<x.xx> rh_pct=<x.xx> discarded=<0|1>" */
int scd41_cli_format_watch(char *buf, size_t len, uint32_t t_ms, const scd41_measurement_t *m);

#ifdef __cplusplus
}
#endif
