---
titolo: Firmware — macchina a stati
tag: [firmware, macchina-a-stati]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.3, decisions/0003-configurazione-v1-senza-web-ui.md, ../../firmware/node/main/main.c, ../../specs/002-nodo-base/design.md, tests/002-nodo-base.md]
aggiornato: 2026-12-03
stato: verificato
---

# Firmware — macchina a stati

```mermaid
stateDiagram-v2
    [*] --> INIT
    INIT --> UNPROVISIONED: credenziali assenti
    INIT --> WIFI_CONNECTING: credenziali presenti
    UNPROVISIONED --> WIFI_CONNECTING: provisioning via USB (config save)
    WIFI_CONNECTING --> RUNNING: connessione riuscita
    WIFI_CONNECTING --> WIFI_CONNECTING: connessione fallita (backoff infinito)
    RUNNING --> WIFI_CONNECTING: caduta Wi-Fi (riconnessione con backoff)
```

Versione v1 secondo [ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md). `AP_CONFIG_MODE`
(SoftAP + captive portal) della specifica §4.3 è **rimandato alla v2**. Il diagramma è una ricostruzione dal
testo: la specifica non lo disegna.

## Stati

### `INIT`

- inizializzazione di NVS e bus I2C;
- `stop_periodic_measurement` + `reinit` dell'SCD41;
- applicazione dei parametri configurati;
- avvio in [Low Power Periodic](../scd41/modalita-di-misura.md) (30 s), o 5 s se configurata.

### `WIFI_CONNECTING`

- credenziali presenti: tentativo di connessione;
- connessione che non riesce: si riprova **all'infinito** con exponential backoff (5, 10, 30 s, max 60 s),
  senza ripiego su un access point;
- caduta Wi-Fi a runtime: riconnessione in background con lo stesso backoff, senza riavviare la MCU
  ([Wi-Fi e provisioning](wifi-e-provisioning.md)).

### `UNPROVISIONED`

Sostituisce `AP_CONFIG_MODE` in v1. Senza credenziali: il LED segnala "da configurare", la CLI su USB
resta attiva, nessun access point. Si esce caricando la configurazione ([provisioning USB](provisioning-usb.md)).

### `AP_CONFIG_MODE` (rimandato alla v2)

SoftAP con captive portal e Web UI su `192.168.4.1`, timeout di sicurezza di 10 min (specifica §4.3).
Non implementato in v1.

### `RUNNING`

- mDNS attivo;
- client MQTT con LWT ([telemetria](mqtt-telemetria.md));
- polling non bloccante di `get_data_ready_status()`, scarto della prima lettura, verifica
  [CRC-8](../scd41/crc8.md), pubblicazione MQTT.

## Implementazione (spec 002, T4)

`firmware/node/main/main.c`. Stati: `init`, `unprovisioned`, `wifi_connecting`, `running` (stessi nomi minuscoli in
`status` e negli eventi `stato: <da> -> <a>`). Una transizione aggiorna il LED (`ui_set_state`) e scrive l'evento solo
se lo stato cambia; l'accesso è protetto da un mutex perché le transizioni arrivano da task diversi.

| Evento | Chi lo genera | Transizione |
| :--- | :--- | :--- |
| avvio con SSID in NVS | `app_main` | `init -> wifi_connecting` (e `netmgr_start`) |
| avvio senza SSID | `app_main` | `init -> unprovisioned` |
| IP ottenuto | `netmgr` (callback `on_link(true)`) | `wifi_connecting -> running` |
| caduta di un collegamento attivo | `netmgr` (`on_link(false)`) | `running -> wifi_connecting` |
| `config save` con gruppo `network` | callback di `config` (D4) | vedi sotto |

D4: se lo stato è `unprovisioned` e ora c'è l'SSID, il Wi-Fi parte **senza riavvio** (`wifi_connecting`); in ogni altro
caso evento `config: rete cambiata, riavvio` e riavvio **300 ms dopo l'`OK`** (timer `esp_timer`): gli script
attendono 1 s prima di chiudere la porta. Il resto dei gruppi si applica a caldo in `measure`.

Il comando `status` risponde `state= device_id= hostname= ip= rssi_dbm= uptime_s= heap_free= heap_min=
wifi_reconnects= sensor=`; `ip=` e `rssi_dbm=` sono vuoti se non connesso, `heap_free`/`heap_min` da
`esp_get_free_heap_size`/`esp_get_minimum_free_heap_size`, `sensor` da `measure_sensor_state`.

Il primo evento del log è sempre `boot reset_reason=<nome>`; segue `boot prev_reset_reason=<nome>` (motivo del boot
precedente, in memoria RTC) se disponibile: dice, per esempio, che un riavvio da watchdog è avvenuto mentre nessuno
leggeva la console ([resilienza](resilienza.md)).

## Punti chiusi dall'ADR-0003

I punti ambigui della specifica (cosa fare dopo i 30 s falliti e allo scadere dei 10 min dell'AP) sono
superati: backoff infinito e nessun AP in v1.

## Vedi anche

- [Wi-Fi e provisioning](wifi-e-provisioning.md)
- [MQTT telemetria](mqtt-telemetria.md)
- [LED e pulsante](led-e-pulsante.md)
- [Resilienza](resilienza.md)
- [Modalità di misura SCD41](../scd41/modalita-di-misura.md)
