"""The game window's HLSL for SDL_GPU (Linux and macOS): one source, the strings the Windows window compiles.

The texts are taken where native/src/mk5_window.cpp takes them: the presentation pass (mk5crt::shader in
native/include/mk5_crt_shader.hpp, with MK5_OKLAB_HLSL of mk5_color.hpp joined where the C++ joins it), the TV frame and
the training overlay (bezel_shader, overlay_shader). Only the extracted copies get the register spaces SDL_GPU wants
(SDL_gpu.h, SDL_CreateGPUShader): fragment textures and samplers in space2, uniforms in space3. The Windows window
compiles the presentation pass per session with its defines (CRT mode, sampler, ARCADE); SDL_GPU has no compiler at run
time, so every SDR variant is built here: 5 CRT modes x 4 samplers x ARCADE off/on (2, ARCADE in HDR, is the HDR pass's).

The release builds them with the pinned DXC (CI, .github/workflows/platforms.yml); glslang (Homebrew) builds the same
texts for work on a Mac, where there is no DXC. SPIRV-Cross turns the SPIR-V into MSL for Metal, each resource at its
binding (texture n at [[texture(n)]], the uniforms at [[buffer(0)]]), the slots SDL_GPU binds. The files go to
generated/tools/game-shaders/ (outside Git) with a manifest of hashes; the window reads them there (mk5_window_sdl.cpp).

  python tools/window/shaders.py --dxc <dxc> [--spirv-cross <spirv-cross>] [--out <dir>]
  python tools/window/shaders.py --glslang <glslangValidator> --spirv-cross <spirv-cross>
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CRT = ROOT / "native/include/mk5_crt_shader.hpp"
COLOR = ROOT / "native/include/mk5_color.hpp"
WINDOW = ROOT / "native/src/mk5_window.cpp"
OUT = ROOT / "generated/tools/game-shaders"
STAGES = {"vertex": ("vs_6_0", "vert"), "fragment": ("ps_6_0", "frag")}


def _one(pattern: str, text: str, what: str) -> str:
    found = re.findall(pattern, text, re.S)
    if len(found) != 1:
        raise SystemExit(f"{what}: {len(found)} matches, expected 1")
    return found[0]


def sources() -> dict[str, str]:
    oklab = _one(r'#define MK5_OKLAB_HLSL R"HLSL\((.*?)\)HLSL"', COLOR.read_text(encoding="utf-8"), "MK5_OKLAB_HLSL")
    crt = _one(r'constexpr char shader\[\]=R"HLSL\((.*?)\)HLSL";', CRT.read_text(encoding="utf-8"), "mk5crt::shader")
    joint = ')HLSL" MK5_OKLAB_HLSL R"HLSL('
    if crt.count(joint) != 1:
        raise SystemExit(f"mk5crt::shader: the MK5_OKLAB_HLSL joint occurs {crt.count(joint)} times, expected 1")
    window = WINDOW.read_text(encoding="utf-8")
    return {"crt": crt.replace(joint, oklab),
            "bezel": _one(r'constexpr char bezel_shader\[\]=R"HLSL\((.*?)\)HLSL";', window, "bezel_shader"),
            "overlay": _one(r'constexpr char overlay_shader\[\]=R"HLSL\((.*?)\)HLSL";', window, "overlay_shader")}


def fragment_text(hlsl: str) -> str:
    """Every register of the text moved to SDL_GPU's fragment spaces; each register must be declared once."""
    def space(match: re.Match) -> str:
        kind = match.group(1)
        return f"register({kind}{match.group(2)},space{3 if kind == 'b' else 2})"
    for kind, number in set(re.findall(r"register\(([tsb])(\d+)\)", hlsl)):
        if hlsl.count(f"register({kind}{number})") != 1:
            raise SystemExit(f"register({kind}{number}) is declared {hlsl.count(f'register({kind}{number})')} times")
    return re.sub(r"register\(([tsb])(\d+)\)", space, hlsl)


@dataclass(frozen=True)
class Variant:
    name: str
    source: str
    stage: str
    entry: str
    textures: int
    defines: dict = field(default_factory=dict, hash=False, compare=False)


