/* HAL del driver Sensirion (sensirion_i2c_hal.h) sopra il componente i2c_bus. Solo su board.
 * - SCD41 a 100 kHz (il device si aggiunge a 100 kHz anche se il bus e' impostato a 400 kHz);
 * - timeout di 50 ms (5 tick; con CONFIG_FREERTOS_HZ=100 meno di 3 tick scadono a caso: vedi kb/firmware/i2c.md);
 * - sleep che garantisce ALMENO l'attesa richiesta;
 * - statistiche: transazioni, NACK, timeout (i CRC li conta la libreria scd41). */
#include "sensirion_i2c_hal.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2c_bus.h"
#include "scd41_hal.h"
#include "scd41_logic.h"
#include "sensirion_common.h"
#include "sensirion_i2c.h"

#define SCD41_I2C_FREQ_HZ   100000
#define SCD41_XFER_TIMEOUT_MS 50

static i2c_master_dev_handle_t s_dev;
static scd41_hal_stats_t s_stats;
static bool s_expect_nack;

esp_err_t scd41_hal_open(uint8_t address)
{
    if (s_dev != NULL) {
        return ESP_OK;
    }
    esp_err_t err = i2c_bus_init();
    if (err != ESP_OK) {
        return err;
    }
    /* la frequenza e' del device e i2c_bus_add_device() usa quella corrente del bus: la si porta a 100 kHz e si ripristina */
    uint32_t prev = i2c_bus_get_freq();
    i2c_bus_set_freq(SCD41_I2C_FREQ_HZ);
    err = i2c_bus_add_device(address, &s_dev);
    i2c_bus_set_freq(prev);
    if (err != ESP_OK) {
        s_dev = NULL;
    }
    return err;
}

void scd41_hal_close(void)
{
    if (s_dev != NULL) {
        i2c_master_bus_rm_device(s_dev);
        s_dev = NULL;
    }
}

void scd41_hal_get_stats(scd41_hal_stats_t *stats)
{
    if (stats != NULL) {
        *stats = s_stats;
    }
}

void scd41_hal_reset_stats(void)
{
    s_stats = (scd41_hal_stats_t){0};
}

void scd41_hal_expect_nack(bool expect)
{
    s_expect_nack = expect;
}

static int8_t map_result(esp_err_t err, bool is_write)
{
    switch (err) {
    case ESP_OK:
        return NO_ERROR;
    case ESP_ERR_INVALID_RESPONSE:   /* NACK (i2c_master.c) */
        if (!(is_write && s_expect_nack)) {
            s_stats.nack++;
        }
        return I2C_NACK_ERROR;
    case ESP_ERR_TIMEOUT:
        s_stats.timeout++;
        return SCD41_HAL_ERR_TIMEOUT;
    default:
        return I2C_BUS_ERROR;
    }
}

int16_t sensirion_i2c_hal_select_bus(uint8_t bus_idx)
{
    return bus_idx == 0 ? NO_ERROR : NOT_IMPLEMENTED_ERROR;
}

void sensirion_i2c_hal_init(void)
{
    /* il device si apre con scd41_hal_open(), che restituisce un esp_err_t */
}

void sensirion_i2c_hal_free(void)
{
    scd41_hal_close();
}

int8_t sensirion_i2c_hal_read(uint8_t address, uint8_t *data, uint8_t count)
{
    (void)address;   /* l'indirizzo e' quello del device aperto */
    if (s_dev == NULL) {
        return I2C_BUS_ERROR;
    }
    s_stats.transactions++;
    return map_result(i2c_master_receive(s_dev, data, count, SCD41_XFER_TIMEOUT_MS), false);
}

int8_t sensirion_i2c_hal_write(uint8_t address, const uint8_t *data, uint8_t count)
{
    (void)address;
    if (s_dev == NULL) {
        return I2C_BUS_ERROR;
    }
    s_stats.transactions++;
    return map_result(i2c_master_transmit(s_dev, data, count, SCD41_XFER_TIMEOUT_MS), true);
}

void sensirion_i2c_hal_sleep_usec(uint32_t useconds)
{
    /* tick da 10 ms: arrotonda per eccesso e aggiunge un tick, perche' il primo puo' scadere subito */
    vTaskDelay(scd41_sleep_ticks(useconds, (uint32_t)portTICK_PERIOD_MS * 1000u));
}
