"""Small real-compiler checks; no ROMs, GPU or retained test artifacts."""
import importlib.util
import os
from pathlib import Path
import sys
import time
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.quality import run as q

MODULE = ROOT / 'tools/quality/cpp_build.py'
if MODULE.is_file():
    spec = importlib.util.spec_from_file_location('cpp_build', MODULE)
    builder = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(builder)
else:
    builder = None


class CppBuildTests(unittest.TestCase):
    def setUp(self):
        self.assertIsNotNone(builder, 'shared object builder has not been implemented')
        self.owner = q.scratch_tree()
        self.scratch, self.cleanup = self.owner.__enter__()
        self.addCleanup(self.close)
        a, b = self.scratch / 'one', self.scratch / 'two'
        a.mkdir(); b.mkdir()
        self.header = b / 'value.hpp'
        self.header.write_text('#define VALUE 2\n')
        self.main = a / 'same.cpp'
        self.main.write_text('#include <cstdio>\nextern int value();\nint main(){std::printf("%d",EXPECTED+value());}\n')
        self.other = b / 'same.cpp'
        self.other.write_text('#include "value.hpp"\nint value(){return VALUE;}\n')
        self.flags = ['-std=c++17', '-O1', '-Wall', '-Wextra', '-Werror', '-DEXPECTED=40']
        self.env = {'PATH': str(q.DEFAULT_CC.parent) + os.pathsep + os.environ['PATH']}
        self.cache = self.scratch / 'cache'

    def close(self):
        self.owner.__exit__(None, None, None)
        self.assertFalse(self.cleanup['exists_after'])

    def build(self, *, name='result', flags=None, cached=False, timeout=60, workers=2):
        if cached and q.SYSTEM != 'windows' and builder.ccache_tool() is None:
            self.skipTest('no ccache on this machine (Linux/macOS: the one on PATH)')
        executable = self.scratch / (name + '.exe')
        result = builder.build(q.DEFAULT_CC, self.flags if flags is None else flags,
            [self.main, self.other], [], executable, self.scratch, env=self.env,
            timeout=timeout, workers=workers, use_cache=cached, cache_directory=self.cache)
        return result, executable

    def output(self, executable):
        result = q.command([executable], self.scratch, env=self.env)
        self.assertTrue(result['passed'], result['stdout'])
        return result['stdout']

    @unittest.skipUnless(q.SYSTEM == 'windows', 'a junction is a Windows link')
    def test_cache_size_counts_every_file_and_refuses_a_link(self):
        import _winapi
        with q.scratch_tree() as (scratch, _):
            (scratch / 'cache/a').mkdir(parents=True)
            (scratch / 'outside').mkdir()
            (scratch / 'cache/one').write_bytes(b'123')
            (scratch / 'cache/a/two').write_bytes(b'4567')
            self.assertEqual(builder.cache_bytes(scratch / 'cache'), 7)
            _winapi.CreateJunction(str(scratch / 'outside'), str(scratch / 'cache/a/link'))
            try:
                with self.assertRaisesRegex(ValueError, 'Linked cache entry'):
                    builder.cache_bytes(scratch / 'cache')
            finally:
                (scratch / 'cache/a/link').rmdir()   # the link alone

    def test_parallel_units_preserve_flags_linking_and_same_basename_sources(self):
        result, executable = self.build()
        self.assertTrue(result['passed'], result['stdout'])
        self.assertEqual(self.output(executable), '42')
        self.assertEqual(len(result['build_units']), 2)
        self.assertFalse(result['object_cleanup']['exists_after'])
        self.assertFalse(list(self.scratch.rglob('*.o')))

    def test_warm_cache_reuses_real_objects_without_retaining_test_objects(self):
        first, a = self.build(name='first', cached=True)
        second, b = self.build(name='second', cached=True)
        self.assertTrue(first['passed'], first['stdout'])
        self.assertTrue(second['passed'], second['stdout'])
        self.assertEqual(self.output(a), self.output(b))
        self.assertEqual(second['compiler_cache']['hits'], 2)
        self.assertEqual(second['compiler_cache']['misses'], 0)
        self.assertLessEqual(second['compiler_cache']['bytes'], 64000000)
        self.assertFalse(list(self.scratch.rglob('*.o')))

    def test_recreated_generated_unit_hits_the_shared_cache(self):
        if builder.ccache_tool() is None if q.SYSTEM != 'windows' else not builder.CCACHE.is_file():
            self.skipTest('Pinned compiler cache executable unavailable')
        for index, content in enumerate((17, 17, 29)):
            with q.scratch_tree() as (scratch, cleanup):
                source = scratch/'mk2_generated_cache_control.cpp'
                source.write_text(f'int main() {{return {content};}}\n')
                executable = scratch/'control.exe'
                result = builder.build(q.DEFAULT_CC, self.flags, [source], [], executable, scratch,
                                       env=self.env, compile_from_scratch=True)
                self.assertTrue(result['passed'], result['stdout'])
                self.assertEqual(q.command([executable], scratch)['exit_code'], content)
                self.assertTrue(result['compiler_cache']['quota_verified'])
                if index == 1:
                    self.assertEqual(result['compiler_cache']['hits'], 1)
            self.assertFalse(cleanup['exists_after'])

    def test_a_test_command_finds_its_generated_unit_in_the_cache_from_another_folder(self):
        if not (q.SYSTEM == 'windows' and builder.CCACHE.is_file()):
            self.skipTest('Pinned compiler cache executable unavailable')
        for index in range(2):
            with q.scratch_tree() as (scratch, _):
                (scratch/'own.hpp').write_text('#define OWN 7\n')
                source = scratch/'pair.cpp'
                source.write_text('#include "own.hpp"\n#include "mk5_controls.hpp"\nint main() { return OWN; }\n')
                result = q.command([q.DEFAULT_CC, '-std=c++17', '-O1', '-Inative/include', source, '-o', scratch/'pair.exe'], scratch, env=self.env)
                self.assertTrue(result['passed'], result['stdout'])
                self.assertEqual(q.command([scratch/'pair.exe'], scratch)['exit_code'], 7)
        self.assertEqual((result['compiler_cache']['hits'], result['compiler_cache']['misses']), (1, 0))

    def test_same_size_same_mtime_header_change_invalidates_cached_code(self):
        first, _ = self.build(name='first', cached=True)
        self.assertTrue(first['passed'], first['stdout'])
        before = self.header.stat()
        self.header.write_text('#define VALUE 3\n')
        os.utime(self.header, ns=(before.st_atime_ns, before.st_mtime_ns))
        second, executable = self.build(name='second', cached=True)
        self.assertTrue(second['passed'], second['stdout'])
        self.assertEqual(self.output(executable), '43')
        self.assertEqual(second['compiler_cache']['misses'], 1)

    def test_compiler_flags_invalidate_cache_and_ambient_ccache_settings_are_isolated(self):
        first, _ = self.build(name='first', cached=True)
        self.assertTrue(first['passed'], first['stdout'])
        poison = {'CCACHE_COMPILER': 'missing-compiler.exe', 'CCACHE_SLOPPINESS': 'time_macros,include_file_mtime',
                  'CCACHE_DIR': str(self.scratch / 'unrequested-cache')}
        with patch.dict(os.environ, poison):
            second, executable = self.build(name='second', flags=self.flags[:-1] + ['-DEXPECTED=41'], cached=True)
        self.assertTrue(second['passed'], second['stdout'])
        self.assertEqual(self.output(executable), '43')
        self.assertGreater(second['compiler_cache']['misses'], 0)
        self.assertFalse((self.scratch / 'unrequested-cache').exists())

    def test_compile_failure_preserves_existing_executable_and_cleans_objects(self):
        target = self.scratch / 'result.exe'
        target.write_bytes(b'preserved-existing-file')
        self.other.write_text('this is not C++;\n')
        result, executable = self.build()
        self.assertFalse(result['passed'])
        self.assertEqual(executable.read_bytes(), b'preserved-existing-file')
        self.assertFalse(result['object_cleanup']['exists_after'])
        self.assertFalse(list(self.scratch.rglob('*.o')))

    def test_deadline_is_shared_and_expired_build_cannot_link(self):
        result, executable = self.build(timeout=0.001)
        self.assertFalse(result['passed'])
        self.assertTrue(result['timed_out'])
        self.assertFalse(executable.exists())
        self.assertFalse(result['object_cleanup']['exists_after'])

    def test_cached_timeout_keeps_failure_result_and_finalizes_cache_quota(self):
        clock = type('Clock', (), {})()
        expired = [False]
        clock.perf_counter = lambda: time.perf_counter() + (120 if expired[0] else 0)
        real = q.command
        def timeout_compile(args, *positional, **kwargs):
            if '-c' in args:
                kwargs['timeout'] = 0.001
            result = real(args, *positional, **kwargs)
            if '-c' in args:
                expired[0] = True
            return result
        with patch.object(builder, 'time', clock), patch.object(q, 'command', side_effect=timeout_compile):
            result, executable = self.build(cached=True)
        self.assertFalse(result['passed'])
        self.assertTrue(result['timed_out'])
        self.assertFalse(executable.exists())
        self.assertFalse(result['object_cleanup']['exists_after'])
        self.assertTrue(result['compiler_cache']['quota_verified'])
        self.assertLessEqual(result['compiler_cache']['bytes'], 64000000)

    def test_maintenance_failure_still_measures_cache_and_preserves_cleanup(self):
        real = q.command
        for mode in ('--statistics', '--cleanup'):
            with self.subTest(mode=mode):
                clock = type('Clock', (), {})()
                expired = [False]
                clock.perf_counter = lambda: time.perf_counter() + (120 if expired[0] else 0)
                def fail_maintenance(args, *positional, **kwargs):
                    if mode in args:
                        expired[0] = True
                        return builder.failed('Simulated maintenance timeout', True)
                    return real(args, *positional, **kwargs)
                unread = patch.object(builder, 'Counter', side_effect=ValueError('Simulated unreadable statistics')) if mode == '--statistics' else patch.object(builder, 'Counter', builder.Counter)
                with unread, patch.object(builder, 'time', clock), patch.object(q, 'command', side_effect=fail_maintenance), \
                        patch.object(builder, 'CACHE_SIZE', '0MB'):   # over the limit: the sweep runs (0 = no limit for ccache)
                    result, _ = self.build(name='maintenance-' + mode[2:], cached=True)
                self.assertFalse(result['passed'])
                self.assertFalse(result['object_cleanup']['exists_after'])
                self.assertTrue(result['compiler_cache']['quota_verified'])
                self.assertGreater(result['compiler_cache']['bytes'], 0)
                self.assertLessEqual(result['compiler_cache']['bytes'], 64000000)

    def test_memory_gate_bounds_reservations_and_always_runs_one_unit(self):
        import threading
        gate = builder.MemoryGate(10)
        with gate(50):   # alone and above the budget: still runs
            pass
        lock, now, peak = threading.Lock(), [0], [0]

        def unit():
            with gate(4):
                with lock:
                    now[0] += 1
                    peak[0] = max(peak[0], now[0])
                time.sleep(0.05)
                with lock:
                    now[0] -= 1
        threads = [threading.Thread(target=unit) for _ in range(6)]
        for t in threads:
            t.start()
        for t in threads:
            t.join(10)
        self.assertEqual((peak[0], gate.free, gate.running), (2, 10, 0))

    def test_heavier_units_weigh_their_generated_includes(self):
        (self.scratch / 'graph.inc').write_text('x' * 5000)
        unit = self.scratch / 'unit.cpp'
        unit.write_text('#include "graph.inc"\n')
        self.assertEqual(builder.weight(unit, []), unit.stat().st_size + 5000)

    def test_invalid_worker_counts_and_empty_sources_are_rejected(self):
        for count in (0, builder.MAX_WORKERS + 1, True):
            with self.subTest(workers=count), self.assertRaises(ValueError):
                self.build(workers=count)
        with self.assertRaises(ValueError):
            builder.build(q.DEFAULT_CC, self.flags, [], [], self.scratch / 'empty.exe', self.scratch)

    def test_cache_tool_tampering_is_rejected_before_reuse(self):
        fake = self.scratch / 'ccache.exe'
        fake.write_bytes(b'not the pinned tool')
        with patch.object(builder, 'CCACHE', fake), self.assertRaisesRegex(ValueError, 'identity'):
            self.build(cached=True)

    def test_automatic_route_preserves_source_order_flags_and_link_options(self):
        self.assertTrue(callable(getattr(builder, 'route', None)), 'MK2 build routing is missing')
        source = ROOT / 'native/mk2/mk2_task_batch.cpp'
        argv = [q.DEFAULT_CC, '-O1', '-DVALUE=7', source, self.main, '-lbcrypt', '-o', self.scratch / 'out.exe']
        selected = builder.route(argv)
        self.assertEqual(selected['sources'], [source, self.main])
        self.assertEqual(selected['flags'], ['-O1', '-DVALUE=7'])
        self.assertEqual(selected['link_flags'], ['-lbcrypt'])
        self.assertEqual(builder.route([q.DEFAULT_CC, '-O1', self.main, '-o', self.scratch / 'one.exe'])['sources'], [self.main])
        # On Windows the MK2 build's own flags (package_native.FLAGS) take the parallel route: units, cache and progress.
        # Linux and macOS add the SDL3 -isystem folders, which the route refuses: one g++ there, as before.
        from tools.mk2 import package_native
        if q.SYSTEM == 'windows':
            self.assertIsNotNone(builder.route([q.DEFAULT_CC, *package_native.FLAGS, source, self.main, '-o', self.scratch / 'out.exe']))
        for flag in ('-c', '-E', '-MM', '-flto', '-shared', '-save-temps', '-Bother',
                     '-specs=other', '--specs=other', '-include', '@response.cpp', '--'):
            with self.subTest(flag=flag):
                self.assertIsNone(builder.route(argv[:1] + [flag] + argv[1:]))
        self.assertIsNone(builder.route([q.DEFAULT_CC, '-o', self.scratch / 'x.exe', source, self.main]))
        self.assertIsNone(builder.route([q.DEFAULT_CC, '-lbcrypt', source, self.main, '-o', self.scratch / 'x.exe']))


if __name__ == '__main__':
    unittest.main()
