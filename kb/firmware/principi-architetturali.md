---
titolo: Firmware — principi architetturali
tag: [firmware, architettura]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §1]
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

Il dispositivo espone una pagina web di management, 100% locale e senza dipendenze esterne, per:

- configurazione di rete;
- parametri MQTT;
- calibrazione del sensore;
- manutenzione (OTA).

Dettagli in [Web UI](web-ui.md) e [API REST](api-rest.md).

## Vedi anche

- [Stack tecnologico](stack-tecnologico.md)
- [Macchina a stati](macchina-a-stati.md)
- [Web UI](web-ui.md)
- [Panoramica SCD41](../scd41/panoramica.md)
