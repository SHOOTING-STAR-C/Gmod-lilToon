"""Build the offline author kit. No author materials are inputs to the public ABI."""
import hashlib
import shutil
import struct
import subprocess

from .paths import NATIVE, ROOT
from .profile_rows import PROFILE_SOURCE
from .ps32 import AMBIENT, inspect, link, live_rows


def templates(out, programs, *, pixel=False, legacy=False):
    # Record only literal offsets. Authors cannot introduce new code or samplers.
    data = bytearray(struct.pack("<I", len(programs)))
    digest = hashlib.sha256(b"addon-v1")
    layouts = []
    for index, code in enumerate(programs):
        parsed = inspect(code)
        used, literals, _ = parsed
        live = live_rows(index, used, pixel=pixel)
        layouts.append(live)
        frozen = dict.fromkeys(used.difference(AMBIENT, live), (0,) * 4)
        binary = link(parsed, live, frozen)
        patches = []
        for i, row in enumerate(sorted(literals.keys() | frozen.keys())):
            if row in frozen:
                offset = 12 + i * 24
                assert binary[offset - 8:offset] == struct.pack("<II", 0x05000051, 0xA00F0020 + i)
                patches.append((row, offset))
        data.extend(struct.pack("<II", len(binary), len(patches)))
        for pair in patches:
            data.extend(struct.pack("<II", *pair))
        data.extend(binary)
        digest.update(bytes([len(live), *live]))
    digest.update(data)
    abi = digest.hexdigest()[:12]
    (out / ("pixel_templates.bin" if pixel else "templates.bin")).write_bytes(abi.encode() + data)
    with (out / ("pixel_live.inc" if pixel else "addon_live.inc")).open("w", encoding="ascii") as header:
        name = ("legacyPixelPlans" if pixel else "legacyLivePlans") if legacy else ("pixelPlans" if pixel else "livePlans")
        header.write(f"static constexpr LivePlan {name}[]={{\n")
        for live in layouts:
            header.write("{%d,{%s}},\n" % (len(live), ",".join(map(str, live))))
        header.write("};\n")
    return abi


def compile_tool(cl, env, out):
    subprocess.run([cl, "/nologo", "/std:c++17", "/O2", "/MT", "/EHsc", "/utf-8", "/c",
                    "/DAUTHOR_LIBRARY", "/I" + str(NATIVE), str(PROFILE_SOURCE), "/Foauthor.obj"],
                   cwd=out, env=env, check=True)
    env["LIL_TEMPLATES"] = str(out / "templates.bin")
    env["LIL_PIXEL_TEMPLATES"] = str(out / "pixel_templates.bin")
    env["LIL_PAIR_ABI"] = (out / "pair_abi.txt").read_text().strip()
    old = out / "v1_1_6"
    env["LIL_LEGACY_TEMPLATES"] = str(old / "templates.bin")
    env["LIL_LEGACY_PIXEL_TEMPLATES"] = str(old / "pixel_templates.bin")
    env["LIL_LEGACY_PAIR_ABI"] = (old / "pair_abi.txt").read_text().strip()
    rustc = shutil.which("rustc", path=env["PATH"])
    if not rustc:
        raise SystemExit("--author needs rustc for x86_64-pc-windows-msvc on PATH")
    subprocess.run([rustc, "--edition=2021", "-O", "-C", "target-feature=+crt-static",
                    "-C", "link-arg=author.obj", str(ROOT / "tools/author/main.rs"),
                    "-o", "liltoon-vcs.exe"], cwd=out, env=env, check=True)

    from .packed_schema import write_schema
    write_schema(out / "packed.schema.json")
