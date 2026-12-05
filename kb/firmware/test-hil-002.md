---
titolo: Test HIL spec 002 (hil_002.py)
tag: [test, hil, spec-002, nodo-base, python]
fonti: [../../tools/hil/hil_002.py, ../tests/002-hil-report-2026-12-03.md, ../../specs/002-nodo-base/design.md, ../../specs/002-nodo-base/requirements.md, test-hil-001.md, ../troubleshooting/console-muta-riavvio-da-rts.md]
aggiornato: 2026-12-05
stato: verificato
---

# Test HIL spec 002 — `hil_002.py`

Script a **fasi** per il nodo base ([spec 002](../../specs/002-nodo-base/design.md), task T5). Si basa solo sul
"Contratto dei comandi" del design. Come [hil_001](test-hil-001.md): porta aperta solo con
`tools/hil/serial_console.py`, `python -P`, `ping` preliminare, helper `transact`/`kv` importati da `hil_001.py`.

```powershell
python -P tools/hil/hil_002.py [--phases A,B] [--steps NOMI] [--interactive] [--unplug-sensor] [--port COM58] [--config config.toml] [--report PATH | --no-report]
python -P tools/hil/hil_002.py --soak-start          # fase C, inizio: snapshot e fine
python -P tools/hil/hil_002.py --soak-end            # fase C, >= 2 h dopo
```

