"""Test su hardware della spec 002 (nodo base, firmware `node`): fasi A, B e C (soak).

A  automatica (~20 min): REQ-002-01...12.
B  con l'utente (--interactive, ~5 min): pulsante BOOT (REQ-13), LED (REQ-14), facoltativo scollegamento
   del sensore con --unplug-sensor (REQ-10).
C  soak di 2 h (REQ-15) in due tempi, senza processi attivi nel frattempo: --soak-start salva uno
   snapshot (kb/tests/data/002-soak-<data>.json) e termina; --soak-end (>= 2 h dopo) lo confronta.

Si basa SOLO sul "Contratto dei comandi" di specs/002-nodo-base/design.md.

REGOLE DELLA PORTA: si apre SOLO con serial_console.open_console() (DTR=1, RTS=0 prima di open()); con
pyserial "nudo" la board va in download mode. Dopo l'OK di un comando che riavvia (reboot, config reset
--confirm, config save con changed=...network...) si attende ~1 s PRIMA di chiudere la porta (il riavvio
parte 200-300 ms dopo). Prima di lanciare tools/provision.py la porta propria si chiude; dopo si riapre.

RISERVATEZZA: config.toml (escluso da git) non e' letto da questo script: lo legge provision.py, di cui
non si riporta l'output. SSID, password e host del broker non vengono stampati ne' scritti nel report.
La password sbagliata del test del backoff e' una stringa casuale, non derivata da quella vera.

RECUPERO: se la console e' muta dopo un riavvio senza host (ping senza risposta) si usa recover_console():
reboot alla cieca con la porta aperta 3 s, chiusura, ~2 s, riapertura; ogni uso e' contato nel report.

Uso: python -P tools/hil/hil_002.py [--phases A,B] [--steps NOMI] [--interactive] [--unplug-sensor] [--port COM58]
                                    [--config config.toml] [--report PATH | --no-report]
                                    [--soak-start | --soak-end] [--soak-file PATH]
Exit code: 0 senza FAIL (MANUAL non conta), 1 con FAIL, 2 se la board non risponde o gli argomenti
sono sbagliati/incoerenti (in tal caso la porta non viene aperta, salvo il ping che fallisce).
"""
import argparse
import datetime
import glob
import json
import os
import re
import secrets
import subprocess
import sys
import time
import traceback

import serial

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import serial_console as sc  # noqa: E402
from hil_001 import transact, kv  # noqa: E402  (helper di hil_001: nessun effetto collaterale all'import)

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
PROVISION = os.path.join(ROOT, "tools", "provision.py")

# ------------------------------------------------------------------------------------------ soglie
CO2_RANGE = (400, 5000)
RUN_TIMEOUT_S = 60           # stato running dopo provisioning / wifi_drop
AVG_WAIT_S = 75              # attesa della media con intervallo 30 s
AVG_SAMPLES = (4, 6)
AVG_TOL_PPM = 150
RECOVERY_WAIT_S = 30
FAULT_WAIT_S = 120
FAULT_CLEAR_S = 180
FRC_TIMEOUT_S = 240
FRC_MAX_CORR = 50
FRC_MIN_WAIT_S = 180
BACKOFF_WATCH_S = 55
BACKOFF_EXPECT = (5, 10, 30)
WDT_GONE_S = 45
MDNS_TRIES = 3              # tentativi del ping mDNS
CLOSED_S = 180              # durata del passo "porta chiusa"
BACK_S = 30                  # attesa della ricomparsa della porta
USER_TIMEOUT_S = 120         # attesa per ogni azione dell'utente (fase B)
SHORT_WINDOW_S = 20          # finestra di osservazione per la pressione breve (nessun evento atteso)
SOAK_MIN_H = 2.0
SOAK_UPTIME_SLACK_S = 120
SOAK_HEAP_LOSS = 4096
SOAK_AGE_SLACK_S = 60

REQS = {
    "A": ["REQ-002-%02d" % i for i in range(1, 13)],
    "B": ["REQ-002-13", "REQ-002-14", "REQ-002-10"],
    "C": ["REQ-002-15"],
}
PHASE_TITLES = {"A": "automatica", "B": "con l'utente", "C": "soak"}
LOG_LINES = {"A": 36, "B": 60, "C": 8}   # tetto delle righe di log per fase nel report (il report resta ~150 righe)
SKIPPED = "NON ESEGUITO"

# ------------------------------------------------------------------------------------------ registro
SECRETS = []   # stringhe da non scrivere mai (password casuale del test, in chiaro e in hex)
REPLACEMENTS = []   # coppie (testo, sostituto) applicate da redact() prima della maschera degli IP (usate da hil_003: host del broker -> <broker>)
CUR = None


class Phase:
    def __init__(self, name):
        self.name = name
        self.checks = {r: [] for r in REQS[name]}
        self.evidence = {r: [] for r in REQS[name]}
        self.log = []
        self.when = datetime.datetime.now().strftime("%Y-%m-%d %H:%M")
        self.extra = []
        self.partial = False   # True con --steps: i requisiti senza controlli sono NON ESEGUITO, non FAIL


IP_RE = re.compile(r"(?<![\d.])\d{1,3}(?:\.\d{1,3}){3}(?![\d.])")
RECOVERIES = {"n": 0, "esptool": 0}   # quante volte e' servito il recupero della console


def redact(text):
    for sct in SECRETS:
        text = text.replace(sct, "***")
    for old, new in REPLACEMENTS:
        text = text.replace(old, new)
    return IP_RE.sub("<ip>", text)   # repo pubblico: nessun indirizzo IPv4 in output e report


def plog(msg):
    msg = redact(str(msg))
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
    CUR.evidence[req].append(redact(text))


def prompt(msg):
    plog("")
    plog(">>> %s <<<" % msg)


# ------------------------------------------------------------------------------------------ parsing puro
LOG_RE = re.compile(r"t_ms=(\d+)\s+msg=(.*)")
TENT_RE = re.compile(r"wifi: tentativo (\d+) fra (\d+) s")


def parse_log(lines):
    """Righe di `log` -> [(t_ms, testo)]; le righe non valide si scartano."""
    out = []
    for line in lines:
        m = LOG_RE.match(line.strip())
        if m:
            out.append((int(m.group(1)), m.group(2).strip()))
    return out


def since_last_boot(events):
    """Eventi dell'ultimo avvio (dall'ultimo `boot reset_reason=`); tutti se non c'e'."""
    idx = [i for i, (_, m) in enumerate(events) if m.startswith("boot reset_reason=")]
    return events[idx[-1]:] if idx else events


def backoff_delays(events):
    """Ritardi `s` dei messaggi `wifi: tentativo <n> fra <s> s`, nell'ordine."""
    out = []
    for _, m in events:
        r = TENT_RE.search(m)
        if r:
            out.append(int(r.group(2)))
    return out


def in_order(delays, want=BACKOFF_EXPECT):
    """True se `want` compare come sottosequenza ordinata di `delays`."""
    it = iter(delays)
    return all(any(d == w for d in it) for w in want)


def has_event(events, prefix, t_min=-1):
    return any(t > t_min and m.startswith(prefix) for t, m in events)


def detect_reset(up_prev, up, state, state0, events):
    """Riconosce il reset da pulsante (puro). events = eventi del log successivi a t0. Restituisce una stringa
    che dice come e' stato riconosciuto, o None. La porta USB non sparisce al riavvio: contano l'evento,
    uptime_s che torna indietro, lo stato unprovisioned (se prima non lo era)."""
    if any(m.startswith("pulsante: reset config") for _, m in events):
        return "evento 'pulsante: reset config'"
    if up is not None and up_prev is not None and up < up_prev:
        return "uptime_s tornato indietro (%.0f -> %.0f s): riavvio" % (up_prev, up)
    if state == "unprovisioned" and state0 != "unprovisioned":
        return "state=unprovisioned"
    return None


def button_summary(events):
    """Eventi `pulsante:` (puro): restituisce (testo, durata attesa->annullato in s o None)."""
    evs = [(t, m) for t, m in events if m.startswith("pulsante:")]
    if not evs:
        return "nessun evento del pulsante: BOOT non premuto o premuto meno di 5 s", None
    txt = "; ".join("t_ms=%d %s" % (t, m) for t, m in evs)
    wait = next((t for t, m in evs if m.startswith("pulsante: attesa reset")), None)
    canc = next((t for t, m in evs if m.startswith("pulsante: annullato") and (wait is None or t >= wait)), None)
    dur = (canc - wait) / 1000.0 if wait is not None and canc is not None else None
    return txt, dur


def select_steps(all_steps, only):
    """Passi di all_steps i cui nomi sono in `only` (esatti, senza distinzione di maiuscole), nell'ordine canonico."""
    names = {o.lower() for o in only}
    return [s for s in all_steps if s[0].lower() in names]


