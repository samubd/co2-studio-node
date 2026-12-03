"""Test automatico su hardware della spec 000 (REQ-000-11): controlli di REQ-000-04...09 + reboot.

Un solo comando, un report con l'esito per requisito (PASS / FAIL / MANUAL).
La porta si apre SOLO con serial_console.open_console() (DTR=1, RTS=0 prima di open()): con pyserial
"nudo" la board si riavvia in download mode (kb/troubleshooting/console-muta-riavvio-da-rts.md).

Uso: python -P tools/hil/hil_000.py [--port COM58] [--interactive] [--button-window SECONDI]
                                     [--button-presses 2] [--report PATH | --no-report]
                                     [--scans 20] [--cycles 5]
Exit code: 0 se non ci sono FAIL (MANUAL non conta come FAIL), 1 se ci sono FAIL,
2 se la board non risponde a ping all'avvio (nessun test, nessun report).
"""
import argparse
import datetime
import os
import re
import sys
import time

import serial

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import serial.tools.list_ports as list_ports  # noqa: E402
import serial_console as sc  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
INFO_KEYS = ["fw_version", "chip_model", "chip_revision", "cores", "cpu_mhz", "flash_size", "psram_size",
             "psram_enabled", "mac", "heap_free", "reset_reason", "idf_version"]
RESET_NAMES = ("poweron", "ext", "sw", "panic", "int_wdt", "task_wdt", "wdt", "deepsleep", "brownout", "sdio",
               "usb", "jtag", "efuse", "pwr_glitch", "cpu_lockup")
SCAN_LIMIT_MS = 2000
RECOVER_S = 10  # attesa massima per ritrovare la porta dopo una perdita
REQS = ["REQ-000-04", "REQ-000-05", "REQ-000-06", "REQ-000-07", "REQ-000-08", "REQ-000-09", "reboot"]

LOG = []
# esito per requisito: lista di (ok, descrizione); evidenza testuale
checks = {r: [] for r in REQS}
evidence = {r: [] for r in REQS}
manual = {}  # req -> (stato, evidenza) se determinato dalla parte manuale


def log(msg):
    print(msg)
    LOG.append(msg)


def check(req, name, ok, detail=""):
    checks[req].append((bool(ok), name))
    log("[%s] %-46s %s  %s" % (req, name, "PASS" if ok else "FAIL", detail))
    return bool(ok)


def transact(s, cmd, timeout=3.0, settle=0.2):
    """Invia `cmd` (str o bytes); restituisce (dati, finale, commenti, durata_host_ms).

    Le righe `#` vanno nei commenti. Dopo OK/ERR attende `settle` s per eventuali altre righe (spurie).
    """
    raw = cmd if isinstance(cmd, bytes) else cmd.encode() + b"\n"
    s.write(raw)
    s.flush()
    t0 = time.time()
    data, comments, final, host_ms = [], [], None, None
    buf = b""
    end = t0 + timeout
    while time.time() < end:
        buf += s.read(max(1, s.in_waiting))
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            t = line.decode("utf-8", "replace").strip()
            if not t:
                continue
            if t.startswith("#"):
                comments.append(t)
            elif final is None and (t == "OK" or t.startswith("ERR")):
                final = t
                host_ms = (time.time() - t0) * 1000
                end = min(end, time.time() + settle)
            else:
                data.append(t)
    return data, final, comments, host_ms if host_ms is not None else (time.time() - t0) * 1000


def kv(lines):
    return dict(l.split("=", 1) for l in lines if "=" in l)


def port_serial(port):
    for p in list_ports.comports():
        if p.device == port:
            return p.serial_number
    return None


def open_retry(port, tries=10):
    for _ in range(tries):
        try:
            return sc.open_console(port)
        except Exception as e:  # la porta puo' non essere ancora pronta
            log("  riapertura: %s" % e)
            time.sleep(0.5)
    return None


# --------------------------------------------------------------------------------------------- REQ-04
def test_req04(port, cycles):
    req = "REQ-000-04"
    good = 0
    for i in range(1, cycles + 1):
        s = open_retry(port, 3)
        r = None
        if s:
            for _ in range(3):
                _, r, _, _ = transact(s, "ping", timeout=1.5, settle=0.0)
                if r:
                    break
            s.close()
        if check(req, "ciclo %d: apertura, ping, chiusura" % i, r == "OK", r):
            good += 1
        time.sleep(1)
    evidence[req].append("%d/%d cicli apertura-ping-chiusura ok" % (good, cycles))


