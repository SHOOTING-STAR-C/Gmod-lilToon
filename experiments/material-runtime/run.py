"""Run a synthetic two-material test in a private copy of GMod. Never install."""

import json
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from compile_lab import HERE, MODULE, OUT
from verify import MODES, verify

from tools.check_engine import prepare
from tools.lib.paths import PAYLOAD, game_root


def make_mesh(game, root):
    gm = root / "garrysmod"
    src = root / "inputs"
    src.mkdir()
    head = 'version 1\nnodes\n0 "root" -1\nend\nskeleton\ntime 0\n0 0 0 0 0 0 0\nend\n'
    tris = []
    for name, lo, hi in [("target", -18, 0), ("control", 0, 18)]:
        for pts in [[(lo, -16), (lo, 16), (hi, 16)], [(lo, -16), (hi, 16), (hi, -16)]]:
            tris.append(name)
            for y, z in pts:
                tris.append(f"0 0 {y} {z} -1 0 0 .5 .5 1 0 1")
    (src / "mesh.smd").write_text(head + "triangles\n" + "\n".join(tris) + "\nend\n")
    (src / "ref.smd").write_text(head)
    qc = src / "test.qc"
    qc.write_text(
        '$modelname "lt_lab/test.mdl"\n$body body "mesh.smd"\n$cdmaterials "lt_lab/"\n$sequence idle "ref.smd"\n$texturegroup skinfamilies\n{\n { "target" }\n { "alt" }\n}\n'
    )
    with (OUT / "studiomdl.log").open("wb") as out:
        subprocess.run(
            [game / "bin/studiomdl.exe", "-game", gm, qc],
            cwd=src,
            stdout=out,
            stderr=out,
            check=True,
        )
    target = gm / "materials/lt_lab"
    target.mkdir(parents=True)
    tex = (PAYLOAD / "garrysmod/materials/lilsource/mask.vtf").read_bytes()
    (target / "white.vtf").write_bytes(tex[:80] + bytes([255]) * (len(tex) - 80))
    for name, color in [
        ("target", "0.9 0.02 0.03"),
        ("control", "0.02 0.03 0.9"),
        ("alt", "0.9 0.9 0.03"),
        ("candidate", "0.02 0.9 0.03"),
    ]:
        shader = "Gmod-lilToon" if name == "candidate" else "VertexLitGeneric"
        body = f'"{shader}"\n{{\n"$model" "1"\n"$basetexture" "lt_lab/white"\n"$nocull" "1"\n"$color2" "[{color}]"\n}}\n'
        if name == "candidate":
            body = body.replace(
                '"$color2" "[0.02 0.9 0.03]"',
                '"$asunlit" "1"\n"$useshadow" "0"\n"$maincolor" "[0.02 0.9 0.03 1]"',
            )
        if name in ("target", "candidate"):
            body = body.replace("}", '"Proxies" { "LTFixture" { } }\n}')
        (target / (name + ".vmt")).write_text(body)


def launch(root, mode):
    log = OUT / mode
    log.mkdir(exist_ok=True)
    for prior in log.glob("lt_*"):
        if prior.suffix in (".txt", ".png"):
            prior.unlink()
    gm = root / "garrysmod"
    data = gm / "data"
    res = data / "lt_result.txt"
    assert not res.exists()
    (root / "lt_lab_offline.marker").write_text(mode)
    (gm / "lua/autorun/client/lt_lab.lua").write_text(
        "local mode='" + mode + "'\n" + (HERE / "client.lua").read_text(encoding="utf8"),
        encoding="utf8",
    )
    flags = "-game garrysmod -language english -insecure -noaddons -noworkshop -nojoy -novid -dev +developer 0 +volume 0 +fps_max 60 -windowed -w 640 -h 540 -condebug +sv_lan 1 +maxplayers 1".split()
    if mode == "enabled":
        flags += ["+mat_queue_mode", "0"]
    flags += ["+map", "gm_flatgrass"]
    info = subprocess.STARTUPINFO()
    info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    info.wShowWindow = subprocess.SW_HIDE
    print("Starting", mode, flush=True)
    with subprocess.Popen(
        [root / "bin/win64/gmod.exe", *flags], cwd=root, startupinfo=info
    ) as child:
        try:
            for _ in range(1050):
                if child.poll() is not None or res.exists():
                    break
                if (
                    mode == "loss"
                    and (data / "lt_request.txt").exists()
                    and not (data / "lt_ack.txt").exists()
                ):
                    (gm / "shaders/fxc/lilsrc_surface_ps30.vcs").unlink()
                    (data / "lt_ack.txt").write_text("done")
                time.sleep(0.1)
        finally:
            if child.poll() is None:
                child.terminate()
            child.wait(timeout=15)
            time.sleep(1)
    for file in [gm / "console.log", *data.glob("lt_*")]:
        if file.is_file():
            shutil.copyfile(file, log / file.name)
    if not res.exists():
        raise RuntimeError(f"test stopped ({child.returncode}), inspect {log}")
    meta = json.loads(res.read_text(encoding="utf8"))
    for file in data.glob("lt_*"):
        if file.is_file():
            file.unlink()
    print({k: v for k, v in meta.items() if k != "frames"}, flush=True)
    if meta.get("error"):
        raise RuntimeError(meta["error"])


def check_idle():
    running = subprocess.check_output(["tasklist", "/FO", "CSV", "/NH"]).lower()
    assert all(b'"' + name + b'.exe"' not in running for name in [b"gmod", b"hl2", b"srcds"])


def main():
    game = game_root()
    check_idle()
    with tempfile.TemporaryDirectory(prefix="LTMaterial-", ignore_cleanup_errors=True) as temp:
        root = Path(temp)
        prepare(game, root)
        make_mesh(game, root)
        dest = root / "garrysmod/lua/bin"
        dest.mkdir(exist_ok=True)

        (root / "garrysmod/lua/autorun/client").mkdir(exist_ok=True, parents=True)
        folder = root / "garrysmod/materials/lt_lab"
        candidate = (folder / "candidate.vmt").read_bytes()
        vcs = Path("garrysmod/shaders/fxc/lilsrc_surface_ps30.vcs")
        for mode in sys.argv[1:] or MODES:
            check_idle()
            assert mode in MODES
            dll = root / "bin/win64/game_shader_dx9.dll"
            if mode != "absent":
                shutil.copyfile(PAYLOAD / "bin/win64/game_shader_dx9.dll", dll)
            elif dll.exists():
                dll.unlink()
            if mode != "nomodule":
                shutil.copyfile(MODULE, dest / MODULE.name)
            elif (dest / MODULE.name).exists():
                (dest / MODULE.name).unlink()
            shutil.copyfile(PAYLOAD / vcs, root / vcs)
            (folder / "candidate.vmt").write_bytes(candidate)
            if mode == "broken":
                shutil.copyfile(folder / "control.vmt", folder / "candidate.vmt")
            launch(root, mode)
            verify(mode)
            print("PASS", mode, flush=True)


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("requires assertions")
    main()
