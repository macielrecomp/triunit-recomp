"""What the 8x fighter tool (sprites.py) needs on a machine, fetched with the user's consent.

    python tools/setup/setup.py --fighters-8x

None of it is in this repository or its releases. The command says what it will fetch and from where, and fetches only
after the user types YES, or with --accept-download: the launcher's prepare button shows the same lines (the --progress
file) and runs it so after its CONFIRM:
  fighters_8x/python/   a virtual environment of this Python with PACKAGES, from PyPI; the launcher runs the tool with it
                        (venv_python: Scripts/python.exe on Windows, bin/python elsewhere)
  fighters_8x/<file>    the two Real-ESRGAN weight files, from their author's release pages (ORIGIN); a file is kept only
                        when its SHA-256 is the one in WEIGHTS, and one already there with it is not fetched again
The author's repository gives a licence for the code (BSD 3-Clause) and none for the weight files: THIRD_PARTY_NOTICES.md.
Standard library only: this runs before the packages exist.
"""
import hashlib, os, subprocess, sys, urllib.request
from pathlib import Path

WEIGHTS = {'large': ('RealESRGAN_x4plus.pth', '4fa0d38905f75ac06eb49a7951b426670021be3018265fd191d2125df9d682f1'),
           'light': ('realesr-general-x4v3.pth', '8dc7edb9ac80ccdc30c3a5dca6616509367f05fbc184ad95b731f05bece96292')}
ORIGIN = 'https://github.com/xinntao/Real-ESRGAN/releases/download/'
RELEASE = {'large': 'v0.1.0', 'light': 'v0.2.5.0'}
# The versions the pictures were approved with (29/11/2026, Python 3.13). The network runtime is the one with this system's
# GPU: onnxruntime-directml on Windows; elsewhere onnxruntime, whose macOS build has Core ML (networks.py Net).
RUNTIME = 'onnxruntime-directml==1.24.4' if os.name == 'nt' else 'onnxruntime==1.24.4'
PACKAGES = ('numpy==2.2.3', 'scipy==1.18.1', 'pillow==11.1.0', 'onnx==1.23.2', RUNTIME)
PYTHONS = ((3, 12), (3, 13))   # the Pythons PyPI has every one of those versions for (3.14 has no numpy 2.2.3)
# The name the user reads (launcher_backend.hpp artName, the same); fighters_8x/, the fighters8x key and MK1_FIGHTERS_8X keep theirs.
NAME = 'Hi-Res Art'


def venv_python(python, windows=os.name == 'nt'):
    """The interpreter of the virtual environment at `python` (the folder venv made)."""
    return python / 'Scripts' / 'python.exe' if windows else python / 'bin' / 'python'


def sha256(path):
    digest = hashlib.sha256()
    with open(path, 'rb') as file:
        for block in iter(lambda: file.read(1 << 20), b''): digest.update(block)
    return digest.hexdigest()


def provide(folder, accept=input, run=subprocess.run, fetch=urllib.request.urlopen, report=lambda step=None, **fields: None):
    """Make <folder>/python and fetch the weight files <folder> lacks, after `accept` (the prompt) answers YES.
    Returns 0 when everything is there, 1 when the user did not accept; a failed step raises and keeps no partial file.
    `report` (tools/setup/setup.py progress): the step, the lines shown before the question, and how it ended."""
    folder = Path(folder); python = folder / 'python'
    report('python')
    if sys.version_info[:2] not in PYTHONS:
        raise SystemExit(f'{NAME} needs Python ' + ' or '.join('%d.%d' % v for v in PYTHONS) + ' (its packages are fixed versions); this is Python %d.%d.' % sys.version_info[:2]
                         + ' Install Python %d.%d from python.org.' % PYTHONS[-1])
    report('confirm')   # what follows is no version error
    for path in (folder, python):
        if path.is_symlink() or path.is_junction(): raise SystemExit(f'{path} is a link; the {NAME} files are not written through one.')
    missing = [(name, sha, ORIGIN + RELEASE[kind] + '/' + name) for kind, (name, sha) in WEIGHTS.items()
               if not ((folder / name).is_file() and sha256(folder / name) == sha)]
    lines = [f'{NAME} needs files that are not part of TriUnit Recomp. This will fetch, into {folder}:',
             '  from PyPI (pypi.org), into a Python environment of its own (about 400 MB on disk): ' + ', '.join(PACKAGES)]
    lines += ['  from the Real-ESRGAN releases, a network weight file: ' + url for _, _, url in missing]
    if missing: lines.append('  The weight files (72 MB) come from their author, who states no licence for them (the code is BSD 3-Clause).')
    print('\n'.join(lines)); report('confirm', lines=lines)
    try: answer = accept('Type YES to fetch them: ')
    except EOFError: answer = ''
    if answer.strip() != 'YES': print('Nothing was fetched.'); report(state='declined'); return 1
    folder.mkdir(parents=True, exist_ok=True)
    report('packages')
    # Copies, not links, off Windows: the launcher runs no file reached through a link (launcher_backend.cpp unlinked).
    run([sys.executable, '-m', 'venv', *([] if os.name == 'nt' else ['--copies']), str(python)], check=True)
    run([str(venv_python(python)), '-m', 'pip', 'install', '--disable-pip-version-check', *PACKAGES], check=True)
    report('weights')
    for done, (name, sha, url) in enumerate(missing):
        report(units=dict(done=done, total=len(missing)))
        partial = folder / (name + '.tmp'); digest = hashlib.sha256()
        try:
            with fetch(url) as source, open(partial, 'wb') as out:
                for block in iter(lambda: source.read(1 << 20), b''): digest.update(block); out.write(block)
            if digest.hexdigest() != sha: raise SystemExit(f'{name}: the file fetched is not the expected one (SHA-256 differs); it was not kept.')
            partial.replace(folder / name)
        finally: partial.unlink(missing_ok=True)
    print(f'Ready. In the app: SETTINGS > UTILITIES > {NAME.upper()}, Remastered edition.')
    return 0
