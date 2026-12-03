---
titolo: Firmware — logging
tag: [firmware, logging]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.6]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — logging

- Ring buffer in RAM con gli **ultimi 50 eventi**, ciascuno con timestamp.
- Accessibile via `/api/logs` ([API REST](api-rest.md)) e nella [Web UI](web-ui.md) (sezione Sistema e
  sicurezza).
- Essendo in RAM, il buffer non sopravvive a un riavvio (conseguenza del tipo di memoria; la specifica
  non prevede persistenza).
- Origine del timestamp (uptime o orologio): non indicata.

## Vedi anche

- [API REST](api-rest.md)
- [Web UI](web-ui.md)
- [Resilienza](resilienza.md)
