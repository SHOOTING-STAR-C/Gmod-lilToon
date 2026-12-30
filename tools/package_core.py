"""Assemble just the public native shader and demo addon for local installation."""

import hashlib
import json
import os
import re
import subprocess
import sys
import urllib.request
import zipfile
from pathlib import Path

from lib.paths import BUILD, PAYLOAD, ROOT

SWITCHER_URL = (
    "https://github.com/SHOOTING-STAR-C/Gmod-ShaderSwitcher/"
    "releases/download/v0.2.1/ShaderSwitcher.exe"
)
SWITCHER_SHA256 = "834b9a0e98e8c048919f0dd1dcdd83d4b5edb7725feea856267effcd3d2fa29b"


def shader_switcher():
    """Ship the verified standalone binary in releases, build local changes for development."""
    if not os.environ.get("SHADER_SWITCHER_SOURCE") and os.environ.get("LILSOURCE_VERSION", "").strip().startswith("v"):
        target = BUILD / "ShaderSwitcher.exe"
        if target.is_file() and hashlib.sha256(target.read_bytes()).hexdigest() == SWITCHER_SHA256:
            return target
        request = urllib.request.Request(SWITCHER_URL, headers={"User-Agent": "Gmod-lilToon-packager"})
        with urllib.request.urlopen(request, timeout=90) as response:
            data = response.read()
        if hashlib.sha256(data).hexdigest() != SWITCHER_SHA256:
            raise RuntimeError("ShaderSwitcher.exe checksum mismatch")
        target.write_bytes(data)
        return target

    source = Path(os.environ.get("SHADER_SWITCHER_SOURCE", ROOT.parent / "ShaderSwitcher")).resolve()
    if not (source / "src/manager.rs").is_file():
        raise SystemExit("Set SHADER_SWITCHER_SOURCE to the ShaderSwitcher 0.2+ source directory")
    target = source / "target"
    subprocess.run(
        ["cargo", "build", "--release", "--locked", "--target-dir", str(target)],
        cwd=source,
        check=True,
    )
    return target / "release/shader-switcher.exe"


def author_documents():
    """Return (archive name, bytes) pairs shipped in the author package."""
    author_docs = "材质开发文档/"
    guide = (ROOT / "docs/model-author.md").read_text(encoding="utf8")
    guide = re.sub(r"\]\(([\w-]+\.md)\)", r"](docs/\1)", guide).encode("utf8")
    entries = [(author_docs + "README.md", guide)]
    for source, name in (
        (ROOT / "docs/vmt-fallback.md", author_docs + "vmt-fallback.md"),
        (ROOT / "docs/addon-vcs.md", author_docs + "addon-vcs.md"),
    ):
        entries.append((name, source.read_bytes()))
    for file in sorted((ROOT / "docs").rglob("*")):
        if (
            file.is_file()
            and file.name != "model-author.md"
            and ROOT / "docs/internal" not in file.parents
            and file.suffix.lower() in {".md", ".csv"}
        ):
            name = author_docs + "docs/" + file.relative_to(ROOT / "docs").as_posix()
            entries.append((name, file.read_bytes()))
    for file in sorted((ROOT / "src/materials").glob("*.vmt")):
        entries.append((author_docs + "src/materials/" + file.name, file.read_bytes()))
    entries.append(
        (author_docs + "manager/README_使用说明.md", (ROOT / "manager/README_使用说明.md").read_bytes())
    )
    return entries


def package_manager(archive, version_file):
    """Keep management tools separate from the raw game layout."""
    folder = ROOT / "manager"
    setup = archive.with_name("Gmod-lilToon-setup.zip")
    source = [
        (archive, archive.name),
        (archive.with_suffix(".sha256.json"), archive.with_suffix(".sha256.json").name),
        (shader_switcher(), "ShaderSwitcher.exe"),
    ]
    source.extend(
        (folder / name, name)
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
    source.append((version_file, version_file.name))
    temp = setup.with_suffix(".tmp")
    with zipfile.ZipFile(temp, "w", compression=zipfile.ZIP_DEFLATED) as package:
        for file, name in source:
            package.write(file, name)
    with zipfile.ZipFile(temp) as package:
        if package.testzip() or any(
            package.read(name) != file.read_bytes() for file, name in source
        ):
            raise RuntimeError("Manager package verification failed")
    temp.replace(setup)
    setup.with_suffix(".sha256").write_text(
        f"{hashlib.sha256(setup.read_bytes()).hexdigest()}  {setup.name}\n", encoding="ascii"
    )
    print(setup)


def package_author(out):
    """Bundle the standalone author compiler with the material author docs."""
    tool = BUILD / "liltoon-vcs.exe"
    schema = BUILD / "packed.schema.json"
    if not (tool.is_file() and schema.is_file()):
        raise SystemExit(
            "Author package needs build/liltoon-vcs.exe and packed.schema.json; "
            "run python -B build.py --author first"
        )
    archive = out / "Gmod-lilToon-author.zip"
    documents = author_documents()
    files = [
        ("liltoon-vcs.exe", tool),
        ("Compile_Gmod_lilToon.cmd", ROOT / "tools/author/Compile_Gmod_lilToon.cmd"),
        ("packed.schema.json", schema),
    ]
    for name in ("LICENSE", "LICENSE-lilToon.txt", "LICENSE-Valve-SDK.txt"):
        files.append((name, ROOT / name))
    temp = archive.with_suffix(".tmp")
    with zipfile.ZipFile(temp, "w", compression=zipfile.ZIP_DEFLATED) as package:
        for name, data in documents:
            package.writestr(name, data)
        for name, file in files:
            package.write(file, name)
    with zipfile.ZipFile(temp) as package:
        if package.testzip() or any(
            package.read(name) != data for name, data in documents
        ) or any(package.read(name) != file.read_bytes() for name, file in files):
            raise RuntimeError("Author package verification failed")
    temp.replace(archive)
    archive.with_suffix(".sha256").write_text(
        f"{hashlib.sha256(archive.read_bytes()).hexdigest()}  {archive.name}\n", encoding="ascii"
    )
    print(archive)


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
        "garrysmod/shaders/fxc/lilsrc_geometry_vs30.vcs",
        "garrysmod/shaders/fxc/lilsrc_flashlight_ps30.vcs",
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
    package_author(out)


if __name__ == "__main__":
    main()
