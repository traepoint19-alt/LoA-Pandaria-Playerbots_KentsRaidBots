#!/usr/bin/env python3
"""
RL run control panel (local only).

A small web page on http://127.0.0.1:8765 with buttons for the mod_rl_episode
console commands (rl party ..., rl run ...) and an "auto-run" that does a whole
episode (or N of them) for you. It talks to the training world server over its
SOAP port (127.0.0.1:7878) as the 'rlrunner' account.

The password is read from  E:\\wow-rl\\secrets\\runner.txt  (one line
"rlrunner:<password>"). It is never printed, logged or sent to the browser.

Standard library only. Run:  python E:\\wow-rl\\ui\\rl_ui.py
"""
import base64
import json
import os
import socket
import subprocess
import re
import sys
import threading
import time
import urllib.request
import xml.etree.ElementTree as ET
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from xml.sax.saxutils import escape

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)  # E:\wow-rl
SECRETS = os.environ.get("RL_SECRETS", os.path.join(ROOT, "secrets", "runner.txt"))
MMAPS_DIR = os.environ.get("RL_MMAPS", os.path.join(ROOT, "server", "data", "mmaps"))
TRACE_DIR = os.environ.get("RL_TRACE", os.path.join(ROOT, "server", "logs", "rl_trace"))
RUNS_FILE = os.environ.get("RL_RUNS", os.path.join(ROOT, "server", "logs", "rl_runs.jsonl"))
SOAP_URL = os.environ.get("RL_SOAP_URL", "http://127.0.0.1:7878/")
UI_PORT = int(os.environ.get("RL_UI_PORT", "8765"))

# Only these console commands can be sent from the page.
COMMANDS = {
    "party_up": "rl party up",
    "party_enter": "rl party enter",
    "party_summon": "rl party summon",
    "party_leave": "rl party leave",
    "party_down": "rl party down",
    "party_status": "rl party status",
    "run_start": "rl run start",
    "run_stop": "rl run stop",
    "run_status": "rl run status",
    "dcfree_on": "rl dcfree on",
    "dcfree_off": "rl dcfree off",
}

MAX_AUTO_RUNS = 50
HEAT_FILE = os.environ.get("RL_HEAT_FILE", os.path.join(HERE, "heat_baseline.json"))   # runs up to this id no longer count in the heat map
BEST_FILE = os.environ.get("RL_BEST_FILE", os.path.join(HERE, "best_baseline.json"))   # runs up to this id no longer count as "best"
AUTO_FILE = os.environ.get("RL_AUTO_FILE", os.path.join(HERE, "last_auto.json"))   # remembers the last auto-run sequence across panel restarts
PANEL_VERSION = "1.15.1"   # this web panel (bump when rl_ui.py changes)
MODULE_SRC = os.environ.get("RL_MODULE_SRC", os.path.join(
    ROOT, "server", "src", "mop", "modules", "mod_rl_episode", "src", "RlEpisode.cpp"))


def load_credentials():
    path = _creds_path()
    try:
        with open(path, "r", encoding="utf-8-sig") as f:
            line = f.readline().strip()
    except OSError as e:
        raise RuntimeError("Cannot read the runner credentials file (%s): %s" % (SECRETS, e.strerror))
    if ":" not in line:
        raise RuntimeError("The runner credentials file must be one line: rlrunner:<password>")
    user, pw = line.split(":", 1)
    user = user.strip().upper()  # the server stores account names in capitals and matches them exactly
    return base64.b64encode(("%s:%s" % (user, pw)).encode("utf-8")).decode("ascii")


AUTH = None
_AUTH_STAMP = None


def _creds_path():
    # Windows hides the last extension, so the file is often really runner.txt.txt.
    return next((p for p in (SECRETS, SECRETS + ".txt") if os.path.isfile(p)), SECRETS)


def refresh_auth():
    """Re-read the credentials whenever the file (or which file) changes."""
    global AUTH, _AUTH_STAMP
    path = _creds_path()
    try:
        stamp = (path, os.path.getmtime(path))
    except OSError:
        stamp = (path, None)
    if stamp != _AUTH_STAMP:
        AUTH = load_credentials()
        _AUTH_STAMP = stamp


def soap(command, timeout=30):
    """Run one console command on the world server; return its text output."""
    refresh_auth()
    body = (
        '<?xml version="1.0" encoding="UTF-8"?>'
        '<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" '
        'xmlns:ns1="urn:TC"><SOAP-ENV:Body><ns1:executeCommand><command>%s</command>'
        "</ns1:executeCommand></SOAP-ENV:Body></SOAP-ENV:Envelope>" % escape(command)
    ).encode("utf-8")
    req = urllib.request.Request(SOAP_URL, data=body, method="POST")
    req.add_header("Authorization", "Basic " + AUTH)
    req.add_header("Content-Type", "text/xml")
    try:
        with urllib.request.urlopen(req, timeout=timeout) as r:
            data = r.read()
    except urllib.error.HTTPError as e:  # SOAP faults come back as HTTP 500 with a body
        data = e.read()
        if e.code == 401:
            raise RuntimeError("The server refused the rlrunner login (401): the name or password in runner.txt "
                               "does not match the server's rlrunner account.")
    except Exception as e:
        raise RuntimeError("Cannot reach the world server SOAP port: %s" % e)
    try:
        root = ET.fromstring(data)
    except ET.ParseError:
        raise RuntimeError("Unreadable reply from the server.")
    for el in root.iter():
        tag = el.tag.rsplit("}", 1)[-1]
        if tag == "result":
            return (el.text or "").strip()
        if tag == "faultstring":
            return "ERROR: " + (el.text or "").strip()
    return ""


# ------------------------------------------------------------------ auto-run
class Auto:
    def __init__(self):
        self.lock = threading.Lock()
        self.running = False
        self.stop_flag = False
        self.log = []
        self.done = 0
        self.current = 0
        self.total = 0
        self.seq = 0
        self.results = []
        self.error = ""

    def say(self, msg):
        with self.lock:
            self.log.append("%s  %s" % (datetime.now().strftime("%H:%M:%S"), msg))
            self.log = self.log[-60:]

    def snapshot(self):
        with self.lock:
            return {"running": self.running, "done": self.done, "current": self.current, "total": self.total, "log": list(self.log),
                    "seq": self.seq, "results": list(self.results), "error": self.error, "stopped": self.stop_flag}

    def start(self, n):
        with self.lock:
            if self.running:
                return False
            self.running, self.stop_flag, self.done, self.current, self.total, self.log = True, False, 0, 0, n, []
            self.seq += 1
            self.results, self.error = [], ""
        threading.Thread(target=self._loop, args=(n,), daemon=True).start()
        return True

    def request_stop(self):
        self.stop_flag = True
        self.say("Stop requested: the current run will be stopped.")

    def _sleep(self, secs):
        end = time.time() + secs
        while time.time() < end:
            if self.stop_flag:
                return False
            time.sleep(0.5)
        return True

    @staticmethod
    def _state():
        m = re.search(r"Party state:\s*(\w+)", soap("rl party status"))
        return m.group(1) if m else "?"

    def _loop(self, n):
        try:
            self._body(n)
        except Exception as e:  # keep the page alive, show the reason
            self.error = str(e)
            self.say("STOPPED by an error: %s" % e)
        finally:
            self._save_last()
            with self.lock:
                self.running = False
            self.say("Auto-run finished (%d of %d runs)." % (self.done, self.total))

    def _wait_ready(self, timeout=360):
        t0 = time.time()
        while time.time() - t0 < timeout:
            if self.stop_flag:
                return False
            if self._state() == "Ready":
                return True
            if not self._sleep(4):
                return False
        raise RuntimeError("The party did not reach Ready within %d s." % timeout)

    def _save_last(self):
        ids = [r.get("run_id") for r in self.results if r.get("run_id")]
        if not ids:
            return
        try:
            with open(AUTO_FILE, "w", encoding="utf-8") as f:
                json.dump({"ended_utc": datetime.utcnow().strftime("%Y-%m-%dT%H:%M:%SZ"), "ids": ids,
                           "total": self.total, "done": self.done}, f)
        except OSError:
            pass

    def _summon(self):
        """Once inside, summon the party to the tank until the server says everyone is present (up to 5 tries)."""
        for attempt in range(1, 6):
            out = soap("rl party summon")
            self.say("Summon %d: %s" % (attempt, out.replace("\n", " ")))
            if "All present" in out:
                return True
            if out.startswith("ERROR") or "No such command" in out or "no such" in out.lower():
                self.say("The server has no 'rl party summon' command (needs module 0.8.0). Continuing without it.")
                return True
            if not self._sleep(6):
                return False
        self.say("Warning: not everyone confirmed present after 5 tries; starting the run anyway.")
        return True

    def _body(self, n):
        st = self._state()
        if st == "Down":
            self.say("Party is down: building it (about a minute).")
            self.say(soap("rl party up"))
        elif st != "Ready":
            self.say("Party state is %s: waiting for Ready." % st)
        if not self._wait_ready():
            return
        self.say("Party is ready.")
        for i in range(1, n + 1):
            if self.stop_flag:
                return
            with self.lock:
                self.current = i
            self.say("Run %d of %d: sending the party into the dungeon." % (i, n))
            out = soap("rl party enter")
            self.say(out)
            if "sent into" not in out:
                raise RuntimeError("Could not enter the dungeon: " + out)
            if not self._sleep(8):
                return
            if not self._summon():
                return
            out = soap("rl run start")
            self.say(out)
            if "started" not in out:
                raise RuntimeError("Run did not start: " + out)
            while True:
                if self.stop_flag:
                    self.say(soap("rl run stop"))
                    return
                status = soap("rl run status")
                if status.startswith("No active run"):
                    break
                time.sleep(5)
            rows = read_runs(1)
            rec = rows[0] if rows else {}
            with self.lock:
                self.done += 1
                self.results.append({k: rec.get(k) for k in ("run_id", "reason", "score", "seconds", "bosses_killed", "bosses_total",
                                                              "trash_killed", "trash_total", "deaths", "tuning")})
            self.say("Run %d finished. %s" % (i, summarize_last_run()))
            if i < n and not self._sleep(20):  # let the dungeon unload and the party recover
                return


AUTO = Auto()


