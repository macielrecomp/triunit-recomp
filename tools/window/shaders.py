"""The game window's HLSL for SDL_GPU (Linux and macOS): one source, the strings the Windows window compiles.

The texts are taken where native/src/mk5_window.cpp takes them: the presentation pass (mk5crt::shader in
native/include/mk5_crt_shader.hpp, with MK5_OKLAB_HLSL of mk5_color.hpp joined where the C++ joins it), the TV frame and
the training overlay (bezel_shader, overlay_shader). Only the extracted copies get the register spaces SDL_GPU wants
(SDL_gpu.h, SDL_CreateGPUShader): fragment textures and samplers in space2, uniforms in space3. The Windows window
compiles the presentation pass per session with its defines (CRT mode, sampler, ARCADE); SDL_GPU has no compiler at run
time, so every variant is built here: 5 CRT modes x 4 samplers x ARCADE off, on in SDR, on in HDR (the HDR pass grades it;
this one leaves in its alpha how much of a pixel is light), each with the scene painted on the GPU (MK5_STAGE), which
its flag turns on. The MK1 stages' own passes (mk5_stage_gpu.hpp) are built too, but for its mips: SDL_GPU blits those.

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
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CRT = ROOT / "native/include/mk5_crt_shader.hpp"
COLOR = ROOT / "native/include/mk5_color.hpp"
SCALEFX = ROOT / "native/include/mk5_scalefx_shader.hpp"
SMAA = ROOT / "native/include/mk5_smaa_shader.hpp"
HDR = ROOT / "native/include/mk5_hdr.hpp"
WINDOW = ROOT / "native/src/mk5_window.cpp"
STAGE = ROOT / "native/include/mk5_stage_gpu.hpp"
STAGE_HLSL = ROOT / "native/include/mk5_stage_gpu_shader.hpp"
SELECT = ROOT / "native/include/mk5_select_shader.hpp"
SELECT2 = ROOT / "native/include/mk5_select2_shader.hpp"
OUT = ROOT / "generated/tools/game-shaders"
STAGES = {"vertex": ("vs_6_0", "vert"), "fragment": ("ps_6_0", "frag")}


RAW = re.compile(r'R"([^(\s]*)\((.*?)\)\1"', re.S)


def _one(pattern: str, text: str, what: str) -> str:
    found = re.findall(pattern, text, re.S)
    if len(found) != 1:
        raise SystemExit(f"{what}: {len(found)} matches, expected 1")
    return found[0]


def joined(text: str, start: str, macros: dict[str, str], folder: Path | None = None) -> str:
    """The string the C++ compiler makes of the initializer after `start`: its raw literals joined, a macro naming a
    string replaced by it, an #include by the raw literals of that file (mk5_smaa_shader.hpp includes the upstream SMAA
    HLSL so), comments skipped, up to the closing ';'."""
    if text.count(start) != 1:
        raise SystemExit(f"'{start}' occurs {text.count(start)} times, expected 1")
    at, out = text.index(start) + len(start), []
    while True:
        if at >= len(text):
            raise SystemExit(f"'{start}': no closing ';'")
        if text[at].isspace():
            at += 1
        elif text.startswith("//", at):
            at = text.find("\n", at) + 1 or len(text)
        elif text[at] == ";":
            return "".join(out)
        elif (raw := RAW.match(text, at)) is not None:
            out.append(raw.group(2))
            at = raw.end()
        elif (include := re.match(r'#include\s+"([^"]+)"', text[at:])) is not None:
            if folder is None:
                raise SystemExit(f"'{start}': an #include with no folder")
            out.append("".join(m.group(2) for m in RAW.finditer((folder / include.group(1)).read_text(encoding="utf-8"))))
            at += include.end()
        elif (name := re.match(r"[A-Za-z_]\w*", text[at:])) is not None and name.group(0) in macros:
            out.append(macros[name.group(0)])
            at += name.end()
        else:
            raise SystemExit(f"'{start}': unexpected text {text[at:at + 40]!r}")


def stage_sources() -> dict[str, str]:
    """The texts mk5stagegpu::Pipeline compiles (its Text()): "stage", the passes every stage shares, and "stage-<n>", n
    the arena: its place in kStage; "plate-<n>", the same stage painted from its picture (mk5stagegpu::LoadArt)."""
    table = STAGE.read_text(encoding="utf-8")
    hlsl = STAGE_HLSL.read_text(encoding="utf-8")

    def part(name: str) -> str:
        return joined(hlsl, f"inline constexpr char {name}[] = ", {})

    shared = part("kLib") + part("kGround") + joined(table, "inline constexpr char kPrep[]=", {})
    stages = table.split("kStage[kStages+1]=", 1)[1].split("};", 1)[0]
    arenas = re.findall(r"\{(k[A-Z]\w*),|\{\}", stages)[1:]
    plates = {n: found.group(1) for n, name in enumerate(arenas, 1) if name
              and (found := re.search(rf"\{{{name},Slots\([^)]*\),\{{[^}}]*\}},(k\w+Plate),", stages))}
    if len(plates) != stages.count("Plate,"):
        raise SystemExit(f"{STAGE.name}: {stages.count('Plate,')} plates in kStage, {len(plates)} read")
    return ({"stage": shared} | {f"stage-{n}": shared + part(name) + part("kPasses") for n, name in enumerate(arenas, 1) if name}
            | {f"plate-{n}": shared + part("kPlate") + part(name) + part("kPasses") for n, name in plates.items()})


def sources() -> dict[str, str]:
    oklab = _one(r'#define MK5_OKLAB_HLSL R"HLSL\((.*?)\)HLSL"', COLOR.read_text(encoding="utf-8"), "MK5_OKLAB_HLSL")
    window = WINDOW.read_text(encoding="utf-8")
    select = SELECT.read_text(encoding="utf-8")
    head = joined(select, "inline constexpr char kHead[] = ", {})
    return {"crt": joined(CRT.read_text(encoding="utf-8"), "constexpr char shader[]=", {"MK5_OKLAB_HLSL": oklab}),
            "bezel": joined(window, "constexpr char bezel_shader[]=", {}),
            "overlay": joined(window, "constexpr char overlay_shader[]=", {}),
            "scalefx": joined(SCALEFX.read_text(encoding="utf-8"), "constexpr char shader[]=", {}),
            "smaa": joined(SMAA.read_text(encoding="utf-8"), "inline constexpr char shader[] =", {}, ROOT / "native/include"),
            "select": head + joined(select, "inline constexpr char kShader[] = ", {}),
            "select2": head + joined(SELECT2.read_text(encoding="utf-8"), "inline constexpr char kShader2[] = ", {}),
            "edr": edr(joined(HDR.read_text(encoding="utf-8"), "constexpr char shader[]=", {"MK5_OKLAB_HLSL": oklab}))} | stage_sources()


# BT.2020 -> BT.709: the inverse of mk5_hdr.hpp's bt2020 (BT.709 -> BT.2020), as printed by numpy.linalg.inv.
BT709 = "1.66049030,-0.58763911,-0.07285160,-0.12454997,1.13289992,-0.00834796,-0.01815112,-0.10057872,1.11872988"


def edr(hlsl: str) -> str:
    """mk5_hdr.hpp's pass with macOS EDR's output in place of HDR10's: linear BT.709 (extended: negative and above 1 are
    kept), 1 = the system's SDR white. The window sets paper to 1 and peak to the headroom, so the pass's nits are in SDR
    whites; everything before the output (the ARCADE curve, the highlights, the emissive gain, the roll-off) is the same text."""
    pq = "float3 pq(float3 nits){"
    if hlsl.count(pq) != 1 or hlsl.count("return float4(pq(") != 2:
        raise SystemExit("mk5_hdr.hpp changed: its pq() and two returns are where tools/window/shaders.py edr() expects them")
    out = hlsl.replace(pq, "static const float3x3 bt709=float3x3(" + BT709 + ");\nfloat3 edr(float3 nits){return mul(bt709,nits);}\n" + pq)
    return out.replace("return float4(pq(", "return float4(edr(")


# SDL_gpu.h, SDL_CreateGPUShader: vertex textures and samplers in space0, uniforms in space1; fragment ones in 2 and 3.
SPACES = {"vertex": {"t": 0, "s": 0, "b": 1}, "fragment": {"t": 2, "s": 2, "b": 3}}


def stage_text(hlsl: str, stage: str) -> str:
    """Every register of the text moved to SDL_GPU's spaces for the stage; each register must be declared once."""
    def space(match: re.Match) -> str:
        kind = match.group(1)
        return f"register({kind}{match.group(2)},space{SPACES[stage][kind]})"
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
            for arcade in range(3):
                out.append(Variant(f"crt-m{mode}-s{sample}-a{arcade}.fragment", "crt", "fragment", "ps", 8,
                                   {"MK5_CRT_MODE": mode, "MK5_SAMPLE_MODE": sample, "MK5_ARCADE": arcade, "MK5_STAGE": 1}))
    out.append(Variant("bezel.fragment", "bezel", "fragment", "ps", 1))
    out.append(Variant("overlay.fragment", "overlay", "fragment", "ps", 1))
    # The chain before the presentation pass (mk5_window.cpp draw): ScaleFX's five passes, SMAA's three, the prefilter
    # (bilateral, then CAS) of mk5crt::shader.
    out.append(Variant("prefilter.fragment", "crt", "fragment", "psPrefilter", 7, {"MK5_CRT_MODE": 0, "MK5_SAMPLE_MODE": 0, "MK5_ARCADE": 0}))
    out.append(Variant("scalefx.vertex", "scalefx", "vertex", "vs", 0))
    out += [Variant(f"scalefx-{n}.fragment", "scalefx", "fragment", f"ps{n}", 5) for n in range(5)]
    for name, vertex, pixel in (("edge", "edgeVS", "edgePS"), ("weights", "weightsVS", "weightsPS"), ("blend", "neighborhoodVS", "neighborhoodPS")):
        out += [Variant(f"smaa-{name}.vertex", "smaa", "vertex", vertex, 0), Variant(f"smaa-{name}.fragment", "smaa", "fragment", pixel, 3)]
    # The HDR pass (macOS EDR, edr()): without ARCADE it reads the scene alone; with it (2) the TV frame and the emissive mask too.
    out += [Variant("edr-a0.fragment", "edr", "fragment", "ps", 1, {"MK5_ARCADE": 0}), Variant("edr-a2.fragment", "edr", "fragment", "ps", 3, {"MK5_ARCADE": 2, "MK5_STAGE": 1})]
    # The MK1 stages painted on the GPU: ten textures, t1's sampler repeats; those painted from a picture, that one too.
    out.append(Variant("stage.vertex", "stage", "vertex", "VS", 0))
    out += [Variant(f"stage-{entry.lower()}.fragment", "stage", "fragment", entry, 10) for entry in ("Lattice", "Masks", "Actors")]
    out += [Variant(f"{arena}-{entry.lower()}.fragment", arena, "fragment", entry, 11 if arena.startswith("plate-") else 10)
            for arena in stage_sources() if arena != "stage" for entry in ("Scene", "Floor", "Post")]
    # MK1 and MK2 Remastered's select screens, painted as one more of them each.
    out += [Variant(f"{name}-{entry.lower()}.fragment", name, "fragment", entry, 10) for name in ("select", "select2") for entry in ("Scene", "Bake", "Floor", "Text", "Post")]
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


