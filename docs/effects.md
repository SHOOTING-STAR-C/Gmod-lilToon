# 按想要的效果找参数

[项目首页](../README.md) · [材质指南](materials.md) · [参数默认值](parameters.md) · [原版属性对照表](liltoon-2.4.1.csv)

从你想看到的样子出发，一次只改一样。下表只是入口：贴图、开关和强度得配着设。示例的源 VMT 在 `材质开发文档/src/materials/`（仓库里是 `src/materials/`），复制到自己工程再改，并用作者工具编译。装好核心后，游戏目录 `garrysmod/addons/lilsource_core/materials/lilsource/` 里的是绑定好的可用示例，用来对照效果，不要再拿去当编译输入。

## 表面和光照

| 想看什么 | 先看这些参数 | 怎么确认 |
|---|---|---|
| 皮革压纹、布料纤维 | `$bumpmap`、`$bump2ndmap`、`$bumpscale` | 用掠射光看小凹凸。轮廓形状还是由网格决定 |
| 丝绸、头发上的长条高光 | `$useanisotropy`、`$anisotropytangentmap`、`$anisotropy2ndshift` | 转模型，看两束高光的方向跟切线对不对得上 |
| 珍珠、缎面的柔和反光 | `$matcaptex`、`$matcap2ndtex` | 灯不动转视角，两层分别关掉看各自的亮带 |
| 金属扣、亮面、磨砂表面 | `$usereflection`、`$metallic`、`$smoothness` | 分开开关 `$applyspecular`、`$applyreflection`，分清直接高光和环境反射 |
| 动漫那种明暗分界 | `$useshadow`、`$shadowborder`、`$shadowblur`、`$shadowcolortex` | 相机不动转光源，检查三段色阶和局部遮罩 |
| 暗处还能看出颜色 | `$lightminlimit`、`$lowlightlift` | 在同一个室内测。后者是 Source 的暗光补偿，跟 Unity 对比的时候先设成 0 |
| 亮边、暗边、逆光 | `$userim`、`$userimshade`、`$usebacklight` | 镜头和光源分开动，看轮廓内侧 |
| 外部轮廓线 | `$useoutline`、`$outlinewidth`、`$outlinecolor` | 看剪影外沿。独立描边会多画一次 |

对照[样式示例](../src/materials/style_demo.vmt)和[多图示例](../src/materials/multi_demo.vmt)。比较皮革和金属时，尽量用同一个相机、网格和光，只换材质。

## 纹理、动画和透明

| 想看什么 | 先看这些参数 | 限制 |
|---|---|---|
| 换色、颜色曲线 | `$maintexhsvg`、`$maingradationtex`、`$maincoloradjustmask` | 渐变图按颜色通道查表。想沿高度渐变，得在贴图或遮罩里自己画出空间分布 |
| 印花、刺绣、污渍 | `$main2ndtex`、`$main3rdtex`、各层混合方式 | 先核对遮罩和 UV，再调受光顺序 |
| 流动的图案 | `$maintex_scrollrotate` | 能平移和旋转。图集逐帧播放还没做好 |
| 暗处发光、呼吸灯 | `$useemission`、`$emissionmap`、`$emissionblink`、`$useemission2nd` | 只是表面自发光。周围的光晕看后处理 |
| 星点、亮片 | `$useglitter`、`$glittercolortex` | 闪粉是长在表面上的。会独立飞的小星星要用粒子 |
| 镂空花纹、薄纱 | `$alphatest`、`$alphamaskmode`、`$translucent` | 硬边用裁切，连续透明用混合。深浅背景各看一遍 |
| 内衬和透明重叠 | 背面设置、`$precutoff`、深度写入 | 预绘会多画一次，要看遮挡顺序。透明混合本身不做折射 |

参考[多层与发光](../src/materials/layers_demo.vmt)、[透明与双面](surface.md)，以及[纹理槽不够用时](materials.md#纹理槽不够用时)。PS 3.0 只有 16 个纹理槽，很多功能要共用，单看都能用的效果不一定全能一起开。

## 还没做的

面部 SDF 阴影、Gem 内部反射、场景折射、毛发壳层、AudioLink 这些在本项目里还没有，看[路线图](roadmap.md)。模型专用的贴图烘焙、粒子和脚本不算在公共核心的范围里。原版同名参数的画面，也还需要一项项对照。
