"""Manage the optional local Win64 runtime and produce opt-in content manifests."""

import argparse
import hashlib
import json
import re
import subprocess
from pathlib import Path
from uuid import uuid4

from lib.paths import BUILD, ROOT, game_root

MODULE = "gmcl_liltoon_runtime_win64.dll"
SCHEDULER = ROOT / "runtime/material_runtime/lua/liltoon/runtime.lua"
AUTORUN = "garrysmod/addons/liltoon_material_runtime/lua/autorun/client/00_liltoon_runtime.lua"
FILES = {
    "garrysmod/lua/bin/" + MODULE: BUILD / "material-addon" / MODULE,
    "garrysmod/lua/liltoon/runtime.lua": SCHEDULER,
    AUTORUN: SCHEDULER,
}
LEDGER = "artifacts/lilsource/material-runtime-v1.json"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def checked(root, key):
    p = root / key
    if not p.is_relative_to(root) or p.resolve() != p:
        raise ValueError(f"Unsafe path {p}")
    return p


def manifest(addon, prefix):
    owner = addon.name
    for identifier in (owner, prefix):
        if not re.fullmatch(r"[a-z0-9_]{2,64}", identifier):
            raise ValueError(identifier)
    mats = checked(addon, "materials")
    folder = checked(mats, prefix)
    rows = []
    for file in sorted(folder.rglob("*.vmt")):
        rel = file.relative_to(folder)
        key = rel.with_suffix("").as_posix()
        if (
            not key.startswith((owner + "/", owner + "_"))
            or len(key) > 180
            or not re.fullmatch("[a-z0-9_/]+", key)
        ):
            raise ValueError(key)
        native = checked(mats, rel).read_bytes()
        enhanced = checked(folder, rel).read_bytes()
        for data, types in (
            (native, b"VertexLitGeneric|UnlitGeneric"),
            (enhanced, b"Gmod-lilToon"),
        ):
            if (
                not re.match(rb'\s*"(?:' + types + rb')"\s*\{', data)
                or b'"$basetexture"' not in data.lower()
                or b"#" in data
                or len(data) > 65536
            ):
                raise ValueError(key)
        rows.append(f"{key} {sha(native)} {sha(enhanced)}")
    if not 1 <= len(rows) <= 512:
        raise ValueError("Need 1 to 512 VMT pairs")
    return (f"{prefix} {len(rows)}\n" + "\n".join(rows) + "\n").encode("ascii")


def put(path, data):
    if data is None:
        path.unlink(missing_ok=True)
        return
    path.parent.mkdir(exist_ok=True, parents=True)
    temp = path.with_name(path.name + "." + uuid4().hex)
    try:
        temp.write_bytes(data)
        temp.replace(path)
    finally:
        temp.unlink(missing_ok=True)


def manage(action, game):
    receipt = checked(game, LEDGER)
    old = json.loads(receipt.read_bytes()) if receipt.exists() else {}
    # The first release registered just the DLL and the explicit include path.
    if old and set(old) not in (set(FILES), set(FILES) - {AUTORUN}):
        raise ValueError("Unexpected receipt")
    plan = {}
    for key, src in FILES.items():
        dst = checked(game, key)
        if dst.exists() and old.get(key) != sha(dst.read_bytes()):
            raise RuntimeError("Unmanaged or modified file: " + str(dst))
        if action == "status":
            print(key, "installed" if dst.exists() else "absent")
            continue
        plan[dst] = src.read_bytes() if action == "install" else None
    if action == "status":
        return
    if any(
        name in subprocess.check_output(["tasklist", "/FO", "CSV", "/NH"]).lower()
        for name in (b'"gmod.exe"', b'"hl2.exe"', b'"srcds.exe"')
    ):
        raise RuntimeError("Exit GMod first")
    plan[receipt] = (
        json.dumps({key: sha(plan[game / key]) for key in FILES}, indent=2).encode()
        if action == "install"
        else None
    )
    previous = {}
    try:
        for dst, raw in plan.items():
            before = dst.read_bytes() if dst.exists() else None
            if before == raw:
                continue
            previous[dst] = before
            put(dst, raw)
            if (dst.read_bytes() if dst.exists() else None) != raw:
                raise RuntimeError(dst)
    except BaseException:
        for dst, before in reversed(previous.items()):
            put(dst, before)
        raise
    print(action, len(previous), "files including receipt")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["install", "uninstall", "status", "manifest"])
    parser.add_argument("--game", type=Path)
    parser.add_argument("--addon", type=Path)
    parser.add_argument("--prefix")
    args = parser.parse_args()
    if args.action == "manifest":
        if not args.addon or not args.prefix:
            parser.error("provide --addon and --prefix")
        addon = args.addon.resolve()
        data = manifest(addon, args.prefix)
        path = checked(addon, "liltoon_v1.txt")
        put(path, data)
        print(path, len(data.splitlines()) - 1)
    else:
        manage(args.action, game_root(args.game))
