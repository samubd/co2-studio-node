# Indice della knowledge base

Catalogo di tutte le pagine della KB. Convenzioni in [README.md](README.md), cronologia in [log.md](log.md).

## Fonti originali (`raw/`)

- [Specifiche tecniche nodo CO₂ ESP32-S3 + SCD41](raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md): specifica di massima
  dell'utente (obiettivi, analisi SCD41, bring-up Step 0, firmware di produzione, MQTT, Web UI). Scritta per
  ESP32-S3: il target effettivo è il Wemos S2 mini.

La specifica originale non si modifica: le modifiche decise sono negli ADR e nelle pagine tematiche, che
rappresentano la specifica vigente.

## Hardware

- [Wemos S2 mini](hardware/wemos-s2-mini.md): scheda tecnica della board (chip, regolatore, LED, pulsanti).
- [Pinout](hardware/pinout.md): pin Arduino, pin da evitare, assegnazione proposta per il progetto.
- [Alimentazione](hardware/alimentazione.md): percorso USB → ME6211C33 → 3V3, rischio di picco e mitigazioni.
- [Cablaggio SCD41](hardware/cablaggio-scd41.md): I2C a 100 kHz, pull-up, condensatori, collegamenti.
- [Modulo SCD41 TENSTAR ROBOT](hardware/modulo-scd41-tenstar.md): breakout in uso (AliExpress): header GND/VCC/SCL/SDA, pull-up 10 kΩ, nessun regolatore (da foto), VCC solo a 3V3, tempo di salita I2C.
- [Meccanica e posizionamento](hardware/meccanica-e-posizionamento.md): disaccoppiamento termico e posizione del sensore.
- [USB e download mode](hardware/usb-e-download-mode.md): USB nativa, VID:PID, procedura di download manuale.

## Sensore SCD41

- [Panoramica](scd41/panoramica.md): principio di funzionamento fotoacustico NDIR e mappa delle pagine SCD41.
- [Specifiche metrologiche](scd41/specifiche-metrologiche.md): range, accuratezza, tempi di risposta, T/RH, vita utile.
- [Interfaccia I2C](scd41/interfaccia-i2c.md): indirizzo `0x62`, 400 kHz max, word da 16 bit.
- [CRC-8](scd41/crc8.md): polinomio `0x31`, init `0xFF`, su ogni word.
- [Alimentazione e consumi](scd41/alimentazione-e-consumi.md): tensioni, picco ~205 mA, consumi medi, disaccoppiamento.
- [Modalità di misura](scd41/modalita-di-misura.md): periodic, low power, single shot; scarto prima lettura.
- [Calibrazione ASC](scd41/calibrazione-asc.md): auto-calibrazione, periodi 44 h / 156 h, target 400 ppm.
- [Forced Recalibration](scd41/forced-recalibration.md): FRC, sequenza obbligatoria, comando remoto e wizard.
- [Compensazione temperatura e pressione](scd41/compensazione-temperatura-e-pressione.md): offset, altitudine, pressione ambiente.
- [EEPROM e persistenza](scd41/eeprom-e-persistenza.md): `persist_settings`, `reinit`, factory reset.
- [Power management](scd41/power-management.md): `power_down` / `wake_up`.
- [Catalogo comandi](scd41/comandi.md): tutti i comandi con codici hex, attese del driver e discrepanze con la specifica.
- [Conversioni](scd41/conversioni.md): formule raw → ppm/°C/%RH e range dei parametri.
- [Libreria scd41](scd41/libreria-scd41.md): componente `scd41` (libreria → driver Sensirion 1.2.0 → HAL → `i2c_bus`): API, stati, attese, statistiche, errori, licenza, test.
- [Libreria Arduino](scd41/libreria-arduino.md): non usata, riferimento (libreria Sensirion v1.1.0, metodi e mappatura sui comandi).

## Firmware

