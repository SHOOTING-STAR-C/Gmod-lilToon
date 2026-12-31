"""Run the production logging code in an isolated Windows process without GMod."""

import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from tools.lib.paths import NATIVE, VSDEVCMD

PROBE = r'''
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#define LIL_ADDON_ABI "0123456789ab"
#define LIL_CORE_KEY "glt_0123456789ab_0123456789abcdef_ps30"
void Warning(const char *, ...) {}
#include "engine/diagnostics.inc"

static void draw(bool fail) {
    int material;
    Diag::guard("draw", &material, [&] {
        Diag::traceDraw(&material, false, [&](Diag::DrawTrace &trace) {
            trace.binding(LIL_CORE_KEY, 2, 6, 65535, 0);
            trace.stage("main.submit");
            Diag::program(2, 6);
            if (fail) {
                ULONG_PTR info[] = {0, 0x24};
                RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 2, info);
            }
        });
    });
}

int main(int argc, char **) {
    Diag::start();
    Diag::info("material=one\r\nfake-entry");
    if (argc > 1) {
        for (int i = 0; i < 7000; ++i)
            Diag::info("%0800d", i);
        Diag::failure("reserved space");
    }
    for (int i = 0; i < 70; ++i)
        draw(false);
    __try {
        draw(true);
        return 2;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                               : EXCEPTION_CONTINUE_SEARCH) {
        Diag::info("outer handler");
        TerminateProcess(GetCurrentProcess(), 23);
    }
    return 3;
}
'''


@unittest.skipUnless(os.name == "nt" and VSDEVCMD, "Windows x64 MSVC required")
class DiagnosticsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from build import compiler_environment

        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.root = Path(temp.name)
        cls.exe = cls.root / "bin/win64/probe.exe"
        cls.exe.parent.mkdir(parents=True)
        cls.logs = cls.root / "liltoon_logs"
        cl, env = compiler_environment(VSDEVCMD)
        (cls.root / "probe.cpp").write_text(PROBE, encoding="ascii")
        subprocess.run([cl, "/nologo", "/std:c++17", "/O2", "/EHsc", "/I" + str(NATIVE), "probe.cpp",
                        "/Fe" + str(cls.exe)], cwd=cls.root, env=env, check=True)

    def test_exception_and_rotation(self):
        def run(mode, *args):
            result = subprocess.run([str(self.exe), *args], cwd=self.root, timeout=15,
                                    env=dict(os.environ, LILTOON_LOG=mode))
            self.assertEqual(result.returncode, 23)

        run("0")
        self.assertFalse(self.logs.exists())
        self.logs.write_text("blocked")
        run("2")
        self.assertEqual(self.logs.read_text(), "blocked")
        self.logs.unlink()
        run("2")
        events = (self.logs / "shader.log").read_text()
        self.assertIn("code=0xC0000005", events)
        self.assertIn("access=read target=0x24", events)
        self.assertIn("draw=71 stage=main.submit", events)
        self.assertIn(" INFO outer handler", events)
        self.assertNotIn("\nfake-entry", events)
        draws = (self.logs / "draws.log").read_text()
        rows = sorted(draws.splitlines(), key=lambda row: int(row.split()[0]))
        self.assertEqual(len(rows), 64)
        self.assertTrue(rows[-1].startswith("71 "))
        self.assertTrue(rows[-1].rstrip().endswith("main.submit"))
        self.assertTrue(all("done" in row for row in rows[:-1]))
        run("1", "fill")
        self.assertEqual((self.logs / "previous-shader.log").read_text(), events)
        self.assertEqual((self.logs / "previous-draws.log").read_text(), draws)
        self.assertFalse((self.logs / "draws.log").exists())
        limited = (self.logs / "shader.log").read_bytes()
        self.assertLessEqual(len(limited), 4 * 1024 * 1024)
        self.assertIn(b"WARN reserved space", limited)
        self.assertIn(b"EXCEPTION ", limited)