def select_log(keep, maxn, tail):
    """Righe di log per il report (puro): tutte se <= maxn; altrimenti tutti i prompt (>>>) e le righe FAIL/MANUAL
    piu' le ultime `tail`, nell'ordine originale e al massimo maxn (si scartano prima le piu' vecchie)."""
    if len(keep) <= maxn:
        return list(keep)
    def important(l):
        return l.startswith(">>>") or (l.startswith("[REQ-002-") and (" FAIL  " in l or " MANUAL  " in l))
    idx = {i for i, l in enumerate(keep) if important(l)} | set(range(max(0, len(keep) - tail), len(keep)))
    return [keep[i] for i in sorted(idx)][-maxn:]


def num(d, key):
    try:
        return float(d[key])
    except (KeyError, ValueError, TypeError):
        return None


def changed_groups(data):
    for line in data:
        for tok in line.split():
            if tok.startswith("changed="):
                return [g for g in tok.split("=", 1)[1].split(",") if g]
    return []


# ------------------------------------------------------------------------------------------ porta
def open_retry(port, tries=10):
    for _ in range(tries):
        try:
            return sc.open_console(port)
        except Exception as e:
            plog("  riapertura: %s" % e)
            time.sleep(0.5)
    return None


def ping_ok(s, tries=8):
    for _ in range(tries):
        try:
            _, r = transact(s, "ping", timeout=1.5)
        except (serial.SerialException, OSError):
            return False
        if r == "OK":
            return True
    return False


def close(ctx):
    try:
        if ctx.get("s"):
            ctx["s"].close()
    except Exception:
        pass
    ctx["s"] = None


def _blind_reboot_reopen(ctx, p):
    """Apre la porta, invia `reboot` alla cieca, la tiene aperta 3 s, la chiude, attende ~2 s, riapre e fa ping
    (fino a 25 s). True se la console risponde."""
    s = open_retry(p, 5)
    if s:
        try:
            s.write(b"reboot\n")
            s.flush()
            time.sleep(3.0)
        except (serial.SerialException, OSError):
            pass
        finally:
            try:
                s.close()
            except Exception:
                pass
    time.sleep(2.0)
    end = time.time() + 25
    while time.time() < end:
        p = ctx.get("port_arg") or sc.find_port()
        if p:
            s = open_retry(p, 3)
            if s:
                if ping_ok(s, 4):
                    ctx["s"], ctx["port"] = s, p
                    return True
                try:
                    s.close()
                except Exception:
                    pass
        time.sleep(1.0)
    return False


def _esptool_reset(p):
    """Download mode (ROM) o console irrecuperabile: `esptool chip-id --after hard-reset` con la porta chiusa da noi.
    True se esptool esce con 0."""
    cmd = [sys.executable, "-m", "esptool", "--chip", "esp32s2", "-p", p, "--after", "hard-reset", "chip-id"]
    try:
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=30, cwd=ROOT)
    except (subprocess.TimeoutExpired, OSError) as e:
        plog("  esptool: %s" % type(e).__name__)
        return False
    if r.returncode != 0:
        tail = [redact(l) for l in (r.stderr or r.stdout).strip().splitlines()[-2:]]
        plog("  esptool exit %d: %s" % (r.returncode, " | ".join(tail)))
        return False
    return True


def recover_console(ctx, port=None):
    """Console USB muta dopo un riavvio senza host (kb/firmware/resilienza.md): `reboot` alla cieca con porta aperta
    3 s, riapertura e ping. Se ancora muta (es. download mode ROM) esegue UNA volta la procedura con esptool
    (porta chiusa), attende ~3 s, `reboot` alla cieca e riapertura. True se la console risponde."""
    RECOVERIES["n"] += 1
    plog("  RECUPERO console #%d: reboot alla cieca con porta aperta 3 s" % RECOVERIES["n"])
    p = port or ctx.get("port_arg") or sc.find_port()
    if not p:
        return False
    close(ctx)
    if _blind_reboot_reopen(ctx, p):
        plog("  console recuperata")
        return True
    RECOVERIES["esptool"] += 1
    plog("  RECUPERO con esptool #%d: chip-id --after hard-reset (porta chiusa)" % RECOVERIES["esptool"])
    p = ctx.get("port_arg") or sc.find_port() or p
    if not _esptool_reset(p):
        return False
    time.sleep(3.0)
    p = ctx.get("port_arg") or sc.find_port() or p
    if _blind_reboot_reopen(ctx, p):
        plog("  console recuperata (dopo esptool)")
        return True
    return False


def ensure(ctx, timeout=BACK_S):
    """Garantisce una porta aperta e con ping OK; la riapre se serve. Se la porta c'e' ma `ping` non risponde
    per due tentativi di fila (console muta) esegue il recupero della console."""
    s = ctx.get("s")
    if s is not None and s.is_open:
        return True
    end = time.time() + timeout
    mute = 0
    while time.time() < end:
        p = ctx.get("port_arg") or sc.find_port()
        if p:
            s = open_retry(p, 3)
            if s:
                if ping_ok(s):
                    ctx["s"], ctx["port"] = s, p
                    return True
                try:
                    s.close()
                except Exception:
                    pass
                mute += 1
                if mute >= 2:
                    if recover_console(ctx, p):
                        return True
                    break
        time.sleep(0.5)
    ctx["s"] = None
    return False


def reboot_wait(ctx, gone_s=6.0):
    """Dopo l'OK di un comando che riavvia: ~1,5 s, chiude, attende sparizione e ricomparsa, riapre, ping."""
    time.sleep(1.5)
    close(ctx)
    t0 = time.time()
    while time.time() - t0 < gone_s and sc.find_port():
        time.sleep(0.1)
    if sc.find_port():
        plog("  la porta non e' sparita entro %.0f s: riapro comunque" % gone_s)
    ok = ensure(ctx, BACK_S)
    plog("  riavvio: board %s dopo %.0f s" % ("di nuovo raggiungibile" if ok else "NON raggiungibile", time.time() - t0))
    return ok


def run_provision(ctx):
    """tools/provision.py (config.toml dell'utente) come subprocess; chiude e poi riapre la porta.
    L'output del subprocess non si riporta (contiene SSID e host del broker): solo l'exit code."""
    close(ctx)
    cmd = [sys.executable, "-P", PROVISION, "--config", ctx["config"]]
    if ctx.get("port_arg"):
        cmd += ["--port", ctx["port_arg"]]
    try:
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=180, cwd=ROOT)
        rc = r.returncode
        if rc != 0:
            tail = [redact(l) for l in r.stderr.strip().splitlines()[-2:]]
            plog("  provision.py exit %d: %s" % (rc, " | ".join(tail)))
    except subprocess.TimeoutExpired:
        rc = 1
        plog("  provision.py: timeout")
    back = ensure(ctx, BACK_S)
    if not back:
        plog("  dopo provision.py la board non risponde")
    elif rc != 0 and not ctx.get("_retry"):
        # puo' aver salvato e riavviato con la console muta: dopo il recupero si ripete (idempotente, niente riavvio)
        plog("  provision.py fallito: nuovo tentativo dopo il controllo della console")
        ctx["_retry"] = True
        try:
            return run_provision(ctx)
        finally:
            ctx["_retry"] = False
    return rc, back


def tx(ctx, cmd, timeout=3.0):
    return transact(ctx["s"], cmd, timeout=timeout)


def get_status(ctx):
    data, fin = tx(ctx, "status")
    return kv(data) if fin == "OK" else {}


def get_sensor(ctx):
    data, fin = tx(ctx, "sensor")
    return kv(data) if fin == "OK" else {}


def get_log(ctx):
    data, fin = tx(ctx, "log", timeout=4.0)
    return parse_log(data) if fin == "OK" else []


def last_t(ctx):
    ev_ = get_log(ctx)
    return max([t for t, _ in ev_], default=-1)


def get_config(ctx, key=None):
    data, fin = tx(ctx, "config get" + (" " + key if key else ""))
    return kv(data) if fin == "OK" else {}


def wait_state(ctx, want, timeout, poll=2.0):
    """Attende status.state == want; restituisce l'ultimo status (dict) se raggiunto, altrimenti None."""
    end = time.time() + timeout
    while time.time() < end:
        st = get_status(ctx)
        if st.get("state") == want:
            return st
        time.sleep(poll)
    return None


def wait_sensor_ok(ctx, timeout, poll=3.0):
    end = time.time() + timeout
    sd = {}
    while time.time() < end:
        sd = get_sensor(ctx)
        if sd.get("state") == "ok":
            return sd
        time.sleep(poll)
    return None


def wait_log(ctx, prefix, t_min, timeout, poll=2.0):
    """Attende un evento del log (testo che inizia con `prefix`, t_ms > t_min). Restituisce il testo o None."""
    end = time.time() + timeout
    while time.time() < end:
        for t, m in get_log(ctx):
            if t > t_min and m.startswith(prefix):
                return m
        time.sleep(poll)
    return None


def hexs(text):
    return text.encode("utf-8").hex()


def clamp(x, lo, hi):
    return max(lo, min(hi, x))


