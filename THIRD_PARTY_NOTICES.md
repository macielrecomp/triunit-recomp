# Third-party notices

TriUnit Recomp is licensed under the BSD 3-Clause License (see `LICENSE`).
The components below come from other authors and keep their own licenses.
Each entry was checked against the file headers and license files in this
tree. No game file of any kind is included (see `DISCLAIMER.md`).

## Distributed in this repository

### MAME — TMS34010 disassembler

- Files: `docs/investigation/decoder-research/upstream/34010dsm.cpp`,
  `docs/investigation/decoder-research/upstream/34010dsm.h` (unmodified).
- Origin: https://github.com/mamedev/mame, commit
  `4f9dcc832cc0089de2451696320f671e87da79f4`, path
  `src/devices/cpu/tms34010/`. URL, size and SHA-256 of each file are pinned in
  `docs/investigation/decoder-research/sources.json`; `tools/setup/decoder.py`
  refuses to build when a file differs from its pin.
- Use: compiled on the user's machine by `tools/setup/decoder.py` into the
  offline decoder used by the setup. It is not linked into the launcher or the
  game executable.
- License: BSD-3-Clause. File header: `license:BSD-3-Clause`,
  `copyright-holders:Zsolt Vasvari`. Notice: `docs/third_party/mame/README.md`.
- Local adapter: `docs/investigation/decoder-research/shim/emu.h` and
  `disassemble.cpp` are project code (BSD-3-Clause, this project) that supply
  byte reads and text output to the unmodified disassembler.

### MAME — reference sources read by the tools

- Files: `docs/investigation/decoder-research/upstream/` (CPU cores, ADSP-2100,
  DAC/sound/scheduler headers) and `docs/investigation/sources/` (board drivers
  and devices), unmodified.
- Origin: MAME commit `4f9dcc832cc0089de2451696320f671e87da79f4` (`machine.cpp`
  from tag `mame0280`); pins in the JSON files of `decoder-research/`.
- Use: the MK3 generator reads the TMS34010 opcode table, MK2 tests compile the
  DAC headers and read driver code as behavioural contracts. Not linked into the
  launcher or a game.
- License: BSD-3-Clause, each file's own header. Notice:
  `docs/investigation/decoder-research/upstream/LICENSE-BSD-3-Clause.txt`,
  `docs/third_party/mame/README.md`.

### MAME — adapted code and behavioural references

Some hardware models are adaptations of MAME code or were written against MAME
behaviour as a reference. Files that state a MAME origin in their header:

| File | MAME source | Copyright holders (from MAME headers) |
|------|-------------|----------------------------------------|
| `native/audio/williams_resampler.hpp` | `src/emu/resampler.cpp`, tag `mame0280` | Olivier Galibert |
| `native/audio/oki6295.cpp` | OKI ADPCM / OKIM6295 reference | Andrew Gardner, Aaron Giles; Mirko Buffoni, Aaron Giles |
| `native/include/mk5_protection.hpp` | driver file `midtunit_m.cpp` (device protocol), commit `4f9dcc8` | Alex Pasadyn, Zsolt Vasvari, Ernesto Corvi, Aaron Giles |
| `tools/mk2/generate_adsp.py`, `tools/mk3/generate_adsp.py` (ADSP-2105 semantics) | `src/devices/cpu/adsp2100/adsp2100.cpp`, `2100ops.hxx` | Aaron Giles |

License: BSD-3-Clause. Notice: `native/audio/LICENSE.txt` (copied for
packaging as `native/runtime/LICENSE-audio.txt`) and
`docs/third_party/mame/README.md`.

### ymfm (YM2151 / OPM emulation)

- Files: `native/audio/ymfm/` (`ymfm.h`, `ymfm_fm.h`, `ymfm_fm.ipp`,
  `ymfm_opm.cpp`, `ymfm_opm.h`, `ymfm_ssg.cpp`, `ymfm_ssg.h`).
