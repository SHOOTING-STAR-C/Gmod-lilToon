"""Build the Windows x64 GMod shader against the local Valve SDK toolchain."""

import argparse
import os
import shutil
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from tools.lib import vcs
from tools.lib.contract import PS_COUNT, VS_COUNT, parameters, surface_options, vertex_options
from tools.lib.demo_textures import write_demo
from tools.lib.paths import (
    BUILD,
    LILSOURCE_SDK,
    MATERIALS,
    NATIVE,
    PAYLOAD,
    SHADERS,
    VSDEVCMD,
    game_root,
)
from tools.lib.registration import validate_release


def compile_programs(game, sdk, fxc, materials, compiler):
    vcs.configure(game, sdk)
    from tools.lib.quality import LEGACY_ABIS, build_flashlights, build_legacy, build_quality

    build_flashlights(BUILD, fxc)

    vertex = SHADERS / "model_vs30.hlsl"
    pixel = SHADERS / "surface_ps30.hlsl"
    for name, path, profile, variants in (
        (
            "lilsrc_model_vs30",
            vertex,
            "vs_3_0",
            [vertex_options(index) for index in range(VS_COUNT)],
        ),
        (
            "lilsrc_geometry_vs30",
            vertex,
            "vs_3_0",
            [dict(vertex_options(index), GEOMETRY_FX=1) for index in range(VS_COUNT)],
        ),
        (
            "lilsrc_surface_ps30",
            pixel,
            "ps_3_0",
            [surface_options(index) for index in range(PS_COUNT)],
        ),
    ):
        # Compile and checksum the same immutable include tree for every variant.
        source = vcs.expand(path).encode()
        with ThreadPoolExecutor(max_workers=4) as pool:
            programs = list(
                pool.map(
                    lambda options: vcs.compile_shader(path, profile, options, code=source),
                    variants,
                )
            )
        if profile == "ps_3_0":
            from tools.lib.author import templates
            from tools.lib.builtin import bind
            from tools.lib.profile_rows import capture

            (BUILD / "reference_ps30.vcs").write_bytes(vcs.pack(programs, source))
            abi = templates(BUILD, programs)
            pixel_abi, pair_abi = build_quality(BUILD, variants, abi)
            legacy_programs = build_legacy(BUILD, variants)
            if set((abi, pixel_abi, pair_abi)).intersection(LEGACY_ABIS):
                raise ValueError("新版和旧版不能共用同一个 ABI")
            demos = sorted(MATERIALS.glob("*.vmt"))
            texts = [p.read_text(encoding="utf-8-sig") for p in demos]
            records = capture(*compiler, BUILD, texts)
            key, binary, bound = bind(abi, programs, texts, records, legacy_programs=legacy_programs)
            (BUILD / "addon_abi.inc").write_text(
                f'#define LIL_LEGACY_ABI "{LEGACY_ABIS[0]}"\n'
                f'#define LIL_LEGACY_PIXEL_ABI "{LEGACY_ABIS[1]}"\n'
                f'#define LIL_LEGACY_PAIR_ABI "{LEGACY_ABIS[2]}"\n'
                f'#define LIL_PIXEL_ABI "{pixel_abi}"\n#define LIL_PAIR_ABI "{pair_abi}"\n'
                f'#define LIL_ADDON_ABI "{abi}"\n#define LIL_CORE_KEY "{key}"\n',
                encoding="ascii",
            )
            for path, text in zip(demos, bound, strict=True):
                (materials / path.name).write_text(text, encoding="utf8")
            print(f"{len(programs)} templates, ABI {abi}", flush=True)
        else:
            binary = vcs.pack(programs, source)
        (fxc / (name + ".vcs")).write_bytes(binary)
        print(f"{name}: {len(vcs.unpack(binary))} variants", flush=True)


def compiler_environment(vsdevcmd):
    env_output = subprocess.check_output(
        f'call "{vsdevcmd}" -arch=x64 -host_arch=x64 >nul && set',
        shell=True,
        text=True,
        errors="replace",
    )
    env = {
        k.upper(): v
        for k, v in (
            line.split("=", 1)
            for line in env_output.splitlines()
            if "=" in line and not line.startswith("=")
        )
    }
    compiler = shutil.which("cl.exe", path=env["PATH"])
    if not compiler:
        raise SystemExit("VsDevCmd did not configure an x64 C++ compiler")
    return compiler, env


