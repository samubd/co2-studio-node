"""Test automatico su hardware della spec 001 (bring-up SCD41), fasi A, B, C, D.

Fase A base (REQ-001-01, 02, 04, 05), B misure (06, 07, 08), C configurazione (11, 12, 13, 14, 19),
D alimentazione (03, soak di --soak-min minuti). La fase E (EEPROM, FRC) non e' implementata (T5).
Ogni controllo stampa PASS / FAIL / MANUAL / INFO con l'evidenza; il report va in
kb/tests/001-hil-report-<data>.md (sostituisce solo le sezioni delle fasi eseguite).

La porta si apre SOLO con serial_console.open_console() (DTR=1, RTS=0 prima di open()): con pyserial
"nudo" la board si riavvia in download mode (kb/troubleshooting/console-muta-riavvio-da-rts.md).
NON invia mai `scd persist --confirm`, `scd factory-reset --confirm`, `scd frc` (EEPROM / calibrazione).
Le fasi A-D scrivono solo nella RAM del sensore. Sensore lasciato in idle a fine di ogni fase.

Uso: python -P tools/hil/hil_001.py [--phases A,B,C] [--interactive] [--soak-min 30] [--port COM58]
                                     [--report PATH | --no-report] [--csv PATH]
Exit code: 0 se non ci sono FAIL (MANUAL non conta), 1 se ci sono FAIL, 2 se la board non risponde a ping
o si chiede la fase E.
"""
import argparse
import datetime
import os
import re
import sys
import time
import traceback

import serial

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import serial_console as sc  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))

# ------------------------------------------------------------------------------------------ soglie
SERIAL_READS = 50            # REQ-001-02/04: letture consecutive del seriale
CADENCE_PERIODIC_S = (4.5, 5.5)
CADENCE_LOWPOWER_S = (28.0, 32.0)
CO2_RANGE = (400, 5000)      # ppm, plausibilita'
TEMP_RANGE = (-10.0, 60.0)   # gradi C
RH_RANGE = (0.0, 100.0)      # %
MAX_STEP_PPM = 150           # salto massimo di CO2 fra letture consecutive (aria ferma)
MAX_SPAN_PPM = 250           # max - min di CO2 sulle 10 letture periodic
LOWPOWER_TOL_ABS_PPM = 100   # |media lowpower - media periodic| <= 100 ppm + 10%
LOWPOWER_TOL_REL = 0.10
BREATH_ABS_PPM = 1500        # picco assoluto (REQ-001-07)
BREATH_DELTA_PPM = 300       # picco >= baseline + 300 ppm (la stanza e' gia' ~1600 ppm)
BREATH_RH_DELTA = 2.0        # picco RH > baseline + 2 %
BREATH_RECOVERY_FRAC = 0.5   # ultima lettura <= baseline + 50% dell'escursione
SOAK_MIN_READ_FRAC = 0.95    # fase D: letture >= 95% delle attese
RECOVER_S = 10
RESET_NAMES_BAD = ("brownout",)

REQS = {
    "A": ["REQ-001-01", "REQ-001-02", "REQ-001-04", "REQ-001-05"],
    "B": ["REQ-001-06", "REQ-001-07", "REQ-001-08"],
    "C": ["REQ-001-11", "REQ-001-12", "REQ-001-13", "REQ-001-14", "REQ-001-19", "stats"],
    "D": ["REQ-001-03"],
}
PHASE_TITLES = {"A": "base", "B": "misure", "C": "configurazione", "D": "alimentazione"}


# ------------------------------------------------------------------------------------------ registro
class Phase:
    def __init__(self, name):
        self.name = name
        self.checks = {r: [] for r in REQS[name]}   # req -> [(stato, nome)]
        self.evidence = {r: [] for r in REQS[name]}
        self.log = []
        self.when = datetime.datetime.now().strftime("%Y-%m-%d %H:%M")
        self.extra = []   # righe di testo per il report (valori di fabbrica, ecc.)


CUR = None


def plog(msg):
    print(msg)
    sys.stdout.flush()
    if CUR:
        CUR.log.append(msg)


def chk(req, name, ok, detail=""):
    CUR.checks[req].append(("PASS" if ok else "FAIL", name))
    plog("[%s] %-52s %s  %s" % (req, name, "PASS" if ok else "FAIL", detail))
    return bool(ok)


def manual(req, name, detail=""):
    CUR.checks[req].append(("MANUAL", name))
    plog("[%s] %-52s MANUAL  %s" % (req, name, detail))


def info(req, name, detail=""):
    plog("[%s] %-52s INFO  %s" % (req, name, detail))


def ev(req, text):
    CUR.evidence[req].append(text)


# ------------------------------------------------------------------------------------------ seriale
def transact(s, cmd, timeout=3.0):
    """Invia `cmd`; restituisce (righe di dati, riga finale OK/ERR o None). Le righe `#` si scartano."""
    s.write(cmd.encode() + b"\n")
    s.flush()
    data = []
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
    return data, None


def kv(lines):
    """Righe `chiave=valore` (anche piu' coppie per riga, separate da spazi) -> dict."""
    d = {}
    for line in lines:
        for tok in line.split():
            if "=" in tok:
                k, v = tok.split("=", 1)
                d[k] = v
    return d


