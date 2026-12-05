"""The ruler of the 8x pictures (plan 2026-12-04, P0): what the drawing tool, the game and the disk cost today.

    python -B tools/remaster/bench.py refset <mk1|mk2|mk3> <out>        the reference set and its census
    <fighters_8x/python> -B tools/remaster/bench.py profile <out> ...    the tool's time by stage (see profile's --help)
    python -B tools/remaster/bench.py census <out>...                    counts of one or more refset folders
    <fighters_8x/python> -B tools/remaster/bench.py runs <sizes|fixed|batch>  what one run of each network costs
    python -B tools/remaster/bench.py disk <pngs> <new folder>           what each lossless picture file costs
    python -B tools/remaster/bench.py play <game> <new data folder> ...  one session of the installed product (see play's --help)

Measures only: nothing here is product code, and no game folder (fighters_8x/<game>) is ever written. Everything heavy
goes to the folders the caller names, which the caller deletes.

refset: the acceptance replay of the game (tools/remaster/acceptance.py's harness, scenery on) twice on an empty 8x
folder, nothing drawn in between. <out>/pending is what the game left (the tool's input: copy it before drawing, the tool
removes what it draws), <out>/census-1.txt and -2.txt what the picture store was asked in each pass. The census comes from
a copy of native/src/mk5_window.cpp with counters (PROBE): the harness never closes its window, so the product's own
seen.txt is not written there. Lines: key, frames shown, width, height, seven flags (CENSUS), who asked (site), the context's world.
"""
import argparse, hashlib, json, shutil, sys, time
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))

CENSUS = ('layer', 'piece', 'offered', 'small', 'left', 'dropped', 'read')   # the flags of a census line, in order
# (anchor, replacement) on native/src/mk5_window.cpp, each anchor exactly once: counters only, the store's work is the same.
PROBE = (
    ('    std::thread worker;',
     '    struct Asked{unsigned w=0,h=0;int world=0;char site=\'-\';bool layer=false,piece=false,offered=false,small=false,left=false,dropped=false,read=false;};\n'
     '    std::unordered_map<uint64_t,Asked> census;\n'
     'public:\n'
     '    char site=\'-\';   // who asks FindPiece next: p a scenery block, f a floor tile, s a screen\'s block, t a floor stain\n'
     '    void Census(){std::lock_guard<std::mutex> lock(mutex);std::ofstream file(folder/L"census.txt",std::ios::binary);char line[112];\n'
     '        for(const auto& [key,a]:census){const auto frames=shown.find(key);\n'
     '            file.write(line,std::snprintf(line,sizeof line,"%016llx %llu %u %u %d%d%d%d%d%d%d %c %d\\n",static_cast<unsigned long long>(key),\n'
     '                static_cast<unsigned long long>(frames==shown.end()?0:frames->second),a.w,a.h,a.layer,a.piece,a.offered,a.small,a.left,a.dropped,a.read,a.site,a.world));}}\n'
     'private:\n'
     '    std::thread worker;'),
    ('        if(count>=kPending||std::filesystem::exists(path))return;',
     '        if(count>=kPending){std::lock_guard<std::mutex> probe(mutex);census[ask.key].dropped=true;return;}\n'
     '        {std::lock_guard<std::mutex> probe(mutex);census[ask.key].left=true;}\n'
     '        if(std::filesystem::exists(path))return;'),
    ('            lock.lock();reading.erase(key);', '            lock.lock();reading.erase(key);if(art)census[key].read=true;'),
    ('        entry->second.used=++clock;++shown[key];\n        return entry->second.art;\n    }\n    // A scenery block',
     '        entry->second.used=++clock;++shown[key];{auto& a=census[key];a.layer=true;a.w=layer.width;a.h=layer.height;}\n'
     '        return entry->second.art;\n    }\n    // A scenery block'),
    ('        entry->second.used=++clock;++shown[key];\n        return entry->second.art;\n    }\n    // A block',
     '        entry->second.used=++clock;++shown[key];{auto& a=census[key];a.piece=true;a.w=width;a.h=height;a.site=site;}\n'
     '        return entry->second.art;\n    }\n    // A block'),
    ('        if(context.width<=around||context.height<=around)return;',
     '        if(context.width<=around||context.height<=around){std::lock_guard<std::mutex> probe(mutex);auto& a=census[context.key];a.small=true;a.world=context.world;return;}'),
    ('        const auto entry=known.try_emplace(context.key).first;',
     '        {auto& a=census[context.key];a.offered=true;a.world=context.world;}const auto entry=known.try_emplace(context.key).first;'),
    ('                return large_store->FindPiece(key,w,h);},beside,frame.pieces,shade.empty()',
     "                large_store->site=d.piece&&key==f.Piece(d)?'p':'f';return large_store->FindPiece(key,w,h);},beside,frame.pieces,shade.empty()"),
    ('[&](uint64_t key,unsigned w,unsigned h){return large_store->FindPiece(key,w,h);},[&](mk5draw::Context&& c)',
     "[&](uint64_t key,unsigned w,unsigned h){large_store->site='s';return large_store->FindPiece(key,w,h);},[&](mk5draw::Context&& c)"),
    ('[&](uint64_t key,unsigned w,unsigned h){return large_store->FindPiece(key,w,h);},beside,frame.pieces);',
     "[&](uint64_t key,unsigned w,unsigned h){large_store->site='t';return large_store->FindPiece(key,w,h);},beside,frame.pieces);"),
    ('std::string Mk5Window::presentation_json()const{', 'std::string Mk5Window::presentation_json()const{\n    if(impl->large_store)impl->large_store->Census();'),
)


