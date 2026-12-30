"""Directly bind built-in samples and standalone engine probes to VCS slots."""
import re

from . import vcs
from .contract import OUTLINE_EXT, P1_OFFSET, PS_OUTLINE
from .ps32 import inspect, specialize

# 公共槽 1–4 和 5–8 的顺序与 Binding::outline 一致。
OUTLINES = (PS_OUTLINE, OUTLINE_EXT, PS_OUTLINE + P1_OFFSET, OUTLINE_EXT + P1_OFFSET)
RESERVED_OUTLINES = 2 * len(OUTLINES)


def pack_name(abi, data):
    digest = 14695981039346656037
    for byte in data:
        digest = (digest ^ byte) * 1099511628211 & 0xFFFFFFFFFFFFFFFF
    return f"glt_{abi}_{digest:016x}_ps30"


def bind(abi, programs, sources, records, *, legacy_programs=None, readout=None):
    slots = [specialize(0, inspect(programs[0]))]
    if legacy_programs is not None:
        for bank in (programs, legacy_programs):
            slots.extend(specialize(i, inspect(bank[i])) for i in OUTLINES)
    assigned = {}
    descriptors = []
    for passes in records:
        if len(passes) not in (1, 2):
            raise ValueError("Expected one main pass and at most one prepass")
        fields = []
        for index, rows in reversed(passes):
            code = readout or specialize(index, inspect(programs[index]), rows)
            if code not in assigned:
                assigned[code] = len(slots)
                slots.append(code)
            fields.append(f"{index:04x}{assigned[code]:04x}")
        if len(fields) == 1:
            fields.append("ffff0000")
        descriptors.append("".join(fields))
    binary = vcs.pack(slots, b"".join(slots))
    name = pack_name(abi, binary)
    result = []
    for text, wire in zip(sources, descriptors, strict=True):
        field = re.search(r'"\$lowlightlift"\s*"([^"]*)"', text, re.I)
        lift = float(field[1]) if field else 0
        value = f"{lift}|d1|{wire}|{name}"
        if field:
            text = text[:field.start(1)] + value + text[field.end(1):]
        else:
            text = text.replace("{", '{\n    "$lowlightlift" "' + value + '"', 1)
        result.append(text)
    return name, binary, result
