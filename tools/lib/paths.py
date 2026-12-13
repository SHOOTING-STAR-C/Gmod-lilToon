"""Paths shared by the build, converter, previews and deployment checks."""

import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
NATIVE = ROOT / "src/native"
SHADERS = ROOT / "src/shaders"
MATERIALS = ROOT / "src/materials"
BUILD = ROOT / "build"
MEDIA = ROOT / "docs/media"
PAYLOAD = Path(os.environ.get("LILSOURCE_PAYLOAD", ROOT / "payload")).resolve()
VSDEVCMD = Path(os.environ.get("VSDEVCMD", r"E:\software\GF2BuildTools\Common7\Tools\VsDevCmd.bat"))


def game_root(explicit=None):
    override = explicit or os.environ.get("LILSOURCE_GAME")
    candidates = [Path(override).resolve()] if override else ROOT.parents
    for directory in candidates:
        if (directory / "bin/win64/gmod.exe").is_file():
            return directory
    raise FileNotFoundError("Set LILSOURCE_GAME to a Windows x64 GarrysMod directory")
