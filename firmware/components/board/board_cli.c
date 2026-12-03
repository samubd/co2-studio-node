/* Comandi `led` e `button` della CLI; il lampeggio e' un esp_timer periodico. */
#include "board.h"
#include "board_led_args.h"

#include "cli.h"
#include "driver/gpio.h"
#include "esp_timer.h"

static esp_timer_handle_t s_blink_timer;
static bool s_blink_level;
static board_led_mode_t s_mode = BOARD_LED_MODE_OFF;

static void blink_cb(void *arg)
{
    (void)arg;
    s_blink_level = !s_blink_level;
    board_led_set(s_blink_level);
}

static esp_err_t led_apply(const board_led_cmd_t *cmd)
{
    esp_err_t err = ESP_OK;
    if (esp_timer_is_active(s_blink_timer)) {
        err = esp_timer_stop(s_blink_timer);
        if (err != ESP_OK) {
            return err;
        }
    }
    s_mode = cmd->mode;
    switch (cmd->mode) {
    case BOARD_LED_MODE_ON:
        board_led_set(true);
        break;
    case BOARD_LED_MODE_OFF:
        board_led_set(false);
        break;
    case BOARD_LED_MODE_BLINK:
        s_blink_level = true;
        board_led_set(true);
        err = esp_timer_start_periodic(s_blink_timer, (uint64_t)cmd->period_ms * 1000ULL);
        break;
    }
    return err;
}

static cli_result_t cmd_led(int argc, char **argv)
{
    board_led_cmd_t cmd;
    if (!board_led_parse(argc, argv, &cmd)) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    if (led_apply(&cmd) != ESP_OK) {
        return CLI_ERR(CLI_ERR_HW_BASE, "led_error");
    }
    cli_print("led=%s", board_led_mode_name(s_mode));
    return CLI_OK;
}

static cli_result_t cmd_button(int argc, char **argv)
{
    (void)argv;
    if (argc != 1) {
        return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    }
    cli_print("button=%s", board_button_pressed() ? "pressed" : "released");
    return CLI_OK;
}

esp_err_t board_cli_register(void)
{
    const esp_timer_create_args_t targs = { .callback = blink_cb, .name = "led_blink" };
    esp_err_t err = esp_timer_create(&targs, &s_blink_timer);
    if (err != ESP_OK) {
        return err;
    }
    /* ingresso con pull-up interno: sulla S2 mini senza pull-up GPIO0 galleggia e legge "premuto" (T5) */
    const gpio_config_t btn = {
        .pin_bit_mask = 1ULL << BOARD_PIN_BUTTON,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    err = gpio_config(&btn);
    if (err != ESP_OK) {
        return err;
    }
    if ((err = cli_register("led", "led on|off|blink [periodo_ms 50..5000]", cmd_led)) != ESP_OK ||
        (err = cli_register("button", "stato del pulsante BOOT", cmd_button)) != ESP_OK) {
        return err;
    }
    const board_led_cmd_t init = { .mode = BOARD_LED_MODE_BLINK, .period_ms = BOARD_LED_BLINK_DEFAULT_MS };
    return led_apply(&init);
}
