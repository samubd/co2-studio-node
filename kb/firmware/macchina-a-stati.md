---
titolo: Firmware — macchina a stati
tag: [firmware, macchina-a-stati]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.3]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — macchina a stati

```mermaid
stateDiagram-v2
    [*] --> INIT
    INIT --> WIFI_CONNECTING
    WIFI_CONNECTING --> AP_CONFIG_MODE: credenziali assenti
    WIFI_CONNECTING --> RUNNING: connessione riuscita (max 30 s)
    AP_CONFIG_MODE --> WIFI_CONNECTING: timeout 10 min con credenziali valide (riavvio)
    RUNNING --> WIFI_CONNECTING: caduta Wi-Fi (riconnessione con backoff)
```

Le transizioni da `RUNNING` e il fallimento dei 30 s sono ricostruzioni dal testo: la specifica non
disegna il diagramma. Vedi i punti ambigui nella sezione finale.

## Stati

### `INIT`

- inizializzazione di NVS e bus I2C;
- `stop_periodic_measurement` + `reinit` dell'SCD41;
- applicazione dei parametri configurati;
- avvio in [Low Power Periodic](../scd41/modalita-di-misura.md) (30 s), o 5 s se configurata.

### `WIFI_CONNECTING`

- credenziali assenti: passa a `AP_CONFIG_MODE`;
- credenziali presenti: tentativo di connessione per max 30 s;
- caduta Wi-Fi a runtime: riconnessione in background con exponential backoff, senza riavviare la MCU
  ([Wi-Fi e provisioning](wifi-e-provisioning.md)).

### `AP_CONFIG_MODE`

SoftAP con captive portal e Web UI su `192.168.4.1`. Timeout di sicurezza di 10 min
([dettagli](wifi-e-provisioning.md)).

### `RUNNING`

- mDNS attivo;
- client MQTT con LWT ([telemetria](mqtt-telemetria.md));
- polling non bloccante di `get_data_ready_status()`, scarto della prima lettura, verifica
  [CRC-8](../scd41/crc8.md), pubblicazione MQTT.

## Punti non specificati

- Cosa accade dopo i 30 s di tentativo senza successo: non indicato.
- Cosa accade allo scadere dei 10 min senza credenziali valide in NVS: non indicato.

## Vedi anche

- [Wi-Fi e provisioning](wifi-e-provisioning.md)
- [MQTT telemetria](mqtt-telemetria.md)
- [Resilienza](resilienza.md)
- [Modalità di misura SCD41](../scd41/modalita-di-misura.md)
