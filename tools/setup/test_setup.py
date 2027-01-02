"""setup.py --verify-only, --progress and --requirements (no ROM needed; the ROM case runs only when roms/mk2 exists)."""
from pathlib import Path
from unittest import mock
import contextlib,hashlib,io,json,os,sys,tempfile,unittest,zipfile,zlib

sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from tools.setup import paths,setup


def row(name,data):
    return dict(path=name,size=len(data),crc32=f'{zlib.crc32(data)&0xffffffff:08x}',sha1=hashlib.sha1(data).hexdigest(),
                sha256=hashlib.sha256(data).hexdigest())


def quiet(argv):
    with contextlib.redirect_stdout(io.StringIO()),contextlib.redirect_stderr(io.StringIO()):return setup.main(argv)


class ReportTests(unittest.TestCase):
    def test_every_file_is_reported_without_stopping_at_the_first_error(self):
        with tempfile.TemporaryDirectory() as temp:
            temp=Path(temp);roms=temp/'roms';roms.mkdir()
            good,short,changed=b'a'*64,b'b'*64,b'c'*64
            manifest=dict(revision='test',roms=[row('missing.bin',good),row('good.bin',good),row('short.bin',short),
                                                 row('changed.bin',changed)])
            (temp/'manifest.json').write_text(json.dumps(manifest))
            (roms/'good.bin').write_bytes(good);(roms/'short.bin').write_bytes(short[:10])
            (roms/'changed.bin').write_bytes(b'd'+changed[1:])
            with mock.patch.object(paths,'manifest',return_value=temp/'manifest.json'):found=setup.report('mk3',roms)
        self.assertEqual([f['status'] for f in found['files']],['missing','ok','size','crc32'])
        self.assertEqual(found['checks'],['size','crc32','sha1','sha256'])
        self.assertEqual((found['program'],found['ok']),('not checked',False))

    def test_a_folder_with_a_subfolder_per_game_finds_each_game(self):
        with tempfile.TemporaryDirectory() as temp:
            temp=Path(temp);(temp/'manifest.json').write_text(json.dumps(dict(roms=[row('a.bin',b'a'),row('b.bin',b'b')])))
            for sub,names in (('mk3',('a.bin','b.bin')),('mk1',('a.bin',)),('mk',('a.bin','b.bin'))):
                (temp/sub).mkdir()
                for n in names:(temp/sub/n).write_bytes(b'x')
            (temp/'a.bin').write_bytes(b'x')
            with mock.patch.object(paths,'manifest',return_value=temp/'manifest.json'):
                self.assertEqual(setup.locate('mk3',temp),temp/'mk3')        # roms/<game>/ layout
                self.assertEqual(setup.locate('mk1',temp),temp/'mk')         # MAME set name holds more files than mk1/
                self.assertEqual(setup.locate('mk2',temp),temp)              # tie with nothing better: the folder itself
                self.assertEqual(setup.locate('mk3',temp/'mk3'),temp/'mk3')  # the game folder chosen directly

    def test_files_are_found_by_content_under_other_names_and_in_the_set_zip(self):
        # Issue #7: a current MAME set names the same chips differently and comes zipped.
        a,b,c=b'a'*64,b'b'*64,b'c'*32
        with tempfile.TemporaryDirectory() as temp:
            temp=Path(temp);roms=temp/'roms';roms.mkdir()
            (temp/'manifest.json').write_text(json.dumps(dict(revision='test',roms=[row('a.bin',a),row('b.bin',b),row('c.bin',c)])))
            (roms/'renamed.u12').write_bytes(a);(roms/'same-size.u13').write_bytes(b'x'*64)
            with zipfile.ZipFile(roms/'mk3.zip','w') as z:z.writestr('clone/other.bin',b'y'*64);z.writestr('new_name_b.u2',b)
            with zipfile.ZipFile(roms/'unrelated.zip','w') as z:z.writestr('c.bin',c)   # only <set>.zip is opened
            seen=[]
            def program(game,folder):seen.append({p.name:p.read_bytes() for p in Path(folder).iterdir()})
            with mock.patch.object(paths,'manifest',return_value=temp/'manifest.json'),mock.patch.object(setup,'program_check',program):
                self.assertEqual(setup.sources('mk3',roms),{'a.bin':roms/'renamed.u12','b.bin':(roms/'mk3.zip','new_name_b.u2')})
                partial=setup.report('mk3',roms)
                (roms/'c.bin').write_bytes(c);whole=setup.report('mk3',roms)
                self.assertEqual(setup.locate('mk3',temp),temp)   # nothing by name anywhere: the tie keeps the folder
                (temp/'mk3').mkdir();(temp/'mk3/x').write_bytes(a);self.assertEqual(setup.locate('mk3',temp),temp/'mk3')
                with mock.patch.object(setup,'ROOT',temp/'project'):
                    staged=setup.stage_found('mk3',setup.sources('mk3',roms))
                    self.assertEqual({p.name:p.read_bytes() for p in staged.iterdir()},{'a.bin':a,'b.bin':b,'c.bin':c})
                    self.assertEqual(setup.stage_found('mk3',setup.sources('mk3',roms)),temp/'project/roms/mk3')   # again: kept
                    (staged/'a.bin').unlink();(staged/'a.bin').write_bytes(b'z'*64)
                    with self.assertRaises(setup.SetupError) as conflict:setup.stage_found('mk3',setup.sources('mk3',roms))
            self.assertEqual(conflict.exception.code,'rom_conflict')
            self.assertEqual(sorted(p.name for p in roms.iterdir()),['c.bin','mk3.zip','renamed.u12','same-size.u13','unrelated.zip'])
        self.assertEqual([f['status'] for f in partial['files']],['ok','ok','missing']);self.assertFalse(partial['ok'])
        self.assertEqual(([f['status'] for f in whole['files']],whole['program'],whole['ok']),(['ok','ok','ok'],'ok',True))
        self.assertEqual(seen,[{'a.bin':a,'b.bin':b,'c.bin':c}])   # the program check saw the manifest names, once

    def test_no_two_files_of_a_manifest_share_their_content(self):
        for game in setup.GAMES:
            roms=json.loads(paths.manifest(game).read_text('utf-8'))['roms']
            self.assertEqual(len({r['sha256'] for r in roms}),len(roms),game)

    @unittest.skipUnless((paths.ROOT/'roms/mk2').is_dir(),'needs the staged MK2 ROM files')
    def test_supported_revision_passes_with_the_program_check(self):
        found=setup.report('mk2',paths.ROOT/'roms/mk2')
        self.assertTrue(found['ok'],found);self.assertTrue(all(f['status']=='ok' for f in found['files']))


