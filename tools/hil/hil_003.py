"""Test su hardware della spec 003 (MQTT, OTA, Home Assistant): fasi A, B e C (soak di 24 h).

A  automatica (~45 min con l'OTA): REQ-003-01...11, client di prova paho-mqtt sul broker della LAN.
B  con l'utente (--interactive, ~5 min): `offline` allo scollegamento del cavo USB (REQ-02), entita' in Home Assistant
   (REQ-10, MANUAL).
C  soak (REQ-12) in due tempi: --soak-start salva uno snapshot e avvia un sottoscrittore leggero in background
   (processo staccato, file di eventi sotto kb/tests/data/); --soak-end (>= 24 h dopo) lo ferma e confronta.

Si basa SOLO sul contratto di T1 (kb/firmware/mqtt-configurazione.md, mqttnode.h) e di specs/003-mqtt/. Riusa da hil_002.py
apertura e recupero della console, registro dei controlli, redazione, provisioning (`import hil_002 as h2`).

BROKER: legge SOLO mqtt.host, mqtt.port, mqtt.username e mqtt.password di config.toml (tomllib); non li stampa e non li scrive
mai (nel report: `<broker>`); --broker/--broker-port li sovrascrivono. La porta seriale e' --port (come in hil_002).

PORTA SERIALE: stesse regole di hil_002 (solo serial_console.open_console, recupero della console muta con `reboot` alla cieca
ed esptool). I test passano da MQTT; la seriale serve per status, config get, sensor, log e per provision.py.

SCRITTURE NELLA EEPROM DEL SENSORE (approvate con la spec): in tutta la fase A, nell'ordine, UN `cmd/sensor_factory_reset`
con confirm e UNA `cmd/frc` con riferimento = ultima lettura istantanea. Con --skip-eeprom non si fanno (passi NON ESEGUITO).

Uso: python -P tools/hil/hil_003.py [--phases A,B] [--steps NOMI] [--interactive] [--ota-good BIN] [--ota-bad BIN]
                                    [--ota-port 8070] [--skip-eeprom] [--keepalive 60] [--broker H] [--broker-port N]
                                    [--port COM58] [--config config.toml] [--report PATH | --no-report]
                                    [--soak-start | --soak-end | --soak-stop] [--soak-file PATH] [--soak-hours 24]
Exit code: 0 senza FAIL (MANUAL e NON ESEGUITO non contano), 1 con FAIL, 2 argomenti sbagliati o board/broker non raggiungibili.
"""
import argparse
import datetime
import functools
import glob
import http.server
import json
import os
import re
import secrets
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time
import tomllib
import traceback

import serial

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hil_002 as h2  # noqa: E402
import serial_console as sc  # noqa: E402

ROOT = h2.ROOT
DATA_DIR = os.path.join(ROOT, "kb", "tests", "data")

# ------------------------------------------------------------------------------------------ soglie
KEEPALIVE_S = 60              # D1: keepalive del nodo (--keepalive)
TEL_INTERVAL_S = 30           # intervallo di telemetria del passo REQ-03
TEL_COUNT = 4                 # messaggi da raccogliere
TEL_TOL_S = 6.0               # tolleranza sull'intervallo fra messaggi (arrivo sul PC)
SET_TIMEOUT_S = 10.0
FRC_TIMEOUT_S = 240
FRC_MIN_RUN_S = 185
FRC_MAX_CORR = 50
ONLINE_WAIT_S = 90            # `online` dopo un riavvio
OFFLINE_WAIT_S = 100          # `offline` dopo cmd/reboot (esplicito o LWT)
BACKOFF_WATCH_S = 110
BACKOFF_EXPECT = (5, 10, 30)
OTA_RESULT_S = 180
OTA_ROLLBACK_S = 300          # timer di rollback del firmware (REQ-09)
OTA_BACK_S = 200              # margine dopo il timer
OTA_HTTP_PORT = 8070
CONFIG_WAIT_S = 8.0
SOAK_MIN_H = 24.0
SOAK_INTERVAL_S = 300
SOAK_GAP_SLACK_S = 90
SOAK_HEAP_LOSS = 4096
SOAK_UPTIME_SLACK_S = 120
SOAK_HB_STALE_S = 180
SOAK_MAX_H = 96.0             # il sottoscrittore si ferma da solo dopo tante ore
USER_TIMEOUT_S = 120

REQS = {
    "A": ["REQ-003-%02d" % i for i in range(1, 12)],
    "B": ["REQ-003-02", "REQ-003-10"],
    "C": ["REQ-003-12"],
}
PHASE_TITLES = {"A": "automatica", "B": "con l'utente", "C": "soak"}
LOG_LINES = {"A": 40, "B": 14, "C": 10}
SKIPPED = h2.SKIPPED
REPORT_MAX_LINES = 150
RESTORE_KEYS = ("sensor.measure_mode", "sensor.temp_offset_c", "sensor.altitude_m", "sensor.asc_enabled",
                "sensor.asc_target_ppm", "telemetry.publish_interval_s", "ha.discovery")
# chiave di `config get` -> chiave del JSON di `set`/`config`
SET_KEYS = {"sensor.measure_mode": "measure_mode", "sensor.temp_offset_c": "temp_offset_c",
            "sensor.altitude_m": "altitude_m", "sensor.asc_enabled": "asc_enabled",
            "sensor.asc_target_ppm": "asc_target_ppm", "telemetry.publish_interval_s": "publish_interval_s",
            "ha.discovery": "ha_discovery"}
FORBIDDEN_CONFIG_KEYS = ("password", "ssid", "host", "username", "user", "ip", "netmask", "gateway", "dns", "secret", "token")
DISCOVERY_SENSORS = ("co2", "temperature", "humidity")

plog, chk, info, ev, prompt, manual = h2.plog, h2.chk, h2.info, h2.ev, h2.prompt, h2.manual


class Phase:
    """Registro di una fase: stessa interfaccia di hil_002.Phase (checks/evidence/log), con i REQ-003."""

    def __init__(self, name):
        self.name = name
        self.checks = {r: [] for r in REQS[name]}
        self.evidence = {r: [] for r in REQS[name]}
        self.log = []
        self.when = datetime.datetime.now().strftime("%Y-%m-%d %H:%M")
        self.extra = []
        self.partial = False
        self.skipped = set()   # requisiti NON ESEGUITO (es. OTA senza file)


# ------------------------------------------------------------------------------------------ funzioni pure
def load_broker(path):
    """Legge SOLO [mqtt] host, port, username, password da config.toml. ValueError se manca l'host."""
    with open(path, "rb") as f:
        data = tomllib.load(f)
    m = data.get("mqtt", {})
    host = str(m.get("host", "")).strip()
    if not host:
        raise ValueError("config.toml: mqtt.host mancante")
    return {"host": host, "port": int(m.get("port", 1883)), "username": str(m.get("username", "")),
            "password": str(m.get("password", ""))}


def register_secrets(broker):
    """Host del broker -> `<broker>`; password (e utente se abbastanza lungo da non confondersi coi topic) -> `***`."""
    if broker["host"]:
        h2.REPLACEMENTS.append((broker["host"], "<broker>"))
    for k in ("password", "username"):
        if len(broker[k]) >= 6:
            h2.SECRETS.append(broker[k])


def parse_json(payload):
    """bytes/str -> oggetto JSON o None."""
    try:
        if isinstance(payload, (bytes, bytearray)):
            payload = payload.decode("utf-8")
        return json.loads(payload)
    except (ValueError, UnicodeDecodeError):
        return None


def _is_int(v):
    return isinstance(v, int) and not isinstance(v, bool)


def _is_num(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool)


def check_telemetry(obj):
    """Controlla il JSON di telemetria (ADR-0004): campi, tipi e range plausibili. Restituisce la lista dei problemi."""
    if not isinstance(obj, dict):
        return ["non e' un oggetto JSON"]
    spec = {"co2_ppm": (_is_int, 0, 40000), "temperature_c": (_is_num, -10, 60), "humidity_rh": (_is_num, 0, 100),
            "samples": (_is_int, 1, 100000), "rssi_dbm": (_is_int, -127, 0), "uptime_s": (_is_int, 0, 10 ** 9)}
    bad = []
    for k, (ok_type, lo, hi) in spec.items():
        if k not in obj:
            bad.append("manca %s" % k)
        elif not ok_type(obj[k]):
            bad.append("tipo di %s: %r" % (k, obj[k]))
        elif not lo <= obj[k] <= hi:
            bad.append("%s fuori range: %r" % (k, obj[k]))
    extra = sorted(set(obj) - set(spec))
    if extra:
        bad.append("campi non previsti: %s" % ",".join(extra))
    return bad


def same_value(a, b):
    """Uguaglianza di due valori di `config get` (numeri confrontati come numeri: 4.0 == 4.00)."""
    try:
        return abs(float(a) - float(b)) < 1e-6
    except (TypeError, ValueError):
        return str(a).strip().lower() == str(b).strip().lower()


def intervals(times):
    """Differenze fra istanti consecutivi."""
    return [b - a for a, b in zip(times, times[1:])]


def config_mismatch(cfg, serial_cfg):
    """Confronta il JSON `config` con `config get` (seriale). Restituisce le differenze (lista di testi)."""
    def norm(v):
        s = str(v).strip().lower()
        return {"1": "true", "0": "false"}.get(s, s)
    out = []
    for key, jkey in SET_KEYS.items():
        if key not in serial_cfg:
            continue
        if jkey not in cfg:
            out.append("manca %s" % jkey)
            continue
        a, b = cfg[jkey], serial_cfg[key]
        if isinstance(a, bool):
            a = "true" if a else "false"
        try:
            same = abs(float(a) - float(b)) < 0.01
        except (TypeError, ValueError):
            same = norm(a) == norm(b)
        if not same:
            out.append("%s: %s != %s" % (jkey, a, b))
    return out


def config_leaks(cfg, extra_secrets=()):
    """Chiavi che non devono comparire nel `config` pubblicato (segreti, rete) e segreti noti nel testo. Lista dei problemi."""
    out = []
    for k in cfg:
        lk = k.lower()
        if any(f == lk or lk.startswith(f + "_") or lk.endswith("_" + f) or (len(f) > 4 and f in lk) for f in FORBIDDEN_CONFIG_KEYS):
            if k not in ("device_id", "hostname", "base_topic"):
                out.append("chiave sospetta: %s" % k)
    text = json.dumps(cfg)
    for s in extra_secrets:
        if s and len(s) >= 4 and s in text:
            out.append("contiene un segreto noto")
    return out


def error_matches(obj, prefixes):
    """`obj` = {"ok":false,"error":"<codice>"} con codice senza spazi che inizia per uno dei prefissi."""
    if not isinstance(obj, dict) or obj.get("ok") is not False:
        return False
    e = obj.get("error")
    return isinstance(e, str) and e != "" and " " not in e and any(e.startswith(p) for p in prefixes)


def mqtt_state(status):
    """(chiave, valore) del primo campo di `status` che inizia per `mqtt`, o (None, None)."""
    for k, v in status.items():
        if k.lower().startswith("mqtt"):
            return k, v
    return None, None


def mqtt_is_connected(value):
    v = (value or "").strip().lower()
    if v in ("1", "true", "up", "ok", "online", "yes"):
        return True
    return v.startswith("connected") or v == "connesso"


MQTT_TENT_RE = re.compile(r"^mqtt\b.*?\b(?:fra|in)\s+(\d+)\s*s\b", re.I)


def mqtt_delays(events):
    """Attese (s) dei messaggi di retry MQTT del log (`mqtt: ... fra <s> s`), nell'ordine."""
    out = []
    for _, m in events:
        r = MQTT_TENT_RE.search(m)
        if r:
            out.append(int(r.group(1)))
    return out