def parse_rows(data):
    """Righe di `watch` -> lista di dict {t_ms, co2, t, rh, disc}; None per righe non valide."""
    rows = []
    for line in data:
        d = kv([line])
        try:
            rows.append({"t_ms": int(d["t_ms"]), "co2": int(d["co2_ppm"]), "t": float(d["temp_c"]),
                         "rh": float(d["rh_pct"]), "disc": int(d["discarded"])})
        except (KeyError, ValueError):
            rows.append(None)
    return rows


def open_retry(port, tries=10):
    for _ in range(tries):
        try:
            return sc.open_console(port)
        except Exception as e:
            plog("  riapertura: %s" % e)
            time.sleep(0.5)
    return None


def preflight(port):
    try:
        s = sc.open_console(port)
    except Exception as e:
        print("  apertura %s: %s" % (port, e))
        return None
    for _ in range(3):
        try:
            _, r = transact(s, "ping", timeout=1.5)
        except (serial.SerialException, OSError):
            break
        if r == "OK":
            return s
    try:
        s.close()
    except Exception:
        pass
    return None


def recover(ctx):
    try:
        if ctx["s"]:
            ctx["s"].close()
    except Exception:
        pass
    ctx["s"] = None
    plog("  porta persa: ricerca della porta 303A per %d s" % RECOVER_S)
    t0 = time.time()
    while time.time() - t0 < RECOVER_S:
        p = sc.find_port()
        if p:
            time.sleep(1.0)
            s = open_retry(p, 5)
            if s:
                ctx["s"], ctx["port"] = s, p
                plog("  porta ritrovata: %s" % p)
                return True
        time.sleep(0.5)
    plog("  porta non ritrovata")
    return False


def scd(s, cmd, timeout=3.0):
    return transact(s, "scd " + cmd, timeout=timeout)


def stats(s):
    data, fin = scd(s, "stats")
    d = kv(data)
    try:
        return {k: int(d[k]) for k in ("transactions", "nack", "timeout", "crc_errors")}
    except (KeyError, ValueError):
        return None


def to_idle(s):
    """Porta il sensore in idle (best effort): sveglia se in power down, poi stop."""
    data, fin = scd(s, "state")
    if data and "power_down" in data[0]:
        scd(s, "wakeup", timeout=5.0)
    return scd(s, "stop", timeout=5.0)


def mean(xs):
    return sum(xs) / len(xs)


def summary(xs, fmt="%.2f"):
    return ("min %s, max %s, media %s" % (fmt, fmt, fmt)) % (min(xs), max(xs), mean(xs))


def cadences(rows):
    return [(rows[i + 1]["t_ms"] - rows[i]["t_ms"]) / 1000.0 for i in range(len(rows) - 1)]


def plausible(r):
    return (CO2_RANGE[0] <= r["co2"] <= CO2_RANGE[1] and TEMP_RANGE[0] <= r["t"] <= TEMP_RANGE[1]
            and RH_RANGE[0] <= r["rh"] <= RH_RANGE[1])


# ------------------------------------------------------------------------------------------ fase A
def phase_a(ctx):
    s = ctx["s"]
    ctx["a_scan_notes"] = []
    for hz in (100000, 400000):
        data, fin = transact(s, "i2c freq %d" % hz)
        chk("REQ-001-01", "i2c freq %d" % hz, fin == "OK" and "freq=%d" % hz in data, (data, fin))
        data, fin = transact(s, "i2c scan", timeout=5.0)
        addrs = [l[5:] for l in data if l.startswith("addr=")]
        chk("REQ-001-01", "i2c scan a %d Hz trova 0x62" % hz, fin == "OK" and "0x62" in addrs, (addrs, fin))
        others = [a for a in addrs if a != "0x62"]
        info("REQ-001-01", "altri indirizzi a %d Hz" % hz, others if others else "nessuno")
        ev("REQ-001-01", "%d Hz: %s" % (hz, ",".join(addrs)))
    data, fin = transact(s, "i2c freq 100000")
    chk("REQ-001-01", "ripristino i2c freq 100000", fin == "OK", (data, fin))
    nota = ("in IDF v6.1.1 la probe di `i2c scan` gira comunque a 100 kHz (vedi kb/firmware/i2c.md): "
            "la scansione a 400 kHz non prova una transazione a 400 kHz")
    ev("REQ-001-01", nota)
    CUR.extra.append("Nota REQ-001-01: " + nota + ".")

    scd(s, "stats reset")
    serials = []
    for i in range(SERIAL_READS):
        data, fin = scd(s, "serial")
        serials.append(kv(data).get("serial") if fin == "OK" else "%s" % fin)
    uniq = set(serials)
    ok_fmt = all(re.fullmatch(r"0x[0-9a-f]{12}", x or "") for x in serials)
    chk("REQ-001-04", "%d x scd serial: tutte OK, formato 0x+12 hex" % SERIAL_READS, ok_fmt, sorted(uniq)[:3])
    chk("REQ-001-04", "seriale uguale in tutte le letture", len(uniq) == 1, sorted(uniq)[:3])
    try:
        val = int(serials[0], 16)
        valid = val != 0 and val != 0xFFFFFFFFFFFF
    except (TypeError, ValueError):
        valid = False
    chk("REQ-001-04", "seriale != 0 e != 0xFFFFFFFFFFFF", valid, serials[0])
    if valid and len(uniq) == 1:
        ctx["serial"] = serials[0]
    ev("REQ-001-04", "seriale %s (%d letture uguali)" % (serials[0], serials.count(serials[0])))

    st = stats(s)
    chk("REQ-001-02", "scd stats: transactions >= %d" % SERIAL_READS, st is not None and st["transactions"] >= SERIAL_READS, st)
    chk("REQ-001-02", "scd stats: crc_errors=0", st is not None and st["crc_errors"] == 0, st)
    chk("REQ-001-02", "scd stats: nack=0, timeout=0", st is not None and st["nack"] == 0 and st["timeout"] == 0, st)
    ev("REQ-001-02", "stats dopo %d seriali: %s" % (SERIAL_READS, st))

    data, fin = scd(s, "variant")
    v = kv(data).get("variant")
    info("REQ-001-04", "scd variant", (v, fin))
    CUR.extra.append("Variante del sensore (`scd variant`): `%s`." % v)
    ev("REQ-001-04", "variant %s" % v)

    data, fin = scd(s, "selftest", timeout=25.0)
    r = kv(data).get("result")
    chk("REQ-001-05", "scd selftest result=0x0000", fin == "OK" and r == "0x0000", (data, fin))
    ev("REQ-001-05", "self test result=%s" % r)


