"""Checks of tools/launcher/shaders.py that need no DXC: extraction, the per-stage spaces and the SPIR-V scan."""
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import shaders  # noqa: E402


class Shaders(unittest.TestCase):
    def test_stage_texts(self):
        hlsl = shaders.extract(shaders.SOURCE.read_text(encoding="utf-8"))
        vertex, fragment = shaders.stage_text(hlsl, "vertex"), shaders.stage_text(hlsl, "fragment")
        self.assertIn("register(b0,space1)", vertex)
        self.assertIn("register(t0)", vertex)
        for spaced in ("register(t0,space2)", "register(s0,space2)", "register(b0,space3)"):
            self.assertIn(spaced, fragment)
        self.assertEqual(len(vertex), len(hlsl) + len(",space1"))

    def test_rewrite_must_match_once(self):
        with self.assertRaises(SystemExit):
            shaders.stage_text("cbuffer A:register(b0){};cbuffer B:register(b0){};", "vertex")
        with self.assertRaises(SystemExit):
            shaders.extract('shader=R"(a)";shader=R"(b)";')

    def test_descriptor_sets(self):
        header = [0x07230203, 0x10000, 0, 10, 0]
        decorate = lambda target, set_: [(4 << 16) | 71, target, 34, set_]
        binding = [(4 << 16) | 71, 1, 33, 0]   # Binding 0: not a set
        words = header + decorate(1, 2) + binding + decorate(2, 3)
        self.assertEqual(shaders.descriptor_sets(struct.pack(f"<{len(words)}I", *words)), {2, 3})

    def test_metal_entry(self):
        msl = "fragment main0_out ps(main0_in in [[stage_in]], constant Draw& _1 [[buffer(0)]], " \
              "texture2d<float> image [[texture(0)]], sampler imageSampler [[sampler(0)]])\n"
        self.assertEqual(shaders.metal_entry(msl, "fragment"), "ps")
        with self.assertRaises(SystemExit):
            shaders.metal_entry(msl.replace("texture(0)", "texture(1)"), "fragment")


if __name__ == "__main__":
    unittest.main()