def compile_command(compiler: str, tool: str, variant: Variant, source: Path, out: Path) -> list[str]:
    defines = [f"-D{k}={v}" for k, v in variant.defines.items()]
    profile, short = STAGES[variant.stage]
    if compiler == "dxc":
        # HLSL 2018: the language of FXC (D3DCompile, shader model 5), which compiles the same text on Windows. DXC's
        # default, 2021, rejects the component-wise && and || on vectors that ScaleFX's edge passes use.
        return [tool, "-spirv", "-HV", "2018", "-T", profile, "-E", variant.entry, "-O3", *defines, "-Fo", str(out), str(source)]
    # glslang: the HLSL registers as the bindings, spaces as the sets
    return [tool, "-D", "-V", "-Os", "-S", short, "-e", variant.entry, "--hlsl-iomap", *defines, "-o", str(out), str(source)]


def failure_report(output: str, limit: int = 3000) -> str:
    """The compiler's errors with the source line each quotes (its warnings can run past any tail), else the tail."""
    lines = output.splitlines()
    errors = [line for n, line in enumerate(lines) if "error" in line.lower() or (n and "error" in lines[n - 1].lower())]
    return "\n".join(errors)[:limit] if errors else output[-limit:]


def compile_spirv(compiler: str, tool: str, variant: Variant, source: Path, out: Path) -> None:
    done = subprocess.run(compile_command(compiler, tool, variant, source, out), capture_output=True, text=True)
    if done.returncode:
        raise SystemExit(f"{variant.name}: {compiler} failed\n{failure_report(done.stdout + done.stderr)}")


