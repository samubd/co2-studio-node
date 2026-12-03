---
titolo: Bus I2C — componente i2c_bus, comandi e risultati
tag: [firmware, i2c, scd41, pull-up, t6]
fonti: [../specs/000-ambiente-e-board/design.md, ../tests/000-ambiente-e-board.md, ../../firmware/components/i2c_bus/i2c_bus.c, ../../firmware/components/i2c_bus/i2c_cli.c, ../../tools/hil/t6_check.py, https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_driver_i2c/i2c_master.c]
aggiornato: 2026-12-03
stato: verificato
---

# Bus I2C

Componente `firmware/components/i2c_bus/` (T6 della [spec 000](../../specs/000-ambiente-e-board/design.md), REQ-000-09).
Driver IDF `driver/i2c_master.h` (nuova API), porta `I2C_NUM_0`, SDA = GPIO33, SCL = GPIO35 (da `board_pins.h`),
100 kHz all'avvio. Sensore: [SCD41 TENSTAR](../hardware/modulo-scd41-tenstar.md), indirizzo `0x62`
([interfaccia I2C](../scd41/interfaccia-i2c.md)).

## Pull-up

`i2c_bus_init()` abilita le pull-up interne dell'ESP32-S2 (`enable_internal_pullup`) **solo come riserva**: sono
circa 45 kΩ, troppo deboli da sole; quelle vere sono i 10 kΩ sul modulo. Prova con il sensore cablato (scan a 100 kHz,
col timeout di probe di 10 ms del primo tentativo, vedi sotto): pull-up interne attive 6/40 scan riuscite,
disattivate 15/40. Entrambe molto sotto il 100% per un'altra causa, e la differenza è dentro il rumore: le pull-up
interne non spiegano il problema. Restano attive, come da design.

## API (`i2c_bus.h`) — per il driver SCD41 della spec 001

| Funzione | Scopo |
| :--- | :--- |
| `i2c_bus_init()` | crea il bus a 100 kHz; idempotente |
| `i2c_bus_get_handle()` | `i2c_master_bus_handle_t` (NULL prima dell'init) |
| `i2c_bus_get_freq()` / `i2c_bus_set_freq(hz)` | frequenza corrente; ammessi 100000 e 400000 |
| `i2c_bus_add_device(addr, &dev)` | aggiunge un device a 7 bit alla frequenza corrente |
| `i2c_bus_probe(addr)` | `i2c_master_probe` con timeout 30 ms: `ESP_OK`, `ESP_ERR_NOT_FOUND` (NACK), `ESP_ERR_TIMEOUT` (bus bloccato) |
| `i2c_bus_probe_at_freq(addr)` | indirizzo + W + STOP alla frequenza corrente, con device temporaneo |
| `i2c_bus_recover()` | `i2c_master_bus_reset` |
| `i2c_bus_cli_register()` | inizializza il bus e registra `i2c` |

Logica pura (compilata anche sul PC, `i2c_scan.c`): `i2c_freq_valid`, `i2c_freq_parse` (solo cifre, 100000 o
400000), `i2c_scan_run` (0x08…0x77 con una probe iniettata) e `i2c_scan_format_addr`. Test:
`firmware/test_host/main/test_i2c.c` (7 test; 31 in tutto).

**Due limiti del driver IDF v6.1.1 (letti in `i2c_master.c`), importanti per la spec 001:**

1. La frequenza è una proprietà del **device**, non del bus: `i2c_bus_set_freq()` vale per i device aggiunti dopo;
   gli handle già creati restano alla frequenza con cui sono nati. Il driver SCD41 deve aggiungere il device dopo
   aver deciso la frequenza.
2. `i2c_master_probe()` imposta **sempre 100 kHz** (`i2c_hal_set_bus_timing(hal, 100000, ...)`). Per questo, con
   frequenza 400 kHz, `i2c scan` riconferma ogni indirizzo trovato con `i2c_bus_probe_at_freq()` (device
   temporaneo a 400 kHz, solo indirizzo + W, nessun dato all'SCD41): se non risponde a 400 kHz la scan dà `ERR 10`.
   Senza questo passo la scan a 400 kHz non proverebbe nulla.

## Timeout di probe: 30 ms, non 10 (trovato in T6)

Con `xfer_timeout_ms = 10` circa l'85% delle scan falliva (`ERR 10`, log `i2c.master: probe device timeout`) su un
indirizzo **casuale**, anche non presente e anche prima di `0x62`: 6/40 riuscite con pull-up interne, 15/40 senza,
20/20 con 100 ms. Causa: `CONFIG_FREERTOS_HZ=100` (tick di 10 ms), quindi 10 ms = 1 tick e l'attesa può scadere dopo
0…10 ms. Con 30 ms (3 tick): 60/60 scan riuscite, poi 20/20 nel test finale. Regola: nei timeout dei driver I2C usare
almeno 3 tick (30 ms con questa configurazione). Una probe con NACK richiede ~0,17 ms: la scan completa dura 19 ms.

## Comandi CLI

| Comando | Risposta |
| :--- | :--- |
| `i2c scan` | `addr=0x..` per ogni dispositivo (ordine crescente), `count=<n>`, `elapsed_ms=<t>`, `OK` |
| `i2c freq <hz>` | `freq=<hz>`, `OK`; ammessi 100000 e 400000, altri → `ERR 2 invalid_arguments` |
| `i2c` con altri argomenti | `ERR 2 invalid_arguments` |

Errore del bus (timeout o altro) → `ERR 10 i2c_error`, con il bus riportato a riposo. La scansione si ferma al primo
errore e comunque oltre 1500 ms (limite della spec: 2 s). Il log `# W ... scan fallita: <codice> su 0x..` dice dove.

## Risultati con l'SCD41 cablato (2026-12-03)

`python -P tools/hil/t6_check.py --port COM58` → `RISULTATO: PASS (13/13)`:

| Prova | Esito | elapsed_ms (firmware) | host (ms) |
| :--- | :--- | :--- | :--- |
| 20 scan a 100 kHz | 20/20 trovano solo `0x62` | 19…19 | 20…30 |
| `i2c freq 400000` | `freq=400000`, `OK` | | |
| 20 scan a 400 kHz (probe a 100 kHz + riconferma a 400 kHz) | **20/20** trovano solo `0x62` | 19…20 | 20…30 |
| `i2c freq 100000`, 1 scan | `0x62` | 19 | 29 |
| `i2c freq 12345`, `i2c foo`, `i2c`, ... | `ERR 2` | | |

A 400 kHz con le pull-up da 10 kΩ **non ci sono errori** nelle 20 scan, con il cablaggio attuale. È una prova di solo
indirizzo (9 bit): non dimostra la tenuta con trasferimenti lunghi; senza oscilloscopio il tempo di salita non è
misurato. Il default resta 100 kHz.

## Vedi anche

[CLI](cli-protocollo.md), [Struttura del progetto](struttura-progetto.md), [Cablaggio](../hardware/cablaggio-scd41.md),
[Esiti dei test](../tests/000-ambiente-e-board.md).