class ProgressTests(unittest.TestCase):
    def run_setup(self,*extra):
        with tempfile.TemporaryDirectory() as temp:
            temp=Path(temp);(temp/'roms').mkdir();file=temp/'progress.json'
            try:code=quiet(['--game','mk2','--roms',str(temp/'roms'),'--progress',str(file),*extra])
            except (ValueError,SystemExit) as error:code=error
            return code,json.loads(file.read_text('utf-8')),[p.name for p in temp.iterdir()]

    def test_verify_only_reports_and_writes_nothing_else(self):
        code,state,names=self.run_setup('--verify-only')
        self.assertEqual(code,1)
        self.assertEqual((state['mode'],state['state'],state['step'],state['code']),('verify','failed','verify','rom_mismatch'))
        self.assertTrue(all(f['status']=='missing' for f in state['report']['files']))
        self.assertEqual(sorted(names),['progress.json','roms'])   # no .partial left behind

    def test_failed_setup_names_its_step_and_message(self):
        code,state,_=self.run_setup('--no-compile')
        self.assertEqual(code,1)
        self.assertEqual((state['mode'],state['state'],state['step'],state['code']),('setup','failed','verify','rom_mismatch'))
        self.assertEqual(state['message'],'Your ROM files do not match the supported revision.')
        self.assertTrue(state['hint'] and state['detail'])

    def test_units_are_reported_with_the_current_step(self):
        with tempfile.TemporaryDirectory() as temp:
            file=Path(temp)/'p.json'
            with mock.patch.dict(setup.PROGRESS,file=file,state=dict(state='running')):
                setup.progress('compile');setup.units(3,9);state=json.loads(file.read_text('utf-8'))
                setup.progress('seed');after=json.loads(file.read_text('utf-8'))
        self.assertEqual((state['step'],state['units']),('compile',dict(done=3,total=9)))
        self.assertEqual((after['step'],after['units']),('seed',None))


class FailureTests(unittest.TestCase):
    """Every failure reaches the launcher as a code, one plain sentence and a hint; raw output only in the log."""
    def failure(self,built,version=setup.VALIDATED_CC):
        with mock.patch.object(setup,'compiler_version',return_value=version),contextlib.redirect_stderr(io.StringIO()) as log:
            error=setup.build_failed(built)
        self.assertIn(built.get('stdout',''),log.getvalue())   # the whole compiler output stays in the log
        for text in (error.message,error.hint):self.assertNotIn('{',text);self.assertNotIn('\n',text)
        return error

    def test_compile_link_timeout_and_disk_full_builds(self):
        compile_out='In file included from x.cpp:1:\nnative/src/a.cpp:12:5: error: unused variable [-Werror]\n'
        e=self.failure(dict(passed=False,exit_code=1,stdout=compile_out,source='a.cpp'),'16.2.0')
        self.assertEqual((e.code,e.detail),('compile_failed','native/src/a.cpp:12:5: error: unused variable [-Werror]'))
        self.assertEqual(e.message,f'The game could not be compiled with g++ 16.2.0 (tested: {setup.VALIDATED_CC}).')
        self.assertTrue(e.hint.startswith('This compiler is not the tested version.'))
        e=self.failure(dict(passed=False,exit_code=1,stdout='a.o: undefined reference to `f\ncollect2: error: ld returned 1 exit status'))
        self.assertEqual((e.code,e.message),('link_failed',f'The game could not be linked with g++ {setup.VALIDATED_CC}.'))
        self.assertEqual(self.failure(dict(passed=False,timed_out=True,stdout='Shared compilation deadline expired')).code,'timed_out')
        self.assertEqual(self.failure(dict(passed=False,stdout='x.s: Fatal error: No space left on device')).code,'disk_full')

    def test_other_exceptions_name_the_step(self):
        self.assertEqual(setup.classify(OSError(28,'No space left on device'),'generate').code,'disk_full')
        e=setup.classify(SystemExit('MK1 factory CMOS failed: trace'),'seed')
        self.assertEqual((e.code,e.message,e.detail),('internal','Something went wrong while creating the factory settings.',
                                                      'MK1 factory CMOS failed: trace'))
        stop=KeyboardInterrupt();self.assertIs(setup.classify(stop,'compile'),stop)
        self.assertIsInstance(setup.classify(SystemExit(0),'compile'),SystemExit)

    def test_setup_builds_drop_warnings_as_errors(self):
        from tools.quality import run as q
        with tempfile.TemporaryDirectory() as temp,mock.patch.object(q,'WARNINGS_AS_ERRORS',False):
            ran=q.command([sys.executable,'-c','import sys;print(sys.argv[1:])','-Werror','-O2'],Path(temp))
        self.assertEqual(ran['stdout'].strip(),"['-O2']")


