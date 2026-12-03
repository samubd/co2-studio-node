---
titolo: Firmware — sicurezza
tag: [firmware, sicurezza, ota, nvs]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.5, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.6]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — sicurezza

## Credenziali

- Salvate in NVS.
- Le password Wi-Fi e MQTT non sono mai restituite in chiaro da `GET /api/config`
  ([API REST](api-rest.md)).

## HTTP Basic Auth

Opzionale, attivabile dalla sezione Sistema e sicurezza della [Web UI](web-ui.md). Credenziali di
accesso e comportamento sugli endpoint non sono specificati.

## Aggiornamento OTA

Upload di un file `.bin` dalla Web UI (endpoint `/api/ota`). Lo stack prevede supporto OTA
dual-partition ([stack tecnologico](stack-tecnologico.md)).

> **Delta S2 mini:** da valutare, vedi [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Factory Reset NVS

Azione disponibile nella Web UI (*Factory Reset NVS*). Distinto dal
[factory reset del sensore](../scd41/eeprom-e-persistenza.md), che agisce sull'SCD41.
Cosa venga cancellato nel dettaglio non è indicato.

## Vedi anche

- [API REST](api-rest.md)
- [Web UI](web-ui.md)
- [Stack tecnologico](stack-tecnologico.md)
- [Wi-Fi e provisioning](wifi-e-provisioning.md)