# ------------------------------------------------------------------------------------------ fase B
def phase_b(ctx):
    s = ctx["s"]
    req = "REQ-001-06"
    data, fin = scd(s, "stop", timeout=5.0)
    data, fin = scd(s, "start periodic", timeout=5.0)
    chk(req, "scd start periodic", fin == "OK", (data, fin))
    t0 = time.time()
    data, fin = scd(s, "watch 11", timeout=5 * 11 + 15 + 20)
    plog("  watch 11 in %.1f s" % (time.time() - t0))
    for l in data:
        plog("    " + l)
    rows = parse_rows(data)
    good = fin == "OK" and len(rows) == 11 and all(rows)
    chk(req, "watch 11: 11 righe valide e OK", good, (len(rows), fin))
    per = []
    if good:
        chk(req, "prima lettura discarded=1, le altre 10 discarded=0",
            rows[0]["disc"] == 1 and all(r["disc"] == 0 for r in rows[1:]), [r["disc"] for r in rows])
        cad = cadences(rows)
        chk(req, "cadenza %.1f..%.1f s fra letture consecutive" % CADENCE_PERIODIC_S,
            all(CADENCE_PERIODIC_S[0] <= c <= CADENCE_PERIODIC_S[1] for c in cad),
            "%.2f..%.2f s" % (min(cad), max(cad)))
        per = rows[1:]
        chk(req, "valori plausibili (CO2 %d..%d, T %d..%d, RH %d..%d)" % (CO2_RANGE + TEMP_RANGE + RH_RANGE),
            all(plausible(r) for r in per), [(r["co2"], r["t"], r["rh"]) for r in per if not plausible(r)])
        co2 = [r["co2"] for r in per]
        steps = [abs(co2[i + 1] - co2[i]) for i in range(len(co2) - 1)]
        chk(req, "stabilita': salto max <= %d ppm" % MAX_STEP_PPM, max(steps) <= MAX_STEP_PPM, "salto max %d ppm" % max(steps))
        chk(req, "stabilita': max-min <= %d ppm" % MAX_SPAN_PPM, max(co2) - min(co2) <= MAX_SPAN_PPM,
            "max-min %d ppm" % (max(co2) - min(co2)))
        ev(req, "periodic, 10 letture: CO2 %s ppm; T %s C; RH %s %%; cadenza %.2f..%.2f s" % (
            summary(co2, "%.0f"), summary([r["t"] for r in per]), summary([r["rh"] for r in per]), min(cad), max(cad)))
        ctx["periodic_co2_mean"] = mean(co2)

        # INFO: read subito dopo un dato letto, senza dato pronto
        data2, fin2 = scd(s, "read")
        info(req, "scd read senza dato pronto (atteso ERR 11 nack)", (data2, fin2))
        CUR.extra.append("`scd read` subito dopo una lettura (dato non pronto): risposta `%s` (atteso `ERR 11 nack`). "
                         "Il NACK era voluto; `scd stats reset` subito dopo, per non sporcare i conteggi." % fin2)
        scd(s, "stats reset")

    # prova del respiro
    breq = "REQ-001-07"
    if not ctx["interactive"]:
        manual(breq, "prova del respiro", "richiede l'utente (--interactive)")
        ev(breq, "richiede l'utente: non eseguita")
    elif not per:
        chk(breq, "prova del respiro: serve la baseline della misura periodic", False)
    else:
        base = per[-3:]
        b_co2 = mean([r["co2"] for r in base])
        b_rh = mean([r["rh"] for r in base])
        plog("  baseline: CO2 %.0f ppm, RH %.2f %%" % (b_co2, b_rh))
        print(">>> ESPIRA verso il sensore da 20-30 cm per ~10 s, ORA <<<")
        sys.stdout.flush()
        data, fin = scd(s, "watch 36", timeout=5 * 36 + 15 + 30)
        rows2 = parse_rows(data)
        if not (fin == "OK" and len(rows2) == 36 and all(rows2)):
            chk(breq, "watch 36: 36 righe valide e OK", False, (len(rows2), fin))
        else:
            co2b = [r["co2"] for r in rows2]
            rhb = [r["rh"] for r in rows2]
            peak, peak_rh = max(co2b), max(rhb)
            plog("  CO2: %s" % co2b)
            plog("  RH: %s" % rhb)
            chk(breq, "picco CO2 > %d ppm" % BREATH_ABS_PPM, peak > BREATH_ABS_PPM, "picco %d ppm" % peak)
            chk(breq, "picco >= baseline + %d ppm" % BREATH_DELTA_PPM, peak >= b_co2 + BREATH_DELTA_PPM,
                "picco %d, baseline %.0f, delta %.0f" % (peak, b_co2, peak - b_co2))
            chk(breq, "RH in aumento (picco > baseline + %.0f %%)" % BREATH_RH_DELTA, peak_rh > b_rh + BREATH_RH_DELTA,
                "picco %.2f, baseline %.2f" % (peak_rh, b_rh))
            limit = b_co2 + BREATH_RECOVERY_FRAC * (peak - b_co2)
            chk(breq, "rientro: ultima lettura <= baseline + 50% dell'escursione", co2b[-1] <= limit,
                "ultima %d, soglia %.0f" % (co2b[-1], limit))
            ev(breq, "baseline CO2 %.0f RH %.2f; picco CO2 %d (delta %.0f), picco RH %.2f; ultima CO2 %d" % (
                b_co2, b_rh, peak, peak - b_co2, peak_rh, co2b[-1]))

    # low power
    lreq = "REQ-001-08"
    scd(s, "stop", timeout=5.0)
    data, fin = scd(s, "start lowpower", timeout=5.0)
    chk(lreq, "scd start lowpower", fin == "OK", (data, fin))
    t0 = time.time()
    data, fin = scd(s, "watch 6", timeout=30 * 6 + 70 + 30)
    plog("  watch 6 in %.1f s" % (time.time() - t0))
    for l in data:
        plog("    " + l)
    rows = parse_rows(data)
    if not (fin == "OK" and len(rows) == 6 and all(rows)):
        chk(lreq, "watch 6: 6 righe valide e OK", False, (len(rows), fin))
    else:
        chk(lreq, "watch 6: 6 righe valide e OK", True)
        chk(lreq, "prima lettura discarded=1, le altre 5 discarded=0",
            rows[0]["disc"] == 1 and all(r["disc"] == 0 for r in rows[1:]), [r["disc"] for r in rows])
        cad = cadences(rows)
        chk(lreq, "cadenza %.0f..%.0f s" % CADENCE_LOWPOWER_S,
            all(CADENCE_LOWPOWER_S[0] <= c <= CADENCE_LOWPOWER_S[1] for c in cad), "%.2f..%.2f s" % (min(cad), max(cad)))
        lp = rows[1:]
        chk(lreq, "valori plausibili", all(plausible(r) for r in lp), [(r["co2"], r["t"], r["rh"]) for r in lp])
        co2 = [r["co2"] for r in lp]
        m = mean(co2)
        ref = ctx.get("periodic_co2_mean")
        if ref is None:
            chk(lreq, "media CO2 coerente con la fase periodic", False, "nessuna media periodic")
        else:
            tol = LOWPOWER_TOL_ABS_PPM + LOWPOWER_TOL_REL * ref
            chk(lreq, "media CO2 coerente con periodic (|d| <= %d ppm + 10%%)" % LOWPOWER_TOL_ABS_PPM,
                abs(m - ref) <= tol, "lowpower %.0f, periodic %.0f, |d| %.0f, tolleranza %.0f" % (m, ref, abs(m - ref), tol))
        ev(lreq, "lowpower, 5 letture: CO2 %s ppm; T %s C; RH %s %%; cadenza %.2f..%.2f s" % (
            summary(co2, "%.0f"), summary([r["t"] for r in lp]), summary([r["rh"] for r in lp]), min(cad), max(cad)))
    scd(s, "stop", timeout=5.0)


