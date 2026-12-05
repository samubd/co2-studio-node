# Registro della knowledge base

Registro cronologico append-only. Formato descritto in [README.md](README.md#formato-di-logmd).

## [2026-12-03] ingest | Specifica di massima del nodo CO₂
Copiata senza modifiche dal Google Drive dell'utente (file originale
`Specifiche Tecniche Nodo CO2 ESP32-S3 + SCD41.md`). La specifica è scritta per ESP32-S3: il target
effettivo è il Wemos S2 mini (ESP32-S2), vedi [CLAUDE.md](../CLAUDE.md). Pagine tematiche non ancora
derivate. Pagine toccate: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md](raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md),
[index.md](index.md).

## [2026-12-03] ingest | Scomposizione della specifica in pagine tematiche
Le sezioni §1, §2, §3.5, §3.6 e §4.1, §4.3–§4.6 della specifica sono state scomposte in pagine tematiche
(stato `bozza`; codici hex dei comandi e tempi da completare dal datasheet). Restano fuori §2.5, §3 (Step 0)
e §4.2. Cartelle create: [scd41/](scd41/panoramica.md), [firmware/](firmware/principi-architetturali.md).

## [2026-12-03] ingest | Board Wemos S2 mini, codici comandi SCD41 e librerie Sensirion
Acquisiti fatti verificati da documentazione Wemos, Espressif, PlatformIO e dai driver Sensirion (C e
Arduino). Creata la cartella [hardware/](hardware/wemos-s2-mini.md) e le pagine
[conversioni](scd41/conversioni.md) e [libreria Arduino](scd41/libreria-arduino.md). Completato il
[catalogo comandi](scd41/comandi.md) con codici hex e attese (discrepanze: `wake_up` 30 ms contro 20 ms,
FRC 400 ms, `reinit` 30 ms). Aggiornate le pagine SCD41 su modalità, power management, EEPROM, ASC e FRC.
Chiuse Q-06 e Q-11 in [domande-aperte.md](domande-aperte.md).

## [2026-12-03] decisione | ADR-0001 target Wemos S2 mini
Decisa l'adozione del Wemos S2 mini (ESP32-S2) al posto dell'ESP32-S3 della specifica, con le differenze
su CPU, memoria, alimentazione, USB, pin e livelli I2C. Vedi
[ADR-0001](decisions/0001-target-wemos-s2-mini.md).

## [2026-12-03] spec | Spec 000 (requisiti, design, task) e requisiti 001
Scritte la spec 000 ([requisiti](../specs/000-ambiente-e-board/requirements.md)) e i requisiti della spec
001 ([requisiti](../specs/001-bring-up-scd41/requirements.md)). In attesa di approvazione.

## [2026-12-03] ingest | Verifica sui datasheet primari
Verificati sui datasheet SCD4x v1.5 (copia SparkFun), ESP32-S2 v1.9 e ME6211 V20 correnti, tempi,
CRC, livelli I2C, pin di strapping e limiti del regolatore. Il comando ASC target risulta assente dal
datasheet v1.5: Q-06 torna fra le aperte. Pagine aggiornate: [comandi](scd41/comandi.md),
[power management](scd41/power-management.md), [alimentazione e consumi](scd41/alimentazione-e-consumi.md),
[CRC-8](scd41/crc8.md), [conversioni](scd41/conversioni.md), [modalità di misura](scd41/modalita-di-misura.md),
[calibrazione ASC](scd41/calibrazione-asc.md), [EEPROM](scd41/eeprom-e-persistenza.md),
[FRC](scd41/forced-recalibration.md), [interfaccia I2C](scd41/interfaccia-i2c.md),
[alimentazione hardware](hardware/alimentazione.md), [cablaggio SCD41](hardware/cablaggio-scd41.md),
[Wemos S2 mini](hardware/wemos-s2-mini.md), [pinout](hardware/pinout.md),
[domande aperte](domande-aperte.md).

