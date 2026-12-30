r"""All-day test worker for the training server (module 0.18 or later). Written 2026-12-22.

v34 (2026-12-29, copy of rl_worker_v32.py; only change: imports rl_replay_v32 (halt option spread_yd). v32 (2026-12-26, copy of rl_worker_v31.py; the old file is unchanged; still uses rl_replay_v30.py): a job arm "free" ({"arms": {"free": {"p": 0.5}}, "arms_force": {"free": 0/1}})
sends the order free_healer (module 0.20.2) right after the run starts when the arm is 1: the healer is held out of the Dungeon Clear strategies for that run.
Arm 0 sends nothing. A refused order is logged and recorded in the result as free_healer_ack; the run goes on either way.

v31 (2026-12-26, copy of rl_worker_v30.py; the old file is unchanged; still uses rl_replay_v30.py): the server crashes while the five bots log in
between runs (exit 139), so (1) at least 360 s between the end of one run and the next party build (PRE_RUN_GAP_S 90 -> 360; a job cannot ask
for less), (2) before it presses Start server it saves the crash facts (docker inspect, docker logs --tail 300, end of Server.log; read only)
to E:\wow-rl\learner\crash_capture, (3) the crash-loop hold is now "the 3rd world server exit within 60 min" (was: a 2nd exit within 30 min).

What it does: takes one job file at a time from queue\pending, runs ONE test run for it on the training server
(through the panel's auto-run and the live stream), writes one result line to results.jsonl, moves the job file to
queue\done (or queue\failed), and goes to the next. It never builds, never restarts the server, never touches the live
realm, never writes the learner's state.

Start it (one window, leave it open):   E:\wow-rl\learner\worker\start-worker.cmd
Stop it:      create the file E:\wow-rl\learner\worker\STOP   (it stops after the current run)
Resume:       after it holds (state.json says "held"), fix the cause, then create E:\wow-rl\learner\worker\RESUME
Pause for a build: create E:\wow-rl\learner\worker\BUILD_LOCK (it holds between runs); delete it when done.
Limits:       caps.json (created on first start): max_runs_per_day, min_free_gb, run_hard_limit_s, hold_after_failures.

Job files (JSON, one run each) are taken in file-name order. Kinds:
  gate            one old-style control replay (no path flag) plus probes of the new orders (bosses, goto path, too-far refusal)
  rfc_replay      replay of a recorded route thinned to params.spacing yards; params.path true = goto path mode
  rfc_boss2boss   no waypoints: goto path mode to each boss in params.order, positions from the bosses order
  check_controls  looks at the control results of a group; holds the worker if any is bad (the pre-registered rule)
A result is "data", not a failure, when the run was driven and recorded (a stall at fixed coordinates is data).
A "failure" is: no run record, wrong module version, run not DC-free, script error, or the run never started.
Two failures in a row hold the worker. Standard library only. The stream token is read by rl_link and never printed.
"""
import json
import calendar
import hashlib
import os
import random
import shutil
import sys
import threading
import time
import traceback
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from rl_link import RlLink                      # noqa: E402
import rl_replay_v32 as lib                     # noqa: E402  (v31 still uses the v30 replay; v30, 2026-12-26: copy of rl_worker_v29.py; uses rl_replay_v30.py: the halt option; arms may now include "halt" (on/off) and a job may carry a fixed "halt" dict)

PENDING = os.path.join(HERE, "queue", "pending")
RUNNING = os.path.join(HERE, "queue", "running")
DONE = os.path.join(HERE, "queue", "done")
FAILED = os.path.join(HERE, "queue", "failed")
RESULTS = os.path.join(HERE, "results.jsonl")
STATE_FILE = os.path.join(HERE, "state.json")
LOG_FILE = os.path.join(HERE, "worker.log")
STOP = os.path.join(HERE, "STOP")
RESUME = os.path.join(HERE, "RESUME")
BUILD_LOCK = os.path.join(HERE, "BUILD_LOCK")
CAPS = os.path.join(HERE, "caps.json")
PANEL = os.environ.get("RL_PANEL", "http://127.0.0.1:8765")
RUNS_FILE = os.path.join(lib.LOGS, "rl_runs.jsonl")
DEFAULT_CAPS = {"max_runs_per_day": 30, "min_free_gb": 10, "run_hard_limit_s": 600, "hold_after_failures": 2}
WAIT_RUN_S = 600          # how long to wait for a started auto-run to become an active run
SERVER_DOWN_HOLD_S = 1800
# v23: the worker presses the panel's Start server button itself when the world server container has exited
HEAL_FILE = os.path.join(HERE, "server_restarts.json")      # {"date": "YYYY-MM-DD", "n": restarts today, "last": epoch of the last one}
MAX_RESTARTS_PER_DAY = 3
CRASH_WINDOW_S = 3600            # v31: the 3rd world server exit within this window holds the worker (a crash loop is not healed)
CRASH_LIMIT = 3
CAPTURE_DIR = os.path.join(os.path.dirname(HERE), "crash_capture")
HEAL_WAIT_S = 480                # how long to wait for the server to come back online after Start server
PRE_RUN_GAP_S = 360              # v31 (was 90): at least this long between the end of one run and the next party build; a job cannot ask for less
MAX_REQUEUES = 2                 # a job cut off by a server exit is put back at most this many times
# v24: wait decisions
DECISIONS_FILE = os.path.join(HERE, "wait_decisions.jsonl")   # append-only: one row per decision of every valid run
DEFAULT_STUCK_TABLE = ["retry", "retry", "repath", "retry", "sweep_or_abort"]
WAIT_ACTIONS = (0, 1, 2)                                       # go now / wait for the healer / wait for everyone
SINGLE_WORKER_S = 75             # another worker whose heartbeat is younger than this blocks a start


