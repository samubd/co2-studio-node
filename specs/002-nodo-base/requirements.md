# 002 — Nodo base (firmware di produzione senza MQTT): requisiti

**Stato:** approvata (2026-12-03).
**Fonte:** §4 della [specifica originale](../../kb/raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md), riletta con
[ADR-0003](../../kb/decisions/0003-configurazione-v1-senza-web-ui.md), [ADR-0004](../../kb/decisions/0004-telemetria-media-qos0.md),
[ADR-0005](../../kb/decisions/0005-calibrazione-e-reset.md).
**Prerequisito:** spec [001](../001-bring-up-scd41/requirements.md) completata (GO).
**Segue:** spec 003 (MQTT: telemetria, `set`, `cmd/*`, OTA, discovery HA).

## Obiettivo

Primo firmware di produzione (`firmware/node`): configurazione in NVS caricata via USB, Wi-Fi con backoff
infinito, misura continua con media per `publish_interval_s`, resilienza (watchdog, recupero del bus I2C), log
degli eventi, reset della configurazione dal pulsante. La media è pronta per MQTT (spec 003), qui si legge dalla CLI.

## Requisiti

| ID | Requisito | Criterio di accettazione |
| :--- | :--- | :--- |
| REQ-002-01 | Configurazione in NVS | `config set/get/save/reset` dalla CLI; chiavi, tipi, range e default della tabella del design; valori non validi → `ERR 2` senza modifiche; `config get` maschera le password (`***`); la configurazione sopravvive a un riavvio. Validazione in un modulo puro con test sul PC. |
| REQ-002-02 | Provisioning da PC | `tools/provision.py` legge `config.toml` (`tomllib`), invia `config set` per ogni chiave, poi `config save`, e stampa `config get`. `config.example.toml` nel repo con valori finti; `config.toml` resta escluso da git. |
| REQ-002-03 | Macchina a stati | `INIT` → `UNPROVISIONED` (senza SSID) oppure `WIFI_CONNECTING` → `RUNNING`. In `UNPROVISIONED` la CLI resta attiva, nessun access point; dopo `config save` con SSID si passa a `WIFI_CONNECTING` senza riavvio. Il comando `status` mostra stato, IP, RSSI, uptime. |
| REQ-002-04 | Wi-Fi e backoff | Con credenziali errate o AP assente: tentativi a 5, 10, 30, 60, 60… s, all'infinito, registrati nel log, senza riavvio. Caduta del Wi-Fi in `RUNNING`: ritorno a `WIFI_CONNECTING` e riconnessione con lo stesso backoff. IP statico opzionale (IP, netmask, gateway, DNS). |
| REQ-002-05 | mDNS | In `RUNNING`, `<hostname>.local` risponde al ping dal PC. |
| REQ-002-06 | Misura continua | All'avvio: `stop` + `reinit` del sensore, applicazione in RAM dei parametri della NVS (mai `persist_settings`), start nella modalità configurata (default low power). La misura gira in tutti gli stati, anche senza Wi-Fi. Prima lettura dopo ogni start scartata. |
| REQ-002-07 | Media del periodo | Ogni `publish_interval_s` (default 300 s, multiplo della cadenza: 30 s in low power, 5 s in periodic) si calcola la media di CO₂, T, RH sulle letture valide, con `samples`. Periodo senza letture valide: nessuna media, evento nel log. `telemetry` (CLI) mostra l'ultima media con l'età. Logica in modulo puro con test sul PC. |
| REQ-002-08 | Modifica dei parametri a caldo | `config save` di parametri del sensore o di `publish_interval_s` si applica senza riavvio (stop, parametri, start; media del periodo azzerata). Modifiche a Wi-Fi, rete o MQTT: riavvio automatico dopo il salvataggio. |
| REQ-002-09 | FRC dalla CLI | `sensor frc <ppm>` (400–2000): se la misura è attiva da meno di 3 min attende il resto, poi `stop`, FRC, riavvio della misura; esito `correction_ppm` o errore. Nessun `persist_settings` (Q-13). Chiude Q-01. |
| REQ-002-10 | Recupero I2C | Dopo 3 errori consecutivi di lettura (NACK, timeout, CRC): `i2c_bus_recover`, `reinit`, parametri, start; evento nel log. Se il recupero fallisce: stato del sensore `fault` in `status`, nuovo tentativo ogni 60 s, nessun riavvio. Verifica: errore simulato sul PC + scollegamento del sensore sulla board. |
| REQ-002-11 | Watchdog | Task watchdog sul task di misura (timeout 30 s). Un blocco simulato (comando di debug) provoca il riavvio con `reset_reason=task_wdt`. |
| REQ-002-12 | Log degli eventi | Ring buffer di 50 eventi con uptime in ms; `log` dalla CLI. Registrati: avvio e reset_reason, cambi di stato, tentativi Wi-Fi, IP ottenuto, errori e recupero I2C, periodi senza letture, FRC, modifiche di configurazione. |
| REQ-002-13 | Reset dal pulsante | BOOT tenuto premuto a scheda accesa: < 5 s ignorato; ≥ 5 s LED veloce; rilascio fra 5 e 15 s → cancellazione della configurazione NVS e riavvio in `UNPROVISIONED`; > 15 s annullato. Equivalente CLI: `config reset --confirm`. EEPROM del sensore intatta. Logica di temporizzazione in modulo puro con test sul PC. |
| REQ-002-14 | LED di stato | Pattern distinti per `UNPROVISIONED`, `WIFI_CONNECTING`, `RUNNING`, fault del sensore e reset in attesa (tabella del design). |
| REQ-002-15 | Stabilità | 2 h in `RUNNING` con il Wi-Fi reale: nessun riavvio, nessun errore I2C non recuperato, heap minimo stabile (`status` riporta heap libero e minimo). |

## Fuori ambito (spec 003 o v2)

MQTT (telemetria, `status`/LWT, `set`, `config`, `cmd/*`), OTA, discovery di Home Assistant, SNTP, Web UI.

## Domande aperte

Nessuna: le scelte aperte sono proposte nel [design](design.md) e si confermano con l'approvazione.