# ------------------------------------------------------------------------------------------ fase A
def a_prep(ctx):
    """Passo 1: ping, info, config reset -> riavvio, status unprovisioned, default (REQ-01, REQ-03)."""
    r1, r3 = "REQ-002-01", "REQ-002-03"
    chk(r1, "ping", tx(ctx, "ping", 2.0)[1] == "OK")
    data, fin = tx(ctx, "info")
    d = kv(data)
    ctx["fw"] = d.get("fw_version", "n/d")
    plog("firmware %s, reset_reason %s, porta %s" % (ctx["fw"], d.get("reset_reason"), ctx["port"]))
    data, fin = tx(ctx, "config reset --confirm", 5.0)
    chk(r1, "config reset --confirm -> OK", fin == "OK", (data, fin))
    if fin != "OK":
        return
    chk(r3, "riavvio dopo config reset", reboot_wait(ctx))
    if not ctx["s"]:
        return
    st = get_status(ctx)
    ctx["device_id"] = st.get("device_id", "")
    chk(r3, "dopo il reset state=unprovisioned", st.get("state") == "unprovisioned", st.get("state"))
    ev(r3, "dopo config reset: state=unprovisioned, device_id=%s" % ctx["device_id"])
    cfg = get_config(ctx)
    did = ctx["device_id"]
    exp = [("sensor.measure_mode", "low_power"), ("telemetry.publish_interval_s", "300"),
           ("mqtt.base_topic", "co2/%s" % did), ("net.hostname", did)]
    for k, v in exp:
        chk(r1, "default %s = %s" % (k, v), cfg.get(k) == v, cfg.get(k))
    off = num(cfg, "sensor.temp_offset_c")
    chk(r1, "default sensor.temp_offset_c = 4.0", off is not None and abs(off - 4.0) < 0.01, cfg.get("sensor.temp_offset_c"))
    ev(r1, "default: low_power, intervallo 300 s, offset 4.0, base_topic co2/<device_id>")


def a_validation(ctx):
    """Passo 2: valori non validi -> ERR 2, vincoli di save, discard (REQ-01)."""
    r = "REQ-002-01"
    data, fin = tx(ctx, "config set sensor.altitude_m 5000")
    chk(r, "config set sensor.altitude_m 5000 -> ERR 2", fin is not None and fin.startswith("ERR 2"), fin)
    d1, f1 = tx(ctx, "config set telemetry.publish_interval_s 45")
    d2, f2 = tx(ctx, "config save", 5.0)
    rejected = (f1 or "").startswith("ERR 2") or (f2 or "").startswith("ERR 2")
    chk(r, "intervallo 45 (low_power: non multiplo di 30) rifiutato con ERR 2", rejected, "set: %s; save: %s" % (f1, f2))
    tx(ctx, "config discard")
    v = get_config(ctx, "telemetry.publish_interval_s").get("telemetry.publish_interval_s")
    a = get_config(ctx, "sensor.altitude_m").get("sensor.altitude_m")
    chk(r, "dopo discard: intervallo 300 e altitudine 0 (nessuna modifica)", v == "300" and a == "0", (v, a))
    ev(r, "altitude 5000 e intervallo 45 rifiutati con ERR 2, nessuna modifica dopo discard")


def a_provision(ctx):
    """Passo 3: provisioning dal config.toml dell'utente (REQ-02, REQ-03, REQ-04)."""
    r2, r3, r4 = "REQ-002-02", "REQ-002-03", "REQ-002-04"
    t0 = time.time()
    rc, back = run_provision(ctx)
    chk(r2, "tools/provision.py (config.toml) exit 0", rc == 0, "exit %d" % rc)
    if not back:
        chk(r3, "board raggiungibile dopo il provisioning", False)
        return
    st = wait_state(ctx, "running", RUN_TIMEOUT_S)
    chk(r3, "state=running entro %d s dal provisioning" % RUN_TIMEOUT_S, st is not None,
        "%.0f s" % (time.time() - t0) if st else get_status(ctx).get("state"))
    if not st:
        return
    ip, rssi = st.get("ip", ""), st.get("rssi_dbm", "")
    chk(r4, "status con ip e rssi_dbm", bool(re.fullmatch(r"\d+\.\d+\.\d+\.\d+", ip)) and rssi != "", "ip=%s rssi=%s dBm" % (ip, rssi))
    ctx["hostname"] = st.get("hostname") or ctx.get("device_id", "")
    ctx["ip"] = ip
    events = get_log(ctx)
    chk(r4, "log con 'wifi: ip'", has_event(events, "wifi: ip"))
    trans = [m for _, m in events if m.startswith("stato: ")]
    info(r3, "transizioni nel log", trans[-4:])
    ev(r3, "running dopo il provisioning; transizioni: %s" % "; ".join(trans[-4:]))
    ev(r4, "ip=%s rssi=%s dBm, hostname=%s" % (ip, rssi, ctx["hostname"]))


def a_mdns(ctx):
    """Passo 4: ping <hostname>.local da Windows (REQ-05)."""
    r = "REQ-002-05"
    host = ctx.get("hostname") or get_status(ctx).get("hostname", "")
    if not host:
        chk(r, "hostname noto", False)
        return
    ok, det = False, ""
    for att in range(1, MDNS_TRIES + 1):   # il primo annuncio mDNS o un pacchetto perso possono far fallire il primo ping
        try:
            p = subprocess.run(["ping", "-n", "2", host + ".local"], capture_output=True, text=True, timeout=30)
            ok = p.returncode == 0 and "TTL=" in p.stdout
            det = "exit %d, tentativo %d/%d" % (p.returncode, att, MDNS_TRIES)
        except Exception as e:
            ok, det = False, repr(e)
        if ok:
            break
        time.sleep(5)
    chk(r, "ping -n 2 %s.local" % host, ok, det)
    ev(r, "ping %s.local: %s" % (host, "risponde" if ok else "nessuna risposta"))


def a_measure(ctx):
    """Passo 5: misura, modifica a caldo e media (REQ-06, 07, 08)."""
    r6, r7, r8 = "REQ-002-06", "REQ-002-07", "REQ-002-08"
    sd = wait_sensor_ok(ctx, 90)
    co2 = num(sd or {}, "co2_ppm")
    chk(r6, "sensor state=ok con CO2 %d..%d ppm" % CO2_RANGE, co2 is not None and CO2_RANGE[0] <= co2 <= CO2_RANGE[1],
        "state=%s co2=%s" % ((sd or {}).get("state"), co2))
    chk(r6, "modalita' iniziale low_power", (sd or {}).get("mode") == "low_power", (sd or {}).get("mode"))
    ev(r6, "state=ok, mode=%s, CO2 %s ppm" % ((sd or {}).get("mode"), co2))

    up0 = num(get_status(ctx), "uptime_s")
    ok = True
    for c in ("config set sensor.measure_mode periodic", "config set telemetry.publish_interval_s 30"):
        ok &= tx(ctx, c)[1] == "OK"
    data, fin = tx(ctx, "config save", 5.0)
    ch = changed_groups(data)
    chk(r8, "set periodic + intervallo 30 + save -> OK senza 'network'", ok and fin == "OK" and "network" not in ch,
        "changed=%s %s" % (",".join(ch), fin))
    time.sleep(2.0)
    t_save = time.time()
    up1 = num(get_status(ctx), "uptime_s")
    chk(r8, "nessun riavvio (uptime_s cresce)", up0 is not None and up1 is not None and up1 >= up0, "%s -> %s" % (up0, up1))
    sd = get_sensor(ctx)
    chk(r8, "sensor mode=periodic", sd.get("mode") == "periodic", sd.get("mode"))
    ev(r8, "save a caldo: changed=%s, uptime %s -> %s, mode=periodic" % (",".join(ch), up0, up1))

    wait = AVG_WAIT_S - (time.time() - t_save)
    plog("  attesa della media (%.0f s)" % max(0, wait))
    time.sleep(max(0, wait))
    tel = {}
    for _ in range(4):
        data, fin = tx(ctx, "telemetry")
        tel = kv(data) if fin == "OK" else {}
        if tel.get("valid") == "1":
            break
        time.sleep(10)
    sd = wait_sensor_ok(ctx, 30) or {}
    chk(r7, "telemetry valid=1", tel.get("valid") == "1", tel)
    chk(r7, "interval_s=30", tel.get("interval_s") == "30", tel.get("interval_s"))
    smp = num(tel, "samples")
    chk(r7, "samples %d..%d" % AVG_SAMPLES, smp is not None and AVG_SAMPLES[0] <= smp <= AVG_SAMPLES[1], tel.get("samples"))
    tc, sc_ = num(tel, "co2_ppm"), num(sd, "co2_ppm")
    chk(r7, "media coerente con sensor (+-%d ppm)" % AVG_TOL_PPM, tc is not None and sc_ is not None and abs(tc - sc_) <= AVG_TOL_PPM,
        "media %s, sensor %s" % (tc, sc_))
    ev(r7, "telemetry: samples=%s co2=%s (sensor %s) interval_s=%s" % (tel.get("samples"), tc, sc_, tel.get("interval_s")))


