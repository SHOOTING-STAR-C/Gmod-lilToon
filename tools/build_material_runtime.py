"""Build the optional local Win64 material runtime. No game writes."""

import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from build import compiler_environment  # noqa: E402
from tools.lib.paths import BUILD, VSDEVCMD  # noqa: E402

SDK = BUILD / "runtime-sdk"
GMOD = BUILD / "runtime-gmod"
HERE = ROOT / "src/material_runtime"
OUT = BUILD / "material-addon"
MODULE = OUT / "gmcl_liltoon_runtime_win64.dll"


def compile_runtime():
    OUT.mkdir(parents=True, exist_ok=True)
    compiler, env = compiler_environment(VSDEVCMD)
    includes = [
        GMOD / "include",
        SDK / "public",
        SDK / "public/tier0",
        SDK / "public/tier1",
        SDK / "common",
    ]
    flags = "WIN32 _WINDOWS _WIN64 COMPILER_MSVC COMPILER_MSVC64 NDEBUG GMOD_USE_SOURCESDK RAD_TELEMETRY_DISABLED TIER1_STATIC_LIB".split()
    cmd = [
        compiler,
        "/nologo",
        "/LD",
        "/MT",
        "/O2",
        "/Gy",
        "/EHsc",
        "/utf-8",
        "/std:c++17",
        *["/D" + d for d in flags],
        *["/I" + str(d) for d in includes],
        str(HERE / "module.cpp"),
        *[
            str(SDK / "tier1" / (u + ".cpp"))
            for u in "keyvalues exprevaluator strtools strtools_unicode utlbuffer generichash byteswap characterset utlsymbol utlstring convar".split()
        ],
        "/link",
        "/OUT:" + str(MODULE),
        "/LIBPATH:" + str(SDK / "lib/public/x64"),
        "tier0.lib",
        "vstdlib.lib",
        "user32.lib",
        "bcrypt.lib",
        "/OPT:REF",
        "/OPT:ICF",
        "/INCREMENTAL:NO",
    ]
    subprocess.run(cmd, env=env, cwd=OUT, check=True)


if __name__ == "__main__":
    compile_runtime()
