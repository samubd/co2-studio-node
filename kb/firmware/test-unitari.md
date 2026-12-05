---
titolo: Test unitari sul PC (target linux)
tag: [firmware, test, unity, linux, wsl]
fonti: [../specs/000-ambiente-e-board/design.md D4, ../../firmware/test_host/main/test_measure.c, ../../firmware/test_host/main/test_netmgr_ui.c, ../specs/001-bring-up-scd41/design.md, ../../firmware/test_host/main/test_scd41.c, tests/000-ambiente-e-board.md, ../../firmware/test_host/main/test_cli.c, ../../tools/idf.ps1]
aggiornato: 2026-12-03
stato: verificato
---

# Test unitari sul PC

Progetto IDF `firmware/test_host/` con target `linux` e [Unity](https://github.com/ThrowTheSwitch/Unity): provano
la logica che non tocca l'hardware (oggi il componente [`cli`](cli-protocollo.md)). Girano in WSL come un normale
eseguibile; nessuna board.

## Comandi (da un terminale Windows, radice del repo)

```powershell
powershell -File tools/idf.ps1 -Project firmware/test_host --preview set-target linux   # solo la prima volta
powershell -File tools/idf.ps1 -Project firmware/test_host --preview build
wsl -d Ubuntu -- ~/build/test_host/test_host.elf                                         # esegue i test
```

- `--preview` è obbligatorio: il target `linux` è ancora "preview" in IDF v6.1.1 (senza, `set-target` si ferma).
  Va **prima** del comando, perché è un'opzione globale di `idf.py`.
- L'ELF è un programma Linux: si lancia direttamente (niente `idf.py monitor`). Esce con 0 se tutti i test
  passano, 1 altrimenti (`app_main` chiama `exit()`), quindi `echo $?` basta per l'esito.
- Build in `~/build/test_host` (WSL); `sdkconfig` generato in `firmware/test_host/` è ignorato da git.

## Tempi (IDF v6.1.1, 4 job)

| Operazione | Tempo |
| :--- | :--- |
| `set-target linux` (prima configurazione) | 31 s |
| Prima build completa (108 passi, compresi `console` e `unity`) | ~10 s |
| Ricompilazione dopo una modifica a un sorgente | 14 s |
| Esecuzione dei test | 0,2 s |

## Struttura

```text
firmware/test_host/
  CMakeLists.txt        COMPONENTS = main, EXTRA_COMPONENT_DIRS = ../components
  sdkconfig.defaults    target linux, watchdog dei task disattivo
  main/test_main.c      app_main: UNITY_BEGIN, run_cli_tests(), UNITY_END, exit(codice)
  main/test_cli.c       i test della CLI
  main/test_board.c     parsing di `led`, MAC, nomi di `reset_reason` (T5)
  main/test_i2c.c       logica pura del bus I2C (spec 000 T6)
  main/test_scd41.c     libreria scd41 e logica pura (spec 001 T1)
  main/test_scd41_cli.c parsing, errori e formati dei comandi `scd` (spec 001 T2)
  main/test_config_schema.c schema della configurazione (spec 002 T1): default, tipi, range, vincoli, format, diff
  main/test_evlog.c     ring buffer degli eventi (spec 002 T1)
  main/test_measure.c   media del periodo e logica decisionale del task di misura (spec 002 T3)
  main/test_netmgr_ui.c backoff, pulsante con debounce, pattern del LED (spec 002 T4)
  main/test_mqttnode.c  topic, `set`, JSON in uscita e payload dei comandi di mqttnode (spec 003 T1)
  main/fake_hal.c/.h    HAL finto dell'SCD41: registra scritture, letture e attese, risponde con dati in coda
```

`main` ha `WHOLE_ARCHIVE` (altrimenti il linker scarta i test) e `PRIV_REQUIRES unity cli`. `cli` compila su linux
senza `cli_port.c` (vedi il suo `CMakeLists.txt`: `if(NOT CONFIG_IDF_TARGET_LINUX)`). `scd41` compila su linux senza
`sensirion_i2c_hal.c`: il linker prende `sensirion_i2c_hal_*` e `scd41_hal_*` da `fake_hal.c`.

## Scrivere un test

1. Aggiungere una funzione `static void test_xxx(void)` in `main/test_cli.c` (o un nuovo `test_*.c`, da aggiungere a
   `SRCS` di `main/CMakeLists.txt` con una funzione `run_*_tests()` chiamata da `app_main`).
2. Registrarla con `RUN_TEST(test_xxx)` in `run_cli_tests()`.
3. Per la CLI: `begin()` azzera lo stato e cattura l'uscita in `s_out` (via `cli_set_writer`); `feed("ping\n")` invia
   caratteri; `TEST_ASSERT_EQUAL_STRING("OK\n", s_out)` confronta la risposta.
4. Test-first: scrivere i test, compilare con funzioni vuote (devono fallire), poi implementare.

Nota cosmetica: Unity stampa `test_main.c:<riga>` per ogni test perché il nome del file lo imposta `UNITY_BEGIN`
nel file che lo chiama; la riga è quella di `RUN_TEST` in `test_cli.c`.

## Casi coperti (31 della spec 000)

Riga vuota, `\r\n` e solo spazi; comando sconosciuto (`ERR 1`); argomenti errati (`ERR 2`); riga da 200 e da 300
caratteri (`ERR 3` una volta, poi la riga successiva funziona, anche con `\r\n`); limite esatto 256 ok e 257 no;
`ping` con `\n`, `\r\n`, `\r`; `help`; handler con righe di dati; errori hardware (con e senza messaggio); `argv` con
virgolette; registrazione non valida o duplicata; righe consecutive; prefisso `# ` dei log (normale, multiriga, senza
newline finale, troncato). T5 (7 test, `test_board.c`): `led on/off`, `blink` con default 500 e periodo, limiti
50 e 5000 (49 e 5001 rifiutati), argomenti errati (vuoto, `abc`, `100x`, `-100`, overflow), nomi dello stato, MAC
minuscolo con `:`, nomi di `reset_reason`. `board` e `sysinfo` entrano nel progetto con `PRIV_REQUIRES`.

## Test di config e evlog (29, spec 002 T1)

Totale a fine T1: **86 test** (31 spec 000 + 14 scd41 + 12 scd41 CLI + 21 `config_schema` + 8 `evlog`),
scritti prima dell'implementazione (rosso: 86 test, 26 falliti; verde: 0 falliti). `config` e `evlog` compilano sul PC
solo `config_schema.c` ed `evlog_ring.c` (`if(NOT CONFIG_IDF_TARGET_LINUX)`). Casi: default con `device_id`, ogni tipo
e i limiti dentro/fuori, booleani, IPv4, IP statico parziale, multiplo dell'intervallo nelle due modalità, format con
mascheramento e andata e ritorno, diff dei gruppi, chiave ignota; ring vuoto, pieno, giro (anche multiplo),
troncamento a 60. Dettagli: [configurazione](configurazione-nvs.md), [logging](logging.md).

## Test di `measure` (15, spec 002 T3)

Totale oggi: **101 test** (86 + 15 di `test_measure.c`), scritti prima dell'implementazione (rosso: 101 test, 14
falliti con funzioni vuote; verde: 0 falliti). `measure` compila sul PC solo `measure_avg.c` e `measure_logic.c`; il
tempo è un parametro (`now_ms`), quindi nessun test aspetta. Media (9): tre campioni, lettura `discarded` esclusa,
periodo vuoto, scadenza a `interval_s` (±1 ms), periodo successivo allineato, salto di tempo con una sola chiusura,
chiusura forzata, reset, 60 campioni. Decisioni (6): recupero al terzo errore consecutivo, un successo azzera,
attesa residua della FRC (`running_s` 0/60/179,999/180/500), ritentativo a 60 s, attesa residua del poll, errori
simulati. Task, coda, FRC e recupero girano solo sulla board: [misura](misura.md).

