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

    def test_scalefx_and_smaa_come_from_their_headers(self):
        found = shaders.sources()
        for n in range(5):
            self.assertIn(f"float4 ps{n}(V pixel):SV_Target", found["scalefx"])
        smaa = found["smaa"]
        self.assertTrue(smaa.lstrip().startswith("cbuffer Settings : register(b0) { float4 metrics; }"))
        self.assertIn("float2 SMAAColorEdgeDetectionPS(", smaa)         # the upstream HLSL, joined at its #include
        self.assertIn("SamplerState PointSampler : register(s1);", smaa)
        self.assertTrue(smaa.rstrip().endswith("return SMAANeighborhoodBlendingPS(v.uv, v.offsets[0], input0, input1);\n}"))
        self.assertNotIn('SMAA"', smaa)

    def test_raw_literals_are_joined_as_the_compiler_joins_them(self):
        text = 'x=R"A(one)A"  // between\n R"B(two)B" MACRO R"(three)";'
        self.assertEqual(shaders.joined(text, "x=", {"MACRO": "-"}), "onetwo-three")
        with self.assertRaises(SystemExit):
            shaders.joined(text, "x=", {})                            # an unknown name between the pieces

    def test_the_painted_stages_are_the_windows_texts(self):
        found = shaders.stage_sources()
        self.assertEqual(list(found), ["stage", "plate-1", "plate-2", "stage-3", "plate-4", "stage-5", "plate-6", "plate-7", *(f"stage-{n}" for n in range(10, 20))])   # MK1's, five from a picture, and MK2's
        for name, scene in (("plate-1", "// THE COURTYARD"), ("stage-3", "// THE PIT:"), ("stage-5", "// MK2's LAIR"), ("plate-6", "// WARRIOR SHRINE"), ("plate-7", "// TEST YOUR MIGHT")):   # kStage's order
            self.assertIn(scene, found[name])
        for name, text in found.items():
            self.assertIn("Prep Masks(", text)                    # kPrep, joined as the C++ joins it
            self.assertEqual(text.count("float4 Post("), name != "stage")
            self.assertIn("register(t9,space2)", shaders.stage_text(text, "fragment"))
        entries = {v.name: (v.entry, v.textures) for v in shaders.variants()}
        for name in ("select", "select2"):                            # the select screens': kHead, then all their raw literals
            select = shaders.sources()[name]
            self.assertIn("register(t0,space2)", shaders.stage_text(select, "fragment"))
            for entry in ("Scene", "Bake", "Floor", "Text", "Post"):
                self.assertEqual(select.count(f"{'Baked' if entry == 'Bake' else 'float4'} {entry}("), 1)
                self.assertEqual(entries[f"{name}-{entry.lower()}.fragment"], (entry, 10))
        self.assertNotIn("register(t10", found["stage-3"])
        for name in ("plate-1", "plate-2", "plate-4"):                # the picture is the eleventh texture, theirs alone
            self.assertIn("register(t10,space2)", shaders.stage_text(found[name], "fragment"))
            self.assertEqual([entries[f"{name}-{entry}.fragment"][1] for entry in ("scene", "floor", "post")], [11] * 3)
        self.assertEqual((entries["stage-masks.fragment"], entries["stage-5-post.fragment"]), (("Masks", 10), ("Post", 10)))

    def test_edr_is_the_hdr_pass_with_the_macos_output(self):
        edr = shaders.sources()["edr"]
        self.assertIn("float3 edr(float3 nits){return mul(bt709,nits);}", edr)
        self.assertEqual(edr.count("return float4(edr("), 2)
        self.assertNotIn("return float4(pq(", edr)
        self.assertIn("float3 nits=mul(bt2020,c)*paper*", edr)          # the ARCADE pass, unchanged
        self.assertNotIn("MK5_OKLAB_HLSL", edr)
        m = [float(v) for v in shaders.BT709.split(",")]                 # the inverse of mk5_hdr.hpp's bt2020
        b = [[.6274040, .3292820, .0433136], [.0690970, .9195400, .0113612], [.0163916, .0880132, .8955950]]
        for r in range(3):
            for c in range(3):
                self.assertAlmostEqual(sum(m[3 * r + k] * b[k][c] for k in range(3)), float(r == c), places=6)
        with self.assertRaises(SystemExit):
            shaders.edr("float4 ps(){return 1;}")

    def test_bezel_and_overlay_come_from_the_window(self):
        found = shaders.sources()
        self.assertIn("Texture2D artwork : register(t0);", found["bezel"])
        self.assertIn("cbuffer Settings : register(b0) {float4 s[6];};", found["overlay"])

    def test_spaces(self):
        crt = shaders.stage_text(shaders.sources()["crt"], "fragment")
        for n in range(8):
            self.assertIn(f"register(t{n},space2)", crt)
        self.assertIn("register(s0,space2)", crt)
        self.assertIn("register(b0,space3)", crt)
        self.assertNotRegex(crt, r"register\([tsb]\d\)")
        with self.assertRaises(SystemExit):
            shaders.stage_text("Texture2D a:register(t0);Texture2D b:register(t0);", "fragment")
        vertex = shaders.stage_text(shaders.sources()["smaa"], "vertex")   # SMAA's vertex shaders read the metrics
        self.assertIn("register(b0,space1)", vertex)
        self.assertIn("register(t0,space0)", vertex)

    def test_variants(self):
        names = [v.name for v in shaders.variants()]
        self.assertEqual(len(names), len(set(names)))
        frag = [v for v in shaders.variants() if v.source == "crt" and v.stage == "fragment" and v.entry == "ps"]
        self.assertEqual(len(frag), 5 * 4 * 3)                    # CRT modes x samplers x ARCADE (off, SDR, HDR)
        self.assertIn("crt-m4-s3-a2.fragment", names)
        self.assertEqual({v.name for v in shaders.variants() if v.stage == "vertex"},
                         {"crt.vertex", "stage.vertex", "scalefx.vertex", "smaa-edge.vertex", "smaa-weights.vertex", "smaa-blend.vertex"})
        for name in ("bezel.fragment", "overlay.fragment", "prefilter.fragment", "smaa-edge.fragment",
                     "smaa-weights.fragment", "smaa-blend.fragment", "edr-a0.fragment", "edr-a2.fragment", *(f"scalefx-{n}.fragment" for n in range(5))):
            self.assertIn(name, names)
        entries = {v.name: (v.entry, v.textures) for v in shaders.variants()}
        self.assertEqual(entries["prefilter.fragment"], ("psPrefilter", 7))
        self.assertEqual(entries["scalefx-4.fragment"], ("ps4", 5))
        self.assertEqual(entries["smaa-weights.fragment"], ("weightsPS", 3))
        self.assertEqual(entries["smaa-edge.vertex"], ("edgeVS", 0))
        self.assertEqual((entries["edr-a0.fragment"], entries["edr-a2.fragment"]), (("ps", 1), ("ps", 3)))
        v = next(v for v in frag if v.name == "crt-m2-s1-a0.fragment")
        self.assertEqual(v.defines, {"MK5_CRT_MODE": 2, "MK5_SAMPLE_MODE": 1, "MK5_ARCADE": 0, "MK5_STAGE": 1})
        self.assertEqual(v.textures, 8)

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


class Commands(unittest.TestCase):
    def test_dxc_speaks_the_hlsl_of_fxc(self):
        # Windows compiles these texts with D3DCompile (FXC); ScaleFX's && and || on bool4 are an error in HLSL 2021
        for variant in shaders.variants():
            command = shaders.compile_command("dxc", "dxc", variant, Path("a.hlsl"), Path("a.spv"))
            self.assertEqual(command[command.index("-HV") + 1], "2018", variant.name)
        self.assertNotIn("-HV", shaders.compile_command("glslang", "glslang", shaders.variants()[0], Path("a"), Path("b")))

    def test_failure_report_puts_the_errors_first(self):
        noise = "x.hlsl:1:1: warning: '&&' within '||'\n   a && b || c\n" * 400
        output = noise + "x.hlsl:154:20: error: operands must be scalar\n   bool4 jx = jDx > 0 && y;\n" + noise
        report = shaders.failure_report(output)
        self.assertTrue(report.startswith("x.hlsl:154:20: error"), report[:80])
        self.assertIn("bool4 jx", report)
        self.assertNotIn("warning", report)
        self.assertEqual(shaders.failure_report("short"), "short")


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
