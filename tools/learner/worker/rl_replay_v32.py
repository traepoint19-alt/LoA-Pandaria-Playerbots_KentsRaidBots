r"""Route replay as a library (used by rl_route_replay.py and rl_learner.py). Needs server module 0.12 or later.
v32 (2026-12-29, copy of rl_replay_v30.py, which is unchanged): the halt dict gets two optional keys. spread_yd (default 0 = off): while the tank walks and nothing is in combat, if any living party member is more than spread_yd yards from the tank, the tank stops and the party regroups exactly like a halt (wait until everyone is within near_yd, rest to rest_hp / rest_mana); spread_gap_s (default 10): at least this many seconds between two spread halts, so a stuck bot cannot cause a stop loop. foe_halt (default 1): 0 turns off the old halt for idle listed packs, so only the spread rule acts. Spread halts count in halt_max and are listed in the result key halts with why="spread". v30 (2026-12-26, copy of rl_replay_v28.py, which is unchanged): new option halt. While the tank walks (main route legs and cannon legs) and an idle listed pack (foes[] k=1, not in combat) comes within halt_yd yards, the tank stops, the party regroups (wait until everyone is within near_yd and nothing is lootable) and rests to rest_hp / rest_mana, and only then walks on and pulls. Each pack is halted for once. Result key halts lists every halt.
v28 (2026-12-25, copy of rl_replay_v27.py, which is unchanged): before the cannon fires, the party first pulls the idle trash pack that stands about 12 to 16 yd from the cannon spot (cannon key prepull_yd), fights and rests, returns to the spot, and only then sends `use`. Job deadlines can go up to the raised caps.json limit. then_goto may list several points (Boss 4, then Cookie).
v27 (2026-12-25, copy of rl_replay_v26.py, which is unchanged): the cannon walk groups up before every leg (wait until the party is within near_yd and nothing waits to be looted: cannon keys wait_action, wait_cap_s, wait_budget_s) and rests between pulls (cannon keys rest_hp, rest_mana), because in v26 jobs 211 and 212 the healer died on the third pack after Foe Reaper. v26 (2026-12-25, copy of rl_replay_v25.py, which is unchanged): the cannon step (needs module 0.19): after the last boss of the test dies, walk to the Defias Cannon, check the object list (gos[]), send one `use`, wait for the door to open, then optionally walk on (then_goto). v25 (2026-12-25): hang fix (mobless_s, hard limit inside waits). v24 (2026-12-24, copy of rl_replay_v22.py, which is unchanged): a decision before each move on (go now, wait for the healer, wait for everyone: `decide`), a stuck action table (`stuck_table`: retry, re-path, sweep or abort) with every call logged, boss_engaged events, an end code. v22 (2026-12-24, copy of rl_replay_v21.py, which is unchanged): adds the sweep (probe points visited when a boss stays asleep). v21 (2026-12-24, copy of rl_replay_v2.py; the old file is unchanged): run_replay gets low_hp_stop, hold_for_bosses, events, watchdog_s. Defaults keep the v2 behaviour.

    wps = load_waypoints(run_id, spacing)
    result = run_replay(link, wps, Params(), log=print)

The tank is driven by 'goto' orders along the waypoints with Dungeon Clear paused; fights are left to the bots.
Parameters the learner may change (Params):
  spacing     yards between waypoints when the route is thinned from the recorded path (6..16)
  quiet_ms    game ms without any combat before the party moves on again (2000..9000)
  loot_wait_s extra seconds to stand still after each fight so the bots can loot (0..12)
  rest_hp     the party waits until every member's health is at least this percent (0..90)
  rest_mana   the same for the mana users' mana (0..90)
Rest waits last at most REST_MAX_S seconds per fight. Standard library only.
"""
import json
import math
import os
import socket
import time

LOGS = os.environ.get("RL_LOGS_DIR", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "server", "logs"))
LOW_HP = 30.0
TOTAL_MS = 1_500_000
MAX_FAILS = 3
REST_MAX_S = 40
MANA_CLASSES = {2, 5, 7, 8, 9, 11}      # paladin, priest, shaman, mage, warlock, druid


class Params:
    BOUNDS = {"spacing": (6.0, 16.0), "quiet_ms": (2000.0, 9000.0), "loot_wait_s": (0.0, 12.0),
              "rest_hp": (0.0, 90.0), "rest_mana": (0.0, 90.0)}
    DEFAULTS = {"spacing": 10.0, "quiet_ms": 4000.0, "loot_wait_s": 0.0, "rest_hp": 0.0, "rest_mana": 0.0}

    def __init__(self, **kw):
        self.v = dict(self.DEFAULTS)
        for k, x in kw.items():
            if k not in self.BOUNDS:
                raise KeyError(k)
            lo, hi = self.BOUNDS[k]
            self.v[k] = min(hi, max(lo, float(x)))

    def __getattr__(self, k):
        try:
            return self.__dict__["v"][k]
        except KeyError:
            raise AttributeError(k)

    def as_dict(self):
        return {k: round(x, 2) for k, x in self.v.items()}


def d3(a, b):
    return math.sqrt((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2)


def pick_run(want=""):
    best = None
    with open(os.path.join(LOGS, "rl_runs.jsonl"), "r", encoding="utf-8") as f:
        for line in f:
            try:
                r = json.loads(line)
            except ValueError:
                continue
            if want:
                if str(r.get("run_id")) == want:
                    return r
                continue
            if r.get("reason") != "complete" or r.get("deaths") != 0 or r.get("dungeon_key") != "rfc":
                continue
            if r.get("grade_version") not in (2, 3) or "client_" in str(r.get("reason")):
                continue
            if not os.path.exists(os.path.join(LOGS, "rl_trace", "run_%s.jsonl" % r["run_id"])):
                continue
            # the route source must be a Dungeon Clear run, not an earlier replay (replays have a 'replay' marker in the id list)
            if str(r["run_id"]) in REPLAY_IDS_FILE_IDS():
                continue
            if best is None or r["seconds"] < best["seconds"]:
                best = r
    return best


def REPLAY_IDS_FILE_IDS():
    """Run ids that were driven by replays (recorded by rl_learner / rl_route_replay) so they are never used as the route source."""
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), "replay_run_ids.txt")
    try:
        with open(p, "r", encoding="utf-8") as f:
            return set(x.strip() for x in f if x.strip())
    except OSError:
        return set()


def mark_replay_run(run_id):
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), "replay_run_ids.txt")
    with open(p, "a", encoding="utf-8") as f:
        f.write("%s\n" % run_id)


