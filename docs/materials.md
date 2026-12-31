# 材质编写指南

想按外观找参数，先看[按效果查材质](effects.md)。双面、透明、裁切、抖动和预绘的写法在[表面设置](surface.md)。

下文的光照说明以新版为准。使用旧版 ABI 的材质继续使用对应的暗光补偿、描边和手电效果。重编旧材质前请先[选择原着色器版本](addon-vcs.md)。

[项目首页](../README.md) · [完整参数表](parameters.md) · [渲染流程](architecture.md)

## 让新模型用上 Gmod-lilToon

改哪些东西要重新编译，先看[这里](vmt-fallback.md#哪些改动需要重新编译)。下面的例子假定核心已经装好，写的都是交给作者工具编译的输入文件；要兼容没装核心的玩家，记得补上[原生回退](vmt-fallback.md#最小可回退示例)。

1. 客户端先装好[公共组件](deployment.md)，在控制台跑 `lil_status`，确认示例材质识别成功。
2. 在作者工具的工作区按模型材质路径建增强 VMT 和原生回退 VMT。模型用 `models/example/coat`，增强文件放 `materials/models/example/coat.vmt`，另外准备一份普通 Source 原生材质作为 `$fallbackmaterial`。
3. 下面的输入需要同目录的 `coat_base.vtf` 和 `coat_normal.vtf`。没有法线图就把 `$bumpmap` 和 `$bumpscale` 两行删掉。VMT 里的路径相对 `materials/`，不带扩展名。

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

也可以从[公共示例 demo.vmt](../src/materials/demo.vmt) 改起。它只用引擎的白色贴图和构建时生成的 `cap.vtf`、`mask.vtf`。新模型直接用同样的材质类型就行，不需要额外的模型 Lua。

这份 VMT 本身不能直接丢进 addon 生效。按[模型作者自己编译 VCS](addon-vcs.md) 用 `liltoon-vcs.exe` 生成模型自己的 VCS 和绑定后的增强 VMT，再把生成的 VMT、VCS、贴图和原生回退 VMT 一起放进 addon。

以后改了静态数值、纹理绑定、开关或者布局，先用作者工具重新编译模型包并替换生成的 VMT 和 VCS，再重载材质，让 Source 重新建采样器状态。别指望用运行时代理直接切程序和纹理槽。

## 主色、遮罩和双法线

[独立示例 surface_demo.vmt](../src/materials/surface_demo.vmt) 跟着公共包一起发布。把它赋给带 UV0 的测试网格（材质名 `lilsource/surface_demo`），能看到滚动的蓝色斜纹、分区色调、裁切条纹和贴在网格上的织纹。贴图是构建脚本生成的。把 `$maintex_scrollrotate` 改成 `[0 0 0 0]` 可以冻住主图，再一项项关掉调整或遮罩。

| 参数 | 怎么理解 |
|---|---|
| `$maincolor` | 线性 RGBA，默认全 1。会和 Source 的 `$color`、`$alpha` 调制相乘。导出同一个颜色时只写一处 |
| `$maintexuv` | `[缩放U 缩放V 偏移U 偏移V]`。顺序是：先过引擎的底图矩阵，再按 `$unitybc` 选采样方向，最后应用本项。别把同一个变换写两遍 |
| `$maintex_scrollrotate` | `[U速度 V速度 初始角 角速度]`，角度用弧度，时间用秒。先绕中心转，再叠加滚动，负速度也会循环 |
| `$maintexhsvg` | `[色相偏移 饱和度 明度 伽马]`。色相一圈为 1，默认 `[0 1 1 1]`。先做幂运算，再调 HSV |
| `$maingradationtex`、`$maingradationstrength` | 横向渐变图，建议关掉重复、开线性过滤。按显示空间的 R/G/B 分别查表，取对应通道再解码回线性。强度默认 0，没给图时当白色 |
| `$maincoloradjustmask` | 红通道决定 HSVG 和渐变对原色的影响程度：白色全改，黑色保留原色。之后才乘调制色 |
| `$alphamask`、`$alphamaskuv` | 红通道按主 UV 再乘独立的缩放和偏移。结果是 `saturate(R × $alphamaskscale + $alphamaskvalue)`。想要反相就写 −1 和 1 |
| `$alphamaskmode` | 0 关，1 替换，2 相乘，3 饱和加，4 饱和减。和已经乘过调制色的 Alpha 合并，之后才交给透明混合或裁切。要另外开 `$alphatest` 或 `$translucent` |
| `$usebumpmap`、`$bumpuv` | 第一次法线默认对手上绑定的法线生效。在主图动画后的坐标上再单独变换法线 |
| `$usebump2ndmap`、`$bump2ndmap`、`$bump2nduv` | 要显式写 `$usebump2ndmap 1` 并绑定第二张法线，可以单独用。第二层只认原始 UV0，用自己的缩放和偏移，不跟着主图动画走 |
| `$bump2ndscale`、`$bump2ndscalemask` | 第二层的 XY 强度乘遮罩红通道，遮罩跟着主图坐标。法线按切线空间合成：XY 相加，Z 相乘，转到世界空间后再归一化 |

新加的调整遮罩、透明遮罩、法线强度遮罩都按线性数据读，没图当白色。渐变图也关掉硬件 sRGB 解码，交给着色器处理显示空间。两张法线的编码必须一致。`$unitybc 1` 会对两张法线都用 DXT5nm 解码并反转切线 Y；它对旧版 MatCap 这类遮罩的 sRGB 处理没有影响。

## 第二、第三层主图和发光

[完整示例 layers_demo.vmt](../src/materials/layers_demo.vmt) 用到公共包里的 `lilsource/surface` 和 `lilsource/orbit`。把它赋给带 UV0 的网格（材质名 `lilsource/layers_demo`），能看到两层图案和相位相反的青色、橙色发光。每层都有自己的开关。把发光 Blink 的第一项设成 0 就不会闪，把滚动和角速度清零就能冻住贴图。

下面这段可以直接贴进已有 `Gmod-lilToon` 材质的大括号里。图案保留 65% 受光，发光层每四秒明暗循环一次：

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

第二、第三层主图的参数规则一样，下面以第二层为例，第三层把 `2nd` 换成 `3rd`。主纹理按 sRGB 读，颜色向量是线性 RGBA，贴图和遮罩没给时当白色。

| 参数 | 怎么理解 |
|---|---|
| `$usemain2ndtex`、`$main2ndtex`、`$color2nd` | 开关、纹理、染色和不透明度。默认关闭 |
| `$main2ndtexuv`、`$main2ndtexangle`、`$main2ndtex_scrollrotate` | 在原始 UV0 上做缩放和偏移、按弧度旋转、做动画。动画的 XY 是每秒位移，W 是角速度；静态角度用单独的 Angle 参数 |
| `$main2ndblendmask` | 按动画后的主图 UV 读线性红通道，乘到这一层的 Alpha 上 |
| `$main2ndtexblendmode` | 0 正常覆盖，1 相加，2 滤色，3 相乘。算完再按有效权重插值 |
| `$main2ndenablelighting` | 1 整层参与光照，0 整层在光照之后混。中间值先把受光的那部分混进去，补光结束后再混剩下的 |
| `$main2ndtexalphamode` | 0 用本层 Alpha 混颜色。裁切或透明材质可以用 1 替换、2 乘、3 加、4 减来改表面 Alpha，这时本层颜色的权重按 1 算。最后还会再套 `$alphamask` |
| `$main2ndtex_cull` | 0 双面，1 不画正面，2 不画背面。只管本层的 Alpha，已经把整个材质剔除的面救不回来 |
| `$main2ndtexisdecal`、`$main2ndtexshouldcopy`、`$main2ndtexshouldflipcopy` | 限制在单位 UV 矩形内、复制右半边、翻转复制区。贴花模式在边界直接硬裁，不会回绕 |
| `$main2ndtexismsdf` | 把 RGB 当距离场线性读，取中值和屏幕导数生成边缘透明度，颜色由染色向量决定 |

### 发光

第一层用 `$useemission` 和 `$emission…`，第二层用 `$useemission2nd` 和 `$emission2nd…`。两层依次叠在高光、反射和闪粉之后。发光只改本材质的颜色，不会照亮旁边的模型；屏幕泛光看游戏的后处理。

| 参数 | 怎么理解 |
|---|---|
| `$emissioncolor`、`$emissionmap` | 线性 HDR RGBA 乘 sRGB 发光图。实际能多亮，还受目标缓冲和后处理限制 |
| `$emissionmapuv`、`$emissionmap_scrollrotate` | 从原始 UV0 出发，先做 ST，再旋转和滚动。动画的 Z 是弧度角，W 是每秒弧度 |
| `$emissionblendmask`、`$emissionblendmaskuv`、`$emissionblendmask_scrollrotate` | 遮罩逐通道乘进 RGBA，RGB 按 sRGB 解码，Alpha 线性。静态遮罩按主图 UV 取样；设了非零动画就从 UV0 单独算 |
| `$emissionblend`、`$emissionblendmode` | 强度默认 1，混合模式编号和主图一样，默认相加。透明表面会再乘一次最终表面 Alpha |
| `$emissionblink` | `[幅度 方波开关 角速度 相位]`，时间单位秒。幅度为 0 就常亮。角速度是每秒弧度，两层可以对成不同相位 |
| `$emissionmainstrength`、`$emissionfluorescence` | 分别控制受光前的底色、以及反向光照响应对发光颜色的影响有多大 |

## 纹理槽不够用时

普通多层表面给底色、第一法线、闪粉、四层贴图和全局 Alpha 遮罩留了 8 个槽，剩下 8 个槽按下面这张表算。主 UV 动画、边缘光、背光不额外占槽。

| 功能 | 占几个槽 |
|---|---:|
| 第一层 MatCap | 2 |
| 开了第二层 MatCap | 两层共 4（就算只开第二层也是 4） |
| 反射和金属度 | 4，里面包含双立方体贴图的位置 |
| 第二、第三主图、两层发光的独立混合遮罩 | 每个开了且给了贴图的遮罩占 1 |
| 主色 HSVG 或渐变 | 两项共 2 |
| 第二法线和强度遮罩 | 共 2 |

举个例子：单 MatCap + 反射 + 第二主图遮罩 + 第一发光遮罩，一共 2 + 4 + 1 + 1 = 8 个槽，能一起开，闪粉也放得下。这时候再开第二法线就超了。阴影贴图和各向异性是另一套预算，看下面。

日志里出现 `no layer sampler layout`，说明这个组合塞不进普通多层布局：表面照常画，但四个新增层会被跳过。日志里的 masks 从低位到高位依次代表第二主图、第三主图、两层发光的遮罩。先删掉没用的遮罩；如果混合语义允许，也可以把同 UV 的静态遮罩预先乘进对应纹理的 Alpha。改完开关和贴图绑定后重载材质。

## 各向异性

[独立示例 style_demo.vmt](../src/materials/style_demo.vmt) 用公共包生成的 `flow`、`shade`、`bands` 贴图。把它赋给有 UV0、平滑法线和切线的封闭网格（材质名 `lilsource/style_demo`），固定灯光转视角看。先关 `$useoutline`，再关 `$useanisotropy`，轮廓和两束高光各自的作用就很明显了。

- 要看到直接高光，需要同时开 `$usereflection 1`、`$applyspecular 1`、`$useanisotropy 1`、`$anisotropy2reflection 1`。想把环境反射关掉只看高光，设 `$applyreflection 0`。两层 MatCap 要不要用弯曲法线，分别由 `$anisotropy2matcap` 和 `$anisotropy2matcap2nd` 决定。
- `$anisotropyscale` 范围是 −1 到 1，正负号交换切线和副切线的方向。线性遮罩 `$anisotropyscalemask` 的红通道控制局部强度。方向图 `$anisotropytangentmap` 按切线空间法线解码，遵守 `$unitybc`；没绑图、或者方向跟法线平行时，用网格自己的切线。三张各向异性图都按主 UV 读。
- 两组高光分别用 `$anisotropy` 和 `$anisotropy2nd` 做前缀。`tangentwidth`、`bitangentwidth` 控制横向和纵向宽度，`shift` 挪高光位置，`specularstrength` 控制权重（第二组默认权重是 0）。`shiftnoisescale` 控制噪声偏移量。`$anisotropyshiftnoisemask` 读线性红通道再减 0.5，没图当白色。不需要噪声就把两组的噪声系数都设成 0。
- 光滑度和各向异性一起决定粗糙度。调的时候先保持中等光滑度、关掉第二束，把第一束方向调对了再加第二束。高光太亮就降强度，别把宽度往 0 逼。

## 三段阴影贴图

开了 `$useshadow 1` 后，会沿主 UV 读阴影颜色图和遮罩。它控制材质自己的明暗带。玩家手电和投射灯的阴影由引擎单独提供，地图投射阴影仍未接入。

| 参数 | 计算方式 |
|---|---|
| `$shadowcolortex`、`$shadow2ndcolortex`、`$shadow3rdcolortex` | RGB 按 sRGB 读，Alpha 控制底色往阴影贴图颜色插值多少，插完再乘对应段的阴影色。第二、第三段还得把各自阴影色向量的 Alpha 设成非零 |
| `$shadowstrengthmask` | 线性 R 乘全局阴影强度，黑色就取消明暗带 |
| `$shadowbordermask` | 线性 R/G/B 分别控制三段的明暗边界。`$shadowaoshift` 的 XY 是前两段的缩放、ZW 是偏移，`$shadowaoshift2` 的 XY 对应第三段 |
| `$shadowpostao` | 0 在分段阈值之前乘 AO，1 在分段之后乘 |
| `$shadowblurmask` | 线性 R/G/B 分别乘三段的模糊宽度 |
| `$shadownormalstrength`、`$shadow2ndnormalstrength`、`$shadow3rdnormalstrength` | 分段控制法线贴图的影响：0 用原始法线，1 用扰动后的法线 |
| `$backfaceforceshadow` | 控制背面额外变暗多少，得先让材质允许显示背面 |

## 玩家手电和投射灯

新版核心自动接收 Source 手电和 `ProjectedTexture`。安装时同步更新 DLL 和 `lilsrc_flashlight_ps30.vcs`，已有模型包无需重编。灯光按投影纹理、距离、表面法线和可用的阴影深度图叠加。`$asunlit 1` 会让材质保持不受光，`$monochromelighting 1` 会把彩色灯光转成灰度。

手电使用主图、调色、透明遮罩和两层法线。光照过渡由第一段阴影的 `$shadowborder`、`$shadowblur` 和 `$shadownormalstrength` 控制，阴影侧按 `$shadowcolor`、`$shadowstrength` 和 `$shadowstrengthmask` 的红通道调色。`$useshadow 0` 关闭这层染色。投射灯先按 `$lightmaxlimit` 逐通道限幅，再做单色化，并按 `$asunlit` 降低贡献。没有环境光下限或额外的强光压缩。手电不会额外叠加镜面高光。

第二、第三主图的颜色和透明度变化暂未纳入追加光照。自发光、MatCap 和描边只在原来的绘制通道中处理。

## 描边

`$useoutline 1` 且 `$outlinewidth` 大于 0 时，表面画完会再画一次背面外壳。宽度按厘米换算成 Source 单位，默认 0.08。`$outlinefixwidth` 在一米以内按相机距离缩小外扩量，远了还是按几何宽度投。`$outlinezbias` 直接偏移归一化深度，建议从 0 开始试。

可选的 `"$outlinewidthmask" "models/example/outline_width"` 使用线性 VTF 的红通道。黑色不外扩，灰度按比例缩小，白色保留全宽。建议用 RGBA8888。按网格 UV0 在顶点处采样，细节受网格密度限制。已用 `widthUV` 烘焙的模型保留解码设置，贴图可用时直接取代烘焙宽度。没有遮罩的普通材质沿用统一宽度。更新核心时请同时替换 DLL 和两个顶点程序。

`$outlinecolor` 是线性 RGBA，乘 `$outlinetex`。`$outlineenablelighting` 控制环境光和主光对描边的影响。透明和裁切物体沿用底图和全局 Alpha 遮罩；多层主图单独改写过的 Alpha 暂时不会在描边上重算。开口网格、分裂法线、互相穿插的薄片、多层半透明网格，都可能露出背面或者出接缝。

暗处保持亮色的描边可以这样写。这里的颜色是线性 RGBA，蓝色分量高于 1。外侧光晕还需要画面支持 HDR 和 Bloom。描边不会照亮附近物体。

```text
"$useoutline" "1"
"$outlinewidth" "0.12"
"$outlinecolor" "[0.1 0.8 2 1]"
"$outlineenablelighting" "0"
```

### 描边纹理和受光

有些老 VMT 指望引擎把没声明的数值当 0 读。这个版本会给缺省参数套[参数表](parameters.md)里的默认值，显式写出来的 0 不受影响。比如想关掉默认阴影，得写 `"$useshadow" "0"`。

`$outlinezbias` 还是可以只写一个数字。也可以在同一对引号里加版本标记和命名字段，这样不用增加第 256 个参数。模型作者把这些字段写进同名的 `coat.packed.json`，编译模型包时自动展开（字段说明见[扩展参数格式](packed.md)）；也可以单独运行 `liltoon-vcs.exe pack outline.packed.json` 生成参数行，再用 `decode` 核对。向量写成数字数组，颜色用线性值：

```text
"$outlinezbias" "0|v2|uv=2,1,0,0|motion=0.05,0,0,0|hsvg=0.08,1,1,1|lit=0.7,0.35,0.85,0.75|light=10,-8,1"
```

| 字段 | 对应 lilToon 属性 | 规则 |
|---|---|---|
| 前面的数字 | `_OutlineZBias` | 还是归一化深度偏移 |
| `uv` | `_OutlineTex_ST` | XY 缩放，ZW 偏移。扩展模式下从 UV0 起算 |
| `motion` | `_OutlineTex_ScrollRotate` | XY 是每秒滚动量，Z 是初始弧度，W 是每秒旋转弧度 |
| `hsvg` | `_OutlineTexHSVG` | 色相圈数、饱和度、明度、正伽马 |
| `lit` | `_OutlineLitColor` | 受光色 RGBA，A 是混合强度 |
| `light` | `_OutlineLitScale`、`_OutlineLitOffset`、`_OutlineLitApplyTex` | 默认 10,-8,0。最后一项为 1 时受光颜色要乘贴图 |

整串最多 511 个 ASCII 字节。字段重复、不认识或者无效时这组扩展会作废，退回普通描边。用 Lua 改整串要用 `SetString`，用 `SetFloat` 会把扩展字段盖掉。世界投射阴影的衰减（`_OutlineLitShadowReceive`）还没接。

## 阴影和高光贴图的预留规则

阴影和高光只在主通道算。已有材质没开这些扩展时，用的还是原来的程序。新路径按 MatCap 数量、有没有反射、有没有主色调整或第二法线、有没有多层遮罩以及实际给了哪些贴图，去查[布局表](../src/native/layout/style_profiles.inc)选一个布局。描边另外有 3 个槽。

没有 MatCap、第二法线、调色和多层贴图的时候，主法线、Alpha 遮罩、拆分 HDR 反射、6 张阴影贴图、3 张各向异性贴图可以同时用，16 个槽刚好占满。这时再开闪粉就会抢 s9。优先去掉用不到的图——比如两组噪声系数都是 0 时，噪声图本来就会被忽略。贴图和开关要在重载材质时一起改好。

关掉闪粉后，双 MatCap + 反射 + 调色或第二法线还能用 s9 再接一张 `$shadowstrengthmask`，有些多层布局也支持这么干。[单图示例 joint_demo.vmt](../src/materials/joint_demo.vmt) 走的是原来的快速路径；[多图示例 multi_demo.vmt](../src/materials/multi_demo.vmt) 同时用了阴影强度、第一层阴影色、各向异性切线和比例四张贴图。写法见[通用扩展](packed.md)。

如果有多层布局可用，新路径还能塞下的样式贴图数量是：6 减去启用的第二、第三主图和两层发光的数量，再减去透明遮罩（如果用）和闪粉（如果开）各占的一格。比如主图 2 + 发光 1 能放 4 张，开了闪粉就剩 3 张。这只是多图补充路径的算法，能放进已有固定布局的优先走固定布局。

日志里出现 `no matching style sampler layout`，说明这个组合没匹配到预编译好的布局。这时表面和独立描边照常画，新增的阴影贴图和各向异性被跳过。预编译布局数量有限，就算实际贴图不到 16 张，也可能撞上限。多层资源组本身超限的情况，还是按前面多层那节的回退规则处理。

## 按效果查要核对什么

| 效果 | 至少要核对 |
|---|---|
| 法线 | 用普通 Source RGB 法线就保持 `$unitybc 0`；用 Unity 原始压缩数据就整套导出 |
| MatCap | 指定 `$matcaptex` 和混合强度，第二层绑 `$matcap2ndtex`。遮罩默认当白色 |
| 金属 | 开 `$usereflection 1`，配好金属度、光滑度和反射图。`$applyspecular` 管直接镜面，`$applyreflection` 管环境反射 |
| 暗部 | 调 `$lightminlimit` 和 `$lightmaxlimit`。先确认模型包已用新版工具重编 |
| 边缘光和背光 | 分别看 `$userim`、`$userimshade`、`$usebacklight`，再微调边界和法线权重 |
| 闪粉 | 开 `$useglitter 1`，核对 `$glittercolortex` 和 UV。镜头不动时看亮点会不会随时间变 |
| 透明 | 分清裁切、半透明混合和深度预绘。`$precutoff` 默认 −1，只有透明材质设了非负阈值才会多画一遍 |

## 常用参数速查

| 参数 | 作用 |
|---|---|
| `$lightminlimit`、`$lightmaxlimit` | 默认 0.05 和 1。主光、环境光、补光合并后逐通道限幅，再单色化、混合不受光比例。下限约束光色，阴影和贴图仍能让最终颜色更暗 |
| `$asunlit` 的 `vertex` | 对应原版 `_VertexLightStrength`，取值 0 到 1，默认 0。要启用额外三盏灯，可在源 VMT 写 `"$asunlit" "0\|v2\|vertex=1"`，或在配套 JSON 里设 `"_VertexLightStrength": 1` |
| `$lowlightlift` | 旧包的暗光补偿和 VCS 绑定字段。新版保留绑定格式，忽略旧补偿值。暗处不会统一压暗整层，MatCap、边缘光、闪粉和反射按各自受光设置混合 |
| `$monochromelighting`、`$asunlit` | 对应 lilToon 的光照去色和无光照混合，默认 0 |
| `$reflectioncubehigh`、`$reflectioncuberange` | 配套导出器生成的高位立方体贴图和线性范围。低位图放在 `$reflectioncubetex`。普通线性立方体贴图只用后者，范围保持 0 |
| `$basetexture`、`$bumpmap`、`$bumpscale` | 底图、可选的 Source RGB 切线法线、法线 XY 强度 |
| `$shadowcolor`、`$shadow2ndcolor` | 第一段 RGB、第二段 RGBA，都在线性空间，第二段 A 是混合权重 |
| `$shadowborder`、`$shadowblur` 及对应的 `$shadow2ndborder`、`$shadow2ndblur` | 对半兰伯特值设阈值和过渡宽度，一般在 0 到 1 之间 |
| `$shadowstrength` | 阴影颜色混合强度，0 到 1 |
| `$matcaptex`、`$matcapblendmask` | 前者是按视线和法线采样的 RGBA 高光图；后者按底图 UV 读线性 RGB 权重，没图当白色 |
| `$matcapblend`、`$matcapmainstrength` | 前者是整层透明度，后者是底色对高光的染色量 |
| `$matcapblendmode` | 0 普通，1 加法，2 滤色，3 正片叠底 |
| `$matcapenablelighting`、`$matcapshadowmask` | 场景光对高光颜色的影响、第一段阴影对高光权重的影响，0 到 1 |
| `$matcapzrotcancel` | 1 用世界上方向让高光保持直立，0 跟着相机滚转 |
| `$matcapperspective`、`$matcap2ndperspective` | 1 用逐像素视线，0 用统一的相机朝向 |
| `$matcapuv`、`$matcap2nduv` | 在中心化投影坐标上缩放 XY、偏移 ZW，默认 `[1 1 0 0]` |
| `$aastrength` | 分段明暗、边缘光、分段高光的屏幕导数平滑强度，默认 1 |
| `$specularnormalstrength`、`$reflectionnormalstrength` | 直接镜面、环境反射各自用多少法线贴图，0 是几何法线，1 是扰动后的法线 |
| `$metallicfromreflection` | 1 表示直接拿反射颜色纹理染色前的线性红通道当金属度，跳过独立金属贴图。默认 0 |
| `$unitybc` | 1 读 Unity 桌面端原始压缩数据：原始 UV 方向、DXT5nm 法线、sRGB 遮罩。默认 0，走 Source RGB 法线和线性遮罩。两种数据不能混着用 |
| `$rimbackfacemask`、`$glitterbackfacemask` | 分别决定边缘光和闪粉是不是只在正面出现，1 表示屏蔽背面 |

## 贴图约定

- `$basetexture`、`$model`、`$color` 这些是 SDK 自带的基础变量，不算在那 242 个扩展参数里。贴图路径在自己的 addon 里保持唯一。
- 普通线性立方体贴图直接给 `$reflectioncubetex`，范围保持 0。拆分 HDR 时低位图、高位图和范围值必须来自同一次导出，两张图都用线性采样。
- `$unitybc` 会同时影响法线解码、遮罩色彩空间和投影方向。只想修一张法线就切它，别的层可能跟着变。
- 设成全金属后颜色发黑，查反射图、材质的 `$reflectioncolor`、光照强度和金属遮罩；如果只有花纹变暗，先看反射颜色图和金属度是不是共用了条件。
- 逐层验证时镜头和光源别动。先开底色和法线，再依次加阴影、反射、MatCap、闪粉，别一次改好几个参数。

### 手写参数与材质代理

调阴影时优先单独写 `$shadowstrength`、`$shadowborder` 和 `$shadowblur`。需要给三段阴影统一乘色时，再用[作者工具](addon-vcs.md)把 `ShadowTint` 打包进 `$shadowstrength`。保持 `border` 和 `blur` 扩展字段缺省，独立参数就能继续控制边界和模糊。

代理每次赋值都会替换整个承载参数。比如让代理只改 `$shadowborder`，就可以保留 `$shadowstrength` 上的颜色扩展。若确实要改带扩展的承载参数，代理需要写入包含数字前缀和全部扩展的完整字符串。影响采样器分配的变化还需要重载材质。
