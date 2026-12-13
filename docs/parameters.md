# Gmod-lilToon 参数索引

共 242 个自定义参数。类型、声明默认值和英文提示取自 [parameters.inc](../src/native/parameters.inc)。
请通过 `python -B tools/parameter_docs.py` 重新生成本页。基础材质变量与常用组合见[材质编写指南](materials.md)。
空纹理显示为「未指定」。实际采样还取决于功能开关、纹理是否绑定和着色器变体。

## 各向异性

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$anisotropy2matcap` | 整数 | `0` | Affect MATCAP |
| `$anisotropy2matcap2nd` | 整数 | `0` | Affect MATCAP2ND |
| `$anisotropy2ndbitangentwidth` | 浮点 | `1` | Bitangent lobe width |
| `$anisotropy2ndshift` | 浮点 | `0` | Shift along normal |
| `$anisotropy2ndshiftnoisescale` | 浮点 | `0` | Noise-driven shift |
| `$anisotropy2ndspecularstrength` | 浮点 | `0` | Lobe weight |
| `$anisotropy2ndtangentwidth` | 浮点 | `1` | Tangent lobe width |
| `$anisotropy2reflection` | 整数 | `0` | Affect REFLECTION |
| `$anisotropybitangentwidth` | 浮点 | `1` | Bitangent lobe width |
| `$anisotropyscale` | 浮点 | `1` | Signed anisotropy [-1,1] |
| `$anisotropyscalemask` | 纹理 | 未指定 | Linear red scales anisotropy |
| `$anisotropyshift` | 浮点 | `0` | Shift along normal |
| `$anisotropyshiftnoisemask` | 纹理 | 未指定 | Linear red, signed around 0.5 |
| `$anisotropyshiftnoisescale` | 浮点 | `0` | Noise-driven shift |
| `$anisotropyspecularstrength` | 浮点 | `1` | Lobe weight |
| `$anisotropytangentmap` | 纹理 | 未指定 | Tangent-space direction, normal encoding |
| `$anisotropytangentwidth` | 浮点 | `1` | Tangent lobe width |
| `$useanisotropy` | 整数 | `0` | Enable anisotropic shading |

## 描边

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$outlinecolor` | 四分量 | `[0.6 0.56 0.73 1]` | Linear outline RGBA |
| `$outlineenablelighting` | 浮点 | `1` | Blend ambient and key light on the outline |
| `$outlinefixwidth` | 浮点 | `0.5` | Near-camera width correction |
| `$outlinetex` | 纹理 | 未指定 | sRGB ink multiplied by outline color |
| `$outlinewidth` | 浮点 | `0.08` | Width in centimeters, converted to Source units |
| `$outlinezbias` | 浮点 | `0` | Clip depth offset in normalized device coordinates |
| `$useoutline` | 整数 | `0` | Enable inverted hull pass |

