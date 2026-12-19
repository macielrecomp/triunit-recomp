"""The release asset of this system, built from a commit: the `git archive` tree, the launcher compiled from that same
tree (not from the working tree) and, off Windows, what the setup and the launcher read that Git does not hold.

    python tools/publish/package.py <version> <out_dir> [--ref HEAD]   # prints the asset path and its SHA-256

Windows:  TriUnit-Recomp-<version>-Windows-x64.zip, the git archive zip with triunit.exe (as every release so far).
Linux:    TriUnit-Recomp-<version>-Linux-x64.tar.gz.
macOS:    TriUnit-Recomp-<version>-macOS-arm64.zip, the launcher universal (arm64 + x86_64: the Intel CI runs it).
Linux and macOS add generated/tools/sdl3-<ver>-<system>/ (the static SDL3 the games are compiled against on the player's
PC), generated/tools/launcher-shaders/ (SPIR-V and MSL, read beside triunit) and generated/tools/game-shaders/ (the
games' window, found above each game's executable). File modes are kept (triunit 0755) and
every date is the commit's, so the same inputs give the same bytes.
"""
from pathlib import Path
import gzip,hashlib,io,subprocess,sys,tarfile,time,zipfile
sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from tools.quality import run as q
from tools.launcher import build as lb

ROOT=q.ROOT
SUFFIX={'windows':'Windows-x64.zip','linux':'Linux-x64.tar.gz','macos':'macOS-arm64.zip'}[q.SYSTEM]
ARCH=('-arch','arm64','-arch','x86_64') if q.SYSTEM=='macos' else ()
SHADERS=ROOT/'generated/tools/launcher-shaders'
GAME_SHADERS=ROOT/'generated/tools/game-shaders'   # the games' window (tools/window/shaders.py, mk5_window_sdl.cpp)
REQUIRED=(q.SDL3/'lib/libSDL3.a',q.SDL3/'include/SDL3/SDL.h',SHADERS/'launcher.vertex.spv',SHADERS/'launcher.fragment.spv',
          *((SHADERS/'launcher.vertex.msl',SHADERS/'launcher.fragment.msl') if q.SYSTEM=='macos' else ()),
          GAME_SHADERS/'manifest.json',GAME_SHADERS/'crt.vertex.spv',*((GAME_SHADERS/'crt.vertex.msl',) if q.SYSTEM=='macos' else ()))


def git(*args):
    return subprocess.run(['git',*args],cwd=ROOT,capture_output=True,check=True).stdout


def tree(ref):
    """[(name, mode, bytes)] of the regular files of `ref`, as git archive writes them."""
    out=[]
    with tarfile.open(fileobj=io.BytesIO(git('archive','--format=tar',ref))) as t:
        for m in t:
            if m.isdir():continue
            if not m.isfile():raise RuntimeError('not a regular file in the tree: '+m.name)
            out.append((m.name,m.mode,t.extractfile(m).read()))
    return out


def build_launcher(ref,source):
    """The launcher of `ref`, compiled by that commit's own build.py in `source` (a new folder)."""
    with tarfile.open(fileobj=io.BytesIO(git('archive','--format=tar',ref,'native','tools'))) as t:t.extractall(source,filter='data')
    # SDL3 and stb, which Git does not hold, come from this checkout: the binary keeps stb's path, and `source` is a random name.
    code=f'from tools.launcher import build as b;b.q.SDL_FLAGS,b.q.SDL_LIBRARIES={q.SDL_FLAGS!r},{q.SDL_LIBRARIES!r};b.build(arch={ARCH!r})'
    subprocess.run([sys.executable,'-B','-c',code],cwd=source,check=True)
    return source/lb.NAME


def files(ref,launcher):
    missing=[str(p.relative_to(ROOT)) for p in REQUIRED if not p.is_file()]
    if missing:raise SystemExit('missing for the package: '+', '.join(missing))
    extra=[(p.relative_to(ROOT).as_posix(),0o644,p.read_bytes()) for d in (q.SDL3,SHADERS,GAME_SHADERS) for p in sorted(d.rglob('*')) if p.is_file()]
    return [*tree(ref),('triunit',0o755,Path(launcher).read_bytes()),*extra]


def write_tar_gz(path,members,mtime):
    with open(path,'wb') as f,gzip.GzipFile(filename='',mode='wb',fileobj=f,mtime=mtime) as gz,tarfile.open(fileobj=gz,mode='w',format=tarfile.PAX_FORMAT) as t:
        for name,mode,data in members:
            info=tarfile.TarInfo(name);info.size=len(data);info.mode=mode;info.mtime=mtime
            t.addfile(info,io.BytesIO(data))


def write_zip(path,members,mtime):
    with zipfile.ZipFile(path,'w',zipfile.ZIP_DEFLATED) as z:
        for name,mode,data in members:
            info=zipfile.ZipInfo(name,time.gmtime(mtime)[:6]);info.create_system=3;info.external_attr=(0o100000|mode)<<16
            info.compress_type=zipfile.ZIP_DEFLATED;z.writestr(info,data)


def package(version,out_dir,ref='HEAD'):
    out_dir=Path(out_dir);out_dir.mkdir(parents=True,exist_ok=True)
    asset=out_dir/f'TriUnit-Recomp-{version}-{SUFFIX}'
    with q.scratch_tree() as (scratch,cleanup):
        launcher=build_launcher(ref,scratch/'source')
        if q.SYSTEM=='windows':git('archive','--format=zip',f'--add-file={launcher}','-o',str(asset.resolve()),ref)
        else:
            mtime=int(git('log','-1','--format=%ct',ref))
            (write_tar_gz if q.SYSTEM=='linux' else write_zip)(asset,files(ref,launcher),mtime)
    if cleanup.get('exists_after'):raise RuntimeError('package scratch retained')
    return asset,hashlib.sha256(asset.read_bytes()).hexdigest()


if __name__=='__main__':
    args=sys.argv[1:]
    ref=args[args.index('--ref')+1] if '--ref' in args else 'HEAD'
    asset,digest=package(args[0],args[1],ref)
    print(asset);print(digest,asset.name)