def bin_version(path):
    """(versione, nome progetto) dall'esp_app_desc_t di un'immagine app ESP (offset 32, magic 0xABCD5432), o None."""
    try:
        with open(path, "rb") as f:
            head = f.read(112)
    except OSError:
        return None
    if len(head) < 80 or head[0] != 0xE9 or int.from_bytes(head[32:36], "little") != 0xABCD5432:
        return None
    ver = head[48:80].split(b"\0", 1)[0].decode("ascii", "replace")
    prj = head[80:112].split(b"\0", 1)[0].decode("ascii", "replace") if len(head) >= 112 else ""
    return ver, prj


def local_ip_toward(host):
    """IP locale del PC verso `host` (socket UDP senza inviare nulla). Non va mai stampato."""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect((host, 9))
        return s.getsockname()[0]
    finally:
        s.close()


def pick_closed_port(host, candidates=(1, 18830, 28830, 38830, 48830)):
    """Una porta TCP di `host` che rifiuta la connessione (o non risponde): per provare il backoff senza toccare il broker."""
    for p in candidates:
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(1.5)
        try:
            if s.connect_ex((host, p)) != 0:
                return p
        except OSError:
            return p
        finally:
            s.close()
    return None


def soak_analyze(events, interval_s, t_start, t_end, slack_s=SOAK_GAP_SLACK_S):
    """Analisi pura del file di eventi del soak. events = lista di dict {"e","t",...}: `tel` (t, up), `status` (t, v),
    `conn`, `disc`. Restituisce un dict: n, expected, gaps [(t_prima, t_dopo, dt)], resets (uptime indietro), max_dt,
    reconnects, disconnects, offline, up_first/up_last."""
    tel = sorted((e for e in events if e.get("e") == "tel" and t_start <= e["t"] <= t_end), key=lambda e: e["t"])
    times = [e["t"] for e in tel]
    gaps = []
    pts = [t_start] + times + [t_end]
    for a, b in zip(pts, pts[1:]):
        if b - a > interval_s + slack_s:
            gaps.append((a, b, b - a))
    ups = [e.get("up") for e in tel if isinstance(e.get("up"), (int, float))]
    resets = sum(1 for a, b in zip(ups, ups[1:]) if b < a)
    conns = sum(1 for e in events if e.get("e") == "conn")
    return {"n": len(tel), "expected": int((t_end - t_start) // interval_s), "gaps": gaps, "resets": resets,
            "max_dt": max(intervals(times), default=0.0), "reconnects": max(conns - 1, 0),
            "disconnects": sum(1 for e in events if e.get("e") == "disc"),
            "offline": sum(1 for e in events if e.get("e") == "status" and e.get("v") == "offline"),
            "up_first": ups[0] if ups else None, "up_last": ups[-1] if ups else None,
            "t_first": times[0] if times else None, "t_last": times[-1] if times else None}


def soak_verdict(an, elapsed_s, interval_s):
    """Esiti del soak dall'analisi (puro): [(PASS|FAIL|INFO, nome, dettaglio)]."""
    out = []
    exp = an["expected"]
    out.append(("PASS" if an["n"] >= exp - 1 else "FAIL", "telemetria ricevuta ogni ~%d s (messaggi >= attesi - 1)" % interval_s,
                "%d messaggi, attesi %d" % (an["n"], exp)))
    out.append(("PASS" if not an["gaps"] else "FAIL", "nessun buco (> intervallo + %d s)" % SOAK_GAP_SLACK_S,
                "buchi: %s" % (["%.0f s" % g[2] for g in an["gaps"]] or "nessuno") + "; max fra messaggi %.0f s" % an["max_dt"]))
    out.append(("PASS" if an["resets"] == 0 else "FAIL", "nessun riavvio (uptime_s di telemetria mai indietro)", "%d riavvii" % an["resets"]))
    if an["up_first"] is not None and an["t_first"] is not None and an["n"] >= 2:
        grown = an["up_last"] - an["up_first"]
        span = an["t_last"] - an["t_first"]
        out.append(("PASS" if abs(grown - span) <= SOAK_UPTIME_SLACK_S else "FAIL", "uptime_s cresciuto quanto il tempo del soak",
                    "uptime %s -> %s (+%.0f s), tempo %.0f s" % (an["up_first"], an["up_last"], grown, span)))
    out.append(("PASS" if an["offline"] == 0 else "FAIL", "nessun `offline` su status", "%d" % an["offline"]))
    out.append(("INFO", "riconnessioni del sottoscrittore del PC", "%d (disconnessioni %d)" % (an["reconnects"], an["disconnects"])))
    return out


def soak_heap(s0, s1):
    """Heap minimo stabile: heap_min finale >= iniziale - SOAK_HEAP_LOSS. (esito, dettaglio)."""
    h0, h1 = h2.num(s0, "heap_min"), h2.num(s1, "heap_min")
    ok = h0 is not None and h1 is not None and h1 >= h0 - SOAK_HEAP_LOSS
    return ("PASS" if ok else "FAIL"), "heap_min %s -> %s (tolleranza %d B)" % (s0.get("heap_min"), s1.get("heap_min"), SOAK_HEAP_LOSS)


def select_log(keep, maxn, tail):
    """Righe di log per il report: tutte se <= maxn, altrimenti i prompt, le righe FAIL/MANUAL e le ultime `tail`."""
    if len(keep) <= maxn:
        return list(keep)

    def important(line):
        return line.startswith(">>>") or (line.startswith("[REQ-003-") and (" FAIL  " in line or " MANUAL  " in line))
    idx = {i for i, l in enumerate(keep) if important(l)} | set(range(max(0, len(keep) - tail), len(keep)))
    return [keep[i] for i in sorted(idx)][-maxn:]


# ------------------------------------------------------------------------------------------ client MQTT
def _new_client(client_id, user, password):
    import paho.mqtt.client as mqtt
    ver = getattr(mqtt, "CallbackAPIVersion", None)
    c = mqtt.Client(ver.VERSION1, client_id=client_id) if ver is not None else mqtt.Client(client_id)
    if user:
        c.username_pw_set(user, password or None)
    return c


class Probe:
    """Client di prova: raccoglie tutti i messaggi delle sottoscrizioni; i messaggi si cercano con `wait` a partire da un
    `mark()` (indice nella lista). Si riconnette da solo e risottoscrive."""

    def __init__(self, broker, subs, client_id=None):
        self.broker, self.subs = broker, list(subs)
        self.cond = threading.Condition()
        self.msgs = []
        self.connected = False
        self.connects = 0
        self.c = _new_client(client_id or "hil003-%s" % secrets.token_hex(3), broker["username"], broker["password"])
        self.c.on_connect = self._on_connect
        self.c.on_disconnect = self._on_disconnect
        self.c.on_message = self._on_message

    def _on_connect(self, c, ud, flags, rc):
        with self.cond:
            self.connected = rc == 0
            if rc == 0:
                self.connects += 1
                for t, q in self.subs:
                    c.subscribe(t, q)
            self.cond.notify_all()

    def _on_disconnect(self, c, ud, rc):
        with self.cond:
            self.connected = False
            self.cond.notify_all()

    def _on_message(self, c, ud, m):
        with self.cond:
            self.msgs.append({"i": len(self.msgs), "t": time.time(), "topic": m.topic, "payload": bytes(m.payload), "qos": m.qos, "retain": bool(m.retain)})
            self.cond.notify_all()

    def start(self, timeout=10.0):
        self.c.connect_async(self.broker["host"], self.broker["port"], keepalive=30)
        self.c.loop_start()
        end = time.time() + timeout
        with self.cond:
            while not self.connected and time.time() < end:
                self.cond.wait(0.2)
        return self.connected

    def stop(self):
        try:
            self.c.loop_stop()
            self.c.disconnect()
        except Exception:
            pass

    def mark(self):
        with self.cond:
            return len(self.msgs)

    def wait(self, pred, timeout, since=0):
        """Primo messaggio (dall'indice `since`) per cui pred(msg) e' vero, entro `timeout` s; altrimenti None."""
        end = time.time() + timeout
        pos = since
        with self.cond:
            while True:
                while pos < len(self.msgs):
                    m = self.msgs[pos]
                    pos += 1
                    if pred(m):
                        return m
                left = end - time.time()
                if left <= 0:
                    return None
                self.cond.wait(min(left, 0.5))

    def since(self, since, pred=lambda m: True):
        with self.cond:
            return [m for m in self.msgs[since:] if pred(m)]

    def publish(self, topic, payload, qos=1, retain=False):
        self.c.publish(topic, payload, qos=qos, retain=retain)


def fetch_retained(broker, topic_filter, wait=3.0):
    """Cliente nuovo: sottoscrive e raccoglie per `wait` s i messaggi RETAINED consegnati. {topic: (payload, qos)}."""
    out = {}
    cond = threading.Event()

    def on_connect(c, ud, flags, rc):
        if rc == 0:
            c.subscribe(topic_filter, 1)

    def on_message(c, ud, m):
        if m.retain and m.payload:
            out[m.topic] = (bytes(m.payload), m.qos)

    c = _new_client("hil003-f-%s" % secrets.token_hex(3), broker["username"], broker["password"])
    c.on_connect, c.on_message = on_connect, on_message
    c.connect_async(broker["host"], broker["port"], keepalive=30)
    c.loop_start()
    cond.wait(wait)
    c.loop_stop()
    c.disconnect()
    return out


# ------------------------------------------------------------------------------------------ helpers dei passi
def topic(ctx, *parts):
    return "/".join((ctx["base"],) + parts)


def is_topic(t):
    return lambda m: m["topic"] == t


def set_call(ctx, payload, timeout=SET_TIMEOUT_S):
    """Pubblica su <base>/set e attende <base>/set/result. Restituisce (oggetto JSON o None, messaggio)."""
    pr = ctx["probe"]
    m0 = pr.mark()
    pr.publish(topic(ctx, "set"), payload)
    msg = pr.wait(is_topic(topic(ctx, "set", "result")), timeout, m0)
    return (parse_json(msg["payload"]) if msg else None), msg


def cmd_call(ctx, name, payload, timeout=SET_TIMEOUT_S):
    """Pubblica su <base>/cmd/<name> e attende <base>/cmd/<name>/result. Restituisce (oggetto JSON o None, messaggio)."""
    pr = ctx["probe"]
    m0 = pr.mark()
    pr.publish(topic(ctx, "cmd", name), payload)
    msg = pr.wait(is_topic(topic(ctx, "cmd", name, "result")), timeout, m0)
    return (parse_json(msg["payload"]) if msg else None), msg


def wait_status(ctx, value, timeout, since):
    return ctx["probe"].wait(lambda m: m["topic"] == topic(ctx, "status") and m["payload"].decode("utf-8", "replace") == value,
                             timeout, since)


def wait_config_msg(ctx, since, timeout=CONFIG_WAIT_S):
    m = ctx["probe"].wait(is_topic(topic(ctx, "config")), timeout, since)
    return (parse_json(m["payload"]) if m else None), m


def serial_cfg(ctx):
    return h2.get_config(ctx)


def setup(ctx):
    """Una volta per esecuzione: board in running, device_id, base_topic, client di prova, configurazione di partenza."""
    if ctx.get("probe"):
        return
    st = h2.get_status(ctx)
    if st.get("state") != "running":
        plog("  stato %s: provisioning prima di iniziare" % st.get("state"))
        h2.run_provision(ctx)
        st = h2.wait_state(ctx, "running", h2.RUN_TIMEOUT_S) or {}
    if st.get("state") != "running":
        raise RuntimeError("la board non e' in state=running (%s)" % st.get("state"))
    ctx["did"] = st.get("device_id", "")
    ctx["base"] = h2.get_config(ctx, "mqtt.base_topic").get("mqtt.base_topic", "")
    if not ctx["did"] or not ctx["base"]:
        raise RuntimeError("device_id o mqtt.base_topic non letti dalla board")
    d = h2.kv(h2.tx(ctx, "info")[0])
    ctx["fw"] = d.get("fw_version", "n/d")
    subs = [(ctx["base"] + "/#", 1), ("homeassistant/sensor/%s/#" % ctx["did"], 1)]
    pr = Probe(ctx["broker"], subs)
    if not pr.start():
        raise RuntimeError("client di prova non connesso al broker")
    ctx["probe"] = pr
    cfg = h2.get_config(ctx)
    ctx["orig"] = {k: cfg[k] for k in RESTORE_KEYS if k in cfg}
    plog("  device_id %s, base_topic %s, firmware %s" % (ctx["did"], ctx["base"], ctx["fw"]))


def needs_setup(fn):
    @functools.wraps(fn)
    def wrapper(ctx):
        setup(ctx)
        return fn(ctx)
    return wrapper


def restore_set(ctx):
    """`set` con i valori di partenza (solo le chiavi diverse da quelle attuali). True se riuscito o gia' uguale."""
    cur = h2.get_config(ctx)
    obj = {}
    for key, jkey in SET_KEYS.items():
        if key in ctx["orig"] and not same_value(cur.get(key), ctx["orig"][key]):
            v = ctx["orig"][key]
            if jkey in ("asc_enabled", "ha_discovery"):
                obj[jkey] = v.lower() in ("1", "true")
            elif jkey == "measure_mode":
                obj[jkey] = v
            else:
                obj[jkey] = float(v) if jkey == "temp_offset_c" else int(float(v))
    if not obj:
        return True
    res, _ = set_call(ctx, json.dumps(obj))
    return bool(res and res.get("ok") is True)


def nonempty_status_online(ctx):
    got = fetch_retained(ctx["broker"], topic(ctx, "status"))
    return got.get(topic(ctx, "status"))


# ------------------------------------------------------------------------------------------ fase A
def a_prep(ctx):
    """Passo 1: board, broker, client di prova, campo mqtt di status (REQ-01)."""
    r = "REQ-003-01"
    setup(ctx)
    chk(r, "ping", h2.tx(ctx, "ping", 2.0)[1] == "OK")
    chk(r, "client di prova connesso al broker (<broker>)", ctx["probe"].connected)
    st = h2.get_status(ctx)
    chk(r, "state=running", st.get("state") == "running", st.get("state"))
    ev(r, "base_topic %s, firmware %s, broker raggiunto dal client di prova" % (ctx["base"], ctx["fw"]))


def a_connect(ctx):
    """Passo 2: connessione, `online` retained (REQ-01, REQ-02)."""
    r1, r2 = "REQ-003-01", "REQ-003-02"
    got = nonempty_status_online(ctx)
    chk(r2, "status retained = online (cliente nuovo)", got is not None and got[0] == b"online", got)
    if got:
        chk(r2, "status pubblicato con QoS 1", got[1] == 1, "qos=%d" % got[1])
    st = h2.get_status(ctx)
    k, v = mqtt_state(st)
    chk(r1, "status mostra lo stato MQTT (campo mqtt*)", k is not None, "chiavi: %s" % ",".join(sorted(st)))
    if k:
        chk(r1, "stato MQTT = connesso", mqtt_is_connected(v), "%s=%s" % (k, v))
    events = [m for _, m in h2.get_log(ctx) if re.search(r"mqtt", m, re.I)]
    chk(r1, "evento MQTT nel log alla connessione", bool(events), events[-3:])
    ev(r2, "status retained online (QoS 1)")
    ev(r1, "status %s=%s; eventi MQTT nel log: %d" % (k, v, len(events)))


def a_telemetry(ctx):
    """Passo 3: telemetria a 30 s: campi, tipi, intervallo, QoS 0, senza retain (REQ-03)."""
    r = "REQ-003-03"
    pr = ctx["probe"]
    m0 = pr.mark()
    res, _ = set_call(ctx, json.dumps({"publish_interval_s": TEL_INTERVAL_S}))
    chk(r, "set publish_interval_s=%d -> {\"ok\":true}" % TEL_INTERVAL_S, res == {"ok": True}, res)
    msgs = []
    end = time.time() + TEL_INTERVAL_S * (TEL_COUNT + 2)
    pos = m0
    while len(msgs) < TEL_COUNT and time.time() < end:
        m = pr.wait(is_topic(topic(ctx, "telemetry")), max(1.0, end - time.time()), pos)
        if not m:
            break
        msgs.append(m)
        pos = m["i"] + 1
    chk(r, "ricevuti %d messaggi di telemetria" % TEL_COUNT, len(msgs) >= TEL_COUNT, "%d" % len(msgs))
    problems = []
    for m in msgs:
        problems += check_telemetry(parse_json(m["payload"]))
    chk(r, "campi e tipi di ADR-0004 in ogni messaggio", msgs and not problems, problems[:4])
    if msgs:
        chk(r, "QoS 0 e senza retain", all(m["qos"] == 0 and not m["retain"] for m in msgs), [(m["qos"], m["retain"]) for m in msgs])
        ctx["last_tel"] = parse_json(msgs[-1]["payload"])
    dts = intervals([m["t"] for m in msgs])
    info(r, "intervalli fra i messaggi (s)", ["%.1f" % d for d in dts])
    steady = dts[1:]   # il primo intervallo include l'azzeramento del periodo dovuto al set
    chk(r, "intervallo reale %d s +/- %.0f s" % (TEL_INTERVAL_S, TEL_TOL_S), bool(steady)
        and all(abs(d - TEL_INTERVAL_S) <= TEL_TOL_S for d in steady), ["%.1f" % d for d in steady])
    ups = [parse_json(m["payload"]).get("uptime_s") for m in msgs if isinstance(parse_json(m["payload"]), dict)]
    chk(r, "uptime_s cresce (nessun riavvio)", len(ups) >= 2 and all(b > a for a, b in zip(ups, ups[1:])), ups)
    retained = fetch_retained(ctx["broker"], topic(ctx, "telemetry"), 2.0)
    chk(r, "nessun messaggio telemetry retained sul broker", not retained)
    ev(r, "%d messaggi, intervalli %s s, ultimo %s" % (len(msgs), ["%.0f" % d for d in dts], msgs and msgs[-1]["payload"].decode()))


def a_set_valid(ctx):
    """Passo 4: `set` valido, tutto-o-niente applicato, `config` dopo il set (REQ-04, REQ-05)."""
    r4, r5 = "REQ-003-04", "REQ-003-05"
    cfg0 = h2.get_config(ctx)
    off0 = h2.num(cfg0, "sensor.temp_offset_c") or 4.0
    alt0 = int(h2.num(cfg0, "sensor.altitude_m") or 0)
    # offset lontano da quello di fabbrica (4,0): serve alla prova indiretta del factory reset
    off = off0 + 4.0 if off0 + 4.0 <= 20.0 else off0 - 4.0
    alt = 100 if alt0 != 100 else 200
    ctx["test_offset"], ctx["test_alt"] = off, alt
    up0 = h2.num(h2.get_status(ctx), "uptime_s")
    m0 = ctx["probe"].mark()
    res, _ = set_call(ctx, json.dumps({"temp_offset_c": off, "altitude_m": alt}))
    chk(r4, "set {temp_offset_c, altitude_m} -> {\"ok\":true}", res == {"ok": True}, res)
    cfg1 = h2.get_config(ctx)
    chk(r4, "valori applicati e visibili in `config get`", abs((h2.num(cfg1, "sensor.temp_offset_c") or -1) - off) < 0.01
        and h2.num(cfg1, "sensor.altitude_m") == alt, "%s %s" % (cfg1.get("sensor.temp_offset_c"), cfg1.get("sensor.altitude_m")))
    st = h2.get_status(ctx)
    chk(r4, "nessun riavvio (uptime_s cresce)", up0 is not None and (h2.num(st, "uptime_s") or 0) > up0)
    chk(r4, "misura ripresa (sensor ok)", h2.wait_sensor_ok(ctx, 60) is not None)
    obj, m = wait_config_msg(ctx, m0)
    chk(r5, "`config` pubblicato dopo il set riuscito", obj is not None)
    if obj is not None:
        chk(r5, "`config` riporta i nuovi valori", abs(obj.get("temp_offset_c", -1) - off) < 0.01 and obj.get("altitude_m") == alt, obj)
        chk(r5, "`config` QoS <= 1 e senza retain", not m["retain"], "qos=%d retain=%s" % (m["qos"], m["retain"]))
    ev(r4, "set valido: offset %.1f, altitudine %d applicati, nessun riavvio" % (off, alt))
    ev(r5, "config dopo set: %s" % ("ricevuto" if obj is not None else "NON ricevuto"))


INVALID_SETS = [
    ("JSON rotto", '{"temp_offset_c":', ("invalid_json",)),
    ("non un oggetto", "[1,2]", ("not_an_object",)),
    ("oggetto vuoto", "{}", ("empty",)),
    ("chiave ignota", '{"foo":1}', ("unknown_key",)),
    ("chiave di rete wifi", '{"wifi.ssid":"x"}', ("network_key_forbidden",)),
    ("chiave di rete mqtt", '{"mqtt.host":"x"}', ("network_key_forbidden",)),
    ("tipo (stringa al posto di numero)", '{"altitude_m":"100"}', ("invalid_type", "invalid_value")),
    ("tipo (numero al posto di bool)", '{"asc_enabled":1}', ("invalid_type",)),
    ("fuori range", '{"altitude_m":5000}', ("out_of_range", "invalid_value")),
    ("vincolo incrociato (intervallo 47)", '{"publish_interval_s":47}', ("interval_not_multiple_of",)),
    ("valido + non valido (tutto o niente)", '{"temp_offset_c":6.0,"altitude_m":9999}', ("out_of_range", "invalid_value")),
]


def a_set_invalid(ctx):
    """Passo 5: `set` non validi: errore e nulla cambia (REQ-04)."""
    r = "REQ-003-04"
    before = h2.get_config(ctx)
    m0 = ctx["probe"].mark()
    for name, payload, codes in INVALID_SETS:
        res, _ = set_call(ctx, payload)
        chk(r, "set non valido: %s -> ok:false %s" % (name, "/".join(codes)), error_matches(res, codes), res)
    after = h2.get_config(ctx)
    chk(r, "nessuna chiave di configurazione e' cambiata", after == before,
        {k: (before.get(k), after.get(k)) for k in set(before) | set(after) if before.get(k) != after.get(k)})
    cfgs = ctx["probe"].since(m0, is_topic(topic(ctx, "config")))
    chk(r, "nessun `config` pubblicato dai set falliti", not cfgs, "%d" % len(cfgs))
    ev(r, "%d payload non validi rifiutati con codici stabili, configurazione invariata" % len(INVALID_SETS))


def a_config(ctx):
    """Passo 6: `config` su get_config, coerenza con la board, nessun segreto (REQ-05)."""
    r = "REQ-003-05"
    m0 = ctx["probe"].mark()
    ctx["probe"].publish(topic(ctx, "cmd", "get_config"), "")
    obj, m = wait_config_msg(ctx, m0)
    chk(r, "`config` pubblicato su cmd/get_config", obj is not None)
    if obj is None:
        return
    chk(r, "`config` senza retain", not m["retain"])
    chk(r, "device_id e base_topic coerenti", obj.get("device_id") == ctx["did"] and obj.get("base_topic") == ctx["base"],
        {k: obj.get(k) for k in ("device_id", "base_topic")})
    mism = config_mismatch(obj, h2.get_config(ctx))
    chk(r, "valori uguali a `config get` della board", not mism, mism)
    leaks = config_leaks(obj, [ctx["broker"]["password"], ctx["broker"]["host"]])
    chk(r, "nessun segreto, SSID, host o IP nel payload", not leaks, leaks)
    ev(r, "config su get_config: %d chiavi, coerente con la board, nessun segreto" % len(obj))


def a_pressure(ctx):
    """Passo 7: pressione ambiente valida e fuori range (REQ-06)."""
    r = "REQ-003-06"
    t0 = h2.last_t(ctx)
    ctx["probe"].publish(topic(ctx, "cmd", "ambient_pressure"), "1000")
    time.sleep(3)
    ev_ok = [m for t, m in h2.get_log(ctx) if t > t0 and re.search(r"pression|pressure|ambient", m, re.I)]
    info(r, "eventi di log dopo la pressione valida", ev_ok)
    chk(r, "pressione 1000 hPa: sensore ancora ok", h2.get_sensor(ctx).get("state") == "ok")
    t1 = h2.last_t(ctx)
    for bad in ("1500", "600", "abc"):
        ctx["probe"].publish(topic(ctx, "cmd", "ambient_pressure"), bad)
        time.sleep(1)
    time.sleep(2)
    ev_bad = [m for t, m in h2.get_log(ctx) if t > t1 and re.search(r"pression|pressure|ambient", m, re.I)]
    chk(r, "fuori range (1500, 600, abc): evento nel log", len(ev_bad) >= 1, ev_bad[-3:])
    chk(r, "dopo i valori non validi il sensore e' ancora ok", h2.get_sensor(ctx).get("state") == "ok")
    ctx["probe"].publish(topic(ctx, "cmd", "ambient_pressure"), "1013")
    ev(r, "1000 hPa applicata (sensore ok); 1500/600/abc rifiutate con evento nel log (%d)" % len(ev_bad))


def a_factory_reset(ctx):
    """Passo 8: UNA scrittura EEPROM, factory reset del sensore (REQ-08)."""
    r = "REQ-003-08"
    if ctx.get("skip_eeprom"):
        plog("  --skip-eeprom: passo non eseguito")
        return
    sd0 = h2.get_sensor(ctx)
    t_before = h2.num(sd0, "temp_c")
    mode0 = sd0.get("mode")
    t0 = h2.last_t(ctx)
    for payload in ("", "{}", '{"confirm":false}'):
        res, _ = cmd_call(ctx, "sensor_factory_reset", payload)
        chk(r, "factory reset senza confirm (%s) -> confirm_required" % (payload or "payload vuoto"), error_matches(res, ("confirm_required",)), res)
    chk(r, "nessuna scrittura senza confirm (nessun evento di factory reset)", not h2.has_event(h2.get_log(ctx), "sensore: factory reset", t0))
    cfg = h2.get_config(ctx)
    off = h2.num(cfg, "sensor.temp_offset_c")
    t1 = h2.last_t(ctx)
    plog("  SCRITTURA EEPROM (una sola volta): cmd/sensor_factory_reset {\"confirm\":true}")
    res, _ = cmd_call(ctx, "sensor_factory_reset", '{"confirm":true}', 60)
    chk(r, "factory reset con confirm -> {\"ok\":true}", res is not None and res.get("ok") is True, res)
    chk(r, "evento 'sensore: factory reset ok' nel log", h2.has_event(h2.get_log(ctx), "sensore: factory reset ok", t1))
    sd = h2.wait_sensor_ok(ctx, 120)
    chk(r, "misura ripresa (sensor ok) nella stessa modalita'", sd is not None and sd.get("mode") == mode0, sd and sd.get("mode"))
    after = h2.get_config(ctx)
    chk(r, "configurazione della NVS invariata dopo il factory reset", all(after.get(k) == cfg.get(k) for k in RESTORE_KEYS), None)
    # parametri riapplicati: se non lo fossero, l'offset tornerebbe al valore di fabbrica (4,0) e la temperatura salirebbe
    end = time.time() + 150
    t_after = None
    while sd and time.time() < end:
        s = h2.get_sensor(ctx)
        age = h2.num(s, "age_ms")
        if s.get("state") == "ok" and age is not None and 0 <= age < 5000 and (h2.num(s, "running_s") or 0) >= 70 and h2.num(s, "temp_c"):
            t_after = h2.num(s, "temp_c")
            break
        time.sleep(2)
    if off is not None and t_before is not None and t_after is not None:
        delta = t_after - t_before
        if abs(off - 4.0) >= 2.5:
            chk(r, "offset riapplicato: temperatura invariata (|dT| < 1,5 C; con il valore di fabbrica sarebbe %+.1f C)" % (4.0 - off),
                abs(delta) < 1.5, "T %.2f -> %.2f C" % (t_before, t_after))
        else:
            info(r, "prova indiretta dell'offset non significativa (offset NVS vicino al valore di fabbrica)", "dT %.2f C" % delta)
    else:
        chk(r, "lettura di temperatura dopo il factory reset", False, (t_before, t_after))
    info(r, "altitudine e ASC non sono leggibili con la misura attiva", "verificate solo via NVS invariata e sensor ok")
    ev(r, "senza confirm: confirm_required x3, nessuna scrittura; con confirm ok, misura ripresa, NVS invariata, T %s -> %s C"
       % (t_before, t_after))


def a_frc(ctx):
    """Passo 9: errori senza scrivere, poi UNA FRC con riferimento = ultima lettura istantanea (REQ-07)."""
    r = "REQ-003-07"
    if ctx.get("skip_eeprom"):
        plog("  --skip-eeprom: passo non eseguito")
        return
    t0 = h2.last_t(ctx)
    for name, payload, codes in (("target 399", '{"target_ppm":399}', ("out_of_range",)),
                                 ("target 2001", '{"target_ppm":2001}', ("out_of_range",)),
                                 ("target non intero", '{"target_ppm":"x"}', ("invalid_type",)),
                                 ("senza target_ppm", "{}", ("missing_field",)),
                                 ("JSON rotto", "{", ("invalid_json",))):
        res, _ = cmd_call(ctx, "frc", payload)
        chk(r, "frc non valida (%s) -> %s" % (name, "/".join(codes)), error_matches(res, codes), res)
    chk(r, "nessuna correzione eseguita dai comandi non validi", not h2.has_event(h2.get_log(ctx), "frc: correzione", t0))
    sd = {}
    end = time.time() + FRC_MIN_RUN_S + 90
    while time.time() < end:
        sd = h2.get_sensor(ctx)
        if sd.get("state") == "ok" and (h2.num(sd, "running_s") or 0) >= FRC_MIN_RUN_S:
            break
        time.sleep(5)
    end = time.time() + 90
    fresh = False
    while time.time() < end:
        sd = h2.get_sensor(ctx)
        itv_ms = 30000 if sd.get("mode") == "low_power" else 5000
        age = h2.num(sd, "age_ms")
        if sd.get("state") == "ok" and age is not None and 0 <= age < itv_ms and h2.num(sd, "co2_ppm"):
            fresh = True
            break
        time.sleep(1.0)
    if not fresh:
        chk(r, "lettura istantanea fresca prima della FRC", False, (sd.get("state"), sd.get("mode"), sd.get("age_ms")))
        return
    co2, age = h2.num(sd, "co2_ppm"), h2.num(sd, "age_ms")
    ref = int(h2.clamp(round(co2), 400, 2000))
    plog("  SCRITTURA EEPROM (una sola volta): FRC a %d ppm (lettura istantanea %s ppm, age_ms=%s, running_s=%s)"
         % (ref, co2, age, sd.get("running_s")))
    t1 = h2.last_t(ctx)
    t_start = time.time()
    res, _ = cmd_call(ctx, "frc", json.dumps({"target_ppm": ref}), FRC_TIMEOUT_S)
    dur = time.time() - t_start
    chk(r, "frc %d -> {\"ok\":true,\"correction_ppm\":n}" % ref, res is not None and res.get("ok") is True and _is_int(res.get("correction_ppm")), res)
    corr = res.get("correction_ppm") if isinstance(res, dict) else None
    if _is_int(corr):
        chk(r, "|correction_ppm| < %d" % FRC_MAX_CORR, abs(corr) < FRC_MAX_CORR, "correction_ppm=%s" % corr)
    info(r, "durata della FRC", "%.0f s" % dur)
    chk(r, "evento 'frc: correzione' nel log", h2.has_event(h2.get_log(ctx), "frc: correzione", t1))
    chk(r, "misura ripresa (sensor ok entro 60 s)", h2.wait_sensor_ok(ctx, 60) is not None)
    ev(r, "FRC a %d ppm (lettura %s ppm, eta' %s ms): correction_ppm=%s in %.0f s" % (ref, co2, age, corr, dur))


def a_reboot(ctx):
    """Passo 10: cmd/reboot: result, offline, online, `config` all'avvio, riavvio vero (REQ-08, REQ-02, REQ-05)."""
    r8, r2, r5 = "REQ-003-08", "REQ-003-02", "REQ-003-05"
    pr = ctx["probe"]
    up0 = h2.num(h2.get_status(ctx), "uptime_s")
    m0 = pr.mark()
    t_cmd = time.time()
    pr.publish(topic(ctx, "cmd", "reboot"), "{}")
    res = pr.wait(is_topic(topic(ctx, "cmd", "reboot", "result")), 10, m0)
    chk(r8, "cmd/reboot -> result {\"ok\":true}", res is not None and (parse_json(res["payload"]) or {}).get("ok") is True,
        res and res["payload"])
    h2.reboot_wait(ctx)   # chiude la porta, attende, riapre e recupera la console se muta
    off = wait_status(ctx, "offline", OFFLINE_WAIT_S, m0)
    chk(r2, "`offline` su status dopo il riavvio (esplicito o LWT)", off is not None, "%.1f s dopo il comando" % (off["t"] - t_cmd) if off else "mai")
    on = wait_status(ctx, "online", ONLINE_WAIT_S, m0)
    chk(r2, "`online` su status dopo il riavvio", on is not None, "%.1f s dopo il comando" % (on["t"] - t_cmd) if on else "mai")
    if on:
        later = pr.since(m0, lambda m: m["topic"] == topic(ctx, "status") and m["t"] <= on["t"])
        info(r2, "sequenza su status", [m["payload"].decode() for m in later])
        obj, cm = wait_config_msg(ctx, m0, 15)
        chk(r5, "`config` pubblicato all'avvio dopo `online`", obj is not None)
    st = h2.get_status(ctx)
    up1 = h2.num(st, "uptime_s")
    chk(r8, "riavvio avvenuto (uptime_s tornato indietro)", up0 is not None and up1 is not None and up1 < up0, "%s -> %s" % (up0, up1))
    k, v = mqtt_state(st)
    chk(r8, "dopo il riavvio state=running e MQTT connesso", st.get("state") == "running" and (k is None or mqtt_is_connected(v)), "%s %s=%s" % (st.get("state"), k, v))
    tel = pr.wait(is_topic(topic(ctx, "telemetry")), TEL_INTERVAL_S * 2 + 30, m0)
    chk(r8, "telemetria ripresa dopo il riavvio", tel is not None)
    ev(r8, "reboot: result ok, uptime %s -> %s, telemetria ripresa" % (up0, up1))
    ev(r2, "offline %s, online %s" % ("%.0f s" % (off["t"] - t_cmd) if off else "no", "%.0f s" % (on["t"] - t_cmd) if on else "no"))


def a_discovery(ctx):
    """Passo 11: discovery on/off: 3 topic retained e cancellazione (REQ-10)."""
    r = "REQ-003-10"
    pr = ctx["probe"]
    did, base = ctx["did"], ctx["base"]
    filt = "homeassistant/sensor/%s/#" % did
    res, _ = set_call(ctx, '{"ha_discovery":true}')
    chk(r, "set ha_discovery=true -> {\"ok\":true}", res == {"ok": True}, res)
    time.sleep(4)
    got = fetch_retained(ctx["broker"], filt)
    want = {"homeassistant/sensor/%s/%s/config" % (did, s): s for s in DISCOVERY_SENSORS}
    chk(r, "3 topic discovery retained sul broker (cliente nuovo)", set(got) == set(want), sorted(got))
    for tp, s in want.items():
        if tp not in got:
            continue
        d = parse_json(got[tp][0]) or {}
        dev = d.get("device") or {}
        ok = (d.get("unique_id") == "%s_%s" % (did, s) and d.get("state_topic") == base + "/telemetry"
              and d.get("availability_topic") == base + "/status" and "value_template" in d
              and did in (dev.get("identifiers") or []))
        chk(r, "discovery %s: unique_id, state_topic, availability_topic, device" % s, ok and got[tp][1] == 1,
            {k: d.get(k) for k in ("unique_id", "state_topic", "availability_topic")})
    m1 = pr.mark()
    res, _ = set_call(ctx, '{"ha_discovery":false}')
    chk(r, "set ha_discovery=false -> {\"ok\":true}", res == {"ok": True}, res)
    time.sleep(4)
    cleared = {m["topic"] for m in pr.since(m1) if m["topic"] in want and m["payload"] == b""}
    chk(r, "cancellazione vista dal client di prova (payload vuoto sui 3 topic)", cleared == set(want), sorted(cleared))
    left = fetch_retained(ctx["broker"], filt)
    chk(r, "nessun discovery retained rimasto sul broker", not left, sorted(left))
    ev(r, "discovery on: 3 retained (QoS 1) con campi corretti; off: 3 topic cancellati")


def a_unreachable(ctx):
    """Passo 12: broker non raggiungibile (porta chiusa impostata sul nodo): backoff 5/10/30, nessun riavvio (REQ-01, REQ-03)."""
    r1, r3 = "REQ-003-01", "REQ-003-03"
    host = ctx["broker"]["host"]
    port = pick_closed_port(host)
    chk(r1, "porta chiusa trovata sull'host del broker (il broker vero non si tocca)", port is not None)
    if port is None:
        return
    pr = ctx["probe"]
    orig_port = h2.get_config(ctx, "mqtt.port").get("mqtt.port", "")
    try:
        okp = h2.tx(ctx, "config set mqtt.port %d" % port)[1] == "OK"
        data, fin = h2.tx(ctx, "config save", 5.0)
        ch = h2.changed_groups(data)
        chk(r1, "mqtt.port impostata su una porta chiusa e salvata (changed con network)", okp and fin == "OK" and "network" in ch, "changed=%s" % ",".join(ch))
        if not (okp and fin == "OK" and "network" in ch):
            return
        h2.reboot_wait(ctx)
        if not ctx.get("s"):
            chk(r1, "board raggiungibile dopo il riavvio", False)
            return
        m_win = pr.mark()
        up0 = h2.num(h2.get_status(ctx), "uptime_s")
        boots0 = sum(1 for _, m in h2.get_log(ctx) if m.startswith("boot reset_reason="))
        t0 = time.time()
        delays, events, st = [], [], {}
        while time.time() - t0 < BACKOFF_WATCH_S:
            time.sleep(5)
            events = h2.since_last_boot(h2.get_log(ctx))
            delays = mqtt_delays(events)
            st = h2.get_status(ctx)
            if h2.in_order(delays, BACKOFF_EXPECT) and time.time() - t0 > 50:
                break
        chk(r1, "log: tentativi MQTT con attese 5, 10, 30 s nell'ordine", h2.in_order(delays, BACKOFF_EXPECT), "attese: %s" % delays)
        k, v = mqtt_state(st)
        chk(r1, "status: stato MQTT non connesso, Wi-Fi running", st.get("state") == "running" and (k is None or not mqtt_is_connected(v)), "%s=%s" % (k, v))
        up1 = h2.num(st, "uptime_s")
        boots1 = sum(1 for _, m in h2.get_log(ctx) if m.startswith("boot reset_reason="))
        chk(r1, "nessun riavvio durante il backoff (uptime_s cresce, boot invariati)", up0 is not None and up1 is not None and up1 > up0 and boots1 == boots0,
            "uptime %s -> %s, boot %d -> %d" % (up0, up1, boots0, boots1))
        tel = pr.since(m_win, is_topic(topic(ctx, "telemetry")))
        chk(r3, "nessuna telemetria sul broker mentre il nodo non e' connesso (media scartata)", not tel, "%d messaggi" % len(tel))
        drop = [m for _, m in events if re.search(r"scart|discard|non connesso", m, re.I)]
        info(r3, "evento di media scartata nel log (nome da allineare a T2)", drop[-2:])
        ev(r1, "porta chiusa sul nodo: attese MQTT %s s, nessun riavvio" % delays)
    finally:
        # ripristino della porta originale (se la porta di prova e' ancora in NVS); poi attesa di running e `online`
        m_rest = pr.mark()
        back = ctx.get("s") is not None or h2.ensure(ctx, 30)
        okr = False
        if back and orig_port:
            cur = h2.get_config(ctx, "mqtt.port").get("mqtt.port")
            if cur != orig_port:
                okr = h2.tx(ctx, "config set mqtt.port %s" % orig_port)[1] == "OK" and h2.tx(ctx, "config save", 5.0)[1] == "OK"
                if okr:
                    back = h2.reboot_wait(ctx)
            else:
                okr = True
        st = h2.wait_state(ctx, "running", h2.RUN_TIMEOUT_S) if back else None
        on = wait_status(ctx, "online", ONLINE_WAIT_S, m_rest) if st else None
        chk(r1, "ripristino della porta MQTT originale: running e `online` sul broker", okr and st is not None and on is not None)


def _cleanup_wait(ctx, m0, base, did, timeout=12.0):
    """Attende l'azzeramento (payload vuoto) di status e dei 3 discovery. Restituisce l'insieme dei topic azzerati."""
    want = {base + "/status"} | {"homeassistant/sensor/%s/%s/config" % (did, s) for s in DISCOVERY_SENSORS}
    end = time.time() + timeout
    done = set()
    while time.time() < end and done != want:
        for m in ctx["probe"].since(m0):
            if m["topic"] in want and m["payload"] == b"":
                done.add(m["topic"])
        time.sleep(0.5)
    return done, want


def a_cleanup(ctx):
    """Passo 13: pulizia dei retained al reset della configurazione e al cambio di base_topic via USB (REQ-11)."""
    r = "REQ-003-11"
    pr = ctx["probe"]
    did, base = ctx["did"], ctx["base"]
    res, _ = set_call(ctx, '{"ha_discovery":true}')
    time.sleep(4)
    pre = fetch_retained(ctx["broker"], "homeassistant/sensor/%s/#" % did)
    st_ret = nonempty_status_online(ctx)
    chk(r, "prima: status e 3 discovery retained presenti", len(pre) == 3 and st_ret is not None, "discovery %d" % len(pre))
    # --- caso 1: config reset --confirm
    m0 = pr.mark()
    data, fin = h2.tx(ctx, "config reset --confirm", 5.0)
    chk(r, "config reset --confirm -> OK", fin == "OK", fin)
    done, want = _cleanup_wait(ctx, m0, base, did)
    chk(r, "reset: status e 3 discovery azzerati (payload vuoto) prima del riavvio", done == want, "%d/%d" % (len(done), len(want)))
    seq = [m["payload"].decode("utf-8", "replace") or "<vuoto>" for m in pr.since(m0, is_topic(base + "/status"))]
    info(r, "sequenza su status", seq)
    h2.reboot_wait(ctx)
    left = fetch_retained(ctx["broker"], base + "/status")
    left_d = fetch_retained(ctx["broker"], "homeassistant/sensor/%s/#" % did)
    chk(r, "reset: nessun retained rimasto sul broker (status, discovery)", not left and not left_d, sorted(left) + sorted(left_d))
    st = h2.get_status(ctx)
    chk(r, "dopo il reset state=unprovisioned", st.get("state") == "unprovisioned", st.get("state"))
    m_rest = pr.mark()
    rc, back = h2.run_provision(ctx)
    st = h2.wait_state(ctx, "running", h2.RUN_TIMEOUT_S) if back else None
    chk(r, "ripristino con provision.py -> running", rc == 0 and st is not None, "exit %d" % rc)
    on = wait_status(ctx, "online", ONLINE_WAIT_S, m_rest) if st else None
    chk(r, "`online` di nuovo sul broker dopo il ripristino", on is not None)
    if not st:
        return
    ctx["orig"] = {k: v for k, v in h2.get_config(ctx).items() if k in RESTORE_KEYS}
    # --- caso 2: cambio di mqtt.base_topic via USB
    new_base = base + "-t"
    set_call(ctx, '{"ha_discovery":true}')
    time.sleep(4)
    m1 = pr.mark()
    okb = h2.tx(ctx, "config setx mqtt.base_topic " + h2.hexs(new_base))[1] == "OK"
    data, fin = h2.tx(ctx, "config save", 5.0)
    chk(r, "mqtt.base_topic cambiato via USB e salvato (changed con network)", okb and fin == "OK" and "network" in h2.changed_groups(data), fin)
    done, want = _cleanup_wait(ctx, m1, base, did)
    chk(r, "cambio base_topic: status e 3 discovery del vecchio topic azzerati", done == want, "%d/%d" % (len(done), len(want)))
    h2.reboot_wait(ctx)
    # ripristino del base_topic originale e pulizia del topic di prova
    okr = h2.tx(ctx, "config setx mqtt.base_topic " + h2.hexs(base))[1] == "OK"
    h2.tx(ctx, "config save", 5.0)
    h2.reboot_wait(ctx)
    time.sleep(8)
    stale = fetch_retained(ctx["broker"], new_base + "/status")
    chk(r, "nessun retained rimasto sul base_topic di prova", not stale, sorted(stale))
    for tp in stale:   # rete di sicurezza: cancella il retained che il test stesso ha creato
        pr.publish(tp, b"", qos=1, retain=True)
        plog("  cancellato il retained di prova %s" % tp)
    on = wait_status(ctx, "online", ONLINE_WAIT_S, m1)
    chk(r, "base_topic originale ripristinato e `online`", okr and on is not None)
    restore_set(ctx)   # ha_discovery e gli altri valori di partenza
    ev(r, "reset e cambio base_topic: status e 3 discovery azzerati dal nodo prima del riavvio; nessun retained orfano")


class _QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, fmt, *args):
        self.server.hits.append((time.time(), self.path))


