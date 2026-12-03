---
titolo: Toolchain — ESP-IDF in WSL2 e esptool su Windows
tag: [firmware, toolchain, esp-idf, wsl, esptool]
fonti: [../specs/000-ambiente-e-board/design.md D1 D2, decisions/0002-framework-esp-idf-nativo.md, https://github.com/espressif/esp-idf/releases, https://github.com/espressif/esp-idf/blob/master/SUPPORT_POLICY.md, https://docs.espressif.com/projects/esp-idf/en/stable/esp32s2/versions.html, tests/000-ambiente-e-board.md]
aggiornato: 2026-12-03
stato: verificato
---

# Toolchain

Build e test sul PC in **WSL2** (Ubuntu 24.04), flash da **Windows** con `esptool`. Task T1 della
[spec 000](../../specs/000-ambiente-e-board/design.md); decisione di fondo in [ADR-0002](../decisions/0002-framework-esp-idf-nativo.md).

## Versione scelta: ESP-IDF v6.1.1

Ogni release major/minor è supportata 30 mesi dalla prima release stabile (12 di *service* + 18 di
*maintenance*), secondo SUPPORT_POLICY. Date ricavate da quella regola e dalle date delle release GitHub:

| Linea | Prima release | Ultima patch (data) | Fine service | Fine supporto (EOL) |
| :--- | :--- | :--- | :--- | :--- |
| 5.5 | 2025-07-21 | v5.5.6 (2026-10-16) | 2026-07 | 2028-01 |
| 6.0 | 2026-03-20 | v6.0.3 (2026-09-02) | 2027-03 | 2028-09 |
| **6.1** | **2026-08-27** | **v6.1.1 (2026-11-16)** | **2027-08** | **2029-02** |

Scelta la linea **6.1**: supporto più lungo fra le linee stabili. Installata prima v6.1 (la patch v6.1.1 aveva
17 giorni, scartata per la regola "non più recente di ~1 mese"); il **2026-12-03** si è passati a **v6.1.1**
perché è una patch di bugfix della stessa linea (stesse API e stessi requisiti). Verificato:
`tools/idf.ps1 --version` → `ESP-IDF v6.1.1`; esptool richiesto `>=5.3.0.dev0,<6` (constraints v6.1), installato
5.7.0 (Windows e venv di IDF). Le date delle tabelle sono calcolate, non lette dalla pagina "ESP-IDF Versions".

Verifiche: target `esp32s2` installato e compilato; `driver/i2c_master.h` presente in
`components/esp_driver_i2c/include/driver/i2c_master.h`; `CONFIG_ESP_CONSOLE_USB_CDC` definito in
`components/esp_system/port/soc/esp32s2/Kconfig.system`; target `linux` configurabile con `--preview`
(vedi limite sotto). Requisiti minimi di v6.1: Python >= 3.10 (WSL ha 3.12), CMake >= 3.22.

## Percorsi

| Cosa | Dove |
| :--- | :--- |
| ESP-IDF | WSL `~/esp/esp-idf` (clone `--depth 1 --recursive --shallow-submodules`, ~770 MB) |
| Strumenti e venv Python | WSL `~/.espressif` (~4.8 GB) |
| Build | WSL `~/build/<nome-progetto>` (filesystem Linux) |
| Binari visti da Windows | `\wsl.localhost\Ubuntu\home\samu\build\<nome-progetto>` |
| esptool | Windows, `python -m esptool` (pip `--user`) |

## Pacchetti apt richiesti in WSL

`python3-venv flex bison gperf ninja-build ccache libssl-dev dfu-util` (più già presenti: git, cmake, wget,
libffi-dev, libusb-1.0-0). Per il target `linux` serve anche **`libbsd-dev`** (vedi problemi).

## Installazione (ripetibile)

```bash
git clone -b v6.1.1 --depth 1 --recursive --shallow-submodules https://github.com/espressif/esp-idf.git ~/esp/esp-idf
cd ~/esp/esp-idf && ./install.sh esp32s2
```

`install.sh` non accetta `linux` come target (avvisa "not supported"): il target `linux` usa il `gcc` di
sistema, non una toolchain scaricata. Per aggiornare a una patch (provato v6.1 → v6.1.1, ~50 s): `git fetch --depth 1 origin tag <tag> &&
git checkout <tag> && git submodule update --init --recursive --depth 1`, poi `./install.sh esp32s2`.

esptool su Windows: `python -m pip install --user "esptool>=5.3.0,<6"`. v6.1 richiede esptool `>=5.3.0,<6`
(`espidf.constraints.v6.1.txt`); installato **5.7.0**, uguale a quello nel venv di IDF.

## Uso da Windows

```powershell
tools/idf.ps1 --version                                  # senza -Project
tools/idf.ps1 -Project firmware/bringup set-target esp32s2
tools/idf.ps1 -Project firmware/bringup build
tools/flash.ps1 -Project firmware/bringup [-Port COM56] [-NoReset]
```

- `idf.ps1`: converte il percorso Windows in `/mnt/<drive>/...`, fa `source ~/esp/esp-idf/export.sh`, esegue
  `idf.py -B ~/build/<nome> ...` e ritorna l'exit code. Il comando bash passa da un file `.sh` temporaneo
  (il quoting di `wsl bash -lc "..."` è fragile).
- `flash.ps1`: cerca la porta con VID 303A (`python -m serial.tools.list_ports -v`), legge `flash_args` dal
  percorso UNC, lancia `python -m esptool --chip esp32s2 -p <porta> -b 460800 write-flash @flash_args` dalla
  cartella di build. `-NoReset` aggiunge `--before no-reset --after no-reset` per la download mode manuale.
  Scritto in T1, provato in T3.

## Limite dei job paralleli

`idf.py` **non** ha l'opzione `-j`. Si usa la variabile d'ambiente `IDF_PY_BUILD_JOBS`, che aggiunge `-j N` a
ninja. `idf.ps1` la imposta da `-Jobs` o `$env:IDF_JOBS` (default **4**; WSL ha 3.8 GB di RAM e 20 core).
Con 4 job nessun OOM e RAM libera ~3 GB a fine build.

## Tempi di build (hello_world, esp32s2, 4 job)

| Operazione | Tempo |
| :--- | :--- |
| `set-target esp32s2` (cmake + component manager) | 32 s |
| Prima build completa | 39 s |
| Incrementale (un sorgente modificato) | 1 s |

Sorgenti su filesystem Linux. Col progetto `bringup` (sorgenti su `/mnt/d`, build su `~/build`) vedi [build e flash](build-e-flash.md): tempi simili.

## Problemi incontrati

- `install.sh` richiede `python3-venv`, assente: installato dall'utente con `sudo apt`.
- `libbsd-dev` assente: la build `linux` di hello_world fallisce con `bsd/sys/cdefs.h: No such file`. Da
  installare prima di T4. (hello_world è comunque solo un controllo del toolchain.)
- PowerShell: nei file `.ps1` il backslash va raddoppiato nelle regex e nel percorso UNC.
- I file `.ps1` sono in CRLF (PowerShell 5.1).
- `idf.ps1`/`flash.ps1` hanno `[CmdletBinding(PositionalBinding=$false)]` (T2): senza, `-Project x build` assegnava `build` al parametro posizionale `-Distro` e il comando `idf.py` risultava vuoto (errore fuorviante `WSL_E_DISTRO_NOT_FOUND`); `--version` funzionava solo perché inizia con `-`.
- `flash.ps1`: `python -m serial.tools.list_ports` scrive su stderr e con `$ErrorActionPreference='Stop'` (PS 5.1) generava un errore; corretto.
- Un warning di CMake su `wpa_supplicant`/`esp_wifi` esce dalla build di IDF, non dal nostro codice.
