---
titolo: CLI su USB CDC — protocollo, codici e API
tag: [firmware, cli, protocollo, esp_console, usb-cdc]
fonti: [../specs/000-ambiente-e-board/design.md D3 "Protocollo della CLI", tests/000-ambiente-e-board.md, cli-comandi-scd.md, ../../firmware/components/cli/include/cli.h, ../../firmware/components/cli/cli.c, ../../firmware/components/cli/cli_port.c, https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_usb_cdc_rom_console/vfs_cdcacm.c]
aggiornato: 2026-12-03
stato: verificato
---

# CLI su USB CDC

Componente `firmware/components/cli/` (T4 della [spec 000](../../specs/000-ambiente-e-board/design.md)). Test sul PC:
[test unitari](test-unitari.md); sulla board: `tools/hil/cli_smoke.py`. Come aprire la porta:
[console muta](../troubleshooting/console-muta-riavvio-da-rts.md) (solo con `tools/hil/serial_console.py`).

## Protocollo

- Un comando per riga, terminata da `\n` (accettato anche `\r\n` e il solo `\r`), massimo **256 caratteri**
  (terminatore escluso; erano 128 fino alla spec 001, alzati in T1 della spec 002 per `config setx`). Nessuna eco, nessun prompt.
- Le righe vuote o di soli spazi si ignorano: nessuna risposta. Gli argomenti si separano con spazi; le virgolette
  doppie raggruppano (`args uno "due tre"`), come in `esp_console`.
- Risposta: zero o più righe `chiave=valore`, poi **una** riga finale `OK` oppure `ERR <codice> <messaggio>`.
- Le righe che iniziano con `#` sono spontanee (banner, log di IDF) e vanno ignorate da chi parla con la CLI.

| Codice | Messaggio | Quando |
| :-: | :--- | :--- |
| 1 | `unknown_command` | nome del comando non registrato |
| 2 | `invalid_arguments` | numero o valore degli argomenti non valido (anche altri errori interni di `esp_console`) |
| 3 | `line_too_long` | riga oltre 256 caratteri: si scarta fino al newline e si risponde **una sola volta** |
| 10+ | scelto dal componente | errori hardware (`10` = errore I2C: `ERR 10 i2c_error`, T6) |
| 11–15 | `nack`/`timeout`, `crc`, errore del sensore, `not_idle`/…, `not_supported` | sensore SCD41 (comando `scd`, T2 spec 001): [comandi scd](cli-comandi-scd.md) |

Comandi presenti: `help` (`cmd=<nome>` per ogni comando in ordine di registrazione, poi `OK`) e `ping` (`OK`)
(T4); `info`, `led`, `button`, `reboot` (T5, sotto); `i2c` (T6, sotto). Con argomenti errati o in più tutti rispondono
`ERR 2 invalid_arguments`. L'app `node` (spec 002) aggiunge `config` ([configurazione](configurazione-nvs.md)) e
`log` ([logging](logging.md)).

## Comandi di T5

| Comando | Risposta | Note |
| :--- | :--- | :--- |
| `info` | righe `chiave=valore`, poi `OK` | sotto |
| `led on` / `led off` | `led=on` / `led=off`, `OK` | |
| `led blink [periodo_ms]` | `led=blink`, `OK` | periodo 50…5000 ms (default 500); fuori range, non numerico o con segno → `ERR 2` |
| `button` | `button=pressed` o `button=released`, `OK` | GPIO0 letto a runtime, attivo basso, pull-up interno |
| `reboot` | log `# I (...) sysinfo: riavvio richiesto`, `OK`, poi riavvio dopo 300 ms | `esp_timer` one-shot: l'`OK` esce prima di `esp_restart()` |

`info` (ordine fisso): `fw_version`, `chip_model` (`ESP32-S2`), `chip_revision` (`0.0`), `cores`, `cpu_mhz`,
`flash_size` (byte), `psram_size` (byte), `psram_enabled` (0/1), `mac` (`aa:bb:cc:dd:ee:ff`, minuscolo), `heap_free`
(byte), `reset_reason`, `idf_version`. `reset_reason` è un nome breve: `poweron`, `ext`, `sw`, `panic`, `int_wdt`,
`task_wdt`, `wdt`, `deepsleep`, `brownout`, `sdio`, `usb`, `jtag`, `efuse`, `pwr_glitch`, `cpu_lockup`, `unknown`.
Valori letti sulla board e metodo della PSRAM: [Wemos S2 mini](../hardware/wemos-s2-mini.md).

