"""Load only our own shader in this standalone process and inspect its public SDK registration."""

import argparse
import hashlib
import json
import os
from pathlib import Path

from lib.contract import PS_COUNT, VS_COUNT, parameters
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
    ("surface_ps30", PS_COUNT, 0xFFFF0300),
):
    path = "garrysmod/shaders/fxc/lilsrc_" + name + ".vcs"
    b = (runtime / path).read_bytes()
    assert digest(runtime / path) == digest(payload / path)
    entries = unpack(b, count=size if name == "model_vs30" else None, token=token)
    if name == "surface_ps30":
        assert len(entries) >= size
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
