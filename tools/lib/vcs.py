"""Compile original HLSL and package Source VCS v6 programs.
Header layouts follow Valve's public materialsystem/shader_vcs_version.h.
Raw blocks avoid a third-party codec or shader compiler dependency.
"""

import ctypes as C
import hashlib
import json
import re
import struct
import zlib

from .paths import ROOT as project


class Macro(C.Structure):
    _fields_ = [("Name", C.c_char_p), ("Definition", C.c_char_p)]


def configure(game, sdk_root):
    global fn, sdk
    sdk = sdk_root / "materialsystem/stdshaders"
    fn = C.WinDLL(str(game / "bin/win64/d3dcompiler_47.dll")).D3DCompile
    fn.restype = C.c_long
    fn.argtypes = [
        C.c_void_p,
        C.c_size_t,
        C.c_char_p,
        C.POINTER(Macro),
        C.c_void_p,
        C.c_char_p,
        C.c_char_p,
        C.c_uint,
        C.c_uint,
        C.POINTER(C.c_void_p),
        C.POINTER(C.c_void_p),
    ]


def expand(path, stack=()):
    path = path.resolve()
    if path in stack:
        return ""
    text = path.read_text(encoding="utf-8-sig", errors="replace")

    def include(m):
        name = m[1]
        target = path.parent / name
        if not target.is_file():
            target = sdk / name
        if not target.is_file():
            raise FileNotFoundError(name)
        return expand(target, stack + (path,))

    return re.sub(r'^\s*#include\s+"([^"]+)".*$', include, text, flags=re.M)


def blob_bytes(blob):
    table = C.cast(blob, C.POINTER(C.POINTER(C.c_void_p))).contents
    ptr = C.WINFUNCTYPE(C.c_void_p, C.c_void_p)(table[3])(blob)
    size = C.WINFUNCTYPE(C.c_size_t, C.c_void_p)(table[4])(blob)
    return C.string_at(ptr, size)


def compile_shader(path, profile, defines, *, code=None):
    if code is None:
        code = expand(path).encode()
    # /O3 explores combinations of all three light branches in layered shaders.
    # Use /O1 for this path, keeping the original compiler policy for older packs.
    pixel_fill = profile == "ps_3_0" and b"fillContribution(" in code
    key = hashlib.sha256(
        (b"fill-o1" if pixel_fill else b"") + code + profile.encode() + json.dumps(defines, sort_keys=True).encode()
    ).hexdigest()
    cache = project / "build/program_cache"
    cache.mkdir(exist_ok=True)
    cached = cache / (key + ".bin")
    if cached.is_file():
        return cached.read_bytes()
    pairs = [(k.encode(), str(v).encode()) for k, v in defines.items()]
    macros = (Macro * (len(pairs) + 1))(*[Macro(k, v) for k, v in pairs], Macro(None, None))
    # FXC /O3 can keep too many temporaries live in layered ps_3_0 programs.
    # Retry just register exhaustion at /O1, without changing macros or samplers.
    for flags in ((0,) if pixel_fill else (1 << 15, 0)):
        bytecode = C.c_void_p()
        diagnostic = C.c_void_p()
        result = fn(
            code,
            len(code),
            str(path).encode(),
            macros,
            None,
            b"main",
            profile.encode(),
            flags,
            0,
            C.byref(bytecode),
            C.byref(diagnostic),
        )
        message = blob_bytes(diagnostic).decode(errors="replace") if diagnostic else ""
        if result >= 0 or not flags or profile != "ps_3_0" or "X4505" not in message:
            break
        print(f"{profile}: FXC X4505 at /O3, retrying /O1 for {defines}")
    if result < 0:
        raise RuntimeError(profile + " " + str(defines) + "\n" + message)
    if message:
        print(message)
    result = blob_bytes(bytecode)
    cached.write_bytes(result)
    return result


def pack(programs, source):
    # One static combo, dynamic ID + bytecode length for each program.
    blocks = b""
    # Each bytecode record must be wholly within a block.
    current = b""
    for i, p in enumerate(programs):
        record = struct.pack("<II", i, len(p)) + p
        # The GMod loader rejects a raw block exactly 128 KiB long (4b).
        if len(record) >= 131072:
            raise ValueError("VCS program record too large")
        if len(current) + len(record) >= 131072:
            blocks += struct.pack("<I", 0x80000000 | len(current)) + current
            current = b""
        current += record
    if current:
        blocks += struct.pack("<I", 0x80000000 | len(current)) + current
    blocks += struct.pack("<I", 0xFFFFFFFF)
    offset = 28 + 16 + 4
    header = struct.pack("<7I", 6, len(programs), len(programs), 0, 0, 2, zlib.crc32(source))
    records = struct.pack("<4I", 0, offset, 0xFFFFFFFF, offset + len(blocks))
    return header + records + struct.pack("<I", 0) + blocks


def unpack(data, *, count=None, token=None):
    """Validate and read the project's raw, single-static-combo VCS v6 format."""
    version, total, dynamic = struct.unpack_from("<III", data)
    if version != 6 or total != dynamic or (count is not None and count != total):
        raise ValueError("Unexpected VCS header")
    pos = struct.unpack_from("<I", data, 32)[0]
    entries = {}
    while True:
        (length,) = struct.unpack_from("<I", data, pos)
        pos += 4
        if length == 0xFFFFFFFF:
            break
        if length >> 30 != 2:
            raise ValueError("Only raw VCS blocks are supported")
        end = pos + (length & 0x3FFFFFFF)
        if end > len(data):
            raise ValueError("Truncated VCS block")
        while pos < end:
            index, size = struct.unpack_from("<II", data, pos)
            pos += 8
            if index != len(entries) or size < 4 or pos + size > end:
                raise ValueError("Invalid VCS program record")
            if token is not None and struct.unpack_from("<I", data, pos)[0] != token:
                raise ValueError("Unexpected shader model token")
            entries[index] = data[pos : pos + size]
            pos += size
    if pos != len(data) or total != len(entries):
        raise ValueError("Invalid VCS program count or trailing data")
    return entries