## 第二层主贴图

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$color2nd` | 四分量 | `[1 1 1 1]` | Linear layer RGBA |
| `$main2ndblendmask` | 纹理 | 未指定 | Linear red on main UV |
| `$main2ndenablelighting` | 浮点 | `1` | Proportion blended before lighting |
| `$main2ndtex` | 纹理 | 未指定 | sRGB color with linear opacity |
| `$main2ndtexalphamode` | 整数 | `0` | 0 color weight, 1 replace, 2 multiply, 3 add, 4 subtract |
| `$main2ndtexangle` | 浮点 | `0` | Static rotation in radians |
| `$main2ndtexblendmode` | 整数 | `0` | 0 normal, 1 add, 2 screen, 3 multiply |
| `$main2ndtexisdecal` | 整数 | `0` | Clip layer outside unit UV rectangle |
| `$main2ndtexismsdf` | 整数 | `0` | Decode linear RGB distance field as opacity |
| `$main2ndtexshouldcopy` | 整数 | `0` | Copy right half of mesh UV0 to the left |
| `$main2ndtexshouldflipcopy` | 整数 | `0` | Flip copied half before rotation |
| `$main2ndtexuv` | 四分量 | `[1 1 0 0]` | UV0 scale XY, offset ZW |
| `$main2ndtex_cull` | 整数 | `0` | 0 both, 1 hide front, 2 hide back |
| `$main2ndtex_scrollrotate` | 四分量 | `[0 0 0 0]` | UV speed XY, reserved Z, angular speed W |
| `$usemain2ndtex` | 整数 | `0` | Enable this main color layer |

## 第三层主贴图

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$color3rd` | 四分量 | `[1 1 1 1]` | Linear layer RGBA |
| `$main3rdblendmask` | 纹理 | 未指定 | Linear red on main UV |
| `$main3rdenablelighting` | 浮点 | `1` | Proportion blended before lighting |
| `$main3rdtex` | 纹理 | 未指定 | sRGB color with linear opacity |
| `$main3rdtexalphamode` | 整数 | `0` | 0 color weight, 1 replace, 2 multiply, 3 add, 4 subtract |
| `$main3rdtexangle` | 浮点 | `0` | Static rotation in radians |
| `$main3rdtexblendmode` | 整数 | `0` | 0 normal, 1 add, 2 screen, 3 multiply |
| `$main3rdtexisdecal` | 整数 | `0` | Clip layer outside unit UV rectangle |
| `$main3rdtexismsdf` | 整数 | `0` | Decode linear RGB distance field as opacity |
| `$main3rdtexshouldcopy` | 整数 | `0` | Copy right half of mesh UV0 to the left |
| `$main3rdtexshouldflipcopy` | 整数 | `0` | Flip copied half before rotation |
| `$main3rdtexuv` | 四分量 | `[1 1 0 0]` | UV0 scale XY, offset ZW |
| `$main3rdtex_cull` | 整数 | `0` | 0 both, 1 hide front, 2 hide back |
| `$main3rdtex_scrollrotate` | 四分量 | `[0 0 0 0]` | UV speed XY, reserved Z, angular speed W |
| `$usemain3rdtex` | 整数 | `0` | Enable this main color layer |

## 第一层发光

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$emissionblend` | 浮点 | `1` | Emission blend weight |
| `$emissionblendmask` | 纹理 | 未指定 | RGBA multiplier, RGB in sRGB and linear alpha |
| `$emissionblendmaskuv` | 四分量 | `[1 1 0 0]` | Mask scale XY, offset ZW |
| `$emissionblendmask_scrollrotate` | 四分量 | `[0 0 0 0]` | Animated mask starts from original UV0 |
| `$emissionblendmode` | 整数 | `1` | 0 normal, 1 add, 2 screen, 3 multiply |
| `$emissionblink` | 四分量 | `[0 0 3.141593 0]` | Amount, square wave, radians per second, phase |
| `$emissioncolor` | 四分量 | `[1 1 1 1]` | Linear HDR RGBA |
| `$emissionfluorescence` | 浮点 | `0` | Blend toward inverse lighting response |
| `$emissionmainstrength` | 浮点 | `0` | Amount of lit-layer albedo in emission |
| `$emissionmap` | 纹理 | 未指定 | Emission sRGB map on original UV0 |
| `$emissionmapuv` | 四分量 | `[1 1 0 0]` | Emission map scale XY, offset ZW |
| `$emissionmap_scrollrotate` | 四分量 | `[0 0 0 0]` | UV speed XY, angle Z, angular speed W |
| `$useemission` | 整数 | `0` | Enable this emission layer |

## 第二层发光

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$emission2ndblend` | 浮点 | `1` | Emission blend weight |
| `$emission2ndblendmask` | 纹理 | 未指定 | RGBA multiplier, RGB in sRGB and linear alpha |
| `$emission2ndblendmaskuv` | 四分量 | `[1 1 0 0]` | Mask scale XY, offset ZW |
| `$emission2ndblendmask_scrollrotate` | 四分量 | `[0 0 0 0]` | Animated mask starts from original UV0 |
| `$emission2ndblendmode` | 整数 | `1` | 0 normal, 1 add, 2 screen, 3 multiply |
| `$emission2ndblink` | 四分量 | `[0 0 3.141593 0]` | Amount, square wave, radians per second, phase |
| `$emission2ndcolor` | 四分量 | `[1 1 1 1]` | Linear HDR RGBA |
| `$emission2ndfluorescence` | 浮点 | `0` | Blend toward inverse lighting response |
| `$emission2ndmainstrength` | 浮点 | `0` | Amount of lit-layer albedo in emission |
| `$emission2ndmap` | 纹理 | 未指定 | Emission sRGB map on original UV0 |
| `$emission2ndmapuv` | 四分量 | `[1 1 0 0]` | Emission map scale XY, offset ZW |
| `$emission2ndmap_scrollrotate` | 四分量 | `[0 0 0 0]` | UV speed XY, angle Z, angular speed W |
| `$useemission2nd` | 整数 | `0` | Enable this emission layer |

