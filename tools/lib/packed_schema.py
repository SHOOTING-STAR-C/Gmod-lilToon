"""Generate editor completion from the same field table used for encoding."""
import json
from .packed import ENUM_LIMITS, GROUPS


def component(kind):
    rule = {"type": "number"}
    if kind in ENUM_LIMITS:
        return {"type": "integer", "minimum": 0, "maximum": ENUM_LIMITS[kind]}
    if kind in ("b", "m"):
        return {"enum": [0, 1] if kind == "b" else [0, 1, 14, 15]}
    if kind in "uns":
        rule["minimum"] = -1 if kind == "s" else 0
    if kind in "us":
        rule["maximum"] = 1
    if kind == "p":
        rule["exclusiveMinimum"] = 0
    return rule


def write_schema(path):
    props = {}
    for group in GROUPS.values():
        props[group.scalar] = {"type": "number", "default": group.default}
        for keys, kinds, defaults in group.fields.values():
            if len(keys) == 1 and len(kinds) > 1:
                props[keys[0]] = {
                    "type": "array", "minItems": len(kinds), "maxItems": len(kinds),
                    "items": [component(k) for k in kinds], "default": defaults[:len(kinds)],
                }
            else:
                for key, kind, default in zip(keys, kinds, defaults):
                    props[key] = {**component(kind), "default": default}
                    if key in {"_DstBlend", "_DstBlendAlpha", "_PreDstBlend", "_PreDstBlendAlpha"}:
                        props[key]["not"] = {"const": 9}
    for key, rule in props.items():
        if not key.startswith("_"):
            rule["description"] = "Gmod-lilToon 自定义属性"
    schema = {"$schema": "http://json-schema.org/draft-07/schema#", "type": "object",
              "additionalProperties": False, "properties": props}
    path.write_text(json.dumps(schema, ensure_ascii=False, indent=2) + "\n", encoding="utf8")
