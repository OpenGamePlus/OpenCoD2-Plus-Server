#!/usr/bin/env python3
"""Tests the script VM's switch tables and libcod's raw memory functions.

    python3 scripts/script_vm_test.py /path/to/CoD2 [--binary bin/cod2rev_lnxded]

A test script is installed as a mod in a temporary folder, next to the game's
own _callbacksetup.gsc with one line added (as http_test.py does); it writes
VMTEST lines to games_mp.log, which are checked here. A switch that falls off
its last case runs OP_endswitch, which skips the case table: 12 bytes a case
on Win64, 16 on Linux x64. memory_int_set writes 4 bytes, not a long's 8.
An int64 goes whole into a vector or a float argument.
getSubStr, getArrayKeys, openfile and fgetarg get the arguments that read or
wrote out of bounds. playLoopedFx refuses an effect id outside 1..63 and
clonePlayer a player without a model, which crashed the server. SQL text that
would run the script string pool out is refused. Exits with 0 when every check passes.
"""
import argparse, json, os, re, subprocess, sys, tempfile

from install_bots import read_game_script
from smoke_test import free_port, log_lines, wait_for
from http_test import wait_line

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MOD = 'vmtest'
CALLBACKS = 'maps/mp/gametypes/_callbacksetup.gsc'
MARKER = '[[level.callbackStartGameType]]();'
HOOK = 'thread maps\\mp\\gametypes\\_vmtest::main();'