## 主色、色阶与 UV

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$maincolor` | 四分量 | `[1 1 1 1]` | Linear RGBA multiplier after Source modulation |
| `$maincoloradjustmask` | 纹理 | 未指定 | Main color adjustment mask (linear red) |
| `$maingradationstrength` | 浮点 | `0` | Blend strength for the main gradation ramp |
| `$maingradationtex` | 纹理 | 未指定 | Per-channel display-space gradation ramp (linear read) |
| `$maintexhsvg` | 四分量 | `[0 1 1 1]` | Hue in turns, saturation, value and gamma |
| `$maintexuv` | 四分量 | `[1 1 0 0]` | Main UV scale XY and offset ZW in sampling space |
| `$maintex_scrollrotate` | 四分量 | `[0 0 0 0]` | UV speed XY, angle Z in radians, speed W in rad/s |

## 法线

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$bump2ndmap` | 纹理 | 未指定 | Second tangent normal using the same encoding as the first |
| `$bump2ndscale` | 浮点 | `1` | Second normal XY strength |
| `$bump2ndscalemask` | 纹理 | 未指定 | Second normal strength mask (linear red on main UV) |
| `$bump2nduv` | 四分量 | `[1 1 0 0]` | Second normal scale XY and offset ZW on original UV0 |
| `$bumpmap` | 纹理 | 未指定 | RGB tangent normal |
| `$bumpscale` | 浮点 | `1` | Normal XY scale |
| `$bumpuv` | 四分量 | `[1 1 0 0]` | First normal scale XY and offset ZW relative to main UV |
| `$usebump2ndmap` | 整数 | `0` | Enable second normal on original UV0 |
| `$usebumpmap` | 整数 | `1` | Use first normal when bound |

