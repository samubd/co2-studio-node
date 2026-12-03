# 001 — Bring-up del sensore SCD41: design

**Stato:** approvata (2026-12-03). **Requisiti:** [requirements.md](requirements.md).
**Si appoggia a:** spec [000](../000-ambiente-e-board/design.md) (CLI, bus I2C, script HIL), [ADR-0002](../../kb/decisions/0002-framework-esp-idf-nativo.md).

## Decisioni

| ID | Decisione | Motivo |
| :--- | :--- | :--- |
| D1 | **Libreria nostra `scd41`** (componente IDF `firmware/components/scd41/`) con API completa e documentata, single shot escluso dalla v1. Base sul driver ufficiale confermata dall'utente (2026-12-03). Usa al suo interno il driver di basso livello **`embedded-i2c-scd4x` v1.2.0** di Sensirion (BSD-3-Clause, copiato con LICENSE e file `VERSION`) per protocollo e CRC-8. | La libreria aggiunge ciò che il driver non fa: stato del sensore, scarto della prima lettura, sequenza FRC, attese, statistiche, errori `esp_err_t`. Il protocollo resta quello verificato da Sensirion. |
| D2 | HAL nostro `sensirion_i2c_hal.c` sul driver `driver/i2c_master.h`, appoggiato al componente `i2c_bus` della spec 000. **Conta** transazioni, NACK, timeout ed errori CRC. | Le statistiche servono a REQ-001-02 e REQ-001-03. |

## API della libreria `scd41` (bozza)

```c
esp_err_t scd41_init(const scd41_config_t *cfg, scd41_handle_t *out); // stop + attesa, stato = idle
esp_err_t scd41_get_serial(scd41_handle_t h, uint64_t *serial);
esp_err_t scd41_get_variant(scd41_handle_t h, uint16_t *variant);
esp_err_t scd41_self_test(scd41_handle_t h, uint16_t *result);         // ~10 s
esp_err_t scd41_start(scd41_handle_t h, scd41_mode_t mode);            // SCD41_MODE_PERIODIC / _LOW_POWER
esp_err_t scd41_stop(scd41_handle_t h);
esp_err_t scd41_data_ready(scd41_handle_t h, bool *ready);
esp_err_t scd41_read(scd41_handle_t h, scd41_measurement_t *m);        // m->discarded = prima lettura dopo start
esp_err_t scd41_set_temperature_offset(scd41_handle_t h, float celsius);  // + get
esp_err_t scd41_set_altitude(scd41_handle_t h, uint16_t meters);          // + get
esp_err_t scd41_set_ambient_pressure(scd41_handle_t h, uint32_t pascal);  // + get, anche in misura
esp_err_t scd41_set_asc_enabled(scd41_handle_t h, bool enabled);          // + get
esp_err_t scd41_set_asc_target(scd41_handle_t h, uint16_t ppm);           // + get; ESP_ERR_NOT_SUPPORTED se NACK
esp_err_t scd41_set_asc_periods(scd41_handle_t h, uint16_t initial_h, uint16_t standard_h); // + get
esp_err_t scd41_forced_recalibration(scd41_handle_t h, uint16_t target_ppm, int16_t *correction_ppm);
esp_err_t scd41_persist_settings(scd41_handle_t h);
esp_err_t scd41_reinit(scd41_handle_t h);
esp_err_t scd41_factory_reset(scd41_handle_t h);
esp_err_t scd41_power_down(scd41_handle_t h);
esp_err_t scd41_wake_up(scd41_handle_t h);                                // ACK ignorato, verifica col seriale
void      scd41_get_stats(scd41_handle_t h, scd41_stats_t *stats);
```

I comandi ammessi solo in idle restituiscono `ESP_ERR_INVALID_STATE` se il sensore è in misura. La documentazione
completa dell'API va in `kb/scd41/libreria-scd41.md`.
| D3 | Comandi CLI `scd ...`: uno per ogni comando del sensore, con le attese del datasheet già dentro il driver. | Il test procede un comando alla volta e si automatizza. |
| D4 | Comandi che scrivono la EEPROM (`persist`, `factory-reset`) solo con l'argomento `--confirm`. `persist` è anche bloccato dopo il primo uso, fino al riavvio. | Protegge i cicli EEPROM (~2000) da errori di script. |
| D5 | Test guidato da `tools/hil/hil_001.py`, a **fasi**: prima i test non distruttivi, poi il test lungo di alimentazione, infine quelli che scrivono la EEPROM. Ogni fase si può lanciare da sola. | Si può ripetere una fase senza consumare EEPROM. |

## Comandi CLI

