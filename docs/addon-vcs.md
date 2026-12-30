# 模型作者自己编译 VCS

有了 Gmod-lilToon 的源 VMT，就可以用配套的 `liltoon-vcs.exe` 给自己的模型生成像素着色器包。作者不需要装 Unity、Python、Rust、Visual Studio 或 Source SDK。玩家那边只需要装一次支持这个接口的核心。旧版核心（1.0.6 及更早）还不认识这个扩展，更新前留好原版工程和管理包备份。

## 自动选择补光方式

核心按 VCS 的 ABI 和当前绘制收到的灯光数量选择程序，玩家无需设置。原版 `93aeadd5a85a` 包沿用逐顶点补光，已发布模型无需重新编译。纯逐像素测试包 `d1c7eec7928f` 仍可直接读取。

新版作者工具把每个材质通道编成一对程序，主绘制和透明预绘制分别配对。0 号槽保留给布局不匹配时的基础程序。奇数槽是标准程序，相邻的偶数槽处理逐像素补光。新版模型需在材质上启用补光且收到主光以外的光源才切到偶数槽。描边和手电筒仍由公共核心处理。每次绘制只执行其中一个程序。

要使用新版光照，请同时更新核心和作者工具，从源 VMT 重新生成模型 VCS 和绑定。旧模型无需重编也可加载，表面仍运行其包内的旧算法。新版遵循 lilToon 2.4.1 内置管线的默认值，附加灯强度为 0。需要补光时，可在材质的 `.packed.json` 中设置 `"_VertexLightStrength": 1`。

新版材质包体积会增大，发布时应注明需要支持双程序的核心。模型带有自行编写的着色器时，保留原包即可继续使用原来的补光。要让这些自定义效果也自动切换，需要提供匹配的两份程序。

## 准备输入

工作区里放还没编译的 VMT。建议按模型或材质系列分目录，原生材质放到扫描目录外面。一个目录里哪怕只有一份增强 VMT 也行：

```text
work/materials/
  my_model/coat.vmt
  native/my_model/coat.vmt
```

增强材质 `my_model/coat.vmt` 最小就写这些：

```text
"Gmod-lilToon"
{
    "$model" "1"
    "$basetexture" "my_model/coat"
    "$fallbackmaterial" "native/my_model/coat"
}
```

原生 Source VMT 原样放到 `native/my_model/coat.vmt`。回退路径相对 materials，不带扩展名。别让原生 VMT 又指回增强入口。工具会保留贴图引用，不会复制贴图，也不会改模型。

## 编译和发布

在 PowerShell 里运行（第三个参数必须是还不存在的新目录，而且不能放在输入目录里面）：

```powershell
.\liltoon-vcs.exe --help
.\liltoon-vcs.exe .\work\materials my_model .\out\my_model
```

输出里会有增强 VMT、原生 VMT，还有一份 `shaders/fxc/glt_<ABI>_<内容摘要>_ps30.vcs`。把这些合进自己的模型 addon，并且确认 MDL 对应的路径下只有一份增强 VMT。模型原有的 MDL、VTF、代理和其他原生材质都留着。公共 DLL、编译器、别人的 VCS 都不要放进模型 addon。

- 改了数值、开关、图层、透明预绘或者贴图用途，就要从源 VMT 重新编译这个目录，把生成的 VMT 和 VCS 一起换掉。旧文件没人引用以后，可以从自己的目录里删掉。
- 只是换同路径、同用途的 VTF 内容，不用重编。文件名由接口和程序内容决定，跟目录名、模型名、构建时的绝对路径都没关系。
- 新模型只用已有功能的话，只编这个模型就行。要加新的 HLSL 功能、采样器布局或者不兼容的参数协议，还是得更新核心和作者工具。用 `--help` 核对工具的 ABI 和核心发行说明。
- 主表面和透明预绘走模型包；描边直接用公共包里的四个固定槽。VMT 要是 UTF-8 的普通键值表，可以有注释和 Proxies。暂时不支持 Patch、条件、include 文件、嵌套的材质定义。
- Proxies 会原样保留。代理只能动态改那些留作实时输入的值，不能动态改生成的 `$lowlightlift` 字段、静态数值或绘制布局。需要多种静态效果，就编几份 VMT，用皮肤表来选。
- 工具吃的是已经转换好的增强 VMT，不读 Unity 的 `.mat`，不新增任何采样器，也不会自动帮你修掉原本就超出布局限制的效果组合。

## 回退和排错