class OtaServer:
    """Server HTTP del PC che serve una cartella temporanea con i soli file OTA."""

    def __init__(self, directory, port):
        handler = functools.partial(_QuietHandler, directory=directory)
        self.httpd = http.server.ThreadingHTTPServer(("0.0.0.0", port), handler)
        self.httpd.hits = []
        self.hits = self.httpd.hits
        self.t = threading.Thread(target=self.httpd.serve_forever, daemon=True)
        self.t.start()

    def stop(self):
        self.httpd.shutdown()
        self.httpd.server_close()


def a_ota(ctx):
    """Passo 14: OTA con il firmware buono, poi rollback con quello cattivo (REQ-09)."""
    r = "REQ-003-09"
    good, bad = ctx.get("ota_good"), ctx.get("ota_bad")
    if not good and not bad:
        CUR().skipped.add(r)
        plog("  OTA: nessun file (--ota-good/--ota-bad): passo NON ESEGUITO")
        return
    pr = ctx["probe"]
    tmp = tempfile.mkdtemp(prefix="hil003-ota-")
    srv = None
    try:
        for name, src in (("good.bin", good), ("bad.bin", bad)):
            if src:
                shutil.copyfile(src, os.path.join(tmp, name))
        try:
            srv = OtaServer(tmp, ctx["ota_port"])
        except OSError as e:
            chk(r, "server HTTP del PC avviato sulla porta %d" % ctx["ota_port"], False, e)
            return
        ip = local_ip_toward(ctx["broker"]["host"])
        base_url = "http://%s:%d/" % (ip, ctx["ota_port"])
        fw0 = ctx["fw"]
        gv, bv = (bin_version(good) if good else None), (bin_version(bad) if bad else None)
        info(r, "versioni: in esecuzione / buona / cattiva", "%s / %s / %s" % (fw0, gv and gv[0], bv and bv[0]))
        cur_ver = fw0
        if good:
            plog("  OTA buona: Windows puo' chiedere di consentire Python sulla rete privata (firewall): accetta")
            m0 = pr.mark()
            res, _ = cmd_call(ctx, "ota", json.dumps({"url": base_url + "good.bin"}), OTA_RESULT_S)
            chk(r, "cmd/ota -> result {\"ok\":true}", res is not None and res.get("ok") is True, res)
            hits = [p for _, p in srv.hits if p.endswith("good.bin")]
            chk(r, "il nodo ha scaricato good.bin dal server del PC", bool(hits), "%d richieste" % len(hits))
            if res and res.get("ok") is True:
                on = wait_status(ctx, "online", ONLINE_WAIT_S + 60, m0)
                chk(r, "dopo l'OTA il nodo si riconnette (`online`)", on is not None)
                h2.close(ctx)
                chk(r, "console di nuovo raggiungibile", h2.ensure(ctx, 60))
                if ctx.get("s"):
                    d = h2.kv(h2.tx(ctx, "info")[0])
                    new = d.get("fw_version", "n/d")
                    exp = gv[0] if gv else None
                    chk(r, "versione nuova dopo l'OTA (!= %s%s)" % (fw0, ", = %s" % exp if exp else ""),
                        new != fw0 and (exp is None or new == exp), "fw_version=%s" % new)
                    ev_log = [m for _, m in h2.get_log(ctx) if re.search(r"ota", m, re.I)]
                    chk(r, "evento OTA nel log (nome da allineare a T3)", bool(ev_log), ev_log[-3:])
                    cur_ver = new
                    ctx["fw"] = new
        else:
            manual(r, "OTA buona non provata (manca --ota-good)", "")
        if bad:
            m0 = pr.mark()
            t_cmd = time.time()
            res, rmsg = cmd_call(ctx, "ota", json.dumps({"url": base_url + "bad.bin"}), OTA_RESULT_S)
            chk(r, "cmd/ota (firmware cattivo) -> result {\"ok\":true}", res is not None and res.get("ok") is True, res)
            plog("  attesa del rollback: fino a %d s senza usare la console" % (OTA_ROLLBACK_S + OTA_BACK_S))
            m_res = rmsg["i"] + 1 if rmsg else m0
            on = wait_status(ctx, "online", OTA_ROLLBACK_S + OTA_BACK_S, m_res)
            dt = (on["t"] - t_cmd) if on else None
            chk(r, "`online` torna solo dopo il timer di rollback (>= %d s)" % (OTA_ROLLBACK_S - 60), on is not None and dt >= OTA_ROLLBACK_S - 60,
                "%.0f s dopo il comando" % dt if dt is not None else "mai")
            h2.close(ctx)
            chk(r, "console raggiungibile dopo il rollback", h2.ensure(ctx, 90))
            if ctx.get("s"):
                back_ver = h2.kv(h2.tx(ctx, "info")[0]).get("fw_version", "n/d")
                chk(r, "versione tornata a quella precedente (%s)" % cur_ver, back_ver == cur_ver and (not bv or back_ver != bv[0]), "fw_version=%s" % back_ver)
                ev(r, "rollback: online dopo %s s, versione %s" % ("%.0f" % dt if dt else "mai", back_ver))
        else:
            manual(r, "rollback non provato (manca --ota-bad)", "")
        ev(r, "OTA buona: %s -> %s" % (fw0, cur_ver))
    finally:
        if srv:
            srv.stop()
        shutil.rmtree(tmp, ignore_errors=True)


