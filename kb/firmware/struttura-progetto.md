---
titolo: Struttura del progetto firmware
tag: [firmware, esp-idf, struttura, partizioni]
fonti: [../specs/000-ambiente-e-board/design.md, ../specs/001-bring-up-scd41/design.md, cli-protocollo.md, tests/000-ambiente-e-board.md, https://docs.espressif.com/projects/esp-idf/en/stable/esp32s2/api-guides/build-system.html]
aggiornato: 2026-12-03
stato: bozza
---

# Struttura del progetto firmware

Creata in T2 della [spec 000](../../specs/000-ambiente-e-board/design.md). Toolchain: [toolchain](toolchain.md).

```text
firmware/
  components/board/          board.c, board_cli.c (led, button), board_led_args.c (puro), include/board*.h
  components/i2c_bus/        i2c_bus.c (bus, probe), i2c_cli.c (i2c scan|freq), i2c_scan.c (puro), include/i2c_bus.h, include/i2c_scan.h
  components/sysinfo/        sysinfo.c (info, reboot), sysinfo_fmt.c (puro), include/sysinfo*.h
  components/scd41/          scd41.c (libreria), scd41_logic.c (puro), sensirion_i2c_hal.c (HAL su i2c_bus), sensirion/ (driver Sensirion v1.2.0), include/scd41*.h
  components/config/         config_schema.c (puro), config_store.c (NVS), config_cli.c, include/config.h, include/config_schema.h
  components/evlog/          evlog_ring.c (puro), evlog.c, evlog_cli.c, include/evlog.h, include/evlog_ring.h
  components/netmgr/         backoff.c (puro), netmgr.c (Wi-Fi, mDNS), include/backoff.h, include/netmgr.h
  components/mqttnode/       mqttnode_topic.c, mqttnode_set.c, mqttnode_json.c, mqttnode_cmd.c (tutti puri, spec 003 T1), include/mqttnode.h; dipende da cJSON (component manager); client MQTT e OTA in T2/T3
  components/ui/             button_logic.c, led_pattern.c (puri), ui.c (task 20 ms), include/button_logic.h, include/led_pattern.h, include/ui.h
  components/measure/        measure_avg.c, measure_logic.c (puri), measure.c (task), measure_cli.c, Kconfig, include/measure.h, include/measure_avg.h, include/measure_logic.h
  components/cli/            cli.c, cli_line.c, cli_port.c (solo hardware), include/cli.h, include/cli_line.h
  test_host/                 progetto IDF (target linux) con i test Unity: main/test_main.c, main/test_cli.c, main/test_board.c, main/test_i2c.c, main/test_scd41.c, main/test_mqttnode.c, main/fake_hal.c
  bringup/                   progetto IDF del firmware di test
    CMakeLists.txt  version.txt  sdkconfig.defaults  partitions.csv
    main/main.c  main/CMakeLists.txt
  node/                      app di produzione (spec 002), stessa struttura di bringup; version.txt = 0.1.0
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

`cli` (T4): lettura righe da USB CDC, `esp_console`, formato `OK`/`ERR`, `help` e `ping`; il bring-up la avvia con
`cli_start()`. Protocollo e API: [CLI](cli-protocollo.md). `test_host` (T4): test sul PC, vedi
[test unitari](test-unitari.md).

`board` (T5): in più `board_button_pressed()`, `board_cli_register()` (comandi `led` con lampeggio a esp_timer e
`button`; pull-up interno su GPIO0) e `board_led_args.c`, il parsing di `led` senza dipendenze da IDF (compilato
anche sul PC). `sysinfo` (T5): `info`, `reboot` e `sysinfo_fmt.c` (MAC, nomi di `reset_reason`). Su target `linux` i
due componenti compilano solo i file puri (`if(NOT CONFIG_IDF_TARGET_LINUX)` nel `CMakeLists.txt`), come `cli`.
Comandi: [CLI](cli-protocollo.md).

`board` (T6): `board_button_init()` (GPIO0 ingresso con pull-up interno) sta in `board.c` ed è chiamata da `app_main`,
non più da `board_cli_register()`: il firmware di produzione usa il pulsante anche senza CLI (reset da pulsante,
[ADR-0005](../decisions/0005-calibrazione-e-reset.md)). `i2c_bus` (T6): bus I2C, comando `i2c` e logica pura in
`i2c_scan.c` (compilata anche sul PC); il `main/CMakeLists.txt` del bring-up lo richiede in `PRIV_REQUIRES`.
Vedi [bus I2C](i2c.md).

`scd41` (T1 della spec 001): libreria del sensore SCD41 sopra il driver Sensirion copiato in `sensirion/` e un HAL su
`i2c_bus`; la logica pura (`scd41_logic.c`) compila anche sul PC, l'HAL solo su board (`if(NOT CONFIG_IDF_TARGET_LINUX)`),
e i test usano un HAL finto. Il `main/CMakeLists.txt` del bring-up lo richiede in `PRIV_REQUIRES`. Vedi
[libreria scd41](../scd41/libreria-scd41.md).

`config` e `evlog` (T1 della spec 002): configurazione in NVS con CLI `config` e log degli eventi con CLI `log`; la
parte pura (`config_schema.c`, `evlog_ring.c`) compila anche sul PC. Vedi [configurazione](configurazione-nvs.md) e
[logging](logging.md). L'app **`firmware/node`** (D1 della [spec 002](../../specs/002-nodo-base/design.md)) usa gli
stessi `partitions.csv` e `sdkconfig.defaults` del bring-up e **non** registra `board`, `i2c` né `scd` (il sensore
sarà solo del task di misura); il suo `main.c` fa banner `# co2-studio-node node <versione>`, NVS (con erase e
retry), `evlog_init`, `config_init`, `cli_start`, `config`/`log`/`info`/`reboot` e l'evento `boot`. Build in
`~/build/node`: `node.bin` 195392 byte (10% della partizione OTA). Stati e Wi-Fi: T4.

