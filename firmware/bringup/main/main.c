/* Firmware di bring-up: banner e CLI su console USB CDC (help, ping, info, led, button, reboot).
 * Il LED parte lampeggiante a 500 ms; da quel momento lo comanda il comando `led`. */
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_app_desc.h"

#include "board.h"
#include "cli.h"
#include "sysinfo.h"

void app_main(void)
{
    printf("# co2-studio-node bringup %s\n", esp_app_get_description()->version);
    fflush(stdout);

    board_led_init();
    ESP_ERROR_CHECK(cli_start());
    ESP_ERROR_CHECK(board_cli_register());     /* led (parte da blink 500 ms), button */
    ESP_ERROR_CHECK(sysinfo_cli_register());   /* info, reboot */

    /* LED e CLI girano nel timer e nel task della CLI: il task principale non ha altro da fare. */
    vTaskDelete(NULL);
}
