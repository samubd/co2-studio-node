---
titolo: Firmware — Wi-Fi e provisioning
tag: [firmware, wifi, provisioning]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.3, decisions/0003-configurazione-v1-senza-web-ui.md]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — Wi-Fi e provisioning

## Provisioning v1 (via USB)

In v1 le credenziali Wi-Fi si caricano da PC via USB: [provisioning via USB](provisioning-usb.md)
([ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)). Senza credenziali la board resta in
`UNPROVISIONED` ([macchina a stati](macchina-a-stati.md)).

**Rimandati alla v2:** SoftAP `CO2-Studio-Setup-XXXX`, DNS captive portal, Web UI su `192.168.4.1` e il
timeout di 10 min dell'`AP_CONFIG_MODE` (specifica §4.3).

## Connessione e riconnessione

- Credenziali presenti in NVS: connessione con *exponential backoff*, **infinito**, senza ripiego su AP.
- Caduta Wi-Fi a runtime: riconnessione in background con lo stesso backoff, senza riavviare la MCU.

| Tentativo | Attesa |
| :--- | :--- |
| 1 | 5 s |
| 2 | 10 s |
| 3 | 30 s |
| successivi | max 60 s |

## mDNS

In `RUNNING` il nome mDNS è attivo (esempio: `http://co2-studio.local`). L'hostname è parte della
configurazione di rete caricata via USB.

## Vedi anche

- [Provisioning via USB](provisioning-usb.md)
- [Macchina a stati](macchina-a-stati.md)
- [Sicurezza](sicurezza.md)
- [Web UI (rimandata alla v2)](web-ui.md)
