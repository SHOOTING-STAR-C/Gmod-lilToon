"""Check a generated addon against independent PS32 links from the original VMTs."""
import argparse
import json
import re
from pathlib import Path

from .lib.builtin import pack_name
from .lib.packed import pack
from .lib.paths import BUILD, PAYLOAD, VSDEVCMD
from .lib.profile_rows import capture
from .lib.ps32 import ALLOWED, AMBIENT, inspect, link, live_rows, specialize
from .lib.quality import LEGACY_ABIS
from .lib.vcs import unpack


def merged_source(path):
    """Evaluate the source VMT with its *.packed.json carriers expanded like the author tool."""
    text = path.read_text(encoding="utf-8-sig")
    config = path.with_suffix(".packed.json")
    if not config.is_file():
        return text
    settings = json.loads(config.read_text(encoding="utf-8-sig"))
    lines = "\n".join(f'"{carrier}" "{value}"' for carrier, value in pack(settings).items())
    name = re.search(r'"Gmod-lilToon"', text, re.I)
    if not name:
        raise ValueError(f"Expected a Gmod-lilToon VMT: {path}")
    pos = name.end()
    while pos < len(text):
        if text[pos].isspace():
            pos += 1
        elif text.startswith("//", pos):
            newline = text.find("\n", pos)
            pos = len(text) if newline < 0 else newline + 1
        else:
            break
    if text[pos:pos + 1] != "{":
        raise ValueError(f"Expected material block: {path}")
    return f"{text[:pos + 1]}\n{lines}\n{text[pos + 1:]}"


def check(root, addon):
    from build import compiler_environment

    [path] = (addon / "shaders/fxc").glob("glt_*_ps30.vcs")
    packed = unpack(path.read_bytes(), token=0xFFFF0300)
    legacy = path.stem.startswith(tuple(f"glt_{abi}_" for abi in LEGACY_ABIS))
    folder = BUILD / "v1_1_6" if legacy else BUILD
    logical = unpack((folder / "reference_ps30.vcs").read_bytes())
    assert packed[0] == specialize(0, inspect(logical[0]))
    if not legacy:
        public = unpack((PAYLOAD / "garrysmod/shaders/fxc/lilsrc_surface_ps30.vcs").read_bytes())
        assert packed[0] == public[0]
    abi = (folder / "templates.bin").read_bytes()[:12].decode()
    pair = (folder / "pair_abi.txt").read_text().strip()
    paired = path.stem.startswith("glt_" + pair + "_")
    assert path.stem == pack_name(pair if paired else abi, path.read_bytes())
    if paired:
        high = unpack((folder / "pixel_reference.vcs").read_bytes())
    sources = []
    bindings = []
    for file in sorted((addon / "materials").rglob("*.vmt")):
        original = root / file.relative_to(addon / "materials")
        text = file.read_text(encoding="utf-8-sig")
        if file.read_bytes() == original.read_bytes():
            assert "Gmod-lilToon" not in text
            continue
        binding = re.search(r"\|d1\|([0-9a-f]{16})\|(\w+)", text)
        assert binding and binding[2] == path.stem, file
        fields = [int(binding[1][i:i+4], 16) for i in range(0, 16, 4)]
        passes = [tuple(fields[:2])]
        if fields[2:] != [65535, 0]:
            passes.insert(0, tuple(fields[2:]))
        bindings.append(passes)
        sources.append(merged_source(original))
        native = re.search(r'"\$fallbackmaterial"\s*"([^"]+)"', text, re.I)[1]
        assert (addon / "materials" / (native + ".vmt")).read_bytes() == (root / (native + ".vmt")).read_bytes()
    used = {0}
    count = 0
    rows = capture(*compiler_environment(VSDEVCMD), BUILD, sources, legacy=legacy)
    for expected, actual in zip(bindings, rows, strict=True):
        for (program, slot), (index, block) in zip(expected, actual, strict=True):
            assert program == index and slot > 0
            parsed = inspect(logical[index])
            live = live_rows(index, parsed[0])
            frozen = {r:block[r] for r in parsed[0].difference(live, AMBIENT)}
            assert packed[slot] == link(parsed, live, frozen), (index, slot)
            assert inspect(packed[slot])[0] <= ALLOWED
            used.add(slot)
            if paired:
                assert slot % 2 == 1
                parsed = inspect(high[index])
                plan = live_rows(index, parsed[0], pixel=True)
                frozen = {r:block[r] for r in parsed[0].difference(plan, AMBIENT)}
                assert packed[slot+1] == link(parsed, plan, frozen), (index, slot+1)
                assert inspect(packed[slot+1])[0] <= ALLOWED
                used.add(slot+1)
            count += 1
    assert used == set(packed) and sources
    print(f"{path.name}: {len(sources)} materials, {count} passes verified, {len(used)-1} unique")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("materials", type=Path)
    parser.add_argument("addons", type=Path, nargs="+")
    args = parser.parse_args()
    for addon in args.addons:
        check(args.materials, addon)
