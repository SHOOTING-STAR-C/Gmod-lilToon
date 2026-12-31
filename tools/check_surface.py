"""Draw synthetic surfaces with the project's compiled D3D9 shaders."""

import argparse
import struct
import subprocess
from pathlib import Path

from build import compiler_environment
from tools.lib import compact
from tools.lib.contract import (
    COMPACT_START,
    P1_START,
    PS_BANK,
    PS_COUNT,
    VS_BANK,
    VS_COUNT,
    VS_PIXEL,
    surface_options,
)
from tools.lib.paths import BUILD, NATIVE, PAYLOAD, ROOT, VSDEVCMD
from tools.lib.vcs import unpack


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--payload", type=Path, default=PAYLOAD)
    parser.add_argument("--vsdevcmd", type=Path, default=VSDEVCMD)
    parser.add_argument(
        "--preview", action="store_true", help="Save a three-step DX9 sphere render"
    )
    args = parser.parse_args()
    if args.vsdevcmd is None:
        parser.error("Set VSDEVCMD or pass --vsdevcmd with the path to VsDevCmd.bat")
    args.vsdevcmd = args.vsdevcmd.expanduser().resolve()
    folder = BUILD / "surface_test"
    folder.mkdir(parents=True, exist_ok=True)
    fxc = args.payload / "garrysmod/shaders/fxc"
    vs = unpack((fxc / "lilsrc_model_vs30.vcs").read_bytes(), count=VS_COUNT, token=0xFFFE0300)
    # Synthetic tests set virtual c32..147 directly on D3D9, outside the engine.
    def prepare(pixel):
        ps = unpack((BUILD / ("pixel_reference.vcs" if pixel else "reference_ps30.vcs")).read_bytes(), count=PS_COUNT, token=0xFFFF0300)
        with (folder / "programs.bin").open("wb") as stream:
            for group in (vs, ps):
                stream.write(struct.pack("<I", len(group)))
                for program in group.values():
                    stream.write(struct.pack("<I", len(program)))
                    stream.write(program)
            # Cross-check the independent C++ allocator against actual HLSL register defines.
            stream.write(struct.pack("<II", COMPACT_START, len(compact.PROFILES)))
            for i, profile in enumerate(compact.PROFILES):
                opts = surface_options(COMPACT_START + i * 2)
                slots = [
                    int(opts.get("SLOT_" + key, "s0")[1:]) for key in compact.MASKS + compact.DETAIL
                ]
                stream.write(struct.pack("<12I", *profile, *slots))
        for file, program in (
            ("main.vs", vs[VS_BANK + (VS_PIXEL if pixel else 0)]),
            ("coverage.ps", ps[P1_START]),
            ("coverage_normal.ps", ps[P1_START + 1]),
            ("main.ps", ps[PS_BANK]),
            ("normal.ps", ps[PS_BANK + 1]),
        ):
            (folder / file).write_bytes(program)
    compiler, env = compiler_environment(args.vsdevcmd)
    subprocess.run([compiler, "/nologo", "/EHsc", "/std:c++17", "/utf-8", "/I"+str(BUILD), "/I"+str(NATIVE),
                    str(ROOT / "tests/dx9/lighting_routes.cpp")], cwd=folder, check=True, env=env)
    subprocess.run([str(folder / "lighting_routes.exe")], cwd=folder, check=True)
    subprocess.run(
        [
            compiler,
            "/nologo",
            "/EHsc",
            "/std:c++17", "/utf-8",
            "/O2",
            "/I" + str(NATIVE),
            str(ROOT / "tests/dx9/render_surface.cpp"),
            "d3d9.lib",
            "user32.lib",
        ],
        cwd=folder,
        check=True,
        env=env,
    )
    cmd = [str(folder / "render_surface.exe")]
    for pixel in (False, True):
        prepare(pixel)
        args_light = ["--pixel"] if pixel else []
        subprocess.run([*cmd, "--legacy", *args_light], cwd=folder, check=True)
        subprocess.run([*cmd, *args_light], cwd=folder, check=True)
    if args.preview:
        subprocess.run([*cmd, "--preview", "--pixel"], cwd=folder, check=True)
    if args.preview:
        from PIL import Image

        # Serialize the unmodified D3D9 render target.
        frame = Image.frombytes(
            "RGB", (1152, 384), (folder / "style.bgra").read_bytes(), "raw", "BGRX"
        )
        frame.save(folder / "style.png")
        print(folder / "style.png")


if __name__ == "__main__":
    main()