`measure` (T3 della spec 002): task di misura, media del periodo, FRC, recupero I2C e comandi `sensor`, `telemetry`,
`debug` ([misura](misura.md)). Il `main.c` del nodo aggiunge `i2c_bus_init()`, `measure_start()` e
`measure_cli_register()`; `main/CMakeLists.txt` richiede `measure` e `i2c_bus`. `node.bin` sale a 226736 byte (88% della
partizione OTA libero). Il `Kconfig` del componente definisce `CONFIG_NODE_DEBUG_CMDS` (default `y`); su target
`linux` compila solo la parte pura.

## Versione del firmware

`firmware/bringup/version.txt` (`0.0.1-bringup`; `firmware/node/version.txt` = `0.1.0`): IDF lo legge come `PROJECT_VER`; a runtime si ottiene con
`esp_app_get_description()->version`. Non dipende da `git describe` (che in WSL su `/mnt/d` può fallire per
"dubious ownership").

`netmgr` e `ui` (T4 della spec 002): Wi-Fi con backoff e mDNS ([Wi-Fi](wifi-e-provisioning.md)), pulsante BOOT e LED
([LED e pulsante](led-e-pulsante.md)). Il `main.c` del nodo diventa la macchina a stati con il comando `status`
([macchina a stati](macchina-a-stati.md)). `firmware/node/main/idf_component.yml` dichiara `espressif/mdns ^1.4.0`
(il component manager lo scarica in `managed_components/`, ignorato da git; `dependencies.lock` si versiona).
`node.bin` sale a ~0xD33B0 byte (~850 kB, 56% della partizione OTA libero).

## sdkconfig.defaults

| Opzione | Valore | Perché |
| :--- | :--- | :--- |
| `CONFIG_IDF_TARGET` | `esp32s2` | [ADR-0001](../decisions/0001-target-wemos-s2-mini.md) |
| `CONFIG_ESP_CONSOLE_USB_CDC` | y | USB nativa, niente UART-USB |
| `CONFIG_ESP_CONSOLE_USB_CDC_RX_BUF_SIZE` | 512 (default 64) | righe lunghe (128+, oggi fino a 256) in raffica: con 64 si perdevano byte ([CLI](cli-protocollo.md)) |
| `CONFIG_ESPTOOLPY_FLASHSIZE_4MB` | y | flash dell'S2 mini |
| `CONFIG_PARTITION_TABLE_CUSTOM(_FILENAME)` | y, `partitions.csv` | doppia app OTA |
| `CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH` | y | diagnostica dei crash |
| `CONFIG_ESP_TASK_WDT_TIMEOUT_S` / `_PANIC` | 30 / y (solo `node`) | watchdog del task di misura ([resilienza](resilienza.md)) |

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

## main.c del bring-up

Banner `# co2-studio-node bringup <versione>`; dopo `cli_start()` registra i comandi di `board` e `sysinfo` e il
task principale termina (il LED lo fa lampeggiare un timer, partendo da 500 ms); la console è il
componente [`cli`](cli-protocollo.md) avviato con `cli_start()`. Dal T4 sostituisce la console provvisoria di T2
(task con `fgetc` in polling, `ping` e `ERR 1`). Con `CONFIG_ESP_CONSOLE_USB_CDC` IDF registra già `stdin/stdout`
sul VFS CDC-ACM (`esp_stdio/stdio_port.c`); in rx `\r` diventa `\n`, quindi `\r\n` produce una riga vuota
(ignorata); in tx ogni `\n` esce come `\r\n`. Il limite di riga (oggi 256) e `ERR 3` sono in T4.

## Vedi anche

[Build e flash](build-e-flash.md), [Toolchain](toolchain.md), [Pinout](../hardware/pinout.md).
