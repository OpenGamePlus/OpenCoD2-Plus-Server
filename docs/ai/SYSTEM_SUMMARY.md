# System summary

Live snapshot. Last updated: 2026-12-27 (`master` and `dev` at
`v1.0.0-rc5`, the latest release, plus documentation).

## Tree

```
src/                     engine, server, game, libcod (see ../architecture/overview.md)
mods/bots/               bots mod (GSC, 4 files)
scripts/                 launchers, systemd unit, cfg generator, plus.cfg, bots installer, tests, docs checker
  fuzz/                  network input fuzzer (libFuzzer in a whole server)
  linux/                 iniciar_cod2rev.sh, cod2rev@.service
  windows/               iniciar_cod2rev.bat
docs/                    this documentation, CHANGES.md
.github/workflows/       build.yml (16 jobs: 8 Linux, 3 of them arm64, and 5 Windows cross with 1.3 Plus, 1 MySQL, 2 Windows native)
Makefile                 all builds
README*.md               user README in 6 languages
AGENTS.md                agent entry point
LICENSE                  AGPL-3.0
run_bin.sh               runs bin/ from the repository (upstream's)
```

## Outputs

| Binary | Build | Accepts |
|---|---|---|
| `bin/cod2rev_lnxded` (64-bit) | `make` | protocols 115–119 (libcod) |
| `bin/cod2rev_lnxded` (64-bit) | `make PROTOCOL=118` | protocol 118 |
| `bin/cod2rev_lnxded` (64-bit, CoD2 1.3 Plus) | `make PLUS=1` | the Plus client (protocol 118 with `plus\\123`) |
| `bin/cod2rev_lnxded` (32-bit) | `make ARCH=x86` (with or without `PROTOCOL=118`) | as the 64-bit build of the same version |
| `bin/cod2rev_lnxded` (aarch64, experimental) | `make ARCH=arm64` on the ARM host | as the 64-bit build of the same version |
| `bin/cod2rev_win64.exe` (64-bit) | `make windows` / `PROTOCOL=118` | as the Linux build of the same version |
| `bin/cod2rev_win32.exe` (32-bit) | `make ARCH=x86 windows` / `PROTOCOL=118` | as the Linux build of the same version |

## State per subsystem