class SelfCheckTests(unittest.TestCase):
    """The MK3 self-check digests come from parsed values, so line ends do not matter and each piece diverges alone."""
    def output(self,pcm='0b',frontier='none',frames=(1,2,3),end='\n',transfer='0b'):
        rows=[json.dumps(dict(frame=f,cycle=f*10,rgb=f'{f:016x}',palette='aa',pcm=pcm if f==2 else '00',
                              transfer_pcm=transfer if f==2 else '00',state='ff')) for f in frames]
        return end.join([*rows,json.dumps(dict(preview=True,frontier=frontier,frames=3))])+end

    def test_digests_ignore_line_ends_and_name_the_piece_that_differs(self):
        from tools.setup import mk3
        base=mk3.self_check_digests(self.output(),3)
        self.assertEqual(base,mk3.self_check_digests(self.output(end='\r\n'),3))
        other=mk3.self_check_digests(self.output(pcm='0c'),3)
        self.assertEqual([n for n in base if base[n]!=other[n]],['mk3/self-check/speaker'])
        other=mk3.self_check_digests(self.output(transfer='0c'),3)
        self.assertEqual([n for n in base if base[n]!=other[n]],['mk3/self-check/pcm'])

    def test_a_short_run_or_a_frontier_stop_is_a_failure_not_a_digest(self):
        from tools.setup import mk3
        for bad in (self.output(frontier='0xff800000'),self.output(frames=(1,3)),''):
            with self.assertRaises(RuntimeError):mk3.self_check_digests(bad,3)

    def test_mk2_digests_need_the_whole_route(self):
        from tools.setup import mk2
        line=lambda **k:json.dumps(dict(dict(scope='mk2',through='first-fight',termination='translated_frontier_reached',frontier_pc=7,
                                             cpu34=[1,2],frames=2,frame_sha256=['a','b']),**k))
        base=mk2.self_check_digests('log\r\n'+line()+'\r\n')
        self.assertEqual(base,mk2.self_check_digests(line()))
        other=mk2.self_check_digests(line(frame_sha256=['a','c']))
        self.assertEqual([n for n in base if base[n]!=other[n]],['mk2/self-check/picture'])
        for bad in (line(frames=3),line(termination='timeout'),''):
            with self.assertRaises(RuntimeError):mk2.self_check_digests(bad)

    def mk1_output(self,game=None,audio=None,end='\n'):
        g=dict(dict(scope='mk5-decompressor',stop='decompressor-complete',a=[1,2],io=[3],live_cmos_sha256='c'*64),**(game or {}))
        a=dict(audio='original-Williams-ADPCM',command_count=6,pcm_48k_s16_mono=9,submitted=9,underruns=0,max_producer_gap_ms=5,
               music_mode='original',output_channels=1,host_gain_db=0.27,pcm_peak_abs=7,pcm_clipped=0,pcm_max_delta=3,
               pcm_max_delta_sample=1,pcm_steps_ge_8192=0,pcm_windows_2s_first_120s=[],pcm_largest_steps=[],sound_frontier='')
        return end.join([json.dumps(g),json.dumps(dict(a,**(audio or {})))])+end

    def test_mk1_digests_keep_host_timing_out_and_name_the_piece_that_differs(self):
        from tools.setup import mk1
        base=mk1.self_check_digests(self.mk1_output(),'p')
        self.assertEqual(base,mk1.self_check_digests(self.mk1_output(end='\r\n',audio=dict(underruns=3,max_producer_gap_ms=900,host_gain_db=0.3)),'p'))
        for changed,piece in ((dict(audio=dict(pcm_peak_abs=8)),'audio'),(dict(game=dict(a=[1,3])),'state'),
                              (dict(game=dict(live_cmos_sha256='d'*64)),'cmos')):
            other=mk1.self_check_digests(self.mk1_output(**changed),'p')
            self.assertEqual([n for n in base if base[n]!=other[n]],['mk1/self-check/'+piece])
        for out,picture in ((self.mk1_output(game=dict(stop='frontier')),'p'),(self.mk1_output(audio=dict(sound_frontier='0x1234')),'p'),
                            (self.mk1_output().splitlines()[0],'p'),(self.mk1_output(),None)):
            with self.assertRaises(RuntimeError):mk1.self_check_digests(out,picture)

    def test_mk1_without_an_audio_device_is_not_run_on_windows_and_a_failure_elsewhere(self):
        from tools.setup import mk1
        from tools.quality import run as q
        failed=dict(passed=False,stdout='Original audio: Windows PCM output error 2\n')
        with mock.patch.object(mk1,'seed_path',return_value=Path('seed.bin')),mock.patch.object(q,'command',return_value=failed):
            with mock.patch.object(q,'SYSTEM','windows'):
                digests,receipt=mk1.self_check('engine')
                self.assertEqual(digests,{});self.assertIn('no audio output device',receipt['not_run'])
                self.assertEqual(setup.accept('mk1',digests) or dict.fromkeys(mk1.SELF_PIECES,'not run'),dict.fromkeys(mk1.SELF_PIECES,'not run'))
            with mock.patch.object(q,'SYSTEM','linux'),self.assertRaises(RuntimeError):mk1.self_check('engine')
        with mock.patch.object(mk1,'seed_path',return_value=Path('seed.bin')),mock.patch.object(q,'SYSTEM','windows'), \
                mock.patch.object(q,'command',return_value=dict(passed=False,stdout='boot-flow: unknown option\n')),self.assertRaises(RuntimeError):
            mk1.self_check('engine')


