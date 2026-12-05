---
titolo: Firmware — MQTT, comandi remoti
tag: [firmware, mqtt, comandi]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.4, decisions/0003-configurazione-v1-senza-web-ui.md, decisions/0006-topic-retained.md]
aggiornato: 2026-12-05
stato: bozza
---

# Firmware — MQTT, comandi remoti

Il dispositivo si sottoscrive ai topic `cmd/*` sotto `<base_topic>` ([telemetria](mqtt-telemetria.md)).

**Distinzione:** `<base_topic>/set` è configurazione che resta salvata ([MQTT configurazione](mqtt-configurazione.md));
i topic `cmd/*` sono azioni una tantum.

| Topic | Payload | Effetto | Origine |
| :--- | :--- | :--- | :--- |
| `<base_topic>/cmd/ambient_pressure` | valore numerico in hPa (es. `1018`) | compensazione barometrica dinamica | specifica §4.4 |
| `<base_topic>/cmd/frc` | JSON `{"target_ppm": 420}` | avvia la routine FRC da remoto | specifica §4.4 |
| `<base_topic>/cmd/reboot` | vuoto (qualsiasi payload viene ignorato) | riavvio | ADR-0003 |
| `<base_topic>/cmd/ota` | JSON `{"url": "..."}` | aggiornamento firmware da URL | ADR-0003 |
| `<base_topic>/cmd/sensor_factory_reset` | JSON `{"confirm": true}` | `perform_factory_reset` dell'SCD41 | ADR-0003 |
| `<base_topic>/cmd/get_config` | ignorato (anche vuoto), come `cmd/reboot` | il nodo pubblica la configurazione corrente su `<base_topic>/config`, senza segreti e senza retain | ADR-0006 |

- La pressione ambiente si applica anche durante le misure periodiche e sovrascrive l'altitudine:
  [compensazione](../scd41/compensazione-temperatura-e-pressione.md).
- La FRC richiede stabilizzazione e una sequenza precisa: [Forced Recalibration](../scd41/forced-recalibration.md).
  Come il firmware garantisca i 3 minuti di stabilizzazione per il comando remoto non è indicato.
- L'OTA con rollback è descritta in [sicurezza](sicurezza.md); il factory reset del sensore in
  [EEPROM e persistenza](../scd41/eeprom-e-persistenza.md).

## Esiti e implementazione (spec 003 T2)

Ogni comando risponde su `<base>/cmd/<nome>/result` (QoS 1, senza retain): `{"ok":true}` oppure
`{"ok":false,"error":"<codice>"}` (codici in [MQTT configurazione](mqtt-configurazione.md)). `set` risponde su
`<base>/set/result`, poi pubblica `<base>/config`. Gli esiti vanno anche nel log: `mqtt: cmd <nome> <esito>`.

| Comando | Comportamento |
| :--- | :--- |
| `ambient_pressure` | `measure_set_pressure` (coda del task di misura, non salvata). Fuori range: errore `out_of_range` e nessuna azione. |
| `frc` | `measure_frc` (può durare oltre 3 min, timeout 420 s) in un **task dedicato**, così il task di esp-mqtt e quello di lavoro restano liberi; un secondo `frc` mentre uno è in corso risponde `busy`. Esito `{"ok":true,"correction_ppm":-12}` o `out_of_range`, `sensor_fault`, `timeout`, `frc_failed`. |
| `reboot` | risponde, pubblica `offline` (retain), attende il flush (max 1,5 s), DISCONNECT pulito, `esp_restart`. |
| `sensor_factory_reset` | solo con `{"confirm":true}` (altrimenti `confirm_required`); `measure_sensor_factory_reset`, poi riapplicazione dei parametri della NVS. Errore `sensor_error`. |
| `get_config` | pubblica `<base>/config`. |
| `ota` | per ora `{"ok":false,"error":"not_implemented"}` (T3). |

`set` salva con `config_save_config` (stesso percorso di `config save`: validazione, NVS, callback di cambio, quindi
applicazione a caldo) e non riavvia mai, perché le chiavi di rete sono rifiutate. Le modifiche pending non salvate
da USB vengono sostituite. I payload oltre 1 KB, frammentati da esp-mqtt, ricevono `too_long`.

## Pulizia dei retained prima del riavvio (REQ-003-11)

`config_reset_and_reboot` (`config reset --confirm` e pulsante) esegue gli hook registrati da `mqttnode`;
al cambio di `mqtt.base_topic` via USB `main` chiama `mqttnode_on_network_change()` prima del riavvio. Se il nodo è
connesso: payload vuoto retained su `status` e sui 3 topic di discovery (QoS 1), attesa del flush (max 3 s),
disconnessione pulita, evento `mqtt: retained cancellati`. Se non è connesso il riavvio parte subito. Il vecchio
topic è quello usato dalla connessione corrente, non quello appena salvato.

## Fonti

- Specifica §4.4, [ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md) sezione 3 e
  [ADR-0006](../decisions/0006-topic-retained.md) (`cmd/get_config`).

## Vedi anche

- [MQTT configurazione](mqtt-configurazione.md)
- [MQTT telemetria](mqtt-telemetria.md)
- [Forced Recalibration](../scd41/forced-recalibration.md)
- [Compensazione temperatura e pressione](../scd41/compensazione-temperatura-e-pressione.md)
- [Sicurezza](sicurezza.md)
