"""MK3 part of the widescreen acceptance (tools/widescreen/acceptance.py): the native MK3 (tools/mk3/preview.py, built once
into a scratch tree) runs each legal tape twice in the Remastered edition, without and with the wide layer and its
diagnostics (--wide, TRIUNIT_WIDE_DEBUG). Per presented frame it logs the frame's and the palette's hash, the host PCM
hash, the hash of main RAM, video RAM, CMOS and the CPU registers, the mode, camera and camera limits, and with the
layer the centre against the arcade frame, the margin audit, the parallax and still-camera checks and the measured
scenery layers. The same tape without and with the layer must log the same game; the criteria are checked here."""
import os,sys
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT))

# The mode word's fight values: 2 the fight, 6 and 7 the round's start, 3 the match's end, 5 the round's end, 17 a
# finishing move.
FINISHER,MATCH_END=17,3
FIGHT_MODES={2,3,5,6,7,FINISHER}
PASSAGE=(2,-1280,1280)                    # the fight's mode under the camera limits of a screen: the passage between two arenas
ADVISORY=range(200,591)                   # frames of the power-on advisory screen in every run from reset
LAG=2                                     # frames from a build's facts (limits, a pass without the updater) to its picture
SAME=('rgb','prev','palette','cycle','pcm','state','scenery','fighters','blood','rm','game')
SPECK=16   # masked margin pixels a lit fight frame may show (criterion 7)
FLOOR_NONE=-(1<<30);FLOOR_PLANE,FLOOR_WORLD=2,4   # criterion 16: a line not staged; columns the floor may leave its plane, the world
PACE_WINDOW,PACE_LEAST=48,75   # criterion 17: world columns of a stretch; the least share (%) of the run's own pace the floor's plane keeps over one


def replays(all_replays):
    """name -> (rows, frames). Default: the route to the first fight, diagonal jumps from wall to wall in three arenas, a
    finishing move that scrolls the arena away, an uppercut through the ceiling into the next arena and a match that
    ends at an arena's end; --all: every arena the coin-in time reaches, a campaign of matches through the arenas after the
    ninth (with the versus and continue screens), a finishing move with a screen flash and one in the tower."""
    from tools.mk3 import versus
    from tools.widescreen import mk3_tapes
    route=[tuple(map(int,l.split())) for l in (ROOT/'tools/mk3/fight_route.tape').read_text('utf-8').splitlines() if l and not l.startswith('#')]
    chosen=os.environ.get('ACCEPT_MK3')   # a comma-separated subset (diagnostics)
    names=['fight-route','jumps-7','jumps-3','jumps-5','finisher-r1fin01','uppercut-2','corner-7']+(
        [f'jumps-{a}' for a in (1,2,4,6,8,9)]+['campaign-9','finisher-r1fin00','finisher-r1fin08'] if all_replays else [])
    out={}
    for name in chosen.split(',') if chosen else names:
        kind,_,arena=name.partition('-')
        out[name]=((route,3000) if name=='fight-route' else mk3_tapes.campaign(int(arena)) if kind=='campaign' else
                   mk3_tapes.finisher(arena) if kind=='finisher' else getattr(mk3_tapes,kind)(int(arena)))
    return out


def black():
    h=0xcbf29ce484222325
    for _ in range(400*254):h=(h*0x100000001b3)&0xffffffffffffffff   # the frame hash of a black screen (HashRgb)
    return f'{h:016x}'


