"""Chinese headings and SDK defaults for the generated VMT catalog."""

from .contract import parameters

GROUPS = {
    "各向异性": ("ANISOTROPY", "USEANISOTROPY"),
    "描边": ("OUTLINE", "USEOUTLINE"),
    "第二层主贴图": ("MAIN2ND", "USEMAIN2ND", "COLOR2ND"),
    "第三层主贴图": ("MAIN3RD", "USEMAIN3RD", "COLOR3RD"),
    "第一层发光": ("EMISSION", "USEEMISSION"),
    "第二层发光": ("EMISSION2ND", "USEEMISSION2ND"),
    "主色、色阶与 UV": ("MAIN",),
    "法线": ("BUMP", "USEBUMP"),
    "基础与光照": (
        "UNITYBC",
        "FLIPNORMAL",
        "AASTRENGTH",
        "LIGHT",
        "LOWLIGHT",
        "MONOCHROME",
        "ASUNLIT",
    ),
    "卡通阴影": ("BACKFACEFORCESHADOW", "SHADOW", "USESHADOW"),
    "第一层 MatCap": ("MATCAP",),
    "第二层 MatCap": ("MATCAP2ND",),
    "反射与镜面高光": (
        "REFLECT",
        "METALLIC",
        "SMOOTHNESS",
        "SPECULAR",
        "APPLYSPECULAR",
        "APPLYREFLECTION",
        "USEREFLECTION",
    ),
    "边缘光与边缘阴影": ("RIM", "USERIM"),
    "背光": ("BACKLIGHT", "USEBACKLIGHT"),
    "闪粉": ("GLITTER", "USEGLITTER"),
    "透明与预绘": ("ALPHAMASK", "ALPHATEST", "PREMULTIPLY", "TRANSPARENT", "PRECUTOFF"),
}
TYPES = {"FLOAT": "浮点", "INTEGER": "整数", "TEXTURE": "纹理", "VEC3": "三分量", "VEC4": "四分量"}


def catalog():
    params = parameters()
    groups = {name: [] for name in GROUPS}
    for param in params:
        # Select the longest prefix so MATCAP2ND precedes MATCAP.
        match = max(
            (
                (len(prefix), group)
                for group, prefixes in GROUPS.items()
                for prefix in prefixes
                if param.name.startswith(prefix)
            ),
            default=None,
        )
        if not match:
            raise ValueError(f"Choose a documentation group for {param.name}")
        groups[match[1]].append(param)
    lines = [
        "# Gmod-lilToon 参数索引",
        "",
        f"共 {len(params)} 个自定义参数。类型、声明默认值和英文提示取自 [parameters.inc](../src/native/material/parameters.inc)。",
        "请通过 `python -B tools/parameter_docs.py` 重新生成本页。基础材质变量与常用组合见[材质编写指南](materials.md)。",
        "空纹理显示为「未指定」。实际采样还取决于功能开关、纹理是否绑定和着色器变体。",
    ]
    for group, rows in groups.items():
        lines.extend(
            [
                "",
                "## " + group,
                "",
                "| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |",
                "|---|---|---|---|",
            ]
        )
        for p in sorted(rows, key=lambda p: p.name):
            default = f"`{p.default}`" if p.default else "未指定"
            help_text = p.help.replace("|", "&#124;")
            lines.append(f"| `${p.name.lower()}` | {TYPES[p.kind]} | {default} | {help_text} |")
    return "\n".join(lines) + "\n"
