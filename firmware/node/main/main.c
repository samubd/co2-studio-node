/* Firmware del nodo (spec 002). T1: banner, NVS, log degli eventi, configurazione e CLI (config, log, info,
 * reboot). T3: task di misura (sensor, telemetry, debug). Stati e Wi-Fi arrivano in T4. */
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_app_desc.h"
#include "esp_system.h"
#include "nvs_flash.h"

#include "cli.h"
#include "config.h"
#include "evlog.h"
#include "i2c_bus.h"
#include "measure.h"
#include "sysinfo.h"
#include "sysinfo_fmt.h"

static void nvs_start(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

void app_main(void)
{
    printf("# co2-studio-node node %s\n", esp_app_get_description()->version);
    fflush(stdout);

    nvs_start();
    ESP_ERROR_CHECK(evlog_init());
    ESP_ERROR_CHECK(config_init());
    ESP_ERROR_CHECK(cli_start());
    ESP_ERROR_CHECK(config_cli_register());
    ESP_ERROR_CHECK(evlog_cli_register());
    ESP_ERROR_CHECK(sysinfo_cli_register());   /* info, reboot */

    ESP_ERROR_CHECK(i2c_bus_init());
    ESP_ERROR_CHECK(measure_start());
    ESP_ERROR_CHECK(measure_cli_register());   /* sensor, telemetry, debug */

    evlog_add("boot reset_reason=%s", sysinfo_reset_reason_name((int)esp_reset_reason()));

    /* La CLI gira nel suo task: il task principale non ha altro da fare (per ora). */
    vTaskDelete(NULL);
}
