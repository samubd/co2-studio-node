/* Comandi `info` e `reboot`. Dettagli sul calcolo di psram_size: kb/hardware/wemos-s2-mini.md. */
#include "sysinfo.h"
#include "sysinfo_fmt.h"

#include <stdio.h>

#include "sdkconfig.h"
#include "cli.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_rom_sys.h"
#include "esp_system.h"
#include "esp_timer.h"
#if CONFIG_SPIRAM
#include "esp_psram.h"
#endif

#define EMB_PSRAM_NOMINAL_BYTES (2u * 1024u * 1024u)   /* ESP32-S2FN4R2: 2 MB */
#define REBOOT_DELAY_MS         300

static const char *TAG = "sysinfo";

static const char *chip_model_name(esp_chip_model_t m)
{
    switch (m) {
    case CHIP_ESP32:   return "ESP32";
    case CHIP_ESP32S2: return "ESP32-S2";
    case CHIP_ESP32S3: return "ESP32-S3";
    case CHIP_ESP32C3: return "ESP32-C3";
    default:           return "unknown";
    }
}

static cli_result_t cmd_info(int argc, char **argv)
{
    (void)argv;
    if (argc != 1) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    esp_chip_info_t ci;
    esp_chip_info(&ci);

    uint32_t flash_size = 0;
    if (esp_flash_get_physical_size(NULL, &flash_size) != ESP_OK) {
        flash_size = 0;
    }

    /* PSRAM: il flag CHIP_FEATURE_EMB_PSRAM (da efuse, package ESP32-S2FN4R2) dice se il chip ne ha una
     * integrata, anche con CONFIG_SPIRAM disattivato. Dimensione nominale 2 MB; se il supporto e' attivo
     * si riporta quella reale. */
    uint32_t psram_size = 0;
    int psram_enabled = 0;
#if CONFIG_SPIRAM
    psram_size = (uint32_t)esp_psram_get_size();
    psram_enabled = psram_size > 0;
#endif
    if (psram_size == 0 && (ci.features & CHIP_FEATURE_EMB_PSRAM)) {
        psram_size = EMB_PSRAM_NOMINAL_BYTES;
    }

    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char mac_str[18];
    sysinfo_format_mac(mac, mac_str, sizeof(mac_str));

    cli_print("fw_version=%s", esp_app_get_description()->version);
    cli_print("chip_model=%s", chip_model_name(ci.model));
    cli_print("chip_revision=%u.%u", (unsigned)(ci.revision / 100), (unsigned)(ci.revision % 100));
    cli_print("cores=%u", (unsigned)ci.cores);
    cli_print("cpu_mhz=%u", (unsigned)esp_rom_get_cpu_ticks_per_us());
    cli_print("flash_size=%u", (unsigned)flash_size);
    cli_print("psram_size=%u", (unsigned)psram_size);
    cli_print("psram_enabled=%d", psram_enabled);
    cli_print("mac=%s", mac_str);
    cli_print("heap_free=%u", (unsigned)esp_get_free_heap_size());
    cli_print("reset_reason=%s", sysinfo_reset_reason_name((int)esp_reset_reason()));
    cli_print("idf_version=%s", esp_get_idf_version());
    return CLI_OK;
}

static void restart_cb(void *arg)
{
    (void)arg;
    fflush(stdout);
    esp_restart();
}

static cli_result_t cmd_reboot(int argc, char **argv)
{
    (void)argv;
    if (argc != 1) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    ESP_LOGI(TAG, "riavvio richiesto");
    /* Dopo il ritorno la CLI emette `OK` e fa fflush; il riavvio parte dal timer, cosi' la risposta esce prima. */
    static esp_timer_handle_t timer;
    const esp_timer_create_args_t targs = { .callback = restart_cb, .name = "reboot" };
    if (timer == NULL && esp_timer_create(&targs, &timer) != ESP_OK) {
        return CLI_ERR(CLI_ERR_HW_BASE, "reboot_error");
    }
    if (esp_timer_start_once(timer, REBOOT_DELAY_MS * 1000ULL) != ESP_OK) {
        return CLI_ERR(CLI_ERR_HW_BASE, "reboot_error");
    }
    return CLI_OK;
}

esp_err_t sysinfo_cli_register(void)
{
    esp_err_t err = cli_register("info", "informazioni di sistema", cmd_info);
    if (err != ESP_OK) {
        return err;
    }
    return cli_register("reboot", "riavvia la scheda", cmd_reboot);
}
