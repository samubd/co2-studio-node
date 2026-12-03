---
titolo: Firmware — logging
tag: [firmware, logging]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.6, decisions/0003-configurazione-v1-senza-web-ui.md]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — logging

- Ring buffer in RAM con gli **ultimi 50 eventi**, ciascuno con timestamp.
- **In v1** si legge via USB con il comando CLI `log` ([ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)).
  Niente `/api/logs` e niente pubblicazione su MQTT.
- La specifica prevedeva l'accesso via `/api/logs` ([API REST](api-rest.md)) e Web UI, rimandati alla v2.
- Essendo in RAM, il buffer non sopravvive a un riavvio (conseguenza del tipo di memoria; la specifica
  non prevede persistenza).
- Origine del timestamp (uso di uptime o orologio): non indicata.

## Vedi anche

- [Provisioning via USB](provisioning-usb.md)
- [API REST (rimandata alla v2)](api-rest.md)
- [Resilienza](resilienza.md)
