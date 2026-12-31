"""Read the native shader parameters and encode the SM3 program IDs."""

import re
from dataclasses import dataclass

from . import compact
from .paths import NATIVE


@dataclass(frozen=True)
class Param:
    name: str
    kind: str
    default: str
    help: str


def parameters(source=None):
    if source is None:
        source = (NATIVE / "material/parameters.inc").read_text(encoding="utf8")
    pattern = r'SHADER_PARAM\(\s*(\w+),\s*SHADER_PARAM_TYPE_(\w+),\s*"([^"]*)",\s*"([^"]*)"\s*\)'
    entries = [Param(*fields) for fields in re.findall(pattern, source)]
    if not entries or len(entries) != source.count("SHADER_PARAM("):
        raise ValueError("Unrecognized SHADER_PARAM declaration in parameters.inc")
    if len(set(p.name.upper() for p in entries)) != len(entries):
        raise ValueError("Duplicate shader parameter")
    return entries


FEATURES = ("BUMP", "MATCAP", "CAP2", "REFLECTION", "GLITTER", "EDGES")
VS_BANK, PS_BANK = 4, 96
LAYER_START = PS_BANK * 2
LAYER_LAYOUTS = 6
VS_OUTLINE = VS_BANK * 2
PS_OUTLINE = LAYER_START + 4 * LAYER_LAYOUTS
STYLE_START = PS_OUTLINE + 1
STYLE_SLOTS = ("STRENGTH", "BORDER", "BLUR", "COLOR1", "COLOR2", "COLOR3", "FLOW", "SCALE", "NOISE")


def style_profiles():
    text = (NATIVE / "layout/style_profiles.inc").read_text(encoding="utf8")
    profiles = []
    for line in text.splitlines():
        if not line or line.startswith("//"):
            continue
        if not line.startswith("STYLE(") or not line.endswith(")"):
            raise ValueError(line)
        caps, reflection, extra, layers, *slots = map(int, line[6:-1].split(","))
        if len(slots) != len(STYLE_SLOTS):
            raise ValueError(line)
        profiles.append((caps, reflection, extra, layers, tuple(slots)))
    if not profiles or len(set(profiles)) != len(profiles):
        raise ValueError("Empty or duplicate style profile")
    for caps, reflection, extra, layers, slots in profiles:
        if (
            caps not in range(3)
            or reflection not in (0, 1)
            or extra not in (0, 1)
            or layers not in range(7)
        ):
            raise ValueError("Invalid style key")
    return tuple(profiles)


STYLES = style_profiles()
VS_PIXEL = VS_OUTLINE + 2 * VS_BANK
VS_COUNT = VS_PIXEL + 2 * VS_BANK
STYLE_PROGRAMS = tuple(
    (i, glitter) for i, p in enumerate(STYLES) for glitter in range(1 if 9 in p[-1] else 2)
)
COMPACT_START = STYLE_START + len(STYLE_PROGRAMS)
JOINT_START = COMPACT_START + 2 * len(compact.PROFILES)
OUTLINE_EXT = JOINT_START + len(compact.PROFILES)
MULTI_START = OUTLINE_EXT + 1
P1_START = MULTI_START + 2 * (LAYER_LAYOUTS + len(compact.PROFILES))
# Only MAIN_DETAIL and the two hull programs have an opt-in coverage variant.
P1_OFFSET = P1_START - PS_BANK
PS_COUNT = P1_START + P1_OFFSET


def style_samplers(opts):
    """Account for the largest simultaneous set of declarations, including disabled runtime branches."""
    names = {}

    def reserve(name, *slots):
        for slot in slots:
            if slot in names:
                raise ValueError(f"s{slot} conflict between {name} and {names[slot]}")
            if not 0 <= slot < 16:
                raise ValueError(f"s{slot} outside SM3 pixel sampler range")
            names[slot] = name

    reserve("base", 0, 1)
    if opts["GLITTER"]:
        reserve("glitter", 9)
    elif opts.get("MULTI_STYLE"):
        reserve("style", 9)
    if opts["MATCAP"]:
        reserve("cap1", 2, 3)
    if opts["CAP2"]:
        reserve("cap2", 4, 5)
    if opts["REFLECTION"]:
        reserve("reflection", 6, 7, 8, 10)
    layers = opts["LAYER_LAYOUT"]
    a = (2, 3, 4, 5)
    b = (6, 7, 8, 10)
    if layers:
        reserve("layers", 11, 12, 13, 14, 15)
        if layers in (1, 2, 3):
            reserve("masks", *(b if layers == 2 else a))
        if layers in (1, 5, 6):
            reserve("detail", *(a if layers == 6 else b))
        if bool(opts.get("STYLE_DETAIL", 0)) != (layers in (1, 5, 6)):
            raise ValueError("Layer layout disagrees with detail group")
    else:
        reserve("alpha", 13)
        if opts["STYLE_DETAIL"]:
            reserve("detail", 11, 12, 14, 15)
    for key, value in opts.items():
        if key.startswith("SLOT_"):
            reserve(key, int(value[1:]))
    return names