def wait_reward(d):
    """Reward of one decision's segment (a proxy to be checked against deaths): -3 per death, -0.06 per second waited
    (the speed score: 45 points over 800 s), a small penalty for the tank's lowest health in the segment going under 40%."""
    return -3.0 * d.get("deaths", 0) - 0.06 * d.get("waited_s", 0.0) - 0.05 * max(0.0, 40.0 - d.get("tank_min_hp", 100.0))


def read_decision_rows():
    rows = []
    try:
        with open(DECISIONS_FILE, "r", encoding="utf-8") as f:
            for line in f:
                try:
                    rows.append(json.loads(line))
                except ValueError:
                    pass
    except OSError:
        pass
    return rows


def wait_table(rows=None):
    """{context: {action: [n, sum, sumsq]}} from valid, not forced decisions (policy-chosen probabilities are logged, not used here)."""
    tab = {}
    for r in (read_decision_rows() if rows is None else rows):
        if not r.get("valid") or r.get("forced"):
            continue
        c = tab.setdefault(r["ctx"], {})
        x = r["reward"]
        a = c.setdefault(str(r["action"]), [0, 0.0, 0.0])
        a[0] += 1
        a[1] += x
        a[2] += x * x
    return tab


def draw_arms(job, params, pr, pol):
    """v29: job param "arms": {"route": {"p": 0.5, "rest_hp": 85, "rest_mana": 70, "wait_action": 2}, "walk": {"p": 0.5, "rest_hp": 90, "rest_mana": 80, "wait_cap_s": 30}}.
    Each arm is 0 (the job's normal settings) or 1 (the careful settings listed). "arms_force": {"route": 0/1, "walk": 0/1} fixes an arm
    (balanced blocks); otherwise it is drawn with probability p of arm 1. Returns (arms, pr, pol, cannon, halt): arms = {name: {"arm", "p_arm1", "prob", "forced"}}
    (prob = probability of the chosen arm), pr = Params (route arm 1 raises rest_hp and rest_mana for the whole main route), pol = wait policy
    (route arm 1 = fixed wait action), cannon = the cannon dict (walk arm 1 overrides rest_hp, rest_mana, wait_cap_s, wait_budget_s, wait_action)."""
    cfg = params.get("arms") or {}
    cannon = dict(params.get("cannon") or {}) or None
    halt = dict(params.get("halt") or {}) or None
    if not cfg:
        return {}, pr, pol, cannon, halt
    force = params.get("arms_force") or {}
    rng = random.Random(int(hashlib.md5(("%s|arms|%s" % (job["id"], time.time())).encode("utf-8")).hexdigest()[:8], 16))
    arms = {}
    for name in sorted(cfg):
        p = float(cfg[name].get("p", 0.5))
        forced = name in force
        arm = int(force[name]) if forced else (1 if rng.random() < p else 0)
        arms[name] = {"arm": arm, "p_arm1": p, "prob": round(p if arm else 1.0 - p, 4), "forced": int(forced)}
    if arms.get("route", {}).get("arm"):
        c = cfg["route"]
        kw = dict(pr.v)
        kw["rest_hp"] = float(c.get("rest_hp", 85))
        kw["rest_mana"] = float(c.get("rest_mana", 70))
        pr = lib.Params(**kw)
        pol = {"mode": "fixed", "action": int(c.get("wait_action", 2))}
    if arms.get("walk", {}).get("arm") and cannon:
        c = cfg["walk"]
        cannon.update({k: c[k] for k in ("rest_hp", "rest_mana", "wait_cap_s", "wait_budget_s", "wait_action") if k in c})
    if arms.get("halt"):
        halt = {k: v for k, v in cfg["halt"].items() if k != "p"} if arms["halt"]["arm"] else None
    return arms, pr, pol, cannon, halt


def make_decider(policy, job_id, table, log_=None):
    """policy: {"mode": "uniform" | "fixed" | "thompson", "action": n (fixed), "control": share of uniform choices (thompson)}.
    Returns decide(ctx) -> (action, probability of that action under this policy)."""
    seed = int(hashlib.md5(job_id.encode("utf-8")).hexdigest()[:8], 16)
    rng = random.Random(seed)
    mode = (policy or {}).get("mode", "uniform")
    control = float((policy or {}).get("control", 1.0 / 3.0))
    allsq = [a for c in table.values() for a in c.values()]
    n_all = sum(a[0] for a in allsq)
    if n_all > 5:
        mean_all = sum(a[1] for a in allsq) / n_all
        var_all = max(0.01, sum(a[2] for a in allsq) / n_all - mean_all ** 2)
    else:
        var_all = 1.0
    sd = max(0.3, var_all ** 0.5)

    def ts_probs(ctxkey):
        cell = table.get(ctxkey, {})
        stats = []
        for act in WAIT_ACTIONS:
            n, s_, _q = cell.get(str(act), [0, 0.0, 0.0])
            stats.append((s_ / (n + 1.0), sd / (n + 1.0) ** 0.5))     # one pseudo-observation of 0 as the prior
        r2 = random.Random(seed ^ int(hashlib.md5(ctxkey.encode("utf-8")).hexdigest()[:4], 16))
        wins = [0, 0, 0]
        for _ in range(600):
            draw = [r2.gauss(m, s2) for m, s2 in stats]
            wins[draw.index(max(draw))] += 1
        return [x / 600.0 for x in wins], stats

    def decide(ctx):
        if mode == "fixed":
            return int((policy or {}).get("action", 0)), 1.0
        if mode == "uniform":
            a = rng.choice(WAIT_ACTIONS)
            return a, 1.0 / 3.0
        p_ts, _ = ts_probs(ctx["key"])
        if rng.random() < control:
            a = rng.choice(WAIT_ACTIONS)
        else:
            u, a, acc = rng.random(), 0, 0.0
            for i_, p_ in enumerate(p_ts):
                acc += p_
                if u <= acc:
                    a = i_
                    break
        prob = control / 3.0 + (1.0 - control) * p_ts[a]
        return a, max(prob, 1e-3)
    return decide


