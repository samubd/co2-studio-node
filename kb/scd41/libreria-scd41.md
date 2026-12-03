---
titolo: Libreria scd41 — architettura, API, stati, attese e test
tag: [scd41, firmware, libreria, i2c, spec-001]
fonti: [../specs/001-bring-up-scd41/design.md, ../specs/001-bring-up-scd41/requirements.md, ../../firmware/components/scd41/include/scd41.h, ../../firmware/components/scd41/scd41.c, ../../firmware/components/scd41/sensirion/VERSION, https://github.com/Sensirion/embedded-i2c-scd4x/tree/1.2.0, https://cdn.sparkfun.com/assets/9/7/5/7/0/Sensirion_SCD4x_Datasheet.pdf, ../tests/001-bring-up-scd41.md]
aggiornato: 2026-12-03
stato: verificato
---

# Libreria `scd41`

Componente IDF `firmware/components/scd41/` (T1 della [spec 001](../../specs/001-bring-up-scd41/design.md), REQ-001-20).
Single shot escluso (backlog B-01). Verificata **sul PC** con HAL finto; sulla board non ancora (T2/T3).

## Architettura

```text
scd41.c / scd41.h            API di alto livello: stato, errori esp_err_t, prima lettura scartata, FRC, statistiche
  scd41_logic.c / .h         logica pura (compilata anche sul PC): CRC, conversioni, macchina a stati, tick di attesa
  sensirion/scd4x_i2c.c      driver ufficiale embedded-i2c-scd4x v1.2.0: codici comando, attese, protocollo
  sensirion/sensirion_i2c.c  livello comune: costruzione dei frame, CRC-8, controllo del CRC in lettura
    sensirion_i2c_hal.c      HAL nostro (solo board) -> i2c_bus -> driver IDF i2c_master
```

Il driver conosce i codici e **tutte le attese** (stop 500 ms, FRC 400 ms, persist 800 ms, factory reset 1200 ms, self
test 10 s, reinit e wake up 30 ms, 1 ms per gli altri: [comandi](comandi.md)); la libreria non le ripete.

## Driver Sensirion: versione, licenza, particolarità

Tag `1.2.0`, commit `d953712213957544b5429542381fd7629cbb3786`, BSD-3-Clause; copia **non modificata** in
`sensirion/` con `LICENSE` e `VERSION`. Gli avvisi del compilatore sui suoi file sono soppressi dal `CMakeLists.txt`
(`-w`). Particolarità gestite dalla libreria:

- indirizzo e buffer sono statici: **una sola istanza** e **nessuna thread safety** (il chiamante serializza);
- `scd4x_get_serial_number()` copia 6 byte grezzi big endian: il seriale si ricompone dai byte;
- `scd4x_get_data_ready_status()` non assegna l'uscita: si usa la versione `_raw`;
- le funzioni "non raw" di variante e pressione non servono: la libreria usa le `_raw` e converte da sé;
- `scd4x_wake_up()` ignora l'esito della scrittura, come da datasheet (nessun ACK).

## HAL (`sensirion_i2c_hal.c`, `scd41_hal.h`)

- Device a `0x62`, aggiunto a **100 kHz** anche se il bus è impostato a 400 kHz (la frequenza è del device: [bus I2C](../firmware/i2c.md)).
- Timeout di trasferimento 50 ms (5 tick; regola: almeno 3 tick con tick da 10 ms).
- `sensirion_i2c_hal_sleep_usec` garantisce **almeno** l'attesa: `ticks = ceil(us / 10 ms) + 1` (`scd41_sleep_ticks`).
  Conseguenza: ogni attesa da 1 ms del driver dura 20 ms (2 tick); un comando con risposta costa ~20 ms.
- Errori del HAL: 3 = NACK (`ESP_ERR_INVALID_RESPONSE` dal driver IDF), 5 = timeout (`SCD41_HAL_ERR_TIMEOUT`), 2 = altro.
- `scd41_hal_expect_nack(true)` evita di contare come NACK il `wake_up` (che non riceve ACK).
- Nessun recupero del bus automatico sugli errori: lo decide il chiamante (`i2c_bus_recover()`).

## Stati

| Stato | Come ci si arriva | Comandi ammessi |
| :--- | :--- | :--- |
| `IDLE` | `scd41_init`, `stop`, `wake_up` | tutti tranne `read` e `data_ready` |
| `MEASURING` | `start` (periodic o low power) | `read`, `data_ready`, `stop`, `set/get_ambient_pressure` |
| `POWER_DOWN` | `power_down` | solo `wake_up` |

Un comando non ammesso restituisce `ESP_ERR_INVALID_STATE` **senza toccare il bus**. Lo stato cambia solo se il
comando riesce. `wake_up` è accettato anche in `IDLE`.

## API (`scd41.h`)

| Funzione | Note |
| :--- | :--- |
| `scd41_init(cfg, &h)` | `cfg` può essere NULL (0x62). Stop + 500 ms. Se lo stop fallisce prova `wake_up` e ripete lo stop una volta |
| `scd41_get_state(h)`, `scd41_get_stats(h, &s)`, `scd41_reset_stats(h)` | `stats`: `transactions`, `nack`, `timeout`, `crc_errors` |
| `scd41_get_serial` (uint64), `scd41_get_variant` (word grezza, `0x1xxx` = SCD41), `scd41_self_test` (~10 s, 0 = ok) | solo idle |
| `scd41_start(h, SCD41_MODE_PERIODIC / _LOW_POWER)`, `scd41_stop` | `stop` + 500 ms; `start` e `stop` azzerano la marcatura "prima lettura" |
| `scd41_data_ready`, `scd41_read` | `read` riempie `co2_ppm`, `temperature_c`, `humidity_pct`, `discarded` |
| `scd41_set/get_temperature_offset` | °C, 0 <= x < 175 (consigliato 0-20); word = °C * 65535 / 175 |
| `scd41_set/get_altitude` | 0-3000 m |
| `scd41_set/get_ambient_pressure` | Pa, 70000-120000; word = hPa; anche in misura |
| `scd41_set/get_asc_enabled`, `_asc_periods(initial_h, standard_h)` | periodi multipli di 4 h |
| `scd41_set/get_asc_target` | NACK -> `ESP_ERR_NOT_SUPPORTED` (Q-06: [ASC](calibrazione-asc.md)) |
| `scd41_forced_recalibration(h, ppm, &corr)` | `0xFFFF` -> `ESP_FAIL`; altrimenti `corr = raw - 0x8000` |
| `scd41_persist_settings` (+800 ms), `scd41_reinit` (+30 ms), `scd41_factory_reset` (+1200 ms) | solo idle; la protezione `--confirm` e il blocco di `persist` sono della CLI (T2) |
| `scd41_power_down`, `scd41_wake_up` | wake_up: ACK ignorato, +30 ms, poi verifica con il seriale |

**Prima lettura:** `discarded = true` per la prima lettura **riuscita** dopo ogni `start`; un errore di lettura non la consuma.

**FRC:** la libreria non fa lo stop da sé e non misura i 3 minuti: il chiamante fa `stop`, poi `forced_recalibration`
([FRC](forced-recalibration.md)).

## Errori

| `esp_err_t` | Significato |
| :--- | :--- |
| `ESP_ERR_INVALID_STATE` | comando non ammesso nello stato |
| `ESP_ERR_INVALID_ARG` | handle o puntatore NULL, valore fuori range |
| `ESP_ERR_INVALID_RESPONSE` | NACK |
| `ESP_ERR_TIMEOUT` | timeout del bus |
| `ESP_ERR_INVALID_CRC` | CRC-8 errato (contato in `crc_errors`, in `sensirion_i2c_read_*`) |
| `ESP_ERR_NOT_SUPPORTED` | ASC target con NACK |
| `ESP_FAIL` | altro errore di bus o FRC fallita |

## Scelte sui tempi

Tutte le attese vengono dal driver 1.2.0 e coincidono col datasheet v1.5 Tab. 9 ([comandi](comandi.md)). Il HAL le
allunga fino a 2 tick (20 ms) per le attese brevi: scelta prudente (mai più corte del richiesto), con costo noto sul
throughput. Se servisse più velocità (soak test, letture frequenti) si può usare un'attesa a ciclo per i tempi < 2 ms.

## Come si testa

Test sul PC con HAL finto (`firmware/test_host/main/fake_hal.c`, `test_scd41.c`): 14 test, 45 in tutto con quelli della
spec 000. Comandi in [test unitari](../firmware/test-unitari.md). Build della libreria su board:
`powershell -File tools/idf.ps1 -Project firmware/bringup build` (T1: collegata senza comandi; i comandi `scd` sono T2).
Esito: [tests/001](../tests/001-bring-up-scd41.md).

## Vedi anche

[Catalogo comandi](comandi.md), [CRC-8](crc8.md), [Conversioni](conversioni.md), [Bus I2C](../firmware/i2c.md),
[Struttura del progetto](../firmware/struttura-progetto.md), [Modalità di misura](modalita-di-misura.md),
[Power management](power-management.md), [EEPROM](eeprom-e-persistenza.md).
