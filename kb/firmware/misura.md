---
titolo: Misura — task, media, FRC, recupero I2C e watchdog
tag: [firmware, misura, sensore, frc, watchdog, spec-002]
fonti: [../specs/002-nodo-base/design.md, ../specs/002-nodo-base/requirements.md, ../../firmware/components/measure/measure.c, ../../firmware/components/measure/measure_avg.c, ../../firmware/components/measure/measure_logic.c, ../../firmware/components/measure/measure_cli.c, tests/002-nodo-base.md]
aggiornato: 2026-12-03
stato: verificato
---

# Misura (componente `measure`)

T3 della [spec 002](../../specs/002-nodo-base/design.md), REQ-002-06…11. Il task `measure` (priorità 6, stack 4096) è
l'**unico proprietario dell'SCD41** (D2): la [libreria](../scd41/libreria-scd41.md) non è thread-safe, quindi CLI e
(in futuro) MQTT passano da una coda di comandi e leggono uno snapshot protetto da mutex.

| File | Contenuto | Sul PC |
| :--- | :--- | :-: |
| `measure_avg.c/.h` | accumulatore del periodo: `reset`, `add` (scarta le letture `discarded`), `due`, `close` | sì |
| `measure_logic.c/.h` | decisioni pure: errori consecutivi → recupero, attesa FRC, cadenza di poll, ritentativo, errori simulati | sì |
| `measure.c/.h` | task, coda, snapshot, FRC, recupero, TWDT | no |
| `measure_cli.c` | `sensor`, `sensor frc`, `sensor factory_reset --confirm`, `telemetry`, `debug` | no |
| `Kconfig` | `CONFIG_NODE_DEBUG_CMDS` (default `y`) | |

## Avvio e ciclo

All'avvio e dopo ogni recupero: `scd41_init` (stop) → `scd41_reinit` → parametri della NVS **in RAM** (offset,
altitudine, ASC on/off, target, periodi; se il target dà `ESP_ERR_NOT_SUPPORTED` si registra e si prosegue) →
`scd41_start` nella modalità configurata. **Mai** `persist_settings`. Poi ogni ~1 s (`MEASURE_POLL_MS`):
`data_ready`, `read`, lettura `discarded` ignorata, snapshot, accumulo nella media. La coda comandi fa da attesa
(`xQueueReceive` con timeout), quindi un comando non aspetta più di un secondo. Stato del sensore: `starting` fino
alla prima lettura valida, poi `ok`; `fault` se la (re)inizializzazione fallisce.

## Media del periodo

Chiusura **a tempo**: ogni `publish_interval_s` dall'inizio del periodo (`now_ms` è un parametro: i test non
aspettano). Il periodo successivo inizia allineato (`start += n·intervallo`), quindi un ritardo di poll non fa
scivolare la cadenza e un salto di tempo produce una sola chiusura. Periodo senza campioni → evento
`media: periodo vuoto` e nessuna media (le callback non partono). Il periodo si azzera a ogni `start` della misura:
cambio di configurazione, FRC, recupero, riavvio. Callback (fino a 4) con `measure_register_avg_cb`, chiamate dal
task a ogni media valida; `measure_get_last_avg` dà l'ultima.

## Coda comandi

Callback di `config` (`CFG_GROUP_SENSOR` o `CFG_GROUP_TELEMETRY`) → `CMD_REAPPLY` (stop, parametri, start, periodo
azzerato; ignorato in fault, il tentativo successivo rilegge la configurazione). Le funzioni bloccanti (`measure_frc`,
`measure_set_pressure`, `measure_sensor_factory_reset`) inviano la richiesta e attendono l'esito con timeout; una
risposta tardiva non arriva al chiamante successivo (numero di sequenza). La pressione (hPa, 700–1200) è ricordata e
riapplicata dopo ogni reinizializzazione.

## FRC e Q-01 (D5)