# --------------------------------------------------------------------------------------------- REQ-05
def test_req05(s, ser):
    req = "REQ-000-05"
    data, fin, _, _ = transact(s, "info")
    d = kv(data)
    log("  info: %s" % d)
    check(req, "info finale OK", fin == "OK", fin)
    missing = [k for k in INFO_KEYS if k not in d]
    check(req, "info: tutte le chiavi", not missing, missing)
    check(req, "info: righe solo chiave=valore", all("=" in l for l in data))
    check(req, "info: chip_model ESP32-S2", d.get("chip_model") == "ESP32-S2", d.get("chip_model"))
    check(req, "info: cores=1", d.get("cores") == "1", d.get("cores"))
    check(req, "info: flash_size 4 MB", d.get("flash_size") == str(4 * 1024 * 1024), d.get("flash_size"))
    check(req, "info: psram_size=0 (S2FH4)", d.get("psram_size") == "0", d.get("psram_size"))
    check(req, "info: mac formato", re.fullmatch(r"([0-9a-f]{2}:){5}[0-9a-f]{2}", d.get("mac", "")) is not None,
          d.get("mac"))
    if ser:
        check(req, "info: mac = seriale USB", d.get("mac", "").lower() == ser.lower(), "%s vs %s" % (d.get("mac"), ser))
    else:
        check(req, "info: mac = seriale USB", False, "seriale USB non trovato")
    check(req, "info: valori numerici",
          all(d.get(k, "x").isdigit() for k in ("cpu_mhz", "flash_size", "psram_size", "heap_free", "cores")))
    check(req, "info: reset_reason noto", d.get("reset_reason") in RESET_NAMES, d.get("reset_reason"))
    _, fin, _, _ = transact(s, "info x")
    check(req, "info con argomenti: ERR 2", fin == "ERR 2 invalid_arguments", fin)
    evidence[req].append("%s rev %s, %s core, flash %s, psram %s, mac %s, fw %s" % (
        d.get("chip_model"), d.get("chip_revision"), d.get("cores"), d.get("flash_size"), d.get("psram_size"),
        d.get("mac"), d.get("fw_version")))
    return d


# --------------------------------------------------------------------------------------------- REQ-06
def test_req06(s):
    req = "REQ-000-06"
    data, fin, _, _ = transact(s, "help")
    cmds = [l[4:] for l in data if l.startswith("cmd=")]
    check(req, "help: OK, solo righe cmd=", fin == "OK" and all(l.startswith("cmd=") for l in data), fin)
    need = ("help", "ping", "info", "led", "button", "reboot", "i2c")
    check(req, "help elenca i comandi", all(c in cmds for c in need), cmds)
    _, fin, _, _ = transact(s, "ping")
    check(req, "ping -> OK", fin == "OK", fin)
    d, fin, _, _ = transact(s, "pippo")
    check(req, "comando sconosciuto -> ERR 1", (d, fin) == ([], "ERR 1 unknown_command"), (d, fin))
    d, fin, _, _ = transact(s, "ping extra")
    check(req, "argomenti errati -> ERR 2", (d, fin) == ([], "ERR 2 invalid_arguments"), (d, fin))
    d, fin, _, _ = transact(s, b"a" * 200 + b"\n")
    check(req, "riga di 200 caratteri -> ERR 3", (d, fin) == ([], "ERR 3 line_too_long"), (d, fin))
    d, fin, _, _ = transact(s, "ping")
    check(req, "ping dopo la riga lunga -> OK (una sola ERR 3)", (d, fin) == ([], "OK"), (d, fin))
    d, fin, _, _ = transact(s, b"ping\r\n")
    check(req, "ping con CRLF -> OK", (d, fin) == ([], "OK"), (d, fin))
    d, fin, _, _ = transact(s, b"\n\r\n  \n", timeout=0.6, settle=0.0)
    check(req, "righe vuote: nessuna risposta", (d, fin) == ([], None), (d, fin))
    evidence[req].append("help: %s; ERR 1/2/3, CRLF, righe vuote" % ",".join(cmds))


