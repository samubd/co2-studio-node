# 002 — Nodo base: design

**Stato:** approvata (2026-12-03). **Requisiti:** [requirements.md](requirements.md).
**Si appoggia a:** componenti della spec 000 (`cli`, `board`, `i2c_bus`, `sysinfo`) e della spec 001 (`scd41`).

## Decisioni

| ID | Decisione | Motivo |
| :--- | :--- | :--- |
| D1 | Nuova app **`firmware/node`** (stessa tabella partizioni del bring-up: NVS, OTA ×2, coredump). `firmware/bringup` resta com'è per la diagnostica dell'hardware. | Il bring-up espone comandi che scrivono la EEPROM del sensore; in produzione il sensore è di un solo task. |
| D2 | Il sensore è usato **solo dal task di misura** (la libreria non è thread-safe). La CLI e, in futuro, MQTT parlano con il task tramite una **coda di comandi** e leggono uno **snapshot** protetto da mutex. Niente comando `scd` in `node`. | Nessuna corsa sul bus I2C; il percorso della FRC è già quello che userà `cmd/frc` (spec 003). |
| D3 | Logica pura separata dall'I/O e testata sul PC (`test_host`): validazione della configurazione, media del periodo, backoff, temporizzazione del pulsante, pattern del LED, ring buffer del log. | Stesso metodo delle spec 000/001: rosso → verde sul PC prima della board. |
| D4 | `config save` applica a caldo i parametri del sensore e `publish_interval_s`; le chiavi `wifi.*`, `net.*`, `mqtt.*` causano un riavvio dopo il salvataggio, tranne il primo SSID in `UNPROVISIONED` (avvio diretto del Wi-Fi). | Riavvio = percorso più semplice e già testato per la rete; il caso del primo provisioning resta fluido. |
| D5 | FRC (Q-01): la misura deve essere attiva da **≥ 3 min nella modalità corrente** (in low power sono 6 letture); se non lo è, il task attende il resto. Poi `stop`, FRC, `start`, prima lettura scartata, **media del periodo azzerata**. | Coerente con il datasheet (3 min nella modalità d'uso); nessuna media mista prima/dopo la correzione. |
| D6 | mDNS con il componente `espressif/mdns` (component manager di IDF). | In IDF ≥ 5 mDNS non è più nel core. Rischio: serve rete durante la prima build. |
| D7 | Comandi di debug (`debug wdt`, `debug sensor_fail <n>`) compilati con `CONFIG_NODE_DEBUG_CMDS` (default `y` in v1). | Rendono testabili watchdog e recupero I2C senza toccare l'hardware. |

## Componenti nuovi

| Componente | File principali | Contenuto |
| :--- | :--- | :--- |
| `config` | `config_schema.c` (puro), `config_store.c` (NVS), `config_cli.c` | tabella delle chiavi, parse e validazione, copia "pending" + `save` atomico, callback di modifica |
| `evlog` | `evlog_ring.c` (puro), `evlog.c`, CLI `log` | 50 eventi `{t_ms, testo ≤ 60}`, mutex, copia anche su `ESP_LOGI` |
| `measure` | `measure_avg.c` (puro), `measure.c` (task), CLI `sensor`, `telemetry` | ciclo di misura, media, coda comandi, FRC, recupero I2C, TWDT |
| `netmgr` | `backoff.c` (puro), `netmgr.c` | Wi-Fi STA, IP statico, backoff, mDNS, stato di rete |
| `ui` | `button_logic.c`, `led_pattern.c` (puri), `ui.c` (task 20 ms) | pulsante BOOT con debounce, LED di stato |
| app `node` | `main.c` | macchina a stati, comando `status`, registrazione dei comandi CLI |

## Configurazione (chiavi = sezioni di `config.toml`)

| Chiave | Tipo / range | Default | Applicazione |
| :--- | :--- | :--- | :--- |
| `wifi.ssid` / `wifi.password` | testo ≤ 32 / ≤ 64 (segreto) | vuoto | riavvio (primo SSID: subito) |
| `net.hostname` | `[a-z0-9-]`, ≤ 32 | `<device_id>` | riavvio |
| `net.ip`, `net.netmask`, `net.gateway`, `net.dns` | IPv4 o vuoto; i primi tre tutti o nessuno | vuoti (DHCP) | riavvio |
| `mqtt.host` / `mqtt.port` | testo ≤ 64 / 1–65535 | vuoto / 1883 | riavvio (usati in 003) |
| `mqtt.username` / `mqtt.password` | ≤ 32 / ≤ 64 (segreto) | vuoti | riavvio |
| `mqtt.base_topic` | ≤ 64, senza `+ #` | `co2/<device_id>` | riavvio |
| `sensor.measure_mode` | `periodic` / `low_power` | `low_power` | a caldo |
| `sensor.temp_offset_c` | 0,0–20,0 | 4,0 (fabbrica) | a caldo |
| `sensor.altitude_m` | 0–3000 | 0 | a caldo |
| `sensor.asc_enabled` | `true` / `false` | `true` | a caldo |
| `sensor.asc_target_ppm` | 400–1000 | 420 (ADR-0005) | a caldo |
| `sensor.asc_initial_period_h` / `asc_standard_period_h` | multipli di 4, 4–2000 | 44 / 156 | a caldo |
| `telemetry.publish_interval_s` | 30–3600, multiplo di 30 (low power) o 5 (periodic) | 300 | a caldo |
| `ha.discovery` | `true` / `false` | `false` | usato in 003 |

`device_id` = `co2-` + ultimi 3 byte del MAC. `config set` valida tipo e range della singola chiave; `config save`
valida i vincoli fra chiavi (multiplo dell'intervallo, IP statico completo) e salva tutto o niente.
`config reset --confirm` cancella il namespace e riavvia. CLI: `config get [chiave]`, `config set <chiave> <valore>`,
`config save`, `config discard`, `config reset --confirm`.

## Task

| Task | Priorità | Stack | Note |
| :--- | :---: | :---: | :--- |
| CLI (spec 000) | 5 | 6144 | invariato |
| `measure` | 6 | 4096 | iscritto al TWDT (30 s); attese ≤ 1 s fra un controllo e l'altro |
| `ui` | 4 | 2560 | tick 20 ms, debounce su 3 letture |
| `netmgr` | eventi Wi-Fi/IP + timer di backoff | — | nessun task dedicato salvo necessità |

## LED (GPIO15)

| Condizione (priorità decrescente) | Pattern |
| :--- | :--- |
| Reset in attesa (BOOT ≥ 5 s) | lampeggio veloce, 10 Hz |
| Sensore in fault | 3 lampi brevi ogni 2 s |
| `UNPROVISIONED` | 2 lampi brevi ogni 2 s |
| `WIFI_CONNECTING` | 1 Hz (500/500 ms) |
| `RUNNING` | spento, lampo di 50 ms ogni 10 s |

## Comandi CLI di `node`

`status` (stato, IP, RSSI, uptime, heap libero e minimo, stato del sensore, modalità, statistiche I2C,
riconnessioni Wi-Fi), `telemetry` (ultima media ed età), `sensor` (ultima lettura), `sensor frc <ppm>`,
`log`, `config …`, `info`, `reboot` (spec 000), `debug …` (D7). Non si registrano `led`/`button` (il LED è del
task `ui`) né `i2c` (`i2c freq` cambierebbe il bus sotto il task di misura).

## Test

- **PC (`test_host`):** validazione delle chiavi e dei vincoli, media (scarti, periodo vuoto, cambio di modalità),
  backoff, pulsante (< 5, 5–15, > 15 s, rimbalzi), pattern del LED, ring buffer (giro, ordine).
- **Board (`tools/hil/hil_002.py`):** fase A automatica (provisioning dal `config.toml` dell'utente, stati, mDNS,
  media con `periodic` e 30 s, modifica a caldo, FRC con riferimento = media corrente, `debug sensor_fail`,
  `debug wdt`, backoff con password sbagliata e ripristino); fase B con l'utente (pulsante BOOT 2/7/17 s, LED,
  scollegamento facoltativo del sensore); fase C: soak di 2 h controllato solo all'inizio e alla fine con `status`
  (nessun processo Python attivo durante il soak).
- La FRC della fase A usa come riferimento la media corrente: correzione ≈ 0, calibrazione invariata (una scrittura
  in EEPROM).

## Rischi

| Rischio | Mitigazione |
| :--- | :--- |
| Prima build senza rete (mDNS dal component manager) | Build in WSL con rete; in alternativa vendorizzare `mdns`. |
| RAM (Wi-Fi + 4 task) | Heap minimo in `status`; soak di 2 h. |
| Credenziali reali nel test | Lette solo da `config.toml` (escluso da git); mai stampate né scritte nel report. |