TEST_SCRIPT = r'''
main()
{
	wait 0.05;
	bot = addtestclient(); // sv_reconnectlimit refused it for the first 3 s
	logprint("VMTEST firstbot " + isPlayer(bot) + "\n");

	n = 0;
	for (i = 0; i < 3; i++)
	{
		switch (i)
		{
		case 0: n += 1;
		case 1: n += 10;
		case 2: n += 100;
		}
		n += 1000;
	}
	logprint("VMTEST switch " + n + "\n");

	p = memory_malloc(8);
	memory_memset(p, 255, 8);
	memory_int_set(p, 5);
	logprint("VMTEST memory " + memory_int_get(p) + " " + memory_int_get(p + 4) + "\n");
	big = (p - p + 5) * 1000000000; // an int64, over 32 bits on a 64-bit build
	v = (big, 0, 0);
	logprint("VMTEST int64vector " + (v[0] == float(big)) + "\n");
	logprint("VMTEST int64param " + (sin(p - p + 90) > 0.9) + "\n");
	memory_free(p);

	s = "";
	for (i = 0; i < 1100; i++)
		s += "a";
	logprint("VMTEST substr " + isDefined(getSubStr(s, 0, 1024)) + " " + getSubStr(s, 0, 1023).size + " " + isDefined(getSubStr("abc", 5)) + "\n");

	logprint("VMTEST arraykeys " + isDefined(getArrayKeys(spawnstruct())) + " " + isDefined(getArrayKeys(spawn("script_origin", (0, 0, 0)))) + " " + getArrayKeys(strTok("a b", " ")).size + "\n");

	f = openfile("vmtest.csv", "read");
	freadln(f);
	closefile(f);
	f = openfile("vmtest.csv", "read");
	g = openfile("vmtest.csv", "read");
	logprint("VMTEST fileio [" + fgetarg(f, 0) + "] " + g + "\n");
	closefile(f);

	s = "'";
	for (i = 0; i < 15; i++)
		s += s;
	logprint("VMTEST escape " + isDefined(sqlite_escape_string(s)) + " " + sqlite_escape_string("it's") + "\n");

	rows = "WITH RECURSIVE c(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM c WHERE n<";
	db = sqlite_open("vmtest.db");
	big = sqlite_query(db, rows + "400) SELECT n || hex(zeroblob(1000)) FROM c");
	for (i = 0; i < 20; i++) // each fails after 40 rows, which it must give back
		sqlite_query(db, rows + "40) SELECT n || hex(zeroblob(1000)) || (CASE WHEN n = 40 THEN abs(-9223372036854775807 - 1) ELSE '' END) FROM c");
	small = sqlite_query(db, rows + "50) SELECT n || hex(zeroblob(1000)) FROM c");
	logprint("VMTEST sqlrows " + isDefined(big) + " " + small.size + "\n");
	small = undefined;
	level.asyncrows = "none";
	columns = "n"; // 128 rows and 255 characters a cell are delivered at most
	for (i = 0; i < 20; i++)
		columns += ", n || '-" + i + "' || hex(zeroblob(200))";
	async_sqlite_create_query(db, rows + "128) SELECT " + columns + " FROM c", ::asyncBig);
	async_sqlite_create_query(db, rows + "50) SELECT n || hex(zeroblob(200)) FROM c", ::asyncSmall);

	kept = []; // files of 200 KB, two of which fit
	for (i = 0; i < 4; i++)
		kept[i] = json_load("scriptdata/big" + i + ".json");
	job = json_load_async("scriptdata/big3.json");
	while (!json_async_done().size)
		wait 0.05;
	logprint("VMTEST jsontext " + isDefined(kept[0]) + " " + isDefined(kept[3]) + " " + isDefined(json_async_result(job)) + " " + isDefined(json_parse("[1,[2,\"x\"]]")) + "\n");
	kept = undefined;
	kept = json_load("scriptdata/big3.json");
	logprint("VMTEST jsonagain " + kept.size + "\n");
	kept = undefined;

	kept = [];
	for (i = 0; i < 30; i++) // the strings' 16384 entries, small ones
		kept[i] = json_parse(getJson(db, rows + "1000) SELECT json_group_array(" + i + " || '-' || n) FROM c"));
	full = 0;
	for (i = 0; i < kept.size; i++)
		full += isDefined(kept[i]);
	kept = undefined;
	logprint("VMTEST jsonentries " + (full > 2) + " " + (full < 30) + "\n");

	kept = [];
	for (i = 0; i < 8; i++) // the 65536 script variables
		kept[i] = json_parse(getJson(db, rows + "15000) SELECT json_group_array(1) FROM c"));
	full = 0;
	for (i = 0; i < kept.size; i++)
		full += isDefined(kept[i]);
	many = sqlite_query(db, rows + "30000) SELECT 1 FROM c");
	logprint("VMTEST variables " + (full > 1) + " " + (full < 8) + " " + isDefined(many) + "\n");
	kept = undefined;

	logprint("VMTEST loopedfx " + isDefined(playLoopedFx(1, 1, (0, 0, 0))) + " " + isDefined(playLoopedFx(0, 1, (0, 0, 0))) + " " + isDefined(playLoopedFx(64, 1, (0, 0, 0))) + "\n");

	wait 1; // for the queries
	async_sqlite_checkdone();
	logprint("VMTEST asyncrows " + level.asyncrows + "\n");
	sqlite_close(db);
	logprint("VMTEST clone " + isPlayer(bot) + " " + isDefined(bot clonePlayer(1000)) + "\n"); // a spectator has no model yet

	logprint("VMTEST end\n");
}

getJson(db, query)
{
	rows = sqlite_query(db, query);
	return rows[0][0];
}

asyncBig(rows)
{
	level.asyncrows = "big";
}

asyncSmall(rows)
{
	level.asyncrows += " small " + rows.size;
}
'''


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('game_dir')
    ap.add_argument('--binary', default=os.path.join(ROOT, 'bin', 'cod2rev_lnxded'))
    ap.add_argument('--map', default='mp_toujane')
    args = ap.parse_args()

    failures = []

    def check(name, ok, detail=''):
        print(f'{"ok  " if ok else "FAIL"} {name}' + (f' ({detail})' if detail else ''))
        if not ok:
            failures.append(name)

    with tempfile.TemporaryDirectory(prefix='cod2rev_vm_') as home:
        text, _ = read_game_script(args.game_dir, CALLBACKS)
        if text.count(MARKER) != 1:
            sys.exit(f'{CALLBACKS} does not look like the stock file')
        newline = '\r\n' if '\r\n' in text else '\n'
        folder = os.path.join(home, MOD, 'maps', 'mp', 'gametypes')
        os.makedirs(folder)
        with open(os.path.join(folder, '_callbacksetup.gsc'), 'w', encoding='latin-1', newline='') as f:
            f.write(text.replace(MARKER, MARKER + newline + '\t\t' + HOOK))
        with open(os.path.join(folder, '_vmtest.gsc'), 'w', encoding='latin-1', newline='') as f:
            f.write(TEST_SCRIPT)
        os.makedirs(os.path.join(home, MOD, 'scriptdata'))
        with open(os.path.join(home, MOD, 'scriptdata', 'vmtest.csv'), 'w') as f:
            f.write('stale,b\n')
        for i in range(4):
            with open(os.path.join(home, MOD, 'scriptdata', f'big{i}.json'), 'w') as f:
                json.dump([f'{i}-{n}-'.ljust(490, 'x') for n in range(400)], f)

        game_log = os.path.join(home, MOD, 'games_mp.log')
        server_log = os.path.join(home, 'server.log')
        with open(server_log, 'wb') as out:
            server = subprocess.Popen(
                [args.binary, '+set', 'fs_basepath', os.path.abspath(args.game_dir), '+set', 'fs_homepath', home,
                 '+set', 'fs_game', MOD, '+set', 'dedicated', '1', '+set', 'net_port', str(free_port()),
                 '+set', 'sv_cracked', '1', '+set', 'g_gametype', 'tdm', '+set', 'g_logSync', '1',
                 '+set', 'sv_libcodUnsafe', '1', '+map', args.map],
                stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT)
        try:
            wait_for(lambda: server.poll() is not None or wait_line(game_log, r'^VMTEST end', 0.1), 120)
            check('test script finished', server.poll() is None and wait_line(game_log, r'^VMTEST end', 0.1), f'exit code {server.poll()}')
        finally:
            server.terminate()
            try:
                server.wait(timeout=10)
            except subprocess.TimeoutExpired:
                server.kill()

        lines = {l.split(' ')[1]: l for l in log_lines(game_log) if l.startswith('VMTEST ')}
        # i = 0 runs every case, 1 the last two, 2 the last; each falls off the end
        check('switch falls off its last case', lines.get('switch') == 'VMTEST switch 3321', lines.get('switch'))
        check('memory_int_set writes 4 bytes', lines.get('memory') == 'VMTEST memory 5 -1', lines.get('memory'))
        check('an int64 goes whole into a vector', lines.get('int64vector') == 'VMTEST int64vector 1', lines.get('int64vector'))
        check('an int64 is a float argument', lines.get('int64param') == 'VMTEST int64param 1', lines.get('int64param'))
        # an error leaves the builtin's result undefined; the thread goes on outside developer mode
        check('getSubStr keeps room for its terminator and its start in the string',
              lines.get('substr') == 'VMTEST substr 0 1023 0', lines.get('substr'))
        check('getArrayKeys takes arrays only', lines.get('arraykeys') == 'VMTEST arraykeys 0 0 2', lines.get('arraykeys'))
        check('fgetarg before freadln reads nothing freed; a busy read slot is refused',
              lines.get('fileio') == 'VMTEST fileio [] -1', lines.get('fileio'))
        # the string pool holds 512 KB; running out of it ends the map
        check('sqlite_escape_string refuses a result over 64 KB', lines.get('escape') == "VMTEST escape 0 it''s", lines.get('escape'))
        check('sqlite_query refuses more text than the string pool has', lines.get('sqlrows') == 'VMTEST sqlrows 0 50', lines.get('sqlrows'))
        check('JSON with more text than the string pool has left is refused', lines.get('jsontext') == 'VMTEST jsontext 1 0 0 1', lines.get('jsontext'))
        check('and loads once the script lets the rest go', lines.get('jsonagain') == 'VMTEST jsonagain 400', lines.get('jsonagain'))
        check('json_parse leaves string entries free', lines.get('jsonentries') == 'VMTEST jsonentries 1 1', lines.get('jsonentries'))
        check('json_parse and sqlite_query leave script variables free', lines.get('variables') == 'VMTEST variables 1 1 0', lines.get('variables'))
        check('an async query with too much text gets no callback', lines.get('asyncrows') == 'VMTEST asyncrows none small 50', lines.get('asyncrows'))
        check('playLoopedFx takes effect ids 1 to 63 only', lines.get('loopedfx') == 'VMTEST loopedfx 1 0 0', lines.get('loopedfx'))
        check('addtestclient works from the first frame', lines.get('firstbot') == 'VMTEST firstbot 1', lines.get('firstbot'))
        check('clonePlayer refuses a player without a model', lines.get('clone') == 'VMTEST clone 1 0', lines.get('clone'))
        if failures:
            print(open(server_log, encoding='latin-1').read()[-3000:])

    print('All checks passed' if not failures else 'FAILED: ' + ', '.join(failures))
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
