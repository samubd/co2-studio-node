---
titolo: Firmware — resilienza (TWDT e I2C bus recovery)
tag: [firmware, resilienza, watchdog, i2c]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.6, decisions/0003-configurazione-v1-senza-web-ui.md, ../specs/002-nodo-base/design.md, ../../firmware/components/measure/measure.c, ../../firmware/node/main/main.c, tests/002-nodo-base.md]
aggiornato: 2026-12-03
stato: verificato
---

# Firmware — resilienza

## Task Watchdog Timer (TWDT)

Nel nodo ([spec 002](../../specs/002-nodo-base/design.md), REQ-002-11) il task di misura si iscrive al TWDT e lo nutre
a ogni giro (≤ 1 s); timeout **30 s** con **panico** (`CONFIG_ESP_TASK_WDT_TIMEOUT_S=30`, `CONFIG_ESP_TASK_WDT_PANIC=y`
in `firmware/node/sdkconfig.defaults`). Al timeout la board si riavvia con `reset_reason=task_wdt` (verificato con
`debug wdt`: riavvio dopo ~30 s, anche con la porta chiusa). Gli altri task non sono iscritti (MQTT arriverà con la spec 003). Dettagli:
[misura](misura.md).

> **Delta S2 mini:** single-core, quindi il TWDT controlla anche l'idle task della CPU 0 oltre al task di misura.

### Watchdog con la porta chiusa (T4): il riavvio avviene, è la console a restare muta

In T3 si era scritto che con la porta chiusa durante il panico "il riavvio non parte finché la porta non viene
riaperta". Rifatta la prova in T4 con il Wi-Fi attivo, usando l'evento `boot prev_reset_reason=<nome>` (motivo del boot
precedente, salvato in RTC e scritto nel log al boot successivo): `debug wdt`, porta chiusa dopo 1 s, attesa di 70 s,
riapertura. Esito identico in **quattro configurazioni** (panico con stampa e senza `BOOTLOADER_SKIP_VALIDATE_ALWAYS`,
`PANIC_SILENT_REBOOT`, con e senza un gancio sulla ISR del watchdog): la board **si riavvia** (`prev_reset_reason=task_wdt`,
`status` torna `running`) ma la console è **muta**: i comandi arrivano (un `reboot` alla cieca funziona) e le risposte
no. Quindi `CONFIG_ESP_SYSTEM_PANIC_SILENT_REBOOT` **non serve** al riavvio e non è stato adottato; il riavvio da
watchdog funziona anche se nessuno legge la console. Il problema vero è la console muta.

### Console USB muta dopo un riavvio senza host collegato

- **Sintomo** (build con Wi-Fi): dopo un riavvio avvenuto mentre la porta è chiusa (watchdog, `reboot` con la porta chiusa
  prima dello scadere dei 300 ms, reset RTS di `esptool`/`flash.ps1` con la porta già chiusa) la porta COM c'è ma non arriva
  nessun byte; la board funziona (Wi-Fi, ping). Riaprire la porta, ripetere l'apertura, alzare/abbassare DTR non serve.