def a_restore(ctx):
    """Passo 15: ripristino dei valori di partenza via `set` (nessun segreto toccato)."""
    r = "REQ-003-04"
    ok = restore_set(ctx)
    cur = h2.get_config(ctx)
    diff = {k: (v, cur.get(k)) for k, v in ctx["orig"].items() if not same_value(cur.get(k), v)}
    chk(r, "ripristino dei valori di partenza via set", ok and not diff, diff)
    ctx["probe"].publish(topic(ctx, "cmd", "ambient_pressure"), "1013")


A_STEPS = [("preparazione", needs_setup(a_prep), "REQ-003-01"), ("connessione", needs_setup(a_connect), "REQ-003-02"),
           ("telemetria", needs_setup(a_telemetry), "REQ-003-03"), ("set valido", needs_setup(a_set_valid), "REQ-003-04"),
           ("set non validi", needs_setup(a_set_invalid), "REQ-003-04"), ("config", needs_setup(a_config), "REQ-003-05"),
           ("pressione", needs_setup(a_pressure), "REQ-003-06"), ("factory reset sensore", needs_setup(a_factory_reset), "REQ-003-08"),
           ("frc", needs_setup(a_frc), "REQ-003-07"), ("reboot", needs_setup(a_reboot), "REQ-003-08"),
           ("discovery", needs_setup(a_discovery), "REQ-003-10"), ("broker non raggiungibile", needs_setup(a_unreachable), "REQ-003-01"),
           ("pulizia retained", needs_setup(a_cleanup), "REQ-003-11"), ("OTA", needs_setup(a_ota), "REQ-003-09"),
           ("ripristino", needs_setup(a_restore), "REQ-003-04")]


