---
titolo: Meccanica e posizionamento
tag: [hardware, meccanica]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §2.5]
aggiornato: 2026-12-03
stato: bozza
---

# Meccanica e posizionamento

## Disaccoppiamento termico

Separare fisicamente l'SCD41 dalla MCU, con una di queste soluzioni:

- camera separata con feritoie di aerazione;
- breve cavo I2C, con il sensore posizionato in basso rispetto alla MCU.

La spec cita l'ESP32-S3; vale per la MCU del progetto (S2 mini). Il calore dell'elettronica influisce su
T e RH: vedi [compensazione](../scd41/compensazione-temperatura-e-pressione.md).

## Posizionamento

- lontano da bocchette di ventilazione e finestre dirette;
- ad almeno 1–1,5 m dalla scrivania, per evitare letture falsate dal respiro diretto.

I tempi di risposta dipendono dal design meccanico del contenitore
([specifiche metrologiche](../scd41/specifiche-metrologiche.md)).

> **Delta S2 mini:** da valutare, vedi [ADR-0001](../decisions/0001-target-wemos-s2-mini.md).

## Vedi anche

- [Cablaggio SCD41](cablaggio-scd41.md)
- [Specifiche metrologiche](../scd41/specifiche-metrologiche.md)
- [Compensazione temperatura e pressione](../scd41/compensazione-temperatura-e-pressione.md)
