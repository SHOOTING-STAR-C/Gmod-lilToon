"""Convert a flat JSON object into Gmod-lilToon VMT lines, or decode a JSON object of carrier strings."""

import argparse
import json
from pathlib import Path

if __package__:
    from .lib.packed import GROUPS, pack, unpack
else:
    from lib.packed import GROUPS, pack, unpack


def unique(pairs):
    obj = dict(pairs)
    if len(obj) != len(pairs):
        raise ValueError("Duplicate JSON property")
    return obj


def with_dither(obj, path):
    """Read an exact 4x4 red channel in screen order. No resampling or gamma conversion."""
    from PIL import Image

    if not isinstance(obj, dict) or any(f"DitherRow{i}" in obj for i in range(4)):
        raise ValueError("Use either --dither or explicit DitherRow values")
    with Image.open(path) as im:
        if im.size != (4, 4) or im.mode not in ("L", "LA", "RGB", "RGBA", "P"):
            raise ValueError("Expected a 4x4 8-bit threshold texture")
        red = im.convert("RGB").getchannel("R")
        rows = {f"DitherRow{y}": [red.getpixel((x, y)) for x in range(4)] for y in range(4)}
    return {"_UseDither": 1, "_DitherMaxValue": 255, **obj, **rows}


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("json", type=Path, nargs="?")
    cli.add_argument(
        "--dither", type=Path, help="Bake a 4x4 threshold texture into the flipnormal carrier"
    )
    modes = cli.add_mutually_exclusive_group()
    modes.add_argument("--decode", action="store_true")
    modes.add_argument("--list", action="store_true")
    modes.add_argument("--json-output", action="store_true")
    args = cli.parse_args()
    if args.dither and (args.decode or args.list):
        cli.error("--dither is for encoding only")
    if args.list:
        for carrier, g in GROUPS.items():
            print(carrier, g.scalar, g.default)
            for tag, (keys, kinds, _) in g.fields.items():
                print(" ", tag, kinds, *keys)
        return
    if not args.json:
        cli.error("Provide an input JSON file")
    try:
        obj = json.loads(args.json.read_text(encoding="utf-8-sig"), object_pairs_hook=unique)
        if args.dither:
            obj = with_dither(obj, args.dither)
        output = unpack(obj) if args.decode else pack(obj)
        if args.decode or args.json_output:
            print(json.dumps(output, indent=2))
        else:
            for k, v in output.items():
                print(f'"{k}" "{v}"')
    except (OSError, ValueError) as exc:
        cli.error(str(exc))


if __name__ == "__main__":
    main()