class ReuseTests(unittest.TestCase):
    """A second Build with nothing changed reuses the generated units, the executable and the seed."""
    def test_previous_build_is_reused_only_with_the_same_inputs_and_executable(self):
        with tempfile.TemporaryDirectory() as temp:
            temp=Path(temp);exe=temp/'game.exe';exe.write_bytes(b'build');seed=temp/'seed.bin';seed.write_bytes(b'cmos')
            receipt=dict(compile=dict(inputs='k',sha256=hashlib.sha256(b'build').hexdigest()),
                         seed=dict(file=str(seed),sha256=hashlib.sha256(b'cmos').hexdigest()))
            (temp/'setup.json').write_text(json.dumps(receipt))
            with mock.patch.object(paths,'output',return_value=temp),mock.patch.object(setup,'ROOT',temp):
                self.assertEqual(setup.previous('mk1','k',exe),receipt)
                self.assertTrue(setup.kept_seed(receipt)['reused'])
                self.assertIsNone(setup.previous('mk1','other inputs',exe))
                exe.write_bytes(b'changed');self.assertIsNone(setup.previous('mk1','k',exe))
                seed.write_bytes(b'other');self.assertIsNone(setup.kept_seed(receipt))

    def test_compile_inputs_follow_flags_generated_files_and_warning_policy(self):
        from tools.quality import run as q
        with tempfile.TemporaryDirectory() as temp:
            unit=Path(temp)/'unit.inc';unit.write_text('a')
            base=setup.compile_inputs(['-O2'],[unit])
            self.assertEqual(base,setup.compile_inputs(['-O2'],[unit]))
            self.assertNotEqual(base,setup.compile_inputs(['-O1'],[unit]))
            with mock.patch.object(q,'WARNINGS_AS_ERRORS',not q.WARNINGS_AS_ERRORS):
                self.assertNotEqual(base,setup.compile_inputs(['-O2'],[unit]))
            unit.write_text('b');self.assertNotEqual(base,setup.compile_inputs(['-O2'],[unit]))

    def test_mk3_units_are_reused_only_when_they_hash_to_the_pinned_digest(self):
        with tempfile.TemporaryDirectory() as temp:
            units=Path(temp)/'tms';units.mkdir();(units/'u.cpp').write_text('int x;\n',newline='\n')
            digest=setup.units_digest({'u.cpp':'int x;\n'});marker=Path(temp)/'tms.json'
            marker.write_text(json.dumps(dict(units=1,units_sha256=digest,cases=3)))
            self.assertEqual(setup.reused_units(units,marker,digest)['cases'],3)
            self.assertIsNone(setup.reused_units(units,marker,'another pinned digest'))
            (units/'u.cpp').write_text('int y;\n');self.assertIsNone(setup.reused_units(units,marker,digest))


class ShardTests(unittest.TestCase):
    """A source that includes a generated driver gets that game's generated units, before the libraries."""
    def test_mk1_requires_every_fixed_sound_vector(self):
        from tools.mk1 import generate_audio
        # Two synthetic NOPs and seven big-endian vectors, one entry missing.
        rom=bytearray(0x4000)
        rom[:2]=b'\x12\x12'
        with mock.patch.object(generate_audio,'keys',return_value=[(0,0xc000)]):
            rom[-14:]=b'\xc0\x00'*7
            self.assertIn('case 0x0c000:',generate_audio.graph(rom))
            for i in range(-14,0,2):
                rom[i+1]=1
                with self.subTest(offset=i),self.assertRaisesRegex(ValueError,'6809'):
                    generate_audio.graph(rom)
                rom[i+1]=0

    def test_mk1_rejects_even_one_unsupported_label_in_any_graph(self):
        from tools.mk1 import generate,roms
        from tools.setup import mk1
        for part in ('task_body','main_loop','boot'):
            report={f'mk5_{part}_graph.inc':dict(unsupported=1)}
            with self.subTest(part=part),mock.patch.object(roms,'program_image',return_value=b''), \
                 mock.patch.object(generate,'texts',return_value=({},report)):
                with self.assertRaisesRegex(ValueError,'lost translated forms'):
                    mk1.texts()

    def test_driver_include_brings_the_generated_units(self):
        from tools.setup import mk2
        with tempfile.TemporaryDirectory() as temp:
            temp=Path(temp);gen=temp/'gen';gen.mkdir()
            (gen/'includes.json').write_text(json.dumps(dict(files={'mk2_first_fight_main.inc':'x','mk2_first_fight_ff800000.cpp':'y',
                                                                     'mk2_first_fight_ff880000.cpp':'z'})))
            runtime=temp/'mk2_task_batch.cpp';runtime.write_text('#include "mk2_first_fight_main.inc"   // note\n')
            copy=temp/'mk2_first_fight_ff880000.cpp';copy.write_text('')
            with mock.patch.object(mk2,'inc_dir',return_value=gen),mock.patch.object(paths,'generated_flags',return_value=[]):
                args=paths.with_generated(['g++','-Ia',runtime,'-lbcrypt','-o','x.exe'])
                kept=paths.generated_sources([runtime,copy])
                single=paths.with_generated(['g++','-c',runtime,'-o','x.o'])   # one unit compile: never the others
        self.assertEqual(single,['g++','-c',runtime,'-o','x.o'])
        self.assertEqual(args,['g++','-Ia',runtime,(gen/'mk2_first_fight_ff800000.cpp').as_posix(),
                               (gen/'mk2_first_fight_ff880000.cpp').as_posix(),'-lbcrypt','-o','x.exe'])
        self.assertEqual(kept,[gen/'mk2_first_fight_ff800000.cpp'])   # a scratch copy stands for its generated unit


