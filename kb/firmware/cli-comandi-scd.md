---
titolo: CLI — comandi scd (SCD41), errori 11–15 e formato di watch
tag: [firmware, cli, scd41, protocollo, spec-001]
fonti: [../specs/001-bring-up-scd41/design.md D3 D4 "Comandi CLI", ../../firmware/components/scd41/scd41_cli.c, ../../firmware/components/scd41/scd41_cli_args.c, ../../firmware/components/scd41/include/scd41.h, cli-protocollo.md, ../tests/001-bring-up-scd41.md]
aggiornato: 2026-12-03
stato: bozza
---

# Comandi `scd` (T2, spec 001)

Il comando `scd <sottocomando>` pilota il sensore tramite la [libreria scd41](../scd41/libreria-scd41.md). Formato
generale, codici 1–3 e API di registrazione: [protocollo CLI](cli-protocollo.md). Codice: `scd41_cli.c` (solo board,
`scd41_cli_register()`), parsing/errori/formati in `scd41_cli_args.c` (puro, testato sul PC). Sulla board:
`tools/hil/t2_check.py` (esito: da verificare).

**Init pigro.** La libreria si apre al **primo** comando `scd` (stop + 500 ms), non all'avvio: la board parte anche
senza sensore. Se l'apertura fallisce il comando risponde con l'errore (es. `ERR 11 nack`) e il successivo ritenta.
Il sensore resta alimentato durante il riavvio della MCU e può essere ancora in misura: l'init lo ferma.

## Comandi

| Comando | Risposta (righe prima di `OK`) | Note |
| :--- | :--- | :--- |
| `scd state` | `state=idle`, `periodic`, `low_power` o `power_down` | sola lettura; `periodic`/`low_power` = in misura (modalità dell'ultimo `start`) |
| `scd stop` | — | stop + 500 ms; ammesso anche in idle |
| `scd serial` | `serial=0x<12 hex minuscoli>` | solo idle |
| `scd variant` | `variant=0x<4 hex>` | solo idle; `0x1...` = SCD41 |
| `scd selftest` | `result=0x<4 hex>` | solo idle, ~10 s; `0x0000` = ok |
| `scd start periodic` / `scd start lowpower` | — | solo idle; una misura ogni 5 s / 30 s |
| `scd ready` | `ready=0` o `ready=1` | solo in misura |
| `scd read` | `co2_ppm=`, `temp_c=` (2 decimali), `rh_pct=` (2 decimali), `discarded=0\|1` | solo in misura; senza dato pronto il sensore risponde NACK → `ERR 11 nack` |
| `scd watch <n>` | n righe, vedi sotto | n = 1…1000; solo in misura |
| `scd get <param>` | `<param>=<valore>` | solo idle |
| `scd set <param> <valore>` | `<param>=<valore>` riletto dal sensore | solo idle; scrive nella RAM del sensore |
| `scd pressure` / `scd pressure <hPa>` | `pressure_hpa=<n>` | intero 700…1200 (Pa = hPa × 100); ammessa anche in misura |
| `scd powerdown` / `scd wakeup` | — | power down solo da idle; wake up verifica col seriale |
| `scd reinit` | — | solo idle |
| `scd persist --confirm` | — | **scrive l'EEPROM**; senza `--confirm` → `ERR 2`; dopo il primo uso riuscito → `ERR 14 persist_locked` fino al riavvio |
| `scd frc <ppm>` | `correction_ppm=<n>` | solo idle; ppm 400…2000; risposta `0xFFFF` del sensore → `ERR 13 frc_failed` |
| `scd factory-reset --confirm` | — | **scrive l'EEPROM**; senza `--confirm` → `ERR 2` |
| `scd stats` | `transactions=`, `nack=`, `timeout=`, `crc_errors=` | contatori della libreria |
| `scd stats reset` | — | azzera i contatori |

Parametri di `get`/`set`: `temp_offset` (°C, 0 ≤ v < 175, in uscita 2 decimali), `altitude` (0…3000 m),
`asc_enabled` (0|1), `asc_target` (0…65535 ppm; `ERR 15 not_supported` se il sensore risponde NACK),
`asc_initial_period` e `asc_standard_period` (ore, multipli di 4, 0…65535). La libreria imposta i due periodi
insieme: `set` legge l'altro e riscrive entrambi. Argomenti mancanti, extra, fuori intervallo, non numerici o con
segno → `ERR 2 invalid_arguments`.

## Formato di `watch`

Estensione del protocollo, usata **solo da `watch`**: una riga di dati può contenere **più coppie `chiave=valore`
separate da spazi**. Una riga per lettura:

```text
t_ms=5012 co2_ppm=523 temp_c=24.57 rh_pct=41.20 discarded=1
```

`t_ms` = millisecondi dall'inizio del `watch`. `discarded=1` sulla prima lettura dopo uno `start`. Per ogni lettura la
CLI interroga `scd41_data_ready` ogni ~250 ms e poi legge. Timeout per lettura: 15 s in periodic, 70 s in low power
→ `ERR 11 timeout` (le righe già stampate restano). Un client deve spezzare la riga sugli spazi.

## Errori

| Codice | Messaggio | Da dove |
| :-: | :--- | :--- |
| 2 | `invalid_arguments` | sintassi, intervalli, `--confirm` mancante; anche `ESP_ERR_INVALID_ARG` della libreria |
| 11 | `nack`, `timeout` | `ESP_ERR_INVALID_RESPONSE` (NACK), `ESP_ERR_TIMEOUT` (bus o `watch`) |
| 12 | `crc` | `ESP_ERR_INVALID_CRC` |
| 13 | `bus_error`, `frc_failed`, `error` | `ESP_FAIL` (altro errore di bus; `frc_failed` per FRC `0xFFFF`), altri errori |
| 14 | `not_idle`, `not_measuring`, `power_down`, `persist_locked` | `ESP_ERR_INVALID_STATE`: comando non ammesso nello stato (`power_down` se il sensore è spento) |
| 15 | `not_supported` | `ESP_ERR_NOT_SUPPORTED` (ASC target con NACK) |

Mappatura in `scd41_cli_map_error()`, coperta da test sul PC.

## Stack del task CLI

`cli_port.c`: stack da 4096 a **6144** byte. Motivo: `snprintf`/`cli_print` con `%f` (newlib) consuma più di un
kilobyte di stack, a cui si somma la catena `esp_console_run` → handler → libreria → driver I2C. Stima, non misurata
sulla board: da controllare con l'high water mark in T3 se compaiono riavvii. Costo: 2 KB di RAM.

## Test

PC: `test_scd41_cli.c` (12 test: parsing, intervalli, `--confirm`, mappa errori, formati), vedi
[test unitari](test-unitari.md). Board: `tools/hil/t2_check.py`. Esiti: [spec 001](../tests/001-bring-up-scd41.md).