def a_recovery(ctx):
    """Passo 6: recupero I2C e fault (REQ-10)."""
    r = "REQ-002-10"
    sd = get_sensor(ctx)
    rec0 = num(sd, "recoveries") or 0
    t0 = last_t(ctx)
    chk(r, "debug sensor_fail 3 -> OK", tx(ctx, "debug sensor_fail 3")[1] == "OK")
    m = wait_log(ctx, "sensore: recupero", t0, RECOVERY_WAIT_S)
    chk(r, "log 'sensore: recupero' entro %d s" % RECOVERY_WAIT_S, m is not None, m)
    sd = wait_sensor_ok(ctx, 60) or {}
    rec1 = num(sd, "recoveries")
    chk(r, "sensor state=ok e recoveries aumentato", sd.get("state") == "ok" and rec1 is not None and rec1 > rec0,
        "recoveries %s -> %s" % (rec0, rec1))
    ev(r, "sensor_fail 3: recupero registrato, recoveries %s -> %s" % (rec0, rec1))

    t0 = last_t(ctx)
    chk(r, "debug sensor_fail 40 -> OK", tx(ctx, "debug sensor_fail 40")[1] == "OK")
    end = time.time() + FAULT_WAIT_S
    fault = False
    while time.time() < end:
        if get_sensor(ctx).get("state") == "fault":
            fault = True
            break
        time.sleep(2)
    chk(r, "sensor state=fault entro %d s" % FAULT_WAIT_S, fault)
    if fault:
        info(r, "status sensor=", get_status(ctx).get("sensor"))
        chk(r, "log 'sensore: fault'", has_event(get_log(ctx), "sensore: fault", t0))
    sd = wait_sensor_ok(ctx, FAULT_CLEAR_S)
    chk(r, "sensor di nuovo ok entro %d s" % FAULT_CLEAR_S, sd is not None)
    ev(r, "sensor_fail 40: fault %s, poi ok %s" % ("raggiunto" if fault else "NON raggiunto", "si" if sd else "no"))


def a_frc(ctx):
    """Passo 7: FRC una sola volta (REQ-09). Si attende che la misura sia attiva da >= 3 min (altrimenti il firmware
    attende per conto suo e il riferimento invecchia), poi il riferimento e' l'ultima lettura istantanea di `sensor`
    (co2_ppm), purche' `age_ms` sia minore dell'intervallo di misura della modalita' corrente (30 s low power, 5 s
    periodic); altrimenti si attende la lettura successiva. La FRC parte subito."""
    r = "REQ-002-09"
    sd = {}
    end = time.time() + FRC_MIN_WAIT_S + 60
    while time.time() < end:
        sd = get_sensor(ctx)
        if sd.get("state") == "ok" and (num(sd, "running_s") or 0) >= FRC_MIN_WAIT_S + 5:
            break
        time.sleep(5)
    # lettura fresca: age_ms < intervallo di misura della modalita' corrente
    end = time.time() + 90
    fresh = False
    while time.time() < end:
        sd = get_sensor(ctx)
        itv_ms = 30000 if sd.get("mode") == "low_power" else 5000
        age = num(sd, "age_ms")
        if sd.get("state") == "ok" and age is not None and 0 <= age < itv_ms and num(sd, "co2_ppm"):
            fresh = True
            break
        time.sleep(1.0)
    if not fresh:
        chk(r, "lettura istantanea fresca prima della FRC", False, (sd.get("state"), sd.get("mode"), sd.get("age_ms")))
        return
    co2 = num(sd, "co2_ppm")
    age_ms = num(sd, "age_ms")
    ref = int(clamp(round(co2), 400, 2000))
    run0 = num(sd, "running_s") or 0
    plog("  FRC: lettura istantanea %s ppm (age_ms=%s, mode=%s), riferimento %d ppm, running_s=%s"
         % (co2, age_ms, sd.get("mode"), ref, run0))
    t0 = time.time()
    data, fin = tx(ctx, "sensor frc %d" % ref, FRC_TIMEOUT_S)
    dur = time.time() - t0
    corr = num(kv(data), "correction_ppm")
    info(r, "lettura usata come riferimento", "co2_ppm=%s age_ms=%s mode=%s" % (co2, age_ms, sd.get("mode")))
    chk(r, "sensor frc %d -> OK con correction_ppm" % ref, fin == "OK" and corr is not None, (data, fin))
    if corr is not None:
        chk(r, "|correction_ppm| < %d" % FRC_MAX_CORR, abs(corr) < FRC_MAX_CORR, "correction_ppm=%s" % corr)
    info(r, "durata della FRC", "%.0f s (misura attiva da >= 3 min)" % dur)
    chk(r, "log 'frc: correzione'", has_event(get_log(ctx), "frc: correzione"))
    chk(r, "misura ripresa (sensor ok entro 60 s)", wait_sensor_ok(ctx, 60) is not None)
    ev(r, "FRC a %d ppm (lettura %s ppm, eta' %s ms): correction_ppm=%s in %.0f s" % (ref, co2, age_ms, corr, dur))


def a_wifi_drop(ctx):
    """Passo 8: caduta del Wi-Fi a runtime (REQ-04)."""
    r = "REQ-002-04"
    st0 = get_status(ctx)
    up0, rc0 = num(st0, "uptime_s"), num(st0, "wifi_reconnects") or 0
    t0 = last_t(ctx)
    chk(r, "debug wifi_drop -> OK", tx(ctx, "debug wifi_drop")[1] == "OK")
    seen = False
    end = time.time() + 15
    while time.time() < end and not seen:
        seen = get_status(ctx).get("state") == "wifi_connecting"
        time.sleep(0.4)
    if not seen:   # riconnessione piu' rapida del polling: vale l'evento nel log
        seen = any(t > t0 and re.match(r"stato: \S+ -> wifi_connecting", m) for t, m in get_log(ctx))
    chk(r, "state=wifi_connecting dopo wifi_drop", seen)
    st = wait_state(ctx, "running", RUN_TIMEOUT_S)
    chk(r, "state=running entro %d s" % RUN_TIMEOUT_S, st is not None)
    if st:
        chk(r, "wifi_reconnects aumentato", (num(st, "wifi_reconnects") or 0) > rc0, "%s -> %s" % (rc0, st.get("wifi_reconnects")))
        up1 = num(st, "uptime_s")
        chk(r, "nessun riavvio (uptime_s cresce)", up0 is not None and up1 is not None and up1 > up0, "%s -> %s" % (up0, up1))
    ev(r, "wifi_drop: wifi_connecting poi running, riconnessioni %s -> %s" % (rc0, (st or {}).get("wifi_reconnects")))


def a_closed_port(ctx):
    """Passo: porta chiusa 3 min (REQ-03/04): nessun riavvio, running, telemetria coerente (chiude il punto aperto di T4)."""
    r = "REQ-002-03"
    st0 = get_status(ctx)
    ev0 = get_log(ctx)
    boots0 = sum(1 for _, m in ev0 if m.startswith("boot reset_reason="))
    up0, rc0 = num(st0, "uptime_s"), num(st0, "wifi_reconnects") or 0
    chk(r, "prima: state=running", st0.get("state") == "running", st0.get("state"))
    close(ctx)
    t0 = time.time()
    plog("  porta chiusa per %d s" % CLOSED_S)
    time.sleep(CLOSED_S)
    elapsed = time.time() - t0
    ok = ensure(ctx, BACK_S)
    chk(r, "riapertura dopo %d s di porta chiusa (ping)" % CLOSED_S, ok)
    if not ok:
        return
    st = get_status(ctx)
    chk(r, "dopo: state=running", st.get("state") == "running", st.get("state"))
    up1 = num(st, "uptime_s")
    grown = up0 is not None and up1 is not None and abs((up1 - up0) - elapsed) <= 20
    chk(r, "uptime_s cresciuto di ~%d s (nessun riavvio)" % CLOSED_S, grown, "%s -> %s (trascorsi %.0f s)" % (up0, up1, elapsed))
    ev1 = get_log(ctx)
    boots1 = sum(1 for _, m in ev1 if m.startswith("boot reset_reason="))
    chk(r, "'boot reset_reason=' non ripetuto nel log", boots1 == boots0 and boots1 >= 1, "%d -> %d" % (boots0, boots1))
    data, fin = tx(ctx, "telemetry")
    tel = kv(data) if fin == "OK" else {}
    age, itv = num(tel, "age_s"), num(tel, "interval_s")
    chk(r, "telemetry valid=1 con age_s <= interval_s + 60", tel.get("valid") == "1" and age is not None and itv is not None
        and age <= itv + SOAK_AGE_SLACK_S, tel)
    info(r, "riconnessioni Wi-Fi durante la prova", "%s -> %s" % (rc0, st.get("wifi_reconnects")))
    ev(r, "porta chiusa %d s: running, uptime %s -> %s, boot non ripetuto, telemetry age_s=%s, riconnessioni %s -> %s"
       % (CLOSED_S, up0, up1, tel.get("age_s"), rc0, st.get("wifi_reconnects")))


