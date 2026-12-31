"""Fast source checks. Run from the project root with python -B -m unittest discover -s tests."""

import re
import struct
import unittest
from pathlib import Path
from urllib.parse import unquote

from tools.lib import vcs
from tools.lib.catalog import catalog
from tools.lib.contract import (
    FEATURES,
    LAYER_START,
    OUTLINE_EXT,
    P1_START,
    PS_BANK,
    PS_COUNT,
    PS_OUTLINE,
    STYLE_START,
    STYLES,
    VS_BANK,
    VS_COUNT,
    VS_OUTLINE,
    layer_index,
    parameters,
    style_samplers,
    surface_index,
    surface_options,
    vertex_options,
)
from tools.lib.paths import MATERIALS, NATIVE, ROOT, SHADERS


class ShaderContractTests(unittest.TestCase):
    def test_program_selection(self):
        for i in range(LAYER_START):
            defines = surface_options(i)
            self.assertEqual(
                i,
                surface_index(
                    *(defines[k] for k in FEATURES), defines["SHARED_METAL"], defines["MAIN_DETAIL"]
                ),
            )
        with self.assertRaises(ValueError):
            surface_index(0, 0, 0, 0, 0, 0, 1)

    def test_surface_banks(self):
        self.assertEqual((VS_BANK, PS_BANK), (4, 96))
        self.assertEqual((VS_COUNT, PS_COUNT), (24, 926))
        for index in range(8):
            self.assertEqual(vertex_options(16+index), dict(vertex_options(index), PIXEL_FILL=1))
        for getter, size in ((vertex_options, VS_BANK), (surface_options, PS_BANK)):
            for i in range(size):
                self.assertEqual(getter(i)["MAIN_DETAIL"], 0)
                self.assertEqual(getter(i + size), dict(getter(i), MAIN_DETAIL=1))
            for invalid in (-1, VS_COUNT if getter == vertex_options else PS_COUNT):
                with self.assertRaises(ValueError):
                    getter(invalid)
        native = (NATIVE / "lil_model.cpp").read_text(encoding="utf8")
        self.assertIn(f"{VS_BANK} * extended", native)
        selection = (NATIVE / "layout/select.inc").read_text(encoding="utf8")
        self.assertIn(f"{PS_BANK} * extended", selection)

    def test_layer_programs(self):
        layout_header = (NATIVE / "layout/layer_layout.h").read_text(encoding="utf8")
        self.assertRegex(layout_header, rf"FirstProgram\s*=\s*{LAYER_START};")
        self.assertEqual(LAYER_START, PS_BANK * 2)
        for index in range(LAYER_START, PS_OUTLINE):
            opt = surface_options(index)
            layout = opt["LAYER_LAYOUT"]
            self.assertEqual(layer_index(layout, opt["GLITTER"], opt["EDGES"]), index)
            self.assertEqual(opt["MATCAP"], opt["CAP2"])
            self.assertEqual(opt["MATCAP"], int(layout in (2, 4, 5)))
            self.assertEqual(opt["REFLECTION"], int(layout in (3, 4, 6)))
            self.assertTrue(opt["MAIN_DETAIL"] and opt["BUMP"])
        for invalid in (0, 7):
            with self.assertRaises(ValueError):
                layer_index(invalid, 0, 0)
        layers = (SHADERS / "include/layers.hlsl").read_text(encoding="utf8")
        self.assertEqual(
            [int(v) for v in re.findall(r"register\(c(\d+)\)", layers)], list(range(32, 57))
        )

    def test_style_layouts(self):
        hdr = (NATIVE / "layout/style_layout.h").read_text(encoding="utf8")
        for name, value in (
            ("OutlineVS", VS_OUTLINE),
            ("OutlinePS", PS_OUTLINE),
            ("FirstPS", STYLE_START),
        ):
            self.assertRegex(hdr, rf"{name}\s*=\s*{value}\b")
        self.assertEqual(surface_options(PS_OUTLINE), {"OUTLINE": 1})
        for i in range(VS_OUTLINE + VS_BANK, VS_OUTLINE + 2 * VS_BANK):
            self.assertEqual(vertex_options(i), dict(vertex_options(i - VS_BANK), OUTLINE_WIDTH_MASK=1))
        for i in range(VS_OUTLINE, VS_OUTLINE + VS_BANK):
            self.assertEqual(
                vertex_options(i), dict(vertex_options(i - VS_OUTLINE), OUTLINE=1, MAIN_DETAIL=1)
            )
        self.assertEqual(len(set(STYLES)), len(STYLES))
        for i in range(STYLE_START, P1_START):
            if i == OUTLINE_EXT:
                continue
            opts = surface_options(i)
            slots = style_samplers(opts)
            self.assertLessEqual(len(slots), 16)
            self.assertTrue(set(slots) <= set(range(16)))
        with self.assertRaises(ValueError):
            style_samplers(dict(surface_options(STYLE_START), SLOT_FLOW="s0"))

    def test_vcs_block_boundary(self):
        programs = [bytes(65528), bytes(65528)]
        data = vcs.pack(programs, b"boundary")
        self.assertEqual(struct.unpack_from("<I", data, 48)[0], 0x80010000)
        self.assertEqual(vcs.unpack(data), dict(enumerate(programs)))
        with self.assertRaises(ValueError):
            vcs.pack([bytes(131064)], b"oversize")

    def test_multiblock_vcs(self):
        token = 0xFFFF0300
        programs = [struct.pack("<I", token) + bytes([n]) * 65536 for n in range(3)]
        data = vcs.pack(programs, b"fixture")
        self.assertEqual(vcs.unpack(data, count=3, token=token), dict(enumerate(programs)))
        for bad in (data[:-1], data + b"extra", bytes(4) + data[4:]):
            with self.assertRaises((ValueError, struct.error)):
                vcs.unpack(bad)
        with self.assertRaises(ValueError):
            vcs.unpack(data, token=0xFFFE0300)

    def test_demo_uses_known_parameters(self):
        builtins = {"MODEL", "BASETEXTURE", "COLOR", "ALPHATEST", "NOCULL", "TRANSLUCENT"}
        names = {p.name for p in parameters()}
        self.assertFalse(builtins & names)
        for path in MATERIALS.glob("*.vmt"):
            with self.subTest(material=path.name):
                demo = path.read_text(encoding="utf8")
                self.assertTrue(demo.startswith('"Gmod-lilToon"'))
                used = set(re.findall(r'"\$(\w+)"', demo.upper()))
                self.assertEqual(used - names - builtins, set())

    def test_public_name(self):
        source = (NATIVE / "lil_model.cpp").read_text(encoding="utf8")
        self.assertEqual(source.count("__BEGIN_SHADER_INTERNAL(LilShaderBase, GmodLilToon,"), 1)
        self.assertIn('s_Name = "Gmod-lilToon"', source)
        self.assertIn('"Gmod-lilToon"', (MATERIALS / "demo.vmt").read_text(encoding="utf8"))

    def test_source_pixel_registers_are_reserved(self):
        for file in SHADERS.rglob("*.hlsl"):
            if file.name.endswith("_vs30.hlsl"):
                continue
            for reg in re.findall(r"register\(\s*c(\d+)\s*\)", file.read_text(encoding="utf8")):
                self.assertIn(int(reg), range(32, 224), file.name)
        for file in NATIVE.rglob("*"):
            if file.suffix not in (".cpp", ".inc", ".h"):
                continue
            text = file.read_text(encoding="utf8")
            for reg in re.findall(r"SetPixelShaderStateAmbientLightCube\(\s*(\d+)", text):
                self.assertEqual(int(reg), 0, file.name)
            for reg in re.findall(r"pShaderAPI->SetPixelShaderConstant\(\s*(\d+)", text):
                self.fail(f"Bypassed PS32 staging in {file.name} at c{reg}")
        block = (NATIVE / "engine/pixel_block.h").read_text()
        self.assertIn("count <= 22", block)
        self.assertIn("api->SetPixelShaderConstant(6,", block)
        self.assertIn("api->SetPixelShaderConstant(13,", block)

    def test_shader_names_and_bindings(self):
        source = (NATIVE / "lil_model.cpp").read_text(encoding="utf8")
        self.assertIn('#include "material/parameters.inc"', source)
        shadow = (NATIVE / "passes/surface_shadow.inc").read_text(encoding="utf8")
        outline = (NATIVE / "passes/outline_pass.inc").read_text(encoding="utf8")
        for stage in ("model_vs30", "surface_ps30"):
            self.assertTrue((SHADERS / (stage + ".hlsl")).is_file())
            owner = shadow if stage == "model_vs30" else outline
            self.assertIn('"lilsrc_' + stage + '"', owner)
        self.assertIn("SetPixelShader(binding.shader(), 0)", shadow)
        self.assertNotIn('"lilsrc_surface_ps30"', source + shadow)
        pixel = (SHADERS / "surface_ps30.hlsl").read_text(encoding="utf8")
        samplers = [int(i) for i in re.findall(r"register\(s(\d+)\)", pixel)]
        self.assertEqual(sorted(samplers), list(range(11)))
        extended = (SHADERS / "include/main_surface.hlsl").read_text(encoding="utf8")
        slots = [int(i) for i in re.findall(r"register\(s(\d+)\)", extended)]
        self.assertEqual(sorted(slots), list(range(11, 16)))
        constants = [int(i) for i in re.findall(r"register\(c(\d+)\)", extended)]
        self.assertEqual(constants, list(range(128, 132)) + list(range(74, 80)))
        coverage = (SHADERS / "include/coverage.hlsl").read_text()
        self.assertEqual(
            [int(i) for i in re.findall(r"register\(c(\d+)\)", coverage)],
            list(range(143, 148)) + list(range(57, 61)),
        )
        self.assertNotIn("sampler2D", coverage)
        bindings = (NATIVE / "passes/surface_textures.inc").read_text(encoding="utf8")
        for slot in slots:
            self.assertIn(f"SHADER_SAMPLER{slot},", bindings)
        # Check the register assignments shared by the author tool and the runtime.
        source = (NATIVE / "material/surface_constants.inc").read_text(encoding="utf8")
        regs = {int(n) for n in re.findall(r"vector\((\d+),\s*\w+\)", source)}
        regs.update(
            int(n) for n in re.findall(r"set\((\d+),\s*(?:f\(\w+\),\s*){3}f\(\w+\)\)", source)
        )
        self.assertEqual(regs, {67, 72, 76, 78, *range(91, 119), 121, 123, 124, 126, 127})


class DocumentationTests(unittest.TestCase):
    def test_catalog(self):
        self.assertEqual((ROOT / "docs/parameters.md").read_text(encoding="utf8"), catalog())

    def test_links(self):
        for path in (ROOT / "README.md", *(ROOT / "docs").glob("*.md")):
            for target in re.findall(r"\]\(([^)]+)\)", path.read_text(encoding="utf8")):
                if target.startswith(("https://", "http://", "#")):
                    continue
                link = path.parent / Path(unquote(target.split("#")[0]))
                self.assertTrue(link.exists(), f"{path.name}: {target}")


if __name__ == "__main__":
    unittest.main()
