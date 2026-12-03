---
titolo: CLI su USB CDC — protocollo, codici e API
tag: [firmware, cli, protocollo, esp_console, usb-cdc]
fonti: [../specs/000-ambiente-e-board/design.md D3 "Protocollo della CLI", tests/000-ambiente-e-board.md, ../../firmware/components/cli/include/cli.h, ../../firmware/components/cli/cli.c, ../../firmware/components/cli/cli_port.c, https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_usb_cdc_rom_console/vfs_cdcacm.c]
aggiornato: 2026-12-03
stato: verificato
---

# CLI su USB CDC

Componente `firmware/components/cli/` (T4 della [spec 000](../../specs/000-ambiente-e-board/design.md)). Test sul PC:
[test unitari](test-unitari.md); sulla board: `tools/hil/cli_smoke.py`. Come aprire la porta:
[console muta](../troubleshooting/console-muta-riavvio-da-rts.md) (solo con `tools/hil/serial_console.py`).

## Protocollo

- Un comando per riga, terminata da `\n` (accettato anche `\r\n` e il solo `\r`), massimo **128 caratteri**
  (terminatore escluso). Nessuna eco, nessun prompt.
- Le righe vuote o di soli spazi si ignorano: nessuna risposta. Gli argomenti si separano con spazi; le virgolette
  doppie raggruppano (`args uno "due tre"`), come in `esp_console`.
- Risposta: zero o più righe `chiave=valore`, poi **una** riga finale `OK` oppure `ERR <codice> <messaggio>`.
- Le righe che iniziano con `#` sono spontanee (banner, log di IDF) e vanno ignorate da chi parla con la CLI.

| Codice | Messaggio | Quando |
| :-: | :--- | :--- |
| 1 | `unknown_command` | nome del comando non registrato |
| 2 | `invalid_arguments` | numero o valore degli argomenti non valido (anche altri errori interni di `esp_console`) |
| 3 | `line_too_long` | riga oltre 128 caratteri: si scarta fino al newline e si risponde **una sola volta** |
| 10+ | scelto dal componente | errori hardware (nessuno per ora; es. 10 = errore I2C, T6) |

Comandi presenti in T4: `help` (`cmd=<nome>` per ogni comando in ordine di registrazione, poi `OK`) e `ping` (`OK`).
Con argomenti in più entrambi rispondono `ERR 2 invalid_arguments`. Gli altri comandi arrivano in T5 e T6.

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
PC; l'installazione dell'hook non è ancora stata osservata sulla board (nessun log a runtime nel bring-up, e quelli
d'avvio si perdono se la porta non è aperta). Da osservare in T5 con un log a runtime.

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
il comando seguente. Con 512 (in `firmware/bringup/sdkconfig.defaults`) `cli_smoke.py` passa 12/12. Il firmware di
produzione deve avere lo stesso valore. Un host che invia più di 512 byte senza pause può ancora perdere dati.

Il VFS traduce `\r` in `\n` in ingresso (modalità CR), quindi `\r\n` arriva come due terminatori: il secondo produce
una riga vuota, ignorata.

## Vedi anche

[Test unitari](test-unitari.md), [Struttura del progetto](struttura-progetto.md), [Build e flash](build-e-flash.md),
[Esiti dei test](../tests/000-ambiente-e-board.md).
