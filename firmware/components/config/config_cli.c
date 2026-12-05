/* Comandi CLI `config`: get, set, setx, save, discard, reset. Nessun segreto su log o ESP_LOG. */
#include "config.h"
#include "config_internal.h"

#include <stdio.h>
#include <string.h>

#include "cli.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "evlog.h"

#define RESET_DELAY_MS 200
#define SETX_MAX_BYTES 128 /* con CLI_LINE_MAX 256 l'esadecimale arriva a ~230 caratteri */

static const char *TAG = "config_cli";

static cli_result_t bad_args(void)
{
    return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
}

static void print_key(const node_config_t *c, const char *key)
{
    char v[96];
    cfg_schema_format(c, key, v, sizeof(v), true);
    cli_print("%s=%s", key, v);
}

/* Le funzioni dei sottocomandi vedono argv[0] = nome del sottocomando. */
static cli_result_t sub_get(int argc, char **argv)
{
    node_config_t c;
    config_store_pending_get(&c); /* mostra anche le modifiche non ancora salvate */
    if (argc == 2) {
        char probe[4];
        if (cfg_schema_format(&c, argv[1], probe, sizeof(probe), true) < 0) {
            return CLI_ERR(CLI_ERR_INVALID_ARGS, "unknown_key");
        }
        print_key(&c, argv[1]);
        return CLI_OK;
    }
    if (argc != 1) {
        return bad_args();
    }
    for (size_t i = 0; i < cfg_schema_key_count(); i++) {
        print_key(&c, cfg_schema_key_name(i));
    }
    return CLI_OK;
}

static cli_result_t sub_set(int argc, char **argv)
{
    /* senza valore = valore vuoto (cancella la chiave) */
    if (argc != 2 && argc != 3) {
        return bad_args();
    }
    const char *err = NULL;
    if (!config_store_set(argv[1], argc == 3 ? argv[2] : "", &err)) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, err != NULL ? err : "invalid_value");
    }
    return CLI_OK;
}

static int hex_val(char ch)
{
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
        return ch - 'a' + 10;
    }
    if (ch >= 'A' && ch <= 'F') {
        return ch - 'A' + 10;
    }
    return -1;
}

static cli_result_t sub_setx(int argc, char **argv)
{
    if (argc != 2 && argc != 3) {
        return bad_args();
    }
    const char *hex = argc == 3 ? argv[2] : "";
    size_t n = strlen(hex);
    if (n % 2 != 0 || n / 2 > SETX_MAX_BYTES) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_hex");
    }
    char value[SETX_MAX_BYTES + 1];
    for (size_t i = 0; i < n / 2; i++) {
        int hi = hex_val(hex[2 * i]);
        int lo = hex_val(hex[2 * i + 1]);
        if (hi < 0 || lo < 0 || (hi == 0 && lo == 0)) {
            return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_hex");
        }
        value[i] = (char)((hi << 4) | lo);
    }
    value[n / 2] = '\0';
    const char *err = NULL;
    bool ok = config_store_set(argv[1], value, &err);
    memset(value, 0, sizeof(value)); /* puo' essere una password */
    if (!ok) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, err != NULL ? err : "invalid_value");
    }
    return CLI_OK;
}

static cli_result_t sub_save(int argc, char **argv)
{
    (void)argv;
    if (argc != 1) {
        return bad_args();
    }
    uint32_t changed = 0;
    const char *err = NULL;
    esp_err_t e = config_store_save(&changed, &err);
    if (e == ESP_ERR_INVALID_ARG) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, err != NULL ? err : "invalid_config");
    }
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "scrittura NVS fallita: %s", esp_err_to_name(e));
        return CLI_ERR(CLI_ERR_HW_BASE, "nvs_error");
    }
    char gs[40];
    cfg_schema_groups_str(changed, gs, sizeof(gs));
    cli_print("changed=%s", gs);
    return CLI_OK;
}

static cli_result_t sub_discard(int argc, char **argv)
{
    (void)argv;
    if (argc != 1) {
        return bad_args();
    }
    config_store_discard();
    return CLI_OK;
}

static void restart_cb(void *arg)
{
    (void)arg;
    fflush(stdout);
    esp_restart();
}

esp_err_t config_reset_and_reboot(void)
{
    esp_err_t e = config_store_erase();
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "cancellazione NVS fallita: %s", esp_err_to_name(e));
        return e;
    }
    evlog_add("config: reset, riavvio");
    config_store_run_reboot_hooks(); /* pulizia dei retained MQTT (max 3 s), poi il riavvio */
    /* Chi chiama (CLI) emette `OK` dopo il ritorno; il riavvio parte dal timer, come in `reboot`. */
    static esp_timer_handle_t timer;
    const esp_timer_create_args_t targs = { .callback = restart_cb, .name = "cfgreset" };
    if (timer == NULL) {
        if (esp_timer_create(&targs, &timer) != ESP_OK) {
            return ESP_ERR_INVALID_STATE;
        }
    }
    return esp_timer_start_once(timer, RESET_DELAY_MS * 1000ULL) == ESP_OK ? ESP_OK : ESP_ERR_INVALID_STATE;
}

static cli_result_t sub_reset(int argc, char **argv)
{
    if (argc != 2 || strcmp(argv[1], "--confirm") != 0) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "confirm_required");
    }
    esp_err_t e = config_reset_and_reboot();
    if (e == ESP_OK) {
        return CLI_OK;
    }
    /* ESP_ERR_INVALID_STATE = timer del riavvio; altrimenti la cancellazione NVS */
    return CLI_ERR(CLI_ERR_HW_BASE, e == ESP_ERR_INVALID_STATE ? "reboot_error" : "nvs_error");
}

static cli_result_t cmd_config(int argc, char **argv)
{
    if (argc < 2) {
        return bad_args();
    }
    const char *sub = argv[1];
    if (strcmp(sub, "get") == 0) {
        return sub_get(argc - 1, argv + 1);
    }
    if (strcmp(sub, "set") == 0) {
        return sub_set(argc - 1, argv + 1);
    }
    if (strcmp(sub, "setx") == 0) {
        return sub_setx(argc - 1, argv + 1);
    }
    if (strcmp(sub, "save") == 0) {
        return sub_save(argc - 1, argv + 1);
    }
    if (strcmp(sub, "discard") == 0) {
        return sub_discard(argc - 1, argv + 1);
    }
    if (strcmp(sub, "reset") == 0) {
        return sub_reset(argc - 1, argv + 1);
    }
    return bad_args();
}

esp_err_t config_cli_register(void)
{
    return cli_register("config", "config get|set|setx|save|discard|reset", cmd_config);
}