# --------------------------------------------------------------------------------------------- REQ-07
def test_req07(s, interactive):
    req = "REQ-000-07"
    for cmd, exp in (("led on", "led=on"), ("led off", "led=off"), ("led blink 200", "led=blink"),
                     ("led blink", "led=blink")):
        d, fin, _, _ = transact(s, cmd)
        check(req, cmd, (d, fin) == ([exp], "OK"), (d, fin))
    for cmd in ("led blink 1", "led foo", "led"):
        d, fin, _, _ = transact(s, cmd)
        check(req, cmd + " -> ERR 2", (d, fin) == ([], "ERR 2 invalid_arguments"), (d, fin))
    cmd_ok = all(ok for ok, _ in checks[req])
    if not cmd_ok:
        evidence[req].append("comandi led: errori")
        return
    if not interactive:
        manual[req] = ("MANUAL", "comandi `led on/off/blink` rispondono OK; confermare a vista (--interactive)")
        return
    answers = []
    for cmd, question in (("led on", "Il LED e' ACCESO fisso? [s/n] "), ("led off", "Il LED e' SPENTO? [s/n] "),
                          ("led blink 200", "Il LED LAMPEGGIA? [s/n] ")):
        transact(s, cmd)
        a = input(question).strip().lower().startswith("s")
        answers.append(a)
        check(req, "conferma utente: " + cmd, a)
    if all(answers):
        manual[req] = ("PASS", "comandi OK e LED confermato a vista dall'utente (on/off/blink)")
    else:
        manual[req] = ("FAIL", "l'utente non ha confermato il LED")


# --------------------------------------------------------------------------------------------- REQ-08
def test_req08(s, interactive, window, presses=2):
    req = "REQ-000-08"
    d, fin, _, _ = transact(s, "button")
    rest = d[0] if (fin == "OK" and len(d) == 1) else None
    log("  button a riposo: %s %s" % (d, fin))
    check(req, "button a riposo -> released", (d, fin) == (["button=released"], "OK"), (d, fin))
    if rest != "button=released":
        evidence[req].append("lettura a riposo: %s %s" % (d, fin))
        return
    if window:
        transact(s, "led on")  # segnale: premere BOOT ora
        log("  LED fisso: premi BOOT %d volte; il LED si spegne mentre tieni premuto (finestra %s s)"
            % (presses, window))
        seq = []
        cycles = 0
        was_pressed = False
        t0 = time.time()
        while time.time() - t0 < window and cycles < presses:
            d, fin, _, _ = transact(s, "button", timeout=1.0, settle=0.0)
            st = d[0].split("=", 1)[1] if fin == "OK" and d and "=" in d[0] else "?"
            if not seq or seq[-1][1] != st:
                seq.append((time.time() - t0, st))
                log("  t=%.1f s button=%s" % (time.time() - t0, st))
                if st == "pressed":
                    was_pressed = True
                    transact(s, "led off")  # riscontro visivo: pressione letta
                elif st == "released":
                    transact(s, "led on")
                    if was_pressed:
                        cycles += 1
                        was_pressed = False
            time.sleep(0.2)
        states = [x[1] for x in seq]
        check(req, "passaggio released->pressed->released", cycles >= 1, states)
        log("  cicli completi visti: %d (chiusura anticipata a %d)" % (cycles, presses))
        transact(s, "led blink 500")
        manual[req] = ("PASS" if cycles >= 1 else "FAIL",
                       "finestra %s s, %d cicli: sequenza %s" % (
                           window, cycles, " -> ".join("%s@%.1fs" % (st, t) for t, st in seq)))
    elif interactive:
        input("Premi e tieni premuto BOOT, poi premi Invio. ")
        d, fin, _, _ = transact(s, "button")
        pressed = (d, fin) == (["button=pressed"], "OK")
        check(req, "button premuto -> pressed", pressed, (d, fin))
        input("Rilascia BOOT, poi premi Invio. ")
        d, fin, _, _ = transact(s, "button")
        released = (d, fin) == (["button=released"], "OK")
        check(req, "button rilasciato -> released", released, (d, fin))
        manual[req] = ("PASS" if pressed and released else "FAIL", "prova interattiva: pressed poi released")
    else:
        manual[req] = ("MANUAL", "a riposo `button=released`; pressione non provata (--button-window)")


# --------------------------------------------------------------------------------------------- REQ-09
def test_req09(s, scans):
    req = "REQ-000-09"
    bad = 0
    fw, ho = [], []
    for i in range(1, scans + 1):
        data, fin, _, host_ms = transact(s, "i2c scan", timeout=4.0, settle=0.0)
        addrs = [l[5:] for l in data if l.startswith("addr=")]
        k = kv([l for l in data if not l.startswith("addr=")])
        try:
            elapsed = int(k.get("elapsed_ms", "x"))
        except ValueError:
            elapsed = None
        ok = fin == "OK" and "0x62" in addrs and elapsed is not None and elapsed < SCAN_LIMIT_MS \
            and host_ms < SCAN_LIMIT_MS
        if not ok:
            bad += 1
            log("  scan %2d: KO %s %s host=%.0f ms" % (i, fin, data, host_ms))
        else:
            fw.append(elapsed)
            ho.append(host_ms)
    summary = "%d/%d ok" % (scans - bad, scans)
    if fw:
        summary += "; firmware %d..%d ms, host %.0f..%.0f ms" % (min(fw), max(fw), min(ho), max(ho))
    check(req, "%d i2c scan trovano 0x62, ognuna < 2 s" % scans, bad == 0, summary)
    evidence[req].append(summary)


