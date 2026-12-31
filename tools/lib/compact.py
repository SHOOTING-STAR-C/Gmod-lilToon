"""Resolve sparse layer profiles to fixed SM3 sampler registers at build time."""

import re

from .paths import NATIVE

MASKS = ("MASK2", "MASK3", "GLOW1", "GLOW2")
DETAIL = ("ADJUST", "RAMP", "NORMAL2", "WEIGHT")
SETS = {"NONE": (0,), "PAIRS": (3, 5, 9, 6, 10, 12), "ALL": (15,)}


def profiles():
    for line in (NATIVE / "layout/compact_profiles.inc").read_text(encoding="utf8").splitlines():
        if not line or line.startswith("//"):
            continue
        m = re.fullmatch(r"(NONE|PAIRS|ALL)\(([012]),([01]),([0-3])\)", line)
        if not m:
            raise ValueError(line)
        for mask in SETS[m[1]]:
            yield int(m[2]), int(m[3]), int(m[4]), mask


PROFILES = tuple(profiles())


def options(index):
    profile, glitter = divmod(index, 2)
    caps, reflection, detail, masks = PROFILES[profile]
    result = dict(
        COMPACT=1,
        BUMP=1,
        MAIN_DETAIL=1,
        LAYER_LAYOUT=4,
        EDGES=1,
        MATCAP=int(caps > 0),
        CAP2=int(caps == 2),
        REFLECTION=reflection,
        SHARED_METAL=0,
        GLITTER=glitter,
    )
    # Corresponds to Compact::allocate. Never borrow the glitter slot.
    free = list(range(2 + 2 * caps, 6))
    if not reflection:
        free.extend((6, 7, 8, 10))
    active = [name for i, name in enumerate(MASKS) if masks & (1 << i)]
    active.extend(name for i, name in enumerate(DETAIL) if detail & (1 << (i // 2)))
    if len(active) > len(free):
        raise ValueError(f"Overfull compact profile {profile}")
    result.update({f"SLOT_{name}": f"s{slot}" for name, slot in zip(active, free)})
    return result