def CUR():
    return h2.CUR


def phase_a(ctx):
    only = ctx.get("steps")
    sel = h2.select_steps(A_STEPS, only) if only else A_STEPS
    if ctx.get("skip_eeprom"):
        CUR().skipped.update(("REQ-003-07",))
        CUR().extra.append("--skip-eeprom: factory reset del sensore e FRC non eseguiti (REQ-003-07 NON ESEGUITO, REQ-003-08 solo reboot)")
    if only:
        plog("  passi selezionati (--steps): %s" % (", ".join(s[0] for s in sel) or "nessuno per la fase A"))
        CUR().extra.append("Passi eseguiti (--steps): %s" % (", ".join(s[0] for s in sel) or "nessuno"))
    try:
        h2.run_steps(ctx, sel)
    finally:
        if ctx.get("probe"):
            ctx["probe"].stop()
            ctx["probe"] = None


# ------------------------------------------------------------------------------------------ fase B
def b_unplug(ctx):
    """Scollegamento del cavo USB: `offline` dal broker entro ~1,5 x keepalive, poi `online` (REQ-02)."""
    r = "REQ-003-02"
    pr = ctx["probe"]
    ka = ctx["keepalive"]
    h2.close(ctx)   # porta chiusa prima: dopo lo scollegamento il descrittore non servirebbe a nulla
    m0 = pr.mark()
    prompt("SCOLLEGA il cavo USB della board (alimentazione), entro %d s" % USER_TIMEOUT_S)
    end = time.time() + USER_TIMEOUT_S
    while time.time() < end and sc.find_port():
        time.sleep(0.2)
    if sc.find_port():
        chk(r, "cavo scollegato (la porta USB e' sparita)", False)
        return
    t_unplug = time.time()
    plog("  cavo scollegato: attendo `offline` dal broker (limite ~%.0f s)" % (1.5 * ka))
    off = wait_status(ctx, "offline", 1.5 * ka + 60, m0)
    dt = (off["t"] - t_unplug) if off else None
    chk(r, "`offline` dal broker entro ~1,5 x keepalive (%.0f s + 10 s)" % (1.5 * ka), off is not None and dt <= 1.5 * ka + 10,
        "%.1f s dopo lo scollegamento" % dt if dt is not None else "mai")
    ev(r, "scollegamento: `offline` dopo %s s (keepalive %d s)" % ("%.1f" % dt if dt is not None else "mai", ka))
    prompt("RICOLLEGA il cavo USB della board, entro %d s" % USER_TIMEOUT_S)
    end = time.time() + USER_TIMEOUT_S
    while time.time() < end and not sc.find_port():
        time.sleep(0.5)
    t_back = time.time()
    on = wait_status(ctx, "online", ONLINE_WAIT_S + USER_TIMEOUT_S, off["i"] + 1 if off else m0)
    chk(r, "`online` dopo il ricollegamento", on is not None, "%.0f s dopo il ricollegamento" % (on["t"] - t_back) if on else "mai")
    chk(r, "console di nuovo raggiungibile", h2.ensure(ctx, 60))


