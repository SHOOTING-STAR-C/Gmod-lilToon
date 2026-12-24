"""Portable tests for append-only SDK parameters and SM3 layout generation."""

import hashlib
import unittest

from tools.lib import compact
from tools.lib.contract import (
    COMPACT_START,
    JOINT_START,
    OUTLINE_EXT,
    STYLE_PROGRAMS,
    STYLE_START,
    STYLES,
    parameters,
    style_samplers,
    surface_options,
)
from tools.lib.registration import BUILTINS, KINDS, validate_release
from tools.pack_outline import pack
from tools.probe_capacity import expanded


class CapacityTests(unittest.TestCase):
    def test_cutout_fallback_slots(self):
        # StudioRender queries these by name in the alpha-tested depth pass.
        self.assertEqual(BUILTINS[6:9], ["BASETEXTURE", "FRAME", "BASETEXTURETRANSFORM"])
        self.assertEqual(BUILTINS[10], "FALLBACKMATERIAL")
        self.assertEqual(BUILTINS[9], "OUTLINEWIDTHMASK")
        self.assertIn("ALPHATESTREFERENCE", {p.name for p in parameters()})

    def test_outline(self):
        self.assertEqual(pack({"_OutlineZBias": -0.25}), "-0.25")
        self.assertEqual(
            pack({"_OutlineTex_ST": [2, 1, 0, 0], "_OutlineLitApplyTex": 1}),
            "0|v1|uv=2,1,0,0|light=10,-8,1",
        )
        for bad in (
            {"_OutlineLitColor": [0, 0, 1, 2]},
            {"_OutlineTexHSVG": [0, 1, 1, 0]},
            {"unknown": 2},
            {"_OutlineZBias": float("inf")},
        ):
            with self.assertRaises(ValueError):
                pack(bad)

    def test_public_prefix(self):
        entries = parameters()
        # Freeze names, order and types only. New declarations can follow the prefix.
        prefix = "\n".join(p.name + " " + p.kind for p in entries[:242])
        self.assertEqual(
            hashlib.sha256(prefix.encode()).hexdigest(),
            "687a80a2b3cbc10fe84d55692fadcd8d51e65e1fbdfee9e739216a7196bed003",
        )
        self.assertFalse(set(BUILTINS) & {p.name.upper() for p in entries})
        self.assertTrue({p.kind for p in entries} <= KINDS.keys())

    def test_expanded_tables(self):
        original = parameters()
        self.assertEqual(validate_release(original), 255)
        with self.assertRaises(ValueError):
            validate_release(parameters(expanded(256)))
        for i in range(JOINT_START, OUTLINE_EXT):
            opts = surface_options(i)
            self.assertEqual(style_samplers(opts)[9], "SLOT_SINGLE")
            with self.assertRaises(ValueError):
                style_samplers(dict(opts, GLITTER=1))
        start = len(BUILTINS) + len(original)
        for total in (start + 1, max(512, start + 2), max(1024, start + 3)):
            extended = parameters(expanded(total))
            self.assertEqual(extended[: len(original)], original)
            self.assertEqual(len(extended) + len(BUILTINS), total)
            self.assertEqual(extended[-1].name, f"PROBE{total - 1}")
        with self.assertRaises(ValueError):
            expanded(start)
        with self.assertRaises(ValueError):
            parameters(
                expanded(start + 1)
                + 'SHADER_PARAM(bumpmap, SHADER_PARAM_TYPE_FLOAT, "1", "duplicate")'
            )

    def test_borrowing(self):
        for i, (profile, glitter) in enumerate(STYLE_PROGRAMS):
            slots = STYLES[profile][-1]
            opts = surface_options(STYLE_START + i)
            if 9 in slots:
                self.assertFalse(glitter)
                self.assertNotIn((profile, 1), STYLE_PROGRAMS)
                with self.assertRaises(ValueError):
                    style_samplers(dict(opts, GLITTER=1))
            else:
                self.assertIn((profile, 1), STYLE_PROGRAMS)

    def test_compact(self):
        self.assertEqual(len(set(compact.PROFILES)), len(compact.PROFILES))
        self.assertEqual(JOINT_START - COMPACT_START, 2 * len(compact.PROFILES))
        for index in range(COMPACT_START, JOINT_START):
            opts = surface_options(index)
            reserved = style_samplers(opts)
            self.assertEqual(set(reserved), set(range(16)) - (set() if opts["GLITTER"] else {9}))
            self.assertEqual(opts["GLITTER"], (index - COMPACT_START) % 2)
            self.assertEqual("SLOT_NORMAL2" in opts, "SLOT_WEIGHT" in opts)
            self.assertEqual("SLOT_ADJUST" in opts, "SLOT_RAMP" in opts)
