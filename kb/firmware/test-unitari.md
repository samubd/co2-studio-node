---
titolo: Test unitari sul PC (target linux)
tag: [firmware, test, unity, linux, wsl]
fonti: [../specs/000-ambiente-e-board/design.md D4, tests/000-ambiente-e-board.md, ../../firmware/test_host/main/test_cli.c, ../../tools/idf.ps1]
aggiornato: 2026-12-03
stato: verificato
---

# Test unitari sul PC

Progetto IDF `firmware/test_host/` con target `linux` e [Unity](https://github.com/ThrowTheSwitch/Unity): provano
la logica che non tocca l'hardware (oggi il componente [`cli`](cli-protocollo.md)). Girano in WSL come un normale
eseguibile; nessuna board.

## Comandi (da un terminale Windows, radice del repo)

```powershell
powershell -File tools/idf.ps1 -Project firmware/test_host --preview set-target linux   # solo la prima volta
powershell -File tools/idf.ps1 -Project firmware/test_host --preview build
wsl -d Ubuntu -- ~/build/test_host/test_host.elf                                         # esegue i test
```

- `--preview` è obbligatorio: il target `linux` è ancora "preview" in IDF v6.1.1 (senza, `set-target` si ferma).
  Va **prima** del comando, perché è un'opzione globale di `idf.py`.
- L'ELF è un programma Linux: si lancia direttamente (niente `idf.py monitor`). Esce con 0 se tutti i test
  passano, 1 altrimenti (`app_main` chiama `exit()`), quindi `echo $?` basta per l'esito.
- Build in `~/build/test_host` (WSL); `sdkconfig` generato in `firmware/test_host/` è ignorato da git.

## Tempi (IDF v6.1.1, 4 job)

| Operazione | Tempo |
| :--- | :--- |
| `set-target linux` (prima configurazione) | 31 s |
| Prima build completa (108 passi, compresi `console` e `unity`) | ~10 s |
| Ricompilazione dopo una modifica a un sorgente | 14 s |
| Esecuzione dei 24 test | 0,2 s |

## Struttura

```text
firmware/test_host/
  CMakeLists.txt        COMPONENTS = main, EXTRA_COMPONENT_DIRS = ../components
  sdkconfig.defaults    target linux, watchdog dei task disattivo
  main/test_main.c      app_main: UNITY_BEGIN, run_cli_tests(), UNITY_END, exit(codice)
  main/test_cli.c       i test della CLI
  main/test_board.c     parsing di `led`, MAC, nomi di `reset_reason` (T5)
```

`main` ha `WHOLE_ARCHIVE` (altrimenti il linker scarta i test) e `PRIV_REQUIRES unity cli`. `cli` compila su linux
senza `cli_port.c` (vedi il suo `CMakeLists.txt`: `if(NOT CONFIG_IDF_TARGET_LINUX)`).

## Scrivere un test

1. Aggiungere una funzione `static void test_xxx(void)` in `main/test_cli.c` (o un nuovo `test_*.c`, da aggiungere a
   `SRCS` di `main/CMakeLists.txt` con una funzione `run_*_tests()` chiamata da `app_main`).
2. Registrarla con `RUN_TEST(test_xxx)` in `run_cli_tests()`.
3. Per la CLI: `begin()` azzera lo stato e cattura l'uscita in `s_out` (via `cli_set_writer`); `feed("ping\n")` invia
   caratteri; `TEST_ASSERT_EQUAL_STRING("OK\n", s_out)` confronta la risposta.
4. Test-first: scrivere i test, compilare con funzioni vuote (devono fallire), poi implementare.

Nota cosmetica: Unity stampa `test_main.c:<riga>` per ogni test perché il nome del file lo imposta `UNITY_BEGIN`
nel file che lo chiama; la riga è quella di `RUN_TEST` in `test_cli.c`.

## Casi coperti (24)

Riga vuota, `\r\n` e solo spazi; comando sconosciuto (`ERR 1`); argomenti errati (`ERR 2`); riga da 200 e da 300
caratteri (`ERR 3` una volta, poi la riga successiva funziona, anche con `\r\n`); limite esatto 128 ok e 129 no;
`ping` con `\n`, `\r\n`, `\r`; `help`; handler con righe di dati; errori hardware (con e senza messaggio); `argv` con
virgolette; registrazione non valida o duplicata; righe consecutive; prefisso `# ` dei log (normale, multiriga, senza
newline finale, troncato). T5 (7 test, `test_board.c`): `led on/off`, `blink` con default 500 e periodo, limiti
50 e 5000 (49 e 5001 rifiutati), argomenti errati (vuoto, `abc`, `100x`, `-100`, overflow), nomi dello stato, MAC
minuscolo con `:`, nomi di `reset_reason`. `board` e `sysinfo` entrano nel progetto con `PRIV_REQUIRES`.

## Vedi anche

[CLI](cli-protocollo.md), [Struttura del progetto](struttura-progetto.md), [Toolchain](toolchain.md),
[Esiti dei test](../tests/000-ambiente-e-board.md).