## 基础与光照

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$aastrength` | 浮点 | `1` | Screen derivative scale for toon edges |
| `$asunlit` | 浮点 | `0` | lilToon unlit blend |
| `$flipnormal` | 浮点 | `0` | FlipNormal |
| `$lightmaxlimit` | 浮点 | `32` | LightMaxLimit |
| `$lightminlimit` | 浮点 | `0` | LightMinLimit |
| `$lowlightlift` | 浮点 | `0.65` | Source low-light adaptation, 0 for linear probes |
| `$monochromelighting` | 浮点 | `0` | lilToon monochrome lighting |
| `$unitybc` | 整数 | `0` | Use imported BC mip order, sRGB masks and DXT5nm normals |

## 卡通阴影

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$backfaceforceshadow` | 浮点 | `0` | Force dark bands on back faces |
| `$shadow2ndblur` | 浮点 | `0.08` | Second transition width |
| `$shadow2ndborder` | 浮点 | `0.25` | Second threshold |
| `$shadow2ndcolor` | 四分量 | `[0.45 0.42 0.53 1]` | Second linear tint and opacity |
| `$shadow2ndcolortex` | 纹理 | 未指定 | sRGB shade texture, alpha blends over albedo |
| `$shadow2ndnormalstrength` | 浮点 | `1` | Normal map influence on this band |
| `$shadow3rdblur` | 浮点 | `0.1` | Shadow3rdBlur |
| `$shadow3rdborder` | 浮点 | `0.25` | Shadow3rdBorder |
| `$shadow3rdcolor` | 四分量 | `[0 0 0 0]` | Shadow3rdColor |
| `$shadow3rdcolortex` | 纹理 | 未指定 | sRGB shade texture, alpha blends over albedo |
| `$shadow3rdnormalstrength` | 浮点 | `1` | Normal map influence on this band |
| `$shadowaoshift` | 四分量 | `[1 0 1 0]` | Scale/offset pairs for bands 1 and 2 |
| `$shadowaoshift2` | 四分量 | `[1 0 1 0]` | First pair is scale/offset for band 3 |
| `$shadowblur` | 浮点 | `0.12` | First transition width |
| `$shadowblurmask` | 纹理 | 未指定 | Linear RGB scales each blur width |
| `$shadowborder` | 浮点 | `0.5` | First half-Lambert threshold |
| `$shadowbordercolor` | 四分量 | `[0 0 0 0]` | ShadowBorderColor |
| `$shadowbordermask` | 纹理 | 未指定 | Linear RGB, one AO channel per band |
| `$shadowborderrange` | 浮点 | `0` | ShadowBorderRange |
| `$shadowcolor` | 三分量 | `[0.65 0.63 0.72]` | First linear shadow tint |
| `$shadowcolortex` | 纹理 | 未指定 | sRGB shade texture, alpha blends over albedo |
| `$shadowenvstrength` | 浮点 | `0` | ShadowEnvStrength |
| `$shadowmainstrength` | 浮点 | `0` | ShadowMainStrength |
| `$shadownormalstrength` | 浮点 | `1` | Normal map influence on this band |
| `$shadowpostao` | 整数 | `0` | Apply AO after toon thresholds |
| `$shadowstrength` | 浮点 | `1` | Shadow strength |
| `$shadowstrengthmask` | 纹理 | 未指定 | Linear red scales shadow strength |
| `$useshadow` | 浮点 | `1` | UseShadow |

## 第一层 MatCap

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$matcapapplytransparency` | 浮点 | `1` | First cap follows opacity |
| `$matcapblend` | 浮点 | `1` | MatCap opacity |
| `$matcapblendmask` | 纹理 | 未指定 | Linear RGB spatial blend weights |
| `$matcapblendmode` | 整数 | `1` | 0 normal, 1 add, 2 screen, 3 multiply |
| `$matcapcolor` | 四分量 | `[1 1 1 1]` | MatCapColor |
| `$matcapenablelighting` | 浮点 | `1` | Multiply by scene light |
| `$matcaplod` | 浮点 | `0` | First cap mip level |
| `$matcapmainstrength` | 浮点 | `0` | Tint MatCap with albedo |
| `$matcapnormalstrength` | 浮点 | `1` | MatCapNormalStrength |
| `$matcapperspective` | 浮点 | `1` | Project first cap per fragment |
| `$matcapshadowmask` | 浮点 | `0` | Attenuate MatCap in the shadow band |
| `$matcaptex` | 纹理 | 未指定 | MatCap RGBA |
| `$matcapuv` | 四分量 | `[1 1 0 0]` | First cap centered scale and offset |
| `$matcapzrotcancel` | 浮点 | `1` | Use world up |

## 第二层 MatCap

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$matcap2ndapplytransparency` | 浮点 | `1` | Second cap follows opacity |
| `$matcap2ndblend` | 浮点 | `1` | MatCap2ndBlend |
| `$matcap2ndblendmask` | 纹理 | 未指定 | MatCap2ndBlendMask |
| `$matcap2ndblendmode` | 浮点 | `1` | MatCap2ndBlendMode |
| `$matcap2ndcolor` | 四分量 | `[1 1 1 1]` | MatCap2ndColor |
| `$matcap2ndenablelighting` | 浮点 | `1` | MatCap2ndEnableLighting |
| `$matcap2ndlod` | 浮点 | `0` | Second cap mip level |
| `$matcap2ndmainstrength` | 浮点 | `0` | MatCap2ndMainStrength |
| `$matcap2ndmaskuv` | 四分量 | `[1 1 0 0]` | Second mask scale.xy offset.zw |
| `$matcap2ndnormalstrength` | 浮点 | `1` | MatCap2ndNormalStrength |
| `$matcap2ndperspective` | 浮点 | `1` | Project second cap per fragment |
| `$matcap2ndshadowmask` | 浮点 | `0` | MatCap2ndShadowMask |
| `$matcap2ndtex` | 纹理 | 未指定 | MatCap2ndTex |
| `$matcap2nduv` | 四分量 | `[1 1 0 0]` | Second cap centered scale and offset |
| `$matcap2ndzrotcancel` | 浮点 | `1` | MatCap2ndZRotCancel |

