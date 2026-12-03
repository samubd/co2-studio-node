---
titolo: Firmware — provisioning via USB (config.toml)
tag: [firmware, provisioning, usb, nvs]
fonti: [decisions/0003-configurazione-v1-senza-web-ui.md]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — provisioning via USB

In v1 la configurazione iniziale si carica da PC via USB, senza Web UI né access point
([ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)). I dettagli si fissano nella spec del
firmware di produzione.

## File di configurazione

- `config.toml` sul PC, **escluso da git** (il repo è pubblico; `config.toml` va aggiunto a `.gitignore`).
- `config.example.toml` nel repo, con valori finti.
- Sulla board non ci sono parser TOML né filesystem.

Esempio (valori finti):

```toml
[wifi]
ssid = "MiaRete"
password = "cambiami"

[network]
hostname = "co2-studio"
# IP statico opzionale: ip, netmask, gateway, dns

[mqtt]
host = "192.168.1.10"
port = 1883
username = "co2"
password = "cambiami"
base_topic = "co2/co2-a1b2c3"

[sensor]
measure_mode = "low_power"
temp_offset_c = 0.0
altitude_m = 0
asc_enabled = true

[telemetry]
publish_interval_s = 300
```

Le chiavi esatte e i default sono da definire nella spec di produzione (la sezione `[telemetry]`
dell'esempio è indicativa: `publish_interval_s` default 300 s, vedi
[ADR-0004](../decisions/0004-telemetria-media-qos0.md)). Le chiavi di `[sensor]` e `publish_interval_s`
seguono quelle di [MQTT configurazione](mqtt-configurazione.md). Non esiste più `retain_telemetry`.

## Flusso di `tools/provision.py`

1. Legge `config.toml` con `tomllib` (Python 3.11 o superiore, nessuna dipendenza).
2. Per ogni valore invia alla board, via CLI su USB CDC, `config set <chiave> <valore>`.
3. Invia `config save`: la board salva tutto in **NVS**.
4. `config get` rilegge la configurazione con le password mascherate (`***`).

## Regole

- Le credenziali Wi-Fi e MQTT si modificano **solo da qui** (USB), non via MQTT.
- Senza credenziali la board resta in `UNPROVISIONED` ([macchina a stati](macchina-a-stati.md)): LED "da
  configurare", CLI attiva, nessun access point.
- Le credenziali in NVS non sono cifrate in v1: vedi [sicurezza](sicurezza.md).

## Fonti

- [ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md), sezione 2.

## Vedi anche

- [Wi-Fi e provisioning](wifi-e-provisioning.md)
- [MQTT configurazione](mqtt-configurazione.md)
- [Sicurezza](sicurezza.md)
- [Macchina a stati](macchina-a-stati.md)