# ------------------------------------------------------------------------------------------ fase C
PARAMS = ("temp_offset", "altitude", "asc_enabled", "asc_initial_period", "asc_standard_period", "asc_target")


def get_param(s, p):
    data, fin = scd(s, "get " + p)
    return kv(data).get(p), fin


def phase_c(ctx):
    s = ctx["s"]
    scd(s, "stop", timeout=5.0)
    scd(s, "stats reset")
    init = {}
    n15 = 0
    for p in PARAMS:
        v, fin = get_param(s, p)
        if fin == "OK":
            init[p] = v
        elif p == "asc_target" and fin and fin.startswith("ERR 15"):
            init[p] = None
            n15 += 1
        else:
            init[p] = "?"
            chk("REQ-001-11", "lettura iniziale di %s" % p, False, fin)
        info("REQ-001-11", "valore iniziale %s" % p, v if fin == "OK" else fin)
    data, fin = scd(s, "pressure")
    p0 = kv(data).get("pressure_hpa")
    info("REQ-001-12", "pressione iniziale", (p0, fin))
    CUR.extra.append("Valori iniziali (di fabbrica, letti in idle prima di ogni modifica): " + "; ".join(
        "`%s`=%s" % (p, "non supportato (ERR 15)" if init[p] is None else init[p]) for p in PARAMS)
        + "; `pressure_hpa`=%s." % p0)
    ev("REQ-001-11", "iniziali: " + ", ".join("%s=%s" % (p, init[p]) for p in PARAMS if init[p] is not None))
    ctx["c_init"] = init

    # REQ-11
    for p, val, exp in (("temp_offset", "2.0", "2.00"), ("altitude", "100", "100"), ("asc_enabled", "0", "0"),
                        ("asc_enabled", "1", "1")):
        data, fin = scd(s, "set %s %s" % (p, val))
        got = kv(data).get(p)
        v, fin2 = get_param(s, p)
        ok = fin == "OK" and fin2 == "OK" and v is not None and (
            abs(float(v) - float(exp)) < 0.01 if p == "temp_offset" else v == exp)
        chk("REQ-001-11", "set %s %s -> get %s" % (p, val, exp), ok, "set: %s %s; get: %s %s" % (got, fin, v, fin2))
    ev("REQ-001-11", "temp_offset 2.0, altitude 100, asc_enabled 0 e 1 scritti e riletti")

    # REQ-19
    areq = "REQ-001-19"
    v, fin = get_param(s, "asc_target")
    supported = None
    if fin == "OK":
        supported = True
        n_before = v
        data, fin = scd(s, "set asc_target 420")
        v2, fin2 = get_param(s, "asc_target")
        chk(areq, "ASC target supportato: set 420 -> get 420", fin == "OK" and v2 == "420", (v2, fin, fin2))
        if init["asc_target"] not in (None, "?"):
            data, fin = scd(s, "set asc_target %s" % init["asc_target"])
            v3, _ = get_param(s, "asc_target")
            chk(areq, "ripristino asc_target iniziale (%s)" % init["asc_target"], fin == "OK" and v3 == init["asc_target"], (v3, fin))
        ev(areq, "ASC target SUPPORTATO (valore iniziale %s)" % n_before)
    elif fin and fin.startswith("ERR 15"):
        supported = False
        n15 += 1
        chk(areq, "ASC target non supportato (ERR 15)", True, fin)
        ev(areq, "ASC target NON SUPPORTATO (ERR 15 not_supported, NACK del sensore)")
    else:
        chk(areq, "get asc_target: esito non previsto", False, (v, fin))
    ctx["asc_supported"] = supported
    CUR.extra.append("Supporto ASC target (Q-06): **%s**." % {True: "SI'", False: "NO", None: "indeterminato"}[supported])

    # REQ-12
    rreq = "REQ-001-12"
    data, fin = scd(s, "start periodic", timeout=5.0)
    chk(rreq, "scd start periodic", fin == "OK", (data, fin))
    data, fin = scd(s, "watch 2", timeout=45.0)
    chk(rreq, "watch 2 prima della pressione", fin == "OK" and len(data) == 2, (len(data), fin))
    data, fin = scd(s, "pressure 1013")
    chk(rreq, "scd pressure 1013 -> OK", fin == "OK", (data, fin))
    data, fin = scd(s, "pressure")
    chk(rreq, "scd pressure -> pressure_hpa=1013", fin == "OK" and kv(data).get("pressure_hpa") == "1013", (data, fin))
    data, fin = scd(s, "watch 3", timeout=60.0)
    rows = parse_rows(data)
    ok = fin == "OK" and len(rows) == 3 and all(rows)
    chk(rreq, "watch 3 dopo la pressione, senza errori", ok, (len(rows), fin))
    if ok:
        cad = cadences(rows)
        chk(rreq, "cadenza ~5 s dopo la pressione", all(CADENCE_PERIODIC_S[0] <= c <= CADENCE_PERIODIC_S[1] for c in cad),
            "%.2f..%.2f s" % (min(cad), max(cad)))
        ev(rreq, "pressure 1013 durante la misura: OK, 3 letture, cadenza %.2f..%.2f s" % (min(cad), max(cad)))
    scd(s, "stop", timeout=5.0)

    # REQ-13
    wreq = "REQ-001-13"
    data, fin = scd(s, "powerdown", timeout=5.0)
    chk(wreq, "scd powerdown", fin == "OK", (data, fin))
    data, fin = scd(s, "state")
    chk(wreq, "scd state -> power_down", fin == "OK" and kv(data).get("state") == "power_down", (data, fin))
    time.sleep(2.0)
    data, fin = scd(s, "wakeup", timeout=5.0)
    chk(wreq, "scd wakeup -> OK", fin == "OK", (data, fin))
    data, fin = scd(s, "serial")
    ser = kv(data).get("serial")
    ref = ctx.get("serial")
    if ref is None:
        ref = ser
        info(wreq, "seriale di riferimento letto qui", ref)
    chk(wreq, "seriale dopo il risveglio uguale al riferimento", fin == "OK" and ser == ref, (ser, ref))
    data, fin = scd(s, "state")
    chk(wreq, "scd state -> idle", fin == "OK" and kv(data).get("state") == "idle", (data, fin))
    ev(wreq, "power down, 2 s, wake up: seriale %s invariato, stato idle" % ser)

    # REQ-14
    qreq = "REQ-001-14"
    # il power down di REQ-13 azzera la RAM del sensore: si riscrivono i valori prima del reinit
    scd(s, "set temp_offset 2.0")
    scd(s, "set altitude 100")
    CUR.extra.append("Dopo `powerdown` + `wakeup` i parametri in RAM tornano ai valori di EEPROM (verificato: temp_offset 2.00 -> 4.00, "
                     "altitude 100 -> 0 nella prima esecuzione), quindi prima del `reinit` i valori si riscrivono.")
    tv, _ = get_param(s, "temp_offset")
    av, _ = get_param(s, "altitude")
    chk(qreq, "prima del reinit i valori modificati sono in RAM (temp_offset 2.00, altitude 100)",
        tv is not None and abs(float(tv) - 2.0) < 0.01 and av == "100", (tv, av))
    data, fin = scd(s, "reinit", timeout=5.0)
    chk(qreq, "scd reinit -> OK", fin == "OK", (data, fin))
    after = {}
    for p in PARAMS:
        if p == "asc_target" and supported is False:
            v, fin = get_param(s, p)
            if fin and fin.startswith("ERR 15"):
                n15 += 1
            chk(qreq, "asc_target ancora non supportato dopo reinit", fin is not None and fin.startswith("ERR 15"), fin)
            continue
        v, fin = get_param(s, p)
        after[p] = v
        chk(qreq, "dopo reinit %s = iniziale (%s)" % (p, init[p]), fin == "OK" and v == init[p], (v, fin))
    data, fin = scd(s, "pressure")
    info(qreq, "pressione dopo reinit", (data, fin))
    ev(qreq, "dopo reinit: " + ", ".join("%s=%s" % (p, v) for p, v in after.items()) + " (uguali ai valori iniziali)")

    # stats
    st = stats(s)
    chk("stats", "scd stats: crc_errors=0, timeout=0", st is not None and st["crc_errors"] == 0 and st["timeout"] == 0, st)
    chk("stats", "scd stats: nack = %d (attesi: i soli ERR 15 di asc_target)" % n15,
        st is not None and st["nack"] == n15, st)
    ev("stats", "fine fase: %s; NACK attesi %d (ERR 15 su asc_target)" % (st, n15))
    CUR.extra.append("Statistiche a fine fase: %s. NACK attesi: %d (i soli `get asc_target` con ERR 15)." % (st, n15))


