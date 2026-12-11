# mod_multibot_bridge (Pandaria 5.4.8 port)

Server side of the **MultiBot Chatless** addon. The addon talks to this module
with hidden addon messages (prefix `MBOT`) instead of chat commands, so it can
read bot rosters, details and states and send bot commands without spam.

Ported from [Wishmaster117/mod-multibot-bridge](https://github.com/Wishmaster117/mod-multibot-bridge)
(commit 9f0e8ba, AzerothCore 3.3.5a). The upstream repository ships no license
file; credit belongs to its author.

## Use it with

The 5.4.8 port of the addon (`MultiBot (Pandaria)`, Interface 50400).
The 3.3.5 addon itself will not run on a 5.4.8 client.

## What works (stage 1)

- HELLO / capabilities handshake, PING.
- Bot roster, alt roster, bot details, states, inventory, quests, stats.
- `RUN` commands for strategies, combat, movement, add/remove bots, autogear.
- Item actions (equip, sell, use, destroy, trade, buyback, quest item start).

## Not ported yet (withheld from the capability list)

The addon falls back to plain chat commands for these, or hides them:

- Talents, talent spec apply, glyphs (MoP talents work differently).
- Hunter pet management, trainer, guild bank.
- Bot maintenance and warlock stone state.
- Equip event push (bag/slot change notifications).

## Config

Optional. Copy `conf/MultiBotBridge.conf.dist` next to `worldserver.conf` as
`MultiBotBridge.conf` and edit it. Without the file the defaults are used.

## Porting notes

- `src/MbPandariaCompat.h` maps AzerothCore APIs (config, DB queries,
  WorldPackets item handlers, inventory iteration) onto this core.
- Addon traffic comes in through the core hook `PlayerScript::OnAddonMessage`
  and replies are sent as an addon whisper to the player.
- Monk is added to class names and the `addclass` whitelist.
