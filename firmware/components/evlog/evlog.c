/* Log degli eventi: ring buffer protetto da mutex, timestamp = uptime in ms, copia su ESP_LOGI. */
#include "evlog.h"
#include "evlog_ring.h"
#include "evlog_priv.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static const char *TAG = "evlog";

static evlog_ring_t s_ring; /* zero-inizializzato = ring vuoto valido, quindi usabile prima di evlog_init() */
static SemaphoreHandle_t s_mutex;

static void lock(void)
{
    if (s_mutex != NULL) {
        xSemaphoreTake(s_mutex, portMAX_DELAY);
    }
}

static void unlock(void)
{
    if (s_mutex != NULL) {
        xSemaphoreGive(s_mutex);
    }
}

esp_err_t evlog_init(void)
{
    if (s_mutex == NULL) {
        s_mutex = xSemaphoreCreateMutex();
        if (s_mutex == NULL) {
            return ESP_ERR_NO_MEM;
        }
    }
    return ESP_OK;
}

void evlog_add(const char *fmt, ...)
{
    char text[EVLOG_TEXT_MAX + 1];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap); /* tronca a 60 caratteri */
    va_end(ap);
    for (char *p = text; *p; p++) {
        if (*p == '\n' || *p == '\r') {
            *p = ' ';
        }
    }
    uint32_t t_ms = (uint32_t)(esp_timer_get_time() / 1000);
    lock();
    evlog_ring_push(&s_ring, t_ms, text);
    unlock();
    ESP_LOGI(TAG, "%s", text);
}

size_t evlog_priv_count(void)
{
    lock();
    size_t n = evlog_ring_count(&s_ring);
    unlock();
    return n;
}

bool evlog_priv_get(size_t i, evlog_entry_t *out)
{
    lock();
    bool ok = evlog_ring_get(&s_ring, i, out);
    unlock();
    return ok;
}

void evlog_priv_clear(void)
{
    lock();
    evlog_ring_init(&s_ring);
    unlock();
}
