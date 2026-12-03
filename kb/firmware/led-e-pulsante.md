---
titolo: LED di stato e pulsante BOOT (componente ui)
tag: [firmware, ui, led, pulsante, spec-002]
fonti: [../specs/002-nodo-base/design.md, ../decisions/0005-calibrazione-e-reset.md, ../../firmware/components/ui/button_logic.c, ../../firmware/components/ui/led_pattern.c, ../../firmware/components/ui/ui.c, tests/002-nodo-base.md]
aggiornato: 2026-12-03
stato: bozza
---

# LED di stato e pulsante BOOT

T4 della [spec 002](../../specs/002-nodo-base/design.md), REQ-002-13 e REQ-002-14. Componente `ui`: un task da 20 ms
(priorità 4, stack 3072) legge il pulsante e pilota il LED. La logica è pura e testata sul PC; la prova con il
pulsante e con il LED reali è in T7 (fase B, con l'utente).

| File | Contenuto | Sul PC |
| :--- | :--- | :-: |
| `button_logic.c/.h` | debounce e temporizzazione: eventi `WAIT_RESET`, `CANCELLED`, `RESET` | sì |
| `led_pattern.c/.h` | livello del LED dato `t_ms` e condizione (priorità e pattern) | sì |
| `ui.c/.h` | task, `board_button_init`, `board_led_init/set`, reset della configurazione, `ui_set_state` | no |

## Pulsante (GPIO0, attivo basso, pull-up interno)

Ogni 20 ms `btn_logic_update(premuto, t_ms)`. Una variazione è accettata dopo **3 letture uguali consecutive** (60 ms):
un rimbalzo di 1–2 letture, all'inizio o alla fine, non cambia lo stato. La durata è misurata fra le due variazioni
accettate.

| Durata | Evento (log) | Effetto |
| :--- | :--- | :--- |
| < 5 s | nessuno | ignorata |
| a 5 s (ancora premuto) | `pulsante: attesa reset` | il LED lampeggia a 10 Hz |
| rilascio fra 5 e 15 s | `pulsante: reset config` | `config_reset_and_reboot()`: cancella il namespace NVS, evento `config: reset, riavvio`, riavvio dopo 200 ms in `UNPROVISIONED` |
| a 15 s (ancora premuto) | `pulsante: annullato` | il LED torna normale; il rilascio successivo non fa nulla |

La stessa funzione è usata da `config reset --confirm` (CLI). Non si cancellano EEPROM del sensore, firmware, core dump.

## LED (GPIO15, attivo alto)

Condizioni in ordine di priorità; il pattern dipende solo da `t_ms` modulo il periodo.

| Condizione | Pattern (`led_pattern.c`) |
| :--- | :--- |
| reset in attesa (BOOT ≥ 5 s) | 10 Hz (50 ms acceso, 50 spento) |
| sensore in fault (`measure_sensor_state`) | 3 lampi da 100 ms (a 0, 250, 500 ms) ogni 2 s |
| `UNPROVISIONED` | 2 lampi da 100 ms (a 0 e 250 ms) ogni 2 s |
| `WIFI_CONNECTING` | 1 Hz, 500 ms acceso / 500 spento |
| `RUNNING` | spento, lampo di 50 ms ogni 10 s |
| `INIT` | spento |

Lo stato del nodo arriva da `main` con `ui_set_state()` a ogni transizione ([macchina a stati](macchina-a-stati.md)).

## Test sul PC

`test_netmgr_ui.c`: pulsante (< 5 s ignorato, 5 s con attesa e reset al rilascio, 14 s, > 15 s annullato e rilascio
senza effetto, nuova pressione dopo l'annullamento, rimbalzi all'inizio e alla fine, disturbo di 2 letture, glitch a
metà pressione) e LED (conteggio dei lampi e dei tempi per ogni pattern, priorità reset > fault > stato, periodicità).
Dettagli e numeri: [test unitari](test-unitari.md).

## Vedi anche

- [Sicurezza](sicurezza.md) (reset della configurazione)
- [ADR-0005](../decisions/0005-calibrazione-e-reset.md)
- [Macchina a stati](macchina-a-stati.md)
