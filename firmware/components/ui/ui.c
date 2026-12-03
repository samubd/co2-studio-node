/* Task `ui`: legge il pulsante BOOT ogni 20 ms (debounce e temporizzazione in button_logic.c) e pilota il LED
 * (pattern in led_pattern.c). Al rilascio fra 5 e 15 s: evento, cancellazione della configurazione, riavvio. */
#include "ui.h"

#include "board.h"
#include "button_logic.h"
#include "config.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "evlog.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "measure.h"

#define UI_TICK_MS  20
#define UI_STACK    3072
#define UI_PRIORITY 4

static const char *TAG = "ui";
static volatile led_state_t s_state = LED_STATE_INIT;

void ui_set_state(led_state_t state)
{
    s_state = state;
}

static void ui_task(void *arg)
{
    (void)arg;
    btn_logic_t btn;
    btn_logic_init(&btn);
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&last, pdMS_TO_TICKS(UI_TICK_MS));
        int64_t t_ms = esp_timer_get_time() / 1000;

        switch (btn_logic_update(&btn, board_button_pressed(), t_ms)) {
        case BTN_EV_WAIT_RESET:
            evlog_add("pulsante: attesa reset");
            break;
        case BTN_EV_CANCELLED:
            evlog_add("pulsante: annullato");
            break;
        case BTN_EV_RESET:
            evlog_add("pulsante: reset config");
            if (config_reset_and_reboot() != ESP_OK) {
                evlog_add("pulsante: reset fallito");
            }
            break;
        case BTN_EV_NONE:
        default:
            break;
        }

        const led_cond_t cond = {
            .reset_pending = btn_logic_waiting(&btn),
            .sensor_fault = measure_sensor_state() == MEASURE_SENSOR_FAULT,
            .state = s_state,
        };
        board_led_set(led_pattern_level(&cond, (uint32_t)t_ms));
    }
}

esp_err_t ui_start(void)
{
    esp_err_t err = board_button_init();
    if (err == ESP_OK) {
        err = board_led_init();
    }
    if (err != ESP_OK) {
        return err;
    }
    if (xTaskCreate(ui_task, "ui", UI_STACK, NULL, UI_PRIORITY, NULL) != pdPASS) {
        ESP_LOGE(TAG, "task non creato");
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
