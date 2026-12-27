#!/usr/bin/env python3
"""Fuzzes the server's network input with libFuzzer and AddressSanitizer.

Usage: python3 scripts/fuzz/fuzz_packets.py <game dir> --out <folder>
           [--protocol 115|118] [--plus] [--seconds 60] [--jobs 8] [--input <file>]

Needs clang with its sanitizer libraries, and a CoD2 folder with only stock
iwds. Builds an instrumented server in <folder> with fuzz_packets.cpp linked in
and runs --jobs of them on the same corpus. The corpus is kept, so a later run
goes on from it. Exits 1 if one of them found something: the reports and the
crash-* inputs are in <folder>, and --input replays one input.
"""
import argparse
import os
import pathlib
import socket
import subprocess
import sys
import zipfile

REPO = pathlib.Path(__file__).resolve().parents[2]
# array bounds as well: most of the engine's memory is in one hunk, where
# AddressSanitizer does not see one object overrun into the next
SANITIZE = '-fsanitize=address,bounds -fno-sanitize-recover=bounds'
WRAP = ('_Z9Com_Framev', '_Z9Com_Error11errorParm_tPKcz', '_Z14Sys_SendPacketiPKv8netadr_t')

COMMANDS = ['userinfo "\\name\\x\\rate\\25000\\snaps\\20"', 'disconnect', 'cp 1 2 3 @ 4 5 6', 'vdr',
            'download main/iw_00.iwd', 'nextdl 0', 'stopdl', 'donedl', 'retransdl 0', 'muteplayer 1',
            'unmuteplayer 1', 'wwwdl ack', 'wwwdl fail', 'wwwdl done', 'wwwdl bbl8r', 'wwwdl chkfail',
            'say hello', 'say_team hello', 'tell 1 hello', 'score', 
            'give all', 'god', 'noclip', 'ufo', 'kill', 'follownext', 'followprev', 'where',
            'callvote map mp_toujane', 'callvote kick p1', 'callvote g_gametype dm', 'vote y',
            'gc 1', 'setviewpos 0 0 0 0', 'entitycount', 'printentities']
PACKETS = ['v', 'getstatus xxx', 'getinfo xxx', 'getchallenge 0 "guid"', 'connect "\\protocol\\118"',
           'ipAuthorize 1 accept KEY_IS_GOOD 1 0', 'rcon x status', 'disconnect']


NUMBERS = ['-1', '64', '65536', '2147483647', '-2147483648']


def packed(op, data, *head):
    return bytes([op, *head]) + len(data).to_bytes(2, 'little') + data


def write_seeds(corpus):
    seeds = [packed(player | 5, c.encode()) for c in COMMANDS for player in (0, 0x80)]
    # numbers past every limit, where a command takes one
    seeds += [packed(0x45, f'{n} axis'.encode()) for n in NUMBERS]
    seeds += [packed(5, f'{c} {n} {n}'.encode()) for n in NUMBERS
              for c in ('nextdl', 'retransdl', 'muteplayer', 'unmuteplayer', 'tell', 'cp', 'gc', 'setviewpos')]
    seeds += [packed(0, p.encode() + b'\n\0\1\2\3') for p in PACKETS]
    # voice from the player itself: the qport (BASE_PORT), a packet count, sizes and data
    seeds += [packed(player | 0x40, b'v\n' + (5000 + (player >> 7)).to_bytes(2, 'little') + bytes([2, 38]) + bytes(38)
                     + bytes([20]) + bytes(20)) for player in (0, 0x80)]
    seeds += [packed(0x45, f'{menu} {answer}'.encode()) for menu in range(6) for answer in ('axis', 'allies', 'open')]
    seeds += [packed(op, bytes([count]) + os.urandom(30 * count)) for op in (6, 0x46) for count in (1, 4, 32)]
    seeds += [packed(0x44, a.encode()) for a in ('accept KEY_IS_GOOD 5 0', 'deny CLIENT_UNKNOWN_TO_AUTH', 'demo x', 'unknown')]
    seeds += [packed(5, b'download main/zz_fuzz.iwd') + b'\7\7' + packed(5, b'nextdl 0') + b'\7'
              + packed(5, b'nextdl 1') + b'\7', packed(5, b'callvote map mp_toujane') + packed(0x85, b'vote y') + b'\7']
    seeds += [packed(1, bytes(range(40)), 0), packed(2, bytes(200), 0),
              packed(3, b'\0\0\x14\5' + bytes(1300)) + packed(3, b'\x14\5\4\0abcd'),
              packed(0x83, bytes(4) + b'\x14\5' + bytes(1300)) + packed(0x83, b'\x14\5\0\0\4\0abcd'),
              packed(4, b'\\password\\x\\cl_voice\\0\\snaps\\0'), b'\7']
    for i, seed in enumerate(seeds):
        (corpus / f'seed_{i:03}').write_bytes(seed)


def write_dictionary(path):
    words = {w for line in COMMANDS + PACKETS + NUMBERS for w in line.replace('\\', ' ').replace('"', ' ').split()}
    path.write_text(''.join(f'"{w}"\n' for w in sorted(words)))


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


