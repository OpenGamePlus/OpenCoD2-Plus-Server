# Debt, risks and open leads

What is known to be missing or fragile, with what a fix needs. Remove an
entry in the commit that resolves it and record the stage in
[../ai/PROJECT_MEMORY.md](../ai/PROJECT_MEMORY.md).

## Risks

None open. R1 became a known gap; R2–R5 were fixed on 2026-10-24
(see [../ai/PROJECT_MEMORY.md](../ai/PROJECT_MEMORY.md)).

## Known gaps

| Gap | Where | Notes |
|---|---|---|
| `sv_pure` only proves the client has the server's iwds, not that it uses no others: the client reports only the iwds it has read from (`FS_ReferencedIwdPureChecksums`), so the server cannot require them all, and anyone with the stock files can compute the pure checksums from the `checksumFeed` in the gamestate; protocol 119 skips the check | `src/server/sv_client_mp.cpp` | Inherent to the Quake 3 design; a stricter check drops legit clients |
| zPAM 4.x needs the CoD2x API (`getHWID`, `match*`, `g_cod2x` ≥ 5) | — | zPAM 3.36 runs on 1.0 and 1.3 |
| Protocol 119 fragment offset format | `src/qcommon/net_chan_mp.cpp` | Needs a Game Pass client |
| Without `sv_challengeStateless`, a `getchallenge` flood that repeats its addresses still delays internet joins, as the global limit drops real requests too; spoofed `getinfo` from 100 addresses a second, or `getstatus` from 10, still fill their global limits for everyone but the masters | `SV_GetChallenge` in `src/server/sv_client_mp.cpp`, `SVC_Info`/`SVC_Status` in `sv_main_mp.cpp` | [ADR 0018](../architecture/adr/0018-signed-challenges.md): the stateless mode costs every join about 3 s, so it is off by default |
| `json_parse` and `json_load` count a document's distinct text (256 KB at most), not what is left of the script string pool, so a large document in a pool half full can still end the map; nor does anything count the pool's entries or the script variables, which a query of many thousand small rows can use up | `src/libcod/gsc_json.cpp`, `gsc_sqlite.cpp` | HTTP, WebSocket and SQL text is checked with `stackStringFits` since 2026-12-27; JSON builds its result as it pushes it, and a script error does not take pushed values back |
| `addtestclient` returns nothing in the first `sv_reconnectlimit` (3) seconds of the server: the first bot's address, all zeros, matches a free slot's | `SV_DirectConnect` in `src/server/sv_client_mp.cpp` | A script that waits 4 s is fine |
| About 40 guards in `gsc_player.cpp` and `gsc_bots.cpp` compare with `MAX_CLIENTS`, not `sv_maxclients` | `src/libcod/` | Not reachable: entities in that range are never in use |
| An authorize reply is only checked by its source IP: anyone who can forge the authorize server's address can answer their own challenge with any GUID, taking an admin's GUID or slipping a GUID ban. Do not grant rights by GUID; use rcon, passwords or IP addresses | `SV_AuthorizeIpPacket` in `src/server/sv_client_mp.cpp` | The protocol has no signature, and a forged reply arrives before the real one. Since 2026-11-02 a reply no longer changes the GUID of a challenge that already connected |
| The arm64 build has not had a full match with several real players; undefined behaviour that x86 and ARM resolve differently may hide in reversed code | `Makefile` (`ARCH=arm64`) | [ADR 0013](../architecture/adr/0013-arm64-linux-build.md). It rounds as the x86 builds since [ADR 0017](../architecture/adr/0017-sse2-math.md); on a Raspberry Pi 5 smoke (1.0 and 1.3) and bots pass, and one player's few minutes against bots felt as on x86 |
| `sv_plus` proves the `PLUS=1` build only against clients and configs: on any other build `+set sv_plus 123` creates a plain dvar, so a mod that requires it trusts the server admin | `SV_InitDvar` in `src/server/sv_init_mp.cpp` | Other builds stay stock on purpose; registering it there would change them |
| No server-side signal says a server has `g_shotgun_spread_fix`: a build from before ae124d3 also says `sv_plus` 123 and ignores the dvar, so zPAM's ranges for the pattern apply there with the random spread | `G_BulletFireSpread` in `src/game/g_weapon_mp.cpp` | The maintainer kept the Plus version at 123 on 2026-11-07, as the client shares nothing of it; the next Plus version covers it |
| A Plus player whose TCP leaves from another public IP than its UDP (carrier-grade NAT with several addresses) gets a `404` from the server's own HTTP download and falls back to UDP | `src/server/sv_www_plus.cpp` | The grant is by IP. A token in the `plus:` URL would cover it if it turns out common ([plus-protocol.md](../architecture/plus-protocol.md#downloads)) |
| Script runtime errors cascade outside developer mode: the thread goes on with `undefined` | `src/script/scr_vm.cpp` | Stock behaviour, kept: ending the thread would stop a mod that tolerates a small error. Nothing shows by default (`logErrors 0`, the error callback's queue is capped); in `make PLUS=1` the repeats with `logErrors 1` print as a count |

## Bots mod

| Item | Notes |
|---|---|
| Stock `sd.gsc` defuse race: a defuser killed on the last tick still defuses (logged as `A;…;bomb_defuse` after the round's `W;`/`L;`) and then destroys progress bars the death already removed, two script errors at lines 1925–1926; about one SD run with bots in twenty | A stock gametype bug, also with humans; `bots_test.py` leaves exactly these two errors out. A mod's own `sd.gsc` could check `isAlive(other)` after the loop |
| `bots_test.py` checks on rare actions (`bots use ads`, `bots use melee`) fail now and then in a game with little fighting; the staged knife duel puts the bots 40 units apart, sometimes into a wall, and in DM pairs nobody (every `pers["team"]` is the same) | About one run in twenty-four after the repath and grenade fixes |
| `bots_test.py` check `few grenade suicides` fails now and then | Threshold noise: suicides are about 2% of kills |
| `sd --bombmode 1` on `mp_brecourt` sometimes never plants | Cause unknown. It planted in 2 of 3 runs before the audit and 3 of 3 after, but a separate run after it failed too. On 2026-11-11 3 of 3 planted (4, 1 and 4 plants): in the run with 1, both other plants started and the planter was shot within 3 s, and the other rounds' attackers died before the site, so a run with no plant may be the defenders all holding the single site rather than a navigation fault. `bombmode 1` only means anything on the six maps with single-mode marks |
| Local harness `t_ammo` failed once on `a loaded weapon stays` | Cause not proven (perhaps a bot throwing a grenade); 12 of 12 passed after |
| Spawn points the waypoint graph cannot leave | A bot that spawns there stays: 3 of the 128 spawn points of mp_toujane, 2 of mp_carentan, 2 of mp_burgundy, none on mp_brecourt (27, 27, 5 and 12 before the multi-floor fix). The toujane ones are roof terraces 24 to 64 units apart, which need a jump: the graph has walk, stair and drop links only. The others were not looked at |
| Bullet antilag rewinds are not grouped per frame | Performance only |

## Deferred decisions

| Lead | Notes |
|---|---|
| Stats mod (kills with positions into SQLite) | Compatible with Lonsofore/CoD2MapStats |
| MySQL on Windows | The Makefile's Windows branch names a `libmysql.lib` that is not vendored; the 64-bit Linux build works ([../development/building.md](../development/building.md#mysql)) |
| soundalias functions | See [ADR 0003](../architecture/adr/0003-zk-libcod-names.md) |
| Windows x64 build | Windows is LLP64 (`long` stays 32-bit) and upstream's script VM assumed LP64. The bytecode slots that hold a pointer (calls to functions compiled later, the switch table, animation references) and the negated stack indexes were fixed for OpenCoD2-Plus's 64-bit Windows client (`f33a05e`, `72c9f3e`); slots that hold numbers stay `unsigned long` on both sides. GSC int64 values and the end of a switch's case table followed on 2026-11-28 (`intptr_t`, `OP_endswitch`). Left: the Makefile has no Windows x64 target and no 64-bit Windows server has run here. The 32-bit `.exe` runs on 64-bit Windows. Needs `gcc-mingw-w64-x86-64-posix` ([ADR 0009](../architecture/adr/0009-linux-64-bit-build.md)) |

## Accepted simplifications

- `playFxOnTagForPlayer` filters spectators by the followed player's
  `clientNum`: kept on purpose.
- One announced version per port; the 1.3 build has one port and the 1.0 build
  can add a second for 1.3 with `net_altPort`
  ([ADR 0001](../architecture/adr/0001-game-version-at-build-time.md)).
