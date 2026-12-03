/* Formattazione dei valori di `info` leggibili da uno script (logica pura, testata sul PC). */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* MAC come `aa:bb:cc:dd:ee:ff` (minuscolo). `out` deve avere almeno 18 byte. */
void sysinfo_format_mac(const uint8_t mac[6], char *out, size_t out_size);

/* Nome breve di esp_reset_reason_t: poweron, ext, sw, panic, int_wdt, task_wdt, wdt, deepsleep, brownout,
 * sdio, usb, jtag, efuse, pwr_glitch, cpu_lockup; "unknown" per valori fuori tabella. */
const char *sysinfo_reset_reason_name(int reason);

#ifdef __cplusplus
}
#endif