def a_backoff(ctx):
    """Passo 9: password sbagliata casuale, backoff 5/10/30, ripristino (REQ-04, REQ-12)."""
    r4, r12 = "REQ-002-04", "REQ-002-12"
    pw = "x" + secrets.token_hex(8)
    ctx["bad_pw"] = pw
    SECRETS.extend([pw, hexs(pw)])
    try:
        ok = tx(ctx, "config setx wifi.password " + hexs(pw))[1] == "OK"
        data, fin = tx(ctx, "config save", 5.0)
        ch = changed_groups(data)
        chk(r4, "password errata salvata (changed con network)", ok and fin == "OK" and "network" in ch, "changed=%s %s" % (",".join(ch), fin))
        if not (ok and fin == "OK" and "network" in ch):
            return
        chk(r4, "riavvio dopo il save", reboot_wait(ctx))
        if not ctx["s"]:
            return
        up0 = num(get_status(ctx), "uptime_s")
        t0 = time.time()
        all_conn = True
        while time.time() - t0 < BACKOFF_WATCH_S:
            if get_status(ctx).get("state") != "wifi_connecting":
                all_conn = False
            time.sleep(4)
        st = get_status(ctx)
        events = since_last_boot(get_log(ctx))
        delays = backoff_delays(events)
        extra = 0
        while not in_order(delays) and extra < 30:   # i tentativi possono tardare un po'
            time.sleep(5)
            extra += 5
            events = since_last_boot(get_log(ctx))
            delays = backoff_delays(events)
        chk(r4, "per ~%d s state=wifi_connecting" % BACKOFF_WATCH_S, all_conn)
        chk(r4, "log: tentativi con attese 5, 10, 30 s nell'ordine", in_order(delays), "attese: %s" % delays)
        up1 = num(st, "uptime_s")
        chk(r4, "nessun riavvio (uptime_s cresce)", up0 is not None and up1 is not None and up1 > up0, "%s -> %s" % (up0, up1))
        ev(r4, "password errata: attese nel log %s, stato wifi_connecting costante" % delays)
        # REQ-12: nessuna password in log e config get (con la password errata in uso)
        log_txt = "\n".join(m for _, m in get_log(ctx))
        cfg_txt = "\n".join("%s=%s" % kvp for kvp in get_config(ctx).items())
        leak = pw in log_txt or hexs(pw) in log_txt or pw in cfg_txt or hexs(pw) in cfg_txt
        chk(r12, "password casuale assente da 'log' e 'config get'", not leak)
        chk(r12, "config get maschera la password (***)", get_config(ctx, "wifi.password").get("wifi.password") == "***")
    finally:
        rc, back = run_provision(ctx)
        st = wait_state(ctx, "running", RUN_TIMEOUT_S) if back else None
        chk(r4, "ripristino con provision.py -> running", rc == 0 and st is not None, "exit %d" % rc)


def a_wdt(ctx):
    """Passo 10: watchdog (REQ-11). La porta USB NON sparisce al riavvio (persistenza USB): il riavvio si riconosce da
    uptime_s che torna indietro (o da una porta che smette di rispondere e poi risponde con un uptime piu' basso).
    La porta resta aperta per tutto il passo (host presente: la console non ammutolisce)."""
    r = "REQ-002-11"
    cfg_before = get_config(ctx, "telemetry.publish_interval_s").get("telemetry.publish_interval_s")
    up_prev = num(get_status(ctx), "uptime_s") or 0
    chk(r, "debug wdt -> OK", tx(ctx, "debug wdt")[1] == "OK")
    t0 = time.time()
    rebooted = None
    while time.time() - t0 < WDT_GONE_S and rebooted is None:
        time.sleep(2.0)
        try:
            up = num(get_status(ctx), "uptime_s")
        except (serial.SerialException, OSError):
            close(ctx)
            rebooted = time.time() - t0
            break
        if up is not None:
            if up < up_prev:
                rebooted = time.time() - t0
            up_prev = up
    chk(r, "riavvio rilevato entro %d s (uptime_s torna indietro)" % WDT_GONE_S, rebooted is not None,
        "%.0f s" % rebooted if rebooted is not None else "nessun riavvio")
    chk(r, "riavvio dopo ~30 s (20..45 s)", rebooted is not None and 20 <= rebooted <= 45, "%.0f s" % (rebooted or -1))
    ok = ensure(ctx, BACK_S + 15)
    chk(r, "la console risponde a ping dopo il riavvio", ok)
    if not ok:
        return
    d = kv(tx(ctx, "info")[0])
    chk(r, "reset_reason=task_wdt", d.get("reset_reason") == "task_wdt", d.get("reset_reason"))
    st = wait_state(ctx, "running", RUN_TIMEOUT_S)
    chk(r, "state=running (configurazione conservata)", st is not None)
    cfg_after = get_config(ctx, "telemetry.publish_interval_s").get("telemetry.publish_interval_s")
    chk(r, "configurazione NVS conservata (intervallo invariato)", cfg_before == cfg_after, "%s -> %s" % (cfg_before, cfg_after))
    ev(r, "wdt: riavvio dopo %.0f s, reset_reason=%s" % (rebooted if rebooted is not None else -1, d.get("reset_reason")))


def a_log(ctx):
    """Passo 11: contenuto del log (REQ-12)."""
    r = "REQ-002-12"
    events = get_log(ctx)
    texts = [m for _, m in events]
    boot = [m for m in texts if m.startswith("boot reset_reason=")]
    chk(r, "log con 'boot reset_reason='", bool(boot), boot[-1:] if boot else "")
    chk(r, "log con 'stato: '", any(m.startswith("stato: ") for m in texts))
    log_txt = "\n".join(texts)
    cfg_txt = "\n".join("%s=%s" % kvp for kvp in get_config(ctx).items())
    pw = ctx.get("bad_pw", "")
    leak = bool(pw) and (pw in log_txt or hexs(pw) in log_txt or pw in cfg_txt or hexs(pw) in cfg_txt)
    chk(r, "password casuale assente da 'log' e 'config get'", not leak)
    chk(r, "nessuna stringa 'password=' nel log", "password=" not in log_txt.lower())
    ev(r, "%d eventi nel log; boot e stato presenti; nessuna password" % len(events))


def a_final(ctx):
    """Passo 12: ripristino dei valori di config.toml; board lasciata in running."""
    r = "REQ-002-02"
    rc, back = run_provision(ctx)
    st = wait_state(ctx, "running", RUN_TIMEOUT_S) if back else None
    chk(r, "ripristino finale con provision.py -> running", rc == 0 and st is not None, "exit %d" % rc)
    if st:
        cfg = get_config(ctx)
        info(r, "valori dopo il ripristino", "mode=%s intervallo=%s" % (cfg.get("sensor.measure_mode"), cfg.get("telemetry.publish_interval_s")))
        ev(r, "ripristino finale: mode=%s, intervallo=%s s" % (cfg.get("sensor.measure_mode"), cfg.get("telemetry.publish_interval_s")))


A_STEPS = [("preparazione", a_prep, "REQ-002-01"), ("validazione", a_validation, "REQ-002-01"),
           ("provisioning", a_provision, "REQ-002-02"), ("mDNS", a_mdns, "REQ-002-05"),
           ("misura e media", a_measure, "REQ-002-06"), ("recupero I2C", a_recovery, "REQ-002-10"),
           ("FRC", a_frc, "REQ-002-09"), ("wifi_drop", a_wifi_drop, "REQ-002-04"), ("porta chiusa 3 min", a_closed_port, "REQ-002-03"),
           ("backoff", a_backoff, "REQ-002-04"), ("watchdog", a_wdt, "REQ-002-11"),
           ("log", a_log, "REQ-002-12"), ("ripristino", a_final, "REQ-002-02")]


def run_steps(ctx, steps):
    for name, fn, req in steps:
        plog("--- %s ---" % name)
        try:
            if not ensure(ctx):
                chk(req, "%s: porta non disponibile" % name, False)
                continue
            fn(ctx)
        except (serial.SerialException, OSError) as e:
            chk(req, "%s: porta persa" % name, False, str(e))
            close(ctx)
        except Exception as e:  # bug dello script o risposta imprevista
            chk(req, "%s: eccezione %r" % (name, e), False, traceback.format_exc().splitlines()[-3:])


def phase_a(ctx):
    only = ctx.get("steps")
    if only:
        sel = select_steps(A_STEPS, only)
        plog("  passi selezionati (--steps): %s" % (", ".join(s[0] for s in sel) or "nessuno per la fase A"))
        CUR.extra.append("Passi eseguiti (--steps): %s" % (", ".join(s[0] for s in sel) or "nessuno"))
    else:
        sel = A_STEPS
    run_steps(ctx, sel)


# ------------------------------------------------------------------------------------------ fase B
def b_fast(ctx):
    """Modalita' periodic e intervallo 30 s a caldo: l'errore del sensore si rileva in ~15 s."""
    for c in ("config set sensor.measure_mode periodic", "config set telemetry.publish_interval_s 30"):
        tx(ctx, c)
    return tx(ctx, "config save", 5.0)[1] == "OK"


def b_start(ctx):
    r = "REQ-002-13"
    st = get_status(ctx)
    if st.get("state") != "running":
        plog("  stato %s: provisioning prima di iniziare" % st.get("state"))
        run_provision(ctx)
        st = wait_state(ctx, "running", RUN_TIMEOUT_S) or {}
    chk(r, "partenza in state=running", st.get("state") == "running", st.get("state"))
    if ctx.get("fast", True):
        chk(r, "modalita' periodic/30 s a caldo (per i test)", b_fast(ctx))
    else:
        info(r, "modalita' e intervallo invariati", "i passi scelti non ne hanno bisogno")


