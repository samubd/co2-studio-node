---
titolo: Firmware — principi architetturali
tag: [firmware, architettura]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §1, decisions/0003-configurazione-v1-senza-web-ui.md]
aggiornato: 2026-12-03
stato: bozza
---

# Firmware — principi architetturali

Obiettivo: un nodo IoT per il monitoraggio continuo di CO₂, temperatura e umidità relativa in uno studio.

## Puro trasduttore

Il dispositivo pubblica sulla LAN, via MQTT, **solo** i dati nativi del sensore e la diagnostica minima
di rete e sistema ([telemetria MQTT](mqtt-telemetria.md)).

## Nessuna logica decisionale a bordo

Soglie, isteresi e automazioni (per esempio l'attivazione del ricambio d'aria) sono demandate al
supervisore esterno, che aggrega i dati di tutti i sensori dello studio.

## Gestione locale

La specifica prevede una pagina web di management 100% locale e senza dipendenze esterne, per
configurazione di rete, parametri MQTT, calibrazione del sensore e manutenzione (OTA). Dettagli in
[Web UI](web-ui.md) e [API REST](api-rest.md), **rimandate alla v2**.

**In v1** ([ADR-0003](../decisions/0003-configurazione-v1-senza-web-ui.md)) la gestione locale avviene via:

- USB: provisioning e diagnostica ([provisioning via USB](provisioning-usb.md));
- MQTT: parametri del sensore e azioni ([configurazione](mqtt-configurazione.md), [comandi](mqtt-comandi.md)).

## Vedi anche

- [Stack tecnologico](stack-tecnologico.md)
- [Macchina a stati](macchina-a-stati.md)
- [Provisioning via USB](provisioning-usb.md)
- [MQTT configurazione](mqtt-configurazione.md)
- [Web UI (rimandata alla v2)](web-ui.md)
- [Panoramica SCD41](../scd41/panoramica.md)
