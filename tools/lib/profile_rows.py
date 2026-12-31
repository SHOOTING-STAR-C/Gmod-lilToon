"""Read material profiles from the same evaluator used by the author tool."""

import re
import struct
import subprocess

from .paths import NATIVE, ROOT

PROFILE_SOURCE = ROOT / "tools/author/profile.cpp"
ROW = struct.Struct("<4I")
PROGRAM = struct.Struct("<i")
ROWS_PER_PASS = 148


def capture(compiler, env, out, sources, *, legacy=False):
    subprocess.run(
        [
            compiler, "/nologo", "/std:c++17", "/O2", "/EHsc", "/utf-8",
            "/I" + str(NATIVE), str(PROFILE_SOURCE),
        ],
        cwd=out,
        env=env,
        check=True,
    )
    lines = []
    for source in sources:
        lines.append("start")
        for key, value in re.findall(r'"\$(\w+)"\s*"([^"]*)"', source):
            if len(key) > 128 or len(value) > 1800 or "\x00" in value or "\n" in value:
                raise ValueError(key)
            lines.append(f"{key.upper()} {value}")
        lines.append("!")
    cmd = [out / "profile.exe"]
    if legacy:
        cmd.append("--legacy")
    result = subprocess.check_output(cmd, input="".join(line + "\n" for line in lines).encode())
    offset = 0
    for _ in sources:
        passes = []
        while True:
            program, = PROGRAM.unpack_from(result, offset)
            offset += PROGRAM.size
            if program == -1:
                break
            end = offset + ROWS_PER_PASS * ROW.size
            rows = list(ROW.iter_unpack(result[offset:end]))
            passes.append((program, rows))
            offset = end
        yield passes
    if offset != len(result):
        raise ValueError("Unexpected profile records")
