---
titolo: Firmware — resilienza (TWDT e I2C bus recovery)
tag: [firmware, resilienza, watchdog, i2c]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.6, decisions/0003-configurazione-v1-senza-web-ui.md]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — resilienza

## Task Watchdog Timer (TWDT)

Attivo sui task critici (sensor polling e MQTT) con timeout di 15–30 s.

> **Delta S2 mini:** da valutare, vedi [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Rollback OTA

Se il nuovo firmware non riesce a connettersi a MQTT, si torna al firmware precedente
([sicurezza](sicurezza.md), [ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)).

## I2C bus recovery

Dopo 3 errori consecutivi di lettura o [CRC-8](../scd41/crc8.md):

1. sequenza di recovery su SCL;
2. `reinit` del sensore ([EEPROM e persistenza](../scd41/eeprom-e-persistenza.md));
3. solo se persiste, segnalazione di fault.

La sequenza esatta su SCL non è descritta nella specifica. Gli errori I2C sono visibili nella Dashboard
della [Web UI](web-ui.md).

## Vedi anche

- [Interfaccia I2C](../scd41/interfaccia-i2c.md)
- [CRC-8](../scd41/crc8.md)
- [Logging](logging.md)
- [Stack tecnologico](stack-tecnologico.md)
