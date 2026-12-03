---
titolo: Firmware — pagina web di management
tag: [firmware, web-ui]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.5]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — pagina web di management

> **Rimandata alla v2** ([ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)). Pagina conservata come riferimento.

Asset HTML/CSS/JS minificati e compressi in `gzip` in flash, zero dipendenze CDN. Comunicazione tramite
[API REST](api-rest.md) JSON.

## Sezioni

### 1. Dashboard

- Valori live: CO₂, temperatura, umidità.
- Diagnostica: IP, RSSI, stato MQTT, uptime, versione firmware, errori I2C, seriale SCD41.

### 2. Rete

Scansione Wi-Fi, SSID/password, hostname mDNS, DHCP o IP statico (IP, netmask, gateway, DNS).
Vedi [Wi-Fi e provisioning](wifi-e-provisioning.md).

### 3. MQTT

Broker host/IP, porta (default 1883), username/password, client ID, base topic, intervallo di
pubblicazione, flag *Retain telemetry* e *Auto-Discovery*. Vedi [telemetria](mqtt-telemetria.md) e
[Home Assistant discovery](home-assistant-discovery.md).

### 4. Sensore SCD41 e calibrazione

- Modalità operativa: `Periodic (5s)` / `Low Power Periodic (30s)`
  ([modalità di misura](../scd41/modalita-di-misura.md)).
- `Temperature Offset` (°C, step 0,1) e `Altitudine` (m s.l.m.)
  ([compensazione](../scd41/compensazione-temperatura-e-pressione.md)).
- Toggle **ASC** ON/OFF e `ASC Target` (default 400 ppm) ([ASC](../scd41/calibrazione-asc.md)).
- **Wizard FRC:** campo target ppm, avvio con countdown di 3 minuti e feedback `OK` + correzione
  applicata / `Errore` ([FRC](../scd41/forced-recalibration.md)).
- Pulsante *Factory Reset Sensore* (`perform_factory_reset`, [EEPROM](../scd41/eeprom-e-persistenza.md)).

### 5. Sistema e sicurezza

HTTP Basic Auth opzionale, aggiornamento firmware OTA (upload `.bin`), *Riavvia Dispositivo*,
*Factory Reset NVS*, visualizzazione dei log di sistema ([logging](logging.md), [sicurezza](sicurezza.md)).

## Vedi anche

- [API REST](api-rest.md)
- [Sicurezza](sicurezza.md)
- [Forced Recalibration](../scd41/forced-recalibration.md)
- [MQTT comandi](mqtt-comandi.md)
