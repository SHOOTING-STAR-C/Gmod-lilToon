# 通用参数扩展 v2

[材质指南](materials.md) · [多图 VMT](../src/materials/multi_demo.vmt) · [字段定义](../src/native/packed_fields.inc) · [开发指南](development.md)

GMod 的注册表保持 242 个自定义参数与 13 个内置参数。把同一组的多个数值写在一个已注册参数的引号内，开头的数字仍是该参数本身的取值。每个载体最多 511 个 ASCII 字节。纹理仍使用原 VMT 路径，贴图开关仍需显式配置。

```vmt
"$asunlit" "0.05|v2|minimum=0.35|tint=1,0.95,0.9"
"$shadowstrength" "0.9|v2|border=0.55|blur=0.16|tint=0.95,0.9,1"
"$anisotropyscale" "0.65|v2|width=0.8|across=0.4"
"$outlinezbias" "0|v2|uv=2,1,0,0|light=10,-8,1"
```

| 载体 | 数字前缀默认值 | 可选标签 | 作用 |
|---|---|---|---|
| `$asunlit` | 0 | minimum, maximum, mono, lift, tint | 光照下限、上限、单色化、暗部提亮、主光 RGB 倍率 |
| `$shadowstrength` | 1 | border, blur, border2, blur2, border3, blur3, env, tint | 三段边界和宽度、环境影响、三段阴影共用 RGB 倍率 |
| `$anisotropyscale` | 1 | width, across, shift, power, width2, across2, shift2, power2 | 两组高光的切线宽度、副切线宽度、偏移和权重 |
| `$outlinezbias` | 0 | uv, motion, hsvg, lit, light | [描边变换、动画、调色和受光](materials.md)，同时兼容 v1 |
| `$flipnormal` | 0 | back, shift, cap, cap2, cull, cut, smooth, atoc, dither, top, row0–3, ztest, write, src, dst, op, srcA, dstA, opA, channels | [双面、裁切和主通道](surface.md) |
| `$precutoff` | −1 | color, output, cull, write, ztest, src, dst, op, srcA, dstA, opA, channels | 透明预绘颜色、输出和独立状态 |
| `$bumpscale` | 1 | adjust, strength, layer2, layer3, matcap | 五组遮罩的缩放与偏移 |

枚举 t、o、z、l、r 的整数范围从 0 开始，上限依次为 2、4、8、10、255。m 只接受 0、1、14、15。

## 生成 VMT 行

将下面的 JSON 保存为 `settings.json`，执行 `python -B tools/pack_params.py settings.json`。已有 VMT 要保留非默认前缀时，请在 JSON 中传入原前缀值，并替换相应行。工具只输出输入涉及的组。

```json
{
  "_AsUnlit": 0.05, "_LightMinLimit": 0.35, "KeyLightTint": [1, 0.95, 0.9],
  "_ShadowStrength": 0.9, "_ShadowBorder": 0.55, "_ShadowBlur": 0.16, "ShadowTint": [0.95, 0.9, 1],
  "_AnisotropyScale": 0.65, "_AnisotropyTangentWidth": 0.8, "_AnisotropyBitangentWidth": 0.4,
  "_OutlineTex_ST": [2, 1, 0, 0], "_OutlineLitApplyTex": 1
}
```

- `--list` 输出所有输入名与分量类型。f 有限浮点数，u 为 0 到 1，b 为 0 或 1，p 为正数，n 为非负数，s 为 −1 到 1。颜色以线性数值填写。KeyLightTint、ShadowTint 与 LowLightLift 为本工程控制项。
- `--json-output` 输出以载体名为键、完整字符串为值的 JSON。将这份 JSON 传给 `--decode` 可还原属性。解码器只读取载体字典。旧的 `tools/pack_outline.py` 继续输出 v1。
- 同名独立参数只在该扩展字段明确提供时被覆盖。tint 乘入对应颜色，保留 Alpha。两项光照上下限都提供时必须有序。只写一项并与独立参数冲突时，下限按上限封顶。light 是组合字段，缺省分量补为 10、−8、0。
- 纯数值仍可直接写入。无效版本、重复或未知标签、错误长度和越界分量会使该组扩展整体失效，保留可解析的数字前缀。工具会拒绝不合法的输入，原生端在创建绘制状态时给出警告。
- 用材质代理修改载体时要写入完整字符串。直接写浮点会清除扩展。涉及采样器分配的更改需要重载材质，例如让第二束高光从零变为非零并启用噪声图。
