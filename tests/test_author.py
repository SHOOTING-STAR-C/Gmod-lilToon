"""Author-kit regression tests. No SDK, model or game is needed after build.py --author."""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

from tools.lib.paths import BUILD
from tools.lib.ps32 import ALLOWED, inspect
from tools.lib.vcs import unpack

EXE = BUILD / "liltoon-vcs.exe"
SOURCE = '''"Gmod-lilToon"
{
    // "$fallbackmaterial" "wrong"
    "$fallbackmaterial" "native/original"
    "$basetexture" "demo/base"
    "$lowlightlift" "0.41"
    "Proxies" { "Test" { "resultVar" "$color" } }
}
'''


@unittest.skipUnless(EXE.is_file(), "build.py --author required")
class AuthorTests(unittest.TestCase):
    def setUp(self):
        area = tempfile.TemporaryDirectory()
        self.addCleanup(area.cleanup)
        self.root = Path(area.name)
        self.materials = self.root / "materials"
        self.inputs = self.materials / "衣服"
        self.inputs.mkdir(parents=True)
        self.native = self.materials / "native/original.vmt"
        self.native.parent.mkdir()
        self.native.write_bytes(b'"VertexLitGeneric" { "$basetexture" "demo/original" }\r\n')
        self.src = self.inputs / "a.vmt"
        self.src.write_text(SOURCE, encoding="utf-8")

    def compile(self, name, *, fail=False, version=None):
        out = self.root / name
        options = ["--shader-version", version] if version is not None else []
        p = subprocess.run([EXE, *options, self.materials, self.inputs.name, out], capture_output=True)
        self.assertEqual(p.returncode != 0, fail, p.stderr)
        return out

    def invoke(self, *args, answer="", fail=False):
        result = subprocess.run([EXE, *args], input=answer, capture_output=True, encoding="utf8")
        self.assertEqual(result.returncode != 0, fail, result.stdout + result.stderr)
        return result.stdout + result.stderr

    def test_quick_source(self):
        text = SOURCE.replace('"Proxies"', '// "$lowlightlift" "0|d1|bad"\n"Proxies"')
        self.src.write_text(text, encoding="utf8")
        self.assertIn("未绑定", self.invoke("--inspect", self.src))
        self.invoke("--quick", self.root, answer="q\n", fail=True)
        self.assertFalse((self.root / "lilToon_输出").exists())
        first = self.invoke("--quick", self.root, answer="2\n")
        self.assertIn("8c630916855e", first)
        self.assertIn("跳过普通材质 1", first)
        output = self.root / "lilToon_输出"
        [vcs] = (output / "shaders/fxc").glob("*.vcs")
        self.assertIn("1.1.6", self.invoke("--inspect", vcs))
        self.assertIn("1.1.6", self.invoke("--inspect", output))
        self.assertEqual((output / "materials/native/original.vmt").read_bytes(), self.native.read_bytes())
        self.invoke("--quick", self.src, answer="\n")
        current = (BUILD / "pair_abi.txt").read_text().strip()
        self.assertTrue(list((self.root / "lilToon_输出_2/shaders/fxc").glob(f"glt_{current}_*.vcs")))
        self.assertEqual(self.src.read_text(encoding="utf8"), text)
        vcs.write_bytes(vcs.read_bytes() + b"x")
        self.assertIn("摘要不符", self.invoke("--inspect", vcs, fail=True))

    def test_quick_mixed_versions(self):
        originals = {}
        for v in ("1.1.5", "1.1.6", "latest"):
            folder = self.compile(v, version=v)
            originals[v] = (folder / "materials/衣服/a.vmt").read_bytes()
        self.src.unlink()
        for v, data in originals.items():
            (self.inputs / f"{v}.vmt").write_bytes(data)
        self.invoke("--quick", self.materials)
        self.invoke("--shader-version", "auto", self.materials, "衣服", self.root / "auto")
        for name in ("lilToon_输出", "auto"):
            output = self.root / name
            self.assertEqual(len(list((output / "shaders/fxc").glob("*.vcs"))), 3)
            for v, data in originals.items():
                self.assertEqual((output / f"materials/衣服/{v}.vmt").read_bytes(), data)
        self.src.write_text(SOURCE, encoding="utf8")
        self.invoke("--quick", self.inputs, answer="\n", fail=True)
        self.invoke("--shader-version", "auto", self.materials, "衣服", self.root / "unknown", fail=True)
        self.src.write_bytes(originals["1.1.5"].replace(b"93aeadd5a85a", b"000000000000"))
        self.assertIn("未知版本", self.invoke("--inspect", self.src))
        self.assertIn("无法安全重编", self.invoke("--quick", self.inputs, fail=True))
        self.src.write_text(SOURCE.replace("0.41", "0|d1|broken"), encoding="utf8")
        self.assertIn("绑定损坏", self.invoke("--quick", self.inputs, fail=True))
        self.assertFalse((self.root / "lilToon_输出_2").exists())
        self.assertFalse((self.root / "unknown").exists())

    def test_cmd_drag(self):
        kit = self.root / "作者 工具 & 测试!"
        kit.mkdir()
        cmd = kit / "Compile_Gmod_lilToon.cmd"
        shutil.copy(Path(__file__).resolve().parents[1] / "tools/author" / cmd.name, cmd)
        shutil.copy(EXE, kit / EXE.name)
        model = self.materials / "衣服 & 装饰!"
        self.inputs.rename(model)
        p = subprocess.run(["cmd.exe", "/d", "/c", cmd.name, model], cwd=kit,
                           input=b"3\r\n\r\n", capture_output=True, timeout=20)
        self.assertEqual(p.returncode, 0, p.stdout + p.stderr)
        self.assertIn(b"93aeadd5a85a", p.stdout)
        self.assertTrue((self.root / "lilToon_输出/materials" / model.name / "a.vmt").exists())

    def test_shader_versions(self):
        text = SOURCE.replace('"$lowlightlift" "0.41"', '"$translucent" "1" "$precutoff" "0.5"')
        self.src.write_text(text, encoding="utf8")
        current = (BUILD / "pair_abi.txt").read_text().strip()
        # 同一份透明材质由两个历史版本的作者工具分别编译得到的 VCS 摘要。
        historical = {"1.1.5": "6576c6b162c01359", "1.1.6": "60506f3aa16e0cd8"}
        for version, abi, lift, stride in (
            ("1.1.5", "93aeadd5a85a", "0.65", 1),
            ("1.1.6", "8c630916855e", "0.65", 2),
            ("latest", current, "0", 2),
        ):
            with self.subTest(version=version):
                addon = self.compile(version, version=version)
                [path] = (addon / "shaders/fxc").glob("*.vcs")
                self.assertTrue(path.stem.startswith(f"glt_{abi}_"))
                if version in historical:
                    self.assertEqual(path.stem, f"glt_{abi}_{historical[version]}_ps30")
                else:
                    default = self.compile("default")
                    self.assertEqual((default / "shaders/fxc" / path.name).read_bytes(), path.read_bytes())
                programs = unpack(path.read_bytes(), token=0xFFFF0300)
                bound = (addon / "materials/衣服/a.vmt").read_text(encoding="utf8")
                self.assertIn(f'"$lowlightlift" "{lift}|d1|', bound)
                wire = bound.split("|d1|")[1].split("|")[0]
                self.assertEqual(int(wire[4:8], 16), 1)
                self.assertIn(int(wire[12:], 16), (1, 1 + stride))
                self.assertNotEqual(wire[8:], "ffff0000")
                self.assertEqual(len(programs), max(int(wire[12:], 16), 1) + stride)
                self.assertEqual(self.src.read_text(encoding="utf8"), text)
        self.assertFalse(self.compile("unknown", version="9.9.9", fail=True).exists())
        self.src.with_suffix(".packed.json").write_text('{"_VertexLightStrength":1}')
        self.assertFalse(self.compile("unsupported", version="1.1.6", fail=True).exists())
        self.compile("current")

    def test_packed_config(self):
        import json
        from tools.check_addon import merged_source
        from tools.lib.packed import GROUPS, pack

        config = self.src.with_suffix(".packed.json")
        params = self.root / "lines.txt"
        for carrier, group in GROUPS.items():
            settings = {group.scalar: group.default}
            for keys, kinds, defaults in group.fields.values():
                if len(keys) == 1 and len(kinds) > 1:
                    settings[keys[0]] = defaults[:len(kinds)]
                else:
                    settings.update(zip(keys, defaults))
            config.write_text(json.dumps(settings), encoding="utf8")
            lines = subprocess.check_output([EXE, "pack", config])
            self.assertIn(carrier.encode(), lines)
            expected = "\n".join(f'"{k}" "{v}"' for k, v in pack(settings).items())
            self.assertEqual(lines.decode().splitlines(), expected.splitlines())
            params.write_bytes(lines)
            self.assertEqual(json.loads(subprocess.check_output([EXE, "decode", params])), settings)

        config.write_text('{"_ShadowStrength":0.80,"ShadowTint":[1.0,0.90,0.8]}')
        out = self.compile("sidecar")
        generated = (out / "materials" / self.inputs.name / self.src.name).read_text()
        self.assertIn('"$shadowstrength" "0.8|v2|tint=1,0.9,0.8"', generated)
        self.assertIn('"$shadowstrength" "0.8|v2|tint=1,0.9,0.8"', merged_source(self.src))
        self.assertNotIn("|v2|", self.src.read_text())
        config.write_text('{"_ShadowBorder":2}')
        self.compile("invalid", fail=True)
        config.write_text('{"_ShadowStrength":0.8}')
        self.src.write_text(
            SOURCE.replace('"Proxies"', '"$shadowstrength" "0.5" "Proxies"'), encoding="utf-8"
        )
        self.compile("duplicate", fail=True)

    def test_pack_numbers_match_python(self):
        import json
        from tools.lib.packed import pack

        config = self.root / "numbers.json"
        for raw in (
            "-0", "-0.0", "-0e0", "1e-400", "-1e-400", "0", "3.40282346e38",
            "3.4028235e38", "-3.4028235e38", "1.40129846e-45", "1.4012984e-45",
            "1e-5", "999999999.5", "0.30000000000000004",
        ):
            text = '{"_AnisotropyScale": %s}' % raw
            config.write_text(text, encoding="utf8")
            result = subprocess.run([EXE, "pack", config], capture_output=True)
            try:
                expected = pack(json.loads(text))["$anisotropyscale"]
            except ValueError:
                self.assertNotEqual(result.returncode, 0, raw)
                continue
            self.assertEqual(result.returncode, 0, (raw, result.stderr))
            self.assertEqual(
                result.stdout.decode().strip(), f'"$anisotropyscale" "{expected}"', raw
            )
        config.write_text("{}", encoding="utf8")
        self.assertEqual(subprocess.check_output([EXE, "pack", config]), b"")

    def test_repeatable_dedup_and_preservation(self):
        (self.inputs / "b.vmt").write_text(SOURCE, encoding="utf-8")
        first = self.compile("first")
        second = self.compile("second")
        for f in first.rglob("*"):
            if f.is_file():
                self.assertEqual(f.read_bytes(), (second / f.relative_to(first)).read_bytes())
        [vcs] = (first / "shaders/fxc").glob("*.vcs")
        records = unpack(vcs.read_bytes(), count=3, token=0xFFFF0300)
        self.assertNotEqual(records[1], records[2])
        self.assertTrue(vcs.stem.startswith("glt_" + (BUILD / "pair_abi.txt").read_text().strip() + "_"))
        for code in records.values():
            self.assertLessEqual(inspect(code)[0], ALLOWED)
        text = (first / "materials/衣服/a.vmt").read_text(encoding="utf-8")
        self.assertEqual(re.sub(r"\|d1\|[0-9a-f]{16}\|" + vcs.stem, "", text), SOURCE)
        self.assertEqual((first / "materials/native/original.vmt").read_bytes(), self.native.read_bytes())
        self.compile("first", fail=True)
        self.assertEqual(self.src.read_text(encoding="utf-8"), SOURCE)

    def test_bad_input_does_not_emit_addon(self):
        for i, text in enumerate((
            SOURCE.replace("native/original", "../outside"),
            SOURCE.replace("native/original", "native/missing"),
            SOURCE.replace("0.41", "0.41|d1|old"),
            SOURCE.replace("0.41", "NaN"),
            SOURCE.replace("Gmod-lilToon", "VertexLitGeneric"),
            SOURCE[:-3],
        )):
            self.src.write_text(text, encoding="utf-8")
            self.assertFalse(self.compile(str(i), fail=True).exists())

    def test_outline_keeps_shared_draw(self):
        ink = '"$useoutline" "1" "$outlinewidth" "0.2"'
        self.src.write_text(SOURCE.replace('"Proxies"', ink + ' "Proxies"'), encoding="utf-8")
        out = self.compile("outline")
        text = (out / "materials/衣服/a.vmt").read_text(encoding="utf-8")
        self.assertIn(ink, text)
        self.assertIn("|d1|", text)

    def test_prepass(self):
        pre = '"$translucent" "1"\n    "$precutoff" "0.5"'
        self.src.write_text(SOURCE.replace('"$lowlightlift" "0.41"', pre), encoding="utf-8")
        out = self.compile("transparent")
        text = (out / "materials/衣服/a.vmt").read_text(encoding="utf-8")
        wire = re.search(r'"0\|d1\|([0-9a-f]{16})\|', text)[1]
        self.assertNotEqual(wire[8:], "ffff0000")
        [path] = (out / "shaders/fxc").glob("*.vcs")
        codes = unpack(path.read_bytes(), token=0xFFFF0300)
        for slot in (int(wire[4:8], 16), int(wire[12:], 16)):
            self.assertEqual(slot % 2, 1)
            self.assertNotEqual(codes[slot], codes[slot+1])
