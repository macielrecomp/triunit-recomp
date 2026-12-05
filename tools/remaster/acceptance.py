"""8x fighters acceptance, MK1, MK2 and MK3, in one command: python tools/remaster/acceptance.py [--game mk1|mk2|mk3]

A legal replay of each game runs three times in the Remastered edition through the product's window (windowed, silent,
its GPU readback on): with the switch off, with MK1_FIGHTERS_8X on an empty folder, and on that folder after the layers
the game left pending became 8x pictures (plain bicubic, tools/remaster/sprites.py without networks: no weight file is
needed, and the picture's content is not what is judged here). It checks:
  1. the game state is identical in the three runs (MK1: one hash of CPU, cycles, RAM, VRAM and palette of every frame;
     MK2: VRAM, palette and shown frame per frame, RAM, CPU and cycles per live chunk, and the replay's end; MK3: frame,
     palette, cycle, PCM and the hash of RAM, video RAM, CMOS and CPU per frame, and the run's end);
  2. without pictures no frame is drawn at 8x (but the HUD, which needs none) and the folder receives the pending layers;
     with them, frames are;
  3. the window's GPU readback agrees with its reference: it validates the first frame of each kind it draws (plain,
     4x scenery, 4x fighters, 8x fighters, 8x pictures under a fade, in a palette cycle) and reports the last one's mismatches, so the run with pictures must have
     validated a frame with 8x fighters and no run may end on a mismatch (the pixels of an 8x frame are judged one by
     one, with negative controls, in native/tests/mk5_scalefx_window_tests.cpp).
It prints, per game, the distinct layers the replay left pending and the frames drawn at 8x, and exits 1 on any failure.
Needs the authenticated ROMs and the setup's generated code; nothing is written outside a temporary tree."""
import argparse,json,os,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT))
from tools.quality import run as q

MK2_REPLAY='finisher_replays/case00'   # under tools/mk2
WINDOW={'MK1_GAME_VOLUME':'0','MK1_FULLSCREEN':'0','MK1_BEZEL':'0','MK1_GRAPHICS_VALIDATE':'1'}
# MK1 and MK2 replay harnesses have no window: this one is the product's, never closed (the process ends with it); its
# counters, and MK1's state hash, are printed when the process ends.
SHOWN=r'''#include "mk5_window.hpp"
#include <windows.h>
#include <iostream>
struct Accept8x{Mk5Window* window;uint64_t state=14695981039346656037ull;
 Accept8x(unsigned across,unsigned down):window(new Mk5Window(false,across,down)){}
 ~Accept8x(){for(int wait=0;wait<40;++wait){window->Pump();Sleep(5);}std::cerr<<"fighters8x "<<state<<" "<<window->presentation_json()<<char(10);}};
'''


def settings(folder,scenery=False):
    """scenery: the scenery at 8x too (MK1_SCENERY_8X, plan 2026-11-30 F2; it turns the draw record on)."""
    return dict(WINDOW,**({'MK1_FIGHTERS_8X':str(folder)} if folder else {}),**({'MK1_SCENERY_8X':'1'} if folder and scenery else {}))


def shown(text):
    """(MK1's state hash, the window's counters) from the line Accept8x prints."""
    line=next(l for l in reversed(text.splitlines()) if l.startswith('fighters8x '))
    _,state,counters=line.split(' ',2);return state,json.loads(counters)


def sub(source,old,new):
    assert source.count(old)==1,old
    return source.replace(old,new)


def mk1(scratch):
    """versus-walls through a copy of the widescreen test that also shows each wide frame."""
    from tools.mk1 import routes
    from tools.setup import mk1
    mk1.inc_dir();seed=mk1.seed_path().resolve()
    objects=json.loads((ROOT/'tools/mk1/runtime-inputs.json').read_text('utf-8'))['objects']
    source=(ROOT/'native/tests/mk5_widescreen_tests.cpp').read_text('utf-8')
    source=sub(source,'#include "mk5_widescreen.hpp"\n','#include "mk5_widescreen.hpp"\n'+SHOWN)
    source=sub(source,'if(!widescreen)continue;','{static Accept8x shown(16,9);shown.state=Fnv(shown.state,std::array<uint64_t,1>{state});shown.window->Pump();'
               'shown.window->Present(screen.wide_presentation(),W,screen.height(),screen.wide_backdrop_pixels(),screen.wide_fighter_frame(),{},screen.draw_record());}if(!widescreen)continue;')
    test=scratch/'mk5_widescreen_tests.cpp';test.write_text(source,encoding='utf-8')
    exe,_=routes.build(scratch,[test,ROOT/'native/src/mk5_window.cpp']+[ROOT/p for p in objects if Path(p).stem not in routes.EXCLUDE],
                       libs=('-ld3d12','-ldxgi','-ld3dcompiler','-ldxguid','-lgdi32','-lwindowscodecs','-lole32','-luuid'))
    tape=scratch/'mk1.tsv';tape.write_bytes(routes.render_tape(routes.HERE/'tapes'/'versus-walls.json'))
    def play(folder):
        r=q.command([exe,ROOT,tape,seed],scratch,cwd=ROOT,timeout=3600,output_limit=1<<20,
                    env={'PATH':str(q.DEFAULT_CC.parent)+os.pathsep+os.environ['PATH'],'TEMP':str(scratch),'TMP':str(scratch),'WIDE_ONLY':'1',**settings(folder,True)})
        text=(r.get('stderr') or '')+r['stdout']
        if 'fighters8x ' not in text:raise RuntimeError('MK1 run ended without the counters of the window: '+text[-1500:])
        return shown(text)
    return play


