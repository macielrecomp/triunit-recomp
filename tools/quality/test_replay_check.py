"""tools/quality/replay_check.py: the shared run of several routes gives each one its receipt's chain, and a seeded fault
(one bit of main RAM) fails exactly the routes that pass through it, in the three games. Local: ROMs and route receipts."""
from concurrent.futures import ThreadPoolExecutor
import json
import os
import sys
import unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.mk3 import explore, replay
from tools.mk1 import routes
from tools.quality import replay_check
from tools.quality import run as q

NAMES = ('fight', 'r1fin12', 'r5vs04', 'versus00')


@unittest.skipUnless((explore.ROUTES / 'fight.json').is_file(), 'no local MK3 route receipts')
class ReplayCheck(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.native = replay.Native(profile='game').__enter__()
        cls.receipts = [explore.load(n) for n in NAMES]

    @classmethod
    def tearDownClass(cls):
        cls.native.__exit__(None, None, None)

    def together(self, *runs):
        """[{name: verdict}] of several (receipts, mutations), side by side."""
        with ThreadPoolExecutor(len(runs)) as pool:
            return [{r['name']: r for r in rows} for rows in pool.map(lambda run: replay_check.mk3(self.native, *run), runs)]

    def test_a_fault_fails_the_routes_that_pass_through_it(self):
        at = self.receipts[0]['horizon'] - 20_000_000
        late, early = self.together((self.receipts, {'fight': (0x30000, 1, at)}), (self.receipts, {n: (0x30000, 1, 80_000_000) for n in NAMES}))
        self.assertEqual([n for n, r in late.items() if not r['passed']], ['fight'])   # the others stay equal: a clean run too
        self.assertEqual([n for n, r in early.items() if r['passed']], [])             # the same row in every route: the trunk
        block = 80_000_000 // (explore.CHAIN * replay.STEP)
        self.assertEqual({r['first_differing_block'] for r in early.values()}, {block})

    def test_the_faults_the_old_route_tests_seeded(self):
        """tools/mk3/test_fight.py and test_attract.py: a bit of main RAM, and inputs that are not the tape's."""
        attract = {**explore.load('attract'), 'horizon': 100_000_000}   # cut short: its clean run differs only where it ends
        routes = [explore.load('fight'), explore.load('match'), attract]
        specs = {r['name']: explore.ROUTE_SPECS[r['name']] for r in routes}
        tapes = [{**r, 'tape': explore.packed_tape(specs[r['name']]['input_negative']['native'])} for r in routes]
        clean, bit, pressed = self.together((routes,), (routes, {n: s['mutation'] for n, s in specs.items()}), (tapes,))
        ends = 100_000_000 // (explore.CHAIN * replay.STEP)
        self.assertEqual({n: r['first_differing_block'] for n, r in clean.items()}, {'fight': None, 'match': None, 'attract': ends})
        for name, spec in specs.items():
            self.assertEqual(bit[name]['first_differing_block'], spec['mutation'][2] // (explore.CHAIN * replay.STEP), name)
            self.assertFalse(pressed[name]['passed'], name)
        for name in ('fight', 'match'):
            at = min(set(explore.FIGHT_TAPE) ^ set(specs[name]['input_negative']['native']))[0]   # the first row only one side has
            self.assertGreaterEqual(pressed[name]['first_differing_block'], at // (explore.CHAIN * replay.STEP), name)
        self.assertLess(pressed['attract']['first_differing_block'], ends)

    def test_a_shorter_or_altered_receipt_fails(self):
        run = [json.loads(l) for l in self.native.execute(replay_check.tree_spec(self.receipts[:1], self.native.fields())).splitlines()][-1]
        self.assertTrue(explore.verdict(self.receipts[0], run)['passed'])
        for change in (dict(links=run['links'][:-1]), dict(regions={**run['regions'], 'vram': '0' * 64}), dict(dcs=run['dcs'][1:]),
                       dict(events_total={**run['events_total'], 'dma': [0, '0']})):
            self.assertFalse(explore.verdict(self.receipts[0], {**run, **change})['passed'], change.keys())


@unittest.skipUnless((q.ROOT / 'roms/mk2').is_dir(), 'no local MK2 ROM')
class Mk2ReplayCheck(unittest.TestCase):
    def test_a_fault_fails_the_routes_that_pass_through_it(self):
        names, bit = ('case03', 'case09', 'stage_c_case14'), 0x8000
        tapes, pinned = replay_check.mk2_captures(), json.loads(replay_check.MK2_EXPECTED.read_text('utf-8'))
        runs = {n: tapes[n] for n in names}
        late = tapes['case09']['end_cycles'] - 20_000_000
        runs['late'] = tapes['case09']   # one branch of the same tree; the clean routes beside it stay equal
        early = {f'early-{n}': tapes[n] for n in names}
        pressed = {**tapes['case03'], 'inputs': tapes['case03']['inputs'][:-1]}   # an input that is missing
        rows, _ = replay_check.mk2({**runs, **early, 'pressed': pressed}, {'late': (bit, 1, late), **{n: (bit, 1, 14_000_000) for n in early}})
        got = {n: replay_check.digest(r) for n, r in rows.items()}
        expected = {**pinned, 'late': pinned['case09'], 'pressed': pinned['case03'], **{'early-' + n: pinned[n] for n in names}}
        captures = {**runs, **early, 'pressed': tapes['case03']}
        self.assertEqual(sorted(replay_check.mk2_failed(got, captures, expected)), sorted(['late', 'pressed', *early]))
        self.assertEqual([n for n, sha in rows['late'][1].items() if sha != rows['case09'][1][n]], ['ram.bin'])
        clean = {n: got[n] for n in names}
        altered = {**pinned, 'case03': {**pinned['case03'], 'result': '0' * 64}, 'case09': {**pinned['case09'], 'tape': '0' * 64}}
        self.assertEqual(replay_check.mk2_failed(clean, runs, altered), ['case03', 'case09'])


@unittest.skipUnless((q.ROOT / 'roms/mk1').is_dir(), 'no local MK1 ROM')
class Mk1ReplayCheck(unittest.TestCase):
    def test_a_fault_or_another_tape_fails_the_route(self):
        """versus-a cut short: its clean run gives the expectation, then a bit of RAM, a late tape and an altered expectation fail."""
        from tools.setup import mk1
        mk1.inc_dir()
        end, tape = 1500, json.loads((routes.HERE / 'tapes/versus-a.json').read_text('utf-8'))
        with q.scratch_tree() as (scratch, _):
            (scratch / 'tapes').mkdir()
            env = {'PATH': str(q.DEFAULT_CC.parent) + os.pathsep + os.environ['PATH'], 'MK1_MUSIC_MODE': 'original', 'MK1_GAME_VOLUME': '0', 'MK1_AUDIO_LATENCY': 'safe'}
            exe, _ = routes.build(scratch)
            cases = {}
            for name, events in (('clean', tape['events']), ('bit', tape['events']), ('late', [[frame + 7, *rest] for frame, *rest in tape['events']])):
                path = scratch / 'tapes' / (name + '.json')
                path.write_text(json.dumps({**tape, 'events': events}), 'utf-8')
                cases[name] = dict(end_frame=end, tape_sha256=q.hashlib.sha256(routes.render_tape(path)).hexdigest(), comparison_sha256='0' * 64, state_sha256='0' * 64)
            with patch.object(routes, 'HERE', scratch), patch.object(routes, 'expected', return_value={'routes': cases}), ThreadPoolExecutor(3) as pool:
                rows = dict(zip(cases, pool.map(lambda n: routes.run(exe, n, scratch, {**env, **({'TRIUNIT_ROUTE_FAULT': '1000'} if n == 'bit' else {})}, mk1.seed_path().resolve()), cases)))
        self.assertTrue(rows['clean']['executed'], rows['clean'])
        self.assertFalse(rows['clean']['passed'])        # the altered expectation
        self.assertFalse(rows['bit']['executed'])        # the two presentations' final states differ
        self.assertTrue(rows['late']['executed'])
        self.assertEqual(len({r['comparison_sha256'] for r in rows.values()}), 3)
        self.assertNotEqual(rows['late']['state_sha256'], rows['clean']['state_sha256'])


if __name__ == '__main__':
    unittest.main()
