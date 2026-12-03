"""Controlli automatici di T2 (spec 001) sulla board: comandi CLI `scd` sopra la libreria scd41.

Richiede l'SCD41 cablato (0x62) e il firmware bring-up con il comando `scd`. La porta si apre SOLO con
serial_console.open_console(). Comandi inviati: ping, scd state/serial/variant/stats/start/watch/selftest/stop e
alcuni comandi con argomenti errati. NON invia mai `scd persist --confirm`, `scd factory-reset --confirm`,
`scd frc`, `scd set` (scrivono EEPROM, calibrazione o configurazione).
Durata: ~1 min (il self test in misura risponde subito ERR 14: non parte).
Uso: python -P tools/hil/t2_check.py [--port COM58]
Exit code 0 solo se tutti i controlli passano.
"""
import argparse
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import serial_console as sc  # noqa: E402

results = []


def check(name, ok, detail=""):
    results.append(bool(ok))
    print("%-52s %s  %s" % (name, "PASS" if ok else "FAIL", detail))
    return ok


def transact(s, cmd, timeout=5.0):
    """Invia `cmd`; restituisce (righe di dati, riga finale). Le righe `#` si scartano."""
    s.write(cmd.encode() + b"\n")
    s.flush()
    data, final = [], None
    buf = b""
    end = time.time() + timeout
    while time.time() < end:
        buf += s.read(max(1, s.in_waiting))
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            t = line.decode("utf-8", "replace").strip()
            if not t or t.startswith("#"):
                continue
            if t == "OK" or t.startswith("ERR"):
                return data, t
            data.append(t)
    return data, final


def kv(lines):
    """Righe `chiave=valore` -> dict (una riga puo' avere piu' coppie separate da spazi)."""
    d = {}
    for line in lines:
        for tok in line.split():
            if "=" in tok:
                k, v = tok.split("=", 1)
                d[k] = v
    return d


def stats(s):
    data, fin = transact(s, "scd stats")
    d = kv(data)
    try:
        return fin, {k: int(d[k]) for k in ("transactions", "nack", "timeout", "crc_errors")}
    except (KeyError, ValueError):
        return fin, None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port")
    a = ap.parse_args()
    port = a.port or sc.find_port()
    if not port:
        print("FAIL: nessuna porta 303A")
        return 1
    print("porta", port)
    s = sc.open_console(port)

    data, fin = transact(s, "ping")
    if not check("ping preliminare", fin == "OK", fin):
        s.close()
        return 1

    data, fin = transact(s, "help")
    cmds = [l[4:] for l in data if l.startswith("cmd=")]
    check("help elenca scd", fin == "OK" and "scd" in cmds, cmds)

    # primo comando scd: apre la libreria (stop + 500 ms); dopo, il sensore e' in idle
    data, fin = transact(s, "scd state")
    check("scd state -> idle", (data, fin) == (["state=idle"], "OK"), (data, fin))

    fin0, st0 = stats(s)
    check("scd stats (prima) leggibile", fin0 == "OK" and st0 is not None, st0)

    serials = []
    for i in range(3):
        data, fin = transact(s, "scd serial")
        d = kv(data)
        serials.append(d.get("serial"))
        ok = fin == "OK" and re.fullmatch(r"0x[0-9a-f]{12}", d.get("serial", "")) is not None
        check("scd serial %d/3 formato" % (i + 1), ok, (data, fin))
    try:
        val = int(serials[0], 16)
        ok = val != 0 and val != 0xFFFFFFFFFFFF
    except (TypeError, ValueError):
        ok = False
    check("seriale != 0 e != 0xFFFFFFFFFFFF", ok, serials[0])
    check("seriale uguale nelle 3 letture", len(set(serials)) == 1, serials)

    data, fin = transact(s, "scd variant")
    d = kv(data)
    check("scd variant formato", fin == "OK" and re.fullmatch(r"0x[0-9a-f]{4}", d.get("variant", "")) is not None,
          (data, fin))

    fin1, st1 = stats(s)
    ok = (st0 is not None and st1 is not None and st1["transactions"] > st0["transactions"]
          and st1["nack"] == 0 and st1["timeout"] == 0 and st1["crc_errors"] == 0)
    check("scd stats (dopo): transazioni aumentate, 0 errori", ok, (st0, st1))

    for cmd in ("scd persist", "scd factory-reset", "scd foo"):
        data, fin = transact(s, cmd)
        check(cmd + " -> ERR 2", fin is not None and fin.startswith("ERR 2 "), (data, fin))

    # misura periodica: due letture, la prima scartata
    data, fin = transact(s, "scd start periodic")
    check("scd start periodic", (data, fin) == ([], "OK"), (data, fin))
    data, fin = transact(s, "scd state")
    check("scd state -> periodic", (data, fin) == (["state=periodic"], "OK"), (data, fin))

    data, fin = transact(s, "scd watch 2", timeout=40.0)
    rows = [kv([l]) for l in data]
    ok = fin == "OK" and len(rows) == 2
    check("scd watch 2: due righe e OK", ok, (data, fin))
    if ok:
        check("watch: prima riga discarded=1", rows[0].get("discarded") == "1", data[0])
        r = rows[1]
        try:
            co2, t, rh = int(r["co2_ppm"]), float(r["temp_c"]), float(r["rh_pct"])
            plausible = 400 <= co2 <= 5000 and 0 <= t <= 50 and 0 <= rh <= 100
        except (KeyError, ValueError):
            plausible = False
        check("watch: seconda riga discarded=0, valori plausibili", r.get("discarded") == "0" and plausible, data[1])
        try:
            ts = [int(x["t_ms"]) for x in rows]
            check("watch: t_ms crescente", ts[0] >= 0 and ts[1] > ts[0], ts)
        except (KeyError, ValueError):
            check("watch: t_ms crescente", False, data)

    data, fin = transact(s, "scd selftest")
    check("scd selftest in misura -> ERR 14", fin is not None and fin.startswith("ERR 14 "), (data, fin))

    data, fin = transact(s, "scd stop")
    check("scd stop", (data, fin) == ([], "OK"), (data, fin))
    data, fin = transact(s, "scd state")
    check("sensore in idle alla fine", (data, fin) == (["state=idle"], "OK"), (data, fin))

    data, fin = transact(s, "ping")
    check("ping finale", fin == "OK", fin)
    s.close()

    n_ok = sum(results)
    print("RISULTATO: %s (%d/%d)" % ("PASS" if all(results) else "FAIL", n_ok, len(results)))
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
