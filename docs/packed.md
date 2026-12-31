# 把多个设置写进一个参数（v2）

[材质指南](materials.md) · [多图 VMT](../src/materials/multi_demo.vmt) · [字段定义](../src/native/material/packed_fields.inc) · [开发指南](development.md)

GMod 最多只让注册 242 个自定义参数和 13 个内置参数，已经满了。所以同一组相关的数值会挤在一个已注册参数的引号里写：开头还是这个参数自己的值，后面用 `|v2|` 接命名字段。每个参数串最多 511 个 ASCII 字节。纹理还是走普通的 VMT 路径，贴图开关也还是要单独显式写。

```vmt
"$asunlit" "0.05|v2|minimum=0.35|tint=1,0.95,0.9"
"$shadowstrength" "0.9|v2|border=0.55|blur=0.16|tint=0.95,0.9,1"
"$anisotropyscale" "0.65|v2|width=0.8|across=0.4"
"$outlinezbias" "0|v2|uv=2,1,0,0|light=10,-8,1"
```

七个承载参数：

| 承载参数 | 数字前缀默认值 | 可加的字段 | 作用 |
|---|---|---|---|
| `$asunlit` | 0 | minimum, maximum, mono, lift, vertex, tint | 光照下限和上限、单色化、旧版暗光补偿、补光强度、主光 RGB 倍率 |
| `$shadowstrength` | 1 | border, blur, border2, blur2, border3, blur3, env, tint | 三段阴影的边界和宽度、环境影响、三段阴影共用的 RGB 倍率 |
| `$anisotropyscale` | 1 | width, across, shift, power, width2, across2, shift2, power2 | 两组高光的切线宽度、副切线宽度、偏移和权重 |
| `$outlinezbias` | 0 | uv, motion, hsvg, lit, light | 描边的变换、动画、调色和受光，也兼容 v1（详见[材质指南](materials.md)） |
| `$flipnormal` | 0 | back, shift, cap, cap2, cull, cut, smooth, atoc, dither, top, row0–3, ztest, write, src, dst, op, srcA, dstA, opA, channels | 双面、裁切和主通道状态（详见[表面设置](surface.md)） |
| `$precutoff` | −1 | color, output, cull, write, ztest, src, dst, op, srcA, dstA, opA, channels | 透明预绘的颜色、输出和独立状态 |
| `$bumpscale` | 1 | adjust, strength, layer2, layer3, matcap | 五组遮罩的缩放和偏移 |

枚举 t、o、z、l、r 的整数从 0 开始，上限依次是 2、4、8、10、255；m 只接受 0、1、14、15。

## 用工具生成 VMT 行

走[作者工具](addon-vcs.md)的模型不用手写这些字符串。把要设置的字段写成和 VMT 同名的 `coat.packed.json`，放在 `coat.vmt` 旁边，编译模型包时工具会自动展开成承载参数行并插进生成的 VMT；源 VMT 里不要再写这些承载参数。完整步骤看[生成和核对扩展参数](addon-vcs.md#在-windows-上生成和核对扩展参数)。

也可以单独预览和还原生成的参数行，不经过模型编译：

```powershell
.\liltoon-vcs.exe pack coat.packed.json
.\liltoon-vcs.exe pack coat.packed.json | Set-Content -Encoding utf8 coat.params.txt
.\liltoon-vcs.exe decode coat.params.txt
```

`pack` 读一个扁平 JSON 对象，属性名用原版 lilToon 属性名或工程自定义控制项；`decode` 读一行或多行承载参数，还原成属性 JSON 方便核对。已有 VMT 如果想保留非默认的前缀值，就在 JSON 里把原来的前缀值也写上。工具只输出你输入里涉及的那几组。

```json
{
  "_AsUnlit": 0.05, "_LightMinLimit": 0.35, "KeyLightTint": [1, 0.95, 0.9],
  "_ShadowStrength": 0.9, "_ShadowBorder": 0.55, "_ShadowBlur": 0.16, "ShadowTint": [0.95, 0.9, 1],
  "_AnisotropyScale": 0.65, "_AnisotropyTangentWidth": 0.8, "_AnisotropyBitangentWidth": 0.4,
  "_OutlineTex_ST": [2, 1, 0, 0], "_OutlineLitApplyTex": 1
}
```

- 组件类型：f 是任意有限浮点，u 是 0 到 1，b 是 0 或 1，p 是正数，n 是非负数，s 是 −1 到 1；整数枚举的范围见下文各处说明。颜色按线性值填。KeyLightTint、ShadowTint 是工程扩展。LowLightLift 只对旧版程序有效。`_VertexLightStrength` 默认为 0，设为 1 可启用全部补光。
- 作者包里的 `packed.schema.json` 列出了全部可用属性、类型和默认值；配到 VS Code 里可以补全和做范围提示。跨字段限制和 511 字节限制由 `pack` 和模型编译检查。
- 只有扩展字段里明确写了，才会覆盖同名的独立参数。`tint` 会乘到对应颜色上，Alpha 不变。上下限两个都写时，下限不能高于上限；只写一个又和独立参数打架时，下限会被上限封顶。`light` 是个组合字段，没写的分量补成 10、−8、0。
- 只写纯数字当然也行。版本不对、标签重复或未知、长度不对、分量越界，这一组扩展就整体作废，只保留能读出来的数字前缀。工具会直接拒绝不合法的输入，原生端在创建绘制状态时会打警告。
- 用材质代理改这些参数时要写完整字符串，直接写浮点会把扩展清掉。改了会影响采样器分配的设置（比如把第二束高光从 0 调成非零又开了噪声图），先用作者工具重新编译模型包，再重载材质。
- 源码仓库里的旧脚本 `tools/pack_params.py` 和 `tools/pack_outline.py` 仍留给核心开发与测试用；制作模型时直接用作者工具。
