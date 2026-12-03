---
titolo: Firmware — configurazione dei parametri via MQTT
tag: [firmware, mqtt, configurazione]
fonti: [decisions/0003-configurazione-v1-senza-web-ui.md]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — configurazione dei parametri via MQTT

In v1 i parametri si cambiano via MQTT ([ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)),
non dalla Web UI.

## Topic

| Topic | Direzione | Contenuto |
| :--- | :--- | :--- |
| `<base_topic>/set` | in ingresso | JSON con una o più chiavi, es. `{"measure_mode": "low_power", "temp_offset_c": 2.5}` |
| `<base_topic>/set/result` | in uscita, QoS 1 | `{"ok": true}` oppure `{"ok": false, "error": "<motivo>"}` |
| `<base_topic>/config` | in uscita, retained, QoS 1 | configurazione corrente **senza segreti**, pubblicata all'avvio e dopo ogni `set` riuscito |

**Applicazione tutto-o-niente:** se una chiave non è valida non si applica nulla.

`set` è configurazione che resta salvata; le azioni una tantum sono in [MQTT comandi](mqtt-comandi.md)
(`cmd/*`).

## Chiavi ammesse in v1

| Chiave | Significato | Range |
| :--- | :--- | :--- |
| `measure_mode` (`periodic` / `low_power`) | [modalità di misura](../scd41/modalita-di-misura.md) | valori indicati |
| `temp_offset_c` | [temperature offset](../scd41/compensazione-temperatura-e-pressione.md) | consigliato 0–20 °C |
| `altitude_m` | [altitudine](../scd41/compensazione-temperatura-e-pressione.md) | 0–3000 m |
| `asc_enabled` | [ASC](../scd41/calibrazione-asc.md) | booleano |
| `publish_interval_s` | intervallo di pubblicazione ([telemetria](mqtt-telemetria.md)) | da definire |
| `retain_telemetry` | retain della telemetria ([telemetria](mqtt-telemetria.md)) | booleano |
| `ha_discovery` | [Home Assistant discovery](home-assistant-discovery.md) | booleano |

Range e default definitivi: nella spec del firmware di produzione. Il comando ASC target non è nelle
chiavi v1: vedi Q-06 in [domande aperte](../domande-aperte.md).

## Identificativi di default

- `device_id` = `co2-` + ultimi 3 byte del MAC in esadecimale (es. `co2-a1b2c3`).
- `<base_topic>` = `co2/<device_id>`, configurabile via USB.

## Cosa non si cambia via MQTT

- **Credenziali Wi-Fi e MQTT:** un valore sbagliato renderebbe il nodo irraggiungibile. Solo via USB
  ([provisioning](provisioning-usb.md)).
- **Factory reset della configurazione (NVS):** solo con il pulsante (> 5 s) o via USB.

## Persistenza dei parametri del sensore

I parametri del sensore stanno nella NVS dell'ESP32 e si riapplicano all'SCD41 (RAM) a ogni avvio. Il
firmware **non usa mai `persist_settings`** ([EEPROM](../scd41/eeprom-e-persistenza.md)).

## Fonti

- [ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md), sezioni 3 e 4.
- Range: [conversioni](../scd41/conversioni.md).

## Vedi anche

- [MQTT comandi](mqtt-comandi.md)
- [MQTT telemetria](mqtt-telemetria.md)
- [Provisioning via USB](provisioning-usb.md)
- [Sicurezza](sicurezza.md)
