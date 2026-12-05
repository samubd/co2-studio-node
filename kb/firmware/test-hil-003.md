---
titolo: Test HIL spec 003 (hil_003.py)
tag: [test, hil, spec-003, mqtt, ota, python]
fonti: [../../tools/hil/hil_003.py, ../../specs/003-mqtt/design.md, ../../specs/003-mqtt/requirements.md, mqtt-configurazione.md, test-hil-002.md, resilienza.md]
aggiornato: 2026-12-05
stato: bozza
---

# Test HIL spec 003 — `hil_003.py`

Script a **fasi** per MQTT, OTA e Home Assistant ([spec 003](../../specs/003-mqtt/design.md), task T4). Lavora dal
contratto di T1 ([MQTT configurazione](mqtt-configurazione.md)) e riusa da [hil_002](test-hil-002.md) (`import hil_002 as h2`):
apertura e recupero della console (`reboot` alla cieca, esptool), registro `chk`/`manual`/`info`, redazione, `run_provision`.
Client MQTT di prova con **paho-mqtt** (`pip install paho-mqtt`, 1.x e 2.x). Stato: **verificato solo a secco**
(funzioni pure, client MQTT su topic di prova, server OTA, sottoscrittore del soak); la prova sulla board dipende da T2/T3.

```powershell
python -P tools/hil/hil_003.py [--phases A,B] [--steps NOMI] [--interactive] [--ota-good BIN] [--ota-bad BIN] [--skip-eeprom]
python -P tools/hil/hil_003.py --soak-start     # fase C: snapshot + sottoscrittore in background
python -P tools/hil/hil_003.py --soak-end       # >= 24 h dopo; --soak-stop per interrompere
```

| Opzione | Effetto |
| :--- | :--- |
| `--phases`, `--interactive`, `--steps`, `--config`, `--report`, `--no-report` | come in hil_002; `--steps` usa i nomi dei passi sotto (NON ESEGUITO per i requisiti non toccati) |
| `--port` | porta **seriale** (come in hil_002); il broker si sovrascrive con `--broker HOST` e `--broker-port N` |
| `--ota-good BIN`, `--ota-bad BIN` | firmware per il passo OTA (fase A); senza file il passo è NON ESEGUITO; con uno solo la parte mancante è MANUAL |
| `--ota-port` | porta HTTP del PC (default 8070) |
| `--skip-eeprom` | niente factory reset del sensore e FRC (REQ-07 NON ESEGUITO) |
| `--keepalive` | keepalive del nodo per il limite di `offline` (default 60, D1) |
| `--soak-start` / `--soak-end` / `--soak-stop` | fase C; `--soak-file`, `--soak-hours` (default 24) |

Exit 0 senza `FAIL`, 1 con `FAIL`, 2 per argomenti sbagliati, `config.toml` o `paho-mqtt` mancanti, board muta, snapshot assente
(la porta non si apre prima dei controlli sugli argomenti).

## Riservatezza

- Da `config.toml` si leggono **solo** `mqtt.host`, `mqtt.port`, `mqtt.username`, `mqtt.password` (`tomllib`); mai stampati né
  scritti: nel report l'host è `<broker>`, la password `***`, ogni IPv4 `<ip>` (`h2.redact` con `REPLACEMENTS`/`SECRETS`).
- IP del PC per l'OTA: socket UDP verso il broker (nessun pacchetto), usato solo nell'URL, mascherato in output.
- Test a secco sul broker reale solo sotto `hil003-test/<casuale>/#`, retained cancellati; mai la discovery di prova.

## Fase A — automatica (~45 min con l'OTA)

La preparazione è automatica prima di ogni passo (board `running`, `device_id` da `status`, `base_topic` da `config get`, client
di prova su `<base>/#` e `homeassistant/sensor/<device_id>/#`). I retained si verificano con un **client nuovo** (il flag
retain non arriva su una sottoscrizione già attiva).

| Passo | Requisiti | Controlli |
| :--- | :--- | :--- |
| preparazione | 01 | ping, client connesso, `state=running` |
| connessione | 01, 02 | `status` retained `online` QoS 1; `status` mostra un campo `mqtt*` connesso; evento MQTT nel log |
| telemetria | 03 | `set` intervallo 30 s; 4 messaggi; campi e tipi di ADR-0004; intervalli 30 ± 6 s (il primo, dopo il `set`, escluso); QoS 0, nessun retain |
| set valido | 04, 05 | `set` offset +4 °C e altitudine 100: `{"ok":true}`, `config get` aggiornato, nessun riavvio; `config` pubblicato con i nuovi valori |
| set non validi | 04 | JSON rotto, non oggetto, `{}`, chiave ignota, chiavi `wifi.*`/`mqtt.*`, tipi, fuori range, intervallo 47 (vincolo), valido + non valido: codici d'errore stabili, `config get` identico, nessun `config` |
| config | 05 | `cmd/get_config`: coerente con `config get`, senza chiavi di rete né segreti |
| pressione | 06 | 1000 hPa (sensore ok); 1500/600/abc → evento nel log |
| factory reset sensore | 08 | **scrittura EEPROM n. 1** (vedi sotto) |
| frc | 07 | **scrittura EEPROM n. 2** |
| reboot | 08, 02, 05 | `cmd/reboot` result ok; `offline` (esplicito o LWT) e `online`; `config` all'avvio; `uptime_s` indietro; telemetria ripresa |
| discovery | 10 | `ha_discovery` true: 3 retained QoS 1 con `unique_id`, `state_topic`, `availability_topic`, `device`; false: payload vuoto sui 3 topic, nessun retained |
| broker non raggiungibile | 01, 03 | vedi sotto |
| pulizia retained | 11 | `config reset --confirm` e cambio di `mqtt.base_topic` via USB: `status` e 3 discovery azzerati prima del riavvio |
| OTA | 09 | vedi sotto |
| ripristino | 04 | `set` con i valori di partenza |