def b_ha(ctx):
    """Entita' in Home Assistant (REQ-10, MANUAL con conferma dell'utente)."""
    r = "REQ-003-10"
    res, _ = set_call(ctx, '{"ha_discovery":true}')
    chk(r, "set ha_discovery=true -> {\"ok\":true}", res == {"ok": True}, res)
    time.sleep(4)
    got = fetch_retained(ctx["broker"], "homeassistant/sensor/%s/#" % ctx["did"])
    chk(r, "3 topic discovery retained sul broker", len(got) == 3, sorted(got))
    prompt("In Home Assistant (Impostazioni > Dispositivi e servizi > MQTT) il dispositivo %s deve mostrare 3 entita' "
           "(CO2, Temperature, Humidity) con un valore" % ctx["did"])
    ans = ""
    try:
        ans = input("Le 3 entita' sono visibili con un valore? [s/n] ").strip().lower()
    except EOFError:
        pass
    if ans.startswith("s"):
        manual(r, "3 entita' visibili in Home Assistant", "conferma dell'utente (s)")
    elif ans.startswith("n"):
        chk(r, "3 entita' visibili in Home Assistant", False, "l'utente ha risposto n")
    else:
        manual(r, "3 entita' visibili in Home Assistant", "nessuna risposta: da confermare a voce")
    res, _ = set_call(ctx, '{"ha_discovery":false}')
    time.sleep(4)
    chk(r, "discovery spenta e retained cancellati", res == {"ok": True} and not fetch_retained(ctx["broker"], "homeassistant/sensor/%s/#" % ctx["did"]), res)
    ev(r, "discovery acceso: 3 retained; entita' in Home Assistant da conferma dell'utente; spento e cancellato")


B_STEPS = [("scollegamento USB", needs_setup(b_unplug), "REQ-003-02"), ("Home Assistant", needs_setup(b_ha), "REQ-003-10")]


def phase_b(ctx):
    only = ctx.get("steps")
    sel = h2.select_steps(B_STEPS, only) if only else B_STEPS
    if only:
        plog("  passi selezionati (--steps): %s" % (", ".join(s[0] for s in sel) or "nessuno per la fase B"))
        CUR().extra.append("Passi eseguiti (--steps): %s" % (", ".join(s[0] for s in sel) or "nessuno"))
    try:
        h2.run_steps(ctx, sel)
    finally:
        if ctx.get("probe"):
            ctx["probe"].stop()
            ctx["probe"] = None


PHASES = {"A": phase_a, "B": phase_b}


# ------------------------------------------------------------------------------------------ fase C (soak)
def soak_paths(today, explicit=None):
    snap = explicit or os.path.join(DATA_DIR, "003-soak-%s.json" % today)
    return snap, snap[:-5] + "-eventi.jsonl" if snap.endswith(".json") else snap + "-eventi.jsonl"