## [2026-12-03] decisione | ADR-0002 ESP-IDF nativo, alimentazione e cablaggio v1
Scelto ESP-IDF nativo con il driver C ufficiale Sensirion (vedi
[ADR-0002](decisions/0002-framework-esp-idf-nativo.md)); alimentazione v1 dal 3V3 della board con verifica
indiretta e piano B esterno; cablaggio v1 definito. Pagine toccate: [stack tecnologico](firmware/stack-tecnologico.md),
[libreria Arduino](scd41/libreria-arduino.md) (ora obsoleta), [cablaggio SCD41](hardware/cablaggio-scd41.md),
[alimentazione hardware](hardware/alimentazione.md), [index.md](index.md).

## [2026-12-03] decisione | ADR-0003 configurazione v1 senza Web UI
Applicata alla KB la decisione di rimandare alla v2 Web UI, API REST, SoftAP e Basic Auth
([ADR-0003](decisions/0003-configurazione-v1-senza-web-ui.md)): provisioning via USB da `config.toml`,
parametri via MQTT `set`. La specifica originale resta immutabile; le pagine tematiche rappresentano la
specifica vigente. Pagine create: [provisioning USB](firmware/provisioning-usb.md),
[MQTT configurazione](firmware/mqtt-configurazione.md). Pagine modificate:
[macchina a stati](firmware/macchina-a-stati.md), [Wi-Fi e provisioning](firmware/wifi-e-provisioning.md),
[MQTT comandi](firmware/mqtt-comandi.md), [Web UI](firmware/web-ui.md), [API REST](firmware/api-rest.md),
[sicurezza](firmware/sicurezza.md), [logging](firmware/logging.md),
[principi architetturali](firmware/principi-architetturali.md), [resilienza](firmware/resilienza.md),
[domande aperte](domande-aperte.md) (chiuse Q-02, Q-05, Q-07, Q-10; riformulata Q-06; aperta Q-13),
[index.md](index.md).

## [2026-12-03] ingest | Ultimi riferimenti alla Web UI allineati all'ADR-0003
Flag di telemetria e discovery ora sono chiavi di `<base_topic>/set`; FRC in v1 via `cmd/frc` o CLI USB;
`cmd/reboot` con payload vuoto. Pagine toccate: [firmware/mqtt-telemetria.md](firmware/mqtt-telemetria.md),
[firmware/home-assistant-discovery.md](firmware/home-assistant-discovery.md),
[firmware/mqtt-comandi.md](firmware/mqtt-comandi.md), [scd41/forced-recalibration.md](scd41/forced-recalibration.md).

## [2026-12-03] test | Spec 000 — T1 toolchain completato
ESP-IDF v6.1 installato in WSL2 (`~/esp/esp-idf`), esptool 5.7.0 su Windows, wrapper `tools/idf.ps1` e
`tools/flash.ps1`. `hello_world` compila per esp32s2 (prima build 39 s, incrementale 1 s, 4 job). Target `linux`
bloccato da `libbsd-dev` mancante (serve per T4). Pagine: [firmware/toolchain.md](firmware/toolchain.md),
[tests/000-ambiente-e-board.md](tests/000-ambiente-e-board.md).

## [2026-12-03] decisione | ADR-0004 telemetria e risposte alle domande aperte
Telemetria v1: media delle letture valide ogni 300 s, QoS 0, nessun retain; solo periodic e low power
([ADR-0004](decisions/0004-telemetria-media-qos0.md)). Chiuse Q-03, Q-04, Q-09; aggiunte spiegazioni e proposte a
Q-06, Q-08, Q-12, Q-13; nuova Q-14 sui topic retained. Pagine toccate:
[domande aperte](domande-aperte.md), [MQTT telemetria](firmware/mqtt-telemetria.md),
[MQTT configurazione](firmware/mqtt-configurazione.md), [provisioning USB](firmware/provisioning-usb.md),
[modalità di misura](scd41/modalita-di-misura.md), [calibrazione ASC](scd41/calibrazione-asc.md),
[index.md](index.md).

## [2026-12-03] decisione | ADR-0005 calibrazione e reset
Confermate le proposte dell'utente ([ADR-0005](decisions/0005-calibrazione-e-reset.md)): ASC attiva con i
periodi di default, reset della configurazione dal pulsante BOOT. `asc_target_ppm` (default 420) e
`persist_settings` dopo la FRC restano condizionati al bring-up. Chiuse Q-08 e Q-12; Q-06 e Q-13 restano
aperte "in attesa di verifica"; Q-04 integrata. Pagine toccate: [domande aperte](domande-aperte.md),
[calibrazione ASC](scd41/calibrazione-asc.md), [FRC](scd41/forced-recalibration.md),
[EEPROM](scd41/eeprom-e-persistenza.md), [MQTT configurazione](firmware/mqtt-configurazione.md),
[sicurezza](firmware/sicurezza.md), [index.md](index.md).

