/* Firmware di bring-up: banner, LED che lampeggia, console USB CDC (ping). */
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_app_desc.h"

#include "board.h"

#define LINE_MAX_LEN 128

static void handle_line(const char *line)
{
    if (line[0] == '\0') {
        return; /* riga vuota: ignorata (il CR del CRLF diventa una riga vuota) */
    }
    if (strcmp(line, "ping") == 0) {
        printf("OK\n");
    } else {
        printf("ERR 1 unknown_command\n");
    }
    fflush(stdout);
}

/* Legge righe da stdin (console USB CDC), senza prompt e senza eco. */
static void console_task(void *arg)
{
    char line[LINE_MAX_LEN + 1];
    size_t len = 0;
    for (;;) {
        int c = fgetc(stdin);
        if (c == EOF) {
            /* Con la console USB CDC fgetc() restituisce EOF quando non ci sono dati (non
             * bloccante). clearerr() e' igiene: il flag EOF di newlib e' appiccicoso. La "console
             * muta" osservata alle riaperture NON dipendeva da qui ma dall'host (RTS alto):
             * vedi kb/troubleshooting/console-muta-riavvio-da-rts.md. */
            clearerr(stdin);
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }
        if (c == '\n' || c == '\r') {
            line[len] = '\0';
            handle_line(line);
            len = 0;
        } else if (len < LINE_MAX_LEN) {
            line[len++] = (char)c;
        }
        /* oltre LINE_MAX_LEN i caratteri vengono scartati (gestione ERR 3: task T4) */
    }
}

void app_main(void)
{
    printf("# co2-studio-node bringup %s\n", esp_app_get_description()->version);
    fflush(stdout);

    board_led_init();
    xTaskCreate(console_task, "console", 4096, NULL, 5, NULL);

    bool on = false;
    for (;;) {
        on = !on;
        board_led_set(on);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
