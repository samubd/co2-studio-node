---
titolo: ADR-0003 — Configurazione v1 senza Web UI (provisioning via USB, parametri via MQTT)
tag: [decisione, firmware, configurazione, mqtt, provisioning]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.3–§4.6]
aggiornato: 2026-12-03
stato: bozza
---

# ADR-0003 — Configurazione v1 senza Web UI

- **Stato della decisione:** accettata (utente, 2026-12-03).
- **Modifica la specifica:** §4.3 (`AP_CONFIG_MODE`), §4.5 (Web UI e API REST), parte di §4.6.
- **Modificata da:** [ADR-0004](0004-telemetria-media-qos0.md) (`retain_telemetry` eliminato) e
  [ADR-0005](0005-calibrazione-e-reset.md) (eccezione su `persist_settings` dopo la FRC, reset da pulsante) e
  [ADR-0006](0006-topic-retained.md) (`config` non più retained, nuovo `cmd/get_config`).

## Contesto

La specifica prevede una Web UI locale con API REST, SoftAP e captive portal per la configurazione. Per la v1
l'utente preferisce una soluzione più semplice. Il limite reale dell'S2 è la RAM (320 KB, forse senza PSRAM), non
il core singolo. Togliere la Web UI riduce codice e superficie d'attacco e libera la flash per le partizioni OTA.

## Decisione

### 1. Rimandati alla v2

Web UI, API REST (`/api/*`), SoftAP + captive portal (`AP_CONFIG_MODE`), HTTP Basic Auth.

### 2. Provisioning via USB da file TOML

- Sul PC c'è un file `config.toml`, escluso da git (il repo è pubblico). Nel repo c'è solo `config.example.toml`.
- Lo script `tools/provision.py` legge il file con `tomllib` (Python ≥ 3.11, nessuna dipendenza) e invia i valori
  alla board tramite la CLI su USB CDC (`config set <chiave> <valore>`, poi `config save`).
- La board salva tutto in **NVS**. `config get` rilegge la configurazione con le password mascherate (`***`).
- Sulla board non ci sono parser TOML né filesystem.
- Contenuto: Wi-Fi (SSID, password), rete (hostname; IP statico opzionale: IP, netmask, gateway, DNS),
  MQTT (host, porta, utente, password, base topic), più i valori iniziali dei parametri del sensore.

### 3. Parametri via MQTT

| Topic | Direzione | Contenuto |
| :--- | :--- | :--- |
| `<base_topic>/set` | in ingresso | JSON con una o più chiavi di configurazione (es. `{"measure_mode": "low_power", "temp_offset_c": 2.5}`). Applicazione tutto-o-niente: se una chiave non è valida non si applica nulla. |
| `<base_topic>/set/result` | in uscita, QoS 1 | `{"ok": true}` oppure `{"ok": false, "error": "<motivo>"}` |
| `<base_topic>/config` | in uscita, retained, QoS 1 | configurazione corrente **senza segreti**, pubblicata all'avvio e dopo ogni `set` riuscito |
| `<base_topic>/cmd/frc` | in ingresso | azione: FRC, payload `{"target_ppm": 420}` (dalla specifica) |
| `<base_topic>/cmd/ambient_pressure` | in ingresso | azione: pressione in hPa (dalla specifica) |
| `<base_topic>/cmd/reboot` | in ingresso | azione: riavvio |
| `<base_topic>/cmd/ota` | in ingresso | azione: aggiornamento firmware da URL, payload `{"url": "..."}` |
| `<base_topic>/cmd/sensor_factory_reset` | in ingresso | azione: `perform_factory_reset` dell'SCD41, payload `{"confirm": true}` |

- `set` = configurazione che resta salvata; `cmd/*` = azioni una tantum.
- Chiavi ammesse in `set` (v1): `measure_mode` (`periodic` / `low_power`), `temp_offset_c`, `altitude_m`,
  `asc_enabled`, `publish_interval_s`, `retain_telemetry`, `ha_discovery`. Range e default si definiscono nella spec del firmware di produzione.
- **Credenziali Wi-Fi e MQTT non modificabili via MQTT:** un valore sbagliato renderebbe il nodo irraggiungibile.
  Si cambiano solo via USB. Lo stesso vale per il factory reset della configurazione (NVS): solo con il pulsante
  (> 5 s) o via USB.
- `<base_topic>` di default: `co2/<device_id>`, con `device_id` = `co2-` + ultimi 3 byte del MAC in esadecimale (es. `co2-a1b2c3`). Configurabile via USB.

### 4. Parametri del sensore

I parametri del sensore (temperature offset, altitudine, ASC) stanno nella NVS dell'ESP32 e si riapplicano
all'SCD41 (in RAM) a ogni avvio. Il firmware di produzione **non usa mai `persist_settings`**: nessuna usura della
EEPROM del sensore.

### 5. Stati di rete

- Senza credenziali la board entra nello stato `UNPROVISIONED`: il LED segnala "da configurare", la CLI su USB resta
  attiva, nessun access point.
- Con credenziali, se il Wi-Fi non si connette, si riprova all'infinito con il backoff della specifica (5, 10, 30 s, max 60 s).

### 6. OTA e partizioni

- OTA via `cmd/ota` (`esp_https_ota`), con rollback automatico se il nuovo firmware non conferma di funzionare
  (connessione MQTT riuscita). Il flash via USB resta sempre possibile.
- Senza Web UI non serve un filesystem: tabella partizioni con NVS, dati OTA, due partizioni app e una partizione core dump.

### 7. Log

Il ring buffer degli eventi (§4.6) si legge via USB con il comando CLI `log`. In v1 non si pubblica su MQTT.

## Conseguenze

- Le pagine KB su Web UI e API REST restano come riferimento per la v2.
- La CLI della spec 000 diventa un componente del firmware di produzione (provisioning e diagnostica).
- Da aggiungere a `.gitignore`: `config.toml`.
- Limite noto: le credenziali in NVS non sono cifrate (flash encryption non prevista in v1); chi ha accesso
  fisico alla board può leggerle.

## Vedi anche

- [Provisioning via USB](../firmware/provisioning-usb.md)
- [MQTT configurazione](../firmware/mqtt-configurazione.md)
- [Macchina a stati](../firmware/macchina-a-stati.md)
- [ADR-0002 — ESP-IDF nativo](0002-framework-esp-idf-nativo.md)
