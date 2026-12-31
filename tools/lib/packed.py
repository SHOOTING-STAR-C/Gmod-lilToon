"""Read the same typed field table as the native shader. No generated copies."""

import math
import re
from dataclasses import dataclass, field

from .contract import parameters
from .paths import NATIVE


@dataclass
class Group:
    name: str
    scalar: str
    default: float
    fields: dict = field(default_factory=dict)


def schema():
    params = {p.name: p for p in parameters()}
    result = {}
    names = set()
    group = None
    for line in (NATIVE / "material/packed_fields.inc").read_text(encoding="utf8").splitlines():
        line = line.partition("//")[0].strip()
        if not line:
            continue
        match = re.fullmatch(r"P0_(GROUP|FIELD|END)\((.*)\)", line)
        if not match:
            raise ValueError(line)
        op, data = match.groups()
        args = [a.strip() for a in data.split(",")]
        if op == "GROUP" and not group:
            name, carrier, scalar, value = args
            key = "$" + carrier.lower()
            p = params[carrier]
            if (
                p.kind != "FLOAT"
                or float(p.default) != float(value)
                or key in result
                or scalar in names
            ):
                raise ValueError(line)
            group = result[key] = Group(name, scalar, float(value))
            names.add(scalar)
        elif op == "FIELD" and group:
            tag, source, kinds, *defaults = args
            props = source.split("+")
            if (
                tag in group.fields
                or not re.fullmatch("[fubpnstozlrm]{1,4}", kinds)
                or len(defaults) != 4
                or len(props) not in (1, len(kinds))
                or len(set(props)) != len(props)
                or names.intersection(props)
            ):
                raise ValueError(line)
            names.update(props)
            group.fields[tag] = (props, kinds, [float(x.rstrip("f")) for x in defaults])
        elif op == "END" and group and not data:
            group = None
        else:
            raise ValueError(line)
    if group or not result:
        raise ValueError("Incomplete field schema")
    return result


GROUPS = schema()


ENUM_LIMITS = {"t": 2, "o": 4, "z": 8, "l": 10, "r": 255}


def scalar(x, kind="f"):
    if (
        not isinstance(x, (float, int))
        or isinstance(x, bool)
        or not -3.40282346e38 <= x <= 3.40282346e38
        or (x and abs(x) < 1.40129846e-45)
    ):
        raise ValueError(f"Invalid float {x!r}")
    if (
        kind == "m"
        and x not in (0, 1, 14, 15)
        or kind in ENUM_LIMITS
        and (x != int(x) or not 0 <= x <= ENUM_LIMITS[kind])
        or kind == "u"
        and not 0 <= x <= 1
        or kind == "s"
        and not -1 <= x <= 1
        or kind == "p"
        and x <= 0
        or kind == "n"
        and x < 0
        or kind == "b"
        and x not in (0, 1)
    ):
        raise ValueError(f"{x} outside range for {kind}")
    return format(float(x), ".9g")


def pack(settings, version=2):
    if not isinstance(settings, dict) or version not in (1, 2):
        raise ValueError("Expected a JSON object and format 1 or 2")
    unknown = set(settings)
    result = {}
    for carrier, g in GROUPS.items():
        if version == 1 and g.name != "Outline":
            continue
        chunks = []
        for tag, (keys, kinds, defaults) in g.fields.items():
            if not settings.keys() & set(keys):
                continue
            unknown.difference_update(keys)
            if len(keys) > 1:
                values = [settings.get(k, d) for k, d in zip(keys, defaults)]
            elif len(kinds) == 1:
                values = [settings[keys[0]]]
            else:
                values = settings[keys[0]]
            if not isinstance(values, list) or len(values) != len(kinds):
                raise ValueError(f"{keys} needs {len(kinds)} components")
            chunks.append(tag + "=" + ",".join(scalar(x, k) for x, k in zip(values, kinds)))
        if not chunks and g.scalar not in settings:
            continue
        unknown.discard(g.scalar)
        value = scalar(settings.get(g.scalar, g.default))
        if chunks:
            value += f"|v{version}|" + "|".join(chunks)
        if len(value) >= 512:
            raise ValueError(f"{carrier} exceeds 511 bytes")
        result[carrier] = value
    if unknown:
        raise ValueError(f"Unknown settings {sorted(unknown)}")
    if any(
        settings.get(prop) == 9
        for prop in ("_DstBlend", "_PreDstBlend", "_DstBlendAlpha", "_PreDstBlendAlpha")
    ):
        raise ValueError("SrcAlphaSaturate is a source-only factor")
    if settings.get("_LightMinLimit", 0) > settings.get("_LightMaxLimit", math.inf):
        raise ValueError("Inverted light limits")
    return result


def number(text, kind="f"):
    if not re.fullmatch(r"-?(?:[0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE][+-]?[0-9]+)?", text):
        raise ValueError(text)
    x = float(text)
    if not x and re.search("[1-9]", text.lower().split("e")[0]):
        raise ValueError(text)
    scalar(x, kind)
    return x


def unpack(values):
    """Decode a dictionary of quoted VMT values. Reject malformed input atomically."""
    if not isinstance(values, dict):
        raise ValueError("Expected an object")
    settings = {}
    for carrier, text in values.items():
        if carrier not in GROUPS or not isinstance(text, str) or len(text) >= 512:
            raise ValueError(carrier)
        g = GROUPS[carrier]
        base, *rest = text.split("|")
        settings[g.scalar] = number(base)
        if not rest:
            continue
        if len(rest) < 2 or (rest[0] != "v2" and not (rest[0] == "v1" and g.name == "Outline")):
            raise ValueError(text)
        seen = set()
        for pair in rest[1:]:
            tag, raw = pair.split("=")
            if tag in seen or tag not in g.fields:
                raise ValueError(tag)
            seen.add(tag)
            keys, kinds, _ = g.fields[tag]
            parts = raw.split(",")
            if len(parts) != len(kinds):
                raise ValueError(pair)
            vals = [number(x, k) for x, k in zip(parts, kinds)]
            if len(keys) == len(vals):
                settings.update(zip(keys, vals))
            else:
                settings[keys[0]] = vals
    if any(
        settings.get(prop) == 9
        for prop in ("_DstBlend", "_PreDstBlend", "_DstBlendAlpha", "_PreDstBlendAlpha")
    ):
        raise ValueError("SrcAlphaSaturate is a source-only factor")
    if settings.get("_LightMinLimit", 0) > settings.get("_LightMaxLimit", math.inf):
        raise ValueError("Inverted light limits")
    return settings
