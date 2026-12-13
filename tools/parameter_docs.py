"""Generate or verify the parameter catalog from the public SDK declarations."""

import argparse

from lib.catalog import catalog
from lib.paths import ROOT


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--check", action="store_true", help="Fail instead of rewriting outdated docs"
    )
    args = parser.parse_args()
    path = ROOT / "docs/parameters.md"
    text = catalog()
    if args.check:
        if not path.exists() or path.read_text(encoding="utf8") != text:
            raise SystemExit("Update docs/parameters.md with tools/parameter_docs.py")
    else:
        path.write_text(text, encoding="utf8", newline="\n")
    print(path)


if __name__ == "__main__":
    main()
