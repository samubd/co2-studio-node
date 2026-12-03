---
titolo: Firmware — logging
tag: [firmware, logging, evlog]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.6, decisions/0003-configurazione-v1-senza-web-ui.md, ../specs/002-nodo-base/design.md, ../../firmware/components/evlog/evlog_ring.c, ../../firmware/components/evlog/evlog.c, tests/002-nodo-base.md]
aggiornato: 2026-12-03
stato: verificato
---

# Firmware — logging

- Ring buffer in RAM con gli **ultimi 50 eventi**, ciascuno con timestamp.
- **In v1** si legge via USB con il comando CLI `log` ([ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)).
  Niente `/api/logs` e niente pubblicazione su MQTT.
- La specifica prevedeva l'accesso via `/api/logs` ([API REST](api-rest.md)) e Web UI, rimandati alla v2.
- Essendo in RAM, il buffer non sopravvive a un riavvio (conseguenza del tipo di memoria; la specifica
  non prevede persistenza): dopo un riavvio il primo evento è `boot reset_reason=<nome>`.
- Il timestamp è l'**uptime** in millisecondi (`esp_timer_get_time()/1000`).

## Componente `evlog` (T1 della spec 002)

| File | Contenuto | Sul PC |
| :--- | :--- | :-: |
| `evlog_ring.c/.h` | `evlog_ring_t`: 50 voci `{t_ms, text[61]}`, `push` (sovrascrive la più vecchia), `count`, `get(i)` dalla più vecchia | sì |
| `evlog.c` | mutex, `evlog_init()`, `evlog_add(fmt, ...)`: printf troncato a 60 caratteri, `\n` → spazio, copia su `ESP_LOGI` | no |
| `evlog_cli.c` | comando `log` | no |

`evlog_add()` si può chiamare anche prima di `evlog_init()` (il ring è a zero e senza mutex vale come vuoto): il mutex
si crea in `init`. **Non passare segreti** (password, token): il log è leggibile da chiunque abbia la console.

## CLI

| Comando | Risposta |
| :--- | :--- |
| `log` | una riga per evento dalla più vecchia, `t_ms=<n> msg=<testo>`, poi `OK` |
| `log clear` | svuota il ring, `OK` |

Eventi già emessi (T1): `boot reset_reason=<nome>`, `config: salvati <gruppi>`, `config: reset, riavvio`,
`config: default (<motivo>)`. T3 ([misura](misura.md)): `sensore: recupero`, `sensore: fault`, `sensore: ok`,
`sensore: asc_target non supportato`, `sensore: factory reset ok|fallito`, `media: periodo vuoto`, `frc: correzione <n>`,
`frc: fallita`, `misura: coda piena`, `debug: wdt`. Gli altri (stati, Wi-Fi, …) arrivano con T4
([requisiti](../../specs/002-nodo-base/requirements.md), REQ-002-12).

## Vedi anche

- [Configurazione in NVS](configurazione-nvs.md)
- [Provisioning via USB](provisioning-usb.md)
- [API REST (rimandata alla v2)](api-rest.md)
- [Resilienza](resilienza.md)