def probe(folder):
    """A copy of the window's source with the census counters, in `folder`."""
    text = (ROOT / 'native/src/mk5_window.cpp').read_text('utf-8').replace('\r\n', '\n')
    for old, new in PROBE:
        assert text.count(old) == 1, old
        text = text.replace(old, new)
    folder.mkdir(parents=True, exist_ok=True); path = folder / 'mk5_window.cpp'; path.write_text(text, encoding='utf-8', newline='\n')
    return path


def read_census(path):
    """{key: (frames, width, height, {flags}, site, world)} of a census file."""
    rows = (line.split() for line in Path(path).read_text().splitlines())
    return {r[0]: (int(r[1]), int(r[2]), int(r[3]), {name for name, bit in zip(CENSUS, r[4]) if bit == '1'}, r[5], int(r[6])) for r in rows if len(r) == 7}


def refset(game, out):
    from tools.quality import run as q
    from tools.remaster import acceptance as A
    from tools.mk1 import routes
    from tools.mk2 import package_native
    from tools.mk3 import preview
    out = Path(out); out.mkdir(parents=True); source = 'native/src/mk5_window.cpp'
    with q.scratch_tree() as (scratch, cleanup):
        probed = probe(scratch / 'probe'); build = routes.build
        routes.build = lambda s, srcs=None, **k: build(s, [probed if Path(p) == ROOT / source else p for p in srcs], **k)
        for sources in (package_native.SOURCES, preview.SOURCES): sources[sources.index(source)] = str(probed)   # ROOT / absolute = absolute

        def run(play):
            folder = scratch / f'{game}-8x'; folder.mkdir(); log = {}
            for turn in ('1', '2'):
                t = time.time(); _, window = play(folder)
                shutil.copy(folder / 'census.txt', out / f'census-{turn}.txt')
                log[turn] = dict(seconds=round(time.time() - t), pending=len(list((folder / 'pending').iterdir())),
                                 window={k: window.get(k) for k in ('submitted_frames', 'large_fighter_frames', 'bicubic_fighter_frames', 'scenery_8x_frames', 'scenery_8x_share', 'store_evicted')})
                if turn == '1': shutil.copytree(folder / 'pending', out / 'pending')
                print(turn, log[turn], flush=True)
            names = sorted(p.name for p in (out / 'pending').iterdir())
            log['set_sha256'] = hashlib.sha256('\n'.join(f'{n} {hashlib.sha256((out / "pending" / n).read_bytes()).hexdigest()}' for n in names).encode()).hexdigest()
            (out / 'refset.json').write_text(json.dumps(log, indent=1))

        if game == 'mk1': run(A.mk1(scratch))
        elif game == 'mk2': run(A.mk2(scratch))
        else:
            with preview.Preview() as p: run(A.mk3(scratch, p))
    assert not cleanup['exists_after']


def census(folders):
    """What one replay asks of the store, and what a second pass adds; mirrors by pixels, not by key."""
    import numpy as np
    for out in map(Path, folders):
        first, second = read_census(out / 'census-1.txt'), read_census(out / 'census-2.txt')
        kinds = {}
        for key, (frames, w, h, flags, site, world) in first.items():
            asked = {'p': 'scenery block', 'f': 'floor tile', 's': "screen's block", 't': 'floor stain'}.get(site) or {-2: 'floor tile', -4: "screen's block"}.get(world, 'scenery block')
            kind = 'fighter layer' if 'layer' in flags else asked + (': asked, ' if 'piece' in flags else ': never asked, ') + (
                'context left' if 'left' in flags else 'context too small' if 'small' in flags else 'context offered, not left' if 'offered' in flags else 'no context')
            row = kinds.setdefault(kind, [0, 0, 0]); row[0] += 1; row[1] += frames; row[2] += 'dropped' in flags
        layers = {}
        for path in sorted((out / 'pending').glob('*.layer')):
            data = np.frombuffer(path.read_bytes(), '<u4'); layers[path.stem] = data[3:].reshape(int(data[2]), int(data[1]))
        digest = {hashlib.sha256(np.ascontiguousarray(a).tobytes() + bytes(a.shape)).digest(): k for k, a in layers.items()}
        mirrored = sum(1 for k, a in layers.items() if digest.get(hashlib.sha256(np.ascontiguousarray(a[:, ::-1]).tobytes() + bytes(a.shape)).digest(), k) != k)
        shown = sorted((v[0] for v in first.values() if 'layer' in v[3]), reverse=True); total = sum(shown) or 1
        tail = {n: [sum(1 for f in shown if f < n), round(100 * sum(f for f in shown if f < n) / total, 2)] for n in (2, 3, 5, 10, 20, 30)}
        print(json.dumps({'folder': str(out), 'kinds [keys, frames, dropped at the cap]': kinds, 'layers': len(layers), 'layers with an exact mirror in the set': mirrored,
                          'layers seen in fewer than N frames: N -> [keys, % of the layer frames]': tail,
                          'second pass': {'keys': len(second), 'new keys': len(set(second) - set(first)), 'keys not asked again': len(set(first) - set(second)),
                                          'pending': json.loads((out / 'refset.json').read_text())['2']['pending']}}, indent=1))


def sample(pending, layers, pieces):
    """That many fighter layers and scenery blocks of a pending folder (0: all), evenly spaced in name order (names are hashes: an unbiased draw)."""
    return [group[int(i * len(group) / n)] for group, count in ((sorted(pending.glob('*.layer')), layers), (sorted(pending.glob('*.piece')), pieces))
            for n in [min(count or len(group), len(group))] for i in range(n)]


