"""Run a private, offline copy of GMod to test real VMT parsing and dynamic shader constants."""

import argparse
import json
import os
import shutil
import subprocess
import tempfile
import time
from pathlib import Path

from build import compile_library, compiler_environment

from .lib.contract import parameters
from .lib.paths import BUILD, LILSOURCE_SDK, NATIVE, PAYLOAD, ROOT, VSDEVCMD, game_root
from .lib.registration import BUILTINS


def prepare(game, root):
    def copy(path):
        src = game / path
        dst = root / path
        dst.parent.mkdir(exist_ok=True, parents=True)
        shutil.copyfile(src, dst)

    for path in (
        "steam_appid.txt",
        "gmod.exe",
        "garrysmod/gameinfo.txt",
        "garrysmod/steam.inf",
        "garrysmod/garrysmod.ver",
        "garrysmod/maps/gm_flatgrass.bsp",
    ):
        copy(path)
    for d in ("bin/win64", "bin", "garrysmod", "sourceengine", "."):
        for path in (game / d).iterdir():
            if not path.is_file():
                continue
            if path.suffix.lower() in (
                ".dll",
                ".vpk",
                ".pak",
                ".dat",
                ".bin",
                ".v8_snapshot",
                ".exe",
            ) and path.name.lower() not in (
                "game_shader_dx9.dll",
                "dxgi.dll",
                "d3d9.dll",
                "reshade64.dll",
            ):
                copy(path.relative_to(game))
    for d in (
        "platform",
        "sourceengine/resource",
        "sourceengine/scripts",
        "bin/win64/locales",
        "garrysmod/html",
        "garrysmod/resource",
        "garrysmod/gamemodes/base",
        "garrysmod/gamemodes/sandbox",
        "garrysmod/lua",
        "garrysmod/scripts",
        "garrysmod/particles",
        "garrysmod/materials",
        "garrysmod/models",
        "garrysmod/media",
        "garrysmod/backgrounds",
        "garrysmod/settings",
        "garrysmod/scenes",
        "garrysmod/fallbacks",
    ):
        if (game / d).is_dir():
            shutil.copytree(
                game / d,
                root / d,
                ignore=shutil.ignore_patterns(
                    "bin", "*.dll", "*.exe", "MAYA_AN.lua", "aim.lua", ".git"
                ),
            )
    for d in ("bin/chromium", "bin/locales", "bin/gfx", "bin/filters"):
        if (game / d).is_dir():
            shutil.copytree(game / d, root / d)
    for name in (
        "valve.rc",
        "config_default.cfg",
        "settings_default.scr",
        "skill.cfg",
        "skill1.cfg",
        "skill2.cfg",
        "skill3.cfg",
        "skill_manifest.cfg",
    ):
        copy("garrysmod/cfg/" + name)
    for path in (PAYLOAD / "garrysmod/shaders/fxc").glob("lilsrc_*.vcs"):
        target = root / "garrysmod/shaders/fxc" / path.name
        target.parent.mkdir(exist_ok=True, parents=True)
        shutil.copyfile(path, target)