class InstallTests(unittest.TestCase):
    def test_mk3_reinstall_swaps_the_package_and_keeps_the_player_profile(self):
        import shutil
        from tools.setup import install
        from tools.mk3 import preview_install as package
        from tools.quality import run as q
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp).resolve();out=root/'out';out.mkdir();(out/'mk3.exe').write_bytes(b'new build')   # resolved like paths.ROOT (/var is a link on macOS)
            product=root/package.PRODUCT;(product/'profiles/player').mkdir(parents=True)
            (product/'profiles/player/cmos.bin').write_bytes(b'player save');(product/'mk3.exe').write_bytes(b'old build')
            (product/'package.ini').write_text('old');(product/'arcade-bezel.png').write_bytes(b'old neon frame')
            def write_product(exe,where,units):
                fresh=where/package.PRODUCT;(fresh/'profiles/player').mkdir(parents=True);shutil.copy2(exe,fresh/'mk3.exe')
                (fresh/'package.ini').write_text('new');(fresh/'profiles/player/cmos.bin').write_bytes(b'seed')
                return dict(executable_sha256=q.sha(fresh/'mk3.exe'),files=3)
            with mock.patch.object(install,'ROOT',root),mock.patch.object(package,'write_product',write_product):
                found=install.mk3(out)
            self.assertEqual(((product/'mk3.exe').read_bytes(),(product/'package.ini').read_text()),(b'new build','new'))
            self.assertEqual((product/'profiles/player/cmos.bin').read_bytes(),b'player save')
            self.assertFalse((product/'arcade-bezel.png').exists())   # the old frame image is retired
            self.assertEqual([p.name for p in (root/package.STAGE).iterdir()],['product'])   # temporary root removed
            self.assertEqual(found['executable_sha256'],q.sha(out/'mk3.exe'))

    def test_mk1_install_brings_the_player_cmos_to_the_place_of_the_other_games(self):
        from tools.mk1.product import build
        def place(save=None,installed=None):
            """One install over a package whose profile/ holds `save` and whose product/profiles/player holds `installed`."""
            with tempfile.TemporaryDirectory() as temp:
                stage=Path(temp).resolve()/'stage';product=stage/'product';product.mkdir(parents=True);work=stage/'work';work.mkdir()
                seed=stage/'seed.bin';seed.write_bytes(b'f'*16384);old=stage/'profile/cmos.bin';new=product/'profiles/player/cmos.bin'
                for path,image in ((old,save),(new,installed)):
                    if image is not None:path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(image)
                with mock.patch.multiple(build,STAGE=stage,PRODUCT=product,OLD=stage/'none/product'):
                    first=build.player_cmos(seed,work);result=new.read_bytes();again=build.player_cmos(seed,work)
                self.assertEqual((again,new.read_bytes(),list(work.iterdir())),('kept',result,[]))
                self.assertEqual(old.read_bytes() if old.exists() else None,save)   # never moved, never written
                self.assertTrue((stage/'profile').is_dir())   # the launcher.ini folder
                return first,result
        player,newer=b'p'*16384,b'n'*16384
        self.assertEqual(place(player),('copied from stage/profile',player))
        self.assertEqual(place(player,newer),('kept',newer))   # a second install does not bring the old records back
        self.assertEqual(place(),('factory',b'f'*16384))
        self.assertEqual(place(b'short'),('factory',b'f'*16384))   # not a CMOS: the file stays for its owner


class VersionTests(unittest.TestCase):
    def test_setup_launcher_and_recomplauncher_share_the_setup_version(self):
        import re
        root=Path(__file__).resolve().parents[2]
        header=(root/'native/launcher/launcher_setup.hpp').read_text(encoding='utf-8')
        launcher=re.search(r'kSetupVersion="([^"]+)"',header).group(1)
        manifest=json.loads((root/'recomplauncher.json').read_text(encoding='utf-8'))
        prepare=manifest['prepare']
        self.assertEqual(setup.SETUP_VERSION,launcher)
        self.assertEqual(prepare['done'],['{install}/generated/triunit-'+launcher+'.ready'])
        self.assertFalse({'timeout','version'} & prepare.keys())
        game,=manifest['inputs']
        self.assertEqual((game['id'],game['formats']),('game',[{'type':'folder'}]))
        self.assertEqual(prepare['args'],['--prepare','--roms','{input:game}'])


class FightersTests(unittest.TestCase):
    def test_the_8x_fighter_files_are_fetched_only_after_a_yes_and_kept_only_with_their_sha(self):
        # No network and no pip: the installer and the download are stand-ins.
        from tools.remaster import provide
        good=b'network weights';ran=[];asked=[]
        def fetch(url):asked.append(url);return io.BytesIO(good if 'large' not in asked else b'another file')
        weights={'large':('large.pth',hashlib.sha256(good).hexdigest()),'light':('light.pth',hashlib.sha256(good).hexdigest())}
        with tempfile.TemporaryDirectory() as d,mock.patch.object(provide,'WEIGHTS',weights),contextlib.redirect_stdout(io.StringIO()) as said:
            folder=Path(d)/'fighters_8x'
            with mock.patch.object(provide,'PYTHONS',((3,0),)),self.assertRaises(SystemExit):provide.provide(folder,lambda _:'YES',ran.append,fetch)   # a Python the fixed versions do not exist for
            self.assertEqual(provide.provide(folder,lambda _:'yes',ran.append,fetch),1)          # only YES is a yes
            self.assertEqual((ran,asked,folder.exists()),([],[],False))
            self.assertIn(provide.ORIGIN+'v0.1.0/large.pth',said.getvalue());self.assertIn(provide.RUNTIME,said.getvalue())
            self.assertEqual(provide.provide(folder,lambda _:'YES',lambda command,check:ran.append(command),fetch),0)
            self.assertEqual([c[1:3] for c in ran],[['-m','venv'],['-m','pip']]);self.assertEqual(ran[1][0],str(provide.venv_python(folder/'python')))
            self.assertEqual(sorted(p.name for p in folder.iterdir()),['large.pth','light.pth']);self.assertEqual(len(asked),2)
            self.assertEqual(provide.provide(folder,lambda _:'YES',lambda command,check:None,fetch),0)
            self.assertEqual(len(asked),2)                                                       # files with the right SHA-256 are not fetched again
            (folder/'large.pth').write_bytes(b'damaged');asked.append('large')
            with self.assertRaises(SystemExit):provide.provide(folder,lambda _:'YES',lambda command,check:None,fetch)
            self.assertEqual(sorted(p.name for p in folder.iterdir()),['large.pth','light.pth'])   # a wrong download is not kept, nor its partial file
            self.assertEqual((folder/'large.pth').read_bytes(),b'damaged')

    def test_the_runtime_and_the_interpreter_are_this_system_s(self):
        from tools.remaster import provide
        self.assertIn(provide.RUNTIME,provide.PACKAGES)
        self.assertEqual(provide.RUNTIME,'onnxruntime-directml==1.24.4' if os.name=='nt' else 'onnxruntime==1.24.4')
        self.assertEqual(provide.venv_python(Path('v'),windows=True),Path('v/Scripts/python.exe'))
        self.assertEqual(provide.venv_python(Path('v'),windows=False),Path('v/bin/python'))

    def test_the_launcher_shows_the_lines_the_terminal_prints(self):
        # One source: the lines go to the terminal and, in the progress file, to the launcher's PREPARE HI-RES ART.
        import re
        from tools.remaster import provide
        reported={}
        with tempfile.TemporaryDirectory() as d,contextlib.redirect_stdout(io.StringIO()) as said,mock.patch.object(provide,'PYTHONS',(sys.version_info[:2],)):
            self.assertEqual(provide.provide(Path(d)/'fighters_8x',lambda _:'',report=lambda step=None,**f:reported.update(f)),1)
        self.assertEqual(said.getvalue().splitlines()[:len(reported['lines'])],reported['lines'])
        self.assertIn('no licence',' '.join(reported['lines']));self.assertTrue(any(provide.ORIGIN in line for line in reported['lines']))
        self.assertEqual(reported['state'],'declined')
        header=(Path(setup.ROOT)/'native/launcher/launcher_backend.hpp').read_text(encoding='utf-8')
        self.assertEqual(re.search(r'artName\[\]=L"([^"]+)"',header).group(1),provide.NAME)   # the name the user reads, in both languages

    def test_the_launcher_consents_with_an_argument_and_a_python_without_the_packages_is_refused_with_what_to_install(self):
        from tools.remaster import provide
        accepted=[]
        with mock.patch.object(provide,'provide',lambda folder,accept,report:accepted.append(accept('?')) or 0):
            self.assertEqual(setup.main(['--fighters-8x','--accept-download']),0)
            with mock.patch('builtins.input',lambda _:'typed'):self.assertEqual(setup.main(['--fighters-8x']),0)
        self.assertEqual(accepted,['YES','typed'])   # the terminal still asks
        with tempfile.TemporaryDirectory() as d,mock.patch.object(setup,'ROOT',Path(d)),mock.patch.object(provide,'PYTHONS',((3,12),(3,13))),\
             mock.patch.object(sys,'version_info',(3,14,0)),contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(setup.main(['--fighters-8x','--accept-download','--progress',str(Path(d)/'p.json')]),1)
            state=json.loads((Path(d)/'p.json').read_text(encoding='utf-8'))
            self.assertEqual(os.listdir(d),['p.json'])   # nothing made, nothing fetched
        self.assertEqual((state['state'],state['code'],state['mode']),('failed','python_version','hi-res-art'))
        self.assertIn('Install Python 3.13',state['message']);self.assertLessEqual(len(state['message']),200)   # launcher_backend plain()
        with tempfile.TemporaryDirectory() as d,mock.patch.object(setup,'ROOT',Path(d)),mock.patch.object(provide,'PYTHONS',(sys.version_info[:2],)),\
             mock.patch.object(Path,'is_symlink',lambda self:True),contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(setup.main(['--fighters-8x','--progress',str(Path(d)/'p.json')]),1)
            self.assertNotEqual(json.loads((Path(d)/'p.json').read_text(encoding='utf-8'))['code'],'python_version')   # a link is no version error


