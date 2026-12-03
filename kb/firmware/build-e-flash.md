---
titolo: Build e flash del firmware
tag: [firmware, build, flash, esptool, wsl]
fonti: [tests/000-ambiente-e-board.md, firmware/toolchain.md, https://docs.espressif.com/projects/esptool/en/latest/esp32s2/esptool/basic-options.html]
aggiornato: 2026-12-03
stato: bozza
---

# Build e flash

Comandi da un terminale Windows nella radice del repo. Ambiente: [toolchain](toolchain.md); sorgenti:
[struttura del progetto](struttura-progetto.md).

```powershell
powershell -File tools/idf.ps1 -Project firmware/bringup set-target esp32s2   # solo la prima volta
powershell -File tools/idf.ps1 -Project firmware/bringup build
powershell -File tools/idf.ps1 -Project firmware/bringup size
powershell -File tools/flash.ps1 -Project firmware/bringup                    # porta cercata per VID 303A
```

## Tempi (sorgenti su /mnt/d, build su ~/build/bringup, 4 job, IDF v6.1.1)

| Operazione | Tempo |
| :--- | :--- |
| `set-target esp32s2` (compresa la prima configurazione) | 83 s |
| Prima build completa | 80 s |
| Incrementale (2 sorgenti toccati) | 9 s |

Circa 37 s di CMake sono la lettura dei ~200 componenti di IDF; i nostri sorgenti su `/mnt/d` non pesano in modo
misurabile.

## Dimensioni (`idf.py size`)

| Voce | Valore |
| :--- | :--- |
| `bringup.bin` | 0x28150 = 164 176 byte |
| Partizione app (ota_0) | 0x1E0000 = 1 966 080 byte |
| Libero in partizione | 92 % |
| IRAM+DRAM usata | 57 357 su 172 032 byte (33 %) |
| Bootloader | 0x5660 byte (23 % libero nello slot) |

Zero warning del nostro codice (`board`, `main`).

## Flash

`flash.ps1` lancia `python -m esptool --chip esp32s2 -p <porta> -b 460800 --after hard-reset write-flash @flash_args`
dalla cartella di build (via UNC `\\wsl.localhost\Ubuntu\...`). Opzioni: `-Port`, `-Baud`, `-After`
(default `hard-reset`, verificato in T3), `-NoReset` (`--before no-reset`, per la download mode manuale).

Comportamento osservato di reset e porte: [USB e download mode](../hardware/usb-e-download-mode.md).
Il flash funziona senza pulsanti, anche partendo dall'app. Il PID `0002` è uguale in download mode e con l'app: per sapere se gira l'app usare `ping` (→ `OK`). Il banner di avvio si perde se nessun terminale è aperto. Esiti: [test](../tests/000-ambiente-e-board.md).

## Procedura manuale (download mode)

1. Tenere premuto BOOT (GPIO0). 2. Premere e rilasciare RST. 3. Rilasciare BOOT.
4. `tools/flash.ps1 -Project firmware/bringup` (la porta compare con PID `0002`).
5. Se dopo il flash la board non riparte o non enumera (codice 43): premere RST (senza BOOT).

## Vedi anche

[Toolchain](toolchain.md), [Struttura del progetto](struttura-progetto.md), [Esiti dei test](../tests/000-ambiente-e-board.md).
