---
titolo: Firmware — stack tecnologico
tag: [firmware, stack]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.1]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — stack tecnologico

## Opzioni previste dalla specifica

Linguaggio **C/C++** con una di queste due scelte:

- ESP-IDF nativo;
- framework Arduino tramite PlatformIO.

## Motivazioni

- gestione deterministica della memoria per operatività 24/7;
- server HTTP asincrono;
- libreria ufficiale Sensirion C/C++;
- Watchdog hardware (TWDT), vedi [resilienza](resilienza.md);
- supporto OTA dual-partition, vedi [sicurezza](sicurezza.md).

> **Nota:** la scelta definitiva fra ESP-IDF e Arduino/PlatformIO sarà un ADR (non ancora scritto).

> **Delta S2 mini:** da valutare, vedi [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Vedi anche

- [Principi architetturali](principi-architetturali.md)
- [Resilienza](resilienza.md)
- [Sicurezza](sicurezza.md)
