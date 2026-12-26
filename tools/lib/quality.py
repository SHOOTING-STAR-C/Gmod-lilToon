"""Build both light paths; published VCS files retain their original slot numbering."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
from . import vcs
from .paths import SHADERS
from .author import templates


def build_quality(out, variants, abi):
    if abi != '93aeadd5a85a':
        raise ValueError(f'Released standard ABI changed: {abi}')
    shader = SHADERS / 'surface_ps30_pixel.hlsl'
    src = vcs.expand(shader).encode()
    with ThreadPoolExecutor(max_workers=4) as pool:
        high = list(pool.map(lambda v: vcs.compile_shader(shader, 'ps_3_0', v, code=src), variants))
    (out / 'pixel_reference.vcs').write_bytes(vcs.pack(high, src))
    pixel_abi = templates(out, high, pixel=True)
    pair = hashlib.sha256(('adjacent-v1' + abi + pixel_abi).encode()).hexdigest()[:12]
    (out / 'pair_abi.txt').write_text(pair, encoding='ascii')
    return pixel_abi, pair
