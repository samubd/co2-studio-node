#include "scd41_cli_args.h"

#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "scd41_logic.h"

/* Intero decimale senza segno, solo cifre, entro [min, max]. */
static bool parse_uint(const char *s, uint32_t min, uint32_t max, uint32_t *out)
{
    if (s == NULL || s[0] < '0' || s[0] > '9') {   /* niente segno, spazi o stringa vuota */
        return false;
    }
    char *end = NULL;
    errno = 0;
    unsigned long v = strtoul(s, &end, 10);
    if (errno != 0 || *end != '\0' || v < min || v > max) {
        return false;
    }
    *out = (uint32_t)v;
    return true;
}

/* Decimale (cifre e un punto), 0 <= v < 175: offset di temperatura. */
static bool parse_offset(const char *s, float *out)
{
    if (s == NULL || s[0] < '0' || s[0] > '9') {
        return false;
    }
    char *end = NULL;
    errno = 0;
    double v = strtod(s, &end);
    if (errno != 0 || *end != '\0' || !isfinite(v) || v < 0.0 || v >= 175.0) {
        return false;
    }
    *out = (float)v;
    return true;
}

static bool is_cmd(const char *s, const char *name)
{
    return strcmp(s, name) == 0;
}

static const struct {
    const char *name;
    scd41_cli_param_t param;
} s_params[] = {
    { "temp_offset",         SCD41_CLI_PARAM_TEMP_OFFSET },
    { "altitude",            SCD41_CLI_PARAM_ALTITUDE },
    { "asc_enabled",         SCD41_CLI_PARAM_ASC_ENABLED },
    { "asc_target",          SCD41_CLI_PARAM_ASC_TARGET },
    { "asc_initial_period",  SCD41_CLI_PARAM_ASC_INITIAL_PERIOD },
    { "asc_standard_period", SCD41_CLI_PARAM_ASC_STANDARD_PERIOD },
};

static bool find_param(const char *s, scd41_cli_param_t *out)
{
    for (size_t i = 0; i < sizeof(s_params) / sizeof(s_params[0]); i++) {
        if (strcmp(s, s_params[i].name) == 0) {
            *out = s_params[i].param;
            return true;
        }
    }
    return false;
}

static bool parse_set(char **argv, scd41_cli_args_t *out)
{
    if (!find_param(argv[2], &out->param)) {
        return false;
    }
    const char *v = argv[3];
    switch (out->param) {
    case SCD41_CLI_PARAM_TEMP_OFFSET:
        return parse_offset(v, &out->fvalue);
    case SCD41_CLI_PARAM_ALTITUDE:
        return parse_uint(v, 0, 3000, &out->value);
    case SCD41_CLI_PARAM_ASC_ENABLED:
        return parse_uint(v, 0, 1, &out->value);
    case SCD41_CLI_PARAM_ASC_TARGET:
        return parse_uint(v, 0, UINT16_MAX, &out->value);
    case SCD41_CLI_PARAM_ASC_INITIAL_PERIOD:
    case SCD41_CLI_PARAM_ASC_STANDARD_PERIOD:
        return parse_uint(v, 0, UINT16_MAX, &out->value) && scd41_asc_period_valid((uint16_t)out->value);
    }
    return false;
}

