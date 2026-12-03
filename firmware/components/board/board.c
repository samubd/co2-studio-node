#include "board.h"
#include "driver/gpio.h"

esp_err_t board_led_init(void)
{
    const gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << BOARD_PIN_LED,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        return err;
    }
    board_led_set(false);
    return ESP_OK;
}

void board_led_set(bool on)
{
    gpio_set_level(BOARD_PIN_LED, on ? BOARD_LED_ACTIVE_LEVEL : !BOARD_LED_ACTIVE_LEVEL);
}

esp_err_t board_button_init(void)
{
    /* ingresso con pull-up interno: sulla S2 mini senza pull-up GPIO0 galleggia e legge "premuto" (T5) */
    const gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << BOARD_PIN_BUTTON,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    return gpio_config(&cfg);
}

bool board_button_pressed(void)
{
    return gpio_get_level(BOARD_PIN_BUTTON) == BOARD_BUTTON_ACTIVE_LEVEL;
}
