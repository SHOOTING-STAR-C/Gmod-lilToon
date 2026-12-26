"""Exercise the release scripts against a disposable, non-executable game tree."""

import hashlib
import json
import os
import shutil
import struct
import subprocess
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DIST = Path(os.environ.get("LILSOURCE_BUILD", ROOT / "build")) / "dist"
SHELL = os.environ.get("TEST_POWERSHELL", "powershell.exe")
DLL = "bin/win64/game_shader_dx9.dll"
PS_TEST = r"""
$ErrorActionPreference='Stop'
$dir=$env:FIXTURE
if (([IO.File]::ReadAllText("$dir/bin/win64/gmod.exe")) -ne 'test marker') {throw 'wrong fixture'}
function Read-Host {
    if (!$env:TEST_ANSWER) { throw 'unexpected overwrite prompt' }
    return $env:TEST_ANSWER
}
function Get-Process {
    if ($env:FAKE_BUSY -eq '1') { return 'gmod' }
}
$options=@{Game=$dir;Action=$env:ACTION}
if ($env:PREVIEW -eq '1') { $options.CheckOnly=$true }
if ($env:GUI_MODE -eq '1') { $options.Gui=$true }
if ($env:SHOW_DETAILS -eq '1') { $options.Details=$true }
if ($env:CONFIRM_HASH) { $options.ConfirmHash=$env:CONFIRM_HASH }
if ($env:LOCKED) {
    $lock=[IO.File]::Open("$dir/$env:LOCKED",'Open','Read','Read')
}
try {
    & $env:ENTRY @options
    exit $LASTEXITCODE
} finally { if ($lock) { $lock.Dispose() } }
"""


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