def compile_library(sdk, vsdevcmd, native, build, *, source=NATIVE):
    compiler, env = compiler_environment(vsdevcmd)
    defines = "WIN32 _WINDOWS _WIN64 COMPILER_MSVC COMPILER_MSVC64 NDEBUG GAME_SHADER_DLL".split()
    support = build / "support"
    support.mkdir(exist_ok=True)
    units = [
        sdk / group / (name + ".cpp")
        for group, names in (
            ("mathlib", "vmatrix mathlib_base color_conversion sse sseconst 3dnow vector"),
            (
                "tier1",
                "convar interface strtools characterset tier1 utlbuffer byteswap utlsymbol utlbinaryblock strtools_unicode utlstring",
            ),
        )
        for name in names.split()
        if name != "3dnow" or (sdk / group / "3dnow.cpp").exists()
    ]
    subprocess.run(
        [
            compiler,
            "/nologo",
            "/c",
            "/O2",
            "/MT",
            "/Gy",
            "/EHsc",
            "/std:c++17",
            *["/D" + d for d in defines[:-1] + ["MATHLIB_LIB", "TIER1_STATIC_LIB"]],
            *[
                "/I" + str(sdk / d)
                for d in ("public", "public/tier0", "public/tier1", "public/mathlib", "common")
            ],
            *map(str, units),
        ],
        cwd=support,
        env=env,
        check=True,
    )
    subprocess.run(
        [
            shutil.which("lib.exe", path=env["PATH"]),
            "/nologo",
            "/OUT:valve_support.lib",
            *[u.stem + ".obj" for u in units],
        ],
        cwd=support,
        env=env,
        check=True,
    )
    subprocess.run(
        [
            compiler,
            "/nologo",
            "/LD",
            "/O2",
            "/MT",
            "/EHsc",
            "/utf-8",
            "/std:c++17",
            *["/D" + d for d in defines],
            *["/I" + str(sdk / d) for d in ("public", "public/tier0", "public/tier1", "common")],
            "/I" + str(BUILD),
            str(source / "lil_model.cpp"),
            str(source / "registry.cpp"),
            "/link",
            "/OUT:" + str(native / "game_shader_dx9.dll"),
            str(support / "valve_support.lib"),
            "/LIBPATH:" + str(sdk / "lib/public/x64"),
            "shaderlib.lib",
            "tier0.lib",
            "vstdlib.lib",
            "tier2.lib",
            "user32.lib",
            "advapi32.lib",
            "/INCREMENTAL:NO",
            "/OPT:REF",
            "/OPT:ICF",
        ],
        cwd=build,
        env=env,
        check=True,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--game", type=Path, help="GarrysMod root (default LILSOURCE_GAME or an ancestor)"
    )
    parser.add_argument(
        "--sdk", type=Path, default=LILSOURCE_SDK, help="Valve SDK src directory"
    )
    parser.add_argument("--vsdevcmd", type=Path, default=VSDEVCMD)
    parser.add_argument("--out", type=Path, default=PAYLOAD, help="Output tree (default payload)")
    parser.add_argument("--author", action="store_true", help="Build the standalone Rust VMT-to-VCS compiler")
    args = parser.parse_args()
    if args.vsdevcmd is None:
        parser.error("Set VSDEVCMD or pass --vsdevcmd with the path to VsDevCmd.bat")
    if args.sdk is None:
        parser.error("Set LILSOURCE_SDK or pass --sdk with the Valve SDK src directory")
    args.vsdevcmd = args.vsdevcmd.expanduser().resolve()
    args.sdk = args.sdk.expanduser().resolve()
    game = game_root(args.game)
    sdk = args.sdk
    out = args.out.resolve()
    if out == game:
        parser.error("Build into a staging directory, not the running game")
    for path in (
        args.vsdevcmd,
        sdk / "lib/public/x64/shaderlib.lib",
        game / "bin/win64/d3dcompiler_47.dll",
    ):
        if not path.is_file():
            parser.error(f"Missing build dependency: {path}")
    fxc = out / "garrysmod/shaders/fxc"
    native = out / "bin/win64"
    materials = out / "garrysmod/materials/lilsource"
    for folder in (native, fxc, materials, BUILD):
        folder.mkdir(parents=True, exist_ok=True)
    validate_release(parameters())
    compiler = compiler_environment(args.vsdevcmd)
    compile_programs(game, sdk, fxc, materials, compiler)
    compile_library(sdk, args.vsdevcmd, native, BUILD)
    if args.author:
        from tools.lib.author import compile_tool
        compile_tool(*compiler, BUILD)
    write_demo(materials)
    print(f"Built Gmod-lilToon at {out}")


if __name__ == "__main__":
    main()
