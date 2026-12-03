---
titolo: Firmware — configurazione dei parametri via MQTT
tag: [firmware, mqtt, configurazione]
fonti: [decisions/0003-configurazione-v1-senza-web-ui.md, decisions/0004-telemetria-media-qos0.md, decisions/0005-calibrazione-e-reset.md, decisions/0006-topic-retained.md]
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
| `<base_topic>/config` | in uscita, QoS 1, **senza retain** | configurazione corrente **senza segreti**, pubblicata all'avvio, dopo ogni `set` riuscito e su richiesta con `cmd/get_config` |

**Applicazione tutto-o-niente:** se una chiave non è valida non si applica nulla.

`set` è configurazione che resta salvata; le azioni una tantum sono in [MQTT comandi](mqtt-comandi.md)
(`cmd/*`).

## Chiavi ammesse in v1

| Chiave | Significato | Range |
| :--- | :--- | :--- |
| `measure_mode` (`periodic` / `low_power`) | [modalità di misura](../scd41/modalita-di-misura.md) | default `low_power` |
| `temp_offset_c` | [temperature offset](../scd41/compensazione-temperatura-e-pressione.md) | consigliato 0–20 °C |
| `altitude_m` | [altitudine](../scd41/compensazione-temperatura-e-pressione.md) | 0–3000 m |
| `asc_enabled` | [ASC](../scd41/calibrazione-asc.md) | booleano |
| `asc_target_ppm` | [ASC target](../scd41/calibrazione-asc.md): solo se REQ-001-19 conferma il supporto del comando | default 420 ppm (condizionata, Q-06) |
| `publish_interval_s` | intervallo di pubblicazione ([telemetria](mqtt-telemetria.md)) | default 300 s; multiplo della cadenza del sensore (30 s o 5 s) |
| `ha_discovery` | [Home Assistant discovery](home-assistant-discovery.md) | booleano |

`retain_telemetry` è stata **eliminata** ([ADR-0004](../decisions/0004-telemetria-media-qos0.md)): la
telemetria non ha retain. Altri range e default definitivi: nella spec del firmware di produzione.
`asc_target_ppm` è condizionata all'esito del test (Q-06 in [domande aperte](../domande-aperte.md),
[ADR-0005](../decisions/0005-calibrazione-e-reset.md)). I periodi ASC (44 h / 156 h) **non** sono esposti
via MQTT: si cambiano solo dalla CLI USB.

## Retain di `config` e `cmd/get_config`

Secondo l'[ADR-0006](../decisions/0006-topic-retained.md) `<base_topic>/config` **non è retained**. Chi
vuole la configurazione corrente invia un messaggio a `<base_topic>/cmd/get_config`
([MQTT comandi](mqtt-comandi.md)): il nodo risponde pubblicando su `<base_topic>/config`, senza segreti e
senza retain. Al cambio di `base_topic` e al factory reset NVS il nodo cancella i propri topic retained
(`status`, discovery HA) prima di lasciare il vecchio topic.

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
