"""Provisioning del nodo via USB: invia `config.toml` alla board tramite la CLI (spec 002, T2).

Flusso: legge il TOML (tomllib), valida sezioni, chiavi e tipi PRIMA di aprire la porta, poi
`ping`, un `config set` / `config setx` per chiave (si ferma al primo ERR), `config save`; se la board
riporta `changed=...network...` la porta viene chiusa, si attende il riavvio (max 20 s) e si riapre con
`ping`; infine `config get` stampato a video con i valori riservati (password, SSID, host e utente MQTT, ip/gateway/dns)
mascherati `***` per chiave.

Le stringhe si inviano sempre con `config setx <chiave> <hex>` (UTF-8 in esadecimale minuscolo).
I valori riservati (password, SSID, host e utente MQTT, ip/gateway/dns) non vengono MAI stampati: nei comandi
appaiono come `***` (anche in esadecimale) e nelle righe di `config get` sono mascherati per chiave.

La porta si apre SOLO con serial_console.open_console() (DTR=1, RTS=0 prima di open()): con pyserial
"nudo" la board si riavvia in download mode (kb/troubleshooting/console-muta-riavvio-da-rts.md).

Uso (dalla radice del repo):
  python -P tools/provision.py [--config config.toml] [--port COM58] [--dry-run] [--no-save]
Exit code: 0 ok, 1 errore della board o della porta, 2 errore del file o degli argomenti.
"""
import argparse
import sys
import time
import tomllib
from pathlib import Path

import serial
import serial.tools.list_ports as list_ports

RADICE = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(RADICE / "tools" / "hil"))
import serial_console  # noqa: E402

# Sezione -> chiave -> tipo. Il nome completo della chiave e' "sezione.chiave".
SCHEMA = {
    "wifi": {"ssid": "str", "password": "str"},
    "net": {"hostname": "str", "ip": "str", "netmask": "str", "gateway": "str", "dns": "str"},
    "mqtt": {"host": "str", "port": "int", "username": "str", "password": "str", "base_topic": "str"},
    "sensor": {
        "measure_mode": "str",
        "temp_offset_c": "float",
        "altitude_m": "int",
        "asc_enabled": "bool",
        "asc_target_ppm": "int",
        "asc_initial_period_h": "int",
        "asc_standard_period_h": "int",
    },
    "telemetry": {"publish_interval_s": "int"},
    "ha": {"discovery": "bool"},
}
SEGRETI = ("wifi.password", "mqtt.password")
# Chiavi riservate (repo pubblico): il valore non si stampa mai (si invia comunque alla board).
RISERVATE = SEGRETI + ("wifi.ssid", "mqtt.host", "mqtt.username", "net.ip", "net.gateway", "net.dns")
MASCHERA = "***"
TIMEOUT_CMD = 3.0
TIMEOUT_RIAVVIO_PORTA_SPARITA = 3.0
TIMEOUT_RIAVVIO_RICOMPARSA = 20.0


class ErroreFile(Exception):
    """Errore di file o di argomenti: exit code 2."""

    def __init__(self, messaggi):
        super().__init__("; ".join(messaggi))
        self.messaggi = messaggi


def tipo_valido(tipo, valore):
    if tipo == "str":
        return isinstance(valore, str)
    if tipo == "bool":
        return isinstance(valore, bool)
    if tipo == "int":
        return isinstance(valore, int) and not isinstance(valore, bool)
    if tipo == "float":
        return isinstance(valore, (int, float)) and not isinstance(valore, bool)
    return False


def leggi_config(percorso):
    """Legge e valida il TOML. Restituisce (lista di comandi, lista di segreti in chiaro)."""
    try:
        with open(percorso, "rb") as f:
            dati = tomllib.load(f)
    except FileNotFoundError:
        raise ErroreFile([f"file non trovato: {percorso}"])
    except tomllib.TOMLDecodeError as e:
        raise ErroreFile([f"TOML non valido in {percorso}: {e}"])

    errori = []
    comandi = []
    for sezione, contenuto in dati.items():
        if sezione not in SCHEMA:
            errori.append(f"sezione sconosciuta [{sezione}]")
            continue
        if not isinstance(contenuto, dict):
            errori.append(f"[{sezione}] non e' una sezione TOML")
            continue
        for chiave_corta, valore in contenuto.items():
            chiave = f"{sezione}.{chiave_corta}"
            if chiave_corta not in SCHEMA[sezione]:
                errori.append(f"chiave sconosciuta {chiave}")
                continue
            tipo = SCHEMA[sezione][chiave_corta]
            if not tipo_valido(tipo, valore):
                errori.append(f"{chiave}: tipo {type(valore).__name__} invece di {tipo}")
                continue
            if tipo == "float":
                valore = float(valore)
            comandi.append({"chiave": chiave, "tipo": tipo, "valore": valore})
    if errori:
        raise ErroreFile(errori)

    segreti = [c["valore"] for c in comandi if c["chiave"] in SEGRETI and c["valore"]]
    return comandi, segreti


