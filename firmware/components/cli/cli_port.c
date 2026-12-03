/* I/O della CLI su hardware: task di lettura da stdin (USB CDC) e hook dei log di IDF. */
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <unistd.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "cli.h"
#include "cli_line.h"

static const char *TAG = "cli";

/* Hook di esp_log_set_vprintf: i log di IDF escono con il prefisso "# " per riga, cosi' non si
 * confondono con le risposte (messaggi spontanei: vedi protocollo). Una sola fwrite per messaggio. */
static int log_vprintf(const char *fmt, va_list ap)
{
    char raw[192];
    char out[256];
    int n = vsnprintf(raw, sizeof(raw), fmt, ap);
    if (n < 0) {
        return n;
    }
    size_t len = cli_log_prefix(raw, out, sizeof(out));
    fwrite(out, 1, len, stdout);
    return (int)len;
}

static void cli_task(void *arg)
{
    (void)arg;
    uint8_t buf[64];
    for (;;) {
        /* Lettura diretta con read(): niente buffer stdio e niente flag EOF "appiccicoso". In modalita'
         * bloccante read() dorme finche' arrivano byte; in polling restituisce -1/EWOULDBLOCK. */
        ssize_t n = read(STDIN_FILENO, buf, sizeof(buf));
        if (n > 0) {
            for (ssize_t i = 0; i < n; i++) {
                cli_feed((char)buf[i]);
            }
        } else {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
}

esp_err_t cli_start(void)
{
    esp_err_t err = cli_init();
    if (err != ESP_OK) {
        return err;
    }
    esp_log_set_vprintf(log_vprintf);

    int flags = fcntl(STDIN_FILENO, F_GETFL, 0);
    bool blocking = false;
    if (flags >= 0 && fcntl(STDIN_FILENO, F_SETFL, flags & ~O_NONBLOCK) == 0) {
        blocking = true;
    }
    ESP_LOGI(TAG, "lettura stdin %s", blocking ? "bloccante" : "in polling (10 ms)");

    if (xTaskCreate(cli_task, "cli", 4096, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
