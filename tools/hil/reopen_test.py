"""Test di riapertura della console: N cicli open -> ping -> OK -> close (+ pippo -> ERR 1 in un ciclo).

Se nell'output compaiono righe `# hb ... boot=N` verifica che `boot` resti costante fra i cicli.
Uso: python -P tools/hil/reopen_test.py [--port COM58] [--cycles 5]
"""
import argparse
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import serial_console as sc  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port")
    ap.add_argument("--cycles", type=int, default=5)
    a = ap.parse_args()
    port = a.port or sc.find_port()
    if not port:
        print("FAIL: nessuna porta 303A")
        return 1
    print("porta", port)
    ok = True
    boots = []
    for i in range(1, a.cycles + 1):
        s = sc.open_console(port)
        # raccoglie un po' di output per le righe hb (se il firmware le stampa)
        t_end = time.time() + 1.5
        seen = b""
        while time.time() < t_end:
            seen += s.read(256)
        cmds = [("ping", "OK")] + ([("pippo", "ERR 1 unknown_command")] if i == 3 else [])
        for cmd, exp in cmds:
            r = sc.command(s, cmd)
            good = r == exp
            ok &= good
            print("ciclo %d %-5s -> %r %s" % (i, cmd, r, "PASS" if good else "FAIL"))
        s.close()
        m = re.findall(rb"boot=(\d+)", seen)
        if m:
            boots.append(int(m[-1]))
        time.sleep(1)
    if boots:
        const = len(set(boots)) == 1
        print("boot per ciclo:", boots, "costante" if const else "NON COSTANTE")
        ok &= const
    else:
        print("nessuna riga hb: controllo boot saltato")
    print("RISULTATO:", "PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