# ------------------------------------------------------------------------------------------ fase D
def phase_d(ctx):
    s = ctx["s"]
    req = "REQ-001-03"
    soak = ctx["soak_min"]
    data, fin = transact(s, "info")
    reset0 = kv(data).get("reset_reason")
    info(req, "reset_reason iniziale", reset0)
    to_idle(s)
    scd(s, "stats reset")
    data, fin = scd(s, "start periodic", timeout=5.0)
    chk(req, "scd start periodic", fin == "OK", (data, fin))
    t_start = time.time()
    rows_all = []   # (t_s, co2, t, rh)
    errors = []
    iters = max(1, int(soak))
    port_lost = False
    for i in range(iters):
        t_w = time.time() - t_start
        try:
            data, fin = scd(s, "watch 12", timeout=5 * 12 + 15 + 20)
        except (serial.SerialException, OSError) as e:
            errors.append("porta persa: %s" % e)
            port_lost = True
            break
        rows = parse_rows(data)
        good = [r for r in rows if r]
        for r in good:
            rows_all.append((t_w + r["t_ms"] / 1000.0, r["co2"], r["t"], r["rh"]))
        if fin != "OK" or len(rows) != 12 or len(good) != 12:
            errors.append("watch %d: %s, %d righe" % (i + 1, fin, len(rows)))
        plog("  watch %d/%d: %d letture, esito %s, t=%.0f s" % (i + 1, iters, len(good), fin, time.time() - t_start))
    elapsed = time.time() - t_start
    expected = int(elapsed // 5)
    n = len(rows_all)
    if ctx.get("csv_path"):
        os.makedirs(os.path.dirname(os.path.abspath(ctx["csv_path"])), exist_ok=True)
        with open(ctx["csv_path"], "w", encoding="utf-8", newline="\n") as f:
            f.write("t_s,co2_ppm,temp_c,rh_pct\n")
            for t, co2, tc, rh in rows_all:
                f.write("%.1f,%d,%.2f,%.2f\n" % (t, co2, tc, rh))
        plog("  CSV: %s" % ctx["csv_path"])
    chk(req, "nessun errore di watch, porta sempre presente", not errors, errors)
    chk(req, "letture >= %.0f%% di quelle attese" % (SOAK_MIN_READ_FRAC * 100), n >= SOAK_MIN_READ_FRAC * expected,
        "%d su %d attese (%.0f s)" % (n, expected, elapsed))
    if not port_lost:
        data, fin = scd(s, "state")
        chk(req, "scd state resta periodic (nessun riavvio della MCU)", kv(data).get("state") == "periodic", (data, fin))
        st = stats(s)
        chk(req, "scd stats finale: nack=0 timeout=0 crc_errors=0",
            st is not None and st["nack"] == 0 and st["timeout"] == 0 and st["crc_errors"] == 0, st)
        data, fin = transact(s, "info")
        reset1 = kv(data).get("reset_reason")
        chk(req, "reset_reason finale = iniziale e != brownout", reset1 == reset0 and reset1 not in RESET_NAMES_BAD,
            "iniziale %s, finale %s" % (reset0, reset1))
    else:
        st = None
        chk(req, "controlli finali", False, "porta persa")
    if rows_all:
        co2 = [r[1] for r in rows_all]
        ev(req, "%d letture in %.0f s (attese %d); CO2 %s ppm; T %s C; RH %s %%; stats %s" % (
            n, elapsed, expected, summary(co2, "%.0f"), summary([r[2] for r in rows_all]),
            summary([r[3] for r in rows_all]), st))
    if ctx.get("csv_path"):
        try:
            rel = os.path.relpath(ctx["csv_path"], ROOT).replace("\\", "/")
        except ValueError:  # altra unita' (Windows)
            rel = ctx["csv_path"]
        CUR.extra.append("Dati: `%s` (`t_s,co2_ppm,temp_c,rh_pct`)." % rel)
    to_idle(s)


PHASES = {"A": phase_a, "B": phase_b, "C": phase_c, "D": phase_d}


# ------------------------------------------------------------------------------------------ report
def verdicts(ph):
    out = {}
    for r in REQS[ph.name]:
        res = ph.checks[r]
        ev_txt = "; ".join(ph.evidence[r])
        fails = [n for st, n in res if st == "FAIL"]
        if fails:
            out[r] = ("FAIL", ("falliti: " + "; ".join(fails) + ("; " + ev_txt if ev_txt else "")))
        elif not res:
            out[r] = ("FAIL", "nessun controllo eseguito")
        elif any(st == "MANUAL" for st, _ in res):
            out[r] = ("MANUAL", ev_txt)
        else:
            out[r] = ("PASS", ev_txt)
    return out


def section_text(ph, v, ctx, cmd):
    rows = "\n".join("| %s | %s | %s |" % (r, v[r][0], v[r][1].replace("|", "/")) for r in REQS[ph.name])
    extra = "\n".join("- " + e for e in ph.extra)
    # intestazione (firmware, stop, statistiche iniziali, seriale) gia' riportata sopra: fuori dal log
    skip = ("    t_ms=", "  REQ-", "  watch ", "  fine fase", "firmware ", "  scd stop:", "  statistiche iniziali",
            "  seriale sensore:")
    keep = [l for l in ph.log if not l.startswith(skip)]
    log = "\n".join(keep[-28:])
    return """## Fase %(n)s — %(t)s

- Eseguita: %(when)s; firmware %(fw)s; seriale sensore %(ser)s; comando `%(cmd)s`.
%(extra)s

| Requisito | Esito | Evidenza |
| :--- | :---: | :--- |
%(rows)s

```text
%(log)s
```
""" % dict(n=ph.name, t=PHASE_TITLES[ph.name], when=ph.when, fw=ctx["fw"], ser=ctx.get("serial") or "n/d",
           cmd=cmd, extra=extra, rows=rows, log=log)


def write_report(path, done, ctx, today, cmd):
    """Sostituisce solo le sezioni delle fasi eseguite; le altre del file esistente restano."""
    sections = {}
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            old = f.read()
        for m in re.finditer(r"^## Fase ([A-E]) .*?(?=^## |\Z)", old, re.S | re.M):
            sections[m.group(1)] = m.group(0).rstrip() + "\n"
    for name, (ph, v) in done.items():
        sections[name] = section_text(ph, v, ctx, cmd)
    order = sorted(sections)
    head, summ = [], []
    for n in order:
        body = sections[n]
        m = re.search(r"^- Eseguita: (.*)$", body, re.M)
        if m:
            head.append("- Fase %s: %s" % (n, m.group(1)))
        for m in re.finditer(r"^\| ((?:REQ-001-\d+)|stats) \| (PASS|FAIL|MANUAL) \|", body, re.M):
            summ.append("| %s | %s | %s |" % (m.group(1), n, m.group(2)))
    text = """---
titolo: Report HIL spec 001 del %(today)s
tag: [test, spec-001, hil, scd41]
fonti: [../../tools/hil/hil_001.py, ../../specs/001-bring-up-scd41/requirements.md, ../firmware/test-hil-001.md]
aggiornato: %(today)s
stato: verificato
---

# Report HIL spec 001 — %(today)s

Script: `tools/hil/hil_001.py`; descrizione, soglie e opzioni: [test HIL spec 001](../firmware/test-hil-001.md).
Ogni sezione contiene solo l'ultima esecuzione della fase.

%(head)s

## Riepilogo

| Requisito | Fase | Esito |
| :--- | :---: | :---: |
%(summ)s

%(sections)s""" % dict(today=today, head="\n".join(head), summ="\n".join(summ),
                       sections="\n".join(sections[n] for n in order))
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


# ------------------------------------------------------------------------------------------ main
def main():
    global CUR
    ap = argparse.ArgumentParser()
    ap.add_argument("--phases", default="A,B,C", help="fasi da eseguire, es. A,B,C (D: soak; E non implementata)")
    ap.add_argument("--interactive", action="store_true", help="abilita la prova del respiro (fase B)")
    ap.add_argument("--soak-min", type=int, default=30, help="durata della fase D in minuti (default 30)")
    ap.add_argument("--port")
    ap.add_argument("--report", help="percorso del report (default kb/tests/001-hil-report-<data>.md)")
    ap.add_argument("--no-report", action="store_true")
    ap.add_argument("--csv", help="CSV della fase D (default kb/tests/data/001-fase-d-<data>.csv; con --no-report nessuno)")
    a = ap.parse_args()
    phases = [p.strip().upper() for p in a.phases.split(",") if p.strip()]
    if "E" in phases:
        print("fase E: richiede l'utente (T5), non implementata")
        return 2
    bad = [p for p in phases if p not in PHASES]
    if bad or not phases:
        print("fasi non valide: %s" % bad)
        return 2
    phases = sorted(set(phases))
    port = a.port or sc.find_port()
    if not port:
        print("FAIL: nessuna porta 303A")
        return 1
    today = datetime.date.today().isoformat()
    s = preflight(port)
    if not s:
        print("ERRORE: la board non risponde a ping (forse in download mode: recupera con "
              "'python -m esptool --chip esp32s2 -p %s --after hard-reset chip-id')" % port)
        return 2
    csv_path = a.csv or (None if a.no_report else os.path.join(ROOT, "kb", "tests", "data", "001-fase-d-%s.csv" % today))
    ctx = {"s": s, "port": port, "fw": "n/d", "interactive": a.interactive, "soak_min": a.soak_min,
           "csv_path": csv_path, "serial": None}
    cmd = "python -P tools/hil/hil_001.py " + " ".join(sys.argv[1:])

    # preparazione: firmware, sensore in idle, statistiche iniziali, seriale
    CUR = Phase("A")
    try:
        data, fin = transact(s, "info")
        d = kv(data)
        ctx["fw"] = d.get("fw_version", "n/d")
        plog("firmware %s, reset_reason %s, porta %s" % (ctx["fw"], d.get("reset_reason"), port))
        data, fin = to_idle(s)
        plog("  scd stop: %s %s" % (data, fin))
        plog("  statistiche iniziali (prima di ogni test): %s" % stats(s))
        data, fin = scd(s, "serial")
        ser = kv(data).get("serial")
        if fin == "OK" and ser:
            ctx["serial"] = ser
        plog("  seriale sensore: %s" % ser)
    except (serial.SerialException, OSError) as e:
        plog("  preparazione: porta persa: %s" % e)
        recover(ctx)
    prep_log = CUR.log

    done = {}
    for name in phases:
        ph = CUR = Phase(name)
        ph.log.extend(prep_log if name == phases[0] else [])
        plog("=== Fase %s — %s ===" % (name, PHASE_TITLES[name]))
        if ctx["s"] is None:
            for r in REQS[name]:
                chk(r, "porta non disponibile", False)
        else:
            try:
                PHASES[name](ctx)
            except (serial.SerialException, OSError) as e:
                reqs = REQS[name]
                chk(reqs[0], "porta persa: %s" % e, False, "porta persa: %s" % e)
                recover(ctx)
            except Exception as e:  # bug dello script o risposta imprevista
                chk(REQS[name][0], "eccezione: %r" % e, False, traceback.format_exc().splitlines()[-3:])
            finally:
                if ctx["s"]:
                    try:
                        data, fin = to_idle(ctx["s"])
                        plog("  fine fase: scd stop -> %s" % fin)
                    except Exception as e:
                        plog("  fine fase: scd stop fallito: %s" % e)
        done[name] = (ph, verdicts(ph))
        for r in REQS[name]:
            plog("  %-11s %-7s %s" % (r, done[name][1][r][0], done[name][1][r][1][:200]))
    CUR = None

    if ctx["s"]:
        try:
            ctx["s"].close()
        except Exception:
            pass
    fails = [r for n in done for r in REQS[n] if done[n][1][r][0] == "FAIL"]
    print("")
    print("%-12s %-7s %s" % ("Requisito", "Esito", "Evidenza"))
    for n in done:
        for r in REQS[n]:
            print("%-12s %-7s %s" % (r, done[n][1][r][0], done[n][1][r][1]))
    print("RISULTATO: %s" % ("FAIL (%s)" % ", ".join(fails) if fails else "OK (nessun FAIL)"))
    if not a.no_report:
        path = a.report or os.path.join(ROOT, "kb", "tests", "001-hil-report-%s.md" % today)
        write_report(path, done, ctx, today, cmd)
        print("report:", path)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
