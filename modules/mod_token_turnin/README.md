# mod_token_turnin (Pandaria port)

Port of [Zerathane/mod-token-turnin](https://github.com/Zerathane/mod-token-turnin) (AzerothCore,
AGPL-3.0) to this 5.4.8 core. It saves walking every bot to the tier vendor after a raid.

## Commands

| Command | What it does |
| --- | --- |
| `.tokenturnin check` | Lists, for every bot in your party or raid, which tier piece each token in its bags would become. Changes nothing. |
| `.tokenturnin redeem` | Does the swap: the bot gets its piece (and equips it if it is an upgrade), the token is used up. |

If a bot's bags are full it keeps the token. Bots with no specialization are skipped.

## How it knows which piece

There is no hand-made token list. At startup the module reads every vendor item in the world
database whose price is exactly one tier token (`npc_vendor` + `ItemExtendedCost.db2`), so every
tier the database sells works: T4 to T16, all raid sizes and difficulties. The worldserver log
says how many it found:

```
TokenTurnIn: <N> tier tokens found on vendors (<M> token -> piece pairs).
```

For each token in a bot's bags it keeps the pieces that bot's class, race and faction can use.
When the class has more than one set (tank, healer, damage) it picks the one for the bot's
current specialization: tank sets are told apart by name ("... Plate", "Armor of ..."), the rest
by the same stat weights bots use to choose their own gear. A token that buys more than one slot
(for example the T10 Marks of Sanctification) is left alone and reported.

## Settings

All optional: copy `conf/mod_token_turnin.conf.dist` to `mod_token_turnin.conf` next to
`worldserver.conf`. By default only bots are converted, never your own character or other players.
