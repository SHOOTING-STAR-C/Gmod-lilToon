"""Build a native Source fallback pair without runtime mutation or a Lua dependency."""
import re
from pathlib import PurePosixPath


def fallback_pair(relative, native, enhanced, prefix="source_fallback"):
    """Return two paths relative to materials/ and the bytes to publish there."""
    name = PurePosixPath(relative).as_posix()
    if (not re.fullmatch(r"(?:[a-z0-9_]+/)+[a-z0-9_]+\.vmt", name)
            or not re.fullmatch(r"[a-z0-9_]+", prefix) or name.startswith(prefix + "/")):
        raise ValueError(f"Unsafe or recursive VMT path {name}")
    for raw, shader in ((native, rb"VertexLitGeneric|UnlitGeneric"), (enhanced, rb"Gmod-lilToon")):
        if (not re.match(rb'\s*"(?:' + shader + rb')"\s*\{', raw)
                or b"$fallbackmaterial" in raw.lower() or b"#" in raw
                or b'"$basetexture"' not in raw.lower() or not raw.rstrip().endswith(b"}")):
            raise ValueError(f"Expected a complete standalone VMT pair for {name}")
    ref = prefix + "/" + name[:-4]
    if len(ref) >= 240:
        raise ValueError(f"Fallback path too long: {ref}")
    line = b'\n    "$fallbackmaterial" "' + ref.encode("ascii") + b'"'
    return {ref + ".vmt": native, name: enhanced.replace(b"{", b"{" + line, 1)}