def soak_worker(a):
    """Sottoscrittore leggero (processo staccato): conta la telemetria, registra connessioni, cadute e `status`.
    Si ferma quando compare il file `<eventi>.stop` o dopo SOAK_MAX_H. Non scrive IP, host ne' credenziali."""
    broker = load_broker(a.config)
    if a.broker:
        broker["host"] = a.broker
    if a.broker_port:
        broker["port"] = a.broker_port
    events, base = a.soak_events, a.base_topic
    out = open(events, "a", encoding="utf-8", buffering=1)
    lock = threading.Lock()

    def w(d):
        with lock:
            out.write(json.dumps(d, separators=(",", ":")) + "\n")
            out.flush()

    def on_connect(c, ud, flags, rc):
        w({"e": "conn" if rc == 0 else "connfail", "t": time.time(), "rc": rc})
        if rc == 0:
            c.subscribe([(base + "/telemetry", 0), (base + "/status", 1)])

    def on_disconnect(c, ud, rc):
        w({"e": "disc", "t": time.time(), "rc": rc})

    def on_message(c, ud, m):
        now = time.time()
        if m.topic == base + "/telemetry":
            obj = parse_json(m.payload)
            if isinstance(obj, dict) and isinstance(obj.get("uptime_s"), int):
                w({"e": "tel", "t": now, "up": obj["uptime_s"], "co2": obj.get("co2_ppm"), "n": obj.get("samples")})
            else:
                w({"e": "bad", "t": now})
        elif m.topic == base + "/status":
            w({"e": "status", "t": now, "v": m.payload.decode("utf-8", "replace"), "retain": bool(m.retain)})

    c = _new_client("hil003-soak-%s" % secrets.token_hex(3), broker["username"], broker["password"])
    c.on_connect, c.on_disconnect, c.on_message = on_connect, on_disconnect, on_message
    c.connect_async(broker["host"], broker["port"], keepalive=30)
    c.loop_start()
    w({"e": "start", "t": time.time()})
    t_end = time.time() + SOAK_MAX_H * 3600
    stop, hb = events + ".stop", events + ".hb"
    while time.time() < t_end and not os.path.exists(stop):
        with open(hb, "w") as f:
            f.write("%.0f" % time.time())
        time.sleep(5)
    w({"e": "stop", "t": time.time()})
    c.loop_stop()
    c.disconnect()
    out.close()
    return 0


def read_events(path):
    out = []
    try:
        with open(path, encoding="utf-8") as f:
            for line in f:
                d = parse_json(line)
                if isinstance(d, dict) and "e" in d and "t" in d:
                    out.append(d)
    except OSError:
        pass
    return out


def worker_alive(events_path):
    try:
        with open(events_path + ".hb") as f:
            return time.time() - float(f.read().strip()) < SOAK_HB_STALE_S
    except (OSError, ValueError):
        return False


def stop_worker(events_path, wait=15.0):
    """Chiede la fine del sottoscrittore con il file .stop e attende che smetta il battito. True se fermo."""
    with open(events_path + ".stop", "w") as f:
        f.write("stop")
    end = time.time() + wait
    while time.time() < end:
        if not worker_alive(events_path) or any(e["e"] == "stop" for e in read_events(events_path)[-3:]):
            break
        time.sleep(1)
    time.sleep(1)
    stopped = any(e["e"] == "stop" for e in read_events(events_path)[-3:])
    for suffix in (".stop", ".hb"):
        try:
            os.remove(events_path + suffix)
        except OSError:
            pass
    return stopped