Il LED parte in blink 500 ms (registrazione di `led`) ed è poi comandato solo da `led` (esp_timer periodico in
`board_cli.c`). Codice: `led`/`button` in `components/board/board_cli.c` (parsing puro in `board_led_args.c`),
`info`/`reboot` in `components/sysinfo/` (formattazione pura in `sysinfo_fmt.c`); entrambi testati sul PC.
Sulla board: `tools/hil/t5_check.py` (automatico) e `tools/hil/t5_manual.py` (LED e pulsante, con l'utente).

## Comando di T6

| Comando | Risposta | Note |
| :--- | :--- | :--- |
| `i2c scan` | `addr=0x..` per ogni dispositivo, `count=<n>`, `elapsed_ms=<t>`, `OK` | indirizzi 0x08…0x77; errore del bus → `ERR 10 i2c_error` |
| `i2c freq <hz>` | `freq=<hz>`, `OK` | solo 100000 e 400000; altro → `ERR 2` |

Dettagli, API e risultati: [bus I2C](i2c.md). Sulla board: `tools/hil/t6_check.py`.

## Comandi di T2 (spec 001)

Il comando `scd` (stop, serial, variant, selftest, start, ready, read, watch, get/set, pressure, powerdown, wakeup,
reinit, persist, frc, factory-reset, stats, state) con i codici d'errore 11–15 e il formato multi-coppia di `watch`
(una riga può contenere più `chiave=valore` separate da spazi, solo per `watch`) è in
[comandi scd](cli-comandi-scd.md). Lo stack del task CLI è ora 6144 byte.

## Architettura

| File | Contenuto | Compila su linux |
| :--- | :--- | :-: |
| `cli_line.c` / `cli_line.h` | line reader (`cli_line_feed`), prefisso dei log (`cli_log_prefix`); nessuna dipendenza da IDF | sì |
| `cli.c` / `cli.h` | tabella dei comandi, dispatch via `esp_console_run`, formato `OK`/`ERR`, `cli_feed` | sì |
| `cli_port.c` | `cli_start()`: stdin bloccante, task di lettura, hook dei log | no (solo hardware) |

Il dispatch usa `esp_console` (`func_w_context`, contesto = voce della nostra tabella); l'esito dell'handler passa per
una variabile statica letta subito dopo `esp_console_run`. Tutto avviene in un solo task (nessun lock).

## API per registrare comandi (T5, T6)

```c
cli_result_t handler(int argc, char **argv) {      /* argv[0] = nome del comando */
    if (argc != 2) return CLI_ERR(CLI_ERR_INVALID_ARGS, "invalid_arguments");
    cli_print("led=%s", argv[1]);                  /* riga di dati: il newline lo aggiunge la CLI */
    return CLI_OK;                                 /* oppure CLI_ERR(10, "i2c_error") */
}
cli_register("led", "accende o spegne il LED", handler);   /* dopo cli_init()/cli_start() */
```

- `cli_register(nome, help, handler)`: `ESP_ERR_INVALID_STATE` se non inizializzata o nome duplicato,
  `ESP_ERR_INVALID_ARG` per nome vuoto o con spazi/virgolette o handler nullo, `ESP_ERR_NO_MEM` se la tabella (32) è piena.
  `nome` deve restare valido (puntatore non copiato: usare una stringa letterale).
- `code == 0` → `OK`; altrimenti `ERR <code> <msg>` (`msg` NULL → `error`; niente spazi nel messaggio).
- Registrare i comandi prima di `cli_start()` o subito dopo, dal task principale.
- `cli_set_writer()` sostituisce `stdout` (usato dai test host); `cli_feed()` e `cli_reset()` alimentano e azzerano il reader.

## Hook dei log

`cli_start()` installa `esp_log_set_vprintf`: ogni riga di log di IDF esce con il prefisso `# ` (una `fwrite` per
messaggio; buffer di 192 byte in ingresso, messaggi più lunghi troncati). La logica (`cli_log_prefix`) è testata sul
PC. **Osservato sulla board (T5):** il log di `reboot` arriva come `# I (14964) sysinfo: riavvio richiesto`,
prima dell'`OK`. Dopo il riavvio compaiono `# co2-studio-node bringup ...` e `# I (115) cli: lettura stdin bloccante`.

**Righe senza `#`:** i log del bootloader (`I (29) boot: ...`, ~25 righe) e quelli di IDF prima di `cli_start()`
(`I (115) main_task: ...`) escono sulla stessa console **senza prefisso**, perché l'hook non c'è ancora. Dopo un
`reboot` chi legge deve scartare le righe sconosciute fino a un `ping` → `OK`. Eventuale rimedio (non applicato):
`CONFIG_BOOTLOADER_LOG_LEVEL_WARN`.

L'hook presume il **Log v1** di IDF (`CONFIG_LOG_VERSION_1=y`, default in v6.1.1): una chiamata a `vprintf` per
riga di log. Con il Log v2 una riga può arrivare in più chiamate e l'hook la spezzerebbe su più righe `#`: se si
cambia versione, va rivisto.

## Lettura di stdin: bloccante, non polling

`cli_start()` toglie `O_NONBLOCK` a `STDIN_FILENO` con `fcntl(F_SETFL)`: il VFS CDC-ACM
(`vfs_cdcacm.c`, `cdcacm_fcntl`) lo supporta e, in modalità bloccante, `read()` dorme su un semaforo finché l'USB
riceve byte (niente più ~100 risvegli/s). Verificato sulla board con `fcntl(F_GETFL)` → `O_NONBLOCK` assente
(prova temporanea, rimossa) e con `cli_smoke.py`. Il task usa `read()` diretto (nessun buffer stdio né flag EOF
sticky); se `read()` restituisce <= 0 attende 10 ms, quindi il codice funziona anche se `fcntl` fallisse (log
`in polling`).

## Buffer RX: 512 byte (trovato in T4)

Con il default `CONFIG_ESP_CONSOLE_USB_CDC_RX_BUF_SIZE=64`, una riga da 200 byte inviata in un colpo perdeva
caratteri, **newline compreso**: la riga restava "in scarto" e `ERR 3` usciva solo al newline successivo, mangiando
il comando seguente. Con 512 (in `firmware/bringup/sdkconfig.defaults`, copiato in `firmware/node`) `cli_smoke.py` passa 12/12. Il firmware di
produzione deve avere lo stesso valore. Un host che invia più di 512 byte senza pause può ancora perdere dati.

Il VFS traduce `\r` in `\n` in ingresso (modalità CR), quindi `\r\n` arriva come due terminatori: il secondo produce
una riga vuota, ignorata.

## Vedi anche

[Test unitari](test-unitari.md), [Struttura del progetto](struttura-progetto.md), [Build e flash](build-e-flash.md),
[Esiti dei test](../tests/000-ambiente-e-board.md).
