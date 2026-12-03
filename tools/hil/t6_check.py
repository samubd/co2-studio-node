"""Controlli automatici di T6 (spec 000) sulla board: bus I2C, `i2c scan`, `i2c freq` (REQ-000-09).

Richiede l'SCD41 cablato (indirizzo 0x62). La porta si apre SOLO con serial_console.open_console().
Non invia nulla all'SCD41 oltre alla probe (indirizzo + W).
Uso: python -P tools/hil/t6_check.py [--port COM58] [--scans 20]
Exit code 0 solo se tutti i controlli obbligatori passano; la fase a 400 kHz e' solo registrata.
"""
import argparse
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import serial_console as sc  # noqa: E402

LIMIT_MS = 2000
results = []


def check(name, ok, detail=""):
    results.append(bool(ok))
    print("%-44s %s  %s" % (name, "PASS" if ok else "FAIL", detail))
    return ok


def transact(s, cmd, timeout=4.0, settle=0.1):
    """Invia `cmd`; restituisce (dati, finale, durata_host_ms). Le righe `#` si scartano."""
    s.write(cmd.encode() + b"\n")
    s.flush()
    t0 = time.time()
    data, final = [], None
    buf = b""
    end = t0 + timeout
    while time.time() < end:
        buf += s.read(max(1, s.in_waiting))   # ritorna al primo byte: misura host precisa
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            t = line.decode("utf-8", "replace").strip()
            if not t or t.startswith("#"):
                continue
            if t == "OK" or t.startswith("ERR"):
                final = t
                host_ms = (time.time() - t0) * 1000
                return data, final, host_ms
            data.append(t)
    return data, final, (time.time() - t0) * 1000


def parse_scan(data):
    addrs = [l for l in data if l.startswith("addr=")]
    kv = dict(l.split("=", 1) for l in data if "=" in l and not l.startswith("addr="))
    ok_fmt = all(re.fullmatch(r"addr=0x[0-9a-f]{2}", a) for a in addrs)
    try:
        count = int(kv.get("count", "x"))
        elapsed = int(kv.get("elapsed_ms", "x"))
    except ValueError:
        return None
    return {"addrs": [a[5:] for a in addrs], "count": count, "elapsed": elapsed,
            "fmt": ok_fmt and count == len(addrs) and [l.split("=")[0] for l in data][-2:] == ["count", "elapsed_ms"]}


def scan_series(s, n, label, required):
    stats = []
    fails = 0
    others = set()
    for i in range(1, n + 1):
        data, fin, host_ms = transact(s, "i2c scan")
        p = parse_scan(data) if fin == "OK" else None
        if p is None:
            fails += 1
            print("  %s scan %2d: %s %s" % (label, i, fin, data))
            continue
        found = "0x62" in p["addrs"]
        others.update(a for a in p["addrs"] if a != "0x62")
        ok = p["fmt"] and found and p["elapsed"] < LIMIT_MS and host_ms < LIMIT_MS
        if not ok:
            fails += 1
        stats.append((p["elapsed"], host_ms))
        print("  %s scan %2d: addrs=%s fw=%d ms host=%.0f ms %s" % (label, i, p["addrs"], p["elapsed"], host_ms,
                                                                    "ok" if ok else "KO"))
    if stats:
        fw = [x[0] for x in stats]
        ho = [x[1] for x in stats]
        summary = "%d/%d ok; elapsed_ms fw min=%d max=%d, host min=%.0f max=%.0f; altri indirizzi: %s" % (
            n - fails, n, min(fw), max(fw), min(ho), max(ho), sorted(others) or "nessuno")
    else:
        summary = "%d/%d ok; nessuna risposta valida" % (n - fails, n)
    if required:
        check("%d scan a %s trovano 0x62, < 2 s" % (n, label), fails == 0, summary)
    else:
        print("INFO (non vincolante) %s: %s" % (label, summary))
    return fails == 0, summary


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port")
    ap.add_argument("--scans", type=int, default=20)
    a = ap.parse_args()
    port = a.port or sc.find_port()
    if not port:
        print("FAIL: nessuna porta 303A")
        return 1
    print("porta", port)
    s = sc.open_console(port)

    data, fin, _ = transact(s, "help")
    cmds = [l[4:] for l in data if l.startswith("cmd=")]
    check("help elenca i2c", fin == "OK" and "i2c" in cmds, cmds)

    scan_series(s, a.scans, "100 kHz", True)

    data, fin, _ = transact(s, "i2c freq 400000")
    check("i2c freq 400000", (data, fin) == (["freq=400000"], "OK"), (data, fin))
    ok400, summary400 = scan_series(s, a.scans, "400 kHz", False)

    data, fin, _ = transact(s, "i2c freq 100000")
    check("i2c freq 100000", (data, fin) == (["freq=100000"], "OK"), (data, fin))
    scan_series(s, 1, "100 kHz (dopo il ritorno)", True)

    for cmd in ("i2c freq 12345", "i2c foo", "i2c", "i2c freq", "i2c scan x", "i2c freq -100000", "i2c freq 100000 x"):
        data, fin, _ = transact(s, cmd)
        check(cmd + " -> ERR 2", (data, fin) == ([], "ERR 2 invalid_arguments"), (data, fin))

    data, fin, _ = transact(s, "ping")
    check("ping dopo i test", fin == "OK", fin)
    s.close()

    print("\nESITO 400 kHz (informativo): %s -- %s" % ("tutte ok" if ok400 else "ci sono errori", summary400))
    n_ok = sum(results)
    print("RISULTATO: %s (%d/%d)" % ("PASS" if all(results) else "FAIL", n_ok, len(results)))
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
