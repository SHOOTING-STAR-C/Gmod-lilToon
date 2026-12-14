# 材质编写指南

先按[视觉效果](effects.md)选参数，再参考下方组合约束。

[双面与透明设置](surface.md) 包含三组新增 v2 参数、4×4 抖动图导入、裁切和预绘示例，以及各绘制状态的适用范围。

[项目首页](../README.md) · [完整参数表](parameters.md) · [渲染流程](architecture.md)

## 让新模型使用 Gmod-lilToon

先查[哪些改动需要重新编译](vmt-fallback.md#哪些改动需要重新编译)。以下示例假定核心已安装。兼容未安装核心的玩家时，请补上[原生回退文件和引用](vmt-fallback.md#最小可回退示例)。更换数值后如出现 `PS32 profile missing`，当前组合已退到基础光照，需核对构建输入。此警告与采样器不足分开处理。

1. 客户端先安装[公共组件](deployment.md)。在控制台运行 `lil_status`，确认示例材质识别成功。
2. 在自己的 addon 内，按模型的材质搜索路径创建 VMT。例如模型使用 `models/example/coat` 时，文件放在 `materials/models/example/coat.vmt`。
3. 下例需要同目录的 `coat_base.vtf` 与 `coat_normal.vtf`。没有法线图时删掉 `$bumpmap` 和 `$bumpscale` 两行。VMT 内使用相对于 `materials/` 的路径，不带扩展名。

```vmt
"Gmod-lilToon"
{
    "$model" "1"
    "$basetexture" "models/example/coat_base"
    "$bumpmap" "models/example/coat_normal"
    "$bumpscale" "0.8"
    "$useshadow" "1"
    "$shadowborder" "0.5"
    "$shadowblur" "0.08"
    "$shadowstrength" "0.85"
    "$lightminlimit" "0.05"
    "$lightmaxlimit" "1"
}
```

也可以从[可直接加载的公共示例](../src/materials/demo.vmt)开始。它只引用引擎白色贴图与构建生成的 `cap.vtf`、`mask.vtf`。新模型可以沿用相同的材质类型，无需额外的模型 Lua 脚本。

## 主色、遮罩与双法线

[独立示例](../src/materials/surface_demo.vmt) 随公共包发布。给带 UV0 的测试网格指定 `lilsource/surface_demo`，可观察滚动的蓝色斜纹、分区色调、裁切条纹和固定在网格上的织纹。示例使用构建脚本生成的贴图。将 `$maintex_scrollrotate` 改成 `[0 0 0 0]` 可冻结主图，再逐项关闭调整或遮罩。

| 输入 | 约定 |
|---|---|
| `$maincolor` | 线性 RGBA，默认全 1。与 Source 的 `$color` 和 `$alpha` 调制相乘。导出同一颜色时只写一处 |
| `$maintexuv` | `[缩放U 缩放V 偏移U 偏移V]`。先应用引擎底图矩阵，再按 `$unitybc` 选择采样方向，最后应用本项。避免将同一变换写两次 |
| `$maintex_scrollrotate` | `[U速度 V速度 初始角 角速度]`，角度为弧度，时间为秒。绕中心旋转后叠加滚动，负速度也按周期循环 |
| `$maintexhsvg` | `[色相偏移 饱和度 明度 伽马]`。色相以一圈为 1，默认 `[0 1 1 1]`。先做幂运算，再调整 HSV |
| `$maingradationtex`、`$maingradationstrength` | 横向渐变图，建议关闭重复并启用线性过滤。以显示空间的 R/G/B 分别查表，读取对应通道并解码回线性，强度默认 0。缺图时为白色 |
| `$maincoloradjustmask` | 红通道决定 HSVG 和渐变对原色的联合影响，白色全量，黑色保留原色。之后才乘调制色 |
| `$alphamask`、`$alphamaskuv` | 红通道按主 UV 再应用独立缩放和偏移。结果为 `saturate(R × $alphamaskscale + $alphamaskvalue)`。反相可用 −1 和 1 |
| `$alphamaskmode` | 0 关闭，1 替换，2 相乘，3 饱和加，4 饱和减。与已乘调制色的 Alpha 合成，之后交给透明混合或裁切。需另开 `$alphatest` 或 `$translucent` |
| `$usebumpmap`、`$bumpuv` | 第一层默认对已绑定的法线开启。在主图动画后的坐标上再做法线独立变换 |
| `$usebump2ndmap`、`$bump2ndmap`、`$bump2nduv` | 显式设为 1 并绑定第二张法线。可独立使用。第二层只支持原始 UV0，使用自己的缩放与偏移，不跟随主图动画 |
| `$bump2ndscale`、`$bump2ndscalemask` | 第二层 XY 强度乘遮罩红通道，遮罩跟随主图。切线法线的 XY 相加，Z 相乘，变换到世界空间后归一化 |

新增的调整遮罩、透明遮罩、法线强度遮罩都按线性数据读，缺图按白色处理。渐变图也关闭硬件 sRGB 解码，由着色器处理显示空间。两张法线必须使用相同编码。`$unitybc 1` 对两张法线都采用 DXT5nm 解码并反转切线 Y。此选项对旧版 MatCap 等遮罩的 sRGB 行为保持原样。

切换涉及纹理绑定的功能时应重载材质，让 Source 重建采样器状态。不要依赖运行时代理直接切换程序和纹理槽。

## 第二、第三层主贴图和双发光

[完整示例](../src/materials/layers_demo.vmt) 使用公共包里的 `lilsource/surface` 与 `lilsource/orbit`。将 `lilsource/layers_demo` 指定给带 UV0 的网格，观察两层图案与相位相反的青色、橙色发光。每一层都有独立开关。将发光的 Blink 首分量设为 0 可消除闪烁，滚动与角速度清零可冻结贴图。

下面的片段可以放进已有 `Gmod-lilToon` 材质的大括号内。图案保持 65% 受光，发光层每四秒完成一次明暗循环。

```vmt
"$usemain2ndtex" "1"
"$main2ndtex" "lilsource/orbit"
"$color2nd" "[0.3 0.65 1 0.75]"
"$main2ndtexblendmode" "2"
"$main2ndenablelighting" "0.65"
"$useemission" "1"
"$emissionmap" "lilsource/orbit"
"$emissioncolor" "[0.1 0.6 1.2 1]"
"$emissionblend" "0.6"
"$emissionblink" "[0.7 0 1.570796 0]"
```

### 主贴图叠加

下表以第二层为例，第三层将 `2nd` 换成 `3rd`。主纹理读取 sRGB，颜色向量是线性 RGBA，贴图和遮罩缺省为白色。

| 参数 | 约定 |
|---|---|
| `$usemain2ndtex`、`$main2ndtex`、`$color2nd` | 开关、纹理、染色与不透明度。默认关闭 |
| `$main2ndtexuv`、`$main2ndtexangle`、`$main2ndtex_scrollrotate` | 原始 UV0 的缩放与偏移、弧度角、动画。动画 XY 是每秒位移，W 是角速度，静态角度使用单独的 Angle 参数 |
| `$main2ndblendmask` | 读取动画后主图 UV 上的线性红通道，乘到此层 Alpha |
| `$main2ndtexblendmode` | 0 正常覆盖，1 相加，2 滤色，3 相乘。随后按有效权重插值 |
| `$main2ndenablelighting` | 1 全部参与光照，0 全部在光照之后混合。中间值先用受光权重混一次，补光结束后再混剩余权重 |
| `$main2ndtexalphamode` | 0 用层 Alpha 混合颜色。裁切或透明材质可用 1 替换、2 乘、3 加、4 减写入表面 Alpha，此后该层颜色权重按 1 计算。最终再应用 `$alphamask` |
| `$main2ndtex_cull` | 0 双面，1 隐藏正面，2 隐藏背面。作用于此层 Alpha，不能恢复已被整个材质剔除的面 |
| `$main2ndtexisdecal`、`$main2ndtexshouldcopy`、`$main2ndtexshouldflipcopy` | 限定单位 UV 矩形、复制右半区、翻转复制区。贴花模式使用边界硬裁切，不重复回绕 |
| `$main2ndtexismsdf` | 线性读取 RGB 距离场，取中值和屏幕导数生成边缘透明度，颜色由染色向量决定 |

### 发光

第一层使用 `$useemission` 与 `$emission…`，第二层使用 `$useemission2nd` 与 `$emission2nd…`。两层依次作用在高光、反射和闪粉之后。发光影响本材质的颜色，不会照亮邻近模型。屏幕泛光由游戏后处理决定。

| 参数 | 约定 |
|---|---|
| `$emissioncolor`、`$emissionmap` | 线性 HDR RGBA 乘 sRGB 发光图。最终显示范围仍受目标缓冲与后处理限制 |
| `$emissionmapuv`、`$emissionmap_scrollrotate` | 从原始 UV0 开始，先 ST 后旋转与滚动。动画 Z 是弧度角，W 是弧度每秒 |
| `$emissionblendmask`、`$emissionblendmaskuv`、`$emissionblendmask_scrollrotate` | 遮罩逐通道乘 RGBA，RGB 按 sRGB 解码，Alpha 线性。静态遮罩从主图 UV 取样，设置非零动画后从 UV0 单独计算 |
| `$emissionblend`、`$emissionblendmode` | 强度默认 1，模式编号同主图，默认相加。透明表面额外乘最终表面 Alpha |
| `$emissionblink` | `[幅度 方波开关 角速度 相位]`，时间单位为秒。第一项为 0 时恒亮。角速度为每秒弧度，两个发光层可错相 |
| `$emissionmainstrength`、`$emissionfluorescence` | 分别控制受光前底色和反向光照响应对发光颜色的影响 |

### 组合限制

普通多层表面为底图、第一法线、闪粉、四层贴图和全局 Alpha 遮罩保留 8 个槽。其余 8 个槽可按下表估算。主 UV 动画、边缘光和背光不另占采样器。

| 功能 | 占用槽数 |
|---|---:|
| 第一层 MatCap | 2 |
| 启用第二层 MatCap | 两层合计 4，即使单独启用第二层 |
| 反射和金属度 | 4，含双立方体贴图位置 |
| 第二、第三主图和两层发光的独立混合遮罩 | 每个已启用且有贴图的遮罩 1 |
| 主色 HSVG 或渐变 | 两项合计 2 |
| 第二法线与强度遮罩 | 合计 2 |

例如单 MatCap、反射、第二主图遮罩和第一发光遮罩共占 2 + 4 + 1 + 1 = 8 个槽，可以一起用，闪粉也可开启。此时再开第二法线会超出预算。阴影贴图和各向异性另查下方的组合限制。

出现 `no layer sampler layout` 时保留原表面并跳过四个新增层。日志中的 masks 从低位到高位分别代表第二、第三主图和两层发光的遮罩。可优先移除无效遮罩，或在混合语义允许时把同 UV 静态遮罩预乘进对应纹理的 Alpha。修改开关与贴图绑定后重载材质。

## 各向异性、三段阴影贴图和描边

[独立示例](../src/materials/style_demo.vmt) 使用公共包生成的 `flow`、`shade`、`bands` 贴图。把 `lilsource/style_demo` 赋给具有 UV0、平滑法线和切线的封闭网格，固定灯光并旋转视角。先关掉 `$useoutline`，再关掉 `$useanisotropy`，可以依次看出轮廓和两束高光的贡献。

### 各向异性

- 直接高光需要 `$usereflection 1`、`$applyspecular 1`、`$useanisotropy 1` 和 `$anisotropy2reflection 1`。可用 `$applyreflection 0` 关闭环境项，单独观察高光。两层 MatCap 由 `$anisotropy2matcap`、`$anisotropy2matcap2nd` 各自选择是否使用弯曲法线。
- `$anisotropyscale` 在 −1 到 1 之间，正负号交换切线与副切线方向。线性遮罩 `$anisotropyscalemask` 的红通道控制局部强度。方向图 `$anisotropytangentmap` 按切线空间法线解码，遵循 `$unitybc`。未绑定或与法线平行时使用网格切线。三张各向异性图均读取主 UV。
- 两组高光分别用 `$anisotropy` 和 `$anisotropy2nd` 作前缀。`tangentwidth`、`bitangentwidth` 控制横纵宽度，`shift` 移动高光，`specularstrength` 控制权重。第二组权重默认为零。`shiftnoisescale` 控制噪声偏移。`$anisotropyshiftnoisemask` 读取线性红通道并减去 0.5，缺图按白色。无需噪声时将两组噪声系数设为零。
- 光滑度与各向异性共同控制粗糙度。调参时先保留中等光滑度并关闭第二束，确认高光方向后再叠加第二束。高光过曝时降低强度，避免宽度接近零。

### 三段阴影贴图

启用 `$useshadow 1` 后，沿主 UV 读取阴影颜色和遮罩。这里处理材质的明暗带，地图投射阴影与手电深度图尚未接入。

| 输入 | 计算方式 |
|---|---|
| `$shadowcolortex`、`$shadow2ndcolortex`、`$shadow3rdcolortex` | RGB 按 sRGB 读取，Alpha 控制从底色到阴影贴图颜色的插值。随后乘对应段阴影色。第二、第三段还要给各自的阴影色向量设置非零 Alpha |
| `$shadowstrengthmask` | 线性 R 乘全局阴影强度，黑色取消明暗带 |
| `$shadowbordermask` | 线性 R/G/B 分别控制三段明暗边界。`$shadowaoshift` 的 XY 和 ZW 分别对应前两段的缩放和偏移，`$shadowaoshift2` 的 XY 对应第三段 |
| `$shadowpostao` | 0 在应用分段阈值前乘 AO，1 在分段之后乘 |
| `$shadowblurmask` | 线性 R/G/B 分别乘三段模糊宽度 |
| `$shadownormalstrength`、`$shadow2ndnormalstrength`、`$shadow3rdnormalstrength` | 分段控制法线贴图影响，0 使用原始表面法线，1 使用扰动后的法线 |
| `$backfaceforceshadow` | 控制背面额外变暗的比例，需要材质本身允许显示背面 |

### 描边

`$useoutline 1` 且 `$outlinewidth` 大于 0 时追加一次背面外壳绘制。宽度按厘米换算为 Source 单位，默认 0.08。`$outlinefixwidth` 在一米内按相机距离缩小外扩量，远处仍按几何宽度投影。`$outlinezbias` 直接偏移归一化深度，建议从零开始。

`$outlinecolor` 是线性 RGBA，与 `$outlinetex` 相乘。`$outlineenablelighting` 控制环境光和主光的影响。透明和裁切物体沿用底图与全局 Alpha 遮罩。多层主图单独改写的 Alpha 暂未在外壳重算。开口网格、分裂法线、互相穿插的薄片和多层半透明网格可能露出背面或产生接缝。

### 独立描边纹理与受光

有些旧 VMT 依赖引擎把未声明数值读作零。本版本对缺省参数应用[参数表](parameters.md)中的默认值，显式的零保持不变。比如要关闭默认阴影，写入 `"$useshadow" "0"`。

`$outlinezbias` 仍接受单个数值。可在同一引号内附加版本标记和命名字段，这样保留原来的 255 项声明。建议通过 [pack_outline.py](../tools/pack_outline.py) 从 JSON 生成这一行。每个向量写成数字数组，颜色按线性值输入。

```text
"$outlinezbias" "0|v1|uv=2,1,0,0|motion=0.05,0,0,0|hsvg=0.08,1,1,1|lit=0.7,0.35,0.85,0.75|light=10,-8,1"
```

| 字段 | lilToon 输入 | 规则 |
|---|---|---|
| 数值前缀 | `_OutlineZBias` | 仍为归一化深度偏移 |
| `uv` | `_OutlineTex_ST` | XY 缩放、ZW 偏移。扩展模式从 UV0 起算 |
| `motion` | `_OutlineTex_ScrollRotate` | XY 每秒滚动量，Z 初始弧度，W 每秒旋转弧度 |
| `hsvg` | `_OutlineTexHSVG` | 色相圈数、饱和度、明度、正伽马 |
| `lit` | `_OutlineLitColor` | 受光色 RGBA，A 为混合强度 |
| `light` | `_OutlineLitScale`、`_OutlineLitOffset`、`_OutlineLitApplyTex` | 默认 10,-8,0。最后一项为 1 时受光颜色乘贴图 |

`python -B tools/pack_outline.py outline.json` 读取只含上述原版属性的对象。串长最多 511 个 ASCII 字节。重复、未知或无效字段会触发警告并使用普通描边。用 Lua 更新整个字符串时使用 `SetString`，`SetFloat` 会覆盖扩展字段。世界投射阴影衰减尚未接入 `_OutlineLitShadowReceive`。

### 采样器预算

阴影与高光只在主通道计算。已有材质未启用这些扩展时保留原程序。新路径根据 MatCap 数量、反射、主色调整与第二法线、多层遮罩和实际贴图选择[布局表](../src/native/style_profiles.inc)。描边有独立的三个纹理槽。

没有 MatCap、第二法线、调色和多层贴图时，主法线、Alpha 遮罩、拆分 HDR 反射、六张阴影贴图和三张各向异性贴图可以同时使用，此时 16 个槽全部占满。再开闪粉会争用 s9。优先去掉不用的图，例如两个噪声强度都为零时系统已忽略噪声图。贴图与开关需要在材质重载时同步修改。

关闭闪粉后，双 MatCap + 反射 + 调色或第二法线可以用 s9 再接一张 `$shadowstrengthmask`。部分多层布局也支持这一用法。[单图示例](../src/materials/joint_demo.vmt) 沿用原有快速路径。[多图示例](../src/materials/multi_demo.vmt) 同时使用阴影强度、第一层阴影色、各向异性切线和比例四张贴图。参数写法见[通用扩展](packed.md)。

有可用多层布局时，新增路径可用的样式贴图数为 6 减去启用的第二、第三主图与两层发光的数量，再减去透明遮罩和闪粉各占的一格。比如主图 2 加发光 1 可容纳四张，开启闪粉后剩三张。该公式只描述多图补充路径，已有固定布局优先。

若日志出现 `no matching style sampler layout`，该组合没有匹配的预编译布局。保留原有表面路径和独立描边，跳过新增阴影贴图与各向异性。预编译布局有限，实际贴图数少于 16 也可能遇到组合限制。已有多层资源组超限时仍使用上文的多层回退规则。

## 按效果接入

| 效果 | 最少需要核对的内容 |
|---|---|
| 法线 | 普通 Source RGB 法线保持 `$unitybc 0`。使用 Unity 原始压缩数据时应成套导出 |
| MatCap | 指定 `$matcaptex` 和混合强度。第二层绑定 `$matcap2ndtex`。遮罩缺省按白色处理 |
| 金属 | 启用 `$usereflection 1`，配置金属度、光滑度及反射图。`$applyspecular` 控制直接镜面，`$applyreflection` 控制环境项 |
| 暗部 | 先校准 `$lightminlimit` 和 `$lightmaxlimit`。`$lowlightlift 0` 可单独关闭 Source 暗光补偿 |
| 边缘与背光 | 分别检查 `$userim`、`$userimshade`、`$usebacklight`，再微调边界和法线权重 |
| 闪粉 | 启用 `$useglitter 1`，核对 `$glittercolortex` 和 UV。固定相机时要检查随时间变化的亮点 |
| 透明 | 区分裁切、透明混合和深度预绘。`$precutoff` 默认 −1，只有透明材质设置非负阈值才额外绘制一次 |

## 常用参数

| 参数 | 用法 |
|---|---|
| `$lowlightlift` | Source 暗光补偿，默认 0.65，0 关闭。亮度接近 1 时逐步退出，按最亮通道选择统一增益 |
| 极暗场景 | 启用暗光补偿时，使用材质限幅前的场景光，包括环境光、主光和附加灯。最亮通道在线性 0 到 0.05 之间时，表面、反射、MatCap 和闪粉平滑淡入。达到 0.05 后沿用普通光照。自发光在此之后合成，完全不受光的材质保持原亮度。设为 `$lowlightlift 0` 可保留严格的材质光照下限。 |
| `$monochromelighting`、`$asunlit` | 对应 lilToon 光照去色与无光照混合，默认 0 |
| `$reflectioncubehigh`、`$reflectioncuberange` | 配套导出器生成的高位立方体贴图与线性范围。低位保存在 `$reflectioncubetex`。普通线性立方体贴图只用后者，范围保持默认 0 |
| `$basetexture`、`$bumpmap`、`$bumpscale` | 底图、可选的 Source RGB 切线法线、法线 XY 强度 |
| `$shadowcolor`、`$shadow2ndcolor` | 第一段 RGB 与第二段 RGBA，线性空间，第二段 A 是混合权重 |
| `$shadowborder`、`$shadowblur`、对应的 `$shadow2ndborder`、`$shadow2ndblur` | 对半兰伯特值分别设阈值和过渡宽度，通常在 0 到 1 之间 |
| `$shadowstrength` | 阴影颜色混合强度，0 到 1 |
| `$matcaptex`、`$matcapblendmask` | 前者是按视线和法线采样的 RGBA 高光图，后者按模型底图 UV 读取线性 RGB 权重，缺省为白 |
| `$matcapblend`、`$matcapmainstrength` | 分别控制整层透明度和底色对高光的染色量 |
| `$matcapblendmode` | 0 普通、1 加法、2 滤色、3 正片叠底 |
| `$matcapenablelighting`、`$matcapshadowmask` | 场景光对高光颜色、第一段阴影对高光权重的影响，0 到 1 |
| `$matcapzrotcancel` | 1 用世界上方向保持高光直立，0 跟随相机滚转 |
| `$matcapperspective`、`$matcap2ndperspective` | 分别选择每像素视线（1）或统一的相机朝向（0） |
| `$matcapuv`、`$matcap2nduv` | 各层在中心化投影坐标上的缩放 XY 和偏移 ZW，默认 `[1 1 0 0]` |
| `$aastrength` | 控制分段明暗、边缘光和分段高光的屏幕导数平滑，默认 1 |
| `$specularnormalstrength`、`$reflectionnormalstrength` | 控制直射镜面和环境反射各自的法线贴图权重，0 为几何法线，1 为扰动法线 |
| `$metallicfromreflection` | 1 表示直接读取反射颜色纹理染色前的线性红通道作为金属度，跳过独立金属贴图。默认 0 |
| `$unitybc` | 1 读取 Unity 桌面端原始压缩数据，使用原始 UV 方向、DXT5nm 法线和 sRGB 遮罩。默认 0，沿用 Source RGB 法线和线性遮罩。两种数据不能混用 |
| `$rimbackfacemask`、`$glitterbackfacemask` | 分别控制边缘光和闪粉是否只出现在正面，1 屏蔽背面 |

## 纹理约定

- `$basetexture`、`$model`、`$color` 等属于 SDK 基础变量，独立于 242 个扩展参数。贴图路径应在所属 addon 内保持唯一。
- 普通线性立方体贴图直接指定 `$reflectioncubetex`，范围保持 0。拆分 HDR 时低位图、高位图和范围值必须来自同一次导出，两张图均使用线性采样。
- `$unitybc` 同时影响法线解码、遮罩色彩空间与投影方向。只为修正单张法线而切换此参数可能改变其他图层。
- 设置全金属后颜色变黑时，检查反射图、材质的 `$reflectioncolor`、光照强度和金属遮罩。若只有花纹变暗，优先检查反射颜色图与金属度共用条件。
- 逐层验证时保持镜头和光源不动。先启用底色与法线，再依次加入阴影、反射、MatCap 和闪粉，避免多个参数同时变化。
