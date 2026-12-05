# 003 — MQTT, OTA e Home Assistant: design

**Stato:** approvata (2026-12-05; rivista con l'esperienza della spec 002). **Requisiti:** [requirements.md](requirements.md).
**Si appoggia a:** spec [002](../002-nodo-base/design.md) (`config`, `measure` con coda comandi, `netmgr`, `evlog`).
`measure` offre già `measure_frc()` e `measure_sensor_factory_reset()` (stop, factory reset, riapplicazione dei
parametri della NVS), usati anche dalla CLI (`sensor frc`, `sensor factory_reset --confirm`): `mqttnode` li riusa.

## Decisioni

| ID | Decisione | Motivo |
| :--- | :--- | :--- |
| D1 | Client `esp-mqtt` (core IDF), MQTT 3.1.1, keepalive 60 s, senza TLS, riconnessione gestita da noi con il backoff della spec 002. | LAN domestica (ADR-0003); backoff uniforme con il Wi-Fi. |
| D2 | JSON con cJSON (componente `espressif/cjson` del component manager se in IDF 6 non è più nel core). | Parser collaudato; payload piccoli. |
| D3 | Nuovo componente `mqttnode`: topic, LWT, pubblicazioni, dispatch di `set` e `cmd/*`. Logica pura separata e testata sul PC: costruzione dei topic, JSON → chiavi di configurazione, JSON della telemetria e della discovery. | Stesso metodo delle spec precedenti. |
| D4 | `set` usa le funzioni pure della spec 002 su una **copia** della configurazione (`cfg_schema_set` per chiave, poi `cfg_schema_validate`), poi il `save` del componente `config`: tutto o niente. Mappa: `measure_mode` → `sensor.measure_mode`, `temp_offset_c` → `sensor.temp_offset_c`, `altitude_m`, `asc_enabled`, `asc_target_ppm`, `publish_interval_s` → `telemetry.publish_interval_s`, `ha_discovery` → `ha.discovery`. | Una sola validazione per CLI e MQTT. |
| D5 | Esiti dei comandi su `<base>/cmd/<nome>/result` (QoS 1, senza retain). | La specifica non li prevede; senza esito il supervisore non sa se la FRC o l'OTA sono riuscite. |
| D6 | OTA con `esp_https_ota`; **HTTP ammesso** (`CONFIG_ESP_HTTPS_OTA_ALLOW_HTTP`) perché il file si serve dalla LAN. Rollback con `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`: `esp_ota_mark_app_valid_cancel_rollback()` alla prima connessione MQTT, timer di 5 min che altrimenti riavvia (rollback). | Il rollback "su connessione MQTT" è di ADR-0003. Limite noto: senza TLS chi è nella LAN può inviare un firmware. |
| D7 | Discovery: `homeassistant/sensor/<device_id>/{co2,temperature,humidity}/config`, `unique_id` `<device_id>_<sensore>`, `state_topic` `<base>/telemetry` con `value_template`, `availability_topic` `<base>/status`, `device` con `identifiers` = device_id, modello `SCD41 + S2 mini`, versione del firmware. | Formato standard di Home Assistant; i 3 sensori nativi (ADR-0004). |
| D8 | Pulizia dei retained (REQ-003-11): il componente `config` chiama, prima del riavvio dovuto a reset o a cambio di `base_topic`, un hook registrato da `mqttnode` (pulizia + disconnessione pulita, max 3 s). | Nessun retained orfano (ADR-0006). |

## Topic

| Topic | Dir. | QoS | Retain | Payload |
| :--- | :---: | :---: | :---: | :--- |
| `<base>/status` | out | 1 | sì | `online` / LWT `offline` |
| `<base>/telemetry` | out | 0 | no | JSON ADR-0004 |
| `<base>/config` | out | 1 | no | configurazione senza segreti (JSON) |
| `<base>/set` → `<base>/set/result` | in → out | 1 | no | JSON chiavi → `{"ok":…}` |
| `<base>/cmd/{ambient_pressure,frc,reboot,ota,sensor_factory_reset,get_config}` | in | 1 | no | vedi requisiti |
| `<base>/cmd/<nome>/result` | out | 1 | no | `{"ok":…, …}` |
| `homeassistant/sensor/<device_id>/<sensore>/config` | out | 1 | sì | discovery |

## Eventi del log (T2)

Stile della spec 002 (testo breve, max 60 caratteri, nessun segreto). Prefissi usati dai test:

| Evento | Quando |
| :--- | :--- |
| `mqtt: connesso` | connessione riuscita (a ogni connessione) |
| `mqtt: disconnesso <motivo>` | caduta o tentativo fallito; motivo = `tcp`, `rifiutato`, `errore`, `chiuso`, `wifi` |
| `mqtt: tentativo <n> fra <s> s` | subito dopo, backoff 5, 10, 30, poi 60 s (`<n>` = fallimenti consecutivi) |
| `telemetria: scartata (mqtt non connesso)` | media del periodo non pubblicata perche' il broker non e' connesso (anche `(coda piena)`) |
| `mqtt: set ok <gruppi>` / `mqtt: set errore <codice>` | esito di `<base>/set` (codici di [mqtt-configurazione](../../kb/firmware/mqtt-configurazione.md)) |
| `mqtt: cmd <nome> <esito>` | esito di un comando: `ok` o il codice d'errore (`out_of_range`, `confirm_required`, `not_implemented`, `busy`, ...) |
| `mqtt: retained cancellati` | pulizia di status e discovery prima di un riavvio dovuto a reset o cambio di `base_topic` |
| `mqtt: disabilitato (host vuoto)` | `mqtt.host` vuoto: il client non parte, `status` mostra `mqtt=disabled` |

`status` aggiunge `mqtt=disabled|connecting|connected` e `mqtt_reconnects=<n>` (connessioni ripristinate dopo la
prima dall'avvio), in coda ai campi della spec 002.

## Test

- **PC:** topic, mappa e validazione di `set` (JSON non valido, chiave ignota, chiave di rete, tipo sbagliato,
  tutto-o-niente), JSON della telemetria e della discovery.
- **Board (`hil_003.py`):** broker reale della LAN; client di test sul PC con `paho-mqtt` (da installare con
  `pip install paho-mqtt`). Fase A automatica: connessione, `online`, telemetria con intervallo di 30 s, `set`
  valido e non valido, `config`/`get_config`, pressione, reboot, discovery on/off, OTA con un file servito dal PC
  (`python -m http.server`) e rollback con un firmware che non si connette. Fase B con l'utente: scollegamento →
  `offline`; entità visibili in Home Assistant. Fase C: 24 h controllate a inizio e fine (conteggio dei messaggi di
  telemetria sul broker con un sottoscrittore leggero).
- **Scritture nella EEPROM del sensore (approvate con la spec):** in tutta la fase A, nell'ordine, **un**
  `cmd/sensor_factory_reset` con `{"confirm":true}` (verifica anche la riapplicazione dei parametri della NVS) e poi
  **una** `cmd/frc` con riferimento = **ultima lettura istantanea** del sensore (`age_ms` minore dell'intervallo,
  misura attiva da ≥ 185 s): stato finale = valori di fabbrica con correzione ~0. Errori (`confirm` assente, target
  fuori range) provati senza scrivere. Lezione della spec 002 (T6): un riferimento preso prima dell'attesa dei 3 min
  o una media di periodo invecchiano e lasciano una correzione sbagliata.
- **Console USB:** i test passano soprattutto da MQTT; per la porta seriale `hil_003.py` riusa le funzioni di
  `hil_002.py` (apertura con `serial_console`, recupero della console muta con `reboot` alla cieca e, se serve, con
  esptool dal download mode; IP mascherati nei report).

## Rischi

| Rischio | Mitigazione |
| :--- | :--- |
| Broker con autenticazione o ACL | Il broker della LAN di prova non richiede credenziali (confermato dall'utente); utente e password restano facoltativi da `config.toml`. |
| Firewall di Windows sul server HTTP dell'OTA | Alla prima esecuzione di `python -m http.server` Windows può chiedere di consentire Python sulla rete privata: azione dell'utente (~1 min) in T3. |
| Console USB muta o download mode dopo i riavvii (OTA, reboot) | Test via MQTT; recupero automatico della console in `hil_003.py` ([resilienza](../../kb/firmware/resilienza.md)). |
| RAM (MQTT + Wi-Fi + OTA) | Heap minimo in `status`; buffer MQTT 1 KB; soak di 24 h. |
| OTA senza TLS | Solo LAN, documentato come limite noto (come le credenziali in NVS, [backlog](../backlog.md) B-04). |