- Origin: ymfm by Aaron Giles, https://github.com/aaronsgiles/ymfm. The
  upstream commit was not recorded when the files were imported.
- Local changes (save states): `save_restore` also keeps the noise LFO waveform, the
  operator caches and the engine's prepare bookkeeping, and no longer invalidates the
  caches after a restore. `opm_registers::write` silences a false `-Wstringop-overflow`
  from g++ 16.2 (the index comes from the 8-bit address register). Marked `TriUnit:` in
  `ymfm_opm.cpp` and `ymfm_fm.ipp`.
- License: BSD-3-Clause, Copyright (c) 2021, Aaron Giles.
  Text: `native/audio/ymfm/LICENSE` (identical copy for packaging:
  `native/runtime/LICENSE-ymfm.txt`).

### AMD FidelityFX CAS (contrast adaptive sharpening)

- File: `native/include/mk5_crt_shader.hpp` (the CAS kernel inside the
  embedded HLSL; the rest of that shader is project code).
- Origin: https://github.com/GPUOpen-Effects/FidelityFX-CAS, commit `d70012e`,
  file `ffx-cas/ffx_cas.h`, version 1.0.1. Adapted.
- License: MIT. Copyright (c) 2017-2019 Advanced Micro Devices, Inc.
  Text: header of `native/include/mk5_crt_shader.hpp` and
  `native/runtime/LICENSE-video.txt`.

### SMAA (enhanced subpixel morphological antialiasing)

- Files: `native/include/mk5_smaa_upstream/SMAA.hlsl.h`, `AreaTex.h`,
  `SearchTex.h` (upstream sources wrapped as C++ string/array literals), used by
  `native/include/mk5_smaa_shader.hpp` and `mk5_smaa.hpp`.
- Origin: https://github.com/iryoku/smaa, commit
  `71c806a838bdd7d517df19192a20f0c61b3ca29d`.
- License: MIT-style (the SMAA license; it does not require the notice in
  binary distributions). Copyright (C) 2013 Jorge Jimenez, Jose I. Echevarria,
  Belen Masia, Fernando Navarro, Diego Gutierrez. Text: header of each file in
  `native/include/mk5_smaa_upstream/`.

### ScaleFX

- File: `native/include/mk5_scalefx_shader.hpp` (HLSL/DX12 adaptation of the
  five Cg passes); `native/include/mk5_scalefx.hpp` is project code that runs
  them.
- Origin: ScaleFX by Sp00kyFox,
  https://github.com/libretro/common-shaders/tree/663f706cee753f0290d5c14af7a47cc69b266e91/scalefx/shaders.
- License: MIT. Copyright (c) 2016 Sp00kyFox. Text: header of
  `native/include/mk5_scalefx_shader.hpp`.

## Distributed in the Linux and macOS release assets

Not in this repository: the CI builds them from pinned sources and puts them in
`TriUnit-Recomp-<version>-Linux-x64.tar.gz` and
`TriUnit-Recomp-<version>-macOS-arm64.zip` (`.github/workflows/platforms.yml`).
The Windows asset has neither.

### SDL3

- Files: `generated/tools/sdl3-3.4.22-<system>/` (static `libSDL3.a`, headers
  and `LICENSE.txt`), linked into the launcher `triunit` and into the games
  that the setup compiles on the user's machine. The games' windows, sound and
  controllers use it on Linux and macOS.
- Origin: https://github.com/libsdl-org/SDL, release `release-3.4.22`, source
  archive `SDL3-3.4.22.tar.gz` with SHA-256
  `60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427`, built
  unmodified as a static library.
- License: zlib. Copyright (C) 1997-2026 Sam Lantinga. Text:
  `generated/tools/sdl3-3.4.22-<system>/LICENSE.txt` in the asset.

### stb_truetype

- File: `stb_truetype.h` v1.28 (https://github.com/nothings/stb, commit
  `9f755b604db3492df2cbeb39bf84b81e3e3932e3`, SHA-256
  `428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f`),
  compiled into the launcher `triunit` only, to draw its text with a font of
  the system. The header itself is not in the asset, and no font file is.
