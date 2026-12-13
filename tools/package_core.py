"""Assemble just the public native shader and demo addon for local installation."""

import hashlib
import json
import os
import re
import subprocess
import sys
import zipfile

from lib.paths import BUILD, PAYLOAD, ROOT


def package_manager(archive, version_file):
    """Keep management tools separate from the raw game layout."""
    folder = ROOT / "manager"
    setup = archive.with_name("Gmod-lilToon-setup.zip")
    source = [archive, archive.with_suffix(".sha256.json")]
    source.extend(
        folder / name
        for name in (
            "manage.ps1",
            "README_使用说明.md",
            "01-一键安装.cmd",
            "02-一键打开.cmd",
            "03-一键关闭.cmd",
            "04-一键卸载.cmd",
            "05-查看状态.cmd",
            "06-检查更新.cmd",
        )
    )
    source.append(version_file)
    temp = setup.with_suffix(".tmp")
    with zipfile.ZipFile(temp, "w", compression=zipfile.ZIP_DEFLATED) as package:
        for file in source:
            package.write(file, file.name)
    with zipfile.ZipFile(temp) as package:
        if package.testzip() or any(package.read(f.name) != f.read_bytes() for f in source):
            raise RuntimeError("Manager package verification failed")
    temp.replace(setup)
    setup.with_suffix(".sha256").write_text(
        f"{hashlib.sha256(setup.read_bytes()).hexdigest()}  {setup.name}\n", encoding="ascii"
    )
    print(setup)


def main():
    subprocess.run(
        [sys.executable, "-B", str(ROOT / "tools/check_runtime.py"), "--payload", str(PAYLOAD)],
        check=True,
    )
    addon = "garrysmod/addons/lilsource_core/"
    files = {}
    for rel in (
        "bin/win64/game_shader_dx9.dll",
        "garrysmod/shaders/fxc/lilsrc_model_vs30.vcs",
        "garrysmod/shaders/fxc/lilsrc_surface_ps30.vcs",
    ):
        files[rel] = PAYLOAD / rel
    for rel in ("README_使用说明.md", "lua/autorun/client/lilsource_status.lua"):
        files[addon + rel] = ROOT / "runtime/lilsource_core" / rel
    for name in (
        "demo.vmt",
        "surface_demo.vmt",
        "layers_demo.vmt",
        "style_demo.vmt",
        "joint_demo.vmt",
        "multi_demo.vmt",
        "coverage_demo.vmt",
        "prepass_demo.vmt",
        "bands.vtf",
        "flow.vtf",
        "shade.vtf",
        "orbit.vtf",
        "cap.vtf",
        "mask.vtf",
        "surface.vtf",
        "weave.vtf",
    ):
        rel = "materials/lilsource/" + name
        files[addon + rel] = PAYLOAD / "garrysmod" / rel
    for name in ("LICENSE", "LICENSE-lilToon.txt", "LICENSE-Valve-SDK.txt"):
        files[addon + name] = ROOT / name
    out = BUILD / "dist"
    out.mkdir(parents=True, exist_ok=True)
    version = os.environ.get("LILSOURCE_VERSION", "0.0.0-dev").strip()
    if not re.fullmatch(r"(?:v\d+\.\d+\.\d+|0\.0\.0-dev)", version):
        raise SystemExit("LILSOURCE_VERSION must be a vMAJOR.MINOR.PATCH release tag")
    version_file = out / "Gmod-lilToon-version.txt"
    version_file.write_text(version + "\n", encoding="utf8")
    files[addon + "Gmod-lilToon-version.txt"] = version_file
    archive = out / "Gmod-lilToon-core.zip"
    manifest = {}
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED) as package:
        for rel, path in sorted(files.items()):
            data = path.read_bytes()
            package.writestr(rel, data)
            manifest[rel] = hashlib.sha256(data).hexdigest()
    with zipfile.ZipFile(archive) as package:
        if any(
            hashlib.sha256(package.read(rel)).hexdigest() != sha for rel, sha in manifest.items()
        ):
            raise RuntimeError("Archive integrity failure")
    archive.with_suffix(".sha256.json").write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf8"
    )
    print(archive)
    package_manager(archive, version_file)


if __name__ == "__main__":
    main()
