import io
import re
import unittest

from PIL import Image

from tools.lib import compact
from tools.lib.contract import (
    MULTI_START,
    P1_OFFSET,
    P1_START,
    PS_BANK,
    PS_COUNT,
    layer_index,
    surface_options,
)
from tools.lib.packed import GROUPS, pack, unpack
from tools.lib.paths import MATERIALS
from tools.pack_params import unique, with_dither


class PackedTests(unittest.TestCase):
    def test_all_fields(self):
        data = {}
        for group in GROUPS.values():
            data[group.scalar] = group.default
            for keys, kinds, values in group.fields.values():
                if len(keys) == len(kinds):
                    data.update(zip(keys, values))
                else:
                    data[keys[0]] = values[: len(kinds)]
        encoded = pack(data)
        self.assertEqual(len(encoded), 7)
        self.assertEqual(unpack(encoded), data)
        self.assertEqual(pack(unpack(encoded)), encoded)
        self.assertEqual(pack({}), {})
        self.assertEqual(pack({"_ShadowStrength": 0}), {"$shadowstrength": "0"})
        self.assertEqual(
            pack({"_LightMinLimit": 0.2, "_ShadowBlur": 0, "_AnisotropyShift": -0.5}),
            {
                "$asunlit": "0|v2|minimum=0.2",
                "$shadowstrength": "1|v2|blur=0",
                "$anisotropyscale": "1|v2|shift=-0.5",
            },
        )
        self.assertEqual(unpack({"$outlinezbias": "0|v1|light=10,-8,1"})["_OutlineLitApplyTex"], 1)

    def test_lighting(self):
        fields = GROUPS["$asunlit"].fields
        for key, expected in (("minimum", 0.05), ("maximum", 1), ("vertex", 0), ("lift", 0)):
            self.assertEqual(fields[key][2][0], expected)
        self.assertEqual(pack({"_VertexLightStrength": 0.75}), {"$asunlit": "0|v2|vertex=0.75"})

    def test_invalid(self):
        for obj in (
            {"_AsUnlit": "1"},
            {"_VertexLightStrength": 1.1},
            {"ShadowTint": [1, 1]},
            {"KeyLightTint": [-1, 1, 1]},
            {"_LightMaxLimit": 0.1, "_LightMinLimit": 0.4},
            {"_ShadowBlur": 1.1},
            {"_AnisotropyShift": 1e-80},
            {"_OutlineLitColor": [1, 1, 1, float("nan")]},
            {"_ShadowStrength": float("inf")},
            {"unknown": 1},
        ):
            with self.subTest(obj=obj), self.assertRaises(ValueError):
                pack(obj)
        for text in (
            "0|v2",
            "0|v2|",
            "0|v2|mono=1|mono=1",
            "0|v2|bad=1",
            "0|v2|maximum=0|minimum=1",
            "0|v1|lift=0",
            "0|v2|tint=1,0",
            "0|v2|mono=2",
            "0|v2|mono=nan",
            "0|v2|lift=1e-999",
            "0|v2|mono=" + "0" * 512,
        ):
            with self.subTest(text=text), self.assertRaises(ValueError):
                unpack({"$asunlit": text})
        with self.assertRaises(ValueError):
            unique([("x", 1), ("x", 2)])

    def test_demo(self):
        for demo in ("multi_demo.vmt", "coverage_demo.vmt", "prepass_demo.vmt"):
            vmt = (MATERIALS / demo).read_text()
            params = dict(re.findall(r'"(\$\w+)"\s+"([^"]+)"', vmt))
            carriers = {key: params[key] for key in GROUPS if key in params}
            self.assertEqual(pack(unpack(carriers)), carriers)

    def test_routes(self):
        self.assertEqual(P1_START - MULTI_START, 2 * (6 + len(compact.PROFILES)))
        for i in range(MULTI_START, P1_START):
            plan, glitter = divmod(i - MULTI_START, 2)
            opts = surface_options(i)
            self.assertEqual(opts["MULTI_STYLE"], 1)
            base = (
                surface_options(layer_index(plan + 1, glitter, True))
                if plan < 6
                else compact.options(2 * (plan - 6) + glitter)
            )
            for key, value in base.items():
                if key != "STYLE":
                    self.assertEqual(opts[key], value)

    def test_coverage(self):
        self.assertEqual(P1_START, 511)
        self.assertEqual(PS_COUNT - P1_START, P1_START - PS_BANK)
        for i in range(P1_START, PS_COUNT):
            self.assertEqual(surface_options(i), dict(surface_options(i - P1_OFFSET), SURFACE_P1=1))
        for bad in (
            {"_PreOutType": 3},
            {"_Cull": 0.5},
            {"_ColorMask": 3},
            {"_DstBlendAlpha": 9},
            {"_DstBlend": 9},
            {"_PreDstBlend": 9},
            {"_ZTest": -1},
            {"DitherRow0": [1, 2, 3, 256]},
        ):
            with self.assertRaises(ValueError):
                pack(bad)
        self.assertEqual(
            pack({"_Cull": 0, "_ShiftBackfaceUV": 1, "_PreColor": [1, 0, 1, 1]}),
            {"$flipnormal": "0|v2|shift=1|cull=0", "$precutoff": "-1|v2|color=1,0,1,1"},
        )

    def test_dither_texture(self):
        source = io.BytesIO()
        Image.frombytes("L", (4, 4), bytes(range(16))).save(source, "PNG")
        obj = with_dither({"_DitherMaxValue": 15}, source)
        data = unpack(pack(obj))
        self.assertEqual(data["DitherRow3"], [12, 13, 14, 15])
        self.assertEqual(data["_UseDither"], 1)
        self.assertEqual(data["_DitherMaxValue"], 15)
        with self.assertRaises(ValueError):
            with_dither(obj, source)
        invalid = io.BytesIO()
        Image.new("L", (8, 4)).save(invalid, "PNG")
        with self.assertRaises(ValueError):
            with_dither({}, invalid)
