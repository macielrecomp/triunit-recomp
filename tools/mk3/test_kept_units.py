"""generate.write_kept: the units kept on disk are the ones the generator writes, a damaged file is generated again and
another input makes another key. Local: ROM."""
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.mk3 import generate, roms


@unittest.skipUnless((generate.ROOT / 'roms/mk3').is_dir(), 'no local MK3 ROM')
class KeptUnits(unittest.TestCase):
    def test_kept_units_are_the_generated_ones(self):
        rom = roms.program_image(generate.ROOT / 'roms/mk3', roms.definition())
        fresh, receipt = {'mk3_one.cpp': 'int one;\n', 'mk3_two.cpp': 'int two;\n'}, {'units': 2}   # the cache alone; the real ones below
        with tempfile.TemporaryDirectory(dir=generate.ROOT / 'build/native') as folder:
            out = Path(folder) / 'out'
            out.mkdir()
            read = lambda paths: {p.name: p.read_text('utf-8') for p in paths}
            with patch.object(generate, 'KEPT', Path(folder) / 'kept'), patch.object(generate, 'scan', return_value=(None, dict.fromkeys(('positions', 'truncated', 'compile_seconds', 'decode_seconds')))), \
                    patch.object(generate, 'units', return_value=(fresh, receipt)) as made:
                for expected in (1, 1):   # generated, then read back
                    self.assertEqual(read(generate.write_kept(out, rom)[0]), fresh)
                    self.assertEqual(made.call_count, expected)
                kept, = (Path(folder) / 'kept').iterdir()
                kept.write_bytes(kept.read_bytes()[:-100])
                self.assertEqual(read(generate.write_kept(out, rom)[0]), fresh)
                self.assertEqual(made.call_count, 2)
        self.assertNotEqual(generate.kept_key(rom), generate.kept_key(rom[:-1] + b'\0' + b'\0'))

    def test_the_file_in_use_is_what_the_generator_writes_today(self):
        rom = roms.program_image(generate.ROOT / 'roms/mk3', roms.definition())
        with tempfile.TemporaryDirectory(dir=generate.ROOT / 'build/native') as folder:
            kept = {p.name: p.read_text('utf-8') for p in generate.write_kept(folder, rom)[0]}
        read, watching = set(), [True]
        sys.addaudithook(lambda event, a: read.add(os.path.abspath(os.fsdecode(a[0]))) if watching[0] and event == 'open' and isinstance(a[0], (str, bytes, os.PathLike)) else None)
        self.assertEqual(kept, generate.units(rom, generate.scan(rom)[0])[0])
        watching[0] = False
        known = {str(p) for p in generate.kept_files()}
        apart = tuple(str(generate.ROOT / d) + os.sep for d in ('roms', 'generated', 'build', 'tools/quality'))   # the image is in the key; route_keys checks the receipts
        unknown = [p for p in read if p.startswith(str(generate.ROOT)) and os.path.isfile(p) and p not in known and not p.startswith(apart) and not p.endswith(('.pyc', 'launcher_backend_build.py'))]
        self.assertEqual(unknown, [])
        self.assertTrue(read & known)


if __name__ == '__main__':
    unittest.main()