def run(all_replays,table):
    from tools.mk3 import preview
    from tools.widescreen import mk3_tapes
    failures=[];unlit=black();suite=defaultdict(int)
    # WIDE_DRAW_RECORD=1: the wide run keeps the draw record (mk5_draw_record.hpp) and rebuilds each frame from it
    # (mk3_preview_main.cpp Rebuild); WIDE_DRAW_FRAMES: frames (the JSON frame number) whose record line is printed.
    record=bool(os.environ.get('WIDE_DRAW_RECORD'));listed={int(f) for f in os.environ.get('WIDE_DRAW_FRAMES','').split(',') if f.strip()}
    with preview.Preview() as p,ThreadPoolExecutor(max(1,(os.cpu_count() or 2)//2)) as pool:   # the runs are independent: side by side
        def pair(item):
            name,(rows,frames)=item
            tape=p.temp/f'{name}.tape';tape.write_text(mk3_tapes.text(rows),encoding='utf-8')
            options=('--edition','remastered','--hashes','--state-hash','--frames',frames,'--tape',tape)
            stages={'MK3_DARK_STAGES':os.environ.get('MK3_DARK_STAGES','2047')}   # in both runs: `scenery` and `fighters` hash what is shown
            both=ThreadPoolExecutor(2);plain=both.submit(p.run,*options,timeout=14400,output_limit=1<<30,window_env=stages)
            wide=both.submit(p.run,*options,'--wide',timeout=14400,output_limit=1<<30,window_env={'TRIUNIT_WIDE_DEBUG':'1',**stages,**({'TRIUNIT_DRAW_RECORD':'1'} if record else {}),
                       **({'WIDE_DRAW_PIECES':'1','TRIUNIT_DRAW_PIECES_EVERY':'1'} if os.environ.get('WIDE_DRAW_PIECES') else {}),
                       **({k:'1' for k in ('WIDE_HUD_CENSUS','WIDE_REST_CENSUS') if os.environ.get(k)}),
                       **({k:os.environ[k] for k in ('WIDE_RECORD_HASHES',) if os.environ.get(k)})})
            return name,plain.result(),wide.result()
        for name,plain,wide in pool.map(pair,replays(all_replays).items()):
            for k in ('hud','rest'):   # F3, F4 censuses (WIDE_HUD_CENSUS, WIDE_REST_CENSUS)
                if k in wide['summary']:print(f'MK3 {name}: {k}',wide['summary'][k])
            bad=[];fp,fw=plain['frames'],wide['frames']
            # rm, the 4:3 picture, which nobody sees under the wide one: where the two lights part it takes the wide one's (dark_.joined, 831090a).
            first=next((a['frame'] for a,b in zip(fp,fw) if any(a.get(k)!=b.get(k) for k in SAME if k!='rm' or not b['wide']['joined'])),None)
            if len(fp)!=len(fw) or first is not None:bad.append(f'1: widescreen changed the game (first frame {first}, {len(fp)}/{len(fw)} frames)')
            for k in ('cycles','frontier','last_frame','audio','dcs'):
                if plain['summary'].get(k)!=wide['summary'].get(k):bad.append(f'1: the run ends differently ({k})')
            total=defaultdict(int);arena=defaultdict(int);coverage={};worst=(0,0)
            for k,x in enumerate(fw):
                w=x['wide'];mode,camera,low,high=x['game'];fight=mode in FIGHT_MODES
                # Scenery the game moves by hand for LAG builds or more: a fight under a screen's limits (the passage
                # between two arenas), or passes that went without the scenery updater (a finishing move that scrolls
                # the arena away). Its picture has soft sides, and only such a picture has them in a finishing move.
                back=fw[max(k-LAG,0):k+1];old=fw[max(k-LAG-1,0)]['wide']['skips']
                passage=all((y['game'][0],*y['game'][2:])==PASSAGE for y in back)
                stopped=k>LAG and all(y['wide']['skips']>o['wide']['skips'] for o,y in zip(fw[k-LAG-1:k],back))
                moved=any(y['wide']['hand'] for y in back) or w['skips']>old
                arena['hand']+=fight and (passage or stopped);arena['hand_sharp']+=fight and (passage or stopped) and not w['soft']
                # The match's end: the game freezes the fight's last picture, then draws the next screen over it. The
                # wide window's offset goes only with a picture that already had soft sides (the next screen's).
                if k and mode==MATCH_END and fw[k-1]['wide']['shift']:
                    arena['end_shifted']+=1;arena['end_jump']+=w['shift']!=fw[k-1]['wide']['shift'] and not (w['soft'] and fw[k-1]['wide']['soft'])
                if x['frame'] in ADVISORY:arena['advisory']+=1;arena['advisory_sharp']+=not w['soft']
                shown,sentinel,masked,outside,outside_real,generated,stale=w['audit']
                for k,v in (('centre',w['centre']),('filled',w['filled']),('sentinel',sentinel),('masked',masked),('outside',outside),('generated',generated),
                            ('stale',stale),('shifted',w['shift']!=0),('whole',w['whole']),('soft',w['soft'])):
                    total[k]+=v
                    if fight:arena[k]+=v
                arena['frames']+=fight;arena['measured']+=fight and bool(w.get('bands'))
                arena['finisher']+=mode==FINISHER;arena['finisher_soft']+=mode==FINISHER and w['soft'] and not moved
                if fight and not w['soft'] and masked>SPECK and x['rgb']!=unlit:
                    arena['masked_frames']+=1
                    if masked>worst[0]:worst=(masked,x['frame'])
                if fight:
                    for layer,left,right in w.get('bands',()):
                        c=coverage.setdefault((low,high,layer),[low,high,layer,0,camera,camera,67,67])
                        c[3]+=1;c[4]=min(c[4],camera);c[5]=max(c[5],camera);c[6]=min(c[6],left);c[7]=min(c[7],right)
            # Every presented wide frame's hash, folded (the draw record must not change it); the record's rebuild per frame:
            # [draws, differ, unplaced, pixels per writer (mk5draw::kWriterNames)].
            wide_hash=0xcbf29ce484222325;rec=defaultdict(int);pixels=[0]*6;first_differ=None
            for x in fw:
                wide_hash=((wide_hash^int(x['wide']['rgb'],16))*0x100000001b3)&0xffffffffffffffff
                if 'record' not in x['wide']:continue
                draws,differ,unplaced,*count=x['wide']['record']
                rec['frames']+=1;rec['differ']+=differ;rec['unplaced']+=unplaced;pixels=[a+b for a,b in zip(pixels,count)]
                if (differ and first_differ is None) or x['frame'] in listed:
                    if differ and first_differ is None:first_differ=x['frame']
                    print(f'  record frame {x["frame"]} draws {draws} differ {differ} unplaced {unplaced}',
                          ' '.join(f'{n} {c}' for n,c in zip(('unknown','clear','cpu','generated','hidden','draw'),count)))
            pieces=[x['wide']['pieces'] for x in fw if 'pieces' in x.get('wide',{})]
            if pieces:   # WIDE_DRAW_PIECES (F2): [keys, own changed, checked, differ] at the replay's end
                keys,changed,checked,wrong,floor,floor_wrong,floor_outside,floor_law=pieces[-1]
                print(f'  pieces: keys {keys} own_changed {changed} placed {checked} differ {wrong} floor {floor} wrong {floor_wrong} past_the_picture {floor_outside} law {floor_law}')
                if floor_wrong or floor_law:bad.append(f"F2: floor pixels differ from their picture ({floor_wrong}) or a line is not where the producer's law puts it ({floor_law})")
                if changed or wrong:bad.append(f"F2: a block's own pixels are not where its draw shows them ({wrong}) or change under one key ({changed})")
            if record and (not rec['frames'] or rec['differ']):bad.append(f"the draw record does not rebuild the shown wide frame ({rec['frames']} frames, {rec['differ']} pixels differ, first frame {first_differ})")
            # 16: the floor (mk3::Wide::FloorView) per run of the fight's frames in one arena, from its LAG+1th frame on: the
            # picture column of its first line less its plane's camera, and of the line that moves with the world less the
            # world's camera, each within a few columns from the run's start to its end (the cameras' fractions).
            # 17: the floor's plane (the wall behind the fighters) keeps its pace against the world's to the arena's ends: over
            # any stretch of the run in which the world's camera moves PACE_WINDOW columns, the plane's camera moves
            # PACE_LEAST % or more of what the run's whole way gives it (a plane held at its art's end stands there while the
            # floor goes on under the fighters). Runs whose world moves less than two stretches are not judged.
            floor={'runs':0,'frames':0,'plane':0,'world':0,'unknown':0,'pace':100,'paced':0};run_key=None;run=[]
            def floor_run():
                if len(run)>LAG+1:
                    floor['runs']+=1;floor['frames']+=len(run)-LAG-1
                    for name,column,camera in (('plane',4,1),('world',5,2)):
                        v=[f[column]-f[camera] for f in run[LAG+1:] if f[column]!=FLOOR_NONE]
                        if v:floor[name]=max(floor[name],max(v)-min(v))
                    steps=[(abs(b[2]-a[2]),abs(b[1]-a[1])) for a,b in zip(run[LAG+1:],run[LAG+2:])]
                    world,plane=sum(w for w,_ in steps),sum(p for _,p in steps)
                    if world>=2*PACE_WINDOW and plane:
                        floor['paced']+=1;w=p=first=0
                        for step in steps:
                            w+=step[0];p+=step[1]
                            while w-steps[first][0]>=PACE_WINDOW:w-=steps[first][0];p-=steps[first][1];first+=1
                            if w>=PACE_WINDOW:floor['pace']=min(floor['pace'],p*world*100//(w*plane))
            for x in fw:
                f=x['wide'].get('floor');mode,_,low,high=x['game']
                key=(low,high,f[0]) if f and mode==2 and (mode,low,high)!=PASSAGE and not x['wide']['hand'] and not x['wide']['soft'] else None
                if key!=run_key:floor_run();run=[];run_key=key
                if key:run.append(f);floor['unknown']+=f[6]
            floor_run()
            if floor['plane']>FLOOR_PLANE or floor['world']>FLOOR_WORLD:bad.append(f"16: the floor left its plane ({floor['plane']} columns) or the fighters ({floor['world']} columns)")
            if floor['pace']<PACE_LEAST:bad.append(f"17: the floor's plane lost its pace against the world ({floor['pace']}% of its own over {PACE_WINDOW} world columns)")
            if floor['unknown']:bad.append(f"16: the floor's slope moved under a routine that is not the known one ({floor['unknown']} frames)")
            last=fw[-1]['wide'] if fw else {};checks=fw[-1].get('checks',[0,0,0,0]) if fw else [0,0,0,0]
            if total['centre']:bad.append(f"2: the centre differs from the arcade frame ({total['centre']} pixels)")
            if arena['sentinel']:bad.append(f"3: a fight frame shows {arena['sentinel']} margin pixels no draw wrote")
            if total['outside'] or total['generated'] or arena['stale']:bad.append('4: a margin pixel does not belong to a draw meant to cover its column')
            if checks[1]:bad.append(f'5: parallax checked {checks[0]}, differ {checks[1]}')
            if checks[3]:bad.append(f'6: a scenery plane moved while the camera stood still ({checks[3]} builds of {checks[2]})')
            if arena['masked_frames']:bad.append(f"7: {arena['masked_frames']} lit fight frames mask their margins (worst: {worst[0]} pixels, frame {worst[1]})")
            if arena['finisher_soft']:bad.append(f"8: {arena['finisher_soft']} frames of a finishing move show soft sides instead of the arena")
            if name=='finisher-r1fin01' and not arena['finisher']:bad.append('8: no finishing move was reached')
            if arena['hand_sharp']:bad.append(f"9: {arena['hand_sharp']} frames of scenery the game moves by hand do not have soft sides")
            if name in ('finisher-r1fin01','uppercut-2') and not arena['hand']:bad.append('9: no scenery moved by hand was reached')
            if arena['end_jump']:bad.append(f"10: the wide window moved {arena['end_jump']} times under a match's last picture")
            if name=='corner-7' and not arena['end_shifted']:bad.append("10: no match ended with an offset window")
            if arena['advisory_sharp'] or not arena['advisory']:bad.append(f"11: {arena['advisory_sharp']} of {arena['advisory']} frames of the power-on screen do not have soft sides")
            if last.get('faults'):bad.append(f"the shadow pass faulted {last['faults']} times (PC {last.get('fault_pc',0):08x})")
            flashes=[(x['frame']-1,x['wide']['flash']) for x in fw if x['wide'].get('flash')]   # advisory (mk5wide::Flash)
            if flashes:print(f'MK3 {name}: margins flash alone at (frame, pixels)',flashes[:40],len(flashes))
            print(f'MK3 {name}:','FAIL' if bad else 'PASS',{'frames':len(fw),'faults':last.get('faults'),'updater_skips':last.get('skips'),**total,
                   'parallax':checks[:2],'still':checks[2:],'fight_frames':arena['frames'],'fight_measured':arena['measured'],
                   'fight_sentinel':arena['sentinel'],'fight_stale':arena['stale'],'fight_masked':arena['masked'],'masked_frames':arena['masked_frames'],
                   'finisher_frames':arena['finisher'],'finisher_soft':arena['finisher_soft'],'hand_frames':arena['hand'],'hand_sharp':arena['hand_sharp'],
                   'end_shifted':arena['end_shifted'],'end_jump':arena['end_jump'],'advisory_sharp':arena['advisory_sharp'],'floor':floor,'wide_hash':f'{wide_hash:016x}',
                   **({'record_frames':rec['frames'],'record_differ':rec['differ'],'record_unplaced':rec['unplaced'],
                       'record_pixels':dict(zip(('unknown','clear','cpu','generated','hidden','draw'),pixels))} if record else {})})
            if coverage:table(f'MK3 {name}: edge coverage',list(coverage.values()))
            failures+=[f'MK3 {name}: {m}' for m in bad]
            suite['parallax']+=checks[0];suite['fight']+=arena['frames'];suite['floor']+=floor['frames'];suite['paced']+=floor['paced']
    if not suite['fight']:failures.append('MK3: 3: no fight frame was reached')
    if not suite['floor']:failures.append("MK3: 16: no fight frame's floor was checked")
    if not suite['paced']:failures.append("MK3: 17: no run's pace of the floor's plane was judged")
    if not suite['parallax']:failures.append('MK3: 5: no parallax comparison was made')
    return failures