def profile(source, work, count, workers, weights, check):   # count: (layers, pieces)
    """The tool's own convert() on a copy of a sample, timed from outside: every name it calls is wrapped where it is bound.
    Times are inclusive (hold contains its spread and range filters, spread and plain contain their resize)."""
    import os, subprocess, threading
    from collections import defaultdict
    started = time.perf_counter(); cpu = time.process_time()
    import numpy as np
    from PIL import Image
    from scipy import ndimage
    from tools.remaster import faithful, networks, sprites
    import onnx, onnxruntime
    imports = time.perf_counter() - started
    work = Path(work); pending = work / 'pending'; pending.mkdir(parents=True)
    for path in sample(Path(source) / 'pending', *count): shutil.copy(path, pending)
    lock = threading.Lock(); total = defaultdict(float); calls = defaultdict(int); local = threading.local(); figures = []; runs = []

    def add(name, seconds):
        with lock: total[name] += seconds; calls[name] += 1
        figure = getattr(local, 'figure', None)
        if figure is not None: figure[name] = figure.get(name, 0) + seconds

    def wrap(owner, attribute, name):
        inner = getattr(owner, attribute)
        def timed(*a, **k):
            t = time.perf_counter()
            try: return inner(*a, **k)
            finally: add(name(a) if callable(name) else name, time.perf_counter() - t)
        setattr(owner, attribute, timed)

    def held(a):   # the three calls of a figure: after the large network (4x), after the light one (8x), after the mix (8x)
        local.holds = getattr(local, 'holds', 0) + 1; return f'hold {local.holds}'
    wrap(sprites, 'hold', held); wrap(faithful, '_spread', 'hold: spread'); wrap(sprites, 'plain', 'plain'); wrap(sprites, 'near', 'near'); wrap(sprites, 'down', 'down')
    for name in ('distance_transform_edt', 'binary_erosion', 'binary_dilation', 'minimum_filter', 'maximum_filter'): wrap(ndimage, name, 'ndimage ' + name)
    wrap(Image.Image, 'resize', 'resize (in spread and plain)')
    read, save = Path.read_bytes, Image.Image.save

    def reading(path):
        if path.suffix not in ('.layer', '.piece'): return read(path)
        t = time.perf_counter(); data = read(path); head = np.frombuffer(data[:12], '<u4')
        local.figure = dict(kind=path.suffix[1:], width=int(head[1]), height=int(head[2]), start=t); local.holds = 0
        add('read', time.perf_counter() - t); return data

    def saving(image, *a, **k):
        t = time.perf_counter(); save(image, *a, **k); now = time.perf_counter(); add('png', now - t)
        figure = local.figure; figure['wall'] = now - figure.pop('start'); local.figure = None
        with lock: figures.append(figure)
    Path.read_bytes, Image.Image.save = reading, saving

    class Gate:   # networks.GPU: the wait for the one GPU apart from the run
        inner = threading.Lock()
        def __enter__(self): t = time.perf_counter(); self.inner.acquire(); local.run = time.perf_counter(); add(local.net + ': wait for the GPU', local.run - t)
        def __exit__(self, *a):
            seconds = time.perf_counter() - local.run; self.inner.release(); add(local.net + ': run', seconds)
            with lock: runs.append((local.net, local.shape, seconds))
    networks.GPU = Gate(); call = networks.Net.__call__; names = {}

    def net(self, *pictures):
        local.net = names[id(self)]; local.shape = (len(pictures), *pictures[0].shape[:2]); t = time.perf_counter()
        try: return call(self, *pictures)
        finally: add(local.net + ': whole call', time.perf_counter() - t)
    networks.Net.__call__ = net
    start = {}
    for step in ('load', 'graph'): wrap(networks, step, 'start: ' + step)
    t = time.perf_counter(); large, light = networks.nets(weights); start['nets (load + graph + session)'] = time.perf_counter() - t
    names.update({id(large): 'large', id(light): 'light'})
    start.update({k: v for k, v in total.items()}, imports=imports); total.clear(); calls.clear()
    gpu = subprocess.Popen(['nvidia-smi', '--query-gpu=utilization.gpu', '--format=csv,noheader,nounits', '-lms', '500'], stdout=subprocess.PIPE, text=True)
    t = time.perf_counter(); cpu = time.process_time(); made = sprites.convert(work, large, light, sprites.STRENGTH, workers=workers)
    wall = time.perf_counter() - t; cpu = time.process_time() - cpu; gpu.terminate(); used = [int(v) for v in gpu.communicate()[0].split() if v.isdigit()]
    Path.read_bytes, Image.Image.save = read, save
    seen = set(); new = defaultdict(lambda: [0, 0.0, 0, 0.0])   # per network: runs of a shape seen for the first time, their seconds, the other runs, theirs
    for name, shape, seconds in runs:
        row = new[name]; first = (name, shape) not in seen; seen.add((name, shape)); row[0 if first else 2] += 1; row[1 if first else 3] += seconds
    by = {}
    for kind in ('layer', 'piece'):
        rows = [f for f in figures if f['kind'] == kind]
        if not rows: continue
        keys = sorted({k for f in rows for k in f} - {'kind', 'width', 'height'})
        by[kind] = dict(figures=len(rows), mean_pixels=round(sum(f['width'] * f['height'] for f in rows) / len(rows)),
                        median_wall_ms=round(1000 * sorted(f['wall'] for f in rows)[len(rows) // 2], 1),
                        mean_ms={k: round(1000 * sum(f.get(k, 0) for f in rows) / len(rows), 1) for k in keys})
    busy = sum(v for k, v in total.items() if k.endswith(': run'))
    report = dict(source=str(source), figures=made, workers=workers, wall_s=round(wall, 2), per_figure_s=round(wall / max(made, 1), 3),
                  process_cpu_cores=round(cpu / wall, 2), gpu_run_share_of_wall=round(busy / wall, 3), gpu_run_s_per_figure=round(busy / max(made, 1), 3),
                  nvidia_smi_utilization_pct=dict(samples=len(used), mean=round(sum(used) / max(len(used), 1), 1), max=max(used, default=0)),
                  start_s={k: round(v, 2) for k, v in start.items()}, total_s={k: round(v, 2) for k, v in sorted(total.items())},
                  calls=dict(sorted(calls.items())), by_kind=by,
                  shapes={k: dict(new_shape_runs=v[0], new_shape_mean_ms=round(1000 * v[1] / max(v[0], 1), 1), repeated_runs=v[2], repeated_mean_ms=round(1000 * v[3] / max(v[2], 1), 1)) for k, v in new.items()})
    if check:   # the same sample through the tool's own command: the wrappers changed no picture
        again = work / 'check'; (again / 'pending').mkdir(parents=True)
        for path in sample(Path(source) / 'pending', *count): shutil.copy(path, again / 'pending')
        t = time.perf_counter(); subprocess.run([sys.executable, '-B', '-m', 'tools.remaster.sprites', str(again), str(weights)], cwd=ROOT, check=True, capture_output=True)
        pictures = sorted(p.name for p in work.glob('*.png'))
        report['tool_command'] = dict(wall_s=round(time.perf_counter() - t, 2), pictures=len(pictures),
                                      identical=sum((work / n).read_bytes() == (again / n).read_bytes() for n in pictures if (again / n).exists()))
    # One shape again after another: does the session keep what it prepared for a shape? (A, A, B, A, B)
    a, b = np.zeros((40, 56, 3), np.float32), np.zeros((72, 48, 3), np.float32); order = {}
    for name, run in (('large', large), ('light', light)):
        order[name] = []
        for picture in (a, a, b, a, b, a): t = time.perf_counter(); run(picture, picture); order[name].append(round(1000 * (time.perf_counter() - t), 1))
    report['shape_order_ms (A A B A B A)'] = order
    (work / 'profile.json').write_text(json.dumps(dict(report, figures_rows=figures), indent=1)); print(json.dumps(report, indent=1))


def runs(weights, part):
    """What one run of each network costs, apart from the tool. `part` (one a process: together, a direct run after
    another session's or after the sizes crashed inside the runtime, access violation, 04/12/2026):
    sizes: by pictures in the run and by their size, with the processor milliseconds (the cost of a run against its pixels);
    fixed: the same network in a session that knows its input's size (n, h, w), and the largest difference, in 255ths;
    batch: 8 pictures in one run against 4 runs of 2, the largest difference."""
    import numpy as np
    import onnxruntime as ort
    from tools.remaster import networks
    from tools.remaster.provide import WEIGHTS
    rng = np.random.default_rng(1); report = {}; pad = 2 * networks.PAD

    def timed(function): t = time.perf_counter(); c = time.process_time(); out = function(); return out, round(1000 * (time.perf_counter() - t), 1), round(1000 * (time.process_time() - c), 1)
    for name in ('large', 'light'):
        params = networks.load(Path(weights) / WEIGHTS[name][0], WEIGHTS[name][1]); net = networks.Net(params); rows = report[name] = {}
        if part == 'sizes':
            net(np.zeros((8, 8, 3), np.float32))   # the device's first run
            for h, w in ((16, 16), (66, 68), (131, 61), (127, 200)):
                for n in (2, 8):
                    pictures = [rng.random((h, w, 3), dtype=np.float32) for _ in range(n)]
                    rows[f'{n} of {w}x{h} [ms, processor ms]'] = min(timed(lambda: net(*pictures))[1:] for _ in range(3))
        elif part == 'fixed':
            h, w, n = 131, 61, 2; x = rng.random((n, 3, h + pad, w + pad), dtype=np.float32); free = net.session.run(None, {'x': x})[0]
            options = ort.SessionOptions(); options.log_severity_level = 3
            for dimension, value in (('n', n), ('h', h + pad), ('w', w + pad)): options.add_free_dimension_override_by_name(dimension, value)
            fixed, made, _ = timed(lambda: ort.InferenceSession(networks.graph(params), options, providers=net.session.get_providers()))
            times = [timed(lambda: fixed.run(None, {'x': x})[0]) for _ in range(5)]
            rows['2 of 61x131'] = dict(session_made_ms=made, runs_ms=[t[1] for t in times], processor_ms=[t[2] for t in times], differs_255ths=float(np.abs(times[-1][0] - free).max()) * 255)
        else:
            x = rng.random((8, 3, 66 + pad, 68 + pad), dtype=np.float32); whole = net.session.run(None, {'x': x})[0]
            parts = np.concatenate([net.session.run(None, {'x': np.ascontiguousarray(x[i:i + 2])})[0] for i in range(0, 8, 2)])
            rows['8 of 68x66 in one run against 4 runs of 2, differs_255ths'] = float(np.abs(whole - parts).max()) * 255
    print(json.dumps(report, indent=1))


# The game's side of a picture file, alone: LargeStore::Read of native/src/mk5_window.cpp (WIC, BGRA, colour cut to coverage)
# on every .png of <dir>/<name> for each name given, against <dir>/raw/<same stem>.raw (width, height, then those pixels as
# the game keeps them) read whole, and against that raw packed by the system's own compressors (cabinet.dll). Every decoded
# picture must equal the raw one. Prints mean milliseconds per file, best of three passes (the files are in the system's cache).
READER = r'''#define NOMINMAX
#define _WIN32_WINNT 0x0A00   // compressapi.h: Windows 8 and later
#include <windows.h>
#include <wincodec.h>
#include <compressapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
using Microsoft::WRL::ComPtr;using Pixels=std::vector<uint32_t>;namespace fs=std::filesystem;
static double Now(){return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();}
static std::vector<char> Whole(const fs::path& path){std::ifstream f(path,std::ios::binary|std::ios::ate);std::vector<char> d(size_t(f.tellg()));f.seekg(0);f.read(d.data(),std::streamsize(d.size()));return d;}
static Pixels Png(IWICImagingFactory* factory,const fs::path& path){
    ComPtr<IWICBitmapDecoder> decoder;if(FAILED(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder)))return {};
    ComPtr<IWICBitmapFrameDecode> frame;decoder->GetFrame(0,&frame);UINT w=0,h=0;frame->GetSize(&w,&h);
    ComPtr<IWICFormatConverter> convert;factory->CreateFormatConverter(&convert);
    convert->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom);
    Pixels pixels(size_t(w)*h);convert->CopyPixels(nullptr,w*4,UINT(pixels.size()*4),reinterpret_cast<BYTE*>(pixels.data()));
    for(auto& pixel:pixels){const uint32_t alpha=pixel>>24;uint32_t cut=alpha<<24;
        for(unsigned shift=0;shift<24;shift+=8)cut|=std::min((pixel>>shift)&255,alpha)<<shift;pixel=cut;}
    return pixels;
}
static Pixels Raw(const fs::path& path){const auto d=Whole(path);Pixels p((d.size()-8)/4);memcpy(p.data(),d.data()+8,p.size()*4);return p;}
int wmain(int argc,wchar_t** argv){
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);ComPtr<IWICImagingFactory> factory;
    CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory));
    const fs::path root=argv[1];std::vector<fs::path> raws;for(const auto& e:fs::directory_iterator(root/L"raw"))raws.push_back(e.path());
    std::sort(raws.begin(),raws.end());std::vector<Pixels> truth;double bytes=0;
    for(const auto& p:raws){truth.push_back(Raw(p));bytes+=double(fs::file_size(p));}
    double best=1e30;for(int pass=0;pass<3;++pass){const double t=Now();for(const auto& p:raws)Raw(p);best=std::min(best,Now()-t);}
    printf("{\"files\":%zu,\"raw\":{\"read_ms\":%.3f,\"kb\":%.1f}",raws.size(),best/raws.size(),bytes/raws.size()/1024);
    for(int a=2;a<argc;++a){const fs::path dir=root/argv[a];double size=0;size_t wrong=0;best=1e30;
        for(int pass=0;pass<3;++pass){const double t=Now();
            for(size_t i=0;i<raws.size();++i){const auto got=Png(factory.Get(),dir/raws[i].stem().replace_extension(L".png"));if(!pass)wrong+=got!=truth[i];}
            best=std::min(best,Now()-t);}
        for(const auto& p:raws)size+=double(fs::file_size(dir/p.stem().replace_extension(L".png")));
        printf(",\"%ls\":{\"read_ms\":%.3f,\"kb\":%.1f,\"differ\":%zu}",argv[a],best/raws.size(),size/raws.size()/1024,wrong);}
    const struct{const char* name;DWORD algorithm;} packers[]={{"xpress",COMPRESS_ALGORITHM_XPRESS},{"xpress_huff",COMPRESS_ALGORITHM_XPRESS_HUFF},{"mszip",COMPRESS_ALGORITHM_MSZIP},{"lzms",COMPRESS_ALGORITHM_LZMS}};
    for(const auto& packer:packers){COMPRESSOR_HANDLE pack=nullptr;DECOMPRESSOR_HANDLE unpack=nullptr;
        CreateCompressor(packer.algorithm,nullptr,&pack);CreateDecompressor(packer.algorithm,nullptr,&unpack);
        const fs::path dir=root/packer.name;fs::create_directories(dir);double write=0,size=0;size_t wrong=0;
        for(size_t i=0;i<raws.size();++i){const double t=Now();std::vector<char> out(truth[i].size()*4+4096);SIZE_T used=0;
            if(!Compress(pack,const_cast<uint32_t*>(truth[i].data()),truth[i].size()*4,out.data(),out.size(),&used)){++wrong;continue;}
            std::ofstream(dir/raws[i].filename(),std::ios::binary).write(out.data(),std::streamsize(used));write+=Now()-t;size+=double(used);}
        best=1e30;for(int pass=0;pass<3;++pass){const double t=Now();
            for(size_t i=0;i<raws.size();++i){auto d=Whole(dir/raws[i].filename());Pixels got(truth[i].size());SIZE_T used=0;
                if(!Decompress(unpack,d.data(),d.size(),got.data(),got.size()*4,&used)||got!=truth[i])wrong+=!pass;}
            best=std::min(best,Now()-t);}
        printf(",\"%s\":{\"read_ms\":%.3f,\"write_ms\":%.3f,\"kb\":%.1f,\"differ\":%zu}",packer.name,best/raws.size(),write/raws.size(),size/raws.size()/1024,wrong);
        CloseCompressor(pack);CloseDecompressor(unpack);fs::remove_all(dir);}
    printf("}\n");return 0;
}
'''


def disk(pictures, work, count):
    """`count` pictures of a folder of the tool's PNGs (read only), copied to `work`: what each lossless form costs to
    write (here, as the tool would), to read (READER, as the game does) and to keep."""
    import subprocess, zlib
    import numpy as np
    from PIL import Image
    from tools.quality import run as q
    work = Path(work); names = sorted(p for p in Path(pictures).glob('*.png')); names = [names[int(i * len(names) / count)] for i in range(min(count, len(names)))]
    for name in ('png', 'png1', 'png0', 'raw'): (work / name).mkdir(parents=True)
    spent = dict(png=0.0, png1=0.0, png0=0.0, raw=0.0, zlib1=0.0, zlib1_read=0.0); size = dict(zlib1=0); same = 0
    for path in names:
        shutil.copy(path, work / 'png' / path.name); rgba = np.asarray(Image.open(path).convert('RGBA'))
        for name, options in (('png', {}), ('png1', dict(compress_level=1)), ('png0', dict(compress_level=0))):
            t = time.perf_counter(); Image.fromarray(rgba).save(work / 'check.tmp', 'PNG', **options); spent[name] += time.perf_counter() - t
            if name == 'png': same += (work / 'check.tmp').read_bytes() == path.read_bytes()
            else: (work / 'check.tmp').replace(work / name / path.name)
        t = time.perf_counter()   # as the game keeps it: BGRA words, colour cut to coverage
        kept = np.minimum(rgba[:, :, [2, 1, 0, 3]], rgba[:, :, 3:]); data = np.array(rgba.shape[1::-1], '<u4').tobytes() + kept.tobytes()
        (work / 'raw' / (path.stem + '.raw')).write_bytes(data); spent['raw'] += time.perf_counter() - t
        t = time.perf_counter(); packed = zlib.compress(data, 1); (work / 'check.tmp').write_bytes(packed); spent['zlib1'] += time.perf_counter() - t; size['zlib1'] += len(packed)
        t = time.perf_counter(); zlib.decompress((work / 'check.tmp').read_bytes()); spent['zlib1_read'] += time.perf_counter() - t
    (work / 'check.tmp').unlink(); (work / 'reader.cpp').write_text(READER)
    built = subprocess.run([str(q.DEFAULT_CC), '-O2', '-std=c++20', '-municode', str(work / 'reader.cpp'), '-o', str(work / 'reader.exe'), '-lwindowscodecs', '-lole32', '-luuid', '-lcabinet'],
                           capture_output=True, text=True, env={**__import__('os').environ, 'PATH': str(q.DEFAULT_CC.parent) + ';' + __import__('os').environ['PATH']})
    if built.returncode: raise RuntimeError(built.stderr[-2000:])
    read = json.loads(subprocess.run([str(work / 'reader.exe'), str(work), 'png', 'png1', 'png0'], capture_output=True, text=True, check=True).stdout)
    n = len(names); report = dict(pictures=str(pictures), files=n, tool_png_rewritten_identical=same, read_ms_and_kb=read,
                                  tool_write_ms={k: round(1000 * v / n, 2) for k, v in spent.items() if k != 'zlib1_read'},
                                  zlib1=dict(kb=round(size['zlib1'] / n / 1024, 1), read_ms_python=round(1000 * spent['zlib1_read'] / n, 3)))
    print(json.dumps(report, indent=1))


STAGES = {'mk1': 'build/native/manual-temporary-8-20261025', 'mk2': 'build/native/mk2-native-v1', 'mk3': 'build/native/mk3-native'}
WORK = ('samples', 'mean_ms', 'p95_ms_upper', 'p99_ms_upper', 'max_ms')
# The tool beside a game: one worker, lowest priority, until <folder>/stop exists; then its count and processor seconds.
BESIDE = '''import os, sys, threading, time
from pathlib import Path
from tools.remaster import networks, sprites
folder = Path(sys.argv[1]); made = []
nets = networks.nets(sys.argv[2])
threading.Thread(target=lambda: made.append(sprites.convert(folder, *nets, sprites.STRENGTH, workers=1)), daemon=True).start()
started = time.time(); cpu = time.process_time()
while not (folder / 'stop').exists() and not made: time.sleep(.2)
print(len(list(folder.glob('*.png'))), round(time.time() - started, 1), round(time.process_time() - cpu, 1), bool(made), flush=True); os._exit(0)
'''


def video(game):
    """The game's installed Remastered video profile as the launcher hands it over (launcher_backend.cpp, nativeEnvironment),
    silent, without pixel validation."""
    import configparser
    ini = configparser.ConfigParser(); ini.read(ROOT / STAGES[game] / 'profile/launcher.ini'); v = ini['Video.Remastered']; g = lambda k: v.get(k, '0')
    scan, crt = (('0', 'off'), ('0.25', 'off'), ('0.5', 'off'), ('0.75', 'off'), ('0', 'bvm-1080'), ('0', 'bvm-4k'), ('0', 'bvm-soft'), ('0', 'energy'), ('0', 'pvm'), ('0', 'phosphor'))[int(g('scanlines'))]
    latency = 'safe' if ini[game.upper()].get('AudioLatency') == '2' else 'balanced'
    return dict(MK1_SCANLINES=scan, MK1_CRT_PRESET=crt, MK1_FILTER=('nearest', 'linear', 'sharp-bilinear', 'bicubic')[int(g('filter'))],
                MK1_SCALEFX=g('scalefxamount') if g('scalefx') == '1' else '0', MK1_SCALE_MODE=g('scalemode'), MK1_CAS=g('cas'), MK1_BILATERAL=g('bilateral'), MK1_SMAA=g('smaa'),
                MK1_GAME_VOLUME='0', MK1_SYNC=('vsync', 'vrr', 'immediate')[int(g('sync'))], MK1_COLOR=('original', 'vivid', 'warm')[int(g('color'))], MK1_BRIGHTNESS=g('brightness'),
                MK1_BEZEL=g('bezel'), MK1_HIGH_REFRESH=g('highrefresh'), MK1_FULLSCREEN=g('fullscreen'), MK1_HDR='auto' if g('hdr') == '1' else 'off', MK1_HDR_PAPER_WHITE='auto',
                MK1_HDR_PEAK='auto', MK1_HDR_HIGHLIGHTS=g('hdrhighlights'), MK1_AUDIO_LATENCY=latency,
                MK1_MUSIC_MODE='remastered' if ini[game.upper()].get('Remastered') == '1' else 'original', MK1_GRAPHICS_VALIDATE='0',
                MK1_FILL=g('fill') if g('widescreen') == '1' else '0', **({game.upper() + '_WIDESCREEN': '1'} if g('widescreen') == '1' else {}))


def window():
    """The game's window (class Mk5TemporalScanout of native/src/mk5_window.cpp) and a function that posts a message to it; 0 while there is none."""
    import ctypes
    from ctypes import wintypes
    user = ctypes.windll.user32; found = []; user.PostMessageW.argtypes = (wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM)

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def each(hwnd, _):
        name = ctypes.create_unicode_buffer(64); user.GetClassNameW(hwnd, name, 64)
        if name.value == 'Mk5TemporalScanout': found.append(hwnd)
        return True
    user.EnumWindows(each, 0); return (found[0] if found else 0), user.PostMessageW


def play(game, pictures, data, frames, scenery, tape=None, beside=None, weights=None, keys='', product=None):
    """One session of the installed product (its attract mode; MK3 with `tape`: that route), `frames` long, with the 8x
    folder `pictures` (never a game's own folder: the game writes pending files and seen.txt there) and its own CMOS and
    logs in `data`. `beside`: a folder with pending files the tool draws meanwhile. `keys`: "seconds:key,..." after the
    window opens, each key held 0.3 s (WM_KEYDOWN/WM_KEYUP posted to the window: 5 a coin, 1 start, A a punch).
    MK2's product has no frame limit with a window: its window is closed (WM_CLOSE) `frames` x 18.279 ms after it opens,
    so its real length is work_ms's samples. Returns the session's numbers; MK1's also by game mode (its timeline, 4 rows
    a second: mode 2 is a played fight) and by whether the fighters were on screen (the attract mode's own fights are mode 1)."""
    import os, re, subprocess
    data = Path(data); data.mkdir(parents=True, exist_ok=True); product = Path(product) if product else ROOT / STAGES[game] / 'product'; settings = video(game)
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(('MK1_', 'MK2_WIDESCREEN', 'MK3_WIDESCREEN'))}
    env.update(settings, **({'MK1_FIGHTERS_8X': str(pictures)} if pictures else {}), **({'MK1_SCENERY_8X': '1'} if scenery else {}))
    if game == 'mk1':
        s = settings; command = ['powershell', '-NoLogo', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File', str(product / 'session.ps1'), '-ProjectRoot', str(ROOT),
                                 '-DataRoot', str(data), '-WindowFrames', str(frames), '-GameMode', 'remastered', '-VisualMode', 'presentation', '-Scanlines', s['MK1_SCANLINES'],
                                 '-Filter', s['MK1_FILTER'], '-CrtPreset', s['MK1_CRT_PRESET'], '-SyncMode', s['MK1_SYNC'], '-ColorMode', s['MK1_COLOR'], '-Brightness', s['MK1_BRIGHTNESS'],
                                 '-Bezel', s['MK1_BEZEL'], '-HighRefresh', s['MK1_HIGH_REFRESH'], '-AudioLatency', s['MK1_AUDIO_LATENCY'], '-ScaleFX', s['MK1_SCALEFX'], '-GameVolume', '0',
                                 '-ScaleMode', s['MK1_SCALE_MODE'], '-Cas', s['MK1_CAS'], '-Bilateral', s['MK1_BILATERAL'], '-Smaa', s['MK1_SMAA'], '-GameFullscreen', s['MK1_FULLSCREEN']]
    elif game == 'mk2':
        profile = data / 'profile'; profile.mkdir(exist_ok=True)   # mk2::PrepareCmosProfile: the seed and the image it starts as
        for name in ('factory-seed.bin', 'cmos.bin'):
            if not (profile / name).exists(): shutil.copy(product / 'factory-seed.bin', profile / name)
        if (ROOT / 'custom_audio/mk2').is_dir(): env['MK1_MUSIC_DIRECTORY'] = str(ROOT / 'custom_audio/mk2')
        command = [str(product / 'mk2-native.exe'), str(product / 'roms'), '--window', '--audio', '--host-controls', '--through', 'cmos-live', '--profile', str(profile)]
    else:
        (data / 'profile').mkdir(exist_ok=True)
        command = [str(product / 'mk3.exe'), str(product / 'roms/mk3'), str(product / 'factory-seed.bin'), str(product / 'gfx.txt'), '--window', '--audio', '--edition', 'remastered',
                   '--cmos-profile', str(data / 'profile'), '--frames', str(frames), '--linger', '0', *(['--tape', str(tape)] if tape else [])]
    tool = None
    if beside:
        beside = Path(beside); tool = subprocess.Popen([str(Path(weights) / 'python/Scripts/python.exe'), '-B', '-c', BESIDE, str(beside), str(weights)], cwd=ROOT, stdout=subprocess.PIPE,
                                                       stderr=subprocess.DEVNULL, text=True, creationflags=subprocess.IDLE_PRIORITY_CLASS)
        while not any(beside.glob('*.png')):   # the networks are loaded and drawing
            if tool.poll() is not None: raise RuntimeError('the tool ended before drawing')
            time.sleep(.5)
        drawn = len(list(beside.glob('*.png'))); began = time.time()
    with open(data / 'out.log', 'wb') as out:
        game_process = subprocess.Popen(command, cwd=ROOT if game == 'mk1' else product, env=env, stdout=out, stderr=subprocess.STDOUT)
        events = sorted([(float(at), ord(key.upper())) for at, key in (item.split(':') for item in keys.split(',') if item)] + ([(frames * .018279, 0)] if game == 'mk2' else []))
        if events:
            while not (hwnd := window()[0]) and game_process.poll() is None: time.sleep(.2)
            opened = time.time(); post = window()[1]
            for at, key in events:
                while time.time() - opened < at and game_process.poll() is None: time.sleep(.05)
                if key: post(hwnd, 0x100, key, 0); time.sleep(.3); post(hwnd, 0x101, key, 0)   # WM_KEYDOWN, WM_KEYUP
                else: post(hwnd, 0x10, 0, 0)   # WM_CLOSE
        code = game_process.wait(timeout=1800)
    row = dict(game=game, frames=frames, scenery=bool(scenery), exit=code)
    if tool:
        row['tool_pictures_during_the_game'] = len(list(beside.glob('*.png'))) - drawn; row['tool_seconds'] = round(time.time() - began, 1)
        (beside / 'stop').write_text(''); text = tool.communicate(timeout=120)[0].split(); row['tool_ended_early'] = text[3] == 'True'; row['tool_cpu_s_whole_run'] = float(text[2])
    logs = [data / 'out.log'] + (sorted(data.glob('logs/sessao-*/std*.log')) if game == 'mk1' else [])
    text = '\n'.join(p.read_text('utf-8', 'replace') for p in logs); row['underrun_lines'] = text.count('"audio_underrun_sample"')

    def find(value, name):
        if isinstance(value, dict):
            if name in value: return value
            return next((found for v in value.values() if (found := find(v, name))), None)
    shown = None
    for line in text.splitlines():
        if '"producer_work_ms"' in line and line.lstrip().startswith('{'):
            try: shown = find(json.loads(line), 'producer_work_ms') or shown
            except ValueError: pass
    if shown:
        row['work_ms'] = [shown['producer_work_ms'][k] for k in WORK]; row['late'] = shown.get('late_frames'); row['preparation_ms'] = round(shown['frame_preparation_ms']['mean_ms'], 3)
        row['present_call_ms'] = [round(shown['present_call_intervals'][k], 2) for k in ('mean_ms', 'p99_ms_upper', 'max_ms')]
        row.update({k: shown.get(k) for k in ('coalesced_host_frames', 'scenery_8x_share', 'scenery_8x_frames', 'large_fighter_frames', 'bicubic_fighter_frames', 'store_evicted', 'store_fighter_waits', 'display_mode', 'draw_record_frames')})
    match = re.search(r'"underruns":(\d+)', text); row['underruns'] = int(match.group(1)) if match else None
    if game == 'mk1':   # by mode: the difference of the running totals between two timeline rows of the same mode
        rows = [json.loads(l)['state'] for p in sorted(data.glob('logs/sessao-*/timeline-*.jsonl')) for l in p.read_text('utf-8').splitlines() if l.startswith('{')]
        rows.sort(key=lambda s: s['scanout_frame']); modes = {}
        for a, b in zip(rows, rows[1:]):
            if a['mode'] != b['mode'] or any(k not in row['presentation'] for row in (a, b) for k in ('producer_work_ms', 'large_fighter_frames', 'bicubic_fighter_frames')): continue
            wa, wb = a['presentation']['producer_work_ms'], b['presentation']['producer_work_ms']
            add = (wb['samples'] - wa['samples'], wb['mean_ms'] * wb['samples'] - wa['mean_ms'] * wa['samples'], b['presentation']['late_frames'] - a['presentation']['late_frames'])
            fighters = max(b['presentation'][k] - a['presentation'][k] for k in ('large_fighter_frames', 'bicubic_fighter_frames'))
            for name in (str(a['mode']), 'fighters on screen' if fighters >= .9 * add[0] > 0 else 'no fighters'): modes[name] = [x + y for x, y in zip(modes.get(name, (0, 0.0, 0)), add)]
        row['by_mode [frames, mean work ms, late]'] = {k: [v[0], round(v[1] / max(v[0], 1), 3), v[2]] for k, v in sorted(modes.items())}
    print(json.dumps(row), flush=True); return row


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0]); commands = parser.add_subparsers(dest='command', required=True)
    c = commands.add_parser('refset'); c.add_argument('game', choices=('mk1', 'mk2', 'mk3')); c.add_argument('out')
    c = commands.add_parser('census'); c.add_argument('out', nargs='+')
    c = commands.add_parser('profile', help='run with the Python of fighters_8x/python'); c.add_argument('source', help="a refset's folder"); c.add_argument('work', help='new folder: the copy, its pictures, profile.json')
    c.add_argument('--layers', type=int, default=0, help='fighter layers to draw (default: all)'); c.add_argument('--pieces', type=int, default=0, help='scenery blocks to draw (default: all)'); c.add_argument('--workers', type=int, default=1)
    c.add_argument('--weights', default=str(ROOT / 'fighters_8x')); c.add_argument('--check', action='store_true', help="also run the tool's command on the sample and compare the PNGs")
    c = commands.add_parser('disk'); c.add_argument('pictures', help="a folder of the tool's PNGs (only read)"); c.add_argument('work', help='new folder'); c.add_argument('--sample', type=int, default=200)
    c = commands.add_parser('play', help='one session of the installed product'); c.add_argument('game', choices=tuple(STAGES)); c.add_argument('data', help='folder for its CMOS and logs')
    c.add_argument('--pictures', help='the 8x folder (a temporary one)'); c.add_argument('--scenery', action='store_true', help='MK1_SCENERY_8X=1: the whole picture, not the fighters alone')
    c.add_argument('--frames', type=int, default=3000); c.add_argument('--tape', help='MK3: an input tape'); c.add_argument('--beside', help='a folder whose pending files the tool draws meanwhile')
    c.add_argument('--weights', default=str(ROOT / 'fighters_8x')); c.add_argument('--keys', default='', help='"seconds:key,..." posted to the window after it opens')
    c.add_argument('--product', help="a build to measure instead of the installed one: a folder laid out as the game's product (never the installed one's own files changed)")
    c = commands.add_parser('runs', help='run with the Python of fighters_8x/python'); c.add_argument('part', choices=('sizes', 'fixed', 'batch')); c.add_argument('--weights', default=str(ROOT / 'fighters_8x'))
    args = parser.parse_args()
    if args.command == 'runs': runs(args.weights, args.part)
    if args.command == 'play': play(args.game, args.pictures, args.data, args.frames, args.scenery, args.tape, args.beside, args.weights, args.keys, args.product)
    if args.command == 'disk': disk(args.pictures, args.work, args.sample)
    if args.command == 'refset': refset(args.game, args.out)
    elif args.command == 'census': census(args.out)
    elif args.command == 'profile': profile(args.source, args.work, (args.layers, args.pieces), args.workers, args.weights, args.check)