def variants() -> list[Variant]:
    out = [Variant("crt.vertex", "crt", "vertex", "vs", 0, {"MK5_CRT_MODE": 0, "MK5_SAMPLE_MODE": 0, "MK5_ARCADE": 0})]
    for mode in range(5):
        for sample in range(4):
            for arcade in range(2):
                out.append(Variant(f"crt-m{mode}-s{sample}-a{arcade}.fragment", "crt", "fragment", "ps", 7,
                                   {"MK5_CRT_MODE": mode, "MK5_SAMPLE_MODE": sample, "MK5_ARCADE": arcade}))
    out.append(Variant("bezel.fragment", "bezel", "fragment", "ps", 1))
    out.append(Variant("overlay.fragment", "overlay", "fragment", "ps", 1))
    return out


def metal_bindings(msl: str, stage: str, entry: str, textures: int) -> str:
    """The MSL's one entry point is `entry`; its textures and samplers sit below `textures`, its uniforms at buffer 0."""
    entries = re.findall(rf"^{stage}\s+\S+\s+(\w+)\s*\(", msl, re.M)
    if entries != [entry]:
        raise SystemExit(f"{stage} MSL entry points {entries}, expected [{entry}]")
    for kind, number in re.findall(r"\[\[(texture|sampler|buffer)\((\d+)\)\]\]", msl):
        if (kind == "buffer" and number != "0") or (kind != "buffer" and int(number) >= textures):
            raise SystemExit(f"{stage} MSL binds {kind} {number} (SDL_GPU: buffer 0, textures and samplers below {textures})")
    return entry


def compile_spirv(compiler: str, tool: str, variant: Variant, source: Path, out: Path) -> None:
    defines = [f"-D{k}={v}" for k, v in variant.defines.items()]
    profile, short = STAGES[variant.stage]
    if compiler == "dxc":
        command = [tool, "-spirv", "-T", profile, "-E", variant.entry, "-O3", *defines, "-Fo", str(out), str(source)]
    else:   # glslang: the HLSL registers as the bindings, spaces as the sets
        command = [tool, "-D", "-V", "-Os", "-S", short, "-e", variant.entry, "--hlsl-iomap", *defines, "-o", str(out), str(source)]
    done = subprocess.run(command, capture_output=True, text=True)
    if done.returncode:
        raise SystemExit(f"{variant.name}: {compiler} failed\n{(done.stdout + done.stderr)[-3000:]}")


def build(compiler: str, tool: str, spirv_cross: str | None, out: Path) -> dict:
    texts = sources()
    out.mkdir(parents=True, exist_ok=True)
    manifest = {"compiler": compiler, "sources": {name: hashlib.sha256(text.encode()).hexdigest() for name, text in texts.items()},
                "shaders": {}}
    with tempfile.TemporaryDirectory() as scratch:
        for name, text in texts.items():
            (Path(scratch) / f"{name}.hlsl").write_text(fragment_text(text), encoding="utf-8")
        for variant in variants():
            spv = out / f"{variant.name}.spv"
            compile_spirv(compiler, tool, variant, Path(scratch) / f"{variant.source}.hlsl", spv)
            row = {"stage": variant.stage, "entry": variant.entry, "textures": variant.textures, "defines": variant.defines,
                   "spirv": spv.name, "spirv_sha256": hashlib.sha256(spv.read_bytes()).hexdigest()}
            if spirv_cross:
                msl = out / f"{variant.name}.msl"
                subprocess.run([spirv_cross, "--msl", "--msl-version", "20100", "--msl-decoration-binding",
                                "--output", str(msl), str(spv)], check=True)
                text = msl.read_text(encoding="utf-8")
                metal_bindings(text, variant.stage, variant.entry, variant.textures)
                row |= {"msl": msl.name, "msl_sha256": hashlib.sha256(text.encode()).hexdigest()}
            manifest["shaders"][variant.name] = row
    (out / "manifest.json").write_text(json.dumps(manifest, indent=1) + "\n", encoding="utf-8")
    return manifest


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    tools = parser.add_mutually_exclusive_group(required=True)
    tools.add_argument("--dxc", help="the pinned DXC (the release)")
    tools.add_argument("--glslang", help="glslangValidator (work on a Mac; not for the release)")
    parser.add_argument("--spirv-cross", help="also write MSL (macOS)")
    parser.add_argument("--out", type=Path, default=OUT)
    args = parser.parse_args()
    manifest = build("dxc" if args.dxc else "glslang", args.dxc or args.glslang, args.spirv_cross, args.out)
    print(f"{len(manifest['shaders'])} shaders ({manifest['compiler']}) in {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