## 反射与镜面高光

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$applyreflection` | 整数 | `1` | Sample reflection cube if supplied |
| `$applyspecular` | 浮点 | `1` | ApplySpecular |
| `$metallic` | 浮点 | `0` | Metallic |
| `$metallicfromreflection` | 整数 | `0` | Reuse reflection color red before tint |
| `$metallicglossmap` | 纹理 | 未指定 | MetallicGlossMap |
| `$reflectance` | 浮点 | `0.04` | Dielectric specular reflectance |
| `$reflectionapplytransparency` | 浮点 | `1` | Reflection follows opacity |
| `$reflectionblendmode` | 浮点 | `1` | ReflectionBlendMode |
| `$reflectioncolor` | 四分量 | `[1 1 1 1]` | ReflectionColor |
| `$reflectioncolortex` | 纹理 | 未指定 | ReflectionColorTex |
| `$reflectioncubecolor` | 四分量 | `[1 1 1 1]` | ReflectionCubeColor |
| `$reflectioncubeenablelighting` | 浮点 | `1` | ReflectionCubeEnableLighting |
| `$reflectioncubehigh` | 纹理 | 未指定 | Upper byte of each split linear HDR channel |
| `$reflectioncuberange` | 浮点 | `0` | Split HDR range, 0 for native linear cube |
| `$reflectioncubetex` | 纹理 | 未指定 | ReflectionCubeTex |
| `$reflectionnormalstrength` | 浮点 | `1` | Bump weight for cubemap lookup |
| `$smoothness` | 浮点 | `0.5` | Smoothness |
| `$specularblur` | 浮点 | `0.1` | SpecularBlur |
| `$specularborder` | 浮点 | `0.5` | SpecularBorder |
| `$specularnormalstrength` | 浮点 | `1` | Bump weight for direct specular |
| `$speculartoon` | 浮点 | `0` | SpecularToon |
| `$usereflection` | 整数 | `0` | UseReflection |

## 边缘光与边缘阴影

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$rimapplytransparency` | 浮点 | `1` | Rim follows opacity |
| `$rimbackfacemask` | 浮点 | `0` | Suppress rim on backfaces |
| `$rimblendmode` | 浮点 | `1` | RimBlendMode |
| `$rimblur` | 浮点 | `0.1` | RimBlur |
| `$rimborder` | 浮点 | `0.5` | RimBorder |
| `$rimcolor` | 四分量 | `[1 1 1 1]` | RimColor |
| `$rimdirrange` | 浮点 | `0` | RimDirRange |
| `$rimdirstrength` | 浮点 | `0` | RimDirStrength |
| `$rimenablelighting` | 浮点 | `1` | RimEnableLighting |
| `$rimfresnelpower` | 浮点 | `1` | RimFresnelPower |
| `$rimindirblur` | 浮点 | `0.1` | RimIndirBlur |
| `$rimindirborder` | 浮点 | `0.5` | RimIndirBorder |
| `$rimindircolor` | 四分量 | `[1 1 1 0]` | RimIndirColor |
| `$rimindirrange` | 浮点 | `0` | RimIndirRange |
| `$rimmainstrength` | 浮点 | `0` | RimMainStrength |
| `$rimnormalstrength` | 浮点 | `1` | RimNormalStrength |
| `$rimshadeblur` | 浮点 | `1` | RimShadeBlur |
| `$rimshadeborder` | 浮点 | `0.5` | RimShadeBorder |
| `$rimshadecolor` | 四分量 | `[0.5 0.5 0.5 1]` | RimShadeColor |
| `$rimshadefresnelpower` | 浮点 | `1` | RimShadeFresnelPower |
| `$rimshadenormalstrength` | 浮点 | `1` | RimShadeNormalStrength |
| `$rimshadowmask` | 浮点 | `0` | RimShadowMask |
| `$userim` | 浮点 | `0` | UseRim |
| `$userimshade` | 浮点 | `0` | UseRimShade |