| 情况 | 会怎样 |
|---|---|
| 玩家没装公共 DLL，或者把它关了 | 引擎按 `$fallbackmaterial` 加载原生 VMT |
| 支持这个协议的核心已加载，但模型 VCS 缺失、摘要不对、ABI 不符或槽号越界 | 材质初始化时请求原生回退，控制台会打印原因 |
| 绘制时代理改了逻辑程序 | 这个包的槽 0 会提供基础光照，控制台提示布局变了 |
| 普通 VMT 里没有扩展字段 | 请求原生回退，得先把增强 VMT 编译一遍 |
| 旧版 DLL 不认识这个协议 | 没法保证正确匹配。请升级配套核心，或者把旧核心关掉 |

原生回退用的 VMT 和 VTF 必须跟着插件一起发。看控制台里有没有 `Gmod-lilToon: mounted`、`invalid addon binding`、`addon layout changed`。光看材质名分不出有没有走对绘制槽。改完以后开新进程验证，免得缓存的材质干扰。测 GMA 的话，要在第一次加载模型材质之前挂载，参考 [game.MountGMA](https://wiki.facepunch.com/gmod/game.MountGMA)。

## 核心维护者

按项目构建说明配好 MSVC、SDK 和游戏路径，再装一个 Windows x64 MSVC 目标的 rustc。在仓库根目录运行：

```powershell
python -B build.py --author
python -B -m unittest discover -s tests -v
python -B -m tools.check_addon .\work\materials .\out\my_model
```

作者工具默认生成在 `build/liltoon-vcs.exe`。可以用 `LILSOURCE_BUILD` 和 `LILSOURCE_PAYLOAD` 把构建目录和公共输出分开。之后运行 `python -B tools/package_core.py`，会生成 `build/dist/Gmod-lilToon-author.zip` 和对应 `.sha256`（含工具、字段 schema、材质开发文档和许可）。作者拿到作者包解压后直接运行包里的 `liltoon-vcs.exe`。

1. 构建脚本按每个逻辑程序的固定寄存器布局生成模板和 DEF 填充位置，再把实时行表和模板一起算成 ABI。如果改了行的语义但模板没变，要手动把 `tools/lib/author.py` 里的 ABI 种子往上提。
2. Rust 工具静态链接了和公共构建共用的 C++ 参数计算器。它负责填固定行、按完整字节码去重、写出 VCS v6（原始数据块要小于 128 KiB）。每个包上限 64 MiB、65535 个组合，包含基础槽。
3. `$lowlightlift` 原来的数值留在字符串开头，后面接 `|d1|LLLLSSSSPPPPQQQQ|glt_…_ps30`。四个十六进制字段依次是主程序、主槽、预绘程序、预绘槽；没有预绘就写 `ffff0000`。这样就不用加第 256 个材质参数。
4. DLL 从挂载的 GAME 路径读包，检查名称、ABI、内容摘要、记录边界、着色器版本和槽范围。结果按线程缓存，绘制时不碰文件系统。摘要只能区分内容和发现损坏，不提供签名，也防不了恶意字节码。
5. 公共 VS 和绘制路径还是共享的。环境光占 c0–5，其余最多 22 行用 c6–11 和 c13–28，c12 和 c29–31 留着。每个包只带自己真正用到的像素程序和基础槽。
6. `tools.check_addon` 会从源 VMT 重新求值、按寄存器表独立链接，再逐次绘制对比完整字节码、槽覆盖情况和原生文件。这个验证需要正常配好的 SDK 环境。

## 在 Windows 上生成和核对扩展参数

将扩展属性存为 `coat.packed.json`。例如 `{"_ShadowStrength":0.9,"ShadowTint":[1,0.9,0.8]}`。在 PowerShell 中运行下面两行，第一行生成可以复制进材质的 VMT 参数行，第二行将这些行还原成属性供核对。

```powershell
.\liltoon-vcs.exe pack coat.packed.json | Set-Content -Encoding utf8 coat.params.txt
.\liltoon-vcs.exe decode coat.params.txt
```

编译模型包时，工具会自动读取源 VMT 旁边的同名配置。例如把 `coat.packed.json` 放在 `coat.vmt` 旁边，再运行原有编译命令即可。将 JSON 管理的承载参数从源 VMT 中移除，避免重复定义。源 VMT 继续保存纹理、代理和回退材质。每行包含完整的承载参数，已有扩展和非默认数字前缀需要在 JSON 里一起写入。解码输入支持一行或多行承载参数。组合字段会展开为各个分量，包括打包时补入的默认值。

作者工具构建时会在 EXE 同目录生成 `packed.schema.json`。把它放到材质项目根目录，在 VS Code 的工作区设置里加入下面的关联，即可为 `*.packed.json` 启用补全和范围提示。跨字段限制和 511 字节限制由打包命令检查。

```json
{"json.schemas":[{"fileMatch":["*.packed.json"],"url":"./packed.schema.json"}]}
```
