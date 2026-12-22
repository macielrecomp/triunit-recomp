"""Replay proof of a game: every route already proved against the Original runs again from reset, all in one process.

  python -B tools/quality/replay_check.py mk3            # the routes of the full battery (up to BATTERY cycles); also mk1, mk2
  python -B tools/quality/replay_check.py mk3 --long     # the longer ones: before a release or when asked
  python -B tools/quality/replay_check.py mk3 --names fight match

MK3: the receipts of tools/mk3/explore.py (build/native/mk3-m2/routes). What several tapes have in common runs once and
the machine is copied where they part (native/tests/mk3_replay_main.cpp `route`); each route's whole chain of record
hashes, from reset, its END regions, event streams and first executions are compared with its receipt, as
`explore.py regress` does. A digest check of the native run, not a new comparison with the Original.
MK2: the tapes of tools/mk2/{finisher,flow}_replays, as a tree too (native/tests/mk2_replay_main.cpp). Terminal CPU, board and
DSP memories, rasters and all the audio of a route give one digest, compared with tools/mk2/route_expected.json. `--pin REPORT...`
writes it from reports of `tools/mk2/replay.py --original`: only a route whose result repeats an approved Original's is pinned.
MK1: tools/mk1/routes.py, every route, both presentations.
"""
from pathlib import Path
import argparse
import ctypes
import hashlib
import json
import os
import sys
import time
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

ROOT = Path(__file__).resolve().parents[2]
BATTERY = {'mk3': 1_200_000_000,   # TMS cycles: the user's choice of 22/12/2026 (97 of 108 routes); the others are named as not checked
           'mk2': 2_600_000_000}   # 100 of 107
MK2_EXPECTED = ROOT / 'tools/mk2/route_expected.json'


def tree_spec(receipts, fields, mutations=None, workers=None):
    """The spec of one run of every receipt's route. mutations: {name: (word, xor, cycle)}, seeded faults of the tests."""
    from tools.mk3 import explore, replay
    spec = ['profile game', 'events', 'first all', f'every {replay.STEP} {replay.STEP} {replay.NEVER}',
            'digest ' + ' '.join(map(str, replay.masks(fields))), f'workers {workers or os.cpu_count() or 1}']
    for r in receipts:
        spec += [f'route {r["name"]}', f'horizon {r["horizon"]}', *(f'tape {c} {p} {v}' for c, p, v in explore.receipt_tape(r))]
        if r['name'] in (mutations or {}):
            spec.append('mutate {} {} {}'.format(*mutations[r['name']]))
    return spec


def mk3(native, receipts, mutations=None):
    """One verdict (explore.verdict) per receipt."""
    from tools.mk3 import explore
    rows = [json.loads(line) for line in native.execute(tree_spec(receipts, native.fields(), mutations), 600).splitlines()]
    runs = {r['route']: r for r in rows if 'route' in r}
    if sorted(runs) != sorted(r['name'] for r in receipts):
        raise RuntimeError('Replay: routes without a result: ' + ' '.join(sorted({r['name'] for r in receipts} - set(runs))))
    return [explore.verdict(r, runs[r['name']]) for r in receipts]


def mk2_captures():
    """{name: capture} of every MK2 tape; its `tape` is the identity of what is replayed."""
    from tools.mk2 import replay
    out = {}
    for path in [*sorted((ROOT / 'tools/mk2/finisher_replays').glob('*.json')), *sorted((ROOT / 'tools/mk2/flow_replays').rglob('*.json'))]:
        c = out[path.stem] = replay.read_capture(path.read_text('utf-8'))
        c['tape'] = digest([c['end_cycles'], c['cmos_sha256'], c['snapshot_frames'], c['inputs']])
    return out


def digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, separators=(',', ':')).encode()).hexdigest()


def mk2(captures, mutations=None, timeout=600):
    """({name: the route's result, `cpu34` and `sha256` of each file}, build seconds). mutations: {name: (word, xor, cycle)}, seeded faults of the tests."""
    from tools.mk2 import package_native as package
    from tools.quality import run as q
    from tools.setup import mk2 as setup
    setup.inc_dir()
    with q.scratch_tree() as (scratch, cleanup):
        env, exe, spec = {'PATH': str(q.DEFAULT_CC.parent) + os.pathsep + os.environ['PATH']}, scratch / 'mk2-replay.exe', [f'workers {os.cpu_count() or 1}']
        built = q.command([q.DEFAULT_CC, *package.FLAGS, ROOT / 'native/tests/mk2_replay_main.cpp',
                           *[ROOT / p for p in package.SOURCES if p != 'native/mk2/mk2_native_check.cpp'], *package.LIBRARIES, '-o', exe],
                          scratch, cwd=ROOT, env=env, timeout=timeout)
        if not built['passed']:
            raise RuntimeError('MK2 replay build failed: ' + json.dumps(q.compact(built))[:3000])
        for name, c in captures.items():
            cmos = scratch / (c['cmos_sha256'] + '.bin')
            cmos.write_bytes(c['cmos'])
            spec += [f'route {name} {c["end_cycles"]} {cmos}', *(f'frame {n}' for n in c['snapshot_frames']), *(f'input {t} {v}' for (t, v), (_, held) in zip(c['inputs'], [(0, 0xffffffff), *c['inputs']]) if v != held)]   # a row that changes nothing would part the trunk
            if name in (mutations or {}):
                spec.append('mutate {} {} {}'.format(*mutations[name]))
        (scratch / 'spec.txt').write_text('\n'.join(spec) + '\n', encoding='ascii')
        run = q.command([exe, ROOT / 'roms/mk2', scratch / 'spec.txt'], scratch, cwd=ROOT, env=env, timeout=timeout, output_limit=64 << 20)
    if cleanup.get('exists_after') or not run['passed'] or run['discarded_output_bytes']:
        raise RuntimeError('MK2 replay failed: ' + run['stdout'][-1500:])
    rows = {r['route']: r for r in map(json.loads, run['stdout'].splitlines())}
    if set(rows) != set(captures):
        raise RuntimeError('MK2 routes without a result: ' + ' '.join(sorted(set(captures) - set(rows))))
    return {n: [r['cpu34'], r['sha256']] for n, r in rows.items()}, built['wall_seconds']


