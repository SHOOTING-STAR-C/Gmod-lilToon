"""Validate the ShaderDLL004 interface without loading the game or drawing."""

import ctypes as c
import os

BUILTINS = (
    "FLAGS FLAGS_DEFINED FLAGS2 FLAGS_DEFINED2 COLOR ALPHA BASETEXTURE FRAME "
    "BASETEXTURETRANSFORM OUTLINEWIDTHMASK FALLBACKMATERIAL COLOR2 SRGBTINT"
).split()
SAFE_TOTAL = 255


def validate_release(custom):
    n = len(BUILTINS) + len(custom)
    if n > SAFE_TOTAL:
        raise ValueError(
            f"GMod: {n} parameters. At 256 Lua loses material access, above 256 ParseMaterialVars fails. Pack optional values."
        )
    return n


KINDS = {"TEXTURE": 0, "INTEGER": 1, "VEC3": 4, "VEC4": 5, "FLOAT": 7, "STRING": 12}


def method(ptr, index, result, *args):
    table = c.cast(ptr, c.POINTER(c.POINTER(c.c_void_p))).contents
    return c.WINFUNCTYPE(result, c.c_void_p, *args)(table[index])


def verify(game, path, custom):
    names = ["$" + name.upper() for name in BUILTINS + [p.name for p in custom]]
    if len(names) != len(set(names)):
        raise ValueError("Duplicate material parameter (including inherited names)")
    with os.add_dll_directory(str(game / "bin/win64")):
        dll = c.CDLL(str(path))
        dll.CreateInterface.argtypes = [c.c_char_p, c.POINTER(c.c_int)]
        dll.CreateInterface.restype = c.c_void_p
        status = c.c_int(-1)
        api = dll.CreateInterface(b"ShaderDLL004", c.byref(status))
        if not api or status.value or method(api, 2, c.c_int)(api) != 1:
            raise ValueError("Expected a single ShaderDLL004 shader")
        shader = method(api, 3, c.c_void_p, c.c_int)(api, 0)
        if not shader or method(shader, 0, c.c_char_p)(shader) != b"Gmod-lilToon":
            raise ValueError("Unexpected shader name")
        n = method(shader, 2, c.c_int)(shader)
        if n != len(names):
            raise ValueError(f"Expected {len(names)} parameters, found {n}")
        name = method(shader, 6, c.c_char_p, c.c_int)
        kind = method(shader, 8, c.c_int, c.c_int)
        default = method(shader, 9, c.c_char_p, c.c_int)
        for i, expected in enumerate(names):
            actual = name(shader, i)
            if not actual or actual.decode().upper() != expected:
                raise ValueError(f"Index {i}: expected {expected}, got {actual!r}")
            if expected == "$OUTLINEWIDTHMASK" and (
                kind(shader, i) != KINDS["TEXTURE"] or default(shader, i) != b""
            ):
                raise ValueError("Expected an optional linear texture for $outlinewidthmask")
            if expected == "$FALLBACKMATERIAL" and (
                kind(shader, i) != KINDS["STRING"] or default(shader, i) != b""
            ):
                raise ValueError("Expected an empty string default for $fallbackmaterial")
            if i >= len(BUILTINS):
                param = custom[i - len(BUILTINS)]
                if (
                    kind(shader, i) != KINDS[param.kind]
                    or default(shader, i) != param.default.encode()
                ):
                    raise ValueError(f"Index {i}: type or default mismatch for {expected}")
        return n
