"""MK1 game session, started by the launcher on every system.

Copied into the product by tools/mk1/product/build.py with the engine SHA-256 filled in. It checks the package and the
user's ROMs, runs the engine with the profile CMOS, writes the session logs (logs/temporaria-8/sessao-*) and commits the
CMOS only when the engine reports a clean stop whose live CMOS hash matches the output. Save states are the engine's own
(F5/F7). A logger failure never ends a game in progress.
"""
import argparse, datetime, hashlib, json, os, secrets, signal, subprocess, sys, threading, time, uuid
from pathlib import Path

WINDOWS = os.name == 'nt'
if WINDOWS: import ctypes, msvcrt
else: import fcntl

HERE = Path(__file__).resolve().parent
ENGINE_SHA256 = '@@ENGINE_SHA256@@'
ENGINE = HERE / ('mk5-native-audio' + ('.exe' if WINDOWS else ''))


def linked(path):
    return path.is_symlink() or path.is_junction()


def unlinked(path, top):
    """No link on the path from `top` down (shortcut: the folders above the project are not checked; /tmp and /var are
    links on macOS, as in mk3_host.cpp)."""
    path, top = Path(os.path.abspath(path)), Path(os.path.abspath(top))
    for part in (path, *path.parents):
        if linked(part): raise RuntimeError('Caminho de sessao nao aceita links ou junctions.')
        if part == top: return
    raise RuntimeError('Caminho fora da raiz: ' + str(path))


def sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''): h.update(block)
    return h.hexdigest()


