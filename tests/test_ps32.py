"""Verify both logical→physical row routing and immutable DX9 instructions."""
import unittest
from tools.lib.ps32 import ALLOWED, AMBIENT, SLOTS, inspect, link
from tools.lib.paths import BUILD, PAYLOAD
from tools.lib.vcs import unpack
import re


class RegisterTests(unittest.TestCase):
    def test_sdk_reserved(self):
        self.assertEqual(ALLOWED, set(range(32)) - {12, 29, 30, 31})
        self.assertEqual(len(AMBIENT), 6)
        self.assertEqual(len(SLOTS), 22)

    def test_reject_overflow(self):
        with self.assertRaises(ValueError):
            link((set(range(32, 55)), {}, []), list(range(32, 55)), {})
        with self.assertRaises(ValueError):
            link(({86, 87}, {}, []), [86], {})

    @unittest.skipUnless((BUILD / "ps32_plans.inc").is_file(), "Run build.py first")
    def test_linked_programs(self):
        source = unpack((BUILD / "reference_ps30.vcs").read_bytes())
        target = unpack((PAYLOAD / "garrysmod/shaders/fxc/lilsrc_surface_ps30.vcs").read_bytes())
        header = (BUILD / "ps32_plans.inc").read_text()
        offsets = list(map(int, header.split("{", 1)[1].split("}")[0].split(",")))
        plans = re.findall(r"^\{(\d+),(\d+),(\d+),(\d+),\{([,\d]*)\}\},$", header, re.M)
        fixed = re.findall(r"^\{(\d+),\{(0x[0-9a-fxu,]+)\}\},$", header, re.M)
        self.assertEqual(len(offsets), len(source) + 1)
        self.assertEqual(len(plans), len(target))
        visited = set()
        for program, original in source.items():
            required, literals, ops = inspect(original)
            for index in range(offsets[program], offsets[program + 1]):
                slot, start, size, count, data = plans[index]
                slot, start, size, count = map(int, (slot, start, size, count))
                live = [int(x) for x in data.split(",") if x]
                self.assertEqual(len(live), count)
                self.assertLessEqual(count, 22)
                constants = {int(k): tuple(int(x[:-1], 16) for x in v.split(","))
                             for k, v in fixed[start:start + size]}
                physical, defs, linked = inspect(target[slot])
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
                    for pos in positions:
                        old, new = before[pos] & 2047, after[pos] & 2047
                        if old in values:
                            self.assertEqual(defs[new], values[old])
                        else:
                            self.assertEqual(routing[old], new)
                        expected[pos] = (before[pos] & ~2047) | new
                    self.assertEqual(tuple(expected), after)
                visited.add(slot)
        self.assertEqual(visited, set(target))

