"""Prove manuali di T5 (spec 000): LED e pulsante. Le coordina chi guida l'utente, un passo alla volta.

Sottocomandi: led-on | led-off | led-blink [periodo_ms] | button-poll
La porta si apre SOLO con serial_console.open_console().
Uso: python -P tools/hil/t5_manual.py led-on [--port COM58]
"""
import argparse
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import serial_console as sc  # noqa: E402


def ask(s, cmd, timeout=2.0):
    """Invia un comando e restituisce le righe di risposta (dati + finale), ignorando i `#`."""
    s.write(cmd.encode() + b"\n")
    s.flush()
    lines, buf = [], b""
    end = time.time() + timeout
    while time.time() < end:
        buf += s.read(256)
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            t = line.decode("utf-8", "replace").strip()
            if not t or t.startswith("#"):
                continue
            lines.append(t)
            if t == "OK" or t.startswith("ERR"):
                return lines
    return lines


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("action", choices=["led-on", "led-off", "led-blink", "button-poll"])
    ap.add_argument("period_ms", nargs="?", default="500")
    ap.add_argument("--port")
    a = ap.parse_args()
    port = a.port or sc.find_port()
    if not port:
        print("FAIL: nessuna porta 303A")
        return 1
    s = sc.open_console(port)
    rc = 0
    try:
        if a.action == "button-poll":
            print("Tieni premuto BOOT (GPIO0) durante il polling: 10 s, una lettura ogni 0,5 s")
            seen = set()
            t0 = time.time()
            while time.time() - t0 < 10:
                r = ask(s, "button")
                print("%5.1f s  %s" % (time.time() - t0, r))
                seen.update(l for l in r if l.startswith("button="))
                time.sleep(0.5)
            print("stati visti:", sorted(seen))
        else:
            cmd = {"led-on": "led on", "led-off": "led off", "led-blink": "led blink " + a.period_ms}[a.action]
            r = ask(s, cmd)
            print("%s -> %s" % (cmd, r))
            rc = 0 if r and r[-1] == "OK" else 1
    finally:
        s.close()
    return rc


if __name__ == "__main__":
    sys.exit(main())
