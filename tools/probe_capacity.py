"""Build an isolated expanded registration table. Run as python -m tools.probe_capacity."""

import argparse
import json
import os
import shutil
from pathlib import Path

from build import compile_library

from .lib.contract import parameters
from .lib.paths import BUILD, NATIVE, VSDEVCMD, game_root
from .lib.registration import BUILTINS, verify


def expanded(total):
    start = len(BUILTINS) + len(parameters())
    if total <= start:
        raise ValueError(f"Use --total greater than {start}")
    types = (("FLOAT", "1.5"), ("INTEGER", "2"), ("TEXTURE", ""), ("VEC4", "[1 0 1 0]"))
    lines = [(NATIVE / "parameters.inc").read_text(encoding="utf8")]
    for i in range(start, total):
        kind, default = types[i % len(types)]
        lines.append(
            f'SHADER_PARAM(PROBE{i}, SHADER_PARAM_TYPE_{kind}, "{default}", "SDK capacity check")'
        )
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--total", type=int, default=1024)
    parser.add_argument("--game", type=Path)
    parser.add_argument("--sdk", type=Path, default=os.environ.get("LILSOURCE_SDK"))
    parser.add_argument("--vsdevcmd", type=Path, default=VSDEVCMD)
    args = parser.parse_args()
    game = game_root(args.game)
    sdk = (args.sdk or game / "artifacts/gf2_native/valve-sdk/src").resolve()
    text = expanded(args.total)
    root = BUILD / "capacity-probe"
    root.mkdir(parents=True, exist_ok=True)
    source = shutil.copytree(NATIVE, root / "src", dirs_exist_ok=True)
    (source / "parameters.inc").write_text(text, encoding="utf8")
    compiler = args.vsdevcmd.resolve()
    os.chdir(root)
    compile_library(sdk, compiler, root, root, source=source)
    total = verify(game, root / "game_shader_dx9.dll", parameters(text))
    result = dict(
        total=total,
        production=len(BUILTINS) + len(parameters()),
        last_index=total - 1,
        interface="ShaderDLL004",
        engine_draw_verified=False,
    )
    (root / "report.json").write_text(json.dumps(result, indent=2))
    print(json.dumps(result))


if __name__ == "__main__":
    main()