def write_json(path, value):
    Path(path).write_text(json.dumps(value, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')


def read_live(path):
    """live.json is rewritten in place: a torn read is skipped."""
    try:
        text = Path(path).read_bytes()
        return None if len(text) > 4096 else json.loads(text.decode('utf-8'))
    except Exception:
        return None


def write_raw(path, data):
    """The last 64 KiB of a stream; True when cut."""
    Path(path).write_bytes(data[-65536:]); return len(data) > 65536


class BoundedLog:
    """JSON lines, `slots` files of at most `limit` bytes (rotating when more than one, dropping when one)."""
    def __init__(self, folder, stem, limit, slots):
        if limit < 128 or not 1 <= slots <= 4: raise ValueError('bounded log')
        self.folder, self.stem, self.limit, self.slots = Path(folder), stem, limit, slots
        self.index = self.dropped = self.rotations = 0; self.open(True)

    def open(self, first):
        path = self.folder / (self.stem + '.jsonl' if self.slots == 1 else f'{self.stem}-{self.index}.jsonl')
        if path.is_symlink(): path.unlink()   # removes the name, never writes through it
        self.stream = open(path, 'xb' if first else 'wb'); self.size = 0

    def write(self, value):
        data = (json.dumps(value, separators=(',', ':'), ensure_ascii=False) + '\n').encode('utf-8')
        if len(data) > self.limit: self.dropped += 1; return False
        if self.size + len(data) > self.limit:
            if self.slots == 1: self.dropped += 1; return False
            self.stream.close(); self.index = (self.index + 1) % self.slots; self.rotations += 1; self.open(False)
        self.stream.write(data); self.stream.flush(); self.size += len(data); return True

    def close(self):
        if self.stream: self.stream.close(); self.stream = None


def lock_file(fd):
    """Held until fd closes; raises when another session holds it. On Windows the open handle also keeps out
    mk2_profile.cpp, which opens the file unshared."""
    if WINDOWS: msvcrt.locking(fd, msvcrt.LK_NBLCK, 1)
    else: fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)


def process_sample(proc):
    """CPU ms and resident bytes of the engine; None where there is no /proc (macOS)."""
    pid = proc.pid
    try:
        if WINDOWS:
            kernel, handle = ctypes.WinDLL('kernel32'), ctypes.c_void_p(int(proc._handle))
            times = [ctypes.c_uint64() for _ in range(4)]   # creation, exit, kernel, user: FILETIME, 100 ns
            memory = (ctypes.c_size_t * 9)()                # PROCESS_MEMORY_COUNTERS: two DWORDs, peak, working set, ...
            if not kernel.GetProcessTimes(handle, *map(ctypes.byref, times)): return None, None
            if not kernel.K32GetProcessMemoryInfo(handle, memory, ctypes.sizeof(memory)): return None, None
            return (times[2].value + times[3].value) // 10000, memory[2]
        fields = Path(f'/proc/{pid}/stat').read_text().rsplit(')', 1)[1].split()
        ticks = os.sysconf('SC_CLK_TCK'); pages = int(Path(f'/proc/{pid}/statm').read_text().split()[1])
        return (int(fields[11]) + int(fields[12])) * 1000 // ticks, pages * os.sysconf('SC_PAGE_SIZE')
    except Exception:
        return None, None


def options(argv):
    p = argparse.ArgumentParser(prefix_chars='-', allow_abbrev=False, description=__doc__)
    def add(name, kind=str, default=None, choices=None, bounds=None):
        def check(text):
            value = kind(text)
            if choices is not None and value not in choices or bounds and not bounds[0] <= value <= bounds[1]:
                raise argparse.ArgumentTypeError(f'{name}: {text}')
            return value
        p.add_argument('-' + name, dest=name, type=check, default=default)
    add('ProjectRoot'); add('DataRoot', default=''); add('WindowFrames', int, 0, bounds=(0, 500000)); add('PlanOutput', default='')
    add('VisualMode', default='original', choices=('original', 'presentation'))
    add('GameMode', default='original', choices=('original', 'remastered'))
    add('ScaleFX', int, 0, bounds=(0, 100)); add('Filter', default='nearest', choices=('nearest', 'linear', 'sharp-bilinear', 'bicubic'))
    add('ScaleMode', int, 0, bounds=(0, 5)); add('Cas', int, 0, bounds=(0, 100)); add('Bilateral', int, 0, bounds=(0, 100))
    add('Smaa', int, 0, choices=(0, 1)); add('GameFullscreen', int, 1, choices=(0, 1))
    add('CrtPreset', default='off', choices=('off', 'bvm-1080', 'bvm-4k', 'bvm-soft', 'energy', 'pvm', 'phosphor'))
    add('SyncMode', default='vrr', choices=('vsync', 'vrr', 'immediate'))
    add('ColorMode', default='original', choices=('original', 'arcade', 'warm'))
    add('Brightness', int, 100, choices=(80, 90, 100, 110, 120)); add('Bezel', int, 1, choices=(0, 1)); add('HighRefresh', int, 0, choices=(0, 1))
    add('AudioLatency', default='balanced', choices=('low', 'balanced', 'safe')); add('GameVolume', int, 100, bounds=(0, 100))
    add('DswWord', int, 65279, choices=(65279, 48895, 32511, 16127)); add('CmosCoinage', int, 0, choices=(0, 1))
    add('SaveOnExit', int, 0, choices=(0, 1))
    a = p.parse_args(argv)
    if not a.ProjectRoot: p.error('-ProjectRoot is required')
    return a


def main(argv=None):
    a = options(argv)
    root = Path(os.path.abspath(a.ProjectRoot))
    unlinked(root, root); unlinked(HERE, HERE)
    if a.VisualMode == 'original': a.Filter, a.CrtPreset = 'nearest', 'off'
    os.environ.update(MK_SAVE_ON_EXIT=str(getattr(a,"SaveOnExit",0)), MK1_SYNC=a.SyncMode, MK1_COLOR=a.ColorMode, MK1_BRIGHTNESS=str(a.Brightness), MK1_BEZEL=str(a.Bezel),
                      MK1_HIGH_REFRESH=str(a.HighRefresh), MK1_FULLSCREEN=str(a.GameFullscreen), MK1_MUSIC_MODE=a.GameMode,
                      MK1_MUSIC_DIRECTORY=str(root / 'custom_audio/mk1'), MK1_AUDIO_LATENCY=a.AudioLatency,
                      MK1_GAME_VOLUME=str(a.GameVolume), MK1_CRT_PRESET=a.CrtPreset, MK1_FILTER=a.Filter,
                      MK1_SCALEFX=str(a.ScaleFX), MK1_SCALE_MODE=str(a.ScaleMode), MK1_CAS=str(a.Cas),
                      MK1_BILATERAL=str(a.Bilateral), MK1_SMAA=str(a.Smaa))
    visual = dict(game_mode=a.GameMode, renderer='D3D12-DXGI-flip' if WINDOWS else 'SDL_GPU', mode=a.VisualMode, scalefx=a.ScaleFX, filter=a.Filter,
                  scale_mode=a.ScaleMode, cas=a.Cas, bilateral=a.Bilateral, smaa=a.Smaa, fullscreen=a.GameFullscreen,
                  crt_preset=a.CrtPreset, sync=a.SyncMode, color=a.ColorMode, brightness=a.Brightness, bezel=a.Bezel,
                  high_refresh=a.HighRefresh, audio_latency=a.AudioLatency, source_resolution='400x254',
                  dlss_available=False, internal_resolution_scaling_available=False)
    seed = HERE / 'factory-default-control-input.bin'
    manifest = json.loads((HERE / 'manifest.json').read_text(encoding='utf-8'))
    for name, want in manifest['files'].items():
        if name != Path(name).name: raise RuntimeError('Manifesto invalido.')
        if sha(HERE / name) != want: raise RuntimeError('Integridade incorreta: ' + name)
    if sha(ENGINE) != ENGINE_SHA256: raise RuntimeError('Motor diferente da versao temporaria 8.')
    roms = root / 'roms'
    for rom in manifest['roms_required']:
        path = roms / rom['path']
        if not path.is_file() or path.stat().st_size != rom['size'] or sha(path) != rom['sha256']:
            raise RuntimeError('ROM ausente ou diferente: ' + rom['path'])
    if a.DataRoot:
        data = Path(os.path.abspath(a.DataRoot)); logs, profile = data / 'logs', data / 'profile'
    else:
        logs, profile = root / 'logs/temporaria-8', root / 'build/native/manual-temporary-8-20261025/product/profiles/player'
    native = ['--roms', str(roms), '--stage', 'visual', '--window-frames', str(a.WindowFrames), '--irq-pending', '0x400',
              '--raster-next-line', '1', '--raster-quanta', '6325', '--body-sound-status-byte', '128']
    dsw = a.DswWord & 0xff7f if a.CmosCoinage else a.DswWord
    for prefix in ('', 'boot-', 'task-', 'body-', 'main-'): native += [f'--{prefix}dsw-word', str(dsw)]
    for prefix in ('', 'body-', 'active-'): native += [f'--{prefix}irq-in01', '0xffffffff', f'--{prefix}irq-in2-dsw', str(dsw * 65536 + 65535)]
    if a.PlanOutput:
        planned = native + ['--cmos-input', '<perfil CMOS original de 16 KB>', '--cmos-output', '<saida CMOS exclusiva>',
                            '--live-status', '<arquivo vivo de estado, sobrescrito>']
        write_json(a.PlanOutput, dict(version='temporaria-8', window_frames=a.WindowFrames, unlimited_session=a.WindowFrames == 0,
                   engine_sha256=sha(ENGINE), arguments=planned, presentation=visual, logs=str(logs), profile=str(profile),
                   logging_max_bytes_per_session=6291456, poll_interval_ms=250, game_rules_changed=a.GameMode=='remastered'))
        return 0
    logs.mkdir(parents=True, exist_ok=True); profile.mkdir(parents=True, exist_ok=True)
    for folder in (logs, profile):   # the folders written into, and their files below (mk2_profile.cpp's rule)
        if linked(folder): raise RuntimeError('Caminho de sessao nao aceita links ou junctions.')
    sid = f"sessao-{datetime.datetime.now():%Y%m%d-%H%M%S}-{os.getpid()}-{secrets.token_hex(3)}"
    session = logs / sid; session.mkdir()
    live, pending = session / 'live.json', profile / f'cmos-pending-{uuid.uuid4().hex}.bin'
    current = profile / 'cmos.bin'
    lock = events = timeline = proc = None; readers = []; outputs = {}
    clock = time.monotonic(); started = datetime.datetime.now(datetime.timezone.utc).isoformat()
    summary = dict(version='temporaria-8', session_id=sid, started_utc=started, presentation_settings=visual, exit_code=None,
                   child_exit_code=None, logger_failed=False, finalization_errors=[], engine_sha256=sha(ENGINE),
                   cmos_committed=False, recovery_path=None, game=None, audio=None, last_state=None, error=None,
                   logging_scope='Periodic original state, transitions, stdout/stderr; no video, PCM, memory dump or input replay.')
    elapsed = lambda: int((time.monotonic() - clock) * 1000)
    # A stop request reaches the engine (SDL turns it into a window close) and the session waits for it to commit the
    # CMOS. A Python handler, unlike SIG_IGN, is not inherited by the engine.
    def forward(number, _):
        if proc and proc.poll() is None: proc.send_signal(number)
    # Windows sends none: the launcher closes the game's own window.
    if not WINDOWS:
        for number in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP): signal.signal(number, forward)
    try:
        lock_path = profile / 'session.lock'
        if linked(lock_path): raise RuntimeError('Caminho de sessao nao aceita links ou junctions.')
        lock = os.open(lock_path, os.O_RDWR | os.O_CREAT, 0o644)   # not inherited by the engine
        lock_file(lock)   # the lock mk2_profile.cpp takes; the file stays
        cmos = seed
        if current.exists():
            if linked(current) or current.stat().st_size != 16384: raise RuntimeError('CMOS do perfil deve ter 16 KB.')
            cmos = current
        events = BoundedLog(session, 'events', 1048576, 1); timeline = BoundedLog(session, 'timeline', 2097152, 2)
        args = native + ['--cmos-input', str(cmos), '--cmos-output', str(pending), '--live-status', str(live)]
        write_json(session / 'session.json', dict(version='temporaria-8', started_utc=started, engine=str(ENGINE),
                   engine_sha256=summary['engine_sha256'], arguments=args, cmos_input_sha256=sha(cmos),
                   cmos_input_bytes=cmos.stat().st_size, sampling_ms=250, timeline_slots=2, timeline_slot_bytes=2097152,
                   events_limit_bytes=1048576, rules_changed=False))
        (logs / 'ULTIMA-SESSAO.txt').write_text(f'EM ANDAMENTO\n{session}\n', encoding='utf-8')
        events.write(dict(event='session-start', utc=started, engine_sha256=summary['engine_sha256']))
        proc = subprocess.Popen([str(ENGINE), *args], cwd=root, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        for name, stream in (('stdout', proc.stdout), ('stderr', proc.stderr)):   # drained while the game runs
            readers.append(threading.Thread(target=lambda n=name, s=stream: outputs.__setitem__(n, s.read()), daemon=True))
            readers[-1].start()
        summary['child_pid'] = proc.pid; last_signature = None; last_frame = -1; last_progress = 0; stalled = False
        while True:
            try: proc.wait(0.25); break
            except subprocess.TimeoutExpired: pass
            s = read_live(live)
            if not s: continue
            summary['last_state'] = s; ms = elapsed()
            if s.get('scanout_frame') != last_frame:
                if stalled: events.write(dict(event='frame-resumed', elapsed_ms=ms, frame=s.get('scanout_frame'))); stalled = False
                last_frame = s.get('scanout_frame'); last_progress = ms
            elif not stalled and ms - last_progress >= 3000:
                events.write(dict(event='frame-stall-observed', elapsed_ms=ms, state=s)); stalled = True
            presentation = s.get('presentation') or {}
            signature = [s.get(k) for k in ('mode', 'p1', 'p2', 'fighter1', 'fighter2', 'round_wins1', 'round_wins2', 'winner',
                                            'tower_slot', 'credits')] + [presentation.get('exclusive'), presentation.get('mode_errors')]
            if signature != last_signature:
                events.write(dict(event='game-transition', elapsed_ms=ms, state=s)); last_signature = signature
            cpu, resident = process_sample(proc)
            timeline.write(dict(elapsed_ms=ms, cpu_ms=cpu, working_set_bytes=resident, state=s))
        # A Windows crash is an NTSTATUS above 2^31, which sys.exit only takes as the signed value.
        code = proc.returncode; code -= 1 << 32 if code >= 1 << 31 else 0
        summary['child_exit_code'] = summary['exit_code'] = code
        for reader in readers: reader.join()
        stdout, stderr = outputs.get('stdout', b''), outputs.get('stderr', b'')
        summary['stdout_truncated'] = write_raw(session / 'stdout.log', stdout)
        summary['stderr_truncated'] = write_raw(session / 'stderr.log', stderr)
        for line in stdout.decode('utf-8', 'replace').splitlines():
            if not line.startswith('{'): continue
            try: v = json.loads(line)
            except ValueError: continue
            if not isinstance(v, dict): continue
            if v.get('scope') == 'mk5-visual': summary['game'] = v
            if v.get('audio'): summary['audio'] = v
        final = read_live(live)
        if final: summary['last_state'] = final
        game = summary['game']
        if summary['exit_code'] == 0 and game and game.get('cmos_saved') and game.get('stop') in ('window-closed', 'window-frame-limit'):
            if not pending.is_file() or pending.stat().st_size != 16384 or sha(pending) != game.get('live_cmos_sha256'):
                raise RuntimeError('Saida CMOS nao coincide com o estado vivo informado pelo jogo.')
            fd = os.open(pending, os.O_RDWR); os.fsync(fd); os.close(fd)
            os.replace(pending, current)   # atomic
            if not WINDOWS: fd = os.open(profile, os.O_RDONLY); os.fsync(fd); os.close(fd)   # a folder cannot be opened there
            summary['cmos_committed'] = True
    except Exception as exc:
        summary['error'] = str(exc); summary['logger_failed'] = True; summary['exit_code'] = 4
        # Logger failure must never terminate an ongoing human game.
        if proc:
            try: proc.wait(); summary['child_exit_code'] = proc.returncode
            except Exception as e: summary['finalization_errors'].append('wait: ' + str(e))
            for reader in readers: reader.join()
            for name in ('stdout', 'stderr'):
                try: write_raw(session / f'{name}.log', outputs.get(name, b''))
                except Exception as e: summary['finalization_errors'].append(f'{name}: {e}')
    finally:
        try:
            summary['ended_utc'] = datetime.datetime.now(datetime.timezone.utc).isoformat()
            summary['wall_seconds'] = time.monotonic() - clock
            if pending.exists(): summary['recovery_path'] = str(pending)
            if events:
                try:
                    summary['event_records_dropped'] = events.dropped
                    events.write(dict(event='session-end', exit_code=summary['exit_code'], child_exit_code=summary['child_exit_code'],
                                      error=summary['error'], elapsed_ms=elapsed()))
                except Exception as e: summary['finalization_errors'].append('events: ' + str(e))
                try: events.close()
                except Exception as e: summary['finalization_errors'].append('events-dispose: ' + str(e))
            if timeline:
                summary['timeline_rotations'] = timeline.rotations; summary['timeline_records_dropped'] = timeline.dropped
                try: timeline.close()
                except Exception as e: summary['finalization_errors'].append('timeline-dispose: ' + str(e))
            if summary['finalization_errors']: summary['logger_failed'] = True; summary['exit_code'] = 4
            try: write_json(logs / 'latest.json', dict(session=str(session), summary=str(session / 'summary.json'),
                                                       exit_code=summary['exit_code'], ended_utc=summary['ended_utc']))
            except Exception as e: summary['finalization_errors'].append('latest: ' + str(e))
            try: (logs / 'ULTIMA-SESSAO.txt').write_text(f"ENCERRADA\n{session}\nCodigo: {summary['exit_code']}\n", encoding='utf-8')
            except Exception as e: summary['finalization_errors'].append('last-session: ' + str(e))
            if summary['finalization_errors']: summary['logger_failed'] = True; summary['exit_code'] = 4
            try: write_json(session / 'summary.json', summary)
            except Exception as e:
                summary['logger_failed'] = True; summary['exit_code'] = 4; print('Falha ao gravar summary.json: ' + str(e), file=sys.stderr)
        finally:
            if lock is not None: os.close(lock)
    return summary['exit_code']


if __name__ == '__main__':
    raise SystemExit(main())
