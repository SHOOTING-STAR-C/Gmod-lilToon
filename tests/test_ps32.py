"""Verify both logical→physical row routing and immutable DX9 instructions."""
import unittest
from tools.lib.ps32 import ALLOWED, AMBIENT, SLOTS, inspect, link
from tools.lib.paths import BUILD, PAYLOAD
from tools.lib.vcs import unpack
import re
import struct
from tools.lib.builtin import OUTLINES
from tools.lib.ps32 import live_rows, specialize


class RegisterTests(unittest.TestCase):
    def test_sdk_reserved(self):
        self.assertEqual(ALLOWED, set(range(32)) - {12, 29, 30, 31})
        self.assertEqual(len(AMBIENT), 6)
        self.assertEqual(len(SLOTS), 22)

    @unittest.skipUnless((BUILD / "flashlight_live.inc").is_file(), "Run build.py first")
    def test_flashlight_registers(self):
        path = PAYLOAD / "garrysmod/shaders/fxc/lilsrc_flashlight_ps30.vcs"
        programs = unpack(path.read_bytes(), count=2, token=0xFFFF0300)
        self.assertNotEqual(programs[0], programs[1])
        for slot, folder in enumerate((BUILD, BUILD / "v1_1_6")):
            live = list(map(int, (folder / "flashlight_live.inc").read_text().split(",")))
            expected = [57, 58, 59, 60, 64, 72, *range(74, 80), 87, 112, 125, 128, 129, 143, 144, 145]
            if slot == 0:
                expected.insert(expected.index(125), 118)
            self.assertEqual(live, expected)
            self.assertEqual(inspect(programs[slot])[0], set(range(6)) | set(SLOTS[:len(live)]))

    def test_reject_overflow(self):
        with self.assertRaises(ValueError):
            link((set(range(32, 55)), {}, []), list(range(32, 55)), {})
        with self.assertRaises(ValueError):
            link(({86, 87}, {}, []), [86], {})

    @unittest.skipUnless((BUILD / "templates.bin").is_file(), "Run build.py first")
    def test_linked_programs(self):
        source = unpack((BUILD / "reference_ps30.vcs").read_bytes())
        shared = unpack((PAYLOAD / "garrysmod/shaders/fxc/lilsrc_surface_ps30.vcs").read_bytes())
        self.assertLess(len(shared), 32)
        for slot, logical in enumerate((0, *OUTLINES)):
            self.assertEqual(shared[slot], specialize(logical, inspect(source[logical])))
        old = unpack((BUILD / "v1_1_6/reference_ps30.vcs").read_bytes())
        for slot, logical in enumerate(OUTLINES, 1):
            self.assertEqual(shared[slot + 4], specialize(logical, inspect(old[logical])))
            self.assertNotEqual(shared[slot], shared[slot + 4])
        header = (BUILD / "addon_live.inc").read_text()
        layouts = re.findall(r"^\{(\d+),\{([,\d]*)\}\},$", header, re.M)
        self.assertEqual(len(layouts), len(source))
        library = (BUILD / "templates.bin").read_bytes()
        self.assertEqual(struct.unpack_from("<I", library, 12)[0], len(source))
        pos = 16
        for program, original in source.items():
            required, literals, ops = inspect(original)
            count, data = layouts[program]
            live = [int(x) for x in data.split(",") if x]
            self.assertEqual(len(live), int(count))
            self.assertEqual(live, live_rows(program, required))
            self.assertLessEqual(len(live), 22)
            size, patches = struct.unpack_from("<II", library, pos)
            pos += 8
            records = list(struct.iter_unpack("<II", library[pos:pos + 8 * patches]))
            pos += 8 * patches
            code = bytearray(library[pos:pos + size])
            pos += size
            constants = {}
            for row, offset in records:
                constants[row] = (row, row + 1, row + 2, row + 3)
                struct.pack_into("<4I", code, offset, *constants[row])
            self.assertEqual(code, link((required, literals, ops), live, constants))
            physical, defs, linked = inspect(code)
            self.assertTrue(physical <= ALLOWED)
            self.assertEqual(required - set(AMBIENT) - set(live), set(constants))
            self.assertFalse(set(live) & set(constants))
            self.assertEqual(len(ops), len(linked))
            routing = dict(zip(AMBIENT, range(6)))
            routing.update(zip(live, SLOTS))
            values = {**literals, **constants}
            for (before, positions), (after, mapped) in zip(ops, linked):
                if before == after and not positions:
                    continue
                self.assertEqual(positions, mapped)
                expected = list(before)
                for operand in positions:
                    old, new = before[operand] & 2047, after[operand] & 2047
                    if old in values:
                        self.assertEqual(defs[new], values[old])
                    else:
                        self.assertEqual(routing[old], new)
                    expected[operand] = (before[operand] & ~2047) | new
                self.assertEqual(tuple(expected), after)
        self.assertEqual(pos, len(library))