# --------------------------------------------------------------------------------------------- reboot
def test_reboot(s, port):
    """Esegue `reboot`, attende la porta, verifica ping e reset_reason=sw. Restituisce la sessione nuova (o None)."""
    req = "reboot"
    _, fin, comments, _ = transact(s, "reboot", timeout=2.0, settle=0.5)
    check(req, "reboot -> OK", fin == "OK", fin)
    t0 = time.time()
    try:
        s.close()
    except Exception as e:  # la porta puo' essere gia' sparita
        log("  close: %s" % e)
    gone, new_port = False, None
    while time.time() - t0 < 15:
        p = sc.find_port()
        if p is None:
            gone = True
        elif gone or time.time() - t0 > 3:
            new_port = p
            break
        time.sleep(0.2)
    check(req, "porta di nuovo presente", new_port is not None,
          "ri-enumerata=%s, %s, dopo %.1f s" % (gone, new_port, time.time() - t0))
    if not new_port:
        return None, port
    time.sleep(1.0)
    s = open_retry(new_port)
    if not s:
        check(req, "riapertura porta", False)
        return None, new_port
    r = None
    for _ in range(5):
        _, r, _, _ = transact(s, "ping", timeout=1.0, settle=0.0)
        if r:
            break
    check(req, "dopo reboot: ping -> OK", r == "OK", r)
    data, _, _, _ = transact(s, "info")
    d = kv(data)
    check(req, "dopo reboot: reset_reason=sw", d.get("reset_reason") == "sw", d.get("reset_reason"))
    evidence[req].append("porta tornata dopo %.1f s (%s), ping OK, reset_reason=%s" % (
        time.time() - t0, new_port, d.get("reset_reason")))
    return s, new_port


# --------------------------------------------------------------------------------------------- report
def verdicts():
    out = {}
    for r in REQS:
        res = checks[r]
        if not res or not all(ok for ok, _ in res):
            fails = [n for ok, n in res if not ok]
            out[r] = ("FAIL", "falliti: " + "; ".join(fails) if fails else "nessun controllo eseguito")
            continue
        ev = "; ".join(evidence[r])
        if r in manual:
            st, mev = manual[r]
            out[r] = (st, (ev + "; " if ev else "") + mev)
        else:
            out[r] = ("PASS", ev)
    return out


def write_report(path, v, port, fw_version, today, argv):
    rows = "\n".join("| %s | %s | %s |" % (r, v[r][0], v[r][1].replace("|", "/")) for r in REQS)
    opts = " ".join(argv) if argv else "(nessuna)"
    excerpt = "\n".join(LOG[-60:])
    text = """---
titolo: Report HIL spec 000 del %(today)s
tag: [test, spec-000, hil]
fonti: [../../tools/hil/hil_000.py, ../../specs/000-ambiente-e-board/requirements.md, ../firmware/test-hil.md]
aggiornato: %(today)s
stato: bozza
---

# Report HIL spec 000 — %(today)s

- Data: %(today)s
- Porta: %(port)s
- Versione del firmware: %(fw)s
- Comando: `python -P tools/hil/hil_000.py %(opts)s`

| Requisito | Esito | Evidenza |
| :--- | :---: | :--- |
%(rows)s

`MANUAL`: i comandi rispondono, ma serve la conferma di una persona (LED visto, pulsante premuto).

## Estratto del log

```text
%(excerpt)s
```

## Conferme dell'utente

""" % dict(today=today, port=port, fw=fw_version, opts=opts, rows=rows, excerpt=excerpt)
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


def preflight(port):
    """Fino a 3 ping appena aperta la porta. True se arriva almeno un OK."""
    try:
        s = sc.open_console(port)
    except Exception as e:
        log("  apertura %s: %s" % (port, e))
        return False
    try:
        for _ in range(3):
            _, r, _, _ = transact(s, "ping", timeout=1.5, settle=0.0)
            if r == "OK":
                return True
        return False
    except (serial.SerialException, OSError) as e:
        log("  preflight: %s" % e)
        return False
    finally:
        try:
            s.close()
        except Exception:
            pass


