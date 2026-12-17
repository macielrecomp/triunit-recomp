"""Checks of tools/window/shaders.py: the HLSL it takes is the one the Windows window compiles, the SDL_GPU spaces, the
variants, and (with glslang and SPIRV-Cross on PATH) MSL whose bindings are the slots SDL_GPU binds."""
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import shaders  # noqa: E402


class Sources(unittest.TestCase):
    def test_crt_is_the_windows_text_with_oklab_inlined(self):
        crt = shaders.sources()["crt"]
        self.assertIn("float4 ps(V v):SV_Target", crt)
        self.assertIn("V vs(uint id:SV_VertexID)", crt)
        self.assertIn("float3 wide(float3 lin)", crt)             # MK5_OKLAB_HLSL, joined where the C++ joins it
        self.assertNotIn('HLSL"', crt)
        self.assertNotIn("MK5_OKLAB_HLSL", crt)

    def test_bezel_and_overlay_come_from_the_window(self):
        found = shaders.sources()
        self.assertIn("Texture2D artwork : register(t0);", found["bezel"])
        self.assertIn("cbuffer Settings : register(b0) {float4 s[6];};", found["overlay"])

    def test_spaces(self):
        crt = shaders.fragment_text(shaders.sources()["crt"])
        for n in range(7):
            self.assertIn(f"register(t{n},space2)", crt)
        self.assertIn("register(s0,space2)", crt)
        self.assertIn("register(b0,space3)", crt)
        self.assertNotRegex(crt, r"register\([tsb]\d\)")
        with self.assertRaises(SystemExit):
            shaders.fragment_text("Texture2D a:register(t0);Texture2D b:register(t0);")

    def test_variants(self):
        names = [v.name for v in shaders.variants()]
        self.assertEqual(len(names), len(set(names)))
        frag = [v for v in shaders.variants() if v.source == "crt" and v.stage == "fragment"]
        self.assertEqual(len(frag), 5 * 4 * 2)                    # CRT modes x samplers x ARCADE (SDR; 2 is HDR's)
        self.assertIn("crt-m4-s3-a1.fragment", names)
        self.assertEqual({v.name for v in shaders.variants() if v.stage == "vertex"}, {"crt.vertex"})
        self.assertIn("bezel.fragment", names)
        self.assertIn("overlay.fragment", names)
        v = next(v for v in frag if v.name == "crt-m2-s1-a0.fragment")
        self.assertEqual(v.defines, {"MK5_CRT_MODE": 2, "MK5_SAMPLE_MODE": 1, "MK5_ARCADE": 0})

    def test_metal_bindings(self):
        msl = ("fragment main0_out ps(constant Settings& _1 [[buffer(0)]], texture2d<float> image [[texture(0)]], "
               "texture2d<uint> writers [[texture(3)]], sampler imageSampler [[sampler(0)]])\n")
        self.assertEqual(shaders.metal_bindings(msl, "fragment", "ps", textures=7), "ps")
        with self.assertRaises(SystemExit):
            shaders.metal_bindings(msl.replace("texture(3)", "texture(7)"), "fragment", "ps", textures=7)
        with self.assertRaises(SystemExit):
            shaders.metal_bindings(msl.replace("buffer(0)", "buffer(1)"), "fragment", "ps", textures=7)
        with self.assertRaises(SystemExit):
            shaders.metal_bindings(msl.replace(" ps(", " main0("), "fragment", "ps", textures=7)


@unittest.skipUnless(shutil.which("glslangValidator") and shutil.which("spirv-cross"), "glslang and SPIRV-Cross not on PATH")
class Build(unittest.TestCase):
    def test_every_variant_builds_to_msl(self):
        with tempfile.TemporaryDirectory() as out:
            manifest = shaders.build("glslang", shutil.which("glslangValidator"), shutil.which("spirv-cross"), Path(out))
            self.assertEqual(len(manifest["shaders"]), len(shaders.variants()))
            for row in manifest["shaders"].values():
                self.assertTrue((Path(out) / row["msl"]).is_file())
                self.assertTrue((Path(out) / row["spirv"]).read_bytes()[:4] == b"\x03\x02\x23\x07")


if __name__ == "__main__":
    unittest.main()