bool scd41_cli_parse(int argc, char **argv, scd41_cli_args_t *out)
{
    if (argc < 2 || argv == NULL || out == NULL) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    const char *c = argv[1];
    uint32_t v;

    /* senza argomenti */
    static const struct {
        const char *name;
        scd41_cli_cmd_t cmd;
    } plain[] = {
        { "state", SCD41_CLI_STATE },       { "stop", SCD41_CLI_STOP },
        { "serial", SCD41_CLI_SERIAL },     { "variant", SCD41_CLI_VARIANT },
        { "selftest", SCD41_CLI_SELFTEST }, { "ready", SCD41_CLI_READY },
        { "read", SCD41_CLI_READ },         { "powerdown", SCD41_CLI_POWERDOWN },
        { "wakeup", SCD41_CLI_WAKEUP },     { "reinit", SCD41_CLI_REINIT },
    };
    for (size_t i = 0; i < sizeof(plain) / sizeof(plain[0]); i++) {
        if (is_cmd(c, plain[i].name)) {
            out->cmd = plain[i].cmd;
            return argc == 2;
        }
    }

    if (is_cmd(c, "start")) {
        if (argc != 3) {
            return false;
        }
        out->cmd = SCD41_CLI_START;
        if (is_cmd(argv[2], "periodic")) {
            out->mode = SCD41_MODE_PERIODIC;
        } else if (is_cmd(argv[2], "lowpower")) {
            out->mode = SCD41_MODE_LOW_POWER;
        } else {
            return false;
        }
        return true;
    }
    if (is_cmd(c, "watch")) {
        out->cmd = SCD41_CLI_WATCH;
        return argc == 3 && parse_uint(argv[2], 1, SCD41_CLI_WATCH_MAX, &out->value);
    }
    if (is_cmd(c, "get")) {
        out->cmd = SCD41_CLI_GET;
        return argc == 3 && find_param(argv[2], &out->param);
    }
    if (is_cmd(c, "set")) {
        out->cmd = SCD41_CLI_SET;
        return argc == 4 && parse_set(argv, out);
    }
    if (is_cmd(c, "pressure")) {
        if (argc == 2) {
            out->cmd = SCD41_CLI_PRESSURE_GET;
            return true;
        }
        out->cmd = SCD41_CLI_PRESSURE_SET;
        if (argc != 3 || !parse_uint(argv[2], SCD41_CLI_PRESSURE_MIN_HPA, SCD41_CLI_PRESSURE_MAX_HPA, &v)) {
            return false;
        }
        out->value = v * 100u;
        return true;
    }
    if (is_cmd(c, "persist") || is_cmd(c, "factory-reset")) {
        out->cmd = is_cmd(c, "persist") ? SCD41_CLI_PERSIST : SCD41_CLI_FACTORY_RESET;
        return argc == 3 && is_cmd(argv[2], "--confirm");
    }
    if (is_cmd(c, "frc")) {
        out->cmd = SCD41_CLI_FRC;
        return argc == 3 && parse_uint(argv[2], SCD41_CLI_FRC_MIN_PPM, SCD41_CLI_FRC_MAX_PPM, &out->value);
    }
    if (is_cmd(c, "stats")) {
        if (argc == 2) {
            out->cmd = SCD41_CLI_STATS;
            return true;
        }
        out->cmd = SCD41_CLI_STATS_RESET;
        return argc == 3 && is_cmd(argv[2], "reset");
    }
    return false;
}

scd41_cli_error_t scd41_cli_map_error(esp_err_t err, const char *state_msg, const char *fail_msg)
{
    switch (err) {
    case ESP_OK:
        return (scd41_cli_error_t){ 0, NULL };
    case ESP_ERR_INVALID_RESPONSE:
        return (scd41_cli_error_t){ SCD41_CLI_ERR_BUS, "nack" };
    case ESP_ERR_TIMEOUT:
        return (scd41_cli_error_t){ SCD41_CLI_ERR_BUS, "timeout" };
    case ESP_ERR_INVALID_CRC:
        return (scd41_cli_error_t){ SCD41_CLI_ERR_CRC, "crc" };
    case ESP_ERR_INVALID_STATE:
        return (scd41_cli_error_t){ SCD41_CLI_ERR_STATE, state_msg != NULL ? state_msg : "invalid_state" };
    case ESP_ERR_NOT_SUPPORTED:
        return (scd41_cli_error_t){ SCD41_CLI_ERR_NOT_SUPPORTED, "not_supported" };
    case ESP_ERR_INVALID_ARG:
        return (scd41_cli_error_t){ SCD41_CLI_ERR_INVALID_ARGS, "invalid_arguments" };
    case ESP_FAIL:
        return (scd41_cli_error_t){ SCD41_CLI_ERR_DEVICE, fail_msg != NULL ? fail_msg : "bus_error" };
    default:
        return (scd41_cli_error_t){ SCD41_CLI_ERR_DEVICE, "error" };
    }
}

const char *scd41_cli_param_name(scd41_cli_param_t p)
{
    for (size_t i = 0; i < sizeof(s_params) / sizeof(s_params[0]); i++) {
        if (s_params[i].param == p) {
            return s_params[i].name;
        }
    }
    return "unknown";
}

const char *scd41_cli_state_name(scd41_state_t state, scd41_mode_t mode)
{
    switch (state) {
    case SCD41_STATE_IDLE:       return "idle";
    case SCD41_STATE_MEASURING:  return mode == SCD41_MODE_LOW_POWER ? "low_power" : "periodic";
    case SCD41_STATE_POWER_DOWN: return "power_down";
    }
    return "unknown";
}

int scd41_cli_format_serial(char *buf, size_t len, uint64_t serial)
{
    return snprintf(buf, len, "0x%012" PRIx64, (uint64_t)(serial & 0xFFFFFFFFFFFFULL));
}

int scd41_cli_format_watch(char *buf, size_t len, uint32_t t_ms, const scd41_measurement_t *m)
{
    return snprintf(buf, len, "t_ms=%" PRIu32 " co2_ppm=%u temp_c=%.2f rh_pct=%.2f discarded=%d", t_ms,
                    (unsigned)m->co2_ppm, (double)m->temperature_c, (double)m->humidity_pct, m->discarded ? 1 : 0);
}
