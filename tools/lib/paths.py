"""Paths shared by the build, converter, previews and deployment checks."""

import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
NATIVE = ROOT / "src/native"
SHADERS = ROOT / "src/shaders"
MATERIALS = ROOT / "src/materials"
BUILD = Path(os.environ.get("LILSOURCE_BUILD", ROOT / "build")).resolve()
MEDIA = ROOT / "docs/media"
PAYLOAD = Path(os.environ.get("LILSOURCE_PAYLOAD", ROOT / "payload")).resolve()
LILSOURCE_SDK = Path(os.environ["LILSOURCE_SDK"]).expanduser() if os.environ.get("LILSOURCE_SDK") else None
VSDEVCMD = Path(os.environ["VSDEVCMD"]).expanduser() if os.environ.get("VSDEVCMD") else None


def game_root(explicit=None):
    override = explicit or os.environ.get("LILSOURCE_GAME")
    candidates = [Path(override).resolve()] if override else ROOT.parents
    for directory in candidates:
        if not (directory / "garrysmod/gameinfo.txt").is_file():
            continue
        if any(
            (directory / exe).is_file()
            for exe in ("gmod_win64.exe", "bin/win64/gmod.exe", "bin/win64/gmod_win64.exe")
        ):
            return directory
    raise FileNotFoundError("Set LILSOURCE_GAME to a Windows x64 GarrysMod directory")
