# 双面、透明和遮罩

[参数协议](packed.md) · [双面裁切示例](../src/materials/coverage_demo.vmt) · [透明预绘示例](../src/materials/prepass_demo.vmt)

这些设置写在作者工具编译前的源 VMT 或同名的 `coat.packed.json` 里，由作者工具展开并编译进模型自己的 VCS 包；没有绑定或没编译过的材质会回退到原生材质。新字段都写在 v2 扩展里，布尔值写 0 或 1。字段含义见[扩展参数格式](packed.md)，也可以用 `liltoon-vcs.exe pack` 和 `decode` 生成、核对参数行。注意：用代理直接写浮点会把整串扩展参数冲掉。

## 先选表面模式

| 想要的效果 | VMT 怎么写 | 会发生什么 |
|---|---|---|
| 不透明 | 不写透明或裁切标志 | 正常写深度，表面画一次 |
| 硬裁切 | `$alphatest 1` | 默认用 `$alphatestreference`，可以用 cut 覆盖 |
| 平滑裁切 | 裁切 + `smooth=1` | 用屏幕导数估边缘宽度，输出平滑 Alpha，覆盖率为 0 的像素丢掉 |
| 抗锯齿覆盖 | 裁切 + `atoc=1` | 平滑裁切，并请求 SDK 的 AlphaToCoverage。效果看 MSAA 和驱动 |
| 网点裁切 | 裁切 + `dither=1` | 屏幕空间 4×4 抖动，优先于 smooth、atoc 和普通裁切，主通道和描边共用一个阈值 |
| 半透明 | `$translucent 1` | 普通混合。写了 cut 可以丢掉低 Alpha 像素，默认不写深度 |
| 半透明预绘 | 半透明 + 非负的 `$precutoff` | 主通道之前多画一遍写深度，阈值单独设。负值等于关掉 |

裁切和半透明建议二选一。预绘和双面单遍都做不了三角形排序。Unity 里 TwoPass 的前后面排序、Overlay 队列、Stencil、任意深度偏移、按 RGB 通道分别写颜色、独立的 UV1–3，这里都还没有。模型只有 UV0 的话，额外坐标得离线重映射。

## 双面和主通道

```vmt
"$nocull" "1"
"$maintexuv" "[0.5 1 0 0]"
"$flipnormal" "1|v2|back=0.1,0.25,0.7,0.65|shift=1|cap=1|cull=0"
```

- 最前面那个数字控制背面法线翻不翻。`cull` 是 0 双面、1 不画正面、2 不画背面；不写就跟着 `$nocull`。不画正面靠 VFACE 丢弃，不画背面靠硬件剔除。
- `shift` 在主图缩放、滚动、旋转之前把背面 U 加 1。上面例子让正反面各读图集的一半。如果整张贴图在循环而且 U 缩放是 1，可能看不出区别。第二、第三主图、发光图和第二法线还是按各自的坐标取样。
- `back` 是线性 RGBA。发光合成完之后，用受光的背面颜色按 A 混进去，表面透明度不变。`cap` 和 `cap2` 分别屏蔽背面的第一、第二层 MatCap。背面强制阴影还是用 `$backfaceforceshadow`。
- `cut` 取 0 到 1。半透明模式下只有显式写了才会在像素程序里裁。描边沿用底图和全局 Alpha 遮罩，多层主图对透明度的改写不会在描边上重算。

## 抖动阈值

默认是 0–15 的 Bayer 顺序。想用自定义图，把 4×4 图片红通道按从上到下、从左到右的 8 位整数写进 `coat.packed.json` 的 `DitherRow0` 到 `DitherRow3`（每行 4 个数），并设 `_UseDither` 和 `_DitherMaxValue`。读取时不缩放也不做伽马转换。默认最大值是 255；如果你的图只用 0–15，就在 JSON 里写 `"_DitherMaxValue": 15`。阈值公式是 `(红通道整数 + 1) / (最大值 + 2)`。比 4×4 大的自定义图不能直接用。源码仓库里的 `tools/pack_params.py --dither` 可以从 PNG 取这些数，作者包里不带 Python 工具。

## 独立遮罩

```vmt
"$bumpscale" "1|v2|adjust=1,1,0.5,0|strength=2,2,0,0|layer2=1,1,0.25,0|layer3=1,1,0,0|matcap=1,1,0,0"
```

第一个数字是第一法线的强度。后面 `adjust`、`strength`、`layer2`、`layer3`、`matcap` 分别对应调色遮罩、第二法线强度遮罩、第二主图遮罩、第三主图遮罩和第一层 MatCap 遮罩，每项是相对主图坐标的 XY 缩放和 ZW 偏移。第二层 MatCap 还是用 `$matcap2ndmaskuv`。原来的采样器上限和降级规则不变。

## 预绘和渲染状态

```vmt
"$translucent" "1"
"$flipnormal" "1|v2|cut=0.03|write=0|src=5|dst=10|srcA=1|dstA=10"
"$precutoff" "0.7|v2|color=0.78,0.85,1,1|output=1|cull=2|write=1|ztest=4"
```

预绘先把底色和遮罩取出来，乘上 `color`，拿结果的 Alpha 和前缀（上面的 0.7）比较。`output` 为 0 就接着走光照，1 输出乘过颜色的底图，2 输出纯 `color`。三种模式都保留镂空。直接输出用的还是同一个表面程序，不额外占采样器。

主通道的设置在 `$flipnormal` 里写，预绘的在 `$precutoff` 里写。不写的字段沿用原状态。下面这些字段的数值就是 Unity 的枚举值：

| 标签 | 取值 |
|---|---|
| write | 0 不写深度，1 写深度 |
| ztest | 0 近似总是通过，1 从不通过，2 小于，3 等于，4 小于等于，5 大于，6 不等于，7 大于等于，8 总是通过 |
| src、dst | 0 零，1 一，2 目标色，3 源色，4 反目标色，5 源 Alpha，6 反源色，7 目标 Alpha，8 反目标 Alpha，9 源 Alpha 饱和（只能用在源端），10 反源 Alpha |
| op | 0 加，1 减，2 反减，3 取最小，4 取最大 |
| srcA、dstA、opA | 单独的 Alpha 混合。只要启用其中任意一项，没写的分量按 1、10、0 补 |
| channels | 0 全关，1 只写 Alpha，14 只写 RGB，15 全开。其他值会让这一组退回原状态 |

混合因子不会自动预乘颜色，按需要自己配 `$premultiply`。改了剔除、混合、深度、透明、预绘开关或者纹理组合以后，先用作者工具重新编译模型包并替换生成的 VMT 和 VCS，再重新载入材质。