- License: public domain or MIT, at the user's choice. Copyright (c) 2017
  Sean Barrett. Text: end of `stb_truetype.h`.

### Launcher shaders

- Files: `generated/tools/launcher-shaders/` (SPIR-V and MSL), read by the
  launcher beside `triunit`.
- Origin: the project's own HLSL (`native/launcher/launcher_renderer.cpp`),
  compiled in the CI by the DirectX Shader Compiler (pinned release
  `v1.10.2611`, under its LLVM and Microsoft licenses) and translated to
  MSL by SPIRV-Cross (Apache-2.0). Those tools only produce the files; no code
  of theirs is in the asset.

## Project code that looks third-party but is not

- CRT presets and shader (`native/include/mk5_crt.hpp`,
  `mk5_crt_shader.hpp` outside the CAS kernel, `mk5_video_presets.hpp`): project
  code. `docs/CRT_SETUP.md` names CRT Guest Advanced only as an architectural
  reference; no code from it is incorporated.
- Bezel (`native/include/mk5_bezel.hpp`), bicubic scaling
  (`mk5_stage_bicubic.hpp`, `mk5_fighter_bicubic.hpp`) and the bilateral filter:
  project code, drawn or computed in code without image assets.

## Referenced, not distributed

- MAME files that no project tool reads or compiles (copies formerly kept in
  `tools/audio_reference_20261024/resampler_upstream/`), BSD-3-Clause: removed,
  listed by former path, size and SHA-256 in `docs/third_party/mame/sources.json`.
- Real-ESRGAN weight files `RealESRGAN_x4plus.pth` and
  `realesr-general-x4v3.pth` (Xintao Wang and contributors), used by the
  optional Hi-Res Art (fighters at 8x) of the Remastered editions. The upstream repository
  licenses its code under BSD-3-Clause ("Copyright (c) 2021, Xintao Wang") and
  states no license for the weight files. They are not in this repository or
  its releases: the launcher's PREPARE HI-RES ART, or
  `python tools/setup/setup.py --fighters-8x` (`tools/remaster/provide.py`),
  fetches them on the user's machine, after the user accepts, from the author's release pages
  (`github.com/xinntao/Real-ESRGAN`, releases v0.1.0 and v0.2.5.0) and keeps a
  file only when its SHA-256 is the expected one. `tools/remaster/networks.py`
  is project code: it reads the weights with an unpickler that runs no code
  from the file and builds the two network graphs from them; no upstream
  source is incorporated. The pictures made with them stay in the user's
  `fighters_8x/` folder.
- Python packages of that optional step, installed from PyPI into the user's
  own environment (`fighters_8x/python`) and not distributed here: NumPy and
  SciPy (BSD-3-Clause), Pillow (MIT-CMU), ONNX (Apache-2.0) and ONNX Runtime
  (MIT): with DirectML on Windows (the DirectML library it carries has
  Microsoft's own terms), the PyPI build elsewhere (on macOS it uses the
  system's Core ML). Their licenses apply to those installations.

## Toolchain and Python

Not embedded. The setup uses the compiler and Python already installed on the
user's machine: MSYS2 MinGW-w64 g++ (validated version 16.1.0, expected at
`C:/msys64/mingw64/bin/g++.exe`) and Python 3. Their licenses apply to those
installations. Executables built with `-static` include the GCC runtime
libraries (GPL with the GCC Runtime Library Exception) and the MinGW-w64
runtime and winpthreads (permissive licenses); a published binary of the
launcher or setup must carry those notices. Embedding a fixed toolchain and
an embeddable Python is planned; when it happens their notices will be added
here.

On Linux and macOS the setup uses the system's g++ or clang and `python3`. The
Linux launcher and games link libstdc++ and libgcc statically (GPL with the GCC
Runtime Library Exception); on macOS libc++ and the system libraries stay
dynamic.
