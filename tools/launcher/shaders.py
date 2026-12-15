"""The launcher's HLSL for SDL_GPU (Linux and macOS): one source, the string the Windows renderer compiles.

The text is taken from native/launcher/launcher_renderer.cpp (`shader=R"(...)"`); only the extracted copy gets the
register spaces SDL_GPU wants (SDL_gpu.h, SDL_CreateGPUShader): vertex uniforms in space1, fragment texture/sampler in
space2 and uniforms in space3. DXC gives SPIR-V; SPIRV-Cross turns that SPIR-V into MSL for Metal. Both go to
generated/tools/launcher-shaders/ (outside Git) with a manifest of hashes and the Metal entry names.

  python tools/launcher/shaders.py --dxc <dxc> [--spirv-cross <spirv-cross>] [--out <dir>]
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "native/launcher/launcher_renderer.cpp"
OUT = ROOT / "generated/tools/launcher-shaders"
# stage -> (entry, profile, register rewrites, descriptor sets SDL_GPU allows for the stage)
STAGES = {
    "vertex": ("vs", "vs_6_0", {"register(b0)": "register(b0,space1)"}, {1}),
    "fragment": ("ps", "ps_6_0", {"register(t0)": "register(t0,space2)", "register(s0)": "register(s0,space2)",
                                  "register(b0)": "register(b0,space3)"}, {2, 3}),
}


def extract(cpp: str) -> str:
    found = re.findall(r'shader=R"\((.*?)\)";', cpp, re.S)
    if len(found) != 1:
        raise SystemExit(f"launcher shader string: {len(found)} matches in {SOURCE.name}, expected 1")
    return found[0]


def stage_text(hlsl: str, stage: str) -> str:
    for old, new in STAGES[stage][2].items():
        if hlsl.count(old) != 1:
            raise SystemExit(f"{stage}: '{old}' occurs {hlsl.count(old)} times, expected 1")
        hlsl = hlsl.replace(old, new)
    return hlsl


def descriptor_sets(spirv: bytes) -> set[int]:
    """DescriptorSet literals of the module (OpDecorate = 71, DescriptorSet = 34)."""
    words = struct.unpack(f"<{len(spirv) // 4}I", spirv)
    if len(spirv) % 4 or words[0] != 0x07230203:
        raise SystemExit("not a little-endian SPIR-V module")
    sets, at = set(), 5
    while at < len(words):
        count, opcode = words[at] >> 16, words[at] & 0xFFFF
        if count == 0:
            raise SystemExit("malformed SPIR-V instruction")
        if opcode == 71 and count >= 4 and words[at + 2] == 34:
            sets.add(words[at + 3])
        at += count
    return sets


def metal_entry(msl: str, stage: str) -> str:
    entries = re.findall(rf"^{stage}\s+\S+\s+(\w+)\s*\(", msl, re.M)
    if len(entries) != 1:
        raise SystemExit(f"{stage} MSL: {len(entries)} entry points")
    wanted = ["[[buffer(0)]]"] + (["[[texture(0)]]", "[[sampler(0)]]"] if stage == "fragment" else [])
    for binding in wanted:
        if binding not in msl:
            raise SystemExit(f"{stage} MSL lacks {binding}")
    if re.search(r"\[\[(buffer|texture|sampler)\([1-9]", msl):
        raise SystemExit(f"{stage} MSL binds past slot 0")
    return entries[0]


def build(dxc: str, spirv_cross: str | None, out: Path) -> dict:
    hlsl = extract(SOURCE.read_text(encoding="utf-8"))
    out.mkdir(parents=True, exist_ok=True)
    manifest = {"source": SOURCE.relative_to(ROOT).as_posix(), "hlsl_sha256": hashlib.sha256(hlsl.encode()).hexdigest()}
    with tempfile.TemporaryDirectory() as scratch:
        for stage, (entry, profile, _, allowed) in STAGES.items():
            src = Path(scratch) / f"{stage}.hlsl"
            src.write_text(stage_text(hlsl, stage), encoding="utf-8")
            spv = out / f"launcher.{stage}.spv"
            subprocess.run([dxc, "-spirv", "-T", profile, "-E", entry, "-O3", "-Fo", str(spv), str(src)], check=True)
            sets = descriptor_sets(spv.read_bytes())
            if not sets <= allowed:
                raise SystemExit(f"{stage} SPIR-V uses descriptor sets {sorted(sets)}, SDL_GPU allows {sorted(allowed)}")
            row = {"spirv": spv.name, "spirv_sha256": hashlib.sha256(spv.read_bytes()).hexdigest(), "entry": entry,
                   "sets": sorted(sets)}
            if spirv_cross:
                msl = out / f"launcher.{stage}.msl"
                subprocess.run([spirv_cross, "--msl", "--msl-version", "20100", "--output", str(msl), str(spv)],
                               check=True)
                text = msl.read_text(encoding="utf-8")
                row |= {"msl": msl.name, "msl_sha256": hashlib.sha256(text.encode()).hexdigest(),
                        "msl_entry": metal_entry(text, stage)}
                if row["msl_entry"] != entry:   # launcher_renderer_sdl.cpp asks Metal for the HLSL entry name
                    raise SystemExit(f"{stage} MSL entry is {row['msl_entry']}, expected {entry}")
            manifest[stage] = row
    (out / "manifest.json").write_text(json.dumps(manifest, indent=1) + "\n", encoding="utf-8")
    return manifest


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--dxc", default=shutil.which("dxc"))
    parser.add_argument("--spirv-cross", help="also write MSL (macOS)")
    parser.add_argument("--out", type=Path, default=OUT)
    args = parser.parse_args()
    if not args.dxc:
        raise SystemExit("dxc not found: pass --dxc")
    print(json.dumps(build(args.dxc, args.spirv_cross, args.out), indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main())
