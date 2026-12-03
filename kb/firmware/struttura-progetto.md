---
titolo: Struttura del progetto firmware
tag: [firmware, esp-idf, struttura, partizioni]
fonti: [../specs/000-ambiente-e-board/design.md, tests/000-ambiente-e-board.md, https://docs.espressif.com/projects/esp-idf/en/stable/esp32s2/api-guides/build-system.html]
aggiornato: 2026-12-03
stato: bozza
---

# Struttura del progetto firmware

Creata in T2 della [spec 000](../../specs/000-ambiente-e-board/design.md). Toolchain: [toolchain](toolchain.md).

```text
firmware/
  components/board/          board.c, include/board.h, include/board_pins.h
  bringup/                   progetto IDF del firmware di test
    CMakeLists.txt  version.txt  sdkconfig.defaults  partitions.csv
    main/main.c  main/CMakeLists.txt
```

`sdkconfig` (generato in `firmware/bringup/`) è ignorato da git (`firmware/**/sdkconfig` in `.gitignore`);
si versionano `sdkconfig.defaults` e `partitions.csv`. La build va in `~/build/bringup` (WSL), fuori dal repo.

## Componenti condivisi

`firmware/components/` è aggiunto con `set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../components")`
nel `CMakeLists.txt` del progetto, **prima** di `include(.../project.cmake)`. Per aggiungere un componente:
cartella `firmware/components/<nome>/` con `CMakeLists.txt` (`idf_component_register(SRCS ... INCLUDE_DIRS include
PRIV_REQUIRES ...)`) e, nel `main/CMakeLists.txt` del progetto, il nome in `PRIV_REQUIRES`. Nessun altro passo.

`board` (T2): `board_pins.h` con SDA 33, SCL 35, LED 15 (attivo alto), pulsante 0 (attivo basso);
`board_led_init()` e `board_led_set(bool)`. Pin e motivazioni: [pinout](../hardware/pinout.md).

## Versione del firmware

`firmware/bringup/version.txt` (`0.0.1-bringup`): IDF lo legge come `PROJECT_VER`; a runtime si ottiene con
`esp_app_get_description()->version`. Non dipende da `git describe` (che in WSL su `/mnt/d` può fallire per
"dubious ownership").

## sdkconfig.defaults

| Opzione | Valore | Perché |
| :--- | :--- | :--- |
| `CONFIG_IDF_TARGET` | `esp32s2` | [ADR-0001](../decisions/0001-target-wemos-s2-mini.md) |
| `CONFIG_ESP_CONSOLE_USB_CDC` | y | USB nativa, niente UART-USB |
| `CONFIG_ESPTOOLPY_FLASHSIZE_4MB` | y | flash dell'S2 mini |
| `CONFIG_PARTITION_TABLE_CUSTOM(_FILENAME)` | y, `partitions.csv` | doppia app OTA |
| `CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH` | y | diagnostica dei crash |

Il target nei defaults non basta: la prima volta serve `set-target esp32s2` (poi `sdkconfig` è generato).

## Partizioni (`partitions.csv`, validata dalla build)

| Nome | Tipo | Offset | Dimensione |
| :--- | :--- | :--- | :--- |
| nvs | data/nvs | 0x9000 | 0x6000 |
| otadata | data/ota | 0xF000 | 0x2000 |
| phy_init | data/phy | 0x11000 | 0x1000 |
| ota_0 | app/ota_0 | 0x20000 | 0x1E0000 |
| ota_1 | app/ota_1 | 0x200000 | 0x1E0000 |
| coredump | data/coredump | 0x3E0000 | 0x10000 |

Fine a 0x3F0000 su 4 MB (0x400000): restano 64 KB liberi in coda. Il bootloader sta a 0x1000 (S2) e la tabella a 0x8000.

## main.c del bring-up (T2)

Banner `# co2-studio-node bringup <versione>`; LED lampeggiante a 500 ms nel task principale; un task
`console` legge righe da `stdin` con `fgetc` (nessun prompt, nessuna eco): `ping` → `OK`, altro →
`ERR 1 unknown_command`; righe vuote ignorate. Con `CONFIG_ESP_CONSOLE_USB_CDC` IDF registra già
`stdin/stdout` sul VFS CDC-ACM (`esp_stdio/stdio_port.c`: `cdcacm_vfs_dev_port_init`, rx CR, tx CRLF).
`esp_console_new_repl_usb_cdc()` in `components/console/esp_console_repl_chip.c` non fa altro che
`esp_console_new_repl_stdio()`: la lettura di `stdin` è quindi la stessa. Dettaglio: rx in modalità CR converte
`\r` in `\n`, quindi `\r\n` produce una riga vuota (ignorata); in tx ogni `\n` esce come `\r\n`.
Limiti rinviati a T4: riga > 128 caratteri (ora troncata in silenzio, `ERR 3` da fare).

## Vedi anche

[Build e flash](build-e-flash.md), [Toolchain](toolchain.md), [Pinout](../hardware/pinout.md).
