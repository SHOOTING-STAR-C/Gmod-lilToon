"""Audit lilToon ShaderLab declarations against the public VMT contract (offline)."""

import argparse
import csv
import io
import json
import re
from collections import Counter, defaultdict
from pathlib import Path

from lib.contract import parameters
from lib.packed import GROUPS
from lib.paths import ROOT

# Scoped to the single-line Properties declarations in the pinned upstream package.
PROP = re.compile(r'\b(_\w+)\s*\(\s*".*?"\s*,\s*(.*?)\)\s*=\s*([^/]+)')
PHASES = {
    "P0": "Save (Unused)|VRChat|Gradation",
    "P1": "Base|Main|NormalMap|NormalMap 2nd|Advanced|Pre|Alpha Mask|For Multi",
    "P2": "Main2nd|Main3rd|Emission|Emission2nd",
    "P3": "Shadow|Reflection|Metallic|Reflectance|Smoothness|MatCap|MatCap 2nd|Rim|Rim Shade|Backlight|Glitter|Anisotropy|Outline|Outline Advanced",
    "P4": "Dissolve|Parallax|ID Mask|UDIM Discard|Distance Fade",
    "P5": "AudioLink|Fur|Fur Advanced|Gem|Refraction|Tessellation|Fake Shadow|Lite",
}
PHASE = {g: p for p, names in PHASES.items() for g in names.split("|")}
SPECIAL = {
    "_VertexLightStrength": ("$asunlit", "v2 vertex，补光强度默认 0"),
    "_OutlineWidthMask": ("$outlinewidthmask", "基础槽 9，顶点 UV0 采样线性红通道，优先于烘焙宽度"),
    "_OutlineTex_ScrollRotate": ("$outlinezbias", "v1 motion，独立 UV0 动画"),
    "_OutlineTexHSVG": ("$outlinezbias", "v1 hsvg，纹理调色后乘描边色"),
    "_OutlineLitColor": ("$outlinezbias", "v1 lit，线性 RGBA"),
    "_OutlineLitScale": ("$outlinezbias", "v1 light.x，视平面光照缩放"),
    "_OutlineLitOffset": ("$outlinezbias", "v1 light.y，视平面光照偏置"),
    "_OutlineLitApplyTex": ("$outlinezbias", "v1 light.z，受光颜色乘贴图"),
    "_MainTex": ("$basetexture", "用 $maintexuv 表示主图 ST，注意采样坐标方向"),
    "_Color": ("$maincolor", "线性 RGBA，在 Source 调制色之外相乘"),
    "_UseMatCap": ("$matcaptex", "通过纹理绑定选择变体"),
    "_UseMatCap2nd": ("$matcap2ndtex", "通过纹理绑定选择变体"),
}
# Only report the P1 controls connected to the draw path. Never count ST keys
# synthesized by the converter as new Unity ShaderLab properties.
for carrier in ("$flipnormal", "$precutoff"):
    for tag, (props, _, _) in GROUPS[carrier].fields.items():
        for prop in props:
            if prop.startswith("_"):
                SPECIAL[prop] = (carrier, f"v2 {tag}，适用范围见 docs/surface.md")
SPECIAL["_DitherTex"] = ("$flipnormal", "v2 row0..row3，限 4×4 阈值矩阵")
NOTES = {
    "_OutlineWidth": "厘米转 Source 单位，按模型真实比例校准",
    "_OutlineZBias": "归一化深度偏移，需按目标地图校准",
    "_OutlineEnableLighting": "六面环境光与主光近似",
    "_OutlineTex": "默认与主图共用 UV，v1 支持独立变换和动画",
    "_ShadowStrengthMask": "普通红通道强度模式，未含平面与面部 SDF",
    "_ShadowBorderMask": "RGB 三段 AO，主图 UV，自动 mip",
    "_ShadowBlurMask": "RGB 三段模糊，主图 UV，自动 mip",
    "_AnisotropyTangentMap": "沿用主 UV 和法线编码，退化方向使用网格切线",
    "_Anisotropy2Reflection": "需要同时开启反射，直接高光还需 ApplySpecular",
    "_Main2ndTex": "原始 UV0，ST 使用 $main2ndtexuv",
    "_Main3rdTex": "原始 UV0，ST 使用 $main3rdtexuv",
    "_Main2ndTexIsDecal": "已做矩形裁切，未对齐视角边缘渐隐",
    "_Main3rdTexIsDecal": "已做矩形裁切，未对齐视角边缘渐隐",
    "_EmissionMap": "原始 UV0，ST 使用 $emissionmapuv",
    "_Emission2ndMap": "原始 UV0，ST 使用 $emission2ndmapuv",
    "_EmissionBlendMask": "RGBA 相乘，ST 使用 $emissionblendmaskuv",
    "_Emission2ndBlendMask": "RGBA 相乘，ST 使用 $emission2ndblendmaskuv",
    "_UseBumpMap": "默认启用已绑定的第一层法线，导出时显式写入开关",
    "_MainTex_ScrollRotate": "XY 每秒滚动，Z 弧度，W 弧度每秒",
    "_MainGradationTex": "线性读取显示空间曲线，使用横向 clamp 贴图",
    "_AlphaMask": "线性红通道，独立 ST 相对主 UV",
    "_Bump2ndMap": "仅原始 UV0，编码与第一张法线一致",
    "_PreCutoff": "仅特定透明预绘组合，负值关闭",
    "_ShadowColor": "当前仅 RGB，核对原始 alpha 语义",
    "_GlitterVRParallaxStrength": "当前为视线插值，需验证双眼相机",
    "_LightMinLimit": "合并主光、环境光和补光后逐通道限幅",
    "_LightMaxLimit": "核对附加光与上限处理顺序",
    "_ReflectionCubeTex": "核对 HDR、mip、回退与覆盖语义",
}
RENAME = {"Emmision": "Emission", "Emmision2nd": "Emission2nd"}


