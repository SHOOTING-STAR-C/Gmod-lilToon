"""Inspect the compiled DX9 programs; this is a static check, not GPU timing."""

import argparse
import ctypes as c
import json
import re
from pathlib import Path

from lib.contract import (
    COMPACT_START,
    JOINT_START,
    MULTI_START,
    OUTLINE_EXT,
    P1_OFFSET,
    P1_START,
    PS_COUNT,
    PS_OUTLINE,
    STYLE_START,
    style_samplers,
    surface_options,
)
from lib.paths import BUILD, PAYLOAD, game_root
from lib.vcs import blob_bytes, unpack
from lib.ps32 import ALLOWED, inspect, live_rows, link, AMBIENT


def disassemble(fn, code):
    blob = c.c_void_p()
    if fn(code, len(code), 0, None, c.byref(blob)) < 0 or not blob:
        raise RuntimeError("D3DDisassemble failed")
    try:
        return blob_bytes(blob).decode()
    finally:
        methods = c.cast(blob, c.POINTER(c.POINTER(c.c_void_p))).contents
        c.WINFUNCTYPE(c.c_ulong, c.c_void_p)(methods[2])(blob)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--payload", type=Path, default=PAYLOAD)
    parser.add_argument("--game", type=Path)
    args = parser.parse_args()
    fn = c.WinDLL(str(game_root(args.game) / "bin/win64/d3dcompiler_47.dll")).D3DDisassemble
    fn.argtypes = [c.c_void_p, c.c_size_t, c.c_uint, c.c_char_p, c.POINTER(c.c_void_p)]
    fn.restype = c.c_long
    path = args.payload / "garrysmod/shaders/fxc/lilsrc_surface_ps30.vcs"
    programs = unpack(path.read_bytes(), token=0xFFFF0300)
    for slot, code in programs.items():
        if not inspect(code)[0] <= ALLOWED:
            raise ValueError(f"Shared slot {slot} exceeds the engine cache")
    # The runtime ships only shared slots. Check every offline template as well.
    programs = unpack((BUILD / "reference_ps30.vcs").read_bytes(), count=PS_COUNT, token=0xFFFF0300)
    stats = []
    for index, raw in programs.items():
        parsed = inspect(raw)
        live = live_rows(index, parsed[0])
        fixed = dict.fromkeys(parsed[0].difference(AMBIENT, live), (0,) * 4)
        code = link(parsed, live, fixed)
        asm = disassemble(fn, code)
        if not inspect(code)[0] <= ALLOWED:
            raise ValueError(f"PS {index} exceeds the engine cache")
        used = [int(i) for i in re.findall(r"dcl_\w+ s(\d+)", asm)]
        if len(used) != len(set(used)) or any(i >= 16 for i in used):
            raise ValueError(f"PS {index} sampler overflow: {used}")
        table = {}
        base = index - P1_OFFSET if index >= P1_START else index
        fetches = len(re.findall(r"\btexld", asm))
        if P1_START <= index < PS_COUNT:
            old = stats[base]
            if sorted(used) != old["samplers"] or fetches > old["texture_instructions"]:
                raise ValueError(
                    f"Coverage PS {index} adds texture instructions or changes samplers vs {base}"
                )
        if index < PS_COUNT and base >= STYLE_START and base != OUTLINE_EXT:
            table = style_samplers(surface_options(index))
            if set(used) != set(table):
                raise ValueError(f"PS {index} compiled {used}, expected {table}")
        if index < PS_COUNT and base in (PS_OUTLINE, OUTLINE_EXT) and sorted(used) != [0, 1, 2]:
            raise ValueError("Unexpected hull sampler bindings")
        match = re.search(r"approximately (\d+) instruction", asm)
        stats.append(
            {
                "index": index,
                "samplers": sorted(used),
                "texture_instructions": fetches,
                "discard_instructions": asm.count("texkill"),
                "slots": int(match[1]),
                "bytes": len(code),
                "bindings": {f"s{i}": table[i] for i in sorted(table)},
            }
        )
    BUILD.mkdir(exist_ok=True)
    (BUILD / "ps_budget.json").write_text(json.dumps(stats, indent=2), encoding="utf8")
    for name, rows in (
        ("prior", stats[:PS_OUTLINE]),
        ("outline", stats[PS_OUTLINE:STYLE_START]),
        ("style", stats[STYLE_START:COMPACT_START]),
        ("compact", stats[COMPACT_START:JOINT_START]),
        ("joint", stats[JOINT_START:OUTLINE_EXT]),
        ("ink", stats[OUTLINE_EXT:MULTI_START]),
        ("multi", stats[MULTI_START:P1_START]),
        ("coverage", stats[P1_START:]),
    ):
        print(
            name,
            len(rows),
            "programs; max samplers",
            max(len(x["samplers"]) for x in rows),
            "estimated instruction range",
            min(x["slots"] for x in rows),
            max(x["slots"] for x in rows),
        )


if __name__ == "__main__":
    main()
