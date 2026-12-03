/* Firmware di bring-up: banner e CLI su console USB CDC (help, ping, info, led, button, i2c, scd, reboot).
 * Il LED parte lampeggiante a 500 ms; da quel momento lo comanda il comando `led`. */
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_app_desc.h"

#include "board.h"
#include "cli.h"
#include "i2c_bus.h"
#include "scd41_cli.h"
#include "sysinfo.h"

void app_main(void)
{
    printf("# co2-studio-node bringup %s\n", esp_app_get_description()->version);
    fflush(stdout);

    board_led_init();
    ESP_ERROR_CHECK(board_button_init());
    ESP_ERROR_CHECK(cli_start());
    ESP_ERROR_CHECK(board_cli_register());     /* led (parte da blink 500 ms), button */
    ESP_ERROR_CHECK(i2c_bus_cli_register());   /* i2c scan, i2c freq (inizializza il bus a 100 kHz) */
    ESP_ERROR_CHECK(scd41_cli_register());     /* scd ...: libreria aperta al primo comando, non all'avvio */
    ESP_ERROR_CHECK(sysinfo_cli_register());   /* info, reboot */

    /* LED e CLI girano nel timer e nel task della CLI: il task principale non ha altro da fare. */
    vTaskDelete(NULL);
}