| Comando | Comando SCD41 | Dati restituiti |
| :--- | :--- | :--- |
| `scd stop` | stop_periodic_measurement (+500 ms) | — |
| `scd serial` | get_serial_number | `serial=0x<12 hex>` |
| `scd variant` | get_sensor_variant | `variant=<valore>` |
| `scd selftest` | perform_self_test (~10 s) | `result=0x<4 hex>` |
| `scd start periodic` / `scd start lowpower` | start_(low_power_)periodic_measurement | — |
| `scd ready` | get_data_ready_status | `ready=0/1` |
| `scd read` | read_measurement | `co2_ppm`, `temp_c`, `rh_pct` |
| `scd watch <n>` | ready + read in ciclo | per ogni lettura: `t_ms`, `co2_ppm`, `temp_c`, `rh_pct`; la prima è segnata `discarded=1` |
| `scd get <param>` / `scd set <param> <valore>` | get/set di `temp_offset`, `altitude`, `asc_enabled`, `asc_target`, `asc_initial_period`, `asc_standard_period` | `<param>=<valore>` |
| `scd pressure` / `scd pressure <hPa>` | get/set_ambient_pressure (anche durante la misura) | `pressure_hpa=<valore>` |
| `scd powerdown` / `scd wakeup` | power_down / wake_up (+30 ms, ACK ignorato) | — |
| `scd reinit` | reinit (+30 ms) | — |
| `scd persist --confirm` | persist_settings (+800 ms) | — |
| `scd frc <ppm>` | perform_forced_recalibration (+400 ms) | `correction_ppm=<valore>` oppure `ERR` se `0xFFFF` |
| `scd factory-reset --confirm` | perform_factory_reset (+1200 ms) | — |
| `scd stats` / `scd stats reset` | — | `transactions`, `nack`, `timeout`, `crc_errors` |

Errori del sensore: `ERR 11 <msg>` (NACK/timeout: `nack`, `timeout`), `ERR 12 crc`, `ERR 13 <msg>` (altri errori, es. `frc_failed`, `bus_error`), `ERR 14 <msg>` (comando non ammesso nello stato: `not_idle`, `not_measuring`, `persist_locked`), `ERR 15 not_supported` (ASC target con NACK). Argomenti errati o `--confirm` mancante: `ERR 2`. Aggiunto `scd state` (`state=idle|periodic|low_power|power_down`); `watch` stampa più coppie `chiave=valore` per riga. Dettagli: [comandi scd](../../kb/firmware/cli-comandi-scd.md).

## Fasi del test (`hil_001.py`)

| Fase | Contenuto | Requisiti | Durata | Intervento dell'utente |
| :--- | :--- | :--- | :--- | :--- |
| A — base | scan a 100 e 400 kHz; 50 letture del seriale con 0 errori; seriale valido; self test | 01, 02, 04, 05 | ~1 min | — |
| B — misure | periodic 10 letture; prova del respiro; low power 5 letture | 06–08 | ~10 min | **Sì:** espirare verso il sensore quando richiesto |
| C — configurazione | set/get in RAM; supporto ASC target (Q-06); pressione durante la misura; power down/wake up; reinit | 11–14, 19 | ~1 min | — |
| D — alimentazione | 30 min di misura periodica a 5 s; 0 errori; `reset_reason` ≠ brown-out | 03 | 30 min | — |
| E — EEPROM | persist (una volta) + power cycle; FRC dopo 3 min di misura; Q-13; factory reset finale | 15, 16, 17 | ~13 min | **Sì:** scollegare e ricollegare la USB; stare lontano dal sensore |

Il report va in `kb/tests/001-hil-report-<data>.md` con l'esito per requisito; il Go/No-Go (REQ-001-18) si decide alla fine.

## Fase E: sequenza e Q-13

Q-13 (la correzione della FRC sopravvive a un power cycle senza `persist`?) non è chiarita dal datasheet
([domande aperte](../../kb/domande-aperte.md)). Sequenza della fase E (`--phases E --interactive --confirm-eeprom`,
sola):

1. `set altitude 100` → `persist --confirm` (**unico** persist) → `reinit` → `altitude` = 100 (REQ-001-15).
2. Misura periodic 4 min; M0 = media dell'ultimo minuto. Il persist viene **prima** della FRC, così non salva anche la
   correzione.
3. `stop` → `frc <M0 − 200>` (+200 se il target scenderebbe sotto 400; il CLI accetta 400–2000 ppm) → misura 2 min,
   M1 ≈ M0 − 200 (REQ-001-16).
4. Power cycle USB (utente) → `reset_reason=poweron`, `altitude` = 100 (REQ-001-15) → misura 2 min, M2.
5. Q-13: M2 vicino a M1 (meno di 100 ppm e più vicino che a M0) → correzione **persistente**; vicino a M0 →
   **volatile**; altrimenti non conclusivo.
6. `factory-reset --confirm` (ultimo comando di scrittura) → parametri di fabbrica → misura 2 min (sola lettura),
   M3 ≈ M0: la correzione della FRC è cancellata (REQ-001-17).

Il riferimento della FRC è volutamente falso (±200 ppm): il factory reset lo cancella. Δ = 200 ppm tiene la
classificazione al riparo dalla deriva della stanza (decine di ppm in pochi minuti con una persona presente).

## Rischi

| Rischio | Mitigazione |
| :--- | :--- |
| `persist` o `factory-reset` lanciati per errore | `--confirm` obbligatorio e blocco dopo il primo uso (D4). |
| Calore della board che falsa T e RH | Sensore lontano dalla board ([meccanica](../../kb/hardware/meccanica-e-posizionamento.md)); nel bring-up si valuta solo la plausibilità. |
| Picchi di corrente sul 3V3 della board | Fase D; piano B in [alimentazione](../../kb/hardware/alimentazione.md). |