- **Rimedio:** un riavvio con l'host collegato per tutto il boot: aprire la porta, inviare `reboot` (o `config reset
  --confirm`) **alla cieca**, tenere la porta aperta ~3 s, richiuderla e riaprirla: la console torna. Il
  riavvio con la porta aperta e richiusa dopo ≥ 1,3 s non la ammutolisce.
- **Dati:** nei registri USB (endpoint IN, interrupt, `dsts`) lo stato "muto" e quello "vivo" sono identici. Non dipende dal
  volume di output (bootloader muto e `LOG_DEFAULT_LEVEL_WARN` non cambiano nulla), né dal pulsante/LED (disattivato `ui`:
  stesso esito). Il firmware T3 (senza Wi-Fi, 220 kB) sopravvive ai reset senza host (3/3); `node` con Wi-Fi (850 kB) no
  (decine di prove, quasi sempre muta); `node` senza Wi-Fi 5/6 e poi 1/5. Il tempo del bootloader (convalida dell'immagine)
  è un candidato: `BOOTLOADER_SKIP_VALIDATE_ALWAYS=y` ha dato 6/6 "vivo" nei reset RTS in una serie, ma nella
  configurazione finale 1/2 e **mai** con il riavvio a host assente (`reboot` con porta chiusa: 3/3 muta). Non adottato.
- **Provato senza effetto:** `CONFIG_ESP_CONSOLE_USB_CDC_SUPPORT_ETS_PRINTF` (ISR USB in IRAM), disconnessione USB di
  300 ms all'avvio, gancio `esp_task_wdt_isr_user_handler` che esegue `esp_usb_console_before_restart()`.
- **Provato e dannoso:** un gestore di riavvio che azzera i flag di persistenza USB (`chip_usb_set_persist_flags(0)`) fa
  ri-enumerare il dispositivo e Windows lascia `COM58` inutilizzabile ("Un dispositivo collegato al sistema non è in
  funzione", anche per `esptool`) finché non si ricollega il cavo o non si passa dal download mode.
- **Ipotesi non verificate:** stato del driver ROM CDC dopo il riavvio con persistenza USB senza che l'host stia
  leggendo; dati di toggle dell'endpoint IN. Il sorgente è `components/esp_usb_cdc_rom_console/usb_console.c` di IDF.

**Verifica in T6** ([report](../tests/002-hil-report-2026-12-03.md)): nella fase A di `hil_002.py` nessun riavvio ha reso muta la console (riavvii con la porta chiusa dopo 1,5 s dall'`OK`; `debug wdt` con la porta aperta: riavvio dopo 30 s, console viva), 0 recuperi serviti. Provocata apposta (`reboot`, porta chiusa dopo 0,1 s) la console è muta e `recover_console` di `hil_002.py` la recupera al primo tentativo. La porta USB non sparisce durante i riavvii (persistenza USB): il riavvio si riconosce da `uptime_s`.

**Download mode durante il provisioning (T7, 2026-12-05, una volta su almeno 6):** dopo il reset da pulsante,
`provision.py` lanciato da `hil_002.py` si è fermato a metà (5 comandi OK, poi nessuna risposta) e la board era in
download mode: il `reboot` alla cieca non basta. Recupero: `python -m esptool --chip esp32s2 -p <porta> --after
hard-reset chip-id`, poi `reboot` alla cieca. Causa non determinata ([report](../tests/002-hil-report-2026-12-05-fase-b.md)).

**Regole per gli script (valgono finché la causa non è chiarita):** se `ping` non risponde dopo un riavvio, inviare
`reboot` alla cieca, tenere la porta aperta 3 s, riaprire; se ancora non risponde, la board può essere in download
mode: `esptool ... --after hard-reset chip-id` e di nuovo `reboot` alla cieca. Ricordare che la perdita della console non significa che la
board sia ferma (verificare con `ping` dell'IP e con `boot prev_reset_reason=` nel log). Il firmware in produzione
non dipende dalla console: telemetria e riavvii da watchdog funzionano anche senza host.

## Rollback OTA

Se il nuovo firmware non riesce a connettersi a MQTT, si torna al firmware precedente
([sicurezza](sicurezza.md), [ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)).

## I2C bus recovery

Nel nodo (REQ-002-10), dopo **3 errori consecutivi** di `data_ready`/`read` (NACK, timeout, [CRC-8](../scd41/crc8.md),
qualsiasi errore di bus):

1. evento `sensore: recupero` e contatore `recoveries`;
2. `i2c_bus_recover()` (`i2c_master_bus_reset` del driver IDF: la sequenza di impulsi su SCL è del driver);
3. reinizializzazione completa come all'avvio (stop, `reinit`, parametri della NVS in RAM, start);
4. se fallisce: stato `fault` ed evento `sensore: fault`, nuovo tentativo ogni 60 s, evento `sensore: ok` al successo.

Nessun riavvio della MCU. Verifica sulla board con `debug sensor_fail <n>` (errori simulati, D7):
`n = 3` → recupero e letture di nuovo valide; `n = 40` → `fault` dopo ~3 s e `ok` dopo ~63 s. Lo scollegamento reale
del sensore resta da provare (T6). Dettagli: [misura](misura.md).

## Vedi anche

- [Interfaccia I2C](../scd41/interfaccia-i2c.md)
- [CRC-8](../scd41/crc8.md)
- [Logging](logging.md)
- [Misura](misura.md)
- [Stack tecnologico](stack-tecnologico.md)
