"""Convert a JSON object of lilToon outline controls to a VMT value."""

import argparse
import json
from pathlib import Path

if __package__:
    from .lib.packed import pack as pack_fields
else:
    from lib.packed import pack as pack_fields


def pack(settings):
    return pack_fields(settings, version=1).get("$outlinezbias", "0")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("json", type=Path)
    args = parser.parse_args()
    value = pack(json.loads(args.json.read_text(encoding="utf-8-sig")))
    print(f'"$outlinezbias" "{value}"')
