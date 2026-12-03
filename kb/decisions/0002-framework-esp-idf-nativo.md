---
titolo: ADR-0002 — Framework firmware ESP-IDF nativo
tag: [decisione, firmware, esp-idf, toolchain]
fonti: [raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md §4.1, https://github.com/platformio/platform-espressif32/releases, https://github.com/Sensirion/embedded-i2c-scd4x]
aggiornato: 2026-12-03
stato: bozza
---

# ADR-0002 — Framework firmware: ESP-IDF nativo

- **Stato della decisione:** accettata (scelta dell'utente, 2026-12-03).
- **Sostituisce:** la proposta iniziale "PlatformIO + Arduino" del design della spec 000.

## Contesto

La specifica (§4.1) ammette C/C++ con ESP-IDF nativo oppure Arduino tramite PlatformIO, e motiva la scelta del
C/C++ con: memoria deterministica per il 24/7, watchdog dei task (TWDT), OTA a doppia partizione e libreria
Sensirion ufficiale. In entrambi i casi sotto c'è FreeRTOS: il core Arduino-ESP32 è uno strato sopra ESP-IDF.
La scelta riguarda quanto controllo si ha sulla configurazione e quanti intermediari ci sono nella toolchain.

## Confronto

| Aspetto | PlatformIO + Arduino | ESP-IDF nativo |
| :--- | :--- | :--- |
| Toolchain | Tre attori (PlatformIO, core Arduino di Espressif, fork pioarduino). La piattaforma ufficiale è rimasta al core 2.0.17 per oltre due anni, fino alla 8.0.0 (2026-10-19). | Un solo fornitore, con periodi di supporto dichiarati. |
| Configurazione | Core precompilato con configurazione fissa (TWDT, lwIP, buffer Wi-Fi, core dump). | `menuconfig` completo, versionato in `sdkconfig.defaults`. |
| RAM / flash | Più strati, binari più grandi. | Solo ciò che serve: importante su S2 (320 KB, forse senza PSRAM) con due partizioni OTA in 4 MB. |
| Componenti del progetto | Disponibili, ma MQTT con QoS 1 e LWT richiede librerie di terzi o esp-mqtt chiamato da Arduino. | Tutti inclusi: Wi-Fi, server HTTP, esp-mqtt (LWT, QoS 1, riconnessione), mDNS, NVS, OTA, TWDT, `esp_console`. |
| Driver SCD41 | Libreria Arduino Sensirion. | Driver C ufficiale Sensirion + HAL I2C nostro (~50 righe). |
| Diagnosi 24/7 | Decoder delle eccezioni. | Core dump in flash, backtrace decodificati, heap tracing. |
| Velocità di sviluppo | Più rapida, molti esempi. | Più verboso; pesa meno con lo sviluppo delegato agli agenti. |
| Test | Ambiente `native` sul PC. | Unity sulla board, pytest-embedded; test sul PC con target `linux` solo su Linux/macOS. |
| Installazione / build | Un solo eseguibile; prima build veloce. | Installer Espressif (1–3 GB); prima build lenta; ambiente da attivare (risolto con uno script wrapper). |

Scartata anche la terza via, PlatformIO con framework ESP-IDF: supporto IDF in ritardo e due strati di tooling
da tenere allineati.

## Decisione

Firmware in **C con ESP-IDF nativo** (`idf.py`, CMake). Versione di IDF bloccata, scelta nel task T1 della
spec 000 in base alle date di fine supporto (linea 5.5 oppure 6.x). Driver del sensore: **`embedded-i2c-scd4x`
v1.2.0** (BSD-3-Clause) incluso come componente, con HAL sul driver `i2c_master`.

## Conseguenze

- Spec 000 rivista: installazione ESP-IDF al posto di PlatformIO; niente MinGW; CLI basata su `esp_console`.
- `sdkconfig.defaults` e tabella partizioni versionati nel repo.
- Script wrapper (`tools/idf.ps1`, `tools/flash.ps1`): agenti e utente lanciano build, test e flash da un terminale Windows.
- La pagina [libreria Arduino](../scd41/libreria-arduino.md) resta solo come riferimento.
- **Toolchain ibrida (aggiunta 2026-12-03):** l'utente ha WSL2 (Ubuntu 24.04). ESP-IDF si installa **in WSL**:
  build più veloci e test sul PC con il target `linux` di IDF. Flash e test su hardware restano **su Windows**
  (`esptool` + `pyserial`): così non serve il passthrough USB (`usbipd`), scomodo con la USB nativa dell'S2 che si
  ricollega a ogni reset.

## Vedi anche

- [ADR-0001 — Target Wemos S2 mini](0001-target-wemos-s2-mini.md)
- [Stack tecnologico](../firmware/stack-tecnologico.md)
- [Spec 000 — design](../../specs/000-ambiente-e-board/design.md)
