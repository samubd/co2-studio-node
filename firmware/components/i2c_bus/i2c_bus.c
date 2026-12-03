#include "i2c_bus.h"

#include "board_pins.h"
#include "esp_log.h"

/* >= 3 tick di FreeRTOS (CONFIG_FREERTOS_HZ=100: 10 ms = 1 tick, che puo' scadere subito): con 10 ms ~85% delle scan fallivano */
#define PROBE_TIMEOUT_MS  30

static const char *TAG = "i2c_bus";
static i2c_master_bus_handle_t s_bus;
static uint32_t s_freq_hz = I2C_FREQ_STANDARD_HZ;

esp_err_t i2c_bus_init(void)
{
    if (s_bus != NULL) {
        return ESP_OK;
    }
    const i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = BOARD_PIN_I2C_SDA,
        .scl_io_num = BOARD_PIN_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,   /* riserva: le pull-up vere sono sul modulo (10 kOhm) */
    };
    esp_err_t err = i2c_new_master_bus(&cfg, &s_bus);
    if (err != ESP_OK) {
        s_bus = NULL;
        return err;
    }
    s_freq_hz = I2C_FREQ_STANDARD_HZ;
    ESP_LOGI(TAG, "bus pronto: SDA=%d SCL=%d %u Hz", BOARD_PIN_I2C_SDA, BOARD_PIN_I2C_SCL, (unsigned)s_freq_hz);
    return ESP_OK;
}

i2c_master_bus_handle_t i2c_bus_get_handle(void)
{
    return s_bus;
}

uint32_t i2c_bus_get_freq(void)
{
    return s_freq_hz;
}

esp_err_t i2c_bus_set_freq(uint32_t hz)
{
    if (!i2c_freq_valid(hz)) {
        return ESP_ERR_INVALID_ARG;
    }
    s_freq_hz = hz;
    return ESP_OK;
}

esp_err_t i2c_bus_add_device(uint8_t addr, i2c_master_dev_handle_t *out)
{
    if (s_bus == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (out == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    const i2c_device_config_t dev = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = s_freq_hz,
    };
    return i2c_master_bus_add_device(s_bus, &dev, out);
}

esp_err_t i2c_bus_probe(uint8_t addr)
{
    if (s_bus == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    return i2c_master_probe(s_bus, addr, PROBE_TIMEOUT_MS);
}

esp_err_t i2c_bus_probe_at_freq(uint8_t addr)
{
    if (s_bus == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    const i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = I2C_DEVICE_ADDRESS_NOT_USED,   /* l'indirizzo si scrive a mano nell'operazione */
        .scl_speed_hz = s_freq_hz,
    };
    i2c_master_dev_handle_t dev = NULL;
    esp_err_t err = i2c_master_bus_add_device(s_bus, &dev_cfg, &dev);
    if (err != ESP_OK) {
        return err;
    }
    const uint8_t addr_w = (uint8_t)(addr << 1);   /* indirizzo + bit W: nessun dato, nessun comando al device */
    i2c_operation_job_t ops[] = {
        { .command = I2C_MASTER_CMD_START },
        { .command = I2C_MASTER_CMD_WRITE, .write = { .ack_check = true, .data = &addr_w, .total_bytes = 1 } },
        { .command = I2C_MASTER_CMD_STOP },
    };
    err = i2c_master_execute_defined_operations(dev, ops, sizeof(ops) / sizeof(ops[0]), PROBE_TIMEOUT_MS);
    i2c_master_bus_rm_device(dev);
    if (err == ESP_OK || err == ESP_ERR_TIMEOUT) {
        return err;
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t i2c_bus_recover(void)
{
    if (s_bus == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    return i2c_master_bus_reset(s_bus);
}