def probe(game, root, total, sdk, compiler, release):
    native = root / "bin/win64"
    work = root / "probe"
    work.mkdir()
    src = shutil.copytree(NATIVE, work / "src")
    start = len(BUILTINS) + len(parameters())
    if total < start:
        raise ValueError("Too few parameters")
    inc = src / "material/parameters.inc"
    with inc.open("a", encoding="utf8") as out:
        for i in range(start, total):
            print(f'SHADER_PARAM(PROBE{i}, SHADER_PARAM_TYPE_FLOAT, "0", "test")', file=out)
    fields = [252, 253, 249 if total == 255 else total - 1]
    names = [parameters()[i - len(BUILTINS)].name if i < start else f"PROBE{i}" for i in fields]
    cpp = src / "material/surface_constants.inc"
    code = cpp.read_text(encoding="utf8")
    marker = "pixels.SetPixelShaderConstant(64, color);"
    assert code.count(marker) == 1
    hook = """
    static int recorded=0;
    auto pack=OutlineOptions::read(params[OUTLINEZBIAS],params[OUTLINEZBIAS]->GetStringValue());
    color[0]=params[%s]->GetFloatValue();
    color[1]=params[%s]->GetFloatValue();
    color[2]=params[%s]->GetFloatValue();
    if(recorded<32){
        FILE *trace=fopen("draw.tsv","a");
        if(trace){
            fprintf(trace,"%%.5f %% .5f %% .5f %% .5f\\n",pack.bias,color[0],color[1],color[2]);
            fclose(trace);
            FILE *extra=fopen("outline.tsv","a");
            if(extra){fprintf(extra,"%%d %%d %%.3f\\n",int(pack.valid),int(pack.extended),pack.uv[0]); fclose(extra);}
            ++recorded;
        }
    }
    """ % tuple(names)
    cpp.write_text(code.replace(marker, hook + marker), encoding="utf8")
    model = src / "lil_model.cpp"
    model.write_text("#include <stdio.h>\n" + model.read_text(encoding="utf8"), encoding="utf8")
    if release:
        shutil.copyfile(PAYLOAD / "bin/win64/game_shader_dx9.dll", native / "game_shader_dx9.dll")
        shutil.copytree(
            PAYLOAD / "garrysmod/materials/lilsource",
            root / "garrysmod/materials/lilsource",
            dirs_exist_ok=True,
        )
    else:
        compile_library(sdk, compiler, native, work, source=src)
    materials = root / "garrysmod/materials/lilcheck"
    materials.mkdir(parents=True)
    tex = (PAYLOAD / "garrysmod/materials/lilsource/mask.vtf").read_bytes()
    (materials / "white.vtf").write_bytes(tex[:80] + bytes([255]) * (len(tex) - 80))
    samples = [[0.125, 1, 0.125, 0.25], [0.375, 0.25, 0.125, 1]]
    for name, values in zip(("one", "two"), samples):
        keys = ["outlinezbias"] + [n.lower() for n in names]
        body = "\n".join(f'"${key}" "{value}"' for key, value in zip(keys, values))
        if release:
            body += '\n"$maincolor" "[' + " ".join(map(str, values[1:])) + ' 1]"'
            if name == "one":
                # Include the author-required fallback key in a real cutout.
                # An unregistered 256th key breaks even $basetexture lookup.
                native_dir = materials / "native"
                native_dir.mkdir()
                (native_dir / "one.vmt").write_text(
                    '"VertexLitGeneric"\n{\n"$model" "1"\n"$basetexture" "lilcheck/white"\n}\n',
                    encoding="utf8",
                )
                body += ('\n"$fallbackmaterial" "lilcheck/native/one"'
                         '\n"$alphatest" "1"\n"$alphatestreference" "0.35"')
        if name == "two":
            body = body.replace('0.375"', '0.375|v1|uv=2,1,0,0|lit=1,0.2,0,1"')
        (materials / (name + ".vmt")).write_text(
            '"Gmod-lilToon"\n{\n"$model" "1"\n"$basetexture" "lilcheck/white"\n"$asunlit" "1"\n"$lightmaxlimit" "1"\n"$lightminlimit" "1"\n"$useshadow" "0"\n'
            + body
            + "\n}\n"
        )
    client = root / "garrysmod/lua/autorun/client"
    client.mkdir(parents=True, exist_ok=True)
    lua = (ROOT / "tests/engine/engine_capacity.lua").read_text(encoding="utf8")
    if release:
        shutil.copyfile(
            ROOT / "runtime/lilsource_core/lua/autorun/client/lilsource_status.lua",
            client / "lilsource_status.lua",
        )
        # Only instrument the disposable client's UI. Draw the same VGUI sample before and
        # immediately after each model, while leaked PSREG_LIGHT_SCALE would still be visible.
        status = client / "lilsource_status.lua"
        source = status.read_text(encoding="utf8")
        marker = "        for _,view in ipairs(self.samples) do"
        assert source.count(marker) == 1
        source = source.replace(marker, """        local function swatch(x)
            surface.SetDrawColor(210,160,90,255)
            surface.DrawRect(x,6,16,16)
        end
        swatch(200)
        for index,view in ipairs(self.samples) do""").replace(
            "            view:PaintManual()", "            view:PaintManual()\n            swatch(200+index*24)"
        )
        status.write_text(source, encoding="utf8")
        # Capture only the disposable client frame after the preview has painted.
        lua = lua.replace(
            '    hook.Remove("PostRender","lilcheck")',
            """    if not previewStarted then
        previewStarted=RealTime()
        concommand.Run(LocalPlayer(),"lil_diagnose",{"lilcheck/one"},"lilcheck/one")
        concommand.Run(LocalPlayer(),"lil_p1_preview",{},"")
        return
    end
    if RealTime()-previewStarted<0.8 then return end
    hook.Remove("PostRender","lilcheck")
    local pw=math.floor(math.min(960,ScrW()-32,(ScrH()-32)*1.55))
    local ph=math.floor(math.floor((pw-36)/2)*1.05)+120
    local frame=render.Capture({format="png",x=math.floor((ScrW()-pw)/2),y=math.floor((ScrH()-ph)/2),w=pw,h=ph,alpha=false})
    if frame then file.Write("p1_preview.png",frame) end""",
        )
        lua = "local previewStarted\n" + lua
        # Black-box test: both controls use the same white surface and alpha.
        # Only the enabled v2 threshold should discard the entire mesh.
        for name, cut in (("keep", 0.2), ("discard", 0.8)):
            (materials / (name + ".vmt")).write_text(
                '"Gmod-lilToon"\n{\n"$model" "1"\n"$basetexture" "lilcheck/white"\n'
                '"$translucent" "1"\n"$maincolor" "[1 1 1 0.5]"\n"$asunlit" "1"\n'
                f'"$flipnormal" "0|v2|cut={cut}"\n}}\n',
                encoding="utf8",
            )
        lua = lua.replace(
            '{"one","two"}',
            '{"one","two","joint_demo","coverage_demo","prepass_demo","multi_demo","keep","discard"}',
        )
    (client / "lilcheck.lua").write_text(
        lua.replace("PROBE_KEYS", ",".join('"$%s"' % n.lower() for n in names)), encoding="utf8"
    )
    return fields, samples