## [2026-12-03] test | Spec 000 T2 e T3: build, flash e console USB
T2 PASS: progetto `firmware/bringup` + componente `board`, partizioni OTA + coredump, 92% di partizione
libera ([struttura](firmware/struttura-progetto.md), [build e flash](firmware/build-e-flash.md)).
T3 PASS: flash senza pulsanti con `--after hard-reset` (nuovo default di `tools/flash.ps1`); il PID
`303A:0002` è condiviso fra ROM e app, quindi lo stato si verifica con `ping`
([USB e download mode](hardware/usb-e-download-mode.md)). Trovato e risolto il bug "console muta dalla
seconda apertura": causa lato host (RTS alto → riavvio in download mode), regola DTR=1/RTS=0 prima di
`open()` in `tools/hil/serial_console.py`, test `tools/hil/reopen_test.py` 5/5
([troubleshooting](troubleshooting/console-muta-riavvio-da-rts.md)). REQ-000-04 esteso alle riaperture
della porta. Esiti: [test spec 000](tests/000-ambiente-e-board.md).

## [2026-12-03] decisione | ADR-0006 topic retained; driver Sensirion confermato
Accettata dall'utente la proposta di Q-14 ([ADR-0006](decisions/0006-topic-retained.md)): retained solo
`status` (LWT) e discovery HA; `config` senza retain con `cmd/get_config`; pulizia dei retained al cambio di
`base_topic` e al reset. Pagine toccate: [domande aperte](domande-aperte.md),
[MQTT configurazione](firmware/mqtt-configurazione.md), [MQTT telemetria](firmware/mqtt-telemetria.md),
[MQTT comandi](firmware/mqtt-comandi.md), [HA discovery](firmware/home-assistant-discovery.md),
[sicurezza](firmware/sicurezza.md), [ADR-0003](decisions/0003-configurazione-v1-senza-web-ui.md).
Confermata dall'utente la libreria `scd41` sopra il driver ufficiale `embedded-i2c-scd4x` (spec 001, D1).

## [2026-12-03] ingest | Modulo SCD41 TENSTAR ROBOT; Q-15…Q-18
Identificato il modulo in uso dalle foto della pagina prodotto
([modulo SCD41 TENSTAR](hardware/modulo-scd41-tenstar.md)): header GND/VCC/SCL/SDA, pull-up 10 kΩ, nessun
regolatore. Conseguenze: VCC solo a 3V3 (niente VBUS), niente pull-up esterne a 100 kHz, 400 kHz al limite
(verifica in T6). Pagine toccate: [cablaggio](hardware/cablaggio-scd41.md),
[alimentazione](hardware/alimentazione.md), [interfaccia I2C](scd41/interfaccia-i2c.md), design della spec 000.
Aggiunte Q-15…Q-18 (dettagli MQTT lasciati aperti da ADR-0006) in [domande aperte](domande-aperte.md).

## [2026-12-03] decisione | Q-15…Q-18 chiuse; variante SCD41 confermata
Accettate dall'utente le proposte di Q-15…Q-18, aggiunte come "Dettagli" in
[ADR-0006](decisions/0006-topic-retained.md): payload di `cmd/get_config` ignorato; cambio di `base_topic`
solo via USB con riavvio e disconnessione pulita (il LWT non scatta); `ha_discovery=false` cancella la
discovery; discovery QoS 1 + retain. Variante del modulo: SCD41, PCB blu (da verificare da firmware nella
spec 001). Pagine toccate: [domande aperte](domande-aperte.md), [MQTT comandi](firmware/mqtt-comandi.md),
[MQTT telemetria](firmware/mqtt-telemetria.md), [HA discovery](firmware/home-assistant-discovery.md),
[modulo SCD41 TENSTAR](hardware/modulo-scd41-tenstar.md).