def another_worker_alive():
    try:
        with open(os.path.join(HERE, "state.json"), "r", encoding="utf-8") as f:
            st_ = json.load(f)
    except (OSError, ValueError):
        return None
    if st_.get("state") == "stopped":
        return None
    age = time.time() - float(st_.get("heartbeat_epoch", 0) or 0)
    return age if age < SINGLE_WORKER_S else None
RFC_BOSS_POS = {"61408": [-285, -54, -61], "61412": [-117, 71, -21], "61463": [-257, 173, -16], "61528": [-360, 198, -22]}

_state = {"state": "starting", "job": "", "detail": "", "failures_in_a_row": 0, "runs_today": 0, "since": time.time()}
_lock = threading.Lock()
_stop_beat = False


def log(msg):
    line = "%s %s" % (time.strftime("%Y-%m-%d %H:%M:%S"), msg)
    print(line, flush=True)
    try:
        with open(LOG_FILE, "a", encoding="utf-8") as f:
            f.write(line + "\n")
    except OSError:
        pass


def set_state(**kw):
    with _lock:
        _state.update(kw)


def write_state():
    with _lock:
        d = dict(_state)
    d["heartbeat"] = time.strftime("%Y-%m-%d %H:%M:%S")
    d["heartbeat_epoch"] = int(time.time())
    tmp = STATE_FILE + ".tmp"
    try:
        with open(tmp, "w", encoding="utf-8") as f:
            json.dump(d, f)
        os.replace(tmp, STATE_FILE)
    except OSError:
        pass


def beat():
    while not _stop_beat:
        write_state()
        time.sleep(30)


def read_caps():
    caps = dict(DEFAULT_CAPS)
    try:
        with open(CAPS, "r", encoding="utf-8") as f:
            caps.update(json.load(f))
    except (OSError, ValueError):
        pass
    return caps


# ---- panel ---------------------------------------------------------------------------------------------------------
def panel_get(path):
    with urllib.request.urlopen(PANEL + path, timeout=15) as r:
        return json.loads(r.read().decode("utf-8"))


def panel_post(path, body):
    req = urllib.request.Request(PANEL + path, data=json.dumps(body).encode("utf-8"), headers={"Content-Type": "application/json"}, method="POST")
    with urllib.request.urlopen(req, timeout=60) as r:
        return json.loads(r.read().decode("utf-8") or "{}")


def panel_state():
    try:
        return panel_get("/api/state")
    except Exception:
        return None


class ServerLost(Exception):
    """The world server container exited while a job was starting or running."""


def container_exited():
    s = panel_state()
    return bool(s) and (s.get("server_ctl") or {}).get("container") == "exited"


def capture_crash(why):
    """v31: save the crash facts BEFORE the server is restarted (a restart can wipe them). Read only: docker inspect, docker logs, the end of Server.log.
    Lines with a password or a database connection string are dropped. Never raises."""
    import subprocess
    out = []
    def run(args, tail=None):
        try:
            p = subprocess.run(args, capture_output=True, text=True, timeout=40)
            txt = (p.stdout or "") + (p.stderr or "")
        except Exception as e:
            return "could not run %s: %s" % (args[0], e)
        lines = [l for l in txt.splitlines() if "password" not in l.lower() and "databaseinfo" not in l.lower()]
        if tail:
            lines = lines[-tail:]
        return "\n".join(lines)
    try:
        os.makedirs(CAPTURE_DIR, exist_ok=True)
        out.append("crash capture %s, reason: %s" % (time.strftime("%Y-%m-%d %H:%M:%S"), why))
        ids_txt = run(["docker", "ps", "-a", "--filter", "name=wowrl-train-mop-worldserver", "-q"])
        ids = [] if ids_txt.startswith("could not run") else ids_txt.split()
        if not ids:
            out.append("no world server container found by docker ps (docker missing from PATH?)")
        for cid in ids[:1]:
            out.append("--- docker inspect ---")
            out.append(run(["docker", "inspect", "--format", "name={{.Name}} status={{.State.Status}} exit={{.State.ExitCode}} oom={{.State.OOMKilled}} "
                            "error={{.State.Error}} started={{.State.StartedAt}} finished={{.State.FinishedAt}} restarts={{.RestartCount}} "
                            "restart_policy={{.HostConfig.RestartPolicy.Name}} memlimit={{.HostConfig.Memory}}", cid]))
            out.append("--- docker logs --tail 300 ---")
            out.append(run(["docker", "logs", "--tail", "300", cid], tail=300))
        out.append("--- end of Server.log (last 60 lines) ---")
        try:
            with open(os.path.join(lib.LOGS, "Server.log"), "r", encoding="utf-8", errors="replace") as f:
                lines = f.read().splitlines()[-60:]
            out.append("\n".join(l for l in lines if "password" not in l.lower() and "databaseinfo" not in l.lower()))
        except OSError as e:
            out.append("could not read Server.log: %s" % e)
        path = os.path.join(CAPTURE_DIR, "crash_%s.txt" % time.strftime("%Y%m%d_%H%M%S"))
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write("\r\n".join("\n".join(out).split("\n")) + "\r\n")
        log("crash facts saved to %s" % path)
    except Exception as e:
        try:
            log("crash capture failed: %s" % e)
        except Exception:
            pass


