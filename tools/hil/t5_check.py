"""Controlli automatici di T5 (spec 000) sulla board: info, led, button, reboot.

La porta si apre SOLO con serial_console.open_console() (DTR=1, RTS=0 prima di open()).
Le prove fisiche (LED che si accende, pulsante premuto) NON sono qui: vedi t5_manual.py.
Uso: python -P tools/hil/t5_check.py [--port COM58] [--mac 84:F7:03:D7:B7:78]
Exit code 0 solo se tutti i controlli passano.
"""
import argparse
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import serial.tools.list_ports as list_ports  # noqa: E402
import serial_console as sc  # noqa: E402

DEFAULT_MAC = "84:F7:03:D7:B7:78"
INFO_KEYS = ["fw_version", "chip_model", "chip_revision", "cores", "cpu_mhz", "flash_size", "psram_size",
             "psram_enabled", "mac", "heap_free", "reset_reason", "idf_version"]
RESET_NAMES = ("poweron", "ext", "sw", "panic", "int_wdt", "task_wdt", "wdt", "deepsleep", "brownout", "sdio",
               "usb", "jtag", "efuse", "pwr_glitch", "cpu_lockup")
results = []


def check(name, ok, detail=""):
    results.append(bool(ok))
    print("%-38s %s  %s" % (name, "PASS" if ok else "FAIL", detail))
    return ok


def transact(s, cmd, timeout=3.0, settle=0.3):
    """Invia `cmd`; restituisce (dati, finale, commenti). Dopo OK/ERR attende `settle` s per altre righe `#`."""
    s.write(cmd.encode() + b"\n")
    s.flush()
    data, comments, final = [], [], None
    buf = b""
    end = time.time() + timeout
    while time.time() < end:
        buf += s.read(256)
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            t = line.decode("utf-8", "replace").strip()
            if not t:
                continue
            if t.startswith("#"):
                comments.append(t)
            elif t == "OK" or t.startswith("ERR"):
                final = t
                end = min(end, time.time() + settle)
            else:
                data.append(t)
    return data, final, comments


def kv(lines):
    return dict(l.split("=", 1) for l in lines if "=" in l)


def port_serial(port):
    for p in list_ports.comports():
        if p.device == port:
            return p.serial_number
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port")
    ap.add_argument("--mac", default=DEFAULT_MAC)
    a = ap.parse_args()
    port = a.port or sc.find_port()
    if not port:
        print("FAIL: nessuna porta 303A")
        return 1
    ser = port_serial(port)
    print("porta", port, "seriale USB", ser)
    s = sc.open_console(port)

    # --- info
    data, fin, _ = transact(s, "info")
    d = kv(data)
    print("  info:", d)
    check("info finale OK", fin == "OK", fin)
    check("info: tutte le chiavi", all(k in d for k in INFO_KEYS), str([k for k in INFO_KEYS if k not in d]))
    check("info: righe solo chiave=valore", all("=" in l for l in data))
    check("info: chip_model", d.get("chip_model") == "ESP32-S2", d.get("chip_model"))
    check("info: cores=1", d.get("cores") == "1", d.get("cores"))
    check("info: flash_size 4 MB", d.get("flash_size") == str(4 * 1024 * 1024), d.get("flash_size"))
    check("info: mac = --mac", d.get("mac", "").lower() == a.mac.lower(), d.get("mac"))
    if ser:
        check("info: mac = seriale USB", d.get("mac", "").lower() == ser.lower(), "%s vs %s" % (d.get("mac"), ser))
    check("info: mac formato", re.fullmatch(r"([0-9a-f]{2}:){5}[0-9a-f]{2}", d.get("mac", "")) is not None)
    check("info: valori numerici",
          all(d.get(k, "x").isdigit() for k in ("cpu_mhz", "flash_size", "psram_size", "heap_free", "cores")))
    check("info: reset_reason noto", d.get("reset_reason") in RESET_NAMES, d.get("reset_reason"))
    data, fin, _ = transact(s, "info x")
    check("info con argomenti: ERR 2", (data, fin) == ([], "ERR 2 invalid_arguments"), (data, fin))

    # --- led
    for cmd, exp in (("led on", "led=on"), ("led off", "led=off"), ("led blink 200", "led=blink"),
                     ("led blink", "led=blink")):
        data, fin, _ = transact(s, cmd)
        check(cmd, (data, fin) == ([exp], "OK"), (data, fin))
    for cmd in ("led blink 1", "led blink 49", "led blink 5001", "led foo", "led", "led on 5", "led blink abc"):
        data, fin, _ = transact(s, cmd)
        check(cmd + " -> ERR 2", (data, fin) == ([], "ERR 2 invalid_arguments"), (data, fin))
    transact(s, "led blink 500")  # ripristina lo stato iniziale

    # --- button
    data, fin, _ = transact(s, "button")
    check("button -> released", (data, fin) == (["button=released"], "OK"), (data, fin))

    # --- help elenca i nuovi comandi
    data, fin, _ = transact(s, "help")
    cmds = [l[4:] for l in data if l.startswith("cmd=")]
    check("help elenca info/led/button/reboot", all(c in cmds for c in ("info", "led", "button", "reboot")), cmds)

    # --- reboot
    data, fin, comments = transact(s, "reboot", timeout=2.0, settle=0.5)
    print("  commenti durante reboot:", comments)
    check("reboot -> OK", fin == "OK", (data, fin))
    check("reboot: log '# I (...) riavvio richiesto'",
          any(re.match(r"^# I \(\d+\) .*riavvio richiesto", c) for c in comments), comments)
    t0 = time.time()
    try:
        s.close()
    except Exception as e:  # la porta puo' essere gia' sparita
        print("  close:", e)
    gone = False
    new_port = None
    while time.time() - t0 < 15:
        p = sc.find_port()
        if p is None:
            gone = True
        elif gone or time.time() - t0 > 3:
            new_port = p
            break
        time.sleep(0.2)
    check("reboot: porta di nuovo presente", new_port is not None,
          "ri-enumerata=%s, nome %s, dopo %.1f s" % (gone, new_port, time.time() - t0))
    if new_port:
        time.sleep(1.0)
        s = None
        for _ in range(10):
            try:
                s = sc.open_console(new_port)
                break
            except Exception as e:
                print("  riapertura:", e)
                time.sleep(0.5)
        if s:
            r = None
            for _ in range(5):
                _, r, _ = transact(s, "ping", timeout=1.0)
                if r:
                    break
            check("dopo reboot: ping -> OK", r == "OK", r)
            data, fin, _ = transact(s, "info")
            d = kv(data)
            check("dopo reboot: reset_reason=sw", d.get("reset_reason") == "sw", d.get("reset_reason"))
            check("dopo reboot: stessa mac", d.get("mac", "").lower() == a.mac.lower(), d.get("mac"))
            s.close()
        else:
            check("dopo reboot: riapertura porta", False)

    ok = all(results)
    print("RISULTATO: %s (%d/%d)" % ("PASS" if ok else "FAIL", sum(results), len(results)))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