## [2026-12-03] test | Spec 000 T4: componente `cli`
T4 PASS. Componente `firmware/components/cli` (line reader, `esp_console`, formato OK/ERR, `help`, `ping`,
hook dei log con `#`, stdin bloccante) scritto test-first: 17 test Unity sul PC (target linux) verdi;
sulla board `tools/hil/cli_smoke.py` 12/12 e `tools/hil/reopen_test.py` 5/5 (REQ-000-04). Trovato e
corretto: buffer RX USB CDC da 64 byte troppo piccolo per righe lunghe in raffica → 512 byte.
Pagine: [CLI, protocollo](firmware/cli-protocollo.md), [test unitari](firmware/test-unitari.md),
[struttura](firmware/struttura-progetto.md), [esiti spec 000](tests/000-ambiente-e-board.md).

## [2026-12-03] test | Spec 000 T5: info, led, button, reboot
T5 PASS. Comandi `info`/`reboot` (nuovo componente `sysinfo`) e `led`/`button` (componente `board`): test host
24/24, `tools/hil/t5_check.py` 31/31, prove manuali con l'utente (LED nelle quattro fasi, BOOT letto
`pressed`/`released`). Scoperte: chip **ESP32-S2FH4** (niente PSRAM, 4 MB flash); GPIO0 richiede il
pull-up interno; dopo `reboot` la USB non ri-enumera (stessa COM, ~3 s); hook dei log `#` osservato sulla
board; i log del bootloader escono senza `#` (gli script si risincronizzano con `ping`). Pagine:
[S2 mini](hardware/wemos-s2-mini.md), [CLI](firmware/cli-protocollo.md),
[struttura](firmware/struttura-progetto.md), [esiti spec 000](tests/000-ambiente-e-board.md).

## [2026-12-03] test | Spec 000 T6: bus I2C, SCD41 trovato
T6 PASS. Componente `i2c_bus` (driver `i2c_master`, SDA 33 / SCL 35, 100 kHz di default) con `i2c scan` e
`i2c freq`; `board_button_init()` spostata in `board.c`. Test host 31/31; `tools/hil/t6_check.py` 13/13:
20/20 scan a 100 kHz e 20/20 a 400 kHz trovano solo `0x62`, ~19 ms ciascuna. Trovati: timeout di probe da
10 ms = 1 tick FreeRTOS (scan fallite all'85%) → 30 ms; in IDF v6.1.1 la probe gira sempre a 100 kHz;
la frequenza è per device. Pagine: [bus I2C](firmware/i2c.md), [CLI](firmware/cli-protocollo.md),
[modulo SCD41](hardware/modulo-scd41-tenstar.md), [esiti spec 000](tests/000-ambiente-e-board.md);
nota sul debounce del pulsante in [sicurezza](firmware/sicurezza.md).

## [2026-12-03] test | Spec 000 T7: test HIL completo
T7 PASS. `tools/hil/hil_000.py` esegue REQ-000-04…09 e il reboot e scrive il report
([000-hil-report-2026-12-03](tests/000-hil-report-2026-12-03.md)): nessun FAIL; pulsante PASS con
`--button-window` (4 pressioni); LED confermato dall'utente. Due esecuzioni non valide (RST premuto per errore;
board rimandata in download mode da un vecchio script non sicuro, ora cancellato). Lo script ora ha un controllo
preliminare (`ping`, exit 2), gestisce la perdita della porta e dà riscontro col LED durante la finestra del
pulsante ([test HIL](firmware/test-hil.md)). Nota in [USB e download mode](hardware/usb-e-download-mode.md):
la download mode richiesta dall'app resta sulla stessa COM con lo stesso seriale ("USB persist").

## [2026-12-03] lint | Spec 000 T8: kb_lint.py, spec 000 completata
`tools/kb_lint.py`: link rotti (ignorando il codice, controllo di maiuscole/minuscole per GitHub), pagine fuori
indice, frontmatter, lunghezza; prova negativa superata. Lint della KB: 0 errori. Spec 000 completata
(T1–T8 PASS); push su GitHub. Convenzione aggiornata in [README](README.md).

