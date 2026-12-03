---
titolo: Firmware — resilienza (TWDT e I2C bus recovery)
tag: [firmware, resilienza, watchdog, i2c]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.6, decisions/0003-configurazione-v1-senza-web-ui.md, ../specs/002-nodo-base/design.md, ../../firmware/components/measure/measure.c, tests/002-nodo-base.md]
aggiornato: 2026-12-03
stato: verificato
---

# Firmware — resilienza

## Task Watchdog Timer (TWDT)

Nel nodo ([spec 002](../../specs/002-nodo-base/design.md), REQ-002-11) il task di misura si iscrive al TWDT e lo nutre
a ogni giro (≤ 1 s); timeout **30 s** con **panico** (`CONFIG_ESP_TASK_WDT_TIMEOUT_S=30`, `CONFIG_ESP_TASK_WDT_PANIC=y`
in `firmware/node/sdkconfig.defaults`). Al timeout la board si riavvia con `reset_reason=task_wdt` (verificato con
`debug wdt`: riavvio dopo ~30 s). Gli altri task non sono iscritti (MQTT arriverà con la spec 003). Dettagli:
[misura](misura.md).

> **Delta S2 mini:** single-core, quindi il TWDT controlla anche l'idle task della CPU 0 oltre al task di misura.
> **Gotcha per gli script:** durante il panico il dump esce sulla console USB; con la porta **chiusa** dall'host
> l'uscita si blocca e il riavvio non parte finché la porta non viene riaperta. Per i test di watchdog tenere la
> porta aperta e leggere (il riavvio avviene dopo ~30 s e la porta resta utilizzabile).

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