**Scritture EEPROM ammesse** (una sola volta ciascuna, in quest'ordine, mai ripetute da `--steps` se non serve):
1. `cmd/sensor_factory_reset` senza confirm (`""`, `{}`, `{"confirm":false}` → `confirm_required`, nessun evento di factory
   reset), poi `{"confirm":true}`: result ok, evento `sensore: factory reset ok`, misura ripresa, NVS invariata. Parametri
   riapplicati: l'offset è l'unico leggibile (le `scd get` non sono ammesse con la misura attiva), quindi la prova è
   indiretta: con l'offset di test ≥ 2,5 °C dal valore di fabbrica la temperatura dopo ~70 s deve restare entro 1,5 °C.
   Altitudine e ASC: solo NVS invariata e sensore ok.
2. `cmd/frc` non validi (399, 2001, non intero, senza campo, JSON rotto: nessuna correzione), poi **una** FRC valida dopo
   `running_s` ≥ 185 con riferimento = ultima lettura istantanea di `sensor` (`age_ms` < intervallo della modalità): result
   `{"ok":true,"correction_ppm":n}` con `|n| < 50`, evento `frc: correzione`, misura ripresa.

**Broker non raggiungibile** senza toccare il broker dell'utente: si imposta sul nodo `mqtt.port` a una porta chiusa dello
stesso host (scelta fra 1, 18830, …, che rifiuta la connessione), `config save` (riavvio), poi ~110 s di osservazione:
attese 5, 10, 30 nel log (`mqtt: ... fra <s> s`), Wi-Fi `running`, MQTT non connesso, nessun riavvio (`uptime_s`, eventi
`boot`), nessuna telemetria sul broker. Il ripristino (`finally`) riscrive la porta originale e attende `running` e `online`.

**OTA.** Server HTTP del PC (`http.server` in un thread) su una cartella temporanea con le sole copie `good.bin`/`bad.bin`;
`cmd/ota` con l'URL del PC; il nodo deve scaricare il file, riavviarsi e tornare `online`; `fw_version` nuova (confrontata con la
versione letta dall'`esp_app_desc_t` del file); evento OTA nel log. Poi il firmware cattivo: result ok, **nessun** `online`
per ~5 min (≥ 240 s), poi rollback automatico: `online`, `fw_version` uguale a quella precedente. Durante l'attesa la
console non si usa. Windows può chiedere il consenso del firewall alla prima volta (azione dell'utente).

Preparare i file: `firmware/node/version.txt` con una versione **diversa** da quella in esecuzione per il buono; il cattivo è
lo stesso firmware (versione ancora diversa) ma incapace di connettersi a MQTT (scelta di T3: da documentare qui). Il
`.bin` è quello di build di `firmware/node` ([build e flash](build-e-flash.md)). Alla fine la board resta sulla versione buona.

## Fase B — con l'utente (`--interactive`, ~5 min)

| Passo | Requisito | Cosa fa |
| :--- | :--- | :--- |
| scollegamento USB | 02 | `>>> SCOLLEGA il cavo USB <<<`; tempo dalla scomparsa della porta a `offline` (limite 1,5 × keepalive + 10 s); `>>> RICOLLEGA <<<`, `online`, console recuperata |
| Home Assistant | 10 | discovery on, 3 retained, domanda `[s/n]` sulle 3 entità (MANUAL con `s`, FAIL con `n`), poi discovery off |

## Fase C — soak 24 h (REQ-12)

`--soak-start`: richiede `running`, `sensor ok`, MQTT connesso; porta l'intervallo a 300 s (`config set` + `save`, nessun
riavvio); salva `kb/tests/data/003-soak-<data>.json` (status, sensor, info, `interval_s`) e avvia un **sottoscrittore
leggero in background** (`hil_003.py --soak-worker`, processo staccato con `DETACHED_PROCESS`: non serve `pythonw`, non ha
finestra e sopravvive alla chiusura del terminale, ma non al logoff né alla sospensione del PC). Scrive righe JSON in
`kb/tests/data/003-soak-<data>-eventi.jsonl` (telemetria con `uptime_s`, connessioni, cadute, `status`; nessun IP né host) e un
battito in `…eventi.jsonl.hb`. Si ferma da solo dopo 96 h.

`--soak-end` (≥ `--soak-hours`): ferma il sottoscrittore (file `.stop`) e controlla: messaggi ≥ attesi − 1, nessun buco
(> 300 + 90 s, anche all'inizio e alla fine), `uptime_s` di telemetria mai indietro e cresciuto quanto il tempo, nessun `offline`,
`uptime_s`/`reset_reason` della board da seriale, **heap_min** finale ≥ iniziale − 4 KB. **Fermarlo prima**: `--soak-stop`;
se non risponde, `Get-CimInstance Win32_Process | ? CommandLine -match 'soak-worker' | % { Stop-Process -Id $_.ProcessId }`.

## Report

`kb/tests/003-hil-report-<AAAA-MM-GG>.md` (≤ 150 righe, il log si riduce da solo), una sezione per fase con tabella
requisito / esito / evidenza; `NON ESEGUITO` per passi saltati.

## Punti da allineare con T2/T3

Nomi degli eventi del log (retry MQTT `mqtt: … fra <s> s`, media scartata, OTA, pressione fuori range, `sensore: factory reset ok`),
campo `mqtt*` di `status` (chiave qualsiasi che inizi per `mqtt`, valore `connected`), `offline` esplicito o solo LWT dopo
`cmd/reboot`, formato del result OTA, firmware cattivo.