def recover(ctx):
    """Dopo una porta persa: cerca la porta (VID 303A) per ~10 s e la riapre. ctx['s'] None se fallisce."""
    try:
        if ctx["s"]:
            ctx["s"].close()
    except Exception:
        pass
    ctx["s"] = None
    log("  porta persa: ricerca della porta 303A per %d s" % RECOVER_S)
    t0 = time.time()
    while time.time() - t0 < RECOVER_S:
        p = sc.find_port()
        if p:
            time.sleep(1.0)
            s = open_retry(p, 5)
            if s:
                ctx["s"], ctx["port"] = s, p
                log("  porta ritrovata: %s" % p)
                return True
        time.sleep(0.5)
    log("  porta non ritrovata: test rimanenti non eseguiti")
    return False


def run_step(ctx, req, fn):
    """Esegue un test; SerialException/OSError -> FAIL 'porta persa' e tentativo di recupero."""
    try:
        fn()
    except (serial.SerialException, OSError) as e:
        check(req, "porta persa: %s" % e, False, "porta persa: %s" % e)
        evidence[req].append("porta persa: %s" % e)
        recover(ctx)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port")
    ap.add_argument("--interactive", action="store_true", help="chiede conferma all'utente per LED e pulsante")
    ap.add_argument("--button-window", type=float, default=0, metavar="SECONDI",
                    help="LED fisso e lettura di `button` per N secondi: PASS se si vede released->pressed->released; "
                         "il LED si spegne mentre il pulsante e' premuto")
    ap.add_argument("--button-presses", type=int, default=2, metavar="N",
                    help="la finestra si chiude in anticipo dopo N cicli released->pressed->released (default 2)")
    ap.add_argument("--report", help="percorso del report (default kb/tests/000-hil-report-<data>.md)")
    ap.add_argument("--no-report", action="store_true")
    ap.add_argument("--scans", type=int, default=20)
    ap.add_argument("--cycles", type=int, default=5)
    argv = sys.argv[1:]
    a = ap.parse_args()
    port = a.port or sc.find_port()
    if not port:
        print("FAIL: nessuna porta 303A")
        return 1
    today = datetime.date.today().isoformat()
    log("porta %s, data %s" % (port, today))
    ser = port_serial(port)

    if not preflight(port):
        print("ERRORE: la board non risponde a ping (forse in download mode: recupera con "
              "'python -m esptool --chip esp32s2 -p %s --after hard-reset chip-id')" % port)
        return 2

    ctx = {"s": None, "port": port, "fw": "n/d"}
    run_step(ctx, "REQ-000-04", lambda: test_req04(ctx["port"], a.cycles))
    if ctx["s"] is None:
        ctx["s"] = open_retry(ctx["port"])
    if not ctx["s"]:
        check("REQ-000-04", "apertura porta per i test", False)
    else:
        def t05():
            ctx["fw"] = test_req05(ctx["s"], ser).get("fw_version", "n/d")

        def tre():
            ctx["s"], ctx["port"] = test_reboot(ctx["s"], ctx["port"])

        steps = [("REQ-000-05", t05),
                 ("REQ-000-06", lambda: test_req06(ctx["s"])),
                 ("REQ-000-07", lambda: test_req07(ctx["s"], a.interactive)),
                 ("REQ-000-08", lambda: test_req08(ctx["s"], a.interactive, a.button_window, a.button_presses)),
                 ("REQ-000-09", lambda: test_req09(ctx["s"], a.scans)),
                 ("reboot", tre)]
        for req, fn in steps:
            if ctx["s"] is None:
                break
            run_step(ctx, req, fn)
        if ctx["s"]:
            try:
                transact(ctx["s"], "led blink 500")  # stato iniziale
                ctx["s"].close()
            except (serial.SerialException, OSError) as e:
                log("  chiusura: %s" % e)
    v = verdicts()
    fw, port = ctx["fw"], ctx["port"]

    log("")
    log("%-12s %-7s %s" % ("Requisito", "Esito", "Evidenza"))
    for r in REQS:
        log("%-12s %-7s %s" % (r, v[r][0], v[r][1]))
    fails = [r for r in REQS if v[r][0] == "FAIL"]
    log("RISULTATO: %s" % ("FAIL (%s)" % ", ".join(fails) if fails else "OK (nessun FAIL)"))

    if not a.no_report:
        path = a.report or os.path.join(ROOT, "kb", "tests", "000-hil-report-%s.md" % today)
        write_report(path, v, port, fw, today, argv)
        print("report:", path)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