def b_short(ctx):
    r = "REQ-002-13"
    t0 = last_t(ctx)
    st0 = get_status(ctx)
    prompt("Tieni premuto il pulsante 0/BOOT (non RST) per ~2 s e rilascia (hai %d s)" % SHORT_WINDOW_S)
    time.sleep(SHORT_WINDOW_S)
    events = get_log(ctx)
    bad = [m for t, m in events if t > t0 and m.startswith("pulsante:")]
    chk(r, "2 s: nessun evento 'pulsante:' di reset", not bad, bad)
    st1 = get_status(ctx)
    chk(r, "2 s: stato invariato e nessun riavvio", st1.get("state") == st0.get("state")
        and (num(st1, "uptime_s") or 0) > (num(st0, "uptime_s") or 0), "%s -> %s" % (st0.get("state"), st1.get("state")))
    ev(r, "2 s: ignorato")


def b_long(ctx):
    r = "REQ-002-13"
    t0 = last_t(ctx)
    prompt("Tieni premuto il pulsante 0/BOOT (non RST) e conta fino a 17 s: dopo ~5 s il LED lampeggia veloce, "
           "dopo 15 s smette; poi rilascia")
    m = wait_log(ctx, "pulsante: annullato", t0, USER_TIMEOUT_S, poll=0.5)
    events = get_log(ctx)
    new = [(t, x) for t, x in events if t > t0]
    msgs = [x for _, x in new]
    txt, dur = button_summary(new)
    info(r, "eventi del pulsante visti dopo t0", txt)
    if dur is not None:
        info(r, "durata fra 'attesa reset' e 'annullato'", "%.1f s (attesa ~10 s: da 5 s a 15 s)" % dur)
    chk(r, "17 s: 'pulsante: attesa reset' poi 'pulsante: annullato'", m is not None and "pulsante: attesa reset" in msgs
        and msgs.index("pulsante: attesa reset") < max(i for i, x in enumerate(msgs) if x.startswith("pulsante: annullato")), txt)
    chk(r, "17 s: nessun 'pulsante: reset config'", not any(x.startswith("pulsante: reset config") for x in msgs))
    chk(r, "17 s: state=running, nessun reset", get_status(ctx).get("state") == "running")
    ev(r, "17 s: %s" % ("attesa reset poi annullato, nessun reset" + (" (%.1f s)" % dur if dur is not None else "")
                        if m is not None else txt))


def b_led_manual(ctx, cond, pattern, secs=10):
    plog("  LED %s: osserva %d s" % (cond, secs))
    time.sleep(secs)
    manual("REQ-002-14", "LED %s: %s" % (cond, pattern), "conferma a voce dell'utente")


def b_led_running(ctx):
    prompt("Osserva il LED per 12 s: stato RUNNING")
    b_led_manual(ctx, "RUNNING", "spento, lampo di 50 ms ogni 10 s", 12)


def b_led_fault(ctx):
    r = "REQ-002-14"
    chk("REQ-002-14", "debug sensor_fail 40 -> OK", tx(ctx, "debug sensor_fail 40")[1] == "OK")
    end = time.time() + FAULT_WAIT_S
    fault = False
    while time.time() < end and not fault:
        fault = get_sensor(ctx).get("state") == "fault"
        time.sleep(2)
    chk(r, "sensore in fault per il test del LED", fault)
    if fault:
        prompt("Osserva il LED per 8 s: sensore in FAULT")
        b_led_manual(ctx, "sensore in fault", "3 lampi brevi ogni 2 s", 8)
    chk(r, "sensore di nuovo ok", wait_sensor_ok(ctx, FAULT_CLEAR_S) is not None)


def b_unplug(ctx):
    r = "REQ-002-10"
    if not ctx["unplug"]:
        manual(r, "scollegamento del sensore", "facoltativo: non eseguito (--unplug-sensor)")
        return
    t0 = last_t(ctx)
    prompt("Scollega il cavo del sensore per ~20 s, poi ricollegalo")
    m = None
    end = time.time() + USER_TIMEOUT_S
    while time.time() < end and m is None:
        for t, x in get_log(ctx):
            if t > t0 and (x.startswith("sensore: recupero") or x.startswith("sensore: fault")):
                m = x
                break
        time.sleep(2)
    chk(r, "cavo scollegato: 'sensore: recupero' o 'sensore: fault'", m is not None, m)
    sd = wait_sensor_ok(ctx, FAULT_CLEAR_S + 60)
    chk(r, "cavo ricollegato: sensor state=ok", sd is not None)
    ev(r, "scollegamento: %s, poi ok %s" % (m, "si" if sd else "no"))


def b_led_wifi(ctx):
    r = "REQ-002-14"
    pw = "x" + secrets.token_hex(8)
    SECRETS.extend([pw, hexs(pw)])
    try:
        ok = tx(ctx, "config setx wifi.password " + hexs(pw))[1] == "OK"
        data, fin = tx(ctx, "config save", 5.0)
        if ok and fin == "OK" and "network" in changed_groups(data):
            reboot_wait(ctx)
        chk(r, "board in state=wifi_connecting per il test del LED", ctx["s"] is not None
            and get_status(ctx).get("state") == "wifi_connecting")
        prompt("Osserva il LED per 8 s: stato WIFI_CONNECTING")
        b_led_manual(ctx, "WIFI_CONNECTING", "1 Hz (500/500 ms)", 8)
    finally:
        rc, back = run_provision(ctx)
        chk(r, "ripristino con provision.py -> running", rc == 0 and back and wait_state(ctx, "running", RUN_TIMEOUT_S) is not None)


def b_reset(ctx):
    """BOOT 7 s: il firmware riavvia ~300 ms dopo l'evento e la porta USB non sparisce: si legge `status` (e `log`)
    ogni ~0,5 s e il reset e' riconosciuto da evento, uptime_s che torna indietro o state=unprovisioned."""
    r = "REQ-002-13"
    t0 = last_t(ctx)
    st0 = get_status(ctx)
    up_prev, state0 = num(st0, "uptime_s"), st0.get("state")
    prompt("Tieni premuto il pulsante 0/BOOT (non RST) per ~7 s e rilascia: dopo 5 s il LED lampeggia veloce (10 Hz)")
    manual("REQ-002-14", "LED reset in attesa (BOOT >= 5 s)", "lampeggio veloce 10 Hz: conferma a voce dell'utente")
    how, lost, empty = None, False, 0
    end = time.time() + USER_TIMEOUT_S
    while time.time() < end and how is None:
        try:
            if ctx.get("s") is None and not ensure(ctx, 10):
                continue
            st = get_status(ctx)
            up = num(st, "uptime_s")
            if up is None:
                empty += 1
                if empty >= 3:   # console muta dopo il riavvio: recupero (ensure lo esegue se la porta e' muta)
                    close(ctx)
                    if ensure(ctx, BACK_S + 15):
                        how = "console muta dopo il riavvio, recuperata"
                    empty = 0
                time.sleep(0.5)
                continue
            empty = 0
            evs = [(t, m) for t, m in get_log(ctx) if t > t0]
            how = detect_reset(up_prev, up, st.get("state"), state0, evs)
            up_prev = up
        except (serial.SerialException, OSError):
            close(ctx)
            lost = True
        time.sleep(0.5)
    if how is None and lost:
        how = "porta persa"
    if how and how.startswith("evento"):
        time.sleep(1.0)   # il riavvio parte ~300 ms dopo l'evento
        close(ctx)
    ok = ensure(ctx, BACK_S + 15)
    chk(r, "7 s: reset eseguito (evento 'pulsante: reset config', uptime_s indietro o unprovisioned)", how is not None,
        how or "nessun segnale di reset entro %d s" % USER_TIMEOUT_S)
    chk(r, "dopo il riavvio la board risponde", ok)
    if not ok:
        return
    st = get_status(ctx)
    chk(r, "7 s: state=unprovisioned", st.get("state") == "unprovisioned", st.get("state"))
    if st.get("state") == "unprovisioned":
        prompt("Osserva il LED per 8 s: stato UNPROVISIONED")
        b_led_manual(ctx, "UNPROVISIONED", "2 lampi brevi ogni 2 s", 8)
    ev(r, "7 s: reset della configurazione, riavvio in unprovisioned (riconosciuto da: %s)" % how)
    rc, back = run_provision(ctx)
    chk(r, "ripristino con provision.py -> running", rc == 0 and back and wait_state(ctx, "running", RUN_TIMEOUT_S) is not None)


B_STEPS = [("partenza", b_start, "REQ-002-13"), ("BOOT 2 s", b_short, "REQ-002-13"),
           ("BOOT 17 s", b_long, "REQ-002-13"), ("LED running", b_led_running, "REQ-002-14"),
           ("LED fault", b_led_fault, "REQ-002-14"), ("sensore scollegato", b_unplug, "REQ-002-10"),
           ("LED wifi_connecting", b_led_wifi, "REQ-002-14"), ("BOOT 7 s e LED", b_reset, "REQ-002-13")]


NEEDS_FAST = {"led fault", "sensore scollegato"}   # passi che richiedono periodic/30 s a caldo