## Test di backoff, pulsante e LED (19, spec 002 T4)

Totale oggi: **120 test** (101 + 19 di `test_netmgr_ui.c`), scritti prima dell'implementazione (rosso: 120 test, 15
falliti con funzioni vuote; verde: 0 falliti). `netmgr` compila sul PC solo `backoff.c`, `ui` solo `button_logic.c` e
`led_pattern.c`. Per `netmgr` il `CMakeLists.txt` usa `idf_build_get_property(target IDF_TARGET)` e non
`CONFIG_IDF_TARGET_LINUX`: nella prima scansione dei requisiti i `CONFIG_*` non esistono e `mdns` (dipendenza solo
board) non esiste su linux. Casi: backoff 0/5/10/30/60 e "per sempre" fino a `UINT32_MAX` (2); pulsante (9): < 5 s
ignorato, 5 s con attesa e reset al rilascio (una sola volta), rilascio a 14 s, > 15 s annullato e rilascio senza
effetto, nuova pressione dopo l'annullamento, rimbalzi all'inizio e alla fine, disturbo di 2 letture, glitch a metà
pressione; LED (8): `INIT` spento, 2 lampi/2 s, 1 Hz, lampo di 50 ms ogni 10 s, 3 lampi/2 s, 10 Hz, priorità,
periodicità. Dettagli: [LED e pulsante](led-e-pulsante.md), [Wi-Fi](wifi-e-provisioning.md).