class ReleaseUpdateTests(unittest.TestCase):
    def setUp(self):
        from tools.setup import release_update as u
        from tools.publish import package
        self.u=u
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root=Path(temp.name)
        self.enterContext(mock.patch.dict(os.environ,RECOMPLAUNCHER='0'))
        def release(tag):
            data={u.PROGRAM:tag.encode(),'tools/setup/release_update.py':b'# test',
                  'native/test.cpp':tag.encode(),'custom_audio/test.wav':b'original'}
            if tag=='v1.9.0':data['tools/old.py']=b'old'
            else:data['tools/new.py']=b'new'
            contents=dict(version=tag,platform=u.SUFFIX,files={k:hashlib.sha256(v).hexdigest() for k,v in data.items()})
            data[u.MARKER]=json.dumps(contents).encode()
            return data
        self.before=release('v1.9.0')
        for name,body in self.before.items():
            path=self.root/name
            path.parent.mkdir(exist_ok=True,parents=True)
            path.write_bytes(body)
        self.tag='v1.10.0'
        self.archive=self.root/'fixture'
        writer=package.write_tar_gz if u.SUFFIX.endswith('.gz') else package.write_zip
        writer(self.archive,[(k,0o755,v) for k,v in release(self.tag).items()],1700000000)
        name=f'TriUnit-Recomp-{self.tag}-{u.SUFFIX}'
        self.asset=dict(name=name,browser_download_url=f'https://github.com/{u.REPO}/releases/download/{self.tag}/{name}',
                        digest='sha256:'+u.digest(self.archive),size=self.archive.stat().st_size)
        self.info=dict(tag_name=self.tag,draft=False,prerelease=False,assets=[self.asset])
        def get(url,limit,output=None):
            if output is None:return self.info
            self.assertEqual(url,self.asset['browser_download_url'])
            self.assertEqual(limit,self.asset['size'])
            output.write_bytes(self.archive.read_bytes())
        self.real_fetch=u.fetch
        self.fetch=self.enterContext(mock.patch.object(u,'fetch',side_effect=get))

    def test_check_then_install_leaves_player_files_alone(self):
        u=self.u
        for name in ['roms/game.zip','build/saves','generated/game/config','custom_audio/test.wav']:
            path=self.root/name
            path.parent.mkdir(exist_ok=True,parents=True)
            path.write_bytes(b'player')
        self.assertEqual(u.update(self.root)['version'],self.tag)
        self.assertEqual(self.fetch.call_count,1)
        report=u.update(self.root,self.tag)
        self.assertEqual(report['program_sha256'],u.digest(self.root/u.PROGRAM))
        self.assertEqual((self.root/u.PROGRAM).read_text(),self.tag)
        self.assertTrue((self.root/'tools/new.py').exists())
        self.assertFalse((self.root/'tools/old.py').exists())
        self.assertEqual(len([f for f in self.root.rglob('*') if f.is_file() and f.read_bytes()==b'player']),4)
        self.assertNotIn('version',u.update(self.root))

    def test_network_errors_do_not_change_files(self):
        u=self.u
        def interrupted(url,limit,output=None):
            if output:
                output.write_bytes(b'partial')
            raise TimeoutError('offline')
        self.fetch.side_effect=interrupted
        for install in (None,self.tag):
            with self.subTest(install=install):
                self.assertRaises(TimeoutError,u.update,self.root,install)
                for name,body in self.before.items():self.assertEqual((self.root/name).read_bytes(),body)
                self.assertFalse((self.root/'.triunit-update').exists())

    def test_reject_untrusted_url_and_missing_digest_before_download(self):
        for key,bad in [('browser_download_url','https://example.invalid/download'),('digest',''),('size',0)]:
            with self.subTest(key=key),mock.patch.dict(self.asset,{key:bad}):
                self.fetch.reset_mock()
                self.assertRaises(ValueError,self.u.update,self.root,self.tag)
                self.assertEqual(self.fetch.call_count,1)

    def test_slow_transport_timeout_and_size_limits(self):
        u=self.u
        url='https://example.invalid'
        output=self.root/'body'
        def response(body):
            stream=io.BytesIO(body)
            stream.url=url
            return stream
        with mock.patch.object(u.urllib.request,'urlopen',side_effect=[response(b'{}'),response(b'1234'),response(b'x'),response(b'a')]):
            self.assertEqual(self.real_fetch(url,2),{})
            self.assertRaisesRegex(ValueError,'Oversized',self.real_fetch,url,3)
            self.assertRaisesRegex(ValueError,'Incomplete',self.real_fetch,url,2,output)
            with mock.patch.object(u.time,'monotonic',side_effect=[0,181]):
                self.assertRaises(TimeoutError,self.real_fetch,url,4,self.root/'slow')

    def test_interrupted_download_does_not_block_retry_or_remove_unknown_files(self):
        previous=self.root/'.triunit-download-previous'
        previous.mkdir()
        (previous/'partial').write_bytes(b'x')
        self.u.update(self.root,self.tag)
        self.assertEqual((previous/'partial').read_bytes(),b'x')
        self.assertEqual(list(self.root.glob('.triunit-download-*')),[previous])

    def test_management_and_source_checkout_never_contact_github(self):
        with mock.patch.dict(os.environ,RECOMPLAUNCHER='1'):
            self.assertRaises(ValueError,self.u.update,self.root)
        (self.root/'.git').mkdir()
        self.assertRaises(ValueError,self.u.update,self.root)
        self.fetch.assert_not_called()

    def test_reject_changed_version_prerelease_modified_files_and_bad_hash(self):
        u=self.u
        self.assertRaises(ValueError,u.update,self.root,'v1.9.1')
        self.info['prerelease']=True
        self.assertRaises(ValueError,u.update,self.root)
        self.info['prerelease']=False
        (self.root/'native/test.cpp').write_text('local')
        self.assertRaisesRegex(ValueError,'Local changes',u.update,self.root,self.tag)
        self.asset['digest']='sha256:'+'0'*64
        self.assertRaisesRegex(ValueError,'hash mismatch',u.update,self.root,self.tag)
        self.assertEqual((self.root/u.PROGRAM).read_bytes(),self.before[u.PROGRAM])
        self.assertFalse((self.root/'.triunit-update').exists())

    def test_rollback_on_error_committing_marker(self):
        u=self.u
        rename=Path.rename
        def locked(source,target):
            if target==self.root/u.MARKER:raise PermissionError('locked')
            return rename(source,target)
        with mock.patch.object(Path,'rename',locked):
            self.assertRaises(PermissionError,u.update,self.root,self.tag)
        for name,body in self.before.items():self.assertEqual((self.root/name).read_bytes(),body)
        self.assertFalse((self.root/'tools/new.py').exists())
        self.assertFalse((self.root/'.triunit-update').exists())

    def test_cleanup_failure_still_requires_restart(self):
        u=self.u
        with mock.patch.object(u.shutil,'rmtree',side_effect=PermissionError('busy')),contextlib.redirect_stderr(io.StringIO()):
            message=u.update(self.root,self.tag)['message']
        self.assertIn('Restart',message)
        self.assertIn('Cleanup incomplete',message)
        self.assertEqual(u.manifest(self.root)[0],self.tag)

    def test_unsafe_paths(self):
        for name in ('../escape','a//b','C:/file','a\\b','a/CON','a/..','x:stream','x.'):
            self.assertRaises(ValueError,self.u.checked,self.root,name)