def phase_b(ctx):
    only = ctx.get("steps")
    sel = B_STEPS
    if only:
        sel = select_steps(B_STEPS, only)
        if not sel:
            plog("  passi selezionati (--steps): nessuno per la fase B")
            CUR.extra.append("Passi eseguiti (--steps): nessuno")
            return
        ctx["fast"] = any(s[0].lower() in NEEDS_FAST for s in sel)
        if not any(s[0] == "partenza" for s in sel):
            sel = [B_STEPS[0]] + sel   # serve una board provisionata (running)
        plog("  passi selezionati (--steps): %s" % ", ".join(s[0] for s in sel))
        CUR.extra.append("Passi eseguiti (--steps): %s" % ", ".join(s[0] for s in sel))
    try:
        run_steps(ctx, sel)
    finally:
        # lascia la board con i valori di config.toml (modalita' periodic/30 s usata per i test)
        if ctx.get("s") or ensure(ctx, 5):
            st = get_status(ctx)
            if st.get("state") == "running":
                rc, back = run_provision(ctx)
                plog("  ripristino finale fase B: provision.py exit %d" % rc)


PHASES = {"A": phase_a, "B": phase_b}


# ------------------------------------------------------------------------------------------ fase C (soak)
def snapshot_path(today):
    return os.path.join(ROOT, "kb", "tests", "data", "002-soak-%s.json" % today)


def take_snapshot(ctx):
    st = get_status(ctx)
    sd = get_sensor(ctx)
    d = kv(tx(ctx, "info")[0])
    return {"saved_at": datetime.datetime.now().isoformat(timespec="seconds"), "epoch": time.time(),
            "fw": d.get("fw_version", "n/d"), "status": st, "sensor": sd,
            "info": {k: d[k] for k in ("fw_version", "reset_reason") if k in d}}


def soak_compare(snap, now, elapsed, tel):
    """Confronto puro fra snapshot iniziale e stato finale. Restituisce [(esito, nome, dettaglio)];
    esito PASS | FAIL | INFO. now = {'status', 'sensor', 'info'}."""
    out = []
    s0, s1 = snap["status"], now["status"]
    up0, up1 = num(s0, "uptime_s"), num(s1, "uptime_s")
    grown = None if up0 is None or up1 is None else up1 - up0
    out.append(("PASS" if grown is not None and abs(grown - elapsed) <= SOAK_UPTIME_SLACK_S else "FAIL",
                "stesso avvio: uptime_s cresciuto di circa il tempo trascorso",
                "uptime %s -> %s, trascorsi %.0f s" % (up0, up1, elapsed)))
    r0, r1 = snap["info"].get("reset_reason"), now["info"].get("reset_reason")
    out.append(("PASS" if r0 is not None and r0 == r1 else "FAIL", "reset_reason invariato", "%s -> %s" % (r0, r1)))
    out.append(("PASS" if s1.get("state") == "running" else "FAIL", "state=running", s1.get("state")))
    sd0, sd1 = snap["sensor"], now["sensor"]
    out.append(("PASS" if sd1.get("state") == "ok" else "FAIL", "sensor state=ok", sd1.get("state")))
    rc0, rc1 = num(sd0, "recoveries"), num(sd1, "recoveries")
    if rc0 is not None and rc1 is not None and rc1 > rc0:
        out.append(("INFO", "recoveries aumentato (recuperi riusciti)", "%s -> %s" % (rc0, rc1)))
    else:
        out.append(("PASS" if rc0 is not None and rc0 == rc1 else "FAIL", "recoveries invariato", "%s -> %s" % (rc0, rc1)))
    ce = num(sd1, "consecutive_errors")
    out.append(("PASS" if ce == 0 else "FAIL", "consecutive_errors=0", sd1.get("consecutive_errors")))
    h0, h1 = num(s0, "heap_free"), num(s1, "heap_free")
    out.append(("PASS" if h0 is not None and h1 is not None and h1 >= h0 - SOAK_HEAP_LOSS else "FAIL",
                "heap_free finale >= iniziale - %d B" % SOAK_HEAP_LOSS, "%s -> %s" % (h0, h1)))
    out.append(("INFO", "heap_min", "%s -> %s" % (s0.get("heap_min"), s1.get("heap_min"))))
    age, iv = num(tel, "age_s"), num(tel, "interval_s")
    out.append(("PASS" if tel.get("valid") == "1" and age is not None and iv is not None and age <= iv + SOAK_AGE_SLACK_S else "FAIL",
                "telemetry valid=1 e age_s <= intervallo + %d s" % SOAK_AGE_SLACK_S,
                "valid=%s age_s=%s interval_s=%s" % (tel.get("valid"), tel.get("age_s"), tel.get("interval_s"))))
    return out


def soak_start(ctx, path):
    global CUR
    CUR = Phase("C")
    snap = take_snapshot(ctx)
    plog("firmware %s, stato %s, uptime_s %s, heap_free %s" % (snap["fw"], snap["status"].get("state"),
         snap["status"].get("uptime_s"), snap["status"].get("heap_free")))
    if snap["status"].get("state") != "running" or snap["sensor"].get("state") != "ok":
        print("ERRORE: serve state=running e sensor ok per avviare il soak (status=%s, sensor=%s)"
              % (snap["status"].get("state"), snap["sensor"].get("state")))
        return 1
    if snap["status"].get("ip"):
        snap["status"]["ip"] = "<ip>"   # repo pubblico: lo snapshot finisce in kb/tests/data
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(snap, f, indent=1)
        f.write("\n")
    print("snapshot salvato: %s" % path)
    print("Soak avviato alle %s: lascia la board collegata e in rete; fra %.0f h esegui --soak-end." % (snap["saved_at"], SOAK_MIN_H))
    return 0


def phase_c_end(ctx, snap):
    now = {"status": get_status(ctx), "sensor": get_sensor(ctx), "info": kv(tx(ctx, "info")[0])}
    tel = kv(tx(ctx, "telemetry")[0])
    elapsed = time.time() - snap["epoch"]
    plog("soak: %.2f h dallo snapshot del %s" % (elapsed / 3600.0, snap["saved_at"]))
    r = "REQ-002-15"
    for esito, nome, det in soak_compare(snap, now, elapsed, tel):
        if esito == "INFO":
            info(r, nome, det)
        else:
            chk(r, nome, esito == "PASS", det)
    ev(r, "soak %.2f h (snapshot %s): uptime %s -> %s, heap_free %s -> %s, heap_min %s -> %s, recoveries %s -> %s" % (
        elapsed / 3600.0, snap["saved_at"], snap["status"].get("uptime_s"), now["status"].get("uptime_s"),
        snap["status"].get("heap_free"), now["status"].get("heap_free"), snap["status"].get("heap_min"),
        now["status"].get("heap_min"), snap["sensor"].get("recoveries"), now["sensor"].get("recoveries")))


# ------------------------------------------------------------------------------------------ report
def verdicts(ph):
    out = {}
    for r in REQS[ph.name]:
        res = ph.checks[r]
        ev_txt = "; ".join(ph.evidence[r])
        fails = [n for st, n in res if st == "FAIL"]
        if fails:
            out[r] = ("FAIL", "falliti: " + "; ".join(fails) + ("; " + ev_txt if ev_txt else ""))
        elif not res and ph.partial:
            out[r] = (SKIPPED, "nessun passo eseguito per questo requisito (--steps)")
        elif not res:
            out[r] = ("FAIL", "nessun controllo eseguito")
        elif any(st == "MANUAL" for st, _ in res):
            n = sum(1 for st, _ in res if st == "MANUAL")
            out[r] = ("MANUAL", (ev_txt + "; " if ev_txt else "") + "%d controlli manuali da confermare" % n)
        else:
            out[r] = ("PASS", ev_txt)
    return out


def section_text(ph, v, ctx, cmd):
    rows = "\n".join("| %s | %s | %s |" % (r, v[r][0], redact(v[r][1]).replace("|", "/")[:300]) for r in REQS[ph.name])
    extra = "\n".join("- " + e for e in ph.extra)
    skip = ("  REQ-", "firmware ")
    keep = [l for l in ph.log if not l.startswith(skip) and not l.startswith("--- ")
            and not (l.startswith("[REQ-002-") and " PASS  " in l)]   # i PASS sono gia' nella tabella
    log = "\n".join(l[:200] for l in select_log(keep, LOG_LINES[ph.name], 8))
    return """## Fase %(n)s — %(t)s

- Eseguita: %(when)s; firmware %(fw)s; comando `%(cmd)s`.
%(extra)s

| Requisito | Esito | Evidenza |
| :--- | :---: | :--- |
%(rows)s

```text
%(log)s
```
""" % dict(n=ph.name, t=PHASE_TITLES[ph.name], when=ph.when, fw=ctx["fw"], cmd=redact(cmd), extra=extra, rows=rows, log=log)