def mk2(scratch):
    """A finishing-move replay through the widescreen acceptance's replay harness, Remastered, showing each wide frame."""
    from tools.mk2 import package_native as package
    from tools.setup import mk2
    from tools.widescreen import mk2_acceptance
    mk2.inc_dir()
    source=SHOWN+mk2_acceptance.source()
    source=sub(source,'mk2::Scanout scanout;if(accept_wide)','mk2::Scanout scanout(true);scanout.EnableWidePresentation();if(accept_wide)')
    source=sub(source,'if(accept_wide)generated.OnVideoReady([](mk2::BootVideo& v){v.EnableWide();});',
               'generated.OnVideoReady([&](mk2::BootVideo& v){v.EnableWide();v.EnableBlood(program);v.EnableBackdrop();v.EnableFighters();});')
    source=sub(source,'const auto before=scanout.frames();scanout.Line(edge,video);','const auto before=scanout.frames();scanout.Line(edge,video);'
               'if(scanout.frames()!=before){static Accept8x shown(mk5wide::kAcross,mk5wide::kDown);shown.window->Pump();'
               'shown.window->Present(scanout.wide_presentation(),mk2::Scanout::kWideWidth,scanout.height(),scanout.wide_backdrop_pixels(),scanout.wide_fighter_frame(),{},scanout.draw_record());}')
    (scratch/'accept8x.cpp').write_text(source);exe=scratch/'accept8x.exe'
    b=q.command([q.DEFAULT_CC,*package.FLAGS,scratch/'accept8x.cpp',*[ROOT/p for p in package.SOURCES if p!='native/mk2/mk2_native_check.cpp'],
                 *package.LIBRARIES,'-o',exe],scratch,cwd=ROOT,env={'PATH':str(q.DEFAULT_CC.parent)+os.pathsep+os.environ['PATH']},timeout=3600)
    if not b['passed']:raise RuntimeError('MK2 build: '+' '.join(u.get('output_tail','')[-1500:] for u in b.get('build_units',[]) if not u['passed']))
    def play(folder):
        saved=dict(os.environ);os.environ.update(settings(folder,True))   # mk2_acceptance.play passes this process's environment
        try:r,rows=mk2_acceptance.play(exe,ROOT/'tools/mk2'/f'{MK2_REPLAY}.json',scratch/'mk2-run',False)
        finally:os.environ.clear();os.environ.update(saved)
        if r.returncode:raise RuntimeError('MK2 replay: '+r.stderr[-800:])
        state=[x[1:4] for x in rows if x[0]=='F']+[x[1:6] for x in rows if x[0]=='C']+r.stdout.splitlines()[-1:]
        return state,shown(r.stderr)[1]
    return play


def mk3(scratch,preview):
    """The route to the first fight through the native preview's own window, wide frame."""
    from tools.widescreen import mk3_tapes
    route=[tuple(map(int,l.split())) for l in (ROOT/'tools/mk3/fight_route.tape').read_text('utf-8').splitlines() if l and not l.startswith('#')]
    tape=preview.temp/'fight-route.tape';tape.write_text(mk3_tapes.text(route),encoding='utf-8')
    def play(folder):
        out=preview.run('--edition','remastered','--hashes','--state-hash','--frames',3000,'--tape',tape,'--wide','--window','--linger',0,
                        timeout=3600,output_limit=1<<30,window_env=settings(folder,True))
        state=[[x.get(k) for k in ('rgb','palette','cycle','pcm','state')] for x in out['frames']]
        return state+[out['summary'].get(k) for k in ('cycles','frontier','last_frame')],out['summary']['window']
    return play