class RequirementsTests(unittest.TestCase):
    @unittest.skipUnless(sys.platform=='win32','Windows PowerShell')
    @unittest.skipIf(Path(__file__).parents[2].joinpath('triunit-release.json').is_file() and not Path(__file__).with_name('test_portable.ps1').is_file(),
                     'the release leaves test_portable.ps1 out')
    def test_portable_install_offline(self):
        import subprocess
        shell=Path(os.environ['SystemRoot'])/'System32/WindowsPowerShell/v1.0/powershell.exe'
        subprocess.run([shell,'-NoProfile','-NonInteractive','-ExecutionPolicy','RemoteSigned',
                        '-File',Path(__file__).with_name('test_portable.ps1')],check=True,timeout=25)

    @unittest.skipUnless(sys.platform=='win32','Windows registry')
    def test_registered_msys2_locations(self):
        import winreg
        from tools.quality import run as q
        key=mock.MagicMock()
        with mock.patch.object(winreg,'OpenKey',return_value=key), mock.patch.object(winreg,'QueryInfoKey',return_value=(3,0,0)), \
                mock.patch.object(winreg,'EnumKey',side_effect=lambda _,i:('Other','MSYS2 64bit','msys2')[i]), \
                mock.patch.object(winreg,'QueryValueEx',side_effect=[OSError(),('relative',winreg.REG_SZ),
                    ('D:/My MSYS2',winreg.REG_SZ),('E:/another',winreg.REG_DWORD)]+[OSError()]*4):
            self.assertEqual(list(q.msys_roots()),[Path('D:/My MSYS2')])

    @unittest.skipUnless(sys.platform=='win32','MSYS2 installations')
    def test_compiler_from_selected_root_registry_and_portable_folder(self):
        from tools.quality import run as q
        chosen=Path('D:/My SDK/msys64')
        registered=Path('E:/Apps/MSYS2')
        explicit=Path('F:/cc/bin/g++.exe')
        with mock.patch.dict(os.environ,{'TRIUNIT_CXX':str(explicit),'TRIUNIT_MSYS2':str(chosen),'PATH':'G:/gcc/bin'}):
            self.assertEqual(q.compiler_candidates()[:3],[explicit,chosen/'mingw64/bin/g++.exe',chosen/'ucrt64/bin/g++.exe'])
            with mock.patch.object(q,'msys_roots',return_value=[registered]):
                candidates=q.compiler_candidates()
                self.assertLess(candidates.index(Path('G:/gcc/bin/g++.exe')),candidates.index(registered/'mingw64/bin/g++.exe'))
                self.assertEqual(candidates[-1],q.ROOT/'build/native/portable/mingw64/bin/g++.exe')
                with mock.patch.object(q,'mingw64',side_effect=lambda p:p==chosen/'ucrt64/bin/g++.exe'):
                    self.assertEqual(q.find_compiler(),chosen/'ucrt64/bin/g++.exe')
                os.environ['TRIUNIT_MSYS2']='relative'
                self.assertNotIn(Path('relative/mingw64/bin/g++.exe'),q.compiler_candidates())

    @unittest.skipUnless(sys.platform=='win32','MinGW-w64 locations')
    def test_compiler_is_found_beyond_the_validated_location(self):
        # Issues #9 and #13: g++ in MSYS2 UCRT64 or anywhere on PATH; only a 64-bit MinGW-w64 g++ counts.
        from tools.quality import run as q
        real=q.DEFAULT_CC
        if not real.is_file():self.skipTest('no g++ on this machine')
        absent=Path('Z:/absent/mingw64/bin/g++.exe')
        with mock.patch.object(q,'VALIDATED_CC_PATH',absent), mock.patch.object(q,'ROOT',Path('Z:/absent')), \
                mock.patch.object(q,'msys_roots',return_value=[]), mock.patch.dict(os.environ,{'TRIUNIT_MSYS2':''}):
            with mock.patch.dict(os.environ,{'PATH':os.pathsep.join(('relative','Z:/absent',str(real.parent)))}):
                os.environ.pop('TRIUNIT_CXX',None)
                self.assertEqual(q.compiler_candidates()[:2],[absent,Path('Z:/absent/ucrt64/bin/g++.exe')])
                self.assertEqual(q.find_compiler(),real)
            with mock.patch.dict(os.environ,{'PATH':'','TRIUNIT_CXX':str(real)}):self.assertEqual(q.find_compiler(),real)
            with mock.patch.dict(os.environ,{'PATH':'','TRIUNIT_CXX':sys.executable}):self.assertEqual(q.find_compiler(),absent)

    @unittest.skipIf(sys.platform=='win32','Linux/macOS search')
    def test_posix_compiler_order_is_triunit_cxx_then_path(self):
        from tools.quality import run as q
        with tempfile.TemporaryDirectory() as d:
            for name in ('g++','clang++'):
                (Path(d)/name).write_text('#!/bin/sh\n');(Path(d)/name).chmod(0o755)
            with mock.patch.dict(os.environ,{'PATH':d,'TRIUNIT_CXX':'clang++'}):
                self.assertEqual(q.compiler_candidates()[:2],[Path(d)/'clang++',Path(d)/'g++'])
                self.assertEqual(q.find_compiler(),Path(d)/'clang++')
            with mock.patch.dict(os.environ,{'PATH':d}):
                os.environ.pop('TRIUNIT_CXX',None)
                self.assertEqual(q.find_compiler(),Path(d)/'g++')
            with mock.patch.dict(os.environ,{'PATH':''}):
                os.environ.pop('TRIUNIT_CXX',None)
                self.assertEqual(q.find_compiler(),Path('/usr/bin/g++') if sys.platform!='darwin' else q.find_compiler())

    def test_requirements_name_the_install_command_for_this_system(self):
        found=setup.requirements()
        self.assertTrue(found['windows_64bit'] if sys.platform=='win32' else not found['windows_64bit'])
        self.assertIn({'win32':'pacman','darwin':'xcode-select'}.get(sys.platform,'apt install'),found['install']['compiler'])

    def test_missing_compiler_is_reported_not_raised(self):
        from tools.quality import run as q
        with mock.patch.object(q,'DEFAULT_CC',Path('Z:/absent/g++.exe')):found=setup.requirements()
        self.assertEqual((found['compiler']['version'],found['ok']),(None,False))
        self.assertEqual(found['compiler']['validated'],setup.VALIDATED_CC)

    @unittest.skipUnless(sys.platform=='win32','MinGW compiler target')
    def test_existing_wrong_target_at_default_location_is_not_accepted(self):
        from tools.quality import run as q
        with mock.patch.object(q,'DEFAULT_CC',q.VALIDATED_CC_PATH),mock.patch.object(q,'mingw64',return_value=False), \
                mock.patch.object(Path,'is_file',return_value=True),mock.patch('subprocess.run') as run:
            run.return_value.stdout='16.1.0'
            self.assertIsNone(setup.compiler_version())
            with self.assertRaises(setup.SetupError):setup.toolchain()

    @unittest.skipUnless(sys.platform=='win32','WinLibs linker paths')
    def test_link_uses_short_directory_without_changing_driver_name(self):
        from tools.quality import run as q
        cc=Path('D:/Tools with spaces/bin/g++.exe')
        def short(directory,buffer,limit):
            self.assertEqual(Path(directory),cc.parent)
            buffer.value='D:/TOOLS~1/bin'
            return len(buffer.value)
        with mock.patch.object(q.ctypes.windll.kernel32,'GetShortPathNameW',side_effect=short):
            args=q.for_system([cc,'a.o','-o','output file.exe'])
            self.assertEqual(Path(args[0]),Path('D:/TOOLS~1/bin/g++.exe'))
            self.assertEqual(args[1:],['-no-canonical-prefixes','a.o','-o','output file.exe'])
            self.assertEqual(q.for_system(['g++.exe','-dumpmachine']),['g++.exe','-dumpmachine'])


if __name__=='__main__':unittest.main()