def flashlight_scene(root):
    # The shared demo has live color modulation. Lower albedo to leave room for the lamp.
    gmod = root / "garrysmod"
    shutil.copytree(PAYLOAD, root, dirs_exist_ok=True)
    demo = gmod / "materials/lilsource/demo.vmt"
    demo.write_text(demo.read_text().replace('"$color"', '"$maincolor" "[0.22 0.22 0.22 1]"\n    "$color"'))
    (gmod / "cfg/game.cfg").write_text("mp_flashlight 1\n")
    shutil.copyfile(ROOT / "tests/engine/engine_flashlight.lua", gmod / "lua/autorun/lil_beam.lua")


def verify_flashlight(root, report):
    from PIL import Image, ImageStat

    data = root / "garrysmod/data"
    for path in data.glob("beam*"):
        shutil.copyfile(path, report / path.name)
    states = (data / "beam.txt").read_text().splitlines()
    if [s.split()[1] for s in states] != ["false", "true", "false", "false", "false"]:
        raise RuntimeError(f"Player flashlight did not toggle: {states}")
    values = {}
    for name in ("off", "torch", "red", "shadow", "end"):
        with Image.open(data / f"beam_{name}.png") as img:
            rgb = img.convert("RGB")
            values[name] = [ImageStat.Stat(rgb.crop((x, 270, x + 60, 350))).mean for x in (284, 465)]
    (report / "rgb.json").write_text(json.dumps(values, indent=2))
    for i in (0, 1):
        if min(a-b for a, b in zip(values["torch"][i], values["off"][i])) < 10:
            raise RuntimeError(f"Missing player flashlight on model {i}")
        for light in ("red", "shadow"):
            if values[light][i][0] < values["end"][i][0] + 20:
                raise RuntimeError(f"Missing {light} projected light on model {i}")
    if any(abs(a-b) > 3 for a, b in zip(values["end"][0], values["off"][0])):
        raise RuntimeError("Residual light after removing projector")
    log = (root / "liltoon_logs/shader.log").read_text(errors="replace")
    if "flashlight cookie=1" not in log or "EXCEPTION " in log:
        raise RuntimeError("Check flashlight diagnostics")
    print("Flashlight passed", report / "rgb.json")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--total", type=int, default=255)
    p.add_argument("--game", type=Path)
    p.add_argument("--vsdevcmd", type=Path, default=VSDEVCMD)
    p.add_argument("--sdk", type=Path, default=LILSOURCE_SDK)
    p.add_argument(
        "--surface", action="store_true", help="Use the production PS instead of the c64 readout PS"
    )
    p.add_argument(
        "--release", action="store_true", help="Test the unmodified payload and joint demo at 255"
    )
    p.add_argument("--flashlight", action="store_true", help="Test the player flashlight and projected lights")
    args = p.parse_args()
    if args.flashlight and (args.release or args.surface or args.total != 255):
        p.error("--flashlight runs independently against the built core")
    if not args.flashlight and args.vsdevcmd is None:
        p.error("Set VSDEVCMD or pass --vsdevcmd with the path to VsDevCmd.bat")
    if not args.flashlight and args.sdk is None:
        p.error("Set LILSOURCE_SDK or pass --sdk with the Valve SDK src directory")
    if not args.flashlight:
        args.vsdevcmd = args.vsdevcmd.expanduser().resolve()
        args.sdk = args.sdk.expanduser().resolve()
    if args.release:
        if args.total != 255:
            p.error("Release tests require 255 parameters")
        args.surface = True
    if args.total not in (255, 256, 257):
        p.error("Choose 255, 256, or the negative control 257")
    game = game_root(args.game)
    sdk = args.sdk
    report = (
        BUILD
        / "engine-check"
        / ("flashlight" if args.flashlight else "release" if args.release else "surface" if args.surface else "constants")
    )
    report.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(prefix="LilEngine-", ignore_cleanup_errors=True) as tmp:
        root = Path(tmp)
        print("Isolated game:", root, flush=True)
        prepare(game, root)
        if args.flashlight:
            flashlight_scene(root)
        else:
            fields, samples = probe(game, root, args.total, sdk, args.vsdevcmd, args.release)
            from .lib import vcs
            from .lib.builtin import bind
            from .lib.profile_rows import capture

            readout = None
            if not args.surface:
                from .lib.paths import SHADERS

                vcs.configure(game, sdk)
                code = b"float4 tint:register(c6); float4 main():COLOR0{return float4(tint.xyz,1);}"
                readout = vcs.compile_shader(SHADERS / "surface_ps30.hlsl", "ps_3_0", {}, code=code)
            inputs = sorted((root / "garrysmod/materials/lilcheck").glob("*.vmt"))
            texts = [f.read_text() for f in inputs]
            records = capture(*compiler_environment(args.vsdevcmd), BUILD, texts)
            programs = vcs.unpack((BUILD / "reference_ps30.vcs").read_bytes())
            abi = (BUILD / "templates.bin").read_bytes()[:12].decode()
            key, packed, outputs = bind(abi, programs, texts, records, readout=readout)
            (root / "garrysmod/shaders/fxc" / (key + ".vcs")).write_bytes(packed)
            for f, text in zip(inputs, outputs, strict=True):
                f.write_text(text)
        binary = root / "bin/win64/gmod.exe"
        flags = "-language english -game garrysmod -insecure -noaddons -noworkshop -nojoy -novid -dev +developer 2 +mat_queue_mode 0 +volume 0 -windowed -w 640 -h 480 -condebug +sv_lan 1 +maxplayers 1 +map gm_flatgrass".split()
        if args.release:
            flags[flags.index("+developer") + 1] = "0"
            flags[flags.index("-w") + 1] = "960"
            flags[flags.index("-h") + 1] = "680"
        if args.flashlight:
            flags[flags.index("-w") + 1] = "800"
            flags[flags.index("-h") + 1] = "600"
            flags[0:0] = "+mp_flashlight 1 +r_flashlightdepthtexture 1 +r_shadowrendertotexture 1 +r_shadows 1".split()
        done = "beam_end.png" if args.flashlight else "lilcheck.txt"
        print("Running isolated client", flush=True)
        info = subprocess.STARTUPINFO()
        info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        info.wShowWindow = subprocess.SW_HIDE
        with subprocess.Popen([str(binary), *flags], cwd=root, startupinfo=info,
                              env=dict(os.environ, LILTOON_LOG="2")) as proc:
            try:
                for _ in range(145):
                    if proc.poll() is not None or (root / "garrysmod/data" / done).exists():
                        break
                    log = root / "garrysmod/console.log"
                    if log.exists() and b"ParseMaterialVars got more than" in log.read_bytes():
                        break
                    time.sleep(0.5)
            finally:
                if proc.poll() is None:
                    proc.terminate()
                proc.wait(timeout=15)
                # Let Chromium helpers release their local runtime copies before cleanup.
                time.sleep(2)
        for name in [
            "outline.tsv",
            "garrysmod/data/joint_demo.png",
            "garrysmod/data/p1_preview.png",
            "garrysmod/data/coverage_demo.png",
            "garrysmod/data/prepass_demo.png",
            "garrysmod/data/multi_demo.png",
            "garrysmod/data/keep.png",
            "garrysmod/data/discard.png",
            "garrysmod/data/one.png",
            "garrysmod/data/two.png",
            "garrysmod/console.log",
            "garrysmod/data/lilcheck.txt",
            "garrysmod/data/liltoon_diagnose.txt",
            "draw.tsv",
            "liltoon_logs/shader.log",
            "liltoon_logs/draws.log",
        ]:
            if (root / name).exists():
                shutil.copyfile(root / name, report / f"{args.total}-{Path(name).name}")
        print("Exit", proc.returncode, [x.name for x in root.glob("*.mdmp")])
        if args.flashlight:
            return verify_flashlight(root, report)
        if (root / "garrysmod/console.log").exists():
            errors = [
                line
                for line in (root / "garrysmod/console.log").read_text(errors="ignore").splitlines()
                if "ParseMaterialVars got more than" in line
            ]
            if errors:
                print(errors[-1])
                (report / f"{args.total}.json").write_text(
                    json.dumps(dict(total=args.total, accepted=False, error=errors[-1]))
                )
                if args.total > 256:
                    return
                raise RuntimeError(errors[-1])
        if args.release:
            diagnosis = (root / "garrysmod/data/liltoon_diagnose.txt").read_text(encoding="utf8")
            if not all(field in diagnosis for field in ("base=lilcheck/white", "fallback=lilcheck/native/one",
                                                         "alphaTest=true", "dlas_enabled=")) or "WARN" in diagnosis:
                raise RuntimeError("Material readback failed, see 255-liltoon_diagnose.txt")
            events = (root / "liltoon_logs/shader.log").read_text(errors="replace")
            draws = (root / "liltoon_logs/draws.log").read_text(errors="replace").splitlines()
            required = ("connect ready", "pack mounted", "hardware dx=", "texture id=", "features id=",
                        "registered=255 baseTexture=1 cutoff=0.3500 fallback=lilcheck/native/one")
            if not all(key in events for key in required) or " WARN " in events or "EXCEPTION " in events:
                raise RuntimeError("Unexpected shader diagnostics, see 255-shader.log")
            completed = [row for row in draws if " dynamic " in row and "done" in row and "main=" in row]
            if not completed or any("textures begin " + row.split()[2] + " " not in events for row in completed):
                raise RuntimeError("Cannot match dynamic draws to initialized materials in 255-draws.log")
            result = json.loads((root / "garrysmod/data/lilcheck.txt").read_text())
            result.update(total=args.total, release=True)
            if (
                result.get("values", [])[:2] != samples
                or result.get("shaders") != ["Gmod-lilToon"] * 8
                or not result.get("cutout_fallback")
            ):
                raise RuntimeError(f"Release VMT mismatch: {result}")
            if not all(result["counts"]) or any(
                max(abs(x - y) for x, y in zip(a, b)) > 3
                for a, b in zip(result["pixels"][:2], [[255, 99, 137], [137, 99, 255]], strict=True)
            ):
                raise RuntimeError(f"Unexpected release colors: {result}")
            from PIL import Image

            with Image.open(root / "garrysmod/data/p1_preview.png") as frame:
                rgb = frame.convert("RGB")
                ui = [rgb.getpixel((x, 14)) for x in (208, 232, 256)]
                result["vgui_before_after"] = ui
                if min(ui[0]) < 50 or any(max(abs(a-b) for a,b in zip(ui[0], color)) > 3 for color in ui[1:]):
                    raise RuntimeError(f"VGUI color changed across surface draws: {ui}")
            stock = result["stock"]
            if (
                len(stock) != len(result["pixels"])
                or stock[0] == result["clear"][0]
                or max(stock[0]) < 20
                or any(max(abs(a-b) for a,b in zip(stock[0], pixel)) > 3 for pixel in stock[1:])
            ):
                raise RuntimeError(f"Stock material changed across surface draws: {stock}")
            with Image.open(root / "garrysmod/data/joint_demo.png") as frame:
                colors = frame.convert("RGB").getcolors(65536)
                result["demo_colors"] = len(colors)
                if len(colors) < 64 or any(c == (255, 0, 255) and n > 16 for n, c in colors):
                    raise RuntimeError("Missing texture or blank joint demo")
            if result["pixels"][2] in ([7, 11, 19], [0, 0, 0], [255, 0, 255]):
                raise RuntimeError("Joint demo did not render")
            if (
                result["pixels"][6] == result["clear"][6]
                or result["pixels"][7] != result["clear"][7]
            ):
                raise RuntimeError(f"P1 transparent cutoff mismatch: {result['pixels'][6:]}")
            for name in ("coverage_demo", "prepass_demo", "multi_demo"):
                with Image.open(root / ("garrysmod/data/" + name + ".png")) as frame:
                    palette = frame.convert("RGB").getcolors(65536)
                    result[name + "_colors"] = len(palette)
                    if len(palette) < 32 or any(c == (255, 0, 255) and n > 16 for n, c in palette):
                        raise RuntimeError("Blank or missing texture: " + name)
            if any("Gmod-lilToon:" in line and "Gmod-lilToon: mounted " not in line
                   for line in (root / "garrysmod/console.log").read_text(errors="ignore").splitlines()):
                raise RuntimeError("Unexpected shader warning")
            print(result)
            (report / "255.json").write_text(json.dumps(result, indent=2))
            return
        if not (root / "draw.tsv").exists():
            raise RuntimeError("No draw. See isolated client log.")
        draw = (root / "draw.tsv").read_text().splitlines()
        rows = [list(map(float, x.split())) for x in draw]
        result = json.loads((root / "garrysmod/data/lilcheck.txt").read_text())
        result.update(
            total=args.total,
            native_readback=all(v in rows for v in samples),
            lua_readback=result.get("values") == samples,
            fields=[254] + fields,
            draws=rows,
            production_ps=args.surface,
        )
        result["packing"] = (root / "outline.tsv").read_text().splitlines()
        print(result)
        if (
            not all(values in rows for values in samples)
            or result.get("shaders") != ["Gmod-lilToon"] * 2
        ):
            raise RuntimeError("VMT or dynamic constant mismatch")
        if args.total == 255 and not result["lua_readback"]:
            raise RuntimeError("Lua getter mismatch")
        if not {"1 0 1.000", "1 1 2.000"}.issubset(result["packing"]):
            raise RuntimeError("Packed parameters mismatch")
        expected = [[255, 99, 137], [137, 99, 255]]
        if not all(
            len(row) == 3 and max(abs(a - b) for a, b in zip(row, ref)) <= 3
            for row, ref in zip(result["pixels"], expected, strict=True)
        ):
            raise RuntimeError("Unexpected RGB readback")
        (report / f"{args.total}.json").write_text(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
