# RL dungeon bot add-on (Mists of Pandaria 5.4.8)

Experimental. Use it on a separate test server, not one with real players.

## Base you need
`LoA-Pandaria-Playerbots_KentsRaidBots`, branch `mop-raid-msv`, built from commit `ec4b783`, in a Docker-based build.
`rl-addon.patch` adds the `mod_rl_episode` module (0.20.3), Dungeon Clear changes, a playerbots login crash fix and an optional speed-up hook.

## Install
1. In your server source folder: `git apply --check rl-addon.patch`, then `git apply rl-addon.patch`.
2. Rebuild the server (re-run CMake so the new module is found).
3. Copy the two files in `config/` into the server's `etc` folder (back up yours first).
4. In `docker-compose.yml`, under the world server's `ports`, add: `"127.0.0.1:7979:7979"`
5. Create a long random token in `etc/rl_stream_token.txt` (one line). Without it, orders are disabled.

## Control panel and worker (Windows, Python 3)
Expected layout, under any root folder:

    <root>/server        (docker-compose.yml, build.cmd, etc/, logs/, data/)
    <root>/secrets/runner.txt     one line: rlrunner:<password>
    <root>/ui            (from tools/ui)
    <root>/learner       (from tools/learner)

- Create a server account named `rlrunner` with enough GM level to run `rl` commands over SOAP (127.0.0.1:7878, SOAP enabled).
- Set the environment variable `RL_TRAIN_HOST` to your test PC's name. The panel refuses Docker actions until you do.
- The panel and worker expect the container name `wowrl-train-mop-worldserver-1`. Change `CONTAINER` in `rl_ui.py` and the name filter in the worker if yours differs.
- Start `ui/rl-ui.cmd` (http://127.0.0.1:8765), then `learner/worker/start-worker.cmd`.
- No test jobs or recorded routes are included.

## State of the bots
- Ragefire Chasm: clears without Dungeon Clear, using only boss positions.
- Deadmines: completes about half the time without Dungeon Clear.
- Wailing Caverns: with Dungeon Clear, 7 of 8 bosses.
- Shadowfang Keep: early; 0 of 10 baseline completions. The newest "wait for stragglers" option is unproven.
- The bots have not yet learned anything that beats a fixed script.