def style_options(index):
    profile, glitter = STYLE_PROGRAMS[index - STYLE_START]
    caps, reflection, extra, layers, slots = STYLES[profile]
    opts = dict(
        STYLE=1,
        STYLE_DETAIL=extra,
        MAIN_DETAIL=1,
        LAYER_LAYOUT=layers,
        BUMP=1,
        EDGES=1,
        MATCAP=int(caps > 0),
        CAP2=int(caps > 1),
        REFLECTION=reflection,
        GLITTER=glitter,
        SHARED_METAL=0,
    )
    opts.update({f"SLOT_{key}": f"s{slot}" for key, slot in zip(STYLE_SLOTS, slots) if slot})
    style_samplers(opts)
    return opts


def layer_index(layout, glitter, edges):
    if not 1 <= layout <= LAYER_LAYOUTS:
        raise ValueError(layout)
    return LAYER_START + (layout - 1) * 4 + int(glitter) + 2 * int(edges)


def vertex_options(index):
    if not 0 <= index < VS_COUNT:
        raise ValueError(index)
    if index >= VS_PIXEL:
        return dict(vertex_options(index - VS_PIXEL), PIXEL_FILL=1)
    detail, base = divmod(index, VS_BANK)
    if detail == 3:
        return dict(vertex_options(index - VS_BANK), OUTLINE_WIDTH_MASK=1)
    if detail == 2:
        return dict(SKINNING=base >> 1, COMPRESSED_VERTS=base & 1, MAIN_DETAIL=1, OUTLINE=1)
    return dict(SKINNING=base >> 1, COMPRESSED_VERTS=base & 1, MAIN_DETAIL=detail)


def surface_options(index):
    if not 0 <= index < PS_COUNT:
        raise ValueError(index)
    if index >= P1_START:
        return dict(surface_options(index - P1_OFFSET), SURFACE_P1=1)
    if index >= MULTI_START:
        plan, glitter = divmod(index - MULTI_START, 2)
        if plan < LAYER_LAYOUTS:
            opts = surface_options(layer_index(plan + 1, glitter, True))
            opts["STYLE_DETAIL"] = int(plan + 1 in (1, 5, 6))
        else:
            opts = compact.options(2 * (plan - LAYER_LAYOUTS) + glitter)
        opts.update(STYLE=1, MULTI_STYLE=1)
        style_samplers(opts)
        return opts
    if index == PS_OUTLINE:
        return dict(OUTLINE=1)
    if index == OUTLINE_EXT:
        return dict(OUTLINE=1, OUTLINE_EXT=1)
    if index >= JOINT_START:
        opts = compact.options(2 * (index - JOINT_START))
        opts.update(STYLE=1, SLOT_SINGLE="s9")
        style_samplers(opts)
        return opts
    if index >= COMPACT_START:
        opts = compact.options(index - COMPACT_START)
        style_samplers(opts)
        return opts
    if index >= STYLE_START:
        return style_options(index)
    if index >= LAYER_START:
        bank, flags = divmod(index - LAYER_START, 4)
        layout = bank + 1
        caps = int(layout in (2, 4, 5))
        return dict(
            BUMP=1,
            MATCAP=caps,
            CAP2=caps,
            REFLECTION=int(layout in (3, 4, 6)),
            GLITTER=flags & 1,
            EDGES=flags >> 1,
            MAIN_DETAIL=1,
            LAYER_LAYOUT=layout,
            SHARED_METAL=0,
        )
    detail, index = divmod(index, PS_BANK)
    shared = index >= 64
    mask = ((index & 7) | 8 | ((index & 24) << 1)) if shared else index
    options = {name: (mask >> bit) & 1 for bit, name in enumerate(FEATURES)}
    return dict(options, SHARED_METAL=int(shared), MAIN_DETAIL=detail)


def surface_index(bump, cap, cap2, reflection, glitter, edges, shared, detail=False):
    # Same order as Gmod-lilToon's SetPixelShaderIndex. The shared mask implies reflection.
    if shared and not reflection:
        raise ValueError("Shared mask requires reflection")
    base = PS_BANK * int(bool(detail)) + bump + 2 * cap + 4 * cap2
    return base + (
        64 + 16 * edges + 8 * glitter if shared else 32 * edges + 16 * glitter + 8 * reflection
    )