@unittest.skipUnless(os.name == "nt" and shutil.which(SHELL), "Windows PowerShell required")
@unittest.skipUnless((DIST / "Gmod-lilToon-setup.zip").is_file(), "Package the core first")
class ManagerTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="lil 管理 ")
        self.addCleanup(temp.cleanup)
        self.game = Path(temp.name) / "test game"
        self.manager = Path(temp.name) / "manager"
        with zipfile.ZipFile(DIST / "Gmod-lilToon-setup.zip") as z:
            self.assertIsNone(z.testzip())
            self.assertEqual(len([n for n in z.namelist() if n.endswith(".cmd")]), 6)
            z.extractall(self.manager)
        self.manifest = self.manager / "Gmod-lilToon-core.sha256.json"
        self.files = json.loads(self.manifest.read_text(encoding="utf8"))
        self.assertEqual(len(self.files), 27)
        self.assertIn("garrysmod/shaders/fxc/lilsrc_flashlight_ps30.vcs", self.files)
        self.assertIn("garrysmod/shaders/fxc/lilsrc_geometry_vs30.vcs", self.files)
        for name in ["bin/win64/gmod.exe", "garrysmod/gameinfo.txt", "garrysmod/addons/user/x.txt"]:
            path = self.game / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"test marker")

    def call_manager(self, action, success=True, *, expected=None, **kwargs):
        env = dict(
            os.environ,
            FIXTURE=str(self.game),
            ENTRY=str(self.manager / "manage.ps1"),
            ACTION=action,
            PREVIEW="",
            FAKE_BUSY="",
            LOCKED="",
            TEST_ANSWER="",
            GUI_MODE="",
            SHOW_DETAILS="",
            CONFIRM_HASH="",
        )
        env.update(kwargs)
        result = subprocess.run(
            [
                SHELL,
                "-NoProfile",
                "-NonInteractive",
                "-ExecutionPolicy",
                "RemoteSigned",
                "-Command",
                PS_TEST,
            ],
            env=env,
            capture_output=True,
            timeout=30,
        )
        log = (result.stdout + result.stderr).decode("utf8", errors="replace")
        self.assertEqual(result.returncode, (0 if success else 1) if expected is None else expected, log)
        self.assertEqual((self.game / "garrysmod/addons/user/x.txt").read_bytes(), b"test marker")
        return log

    def check_files(self, enabled, parked=False):
        for name, sha in self.files.items():
            for base, present in (
                (self.game, enabled),
                (self.game / "artifacts/Gmod-lilToon/disabled", parked),
            ):
                path = base / name
                self.assertEqual(path.exists(), present, name)
                if present:
                    self.assertEqual(digest(path), sha)

    def test_author_release_package(self):
        with zipfile.ZipFile(DIST / "Gmod-lilToon-author.zip") as z:
            names = set(z.namelist())
            self.assertIsNone(z.testzip())
            for name in ("liltoon-vcs.exe", "packed.schema.json", "材质开发文档/README.md"):
                self.assertIn(name, names)
            self.assertIn("材质开发文档/docs/addon-vcs.md", names)
            self.assertTrue(any(name.startswith("材质开发文档/src/materials/") for name in names))
            self.assertIn("LICENSE-lilToon.txt", names)
            self.assertNotIn("manage.ps1", names)
            self.assertNotIn("Gmod-lilToon-core.zip", names)
        with zipfile.ZipFile(DIST / "Gmod-lilToon-setup.zip") as z:
            names = z.namelist()
            self.assertIn("Gmod-lilToon-core.zip", names)
            self.assertIn("ShaderSwitcher.exe", names)
            self.assertEqual(z.read("ShaderSwitcher.exe")[:2], b"MZ")
            self.assertFalse(any(name.startswith("材质开发文档/") for name in names))

    def test_release_and_shortcuts(self):
        self.assertFalse(any("liltoon_runtime" in key or "lua/liltoon/" in key for key in self.files))
        for path in (ROOT / "manager").iterdir():
            if path.suffix in {".cmd", ".ps1", ".md"}:
                self.assertEqual(path.read_bytes(), (self.manager / path.name).read_bytes(), path)
        for expected, cmd in zip(
            ("Install", "Enable", "Disable", "Uninstall", "Status", "Update"),
            sorted(self.manager.glob("*.cmd")),
            strict=True,
        ):
            self.assertIn(f"-Action {expected} -Game", cmd.read_text(encoding="ascii"))
        status = next(self.manager.glob("05*.cmd"))
        result = subprocess.run(
            [os.environ["COMSPEC"], "/d", "/c", "call", str(status), str(self.game)],
            input=b"\r\n",
            capture_output=True,
            timeout=20,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn(str(self.game), result.stdout.decode("utf8", errors="replace"))
        self.assertFalse((self.game / "artifacts").exists())

    def test_crash_summary(self):
        # Synthetic MINIDUMP_MODULE_LIST + MINIDUMP_EXCEPTION_STREAM matching
        # the historical Alpha Test depth-pass signature. No process memory.
        crashes = self.game / "crashes"
        crashes.mkdir()
        data = bytearray(512)
        struct.pack_into("<4sIII", data, 0, b"MDMP", 0xa793, 2, 32)
        struct.pack_into("<6I", data, 32, 4, 112, 64, 6, 168, 176)
        base = 0x7FF800000000
        struct.pack_into("<IQIIII", data, 64, 1, base, 0x20000, 0, 0x6b1c65a6, 344)
        struct.pack_into("<I4xI12xQI4xQQ", data, 176, 321, 0xc0000005, base + 0x4356, 2, 0, 0x24)
        name = r"C:\private\studiorender.dll".encode("utf-16-le")
        struct.pack_into("<I", data, 344, len(name))
        data[348:348+len(name)] = name
        dump = crashes / "alpha2.dmp"
        dump.write_bytes(data)
        (crashes / "partial.dmp").write_bytes(data[:31])
        normal = self.call_manager("Status")
        self.assertIn("1 条游戏崩溃记录", normal)
        self.assertNotIn("0xC0000005", normal)
        log = self.call_manager("Status", SHOW_DETAILS="1")
        self.assertIn("0xC0000005 studiorender.dll+0x4356 stamp=0x6b1c65a6 read 0x24 tid=321", log)
        self.assertNotIn("private", log)
        self.assertEqual(dump.read_bytes(), data)

    def test_plain_language_results(self):
        self.assertIn("01-一键安装.cmd", self.call_manager("Status"))
        self.assertIn("下次启动游戏", self.call_manager("Install"))
        normal = self.call_manager("Status")
        self.assertIn("检查通过", normal)
        self.assertNotIn("SHA-256", normal)
        self.assertIn("DLL SHA-256", self.call_manager("Status", SHOW_DETAILS="1"))
        self.assertIn("不用重新安装", self.call_manager("Disable"))
        self.assertIn("模型和切换器版本库未改动", self.call_manager("Uninstall"))

    def test_parked_conflict(self):
        self.call_manager("Install")
        self.call_manager("Disable")
        dll = self.game / DLL
        dll.write_bytes(b"other shader")
        self.call_manager("Enable", False)
        self.assertEqual(dll.read_bytes(), b"other shader")
        dll.unlink()
        extra = self.game / "garrysmod/addons/lilsource_core/local-notes.txt"
        extra.write_text("preserve")
        self.call_manager("Install")
        self.check_files(True)
        self.call_manager("Uninstall")
        self.assertEqual(extra.read_text(), "preserve")

    def test_external_installer_then_repair_or_uninstall(self):
        self.call_manager("Install")
        dll = self.game / DLL
        other = dll.with_name("other-shader.dat")
        other.write_bytes(b"support")
        dll.write_bytes(b"external")
        self.assertIn("主 DLL 已被替换", self.call_manager("Status"))
        self.call_manager("Install", TEST_ANSWER="N")
        self.assertEqual(dll.read_bytes(), b"external")
        self.call_manager("Enable", TEST_ANSWER="Y")
        self.check_files(True)
        backups = self.game / "artifacts/Gmod-lilToon/backups"
        self.assertEqual([p.read_bytes() for p in backups.rglob("*.dll")], [b"external"])
        dll.write_bytes(b"new external")
        self.call_manager("Disable")
        self.assertEqual(dll.read_bytes(), b"new external")
        self.call_manager("Install", TEST_ANSWER="Y")
        self.check_files(True)
        dll.write_bytes(b"leave me")
        self.call_manager("Uninstall")
        self.assertEqual(dll.read_bytes(), b"leave me")
        self.assertEqual(other.read_bytes(), b"support")
        self.assertFalse((self.game / "artifacts/Gmod-lilToon/installed.json").exists())

    def test_identical_live_duplicates_are_reconciled_transactionally(self):
        self.call_manager("Install")
        self.call_manager("Disable")
        parked = self.game / "artifacts/Gmod-lilToon/disabled"
        for key in self.files:
            if key != DLL:
                shutil.copyfile(parked / key, self.game / key)
        self.assertIn(f"{len(self.files) - 1} 份", self.call_manager("Status"))
        key = "garrysmod/shaders/fxc/lilsrc_model_vs30.vcs"
        self.call_manager("Enable", False, LOCKED=key)
        for name, sha in self.files.items():
            if name != DLL:
                self.assertEqual(digest(self.game / name), sha)
            self.assertEqual(digest(parked / name), sha)
        (self.game / key).write_bytes(b"not a duplicate")
        self.call_manager("Install", False)
        self.assertEqual((self.game / key).read_bytes(), b"not a duplicate")
        shutil.copyfile(parked / key, self.game / key)
        self.call_manager("Enable")
        self.check_files(True)

    def test_parked_with_live_copies_and_other_dll(self):
        self.call_manager("Install")
        self.call_manager("Disable")
        parked = self.game / "artifacts/Gmod-lilToon/disabled"
        for key in self.files:
            if key != DLL:
                shutil.copyfile(parked / key, self.game / key)
        dll = self.game / DLL
        dll.write_bytes(b"external")
        log = self.call_manager("Install", GUI_MODE="1", expected=2)
        self.assertIn("原 DLL 会自动备份", log)
        token = log.split("CONFIRM_SHA256=")[1].strip()
        dll.write_bytes(b"external updated")
        log = self.call_manager("Install", GUI_MODE="1", CONFIRM_HASH=token, expected=2)
        self.assertEqual(dll.read_bytes(), b"external updated")
        token = log.split("CONFIRM_SHA256=")[1].strip()
        self.call_manager("Install", GUI_MODE="1", CONFIRM_HASH=token)
        self.check_files(True)
        backups = self.game / "artifacts/Gmod-lilToon/backups"
        self.assertEqual([p.read_bytes() for p in backups.rglob("*.dll")], [b"external updated"])

    def test_split_files_and_failed_dll_replacement(self):
        self.call_manager("Install")
        key = "garrysmod/shaders/fxc/lilsrc_model_vs30.vcs"
        parked = self.game / "artifacts/Gmod-lilToon/disabled" / key
        parked.parent.mkdir(parents=True)
        (self.game / key).rename(parked)
        self.call_manager("Enable")
        self.check_files(True)
        dll = self.game / DLL
        dll.write_bytes(b"foreign")
        self.call_manager("Install", False, TEST_ANSWER="Y", LOCKED=key)
        self.assertEqual(dll.read_bytes(), b"foreign")
        self.assertEqual(digest(self.game / key), self.files[key])
        self.assertEqual(list((self.game / "artifacts/Gmod-lilToon/backups").rglob("*.dll")), [])

    def test_gui_confirm_tracks_file_changes(self):
        self.call_manager("Install", GUI_MODE="1")
        dll = self.game / DLL
        dll.write_bytes(b"custom")
        log = self.call_manager("Install", expected=2, GUI_MODE="1")
        token = log.split("CONFIRM_SHA256=")[1].strip()
        self.assertEqual(len(token), 64)
        self.assertEqual(dll.read_bytes(), b"custom")
        dll.write_bytes(b"modified again")
        log = self.call_manager("Install", expected=2, GUI_MODE="1", CONFIRM_HASH=token)
        self.assertEqual(dll.read_bytes(), b"modified again")
        self.call_manager("Install", GUI_MODE="1", CONFIRM_HASH=log.split("CONFIRM_SHA256=")[1].strip())
        self.check_files(True)

    def test_other_shader_can_remain_active(self):
        self.call_manager("Install")
        self.call_manager("Disable")
        dll = self.game / DLL
        dll.write_bytes(b"other shader")
        self.assertIn("已关闭", self.call_manager("Status"))
        self.call_manager("Install", False)
        self.call_manager("Enable", False)
        self.call_manager("Uninstall", GUI_MODE="1")
        self.assertEqual(dll.read_bytes(), b"other shader")
        self.assertIn("未安装", self.call_manager("Status"))
        self.assertFalse((self.game / "artifacts/Gmod-lilToon/installed.json").exists())

    def test_lifecycle(self):
        self.call_manager("Install", PREVIEW="1")
        self.assertFalse((self.game / "artifacts").exists())
        self.call_manager("Enable", False)
        self.call_manager("Install")
        self.check_files(True)
        self.call_manager("Install")
        self.call_manager("Disable")
        self.check_files(False, True)
        self.call_manager("Disable")
        self.call_manager("Enable")
        self.check_files(True)
        self.call_manager("Uninstall")
        self.check_files(False)
        self.call_manager("Uninstall")
        self.call_manager("Install")
        self.call_manager("Disable")
        self.call_manager("Uninstall")
        self.check_files(False)

    def test_conflicts_and_rollback(self):
        self.assertIn("GMod", self.call_manager("Install", False, FAKE_BUSY="1"))
        dll = self.game / DLL
        dll.write_bytes(b"foreign")
        self.call_manager("Install", False)
        self.call_manager("Uninstall", False)
        self.assertEqual(dll.read_bytes(), b"foreign")
        dll.unlink()
        self.call_manager("Install")
        locked = "garrysmod/shaders/fxc/lilsrc_surface_ps30.vcs"
        self.assertIn("已撤销", self.call_manager("Disable", False, LOCKED=locked))
        self.check_files(True)
        (self.game / locked).write_bytes(b"edit")
        self.call_manager("Uninstall", False)
        self.assertEqual((self.game / locked).read_bytes(), b"edit")
        self.assertEqual(digest(dll), self.files[DLL])

    def test_modified_files_confirm_cancel_and_cleanup(self):
        self.call_manager("Install")
        key = "garrysmod/addons/lilsource_core/lua/autorun/client/lilsource_status.lua"
        for action in ("Install", "Uninstall"):
            path = self.game / key
            path.write_bytes(b"custom")
            self.call_manager(action, TEST_ANSWER="N")
            self.assertEqual(path.read_bytes(), b"custom")
            self.call_manager(action, TEST_ANSWER="Y")
            self.check_files(action == "Install")
            store = self.game / "artifacts/Gmod-lilToon"
            self.assertFalse((store / "history").exists())
            self.assertFalse(list((store / "transactions").glob("*")))

    def test_missing_and_foreign_conflict(self):
        dll = self.game / DLL
        dll.write_bytes(b"foreign")
        self.call_manager("Install", TEST_ANSWER="N")
        self.assertEqual(dll.read_bytes(), b"foreign")
        self.call_manager("Install", TEST_ANSWER="Y")
        self.check_files(True)
        dll.unlink()
        self.call_manager("Install")
        self.check_files(True)
        dll.unlink()
        self.call_manager("Uninstall")
        self.check_files(False)

    def test_unknown_and_corrupt_package(self):
        changed = dict(self.files)
        changed["../outside"] = "0" * 64
        self.manifest.write_text(json.dumps(changed))
        self.call_manager("Install", False)
        self.files[DLL] = "0" * 64
        self.manifest.write_text(json.dumps(self.files))
        self.call_manager("Install", False)
        self.check_files(False)
        self.assertFalse((self.game / "artifacts").exists())

    def test_core_never_reads_or_changes_model_data(self):
        model = self.game / "garrysmod/addons/user/materials/outfit/top.vmt"
        files = [
            model,
            self.game / "artifacts/Gmod-lilToon/profiles/user.json",
            self.game / "artifacts/Gmod-lilToon/standby/user/outfit/top.vmt",
            self.game / "artifacts/lilsource/installed_manifest.json",
        ]
        for path in files:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"external data, deliberately not valid JSON")
        for action in ("Install", "Status", "Disable", "Enable", "Uninstall", "Install"):
            self.call_manager(action)
            self.assertTrue(
                all(p.read_bytes() == b"external data, deliberately not valid JSON" for p in files)
            )

    def test_upgrade_via_own_receipt(self):
        self.call_manager("Install")
        old = self.game / DLL
        old.write_bytes(b"old registered core")
        receipt = self.game / "artifacts/Gmod-lilToon/installed.json"
        hashes = dict(self.files)
        hashes[DLL] = digest(old)
        receipt.write_text(json.dumps(hashes))
        self.call_manager("Install")
        self.check_files(True)

    def test_removed_release_files_are_cleaned(self):
        self.call_manager("Install")
        receipt = self.game / "artifacts/Gmod-lilToon/installed.json"
        legacy = {
            "garrysmod/addons/lilsource_core/lua/liltoon/runtime.lua": b"old runtime",
            "garrysmod/addons/liltoon_material_runtime/lua/autorun/client/00_liltoon_runtime.lua": b"old autorun",
            "garrysmod/lua/bin/gmcl_liltoon_runtime_win64.dll": b"old module",
        }
        hashes = dict(self.files)
        for key, data in legacy.items():
            path = self.game / key
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            hashes[key] = hashlib.sha256(data).hexdigest()
        receipt.write_text(json.dumps({"version": "0.0.0-dev", "files": hashes}))
        log = self.call_manager("Install")
        self.assertIn("旧版本遗留文件", log)
        self.check_files(True)
        for key in legacy:
            self.assertFalse((self.game / key).exists(), key)
        saved = json.loads(receipt.read_text(encoding="utf8"))
        self.assertEqual(set(saved["files"]), set(self.files))

    def test_legacy_cleanup_in_disabled_and_uninstall(self):
        key = "garrysmod/addons/lilsource_core/lua/liltoon/runtime.lua"
        for start in ("Enable", "Uninstall"):
            self.call_manager("Install")
            if start == "Enable":
                self.call_manager("Disable")
                base = self.game / "artifacts/Gmod-lilToon/disabled"
            else:
                base = self.game
            receipt = self.game / "artifacts/Gmod-lilToon/installed.json"
            data = json.loads(receipt.read_text(encoding="utf8"))
            path = base / key
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"old runtime")
            data["files"][key] = digest(path)
            receipt.write_text(json.dumps(data))
            self.call_manager(start)
            self.assertFalse(path.exists(), key)
            if start == "Enable":
                self.check_files(True)
            else:
                self.check_files(False)

    def test_modified_legacy_file_requires_confirm(self):
        self.call_manager("Install")
        key = "garrysmod/addons/lilsource_core/lua/liltoon/runtime.lua"
        path = self.game / key
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"old runtime")
        receipt = self.game / "artifacts/Gmod-lilToon/installed.json"
        hashes = dict(self.files)
        hashes[key] = digest(path)
        receipt.write_text(json.dumps({"version": "0.0.0-dev", "files": hashes}))
        path.write_bytes(b"edited legacy")
        self.call_manager("Install", TEST_ANSWER="N")
        self.assertEqual(path.read_bytes(), b"edited legacy")
        self.call_manager("Install", TEST_ANSWER="Y")
        self.assertFalse(path.exists())
        self.check_files(True)

    def test_receipt_rejects_foreign_legacy_path(self):
        self.call_manager("Install")
        receipt = self.game / "artifacts/Gmod-lilToon/installed.json"
        hashes = dict(self.files)
        hashes["garrysmod/addons/user/x.txt"] = digest(self.game / "garrysmod/addons/user/x.txt")
        hashes["../outside"] = "0" * 64
        receipt.write_text(json.dumps({"version": "0.0.0-dev", "files": hashes}))
        for action in ("Status", "Install"):
            self.call_manager(action, False)
        self.check_files(True)

    def test_receipt_without_new_paths_is_migrated(self):
        self.call_manager("Install")
        key = "garrysmod/addons/lilsource_core/materials/lilsource/weave.vtf"
        receipt = self.game / "artifacts/Gmod-lilToon/installed.json"
        data = json.loads(receipt.read_text(encoding="utf8"))
        del data["files"][key]
        receipt.write_text(json.dumps(data))
        (self.game / key).unlink()
        self.call_manager("Install")
        self.check_files(True)
