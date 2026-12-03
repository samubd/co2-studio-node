---
titolo: Firmware — stack tecnologico
tag: [firmware, stack]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.1, https://github.com/Sensirion/embedded-i2c-scd4x]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — stack tecnologico

## Opzioni previste dalla specifica (§4.1)

Linguaggio **C/C++** con una di queste due scelte:

- ESP-IDF nativo;
- framework Arduino tramite PlatformIO.

## Motivazioni

- gestione deterministica della memoria per operatività 24/7;
- server HTTP asincrono;
- libreria ufficiale Sensirion C/C++;
- Watchdog hardware (TWDT), vedi [resilienza](resilienza.md);
- supporto OTA dual-partition, vedi [sicurezza](sicurezza.md).

## Scelta fatta

**ESP-IDF nativo**, senza Arduino né PlatformIO. Il driver del sensore è il driver C ufficiale Sensirion
`embedded-i2c-scd4x` v1.2.0 (BSD-3-Clause), con un HAL I2C del progetto sul driver `i2c_master` di IDF.
Motivazioni e confronto fra le due opzioni: [ADR-0002](../decisions/0002-framework-esp-idf-nativo.md).
La [libreria Arduino Sensirion](../scd41/libreria-arduino.md) non è usata.

Differenze dovute al target S2 mini: [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Vedi anche

- [Principi architetturali](principi-architetturali.md)
- [Resilienza](resilienza.md)
- [Sicurezza](sicurezza.md)