def heal_server(why):
    """Press Start server through the panel, wait until the server is online. Raises Hold when it should not or cannot."""
    capture_crash(why)
    today = time.strftime("%Y-%m-%d")
    try:
        with open(HEAL_FILE, "r", encoding="utf-8") as f:
            st = json.load(f)
    except (OSError, ValueError):
        st = {}
    if st.get("date") != today:
        st = {"date": today, "n": 0, "last": st.get("last", 0), "times": st.get("times", [])}
    st.setdefault("times", [st["last"]] if st.get("last") else [])
    st["times"] = [t for t in st["times"] if time.time() - t < CRASH_WINDOW_S]
    if st["n"] >= MAX_RESTARTS_PER_DAY:
        raise Hold("the world server exited (%s) and the %d restarts allowed per day are used up" % (why, MAX_RESTARTS_PER_DAY))
    if len(st["times"]) >= CRASH_LIMIT - 1:
        raise Hold("the world server exited %d times within %d min, counting this one (%s); not restarting a crash loop" % (len(st["times"]) + 1, CRASH_WINDOW_S // 60, why))
    log("world server container exited (%s): pressing Start server (restart %d of %d today)" % (why, st["n"] + 1, MAX_RESTARTS_PER_DAY))
    set_state(state="restarting_server", detail=why)
    try:
        r = panel_post("/api/server", {"action": "start"})
    except Exception as e:
        raise Hold("could not press Start server (%s)" % e)
    if r.get("error"):
        raise Hold("the panel refused to start the server: %s" % r["error"])
    st["n"] += 1
    st["last"] = time.time()
    st["times"].append(st["last"])
    try:
        with open(HEAL_FILE, "w", encoding="utf-8") as f:
            json.dump(st, f)
    except OSError:
        pass
    t0 = time.time()
    while time.time() - t0 < HEAL_WAIT_S:
        time.sleep(15)
        s = panel_state()
        if s and s.get("server") == "online" and (s.get("versions") or {}).get("running"):
            log("world server online again after %d s" % (time.time() - t0))
            time.sleep(20)
            return
    raise Hold("the world server did not come back online within %d min after Start server" % (HEAL_WAIT_S // 60))


def last_run_end_epoch():
    last = 0
    try:
        with open(RUNS_FILE, "r", encoding="utf-8") as f:
            for line in f:
                try:
                    e = json.loads(line).get("ended_utc")
                    if e:
                        last = max(last, calendar.timegm(time.strptime(e, "%Y-%m-%dT%H:%M:%SZ")))
                except (ValueError, TypeError):
                    pass
    except OSError:
        pass
    return last


def wait_gap(gap_s):
    """v23: keep at least gap_s seconds between the end of the previous run and the next party build."""
    if gap_s <= 0:
        return
    left = last_run_end_epoch() + gap_s - time.time()
    if left > 0:
        set_state(state="pausing_between_runs", detail="%d s" % left)
        time.sleep(min(left, gap_s))


# ---- results -------------------------------------------------------------------------------------------------------
def read_results():
    rows = []
    try:
        with open(RESULTS, "r", encoding="utf-8") as f:
            for line in f:
                try:
                    rows.append(json.loads(line))
                except ValueError:
                    pass
    except OSError:
        pass
    return rows


def append_result(row):
    with open(RESULTS, "a", encoding="utf-8") as f:
        f.write(json.dumps(row) + "\n")
        f.flush()
        os.fsync(f.fileno())


def runs_today():
    today = time.strftime("%Y-%m-%d")
    return sum(1 for r in read_results() if r.get("date") == today)


def last_run_id():
    best = 0
    try:
        with open(RUNS_FILE, "r", encoding="utf-8") as f:
            for line in f:
                try:
                    best = max(best, int(json.loads(line).get("run_id", 0)))
                except (ValueError, TypeError):
                    pass
    except OSError:
        pass
    return best


def wait_run_record(after_id, timeout_s=180):
    t0 = time.time()
    while time.time() - t0 < timeout_s:
        try:
            with open(RUNS_FILE, "r", encoding="utf-8") as f:
                lines = f.readlines()[-6:]
            for line in reversed(lines):
                try:
                    d = json.loads(line)
                except ValueError:
                    continue
                if int(d.get("run_id", 0)) > after_id:
                    return d
        except OSError:
            pass
        time.sleep(3)
    return None


# ---- preparing the server and panel ---------------------------------------------------------------------------------
class Hold(Exception):
    pass


def free_gb():
    try:
        return shutil.disk_usage(os.path.splitdrive(HERE)[0] + "\\").free / 1e9
    except OSError:
        return 999.0


def version_ok(have, want):
    """v25: the module version is at least the wanted major.minor (0.19.0 satisfies a job that asks for 0.18); equal prefixes still pass."""
    h, w = str(have), str(want)
    if h.startswith(w):
        return True
    try:
        hv = tuple(int(x) for x in h.split(" ")[0].split(".")[:2])
        wv = tuple(int(x) for x in w.split(".")[:2])
        return hv >= wv
    except ValueError:
        return False


def prepare(caps, want_version):
    """Check the world is fit for a run. Raises Hold with a reason when it is not."""
    if os.path.exists(BUILD_LOCK):
        raise Hold("BUILD_LOCK file present")
    if free_gb() < caps["min_free_gb"]:
        raise Hold("less than %s GB free on the drive" % caps["min_free_gb"])
    t0 = time.time()
    s = panel_state()
    healed = False
    while s is None or s.get("server") != "online":
        if s and not healed and (s.get("server_ctl") or {}).get("container") == "exited":
            healed = True
            heal_server("found down when the job was about to start")
            s = panel_state()
            continue
        set_state(state="server_down", detail="panel or server not reachable")
        if time.time() - t0 > SERVER_DOWN_HOLD_S or os.path.exists(STOP):
            raise Hold("server or panel not reachable for %d min" % (SERVER_DOWN_HOLD_S // 60))
        time.sleep(60)
        s = panel_state()
    ctl = s.get("server_ctl") or {}
    if ctl.get("build") == "running":
        raise Hold("a server build is running")
    running = (s.get("versions") or {}).get("running") or ""
    if not version_ok(running, want_version):
        raise Hold("server runs module %r, the job wants %r" % (running, want_version))
    # the previous run's auto-run and run record can take a few minutes to wind down: wait, then hold
    t1 = time.time()
    while True:
        try:
            auto = panel_get("/api/autostate")
        except Exception:
            auto = {}
        s = panel_state() or s
        busy = bool(auto.get("running")) or "No active run" not in str(s.get("run", ""))
        if not busy:
            return s
        if time.time() - t1 > 300:
            if auto.get("running"):
                raise Hold("a panel auto-run is still active after 5 min (the worker never shares the server)")
            raise Hold("a run is still active after 5 min: %s" % str(s.get("run", ""))[:80])
        set_state(state="waiting_for_idle", detail="previous run winding down")
        time.sleep(10)


def ensure_setup(s, dungeon_key):
    """RFC selected and Dungeon Clear never enabled, through the panel (same buttons the user presses)."""
    r = panel_post("/api/setup", {"dungeon": dungeon_key, "level": "auto"})
    if r.get("error"):
        raise Hold("panel refused to select the dungeon: %s" % r["error"])
    if "Dungeon Clear off for new runs: ON" not in str(s.get("run", "")):
        r = panel_post("/api/cmd", {"name": "dcfree_on"})
        if r.get("error"):
            raise Hold("could not switch Dungeon Clear off for new runs: %s" % r["error"])
        s2 = panel_state() or {}
        if "Dungeon Clear off for new runs: ON" not in str(s2.get("run", "")):
            raise Hold("Dungeon Clear is not off for new runs after pressing No DC: on")


# ---- talking to the stream -------------------------------------------------------------------------------------------
def wait_connect(timeout_s=WAIT_RUN_S):
    t0 = time.time()
    last_err = ""
    n = 0
    while time.time() - t0 < timeout_s:
        n += 1
        if n % 4 == 0 and container_exited():
            raise ServerLost("the world server container exited while waiting for the run to start")
        link = RlLink()
        try:
            link.connect()
        except Exception as e:
            last_err = str(e)
            time.sleep(5)
            continue
        if link.hello.get("run_active"):
            return link
        link.close()
        time.sleep(5)
    raise RuntimeError("no run became active within %d s (%s)" % (timeout_s, last_err))


def read_until(link, pred, timeout_s=30):
    t0 = time.time()
    link.sock.settimeout(5.0)
    while time.time() - t0 < timeout_s:
        try:
            for m in link.messages():
                if pred(m):
                    return m
                if time.time() - t0 > timeout_s:
                    break
        except OSError:
            continue
    return None


def call(link, cmd, want=None, timeout_s=15, **f):
    """Send one order; collect its ack and (if want is given) the record of that type, whichever arrives first.
    Returns (ack, record). Other records are skipped."""
    time.sleep(0.4)
    link.order(cmd, **f)
    ack, rec = None, None
    t0 = time.time()
    link.sock.settimeout(5.0)
    while time.time() - t0 < timeout_s and (ack is None or (want and rec is None)):
        try:
            for m in link.messages():
                t = m.get("type")
                if t == "ack" and ack is None:
                    ack = m
                elif want and t == want and rec is None:
                    rec = m
                if ack is not None and (not want or rec is not None):
                    break
                if time.time() - t0 > timeout_s:
                    break
        except OSError:
            continue
    return ack or {}, rec


def order_ack(link, cmd, **f):
    return call(link, cmd, None, **f)[0]


def get_bosses(link):
    return call(link, "bosses", "bosses")


def get_where(link):
    return call(link, "where", "where")[1]


def probe_orders(link, wps, log_):
    """Gate probes for module 0.18: bosses order, goto path mode with result fields, too-far refusal."""
    out = {"ok": True, "notes": []}
    a, b = get_bosses(link)
    rows = (b or {}).get("bosses") or []
    if len(rows) != 4:
        out["ok"] = False
        out["notes"].append("bosses order returned %d rows, wanted 4" % len(rows))
    for r in rows:
        exp = RFC_BOSS_POS.get(str(r.get("e")))
        if exp is None or "x" not in r:
            out["ok"] = False
            out["notes"].append("boss %s has no known position" % r.get("e"))
        elif abs(r["x"] - exp[0]) > 6 or abs(r["y"] - exp[1]) > 6 or abs(r["z"] - exp[2]) > 12:
            out["ok"] = False
            out["notes"].append("boss %s position %s differs from %s" % (r.get("e"), (r["x"], r["y"], r["z"]), exp))
    w = get_where(link)
    if not w:
        out["ok"] = False
        out["notes"].append("no where record")
        return out
    pos = (w["x"], w["y"], w["z"])
    far = order_ack(link, "goto", x=round(pos[0] + 450, 1), y=round(pos[1], 1), z=round(pos[2], 1), path=1)
    if far.get("ok") or "far" not in str(far.get("msg", "")):
        out["ok"] = False
        out["notes"].append("a 450 yd goto was not refused as too far: %s" % far)
    cand = [p for p in wps if 12 <= lib.d3(pos, p) <= 60]
    if not cand:
        out["notes"].append("no waypoint 12 to 60 yd away to test a short path goto")
        out["ok"] = False
        return out
    tgt = cand[0]
    a = order_ack(link, "goto", x=round(tgt[0], 1), y=round(tgt[1], 1), z=round(tgt[2], 1), path=1)
    if not a.get("ok"):
        out["ok"] = False
        out["notes"].append("short path goto refused: %s" % a)
        return out
    d = read_until(link, lambda m: m.get("type") == "goto_done", 90)
    if not d:
        out["ok"] = False
        out["notes"].append("short path goto never finished")
        return out
    out["goto_done"] = d
    for k in ("walked_yd", "straight_yd", "combat_seen", "path", "elapsed_ms", "bots_alive"):
        if k not in d:
            out["ok"] = False
            out["notes"].append("goto_done lacks %s" % k)
    if d.get("result") != "arrived":
        out["ok"] = False
        out["notes"].append("short path goto ended as %s" % d.get("result"))
    return out


# ---- one run ---------------------------------------------------------------------------------------------------------
def summarize_legs(legs):
    keep = ("idx", "target", "result", "walked_yd", "straight_yd", "elapsed_ms", "combat_seen", "combat_s", "bots_alive", "bots_in_combat", "bots_with_target")
    return [{k: l.get(k) for k in keep} for l in legs]


def do_run(job, caps):
    kind = job["kind"]
    params = job.get("params", {})
    want = job.get("requires_module", "0.18")
    s = prepare(caps, want)
    ensure_setup(s, params.get("dungeon", "rfc"))
    route_id = str(params.get("route_run", "1797477369"))
    spacing = float(params.get("spacing", 10.0))
    wait_gap(max(PRE_RUN_GAP_S, int(params.get("pre_run_gap_s", PRE_RUN_GAP_S))))
    pre = last_run_id()
    r = panel_post("/api/auto", {"n": 1})
    if r.get("error"):
        raise RuntimeError("panel auto-run refused: %s" % r["error"])
    set_state(state="waiting_for_run", detail=job["id"])
    link = wait_connect()
    version = str(link.hello.get("version", ""))
    res, legs, probe = {}, [], None
    try:
        if not version_ok(version, want):
            raise RuntimeError("stream reports module %r, wanted %r" % (version[:12], want))
        set_state(state="driving", detail=job["id"])
        hard = int(caps["run_hard_limit_s"] * 1000)
        pr = lib.Params(**{k: params[k] for k in ("quiet_ms", "loot_wait_s", "rest_hp", "rest_mana") if k in params})
        if kind == "gate":
            wps = lib.load_waypoints(route_id, 10.0)
            probe = probe_orders(link, wps, log)
            res = lib.run_replay(link, wps, pr, log=log, hard_limit_ms=hard, end_when_done=True, legs=legs, path_mode=False)
        elif kind == "rfc_replay":
            wps = lib.load_waypoints(route_id, spacing)
            res = lib.run_replay(link, wps, pr, log=log, hard_limit_ms=hard, end_when_done=True, legs=legs, path_mode=bool(params.get("path", False)))
            res["waypoints_used"] = len(wps)
        elif kind == "rfc_boss2boss":
            a, b = get_bosses(link)
            pos = {str(r_["e"]): (r_["x"], r_["y"], r_["z"]) for r_ in (b or {}).get("bosses", []) if "x" in r_}
            order = [str(e) for e in params.get("order", ["61408", "61412", "61528", "61463"])]
            if any(e not in pos for e in order):
                raise RuntimeError("bosses order lacks a position for one of %s" % order)
            wps = [pos[e] for e in order]
            sb = int(params.get("stop_bosses", 0))      # v21: >0 = wait for that many boss kills, then end the run
            deadline = int(min(float(params.get("deadline_s", caps["run_hard_limit_s"] - 30)), caps["run_hard_limit_s"]) * 1000)
            events = []
            decisions = []
            pol = params.get("wait_policy")
            arms, pr, pol, cannon_p, halt_p = draw_arms(job, params, pr, pol)
            if arms:
                log("arms: %s" % json.dumps(arms))
            free_ack = None
            if arms.get("free", {}).get("arm"):
                try:
                    free_ack = order_ack(link, "free_healer", on=1)
                except Exception as e_:
                    free_ack = {"error": str(e_)[:120]}
                log("free_healer order: %s" % json.dumps(free_ack, default=str)[:200])
            decide = make_decider(pol, job["id"], wait_table()) if pol else None
            res = lib.run_replay(link, wps, pr, log=log, hard_limit_ms=deadline, end_when_done=True, legs=legs, path_mode=True, resnap=False, start_idx=0,
                                 stop_bosses=sb, hold_for_bosses=bool(sb), low_hp_stop=bool(params.get("low_hp_stop", sb == 0)),
                                 events=events, watchdog_s=int(params.get("watchdog_s", 90)),
                                 sweep=params.get("sweep") or None, sweep_after_s=int(params.get("sweep_after_s", 12)), sweep_dwell_s=int(params.get("sweep_dwell_s", 10)),
                                 stuck_combat_s=int(params.get("stuck_combat_s", 30)), mobless_s=int(params.get("mobless_s", 45)),
                                 decide=decide, decisions=decisions, wait_cap_s=float(params.get("wait_cap_s", 20)), wait_budget_s=float(params.get("wait_budget_s", 90)),
                                 near_yd=float(params.get("near_yd", 20)), healer_slot=int(params.get("healer_slot", 1)),
                                 stuck_table=(params.get("stuck_table") or DEFAULT_STUCK_TABLE) if pol else None,
                                 cannon=cannon_p, then_goto=params.get("then_goto") or None, halt=halt_p)
            res["decisions"] = decisions
            res["wait_policy"] = pol
            res["arms"] = arms
            res["free_healer_ack"] = free_ack
            res["order"] = order
            res["events"] = events[:200]
            res["params_used"] = pr.as_dict()
        else:
            raise RuntimeError("unknown job kind %r" % kind)
    finally:
        link.close()
    rec = wait_run_record(pre, 180)
    return version, res, legs, probe, rec


def save_decisions(job, row, res):
    """Append one line per decision of this run to wait_decisions.jsonl. 'valid' = the run is a valid DC-free run."""
    ds = res.get("decisions") or []
    if not ds:
        return
    try:
        with open(DECISIONS_FILE, "a", encoding="utf-8") as f:
            for d in ds:
                if "tank_min_hp" not in d:
                    continue
                x = dict(d)
                x.pop("min_hp", None)
                x.pop("dead", None)
                x.update({"job_id": job["id"], "run_id": row.get("run_id"), "script": "v32", "policy": res.get("wait_policy"), "arms": res.get("arms"),
                          "valid": bool(row.get("valid")), "reward": round(wait_reward(d), 3), "date": row.get("date")})
                f.write(json.dumps(x) + "\n")
    except OSError as e:
        log("could not write decisions: %s" % e)


def classify(job, version, res, legs, probe, rec, caps):
    failure, why = False, ""
    if rec is None:
        failure, why = True, "no run record appeared"
    else:
        if not version_ok(rec.get("version", ""), job.get("requires_module", "0.18")):
            failure, why = True, "run record shows another module version"
        if not rec.get("dc_free"):
            failure, why = True, "run was not DC-free"
        if rec.get("invalid"):
            failure, why = True, "run marked invalid by the module (whole-party exit)"
    row = {
        "job_id": job["id"], "kind": job["kind"], "group": job.get("group", ""), "cell": job.get("cell", ""),
        "params": job.get("params", {}), "date": time.strftime("%Y-%m-%d"), "ts": time.strftime("%Y-%m-%d %H:%M:%S"),
        "version": version[:12], "script": "v32", "valid": not failure, "failure": failure, "failure_why": why,
        "run_id": (rec or {}).get("run_id"), "reason": (rec or {}).get("reason"), "seconds": (rec or {}).get("seconds"),
        "bosses": (rec or {}).get("bosses_killed"), "bosses_total": (rec or {}).get("bosses_total"),
        "deaths": (rec or {}).get("deaths"), "trash": (rec or {}).get("trash_killed"),
        "driver": {k: v for k, v in res.items() if k not in ("dead", "decisions")}, "dead_slots": res.get("dead"),
        "party": (rec or {}).get("party"), "end_code": res.get("end_code"), "decisions_n": len(res.get("decisions") or []),
        "legs": summarize_legs(legs), "stalls": summarize_legs([l for l in legs if l.get("result") != "arrived"]),
    }
    if probe is not None:
        row["probe"] = probe
        if not probe.get("ok"):
            row["failure"], row["valid"], row["failure_why"] = True, False, "gate probe failed: %s" % "; ".join(probe.get("notes", []))
    if job["kind"] == "gate" and not row["failure"]:
        ok = row["reason"] == "complete" and row["bosses"] == 4 and row["deaths"] == 0 and 385 <= float(row["seconds"] or 0) <= 535
        row["gate_pass"] = ok
        if not ok:
            row["failure"], row["valid"], row["failure_why"] = True, False, "control run outside 4/4, 0 deaths, 385 to 535 s"
    return row


def check_controls(job):
    """Pre-registered rule: every control result of the group is complete, 4/4, 0 deaths, at most 520 s."""
    group = job.get("params", {}).get("group", "")
    ctl = [r for r in read_results() if r.get("group") == group and str(r.get("cell", "")).startswith("ctl")]
    bad = [r["job_id"] for r in ctl if not (r.get("valid") and r.get("reason") == "complete" and r.get("bosses") == 4
                                           and r.get("deaths") == 0 and float(r.get("seconds") or 9999) <= 520)]
    if not ctl:
        return False, "no control results in group %r" % group
    if bad:
        return False, "controls degraded: %s" % ", ".join(bad)
    return True, "%d controls fine" % len(ctl)


# ---- the loop ----------------------------------------------------------------------------------------------------------
def next_job_file():
    names = sorted(n for n in os.listdir(PENDING) if n.endswith(".json"))
    return names[0] if names else None


def recover_running():
    for n in os.listdir(RUNNING):
        jid = n[:-5]
        if any(r.get("job_id") == jid or n.startswith(str(r.get("job_id"))) for r in read_results()):
            os.replace(os.path.join(RUNNING, n), os.path.join(DONE, n))
        else:
            os.replace(os.path.join(RUNNING, n), os.path.join(PENDING, n))
            log("recovered %s back to pending (no result was written)" % n)


def hold(reason):
    log("HELD: %s  (create RESUME to continue, STOP to quit)" % reason)
    set_state(state="held", detail=reason)
    while not os.path.exists(RESUME) and not os.path.exists(STOP):
        time.sleep(10)
    if os.path.exists(RESUME):
        try:
            os.remove(RESUME)
        except OSError:
            pass
        set_state(state="idle", detail="resumed", failures_in_a_row=0)
        log("resumed")


def main():
    global _stop_beat
    for d in (PENDING, RUNNING, DONE, FAILED):
        os.makedirs(d, exist_ok=True)
    if not os.path.exists(CAPS):
        with open(CAPS, "w", encoding="utf-8") as f:
            json.dump(DEFAULT_CAPS, f, indent=1)
    age = another_worker_alive()
    if age is not None:
        print("Another worker is running (its heartbeat is %d s old). Close its window, or wait %d s after closing it, then start this one again." % (age, SINGLE_WORKER_S))
        log("not started: another worker's heartbeat is %d s old" % age)
        return 2
    threading.Thread(target=beat, daemon=True).start()
    recover_running()
    # v22: jobs left in queue\staged_v21 or queue\staged_v22 move to pending when this worker starts (older workers never look there)
    for sd in ("staged_v21", "staged_v22", "staged_v24", "staged_v25", "staged_v26", "staged_v27", "staged_v28", "staged_v29", "staged_v30", "staged_v31", "staged_v32"):
        staged = os.path.join(HERE, "queue", sd)
        if os.path.isdir(staged):
            for n in sorted(x for x in os.listdir(staged) if x.endswith(".json")):
                os.replace(os.path.join(staged, n), os.path.join(PENDING, n))
                log("staged job %s moved to pending" % n)
    log("worker v32 started; results in %s" % RESULTS)
    failures = 0
    requeues = {}
    while True:
        if os.path.exists(STOP):
            set_state(state="stopped", detail="STOP file")
            log("STOP file found; exiting")
            break
        caps = read_caps()
        name = next_job_file()
        set_state(runs_today=runs_today(), failures_in_a_row=failures)
        if not name:
            set_state(state="idle", detail="queue empty", job="")
            time.sleep(30)
            continue
        if runs_today() >= caps["max_runs_per_day"]:
            set_state(state="cap_reached", detail="max_runs_per_day %s" % caps["max_runs_per_day"])
            time.sleep(300)
            continue
        src = os.path.join(PENDING, name)
        try:
            with open(src, "r", encoding="utf-8") as f:
                job = json.load(f)
            job["id"] = job.get("id") or name[:-5]
        except (OSError, ValueError) as e:
            log("bad job file %s: %s" % (name, e))
            os.replace(src, os.path.join(FAILED, name))
            continue
        os.replace(src, os.path.join(RUNNING, name))
        set_state(job=job["id"], state="starting_job", detail=job.get("kind", ""))
        log("job %s (%s)" % (job["id"], job.get("kind")))
        dest = DONE
        try:
            if job["kind"] == "check_controls":
                ok, why = check_controls(job)
                log("check_controls: %s" % why)
                append_result({"job_id": job["id"], "kind": "check_controls", "date": time.strftime("%Y-%m-%d"), "ts": time.strftime("%Y-%m-%d %H:%M:%S"), "ok": ok, "why": why})
                if not ok:
                    os.replace(os.path.join(RUNNING, name), os.path.join(DONE, name))
                    hold(why)
                    continue
            else:
                version, res, legs, probe, rec = do_run(job, caps)
                row = classify(job, version, res, legs, probe, rec, caps)
                append_result(row)
                save_decisions(job, row, res)
                log("result: valid=%s reason=%s seconds=%s bosses=%s deaths=%s stalls=%d %s" % (row["valid"], row["reason"], row["seconds"], row["bosses"], row["deaths"], len(row["stalls"]), row["failure_why"]))
                if row["failure"]:
                    failures += 1
                    if job["kind"] == "gate":
                        os.replace(os.path.join(RUNNING, name), os.path.join(FAILED, name))
                        hold("gate failed: %s" % row["failure_why"])
                        failures = 0
                        continue
                else:
                    failures = 0
        except Hold as h:
            os.replace(os.path.join(RUNNING, name), os.path.join(PENDING, name))
            hold(str(h))
            continue
        except Exception as e:
            if isinstance(e, ServerLost) or container_exited():
                # infrastructure, not a result: restart the server and put the job back (at most MAX_REQUEUES times)
                requeues[job["id"]] = requeues.get(job["id"], 0) + 1
                log("job %s cut off by a world server exit (%s); requeue %d of %d" % (job["id"], str(e)[:80], requeues[job["id"]], MAX_REQUEUES))
                back = requeues[job["id"]] <= MAX_REQUEUES
                try:
                    os.replace(os.path.join(RUNNING, name), os.path.join(PENDING if back else FAILED, name))
                except OSError:
                    pass
                try:
                    heal_server("job %s" % job["id"])
                except Hold as h:
                    hold(str(h))
                continue
            log("job %s failed: %s" % (job["id"], e))
            log(traceback.format_exc())
            append_result({"job_id": job["id"], "kind": job.get("kind"), "group": job.get("group", ""), "cell": job.get("cell", ""), "date": time.strftime("%Y-%m-%d"),
                           "ts": time.strftime("%Y-%m-%d %H:%M:%S"), "valid": False, "failure": True, "failure_why": "script error: %s" % e})
            failures += 1
            dest = FAILED
        try:
            os.replace(os.path.join(RUNNING, name), os.path.join(dest, name))
        except OSError:
            pass
        set_state(failures_in_a_row=failures)
        if failures >= caps["hold_after_failures"]:
            failures = 0
            hold("%d failures in a row" % caps["hold_after_failures"])
        time.sleep(10)
    _stop_beat = True
    write_state()
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        log("interrupted")
        sys.exit(1)
