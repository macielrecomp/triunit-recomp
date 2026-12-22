"""tools/quality/replay_check.py: the shared run of several routes gives each one its receipt's chain, and a seeded fault
(one bit of main RAM) fails exactly the routes that pass through it. Local: ROM and route receipts."""
from concurrent.futures import ThreadPoolExecutor
import json
import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.mk3 import explore, replay
from tools.quality import replay_check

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


if __name__ == '__main__':
    unittest.main()
