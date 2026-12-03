/* Firmware di bring-up: banner, LED che lampeggia, CLI su console USB CDC (help, ping). */
#include <stdbool.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_app_desc.h"

#include "board.h"
#include "cli.h"

void app_main(void)
{
    printf("# co2-studio-node bringup %s\n", esp_app_get_description()->version);
    fflush(stdout);

    board_led_init();
    ESP_ERROR_CHECK(cli_start());

    bool on = false;
    for (;;) {
        on = !on;
        board_led_set(on);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
