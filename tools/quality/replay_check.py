"""Replay proof of a game: every route already proved against the Original runs again from reset, all in one process.

  python -B tools/quality/replay_check.py mk3            # the routes of the full battery (up to BATTERY cycles)
  python -B tools/quality/replay_check.py mk3 --long     # the longer ones: before a release or when asked
  python -B tools/quality/replay_check.py mk3 --names fight match

MK3: the receipts of tools/mk3/explore.py (build/native/mk3-m2/routes). What several tapes have in common runs once and
the machine is copied where they part (native/tests/mk3_replay_main.cpp `route`); each route's whole chain of record
hashes, from reset, its END regions, event streams and first executions are compared with its receipt, as
`explore.py regress` does. A digest check of the native run, not a new comparison with the Original.
"""
from pathlib import Path
import argparse
import json
import os
import sys
import time
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

BATTERY = 1_200_000_000   # TMS cycles: the user's choice of 22/12/2026 (97 of 108 routes); the others are named as not checked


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


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('game', choices=('mk3',))
    parser.add_argument('--long', action='store_true', help='the routes the battery leaves out')
    parser.add_argument('--names', nargs='+')
    args = parser.parse_args()
    from tools.mk3 import explore, replay
    receipts = [json.loads(p.read_text('utf-8')) for p in sorted(explore.ROUTES.glob('*.json'))]
    if not receipts:
        parser.error('No route receipts in ' + str(explore.ROUTES))
    missing = set(args.names or ()) - {r['name'] for r in receipts}
    if missing:
        parser.error('No receipt: ' + ' '.join(sorted(missing)))
    picked = lambda r: r['name'] in args.names if args.names else (r['integral']['end']['cycle'] > BATTERY) == args.long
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