def build(compiler: str, tool: str, spirv_cross: str | None, out: Path) -> dict:
    texts = sources()
    out.mkdir(parents=True, exist_ok=True)
    manifest = {"compiler": compiler, "sources": {name: hashlib.sha256(text.encode()).hexdigest() for name, text in texts.items()}}
    with tempfile.TemporaryDirectory() as scratch:
        for name, text in texts.items():
            for stage in STAGES:
                (Path(scratch) / f"{name}.{stage}.hlsl").write_text(stage_text(text, stage), encoding="utf-8")

        def one(variant: Variant) -> dict:
            spv = out / f"{variant.name}.spv"
            compile_spirv(compiler, tool, variant, Path(scratch) / f"{variant.source}.{variant.stage}.hlsl", spv)
            row = {"stage": variant.stage, "entry": variant.entry, "textures": variant.textures, "defines": variant.defines,
                   "spirv": spv.name, "spirv_sha256": hashlib.sha256(spv.read_bytes()).hexdigest()}
            if spirv_cross:
                msl = out / f"{variant.name}.msl"
                subprocess.run([spirv_cross, "--msl", "--msl-version", "20100", "--msl-decoration-binding",
                                "--output", str(msl), str(spv)], check=True)
                text = msl.read_text(encoding="utf-8")
                metal_bindings(text, variant.stage, variant.entry, variant.textures)
                row |= {"msl": msl.name, "msl_sha256": hashlib.sha256(text.encode()).hexdigest()}
            return row

        made = variants()
        with ThreadPoolExecutor(os.cpu_count()) as pool:   # each compile is a process of its own
            manifest["shaders"] = dict(zip((v.name for v in made), pool.map(one, made)))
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