def judge(name,play,scratch):
    from tools.remaster import sprites
    folder=scratch/f'{name}-8x';folder.mkdir()
    off=play(None);empty=play(folder)
    pending=len(list((folder/'pending').glob('*.layer')));blocks=len(list((folder/'pending').glob('*.piece')))
    made=sprites.convert(folder)
    full=play(folder);bad=[]
    if not (off[0]==empty[0]==full[0]):bad.append('1: the 8x fighters changed the game')
    if off[1]['large_fighter_frames'] or empty[1]['large_fighter_frames']:bad.append('2: a frame was drawn at 8x without pictures')
    if not pending or made!=pending+blocks:bad.append(f'2: {pending} layers and {blocks} blocks were left pending and {made} became pictures')
    if name in ('mk1','mk2','mk3'):   # the scenery at 8x: blocks left, drawn with their pictures, a frame of them validated
        if not blocks:bad.append('2: no scenery block was left pending')
        if empty[1].get('scenery_8x_pixels',0)-empty[1].get('hud_8x_pixels',0):bad.append('2: scenery was drawn at 8x without pictures')
        if not empty[1].get('hud_8x_pixels'):bad.append('2: the HUD was not drawn at 8x (F3: it needs no pictures)')
        if name in ('mk2','mk3') and not full[1].get('stain_8x_pixels'):bad.append('2: no floor stain was drawn at 8x with the pictures (F4; the MK1 replay keeps none)')
        if not full[1].get('scenery_8x_pixels'):bad.append('2: no scenery was drawn at 8x with the pictures')
        if not full[1].get('scenery_8x_validation_frames'):bad.append('3: no frame with 8x scenery was validated')
        if not full[1].get('fade_8x_validation_frames'):bad.append('3: no frame with a faded 8x picture was validated (F6: the fade laid on it)')
        if name=='mk2' and not full[1].get('cycle_8x_validation_frames'):bad.append('3: no frame with an 8x picture of a palette cycle was validated (the water in the MK2 replay)')
    if not full[1]['large_fighter_frames']:bad.append('2: no frame was drawn at 8x with the pictures')
    for label,(_,window) in (('off',off),('empty',empty),('pictures',full)):
        if window['gpu_validation_mismatches'] or not window['gpu_validation_frames']:
            bad.append(f"3: {label}: {window['gpu_validation_mismatches']} GPU mismatches in {window['gpu_validation_frames']} validated frames")
    if not full[1]['large_fighter_validation_frames']:bad.append('3: no frame with 8x fighters was validated')
    print(f'{name.upper()}:','FAIL' if bad else 'PASS',{'distinct_layers':pending,'fighter_frames':full[1]['bicubic_fighter_frames'],
          'frames_at_8x':full[1]['large_fighter_frames'],'validated':[w['gpu_validation_frames'] for _,w in (off,empty,full)],'validated_at_8x':full[1]['large_fighter_validation_frames'],
          **({'blocks':blocks,'scenery_frames':full[1].get('scenery_8x_frames'),'scenery_share':full[1].get('scenery_8x_share'),
              'scenery_validated':full[1].get('scenery_8x_validation_frames'),'hud_pixels':full[1].get('hud_8x_pixels'),'stain_pixels':full[1].get('stain_8x_pixels'),'stain_shown':full[1].get('stain_shown_pixels'),'hud_pictures':full[1].get('hud_8x_pictures'),
              'fade':full[1].get('fade_8x'),'fade_validated':full[1].get('fade_8x_validation_frames'),'left':full[1].get('left_8x'),'cycle_validated':full[1].get('cycle_8x_validation_frames')} if name in ('mk1','mk2','mk3') else {})})
    return [f'{name.upper()} {m}' for m in bad]


def main():
    parser=argparse.ArgumentParser(description=__doc__.splitlines()[0]);parser.add_argument('--game',choices=('mk1','mk2','mk3'))
    game=parser.parse_args().game;failures=[]
    with q.scratch_tree() as (scratch,cleanup):
        if game in (None,'mk1'):failures+=judge('mk1',mk1(scratch),scratch)
        if game in (None,'mk2'):failures+=judge('mk2',mk2(scratch),scratch)
        if game in (None,'mk3'):
            from tools.mk3 import preview
            with preview.Preview() as p:failures+=judge('mk3',mk3(scratch,p),scratch)
    assert not cleanup['exists_after']
    for f in failures:print('FAIL',f)
    print('8x fighters acceptance:','FAIL' if failures else 'PASS')
    return 1 if failures else 0


if __name__=='__main__':sys.exit(main())
