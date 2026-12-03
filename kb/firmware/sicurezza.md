---
titolo: Firmware — sicurezza
tag: [firmware, sicurezza, ota, nvs]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.5, raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.6, decisions/0003-configurazione-v1-senza-web-ui.md, decisions/0005-calibrazione-e-reset.md, decisions/0006-topic-retained.md, led-e-pulsante.md, ../../firmware/components/ui/button_logic.c, tests/002-nodo-base.md]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — sicurezza

Le regole valide in v1 seguono [ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md).

## Credenziali

- Salvate in NVS.
- Si impostano **solo via USB** ([provisioning](provisioning-usb.md)); non si cambiano via MQTT.
- `config get` le mostra mascherate (`***`) e `<base_topic>/config` non contiene segreti
  ([MQTT configurazione](mqtt-configurazione.md)).
- **Limite noto:** la NVS non è cifrata in v1 (flash encryption non prevista). Chi ha accesso fisico alla
  board può leggere le credenziali.

## HTTP Basic Auth

Non applicabile in v1: non c'è Web UI né API REST (rimandate alla v2).

## Aggiornamento OTA

Via topic `cmd/ota` con payload `{"url": "..."}` ([MQTT comandi](mqtt-comandi.md)), con `esp_https_ota`.
**Rollback automatico** se il nuovo firmware non conferma di funzionare (connessione MQTT riuscita). Il
flash via USB resta sempre possibile. Lo stack prevede supporto OTA dual-partition
([stack tecnologico](stack-tecnologico.md)).

> **Delta S2 mini:** da valutare, vedi [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Factory reset NVS

Solo con il pulsante o via USB (`config reset --confirm`); non via MQTT
([ADR-0005](../decisions/0005-calibrazione-e-reset.md)). Pulsante BOOT (GPIO0), premuto **a scheda accesa**:

| Pressione | Effetto |
| :--- | :--- |
| < 5 s | ignorata in v1 |
| ≥ 5 s | il LED lampeggia veloce: "rilascia per resettare" |
| rilascio fra 5 e 15 s | cancella il namespace di configurazione in NVS (Wi-Fi, MQTT, parametri del sensore); se connesso, cancella i propri topic retained ([ADR-0006](../decisions/0006-topic-retained.md): `status` e discovery HA); riavvio in `UNPROVISIONED` |
| > 15 s | annullato (pressione accidentale), il LED torna normale |

Non si cancellano: EEPROM del sensore, firmware, core dump. Tenendo premuto BOOT mentre si collega la USB
la board entra in download mode: è il comportamento dell'hardware (GPIO0 è un pin di strapping), non del
firmware.

Note di implementazione (dal bring-up, spec 000 T5):

- GPIO0 sulla S2 mini non ha un pull-up efficace: il firmware abilita quello interno (`board_button_init()`).
- Serve un **debounce**: lettura periodica (es. ogni 10–20 ms) e cambio di stato solo dopo alcune letture
  uguali consecutive, così un rimbalzo all'inizio o alla fine della pressione non falsa il conteggio dei secondi.

**Implementazione (spec 002 T4):** componente `ui` ([LED e pulsante](led-e-pulsante.md)). Debounce su 3 letture a 20 ms
(60 ms), durate misurate fra le due variazioni accettate. Eventi nel log: `pulsante: attesa reset` (a 5 s),
`pulsante: reset config` (rilascio fra 5 e 15 s, poi `config_reset_and_reboot()`: cancella il namespace NVS e riavvia
dopo 200 ms), `pulsante: annullato` (a 15 s). Logica pura con 9 test sul PC; la prova con il pulsante vero è in T7.
La cancellazione dei topic retained ([ADR-0006](../decisions/0006-topic-retained.md)) arriva con MQTT (spec 003).

Distinto dal [factory reset del sensore](../scd41/eeprom-e-persistenza.md) (`cmd/sensor_factory_reset`),
che agisce sull'SCD41.

## Fonti

- Specifica §4.5, §4.6; [ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md).

## Vedi anche

- [Provisioning via USB](provisioning-usb.md)
- [MQTT configurazione](mqtt-configurazione.md)
- [MQTT comandi](mqtt-comandi.md)
- [Stack tecnologico](stack-tecnologico.md)
- [Wi-Fi e provisioning](wifi-e-provisioning.md)