La FRC va eseguita con la misura attiva da **≥ 180 s nella modalità corrente** (in low power sono 6 letture). Se la
misura è attiva da meno, il task **continua a misurare** (e a nutrire il watchdog) finché `running_s` raggiunge 180,
poi `stop` (500 ms) → `scd41_forced_recalibration` → `start` → periodo azzerato, evento `frc: correzione <n>`.
Nessun `persist_settings` (Q-13: la correzione è già persistente). Una sola FRC in attesa alla volta
(`ERR 16 frc_busy`); se il sensore va in fault mentre aspetta, risposta `ERR 14`. Un cambio di configurazione durante
l'attesa riavvia la misura e quindi il conteggio dei 180 s. **Q-01 chiusa.** Per la FRC via MQTT (spec 003) basterà
chiamare `measure_frc`.

## Recupero I2C (REQ-002-10)

Tre errori consecutivi di `data_ready`/`read` (qualsiasi errore: NACK, timeout, CRC, fail; `data_ready` senza dato
pronto non è un errore) → evento `sensore: recupero`, contatore `recoveries`, `i2c_bus_recover()`, reinizializzazione
completa come all'avvio. Se fallisce: stato `fault`, evento `sensore: fault`, nuovo tentativo ogni 60 s
(`i2c_bus_recover` + reinizializzazione); al successo evento `sensore: ok`. **Nessun riavvio della MCU.** Il contatore
`consecutive_errors` è nello snapshot.

## Watchdog (REQ-002-11)

Il task si iscrive al TWDT (`esp_task_wdt_add`) e lo nutre a ogni giro (≤ 1 s). `sdkconfig.defaults` del nodo:
`CONFIG_ESP_TASK_WDT_TIMEOUT_S=30`, `CONFIG_ESP_TASK_WDT_PANIC=y` (verificato nello `sdkconfig` generato: anche
`CONFIG_TASK_WDT_*`). Nessuna operazione del task supera ~2 s (factory reset 1,2 s, FRC ~1 s). Al timeout panico e
riavvio con `reset_reason=task_wdt`. Dettagli sul recupero e sul TWDT: [resilienza](resilienza.md).

## Comandi di debug (D7)

Con `CONFIG_NODE_DEBUG_CMDS`: `debug sensor_fail <n>` e `debug wdt`. Gli errori simulati contano **uno slot di poll
(~1 s) alla volta**, in qualunque stato: le prossime `n` letture falliscono come errore di bus e, anche in fault, lo
stesso contatore scende, e la (re)inizializzazione fallisce finché resta > 0. Così `sensor_fail 40` porta in fault
(dopo 3 s) e il sensore torna `ok` al primo tentativo da 60 s dopo l'esaurimento (~63 s). `debug wdt` ferma
l'alimentazione del watchdog (il task continua a misurare).

## Comandi CLI (contratto del design)

| Comando | Risposta |
| :--- | :--- |
| `sensor` | `state=starting\|ok\|fault mode=low_power\|periodic co2_ppm= temp_c= rh_pct= age_ms= running_s=` e `transactions= nack= timeout= crc_errors= recoveries= consecutive_errors=` (statistiche cumulative dal boot). Senza letture: `co2_ppm=0 age_ms=-1` |
| `telemetry` | `valid=0\|1 co2_ppm= temperature_c= humidity_rh= samples= age_s= interval_s= period_samples=` (`valid=0`: `age_s=-1`, valori 0) |
| `sensor frc <ppm>` | bloccante fino a ~3 min: `correction_ppm=<n>` + OK; `ERR 2` (400–2000), `ERR 13 frc_failed`, `ERR 14 sensor_fault`; in più `ERR 15 timeout` (200 s) e `ERR 16 frc_busy` |
| `sensor factory_reset --confirm` | scrive la EEPROM del sensore (`measure_sensor_factory_reset`: stop, factory reset, riapplicazione dei parametri della NVS, evento `sensore: factory reset ok\|fallito`; attesa fino a 15 s): OK; senza `--confirm` `ERR 2 confirm_required` e nulla eseguito; `ERR 14 sensor_fault`, `ERR 15 timeout`, `ERR 17 factory_reset_failed` |
| `debug sensor_fail <n>`, `debug wdt` | OK |

## Test

PC: 15 test in `test_measure.c` ([test unitari](test-unitari.md)). Board: [esiti](../tests/002-nodo-base.md).

## Vedi anche

[Libreria scd41](../scd41/libreria-scd41.md), [FRC](../scd41/forced-recalibration.md), [Resilienza](resilienza.md),
[Logging](logging.md), [Configurazione](configurazione-nvs.md), [Bus I2C](i2c.md).