def write_report(path, done, ctx, today, cmd):
    """Sostituisce solo le sezioni delle fasi eseguite; le altre del file esistente restano."""
    sections = {}
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            old = f.read()
        for m in re.finditer(r"^## Fase ([A-C]) .*?(?=^## |\Z)", old, re.S | re.M):
            sections[m.group(1)] = m.group(0).rstrip() + "\n"
    for name, (ph, v) in done.items():
        sections[name] = section_text(ph, v, ctx, cmd)
    order = sorted(sections)
    head = []
    for n in order:
        m = re.search(r"^- Eseguita: (.*)$", sections[n], re.M)
        c = re.findall(r"^\| REQ-002-\d+ \| (PASS|FAIL|MANUAL|NON ESEGUITO) \|", sections[n], re.M)
        if m:
            head.append("- Fase %s: %s — %d PASS, %d FAIL, %d MANUAL%s" % (n, m.group(1).split(";")[0], c.count("PASS"), c.count("FAIL"),
                        c.count("MANUAL"), ", %d NON ESEGUITO" % c.count(SKIPPED) if SKIPPED in c else ""))
    text = """---
titolo: Report HIL spec 002 del %(today)s
tag: [test, spec-002, hil, nodo-base]
fonti: [../../tools/hil/hil_002.py, ../../specs/002-nodo-base/requirements.md, ../firmware/test-hil-002.md]
aggiornato: %(today)s
stato: verificato
---

# Report HIL spec 002 — %(today)s

Script: `tools/hil/hil_002.py`; descrizione, soglie e opzioni: [test HIL spec 002](../firmware/test-hil-002.md).
Ogni sezione contiene solo l'ultima esecuzione della fase.

%(head)s

%(sections)s""" % dict(today=today, head="\n".join(head), sections="\n".join(sections[n] for n in order))
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return text.count("\n")


# ------------------------------------------------------------------------------------------ main
def preflight(port):
    try:
        s = sc.open_console(port)
    except Exception as e:
        print("  apertura %s: %s" % (port, e))
        return None
    if ping_ok(s, 3):
        return s
    try:
        s.close()
    except Exception:
        pass
    return None


def latest_snapshot(explicit):
    if explicit:
        return explicit if os.path.exists(explicit) else None
    files = sorted(glob.glob(os.path.join(ROOT, "kb", "tests", "data", "002-soak-*.json")), key=os.path.getmtime)
    return files[-1] if files else None


def main():
    global CUR
    ap = argparse.ArgumentParser(description="Test HIL della spec 002 (nodo base).")
    ap.add_argument("--phases", default=None, help="fasi da eseguire: A, B oppure A,B (default A)")
    ap.add_argument("--interactive", action="store_true", help="abilita la fase B (serve l'utente)")
    ap.add_argument("--unplug-sensor", action="store_true", help="fase B: prova facoltativa col sensore scollegato")
    ap.add_argument("--soak-start", action="store_true", help="fase C: salva lo snapshot iniziale e termina")
    ap.add_argument("--soak-end", action="store_true", help="fase C: confronta con lo snapshot (>= 2 h dopo)")
    ap.add_argument("--soak-file", help="snapshot del soak (default: kb/tests/data/002-soak-<data>.json / il piu' recente)")
    ap.add_argument("--soak-hours", type=float, default=SOAK_MIN_H, help="ore minime fra snapshot e --soak-end (default 2)")
    ap.add_argument("--steps", help="solo questi passi delle fasi A/B, separati da virgola (nomi esatti di A_STEPS/B_STEPS, "
                                    "senza distinzione di maiuscole, es. 'mDNS,log' o 'BOOT 17 s,BOOT 7 s e LED'); serve per "
                                    "ripetere un passo (es. senza rifare `sensor frc`, consentito una sola volta); "
                                    "i requisiti non toccati risultano NON ESEGUITO")
    ap.add_argument("--port")
    ap.add_argument("--config", default=os.path.join(ROOT, "config.toml"), help="config.toml passato a provision.py")
    ap.add_argument("--report", help="percorso del report (default kb/tests/002-hil-report-<data>.md)")
    ap.add_argument("--no-report", action="store_true")
    a = ap.parse_args()

    today = datetime.date.today().isoformat()
    soak = a.soak_start or a.soak_end
    snap, snap_path = None, None
    if a.soak_start and a.soak_end:
        print("ERRORE: --soak-start e --soak-end sono alternativi")
        return 2
    if soak:
        if a.phases is not None or a.interactive or a.unplug_sensor:
            print("ERRORE: --soak-start/--soak-end non si combinano con --phases/--interactive/--unplug-sensor")
            return 2
        if a.soak_end:
            snap_path = latest_snapshot(a.soak_file)
            if not snap_path:
                print("ERRORE: nessuno snapshot del soak: esegui prima --soak-start")
                return 2
            try:
                with open(snap_path, encoding="utf-8") as f:
                    snap = json.load(f)
                elapsed_h = (time.time() - snap["epoch"]) / 3600.0
            except (OSError, ValueError, KeyError) as e:
                print("ERRORE: snapshot illeggibile (%s): %s" % (snap_path, e))
                return 2
            if elapsed_h < a.soak_hours:
                print("ERRORE: dallo snapshot sono passate %.2f h, ne servono almeno %.2f" % (elapsed_h, a.soak_hours))
                return 2
        else:
            snap_path = a.soak_file or snapshot_path(today)
        phases = ["C"]
    else:
        phases = [p.strip().upper() for p in (a.phases or "A").split(",") if p.strip()]
        if "C" in phases:
            print("ERRORE: la fase C e' il soak: usa --soak-start e --soak-end")
            return 2
        bad = [p for p in phases if p not in PHASES]
        if bad or not phases:
            print("ERRORE: fasi non valide: %s" % (bad or a.phases))
            return 2
        phases = sorted(set(phases))
        if "B" in phases and not a.interactive:
            print("ERRORE: la fase B richiede l'utente: aggiungi --interactive")
            return 2
        if a.unplug_sensor and "B" not in phases:
            print("ERRORE: --unplug-sensor vale solo per la fase B")
            return 2
        if a.steps:
            valid = {s[0].lower() for n in phases for s in (A_STEPS if n == "A" else B_STEPS)}
            wrong = [x.strip() for x in a.steps.split(",") if x.strip() and x.strip().lower() not in valid]
            if wrong:
                print("ERRORE: passi sconosciuti per le fasi scelte: %s (validi: %s)" % (
                    ", ".join(wrong), ", ".join(s[0] for n in phases for s in (A_STEPS if n == "A" else B_STEPS))))
                return 2
        if not os.path.exists(a.config):
            print("ERRORE: config.toml non trovato (%s): copia config.example.toml e compilalo" % a.config)
            return 2

    port = a.port or sc.find_port()
    if not port:
        print("ERRORE: nessuna porta 303A")
        return 2
    ctx = {"s": None, "port": port, "port_arg": a.port, "fw": "n/d", "config": a.config, "unplug": a.unplug_sensor,
           "steps": [x.strip() for x in a.steps.split(",") if x.strip()] if a.steps else None}
    s = preflight(port)
    if not s and recover_console(ctx, port):   # console muta (flash o riavvio senza host): recupero
        s = ctx["s"]
    if not s:
        print("ERRORE: la board non risponde a ping nemmeno dopo il recupero (forse in download mode: recupera con "
              "'python -m esptool --chip esp32s2 -p %s --after hard-reset chip-id')" % port)
        return 2
    ctx["s"] = s
    cmd = "python -P tools/hil/hil_002.py " + " ".join(sys.argv[1:])

    if a.soak_start:
        try:
            return soak_start(ctx, snap_path)
        finally:
            close(ctx)

    done = {}
    for name in phases:
        ph = CUR = Phase(name)
        plog("=== Fase %s — %s ===" % (name, PHASE_TITLES[name]))
        try:
            if name == "C":
                ctx["fw"] = snap.get("fw", "n/d")
                phase_c_end(ctx, snap)
            else:
                PHASES[name](ctx)
        except (serial.SerialException, OSError) as e:
            chk(REQS[name][0], "porta persa: %s" % e, False)
        except Exception as e:
            chk(REQS[name][0], "eccezione: %r" % e, False, traceback.format_exc().splitlines()[-3:])
        ph.extra.append("Recuperi della console muta in questa esecuzione: %d" % RECOVERIES["n"])
        ph.extra.append("recuperi con esptool: %d" % RECOVERIES["esptool"])
        ph.partial = bool(ctx.get("steps"))
        done[name] = (ph, verdicts(ph))
        for r in REQS[name]:
            plog("  %-11s %-12s %s" % (r, done[name][1][r][0], done[name][1][r][1][:200]))
    CUR = None
    close(ctx)

    fails = [r for n in done for r in REQS[n] if done[n][1][r][0] == "FAIL"]
    print("")
    print("%-12s %-12s %s" % ("Requisito", "Esito", "Evidenza"))
    for n in done:
        for r in REQS[n]:
            print("%-12s %-12s %s" % (r, done[n][1][r][0], redact(done[n][1][r][1])))
    print("RISULTATO: %s" % ("FAIL (%s)" % ", ".join(fails) if fails else "OK (nessun FAIL)"))
    if not a.no_report:
        path = a.report or os.path.join(ROOT, "kb", "tests", "002-hil-report-%s.md" % today)
        n = write_report(path, done, ctx, today, cmd)
        print("report: %s (%d righe)" % (path, n))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