## [2026-12-03] test | Spec 001 T1: libreria scd41
T1 PASS. Componente `firmware/components/scd41/` sopra il driver ufficiale Sensirion `embedded-i2c-scd4x` 1.2.0
(copiato senza modifiche, BSD-3-Clause) e un HAL su `i2c_bus` con statistiche. Test sul PC con HAL finto: prima
rossi (14 nuovi falliti), poi 45/45; build del bring-up senza warning nei nostri sorgenti. Particolarità del driver
(buffer statici, seriale in byte grezzi, `data_ready` da usare in versione `_raw`) gestite nella libreria. HAL e tempi
reali non ancora provati sulla board (T2). Pagine: [libreria scd41](scd41/libreria-scd41.md),
[esiti spec 001](tests/001-bring-up-scd41.md), [test unitari](firmware/test-unitari.md),
[struttura del progetto](firmware/struttura-progetto.md).

## [2026-12-03] test | Spec 001 T2: comandi scd
T2 PASS. Comando `scd` (tutti i sottocomandi del design più `scd state`), init pigro della libreria, errori
11–15 (`14` = non ammesso nello stato, `15` = non supportato), `persist`/`factory-reset` solo con `--confirm`,
`persist` bloccato dopo il primo uso; stack del task CLI 4096 → 6144. Test sul PC 57/57;
`tools/hil/t2_check.py` sulla board 24/24: seriale `0x98ab79073bde`, variante `0x1441`, 0 NACK/timeout/CRC, prima
lettura scartata. Pagine: [comandi scd](firmware/cli-comandi-scd.md), [CLI](firmware/cli-protocollo.md),
[esiti spec 001](tests/001-bring-up-scd41.md).

## [2026-12-03] test | Spec 001 T3: fasi A, B, C sulla board
`tools/hil/hil_001.py` (fasi A–D). Fasi A, B, C PASS
([report](tests/001-hil-report-2026-12-03.md)): `0x62` a 100 e 400 kHz; 50 seriali, 100 transazioni senza
errori; self test `0x0000`; periodic 10 letture (CO₂ media 1468 ppm, cadenza ~4,8 s); low power 5 letture
(29,5 s); config in RAM, pressione in misura, power down/wake up, reinit. Prova del respiro (REQ-001-07) MANUAL,
in attesa dell'utente. Valori di fabbrica: offset 4 °C, altitudine 0, ASC attiva 44/156 h, target 400 ppm.
Scoperto: `power_down` + `wake_up` riporta la RAM ai valori di EEPROM ([power management](scd41/power-management.md)).
Incidente: un processo Python rimasto vivo dopo l'arresto di un task ha occupato la porta e mandato la board in
download mode; recupero senza pulsanti con esptool.

## [2026-12-03] decisione | Q-06 chiusa: ASC target supportato
REQ-001-19 PASS: l'SCD41 risponde a `get`/`set_automatic_self_calibration_target`. Si applica il primo caso
dell'[ADR-0005](decisions/0005-calibrazione-e-reset.md): chiave `asc_target_ppm`, default 420 ppm.
Pagine: [domande aperte](domande-aperte.md), [calibrazione ASC](scd41/calibrazione-asc.md).

## [2026-12-03] test | Spec 001: prova del respiro, aerazione, temperatura
Con l'utente: REQ-001-07 PASS (`hil_001.py --phases B --interactive`: baseline 1698 ppm, picco 3256 ppm, RH
+13,5 %, rientro a 1844 ppm in 3 min); la sezione B del [report](tests/001-hil-report-2026-12-03.md) è ora quella di
questa esecuzione. Prova informale di aerazione interrotta dopo 200 s per il freddo (1771 → 618 ppm, ancora in
discesa) e confronto con il termometro dell'utente (16,7 °C): l'offset di fabbrica di 4 °C è adeguato a regime in
periodic ([prova di aerazione](tests/001-prova-aerazione-2026-12-03.md),
[compensazione](scd41/compensazione-temperatura-e-pressione.md)). Fase D (30 min) interrotta da Claude Code dopo
~4 min (48 letture senza errori) per memoria del PC insufficiente: da ripetere. `hil_001.py`: le righe d'intestazione
non si ripetono più nel log di ogni sezione del report (limite di 150 righe).

