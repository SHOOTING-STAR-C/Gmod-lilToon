# Gmod-lilToon

给 Garry's Mod 用的原生模型着色器。它照着 lilToon 的思路做了卡通渲染：分段阴影、各向异性高光、MatCap、描边、多层贴图、发光、透明裁切都有。模型作者写 VMT 配效果，贴图还是用 VTF。

**公共核心和模型自己的 VCS 包分开。** 公共核心（原生 DLL、顶点程序、公共像素程序和内置示例）玩家装一次就行。每个模型的材质用[模型作者工具](docs/addon-vcs.md)离线编译成该模型自己的 VCS 像素程序包，生成的 VMT 里用 `$lowlightlift` 字符串绑定包名和像素程序槽位。模型作者发布自己的模型、增强 VMT、VCS 包、贴图和原生回退 VMT；玩家继续共用同一套核心 DLL，换模型不用重装核心。

支持的环境：Windows x64、64 位 GMod 客户端、DirectX 9、Shader Model 3.0。

**加新模型要重编核心吗？** 不用。用作者工具 `liltoon-vcs.exe` 给自己的材质生成模型专用的 VCS 包即可。只有改了材质的静态数值、开关、布局或扩展字段，才需要重新编译这个模型自己的包；同路径同用途的 VTF 换内容不用重编。核心升级如果改变了接口 ABI，要用配套作者工具重编模型的包。

## 安装

1. 下载 **`Gmod-lilToon-setup.zip`** 并完整解压到普通文件夹。不需要 Python、Unity 或编译器。里面的 `manage.ps1`、`Gmod-lilToon-core.zip` 和 `Gmod-lilToon-core.sha256.json` 都要留着。内层 ZIP 不要再解压，整个文件夹也不要放进 `addons/`。

   管理包里有游戏会加载的原生 DLL，请从可信来源获取。发布者如果给了 `Gmod-lilToon-setup.sha256`，可以核对一下：

   ```powershell
   Get-FileHash .\Gmod-lilToon-setup.zip -Algorithm SHA256
   ```

   如果你拿到的是带 `src/` 和 `build.py` 的源码仓库，需要自己构建（见文末“源码构建”）或找发布者要完整的管理包。只下载仓库里的 CMD 脚本是装不上的。

2. 在解压出来的文件夹里双击 **05-查看状态.cmd**，确认找到的游戏目录是对的（里面要有 `garrysmod/gameinfo.txt`，以及 `gmod_win64.exe`、`bin/win64/gmod.exe` 或 `bin/win64/gmod_win64.exe` 之一）。
3. 保存进度，退出 GMod 和本机服务端，双击 **01-一键安装.cmd**。装好就直接生效，不用再点“打开”。
4. 自己启动 64 位客户端，进本地地图。

电脑上有多个 GMod 副本、或者脚本找不到游戏时，把外层那个 `GarrysMod` 文件夹拖到要运行的 CMD 文件上。查看状态和安装要指定同一个目录。

玩家版 `Gmod-lilToon-setup.zip` 只带安装器和核心。模型作者另下载作者版 `Gmod-lilToon-author.zip`，里面有 **`材质开发文档/`**、`liltoon-vcs.exe` 和 `packed.schema.json`；文档包含材质指南、完整参数表、效果查找表和 VMT 示例，看这个就够了，不用碰源码。

## 验证安装

进游戏后打开开发者控制台，依次运行：

| 命令 | 正常结果 | 说明 |
| --- | --- | --- |
| `lil_status` | 显示“Gmod-lilToon 已注册，示例材质识别成功” | 客户端能正常加载这个着色器和公共材质 |
| `lil_p1_preview` | 弹出预览窗口，并排两个油桶：左边是 4×4 抖动裁切，右边是透明预绘 | 拖动旋转滑块，能从不同角度看镂空和透明效果 |

预览窗口只画示例，不会改你的材质。两项都正常，再换上自己的模型，按模型作者的说明选材质或外观。如果只是某个模型显示不对，先查它的模型包和贴图。

## 更新和卸载

留着解压好的管理包，以后的操作都从这里双击。**只有“查看状态”能在游戏运行时用**，其他操作前都要先退出游戏和本机服务端。脚本不会替你关游戏或开游戏。

| 目的 | 双击 | 结果 |
| --- | --- | --- |
| 首次安装或换版本 | [01-一键安装.cmd](manager/01-一键安装.cmd) | 安装并启用包里的版本。碰到被改过的文件会先问你 |
| 恢复使用 | [02-一键打开.cmd](manager/02-一键打开.cmd) | 恢复上次关闭时暂存的核心 |
| 暂时停用 | [03-一键关闭.cmd](manager/03-一键关闭.cmd) | 把核心暂存起来，模型和模型自己的材质不动 |
| 彻底移除 | [04-一键卸载.cmd](manager/04-一键卸载.cmd) | 启用或关闭状态下都能卸载，不留备份 |
| 确认状态 | [05-查看状态.cmd](manager/05-查看状态.cmd) | 只读检查文件位置和 SHA-256。游戏有没有真的加载，还要用 `lil_status` 看 |
| 升级 | [06-检查更新.cmd](manager/06-检查更新.cmd) | 游戏里会提示有新版；退出游戏后双击这个脚本，自动下载、校验并安装 |