def comando_set(c, mascherato=False):
    """Riga di comando per una chiave. Con `mascherato`, i valori riservati diventano `***` (anche in hex)."""
    chiave, tipo, valore = c["chiave"], c["tipo"], c["valore"]
    if tipo == "str":
        if mascherato and chiave in RISERVATE:
            return f"config setx {chiave} {MASCHERA}"
        return f"config setx {chiave} {valore.encode('utf-8').hex()}"
    if tipo == "bool":
        return f"config set {chiave} {'true' if valore else 'false'}"
    if tipo == "float":
        return f"config set {chiave} {valore!r}"
    return f"config set {chiave} {valore}"


def maschera_riga_config(riga):
    """Riga `chiave=valore` di `config get`: se la chiave e' riservata e il valore non e' vuoto, lo sostituisce
    con `***` (per chiave, non per sottostringa). Le altre righe restano invariate."""
    chiave, sep, valore = riga.partition("=")
    if sep and chiave.strip() in RISERVATE and valore.strip():
        return f"{chiave}={MASCHERA}"
    return riga


def redige(testo, segreti):
    """Sostituisce i segreti (in chiaro e in hex) con `***` in un testo qualsiasi."""
    for s in segreti:
        for forma in (s, s.encode("utf-8").hex()):
            testo = testo.replace(forma, MASCHERA)
    return testo


def transact(s, cmd, timeout=TIMEOUT_CMD):
    """Invia `cmd`; restituisce (righe di dati, riga finale OK/ERR o None). Le righe `#` si scartano."""
    s.write(cmd.encode() + b"\n")
    s.flush()
    dati = []
    buf = b""
    fine = time.time() + timeout
    while time.time() < fine:
        buf += s.read(max(1, s.in_waiting))
        while b"\n" in buf:
            riga, buf = buf.split(b"\n", 1)
            t = riga.decode("utf-8", "replace").strip()
            if not t or t.startswith("#"):
                continue
            if t == "OK" or t.startswith("ERR"):
                return dati, t
            dati.append(t)
    return dati, None


def esito_ok(fin):
    """None se la riga finale e' OK; altrimenti il motivo (ERR o nessuna risposta)."""
    if fin == "OK":
        return None
    if fin is None:
        return "nessuna risposta entro il timeout"
    return fin


def porta_presente(nome):
    return any(p.device == nome for p in list_ports.comports())


def riapri(porta_orig, usa_orig, scadenza, segreti):
    """Riapre la porta dopo il riavvio e fa `ping`, riprovando fino a `scadenza`.

    Restituisce (serial, nome porta) oppure (None, None) se scade il tempo.
    """
    while time.time() < scadenza:
        candidato = porta_orig if porta_presente(porta_orig) else None
        if candidato is None and not usa_orig:
            candidato = serial_console.find_port()
        if candidato is None:
            time.sleep(0.3)
            continue
        try:
            s = serial_console.open_console(candidato)
        except serial.SerialException:
            time.sleep(0.5)
            continue
        dati, fin = transact(s, "ping")
        if esito_ok(fin) is None:
            return s, candidato
        s.close()
        time.sleep(0.3)
    return None, None


def attendi_assenza(nome, timeout):
    """True se la porta sparisce entro `timeout` secondi."""
    fine = time.time() + timeout
    while time.time() < fine:
        if not porta_presente(nome):
            return True
        time.sleep(0.1)
    return False


def stampa_piano(comandi, no_save):
    print("Piano (dry-run: porta NON aperta, nessun comando inviato):")
    print("  ping")
    for c in comandi:
        valore_umano = ""
        if c["tipo"] == "str" and c["chiave"] not in RISERVATE:
            valore_umano = f'  # "{c["valore"]}"'
        print(f"  {comando_set(c, mascherato=True)}{valore_umano}")
    if no_save:
        print("  (--no-save: niente config save)")
    else:
        print("  config save")
        print("  (se la board riporta changed=...network...: riavvio, attesa e ping)")
    print("  config get")