| Opzione | Effetto |
| :--- | :--- |
| `--phases` | `A` (default), `B`, `A,B`. `C` non esiste come fase: si usano `--soak-start`/`--soak-end` |
| `--steps` | Fasi A e B: solo i passi indicati (nomi esatti di `A_STEPS`/`B_STEPS`, senza distinzione di maiuscole, separati da virgola, es. `mDNS,watchdog,log` o `"BOOT 17 s,BOOT 7 s e LED"`); nome sconosciuto → exit 2. Serve a ripetere un passo senza rifare la FRC (consentita una volta sola). I requisiti senza controlli eseguiti risultano `NON ESEGUITO` (non `FAIL`, non rendono FAIL il `RISULTATO`) a video e nel report, che elenca i passi eseguiti; il report di una ripetizione parziale va unito a mano a quello completo. Nella fase B il passo `partenza` gira comunque se la board non è `running` (serve una board provisionata), ma passa a `periodic`/30 s solo se i passi scelti lo richiedono (`LED fault`, `sensore scollegato`) |
| `--interactive` | Obbligatorio per la fase B (serve l'utente) |
| `--unplug-sensor` | Fase B: prova facoltativa col cavo del sensore scollegato (senza, REQ-10 resta `MANUAL`) |
| `--soak-start` / `--soak-end` | Snapshot iniziale / confronto finale; non si combinano con `--phases` |
| `--soak-file`, `--soak-hours` | Snapshot da usare (default il più recente) e ore minime (default 2) |
| `--config` | `config.toml` passato a `tools/provision.py` |
| `--report`, `--no-report` | Report (default `kb/tests/002-hil-report-<data>.md`) |

Exit 0 senza `FAIL` (i `MANUAL` non contano), 1 con `FAIL`, 2 se la board non risponde o gli argomenti sono sbagliati
o incoerenti (`--soak-end` senza snapshot o prima di 2 h, `--phases B` senza `--interactive`, `config.toml` assente): in
questi casi la porta non viene aperta.

## Regole della porta e riservatezza

- Dopo l'`OK` di `reboot`, `config reset --confirm` o `config save` con `changed=...network...`: ~1,5 s **prima** di chiudere
  la porta, poi attesa della sparizione e della ricomparsa (30 s), riapertura e `ping`.
- Prima di `tools/provision.py` (subprocess) la porta propria è chiusa; dopo, riaperta. Dell'output di `provision.py`
  (SSID, host del broker) si riporta solo l'exit code.
- Credenziali: lo script non legge `config.toml`. Non stampa né scrive SSID, password, IP del broker. IP e hostname del nodo sì.
  La password sbagliata del backoff è casuale (`x` + 16 hex) e ogni sua occorrenza è oscurata (`***`) in log e report.
- **Recupero della console** (`recover_console`): se `ping` non risponde (all'apertura iniziale, in `ensure` dopo due
  tentativi falliti, dopo `provision.py` fallito, che poi si ripete una volta) si apre la porta, si invia `reboot` alla cieca,
  la si tiene aperta 3 s, la si chiude, si attendono ~2 s e si riapre con `ping`. Ogni uso è contato e riportato nel report
  ("Recuperi della console muta"); causa e rimedio: [resilienza](resilienza.md). Provato apposta (T6): riuscito al primo tentativo. Se dopo il `reboot` alla cieca il `ping` ancora tace (es. download mode ROM, 2026-12-05) si esegue UNA volta `python -m esptool --chip esp32s2 -p <porta> --after hard-reset chip-id` (porta chiusa, timeout 30 s), si attendono ~3 s, `reboot` alla cieca e riapertura; i recuperi con esptool sono contati a parte ("recuperi con esptool: n"); se esptool fallisce si registra e la porta resta non disponibile.
- IP: ogni indirizzo IPv4 in output e report è sostituito da `<ip>` (`redact`).
- Board muta: `python -m esptool --chip esp32s2 -p <porta> --after hard-reset chip-id`.

## Fase A — automatica (~25 min)

| Passo | Requisiti | Controlli |
| :--- | :--- | :--- |
| 1 preparazione | 01, 03 | `ping`, `info`, `config reset --confirm` → riavvio → `state=unprovisioned`; default: `measure_mode=low_power`, intervallo 300, offset 4.0, `base_topic=co2/<device_id>`, hostname |
| 2 validazione | 01 | `altitude_m 5000` → `ERR 2`; intervallo 45 + `save` → `ERR 2` (low power); `discard` e valori invariati |
| 3 provisioning | 02, 03, 04 | `provision.py` exit 0; `running` entro 60 s; `ip` e `rssi_dbm`; log `wifi: ip` |
| 4 mDNS | 05 | `ping -n 2 <hostname>.local` con exit 0 e `TTL=`; fino a 3 tentativi a 5 s (il primo può fallire con Wi-Fi debole, T6) |
| 5 misura e media | 06, 07, 08 | `sensor` ok, CO₂ 400–5000, `low_power`; `periodic` + intervallo 30 + `save` senza `network`, `uptime_s` cresce; dopo 75 s `telemetry` `valid=1`, `interval_s=30`, `samples` 4–6, ±150 ppm da `sensor` |
| 6 recupero I2C | 10 | `debug sensor_fail 3` → `sensore: recupero` entro 30 s, `ok`, `recoveries` aumentato; `sensor_fail 40` → `fault` (+ log) → di nuovo `ok` entro 3 min |
| 7 FRC (una volta) | 09 | attende `running_s` ≥ 185 (così il firmware non aspetta); riferimento = ultima lettura istantanea `co2_ppm` di `sensor` (con `age_ms` < intervallo di misura: 30 s low power, 5 s periodic, altrimenti attende la lettura successiva), arrotondata e limitata a 400–2000 (non più la media del periodo, che è un riferimento vecchio); `sensor frc` subito (timeout 240 s); `\|correction_ppm\| < 50`; nel report lettura usata ed età; log `frc: correzione`; misura ripresa |
| 8 wifi_drop | 04 | `debug wifi_drop` → `wifi_connecting` (o evento `stato: ... -> wifi_connecting`), `running` entro 60 s, `wifi_reconnects` aumentato, nessun riavvio |
| 8b porta chiusa 3 min | 03 | porta chiusa 180 s; poi `running`, `uptime_s` cresciuto di 180 s (±20), `boot reset_reason=` non ripetuto, `telemetry` `valid=1` e `age_s` ≤ intervallo + 60 s, riconnessioni Wi-Fi (INFO) |
| 9 backoff | 04, 12 | password casuale via `setx` + `save` → riavvio; 55 s di `wifi_connecting`; log con attese 5, 10, 30 in ordine (sottosequenza; fino a +30 s di tolleranza); nessun riavvio; password assente da `log` e `config get` (`***`); ripristino con `provision.py` |
| 10 watchdog | 11 | `debug wdt` con la porta aperta; riavvio riconosciuto da `uptime_s` che torna indietro, dopo 20–45 s (la porta USB non sparisce); `reset_reason=task_wdt`; `running`; intervallo NVS conservato |
| 11 log | 12 | `boot reset_reason=`, `stato: `, nessuna password |
| 12 ripristino | 02 | `provision.py` con i valori di `config.toml` → `running` |

Ogni passo è isolato (`try/except`): un errore segna FAIL sul requisito del passo e si prosegue. `sensor frc` si invia
**una sola volta**; nessun altro comando scrive la EEPROM del sensore.

## Fase B — con l'utente (~5 min, `--interactive`)

Istruzioni in evidenza (`>>> ... <<<`), attesa massima 2 min per azione. All'inizio la misura passa a `periodic` /
30 s (a caldo) perché l'errore del sensore si rilevi in ~15 s; alla fine `provision.py` ripristina `config.toml`.

| Passo | Requisito | Cosa osserva |
| :--- | :--- | :--- |
| BOOT ~2 s (pulsante 0/BOOT, non RST) | 13 | finestra di 20 s: nessun evento `pulsante:`, stato invariato |
| BOOT ~17 s | 13 | `pulsante: attesa reset` (dopo 5 s) poi `pulsante: annullato` (dopo 15 s), nessun reset. Diagnostico: stampa sempre gli eventi `pulsante:` con `t_ms` e la durata attesa→annullato (~10 s); senza eventi scrive "BOOT non premuto o premuto meno di 5 s" |
| LED RUNNING, fault, WIFI_CONNECTING (password casuale), UNPROVISIONED, reset in attesa | 14 | `MANUAL` per ogni pattern della tabella del design: l'utente conferma a voce |
| BOOT ~7 s | 13 | reset riconosciuto (vedi sotto), `state=unprovisioned`, poi `provision.py` → `running` |
| `--unplug-sensor`: cavo scollegato ~20 s | 10 | `sensore: recupero`/`fault`, poi `sensor` `ok` |

**Riconoscimento del reset (BOOT 7 s).** Il firmware riavvia ~300 ms dopo l'evento `pulsante: reset config` e la porta USB
non sparisce (persistenza USB), quindi né il poll del `log` a 1 s né la "porta persa" bastano. Prima del prompt si legge
`uptime_s`; poi, ogni ~0,5 s fino a 2 min, `status` e `log`. Il reset è riconosciuto se compare l'evento, oppure `uptime_s`
torna indietro (stesso criterio del watchdog di fase A), oppure `state` diventa `unprovisioned`. Se `status` non risponde
3 volte di fila (console muta dopo il riavvio) si chiude e si usa `ensure`, che esegue il recupero della console. Il modo
di riconoscimento è nell'evidenza ("riconosciuto da: ...").

## Fase C — soak (REQ-15)

`--soak-start`: richiede `running` e `sensor ok`; salva `kb/tests/data/002-soak-<data>.json` (`status`, `sensor`,
`info` ridotto a `fw_version`/`reset_reason`, timestamp) e termina: nessun processo resta attivo. `--soak-end` (≥ 2 h,
verificato dal timestamp) controlla: `uptime_s` cresciuto del tempo trascorso (±120 s) e `reset_reason` invariato;
`running`; `sensor` ok; `recoveries` invariato (se cresciuto: INFO); `consecutive_errors=0`; `heap_free` ≥ iniziale − 4 KB;
`telemetry` `valid=1` e `age_s` ≤ intervallo + 60 s.

## Report

`kb/tests/002-hil-report-<AAAA-MM-GG>.md` (≤ 150 righe): una sezione `## Fase X` con tabella requisito / esito /
evidenza e righe di log (tutte se entro il tetto per fase, altrimenti tutti i prompt `>>>`, le righe `FAIL`/`MANUAL` con dettaglio e le ultime righe); sostituisce solo le sezioni delle fasi eseguite.

## Punti del contratto interpretati

- `log` riparte da zero a ogni riavvio: il controllo del backoff usa gli eventi dall'ultimo `boot reset_reason=`.
- Le pressioni brevi del pulsante non lasciano tracce da attendere: finestra fissa di 20 s.
- Il reset da pulsante riavvia subito: l'evento `pulsante: reset config` può non essere leggibile; vale anche `uptime_s` che torna indietro o `unprovisioned` (la porta non sparisce).