| Subsystem | State |
|---|---|
| Reversed engine | Upstream's; reviewed to voron00 `ab9a73a` (2026-12-27; its `libcod_t` move, SSE math, float math helpers and 64-bit script ints on 32-bit builds not taken) |
| Network hardening | Done: message/fragment bounds, rate limits, rcon lockout and whitelist, download checks, format strings |
| Logging and admin | Done: log naming/rotation/timestamps, `g_logRotateSize`, forced rate/snaps, kick/timeout messages, clean SIGTERM/SIGINT/SIGHUP quit |
| Long uptime | Time wrap restart moved to a map change after day 18.6; snapshot counters reload the map; full dvar pool is not fatal for scripts or rcon |
| Crash reports | Done: `crash.log` in `fs_homepath`, Linux and Windows |
| libcod | 203 function and 200 method entries, aliases included (`src/libcod/gsc.cpp`); zk_libcod port complete, its callbacks and dvars included (left-outs in [libcod.md](../architecture/libcod.md#not-ported-on-purpose)) ([ADR 0003](../architecture/adr/0003-zk-libcod-names.md)); shell, memory, raw path and any-address builtins need `+set sv_libcodUnsafe 1` ([ADR 0008](../architecture/adr/0008-unsafe-builtins-behind-a-dvar.md)) |
| JSON, HTTP/WebSocket, sounds | Done: yyjson, Mbed TLS 3.6.7 with own HTTP client, Speex 1.2.1 |
| Bots mod | dm, tdm, sd, ctf, hq; A\* over per-map cached graphs |
| One game for 1.0 and 1.3 | `net_altPort` (1.0 build): a second port announces 1.3, so one process is listed for both versions; run it without `iw_15.iwd` ([networking.md](../architecture/networking.md)) |
| CoD2 1.3 Plus | `make PLUS=1` ([ADR 0015](../architecture/adr/0015-plus-as-a-build-variant.md)): only the Plus client, Plus version 123, which scripts read from the read-only `sv_plus`; handshake, snapshot offset and zPAM's gameplay rules done, a real match at 40 Hz left ([plus-protocol.md](../architecture/plus-protocol.md#milestones)); the OpenCoD2-Plus client is published (v0.1.0, 2026-12-20) |
| arm64 | `make ARCH=arm64`, experimental ([ADR 0013](../architecture/adr/0013-arm64-linux-build.md)): smoke and bots pass on a Raspberry Pi 5; CI builds it on an ARM runner |
| Listen server | `LISTEN_SERVER` builds the server into a client, for the maintainer's client project; off in this repo's builds |
| Windows build | MinGW, static, 64-bit by default ([ADR 0020](../architecture/adr/0020-64-bit-default-on-windows.md)), threads through a stdcall wrapper |
| Deployment | Launchers (LAN/internet mode, port 28960), `scripts/linux/cod2rev@.service` |
| Branches and releases | Work goes on `dev`, which reaches `master` for a release; `v1.0.0-rc5` (2026-12-27, a release candidate shown as the latest release) has the CI binaries: 1.0 and 1.3 for Linux and Windows, 32 and 64-bit, 1.3 Plus for both in 64-bit, and all three for arm64 Linux (experimental), each with `LICENSE`, the example cfg and the launcher (and the systemd unit on Linux; `plus.cfg` with the Plus ones) |
| Docs | This layer plus `scripts/check_docs.py` (2026-10-22) |

## Commands

| Task | Command |
|---|---|
| Build 1.0 / 1.3 / 1.3 Plus / Windows / 32-bit | `make`, `make PROTOCOL=118`, `make PLUS=1`, `make windows`, `make ARCH=x86` |
| Smoke test | `python3 scripts/smoke_test.py <game>` (`--protocol 118` or `--plus`, `--binary <bin>`) |
| Bots test | `python3 scripts/bots_test.py <game> [--gametype sd\|ctf\|hq]` |
| HTTP test | `python3 scripts/http_test.py <game>` |
| Script VM test | `python3 scripts/script_vm_test.py <game>` |
| Plus rules test | `python3 scripts/plus_rules_test.py <game> --binary <1.3 Plus bin>` |
| Plus ID test | `python3 scripts/plusid_test.py <game>` |
| Rcon lockout test | `python3 scripts/rcon_lockout_test.py <game>` |
| Fuzz the network input | `python3 scripts/fuzz/fuzz_packets.py <game> --out <scratch>` (clang) |
| Docs check | `python3 scripts/check_docs.py` and `python3 -m unittest discover -s scripts -p 'test_*.py'` |
| Regenerate example cfg | `python3 scripts/gen_server_cfg.py` |
| Install bots | `python3 scripts/install_bots.py <game> --dest <home>` |

## Contracts

| Contract | Defined by | Consumers |
|---|---|---|
| Network protocol 115/118/119 | Stock clients | Every client; must not change |
| GSC builtins and `CodeCallback_*` | zk_libcod names | Server mods, `mods/bots` |
| Dvars | `scripts/server.cfg.example`, [../CHANGES.md](../CHANGES.md#new-variables) | Admins' `server.cfg` |
| `crash.log` format | `Sys_InstallCrashHandler` in `src/unix/unix_main.cpp`, `src/win32/win_main.cpp` | Admins, `addr2line` |
| Plus ID handshake (`pk`, `ps`, `pa`) | [../architecture/plus-id.md](../architecture/plus-id.md), `src/libcod/plusid.hpp` | OpenCoD2-Plus client, which vendors the header |
| Waypoint graph files | `src/libcod/gsc_graph.cpp` | `mods/bots` cache per map |