## 背光

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$backlightbackfacemask` | 浮点 | `0` | BacklightBackfaceMask |
| `$backlightblur` | 浮点 | `0.1` | BacklightBlur |
| `$backlightborder` | 浮点 | `0.5` | BacklightBorder |
| `$backlightcolor` | 四分量 | `[1 1 1 1]` | BacklightColor |
| `$backlightdirectivity` | 浮点 | `5` | BacklightDirectivity |
| `$backlightmainstrength` | 浮点 | `0` | BacklightMainStrength |
| `$backlightnormalstrength` | 浮点 | `1` | BacklightNormalStrength |
| `$backlightviewstrength` | 浮点 | `1` | BacklightViewStrength |
| `$usebacklight` | 浮点 | `0` | UseBacklight |

## 闪粉

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$glitterapplytransparency` | 浮点 | `1` | Glitter follows opacity |
| `$glitterbackfacemask` | 浮点 | `0` | Suppress glitter on backfaces |
| `$glittercolor` | 四分量 | `[1 1 1 1]` | GlitterColor |
| `$glittercolortex` | 纹理 | 未指定 | GlitterColorTex |
| `$glittercoloruv` | 四分量 | `[1 1 0 0]` | Glitter color texture scale.xy offset.zw |
| `$glitterenablelighting` | 浮点 | `1` | GlitterEnableLighting |
| `$glittermainstrength` | 浮点 | `0` | GlitterMainStrength |
| `$glitternormalstrength` | 浮点 | `1` | GlitterNormalStrength |
| `$glitterparams1` | 四分量 | `[256 256 0.2 2]` | GlitterParams1 |
| `$glitterparams2` | 四分量 | `[0.25 0 0 0]` | GlitterParams2 |
| `$glitterpostcontrast` | 浮点 | `1` | GlitterPostContrast |
| `$glitterscalerandomize` | 浮点 | `1` | GlitterScaleRandomize |
| `$glittersensitivity` | 浮点 | `1` | GlitterSensitivity |
| `$glittershadowmask` | 浮点 | `0` | GlitterShadowMask |
| `$glittervrparallaxstrength` | 浮点 | `0` | GlitterVRParallaxStrength |
| `$useglitter` | 整数 | `0` | UseGlitter |

## 透明与预绘

| VMT 参数 | 类型 | 默认值 | SDK 声明提示 |
|---|---|---|---|
| `$alphamask` | 纹理 | 未指定 | Alpha mask (linear red, defaults to white) |
| `$alphamaskmode` | 整数 | `0` | 0 off, 1 replace, 2 multiply, 3 add, 4 subtract |
| `$alphamaskscale` | 浮点 | `1` | Scale mask before offset and clamp |
| `$alphamaskuv` | 四分量 | `[1 1 0 0]` | Mask scale XY and offset ZW relative to main UV |
| `$alphamaskvalue` | 浮点 | `0` | Offset after alpha mask scale |
| `$alphatestreference` | 浮点 | `0.5` | Alpha cutoff |
| `$precutoff` | 浮点 | `-1` | Front face transparent prepass threshold, negative disables |
| `$premultiply` | 整数 | `0` | Premultiplied transparent base pass |
| `$transparentzwrite` | 整数 | `0` | Write depth for translucent material |