def soak_start(ctx, a, snap_path, ev_path):
    setup_serial_only(ctx)
    st, sd = h2.get_status(ctx), h2.get_sensor(ctx)
    if st.get("state") != "running" or sd.get("state") != "ok":
        print("ERRORE: serve state=running e sensor ok (status=%s, sensor=%s)" % (st.get("state"), sd.get("state")))
        return 1
    k, v = mqtt_state(st)
    if k and not mqtt_is_connected(v):
        print("ERRORE: il nodo non e' connesso al broker (%s=%s)" % (k, v))
        return 1
    cfg = h2.get_config(ctx)
    if cfg.get("telemetry.publish_interval_s") != str(SOAK_INTERVAL_S):
        h2.tx(ctx, "config set telemetry.publish_interval_s %d" % SOAK_INTERVAL_S)
        data, fin = h2.tx(ctx, "config save", 5.0)
        if fin != "OK":
            print("ERRORE: intervallo di %d s non impostato: %s" % (SOAK_INTERVAL_S, fin))
            return 1
        print("intervallo di telemetria portato a %d s" % SOAK_INTERVAL_S)
    base = cfg.get("mqtt.base_topic", "")
    if not base:
        print("ERRORE: mqtt.base_topic non letto")
        return 1
    snap = h2.take_snapshot(ctx)
    if snap["status"].get("ip"):
        snap["status"]["ip"] = "<ip>"
    snap.update({"interval_s": SOAK_INTERVAL_S, "events": os.path.basename(ev_path), "worker_started": time.time()})
    os.makedirs(os.path.dirname(snap_path), exist_ok=True)
    for p in (ev_path, ev_path + ".stop", ev_path + ".hb"):
        if os.path.exists(p):
            os.remove(p)
    cmd = [sys.executable, "-P", os.path.abspath(__file__), "--soak-worker", "--soak-events", ev_path, "--base-topic", base,
           "--config", a.config]
    if a.broker:
        cmd += ["--broker", a.broker]
    if a.broker_port:
        cmd += ["--broker-port", str(a.broker_port)]
    flags = 0
    if os.name == "nt":
        flags = subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP
    subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                     creationflags=flags, close_fds=True, cwd=ROOT)
    end = time.time() + 20
    while time.time() < end and not any(e["e"] == "conn" for e in read_events(ev_path)):
        time.sleep(0.5)
    if not any(e["e"] == "conn" for e in read_events(ev_path)):
        print("ERRORE: il sottoscrittore in background non si e' connesso al broker")
        stop_worker(ev_path, 5)
        return 1
    with open(snap_path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(snap, f, indent=1)
        f.write("\n")
    print("firmware %s, uptime_s %s, heap_min %s" % (snap["fw"], st.get("uptime_s"), st.get("heap_min")))
    print("snapshot: %s" % snap_path)
    print("sottoscrittore in background attivo (eventi: %s)." % ev_path)
    print("Lascia accesi PC (niente sospensione) e board; fra %.0f h esegui --soak-end. Per interromperlo: --soak-stop." % a.soak_hours)
    return 0


def setup_serial_only(ctx):
    d = h2.kv(h2.tx(ctx, "info")[0])
    ctx["fw"] = d.get("fw_version", "n/d")


def soak_end(ctx, snap, ev_path):
    r = "REQ-003-12"
    t_now = time.time()
    elapsed = t_now - snap["epoch"]
    interval = snap.get("interval_s", SOAK_INTERVAL_S)
    alive = worker_alive(ev_path)
    plog("soak: %.2f h dallo snapshot del %s; sottoscrittore %s" % (elapsed / 3600.0, snap["saved_at"], "attivo" if alive else "NON attivo"))
    stopped = stop_worker(ev_path)
    events = read_events(ev_path)
    an = soak_analyze(events, interval, snap["worker_started"], t_now)
    chk(r, "sottoscrittore in background rimasto attivo fino alla fine", alive and stopped, "battito %s, fermato %s" % (alive, stopped))
    for esito, nome, det in soak_verdict(an, elapsed, interval):
        info(r, nome, det) if esito == "INFO" else chk(r, nome, esito == "PASS", det)
    now = {"status": h2.get_status(ctx), "info": h2.kv(h2.tx(ctx, "info")[0])}
    s0, s1 = snap["status"], now["status"]
    up0, up1 = h2.num(s0, "uptime_s"), h2.num(s1, "uptime_s")
    chk(r, "stesso avvio: uptime_s della board cresciuto di circa il tempo trascorso",
        up0 is not None and up1 is not None and abs((up1 - up0) - elapsed) <= SOAK_UPTIME_SLACK_S, "uptime %s -> %s, trascorsi %.0f s" % (up0, up1, elapsed))
    chk(r, "reset_reason invariato", snap["info"].get("reset_reason") == now["info"].get("reset_reason"),
        "%s -> %s" % (snap["info"].get("reset_reason"), now["info"].get("reset_reason")))
    esito, det = soak_heap(s0, s1)
    chk(r, "heap minimo stabile", esito == "PASS", det)
    info(r, "heap_free", "%s -> %s" % (s0.get("heap_free"), s1.get("heap_free")))
    k, v = mqtt_state(s1)
    chk(r, "state=running e MQTT connesso", s1.get("state") == "running" and (k is None or mqtt_is_connected(v)), "%s %s=%s" % (s1.get("state"), k, v))
    ev(r, "soak %.2f h: %d messaggi su %d attesi, buchi %d, riavvii %d, heap_min %s -> %s" % (
        elapsed / 3600.0, an["n"], an["expected"], len(an["gaps"]), an["resets"], s0.get("heap_min"), s1.get("heap_min")))


# ------------------------------------------------------------------------------------------ report
def verdicts(ph):
    out = {}
    for r in REQS[ph.name]:
        res = ph.checks[r]
        ev_txt = "; ".join(ph.evidence[r])
        fails = [n for st, n in res if st == "FAIL"]
        if fails:
            out[r] = ("FAIL", "falliti: " + "; ".join(fails) + ("; " + ev_txt if ev_txt else ""))
        elif not res and (ph.partial or r in ph.skipped):
            out[r] = (SKIPPED, "passo non eseguito (--steps, --skip-eeprom o file OTA mancanti)")
        elif not res:
            out[r] = ("FAIL", "nessun controllo eseguito")
        elif any(st == "MANUAL" for st, _ in res):
            n = sum(1 for st, _ in res if st == "MANUAL")
            out[r] = ("MANUAL", (ev_txt + "; " if ev_txt else "") + "%d controlli manuali da confermare" % n)
        else:
            out[r] = ("PASS", ev_txt)
    return out


def section_text(ph, v, ctx, cmd, log_lines=None):
    rows = "\n".join("| %s | %s | %s |" % (r, v[r][0], h2.redact(v[r][1]).replace("|", "/")[:300]) for r in REQS[ph.name])
    extra = "\n".join("- " + e for e in ph.extra)
    keep = [l for l in ph.log if not l.startswith(("  REQ-", "firmware ", "--- ")) and not (l.startswith("[REQ-003-") and " PASS  " in l)]
    log = "\n".join(l[:200] for l in select_log(keep, log_lines or LOG_LINES[ph.name], 8))
    return """## Fase %(n)s — %(t)s

- Eseguita: %(when)s; firmware %(fw)s; comando `%(cmd)s`.
%(extra)s

| Requisito | Esito | Evidenza |
| :--- | :---: | :--- |
%(rows)s

```text
%(log)s
```
""" % dict(n=ph.name, t=PHASE_TITLES[ph.name], when=ph.when, fw=ctx["fw"], cmd=h2.redact(cmd), extra=extra, rows=rows, log=log)


def build_report(sections, today):
    order = sorted(sections)
    head = []
    for n in order:
        m = re.search(r"^- Eseguita: (.*)$", sections[n], re.M)
        c = re.findall(r"^\| REQ-003-\d+ \| (PASS|FAIL|MANUAL|NON ESEGUITO) \|", sections[n], re.M)
        if m:
            head.append("- Fase %s: %s — %d PASS, %d FAIL, %d MANUAL%s" % (n, m.group(1).split(";")[0], c.count("PASS"), c.count("FAIL"),
                        c.count("MANUAL"), ", %d NON ESEGUITO" % c.count(SKIPPED) if SKIPPED in c else ""))
    return """---
titolo: Report HIL spec 003 del %(today)s
tag: [test, spec-003, hil, mqtt, ota]
fonti: [../../tools/hil/hil_003.py, ../../specs/003-mqtt/requirements.md, ../firmware/test-hil-003.md]
aggiornato: %(today)s
stato: verificato
---

# Report HIL spec 003 — %(today)s

Script: `tools/hil/hil_003.py`; descrizione, opzioni e scritture EEPROM: [test HIL spec 003](../firmware/test-hil-003.md).
Broker e credenziali mascherati (`<broker>`). Ogni sezione contiene solo l'ultima esecuzione della fase.

%(head)s

%(sections)s""" % dict(today=today, head="\n".join(head), sections="\n".join(sections[n] for n in order))


def write_report(path, done, ctx, today, cmd):
    """Sostituisce solo le sezioni delle fasi eseguite; resta entro REPORT_MAX_LINES riducendo il log."""
    sections = {}
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            old = f.read()
        for m in re.finditer(r"^## Fase ([A-C]) .*?(?=^## |\Z)", old, re.S | re.M):
            sections[m.group(1)] = m.group(0).rstrip() + "\n"
    scale = 1.0
    while True:
        for name, (ph, v) in done.items():
            sections[name] = section_text(ph, v, ctx, cmd, max(3, int(LOG_LINES[name] * scale)))
        text = build_report(sections, today)
        if text.count("\n") <= REPORT_MAX_LINES or scale < 0.1:
            break
        scale -= 0.15
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return text.count("\n")


# ------------------------------------------------------------------------------------------ main
def build_parser():
    ap = argparse.ArgumentParser(description="Test HIL della spec 003 (MQTT, OTA, Home Assistant).")
    ap.add_argument("--phases", default=None, help="fasi da eseguire: A, B oppure A,B (default A)")
    ap.add_argument("--interactive", action="store_true", help="abilita la fase B (serve l'utente)")
    ap.add_argument("--steps", help="solo questi passi delle fasi A/B, separati da virgola (nomi esatti, senza distinzione di "
                                    "maiuscole); i requisiti non toccati risultano NON ESEGUITO")
    ap.add_argument("--ota-good", help="firmware .bin con versione diversa da quella in esecuzione (fase A, passo OTA)")
    ap.add_argument("--ota-bad", help="firmware .bin che non si connette a MQTT (rollback); senza file il passo e' NON ESEGUITO")
    ap.add_argument("--ota-port", type=int, default=OTA_HTTP_PORT, help="porta del server HTTP del PC (default %d)" % OTA_HTTP_PORT)
    ap.add_argument("--skip-eeprom", action="store_true", help="non eseguire factory reset del sensore e FRC (le due scritture EEPROM)")
    ap.add_argument("--keepalive", type=int, default=KEEPALIVE_S, help="keepalive del nodo in secondi (default %d)" % KEEPALIVE_S)
    ap.add_argument("--broker", help="host del broker (default: mqtt.host di config.toml)")
    ap.add_argument("--broker-port", type=int, help="porta del broker (default: mqtt.port di config.toml)")
    ap.add_argument("--soak-start", action="store_true", help="fase C: snapshot e sottoscrittore in background")
    ap.add_argument("--soak-end", action="store_true", help="fase C: ferma il sottoscrittore e confronta (>= --soak-hours dopo)")
    ap.add_argument("--soak-stop", action="store_true", help="ferma il sottoscrittore in background senza confronto")
    ap.add_argument("--soak-file", help="snapshot del soak (default kb/tests/data/003-soak-<data>.json / il piu' recente)")
    ap.add_argument("--soak-hours", type=float, default=SOAK_MIN_H, help="ore minime fra --soak-start e --soak-end (default 24)")
    ap.add_argument("--port", help="porta seriale della board (default: rilevamento VID 303A)")
    ap.add_argument("--config", default=os.path.join(ROOT, "config.toml"), help="config.toml (broker e provision.py)")
    ap.add_argument("--report", help="percorso del report (default kb/tests/003-hil-report-<data>.md)")
    ap.add_argument("--no-report", action="store_true")
    ap.add_argument("--soak-worker", action="store_true", help=argparse.SUPPRESS)
    ap.add_argument("--soak-events", help=argparse.SUPPRESS)
    ap.add_argument("--base-topic", help=argparse.SUPPRESS)
    return ap


def validate_args(a, today):
    """Controlli puri sugli argomenti. Restituisce (messaggio d'errore o None, fasi, passi)."""
    soak = a.soak_start or a.soak_end or a.soak_stop
    if sum([a.soak_start, a.soak_end, a.soak_stop]) > 1:
        return "--soak-start, --soak-end e --soak-stop sono alternativi", [], None
    other = a.phases is not None or a.interactive or a.steps or a.ota_good or a.ota_bad or a.skip_eeprom
    if soak:
        if other:
            return "le opzioni del soak non si combinano con --phases/--interactive/--steps/--ota-*/--skip-eeprom", [], None
        return None, ["C"], None
    if a.soak_file or a.soak_hours != SOAK_MIN_H:
        return "--soak-file e --soak-hours valgono solo con --soak-start/--soak-end/--soak-stop", [], None
    phases = [p.strip().upper() for p in (a.phases or "A").split(",") if p.strip()]
    if "C" in phases:
        return "la fase C e' il soak: usa --soak-start e --soak-end", [], None
    bad = [p for p in phases if p not in PHASES]
    if bad or not phases:
        return "fasi non valide: %s" % (bad or a.phases), [], None
    phases = sorted(set(phases))
    if "B" in phases and not a.interactive:
        return "la fase B richiede l'utente: aggiungi --interactive", [], None
    if (a.ota_good or a.ota_bad) and "A" not in phases:
        return "--ota-good/--ota-bad valgono solo per la fase A", [], None
    for f in (a.ota_good, a.ota_bad):
        if f and not os.path.isfile(f):
            return "file OTA non trovato: %s" % f, [], None
    if a.ota_good and a.ota_bad and os.path.abspath(a.ota_good) == os.path.abspath(a.ota_bad):
        return "--ota-good e --ota-bad devono essere file diversi", [], None
    if a.skip_eeprom and "A" not in phases:
        return "--skip-eeprom vale solo per la fase A", [], None
    steps = None
    if a.steps:
        steps = [x.strip() for x in a.steps.split(",") if x.strip()]
        names = [s[0] for n in phases for s in (A_STEPS if n == "A" else B_STEPS)]
        wrong = [x for x in steps if x.lower() not in {n.lower() for n in names}]
        if wrong:
            return "passi sconosciuti per le fasi scelte: %s (validi: %s)" % (", ".join(wrong), ", ".join(names)), [], None
    if a.keepalive < 10:
        return "--keepalive troppo basso", [], None
    return None, phases, steps


def main():
    ap = build_parser()
    a = ap.parse_args()
    if a.soak_worker:
        return soak_worker(a)
    today = datetime.date.today().isoformat()
    err, phases, steps = validate_args(a, today)
    if err:
        print("ERRORE: " + err)
        return 2
    if not os.path.exists(a.config):
        print("ERRORE: config.toml non trovato (%s): copia config.example.toml e compilalo" % a.config)
        return 2
    try:
        broker = load_broker(a.config)
    except (OSError, ValueError, tomllib.TOMLDecodeError) as e:
        print("ERRORE: broker non leggibile da config.toml: %s" % type(e).__name__)
        return 2
    if a.broker:
        broker["host"] = a.broker
    if a.broker_port:
        broker["port"] = a.broker_port
    register_secrets(broker)
    try:
        import paho.mqtt.client  # noqa: F401
    except ImportError:
        print("ERRORE: serve paho-mqtt: pip install paho-mqtt")
        return 2

    soak = phases == ["C"]
    snap, snap_path, ev_path = None, None, None
    if soak:
        if a.soak_end or a.soak_stop:
            snap_path = a.soak_file or (sorted(glob.glob(os.path.join(DATA_DIR, "003-soak-*.json")), key=os.path.getmtime) or [None])[-1]
            if not snap_path or not os.path.exists(snap_path):
                print("ERRORE: nessuno snapshot del soak: esegui prima --soak-start")
                return 2
            _, ev_path = soak_paths(today, snap_path)
        else:
            snap_path, ev_path = soak_paths(today, a.soak_file)
        if a.soak_stop:
            print("sottoscrittore fermato" if stop_worker(ev_path) else "nessun sottoscrittore attivo (o non risponde: vedi KB, taskkill)")
            return 0
        if a.soak_end:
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
        elif os.path.exists(snap_path) and worker_alive(ev_path):
            print("ERRORE: un soak e' gia' in corso (%s): --soak-end o --soak-stop" % snap_path)
            return 2

    port = a.port or sc.find_port()
    if not port:
        print("ERRORE: nessuna porta 303A")
        return 2
    ctx = {"s": None, "port": port, "port_arg": a.port, "fw": "n/d", "config": a.config, "steps": steps, "broker": broker,
           "ota_good": a.ota_good, "ota_bad": a.ota_bad, "ota_port": a.ota_port, "skip_eeprom": a.skip_eeprom,
           "keepalive": a.keepalive, "probe": None}
    s = h2.preflight(port)
    if not s and h2.recover_console(ctx, port):
        s = ctx["s"]
    if not s:
        print("ERRORE: la board non risponde a ping nemmeno dopo il recupero (forse in download mode: recupera con "
              "'python -m esptool --chip esp32s2 -p %s --after hard-reset chip-id')" % port)
        return 2
    ctx["s"] = s
    cmd = "python -P tools/hil/hil_003.py " + " ".join(sys.argv[1:])

    if a.soak_start:
        try:
            return soak_start(ctx, a, snap_path, ev_path)
        finally:
            h2.close(ctx)

    done = {}
    for name in phases:
        ph = h2.CUR = Phase(name)
        plog("=== Fase %s — %s ===" % (name, PHASE_TITLES[name]))
        try:
            if name == "C":
                ctx["fw"] = snap.get("fw", "n/d")
                soak_end(ctx, snap, ev_path)
            else:
                PHASES[name](ctx)
        except (serial.SerialException, OSError) as e:
            chk(REQS[name][0], "porta persa: %s" % e, False)
        except Exception as e:
            chk(REQS[name][0], "eccezione: %r" % e, False, traceback.format_exc().splitlines()[-3:])
        ph.extra.append("Recuperi della console muta in questa esecuzione: %d" % h2.RECOVERIES["n"])
        ph.extra.append("recuperi con esptool: %d" % h2.RECOVERIES["esptool"])
        ph.partial = bool(ctx.get("steps"))
        done[name] = (ph, verdicts(ph))
        for r in REQS[name]:
            plog("  %-11s %-12s %s" % (r, done[name][1][r][0], done[name][1][r][1][:200]))
    h2.CUR = None
    h2.close(ctx)

    fails = [r for n in done for r in REQS[n] if done[n][1][r][0] == "FAIL"]
    print("")
    print("%-12s %-12s %s" % ("Requisito", "Esito", "Evidenza"))
    for n in done:
        for r in REQS[n]:
            print("%-12s %-12s %s" % (r, done[n][1][r][0], h2.redact(done[n][1][r][1])))
    print("RISULTATO: %s" % ("FAIL (%s)" % ", ".join(fails) if fails else "OK (nessun FAIL)"))
    if not a.no_report:
        path = a.report or os.path.join(ROOT, "kb", "tests", "003-hil-report-%s.md" % today)
        n = write_report(path, done, ctx, today, cmd)
        print("report: %s (%d righe)" % (path, n))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
