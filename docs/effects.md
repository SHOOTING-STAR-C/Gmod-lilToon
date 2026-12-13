# 按视觉效果查材质

[项目首页](../README.md) · [材质指南](materials.md) · [参数默认值](parameters.md) · [原版属性对照表](liltoon-2.4.1.csv)

从想看到的效果开始，一次只改变一项。下表写的是查找入口，纹理、开关和强度要配套设置。示例已经随公共核心安装，可从 `garrysmod/addons/lilsource_core/materials/lilsource/` 复制到自己的模型工程再调整。

## 表面与光照

| 想看到什么 | 先检查哪些参数 | 如何确认 |
|---|---|---|
| 皮革压纹、布料纤维 | `$bumpmap`、`$bump2ndmap`、`$bumpscale` | 掠射光下观察小凹凸。轮廓仍由网格决定 |
| 丝绸或发丝上的长条高光 | `$useanisotropy`、`$anisotropytangentmap`、`$anisotropy2ndshift` | 转动模型，检查两束高光的走向与切线是否一致 |
| 珍珠、缎面上的柔和反光 | `$matcaptex`、`$matcap2ndtex` | 固定灯光转动视角，分别关掉两层观察亮带 |
| 金属扣、亮面与磨砂表面 | `$usereflection`、`$metallic`、`$smoothness` | 单独切换 `$applyspecular` 和 `$applyreflection`，区分直接高光与环境反射 |
| 动漫明暗分界 | `$useshadow`、`$shadowborder`、`$shadowblur`、`$shadowcolortex` | 固定相机转动光源，检查三段色阶和局部遮罩 |
| 暗处保留颜色 | `$lightminlimit`、`$lowlightlift` | 在同一室内测试。后者是 Source 暗光补偿，和 Unity 比较时可先设为 0 |
| 亮边、暗边与逆光 | `$userim`、`$userimshade`、`$usebacklight` | 分别移动镜头和光源，观察轮廓内侧 |
| 外部轮廓线 | `$useoutline`、`$outlinewidth`、`$outlinecolor` | 观察剪影外沿。独立描边需要额外绘制 |

对照[样式示例](../src/materials/style_demo.vmt)和[多图示例](../src/materials/multi_demo.vmt)。比较皮革和金属时尽量共用同一相机、网格和光照，只切换材质。

## 纹理、动画与透明

| 想看到什么 | 先检查哪些参数 | 使用边界 |
|---|---|---|
| 换色、颜色曲线 | `$maintexhsvg`、`$maingradationtex`、`$maincoloradjustmask` | 渐变图按颜色通道查表。沿高度渐变要在贴图或遮罩中提供空间分布 |
| 印花、刺绣、污渍 | `$main2ndtex`、`$main3rdtex`、各层混合方式 | 先检查遮罩与 UV，再调整受光顺序 |
| 流动图案 | `$maintex_scrollrotate` | 可平移、旋转。图集逐帧播放仍待完善 |
| 暗处发光、呼吸灯 | `$useemission`、`$emissionmap`、`$emissionblink`、`$useemission2nd` | 表面自发光。周围光晕受后处理影响 |
| 星点、亮片 | `$useglitter`、`$glittercolortex` | 闪粉附着于表面。独立运动的星星另需粒子系统 |
| 镂空花纹、薄纱 | `$alphatest`、`$alphamaskmode`、`$translucent` | 硬边用裁切，连续透明用混合。分别在深浅背景检查 |
| 内衬与透明重叠 | 背面设置、`$precutoff`、深度写入 | 预绘增加一次绘制，需观察遮挡顺序。透明混合本身不产生折射 |

参见[多层与发光](../src/materials/layers_demo.vmt)、[透明与双面](surface.md)和[采样器预算](materials.md#采样器预算)。PS 3.0 的 16 个纹理槽由多个功能共享，单独可用的效果不一定能全部同时启用。

## 尚需额外实现

面部 SDF 阴影、Gem 内部反射、场景折射、毛发壳层和 AudioLink 等请查[路线图](roadmap.md)。模型专用的贴图烘焙、粒子和脚本不计入公共核心覆盖率。原版同名参数仍需逐项画面对照。
