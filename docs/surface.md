# P1 双面、透明和遮罩

[参数协议](packed.md) · [双面裁切示例](../src/materials/coverage_demo.vmt) · [透明预绘示例](../src/materials/prepass_demo.vmt)

原有 VMT 可以继续使用。新字段使用 v2 数字前缀，布尔值为 0 或 1。通过 `python -B tools/pack_params.py --list` 查看原版属性与 VMT 标签对应关系。普通浮点写入会替换整串扩展参数。

## 选择表面模式

| 需求 | VMT 设置 | 行为 |
|---|---|---|
| 不透明 | 不设置透明或裁切标志 | 常规深度写入，一次表面绘制 |
| 硬裁切 | `$alphatest 1` | 默认使用 `$alphatestreference`，可用 cut 覆盖 |
| 平滑裁切 | 裁切并设置 `smooth=1` | 用屏幕导数估计边缘宽度，返回平滑 Alpha，剔除零覆盖像素 |
| 抗锯齿覆盖 | 裁切并设置 `atoc=1` | 平滑裁切并请求 SDK AlphaToCoverage，效果依赖 MSAA 和驱动 |
| 网点裁切 | 裁切并设置 `dither=1` | 4×4 屏幕空间抖动，优先于 smooth、atoc 和普通裁切，主通道和描边共用阈值 |
| 半透明 | `$translucent 1` | 常规混合，显式 cut 可丢弃低 Alpha 片元，默认不写深度 |
| 半透明预绘 | 半透明并设置非负 `$precutoff` | 主通道之前追加一次有独立阈值的绘制。负值关闭 |

建议分别选择裁切或半透明。预绘与双面单遍都不提供三角形排序。Unity TwoPass 的前后面排序、Overlay 队列、Stencil、任意深度偏移、逐 RGB 通道的颜色写入和独立 UV1–3 仍未接入。模型只有 UV0 时需要离线重映射额外坐标。

## 双面和主通道

```vmt
"$nocull" "1"
"$maintexuv" "[0.5 1 0 0]"
"$flipnormal" "1|v2|back=0.1,0.25,0.7,0.65|shift=1|cap=1|cull=0"
```

- 数字前缀控制背面法线翻转。cull 为 0 双面、1 隐藏正面、2 隐藏背面。省略时沿用 `$nocull`。隐藏正面使用 VFACE 丢弃，隐藏背面使用硬件剔除。
- shift 在主图缩放、滚动和旋转之前将背面 U 加 1。上例让正反面各读取一半图集。整张贴图循环且 U 缩放为 1 时可能看不出差异。独立主图 2/3、发光贴图和第二法线仍按各自坐标取样。
- back 是线性 RGBA。完成发光合成后，用受光的背面颜色按 A 混合，保留表面透明度。cap 和 cap2 分别屏蔽背面的第一和第二层 MatCap。背面强制阴影仍用 `$backfaceforceshadow`。
- cut 支持 0–1。透明模式下显式设置才会在像素程序中裁切。描边沿用底图和全局 Alpha 遮罩，未重算多层主图对透明度的改写。

## 抖动阈值

默认采用 0–15 的 Bayer 排列。可用 `python -B tools/pack_params.py settings.json --dither threshold.png` 读取 4×4 图像。工具按从上到下的顺序保留红通道 8 位整数，不缩放或转换伽马。导入图像时默认最大值 255，原图若仅用 0–15，需在 JSON 中设置 `"_DitherMaxValue": 15`。也可手写 DitherRow0 至 DitherRow3。阈值为 (红通道整数 + 1) / (最大值 + 2)。大于 4×4 的自定义纹理不能直接套用。

## 独立遮罩

```vmt
"$bumpscale" "1|v2|adjust=1,1,0.5,0|strength=2,2,0,0|layer2=1,1,0.25,0|layer3=1,1,0,0|matcap=1,1,0,0"
```

前缀为第一法线强度。adjust、strength、layer2、layer3、matcap 分别控制调色遮罩、第二法线强度遮罩、主图 2/3 混合遮罩和第一层 MatCap 遮罩。每项是相对主图坐标的 XY 缩放及 ZW 偏移。第二层 MatCap 继续使用 `$matcap2ndmaskuv`。原组合的采样器上限和降级规则保持不变。

## 预绘与渲染状态

```vmt
"$translucent" "1"
"$flipnormal" "1|v2|cut=0.03|write=0|src=5|dst=10|srcA=1|dstA=10"
"$precutoff" "0.7|v2|color=0.78,0.85,1,1|output=1|cull=2|write=1|ztest=4"
```

预绘取底色与遮罩后乘 color，用结果的 Alpha 与前缀比较。output 为 0 继续光照、1 输出乘色后的底图、2 输出纯 color。三种模式都保留镂空。直接输出仍共享表面程序，没有额外占用采样器。

主通道写在 `$flipnormal`，预绘写在 `$precutoff`。省略字段时沿用原状态。以下字段使用 Unity 枚举数字。

| 标签 | 取值 |
|---|---|
| write | 0 关闭深度写入，1 开启 |
| ztest | 0 近似始终通过，1 从不，2 小于，3 等于，4 小于等于，5 大于，6 不等，7 大于等于，8 始终 |
| src、dst | 0 零，1 一，2 目标色，3 源色，4 反目标色，5 源 Alpha，6 反源色，7 目标 Alpha，8 反目标 Alpha，9 源 Alpha 饱和，仅源端可用，10 反源 Alpha |
| op | 0 加，1 减，2 反减，3 最小，4 最大 |
| srcA、dstA、opA | 独立 Alpha 混合，任意一项启用后，缺省分量取 1、10、0 |
| channels | 0 全关，1 仅 Alpha，14 仅 RGB，15 全开。其他值会触发该组回退 |

混合因子不会自动预乘颜色。按输入与输出需要配置 `$premultiply`。更改剔除、混合、深度、透明、预绘开关或纹理组合后应重新载入材质。
