# Project memory

Operational memory: new stages are added at the top, old stages are never
rewritten, at most three bullets each. It records why work mattered, what was
rejected and what is left open; for what changed in detail see
[../CHANGES.md](../CHANGES.md) and `git log`.

## 2026-12-27 — v1.0.0-rc5 released, with arm64

- Fifth release candidate, hours after rc4, meant for the public: it adds the Windows Plus downloads and the first arm64 binaries. Thirteen archives packed by hand from the `dev` CI run at `fa6c89f`, the tagged commit; all passed the smoke test from the packed archives, on Windows except for the checks that need Unix signals or the server's standard output.
- CI builds arm64 on GitHub's native ARM runner, on the same Ubuntu as the other Linux builds, so it needs glibc 2.38: Raspberry Pi OS on Debian 12 must build from source. The arm64 archives passed smoke, bots and downloads under emulation only.
- Not tried: this code on a real Raspberry Pi, and a full match with several players on any 64-bit Windows or arm64 server.

## 2026-12-27 — network input fuzzed, Plus downloads on Windows

- `scripts/fuzz/` runs libFuzzer inside a whole server ([testing.md](../development/testing.md#fuzzing-the-network-input)), chosen over a Rust port of the engine as the cheap way to look for memory errors. No findings with the final harness in 10 minutes of 8 processes on each of 1.0, 1.3 and 1.3 Plus. The first harness was also clean and proved nothing: it missed a size check removed on purpose, because its voice came from another address and its players were spectators. The final one finds that, a removed fragment check and a removed menu index check.
- The Plus server's own HTTP downloads run on Windows, 32 and 64-bit. WSAPoll sleeps up to 15.6 ms longer than asked even with `timeBeginPeriod(1)`, which with a 10 ms token bucket gave two thirds of `sv_wwwMaxRate`; 32 ms there.
- A real Plus client took a 20 MB mod from the 64-bit Windows server at the `sv_wwwMaxRate` cap, byte for byte, and played on it. Not tried: Windows' firewall prompt for the TCP port, several real players at once.

## 2026-12-27 — v1.0.0-rc4 released

- Fourth release candidate, a week after rc3 because its Windows servers stop answering once several players drop out. First with 64-bit Windows and with a Windows 1.3 Plus server; ten archives packed by hand from the `dev` CI run at `0c7a3d0`, the tagged commit. All ten passed the smoke test from the packed archives, on Windows except for the checks that need Unix signals or the server's standard output; uploaded checksums verified.
- `addtestclient` failed in a server's first 3 s because the first test client's all-zero address equals a slot never used; test clients now skip the reconnect limit.
- One real client played on the 64-bit Windows 1.0 server for a few minutes, with a map change. Not tried: several real players there, and a real Plus client on the Windows Plus server.

## 2026-12-27 — 64-bit by default on Windows

- First 64-bit Windows server run here ([ADR 0020](../architecture/adr/0020-64-bit-default-on-windows.md)): the script VM needed nothing more; only the Makefile, the crash handler (pointers cut to 32 bits, and no `rbp` chain on Windows x64) and the launcher changed. WSL runs an `.exe` directly, so the test scripts run on Windows' own Python against it; before this, the Windows builds were only compiled.
- Those runs found a bug as old as the Windows build, in 32-bit too: `recvfrom` returns `WSAECONNRESET` once for each packet sent to a closed port and `Sys_GetPacket` gave up the frame at each one, so a dozen vanished clients starved the socket. `SIO_UDP_CONNRESET` would turn the errors off, but the project uses Winsock 1, which lacks `WSAIoctl`; reading past them needs no new header.
- Not run: the native MSYS2 build of the 64-bit server (only CI has it) and a play test with real clients.

## 2026-12-27 — JSON checked against the string pool, and counts too

- `json_push_doc` puts a document's strings in the pool before pushing anything, each once (the engine counts references in 16 bits), so the fixed 256 KB limit is gone; the async load is checked when the script takes the result, on the main thread.
- The pool also runs out of entries (16384) and the VM of variables (65536). Both free ones are lists, so `stackStringFits` and `stackVariablesFit` walk only as far as the reserve plus what is asked. SQLite results use both.
- On the previous build, three files of 200 KB or 17000 short strings end the map. Values a script builds itself are not checked, as before.

## 2026-12-27 — text from outside checked against the string pool

- The pool is 512 KB in powers of two of 8 bytes, so eight HTTP bodies of 65000 bytes that a script keeps ended the map. `stackStringFits` (`gsc.cpp`) keeps 64 KB free; HTTP, WebSocket, SQLite and MySQL text goes through it. On the previous build the new checks of `script_vm_test.py` end the map.
- `stackError` after a push does not take the pushed values back: `Scr_ClearOutParams` drops only the arguments, so the array stays on the stack and its strings in the pool. `sqlite_query` leaked that way on a query that failed halfway. Results are now held first (`stackHoldString`) and pushed once all of them fit.
- An escaped string is refused, not cut, as half an escaped quote would open the SQL string. Not run: the MySQL functions (no client library here, only compiled) and the drop of a WebSocket message after 10 s. Left open: JSON and the count of strings and variables, in [../roadmap/debt.md](../roadmap/debt.md).

## 2026-12-27 — four leftovers of the November audit

- `clonePlayer` on a player without a DObj was a crash any script could cause (signal 11 on the previous build in `script_vm_test.py`), not only a missing check; `playLoopedFx` now takes the ids `playFxOnTag` takes. `downloadingWWW` stayed set after a redirect, so a message from an older map never got a gamestate; `www_plus_test.py` fails there on the previous build.
- `downloadingWWW` ends with the next gamestate, not at `wwwdl done`, as `wwwdl chkfail` comes after both. ET's clearing of `firstPing` was removed rather than pointed at the right challenge: a client whose `connectResponse` was lost connects again with the same challenge, and a cleared `firstPing` would measure seconds and trip `sv_maxPing`. That one has no test, as LAN addresses skip the ping limits.
- Left open: replies that can fill the script string pool, and `addtestclient` in the first 3 s, in [../roadmap/debt.md](../roadmap/debt.md).

## 2026-12-27 — upstream review to ab9a73a

- Nine voron00 commits read and merged keeping our tree (`-s ours`). Taken: the parentheses of `DOBJ_HANDLE_MAX` (`DOBJ_HANDLE_MAX - 1` was 1024, not 2047, so the free DObj count started at half), a script int64 converted whole to a float in `Scr_GetFloat` and `Scr_CastVector`, and the `volatile` store of `Com_Crash_f`. `script_vm_test.py` covers the int64.
- Rejected: `aa10636`'s `memset( result, 0, sizeof( result[2] ) )` in `BG_ParseConditionBits`, which clears 4 of the 8 bytes; `7c0c232`, an `int64_t` that grows every script value on 32-bit builds and is printed with `%li`; `e3519c8`, `volatile` on nearly all of `VM_Execute`'s locals, where ours marks the ones that cross the `longjmp`; their CI workflow; the enum and yacc cleanups, with the same values.
- Already here: the Windows x64 script VM and the room for an animation reference (`b42d496`, `eca08b4`).

## 2026-12-20 — v1.0.0-rc3 released

- Third release candidate, the first with the 64-bit Linux 1.3 Plus server (with `plus.cfg`), since the OpenCoD2-Plus client is published; seven archives packed by hand from the `master` CI run at `73ee314`, the same `src/` as the tag (`b0d0466`, which adds only `plus.cfg`). The x64 1.0, 1.3 and Plus binaries and the x86 1.3 one passed the smoke test; uploaded checksums verified.
- CI: `ubuntu-latest` moved to glibc 2.43 (new `sqrtf`, `atan2f`, `asinf`, `acosf` versions), which would have kept the binaries off Debian 13 and Ubuntu 24.04; the Linux jobs are pinned to `ubuntu-24.04` (GLIBC_2.38, as rc2). MSYS2 dropped `mingw-w64-i686-make`: the native Windows job and the README use the 64-bit `mingw32-make` with the i686 gcc.
- `.gitignore`'s `*.cfg` had kept `scripts/plus.cfg` out of git since it was written; it is tracked now. Packing is still by hand.

## 2026-11-28 — audit of src/server, src/game, src/libcod

- Three read-only passes, each finding checked in the code before a fix. No remote packet reaches an overrun in `src/server`; the fixes are for script arguments (`getSubStr`'s 1024th byte, `getArrayKeys` on non-arrays, `spectatorclient` past `sv_maxclients`, `openfile`/`fgetarg` reusing a freed buffer), `json_load_async`'s `Com_Printf` from its worker, rcon replies that lost a character a packet, and `wwwdl` from a player in the game. `script_vm_test.py` covers the script ones: on the previous build its mod died in `getArrayKeys`.
- Kept as 1.3 has them: `finishPlayerDamage` reads its inflictor from argument 1 (the engine's independent reconstruction does too) and a `cmd.weapon` up to 255 tests a bit past `ps->weapons`, which stays inside the playerstate and is then bounded by `BG_GetNumWeapons`. The rest is in [../roadmap/debt.md](../roadmap/debt.md).
- The smoke test's flatline check took the first heartbeat after SIGTERM, which could be a regular one already on its way; it now waits for the flatlines.

## 2026-11-28 — LLP64 leftovers, playerstate count, IPX byte

- GSC int64 (`int64Value`, `Scr_AddInt64`/`Scr_GetInt64`, `stackGetParams` `l`, libcod's memory, sqlite and mysql handles, `SL_GetStringForInt`) is `intptr_t`: the same size as `long` on every build but Windows x64, where it held pointers in 4 bytes; that kept OpenCoD2-Plus's 64-bit Windows client without libcod. `memory_int_set` wrote a `long` (8 bytes on Linux x64) for an int. `OP_endswitch` skipped `2 * count` longs, which is a case entry (`unsigned long` + code pointer) everywhere but LLP64; the dead `Scr_ReadIntArray` went with it.
- `MSG_ReadDeltaPlayerstate` drops a count over `playerStateFields`, as the engine's (1.3's) client does; the server only reads its own cached snapshots, so it was not reachable from outside. On Windows `Sys_GetPacket` cleared `altPort` for every protocol, which overlays an IPX address's `ipx[9]`; it and `SVC_Info`/`SVC_Status` now read it for `NA_IP` only.
- `scripts/script_vm_test.py` failed on the old `dev` (`memory 5 0`) and passes on 1.3 x64 and x86. The 1.0 smoke test once got a regular heartbeat where it waits for the flatline after SIGTERM; it passed on rerun and on unchanged `dev`, so it is a timing race in the test.

## 2026-11-11 — known gaps: LAN IP, rcon lockout, votes, bots

- On Linux `NET_GetLocalAddress` resolved the host name: on this WSL host it gives only IPv6, so the server knew no LAN IP at all, and on Debian's default `/etc/hosts` only 127.0.1.1; the Plus ID rule then refused LAN players without `net_ip`. It now reads the interfaces (`getifaddrs`) and keeps only private IPv4s, so a public interface no longer puts its /24 into `Sys_IsLANAddress` (no authorize, no rate cap). The old loop also left `localIP[0]` at 0.0.0.0. The rcon lockout's eviction, read-only until now, runs in `rcon_lockout_test.py`: `unshare -rn` gives a network namespace without root, with 70 addresses outside the exempt 127/8.
- The vote memory by IP (`EF_VOTED`, votes called) left `#ifdef COD2_PLUS` for every build: it changes no format and nothing the client predicts. The smoke test reconnects the voter after its three votes; a spectator meets the limit before the spectator rule, so a binary without it answers `GAME_NOSPECTATORCALLVOTE`.
- Bots: a bot with no ammo left charges straight in (`setWalkDir` sets `forwardmove` and `rightmove` apart, so `forward` kept the strafe). `sd --bombmode 1` on `mp_brecourt` planted in 3 of 3 runs; the failure was not reproduced, see [../roadmap/debt.md](../roadmap/debt.md).

## 2026-11-08 — Plus ID review fixes

- Dates were `time_t`: on the 32-bit build a ban past 2038 wrote a 1901-1908 `expires`, and the next read rejected the whole bans file (and a shared list with one such entry). Dates are now long long days-from-civil maths, 1970 to 9999, and an `expires` not after `date` is rejected. A bans file that cannot be stat'ed was taken as missing and cleared the bans; only `ENOENT` is missing now.
- The address rule took any private signed IP, so another LAN host could relay a LAN player's signature: a private IP must be 127/8, `net_ip` or one of the host's own (`Sys_IsLocalIP`). A port in `sv_publicAddress` is the one checked for it (`docker -p 28961:28960`). Behind Docker's bridge NAT, LAN players need `sv_publicAddress` or `net_ip` set to the LAN IP.
- The seen file was read and written at every connect and drop; it is now an in-memory table, read again only when its size or time changed, and drops reach the file at the next 60 s save. Servers started together then saved in the same instant and lost each other's time (`shared_seen_file`), so a save now takes `<file>.lock`. Open: `NET_GetLocalAddress` on Linux resolves the host name, which on some hosts gives only 127.0.1.1, so a LAN IP may need `net_ip`.

## 2026-11-08 — Plus ID shared ban lists

- `sv_banLists` names up to 8 lists signed with ECDSA P-256 like the connect proof (`PlusId_VerifyDigest`, now shared by `PlusId_Verify`); a thread per list fetches and verifies, the main thread adopts, caches in `plusid_lists/` and kicks. Any failure, an `updated` older than the copy in use, or over 4 MB / 100 000 entries keeps the last good copy; the cache applies at startup, so a host that is down lifts no bans. Lists never carry `guid` or `ip`.
- `NetHttp_Fetch` capped every body at 65 000 bytes, the script VM's string limit; `NetHttpRequest` got a `maxBody` (default unchanged) so lists can be 4 MB. `PlusId_FormatTime` moved to `gmtime_r` because the list threads parse dates.
- `sv_banLists` must be quoted in configs and on the command line: the tokenizer cuts at `//` and `;`. Lists honour `sv_httpCaFile` and `sv_httpAllowPrivate` but not `sv_httpAllowedHosts`. A list keeps only id, reason and expiry per entry (~160 bytes, ~16 MB for 100 000), a refresh with the same bytes is verified but not parsed again, and out of memory in a fetch or the cache load is a failed fetch, never an uncaught `bad_alloc`.

## 2026-11-08 — Plus ID verified at connect

- A client proves an ECDSA P-256 key pair by signing `cod2plus-id-v1|<challenge>|<pa>`; `pk`, `ps` and `pa` are optional `connect` keys in every libcod build, so the Plus version stays 123 ([ADR 0019](../architecture/adr/0019-plus-id.md)). `pa` was added to the design's two keys: the server cannot know which of its addresses the client dialled (no destination address from `recvfrom`), and the private-address rule needs it.
- Every failure (bad hex, address rule, the 50 a second cap, signature) leaves the player without an ID instead of refusing; only `sv_requirePlusId 1` refuses. The relay rule (a private signed address only from a private source) cannot be shown locally, so `plusid_test.py`'s `address_rule` checks a Python copy of it.
- The address rule's "private" is its own predicate (RFC 1918, loopback, link-local), not `Sys_IsLANAddress`, which takes the host's whole /24 and let a VPN neighbour relay; a private signed IP needs a private source even when it is `net_ip`. `sv_publicAddress` and `net_ip` are resolved once per change, never per connect. Open: playtime, local bans and shared ban lists build on `PlusId_ForClient`.

## 2026-11-08 — Plus batch 3: error counts and launchers

- The grouped script errors kept a count that only printed with the next repeat, so the last 10 s of an error that stopped never showed. The count now prints from `Scr_PlusFlushRuntimeErrors`, each server frame, and a message quiet for a whole window prints in full again; `error_repeats` waits for that third block.
- The Windows launcher takes the config as a second argument (`iniciar_cod2rev.bat internet 20hz.cfg`). Without quotes: the 32-bit Windows server read `+exec "t.cfg"` as a bad `exec` and printed its usage; `+exec t.cfg` runs it.
- The head held over standing for 450–700 ms on the way down is the stock blend, which the client draws too: `BG_SetNewAnimation` gives a stance change at least 400 ms (`stanceTransitionTime`) in both the server and OpenCoD2-Plus's own client code (its `PC/bgame/bg_animation_mp.c`), and XAnim moves a weight to its goal linearly in time on both sides. The hitboxes trail what a client sees only by its snapshot delay, which the antilag rewinds; the debt entry is gone. Not measured with a rendering client; the only difference seen is the weight floor (`FLT_EPSILON` here, `1e-6` in the client), below any visible weight.

## 2026-11-08 — the antilag rewinds the stance's animation

- The pose rewind left the XAnim tree at the present, so a player who crouched or went prone since the shot had the new animation with the old flags. In `PLUS=1` the per-frame pose keeps the tree's active entries (16 at most, 6 seen) and the antilag sets the tree to them, reusing, taking out or allocating infos, and puts it back; if a script the shot ran rebuilt the tree (a dropped player) it only frees what it took out. 170 ns more per player and frame.
- `plus_rules_test.py --only stance_rewind`: at 600 ms of lag, stand to crouch and to prone missed (`none`) and crouch to stand hit the torso with only the pose; all hit the head now. Rejected: cloning the whole tree per frame (64 × 128 trees from a pool of 4096 infos).
- Left open: on the server going down holds the head a little over standing for 450–700 ms before it drops, not compared with the client, in [../roadmap/debt.md](../roadmap/debt.md).

## 2026-11-08 — Plus batch 2: graph cap

- The script error cascade is stock and stays: a thread goes on with `undefined` after an error, and ending it would stop a mod that tolerates a small one (the maintainer chose against a dvar for it). It only showed with `logErrors 1`, as a block a frame; in `PLUS=1` `RuntimeError` keeps 8 recent messages and prints a repeat only as a count every 10 s (`plus_rules_test.py --only error_repeats`: 220 blocks before, 2 now). A count left when the error stops is never printed.
- `scripts/plus.cfg` for the maintainer's home server: it execs `server.cfg` first, so its four Plus lines win, and it leaves `sv_wwwMaxRate` to `server.cfg` (a first version overrode the 99 a test `server.cfg` set). The Linux launcher takes `CFG=`; the Windows one does not, as `auto` downloads are Linux only. Checked on the Plus build: the dvars land and the TCP listener opens on the game port.
- With floors the graph of `mp_brecourt` has 16183 of the 16384 nodes `sv_graphMaxNodes` allowed, so a bigger custom map would stop part way, silently: bots there had no path and nothing said why. The default is now 32768 (node indexes are `int`; memory and A* follow the nodes a map has, not the cap) and a flood that stops at the cap prints a console warning. `mp_brecourt` keeps the same 16183-node graph and the bots pass there; a cap of 500 on `mp_toujane` prints the warning.

## 2026-11-08 — bots: floors joined to the graph

- The cut-off floors had three causes, found by tracing the flood on mp_carentan: a cell held one node, so a floor took the cells of the floors above and below and of the room behind a wall; a grid point beside a wall or on a narrow stair had no room for the box, so doorways and stairwells were missed; and one straight sweep lifted 18 units runs into the steps of any stair. Keying cells by floor alone did not help (10.1% to 12.4%); a 32-unit grid joined mp_carentan but with four times the nodes.
- Spawn points with no way out of their part of the graph: 27 to 2 on mp_carentan, 27 to 3 on mp_toujane, 5 to 2 on mp_burgundy, 12 to 0 on mp_brecourt; nodes outside the main graph's undirected component 9.9% to 0.8%, 8.1% to 0.0%, 1.6% to 0.7%, 0.2% to 0.0%. Nodes the main graph cannot reach and come back from 10.1% to 3.8% on mp_carentan but 8.8% to 17.4% on mp_toujane: the flood now covers its roof terraces, left by a drop and entered only with a jump ([../roadmap/debt.md](../roadmap/debt.md)).
- About a third more nodes; mp_brecourt has 16183 of the 16384 `sv_graphMaxNodes` allows, so a bigger map will hit the cap. The cache name is `_v3`.

## 2026-11-08 — Plus batch: exact wait

- The compact entity format (Plus 124) was dropped before any code: measured at 60 Hz with the `pos.trTime` offset in, XOR floats and variable-length integers save 1.3–1.6% of the entity field bits ([plus-protocol.md](../architecture/plus-protocol.md#milestone-3-measurements)). The maintainer chose to drop it over a trained Huffman table (about 5%) or zstd with a dictionary (about 10%), both of which also need Plus 124.
- `wait` at 62.5 Hz: frames are whole, so `wait 0.05` took 3 (48 ms) and `wait 1` 63. Above 20 Hz the leftover fraction carries to the thread's next wait, in a table by start thread id (`GetStartLocalId`, so a wait in a called function shares its thread's carry); a reused id starts with at most half a frame of the old thread's. 20 Hz keeps the stock rounding, so `wait 0.075` there still takes 2 frames.

## 2026-11-08 — Plus batch: votes and slow downloads

- Votes: `ClientConnect` clears the whole client, so a reconnect forgot `EF_VOTED` and `teamVoteCount`. In `PLUS=1` `ClientDisconnect` leaves both in a table of `MAX_CLIENTS` records by IP and level start, and the next connect from that IP takes them; `EF_VOTED` only if the same vote (`level.voteTime`) still runs. Keyed by IP alone: a housemate who joins next inherits them. `plus_rules_test.py --only vote_reconnect` fails without it.
- HTTP slow readers: the stall timer took any byte sent as progress. Linux only wakes `POLLOUT` once a good part of the send buffer frees, so a byte every 29 s never held a slot, but a reader at 4 KB/s did, for ever. A transfer must now move 1 MB in 30 s (half its share of a lower cap), and a late one is reset with `SO_LINGER` 0: a plain `close` left the kernel sending the 1.2 MB it had queued to a reader that never takes it, and the reader only sees the reset after the queued bytes. A real player under about 34 KB/s falls back to UDP.

## 2026-11-08 — Plus batch: downloads under load

- Measured the server's own HTTP download at 62.5 Hz with 6 bots on `mp_toujane`: the gap between the snapshots a Plus client receives stays at p50 15.7 ms and p99 21 ms with no download, a download at 1024 KB/s, and `curl` fetching uncapped over loopback (about 1.5 GB/s), so the worker thread costs the match no frames. A downloader in the same Python process as the measuring client showed p99 97 ms from the GIL, not from the server. Not measured: the home uplink shared by a download and the game, which is what `sv_wwwMaxRate` is for.

## 2026-11-08 — the Plus server serves its downloads

- A Plus server behind a home router has no web host for its mod iwds and does not know its public address. `sv_wwwBaseURL auto` redirects Plus clients to `plus:<name>` and a worker thread in `sv_www_plus.cpp` serves the file on TCP on the game port, only to an IP holding a grant from the redirect; the client builds the URL from the server it plays on (spec in [../architecture/plus-protocol.md](../architecture/plus-protocol.md#downloads)). Linux only, no version bump, other builds byte for byte as `dev`. The released 123 client refuses `plus:` with a `wwwdl fail` before any `ack`, on which the stock server drops; the Plus server takes it and falls back to UDP. Tokens are saved for 10 ms at most, as bigger bursts queue in a home router ahead of the game.
- Left out: a start line and a refused-request counter in the log, and a token in the URL (the grant is by IP).
- Left open: a player whose TCP leaves from another IP than its UDP, in [../roadmap/debt.md](../roadmap/debt.md).

## 2026-11-08 — upstream sync: weapon fx length

- Merged voron00 to `7005b0b`: `8cb9370` reads `life` and `delay` from a weapon's `projExplosionEffect` file and keeps the exploded missile until then, as the original binary does with `FX_GetEffectLength`; it replaces the hack of 60 s for smoke and 50 ms for the rest. The stock smoke files say `life 6e+004`, so stock play keeps its 60 s; only smoke grenades have the effect on stock.
- `68df567` reorders `BG_SetNewAnimation`, `BG_RunLerpFrameRate` and `PM_IsAdsAllowed` with the same results; the conflict kept the fork's `* 0.0076923077f` (1.3 multiplies by 1/130).
- Left out: `7005b0b`, the math moved inline into `com_math.h`, which builds on the math refactors left out on 2026-10-29. Checked with the five builds and the smoke test.

## 2026-11-07 — the antilag rewinds the pose

- The antilag moved only origins, so the hitboxes kept the present lean, yaw, aim and stance flags. In `PLUS=1`, `G_PlusRecordPose` keeps each player's pose per frame (128 frames) and the antilag sets it with the origin, resetting the skeleton cache. The controllers' own state is kept, since they lerp toward their angles as the client draws them; rebuilding from the archived playerstate would give the settled pose, wrong in exactly the fast moves.
- Measured first: a second client 600 ms behind, down the sights with no spread, shooting where the head leaned, missed both sides on stock and hits the head now (6 of 6). The bullet leaves about 4 degrees above the view (the gun's angles), so the check calibrates with a shot into the wall. The test folder's config sets `g_antilag 0`: every earlier rule test ran without antilag, and the check sets it to 1.
- Left open: the animation of a stance change (XAnim tree not archived), in [../roadmap/debt.md](../roadmap/debt.md).

## 2026-11-07 — the archive at 62.5 Hz

- Looking into the antilag (it rewinds only the origin; the pose, yaw, lean and stance stay at the present, next work), an agent found that `SV_GetCachedSnapshot` counted `sv_fps` frames a second: at 62.5 Hz a second back was 960 ms, so the antilag and the killcam took frames up to two later. It counts whole frames now, in every build; 20 and 40 Hz do not change.
- `plus_rules_test.py --only archive_time` follows a bot that moves 100 units a second, so its origin tells the frame's time: the archived `commandTime` is moved to the present. The test mod now calls `setArchive(true)`, which stock gametypes do and the antilag needs.
- Not checked: the interpolation of `SV_GetClientPositionsAtTime` between two frames at 62.5 Hz.

## 2026-11-07 — the server sets the rate of Plus clients

- The maintainer chose that Plus servers are named by their rate (20, 40, 60 Hz) and that the admin sets it for everyone. `SV_PlusRate` gives each Plus client a snapshot every frame and 1,000 bytes a second per Hz (25,000 at least), unless `g_forceSnaps` or `g_forceRate` say otherwise, read per message: the stock code read them only at connect and on a userinfo change, so an rcon change missed connected players. `sv_maxRate` (max 25000) no longer caps them.
- Rejected: 30 and 50 Hz (`wait 0.05` becomes 66 ms, or 40/60), and leaving it to each player's `rate` and `snaps`. `sv_lanForceRate 0` (ioquake3's name, Plus only) lets a test on 127.0.0.1 count as an internet client.
- `plus_rules_test.py --only snapshot_rate --fps N` measures 20, 40 and 62.5 snapshots a second, rates of 25,000, 40,000 and 62,500, and `g_forceSnaps 10` by rcon taking effect at once.

## 2026-11-07 — turrets and trigger_hurt at any sv_fps

- Toward 40–60 Hz (the maintainer wants aiming and shots to feel smoother; a friend tests over the internet tonight): a manned MG took 50 ms off its shot timer every frame, so it fired twice as fast at 40 Hz and once a frame at 62.5. In `PLUS=1` turrets think every frame and step by `level.frameTime`, the MG carries its time past a shot, and `trigger_hurt` keeps a 50 ms grid. Server only; Plus version 123.
- Left alone: `SpectatorClientEndFrame`'s 50 ms step searches the archive (an agent read it as the killcam's speed); `wait 0.05` is 48 ms at 62.5 Hz. The `trigger_hurt` grid was not run: stock maps only have death zones.
- `plus_rules_test.py --only mg_rate --fps N` fails on other builds above 20 Hz (25 and 16 ms a shot); its checks that shoot run before `mg_clip`, whose turret takes pellets that a `bulletTrace` misses. Bots pass tdm and sd at 40 and 60 Hz (`bots_test.py --fps`).

## 2026-11-07 — fixed shotgun spread

- zPAM 4.x tunes its shotgun ranges for CoD2x's `g_shotgun_spread_fix` (CoD2x 19495e0): 8 pellets on one of two fixed patterns, turned at random per shot. `G_BulletFireSpread` has it under `LIBCOD`, same name and patterns, off by default, in every build: the server traces the pellets and sends their impacts, and no cgame traces them, so clients need nothing.
- Rejected: a Plus version bump as the signal (the maintainer's call), as the client would have to bump in step for a change it does not share. zPAM sets the dvar as it does on CoD2x; a server without it ignores it.
- `plus_rules_test.py --only shotgun_spread` turns the player to a wall the whole spread meets (a pellet past its 800 units sends no impact) and checks the impacts' distances from the aim against the patterns, both of which must come in 12 shots.

## 2026-11-07 — Plus 123: the climbing sound, client side

- The maintainer chose that everyone hears the climbing sound. Only the Plus client changes: it plays `weap_raise` for the raise of weapon 0 that a ladder or a mantle sends. This server sends the same events, so its protocol entry only records the rule.
- Review follow-ups (1aa8f15): the switch rule is limited to bolt-actions, because pmove's own drops for a ladder, a mantle or `disableWeapon` made every weapon pay a raise; leaving a turret now traces the standing box.

## 2026-11-07 — Plus 123: zPAM's fixes as rules

- zPAM Plus fixed three bugs from GSC, fighting the client's prediction (`linkto`, `setOrigin` every frame) or relying on a dvar the player can set (`cg_weaponCycleDelay`). The `PLUS=1` build now plays by rules for Plus clients only (`pmove_t.plusRules`, set from the test that picks Plus snapshots): fast reload, prone peek and MG clip, each measured first with a minimal client ([plus-protocol.md](../architecture/plus-protocol.md#version-123)). The Plus client predicts them; bots and other builds stay stock.
- Rejected for fast reload: holding a deferred reload in `PMF_RELOAD`, because `Player_UpdateActivate` clears that flag on the server every frame and the client never sees it. The rule instead adds the shot's remaining time to the reload. zPAM 2.3.6's step sound on leaving a turret has no playerstate event to remove.
- Left open: the climbing sound, a matter of data and cgame. Stock weapon files have no `raiseSound`, so the client plays `weap_raise`. On a ladder or mantle the raised weapon is `WP_NONE`, which only the climber hears, with its old weapon. What everyone should hear is zPAM's call.

## 2026-11-05 — traces before the first frame

- zPAM Plus `re` crashed the server on `mp_toujane_fix` and `mp_burgundy`: its `getPlant` traced into a map's script model during `CodeCallback_StartGameType`, and `g_sv_skel_memory_start` was still NULL because only frames and packets call `SV_ResetSkeletonCache`. Later maps worked, as the pointer stays set; every build was affected, not only Plus.
- `SV_InitGameVM` now resets the cache before `G_InitGame`. There is no script error to raise: the trace is legal and now returns the hit. The smoke test runs a `smoke` gametype that traces into a barrel in its `main`.

## 2026-11-05 — sv_plus for scripts

- The `PLUS=1` build registers the read-only `sv_plus` = `PLUS_VERSION` (122), so zPAM Plus can require this build: `getCvar` cannot tell a missing dvar from an empty one, so `sv_plusNotice` or `g_forceRate` could not detect it.
- It stays out of serverinfo and info replies; the Plus version is announced only in the handshake (plus-protocol.md). Other builds do not register it, but a `+set sv_plus` there still creates a plain dvar.

## 2026-11-05 — VM_Execute optimized

- `VM_Execute` lost `optimize("O0")`: upstream's `5942562` keeps the frame in a `function_stack_t` whose address escapes, and `gOpcode`, `gParamCount`, `objectId`, `fieldValueId`, `currentCaseValue` and `currentCodePos`, which cross a script error's `longjmp`, are `volatile`. `-Wclobbered` is clean on 64-bit, 32-bit, 1.3, Plus and MinGW.
- A GSC loop of calls, arrays, strings and vectors, pinned to one core, took a median of 58 ms with `O0` and 51–52 ms now; without the `volatile`s it was 49–50 ms, but not safe.
- Smoke on four builds, bots in tdm, sd, ctf and 32-bit tdm, and the local harness pass; `t_loose` and `t_ammo` failed now and then on both binaries.

## 2026-11-05 — upstream review to 5202c78

- Of 18 voron00 commits, taken: the ADS check for linked players (the 1.3 binary's `PM_IsAdsAllowed` at `0x80ec9ea` agrees), the animscript define check, and `status` showing a proxied player's real address. Reading their Huffman import found that compression wrote past `svCompressBuf` on a message of rare bytes (11 bits each); it is now bounded, also on 1.0, where upstream's bound is eight times too big.
- Rejected: the VM refactor that drops `optimize("O0")` from `VM_Execute`, because at `-O1` GCC still warns that `gOpcode`, `gParamCount` and five more locals are clobbered by `longjmp` ([../roadmap/debt.md](../roadmap/debt.md)); the struct alignment changes; the math refactors (same results or float order changed against 1.3); `SV_CanReplaceServerCommand` returning -1, with no exploit described; their `realIP`, which trusts the `ip` key from any client.
- Already here: the prone and crouch masks, the STRAFING condition, the format string in `logPrint`, the time effect mask, the `nextdl` guard and the bounded `MSG_ReadBitsCompress`.

## 2026-11-03 — dev tested before merge

- The six commits from SSE2 to milliseconds in float build on all five targets; smoke passes on 1.0, 1.3, 1.3 Plus and 32-bit, and bots pass in tdm, sd and ctf on 64-bit and tdm and sd on 32-bit. A real 1.3 client played on the SSE2 1.3 build over LAN and movement felt as usual, which closes the real-player lead of the SSE2 stage.
- The smoke test's `flatline heartbeat` checks failed once on 32-bit: a periodic `heartbeat COD-2` came before the flatline. Two reruns passed; the check takes the first heartbeat it gets, so it races the timer.
- Still untested: the Windows `.exe` beyond building, and `sv_challengeStateless` against the real authorize server (a LAN address skips it).

## 2026-11-03 — milliseconds in float

- 1.3's game code loads 1000 and 0.001 as floats every time (49 and 56 loads), and an exact constant still matters when the product is truncated: 0.7f * 1000 is 699.99998 in double but 700 in float. The shared movement code now multiplies in float for the damage timer, the speed while stunned and the animation lengths at load.
- The other 1000.0 products are server-only (script fade times, `archiveTime`, turret blends, missile times): the Linux server computed them with x87's 80 bits and the Windows one with 24, so there is no single reference, and they stay.
- Most remaining fingerprint differences are float assignments, which the 1.3 compiler writes as immediates and SSE loads from memory, so they don't show in 1.3's fingerprint.

## 2026-11-03 — constants compared with the 1.3 binary

- Every function of a 32-bit build was matched to the stripped 1.3 Linux server (`cod2_lnxded` of CoD2x) by the float constants it loads; most differences were noise (x87 negates with `fchs`, loads 1.0 with `fld1`; loops unrolled; inlining), and `BG_PlayerTouchesItem`, `PM_GetFlinchAnim` and `PM_AdjustAimSpreadScale`'s logic match. The 1.3 game code loads 880 constants as floats and 55 as doubles, all pi-related or a few exact values, so seven inexact double literals became floats: the 1.28 hip spread in the air, ladder side move, damage kick, radius damage box, missile landing angle test, weapon position speed cap and teammates' compass angle.
- The Linux server divides `BG_RunLerpFrameRate`'s speed by 130 where the Windows client multiplies by 1/130 (commit `1094533`): two compilers. The Windows client predicts, so it stays the reference for the order of operations; the Linux binary still settles logic and float or double.
- Left open: the remaining fingerprint differences (`PM_StepSlideMove`, `PM_WalkMove`, `PM_CheckDuck`, `BG_CalculateView_DamageKick` and others), most likely inlining, not read one by one.

## 2026-11-03 — signed challenges and sv_challengeStateless

- Challenges are an HMAC-SHA256 of address, port and a 30 s window, so a `connect` whose slot a flood took gets one again, waiting for the authorize reply as `getchallenge` would. That alone helped little: with the global limit the table takes about 10 s to turn over, and the real harm was the limit dropping real requests. `getchallenge` keeps state only for the authorize step, whose reply names the challenge and not the address, so `sv_challengeStateless 1` moves that step to the `connect` (the client resends it every 3 s) and answers `getchallenge` statelessly with no global limit; LAN and `sv_noAuthorize` always do ([ADR 0018](../architecture/adr/0018-signed-challenges.md)).
- Smoke: a fake authorize server with `net_lanauthorize 1`; a challenge pushed out by 1100 other ports joins, and under a sustained 400 a second flood a stateless client gets its challenge and joins. All fail on the old code. Mbed TLS is now built with libcod whatever `WITH_HTTP`, which fixes `WITH_HTTP=false` builds (the limiter's seed already needed it).
- Left open: the stateless mode costs each join about 3 s and has not met a real client or the real authorize server; slots made from a signature skip `sv_minPing`/`sv_maxPing`.

## 2026-11-03 — prone check checked against the 1.3 binary

- The 1.3 Linux server (`cod2_lnxded` of CoD2x, stripped) was searched for the function that loads 22, 18, 2.5, 48, 0.7, 70 and -50 as floats: `BG_CheckProneValid` is at `0x80e01f4`. At `0x80e0823` it tests `bFirstTraceHit` and skips both the `-0.75` test and the feet trace when it is false, and the `-0.75` test jumps to `0x80e0e03`, which returns false on the ground and clears the pitches in the air: our `fail` label. Our function follows the binary; OpenCoD2-Plus's reconstruction, which runs the feet trace every time, does not.
- The binary loads every constant of this function as a float (`flds`).
- Left open: the client repository's prone check, handled there.

## 2026-11-03 — float math reviewed against 1.3

- With SSE2, doubles in reversed code stay doubles while the 1.3 client rounds in float. A scan of `src/bgame` against OpenCoD2-Plus's reconstruction found two real cases: `BG_EvaluateTrajectory`/`Delta` (milliseconds to seconds, gravity, acceleration) and the vertical and horizontal bob factors, which the server uses for the eye position. Both now follow 1.3's float expressions and order. Single operations with exact constants (0.5, 0.25, 0.75) and comparisons with 0.1 give the same float either way and were left.
- Found on the way: `BG_CheckProneValid` differs from the reconstruction in structure, not only in rounding; left in [../roadmap/debt.md](../roadmap/debt.md). The ladder move's `0.2` has no independent reference (the client reuses this code).
- The vote check now waits for each vote to pass: it failed once when the next call came too early.

## 2026-11-03 — float math on SSE2

- The x87 flag assumed the original ran x87 at its default precision, but OpenCoD2-Plus's reconstruction shows the 1.3 client sets it to 24 bits (`_controlfp(_PC_24)` in `Sys_CreateConsole`), and the client predicts movement. Every x86 build now uses `-msse2 -mfpmath=sse`, which rounds float operations as that client does and no longer depends on register spills ([ADR 0017](../architecture/adr/0017-sse2-math.md)); `USE_SSE2` and upstream's approximations stay out. Only `Q_vsnprintf`'s `long double` keeps x87 instructions.
- Smoke passes on 1.0, 1.3, 1.3 Plus and 32-bit; bots pass in tdm and sd on 64 and 32-bit. No measure of the difference against x87 was possible offline: the test client's input is not deterministic.
- Left open: a real player on the SSE2 build, and the reversed code's doubles, which the client rounds to single precision.

## 2026-11-03 — menu commands, bad packets, chat marker, getIP

- `mr` skips flood protection (menus would break) and runs the gametype's scripts each time: a client gets 20, then 20 a second (`score` alone already goes through flood protection; only `score ` with arguments skipped it). Malformed packets print at most 10 lines a second in all. Only 0x15 is kept at the start of chat: OpenCoD2-Plus's `cl_keys_mp.c` shows the client sends `say "\x15text"`, and 0x14 let a player show any localized game message. `getIP()` returns `127.0.0.1` for a local client without a proxy.
- Smoke checks the first three and each fails without the fix; `getIP()` has no test (it needs a script).
- x87 to SSE2 is now an explicit lead in [../roadmap/debt.md](../roadmap/debt.md), with the arm64 evidence and the steps it needs.

## 2026-11-03 — query limits and the vote count

- `getinfo` and `getstatus` shared ioq3's global 10 replies a second, so a few addresses hid the server from browsers and even stopped the status it pushes to the masters. `getinfo` has 100 a second of its own, `getstatus` keeps 10, and the resolved masters skip both global limits (their per-address limit stays).
- `teamVoteCount` was checked and never counted, in 1.3 too (OpenCoD2-Plus's reconstruction of `Cmd_CallVote_f`, which names it `voteCount`): one player could call votes without end. It is counted when a vote starts, so three votes a map, as in Quake 3. Smoke checks both (a burst of getstatus then getinfo, 50 getinfo at once, four votes that kick a target each) and fails without the fix.
- Left open: spoofed addresses still fill the global limits, and a reconnect resets the vote count ([../roadmap/debt.md](../roadmap/debt.md)).

## 2026-11-03 — native Windows build checked

- The Makefile's `Windows_NT` branch (`md`, `del`, cmd paths) had never run: every Windows binary was cross-compiled. A CI job on `windows-latest` now builds 1.0 and 1.3 from `cmd` with MSYS2's 32-bit MinGW-w64; it passed at the first run with the four known warnings.
- Left open: building from the MSYS2 shell itself (its `sh` would take the `cmd` commands), and running that binary; the released `.exe` stays the cross-build.

## 2026-11-03 — v1.0.0-rc2

- Second release candidate, the first as OpenCoD2-Plus Server: the six stock archives packed by hand from the `master` CI run at `bd9552b` (same source as the tag, `58f1392`), named `opencod2-plus-server-v1.0.0-rc2-*`; checksums verified after download, and the packed x64 binaries passed smoke on 1.0 and 1.3. glibc 2.38 as in rc1.
- Left out: the 1.3 Plus build (its client cannot be distributed) and arm64 (not built by CI). Packing is still by hand.

## 2026-11-02 — renamed OpenCoD2-Plus Server

- CoD2rev-Plus is now OpenCoD2-Plus Server, next to the OpenCoD2-Plus client, and the repository `JotaJazz/OpenCoD2-Plus-Server` (renamed with `gh`, GitHub redirects the old URLs) ([ADR 0016](../architecture/adr/0016-name-opencod2-plus-server.md)). The banner was redrawn: a faceted star over "2+" in a roundel, in a rounded sans.
- Kept: binary, launcher and systemd names, and the old name in past stages and commits. Left open: the client repository's references, handled there.

## 2026-11-02 — README brought up to date

- The six READMEs now describe one server for 1.0 and 1.3 (`net_altPort`), CoD2 1.3 Plus (`make PLUS=1`), the arm64 build and the `dev` branch, with a table of who can join each build; English first, the four other translations by subagents from the same diff, Spanish by hand. `SYSTEM_SUMMARY.md` dated 2026-11-02.
- Left out: binaries for arm64 and 1.3 Plus on the Releases page; the README tells ARM users to build on the machine.

## 2026-11-02 — CoD2 1.3 Plus as a build variant

- The maintainer wanted one line of development. Plus moved from the `plus` branch behind `#ifdef COD2_PLUS`, built by `make PLUS=1` ([ADR 0015](../architecture/adr/0015-plus-as-a-build-variant.md)); script time, `trDuration` and the `g_forceRate`/`g_forceSnaps` caps went behind it too, as they were not before. Without it the 1.0 and 1.3 x64 objects equal `master`'s byte for byte, apart from the build time in `unix_main.o`.
- `smoke_test.py --plus` runs the Plus checks; smoke passes on 1.0, 1.3 and 1.3 Plus. CI builds the Plus variant; work goes on `dev`.
- Rejected: a runtime switch (ADR 0012's mixed mode). Left open: how OpenCoD2-Plus follows, decided in that repository.

## 2026-11-02 — upstream review to 2d12404

- Four voron00 commits read, none taken (merge `-s ours`). The msg rework writes the same bits and only adds asserts that `NDEBUG` drops; their `realIP` fix is for code we do not use.
- `I_sin`, `I_cos`, `I_asin`, `I_acos`, `FastFloor` and `FastCeil` round double arguments and results to float even without `USE_SSE2`, which changes mantle, weapon spread and bob and the GSC math builtins in the last bit: left out with SSE ([../roadmap/debt.md](../roadmap/debt.md)).
- Found on the way: `getIP()` returns `""` for a client on `127.0.0.1` that came without a proxy (read, not run).

## 2026-11-02 — the notice says "1.3 Plus"

- `PLUS_NOTICE` and the `sv_plusNotice` description name the CoD2 1.3 Plus client ([ADR 0014](../architecture/adr/0014-name-1-3-plus.md)); the smoke test on the 1.3 build shows the new text.

## 2026-11-02 — the name "1.3 Plus"

- The maintainer wanted players to see Plus as a patch after 1.3, as CoD2x does with 1.4. "1.4" was rejected again: CoD2x uses it, and zk_libcod's `getProtocolString()` already returns it for Game Pass. Players read "1.3 Plus" ([ADR 0014](../architecture/adr/0014-name-1-3-plus.md)); `shortversion`, protocol 118 and the Plus version number stay.
- Left open: renaming the notice and the client's console line.

## 2026-11-02 — arm64 on a Raspberry Pi 5

- On a Pi 5 (Debian 12, gcc 12) the native build takes 1 min 50 s with `-j4`; smoke passes on 1.0 and 1.3 and bots pass. With 6 bots the server uses about 3% of a core and 116 MB.
- The maintainer played a few minutes with a real client against bots on it: movement and hits felt as on x86, and both logs were clean (head, torso, hand and leg hits recorded).
- Left open: a full match with several real players before it is called more than experimental ([../roadmap/debt.md](../roadmap/debt.md)).

## 2026-11-02 — experimental arm64 build

- `make ARCH=arm64` builds natively on 64-bit ARM (a Raspberry Pi): no `-mfpmath=387`, plus `-fsigned-char` and `-ffp-contract=off` ([ADR 0013](../architecture/adr/0013-arm64-linux-build.md)). Under qemu in Docker it builds with the usual warnings and passes smoke and bots on 1.0; it found the dvar buffer bug below.
- Rejected: armhf (32-bit ARM), and CI for it until it has run on real hardware.
- Left open: a real Raspberry Pi with real clients, 1.3 on arm64, the rounding without x87 ([../roadmap/debt.md](../roadmap/debt.md)).

## 2026-11-02 — dvar values shared one buffer

- An arm64 build (qemu) failed the smoke test: `sv_serverid` read back as 0, so the test client never entered the game. `Dvar_ValueToString` used one static buffer, and the dvar query formats the current and reset values in one `printf`; x86 evaluates the arguments right to left and hid it as a wrong default, ARM left to right and showed the default as the value. Two alternating buffers fix both.
- Smoke passes on 1.0 and 1.3 x64; the four builds compile.

## 2026-11-02 — security audit of the network surface

- A read-only audit of what a remote host reaches (connectionless packets, the handshake, client messages, game input, libcod) found no memory corruption or crash; it found logic and denial-of-service issues, nine fixed: a client's port taken only from its own sequence and never from voice, an ack of a message never sent dropped, a connected challenge's GUID kept from later authorize replies, 64 client commands per message, `cp` bounded by the server's iwds, download acks only for blocks read, a seeded rate limiter hash, 10 rate limit reports a second, query challenges up to 128 characters, manymaps names without separators; a warning about player text in unsafe builtins.
- The smoke test reproduces four of them (guessed qport, 100 commands in a message, an over-long challenge, `map ../x`) and fails without the fix; smoke passes on 1.0 x64, x86 and 1.3.
- Rejected: acks checked against `downloadXmitBlock` (resends move it back and would drop a real client); one authorize reply per challenge (a forged one arrives first anyway). Left open: forged authorize replies, shared query limits, votes and smaller items ([../roadmap/debt.md](../roadmap/debt.md)).
## 2026-11-01 — Plus version 122: entity time as an offset

- The maintainer took the `pos.trTime` offset alone: no library, no dictionary. A Plus snapshot has its own message byte, so demos, stock servers and the client's local game need no state; the first design kept the version on the client, and demos had no way to carry it.
- The server now stores each client's Plus version, which picks the byte.
- Left open: a real match at 40 Hz, which is what closes milestone 3 and gives real offsets, and the smoke test's flatline check, which sometimes reads a normal heartbeat first on the 1.0 build.

## 2026-11-01 — network measured at 40 Hz

- At 40 Hz a message is about 250 bytes and 0.45–0.61% pass what `rate` 25000 fits, so the rate fits without a new format; a format buys margin, not the tick rate.
- `pos.trTime` goes out as 32 bits and is the largest field. Written as an offset from the snapshot's time on the same snapshots, it saves 11.0–12.6%, as much as zstd 9 with a dictionary, with no library: numbers in [plus-protocol.md](../architecture/plus-protocol.md#milestone-3-measurements).
- Left open: which format milestone 3 takes, a decoder, and real offsets: test clients and bots do not show a real player's. The per-field model counted fields three times; its shares hold, and its comparison with wire bytes never did.

## 2026-11-01 — Plus handshake proven with real clients

- A real 1.3 client and a real CoD2x client were refused by the 1.3 build of `plus`, and the maintainer read the notice on both. The client's console log does not record it, so the screen is the only evidence.
- The Plus client reached the team menu on the 1.3 build of `plus` and on the original `CoD2MP_s.exe` run as a dedicated server, so the `plus` key does not bother a stock server. That closes milestone 2.
- Left open: all of it ran on a LAN address, without a CD key check, and with the handshake alone: no format depends on it yet.

## 2026-11-01 — Plus handshake on the server

- The 1.3 build of `plus` now takes only clients that send `plus\121` and tells the rest to update, in the `error` packet the bans use, after the challenge check so that spoofed addresses get nothing. It answers `connectResponse 121`, which is all a client needs to tell a Plus server from a stock one.
- Nothing stores the version yet, because no format depends on it. The 1.0 build stays open so that tests with stock clients keep working.
- Left open: the client has to send the key, and until then nobody can join the 1.3 build. A real 1.3 and CoD2x client have not seen the notice; the test client has.

## 2026-11-01 — 40 Hz played

- The maintainer played on a public server with this branch's 1.0 build at `sv_fps` 40 and noticed no difference from 20 Hz: the game's pace held.
- That also means no improvement was felt, and the test likely ran from the server's own network, where the LAN exemption ignores `rate` and `snaps`. Left open: a player on the internet.

## 2026-10-31 — script time follows the frame rate on Plus

- `wait` was fixed at 20 steps a second, so scripts ran at the frame rate. It follows `sv_fps` now, and 100 `wait 0.05` take 5,000 ms at 20 and at 40 Hz. `sv_fps` still defaults to 20.
- 40 Hz goes first because the 50 ms steps left in the game divide into it: at 62.5 Hz `wait 0.05` is 48 ms, and turrets would think late. The killcam's 50 ms looked like a speed bug and is not: it searches the archive.
- Clients ask for 30 snapshots at most, which is 20 a second at 40 Hz, so `g_forceSnaps` and `g_forceRate` go higher on `plus`: 41 snapshots a second with the LAN exemption removed. Left open: a match with people; see [plus-protocol.md](../architecture/plus-protocol.md#tick-rate).

## 2026-10-31 — Plus leaves 1.3 out and tests the tick rate

- The maintainer chose a Plus that differs from stock, so a Plus server refuses other clients with an update notice and aims at 40–60 Hz ([ADR 0012](../architecture/adr/0012-plus-leaves-1-3-out.md)). Fairness stops being a limit, and `master` stays the line for stock clients.
- `sv_fps` alone gives 40 and 62.5 Hz at 21.5% and 29.8% of a core with 64 players, but scripts run at the frame rate: `WAIT_FRAME_TIME` is 20, so `wait 1` lasts 0.5 s and 0.32 s. Bandwidth grows about 3 times at 60, to 25 KB/s a client.
- Left open: making script time follow `sv_fps`, then a real match. The bots and client tests pass but do not show the game's speed, and the client test holds the client at 20 fps.

## 2026-10-31 — unchanged fields no longer resent

- `MSG_WriteDeltaField` compared the field pointers, which never match, so 47–49% of the fields written were unchanged values sent in full; the bug came from upstream. Written both ways on the same snapshots in one server, comparing values saves 20.5% on `mp_toujane` and 19.8% on `mp_carentan`, from 499 to 396 and from 386 to 309 bytes a message, with 20 test clients and 20 bots.
- OpenCoD2-Plus's real client gave the same result against `v1.0.0-rc1` and this fix: 10 prediction misses and 1 animation miss. Smoke (1.0 and 1.3) and bots pass.
- Left open: no stock 1.3 or 1.0 client has played on it yet, and the original binary was not disassembled; the reference is OpenCoD2-Plus's reconstruction.
## 2026-10-31 — network measured for CoD2 Plus

- `MSG_WriteDeltaField` compares pointers, not values, so unchanged fields go out in full. Comparing values takes 20% off with stock clients, written both ways on the same snapshots in one server. Comparing separate matches hid it: traffic varied too much (−6.9% and +4.3%).
- On top of that no candidate reaches the 20% gate: zstd with a trained dictionary gives 12–14% and a delta recoding about 12–14% (estimated). Numbers in [plus-protocol.md](../architecture/plus-protocol.md#milestone-0-results).
- Left open: the fix itself, which needs a real client, and whether milestone 1 goes ahead. Test clients only walk, so a real match may differ.

## 2026-10-31 — CoD2 Plus protocol designed

- `plus` is the line for changes that do not fit stock clients. OpenCoD2-Plus is its client, and code flows one way, from here to there. The design is in [plus-protocol.md](../architecture/plus-protocol.md); nothing is implemented.
- The server keeps announcing 118 and the two sides agree in the `connect` handshake, because CoD2x browsers hide anything but 118 or 120 and a new number would need a new master. A mismatch falls back to 1.3, so the repositories can be released apart.
- Left open: what compression is worth it (milestone 0 measures that first), and OpenCoD2-Plus's license, which blocks any release that requires its client.

## 2026-10-31 — first release candidate

- `v1.0.0-rc1` is the first release, marked as a pre-release: the six CI binaries of the tagged commit, each with `LICENSE` and the example cfg. From here `master` takes fixes only.
- The project number is separate from the game versions 1.0 and 1.3, which still name what each binary announces.
- Left open: the bots mod is not in the archives (`scripts/install_bots.py` needs the repository), and packing is by hand until a second release asks for a script.

## 2026-10-31 — `net_altPort` on the real masters

- Tested on the maintainer's public server, which settles the masters left untried in the stage below: both ports answer (115 and 118), the server is listed for 115 on both masters, and it appears in a CoD2x 1.4 client's online browser.
- A real CoD2x client joined through the second port and fetched the `mp_rhine` and `mp_harbor` iwd (26 MB) over HTTP while a real 1.0 client played the same match.
- Left open: the plain 1.3 browser was not checked. A direct `getservers 118` returns a capped 111 servers without this one, so that query proves nothing.

## 2026-10-31 — one process for 1.0 and 1.3

- Real 1.0 (from the disc) and 1.3 clients played one match on one 1.0 build, kills both ways, so only the listing was missing: `net_altPort` is a second socket that announces 1.3. Checked with the smoke test and a fake master; real masters not tried, and that was left out on purpose: a test would publish the server.
- The hard part was data, not protocol: `iw_15.iwd` overrides 33 stock files and is referenced on every map, so a mixed server runs the disc's iwds. `mp_rhine` and `mp_harbor` work for both from a separate iwd of their 15 files; the real 1.0 client loaded `mp_rhine` that way.
- Rejected a proxy (zk_libcod): the 1.0 build already switches formats per client. Left open: the 1.0 client has no HTTP download, only about 20 KB/s in game, so that iwd takes 20 minutes there.

## 2026-10-31 — bots play HQ

- A bot takes the radio by standing watch inside it, or guards it from around when its team holds it. All 15 stock maps had captures in a 5-minute run with 6 bots (1 to 5 each).
- The graph's islands decided the design: a neutral radio never leaves, so one no bot could reach stopped the game there, and 2 to 5 radios of most maps were like that. The mod drops them from `level.radio` before `hq_setup` when 3 others remain. A player on that server never sees those radios; the multi-floor graph work would give them back.
- `bots_test.py` leaves out `array index -1`: stock `hq_obj_think` reads `level.radio[-1]`, and outside developer mode the script goes on.

## 2026-10-31 — network leftovers of the audit

- Of the three deferred items one was as described: a refused `donedl` or `wwwdl` gamestate was lost, and is now sent later. The rcon reflection was wrong: wrong passwords get about 2 replies a second, whitelisted or not (10 of 2,400 in 5 s).
- The challenge note missed the real problem. The table turning over was harmless, but the global limit let 1000 made-up addresses a second delay a join by 40 s, and 3000 stop it. Retries now have their own 20 a second: 3 s at either rate.
- That lane only beats floods that do not repeat addresses (see debt.md). Rejected the stateless challenge for now: it reaches the reversed connect and authorize paths.

## 2026-10-31 — load measured

- 64-bit 1.0 on `mp_toujane` tdm with protocol clients that join a team and take delta snapshots: 20 bots alone 3% of a core; 20 clients and 20 bots 7%, 136 KB/s; 60 clients and 4 bots 12%, 400 KB/s, 171 MB, 20 snapshots a second and no stall over 150 ms. A full server is far from the 20 fps budget, so no CPU work is planned.
- `-O2` gave nothing over `-O1` (2.9% against 3.0%), so the build flags stay.
- The test clients only walk and never fire, and all ran over loopback on one 32-core WSL machine: real fights, internet paths and small hosts will cost more.

## 2026-10-31 — 64-bit by default on Linux

- `make` builds 64-bit, `make ARCH=x86` 32-bit, Windows stays 32-bit ([ADR 0010](../architecture/adr/0010-64-bit-default-on-linux.md)). Forcing `-m32` had been the maintainer's early choice, not a need.
- Checked before the switch: smoke, HTTP, bots and the harness on 64-bit, and a 15-minute ASan soak over five gametypes with no reports. Graph files came out byte-identical from both builds, so existing caches keep working.
- CI artifact names follow the default: the plain name is 64-bit, `-x86` the 32-bit one.

## 2026-10-31 — upstream review to dbe3621

- Merged voron00 up to `dbe3621` keeping our tree (`-s ours`): six commits read, two lines of their work taken. `iplist.txt` now also checks a proxied client's real address, through our trusted `proxy_realip`, and `sqrtInv` uses `I_rsqrt`, which drops `Q_rsqrt` and its `long` type punning.
- Rejected their `libcod_t` move: it clears speed, gravity, item pickup, animation and bot input on every `ClientSpawn` and map change, and it parses the client's `ip` key with `NET_StringToAdr`, so any client could set `getIP()` or make the main thread wait on DNS. Rejected the `inuse` checks: the VM already raises "removed entity" first (tested). SSE stays behind [the x87 decision](../roadmap/debt.md).
- Upstream's later work on `libcod_t` will conflict with our per-slot arrays; read those commits by hand.

## 2026-10-31 — lean pass

- From the audit: copied libcod helpers, Makefile rules and test helpers merged, unused platform code removed, 1,420 lines fewer. Script error texts and the build commands of every configuration stayed the same.
- The one behaviour change is on purpose: `graphAutodiscover` uses the typed flood of `graphAutodiscoverEx`. Same nodes, 23 fewer edges on `mp_toujane`; nothing in the repo calls the plain one.
- The stream stubs stay: `com_files.cpp` and `Sys_Init` still call them. Only the disabled `#else` thread went.

## 2026-10-30 — bots: patrols and ammo

- From the audit. Its cause for the graph islands was wrong: dropping nodes without links moved mp_carentan from 10.1% to 10.0%. They are upper floors and cellars with a spawn of their own, the multi-floor gap; patrols now skip what a bot cannot reach (39 of 300 picks to 0).
- A bot with no ammo left pressed reload forever; it changes weapon or charges now. A bot that spawns on a cut-off floor still stays there ([../roadmap/debt.md](../roadmap/debt.md)).

## 2026-10-30 — logs, CI and docs

- From the audit. A fatal error's reason now reaches the console log and Linux flushes the logs before `_exit`; the launchers keep five old console logs. CI starts each published Linux binary without game files and expects exit code 1; the Windows binary is still only built.
- The docs caught up with the 64-bit build, which they still called impossible.

## 2026-10-30 — script callbacks

- From the audit. `CodeCallback_DPrintf` cleared the arguments of the running builtin, because `stackGetParams` prints on a type mismatch; `getArrayKeys` dropped integer keys; re-entry guards stayed set after a `Com_Error`, so a callback never ran again.
- `connectionlessPacket` was reported broken and is not: the three stray `0xff` bytes read as whitespace by the tokenizer.

## 2026-10-30 — libcod data safety

- From the audit. `ATTACH` and `VACUUM INTO` wrote files past `sqlite_open`'s folder; `map_restart` dropped queued async SQLite writes (498 of 500 in a test); on Windows `json_save_async` only worked once, confirmed by running the `.exe` through WSL; big JSON or a 64 KB cell ended the map; `mysql_*` had no gate, timeouts or queue cap.
- Outside developer mode a script error does not stop the thread: the statement goes on with `undefined`. Tests must check return values, and the `stackPushUndefined()` after `stackError()` is needed.
- Left open: many distinct cells of a few KB in one sync query can still run the string pool out; only each cell is cut.

## 2026-10-30 — network floods

- From an audit of the whole repo. `donedl` before entering the game cost 95% of a core and 130 MB in 6 s; `connect` had no limit; `getchallenge` shared the 10 replies a second of `getinfo`; a full bucket table refused every new address; bans were only read in the authorize reply. Fixed; the `donedl` run uses 1% of a core now.
- Rejected: limiting `donedl` by `messageAcknowledge`, which the client chooses. A per-slot budget covers every gamestate a client can trigger.
- rcon's global limit runs before the password now, at the maintainer's choice: blind guessing ends, and during a flood only `sv_rconWhitelist` and local tools get rcon. The entry eviction change could not be tested, since 127.x is exempt from the lockout.

## 2026-10-29 — bot script error cascade located; repaths and grenade suicides

- The "rare cascade when a bot joins a freed slot during a grenade kill" was misdescribed: 120 `developer 2` runs (tdm, dm, sd, ctf) showed one error source, stock `sd.gsc` (defuser killed on the last tick still defuses, lines 1925–1926). A grenade never passes to the next player in a slot: `G_FreeEntityRefs` clears `parent`, so a gone player's grenade does no damage. `bots_test.py` leaves out exactly that stock race.
- The same runs showed DM failing `bots search paths sparingly` in 16 of 40: repath on every goal-node change and after every combat tick. Fixed in the mod (moving goal twice a second, combat repath at most 0.5 s away). Grenade suicides were measured with a probe: most walked into their own grenade, the rest threw at cover past the 150-unit check; both fixed, 2.8 to 1.4 per 100 throws. Fight runs failing any check: 19 of 80 before, 1 of 24 after.

## 2026-10-29 — bot graph reload per SD round measured

- Rejected a graph cache across `map_restart`: `graphLoad` of a saved graph takes 0.36–0.40 ms on mp_toujane (1370 nodes), 0.44–0.51 ms on mp_burgundy (1659) and 0.57–1.08 ms on mp_carentan (2040), against a 50 ms frame. Building a graph the first time a map is played costs more, but happens once and is saved.
- If ever needed, `graphLoad(path, 1)` already keeps a graph across map restarts and map changes; the mod would only have to find its id again (for example in a cvar).

## 2026-10-29 — MySQL on 64-bit Linux

- `make ARCH=x64 WITH_MYSQL=true` links the system client (`mariadb_config`/`mysql_config`, or `MYSQL_LIBS`); the vendored 5.7 headers work with MariaDB's library (only `field->name`, the first member, is read). CI builds it without publishing.
- Fixed while testing against a private `mariadbd`: a 0 handle crashed the server; the async worker wrote `done`/`result` without the lock (TSan: 15 races before, none after); `mysql_close` left `mysql_reuse_connection` pointing at the closed connection; `int64 == int` was a type error in the VM, which broke `handle == 0` in every build.
- Local harness: `t_mysql.py` added; `t_zk4` placed `a` next to b's random spawn, sometimes inside a wall, and now picks a clear spot.

## 2026-10-29 — smoke and sightTracePassed

- Not a gap: in the 1.3 dedicated server (`cod2_lnxded`, `pc_1.3_1_1`) `sightTracePassed` also sees through smoke. `SV_FX_GetVisibility` reads blockers that only the client adds while drawing smoke particles; the dedicated server initialises the FX system, registers effects and reads their length, but never runs them, so the answer is always 1. The stub was right; it is now documented.
- Rejected: reversing the FX system (about 10k lines, Raven's effects code) for no change on a dedicated server; OpenCoD2 has it but no license, so it is read only ([ADR 0004](../architecture/adr/0004-upstream-and-references.md)). Left open: a smoke model of our own for bots, off by default, if wanted.

## 2026-10-29 — Linux 64-bit build

- `make ARCH=x64` ([ADR 0009](../architecture/adr/0009-linux-64-bit-build.md)): upstream already builds 64-bit, so only the Makefile, Mbed TLS's AES-NI flags (`-maes -mpclmul`), `rip` in the crash report and six libcod format strings changed. 32-bit stays the default.
- Verified on x64: smoke (1.0, 1.3), bots dm/sd/ctf (1.0) and dm/sd (1.3), HTTP, an 11-minute ASan rotation with 10 bots. The local GSC harness: 17 of 22 pass; the other 5 fail the same way on 32-bit (tests not updated for `sv_libcodUnsafe`, an old scratch path, changed messages; `t_collide` is position-dependent).
- Left open: making x64 the default, a Windows x64 build, the engine's `-Wformat` warnings on x64 (kept as upstream has them).

## 2026-10-29 — map ambience switches

- `g_ambientSound`, `g_fireFx`, `g_smokeFx`, `g_weatherFx`, `g_fog`: zPAM's `scr_allow_ambient_*` done in the engine, so they work for every mod and custom map. Looped effects are matched by the folder of their file; their entities are still spawned with `SVF_NOCLIENT`, as scripts keep and delete them.
- Played by hand: walking skipped steps on servers inside WSL2, and also on the build from before the upstream merge; the stock `CoD2MP_s.exe` and the fork's Windows build, both run natively, played smoothly ([../development/testing.md](../development/testing.md)).

## 2026-10-29 — upstream sync: q_shared and com_math review

- Merged voron00 up to `672a220`: `q_shared` and `com_math` reviewed (string helpers split into `com_shared.cpp`), double literals turned into floats across `bgame` and `game`, `sv_fastDownload` loop fix, SQLite 3.54.1.
- Conflicts: `bg_animation_mp.cpp` kept the fork's 1.3 constants (folded `46.25f`, float start-time division, which upstream still divides as integers); `q_shared` took upstream's and re-applied `I_strcmpConstantTime`, the `>=` info-string checks and the printf attributes; the fast download loop kept `sv_fastDownloadSpeed`.
- Rejected for now: upstream's SSE math flags; the Makefile stays on x87 and `sse_mathfun.h` is only included with `USE_SSE2` ([../roadmap/debt.md](../roadmap/debt.md)). Verified with smoke tests and ASan bots runs (dm, sd, ctf on 1.0; dm, sd on 1.3) and a rotation soak.

## 2026-10-24 — animation script as the 1.3 client

- Compared with the 1.3 client (CoD2MP_s.exe) while porting it into OpenCoD2-Plus: the parser set the strafe flags 0x10/0x20 for every condition but STRAFING (1.3 `0x4f7f54` checks STRAFING only), which turned the legs of 55 anims (the MG42 ones too) as strafes; `BG_IsCrouchingAnim` counted the crouched runs and turns and not the crouched stumbles (`0x4f9750`), and it and `BG_IsProneAnim` answered a bit mask, not 0 or 1, so two prone anims compared as a stance change (`0x4f97b0`).
- `BG_SetNewAnimation` divided the start time as integers, so every looping anim started at its first frame (1.3 divides as floats, `0x4f9adb`); the angles, swing, blend and rate code now uses 1.3's float constants (`0x4fa000`, `0x4fa230`, `0x4f9850`, `0x4f9d80`, `0x4faff0`), with 1/130 multiplied as 1.3 does.

## 2026-10-24 — player controllers as floats

- `BG_Player_DoControllersInternal` multiplied the torso, neck and head angles by double literals (`0.69999999`, `0.30000001`, ...) and `fLeanFrac * 50.0 * 0.925`; 1.3 (`0x4fa8c4`, controllers `0x4fac80`-`0x4fad54`) uses only float constants, with `50 * 0.925` and `50 * 0.075` folded to `46.25f` and `3.7500002f`. Under x87 the double products rounded differently in the last bit now and then; the hit-location bones follow 1.3 exactly now.

## 2026-10-24 — zk_libcod batch 6: last functions

- `getAuthorizationStatus`, `setActivateOnUseButtonRelease`, `lookAtKiller`, `playScriptAnimation` ported. The authorize answer is kept per challenge and copied to the client before `ClientConnect`, so the connect callback can read it.
- Left out: `setWeaponFuseTime` and `setWeaponRaiseTime` (`PM_Weapon` predicts both on the client; ADR 0003's rule). With this batch every zk_libcod builtin is either here or in the left-out list.

## 2026-10-24 — zk_libcod batch 5: mod folders

- `fs_callbacks`, `fs_gametypes`, `fs_mapScriptDirectories`, `fs_replaceStockMaps`, `loc_loadLocalizedMods` ported; every `_callbacksetup` lookup (stock and libcod) goes through `Libcod_CallbacksScript`.
- `fs_replaceStockMaps 0` changes manymaps: a stock map's library iwd used to be linked when coming from a custom map. `loc_loadLocalizedMods` only touches the loaded lists (`sv_iwds`, `sv_iwdNames`); the referenced lists already held every non-main iwd.
- Tested in the harness except `fs_replaceStockMaps` (needs a manymaps library with a custom map).

## 2026-10-24 — zk_libcod batch 4: load and network

- `sv_isLookingAtOnDemand`, `sv_fastDownloadSpeed` and `sv_minimizeSysteminfo` ported. The minimized dvars are found by name and only moved if they have `DVAR_SYSTEMINFO` here (`sv_cheats` is `DVAR_INIT` only); turning the dvar off restores the flags on the next map.
- Not ported: `net_noFragmentationDelay`; the `#ifdef LIBCOD` loop in `SV_SendClientMessages` already sends every pending fragment before a snapshot.

## 2026-10-24 — zk_libcod batch 3: admin switches

- `g_corpseHit`, `g_spectateBots`, `g_logPickup`, `sv_botKickMessages`, `sv_noAuthorize`, `sv_authorizeTimeout`, `sv_limitLocalRcon` ported. `sv_limitLocalRcon` defaults to 0 here (zk: 1) so LAN rcon tools keep working as before.
- Not ported: `sv_disconnectMessages` (voron00 already hides that message) and `sv_botReconnectMode` (bots come back after a map change since 2026-10-17; `sv_kickbots` is mode 1).
- `sv_botKickMessages` checked with a real client in the harness; the others are one-line conditions.

## 2026-10-24 — zk_libcod batch 2: callbacks

- Nine zk_libcod callbacks in `src/libcod/libcod_callbacks.cpp`, hooked with one call each in `BG_AddPredictableEventToPlayerstate`, `G_AddEvent`, `Scr_Notify`, `VM_Notify`, `G_MoverPush`, `G_CallSpawn`, `Scr_LoadGameType`, `Com_DPrintf` and the four rate limit sites. Notify arguments are kept as `VariableValue`s with `AddRefToValue`, which covers every type; zk copies a few types by hand.
- Event callbacks do not call themselves again (a callback that plays a sound would recurse); the NotifyDebug queue drops its references in `Libcod_ShutdownLevel`.
- Tested in the harness on 1.0 and 1.3, except `CodeCallback_MoverBlockage`/`g_noMoverBlockage` (no reproducible blockage on stock maps) and `CodeCallback_CLSpam` (rate limits skip LAN addresses, and the test only has local ones).

## 2026-10-24 — zk_libcod batch 1: precache limits

- `g_safePrecache`, `g_reservedModels`, `logErrors`, `error()` and the `execute*` aliases ported from zk_libcod. The stand-ins take model and effect index 1, set in `Libcod_SpawnServerConfigstrings` right after `SV_SpawnServer` empties the configstrings; the precache dvars are latched and registered again there.
- `logErrors` prints only the message: without developer the VM keeps no source positions (zk notes its lookup tables can be stale then).
- `make WITH_LIBCOD=false` shares `obj/` with the default build; mixing them fails to link until the folder is removed.

## 2026-10-24 — fprintln is stock

- `fprintln` writing each argument followed by `,` and no newline matches the stock game: OpenCoD2-Plus reversed the same function from the 1.3 client, in its `g_scr_main_mp.c`, with the same body. Gap closed, nothing changed.

## 2026-10-24 — graph node cap

- `sv_graphMaxNodes` defaults to 16384: generated graphs need 15014 nodes on `mp_brecourt` and 1377–3788 on the other stock maps (1.0 and 1.3 maps measured with no cap). Generation adds under a second to the first load only; a bots run on `mp_brecourt` showed no hitches after loading.
- Rejected: caching the graph across SD rounds; it is read back from a binary file in milliseconds, and a persistent graph would leak on a map change.

## 2026-10-24 — snapshot counters and the clock wrap

- Risk R3 closed. The seven snapshot counter checks in `SV_Frame` reload the map instead of `Com_Shutdown`: `SV_SpawnServer` already resets every counter, so players stay connected. A fast restart resets the archived and cached ones too, so round-based modes rarely get there.
- Audit of `Sys_Milliseconds` at day 24.8: every use compares differences, which wrap safely with `-fwrapv`; `Com_Frame` loses one frame (`com_lastFrameTime` is clamped). `getSystemMilliseconds` jumps back to 0 for scripts. No change needed.
- Checked by writing the counters through `/proc/<pid>/mem` with a client and bots connected, on 1.0 and 1.3.

## 2026-10-24 — time wrap restart between maps

- Risk R2 closed: `SV_Map_f` shuts the server down before loading the map once `svs.time` passes `0x60000000` (day 18.6); `SV_Frame`'s mid-match restart at `0x70000000` stays as the fallback. The snapshot counters were already reset on every map load, so only `svs.time` grows across maps.
- `SV_Shutdown` cleared `svs.redirectAddress` with the rest of `svs`, so an rcon command that shut the server down replied to an empty address; it is kept now.
- Checked by writing `svs.time` through `/proc/<pid>/mem` from a local harness test (the test process is the server's parent, so ptrace rules allow it), on 1.0 and 1.3.

## 2026-10-24 — full dvar pool

- Risk R4 closed: dvars named by a script, the console, rcon or a config check `Dvar_CanCreate` first, so a full pool (1280) is a script error or a printed message; engine registrations stay fatal, as in the binary.
- Checked with a local harness test that fills the pool from a script and then sets new names over rcon, on 1.0 and 1.3.

## 2026-10-24 — unsafe builtins behind a dvar

- Risk R5 closed ([ADR 0008](../architecture/adr/0008-unsafe-builtins-behind-a-dvar.md)): shell, raw memory, raw path and any-address builtins fail without `+set sv_libcodUnsafe 1`; `sqlite_open` is kept under `fs_homepath/<mod>`; HTTP refuses private addresses without `sv_httpAllowPrivate`. Off by default, so old mods need the dvar.
- Both dvars are read once at startup: a script's `setCvar` uses the internal source and ignores `DVAR_INIT`. `fread` and the other handle functions are gated too, since a forged handle is a raw pointer.
- Checked with `scripts/http_test.py` (now starts with `sv_httpAllowPrivate 1`) and a local harness test on 1.0 and 1.3.

## 2026-10-24 — sv_pure left as is

- Risk R1 closed as an inherent limit, not fixed: the client (`FS_ReferencedIwdPureChecksums`, read in OpenCoD2-Plus) sends only the iwds it has referenced, in a 1024-byte command, so requiring every server iwd drops legit clients, and a cheater with the stock files computes the same pure checksums from the `checksumFeed`.
- Rejected: a draft that required all checksums and removed the protocol 119 skip.

## 2026-10-24 — walkable normal as a float

- `MIN_WALK_NORMAL` was the double `0.69999999`; every site that uses it (mantle `0x512131`, prone `0x514863`/`0x5149ea`/`0x514be8`/`0x514eaa`, pmove `0x5172b6`/`0x519db7`, missile `0x521f18`) compares with the float `0.7` at `0x5c427c` in 1.3, as `WALKABLE_NORMAL_Z` already did in the collision code. Only a normal of exactly `0.7f` changes side.

## 2026-10-23 — eye bob

- `BG_GetSpeed` used the 3D velocity, so the shot origin (`G_GetPlayerViewOrigin`) bobbed while jumping or falling; 1.3's game (`0x4fde06`) and client (`0x4cfa44`) use x and y only. Found while porting the client's view in OpenCoD2-Plus, which had the same bug.
- `BG_GetBobCycle` divided as integers, so the server's eye never bobbed at all and the `BG_GetSpeed` bug hid behind it; 1.3 (`0x4fddb6`) divides by `255.0f`. OpenCoD2-Plus's server eye test checks both through libcod's `getViewOrigin` (the stock `getEye` is the origin plus 40).

## 2026-10-22 — README front page

- The six READMEs now open with what the server is for, "What it does today", how to run it and a section for contributors; build, running, testing and layout fold into `<details>`, with Notice and License at the end ([ADR 0007](../architecture/adr/0007-readme-front-page.md)), following OpenCoD2-Plus.
- "How to run" promises a Releases page that does not exist yet: publishing releases is open.

## 2026-10-22 — documentation system

- Project map, conventions, engine facts and open leads moved from a local `CLAUDE.md` and the assistant's private memory into `AGENTS.md` and `docs/` ([ADR 0006](../architecture/adr/0006-ai-documentation-layer.md)).
- `scripts/check_docs.py` runs locally, not in CI, so doc edits do not start builds.
- Rejected: committing `CLAUDE.md`; it stays local for machine-specific paths.

## 2026-10-22 — upstream sync: xanim review

- Merged voron00 up to `8301c00`: xanim code reviewed (`xanim_calc.cpp` folded into `xanim.cpp`), the old `test/` folder removed, named walkable-normal constants.
- `src/qcommon/qcommon.h` conflicted only by line endings; ours (LF) kept plus upstream's one new line.
- Verified with ASan bots runs (dm, sd, ctf on 1.0; dm, sd on 1.3) and a 10-minute rotation; hit locations spread over the whole skeleton.

## 2026-10-18 — listen server and rcon errors

- `LISTEN_SERVER` lets a client embed this server for local games (FX system recreated after `dedicated 1`); this repo's builds are unchanged.
- An error raised inside an rcon command now ends the redirect before unwinding, instead of writing over a freed stack buffer.

## 2026-10-17 — base hardening

- Format strings checked at build time, map name overflows refused, stack protector, FORTIFY, RELRO, `-fno-strict-aliasing -fwrapv`.
- Clean SIGTERM/SIGINT/SIGHUP quit, `g_logRotateSize`, `net_strictPort`, per-thread `sigaltstack`, systemd unit, Windows threads through a stdcall wrapper.
- Left open: `sv_pure` bypass, long-run time wraps, unsafe builtins behind a dvar ([../roadmap/debt.md](../roadmap/debt.md)).

## 2026-10-17 — audit of the fork

- A six-area review found about 60 issues: player and bot argument checks, level state reset on every `G_InitGame` with `libcodLevelGeneration`, SQLite/exec references and locking, HTTP limits, rcon guess counting and `sv_rconWhitelist`, WAV parsing, deferred map commands.
- The fake master check added to the smoke test found that `+set x ""` was dropped on Linux.

## 2026-10-17 — zk_libcod port completed

- Batches A–H: callbacks, player/weapon/admin functions, per-player visuals, script model physics and bullet drop, JSON, HTTP/WebSocket, sounds through voice chat.
- Libraries vendored and built in ([ADR 0002](../architecture/adr/0002-vendored-libraries.md)); names kept, unsafe or prediction-breaking functions left out ([ADR 0003](../architecture/adr/0003-zk-libcod-names.md)).
- Detailed change list moved from the READMEs to `docs/CHANGES.md` ([ADR 0005](../architecture/adr/0005-readme-and-changes.md)).

## 2026-10-16 — bots mod

- Bots navigate per-map waypoint graphs with A\*, hunt and patrol, use sights, grenades and knives; SD and CTF roles followed on 2026-10-17.
- `scripts/bots_test.py` checks graphs, paths, combat and objectives; CTF pickups are infrequent and can flake.
- Left open: HQ, multi-floor cells, graph node cap on `mp_brecourt`, a rare script error cascade.

## 2026-10-13 — fork started

- MinGW Windows build, game version chosen at build time ([ADR 0001](../architecture/adr/0001-game-version-at-build-time.md)), CI for four builds, launchers and `server.cfg` generator.
- First hardening: rcon lockout, bounded libcod strings, 1.3 fragment offsets, protocol 119 systeminfo overflow, `dedicated 1`, 64-bit file offsets, monotonic clock.
- Smoke test against a real game folder, six-language README with a Transparency section.