def original_digests(reports):
    """The digests of the cases these reports of tools/mk2/replay.py --original approved, from the Original's own hashes."""
    out = set()
    for path in reports:
        for case in json.loads(path.read_text('utf-8')).get('cases', []):
            o = case.get('original') or {}
            if o.get('passed') is True and 'dsp_terminal' in o:
                files = {n: f['original_sha256'] for part in (o['memories'], o['dsp_terminal']['files']) for n, f in part.items()}
                files.update({n: o['audio'][n]['sha256'] for n in ('DAC', 'speaker', 'PCM16')}, raster=o['raster']['original_sha256'],
                             **{f'frame-{f["frame"]}': f['original_sha256'] for f in o['sampled_rasters']})
                out.add(digest([o['observed_cpu34'][0], files]))
    return out


def mk2_failed(got, captures, expected):
    return [n for n, v in got.items() if expected[n] != dict(tape=captures[n]['tape'], result=v)]


def main_mk2(args, parser):
    started, captures = time.perf_counter(), mk2_captures()
    expected = json.loads(MK2_EXPECTED.read_text('utf-8')) if MK2_EXPECTED.is_file() else {}
    unproved = sorted(set(captures) - set(expected)) if not args.pin else []
    missing = set(args.names or ()) - set(captures)
    if missing:
        parser.error('No tape: ' + ' '.join(sorted(missing)))
    picked = lambda n: n in args.names if args.names else (captures[n]['end_cycles'] > BATTERY['mk2']) == args.long
    chosen = {n: c for n, c in captures.items() if picked(n) and (args.pin or n in expected)}
    if not chosen:
        parser.error('No route of these has an expectation in ' + str(MK2_EXPECTED))
    rows, built = mk2(chosen)
    got = {n: digest(r) for n, r in rows.items()}
    if args.pin:
        proved = original_digests(args.pin)
        good = {n: dict(tape=captures[n]['tape'], result=v) for n, v in got.items() if v in proved}
        MK2_EXPECTED.write_text(json.dumps(dict(sorted({**expected, **good}.items())), indent=1) + '\n', encoding='utf-8', newline='\n')
        failed = sorted(set(got) - set(good))
    else:
        failed = mk2_failed(got, captures, expected)
    print(json.dumps(dict(game='mk2', passed=not failed, routes=len(got), failed=failed,
                          not_checked=' '.join(sorted(set(captures) - set(chosen))), never_compared_with_the_original=' '.join(unproved),
                          build_seconds=round(built, 1), seconds=round(time.perf_counter() - started, 1)), indent=1))
    return 1 if failed else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('game', choices=('mk1', 'mk2', 'mk3'))
    parser.add_argument('--long', action='store_true', help='the routes the battery leaves out')
    parser.add_argument('--names', nargs='+')
    parser.add_argument('--pin', nargs='+', type=Path, help='mk2: reports of tools/mk2/replay.py --original that approve the routes')
    parser.add_argument('--low', action='store_true', help='Windows: take only the processor time that the other proofs leave')
    args = parser.parse_args()
    if args.low and not ctypes.windll.kernel32.SetPriorityClass(ctypes.c_void_p(-1), 0x4000):   # BELOW_NORMAL; its children inherit it
        raise ctypes.WinError()
    if args.pin and args.game != 'mk2':
        parser.error('--pin is for mk2')
    if args.game == 'mk1':
        from tools.mk1 import routes
        return routes.main(args.names or [])
    if args.game == 'mk2':
        return main_mk2(args, parser)
    from tools.mk3 import explore, replay
    receipts = [json.loads(p.read_text('utf-8')) for p in sorted(explore.ROUTES.glob('*.json'))]
    if not receipts:
        parser.error('No route receipts in ' + str(explore.ROUTES))
    missing = set(args.names or ()) - {r['name'] for r in receipts}
    if missing:
        parser.error('No receipt: ' + ' '.join(sorted(missing)))
    picked = lambda r: r['name'] in args.names if args.names else (r['integral']['end']['cycle'] > BATTERY['mk3']) == args.long
    chosen, left = [r for r in receipts if picked(r)], [r['name'] for r in receipts if not picked(r)]
    started = time.perf_counter()
    with replay.Native(profile='game') as native:
        built = time.perf_counter() - started
        rows = mk3(native, chosen)
    failed = [r for r in rows if not r['passed'] or r['recapture_needed']]
    print(json.dumps(dict(game=args.game, passed=not failed, routes=len(rows), failed=failed,
                          first_executions_changed=[r['name'] for r in rows if r['first_executions_changed']],
                          not_checked=' '.join(left), build_seconds=round(built, 1), seconds=round(time.perf_counter() - started, 1)), indent=1))
    return 1 if failed else 0


if __name__ == '__main__':
    raise SystemExit(main())