def esegui(args, comandi, segreti):
    porta = args.port or serial_console.find_port()
    if not porta:
        print("ERRORE: nessuna board trovata (VID 303A). Collegala o usa --port.", file=sys.stderr)
        return 1

    try:
        s = serial_console.open_console(porta)
    except serial.SerialException as e:
        print(f"ERRORE: apertura della porta {porta} fallita: {e}", file=sys.stderr)
        return 1

    try:
        dati, fin = transact(s, "ping")
        if esito_ok(fin):
            print(f"ERRORE: ping non riuscito: {esito_ok(fin)}", file=sys.stderr)
            return 1
        print(f"Board su {porta}: ping OK")

        for i, c in enumerate(comandi, 1):
            riga = comando_set(c)
            dati, fin = transact(s, riga)
            motivo = esito_ok(fin)
            if motivo:
                print(f"ERRORE su {c['chiave']}: {redige(motivo, segreti)}", file=sys.stderr)
                print("Nessuna modifica salvata (config save non eseguito).", file=sys.stderr)
                return 1
            print(f"[{i}/{len(comandi)}] {comando_set(c, mascherato=True)} -> OK")

        changed = "none"
        if args.no_save:
            print("ATTENZIONE: --no-save, le modifiche restano in RAM e non sono salvate in NVS.")
        else:
            dati, fin = transact(s, "config save", timeout=5.0)
            motivo = esito_ok(fin)
            if motivo:
                print(f"ERRORE config save: {redige(motivo, segreti)}", file=sys.stderr)
                return 1
            for riga in dati:
                if riga.startswith("changed="):
                    changed = riga.split("=", 1)[1].strip()
            print(f"config save -> OK (changed={changed})")

        if "network" in changed.split(","):
            # il riavvio parte ~200-300 ms dopo l'OK: chiudere prima manda la board in download mode
            time.sleep(1.5)
            s.close()
            print("Chiavi di rete modificate: attendo il riavvio della board...")
            sparita = attendi_assenza(porta, TIMEOUT_RIAVVIO_PORTA_SPARITA)
            if not sparita:
                print("La porta non e' sparita entro 3 s: riavvio non rilevato, riapro e verifico.")
            scadenza = time.time() + TIMEOUT_RIAVVIO_RICOMPARSA
            s, porta = riapri(porta, args.port is not None, scadenza, segreti)
            if s is None:
                print("ERRORE: la board non e' tornata disponibile entro 20 s dopo il riavvio.", file=sys.stderr)
                return 1
            print(f"Board riavviata e di nuovo su {porta}: ping OK")

        dati, fin = transact(s, "config get")
        motivo = esito_ok(fin)
        if motivo:
            print(f"ERRORE config get: {redige(motivo, segreti)}", file=sys.stderr)
            return 1
        print("--- config get ---")
        for riga in dati:
            print(redige(maschera_riga_config(riga), segreti))
        print("Provisioning completato.")
        return 0
    except serial.SerialException as e:
        print(f"ERRORE sulla porta seriale: {e}", file=sys.stderr)
        return 1
    finally:
        if s is not None and s.is_open:
            s.close()


def main(argv=None):
    ap = argparse.ArgumentParser(description="Invia config.toml alla board via USB (spec 002).")
    ap.add_argument("--config", default=str(RADICE / "config.toml"), help="file TOML (default: config.toml alla radice)")
    ap.add_argument("--port", help="porta seriale (default: rilevamento automatico VID 303A)")
    ap.add_argument("--dry-run", action="store_true", help="stampa i comandi senza aprire la porta")
    ap.add_argument("--no-save", action="store_true", help="non eseguire config save")
    args = ap.parse_args(argv)

    try:
        comandi, segreti = leggi_config(Path(args.config))
    except ErroreFile as e:
        for m in e.messaggi:
            print(f"ERRORE file: {m}", file=sys.stderr)
        return 2

    if args.dry_run:
        stampa_piano(comandi, args.no_save)
        return 0
    return esegui(args, comandi, segreti)


if __name__ == "__main__":
    sys.exit(main())
