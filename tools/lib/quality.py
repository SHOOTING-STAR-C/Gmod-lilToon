"""Build both light paths; published VCS files retain their original slot numbering."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
from . import vcs
from .paths import SHADERS
from .author import templates
from .ps32 import AMBIENT, inspect, link


# 仅允许已发布的完整模板和寄存器映射使用这些 ABI。
LEGACY_ABIS = ("93aeadd5a85a", "d1c7eec7928f", "8c630916855e")


def build_flashlights(out, fxc):
    codes = []
    for version in ("", "v1_1_6"):
        folder = out / version
        folder.mkdir(exist_ok=True)
        shader = SHADERS / version / "flashlight_ps30.hlsl"
        parsed = inspect(vcs.compile_shader(shader, "ps_3_0", {}))
        live = sorted(parsed[0].difference(AMBIENT))
        codes.append(link(parsed, live, {}))
        (folder / "flashlight_live.inc").write_text(",".join(map(str, live)), encoding="ascii")
    (fxc / "lilsrc_flashlight_ps30.vcs").write_bytes(vcs.pack(codes, b"".join(codes)))


def build_legacy(out, variants):
    folder = out / "v1_1_6"
    folder.mkdir(exist_ok=True)
    shader = SHADERS / "v1_1_6/surface_ps30.hlsl"
    src = vcs.expand(shader).encode()
    with ThreadPoolExecutor(max_workers=4) as pool:
        programs = list(pool.map(lambda v: vcs.compile_shader(shader, "ps_3_0", v, code=src), variants))
    (folder / "reference_ps30.vcs").write_bytes(vcs.pack(programs, src))
    abi = templates(folder, programs, legacy=True)
    actual = (abi, *build_quality(folder, variants, abi, legacy=True))
    if actual != LEGACY_ABIS:
        raise ValueError(f"旧版着色器与发布时的 ABI 不符，实际为 {actual}")
    return programs


def build_quality(out, variants, abi, *, legacy=False):
    shader = SHADERS / ("v1_1_6" if legacy else "") / 'surface_ps30_pixel.hlsl'
    src = vcs.expand(shader).encode()
    with ThreadPoolExecutor(max_workers=4) as pool:
        high = list(pool.map(lambda v: vcs.compile_shader(shader, 'ps_3_0', v, code=src), variants))
    (out / 'pixel_reference.vcs').write_bytes(vcs.pack(high, src))
    pixel_abi = templates(out, high, pixel=True, legacy=legacy)
    pair = hashlib.sha256(('adjacent-v1' + abi + pixel_abi).encode()).hexdigest()[:12]
    (out / 'pair_abi.txt').write_text(pair, encoding='ascii')
    return pixel_abi, pair