- [Principi architetturali](firmware/principi-architetturali.md): puro trasduttore, nessuna logica decisionale, gestione locale.
- [Stack tecnologico](firmware/stack-tecnologico.md): C/C++ con ESP-IDF nativo (scelta fatta, ADR-0002), motivazioni.
- [Macchina a stati](firmware/macchina-a-stati.md): INIT, UNPROVISIONED, WIFI_CONNECTING, RUNNING con diagramma; implementazione in `main.c`, comando `status`, D4 (AP_CONFIG_MODE rimandato alla v2).
- [Wi-Fi e provisioning](firmware/wifi-e-provisioning.md): provisioning v1 via USB, componente `netmgr` (backoff 5/10/30/60 s infinito, IP statico, `debug wifi_drop`), mDNS, prove sulla board (SoftAP rimandato alla v2).
- [LED e pulsante](firmware/led-e-pulsante.md): componente `ui`: debounce a 3 letture, reset della configurazione fra 5 e 15 s, pattern e priorità del LED.
- [Provisioning via USB](firmware/provisioning-usb.md): `config.toml`, script `tools/provision.py`, CLI e salvataggio in NVS.
- [MQTT configurazione](firmware/mqtt-configurazione.md): topic, mappa e codici d'errore di `set`, JSON di `config`, logica pura di `mqttnode` e scelta di cJSON (spec 003 T1).
- [MQTT telemetria](firmware/mqtt-telemetria.md): base topic, status + LWT, payload JSON di telemetria.
- [MQTT comandi](firmware/mqtt-comandi.md): topic `cmd/*` (pressione, FRC, reboot, OTA, factory reset sensore).
- [Home Assistant discovery](firmware/home-assistant-discovery.md): auto-discovery opzionale dei 3 sensori.
- [Web UI](firmware/web-ui.md): sezioni dell'interfaccia di management (rimandata alla v2).
- [API REST](firmware/api-rest.md): endpoint `/api/*` e password mai restituite in chiaro (rimandata alla v2).
- [Resilienza](firmware/resilienza.md): TWDT (30 s) con riavvio anche a porta chiusa, console USB muta dopo i riavvii senza host (causa e rimedi), recupero del bus I2C.
- [Logging](firmware/logging.md): ring buffer di 50 eventi, componente `evlog`, comando `log`.
- [Sicurezza](firmware/sicurezza.md): credenziali in NVS, Basic Auth, OTA, factory reset NVS.
- [Toolchain](firmware/toolchain.md): ESP-IDF v6.1 in WSL2 + esptool su Windows, date di supporto, `tools/idf.ps1` e `tools/flash.ps1`, limite dei job, tempi di build.
- [Struttura del progetto firmware](firmware/struttura-progetto.md): cartelle `firmware/components`, `firmware/bringup` e `firmware/node`, sdkconfig.defaults, tabella delle partizioni (OTA + coredump).
- [CLI su USB CDC — protocollo](firmware/cli-protocollo.md): formato OK/ERR, codici 1/2/3/10+, API `cli_register`, hook dei log, lettura bloccante, buffer RX da 512 byte, righe fino a 256 caratteri.
- [Comandi scd della CLI](firmware/cli-comandi-scd.md): comando `scd` (SCD41): sottocomandi, errori 11–15, formato di `watch`, init pigro, blocco di `persist`, stack del task CLI.
- [Bus I2C](firmware/i2c.md): componente `i2c_bus` (SDA 33, SCL 35, 100/400 kHz), API per il driver SCD41 (frequenza per device), comandi `i2c scan`/`freq`, timeout di probe 30 ms (tick FreeRTOS da 10 ms), risultati con l'SCD41.
- [Test HIL spec 001](firmware/test-hil-001.md): `tools/hil/hil_001.py`: opzioni, fasi A–D (E da fare con l'utente), soglie, report e CSV della fase D.
- [Test HIL spec 002](firmware/test-hil-002.md): `tools/hil/hil_002.py`: fase A automatica, fase B con l'utente (pulsante, LED), soak 2 h in due tempi (`--soak-start`/`--soak-end`), regole della porta e riservatezza.
- [Test HIL spec 003](firmware/test-hil-003.md): `tools/hil/hil_003.py`: fase A via MQTT (paho) e seriale, una sola scrittura EEPROM per tipo, OTA con server HTTP locale e rollback, fase B (scollegamento, Home Assistant), soak di 24 h con sottoscrittore staccato.
- [Test HIL](firmware/test-hil.md): `tools/hil/hil_000.py`, test automatico su hardware della spec 000: opzioni (`--interactive`, `--button-window`), esiti PASS/FAIL/MANUAL, report.
- [Test unitari sul PC](firmware/test-unitari.md): progetto `test_host` (target linux, `--preview`) con Unity, comandi in WSL, tempi, come aggiungere test; libreria scd41 con HAL finto; config e evlog, media e logica di `measure` (150 test in tutto).
- [Configurazione in NVS](firmware/configurazione-nvs.md): chiavi, tipi e default, CLI `config get/set/setx/save/discard/reset`, blob NVS con versione, callback, `device_id`.
- [Misura](firmware/misura.md): componente `measure`: task unico proprietario dell'SCD41, media del periodo, coda comandi, FRC (Q-01), recupero I2C, watchdog, comandi `sensor`/`telemetry`/`debug`.
- [Build e flash](firmware/build-e-flash.md): comandi `tools/idf.ps1` / `tools/flash.ps1`, opzioni di reset dopo il flash, tempi misurati.

## Domande aperte

- [Domande aperte](domande-aperte.md): punti ambigui o mancanti della specifica, aperti e chiusi.

## Decisioni (ADR)

- [ADR-0001 — Target Wemos S2 mini](decisions/0001-target-wemos-s2-mini.md): scelta dell'S2 mini al posto dell'S3 e differenze (CPU, memoria, alimentazione, USB, pin, livelli I2C).
- [ADR-0002 — Framework ESP-IDF nativo](decisions/0002-framework-esp-idf-nativo.md): ESP-IDF al posto di PlatformIO + Arduino, con il confronto fra le due opzioni.
- [ADR-0003 — Configurazione v1 senza Web UI](decisions/0003-configurazione-v1-senza-web-ui.md): provisioning via USB da file TOML, parametri via MQTT set, niente AP né Web UI in v1.
- [ADR-0004 — Telemetria media QoS 0](decisions/0004-telemetria-media-qos0.md): telemetria: media ogni 5 min, QoS 0 senza retain; v1 solo periodic/low power.
- [ADR-0005 — Calibrazione e reset](decisions/0005-calibrazione-e-reset.md): ASC attiva con i default, target 420 ppm e persistenza FRC condizionati al bring-up, reset della configurazione dal pulsante BOOT.
- [ADR-0006 — Topic retained](decisions/0006-topic-retained.md): retained solo `status` (LWT) e discovery HA; telemetria e `config` senza retain, nuovo `cmd/get_config`; pulizia dei retained al cambio di `base_topic` e al reset.

## Test

- [Esiti spec 000](tests/000-ambiente-e-board.md): una riga per task con test, esito ed evidenza.
- [Report HIL spec 000 del 2026-12-03](tests/000-hil-report-2026-12-03.md): esito per requisito di REQ-000-04…09 sulla board, log e conferme dell'utente.
- [Report HIL spec 001 del 2026-12-03](tests/001-hil-report-2026-12-03.md): fasi A, B, C, compresa la prova del respiro, valori di fabbrica del sensore, ASC target supportato.
- [Report HIL spec 001 del 2026-12-03, fase E](tests/001-hil-report-2026-12-03-fase-e.md): EEPROM, FRC e factory reset; Q-13 chiusa (FRC persistente senza `persist_settings`).
- [Prova di aerazione 2026-12-03](tests/001-prova-aerazione-2026-12-03.md): prova informale con finestra aperta (CO₂ 1771 → 618 ppm in 200 s, plateau non raggiunto) e confronto della temperatura con il riferimento dell'utente (offset 4 °C adeguato a regime in periodic).
- [Report HIL spec 002 del 2026-12-03](tests/002-hil-report-2026-12-03.md): fase A del nodo base (T6): esito per requisito, porta chiusa 3 min, analisi della FRC fuori soglia.
- [Report HIL spec 002 del 2026-12-05, fase B](tests/002-hil-report-2026-12-05-fase-b.md): pulsante (2/7/17 s) e LED con l'utente (T7), incidente di download mode durante il provisioning.
- [Esiti spec 003](tests/003-mqtt.md): una riga per task della spec 003 (MQTT, OTA, Home Assistant) con test, esito ed evidenza.
- [Esiti spec 002](tests/002-nodo-base.md): una riga per task della spec 002 (nodo base) con test, esito ed evidenza.
- [Esiti spec 001](tests/001-bring-up-scd41.md): una riga per task della spec 001 (bring-up SCD41) con test, esito ed evidenza.

## Troubleshooting

- [Console muta: riavvio da RTS](troubleshooting/console-muta-riavvio-da-rts.md): console USB CDC muta dalla seconda apertura della porta; causa lato host (RTS alto riavvia la board in download mode); regola DTR=1/RTS=0 impostati prima di `open()`.
- [Wi-Fi debole con mesh](troubleshooting/wifi-ap-lontano-con-mesh.md): con più AP sullo stesso SSID la scansione veloce predefinita sceglie il primo AP trovato, non il più forte; rimedio `WIFI_ALL_CHANNEL_SCAN` + `WIFI_CONNECT_AP_BY_SIGNAL`.