客户端每次进地图会自动查一次 GitHub 上的稳定版。更新前记得退出 GMod 和本机服务端。想回到旧版，用对应旧版的完整管理包。关掉或卸掉核心后，模型能不能自动变回原生材质，取决于模型自己有没有配回退。

管理器的记录放在游戏根目录的 `artifacts/Gmod-lilToon/`，里面的 `disabled/`（暂存文件）和 `history/`（历史备份）不要删。命令行用法和恢复办法见[部署说明](docs/deployment.md)，随包说明见[玩家手册](manager/README_使用说明.md)。

## 写第一个材质

模型作者需要作者版 `Gmod-lilToon-author.zip`（见上文），里面有 `liltoon-vcs.exe`、`packed.schema.json` 和 `材质开发文档/`。玩家端只装公共核心，模型作者用工具把自己的材质编译成这个模型专用的 VCS 包。完整步骤见[模型作者自己编译 VCS](docs/addon-vcs.md)；先看[准备输入](docs/addon-vcs.md#准备输入)。

假设模型要用一个叫 `my_model/coat` 的材质，在工作区准备两份 VMT 和贴图：

```text
work/materials/
├── my_model/coat.vmt          增强 VMT（源文件，交给作者工具编译）
├── native/my_model/coat.vmt   原生回退 VMT（普通 Source 材质）
└── my_model/coat_base.vtf     底色贴图，路径相对 materials/
```

增强 VMT 先写这些：

```vmt
"Gmod-lilToon"
{
    "$model" "1"
    "$basetexture" "my_model/coat_base"
    "$fallbackmaterial" "native/my_model/coat"
    "$useshadow" "1"
    "$shadowcolor" "[0.78 0.72 0.94]"
    "$shadowborder" "0.5"
    "$shadowblur" "0.08"
    "$shadowstrength" "0.85"
}
```

原生回退 `native/my_model/coat.vmt` 写一份普通的 `VertexLitGeneric`（或别的原生材质），指向同一张贴图。`$fallbackmaterial` 让没装核心的玩家由引擎自动使用原生材质，装了核心的玩家使用 `Gmod-lilToon`；不需要 Lua 切换。额外参数可以写在同名的 `coat.packed.json` 旁边，工具会一起展开（见[扩展参数格式](docs/packed.md)）。

用作者工具编译（第三个参数必须是还不存在的新目录）：

```powershell
.\liltoon-vcs.exe .\work\materials my_model .\out\my_model
```

输出里会有生成的增强 VMT、原生回退 VMT，以及 `shaders/fxc/glt_<ABI>_<摘要>_ps30.vcs`。增强 VMT 里的 `$lowlightlift` 会被工具写上绑定串，例如：

```text
"$lowlightlift" "0.65|d1|00020006ffff0000|glt_93aeadd5a85a_905cfc28d46fde74_ps30"
```

这个绑定串指向模型自己的 VCS 包和其中的像素程序槽位（示例里是主程序 0002、槽位 0006，没有透明预绘），由工具生成，不要手写。把这些输出合进自己的模型 addon，并保留模型原有的 MDL、贴图、代理和原生材质；不要往模型 addon 里放公共 DLL、编译器或别人的 VCS。改了静态数值、开关、图层、透明预绘或扩展字段后，要重新编译并替换生成的 VMT 和 VCS；只换同路径同用途的 VTF 内容不用重编。输出格式和限制见[编译和发布](docs/addon-vcs.md#编译和发布)。

先用 `lil_status` 确认核心已经加载。调效果时固定住光源和视角，按这个顺序拧：先用 `$shadowborder` 定明暗分界的位置，再用 `$shadowblur` 调分界有多柔和，最后用 `$shadowstrength` 控制阴影有多重。

## 示例材质

下表是源 VMT 示例，适合先挑最像目标效果的一个看写法，再用作者工具编译成自己模型的 VCS 包；仓库里的是未绑定源文件，公共核心装好的是绑定后的版本（材质名如 `lilsource/demo`）。别直接改公共文件，管理器会校验它们。

| 想看什么 | 参考 VMT |
| --- | --- |
| 分段阴影 + MatCap 的体积感 | [demo.vmt](src/materials/demo.vmt) |
| 主图调色、动画、Alpha 遮罩和法线 | [surface_demo.vmt](src/materials/surface_demo.vmt) |
| 发梢、网布这种边缘用网点过渡 | [coverage_demo.vmt](src/materials/coverage_demo.vmt) |
| 透明表面的深度预绘 | [prepass_demo.vmt](src/materials/prepass_demo.vmt) |
| 图案、贴花和发光层叠上去 | [layers_demo.vmt](src/materials/layers_demo.vmt) |
| 各向异性高光 + 阴影 + 描边 | [style_demo.vmt](src/materials/style_demo.vmt) |
| 多层主图里再加样式贴图 | [joint_demo.vmt](src/materials/joint_demo.vmt) · [multi_demo.vmt](src/materials/multi_demo.vmt) |

## 兼容范围和限制

- **从 Unity 搬过来**：项目对照的是 lilToon 2.4.1。Unity 的 `.mat` 不能直接用，得准备 Source 的 VMT/VTF。通用转换器还在计划中。每个原版属性支持到哪一步，看[属性对照表](docs/liltoon-2.4.1.csv)和[路线图](docs/roadmap.md)。
- **功能不能无限叠**：DX9 的纹理槽只有 16 个，多层主图、发光、遮罩、样式贴图得抢槽位。单个功能能用，不代表随便组合都能一起开。按[材质指南](docs/materials.md)一层层加，槽位怎么分见[架构说明](docs/architecture.md)。
- **透明和双面**：裁切、抖动、透明预绘适用的表面不一样，预绘也不能保证所有透明层都排得对。看[表面设置](docs/surface.md)，进地图转一转视角，检查正反面、重叠处和轮廓。

想按外观找设置，查[视觉效果索引](docs/effects.md)；知道字段名想查默认值，查[参数表](docs/parameters.md)；想把多个设置塞进一个参数里，查[扩展参数格式](docs/packed.md)。

## 常见问题

| 现象 | 按顺序检查 |
| --- | --- |
| 管理器说安装包不完整 | 重新完整解压可信的 setup 包，确认核心 ZIP、JSON 清单和脚本在同一个目录 |
| 管理器提示文件被修改 | 确认路径没错就输入 Y 覆盖，直接回车取消 |
| 状态显示已启用，但控制台说未知命令 | 确认已经进了地图，核对游戏副本，以及 `garrysmod/addons/lilsource_core/lua/autorun/client/lilsource_status.lua` 有没有挂载 |
| `lil_status` 说公共材质不可用 | 确认是 64 位客户端；检查 DLL 位置、游戏根目录的 `lilsource_library_load.log` 和控制台报错 |
| 示例正常，角色还是老样子或退回原生材质 | 确认模型材质已经用作者工具编译，生成的 VMT 里有 `$lowlightlift` 绑定串，模型自己的 VCS 在 addon 的 `shaders/fxc/` 下，且 ABI 与核心配套；看控制台有没有 `Gmod-lilToon: mounted` 或 `invalid addon binding` |
| 只有部分衣服变成黑紫格 | 客户端可能缺贴图。逐项核对模型引用的路径、VMT 路径和 VTF 文件名 |
| 更新断了，或者回退不完整 | 先别删管理记录和备份，带上报错信息按[部署说明](docs/deployment.md#文件归属与备份)核对文件归属 |

反馈问题时带上：管理包版本或摘要、查看状态的输出、`lil_status` 的结果、复现步骤。画面问题再补上地图、模型、显卡、相关 VMT 和截图，并说一下公共预览是不是也正常。发日志前记得遮掉本机用户名和私人目录。

## 源码构建

一次构建同时生成公共核心和[模型作者工具](docs/addon-vcs.md)（`--author`）：

```powershell
python -m pip install -r requirements.txt
python -B build.py --author
python -B tools/check_runtime.py
python -B tools/package_core.py
python -B -m unittest discover -s tests -v
```

开发环境要 Windows x64、Python 3.11+、MSVC x64 C++ 工具、Windows SDK、Valve Source SDK、GMod，以及 `x86_64-pc-windows-msvc` 目标的 rustc。按[开发手册](docs/development.md#搭建环境)设好 `LILSOURCE_GAME`、`LILSOURCE_SDK` 和 `VSDEVCMD`，然后在仓库根目录用 PowerShell 跑上面的命令。

默认输出在 `payload/`。打包后在 `build/dist/` 生成玩家版 `Gmod-lilToon-setup.zip`（管理器、核心包和校验文件）和作者版 `Gmod-lilToon-author.zip`（作者工具、字段 schema、材质开发文档和校验文件），以及核心包 `Gmod-lilToon-core.zip`。构建不会自动装进游戏。管理器测试用的是真实管理包，所以要先打包再跑测试，并确认没有跳过项。

| 想改什么 | 从哪看起 |
| --- | --- |
| 参数注册、材质状态、渲染流程 | [src/native/](src/native/) · [src/shaders/](src/shaders/) |
| 公共示例、客户端诊断 | [src/materials/](src/materials/) · [lilsource_status.lua](runtime/lilsource_core/lua/autorun/client/lilsource_status.lua) |
| 安装、打包、验证逻辑 | [manager/](manager/) · [tools/](tools/) · [tests/](tests/) |

改了渲染代码，按[开发手册](docs/development.md)补做采样预算、离屏像素和引擎检查。最终画面和帧耗时还是要在目标模型、地图和显卡上实测。

## 许可

项目自己的代码用 [MIT License](LICENSE)。适配 lilToon 的部分保留[原许可与版权声明](LICENSE-lilToon.txt)，Valve Source SDK 组件遵循[单独许可](LICENSE-Valve-SDK.txt)。
