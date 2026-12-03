# 001 — Bring-up del sensore SCD41: design

**Stato:** in attesa di approvazione. **Requisiti:** [requirements.md](requirements.md).
**Si appoggia a:** spec [000](../000-ambiente-e-board/design.md) (CLI, bus I2C, script HIL), [ADR-0002](../../kb/decisions/0002-framework-esp-idf-nativo.md).

## Decisioni

| ID | Decisione | Motivo |
| :--- | :--- | :--- |
| D1 | Driver **`embedded-i2c-scd4x` v1.2.0** di Sensirion (BSD-3-Clause) copiato in `firmware/components/scd4x/` con il suo LICENSE, versione annotata in un file `VERSION`. | Driver ufficiale, CRC-8 su ogni word, copre tutti i comandi ([comandi](../../kb/scd41/comandi.md)). |
| D2 | HAL nostro `sensirion_i2c_hal.c` sul driver `driver/i2c_master.h`, appoggiato al componente `i2c_bus` della spec 000. **Conta** transazioni, NACK, timeout ed errori CRC. | Le statistiche servono a REQ-001-02 e REQ-001-03. |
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
| `scd single` / `scd single rht` | measure_single_shot(_rht_only) + read | `co2_ppm`, `temp_c`, `rh_pct` |
| `scd get <param>` / `scd set <param> <valore>` | get/set di `temp_offset`, `altitude`, `asc_enabled`, `asc_initial_period`, `asc_standard_period` | `<param>=<valore>` |
| `scd pressure` / `scd pressure <hPa>` | get/set_ambient_pressure (anche durante la misura) | `pressure_hpa=<valore>` |
| `scd powerdown` / `scd wakeup` | power_down / wake_up (+30 ms, ACK ignorato) | — |
| `scd reinit` | reinit (+30 ms) | — |
| `scd persist --confirm` | persist_settings (+800 ms) | — |
| `scd frc <ppm>` | perform_forced_recalibration (+400 ms) | `correction_ppm=<valore>` oppure `ERR` se `0xFFFF` |
| `scd factory-reset --confirm` | perform_factory_reset (+1200 ms) | — |
| `scd stats` / `scd stats reset` | — | `transactions`, `nack`, `timeout`, `crc_errors` |

Errori del sensore: `ERR 11 <messaggio>` (NACK/timeout), `ERR 12 crc`, `ERR 13 <codice del driver>`.

## Fasi del test (`hil_001.py`)

| Fase | Contenuto | Requisiti | Durata | Intervento dell'utente |
| :--- | :--- | :--- | :--- | :--- |
| A — base | scan a 100 e 400 kHz; 50 letture del seriale con 0 errori; seriale valido; self test | 01, 02, 04, 05 | ~1 min | — |
| B — misure | periodic 10 letture; prova del respiro; low power 5 letture; single shot; single shot RHT | 06–10 | ~10 min | **Sì:** espirare verso il sensore quando richiesto |
| C — configurazione | set/get in RAM; pressione durante la misura; power down/wake up; reinit | 11–14 | ~1 min | — |
| D — alimentazione | 30 min di misura periodica a 5 s; 0 errori; `reset_reason` ≠ brown-out | 03 | 30 min | — |
| E — EEPROM | persist (una volta) + power cycle; FRC dopo 3 min di misura; factory reset finale | 15, 16, 17 | ~10 min | **Sì:** scollegare e ricollegare la USB; riferimento per la FRC (aria esterna) |

Il report va in `kb/tests/001-hil-report-<data>.md` con l'esito per requisito; il Go/No-Go (REQ-001-18) si decide alla fine.

## Q-13: la correzione FRC sopravvive a un power cycle?

Il datasheet non lo dice esplicitamente (Q-13 in [domande aperte](../../kb/domande-aperte.md)). Verifica indiretta
nella fase E: misura stabile → FRC con un target diverso di +100 ppm dal valore letto → la misura si sposta di
~100 ppm → power cycle senza `persist` → se lo spostamento rimane, la correzione è persistente. Un ulteriore
`factory-reset` a fine fase riporta tutto allo stato di fabbrica.

## Rischi

| Rischio | Mitigazione |
| :--- | :--- |
| `persist` o `factory-reset` lanciati per errore | `--confirm` obbligatorio e blocco dopo il primo uso (D4). |
| Calore della board che falsa T e RH | Sensore lontano dalla board ([meccanica](../../kb/hardware/meccanica-e-posizionamento.md)); nel bring-up si valuta solo la plausibilità. |
| Picchi di corrente sul 3V3 della board | Fase D; piano B in [alimentazione](../../kb/hardware/alimentazione.md). |
