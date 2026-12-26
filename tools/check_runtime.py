"""Load only our own shader in this standalone process and inspect its public SDK registration."""

import argparse
import hashlib
import json
import os
from pathlib import Path

from lib.contract import VS_COUNT, parameters
from lib.builtin import OUTLINES, pack_name
import re
from lib.paths import BUILD as build
from lib.paths import PAYLOAD, ROOT, game_root
from lib.registration import validate_release, verify
from lib.vcs import unpack
from lib.ps32 import ALLOWED, inspect

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument(
    "--installed", action="store_true", help="Verify the game files against the selected payload"
)
parser.add_argument("--game", type=Path)
parser.add_argument("--payload", type=Path, default=PAYLOAD)
args = parser.parse_args()
if not __debug__:
    raise SystemExit("Run without -O so all checks are active")
game = game_root(args.game)
payload = args.payload.resolve()
runtime = game if args.installed else payload
build.mkdir(exist_ok=True)
os.chdir(build)
relative = "bin/win64/game_shader_dx9.dll"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


assert digest(runtime / relative) == digest(payload / relative)
expected = parameters()
validate_release(expected)
n = verify(game, runtime / relative, expected)
report = dict(
    native=digest(runtime / relative),
    interface="ShaderDLL004",
    shaders=["Gmod-lilToon"],
    custom=len(expected),
    total=n,
    engine_draw_verified=False,
    programs={},
)
for name, size, token in (
    ("model_vs30", VS_COUNT, 0xFFFE0300),
    ("geometry_vs30", VS_COUNT, 0xFFFE0300),
    ("flashlight_ps30", 1, 0xFFFF0300),
    ("surface_ps30", None, 0xFFFF0300),
):
    path = "garrysmod/shaders/fxc/lilsrc_" + name + ".vcs"
    b = (runtime / path).read_bytes()
    assert digest(runtime / path) == digest(payload / path)
    entries = unpack(b, count=size, token=token)
    if name == "flashlight_ps30":
        assert inspect(entries[0])[0] <= ALLOWED
    if name == "surface_ps30":
        # Slots 1..4 are reserved for shared outlines. Every other slot
        # must be referenced by a compiled built-in demo.
        visited = set(range(1 + len(OUTLINES)))
        demos = sorted((payload / "garrysmod/materials/lilsource").glob("*.vmt"))
        assert len(demos) == 8
        header = (build / "addon_abi.inc").read_text(encoding="ascii")
        abi = re.search(r'#define LIL_ADDON_ABI "([0-9a-f]{12})"', header)
        core_key = re.search(r'#define LIL_CORE_KEY "(glt_[0-9a-f]{12}_[0-9a-f]{16}_ps30)"', header)
        assert abi and core_key, "missing generated addon ABI"
        for demo in demos:
            wire = re.search(r"\|d1\|([0-9a-f]{16})\|(glt_([0-9a-f]{12})_\w+)", demo.read_text())
            assert wire and wire[3] == abi[1] and wire[2] == core_key[1], demo
            assert wire[2] == pack_name(wire[3], b), demo
            main, pre = int(wire[1][4:8], 16), int(wire[1][12:], 16)
            assert main > len(OUTLINES) and (not pre or pre > len(OUTLINES))
            visited.update((main, pre))
        assert visited == set(entries)
        for index, code in entries.items():
            assert inspect(code)[0] <= ALLOWED, index
    report["programs"][name] = len(entries)
print(json.dumps(report))
receipt = (
    "installed_check.json"
    if args.installed
    else ("library_check.json" if payload == ROOT / "payload" else "staging_check.json")
)
(build / receipt).write_text(json.dumps(report, indent=2))