def build(out, protocol, plus):
    resource = subprocess.check_output(['clang', '-print-resource-dir'], text=True).strip()
    runtime = f'{resource}/lib/linux/libclang_rt.fuzzer_no_main-x86_64.a'
    flags = (f'-fno-pie -O1 -g -fno-omit-frame-pointer -msse2 -mfpmath=sse -m64 -DNDEBUG -MMD -MP -w '
             f'-DPROTOCOL_VERSION={protocol} -D_FILE_OFFSET_BITS=64 -fno-strict-aliasing -fwrapv {SANITIZE}')
    # the script VM starts its call stack at index -1 on purpose
    ignore = out / 'ignore.txt'
    ignore.write_text('[bounds]\nsrc:*scr_vm.cpp\n')
    flags += f' -fsanitize-ignorelist={ignore}'
    if plus:
        flags += ' -DCOD2_PLUS'
    harness = out / 'fuzz_packets.o'
    # LIBCOD changes the engine's structs, so the harness needs the server's settings
    subprocess.run(['clang++', '-c', *flags.replace('-MMD -MP', '').split(), '-DLIBCOD', '-DLIBCOD_COMPILE_RATELIMITER=1',
                    '-o', str(harness), str(REPO / 'scripts/fuzz/fuzz_packets.cpp')], check=True)
    link = f'-no-pie -m64 {SANITIZE} ' + ' '.join(f'-Wl,--wrap={name}' for name in WRAP)
    binary = out / 'cod2rev_lnxded'
    binary.unlink(missing_ok=True)  # make does not see a changed harness
    subprocess.run(['make', '-C', str(REPO), f'-j{min(16, os.cpu_count())}', 'CC=clang', f'PLUS={int(plus)}',
                    f'OBJ_ROOT={out}/obj', f'BIN_DIR={out}', f'CFLAGS={flags} -fsanitize=fuzzer-no-link',
                    f'LFLAGS={link}', f'LLIBS={harness} {runtime} -lm -lpthread -lstdc++ -ldl']
                   + ([] if plus else [f'PROTOCOL={protocol}']), check=True, stdout=subprocess.DEVNULL)
    return binary


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('game_dir')
    parser.add_argument('--out', required=True)
    parser.add_argument('--protocol', type=int, default=115, choices=(115, 118))
    parser.add_argument('--plus', action='store_true')
    parser.add_argument('--seconds', type=int, default=60)
    parser.add_argument('--jobs', type=int, default=8)
    parser.add_argument('--input')
    args = parser.parse_args()

    out = pathlib.Path(args.out).resolve()
    corpus = out / 'corpus'
    corpus.mkdir(parents=True, exist_ok=True)
    write_seeds(corpus)
    write_dictionary(out / 'packets.dict')
    binary = build(out, 118 if args.plus else args.protocol, args.plus)

    servers = []
    for job in range(1 if args.input else args.jobs):
        home = out / f'home{job}'
        (home / 'main').mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(home / 'main/zz_fuzz.iwd', 'w') as iwd:  # something to download
            iwd.writestr('fuzz.bin', os.urandom(20000))
        if args.input:
            fuzz = [os.path.abspath(args.input)]
        else:
            fuzz = [f'-max_total_time={args.seconds}', f'-dict={out}/packets.dict', f'-artifact_prefix={out}/',
                    '-max_len=4096', '-timeout=20', '-rss_limit_mb=4096', '-reload=5', str(corpus)]
        env = dict(os.environ, FUZZ_ARGS='\n'.join(fuzz),
                   ASAN_OPTIONS='detect_leaks=0:handle_segv=2:handle_abort=2:allow_user_segv_handler=0')
        log = open(out / f'job{job}.log', 'w')
        # the rcon password is not for the fuzzer to guess: rcon can write files
        servers.append(subprocess.Popen(
            [str(binary), '+set', 'fs_basepath', os.path.abspath(args.game_dir), '+set', 'fs_homepath', str(home),
             '+set', 'dedicated', '1', '+set', 'net_ip', '127.0.0.1', '+set', 'net_port', str(free_port()),
             '+set', 'rcon_password', os.urandom(16).hex(), '+set', 'sv_cracked', '1', '+set', 'sv_pure', '0',
             '+set', 'sv_authorizeServer', '127.0.0.1', '+set', 'sv_allowDownload', '1', '+set', 'sv_voice', '1',
             '+set', 'g_gametype', 'tdm', '+set', 'g_log', '', '+set', 'sv_maxclients', '8', '+map', 'mp_toujane'],
            cwd=home, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=log))

    failed = 0
    for job, server in enumerate(servers):
        code = server.wait()
        lines = [l for l in (out / f'job{job}.log').read_text(errors='replace').splitlines() if l.strip()]
        found = [l for l in lines if 'ERROR: AddressSanitizer' in l or 'ERROR: libFuzzer' in l or 'runtime error' in l or l.startswith('FUZZ:')]
        failed += code != 0
        print(f'job {job}: exit {code}; {found[0] if found else lines[-1] if lines else "no output"}')
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