# ----------------------------------------------------------------------- data
def read_runs(limit=15):
    rows = []
    try:
        with open(RUNS_FILE, "r", encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if not line:
                    continue
                try:
                    rows.append(json.loads(line))
                except ValueError:
                    pass
    except OSError:
        return []
    return rows[-limit:][::-1]


def summarize_last_run():
    rows = read_runs(1)
    if not rows:
        return "(no result line found yet)"
    r = rows[0]
    return "%s: score %.1f, bosses %d/%d, trash %d/%d, deaths %d, %d s" % (
        r.get("reason"), r.get("score", 0), r.get("bosses_killed", 0), r.get("bosses_total", 0),
        r.get("trash_killed", 0), r.get("trash_total", 0), r.get("deaths", 0), r.get("seconds", 0))


# ------------------------------------------------------------ server control
SERVER_DIR = os.environ.get("RL_SERVER_DIR", os.path.join(ROOT, "server"))
BUILD_LOG = os.environ.get("RL_BUILD_LOG", os.path.join(ROOT, "build.log"))
CONTAINER = "wowrl-train-mop-worldserver-1"
TRAIN_HOST = os.environ.get("RL_TRAIN_HOST", "").lower()   # refuse to touch Docker anywhere else (the live server PC is another machine)


def _docker(args, timeout=30):
    p = subprocess.run(["docker"] + args, cwd=SERVER_DIR, capture_output=True, text=True, timeout=timeout)
    return (p.stdout + p.stderr).strip(), p.returncode


def docker_ready():
    try:
        _out, rc = _docker(["info", "--format", "{{.ServerVersion}}"], timeout=20)
        return rc == 0
    except Exception:
        return False


def ensure_docker(say):
    """After a reboot Docker Desktop is often not running. Start it and wait (up to 3 minutes) for its engine."""
    if docker_ready():
        return True, ""
    exe = os.path.join(os.environ.get("ProgramFiles", r"C:\Program Files"), "Docker", "Docker", "Docker Desktop.exe")
    if not os.path.exists(exe):
        return False, "Docker Desktop is not running and was not found at %s. Open Docker Desktop from the Start menu, wait for 'Engine running', then press Start server." % exe
    say("Docker Desktop is not running. Starting it now (this can take a minute or two)...")
    try:
        subprocess.Popen([exe], close_fds=True, creationflags=((0x00000008 | 0x00000200) if os.name == "nt" else 0))
    except OSError as e:
        return False, "Could not start Docker Desktop: %s. Open it from the Start menu, wait for 'Engine running', then press Start server." % e
    for _ in range(45):
        time.sleep(4)
        if docker_ready():
            say("Docker Desktop is ready. Starting the server...")
            return True, ""
    return False, "Docker Desktop did not become ready within 3 minutes. Open it, wait for 'Engine running', then press Start server."


def container_state():
    try:
        out, rc = _docker(["inspect", "-f", "{{.State.Status}}", CONTAINER], timeout=8)
        if rc != 0 and ("docker API" in out or "dockerDesktopLinuxEngine" in out or "daemon" in out.lower()):
            return "docker not running"
        return out if rc == 0 else "not created"
    except Exception as e:
        return "unknown (%s)" % e


class ServerCtl:
    """Start / stop / restart the training world server and run the image build, in the background."""

    def __init__(self):
        self.lock = threading.Lock()
        self.job = ""          # "start" | "stop" | "restart" | "build" | ""
        self.msg = ""
        self.build = ""        # "", "running", "ok", "failed"

    def _guard(self):
        if os.environ.get("RL_SKIP_HOST_CHECK") != "1" and socket.gethostname().lower() != TRAIN_HOST:
            raise RuntimeError("This is not the training PC (%s). Refusing to touch Docker." % socket.gethostname())

    def snapshot(self):
        tail = ""
        try:
            with open(BUILD_LOG, "r", errors="replace") as f:
                lines = f.read().splitlines()
            tail = lines[-1] if lines else ""
        except OSError:
            pass
        return {"container": container_state(), "job": self.job, "msg": self.msg, "build": self.build, "build_tail": tail[:200]}

    def start_job(self, action):
        self._guard()
        with self.lock:
            if action == "build":
                if self.build == "running":
                    return "A build is already running."
            elif self.job:
                return "Server job '%s' is still running." % self.job
            if action == "build":
                self.build = "running"
            else:
                self.job = action
                self.msg = ""
        threading.Thread(target=self._run, args=(action,), daemon=True).start()
        return ""

    def _stop_server(self):
        out, rc = _docker(["compose", "stop", "-t", "90", "mop-worldserver"], timeout=150)   # graceful: lets the world save
        return rc == 0, out

    def _start_server(self):
        out, rc = _docker(["compose", "up", "-d", "mop-worldserver"], timeout=150)
        return rc == 0, out

    def _run(self, action):
        try:
            if action == "build":
                # Own process group and no shared console: Ctrl+C or closing this panel window must not kill the build
                # (that is what ended the 12/15 build at the very last step, "exit status 0xc000013a" = Ctrl+C).
                flags = (0x00000008 | 0x00000200) if os.name == "nt" else 0   # DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP
                p = subprocess.run(["cmd", "/c", "build.cmd"], cwd=SERVER_DIR, capture_output=True, text=True, creationflags=flags)
                tail = ""
                try:
                    with open(BUILD_LOG, "r", errors="replace") as f:
                        tail = f.read()[-400:]
                except OSError:
                    pass
                self.build = "ok" if "BUILD_EXIT_CODE=0" in tail else "failed"
                return
            if action in ("stop", "restart"):
                if not docker_ready():
                    self.msg = "Docker Desktop is not running, so the server is not running either."
                    return
                ok, out = self._stop_server()
                if not ok:
                    self.msg = "Stop failed: " + out[-300:]
                    return
            if action in ("start", "restart"):
                ready, why = ensure_docker(lambda t: setattr(self, "msg", t))
                if not ready:
                    self.msg = why
                    return
                ok, out = self._start_server()
                self.msg = ("Server starting. It takes about a minute before the panel shows 'online'." if ok
                            else "Start failed: " + out[-300:])
            else:
                self.msg = "Server stopped."
        except Exception as e:
            if action == "build":
                self.build = "failed"
            self.msg = "Error: %s" % e
        finally:
            if action != "build":
                self.job = ""


SERVER = ServerCtl()


def parse_setup(text_cur, text_list):
    """Turns the 'rl dungeon' and 'rl dungeon list' replies into data for the page."""
    import re
    cur = {}
    m = re.search(r"Dungeon: (\S+) \((.*?)\), map (\d+), level (\d+) \((\w+)\), (\d+) bosses, (\d+) trash", text_cur or "")
    if m:
        cur = {"key": m.group(1), "name": m.group(2), "map": int(m.group(3)), "level": int(m.group(4)),
               "override": m.group(5) == "override", "bosses": int(m.group(6)), "trash": int(m.group(7))}
    lst = []
    for line in (text_list or "").splitlines():
        p = [x.strip() for x in line.split("|")]
        if len(p) >= 3 and re.fullmatch(r"[a-z0-9_]+", p[0]):
            lst.append({"key": p[0], "name": p[1], "level": p[2].replace("level ", "")})
    return cur, lst


def parse_load(text):
    import re
    out = {}
    for key, pat in (("diff", r"Update time diff: (\d+)ms"), ("mean", r"Mean: (\d+)ms"), ("median", r"Median: (\d+)ms")):
        m = re.search(pat, text or "")
        if m:
            out[key] = int(m.group(1))
    m = re.search(r"Percentiles[^:]*:\s*(\d+)\s*ms,\s*(\d+)\s*ms,\s*(\d+)\s*ms", text or "")
    if m:
        out["p95"], out["p99"], out["max"] = (int(m.group(i)) for i in (1, 2, 3))
    return out


def apply_setup(dungeon, level):
    import re
    if dungeon and not re.fullmatch(r"[a-z0-9_]+", dungeon):
        raise ValueError("bad dungeon name")
    if level not in ("auto", "") and not re.fullmatch(r"\d{1,2}", str(level)):
        raise ValueError("bad level")
    log = []
    party = soap("rl party status", timeout=10)
    if "Party state: Down" not in party:
        log.append(soap("rl party down", timeout=60))
    if dungeon:
        log.append(soap("rl dungeon " + dungeon))
    if level:
        log.append(soap("rl level " + str(level)))
    return "\n".join(log)


# ------------------------------------------------------------ floor plan from the server's navmesh
import struct
_nav_cache = {}


def load_navmap(mmaps_dir, map_id):
    """Polygons of a map, in game coordinates: [[z, [(x, y), ...], area], ...]. area 1 = ground, 2 = flat lava/water surface piece, 3 = ground far under a surface."""
    polys = []
    prefix = "%04d_" % map_id
    for name in sorted(os.listdir(mmaps_dir)):
        if not (name.startswith(prefix) and name.endswith(".mmtile")):
            continue
        with open(os.path.join(mmaps_dir, name), "rb") as f:
            d = f.read()
        if len(d) < 120 or d[:4] != b"PAMM":
            continue
        base = 20                                   # skip the 20-byte MmapTileHeader
        if d[base:base + 4] != b"VAND":
            continue
        (poly_count, vert_count) = struct.unpack_from("<ii", d, base + 24)[0:2]
        voff = base + 100
        verts = [struct.unpack_from("<3f", d, voff + 12 * i) for i in range(vert_count)]
        poff = voff + 12 * vert_count
        for i in range(poly_count):
            o = poff + 32 * i
            vs = struct.unpack_from("<6H", d, o + 4)
            vc = d[o + 30]
            if (d[o + 31] >> 6) != 0 or vc < 3:     # 0 = ground polygon; skip off-mesh links
                continue
            pts = [verts[vs[k]] for k in range(vc)]
            # recast (rx, ry, rz) -> game (x = rz, y = rx, z = ry)
            polys.append([round(sum(p[1] for p in pts) / vc, 1), [(round(p[2], 1), round(p[0], 1)) for p in pts], d[o + 31] & 0x3f])
    return polys


def navmap_json(map_id):
    """Floor plan of a dungeon for the page: polygons as [z, [x1, y1, x2, y2, ...], area] in game coordinates (area 1 = ground, 2 = flat lava/water surface piece, 3 = ground far under a surface)."""
    if map_id not in _nav_cache:
        try:
            polys = load_navmap(MMAPS_DIR, map_id)
        except OSError:
            polys = []
        flat = [[z, [c for pt in pts for c in pt], ar] for z, pts, ar in polys]
        _mark_submerged(flat)
        _nav_cache[map_id] = {"polys": flat}
    return _nav_cache[map_id]


def _inside(px, py, a):
    n = len(a) // 2
    ins = False
    j = n - 1
    for k in range(n):
        xi, yi, xj, yj = a[2 * k], a[2 * k + 1], a[2 * j], a[2 * j + 1]
        if (yi > py) != (yj > py) and px < (xj - xi) * (py - yi) / (yj - yi) + xi:
            ins = not ins
        j = k
    return ins


def _mark_submerged(polys):
    """The server's floor has flat square pieces (area 2) at the surface of lava or water. Ground (area 1) that lies more than
    5 yards under such a piece is a lava pool bed, not somewhere to walk: it becomes area 3 (the page shows it only where a bot
    has actually stood)."""
    grid = {}
    for i, (z, a, ar) in enumerate(polys):
        if ar != 2:
            continue
        for gx in range(int(min(a[0::2]) // 8), int(max(a[0::2]) // 8) + 1):
            for gy in range(int(min(a[1::2]) // 8), int(max(a[1::2]) // 8) + 1):
                grid.setdefault((gx, gy), []).append(i)
    for pi, (z, a, ar) in enumerate(polys):
        if ar != 1:
            continue
        k = len(a) // 2
        cx, cy = sum(a[0::2]) / k, sum(a[1::2]) / k
        top = None
        for j in grid.get((int(cx // 8), int(cy // 8)), ()):
            if _inside(cx, cy, polys[j][1]):
                top = polys[j][0] if top is None else max(top, polys[j][0])
        if top is not None and z < top - 5:
            polys[pi][2] = 3


_wz_cache = {}           # trace path -> (mtime, size, set of (x cell, y cell, height cell))
_comp_cache = {}         # map id -> component number of every polygon


def _walk_points(path):
    st = os.stat(path)
    c = _wz_cache.get(path)
    if c and c[0] == st.st_mtime and c[1] == st.st_size:
        return c[2]
    pts = set()
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            if '"type":"s"' not in line:
                continue
            try:
                d = json.loads(line)
            except ValueError:
                continue
            for b in d.get("bots") or []:
                try:
                    pts.add((int(b["x"] // 2), int(b["y"] // 2), int(b["z"] // 3)))
                except (KeyError, TypeError, ValueError):
                    pass
    _wz_cache[path] = (st.st_mtime, st.st_size, pts)
    return pts


def _components(map_id, zlo, zhi):
    """Joins polygons that share an edge into connected pieces (vertices matched to the nearest half yard). Only polygons
    between the two heights take part, so terrain far above or below the dungeon cannot join in."""
    key = (map_id, round(zlo), round(zhi))
    if key in _comp_cache:
        return _comp_cache[key]
    nav = navmap_json(map_id)["polys"]
    parent = list(range(len(nav)))

    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i

    seen = {}
    for i, (z, a, ar) in enumerate(nav):
        if ar == 2 or z < zlo or z > zhi:
            continue
        n = len(a) // 2
        keys = [(round(a[2 * k] * 2), round(a[2 * k + 1] * 2)) for k in range(n)]
        for k in range(n):
            k1, k2 = keys[k], keys[(k + 1) % n]
            if k1 == k2:
                continue
            e = (k1, k2) if k1 < k2 else (k2, k1)
            j = seen.get(e)
            if j is None:
                seen[e] = i
            else:
                ra, rb = find(i), find(j)
                if ra != rb:
                    parent[ra] = rb
    comp = [find(i) for i in range(len(nav))]
    _comp_cache.clear()
    _comp_cache[key] = comp
    return comp


def walked_polys(map_id):
    """(walked, reach): indexes of the polygons a bot has stood on (same height, any recorded run of the map), and of every
    polygon joined to those, i.e. the part of the floor that can be walked to from where the bots have been."""
    nav = navmap_json(map_id)["polys"]
    pts = set()
    for p in _trace_files():
        h = _header(p)
        if not h or h.get("map") != map_id:
            continue
        try:
            pts.update(_walk_points(p))
        except OSError:
            continue
    grid = {}
    for i, (z, a, ar) in enumerate(nav):
        if ar == 2:
            continue
        xs, ys = a[0::2], a[1::2]
        for gx in range(int(min(xs) // 8), int(max(xs) // 8) + 1):
            for gy in range(int(min(ys) // 8), int(max(ys) // 8) + 1):
                grid.setdefault((gx, gy), []).append(i)
    hit = set()
    for (cx, cy, cz) in pts:
        px, py, pz = (cx + 0.5) * HEAT_CELL, (cy + 0.5) * HEAT_CELL, cz * 3 + 1.5
        for i in grid.get((int(px // 8), int(py // 8)), ()):
            if i in hit or abs(nav[i][0] - pz) > 6:
                continue
            if _inside(px, py, nav[i][1]):
                hit.add(i)
    if not hit:
        return [], []
    # the dungeon's floor lies within 70 yards (up or down) of where the bots have been; the server's file also holds huge
    # stretches of ground far above it that belong to no dungeon
    zs = [cz * 3 + 1.5 for (_x, _y, cz) in pts]
    zlo, zhi = min(zs) - 70, max(zs) + 70
    comp = _components(map_id, zlo, zhi)
    comps = set(comp[i] for i in hit if zlo <= nav[i][0] <= zhi)
    reach = [i for i in range(len(nav)) if nav[i][2] != 2 and zlo <= nav[i][0] <= zhi and comp[i] in comps]
    return sorted(hit), reach


_names_cache = {"key": None, "names": {}}


def names_json():
    """Creature names (entry -> name) read from the dungeon scan tables in E:\\wow-rl\\server (dungeon-scan-*.txt, rfc-spawns.txt).
    Only rows under a table header that starts with | entry | name | are used. Cached until a file changes."""
    import glob
    files = sorted(glob.glob(os.path.join(ROOT, "server", "dungeon-scan-*.txt"))) + [os.path.join(ROOT, "server", "rfc-spawns.txt")]
    key = []
    for f in files:
        try:
            st = os.stat(f)
            key.append((f, st.st_mtime, st.st_size))
        except OSError:
            pass
    if _names_cache["key"] == key:
        return _names_cache["names"]
    names = {}
    for f, _, _ in key:
        try:
            with open(f, encoding="utf-8", errors="replace") as fh:
                ok = False
                for line in fh:
                    if not line.startswith("|"):
                        continue
                    cells = [c.strip() for c in line.strip().strip("|").split("|")]
                    if not cells or not cells[0]:
                        continue
                    if not cells[0].isdigit():
                        ok = len(cells) >= 2 and cells[0] == "entry" and cells[1] == "name"
                    elif ok and len(cells) >= 2 and cells[1]:
                        names[cells[0]] = cells[1]
        except OSError:
            pass
    _names_cache["key"] = key
    _names_cache["names"] = names
    return names


def learner_summary():
    """What the offline learner (learner/rl_learner.py) has done, read from its files. Counts only trials made with the
    current scoring (after "scoring_since" in learner_state.json); earlier ones are just counted."""
    d = os.path.join(ROOT, "learner")
    out = {"found": False}
    try:
        with open(os.path.join(d, "learner_state.json"), "r", encoding="utf-8") as f:
            st = json.load(f)
    except (OSError, ValueError):
        return out
    out["found"] = True
    cutoff = str(st.get("scoring_since") or "")     # local time of the last scoring change
    rows = []
    try:
        with open(os.path.join(d, "trials.jsonl"), "r", encoding="utf-8") as f:
            for line in f:
                try:
                    rows.append(json.loads(line))
                except ValueError:
                    pass
    except OSError:
        pass
    new = [r for r in rows if r.get("ts", "") >= cutoff and r.get("fitness") is not None]
    out["older_runs"] = len(rows) - len(new)
    out["route_run"] = st.get("route_run")
    base = [float(r["fitness"]) for r in new if r.get("label") == "baseline"]

    def mean(v):
        return sum(v) / len(v) if v else None

    def sd(v):
        if len(v) < 2:
            return None
        m = sum(v) / len(v)
        return (sum((x - m) ** 2 for x in v) / (len(v) - 1)) ** 0.5
    out["baseline"] = {"n": len(base), "mean": mean(base), "sd": sd(base)}
    groups = {}
    for r in new:
        lab = r.get("label") or ""
        if lab == "baseline":
            continue
        g = groups.setdefault(lab, {"label": lab, "fit": [], "sec": [], "params": r.get("params")})
        g["fit"].append(float(r["fitness"]))
        g["sec"].append(float(r.get("seconds") or 0))
    cands = []
    for lab, g in groups.items():
        cands.append({"label": lab, "n": len(g["fit"]), "mean": mean(g["fit"]), "seconds": mean(g["sec"]), "params": g["params"]})

    def keyf(c):
        try:
            a, b = c["label"][1:].split("-c")
            return (int(a), int(b))
        except ValueError:
            return (0, 0)
    cands.sort(key=keyf)
    out["candidates"] = cands[-12:]
    out["tested"] = len(cands)
    out["generation"] = st.get("gen")
    out["mean_params"] = st.get("mean")
    return out


# ------------------------------------------------------------ run traces / map
HEAT_CELL = 2.0          # yards per heat-map cell
_heat_cache = {}         # path -> (mtime, size, header, Counter)


def _trace_files():
    try:
        names = [n for n in os.listdir(TRACE_DIR) if n.startswith("run_") and n.endswith(".jsonl")]
    except OSError:
        return []
    out = []
    for n in names:
        p = os.path.join(TRACE_DIR, n)
        try:
            out.append((os.path.getmtime(p), p))
        except OSError:
            pass
    out.sort(reverse=True)
    return [p for _, p in out]


def _header(path):
    try:
        with open(path, "r", encoding="utf-8", errors="replace") as f:
            h = json.loads(f.readline())
        return h if h.get("type") == "header" else None
    except (OSError, ValueError):
        return None


def list_traces(limit=40):
    out = []
    for p in _trace_files()[:limit]:
        h = _header(p)
        if h:
            out.append({"run_id": h.get("run_id"), "dungeon_key": h.get("dungeon_key"), "level": h.get("level")})
    return out


def _find_trace(run):
    files = _trace_files()
    if run in ("", "latest", None):
        return files[0] if files else None
    for p in files:
        if os.path.basename(p) == "run_%s.jsonl" % run:
            return p
    return None


def read_map(run, start):
    """Samples of one run from index `start` on, in a compact form for the page."""
    p = _find_trace(run)
    if not p:
        return {"run_id": None}
    header, samples, result, idx = None, [], None, 0
    with open(p, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            try:
                o = json.loads(line)
            except ValueError:
                continue          # a half-written last line
            ty = o.get("type")
            if ty == "header":
                header = o
            elif ty == "s":
                if idx >= start:
                    samples.append({
                        "t": o.get("t"), "b": o.get("bosses_done"), "tr": o.get("trash_done"), "d": o.get("deaths"),
                        "dc": [(o.get("dc") or {}).get("st", ""), (o.get("dc") or {}).get("d", "")],
                        "bots": [[b["i"], b["cls"], b["x"], b["y"], b["z"], b["hp"], b["alive"], b.get("cmb", 0), b.get("pw", 0), b.get("ar", "")] for b in o.get("bots", [])],
                        "mobs": [[m["e"], m["g"], m["x"], m["y"], m.get("boss", 0), m.get("hp", 0), m.get("lvl", 0), m.get("cmb", 0), m.get("z")] for m in o.get("mobs", [])]})
                idx += 1
            elif ty == "result":
                result = o.get("result")
    return {"run_id": header.get("run_id") if header else None, "header": header, "from": start,
            "total": idx, "samples": samples, "result": result}


def _scan_trace(path, header):
    """One pass over a trace: heat cells (all time / standing still), and seconds per Dungeon Clear state."""
    from collections import Counter
    allc, still, states, details, fight = Counter(), Counter(), Counter(), Counter(), Counter()
    step = (header.get("sample_ms") or 500) / 1000.0
    prev = None
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            if '"type":"s"' not in line and '"type": "s"' not in line:
                continue
            try:
                o = json.loads(line)
            except ValueError:
                continue
            bots = o.get("bots", [])
            if not bots:
                continue
            t = bots[0]
            speed = 0.0
            if prev is not None:
                speed = ((t["x"] - prev["x"]) ** 2 + (t["y"] - prev["y"]) ** 2) ** 0.5 / step
            prev = t
            fighting = any(b.get("cmb") for b in bots)
            for b in bots:
                cell = (int(b["x"] // HEAT_CELL), int(b["y"] // HEAT_CELL), int((b.get("z") or 0) // 3))   # 3 = yards of height per heat bucket
                allc[cell] += 1
                if fighting:
                    fight[cell] += 1
                if not fighting and speed <= 1.0:
                    still[cell] += 1
            dc = o.get("dc") or {}
            if dc.get("st"):
                states[dc["st"]] += step
                if dc["st"] not in ("moving", "fighting_trash", "fighting_boss"):
                    details[dc["st"] + " | " + (dc.get("d") or "")] += step
    return allc, still, states, details, fight


def _scanned(path, header):
    st = os.stat(path)
    c = _heat_cache.get(path)
    if not c or c[0] != st.st_mtime or c[1] != st.st_size:
        c = (st.st_mtime, st.st_size, _scan_trace(path, header))
        _heat_cache[path] = c
    return c[2]


def _matching(dungeon_key, run):
    for p in _trace_files():
        h = _header(p)
        if not h or h.get("dungeon_key") != dungeon_key:
            continue
        if run not in ("", "all", None) and str(h.get("run_id")) != str(run):
            continue
        yield p, h


def heat_baseline():
    try:
        with open(HEAT_FILE, "r", encoding="utf-8") as f:
            j = json.load(f)
        return int(j.get("after", 0)), str(j.get("set", ""))
    except (OSError, ValueError, TypeError):
        return 0, ""


def reset_heat():
    ids = [int(r.get("run_id") or 0) for r in read_runs(5000)]
    after = max(ids) if ids else 0
    with open(HEAT_FILE, "w", encoding="utf-8") as f:
        json.dump({"after": after, "set": datetime.now().strftime("%Y-%m-%d %H:%M")}, f)
    return after


def read_heat(dungeon_key, run, kind="all"):
    """Bot positions of all runs of a dungeon (or one run) counted per 2-yard cell."""
    from collections import Counter
    total = Counter()
    runs = 0
    h_after, h_set = heat_baseline()
    for p, h in _matching(dungeon_key, run):
        try:
            if run in ("", "all", None) and int(h.get("run_id") or 0) <= h_after:
                continue          # before the last 'Reset heat map'
        except ValueError:
            pass
        try:
            allc, still, _s, _d, fight = _scanned(p, h)
        except OSError:
            continue
        total.update(still if kind == "still" else fight if kind == "fight" else allc)
        runs += 1
    return {"cell": HEAT_CELL, "runs": runs, "kind": kind, "since": h_set, "cells": [[k[0], k[1], v, k[2] * 3 + 1.5] for k, v in total.items()]}


def read_states(dungeon_key, run):
    """Seconds spent per Dungeon Clear state (and the most common waiting reasons) across the matching runs."""
    from collections import Counter
    states, details, runs = Counter(), Counter(), 0
    for p, h in _matching(dungeon_key, run):
        try:
            _a, _s, st, de, _f = _scanned(p, h)
        except OSError:
            continue
        if st:
            runs += 1
        states.update(st)
        details.update(de)
    return {"runs": runs, "states": sorted(states.items(), key=lambda kv: -kv[1]),
            "details": sorted(details.items(), key=lambda kv: -kv[1])[:12]}


def source_version():
    """Module version written in the source file on disk (what the next build would contain)."""
    try:
        with open(MODULE_SRC, "r", encoding="utf-8", errors="replace") as f:
            m = re.search(r'RL_VERSION\s*=\s*"(\d+\.\d+\.\d+)', f.read())
        return (m.group(1), os.path.getmtime(MODULE_SRC)) if m else (None, None)
    except OSError:
        return None, None


def build_info():
    """Version text for the page: running server module, source on disk, and last build time/result."""
    out = {"panel": PANEL_VERSION, "running": None, "source": None, "build_ok": None, "build_newer": False}
    out["source"], src_mtime = source_version()
    try:
        with open(BUILD_LOG, "r", errors="replace") as f:
            tail = f.read()[-400:]
        out["build_ok"] = "BUILD_EXIT_CODE=0" in tail
        out["build_newer"] = bool(src_mtime) and os.path.getmtime(BUILD_LOG) > src_mtime
    except OSError:
        pass
    return out


TUNE_KEYS = {   # name -> (lowest, highest); mirrors the whitelist in the server module
    "LootMinQuality": (0, 6), "LootUpgradesOnly": (0, 1), "RestHealthPct": (0, 100), "RestManaPct": (0, 100), "SmartRest": (0, 1),
    "SmartRestHealthPct": (0, 100), "SmartRestDpsManaPct": (0, 100), "SmartRestHealerManaPct": (0, 100),
    "PartyMaxSpread": (10, 120),
}


def parse_tune(text):
    return {m.group(1): float(m.group(2)) for m in re.finditer(r"^\s+(\w+) = ([\d.]+)\s*$", text or "", re.M)}


def apply_tune(values):
    """values: {Key: number or ''}. Blank means 'Dungeon Clear default'. Replaces the whole tuning set."""
    clean = {}
    for k, v in values.items():
        if k not in TUNE_KEYS:
            raise ValueError("unknown setting " + str(k))
        if v in ("", None):
            continue
        if not re.fullmatch(r"\d{1,3}(\.\d{1,2})?", str(v)):
            raise ValueError("%s must be a number" % k)
        lo, hi = TUNE_KEYS[k]
        if not (lo <= float(v) <= hi):
            raise ValueError("%s must be between %g and %g" % (k, lo, hi))
        clean[k] = str(v)
    out = [soap("rl tune clear all")]
    for k, v in clean.items():
        out.append(soap("rl tune set %s %s" % (k, v)))
    return out[-1]


def best_baseline():
    """(run id after which runs count toward 'best', when it was set). Runs with an id at or below it are ignored for 'best'."""
    try:
        with open(BEST_FILE, "r", encoding="utf-8") as f:
            j = json.load(f)
        return int(j.get("after", 0)), str(j.get("set", ""))
    except (OSError, ValueError, TypeError):
        return 0, ""


def reset_best():
    ids = [int(r.get("run_id") or 0) for r in read_runs(5000)]
    after = max(ids) if ids else 0
    with open(BEST_FILE, "w", encoding="utf-8") as f:
        json.dump({"after": after, "set": datetime.now().strftime("%Y-%m-%d %H:%M")}, f)
    return after


def read_states_multi(dungeon_key, cur):
    """Dungeon Clear seconds per state for: the current run, the best run, the last auto-run sequence, all runs."""
    from collections import Counter
    recs = {str(r.get("run_id")): r for r in read_runs(1000) if r.get("run_id") is not None}
    traces = {}
    order = []
    for p, h in _matching(dungeon_key, "all"):      # newest first
        traces[str(h.get("run_id"))] = (p, h)
        order.append(str(h.get("run_id")))
    if cur in ("", "latest", None):
        cur = order[0] if order else ""
    cur = str(cur)
    best, bs = "", -1.0
    b_after = best_baseline()[0]
    for rid in order:
        try:
            if int(rid) <= b_after:
                continue          # before the last 'Reset best'
        except ValueError:
            pass
        sc = (recs.get(rid) or {}).get("score")
        if sc is not None and float(sc) > bs:
            best, bs = rid, float(sc)
    seq_ids, seq_info = [], {}
    try:
        snap = AUTO.snapshot()
    except Exception:
        snap = {}
    if snap.get("running"):
        # A sequence is running: its finished runs so far, plus the run in progress.
        seq_ids = [str(r.get("run_id")) for r in snap.get("results", []) if str(r.get("run_id")) in traces]
        if order and order[0] not in seq_ids:
            seq_ids.append(order[0])
        seq_info = {"done": snap.get("done"), "total": snap.get("total")}
    else:
        try:
            with open(AUTO_FILE, "r", encoding="utf-8") as f:
                seq_info = json.load(f)
            seq_ids = [str(x) for x in seq_info.get("ids", []) if str(x) in traces]
        except (OSError, ValueError):
            pass

    def col(key, title, ids):
        st, de = Counter(), Counter()
        n = 0
        for rid in ids:
            if rid not in traces:
                continue
            try:
                _a, _s, s2, d2, _f = _scanned(*traces[rid])
            except OSError:
                continue
            st.update(s2)
            de.update(d2)
            n += 1
        scores = [float(recs[r]["score"]) for r in ids if r in recs and recs[r].get("score") is not None]
        if n == 1:
            r = recs.get(ids[0])
            sub = ("score %.1f, %d s" % (r.get("score", 0), r.get("seconds", 0))) if r else "in progress"
        elif n:
            sub = "%d runs, average score %.1f" % (n, sum(scores) / len(scores) if scores else 0)
        else:
            sub = "none yet"
        if key == "seq" and n and seq_info.get("done") is not None:
            sub += " (%s of %s runs)" % (seq_info.get("done"), seq_info.get("total"))
        return {"key": key, "title": title, "sub": sub, "runs": n, "total": sum(st.values()),
                "states": sorted(st.items(), key=lambda kv: -kv[1]),
                "details": sorted(de.items(), key=lambda kv: -kv[1])[:8]}

    return {"cols": [col("seq", "Auto-run sequence", seq_ids), col("last10", "Last 10 runs", order[:10]),
                     col("cur", "Current run", [cur] if cur else []), col("best", "Best run", [best] if best else []),
                     col("all", "All runs", order)]}


def state_json():
    hist = read_runs(500)[::-1]  # oldest first
    out = {"versions": build_info(), "server_ctl": SERVER.snapshot(), "time": datetime.now().strftime("%H:%M:%S"), "auto": AUTO.snapshot(), "runs": read_runs(), "history": hist, "best_after": best_baseline()[0], "best_set": best_baseline()[1]}
    try:
        out["party"] = soap("rl party status", timeout=10)
        out["run"] = soap("rl run status", timeout=10)
        out["server"] = "online"
        mv = re.search(r"mod_rl_episode (\d+\.\d+\.\d+)", soap("rl status", timeout=10))
        out["versions"]["running"] = mv.group(1) if mv else None
        out["setup"], out["dungeons"] = parse_setup(soap("rl dungeon", timeout=10), soap("rl dungeon list", timeout=10))
        out["load"] = parse_load(soap("server info", timeout=10))
        out["tune"] = parse_tune(soap("rl tune", timeout=10))
        import re as _re
        m = _re.search(r"World speed: ([\d.]+)x", soap("rl speed", timeout=10))
        out["speed"] = float(m.group(1)) if m else 1.0
    except Exception as e:
        out["party"] = out["run"] = ""
        out["server"] = "offline: %s" % e
    return out


# ----------------------------------------------------------------------- page
PAGE = r"""<!doctype html><html><head><meta charset="utf-8"><title>RL Run Control v__PANEL_VERSION__</title>
<style>
 body{font:15px system-ui,Segoe UI,sans-serif;margin:0;background:#14161a;color:#e6e6e6}
 header{padding:14px 22px;background:#1d2026;border-bottom:1px solid #2c3038;display:flex;gap:16px;align-items:center}
 h1{font-size:18px;margin:0;font-weight:600} .pill{padding:2px 10px;border-radius:99px;font-size:12px;background:#2a2f38}
 .ok{background:#1f4d33}.bad{background:#5a2626}
 main{display:grid;grid-template-columns:repeat(12,1fr);gap:16px;padding:18px 22px;max-width:2200px}
 section{background:#1b1e24;border:1px solid #2c3038;border-radius:10px;padding:14px 16px}
 h2{font-size:13px;letter-spacing:.06em;text-transform:uppercase;color:#9aa3b2;margin:0 0 10px}
 /* colour code: green = start, red = stop, blue = build/enter/apply, orange = restart/disband, purple = build server/speed, teal = go back/reload/view */
 button{--c:#2d6cdf;background:var(--c);color:#fff;border:2px solid var(--c);border-radius:7px;padding:7px 14px;font-size:14px;font-weight:600;cursor:pointer;margin:0 6px 6px 0;transition:filter .1s}
 button:hover:not(:disabled){filter:brightness(1.18)}
 button.green{--c:#1f9d55} button.red{--c:#d03a3a} button.blue{--c:#2d6cdf} button.orange{--c:#d9822b} button.purple{--c:#8a4fd8} button.teal{--c:#139aa6} button.pink{--c:#c43d8f}
 /* unavailable = hollow outline in the same colour with a line through the text, so it never looks like a live button */
 button:disabled{background:transparent;color:var(--c);border-style:dashed;opacity:.55;cursor:not-allowed;}
 button.working{pointer-events:none;animation:pulse 1.2s ease-in-out infinite;cursor:progress;opacity:1;background:var(--c);color:#fff;border-style:solid}
 @keyframes pulse{0%,100%{box-shadow:0 0 0 0 rgba(255,255,255,.0)}50%{box-shadow:0 0 0 4px rgba(255,255,255,.35)}}
 button.sm{padding:3px 10px;font-size:13px;margin:0 3px 0 0}
 .stt{width:auto} .stt th,.stt td{text-align:left;padding:4px 14px 4px 0;border-bottom:1px solid #2c3038;font-weight:400} .stt th small{color:#8b93a1}
 #pop{position:fixed;inset:0;background:rgba(5,7,10,.72);display:none;align-items:center;justify-content:center;z-index:100}
 #pop .card{background:#1b1e24;border:2px solid #1f9d55;border-radius:12px;padding:20px 26px;min-width:520px;max-width:900px;box-shadow:0 10px 40px rgba(0,0,0,.7)}
 #pop .card.warn{border-color:#d9822b} #pop .card.err{border-color:#d03a3a} #pop h3{margin:0 0 10px;font-size:20px}
 #pop table td,#pop table th{text-align:left;padding:3px 12px 3px 0} .verbar{display:flex;gap:8px;align-items:center;flex-wrap:wrap;margin-left:auto}
 .vtag{padding:2px 10px;border-radius:6px;font-size:12px;background:#243049;color:#cfe0ff}.vtag.warn{background:#6b4b12;color:#ffe3a3}
 input[type=number]{width:60px;background:#101216;color:#fff;border:1px solid #3a3f4a;border-radius:6px;padding:6px}
 pre{background:#101216;border-radius:7px;padding:10px;margin:0;white-space:pre-wrap;font:12.5px Consolas,monospace;min-height:60px;max-height:260px;overflow:auto}
 table{border-collapse:collapse;width:100%;font-size:13px} th,td{padding:5px 8px;text-align:right;border-bottom:1px solid #2c3038}
 th{color:#9aa3b2;font-weight:500} td:first-child,th:first-child{text-align:left} .full{grid-column:1/-1}
 .server{grid-column:1/8} .run{grid-column:1/8} .setup{grid-column:8/13;grid-row:1/span 2} .score{grid-column:1/8} .recent{grid-column:8/13}
 .row{display:flex;flex-wrap:wrap;align-items:center} .sep{display:inline-block;width:1px;height:26px;background:#3a3f4a;margin:0 12px 6px}
 @media(max-width:1100px){main{grid-template-columns:1fr} .server,.run,.setup,.score,.recent,.full{grid-column:1/-1} .setup{grid-row:auto} .sep{display:none}}
 details.fold>summary{font-size:13px;letter-spacing:.06em;text-transform:uppercase;color:#9aa3b2;margin:0;cursor:pointer} details.fold[open]>summary{margin-bottom:10px}
 small{color:#8b93a1} select{background:#101216;color:#e6e6e6;border:1px solid #3a3f4a;border-radius:6px;padding:5px}
 #cmp td.diff{background:#3a3016} #cmp th{text-align:left} #cmp td:first-child{color:#9aa3b2} #cmp td{text-align:left;vertical-align:top}
</style></head><body>
<header><h1>RL Run Control &middot; <span id="dgname">…</span></h1><span id="srv" class="pill">connecting…</span><span id="clock"></span>
 <div class="verbar"><span id="vpanel" class="vtag"></span><span id="vserver" class="vtag"></span><span id="vwarn" class="vtag warn" style="display:none"></span></div></header>
<main>
 <section class="server"><details class="fold" open><summary>Server</summary>
  <button class="green" id="sv_toggle" title="Starts the server when it is down, stops it when it is up">Start server</button>
  <button class="orange" id="sv_restart">Restart server</button><button class="purple" id="sv_build">Build new server</button>
  <small id="svmsg"></small>
  <div style="margin-top:6px"><small>Stop and restart wait up to 90 s so the world saves. After a build finishes, press Restart to load it. Building takes 30-50 min and the server keeps running meanwhile.</small></div></details></section>
 <section class="run"><h2>Run now</h2>
  <div class="row"><button class="green" id="runbtn" title="Start a run, or stop the one in progress">Start run</button>  <button class="teal" id="dcfree" title="One switch. On: new runs never switch Dungeon Clear on (bots use their normal behaviour; the learner scripts drive the tank). Off: new runs use Dungeon Clear again. Press to flip.">No DC: off</button> <span class="sep"></span> <b>Auto-run:</b> Runs: <input id="n" type="number" min="1" max="50" value="1"> <button class="green" id="auto" title="Start auto-run: builds the party, runs the dungeon and repeats. While it runs this button stops it.">Start auto-run</button></div>
  <div style="margin:2px 0 8px"><small>Builds the party if needed, enters the dungeon, starts the run, waits for the grade, then repeats.</small></div>
  <pre id="run"></pre><div id="reply" style="margin-top:8px"><small></small></div>
  <pre id="alog" style="margin-top:10px"></pre></section>
 <section class="setup"><h2>Party and setup</h2>
  <button class="blue" data-c="party_up">Build party</button><button class="pink" data-c="party_enter">Enter dungeon</button>
  <button class="purple" data-c="party_summon">Summon party</button><button class="teal" data-c="party_leave">Back to staging</button><button class="orange" data-c="party_down">Disband party</button>
  <pre id="party"></pre><div id="ploc" style="margin-top:8px;font-size:14px"></div>
  <div style="margin-top:14px">
  Dungeon: <select id="dgsel"></select> Level: <input id="lvl" type="number" min="1" max="85" placeholder="auto">
  <button class="blue" id="apply">Apply</button><small id="setupmsg">Leave the level empty for the dungeon's own level. Applying disbands the party; use "Build party" afterwards (auto-run does it for you).</small>
  <button class="teal" id="reload">Reload dungeon list</button>
  <div style="margin-top:8px">Speed: <input id="spd" type="number" min="1" max="20" step="0.5" value="1" style="width:70px"> &times; real time
  <button class="purple" id="setspd">Set speed</button><small id="spdmsg">Keep at 1 for training: above 1 the bots get weaker (cooldowns run in real time), see the speed test notes. Not changeable during a run. Resets to 1 when the server restarts. Anyone logged in on the server will see everything fast.</small></div>
  <div style="margin-top:8px"><small id="load"></small></div>
  </div></section>
 <section class="full"><h2>Live map (top-down)</h2>
  Run: <select id="mrun"></select>
  Heat map: <select id="mheat"><option value="all">all runs since reset</option><option value="one">this run only</option><option value="off">off</option></select> <button class="orange sm" id="heatreset" title="Clear the heat map and start counting again from the next run. Old runs and traces are kept.">Reset heat map</button> <small id="heatinfo"></small>
  Show: <select id="mkind"><option value="all">time spent</option><option value="still">standing still (not fighting)</option><option value="fight">time fighting (any bot in combat)</option></select>
  <label><input type="checkbox" id="mfloor" checked> floor plan</label> <label><input type="checkbox" id="mwalk"> only where the bots have walked</label> <label><input type="checkbox" id="mtrail" checked> paths</label> <label><input type="checkbox" id="mmobs" checked> mobs</label>
  <small id="mstat"></small>
  <div style="margin-top:8px">
   <button class="blue sm" id="zin" title="Zoom in">+ Zoom in</button><button class="blue sm" id="zout" title="Zoom out">&minus; Zoom out</button>
   <button class="teal sm" id="zfit" title="Show the whole dungeon">Fit all</button><button class="teal sm" id="zparty" title="Zoom close to the party">Zoom to party</button>
   <label style="margin-left:10px"><input type="checkbox" id="mauto"> auto-center on the party</label>
   <label style="margin-left:10px"><input type="checkbox" id="mclip" checked> hide stray points far outside the dungeon</label>
   <label style="margin-left:10px">Floors <select id="mfloors"><option value="auto" selected>side by side (automatic)</option><option value="off">one map</option><option value="2">2 floors</option><option value="3">3 floors</option><option value="4">4 floors</option><option value="5">5 floors</option><option value="6">6 floors</option></select></label>
   <label style="margin-left:10px">Height <input type="number" id="mzlo" style="width:70px" placeholder="from"> to <input type="number" id="mzhi" style="width:70px" placeholder="to"></label> <button class="teal sm" id="zclear" title="Show every height again">All heights</button> <small>Click a floor's title bar to minimise or open it. Floors with no bots are minimised on their own. Shows only that height range, as one map (the side-by-side floors are off while a range is set). Floor plan, paths, bots, mobs and heat all follow it.</small>
   <small id="mzoom" style="margin-left:10px"></small> <small>Mouse wheel zooms, drag moves the view (turns auto-center off).</small></div>
  <canvas id="map" width="2000" height="1000" style="display:block;margin-top:8px;background:#0e1013;border-radius:8px;width:100%;cursor:grab"></canvas>
  <div id="bestbox" style="margin-top:10px;padding:8px 12px;border:1px solid #3a4a64;border-radius:8px"></div>
  <div id="mcur" style="margin-top:10px;font-size:15px"></div>
  <div id="mstates" style="margin-top:6px"></div>
  <small>North is up. The floor plan is the walkable area from the server's own navigation data (lighter = higher up; the bright lines are walls and edges). Heat runs blue (a little time) to red (a lot). Coloured lines are the five bots (blue tank, green priest, cyan mage, yellow rogue, orange other). Red rings are bosses; grey dots are mobs killed. Levels above and below each other overlap on this flat view.</small></section>
 <section class="score"><h2>Score over time</h2>
  <div style="margin-bottom:8px">Map: <select id="chartmap" title="only runs of one map are drawn together"></select> Show:
   <select id="metric"><option value="score">Score (0-100)</option><option value="seconds">Time (s)</option><option value="trash">Trash cleared (%)</option><option value="bosses">Bosses killed</option><option value="deaths">Deaths</option></select>
   <label style="margin-left:12px"><input type="checkbox" id="onlyfull"> only runs that ended "complete"</label>
   <label style="margin-left:12px"><input type="checkbox" id="chartfit" checked> zoom the up/down scale to the data</label>
   <select id="chartlast" title="how many of the newest runs to draw"><option value="0">all runs</option><option value="50">newest 50</option><option value="20">newest 20</option><option value="10">newest 10</option></select>
   <button class="orange" id="chartreset" title="Starts the chart again from the next run; press again to show every run">Reset chart</button>
   <small id="chartinfo" style="margin-left:12px"></small></div>
  <svg id="chart" viewBox="0 0 1100 260" style="width:100%;height:260px;background:#101216;border-radius:7px"></svg></section>
 <section class="recent"><h2>Recent results (newest first)</h2>
  <div style="overflow-x:auto"><table><thead><tr><th>Ended (UTC)</th><th>End</th><th>Score</th><th>Bosses</th><th>Trash</th><th>Deaths</th><th>Time (s)</th><th>Speed</th><th>Tuning</th></tr></thead><tbody id="runs"></tbody></table></div></section>
 <section class="full"><details class="fold"><summary id="tunesum">Tuning (Dungeon Clear settings for the next runs)</summary>
  <div style="display:flex;gap:18px;flex-wrap:wrap;align-items:end">
   <label>Loot minimum quality<br><select id="t_LootMinQuality"><option value="">default (loot everything)</option><option value="1">1 common and better</option><option value="2">2 uncommon (green) and better</option><option value="3">3 rare and better</option><option value="4">4 epic only</option><option value="6">6 no looting at all</option></select></label>
   <label>Loot only upgrades<br><select id="t_LootUpgradesOnly"><option value="">default (off)</option><option value="1">on: only items that upgrade that bot</option></select></label>
   <label>Rest until health %<br><input id="t_RestHealthPct" type="number" min="0" max="100" placeholder="default"></label>
   <label>Rest until mana %<br><input id="t_RestManaPct" type="number" min="0" max="100" placeholder="default"></label>
   <label>Smart rest<br><select id="t_SmartRest"><option value="">default (off)</option><option value="1">on: rest rarely, to full</option></select></label>
   <label>Rest trigger health %<br><input id="t_SmartRestHealthPct" type="number" min="0" max="100" placeholder="50"></label>
   <label>Rest trigger DPS mana %<br><input id="t_SmartRestDpsManaPct" type="number" min="0" max="100" placeholder="10"></label>
   <label>Rest trigger healer mana %<br><input id="t_SmartRestHealerManaPct" type="number" min="0" max="100" placeholder="40"></label>
   <label>Max party spread (yd)<br><input id="t_PartyMaxSpread" type="number" min="10" max="120" placeholder="25"></label>
  </div>
  <div style="margin-top:10px"><button class="blue" id="tapply">Apply tuning</button><button class="orange" id="treset">Back to defaults</button>
   <small id="tmsg">Blank means Dungeon Clear's own default. Changes apply from the next run on and stay until you change them; each run records the settings it used. Cannot change during a run.</small></div>
  <div style="margin-top:4px"><small id="tcur"></small></div></details></section>
 <section class="full"><details class="fold"><summary>Compare two runs</summary>
  <div style="margin-bottom:8px">Run A: <select id="cmpA"></select> &nbsp; Run B: <select id="cmpB"></select>
   <small style="margin-left:12px">Starts as latest run (A) against the best-scoring earlier run (B). Differences are highlighted.</small></div>
  <table id="cmp"></table></details></section>
 <section class="full"><details class="fold"><summary>What the bots are learning</summary>
  <div id="learnbox"><small>Loading the learner's results...</small></div></details></section>
</main>
 <!-- pop-up and tooltip: kept at page level so folding a section can never hide them -->
<div id="pop"><div class="card" id="popcard"></div></div>
<div id="tip" style="position:fixed;display:none;pointer-events:none;z-index:50;background:#0b0d11;border:1px solid #5a6a85;border-radius:6px;padding:6px 9px;font-size:12.5px;line-height:1.45;max-width:320px;box-shadow:0 4px 14px rgba(0,0,0,.6)"></div>
<script>
const $=id=>document.getElementById(id);
let DCFREE=false,RUNACTIVE=false,AUTORUN=false,SVUP=false;
async function post(u,b){const r=await fetch(u,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b||{})});return r.json();}
document.querySelectorAll('button[data-c]').forEach(b=>b.onclick=async()=>{
  b.disabled=true;const j=await post('/api/cmd',{name:b.dataset.c});b.disabled=false;
  $('reply').firstChild.textContent=j.output||j.error||'';refresh();});
$('runbtn').onclick=async()=>{const b=$('runbtn');b.disabled=true;const j=await post('/api/cmd',{name:RUNACTIVE?'run_stop':'run_start'});b.disabled=false;
  $('reply').firstChild.textContent=j.output||j.error||'';refresh();};
$('dcfree').onclick=async()=>{const b=$('dcfree');b.disabled=true;const j=await post('/api/cmd',{name:DCFREE?'dcfree_off':'dcfree_on'});b.disabled=false;
  $('reply').firstChild.textContent=j.output||j.error||'';refresh();};
$('auto').onclick=async()=>{if(AUTORUN){await post('/api/auto_stop');}else{const j=await post('/api/auto',{n:parseInt($('n').value)||1});if(j.error)alert(j.error);}refresh();};
$('sv_toggle').onclick=async()=>{const a=SVUP?'stop':'start';
  if(a==='stop'&&!confirm('Stop the training world server?'))return;
  const j=await post('/api/server',{action:a});if(j.error)alert(j.error);refresh();};
for(const a of ['restart','build'])$('sv_'+a).onclick=async()=>{
  if((a==='stop'||a==='restart')&&!confirm((a==='stop'?'Stop':'Restart')+' the training world server?'))return;
  if(a==='build'&&!confirm('Start a server build? It takes 30-50 minutes.'))return;
  const j=await post('/api/server',{action:a});if(j.error)alert(j.error);refresh();};
function setBtn(id,{off=false,work=false,text=null}={}){const b=typeof id==='string'?$(id):id;if(!b)return;if(b.dataset.t===undefined)b.dataset.t=b.textContent;
  b.disabled=!!off&&!work;b.classList.toggle('working',!!work);b.textContent=work&&text?text:b.dataset.t;}
function drawServer(s){const c=s.server_ctl||{};
  const b=c.build==='running'?' | BUILD RUNNING: '+(c.build_tail||''):c.build==='ok'?' | Build finished OK. Press Restart to load it.':c.build==='failed'?' | BUILD FAILED, see E:\\wow-rl\\build.log':'';
  $('svmsg').textContent='Container: '+(c.container||'?')+(c.job?' | '+c.job+'...':'')+(c.msg?' | '+c.msg:'')+b;
  const known=['running','exited','created','paused','not created','restarting','dead'].includes(c.container),up=c.container==='running',busy=!!c.job||c.build==='running';
  SVUP=up;const tg=$('sv_toggle'),tj=c.job==='start'||c.job==='stop';setBtn(tg,{off:busy,work:tj,text:c.job==='stop'?'Stopping...':'Starting...'});
  if(!tj)tg.textContent=up?'Stop server':'Start server';tg.className=up?'red':'green';tg.disabled=busy;
  setBtn('sv_restart',{off:busy||(known&&!up),work:c.job==='restart',text:'Restarting...'});
  setBtn('sv_build',{off:false,work:c.build==='running',text:'Building...'});}
function drawButtons(s){
  const on=s.server==='online';LASTON=on;
  const bld=!!(s.server_ctl&&s.server_ctl.build==='running');BUILDING=bld;
  const au=s.auto&&s.auto.running,runActive=on&&s.run&&!s.run.startsWith('No active run');
  RUNACTIVE=!!runActive;drawAuto(!!au,s.auto?s.auto.current:0,s.auto?s.auto.total:0,s.auto?s.auto.done:0);
  setBtn('apply',{off:!on||au||runActive||bld});setBtn('tapply',{off:!on||runActive||bld});setBtn('treset',{off:!on||runActive||bld});setBtn('reload',{off:!on||au||runActive||bld});setBtn('setspd',{off:!on||runActive||bld});
  document.querySelectorAll('button[data-c]').forEach(b=>{const k=b.dataset.c;
    setBtn(b,{off:!on||au||runActive||bld});});
  const rb=$('runbtn');setBtn(rb,{off:runActive?(!on||bld):(!on||au||bld)});rb.textContent=runActive?'Stop run':'Start run';rb.className=runActive?'red':'green';
  DCFREE=!!(s.run&&s.run.includes('Dungeon Clear off for new runs: ON'));
  $('tunesum').textContent='Tuning (Dungeon Clear settings for the next runs)'+(DCFREE?' - not used while No DC is on':'');$('tunesum').style.opacity=DCFREE?0.5:1;
  setBtn('dcfree',{off:!on||au||runActive||bld});const dcb=$('dcfree');dcb.textContent=DCFREE?'No DC: on':'No DC: off';dcb.className=DCFREE?'purple':'teal';}
function drawAuto(running,cur,total,done){const b=$('auto');AUTORUN=!!running;
  setBtn(b,{off:running?BUILDING:(LASTON===false||BUILDING||RUNACTIVE)});
  b.textContent=running?'Stop auto-run (run '+Math.max(1,cur)+' of '+total+', '+done+' finished)':'Start auto-run';b.className=running?'red':'green';}
function drawVersions(s){const v=s.versions||{};
  $('vpanel').textContent='Panel v'+(v.panel||'?');
  const on=s.server==='online';
  $('vserver').textContent=on?('Server module v'+(v.running||'?')+' (running)'):'Server module: server offline';
  const w=$('vwarn');let t='';
  if(v.panel&&v.panel!=='__PANEL_VERSION__'&&v.panel!==PAGEVER)t='This page is old (v'+PAGEVER+'): press Ctrl+F5.';
  else if(v.running&&v.source&&v.running!==v.source){
    if(v.build_ok===false&&v.build_newer)t='Source is v'+v.source+' but the last build FAILED (server runs v'+v.running+').';
    else if(v.build_ok&&v.build_newer)t='v'+v.source+' is built but not loaded: press Restart server (running v'+v.running+').';
    else t='Source is v'+v.source+', server runs v'+v.running+': press Build new server, then Restart.';}
  w.textContent=t;w.style.display=t?'':'none';}
const PAGEVER='__PANEL_VERSION__';
const TKEYS=['LootMinQuality','LootUpgradesOnly','RestHealthPct','RestManaPct','SmartRest','SmartRestHealthPct','SmartRestDpsManaPct','SmartRestHealerManaPct','PartyMaxSpread'];
let TUNEFILLED=false;
$('tapply').onclick=async()=>{const v={};for(const k of TKEYS)v[k]=$('t_'+k).value;const j=await post('/api/tune',{values:v});$('tmsg').textContent=j.error||'Applied. '+(j.output||'').replace(/\n/g,' ');if(!j.error)TUNEFILLED=false;refresh();};
$('treset').onclick=async()=>{for(const k of TKEYS)$('t_'+k).value='';const j=await post('/api/tune',{values:{}});$('tmsg').textContent=j.error||'Back to Dungeon Clear defaults.';TUNEFILLED=false;refresh();};
function drawTune(s){const t=s.tune||{},ks=Object.keys(t);
  $('tcur').textContent='Set on the server for the next run: '+(ks.length?ks.map(k=>k+' = '+t[k]).join(', '):'nothing (Dungeon Clear defaults)');
  if(!TUNEFILLED&&s.server==='online'){for(const k of TKEYS)$('t_'+k).value=t[k]!==undefined?String(t[k]):'';TUNEFILLED=true;}}
$('reload').onclick=async()=>{const j=await post('/api/setup',{dungeon:'reload',level:''});$('setupmsg').textContent=j.error||j.output||'';SETUPFILLED=false;refresh();};
$('setspd').onclick=async()=>{const j=await post('/api/speed',{x:$('spd').value});$('spdmsg').textContent=j.error||j.output||'';refresh();};
// ---- live map ----
let NAV=null,NAVMAP=0;
let STATEKEY='',LASTSEQ=0,MAPRUN='',MAPSAMPLES=[],MAPHEADER=null,MAPRESULT=null,HEAT=null,HEATKEY='',MAPTRACES='',MAPBUSY=false;
const CLSCOL={1:'#4aa3ff',5:'#7be07b',8:'#4de0e0',4:'#ffe14d'};
function mx(y){return -y;} function my(x){return -x;}   // north up, west left
async function mapRefresh(){
  if(MAPBUSY)return;MAPBUSY=true;
  try{
    const tl=(await (await fetch('/api/traces')).json()).traces||[];
    const sig=tl.map(t=>t.run_id).join(',');
    if(sig!==MAPTRACES){MAPTRACES=sig;const cur=$('mrun').value;
      $('mrun').innerHTML='<option value="latest">latest</option>'+tl.map(t=>`<option value="${t.run_id}">${t.run_id} (${t.dungeon_key})</option>`).join('');$('mrun').value=cur||'latest';}
    const want=$('mrun').value||'latest';
    const same=(want==='latest'||String(want)===String(MAPRUN));
    let j=await (await fetch('/api/map?run='+want+'&from='+(same?MAPSAMPLES.length:0))).json();
    if(!j.run_id){MAPSAMPLES=[];MAPHEADER=null;MAPRESULT=null;drawMap();$('mstat').textContent=' no trace yet';return;}
    if(String(j.run_id)!==String(MAPRUN)){MAPRUN=j.run_id;MAPSAMPLES=[];if(j.from!==0)j=await (await fetch('/api/map?run='+MAPRUN+'&from=0')).json();}
    MAPSAMPLES=(j.from===0)?j.samples:MAPSAMPLES.concat(j.samples);MAPHEADER=j.header;MAPRESULT=j.result;
    if(MAPHEADER&&MAPHEADER.map&&MAPHEADER.map!==NAVMAP){NAVMAP=MAPHEADER.map;NAV=null;loadNames();try{NAV=await (await fetch('/api/navmap?map='+NAVMAP)).json();}catch(e){}}
    const hm=$('mheat').value,key=MAPHEADER?MAPHEADER.dungeon_key:'';
    if(hm!=='off'&&key){const hk=key+'|'+hm+'|'+$('mkind').value+'|'+(hm==='one'?MAPRUN:'')+'|'+(MAPRESULT?'f':MAPSAMPLES.length>>5);
      if(hk!==HEATKEY){HEATKEY=hk;HEAT=await (await fetch('/api/heat?dungeon='+key+'&kind='+$('mkind').value+'&run='+(hm==='one'?MAPRUN:'all'))).json();
        const hi=$('heatinfo');if(hi)hi.textContent=hm==='one'?'':(HEAT&&HEAT.since?'counting runs since '+HEAT.since+' ('+HEAT.runs+' run'+(HEAT.runs===1?'':'s')+')':'counting all runs ('+(HEAT?HEAT.runs:0)+')');
        }}
    else HEAT=null;
    if(key){const sk=key+'|'+MAPRUN+'|'+(MAPRESULT?'f':MAPSAMPLES.length>>5)+'|'+HIST.length+'|'+LASTSEQ;
      if(sk!==STATEKEY){STATEKEY=sk;drawStates(await (await fetch('/api/statesmulti?dungeon='+key+'&run='+MAPRUN)).json());}}
    drawMap();
  }catch(e){}finally{MAPBUSY=false;}
}
function drawBest(){
  const el=$('bestbox');if(!el)return;
  const last=HIST.length?HIST[HIST.length-1]:null,key=last?last.dungeon_key:null;
  const pool=HIST.filter(r=>r.dungeon_key===key&&(r.run_id||0)>BESTAFTER&&(r.seconds>=60||r.score>0));
  let h='<b>Best result</b> <small>'+(last?esc(last.dungeon||''):'')+(BESTSET?' &middot; counting runs since '+esc(BESTSET):' &middot; counting all runs')+'</small> <button class="orange sm" id="bestreset" style="float:right" title="Forget the current best and start counting again from the next run. Old runs stay in the history and charts.">Reset best</button>';
  if(!pool.length){h+='<div style="margin-top:6px;color:#9fb0c8">No finished run counted yet.</div>';el.innerHTML=h;wireBest();return;}
  let b=pool[0];for(const r of pool)if((r.score||0)>(b.score||0))b=r;
  const avg=pool.reduce((a,r)=>a+(r.score||0),0)/pool.length;
  const tn=Object.keys(b.tuning||{}).length?Object.entries(b.tuning).map(([k,v])=>k+'='+v).join(', '):'defaults';
  h+='<div style="margin-top:6px;font-size:15px">Score <b style="color:#7be07b">'+(b.score||0).toFixed(1)+'</b> in '+fmtT(b.seconds)+' &middot; '+b.bosses_killed+'/'+b.bosses_total+' bosses &middot; '+b.trash_killed+'/'+b.trash_total+' trash &middot; '+b.deaths+' deaths</div>'
   +'<div style="margin-top:3px;color:#9fb0c8;font-size:12.5px">'+esc((b.ended_utc||'').replace('T',' ').replace('Z',' UTC'))+' &middot; server '+esc(String(b.version||'').split(' ')[0])+' &middot; speed '+(b.speed||1)+'x &middot; tuning: '+esc(tn)+'<br>'+pool.length+' run'+(pool.length===1?'':'s')+' counted, average score '+avg.toFixed(1)+'</div>';
  el.innerHTML=h;wireBest();
}
function wireBest(){const b=$('bestreset');if(b)b.onclick=async()=>{if(!confirm('Reset the best result? Old runs stay in the history and charts; they just stop counting as best.'))return;const j=await post('/api/best_reset',{});if(j.error){alert(j.error);return;}lastHistLen=-1;STATEKEY='';refresh();};}
function drawStates(M){
  const el=$('mstates');if(!M||!M.cols||!M.cols.some(c=>c.runs)){el.innerHTML='<small>No Dungeon Clear state recorded in these runs yet (needs server 0.7.0 or later).</small>';return;}
  const col={moving:'#4aa3ff',fighting_trash:'#ff7b7b',fighting_boss:'#ff4d4d',looting:'#e0c15a',resting:'#7be07b',idle:'#999',pulling:'#c58aff',stalled:'#ff9d3d'};
  const cols=M.cols.filter(c=>c.key==='seq'||c.key==='last10'||STMORE).map(c=>({...c,map:Object.fromEntries(c.states)})),tot={};
  cols.forEach(c=>c.states.forEach(([k,v])=>tot[k]=(tot[k]||0)+v));
  const keys=Object.keys(tot).sort((a,b)=>tot[b]-tot[a]);
  const cell=(c,k)=>{if(!c.runs)return '<span style="color:#667">-</span>';const v=c.map[k]||0,pc=c.total?v/c.total*100:0;
    return `<div style="display:flex;align-items:center;gap:6px"><span style="display:inline-block;height:9px;width:${Math.max(2,pc*1.1)}px;background:${col[k]||'#6b7a90'};border-radius:3px"></span><span>${Math.round(v)} s (${Math.round(pc)}%)</span></div>`;};
  let h='<small>Dungeon Clear time by state</small> <label style="margin-left:10px;font-size:12.5px"><input type="checkbox" id="stmore"'+(STMORE?' checked':'')+'> also show current run, best run and all runs</label><table class="stt"><thead><tr><th></th>'+cols.map(c=>`<th><b>${esc(c.title)}</b><br><small>${esc(c.sub)}</small></th>`).join('')+'</tr></thead><tbody>';
  for(const k of keys)h+=`<tr><td><span class="srow" data-st="${k}">${k}</span></td>`+cols.map(c=>'<td>'+cell(c,k)+'</td>').join('')+'</tr>';
  h+='<tr><td><small>total</small></td>'+cols.map(c=>'<td><small>'+(c.runs?Math.round(c.total)+' s':'-')+'</small></td>').join('')+'</tr></tbody></table>';
  const dets=cols.filter(c=>c.details&&c.details.length);
  if(dets.length)h+='<details style="margin-top:6px"><summary><small>most common waits (not moving or fighting)</small></summary>'+dets.map(c=>'<div style="font-size:12.5px;color:#aab;margin-top:4px"><b>'+esc(c.title)+'</b><br>'+c.details.map(([k,v])=>`${Math.round(v)} s &nbsp; ${esc(k)}`).join('<br>')+'</div>').join('')+'</details>';
  el.innerHTML=h;const sm=$('stmore');if(sm)sm.onchange=()=>{STMORE=sm.checked;try{localStorage.setItem('rl_stmore',STMORE?'1':'0');}catch(e){}STATEKEY='';refresh();};showCurrent(MAPSAMPLES[MAPSAMPLES.length-1]);
}
let TX=null,TY=null,TIN=null,MOBDRAWN=[];
const STCOL={moving:'#4aa3ff',fighting_trash:'#ff7b7b',fighting_boss:'#ff4d4d',looting:'#e0c15a',resting:'#7be07b',idle:'#999',pulling:'#c58aff',stalled:'#ff9d3d'};
function showLocation(last){
  const el=$('ploc');if(!last||!last.bots.length){el.innerHTML='';return;}
  const ok=last.bots.filter(b=>b[6]),bs=ok.length?ok:last.bots,tank=last.bots[0];
  let h='<b>Tank is in:</b> '+esc(tank[9]||(MAPHEADER?'the dungeon':'?'));
  const bosses={};for(const s of MAPSAMPLES)for(const m of s.mobs)if(m[4])bosses[m[0]]=m;
  let nb=null,nd=1e9;for(const k in bosses){const m=bosses[k],d=Math.hypot(m[2]-tank[2],m[3]-tank[3]);if(d<nd){nd=d;nb=m;}}
  if(nb)h+='<br>nearest boss seen: '+esc(NAMES[nb[0]]||'a boss')+', '+Math.round(nd)+' yd away';
  let sp=0;for(const b of bs)sp=Math.max(sp,Math.hypot(b[2]-tank[2],b[3]-tank[3]));
  h+='<br>party spread: '+Math.round(sp)+' yd from the tank (farthest bot)';
  h+='<br><small>'+(MAPRESULT?'position at the end of the last run':'live position')+'</small>';
  el.innerHTML=h;}
function showCurrent(last){
  showLocation(last);
  const el=$('mcur');if(!last||!last.dc||!last.dc[0]){el.innerHTML='';return;}
  const st=last.dc[0],col=STCOL[st]||'#9fb0c8';
  el.innerHTML='Current state: <b style="color:'+col+'">'+esc(st)+'</b>'+(last.dc[1]?' <small>('+esc(last.dc[1])+')</small>':'')+' <small>at '+Math.round(last.t/1000)+' s'+(MAPRESULT?', end of run':'')+'</small>';
  document.querySelectorAll('.srow').forEach(r=>{const on=r.dataset.st===st;r.style.fontWeight=on?'700':'400';r.style.color=on?col:'';r.textContent=r.dataset.st+(on?'  \u25C0 now':'');});}
let VIEWS={},OPENOV={},MCLIPPED=0,NAVB=null;
function viewOf(k){return VIEWS[k]||(VIEWS[k]={mode:'fit',cx:0,cy:0,s:1});}
function refit(){if(!$('mauto').checked)for(const k in VIEWS)VIEWS[k].mode='fit';}
function navBounds(){if(NAVB&&NAVB.map===NAVMAP)return NAVB;if(!NAV||!NAV.polys.length)return null;
  let a=1e9,b=-1e9,c2=1e9,d=-1e9;for(const p of NAV.polys){const q=p[1];for(let i=0;i<q.length;i+=2){a=Math.min(a,q[i]);b=Math.max(b,q[i]);c2=Math.min(c2,q[i+1]);d=Math.max(d,q[i+1]);}}
  return NAVB={map:NAVMAP,x0:a,x1:b,y0:c2,y1:d};}
function medianOf(a){a=a.slice().sort((p,q)=>p-q);return a.length?a[a.length>>1]:0;}
// A point counts as "in the dungeon" if it is within 60 yd of the floor plan; without a floor plan, within 300 yd of the median bot position.
function makeInMap(){
  if(!$('mclip').checked)return()=>true;
  const nb=navBounds();if(nb){const m=60;return(x,y)=>x>=nb.x0-m&&x<=nb.x1+m&&y>=nb.y0-m&&y<=nb.y1+m;}
  const xs=[],ys=[];for(const s of MAPSAMPLES)for(const b of s.bots){xs.push(b[2]);ys.push(b[3]);}
  const mxx=medianOf(xs),myy=medianOf(ys);return(x,y)=>Math.hypot(x-mxx,y-myy)<=300;}
function zoomBy(f){for(const k in VIEWS){const V=VIEWS[k];V.mode='manual';V.s=Math.max(0.3,Math.min(60,V.s*f));}drawMap();}
let NAVLAYERS={},NAVLK=[],PANELS=[],FLOORS=null;const PHDR=34;
let ZB=[-1e9,1e9];
function navShow(n,p,wo,zb){
  // area 2 (the flat lava/water surface) is never drawn; area 3 (a lava pool bed) only where a bot has stood
  // with some walking recorded, only floor that joins where the bots have been is shown (the server's file also holds
  // flat ground far away that belongs to no dungeon); with none recorded yet, everything is shown
  zb=zb||ZB;
  if(p[0]<zb[0]||p[0]>zb[1])return false;
  const ar=p[2];if(ar===2)return false;if(wo||ar===3)return NAV.wset.has(n);if(NAV.rset.size&&!NAV.rset.has(n))return false;return true;}
function navWalkOnly(){
  // with the box ticked, only polygons a bot has stood in are shown (and nothing at all until some run has been recorded)
  if(!NAV)return false;if(!NAV.wset){NAV.wset=new Set(NAV.walked||[]);NAV.rset=new Set(NAV.reach||[]);}
  return $('mwalk').checked&&NAV.wset.size>0;}
function navLayer(P){
  // Painted into a hidden picture first (one per panel). Floor pixels that touch an empty pixel become the wall line, so the line
  // follows the outer edge of the floor, never the seams between polygons, and keeps the same thickness (about 3 pixels, the canvas
  // is shown at half size) at any zoom.
  const wo=navWalkOnly(),w=Math.round(P.w),h=Math.round(P.h),zb=P.zb;
  const key=[NAVMAP,wo,zb[0],zb[1],w,h,(P.cy-P.y).toFixed(1),P.V.s.toFixed(4),P.V.cx.toFixed(2),P.V.cy.toFixed(2)].join('|');
  if(NAVLAYERS[key])return NAVLAYERS[key];
  const X=y=>P.X(y)-P.x,Y=x=>P.Y(x)-P.y;
  const m=document.createElement('canvas');m.width=w;m.height=h;const g=m.getContext('2d');
  g.clearRect(0,0,w,h);g.fillStyle='#fff';g.strokeStyle='#fff';g.lineWidth=1.2;g.lineJoin='round';
  for(let n=0;n<NAV.polys.length;n++){const p=NAV.polys[n];if(!navShow(n,p,wo,zb))continue;const a=p[1];g.beginPath();g.moveTo(X(a[1]),Y(a[0]));for(let i=2;i<a.length;i+=2)g.lineTo(X(a[i+1]),Y(a[i]));g.closePath();g.fill();g.stroke();}
  const d=g.getImageData(0,0,w,h).data,sol=new Uint8Array(w*h);for(let i=0;i<w*h;i++)sol[i]=d[4*i+3]>110?1:0;
  const out=g.createImageData(w,h),o=out.data;
  for(let y=0;y<h;y++)for(let x=0;x<w;x++){const i=y*w+x,k=4*i;
    if(sol[i]){
      const edge=x>2&&x<w-3&&y>2&&y<h-3&&(!sol[i-1]||!sol[i+1]||!sol[i-w]||!sol[i+w]||!sol[i-w-1]||!sol[i-w+1]||!sol[i+w-1]||!sol[i+w+1]||!sol[i-2]||!sol[i+2]||!sol[i-2*w]||!sol[i+2*w]||!sol[i-3]||!sol[i+3]||!sol[i-3*w]||!sol[i+3*w]);
      if(edge){o[k]=215;o[k+1]=225;o[k+2]=242;}else{o[k]=62;o[k+1]=74;o[k+2]=92;}o[k+3]=255;}
  }
  g.clearRect(0,0,w,h);g.putImageData(out,0,0);
  NAVLAYERS[key]=m;NAVLK.push(key);if(NAVLK.length>10)delete NAVLAYERS[NAVLK.shift()];return m;
}
function zin(z,zb){return z===undefined||z===null||(z>=zb[0]&&z<=zb[1]);}
function polyArea(a){let s=0;const n=a.length;for(let i=0;i<n;i+=2){const j=(i+2)%n;s+=a[i]*a[j+1]-a[j]*a[i+1];}return Math.abs(s)/2;}
// Splits the dungeon into floors: the heights of the floor plan (each polygon counts by its area; with no floor plan, the heights where
// the bots stood) are put in 2 yd steps, smoothed, and cut at the deepest dips between the big humps. Returns null for one map.
function floorBands(){
  const want=$('mfloors').value;
  if(want==='off'||ZB[0]>-1e8||ZB[1]<1e8)return null;
  const wo=navWalkOnly(),useNav=!!(NAV&&NAV.polys.length&&$('mfloor').checked);
  const key=[NAVMAP,wo,want,useNav?1:0,MAPRUN,useNav?0:Math.floor(MAPSAMPLES.length/40)].join('|');
  if(FLOORS&&FLOORS.key===key)return FLOORS.bands;
  const ent=[];
  if(useNav){if(!NAV.area)NAV.area=NAV.polys.map(p=>polyArea(p[1]));
    NAV.polys.forEach((p,n)=>{if(navShow(n,p,wo,[-1e9,1e9]))ent.push([p[0],NAV.area[n]]);});}
  else for(const s of MAPSAMPLES)for(const b of s.bots)ent.push([b[4],1]);
  let bands=null;
  if(ent.length>3){
    let zmin=1e9,zmax=-1e9,tot=0;for(const e of ent){zmin=Math.min(zmin,e[0]);zmax=Math.max(zmax,e[0]);tot+=e[1];}
    const BIN=Math.max(2,(zmax-zmin)/300),nb=Math.floor((zmax-zmin)/BIN)+1;
    if(nb>=3){
      const h=new Float64Array(nb);for(const e of ent)h[Math.floor((e[0]-zmin)/BIN)]+=e[1];
      let s=h;for(let r=0;r<2;r++){const t=new Float64Array(nb);for(let i=0;i<nb;i++)t[i]=((s[i-1]||0)+2*s[i]+(s[i+1]||0))/4;s=t;}
      const pk=[];for(let i=0;i<nb;i++){const l=i>0?s[i-1]:-1,r=i<nb-1?s[i+1]:-1;if(s[i]>0&&s[i]>=l&&s[i]>r)pk.push(i);}
      const P=pk.map(i=>s[i]),S=[];
      for(let k=0;k+1<pk.length;k++){let bi=pk[k],bv=1e30,i2=pk[k];for(let i=pk[k];i<=pk[k+1];i++){if(s[i]<bv-1e-9){bv=s[i];bi=i;i2=i;}else if(Math.abs(s[i]-bv)<=1e-9)i2=i;}S.push(Math.round((bi+i2)/2));}
      const ratio=j=>s[S[j]]/Math.min(P[j],P[j+1]);
      const merge=j=>{P[j]=Math.max(P[j],P[j+1]);P.splice(j+1,1);S.splice(j,1);};
      const maxN=want==='auto'?6:parseInt(want);
      for(;;){if(P.length<2)break;let bj=0,br=-1;for(let j=0;j<S.length;j++){const r=ratio(j);if(r>br){br=r;bj=j;}}
        if(P.length>maxN||(want==='auto'&&br>0.5))merge(bj);else break;}
      if(want==='auto')for(;;){if(P.length<2)break;const bd=[0].concat(S,[nb]);let mk=0,mv=1e30;
        for(let k=0;k<P.length;k++){let sum=0;for(let i=bd[k];i<bd[k+1];i++)sum+=h[i];if(sum<mv){mv=sum;mk=k;}}
        if(mv>=0.03*tot)break;
        const j=mk===0?0:mk===P.length-1?mk-1:(ratio(mk-1)>ratio(mk)?mk-1:mk);merge(j);}
      if(P.length>=2){
        const edges=S.map(i=>zmin+i*BIN);bands=[];
        for(let k=0;k<=edges.length;k++)bands.push({lo:k===0?-1e9:edges[k-1],hi:k===edges.length?1e9:edges[k]-0.01,dmin:1e9,dmax:-1e9});
        for(const e of ent){let k=0;while(k<edges.length&&e[0]>=edges[k])k++;bands[k].dmin=Math.min(bands[k].dmin,e[0]);bands[k].dmax=Math.max(bands[k].dmax,e[0]);}
        bands=bands.filter(b=>b.dmin<=b.dmax);
        bands.forEach((b,i)=>{b.label='Floor '+(i+1)+' of '+bands.length+': height '+Math.round(b.dmin)+' to '+Math.round(b.dmax);b.short='Floor '+(i+1)+': '+Math.round(b.dmin)+' to '+Math.round(b.dmax);});
        if(bands.length<2)bands=null;}
    }}
  FLOORS={key,bands};return bands;
}
function bandExt(zb,inMap,wo){
  // what the map would show for this height range, in the screen frame (used to fit each floor on its own)
  let a0=1e9,a1=-1e9,b0=1e9,b1=-1e9;const e=(x,y)=>{if(!inMap(x,y))return;const a=mx(y),b=my(x);a0=Math.min(a0,a);a1=Math.max(a1,a);b0=Math.min(b0,b);b1=Math.max(b1,b);};
  if(NAV&&$('mfloor').checked)NAV.polys.forEach((p,n)=>{if(!navShow(n,p,wo,zb))return;const q=p[1];for(let i=0;i<q.length;i+=2)e(q[i],q[i+1]);});
  if(HEAT)for(const q of HEAT.cells)if(zin(q[3],zb))e(q[0]*HEAT.cell,q[1]*HEAT.cell);
  for(const s of MAPSAMPLES){for(const b of s.bots)if(zin(b[4],zb))e(b[2],b[3]);for(const m of s.mobs)if(zin(m[8],zb))e(m[2],m[3]);}
  return a0>a1?null:{x0:a0,x1:a1,y0:b0,y1:b1};}
function drawMap(){
  const c=$('map'),g=c.getContext('2d');g.clearRect(0,0,c.width,c.height);
  const last=MAPSAMPLES[MAPSAMPLES.length-1];
  const inMap=makeInMap();
  // everything that decides the view comes only from points that pass the filter
  let x0=1e9,x1=-1e9,y0=1e9,y1=-1e9;const ext=(x,y)=>{if(!inMap(x,y))return;const a=mx(y),b=my(x);x0=Math.min(x0,a);x1=Math.max(x1,a);y0=Math.min(y0,b);y1=Math.max(y1,b);};
  if(NAV&&$('mfloor').checked){const wo=navWalkOnly();NAV.polys.forEach((p,n)=>{if(!navShow(n,p,wo))return;const a=p[1];for(let i=0;i<a.length;i+=2)ext(a[i],a[i+1]);});}
  if(HEAT)for(const q of HEAT.cells)ext(q[0]*HEAT.cell,q[1]*HEAT.cell);
  for(const s of MAPSAMPLES){for(const b of s.bots)if(b[4]>=ZB[0]&&b[4]<=ZB[1])ext(b[2],b[3]);for(const m of s.mobs)ext(m[2],m[3]);}
  if(x0>x1){g.fillStyle='#667';g.font='14px sans-serif';g.fillText('No data yet. Start a run and the map fills in.',20,30);$('mzoom').textContent='';PANELS=[];return;}
  const wo=navWalkOnly(),auto=$('mauto').checked;
  const botsIn=zb=>last?last.bots.filter(b=>inMap(b[2],b[3])&&zin(b[4],zb)):[];
  // floors side by side: one panel per floor with bots in it, each with its own zoom and position; floors with no bots shrink to a
  // title strip along the bottom (click a title bar to minimise or open a floor)
  const bands=floorBands();let panels=[],nmin=0;
  if(bands&&bands.length>1){
    const items=bands.map((b,i)=>({key:'f'+i,zb:[b.lo,b.hi],label:b.label,short:b.short,bots:botsIn([b.lo,b.hi])}));
    items.forEach(it=>{const ov=OPENOV[it.key];it.open=ov===undefined?it.bots.length>0:ov;});
    if(!items.some(it=>it.open)&&!items.some(it=>OPENOV[it.key]!==undefined))items.forEach(it=>it.open=true);
    const opens=items.filter(it=>it.open),mins=items.filter(it=>!it.open);nmin=mins.length;
    const stripH=mins.length?PHDR+4:0,areaH=c.height-stripH,pad=24;
    opens.forEach(it=>{it.ext=bandExt(it.zb,inMap,wo)||{x0:-10,x1:10,y0:-10,y1:10};});
    let best=null;
    for(let cols=1;cols<=opens.length;cols++){const rows=Math.ceil(opens.length/cols),pw=c.width/cols,ph=areaH/rows;let sum=0;
      opens.forEach(it=>{sum+=Math.min((pw-2*pad)/Math.max(20,it.ext.x1-it.ext.x0),(ph-PHDR-2*pad)/Math.max(20,it.ext.y1-it.ext.y0));});
      sum*=(1-0.02*(cols*rows-opens.length));if(!best||sum>best.sum)best={cols,rows,pw,ph,sum};}
    opens.forEach((it,i)=>{const col=i%best.cols,row=Math.floor(i/best.cols),px0=col*best.pw,py0=row*best.ph;
      panels.push({key:it.key,x:px0,y:py0,w:best.pw,h:best.ph,cx:px0+best.pw/2,cy:py0+PHDR+(best.ph-PHDR)/2,zb:it.zb,label:it.label,open:true,bots:it.bots,ext:it.ext,pad});});
    mins.forEach((it,i)=>{const w=c.width/mins.length;panels.push({key:it.key,x:i*w,y:areaH+4,w,h:PHDR,min:true,open:false,short:it.short,bots:it.bots,zb:it.zb});});
  }else panels=[{key:'s',x:0,y:0,w:c.width,h:c.height,cx:c.width/2,cy:c.height/2,zb:ZB,label:null,open:true,bots:botsIn(ZB),ext:{x0,x1,y0,y1},pad:30}];
  PANELS=panels;
  for(const P of panels){if(P.min)continue;
    const V=P.V=viewOf(P.key);
    if(auto&&P.bots.length){const n=P.bots.length;if(V.mode==='fit')V.s=(P.h-(P.label?PHDR:0))/170;V.mode='manual';
      V.cx=mx(P.bots.reduce((a,b)=>a+b[3],0)/n);V.cy=my(P.bots.reduce((a,b)=>a+b[2],0)/n);}
    else if(V.mode==='fit'){const e=P.ext,pd=P.pad;V.s=Math.min((P.w-2*pd)/Math.max(20,e.x1-e.x0),(P.h-(P.label?PHDR:0)-2*pd)/Math.max(20,e.y1-e.y0));V.cx=(e.x0+e.x1)/2;V.cy=(e.y0+e.y1)/2;}}
  const P0=panels.find(p=>!p.min);
  $('mzoom').textContent='view: about '+Math.round(P0.w/P0.V.s)+' yd wide'+(auto?' (following the party)':P0.V.mode==='fit'?' (whole floor)':'')+(bands&&bands.length>1?' | '+(panels.length-nmin)+' floor(s) open, each with its own zoom'+(nmin?', '+nmin+' with no bots minimised':''):'');
  // mobs: a mob is dead once a later sample leaves it out while the tank was within 50 yards of where it stood (samples list only
  // living mobs within 60 yards of the tank). The verdict is remembered, so it does not flip back when the tank walks away.
  const MOBS=[];
  if($('mmobs').checked&&last){
    const seen={},deadSet={};
    for(const s of MAPSAMPLES){const inS={};for(const m of s.mobs){inS[m[1]]=1;if(!deadSet[m[1]])seen[m[1]]=m;}
      const tk=s.bots&&s.bots[0];
      if(tk)for(const gid in seen){if(!inS[gid]&&!deadSet[gid]&&Math.hypot(tk[2]-seen[gid][2],tk[3]-seen[gid][3])<50)deadSet[gid]=1;}}
    const alive={};for(const m of last.mobs)alive[m[1]]=1;
    for(const gid in seen){const m=seen[gid];if(!inMap(m[2],m[3]))continue;MOBS.push({m,dead:!!deadSet[gid]||(MAPRESULT&&!alive[gid])});}}
  MOBDRAWN=[];MCLIPPED=0;TIN=inMap;
  if(last)for(const b of last.bots)if(!inMap(b[2],b[3]))MCLIPPED++;
  let mxv=1;if(HEAT)for(const q of HEAT.cells)mxv=Math.max(mxv,q[2]);
  const tr={};if($('mtrail').checked)for(const s of MAPSAMPLES)for(const b of s.bots)(tr[b[0]]=tr[b[0]]||[]).push(b);
  for(const P of panels){
    if(P.min){g.fillStyle='#161b22';g.fillRect(P.x,P.y,P.w,P.h);g.strokeStyle='#2b3340';g.lineWidth=2;g.strokeRect(P.x+1,P.y+1,P.w-2,P.h-2);
      g.font='bold 20px sans-serif';g.textBaseline='middle';g.fillStyle=P.bots.length?'#8fe0a8':'#8a96a8';g.fillText('[+] '+P.short+(P.bots.length?' (bots here)':' (no bots)'),P.x+12,P.y+P.h/2);g.textBaseline='alphabetic';continue;}
    const V=P.V,sc=V.s;
    P.X=y=>P.cx+(mx(y)-V.cx)*sc;P.Y=x=>P.cy+(my(x)-V.cy)*sc;
    const X=P.X,Y=P.Y,zb=P.zb;
    g.save();g.beginPath();g.rect(P.x,P.y,P.w,P.h);g.clip();
    if(P.label){
      const here=P.bots,tankHere=here.some(b=>b[0]===0);
      g.fillStyle='#161b22';g.fillRect(P.x,P.y,P.w,PHDR);
      g.font='bold 22px sans-serif';g.textBaseline='middle';g.fillStyle='#d6e2f5';g.fillText(P.label,P.x+14,P.y+PHDR/2);
      g.font='20px sans-serif';g.textAlign='right';g.fillStyle=tankHere?'#8fe0a8':'#8a96a8';g.fillText((here.length?(tankHere?'tank here, ':'')+here.length+' bot'+(here.length>1?'s':'')+' here':'no bots here')+'   [-]',P.x+P.w-14,P.y+PHDR/2);
      g.textAlign='left';g.textBaseline='alphabetic';}
    if(NAV&&NAV.polys.length&&$('mfloor').checked)g.drawImage(navLayer(P),P.x,P.y);
    if(HEAT&&HEAT.cells.length){const lm=Math.log(1+mxv),sz=Math.max(4,HEAT.cell*sc*1.6),hf=(sz-HEAT.cell*sc)/2;
      for(const q of HEAT.cells){if(!inMap(q[0]*HEAT.cell,q[1]*HEAT.cell)||!zin(q[3],zb))continue;const t=Math.log(1+q[2])/lm;const hu=240-240*t;g.fillStyle=`hsla(${hu},95%,55%,${0.25+0.5*t})`;
        g.fillRect(X((q[1]+1)*HEAT.cell)-hf,Y((q[0]+1)*HEAT.cell)-hf,sz,sz);}}
    for(const k in tr){const a=tr[k];g.strokeStyle=(CLSCOL[a[0][1]]||'#e8a04d')+'aa';g.lineWidth=1.2;g.beginPath();let pen=false;
      a.forEach(b=>{if(!inMap(b[2],b[3])||!zin(b[4],zb)){pen=false;return;}const px=X(b[3]),py=Y(b[2]);pen?g.lineTo(px,py):g.moveTo(px,py);pen=true;});g.stroke();}
    for(const o of MOBS){const m=o.m,dead=o.dead;if(!zin(m[8],zb))continue;
      MOBDRAWN.push({m,dead,P});
      const cx=X(m[3]),cy=Y(m[2]);
      if(dead){const r=m[4]?7:3.5;g.beginPath();g.strokeStyle=m[4]?'#c06060':'#8a909a';g.lineWidth=m[4]?2.5:1.5;g.moveTo(cx-r,cy-r);g.lineTo(cx+r,cy+r);g.moveTo(cx+r,cy-r);g.lineTo(cx-r,cy+r);g.stroke();}
      else if(m[4]){g.beginPath();g.strokeStyle='#ff5555';g.lineWidth=2;g.arc(cx,cy,7,0,6.3);g.stroke();
        if(NAMES[m[0]]){g.font='bold 20px sans-serif';g.lineWidth=4;g.strokeStyle='#0d1117';g.strokeText(NAMES[m[0]],cx+12,cy+6);g.fillStyle='#ffd0d0';g.fillText(NAMES[m[0]],cx+12,cy+6);}}
      else{g.beginPath();g.fillStyle='#ffb0b0';g.arc(cx,cy,3,0,6.3);g.fill();}}
    if(last)for(const b of last.bots){if(!zin(b[4],zb)||!inMap(b[2],b[3]))continue;g.beginPath();g.fillStyle=b[6]?(CLSCOL[b[1]]||'#e8a04d'):'#999';g.strokeStyle='#fff';g.lineWidth=1.5;g.arc(X(b[3]),Y(b[2]),5,0,6.3);g.fill();g.stroke();}
    g.restore();
    if(P.label){g.strokeStyle=P.bots.length?'#3b6b4b':'#2b3340';g.lineWidth=2;g.strokeRect(P.x+1,P.y+1,P.w-2,P.h-2);}
  }
  showCurrent(last);
  if(last){$('mstat').textContent=' time '+Math.round(last.t/1000)+' s, bosses '+last.b+'/'+(MAPHEADER?MAPHEADER.bosses.length:'?')+', trash '+last.tr+', deaths '+last.d+(MAPRESULT?' | finished: '+MAPRESULT.reason+', score '+(MAPRESULT.score||0).toFixed(1):'')+(HEAT?' | heat from '+HEAT.runs+' run(s)':'')+(MCLIPPED?' | '+MCLIPPED+' bot(s) far outside the dungeon, not drawn (uncheck "hide stray points" to see them)':'');}
}
function pct(v){return Math.round(v)+'%';}
function panelAt(px,py){for(const P of PANELS)if(px>=P.x&&px<P.x+P.w&&py>=P.y&&py<P.y+P.h)return P;return null;}
function tipHtml(px,py){
  const P=panelAt(px,py);if(!P||P.min||!P.X)return '';const TX=P.X,TY=P.Y,zb=P.zb;
  const last=MAPSAMPLES[MAPSAMPLES.length-1],R=11;let best=null,bd=1e9;
  const cand=(d,h,w)=>{if(d<(w||R)&&d<bd){bd=d;best=h;}};
  if(last)for(const b of last.bots){if(TIN&&!TIN(b[2],b[3]))continue;if(!zin(b[4],zb))continue;
    cand(Math.hypot(TX(b[3])-px,TY(b[2])-py),'<b>'+esc(CLS[b[1]]||'Bot')+'</b>'+(b[0]===0?' <span style="color:#8fb">tank</span>':'')+'<br>'+(b[6]?'alive':'<span style="color:#f88">dead</span>')+', health '+pct(b[5])+(b[8]!==undefined?', power '+pct(b[8]):'')+'<br>'+(b[7]?'in combat':'not in combat')+(b[9]?'<br>in '+esc(b[9]):'')+'<br>height '+Math.round(b[4]),R+3);}
  for(const o of MOBDRAWN){if(o.P!==P)continue;const m=o.m;cand(Math.hypot(TX(m[3])-px,TY(m[2])-py),'<b>'+esc(NAMES[m[0]]||'Unnamed creature')+'</b>'+(m[4]?' <span style="color:#f88">BOSS</span>':' (trash)')+'<br>'+(o.dead?'dead / not seen alive any more':'alive'+(m[5]?', health '+pct(m[5]):'')+(m[6]?', level '+m[6]:'')+(m[7]?', in combat':'')),m[4]?11:8);}
  if(best)return best;
  if($('mtrail').checked){let tb=null,td=6;const sm=MAPSAMPLES;for(let i=0;i<sm.length;i+=1){for(const b of sm[i].bots){if(TIN&&!TIN(b[2],b[3]))continue;if(!zin(b[4],zb))continue;const d=Math.hypot(TX(b[3])-px,TY(b[2])-py);if(d<td){td=d;tb=[sm[i],b];}}}
    if(tb){const [sm2,b]=tb;return '<b>'+esc(CLS[b[1]]||'bot')+' path</b><br>was here at '+Math.round(sm2.t/1000)+' s<br>health '+pct(b[5])+', '+(b[7]?'in combat':'not in combat')+(sm2.dc&&sm2.dc[0]?'<br>Dungeon Clear: '+esc(sm2.dc[0])+(sm2.dc[1]?' ('+esc(sm2.dc[1])+')':''):'');}}
  if(HEAT&&HEAT.cells.length){const gx=-(P.V.cy+(py-P.cy)/P.V.s),gy=-(P.V.cx+(px-P.cx)/P.V.s),ix=Math.floor(gx/HEAT.cell),iy=Math.floor(gy/HEAT.cell);
    let tot=0;for(const q of HEAT.cells)if(q[0]===ix&&q[1]===iy&&zin(q[3],zb))tot+=q[2];
    if(tot){const sec=tot*((MAPHEADER&&MAPHEADER.sample_ms)||500)/1000;return '<b>Heat: '+(HEAT.kind==='still'?'standing still':HEAT.kind==='fight'?'time fighting':'time spent')+'</b><br>about '+Math.round(sec)+' bot-seconds in this '+HEAT.cell+' yd square<br>(all bots added up, '+HEAT.runs+' run(s))';}}
  return '';}
(function(){const c=$('map'),t=$('tip');
  c.addEventListener('mousemove',e=>{if(e.buttons){t.style.display='none';return;}const r=c.getBoundingClientRect(),px=(e.clientX-r.left)*c.width/r.width,py=(e.clientY-r.top)*c.height/r.height;
    const h=tipHtml(px,py);if(!h){t.style.display='none';return;}t.innerHTML=h;t.style.display='block';
    const w=t.offsetWidth,hh=t.offsetHeight;let lx=e.clientX+16,ly=e.clientY+14;if(lx+w>innerWidth-6)lx=e.clientX-w-16;if(ly+hh>innerHeight-6)ly=e.clientY-hh-14;t.style.left=lx+'px';t.style.top=ly+'px';});
  c.addEventListener('mouseleave',()=>{t.style.display='none';});})();
$('zin').onclick=()=>zoomBy(1.4);$('zout').onclick=()=>zoomBy(1/1.4);
$('zfit').onclick=()=>{$('mauto').checked=false;for(const k in VIEWS)VIEWS[k].mode='fit';drawMap();};
$('zparty').onclick=()=>{for(const k in VIEWS)VIEWS[k].mode='fit';$('mauto').checked=true;drawMap();};
$('mauto').onchange=()=>{if(!$('mauto').checked)for(const k in VIEWS)VIEWS[k].mode='manual';drawMap();};$('mclip').onchange=()=>{refit();drawMap();};
(function(){const c=$('map');let drag=null;
  const pos=e=>{const r=c.getBoundingClientRect();return{x:(e.clientX-r.left)*c.width/r.width,y:(e.clientY-r.top)*c.height/r.height};};
  c.addEventListener('wheel',e=>{e.preventDefault();const p=pos(e),Q=panelAt(p.x,p.y);if(!Q||Q.min||!Q.V)return;const V=Q.V,f=e.deltaY<0?1.25:1/1.25,ns=Math.max(0.3,Math.min(60,V.s*f));
    const wx=V.cx+(p.x-Q.cx)/V.s,wy=V.cy+(p.y-Q.cy)/V.s;
    V.s=ns;if(!$('mauto').checked){V.cx=wx-(p.x-Q.cx)/ns;V.cy=wy-(p.y-Q.cy)/ns;}V.mode='manual';drawMap();},{passive:false});
  c.addEventListener('mousedown',e=>{const p=pos(e),Q=panelAt(p.x,p.y);
    if(Q&&(Q.min||(Q.label&&p.y<Q.y+PHDR))){OPENOV[Q.key]=!Q.open;drawMap();return;}   // title bar: minimise or open that floor
    if(!Q||!Q.V)return;drag={x:p.x,y:p.y,P:Q};c.style.cursor='grabbing';});
  window.addEventListener('mouseup',()=>{drag=null;c.style.cursor='grab';});
  window.addEventListener('mousemove',e=>{if(!drag)return;const p=pos(e),V=drag.P.V;V.cx-=(p.x-drag.x)/V.s;V.cy-=(p.y-drag.y)/V.s;drag.x=p.x;drag.y=p.y;V.mode='manual';$('mauto').checked=false;drawMap();});
})();
$('mrun').onchange=()=>{MAPRUN='';MAPSAMPLES=[];HEATKEY='';mapRefresh();};
$('heatreset').onclick=async()=>{if(!confirm('Reset the heat map? It starts again from the next run. Old runs and traces are kept.'))return;const j=await post('/api/heat_reset',{});if(j.error){alert(j.error);return;}HEATKEY='';mapRefresh();};
$('mheat').onchange=()=>{HEATKEY='';mapRefresh();};$('mkind').onchange=()=>{HEATKEY='';mapRefresh();};$('mfloor').onchange=drawMap;$('mfloors').onchange=()=>{refit();FLOORS=null;drawMap();};$('mwalk').onchange=()=>{refit();drawMap();};$('mtrail').onchange=drawMap;$('mmobs').onchange=drawMap;
function zApply(){const a=parseFloat($('mzlo').value),b=parseFloat($('mzhi').value);ZB=[isNaN(a)?-1e9:a,isNaN(b)?1e9:b];NAVLAYERS={};NAVLK=[];FLOORS=null;refit();drawMap();}
$('mzlo').onchange=zApply;$('mzhi').onchange=zApply;$('zclear').onclick=()=>{$('mzlo').value='';$('mzhi').value='';zApply();};
let SPDFILLED=false;
let SETUPFILLED=false;
$('apply').onclick=async()=>{const j=await post('/api/setup',{dungeon:$('dgsel').value,level:$('lvl').value||'auto'});$('setupmsg').textContent=j.error||j.output||'';SETUPFILLED=false;refresh();};
function drawSetup(s){
  if(s.setup&&s.setup.key){$('dgname').textContent=s.setup.name+' (level '+s.setup.level+(s.setup.override?', override':', automatic')+')';
   if(!SETUPFILLED&&s.dungeons){$('dgsel').innerHTML=s.dungeons.map(d=>`<option value="${d.key}">${d.name} (default level ${d.level})</option>`).join('');$('dgsel').value=s.setup.key;$('lvl').value=s.setup.override?s.setup.level:'';SETUPFILLED=true;}}
  const l=s.load||{};
  $('load').textContent=l.mean!==undefined?('Server load: tick mean '+l.mean+' ms, median '+l.median+' ms, 95% '+l.p95+' ms, worst '+l.max+' ms. Rough speed-up ceiling (estimate, untested): about '+Math.max(1,Math.floor(50/Math.max(1,l.mean)))+'x real time.'):'';
}
async function refresh(){
  let s;try{s=await (await fetch('/api/state')).json();}catch(e){$('srv').textContent='page cannot reach the helper';$('srv').className='pill bad';return;}
  $('srv').textContent='server '+s.server.split(':')[0];$('srv').className='pill '+(s.server==='online'?'ok':'bad');$('clock').textContent=s.time;
  $('party').textContent=prettyParty(s);$('run').textContent=s.run||'';
  if(!SPDFILLED&&s.speed){$('spd').value=s.speed;SPDFILLED=true;}
  HIST=s.history||[];BESTAFTER=s.best_after||0;BESTSET=s.best_set||'';drawBest();drawVersions(s);drawTune(s);drawButtons(s);drawServer(s);drawSetup(s);drawChart();setChartBtn();fillCmp();
  $('runs').innerHTML=s.runs.map(r=>`<tr><td>${(r.ended_utc||'').replace('T',' ').replace('Z','')}</td><td>${r.reason}</td><td>${(r.score||0).toFixed(1)}</td><td>${r.bosses_killed}/${r.bosses_total}</td><td>${r.trash_killed}/${r.trash_total}</td><td>${r.deaths}</td><td>${Math.round(r.seconds)}</td><td>${r.speed||1}x</td><td style="text-align:left">${Object.keys(r.tuning||{}).length?esc(Object.entries(r.tuning).map(([k,v])=>k.replace('SmartRest','SR').replace('Pct','')+'='+v).join(' ')):'defaults'}</td></tr>`).join('');
}

function prettyParty(s){
  const txt=s.party||'';if(!txt)return s.server;
  const out=[];
  for(const ln of txt.split('\n')){
    const m=ln.match(/^\s+(\S+) class (\d+) lvl (\d+) (alive|DEAD) hp (\d+)% map (\d+) group (\d+) spec '([^']*)'(?: \| area: (.*))?$/);
    if(m){const where=m[9]?m[9]:((s.setup&&Number(m[6])===s.setup.map)?s.setup.name:'somewhere else (not in the dungeon)');
      out.push('  '+m[1]+'  '+(CLS[m[2]]||'class '+m[2])+(m[8]?' ('+m[8]+')':'')+'  lvl '+m[3]+'  '+(m[4]==='DEAD'?'DEAD':'alive')+' '+m[5]+'%  \u2192 '+where);continue;}
    const o=ln.match(/^\s+class (\d+) spec '([^']*)': not online/);
    out.push(o?'  '+(CLS[o[1]]||'class '+o[1])+' ('+o[2]+')  not online':ln);}
  return out.join('\n');}
const NAMES={61408:'Adarogg',61412:'Dark Shaman Koranthal',61463:'Slagmaw',61528:'Lava Guard Gordoth',61678:'Corrupted Reaver',61672:'Dark Shaman Acolyte',61657:'Adolescent Flame Hound',61658:'Mature Flame Hound',61644:'Dark Shaman Researcher',61705:'Corrupted Flamecaller',61666:'Corrupted Houndmaster'};
async function loadNames(){try{const j=await (await fetch('/api/names')).json();for(const k in j)if(!NAMES[k])NAMES[k]=j[k];if(MAPSAMPLES.length)drawMap();}catch(e){}}
loadNames();
const TRASHTOTAL={61678:14,61672:9,61657:9,61658:9,61644:7,61705:5,61666:5};
const CLS={1:'Warrior',2:'Paladin',3:'Hunter',4:'Rogue',5:'Priest',6:'Death Knight',7:'Shaman',8:'Mage',9:'Warlock',10:'Monk',11:'Druid'};
const esc=t=>String(t).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
let HIST=[],BESTAFTER=0,BESTSET='',STMORE=false;try{STMORE=localStorage.getItem('rl_stmore')==='1';}catch(e){}
function metricVal(r,m){return m==='score'?r.score:m==='seconds'?r.seconds:m==='trash'?100*r.trash_killed/Math.max(1,r.trash_total):m==='bosses'?r.bosses_killed:r.deaths;}
let CHARTAFTER=0;try{CHARTAFTER=+localStorage.getItem('rl_chart_after')||0;}catch(e){}
let CHARTMAP='';   // 1.11.14: '' = the map of the newest run; otherwise a dungeon name chosen in the Map box
function mapOf(r){return r.dungeon||r.dungeon_key||'?';}
function setOf(r){return (r.dc_free?'No DC':'DC')+', level '+(r.level||'?');}
const SETCOL=['#6aa5ff','#c58bff','#ff9f5a','#e0c030','#4cc3c3','#ff7aa8','#b0b8c8'];
function drawChart(){
  const m=$('metric').value,only=$('onlyfull').checked;
  const maps=[];HIST.forEach(r=>{const k=mapOf(r);if(maps.indexOf(k)<0)maps.push(k);});
  if(CHARTMAP&&maps.indexOf(CHARTMAP)<0)CHARTMAP='';
  const opts='<option value="">newest run\'s map</option>'+maps.map(k=>`<option value="${esc(k)}">${esc(k)}</option>`).join('');
  const msel=$('chartmap');if(msel.dataset.sig!==opts){msel.innerHTML=opts;msel.dataset.sig=opts;}
  msel.value=CHARTMAP;
  const mname=CHARTMAP||(HIST.length?mapOf(HIST[HIST.length-1]):'');
  let rows=HIST.filter(r=>mapOf(r)===mname).filter(r=>!only||r.reason==='complete').filter(r=>r.seconds>=60||r.score>0).filter(r=>(r.run_id||0)>CHARTAFTER);
  const ln=+$('chartlast').value;if(ln>0)rows=rows.slice(-ln);
  const svg=$('chart');const W=1100,H=260,L=48,R=14,T=14,B=28;
  if(!rows.length){svg.innerHTML='<text x="20" y="40" fill="#8b93a1">'+(CHARTAFTER?'No graded runs since the chart was reset.':'No graded runs yet')+' for '+esc(mname)+'.'+'</text>';$('chartinfo').textContent='';return;}
  const vals=rows.map(r=>metricVal(r,m));
  const win=5,avg=vals.map((_,i)=>{const a=vals.slice(Math.max(0,i-win+1),i+1);return a.reduce((p,c)=>p+c,0)/a.length;});
  let max=m==='score'?100:m==='trash'?100:Math.max(1,...vals)*1.1, min=0;
  if($('chartfit').checked){
    // zoom to the drawn points: at least 4 points tall for a score (1 for counts), 20% padding, never below 0 except a score
    const lo=Math.min(...vals,...avg),hi=Math.max(...vals,...avg),span=Math.max(hi-lo,m==='score'?4:1),mid=(hi+lo)/2;
    min=mid-span*0.6;max=mid+span*0.6;if(min<0)min=0;}
  const x=i=>L+(rows.length===1?(W-L-R)/2:i*(W-L-R)/(rows.length-1)), y=v=>T+(H-T-B)*(1-(v-min)/(max-min));
  let g='';
  for(let k=0;k<=4;k++){const v=min+(max-min)*k/4,yy=y(v);g+=`<line x1="${L}" x2="${W-R}" y1="${yy}" y2="${yy}" stroke="#2a2f38"/><text x="${L-6}" y="${yy+4}" fill="#8b93a1" font-size="11" text-anchor="end">${Math.round(v*10)/10}</text>`;}
  g+=`<polyline fill="none" stroke="#4b5566" stroke-width="1.5" points="${vals.map((v,i)=>x(i)+','+y(v)).join(' ')}"/>`;
  g+=`<polyline fill="none" stroke="#e0a030" stroke-width="2.5" points="${avg.map((v,i)=>x(i)+','+y(v)).join(' ')}"/>`;
  const sets=[];rows.forEach(r=>{const k=setOf(r);if(sets.indexOf(k)<0)sets.push(k);});sets.sort();
  rows.forEach((r,i)=>{const col=r.reason==='complete'?'#4cc38a':(r.reason==='wipe'?'#e25b5b':'#8b93a1'),fc=SETCOL[sets.indexOf(setOf(r))%SETCOL.length];
    g+=`<circle cx="${x(i)}" cy="${y(vals[i])}" r="4.5" fill="${fc}" stroke="${col}" stroke-width="2.5"><title>${esc((r.ended_utc||'').replace('T',' ').replace('Z',''))} UTC\n${esc(setOf(r))}\n${esc(r.reason)}  score ${(r.score||0).toFixed(1)}\nbosses ${r.bosses_killed}/${r.bosses_total}, trash ${r.trash_killed}/${r.trash_total}, deaths ${r.deaths}, ${Math.round(r.seconds)} s</title></circle>`;});
  g+=`<text x="${L}" y="${H-8}" fill="#8b93a1" font-size="11">oldest</text><text x="${W-R}" y="${H-8}" fill="#8b93a1" font-size="11" text-anchor="end">newest (${rows.length} runs, ${esc(mname)})</text>`;
  sets.forEach((k,j)=>{const lx=L+10+j*150;g+=`<circle cx="${lx}" cy="${T+8}" r="4.5" fill="${SETCOL[j%SETCOL.length]}" stroke="#8b93a1" stroke-width="1"/><text x="${lx+9}" y="${T+12}" fill="#c8cdd6" font-size="11">${esc(k)}</text>`;});
  g+=`<text x="${W-R}" y="${T+10}" fill="#e0a030" font-size="11" text-anchor="end">gold = average of the last ${win} &nbsp; fill = settings (see the key, top left) &nbsp; ring: green = complete, red = wipe, grey = other</text>`;
  svg.innerHTML=g;
  const last=vals[vals.length-1];$('chartinfo').textContent='latest '+(Math.round(last*10)/10)+', average of last '+Math.min(win,vals.length)+': '+(Math.round(avg[avg.length-1]*10)/10)+' ('+mname+')'+(CHARTAFTER?' (chart reset: only runs after it)':'');
}
function label(r){return (r.ended_utc||'').replace('T',' ').replace('Z','').slice(5,16)+'  '+(r.score||0).toFixed(1)+' ('+r.reason+')';}
let lastHistLen=-1,CMPUSER=false;
function bestIdx(excl){let bi=-1,bs=-1;HIST.forEach((r,i)=>{if(i===excl||!(r.seconds>=60||r.score>0)||(r.run_id||0)<=BESTAFTER)return;if((r.score||0)>bs){bs=r.score||0;bi=i;}});return bi;}
function fillCmp(){
  if(HIST.length===lastHistLen)return;lastHistLen=HIST.length;
  const a=$('cmpA'),b=$('cmpB'),pa=a.value,pb=b.value,n=HIST.length,latest=n-1,best=bestIdx(latest);
  const opts=HIST.map((r,i)=>`<option value="${i}">${esc(label(r))}${i===latest?'  [latest]':''}${i===best?'  [best]':''}</option>`).reverse().join('');
  a.innerHTML=opts;b.innerHTML=opts;
  if(CMPUSER&&pa!==''&&pa<n&&pb!==''&&pb<n){a.value=pa;b.value=pb;}
  else{a.value=String(latest);b.value=String(best>=0?best:Math.max(0,n-2));}
  drawCmp();
}
function tuneText(r){const t=r.tuning||{},k=Object.keys(t);return k.length?k.map(x=>x+' = '+t[x]).join('<br>'):'defaults';}
function party(r){return (r.party||[]).map(p=>(CLS[p.class]||p.class)+(p.spec?' ('+p.spec+')':'')).sort().join(', ');}
function drawCmp(){
  const A=HIST[$('cmpA').value],B=HIST[$('cmpB').value];if(!A||!B){$('cmp').innerHTML='';return;}
  const rows=[['Ended',r=>(r.ended_utc||'').replace('T',' ').replace('Z',' UTC')],['How it ended',r=>r.reason],['Score',r=>(r.score||0).toFixed(1)],
   ['Time (s)',r=>Math.round(r.seconds)],['Bosses',r=>r.bosses_killed+'/'+r.bosses_total],
   ['Boss kill times (s)',r=>(r.boss_kills||[]).map(k=>(NAMES[k.entry]||k.entry)+' '+Math.round(k.t)).join('<br>')],
   ['Trash',r=>r.trash_killed+'/'+r.trash_total],
   ['Trash by type',r=>(r.dungeon_key&&r.dungeon_key!=='rfc')?'(per-type names only for Ragefire Chasm)':Object.keys(TRASHTOTAL).map(e=>(NAMES[e])+' '+((r.kills_by_entry||{})[e]||0)+'/'+TRASHTOTAL[e]).join('<br>')],
   ['Deaths',r=>r.deaths],['Tuning',r=>tuneText(r)],['Party makeup',party],['Version',r=>r.version]];
  $('cmp').innerHTML='<tr><th></th><th>Run A</th><th>Run B</th></tr>'+rows.map(([n,f])=>{const x=f(A),y=f(B),d=n!=='Ended'&&String(x)!==String(y);
    return `<tr><td>${n}</td><td class="${d?'diff':''}">${typeof x==='string'&&x.includes('<br>')?x:esc(x)}</td><td class="${d?'diff':''}">${typeof y==='string'&&y.includes('<br>')?y:esc(y)}</td></tr>`;}).join('');
}

async function loadLearn(){
  const box=$('learnbox');if(!box)return;
  let L=null;try{L=await (await fetch('/api/learner')).json();}catch(e){}
  if(!L||!L.found){box.innerHTML='<b>Nothing is learning on its own yet.</b> Every run follows the hand-written Dungeon Clear script. The learner has not been run (it starts with <code>rl-learner.cmd</code>).';return;}
  const f=v=>v===null||v===undefined?'-':(Math.round(v*10)/10).toString(), P=p=>p?('spacing '+f(p.spacing)+', quiet '+Math.round(p.quiet_ms)+' ms, loot wait '+f(p.loot_wait_s)+' s, rest hp '+f(p.rest_hp)+'%, rest mana '+f(p.rest_mana)+'%'):'';
  let h='<b>The bots do not choose their own route, targets or spells yet.</b> Every run replays the route Dungeon Clear took in run '+esc(String(L.route_run||'?'))+'. What the learner changes between runs is five settings: party spacing, how long to wait after a fight, loot wait, and when to rest (health and mana).';
  const b=L.baseline||{},cs=L.candidates||[];
  if(b.n)h+='<br>Default settings: '+b.n+' run'+(b.n===1?'':'s')+', average score '+f(b.mean)+(b.sd!==null?' (run-to-run spread '+f(b.sd)+')':'')+'.';
  if(cs.length){
    const best=cs.reduce((a,c)=>(a===null||c.mean>a.mean)?c:a,null);
    h+='<br>Learned settings tested so far: '+L.tested+' candidate'+(L.tested===1?'':'s')+' (generation '+esc(String(L.generation))+' in progress). Best average: '+f(best.mean)+' ('+esc(best.label)+').';
    if(b.n>=2){const gain=best.mean-b.mean;h+=' <b>'+(gain>2?'That is '+f(gain)+' points above the defaults: a real gain, to be confirmed.':'No clear gain over the defaults yet ('+(gain>=0?'+':'')+f(gain)+' points is within the run-to-run noise).')+'</b>';}
    h+='<table style="margin-top:6px"><thead><tr><th>Candidate</th><th>Runs</th><th>Average score</th><th>Average time (s)</th><th style="text-align:left">Settings</th></tr></thead><tbody>'
      +cs.map(c=>'<tr><td>'+esc(c.label)+'</td><td>'+c.n+'</td><td>'+f(c.mean)+'</td><td>'+Math.round(c.seconds||0)+'</td><td style="text-align:left">'+esc(P(c.params))+'</td></tr>').join('')+'</tbody></table>';
  }else h+='<br>No learned settings have been tested with the current scoring yet.';
  if(L.older_runs)h+='<br><small>Before the scoring change on 20 Dec, '+L.older_runs+' trial runs were made (4 generations): no setting beat the defaults by more than the noise. Those runs are kept in <code>learner/trials.jsonl</code>.</small>';
  box.innerHTML=h;
}
loadLearn();setInterval(loadLearn,60000);
$('chartmap').onchange=()=>{CHARTMAP=$('chartmap').value;drawChart();};$('metric').onchange=drawChart;$('onlyfull').onchange=drawChart;$('chartfit').onchange=drawChart;$('chartlast').onchange=drawChart;
function setChartBtn(){const b=$('chartreset');b.textContent=CHARTAFTER>0?'Show all runs again':'Reset chart';b.className=CHARTAFTER>0?'teal':'orange';}
$('chartreset').onclick=()=>{if(CHARTAFTER>0){CHARTAFTER=0;try{localStorage.removeItem('rl_chart_after');}catch(e){}}
  else{if(!confirm('Reset the chart? It starts again from the next run. Old runs stay in the history, the best result and the other charts.'))return;CHARTAFTER=Math.max(0,...HIST.map(r=>r.run_id||0));try{localStorage.setItem('rl_chart_after',String(CHARTAFTER));}catch(e){}}
  drawChart();setChartBtn();};$('cmpA').onchange=()=>{CMPUSER=true;drawCmp();};$('cmpB').onchange=()=>{CMPUSER=true;drawCmp();};
let SEQRUN=null,POPSEQ=0;
function fmtT(x){x=Math.round(x||0);return Math.floor(x/60)+' min '+(x%60)+' s';}
function showPopup(a){
  const R=a.results||[],n=R.length,sc=R.map(r=>r.score||0),sum=(arr)=>arr.reduce((p,q)=>p+q,0);
  const kind=a.error?'err':(a.stopped||a.done<a.total)?'warn':'';
  const title=a.error?'Auto-run stopped by an error':(kind==='warn'?'Auto-run stopped early':'Auto-run finished');
  let h='<h3>'+(kind===''?'&#10004; ':'&#9888; ')+title+': '+a.done+' of '+a.total+' run'+(a.total===1?'':'s')+'</h3>';
  if(a.error)h+='<p style="margin:0 0 8px;color:#ffb3b3">'+esc(a.error)+'</p>';
  if(n){h+='<p style="margin:0 0 8px">Average score <b>'+(sum(sc)/n).toFixed(1)+'</b>, best <b>'+Math.max(...sc).toFixed(1)+'</b>, worst '+Math.min(...sc).toFixed(1)+'. Average time '+fmtT(sum(R.map(r=>r.seconds))/n)+', total '+fmtT(sum(R.map(r=>r.seconds)))+'. Deaths in total: '+sum(R.map(r=>r.deaths||0))+'.</p>';
    const tn=R[n-1].tuning||{},tk=Object.keys(tn);h+='<p style="margin:0 0 8px"><small>Tuning: '+(tk.length?esc(tk.map(k=>k+' = '+tn[k]).join(', ')):'Dungeon Clear defaults')+'</small></p>';
    h+='<table><thead><tr><th>Run</th><th>End</th><th>Score</th><th>Time</th><th>Bosses</th><th>Trash</th><th>Deaths</th></tr></thead><tbody>'+R.map((r,i)=>`<tr><td>${i+1}</td><td>${esc(r.reason||'?')}</td><td>${(r.score||0).toFixed(1)}</td><td>${fmtT(r.seconds)}</td><td>${r.bosses_killed}/${r.bosses_total}</td><td>${r.trash_killed}/${r.trash_total}</td><td>${r.deaths}</td></tr>`).join('')+'</tbody></table>';}
  h+='<div style="margin-top:14px;text-align:right"><button class="blue" id="popok">OK</button></div>';
  $('popcard').className='card '+kind;$('popcard').innerHTML=h;$('pop').style.display='flex';document.title='* Auto-run done - RL Run Control';
  $('popok').onclick=closePopup;$('popok').focus();}
function closePopup(){$('pop').style.display='none';document.title='RL Run Control v'+PAGEVER;}
document.addEventListener('keydown',e=>{if(e.key==='Escape'||e.key==='Enter')if($('pop').style.display==='flex')closePopup();});
async function pollAuto(){try{const a=await (await fetch('/api/autostate')).json();
  LASTSEQ=a.seq+(a.running?'r':'e');
  if(a.running)SEQRUN=a.seq;else if(SEQRUN!==null&&SEQRUN===a.seq&&a.seq>0&&POPSEQ!==a.seq){POPSEQ=a.seq;showPopup(a);}
  $('alog').textContent=(a.running?'RUNNING run '+Math.max(1,a.current)+' of '+a.total+', '+a.done+' finished\n':'')+a.log.join('\n');
  drawAuto(a.running,a.current,a.total,a.done);}catch(e){}}
let LASTON=null,BUILDING=false;
refresh();setInterval(refresh,3000);pollAuto();setInterval(pollAuto,1500);mapRefresh();setInterval(mapRefresh,2000);
</script></body></html>"""


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def _send(self, code, ctype, payload):
        data = payload if isinstance(payload, bytes) else payload.encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def _json(self, obj, code=200):
        self._send(code, "application/json", json.dumps(obj))

    def _body(self):
        n = int(self.headers.get("Content-Length") or 0)
        try:
            return json.loads(self.rfile.read(n) or b"{}")
        except ValueError:
            return {}

    def do_GET(self):
        if self.path in ("/", "/index.html"):
            self._send(200, "text/html; charset=utf-8", PAGE.replace("__PANEL_VERSION__", PANEL_VERSION))
        elif self.path == "/api/state":
            self._json(state_json())
        elif self.path == "/api/autostate":
            self._json(AUTO.snapshot())      # no server calls: always instant
        elif self.path.startswith("/api/traces"):
            self._json({"traces": list_traces()})
        elif self.path.startswith("/api/map"):
            from urllib.parse import urlparse, parse_qs
            q = parse_qs(urlparse(self.path).query)
            try:
                self._json(read_map(q.get("run", ["latest"])[0], int(q.get("from", ["0"])[0])))
            except Exception as e:
                self._json({"run_id": None, "error": str(e)})
        elif self.path.startswith("/api/names"):
            self._json(names_json())
        elif self.path.startswith("/api/learner"):
            self._json(learner_summary())
        elif self.path.startswith("/api/navmap"):
            from urllib.parse import urlparse, parse_qs
            q = parse_qs(urlparse(self.path).query)
            try:
                mid = int(q.get("map", ["0"])[0])
                out = dict(navmap_json(mid))
                try:
                    out["walked"], out["reach"] = walked_polys(mid)
                except Exception:
                    out["walked"], out["reach"] = [], []
                self._json(out)
            except Exception as e:
                self._json({"polys": [], "error": str(e)})
        elif self.path.startswith("/api/heat"):
            from urllib.parse import urlparse, parse_qs
            q = parse_qs(urlparse(self.path).query)
            self._json(read_heat(q.get("dungeon", [""])[0], q.get("run", ["all"])[0], q.get("kind", ["all"])[0]))
        elif self.path.startswith("/api/statesmulti"):
            from urllib.parse import urlparse, parse_qs
            q = parse_qs(urlparse(self.path).query)
            self._json(read_states_multi(q.get("dungeon", [""])[0], q.get("run", ["latest"])[0]))
        elif self.path.startswith("/api/states"):
            from urllib.parse import urlparse, parse_qs
            q = parse_qs(urlparse(self.path).query)
            self._json(read_states(q.get("dungeon", [""])[0], q.get("run", ["all"])[0]))
        else:
            self._send(404, "text/plain", "not found")

    def do_POST(self):
        # Only the page served from this same loopback address may post.
        host = (self.headers.get("Host") or "").split(":")[0]
        if host not in ("127.0.0.1", "localhost"):
            return self._json({"error": "forbidden"}, 403)
        b = self._body()
        if SERVER.build == "running" and self.path in ("/api/auto", "/api/setup", "/api/speed", "/api/tune"):
            return self._json({"error": "A server build is running. Wait for it to finish."})
        if SERVER.build == "running" and self.path == "/api/server" and b.get("action") != "build":
            return self._json({"error": "A server build is running. Wait for it to finish."})
        if SERVER.build == "running" and self.path == "/api/cmd" and b.get("name") != "run_stop":
            return self._json({"error": "A server build is running. Wait for it to finish."})
        if self.path == "/api/cmd":
            cmd = COMMANDS.get(b.get("name"))
            if not cmd:
                return self._json({"error": "unknown command"}, 400)
            if AUTO.running and b.get("name") in ("party_up", "party_enter", "party_summon", "party_leave", "party_down", "run_start"):
                return self._json({"error": "Auto-run is active. Stop it first."})
            try:
                return self._json({"output": soap(cmd)})
            except Exception as e:
                return self._json({"error": str(e)})
        if self.path == "/api/auto":
            n = max(1, min(MAX_AUTO_RUNS, int(b.get("n") or 1)))
            return self._json({} if AUTO.start(n) else {"error": "Auto-run is already running."})
        if self.path == "/api/server":
            action = b.get("action")
            if action not in ("start", "stop", "restart", "build"):
                return self._json({"error": "unknown action"}, 400)
            if action in ("stop", "restart"):
                if AUTO.running:
                    return self._json({"error": "Auto-run is active. Stop it first."})
                try:
                    if "No active run" not in soap("rl run status", timeout=10):
                        return self._json({"error": "A run is active. Stop the run first."})
                except Exception:
                    pass   # server already down
            try:
                err = SERVER.start_job(action)
            except Exception as e:
                err = str(e)
            return self._json({"error": err} if err else {})
        if self.path == "/api/speed":
            import re as _re
            x = str(b.get("x") or "")
            if not _re.fullmatch(r"\d{1,2}(\.\d{1,2})?", x):
                return self._json({"error": "Speed must be a number from 1 to 20."})
            try:
                return self._json({"output": soap("rl speed " + x)})
            except Exception as e:
                return self._json({"error": str(e)})
        if self.path == "/api/heat_reset":
            try:
                return self._json({"ok": True, "after": reset_heat()})
            except Exception as e:
                return self._json({"error": str(e)})
        if self.path == "/api/best_reset":
            try:
                return self._json({"ok": True, "after": reset_best()})
            except Exception as e:
                return self._json({"error": str(e)})
        if self.path == "/api/tune":
            if "No active run" not in soap("rl run status", timeout=10):
                return self._json({"error": "A run is active. Stop the run first."})
            try:
                return self._json({"output": apply_tune(b.get("values") or {})})
            except Exception as e:
                return self._json({"error": str(e)})
        if self.path == "/api/setup":
            if AUTO.running:
                return self._json({"error": "Auto-run is active. Stop it first."})
            if "No active run" not in soap("rl run status", timeout=10):
                return self._json({"error": "A run is active. Stop it first."})
            try:
                return self._json({"output": apply_setup(str(b.get("dungeon") or ""), str(b.get("level") or ""))})
            except Exception as e:
                return self._json({"error": str(e)})
        if self.path == "/api/auto_stop":
            AUTO.request_stop()
            return self._json({})
        self._json({"error": "not found"}, 404)


def main():
    global AUTH
    try:
        refresh_auth()
    except RuntimeError as e:
        print("ERROR:", e)
        sys.exit(1)
    srv = ThreadingHTTPServer(("127.0.0.1", UI_PORT), Handler)
    print("RL Run Control is running at http://127.0.0.1:%d  (Ctrl+C here closes the page helper only)" % UI_PORT)
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