## [2026-12-03] decisione | Spec 001: T4 rinunciato, piano della fase E
L'utente rinuncia alla fase D da 30 min (T4): la board lavora da ben più di 30 min senza problemi; evidenze parziali
in [esiti spec 001](tests/001-bring-up-scd41.md). Fase E (T5) ridefinita nel
[design](../specs/001-bring-up-scd41/design.md): persist una volta prima della FRC, FRC con riferimento falso
(media della stanza −200 ppm, cancellato dal factory reset finale: niente aria esterna), un solo power cycle USB per
REQ-001-15 e Q-13, misura dopo il factory reset per verificare che la correzione sia cancellata.

## [2026-12-03] test | Spec 001 T5: fase E PASS, Q-13 chiusa
Con l'utente (power cycle USB): REQ-001-15, 16, 17 PASS ([report fase E](tests/001-hil-report-2026-12-03-fase-e.md)). Q-13 chiusa: la correzione
della FRC **sopravvive a un power cycle senza `persist_settings`** e il factory reset la cancella; per
l'[ADR-0005](decisions/0005-calibrazione-e-reset.md) nessuna eccezione alla regola "mai `persist_settings`".
Sensore lasciato in stato di fabbrica. Pagine: [domande aperte](domande-aperte.md),
[FRC](scd41/forced-recalibration.md), [EEPROM](scd41/eeprom-e-persistenza.md).

## [2026-12-03] decisione | Spec 001 completata: GO
REQ-001-18: **GO** (utente). Self test, zero errori I2C, misure coerenti, tutti i comandi conformi; REQ-001-03 (T4)
rinunciato. Sensore in stato di fabbrica. [Esiti](tests/001-bring-up-scd41.md).