## Test di `mqttnode` (31, spec 003 T1 e T2)

Totale oggi: **151 test** (120 + 31 di `test_mqttnode.c`: 28 di T1, più `test_profondita_json`, `test_conn_backoff_e_stati` e `test_azione_in_ingresso_retained` di T2), scritti prima dell'implementazione (rosso: 148 test, 28
falliti con funzioni che restituiscono errore; verde: 0 falliti al primo giro). `mqttnode` compila sul PC tutti i
suoi sorgenti puri (il client `mqttnode_client.c` è solo board dalla T2) e richiede `cjson` dal component manager (`idf_component.yml` del
componente; scaricato in `firmware/test_host/managed_components/`, ignorato da git; `dependencies.lock` di
`test_host` da versionare). Casi: topic fissi, comandi e discovery, troncamento senza overflow, limiti di `base` e
`device_id`, riconoscimento dei topic in ingresso (anche non NUL-terminati), `set` (una e più chiavi, gruppi, JSON non
valido, chiave ignota, chiavi di rete, tipi sbagliati, range, vincolo incrociato, tutto o niente), telemetria, config
senza segreti, esiti, discovery riletta con cJSON, payload di pressione, FRC, factory reset e OTA. Dettagli:
[MQTT configurazione](mqtt-configurazione.md).

## Test della libreria scd41 (14, spec 001 T1)

`fake_hal.c` implementa `sensirion_i2c_hal.h` e `scd41_hal.h` al posto del bus: ogni scrittura, lettura e attesa
finisce in un registro ordinato (`fake_hal_event()`), le letture rispondono con le word messe in coda da
`fake_hal_queue_words()` (CRC calcolato; `_bad_crc` lo sbaglia), `fake_hal_nack_command(cmd)` fa rispondere NACK alle
scritture di un comando, e una lettura con la coda vuota risponde NACK. Così i test provano anche i byte e le attese che
il driver Sensirion manda davvero. Casi: CRC `0xBEEF` -> `0x92`, conversioni (T, RH, offset, pressione, data ready,
FRC, seriale), tick di attesa, tabella degli stati, init con stop + 500 ms, comandi "solo idle" rifiutati in misura
senza toccare il bus, sequenza FRC (stop, 500 ms, `0x362F` + target + CRC, 400 ms, `0xFFFF` = errore), prima lettura
scartata, ASC target NACK -> `ESP_ERR_NOT_SUPPORTED`, argomenti non validi, statistiche (CRC, NACK), seriale e variante,
power down e wake up. Dettagli: [libreria scd41](../scd41/libreria-scd41.md).

## Vedi anche

[CLI](cli-protocollo.md), [Struttura del progetto](struttura-progetto.md), [Toolchain](toolchain.md),
[Esiti dei test](../tests/000-ambiente-e-board.md).