def load_waypoints(run_id, spacing=10.0):
    pts = []
    with open(os.path.join(LOGS, "rl_trace", "run_%s.jsonl" % run_id), "r", encoding="utf-8") as f:
        for line in f:
            if '"type":"s"' not in line:
                continue
            try:
                d = json.loads(line)
            except ValueError:
                continue
            bots = d.get("bots") or []
            if not bots or not bots[0].get("alive", 1):
                continue
            pts.append((bots[0]["x"], bots[0]["y"], bots[0]["z"]))
    wps = []
    for p in pts:
        if not wps or d3(p, wps[-1]) >= spacing:
            wps.append(p)
    return wps


def run_replay(link, wps, params, log=print, route_seconds=None, stop_bosses=0, scaffold_log=False,
               path_mode=False, resnap=True, hard_limit_ms=None, end_when_done=False, legs=None, start_idx=None,
               low_hp_stop=True, hold_for_bosses=False, events=None, watchdog_s=90,
               sweep=None, sweep_after_s=12, sweep_dwell_s=10, stuck_combat_s=0, mobless_s=0,
               decide=None, decisions=None, wait_cap_s=20, wait_budget_s=90, near_yd=20.0, healer_slot=1, stuck_table=None,
               cannon=None, then_goto=None, halt=None):
    """Worker copy of the replay. Extra options (all default to the old behaviour):
    path_mode: send goto with "path":1 (module 0.18+). resnap=False: after a fight keep the same target (boss-to-boss mode),
    and a stuck or timed-out leg is retried, not skipped. hard_limit_ms: stop driving after this much game time.
    low_hp_stop: False = tank health under 30% is only logged (seconds below 30% in low_s), the run ends on a death, a stall or the time limit. hold_for_bosses: with stop_bosses, after the last waypoint keep waiting until that many bosses are dead (ends as no engagement after watchdog_s seconds without combat). events: list that receives leg_start, interrupted, tank_low, tank_ok, waiting_for_boss records.
    sweep: list of [x,y,z] probe points (v22). When hold_for_bosses is waiting and nothing has been in combat for sweep_after_s seconds, the tank is sent to the next probe point (path goto), waits sweep_dwell_s seconds there, then the next, until a fight starts or the points run out. The points are scaffolding for a gate mechanic (Foe Reaper wakes only after the Defias Watchers die), not learned behaviour.
    stuck_combat_s: (v22) when a bot keeps its in-combat flag but NO bot has a target for this many seconds, in_combat() reports False (event combat_flag_stuck, counted in result key stuck_flags); 0 = off. Run 1798157397 (064) waited 600 s on such a flag.
    decide (v24): function(ctx) -> (action, probability). Called once before each move on (at the start and after every fight): action 0 = go now, 1 = wait until the healer is within near_yd yards of the tank and has no loot pending, 2 = wait until every living bot is within near_yd and none has loot pending. A wait lasts at most wait_cap_s seconds, and all waits of a run together at most wait_budget_s seconds (after that the decision is forced to 0 and marked forced). decisions: list that receives one record per decision, closed with the outcome of the segment up to the next decision (tank_min_hp, deaths, seg_s, waited_s). stuck_table (v24): list of actions for the 1st, 2nd, ... failed leg in a row: retry, repath (step back about 15 yd toward where the tank was 20 s ago, then retry), skip, sweep_or_abort (last leg with a sweep list: go on to the waiting-for-boss phase where the sweep runs; otherwise end the run as stuck). After the table is used up the run ends as stuck. None = the old rule (MAX_FAILS).
    cannon (v26, module 0.19): dict {"go": cannon object entry, "door": door object entry or None, "spot": [x,y,z], "door_wait_s": 30}. When the run stops because stop_bosses were killed, the tank first waits for the fight to end, walks to spot (path goto, up to 3 tries), checks that the cannon is listed in the sample's gos[] within 8 yd (else walks to the listed position), sends ONE `use` order, then waits up to door_wait_s seconds for the door object to show go state 2 (open), then waits for the fight with the summoned Squallshapers to end. Result key `cannon` records every stage. then_goto: optional list of [x,y,z] points to walk to afterwards (fights are left to the bots); a failure there is only noted (cannon.then_fail).
    v27 cannon keys (all optional): wait_action (0 off, 1 healer, 2 everyone; default 2), wait_cap_s (longest single wait, default 20), wait_budget_s (all cannon waits together, default 150), rest_hp / rest_mana (rest after each fight until every living member is at least this percent, only during the cannon step).
    v28 cannon keys (optional): prepull_yd (0 = off; else pull every listed trash creature (foes[] k=1) that is out of combat and within this many yards of the tank at the cannon spot, by walking to it), prepull_max (most pulls, default 3). Result keys in cannon: prepulls, prepull_target, prepull_fail, foes_left, foes_at_use.
    halt (v30): dict {"halt_yd": 35, "halt_max": 12, "rest_hp": 90, "rest_mana": 80, "wait_action": 2, "wait_cap_s": 20, "wait_budget_s": 240} or None (off). See the v30 line at the top of the file.
    start_idx: first target (default: the one nearest to the tank). end_when_done: send end_run when the driving stops for any reason except the run having ended. legs: list that receives every goto_done record."""
    if hard_limit_ms is None:
        hard_limit_ms = TOTAL_MS
    it = link.messages()
    st = {"s": None, "where": None, "done": None, "acks": [], "result": None, "evs": []}
    last_order = [0.0]
    sm = {"min_hp": 100.0, "dead": [], "why": "", "reached": 0, "t_start": None, "t_end": None,
          "bosses": 0, "trash0": None, "trash": 0, "fights": 0, "rest_s": 0.0, "loot_s": 0.0, "low_s": 0.0, "low_since": None, "probes": 0, "stuck_flags": 0,
          "waited_s": 0.0, "final_stuck": 0, "stuck_calls": 0, "cannon": None, "halts": []}
    cf = {"since": None, "hit": False, "msince": None}
    lim = {"t0": None}      # v25: run start time, so waits can honour hard_limit_ms
    dstate = {"seg": None, "n": 0}
    seen_boss = set()
    pos_hist = []

    def ev(kind, **f):
        if events is not None and len(events) < 400:
            s_ = st["s"]
            events.append(dict(f, e=kind, t=(s_["t"] // 1000 if s_ else None)))

    def note(s):
        bots = s.get("bots", [])
        if sm["t_start"] is None:
            sm["t_start"] = s["t"]
            sm["trash0"] = s.get("trash_done", 0)
        sm["t_end"] = s["t"]
        sm["bosses"] = s.get("bosses_done", 0)
        sm["trash"] = s.get("trash_done", 0) - sm["trash0"]
        sg = dstate["seg"]
        if sg is not None and bots:
            sg["min_hp"] = min(sg["min_hp"], bots[0].get("hp", 100.0))
            for b in bots:
                if not b.get("alive", 1) and b["i"] not in sg["dead"]:
                    sg["dead"].append(b["i"])
        for m in s.get("mobs", []) or []:
            if m.get("boss") and m.get("cmb") and m.get("e") not in seen_boss and len(seen_boss) < 12:
                seen_boss.add(m.get("e"))
                ev("boss_engaged", e=m.get("e"), hp=round(m.get("hp", 0)))
        if bots and (not pos_hist or s["t"] - pos_hist[-1][0] >= 1000):
            pos_hist.append((s["t"], bots[0].get("x", 0), bots[0].get("y", 0), bots[0].get("z", 0)))
            if len(pos_hist) > 60:
                del pos_hist[0]
        for b in bots:
            if not b.get("alive", 1) and b["i"] not in sm["dead"]:
                sm["dead"].append(b["i"])
        if bots:
            h0 = bots[0].get("hp", 100.0)
            sm["min_hp"] = min(sm["min_hp"], h0)
            if h0 < LOW_HP:
                if sm["low_since"] is None:
                    sm["low_since"] = s["t"]
                    ev("tank_low", hp=round(h0, 1), x=round(bots[0].get("x", 0)), y=round(bots[0].get("y", 0)), z=round(bots[0].get("z", 0)))
            elif sm["low_since"] is not None:
                sm["low_s"] += (s["t"] - sm["low_since"]) / 1000.0
                sm["low_since"] = None
                ev("tank_ok", hp=round(h0, 1))

    def pump():
        """Read one record. False when the stream closed, or went silent for 30 s (a run sends two samples a second)."""
        nonlocal it
        try:
            m = next(it)
        except StopIteration:
            return False
        except socket.timeout:
            it = link.messages()          # the generator died with the timeout; the buffer is kept in the link
            return False
        t = m.get("type")
        if t == "s":
            st["s"] = m
            note(m)
        elif t == "where":
            st["where"] = m
        elif t == "goto_done":
            st["done"] = m
        elif t == "ack":
            st["acks"].append(m)
        elif t == "result":
            st["result"] = m
        elif t == "ev":
            if len(st["evs"]) < 400:
                st["evs"].append(m)
        return True

    def ask(cmd, **f):
        a = {}
        for _ in range(3):
            gap = 0.35 - (time.time() - last_order[0])
            if gap > 0:
                time.sleep(gap)
            st["acks"].clear()
            link.order(cmd, **f)
            last_order[0] = time.time()
            while not st["acks"]:
                if not pump():
                    raise RuntimeError("stream closed")
            a = st["acks"].pop(0)
            if "too fast" not in str(a.get("msg", "")):
                return a
        return a

    def where():
        st["where"] = None
        a = ask("where")
        if not a.get("ok"):
            raise RuntimeError("where refused: %s" % a.get("msg"))
        while st["where"] is None:
            if not pump():
                raise RuntimeError("stream closed")
        return st["where"]

    def danger():
        if sm["dead"]:
            return "a bot died"
        if low_hp_stop and sm["min_hp"] < LOW_HP:
            return "tank health under %d%%" % LOW_HP
        return ""

    def in_combat():
        s = st["s"]
        if not s:
            return False
        bots_ = s.get("bots", [])
        if not any(b.get("cmb") for b in bots_):
            cf["since"] = None
            cf["msince"] = None
            cf["hit"] = False
            return False
        if stuck_combat_s:
            # v25: no listed mob in combat for mobless_s seconds also counts as a stuck flag, even if a bot has a target
            # (runs 108 and 129 hung 10 min: the healer held target 48441, which is not in the known mob list).
            if mobless_s and not any(m.get("cmb") for m in s.get("mobs", [])):
                if cf.get("msince") is None:
                    cf["msince"] = s["t"]
                if s["t"] - cf["msince"] >= mobless_s * 1000:
                    if not cf["hit"]:
                        cf["hit"] = True
                        sm["stuck_flags"] += 1
                        ev("combat_flag_stuck", s=mobless_s, mobless=1)
                    return False
            else:
                cf["msince"] = None
            if any(b.get("tgt") for b in bots_):
                cf["since"] = None
                cf["hit"] = False
            else:
                if cf["since"] is None:
                    cf["since"] = s["t"]
                if s["t"] - cf["since"] >= stuck_combat_s * 1000:
                    if not cf["hit"]:
                        cf["hit"] = True
                        sm["stuck_flags"] += 1
                        ev("combat_flag_stuck", s=stuck_combat_s)
                    return False
        return True

    def hold(ms):
        """Wait ms of game time; returns a stop reason or ''."""
        s0 = st["s"]["t"] if st["s"] else None
        while True:
            if st["result"]:
                return "run ended"
            if not pump():
                return "run ended" if st["result"] else "stream silent"
            if st["result"]:
                return "run ended"
            s = st["s"]
            if not s:
                continue
            if danger():
                return danger()
            if lim["t0"] is not None and s["t"] - lim["t0"] >= hard_limit_ms:
                return "time limit"
            if s0 is None:
                s0 = s["t"]
            if s["t"] - s0 >= ms:
                return ""

    def wait_quiet():
        quiet_since = None
        while True:
            if st["result"]:
                return "run ended"
            if not pump():
                return "run ended" if st["result"] else "stream silent"
            if st["result"]:
                return "run ended"
            s = st["s"]
            if not s:
                continue
            if danger():
                return danger()
            if lim["t0"] is not None and s["t"] - lim["t0"] >= hard_limit_ms:
                return "time limit"
            if in_combat():
                quiet_since = None
            else:
                if quiet_since is None:
                    quiet_since = s["t"]
                if s["t"] - quiet_since >= params.quiet_ms:
                    return ""

    def party_ready():
        s = st["s"]
        if not s:
            return False
        for b in s.get("bots", []):
            if b.get("alive", 1) and b.get("hp", 100) < params.rest_hp:
                return False
            if b.get("alive", 1) and b.get("cls") in MANA_CLASSES and b.get("pw", 100) < params.rest_mana:
                return False
        return True

    def rest_and_loot():
        if params.loot_wait_s > 0:
            t0 = st["s"]["t"] if st["s"] else 0
            why = hold(int(params.loot_wait_s * 1000))
            sm["loot_s"] += (st["s"]["t"] - t0) / 1000.0 if st["s"] else 0
            if why:
                return why
        if params.rest_hp > 0 or params.rest_mana > 0:
            t0 = st["s"]["t"] if st["s"] else 0
            while not party_ready():
                if st["result"]:
                    return "run ended"
                if not pump():
                    return "run ended" if st["result"] else "stream silent"
                if st["result"]:
                    return "run ended"
                if danger():
                    return danger()
                if in_combat():
                    break
                if st["s"] and st["s"]["t"] - t0 >= REST_MAX_S * 1000:
                    break
            sm["rest_s"] += (st["s"]["t"] - t0) / 1000.0 if st["s"] else 0
        return ""

    def loot_pending(b):
        lt = b.get("lt")
        return bool(lt) and lt.get("hl") == 1

    def party_state():
        s = st["s"]
        bots_ = (s or {}).get("bots") or []
        by = {b["i"]: b for b in bots_}
        tk = by.get(0)
        if not tk:
            return None
        def dd(b):
            return math.hypot(b.get("x", 0) - tk.get("x", 0), b.get("y", 0) - tk.get("y", 0))
        hb = by.get(healer_slot)
        others = [b for b in bots_ if b["i"] != 0 and b.get("alive", 1)]
        return {"tank_hp": tk.get("hp", 100.0), "heal_d": dd(hb) if hb and hb.get("alive", 1) else None,
                "heal_loot": bool(hb) and bool(hb.get("alive", 1)) and loot_pending(hb), "heal_pw": (hb or {}).get("pw"),
                "any_loot": any(loot_pending(b) for b in others), "far_n": sum(1 for b in others if dd(b) > near_yd),
                "n_alive": len(others)}

    def wait_ok(action):
        ps = party_state()
        if ps is None:
            return True
        if action == 1:
            return ps["heal_d"] is None or (ps["heal_d"] <= near_yd and not ps["heal_loot"])
        return ps["far_n"] == 0 and not ps["any_loot"]

    def close_seg():
        sg = dstate["seg"]
        if sg is None:
            return
        s_ = st["s"]
        sg["seg_s"] = round(((s_["t"] if s_ else sg["t0"]) - sg["t0"]) / 1000.0, 1)
        sg["tank_min_hp"] = round(sg.pop("min_hp"), 1)
        sg["deaths"] = len(sg.pop("dead"))
        sg.pop("t0", None)
        dstate["seg"] = None

    def decide_and_wait(idx):
        """v24 decision point. Returns a stop reason or ''."""
        close_seg()
        s_ = st["s"]
        if decide is None or not s_:
            return ""
        ps = party_state()
        if ps is None:
            return ""
        lag = ps["heal_loot"] or ps["any_loot"] or (ps["heal_d"] or 0) > 25.0
        ctx = {"idx": min(idx, 2), "lag": int(lag), "key": "L%d%s" % (min(idx, 2), "lag" if lag else "ok"), "tank_hp": ps["tank_hp"],
               "heal_d": ps["heal_d"], "heal_loot": int(ps["heal_loot"]), "any_loot": int(ps["any_loot"]), "heal_pw": ps["heal_pw"]}
        forced = sm["waited_s"] >= wait_budget_s
        if forced:
            action, prob = 0, 1.0
        else:
            action, prob = decide(ctx)
        rec = {"n": dstate["n"], "t": s_["t"] // 1000, "idx": idx, "ctx": ctx["key"], "action": action, "prob": round(prob, 4), "forced": int(forced),
               "heal_d": None if ps["heal_d"] is None else round(ps["heal_d"]), "heal_loot": ctx["heal_loot"], "any_loot": ctx["any_loot"],
               "tank_hp": round(ps["tank_hp"], 1), "heal_pw": ps["heal_pw"], "waited_s": 0.0, "t0": s_["t"], "min_hp": ps["tank_hp"], "dead": []}
        dstate["n"] += 1
        if decisions is not None and len(decisions) < 150:
            decisions.append(rec)
        dstate["seg"] = rec
        if action in (1, 2) and not forced:
            cap_ms = min(wait_cap_s, wait_budget_s - sm["waited_s"]) * 1000
            t_a = s_["t"]
            while True:
                if st["result"]:
                    return "run ended"
                if wait_ok(action):
                    break
                if st["s"]["t"] - t_a >= cap_ms:
                    rec["timed_out"] = 1
                    break
                if in_combat():
                    rec["interrupted"] = 1
                    break
                if not pump():
                    return "run ended" if st["result"] else "stream silent"
                if st["result"]:
                    return "run ended"
                if danger():
                    return danger()
            w_ = (st["s"]["t"] - t_a) / 1000.0
            rec["waited_s"] = round(w_, 1)
            sm["waited_s"] += w_
        return ""

    def repath(idx):
        """v24: step back about 15 yd toward where the tank was 20 s ago, so the next goto plans from another place. Returns a stop reason or ''."""
        s_ = st["s"]
        if not s_ or not pos_hist or not s_.get("bots"):
            return ""
        b0 = s_["bots"][0]
        cx, cy = b0.get("x", 0), b0.get("y", 0)
        old = pos_hist[0]
        for h_ in pos_hist:
            if h_[0] <= s_["t"] - 20000:
                old = h_
        dx, dy = old[1] - cx, old[2] - cy
        dist_ = math.hypot(dx, dy)
        if dist_ < 5.0:
            ev("repath_skipped")
            return ""
        k = min(15.0, dist_) / dist_
        px, py, pz = cx + dx * k, cy + dy * k, old[3]
        st["done"] = None
        a = ask("goto", x=round(px, 1), y=round(py, 1), z=round(pz, 1), path=1)
        if not a.get("ok"):
            ev("repath_refused", msg=str(a.get("msg", ""))[:60])
            return ""
        ev("repath", idx=idx, x=round(px), y=round(py))
        t_a = st["s"]["t"]
        while st["done"] is None:
            if st["result"]:
                return "run ended"
            if not pump():
                return "run ended" if st["result"] else "stream silent"
            if st["result"]:
                return "run ended"
            if danger():
                return danger()
            if in_combat():
                ask("stop")
                break
            if st["s"]["t"] - t_a >= 12000:
                ask("stop")
                break
        return ""

    def probe(i, p):
        """v22: send the tank to probe point p, then stand there sweep_dwell_s. Returns a stop reason or ''. A fight ends the probe."""
        st["done"] = None
        a = ask("goto", x=round(p[0], 1), y=round(p[1], 1), z=round(p[2], 1), path=1)
        if not a.get("ok"):
            ev("probe_refused", i=i, msg=str(a.get("msg", ""))[:60])
            return ""
        ev("probe_start", i=i, x=round(p[0]), y=round(p[1]), z=round(p[2]))
        t_a = st["s"]["t"] if st["s"] else 0
        d0 = None
        while True:
            if st["result"]:
                return "run ended"
            if not pump():
                return "run ended" if st["result"] else "stream silent"
            s_ = st["s"]
            if not s_:
                continue
            if danger():
                return danger()
            if stop_bosses and sm["bosses"] >= stop_bosses:
                return ""
            if in_combat():
                ask("stop")
                ev("probe_combat", i=i)
                return ""
            if d0 is None:
                if st["done"] is not None:
                    ev("probe_done", i=i, r=st["done"].get("result"))
                    d0 = s_["t"]
                elif s_["t"] - t_a >= 30000:
                    ask("stop")
                    ev("probe_timeout", i=i)
                    d0 = s_["t"]
            elif s_["t"] - d0 >= sweep_dwell_s * 1000:
                return ""

    def go_in_sample(entry):
        """v26: the newest sample's gos[] rows with this entry (module 0.19)."""
        s_ = st["s"] or {}
        return [g for g in (s_.get("gos") or []) if g.get("e") == entry]

    def tank_to(x, y, z):
        s_ = st["s"] or {}
        b0 = (s_.get("bots") or [{}])[0]
        return math.sqrt((b0.get("x", 0) - x) ** 2 + (b0.get("y", 0) - y) ** 2 + (b0.get("z", 0) - z) ** 2)

    cb = {"spent_ms": 0}

    def group_up(c_=None, bud=None):
        """v27: before a leg of the cannon step, wait until the party is together (wait_ok), at most wait_cap_s at a time and wait_budget_s in all.
        Returns a stop reason or ''."""
        c_ = c_ if c_ is not None else (cannon or {})
        bud = bud if bud is not None else cb
        action = int(c_.get("wait_action", 2))
        if not action or not st["s"]:
            return ""
        cap_ms = float(c_.get("wait_cap_s", 20)) * 1000
        left_ms = float(c_.get("wait_budget_s", 150)) * 1000 - bud["spent_ms"]
        if left_ms <= 0 or wait_ok(action):
            return ""
        t_a = st["s"]["t"]
        why = ""
        while not wait_ok(action):
            if st["result"]:
                why = "run ended"
                break
            if st["s"]["t"] - t_a >= min(cap_ms, left_ms):
                ev("cannon_group_timeout", s=round((st["s"]["t"] - t_a) / 1000.0, 1))
                break
            if in_combat():
                break
            if not pump():
                why = "run ended" if st["result"] else "stream silent"
                break
            if danger():
                why = danger()
                break
            if lim["t0"] is not None and st["s"]["t"] - lim["t0"] >= hard_limit_ms:
                why = "time limit"
                break
        waited = st["s"]["t"] - t_a
        bud["spent_ms"] += waited
        if sm["cannon"] is not None and bud is cb:
            sm["cannon"]["grouped_s"] = round(bud["spent_ms"] / 1000.0, 1)
            sm["cannon"]["group_waits"] = sm["cannon"].get("group_waits", 0) + 1
        return why

    def leg_to(p, label, tries=3):
        """v26: walk the tank to p with path goto, waiting out fights and retrying a failed leg (second try steps back first).
        Returns '' on arrival, else a reason."""
        fails = 0
        while True:
            if st["result"]:
                return "run ended"
            s_ = st["s"]
            if s_ and lim["t0"] is not None and s_["t"] - lim["t0"] >= hard_limit_ms:
                return "time limit"
            why = danger()
            if why:
                return why
            if in_combat():
                ask("stop")
                why = wait_quiet() or rest_and_loot()
                if why:
                    return why
                continue
            why = group_up()
            if why:
                return why
            if in_combat():
                continue
            st["done"] = None
            a = ask("goto", x=round(p[0], 1), y=round(p[1], 1), z=round(p[2], 1), path=1)
            if not a.get("ok"):
                return "goto refused: %s" % str(a.get("msg", ""))[:60]
            ev("cannon_leg_start", label=label)
            while st["done"] is None:
                if st["result"]:
                    break
                if not pump():
                    if st["result"]:
                        break
                    raise RuntimeError("stream closed or silent")
                s_ = st["s"]
                if st["result"] or danger() or in_combat():
                    break
                if halt and halt_check():
                    hs["hit"] = True
                    break
                if s_ and lim["t0"] is not None and s_["t"] - lim["t0"] >= hard_limit_ms:
                    break
            if hs["hit"]:
                hs["hit"] = False
                if st["done"] is None and not st["result"] and not in_combat():
                    why = halt_hold(label)
                    if why:
                        return why
                    continue
            if st["done"] is None:
                continue                      # the top of the loop decides: run ended, time limit, danger or a fight
            r = st["done"].get("result")
            if legs is not None:
                legs.append(dict(st["done"], idx=label, target=[round(p[0], 1), round(p[1], 1), round(p[2], 1)]))
            if r == "arrived":
                return ""
            fails += 1
            ev("cannon_leg_fail", label=label, r=r, n=fails)
            if fails >= tries:
                return "%s unreachable (%s)" % (label, r)
            if fails == 2:
                why = repath(-1)
                if why:
                    return why

    hs = {"guids": set(), "hit": False, "info": None, "spread_t": -10 ** 9}
    hb = {"spent_ms": 0}

    def halt_check():
        """v30: True when an idle listed creature that was not halted for before is within halt_yd yards of the tank (the leg must stop)."""
        if not halt or not st["s"] or len(sm["halts"]) >= int(halt.get("halt_max", 12)):
            return False
        sp_yd = float(halt.get("spread_yd", 0) or 0)
        if sp_yd > 0:
            bots_ = st["s"].get("bots") or []
            tk_ = bots_[0] if bots_ else None
            t_now = st["s"].get("t", 0)
            if tk_ and tk_.get("alive", 1) and t_now - hs["spread_t"] >= float(halt.get("spread_gap_s", 10)) * 1000:
                far_ = [math.hypot(b.get("x", 0) - tk_.get("x", 0), b.get("y", 0) - tk_.get("y", 0)) for b in bots_[1:] if b.get("alive", 1)]
                far_ = [x for x in far_ if x > sp_yd]
                if far_:
                    hs["spread_t"] = t_now
                    hs["info"] = {"entries": [], "n": len(far_), "d": round(max(far_), 1), "why": "spread"}
                    return True
        if not int(halt.get("foe_halt", 1)):
            return False
        yd = float(halt.get("halt_yd", 35))
        foes_ = st["s"].get("foes") or []
        idle = [f for f in foes_ if f.get("k") and not f.get("cmb")]
        fs = [f for f in idle if f.get("d", 999) <= yd and f.get("g") not in hs["guids"]]
        if not fs:
            return False
        near = min(f["d"] for f in fs)
        for f in idle:
            if f.get("d", 999) <= yd + 15:
                hs["guids"].add(f.get("g"))
        hs["info"] = {"entries": sorted(set(f.get("e") for f in fs)), "n": len(fs), "d": round(near, 1)}
        return True

    def halt_hold(label):
        """v30: stop, regroup (everyone within near_yd, nothing lootable), rest to rest_hp / rest_mana. Returns a stop reason or ''."""
        ask("stop")
        t_a = st["s"]["t"] if st["s"] else 0
        info = dict(hs.get("info") or {})
        info["t"] = round(t_a / 1000.0)
        info["label"] = label
        why = group_up(halt, hb)
        if not why:
            old = {k: params.v[k] for k in ("rest_hp", "rest_mana")}
            try:
                for k in ("rest_hp", "rest_mana"):
                    if k in halt:
                        params.v[k] = float(halt[k])
                why = rest_and_loot()
            finally:
                params.v.update(old)
        s_ = st["s"] or {}
        bots_ = s_.get("bots") or []
        tk = bots_[0] if bots_ else {}
        info["held_s"] = round((s_.get("t", t_a) - t_a) / 1000.0, 1)
        info["spread"] = round(max([math.hypot(b.get("x", 0) - tk.get("x", 0), b.get("y", 0) - tk.get("y", 0)) for b in bots_] or [0]), 1)
        info["hp_min"] = round(min([b.get("hp", 100) for b in bots_ if b.get("alive", 1)] or [100]), 1)
        sm["halts"].append(info)
        ev("halt", **{k: v for k, v in info.items() if k in ("n", "d", "held_s", "spread", "hp_min", "label", "why")})
        return why

    def near_foes(yd):
        """v28: listed trash or boss creatures (foes[] k=1) that are out of combat within yd yards of the tank."""
        s_ = st["s"] or {}
        return [f for f in (s_.get("foes") or []) if f.get("k") and not f.get("cmb") and f.get("d", 999) <= yd]

    def prepull(spot_, yd, max_pulls, rec):
        """v28: walk to each idle listed creature near the cannon spot (this pulls its pack), fight and rest, then walk back to the spot.
        An unreachable target is only noted (prepull_fail). Returns a stop reason or ''."""
        n = 0
        rec["prepulls"] = 0
        while n < max_pulls:
            fs = near_foes(yd)
            if not fs:
                break
            f = min(fs, key=lambda x: x.get("d", 999))
            rec["prepull_target"] = [f.get("e"), round(f["x"], 1), round(f["y"], 1), round(f["z"], 1)]
            ev("cannon_prepull", e=f.get("e"), d=round(f.get("d", 0), 1))
            n += 1
            why = leg_to([f["x"], f["y"], f["z"]], "prepull_%d" % n, tries=2)
            rec["prepulls"] = n
            if why:
                if "unreachable" in why:
                    rec["prepull_fail"] = why
                    break
                return why
            why = wait_quiet() or rest_and_loot()
            if why:
                return why
        rec["foes_left"] = len(near_foes(yd))
        if tank_to(spot_[0], spot_[1], spot_[2]) > 4.0:
            why = leg_to(spot_, "cannon_spot_again")
            if why:
                return why
        return rest_and_loot()

    def cannon_step():
        """v27: runs _cannon_step with the cannon's own rest settings, then puts the job's rest settings back."""
        old = {k: params.v[k] for k in ("rest_hp", "rest_mana")}
        try:
            for k in ("rest_hp", "rest_mana"):
                if k in (cannon or {}):
                    params.v[k] = float(cannon[k])
            return _cannon_step()
        finally:
            params.v.update(old)

    def _cannon_step():
        """v26: see the cannon_step description in run_replay's docstring. Returns '' when everything worked, else a reason."""
        c = dict(cannon)
        go_e = int(c["go"])
        door_e = int(c["door"]) if c.get("door") else None
        spot = [float(v) for v in c["spot"]]
        door_wait = float(c.get("door_wait_s", 30))
        rec = {"ok": 0, "stage": "after_boss"}
        sm["cannon"] = rec
        ask("stop")                           # a goto may still be running when the boss count was reached
        why = wait_quiet() or rest_and_loot()
        if why:
            return "cannon: " + why
        rec["stage"] = "walk"
        t_w = st["s"]["t"] if st["s"] else 0
        why = leg_to(spot, "cannon_spot")
        if why:
            return "cannon: " + why
        rec["walk_s"] = round((st["s"]["t"] - t_w) / 1000.0, 1)
        if float(c.get("prepull_yd", 0) or 0) > 0:
            rec["stage"] = "prepull"
            why = prepull(spot, float(c["prepull_yd"]), int(c.get("prepull_max", 3)), rec)
            if why:
                return "cannon: " + why
        rec["stage"] = "look"
        for _ in range(4):                    # a few fresh samples after arrival
            if st["result"] or not pump():
                return "cannon: run ended"
        g = go_in_sample(go_e)
        rec["cannon_seen"] = len(g)
        if not g:
            return "cannon: object %d is not in gos[] after arriving" % go_e
        g = min(g, key=lambda x: tank_to(x["x"], x["y"], x["z"]))
        rec["cannon_pos"] = [round(g["x"], 1), round(g["y"], 1), round(g["z"], 1)]
        rec["cannon_st"] = g.get("st")
        rec["cannon_ls"] = g.get("ls")
        rec["cannon_fl"] = g.get("fl")
        rec["cannon_dist"] = round(tank_to(g["x"], g["y"], g["z"]), 1)
        if rec["cannon_dist"] > 6.5:
            rec["stage"] = "walk_to_object"
            why = leg_to([g["x"], g["y"], g["z"]], "cannon_object")
            if why:
                return "cannon: " + why
            for _ in range(4):
                if st["result"] or not pump():
                    return "cannon: run ended"
            g2 = go_in_sample(go_e)
            if g2:
                rec["cannon_dist"] = round(min(tank_to(x["x"], x["y"], x["z"]) for x in g2), 1)
        if door_e:
            d0 = go_in_sample(door_e)
            rec["door_seen"] = len(d0)
            rec["door_st_before"] = d0[0].get("st") if d0 else None
        rec["stage"] = "use"
        why = danger()
        if why:
            return "cannon: " + why
        if float(c.get("prepull_yd", 0) or 0) > 0:
            rec["foes_at_use"] = len(near_foes(float(c["prepull_yd"])))
        a = ask("use", go=go_e)
        rec["use_ok"] = int(bool(a.get("ok")))
        rec["use_msg"] = str(a.get("msg", ""))[:120]
        ev("cannon_use", ok=rec["use_ok"], msg=rec["use_msg"])
        if not a.get("ok"):
            return "cannon: use refused (%s)" % rec["use_msg"]
        rec["stage"] = "door"
        t_u = st["s"]["t"]
        n_ev = len(st["evs"])
        opened = False
        while True:
            if st["result"]:
                return "cannon: run ended"
            if not pump():
                return "cannon: " + ("run ended" if st["result"] else "stream silent")
            s_ = st["s"]
            why = danger()
            if why:
                return "cannon: " + why
            if lim["t0"] is not None and s_["t"] - lim["t0"] >= hard_limit_ms:
                return "cannon: time limit"
            for e_ in st["evs"][n_ev:]:
                if e_.get("k") == "go_state":
                    rec.setdefault("go_events", []).append([round(e_.get("t", 0) / 1000.0, 1), e_.get("e"), e_.get("from"), e_.get("to")])
                    if door_e and e_.get("e") == door_e and e_.get("to") == 2:
                        opened = True
            n_ev = len(st["evs"])
            if door_e:
                dd = go_in_sample(door_e)
                if dd and dd[0].get("st") == 2:
                    opened = True
                    rec["door_st_after"] = 2
            else:
                gg = go_in_sample(go_e)
                if gg and gg[0].get("st") != g.get("st"):
                    opened = True
            if opened:
                rec["door_open_s"] = round((s_["t"] - t_u) / 1000.0, 1)
                break
            if s_["t"] - t_u >= door_wait * 1000:
                if door_e:
                    dd = go_in_sample(door_e)
                    rec["door_st_after"] = dd[0].get("st") if dd else None
                return "cannon: the door did not open within %d s" % int(door_wait)
        rec["ok"] = 1
        rec["stage"] = "squallshapers"
        why = wait_quiet() or rest_and_loot()
        if why:
            rec["after_fight"] = why
            return "cannon: " + why
        rec["stage"] = "done"
        rec["then_reached"] = 0
        for k_, p_ in enumerate(then_goto or []):
            rec["stage"] = "then_%d" % k_
            why = leg_to([float(v) for v in p_], "then_%d" % k_)
            if why:
                rec["then_fail"] = why
                break
            rec["then_reached"] += 1
            why = wait_quiet() or rest_and_loot()
            if why:
                rec["then_fail"] = why
                break
        rec["stage"] = "done"
        rec["bosses_at_end"] = sm["bosses"]
        return ""

    paused_by_me = False
    try:
        link.sock.settimeout(30.0)
    except Exception:
        pass
    try:
        if scaffold_log:
            a = ask("scaffold", mode="log")
            if not a.get("ok"):
                log("Could not switch the revive and rescue rules to log-only (%s); they stay on." % a.get("msg"))
        w = where()
        if not w.get("paused"):
            a = ask("pause")
            if not a.get("ok"):
                sm["why"] = "could not pause Dungeon Clear (%s)" % a.get("msg")
                return finish(sm, wps, route_seconds)
            paused_by_me = True
            w = where()
        if not w.get("paused"):
            sm["why"] = "Dungeon Clear did not pause"
            return finish(sm, wps, route_seconds)
        t0 = w["t"]
        lim["t0"] = t0
        pos = (w["x"], w["y"], w["z"])
        idx = start_idx if start_idx is not None else min(range(len(wps)), key=lambda i: d3(pos, wps[i]))
        log("Dungeon Clear paused. Starting at waypoint %d of %d." % (idx, len(wps)))
        fails = 0
        decide_next = True
        while idx < len(wps) and not sm["why"]:
            if st["result"]:
                sm["why"] = "run ended"
                break
            if st["s"] and st["s"]["t"] - t0 >= hard_limit_ms:
                sm["why"] = "time limit"
                break
            if stop_bosses and sm["bosses"] >= stop_bosses:
                sm["why"] = "stopped after %d bosses (test)" % stop_bosses
                break
            why = danger()
            if why:
                sm["why"] = why
                break
            if in_combat():
                sm["fights"] += 1
                ask("stop")
                why = wait_quiet() or rest_and_loot()
                if why:
                    sm["why"] = why
                    break
                w = where()
                if not w.get("paused"):
                    sm["why"] = "Dungeon Clear un-paused by itself"
                    break
                pos = (w["x"], w["y"], w["z"])
                if resnap:
                    lo, hi = max(0, idx - 3), min(len(wps), idx + 15)
                    idx = min(range(lo, hi), key=lambda i: d3(pos, wps[i]))
                decide_next = True
                continue
            if decide_next and decide is not None:
                decide_next = False
                why = decide_and_wait(idx)
                if why:
                    sm["why"] = why
                    break
                if in_combat():
                    continue
            tx, ty, tz = wps[idx]
            st["done"] = None
            a = ask("goto", x=round(tx, 1), y=round(ty, 1), z=round(tz, 1), **({"path": 1} if path_mode else {}))
            if not a.get("ok"):
                if "too far" in str(a.get("msg", "")):
                    idx += 1
                    continue
                sm["why"] = "goto refused: %s" % a.get("msg")
                break
            ev("leg_start", idx=idx)
            while st["done"] is None:
                if st["result"]:
                    break
                if not pump():
                    if st["result"]:
                        break
                    raise RuntimeError("stream closed or silent")
                if st["result"] or danger() or in_combat():
                    break
                if halt and halt_check():
                    hs["hit"] = True
                    break
            if hs["hit"]:
                hs["hit"] = False
                if st["done"] is None and not st["result"] and not in_combat():
                    why = halt_hold("route_%d" % idx)
                    if why:
                        sm["why"] = why
                        break
                    continue
            if st["done"] is None and not st["result"]:
                s_ = st["s"] or {}
                b0 = (s_.get("bots") or [{}])[0]
                ev("interrupted", idx=idx, hp=round(b0.get("hp", 0), 1), x=round(b0.get("x", 0)), y=round(b0.get("y", 0)), z=round(b0.get("z", 0)), combat=int(in_combat()))
            r = st["done"].get("result") if st["done"] else None
            if st["done"] and legs is not None:
                legs.append(dict(st["done"], idx=idx, target=[round(tx, 1), round(ty, 1), round(tz, 1)]))
            if r == "arrived":
                fails = 0
                sm["reached"] = max(sm["reached"], idx + 1)
                idx += 1
            elif r is not None:
                fails += 1
                log("  waypoint %d: %s (%d in a row)" % (idx, r, fails))
                if stuck_table is None:
                    if fails >= MAX_FAILS:
                        sm["why"] = "stuck at waypoint %d (%s)" % (idx, r)
                        break
                    if r in ("stuck", "timeout") and resnap:
                        idx += 1
                else:
                    act = stuck_table[fails - 1] if fails <= len(stuck_table) else "abort"
                    sm["stuck_calls"] += 1
                    ev("stuck_action", idx=idx, attempt=fails, action=act, r=r)
                    if act == "repath":
                        why = repath(idx)
                        if why:
                            sm["why"] = why
                            break
                    elif act == "skip":
                        idx += 1
                    elif act == "sweep_or_abort" and idx == len(wps) - 1 and hold_for_bosses and sweep:
                        sm["final_stuck"] = 1
                        break
                    elif act in ("sweep_or_abort", "abort"):
                        sm["why"] = "stuck at waypoint %d (%s)" % (idx, r)
                        break
        if hold_for_bosses and stop_bosses and not sm["why"] and sm["bosses"] < stop_bosses and not st["result"]:
            ev("waiting_for_boss", have=sm["bosses"], want=stop_bosses)
            last_prog = st["s"]["t"] if st["s"] else 0
            last_bosses = sm["bosses"]
            while True:
                if st["result"]:
                    sm["why"] = "run ended"
                    break
                if not pump():
                    sm["why"] = "run ended" if st["result"] else "stream silent"
                    break
                s_ = st["s"]
                if not s_:
                    continue
                if danger():
                    sm["why"] = danger()
                    break
                if sm["bosses"] >= stop_bosses:
                    sm["why"] = "stopped after %d bosses (test)" % stop_bosses
                    break
                if s_["t"] - t0 >= hard_limit_ms:
                    sm["why"] = "time limit"
                    break
                if in_combat() or sm["bosses"] != last_bosses:
                    last_prog = s_["t"]
                    last_bosses = sm["bosses"]
                elif sweep and sm["probes"] < len(sweep) and s_["t"] - last_prog >= sweep_after_s * 1000:
                    i_ = sm["probes"]
                    sm["probes"] += 1
                    why = probe(i_, sweep[i_])
                    if why:
                        sm["why"] = why
                        break
                    if st["s"] and not in_combat():
                        last_prog = st["s"]["t"] - sweep_after_s * 1000     # the next probe starts at once; the watchdog keeps counting
                elif s_["t"] - last_prog >= watchdog_s * 1000:
                    sm["why"] = "boss not engaged (no combat for %d s)" % watchdog_s
                    break
        if cannon and sm["why"].startswith("stopped after") and not st["result"]:
            why = cannon_step()
            if why:
                sm["why"] = why
        if end_when_done and not st["result"] and sm["why"] != "run ended":
            try:
                ask("end_run", reason="worker: driving stopped (%s)" % (sm["why"] or "route finished"))
                for _ in range(200):
                    if st["result"] or not pump():
                        break
            except RuntimeError:
                pass
        if stop_bosses and sm["why"].startswith("stopped after") and not st["result"]:
            # test mode: end the run ourselves so Dungeon Clear never takes over again
            try:
                ask("end_run", reason="replay test: stopped after %d bosses" % stop_bosses)
                for _ in range(200):
                    if st["result"] or not pump():
                        break
            except RuntimeError:
                pass
        if not sm["why"]:
            sm["why"] = "route finished"
        close_seg()
    except RuntimeError as e:
        # the run ended while an order was in flight: not an error
        if st["result"] or "no active run" in str(e) or "stream closed" in str(e):
            sm["why"] = sm["why"] or "run ended"
        else:
            raise
    finally:
        close_seg()
        if paused_by_me and not st["result"]:
            try:
                w = where()
                if w.get("paused"):
                    a = ask("pause")
                    log("Gave control back to Dungeon Clear: %s" % a.get("msg"))
            except Exception as e:
                log("Could not hand control back automatically (%s); the run has probably ended." % e)
    return finish(sm, wps, route_seconds)


def end_code(why, final_stuck):
    w = (why or "").lower()
    if w.startswith("stopped after"):
        return "done_bosses"
    if w.startswith("cannon:"):
        return "cannon_fail"
    if w.startswith("a bot died"):
        return "death"
    if w.startswith("stuck at waypoint"):
        return "stuck_other"
    if w.startswith("boss not engaged"):
        return "not_engaged_final_stuck" if final_stuck else "not_engaged"
    if w.startswith("time limit"):
        return "time_limit"
    if w.startswith("run ended"):
        return "run_ended"
    if "stream" in w:
        return "stream_silent"
    return "other"


def finish(sm, wps, route_seconds):
    out = {"why": sm["why"], "waypoints": len(wps), "reached": sm["reached"], "fights": sm["fights"],
           "bosses": sm["bosses"], "trash": sm["trash"], "min_hp": sm["min_hp"], "dead": sm["dead"],
           "rest_s": round(sm["rest_s"], 1), "loot_s": round(sm["loot_s"], 1), "low_s": round(sm["low_s"], 1), "probes": sm["probes"], "stuck_flags": sm["stuck_flags"],
           "waited_s": round(sm["waited_s"], 1), "final_stuck": sm["final_stuck"], "stuck_calls": sm["stuck_calls"], "end_code": end_code(sm["why"], sm["final_stuck"])}
    if sm.get("cannon") is not None:
        out["cannon"] = sm["cannon"]
    if sm.get("halts"):
        out["halts"] = sm["halts"]
    if sm["t_start"] is not None:
        out["driven_s"] = round((sm["t_end"] - sm["t_start"]) / 1000.0, 1)
    if route_seconds:
        out["route_seconds"] = route_seconds
    return out
