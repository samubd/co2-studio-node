"""Smoke test della CLI sulla board (T4, spec 000): help, ping, comando sconosciuto, riga troppo lunga, CRLF.

La porta si apre SOLO con serial_console.open_console() (DTR=1, RTS=0 prima di open()): con pyserial
"nudo" la board si riavvia in download mode (kb/troubleshooting/console-muta-riavvio-da-rts.md).
Uso: python -P tools/hil/cli_smoke.py [--port COM58]
Exit code 0 solo se tutti i controlli passano.
"""
import argparse
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import serial_console as sc  # noqa: E402


def read_response(s, timeout=2.0):
    """Legge righe fino alla riga finale OK/ERR; restituisce (righe_dati, finale). Ignora le righe `#`."""
    end = time.time() + timeout
    buf = b""
    data = []
    while time.time() < end:
        buf += s.read(256)
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            text = line.decode("utf-8", "replace").strip()
            if not text or text.startswith("#"):
                continue
            if text == "OK" or text.startswith("ERR"):
                return data, text
            data.append(text)
    return data, None


def send(s, raw):
    s.write(raw)
    s.flush()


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
    results = []

    def check(name, got, expected):
        ok = got == expected
        results.append(ok)
        print("%-34s %s  (atteso %r, ottenuto %r)" % (name, "PASS" if ok else "FAIL", expected, got))

    # help: cmd=<nome> per ogni comando, poi OK
    send(s, b"help\n")
    data, fin = read_response(s)
    check("help finale", fin, "OK")
    check("help contiene cmd=help/ping", all(c in data for c in ("cmd=help", "cmd=ping")), True)
    check("help solo righe cmd=", all(d.startswith("cmd=") for d in data), True)
    print("  comandi:", data)

    send(s, b"ping\n")
    check("ping", read_response(s), ([], "OK"))

    send(s, b"pippo\n")
    check("comando sconosciuto", read_response(s), ([], "ERR 1 unknown_command"))

    send(s, b"ping extra\n")
    check("argomenti errati", read_response(s), ([], "ERR 2 invalid_arguments"))

    # riga di 200 caratteri: ERR 3 una sola volta, poi ping funziona
    send(s, b"a" * 200 + b"\n")
    check("riga 200 car.: ERR 3", read_response(s), ([], "ERR 3 line_too_long"))
    send(s, b"ping\n")
    check("ping dopo riga lunga", read_response(s), ([], "OK"))
    # nessuna seconda risposta spuria
    check("nessuna risposta in piu'", read_response(s, timeout=0.5), ([], None))

    send(s, b"ping\r\n")
    check("ping con CRLF", read_response(s), ([], "OK"))
    check("nessuna risposta per il LF", read_response(s, timeout=0.5), ([], None))

    send(s, b"\n\r\n  \n")
    check("righe vuote: nessuna risposta", read_response(s, timeout=0.5), ([], None))

    s.close()
    ok = all(results)
    print("RISULTATO: %s (%d/%d)" % ("PASS" if ok else "FAIL", sum(results), len(results)))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