def group_for(key, section):
    if key.startswith("_IDMask"):
        return "ID Mask"
    if key.startswith("_Gem"):
        return "Gem"
    if key == "_FakeShadowVector":
        return "Fake Shadow"
    if key in ("_TriMask", "_MatCapMul"):
        return "Lite"
    return RENAME.get(section, section)


def parse_shader(path):
    source = path.read_text(encoding="utf-8-sig")
    start = re.search(r"(?m)^\s*Properties\s*\{", source)
    if not start:
        raise ValueError(f"No Properties in {path}")
    section = ""
    seen = set()
    for lineno, line in enumerate(
        source[start.end() :].split("\n"), source.count("\n", 0, start.end()) + 1
    ):
        line = line.strip()
        if line == "}":
            return
        if line.startswith("// "):
            section = line[3:].strip()
        if not line or line.startswith("//") or line == "[Space(1000)]":
            continue
        match = PROP.search(line)
        if not match:
            raise ValueError(f"{path}:{lineno}: {line}")
        key, kind, default = match.groups()
        if key == "_DummyProperty":
            continue
        group = group_for(key, section)
        if key in seen or group not in PHASE:
            raise ValueError(f"Review {path}:{lineno}: {key} / {group}")
        seen.add(key)
        yield key, group, kind.strip(), default.strip(), lineno
    raise ValueError(f"Unterminated Properties in {path}")


def classify(key, group, native):
    if key in SPECIAL:
        target, note = SPECIAL[key]
        return "部分映射", target, "", "", note
    param = native.get(key[1:].upper())
    if param:
        return (
            "同名待验",
            "$" + param.name.lower(),
            param.kind,
            param.default,
            NOTES.get(key, "核对启用条件、默认值及实际运算"),
        )
    if PHASE[group] == "P0" or key in ("_IDMaskCompile", "_UDIMDiscardCompile"):
        return "工具核对", "", "", "", "检查序列化、烘焙或编译用途"
    if group in ("Advanced", "Outline Advanced", "Pre", "Fur Advanced", "For Multi"):
        return "状态待查", "", "", "", "核对固定状态、可调范围或新增绘制路径"
    return "无直接映射", "", "", "", "检查是否可推导，否则需扩展、烘焙或报告不支持"


def audit(package):
    info = json.loads((package / "package.json").read_text(encoding="utf-8-sig"))
    if (info["name"], info["version"]) != ("jp.lilxyzw.liltoon", "2.4.1"):
        raise ValueError("Review the package version and declarations before changing baseline")
    shaders = sorted((package / "Shader").glob("*.shader"))
    shaders = [path for path in shaders if not path.stem.startswith("ltspass")]
    variants = defaultdict(lambda: defaultdict(list))
    groups = {}
    for path in shaders:
        for key, group, kind, default, line in parse_shader(path):
            if groups.setdefault(key, group) != group:
                raise ValueError(f"Inconsistent group for {key}")
            variants[key][kind, default].append((path.stem, line))
    standard = sum(
        any(name == "lts" for files in specs.values() for name, _ in files)
        for specs in variants.values()
    )
    if (len(shaders), standard, len(groups)) != (52, 516, 603):
        raise ValueError("Unexpected inventory, check for missing or changed .shader files")
    native = {p.name: p for p in parameters()}
    out = io.StringIO()
    writer = csv.writer(out, lineterminator="\n")
    writer.writerow(
        [
            "阶段",
            "模块",
            "Unity 属性",
            "入口状态",
            "VMT 候选",
            "VMT 类型",
            "VMT 默认",
            "核对事项",
            "Unity 类型",
            "Unity 默认",
            "声明示例",
            "声明文件数",
            "变体差异及范围",
        ]
    )
    counts = Counter()
    for key, group in sorted(groups.items(), key=lambda item: (PHASE[item[1]], item[1], item[0])):
        specs = variants[key]
        mapping = classify(key, group, native)
        counts[mapping[0]] += 1
        # Pick the standard declaration first and list the exceptions with their own defaults.
        main = min(
            specs, key=lambda spec: (not any(s == "lts" for s, _ in specs[spec]), -len(specs[spec]))
        )
        name, line = min(specs[main], key=lambda pair: pair[0] != "lts")
        scopes = []
        for spec, files in specs.items():
            stems = {stem for stem, _ in files}
            others = {s.stem for s in shaders} - stems
            scope = (
                ("除 " + " ".join(sorted(others)) + " 外" if others else "全部")
                if len(others) < len(stems)
                else " ".join(sorted(stems))
            )
            scopes.append(("本行" if spec == main else " ".join(spec)) + " → " + scope)
        writer.writerow(
            [
                PHASE[group],
                group,
                key,
                *mapping,
                *main,
                f"{name}.shader:{line}",
                sum(map(len, specs.values())),
                " | ".join(scopes),
            ]
        )
    print(f"{len(shaders)} shaders, {standard} standard, {len(groups)} unique", dict(counts))
    return out.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path, help="Local lilToon 2.4.1 package root")
    parser.add_argument("--check", action="store_true", help="Verify the checked-in CSV")
    parser.add_argument("--output", type=Path, default=ROOT / "docs/liltoon-2.4.1.csv")
    args = parser.parse_args()
    data = audit(args.package).encode("utf-8-sig")
    if args.check:
        if args.output.read_text(encoding="utf-8-sig") != data.decode("utf-8-sig"):
            raise SystemExit(f"Outdated inventory: {args.output}")
    else:
        args.output.write_bytes(data)


if __name__ == "__main__":
    main()
