/* Comando `i2c scan` e `i2c freq <hz>` della CLI. */
#include <string.h>

#include "i2c_bus.h"

#include "cli.h"
#include "esp_log.h"
#include "esp_timer.h"

#define SCAN_BUDGET_MS  1500   /* oltre, si abbandona con ERR 10: il limite della spec e' 2 s */

static const char *TAG = "i2c_cli";

typedef struct {
    int64_t t_start_us;
    bool over_budget;
    uint8_t last_addr;   /* ultimo indirizzo provato: se la scan fallisce e' quello che ha dato l'errore */
} scan_ctx_t;

static esp_err_t scan_probe(uint8_t addr, void *ctx)
{
    scan_ctx_t *c = ctx;
    if ((esp_timer_get_time() - c->t_start_us) / 1000 > SCAN_BUDGET_MS) {
        c->over_budget = true;
        return ESP_ERR_TIMEOUT;
    }
    c->last_addr = addr;
    return i2c_bus_probe(addr);
}

static cli_result_t cmd_scan(void)
{
    scan_ctx_t ctx = { .t_start_us = esp_timer_get_time() };
    i2c_scan_result_t res;
    esp_err_t err = i2c_scan_run(scan_probe, &ctx, &res);
    /* la probe di IDF gira sempre a 100 kHz: a 400 kHz ogni dispositivo trovato si riconferma alla frequenza impostata */
    if (err == ESP_OK && i2c_bus_get_freq() != I2C_FREQ_STANDARD_HZ) {
        for (size_t i = 0; i < res.count && err == ESP_OK; i++) {
            err = i2c_bus_probe_at_freq(res.addrs[i]);
            if (err != ESP_OK) {
                ESP_LOGW(TAG, "0x%02x risponde a 100 kHz ma non a %u Hz", res.addrs[i], (unsigned)i2c_bus_get_freq());
            }
        }
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "scan fallita: %s su 0x%02x%s", esp_err_to_name(err), ctx.last_addr,
                 ctx.over_budget ? " (tempo massimo)" : "");
        i2c_bus_recover();
        return CLI_ERR(CLI_ERR_HW_BASE, "i2c_error");
    }
    int64_t elapsed_ms = (esp_timer_get_time() - ctx.t_start_us) / 1000;
    char line[16];
    for (size_t i = 0; i < res.count; i++) {
        if (i2c_scan_format_addr(line, sizeof(line), res.addrs[i]) > 0) {
            cli_print("%s", line);
        }
    }
    cli_print("count=%u", (unsigned)res.count);
    cli_print("elapsed_ms=%d", (int)elapsed_ms);
    return CLI_OK;
}

static cli_result_t cmd_freq(const char *arg)
{
    uint32_t hz;
    if (!i2c_freq_parse(arg, &hz)) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    if (i2c_bus_set_freq(hz) != ESP_OK) {
        return CLI_ERR(CLI_ERR_HW_BASE, "i2c_error");
    }
    cli_print("freq=%u", (unsigned)hz);
    return CLI_OK;
}

static cli_result_t cmd_i2c(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "scan") == 0) {
        return cmd_scan();
    }
    if (argc == 3 && strcmp(argv[1], "freq") == 0) {
        return cmd_freq(argv[2]);
    }
    return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
}

esp_err_t i2c_bus_cli_register(void)
{
    esp_err_t err = i2c_bus_init();
    if (err != ESP_OK) {
        return err;
    }
    return cli_register("i2c", "i2c scan | i2c freq 100000|400000", cmd_i2c);
}
