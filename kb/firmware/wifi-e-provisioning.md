---
titolo: Firmware — Wi-Fi e provisioning
tag: [firmware, wifi, provisioning]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.3]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — Wi-Fi e provisioning

## Connessione

- Credenziali presenti in NVS: tentativo di connessione per max 30 s (stato `WIFI_CONNECTING`).
- Credenziali assenti: si entra in `AP_CONFIG_MODE`.

## Riconnessione a runtime

Se il Wi-Fi cade durante il funzionamento, la riconnessione avviene in background con *exponential
backoff*, senza riavviare la MCU:

| Tentativo | Attesa |
| :--- | :--- |
| 1 | 5 s |
| 2 | 10 s |
| 3 | 30 s |
| successivi | max 60 s |

## Modalità AP di configurazione

- SoftAP con nome `CO2-Studio-Setup-XXXX`.
- DNS captive portal.
- Web UI di management su `192.168.4.1` ([Web UI](web-ui.md)).
- **Timeout di sicurezza di 10 min:** se in NVS ci sono credenziali valide, il dispositivo si riavvia per
  ritentare la connessione alla LAN.

## mDNS

In `RUNNING` il nome mDNS è attivo (esempio: `http://co2-studio.local`). L'hostname mDNS è
configurabile dalla sezione Rete della Web UI.

## Vedi anche

- [Macchina a stati](macchina-a-stati.md)
- [Web UI](web-ui.md)
- [Sicurezza](sicurezza.md)
