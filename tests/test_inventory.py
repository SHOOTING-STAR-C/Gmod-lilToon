"""Verify the checked-in baseline without requiring an installed Unity package."""

import csv
import unittest
from collections import Counter

from tools.lib.contract import parameters
from tools.lib.paths import ROOT


class InventoryTests(unittest.TestCase):
    def test_property_inventory(self):
        path = ROOT / "docs/liltoon-2.4.1.csv"
        with path.open(encoding="utf-8-sig", newline="") as stream:
            rows = list(csv.DictReader(stream))
        self.assertEqual(len(rows), 603)
        self.assertEqual(len({row["Unity 属性"] for row in rows}), len(rows))
        self.assertEqual(
            Counter(row["入口状态"] for row in rows),
            {"同名待验": 219, "部分映射": 42, "无直接映射": 208, "状态待查": 91, "工具核对": 43},
        )
        self.assertEqual(sum("|" in r["变体差异及范围"] for r in rows), 30)
        self.assertEqual(sum(r["Unity 类型"] in {"2D", "Cube"} for r in rows), 62)
        native = {p.name: p for p in parameters()}
        for row in rows:
            key = row["Unity 属性"][1:].upper()
            with self.subTest(key=key):
                self.assertEqual(key in native, row["入口状态"] == "同名待验")
                if key in native:
                    self.assertEqual(row["VMT 候选"], "$" + key.lower())
                    self.assertEqual(row["VMT 类型"], native[key].kind)
                    self.assertEqual(row["VMT 默认"], native[key].default)