## [2026-12-03] test | Spec 002 T3: componente `measure` PASS, Q-01 chiusa
Task di misura (unico proprietario dell'SCD41), media a tempo, coda comandi, FRC con attesa dei 180 s (D5), recupero
I2C con fault e ritentativo a 60 s, TWDT a 30 s con panico, comandi `sensor`/`telemetry`/`debug`. 101 test sul PC
(15 nuovi), prova sulla board: media, recupero, fault e `reset_reason=task_wdt` verificati; `sensor frc` rimandato a T6.
Q-01 chiusa in [domande aperte](domande-aperte.md). Pagine: [misura](firmware/misura.md),
[resilienza](firmware/resilienza.md), [esiti](tests/002-nodo-base.md).

## [2026-12-03] test | Spec 002 T4: netmgr, ui, macchina a stati e `status` (parziale)

Componenti `netmgr` (Wi-Fi, backoff 5/10/30/60 s, mDNS, IP statico non provato) e `ui` (pulsante, LED), macchina a stati
e `status` in `main.c`, evento `boot prev_reset_reason=`. 120 test sul PC (19 nuovi). Sulla board: provisioning, `running`,
mDNS, `wifi_drop`, backoff verificati. Il watchdog riavvia anche a porta chiusa (la diagnosi di T3 era sbagliata: a restare
muta è la console USB dopo i riavvii senza host); nessun rimedio nel firmware ha funzionato e uno ha reso `COM58`
inutilizzabile fino a un nuovo collegamento. Pagine: [Wi-Fi](firmware/wifi-e-provisioning.md),
[LED e pulsante](firmware/led-e-pulsante.md), [macchina a stati](firmware/macchina-a-stati.md),
[resilienza](firmware/resilienza.md), [esiti](tests/002-nodo-base.md).

## [2026-12-03] test | Spec 002 T6: fase A sulla board, 11/12 PASS, FRC fuori soglia
Fase A di `hil_002.py` sul firmware di T4: provisioning, stati, mDNS, media, modifica a caldo, recupero I2C, `wifi_drop`,
backoff, watchdog (30 s, `task_wdt`), log e **3 min a porta chiusa** (nessun riavvio) PASS. REQ-002-09: `sensor frc` ha
restituito 247 ppm (> 50) perché il riferimento era invecchiato durante l'attesa di D5 (non è un difetto del firmware);
FRC non ripetuta, da rifare con aria stabile. Script: recupero della console, passo "porta chiusa", `--steps`, controllo
del watchdog senza la sparizione della porta (la porta USB non sparisce al riavvio), IP mascherati; `provision.py` maschera
SSID, host MQTT e rete. Pagine: [report](tests/002-hil-report-2026-12-03.md), [test HIL 002](firmware/test-hil-002.md),
[esiti](tests/002-nodo-base.md).

## [2026-12-03] fix | Scelta dell'AP più forte, factory reset da CLI, riferimento FRC
Wi-Fi: scelta dell'AP più forte (`WIFI_ALL_CHANNEL_SCAN` + `BY_SIGNAL`), RSSI -44…-46 dBm su 5 riavvii (prima -48…-84); comando `sensor factory_reset --confirm` (non eseguito sulla board); riferimento FRC di `hil_002` = ultima lettura istantanea. Pagine: [Wi-Fi con mesh](troubleshooting/wifi-ap-lontano-con-mesh.md), [misura](firmware/misura.md), [test HIL 002](firmware/test-hil-002.md).

## [2026-12-03] test | Spec 002 T6: REQ-002-09 ripetuto, PASS
Con il consenso dell'utente: `sensor factory_reset --confirm` (annulla la correzione FRC sbagliata di +247 ppm), poi `hil_002.py --phases A --steps FRC` con riferimento = lettura istantanea → `correction_ppm=16`, PASS. Fase A: 12/12. [report](tests/002-hil-report-2026-12-03.md)

## [2026-12-05] test | Spec 002 T7: fase B (pulsante e LED), PASS
Pulsante 2/7/17 s e 5 pattern del LED confermati dall'utente; lo script ora riconosce il reset dal riavvio e stampa gli eventi del pulsante; una volta download mode durante `provision.py` dopo il reset (recupero con esptool). [report](tests/002-hil-report-2026-12-05-fase-b.md)

## [2026-12-05] test | Spec 003 T1: logica pura di mqttnode, PASS
Componente `mqttnode` (topic, `set` tutto o niente, JSON di telemetria/config/esiti/discovery, payload dei comandi) con 28 test sul PC scritti prima (rosso 148/28 falliti, verde 148/0). cJSON non è più nel core di IDF 6.1.1: `espressif/cjson` dal component manager (board e linux). Config pubblicata senza password né SSID/host/utente MQTT. [MQTT configurazione](firmware/mqtt-configurazione.md), [esiti](tests/003-mqtt.md)

## [2026-12-05] impl | Spec 003 T2 (parte senza board): client MQTT, comandi, discovery, pulizia
`mqttnode_client.c` (esp-mqtt 1.1.0 dal component manager, riconnessione nostra col backoff, LWT, telemetria, `set`, `config`, `cmd/*` senza OTA, discovery, pulizia dei retained via hook di `config`), FRC in un task dedicato; `status` con `mqtt=` e `mqtt_reconnects=`; limite di annidamento JSON a 4 (difesa dello stack). 150 test sul PC verdi, build OK (`node.bin` 0xf7ba0). Prova sulla board da fare. [telemetria](firmware/mqtt-telemetria.md), [comandi](firmware/mqtt-comandi.md), [discovery](firmware/home-assistant-discovery.md), [esiti](tests/003-mqtt.md)


## [2026-12-05] codice | Spec 003 T4 (parte 1): hil_003.py scritto e verificato a secco
Fase A (15 passi), B, C con sottoscrittore staccato; riusa hil_002 (unica modifica: `REPLACEMENTS` in `redact`). [pagina](firmware/test-hil-003.md)

## [2026-12-05] fix | Spec 003 T2: correzioni dalla revisione di sicurezza
Comandi retained ignorati e cancellati; un solo task (il worker) tocca il client esp-mqtt (FRC e pulizia passano dalla coda, niente mutex per evitare deadlock col task di esp-mqtt); sezione "Limiti noti di MQTT senza TLS" con ACL consigliate in [sicurezza](firmware/sicurezza.md); B-05 (TLS) nel backlog. 151 test sul PC, build OK. [comandi](firmware/mqtt-comandi.md)

## [2026-12-05] test | Spec 002 chiusa: T8 rinunciato
Soak avviato alle 19:27:52; il controllo finale non è stato eseguito (processo fermato per poca memoria sul PC, l'utente ha scelto di passare al firmware con MQTT). Stabilità (REQ-002-15) rimandata al soak di 24 h della spec 003. [esiti](tests/002-nodo-base.md)
