# Gmod-lilToon

**一套公共核心可以供多个模型使用。** 玩家只安装一次核心，模型作者各自发布模型、VMT 和贴图。

Gmod-lilToon 是面向 Garry’s Mod 的 Source 原生模型着色器，支持分段阴影、各向异性高光、MatCap、描边、多层贴图、发光和透明裁切。模型作者通过 VMT 配置效果，使用 VTF 提供贴图。

**运行环境**　Windows x64、64 位 Garry’s Mod 客户端、DirectX 9、Shader Model 3.0。

**新模型需要重编吗？** 先复用现有包。只换模型或同类型贴图、材质组合仍匹配时，无需重编。部分参数会在构建时写入像素程序。新材质无法匹配时会降到基础光照。要完整保留这些参数，维护者需把相关 VMT 和原有模型的 VMT 一起编入同一版核心。详见[接入判断表、原生回退与多模型构建](docs/vmt-fallback.md)。

[安装与验证](#安装与验证) · [更新与卸载](#更新与卸载) · [材质入门](#材质入门) · [效果示例](#效果示例) · [常见问题](#常见问题) · [源码构建](#源码构建)

## 安装与验证

### 1. 获取并解压管理包

玩家使用 **`Gmod-lilToon-setup.zip`**，无需 Python、Unity 或编译器。拿到的是含有 `src/` 和 `build.py` 的源码时，请获取完整管理包，或按[源码构建](#源码构建)生成它。单独下载仓库里的 CMD 脚本无法完成安装。

管理包包含会由游戏加载的原生 DLL，请从可信来源获取。如果发布者提供了 `Gmod-lilToon-setup.sha256`，可在下载目录打开 PowerShell，运行以下命令并对照摘要。

```powershell
Get-FileHash .\Gmod-lilToon-setup.zip -Algorithm SHA256
```

将管理包完整解压到普通文件夹，保留其中的 `manage.ps1`、`Gmod-lilToon-core.zip` 和 `Gmod-lilToon-core.sha256.json`。**无需再解压内层 ZIP，也不要把管理包放进 `addons/`。** 核心文件分别安装到游戏的 `bin/win64/`、`garrysmod/shaders/fxc/` 和 `garrysmod/addons/lilsource_core/`。

管理包还包含 **`材质开发文档/`**，内有材质指南、完整参数索引、效果查找、表面设置和 VMT 示例，模型作者无需查看或构建源码即可查阅。

### 2. 确认游戏目录并安装

1. 在解压后的文件夹双击 **05-查看状态.cmd**，核对目标路径。游戏根目录应同时包含 `bin/win64/gmod.exe` 和 `garrysmod/gameinfo.txt`。
2. 保存进度，退出 GMod 和本机服务端，双击 **01-一键安装.cmd**。安装成功即启用，无需再运行“打开”。
3. 自行启动 64 位客户端，进入本地地图。

如果有多个游戏副本，或脚本找不到游戏，请把外层 **`GarrysMod`** 文件夹拖到要执行的 CMD 上。查看状态和安装时都要指定同一目录。

### 3. 验证客户端加载与渲染

在开发者控制台依次运行以下命令。

| 命令 | 正常结果 | 能确认什么 |
| --- | --- | --- |
| `lil_status` | 显示“Gmod-lilToon 已注册，示例材质识别成功” | 当前客户端能用该着色器加载公共材质 |
| `lil_p1_preview` | 预览窗口并排显示两个油桶模型，左侧为 4×4 抖动裁切，右侧为透明预绘 | 可拖动旋转滑块，观察不同角度的镂空和透明表面 |

预览窗口只绘制示例，不会替换玩家材质。两项都正常后，再换上目标模型，按模型作者的说明选择材质或外观。如果只有该模型显示异常，优先检查模型适配包和贴图。

## 更新与卸载

保留解压后的管理包，后续操作都从这里执行。**只有查看状态可以在游戏运行时使用。** 其余操作前请退出游戏和本机服务端，脚本不会替你关闭或启动游戏。

| 目的 | 管理包入口 | 操作结果 |
| --- | --- | --- |
| 首次安装或切换版本 | [01-一键安装.cmd](manager/01-一键安装.cmd) | 安装并启用包内版本。修改过的文件须确认后覆盖 |
| 恢复使用 | [02-一键打开.cmd](manager/02-一键打开.cmd) | 恢复上次关闭时暂存的版本 |
| 暂时停用 | [03-一键关闭.cmd](manager/03-一键关闭.cmd) | 暂存核心，保留模型及其材质 |
| 移除核心 | [04-一键卸载.cmd](manager/04-一键卸载.cmd) | 可从启用或关闭状态卸载，不创建备份 |
| 确认安装状态 | [05-查看状态.cmd](manager/05-查看状态.cmd) | 只读检查文件位置和 SHA-256，游戏内加载情况另用 `lil_status` 确认 |
| 检查并更新 | [06-检查更新.cmd](manager/06-检查更新.cmd) | 游戏内自动提示新版；退出游戏后双击此脚本，自动下载、校验并安装 |

客户端进入地图时会自动检查一次 GitHub 稳定版。更新前退出 GMod 和本机服务端。需要回到旧版时，使用对应旧版的完整管理包。关闭或卸载后，模型能否自动恢复原生材质取决于模型自身的适配。

管理记录位于游戏根目录的 `artifacts/Gmod-lilToon/`。请保留其中的 `disabled/` 暂存文件和 `history/` 历史备份。命令行预检、文件清单与异常恢复见[部署说明](docs/deployment.md)，随包操作说明见[玩家手册](manager/README_使用说明.md)。

## 材质入门

先用 `lil_status` 确认客户端已加载核心。假设模型引用的材质是 `models/example/coat`，在自己的 addon 中准备两个文件。

```text
materials/models/example/
├── coat.vmt        材质定义，名称与模型引用一致
└── coat_base.vtf   衣服的底色贴图
```

将以下内容写入 `coat.vmt`。这个例子只需要一张底色图，可以先观察光照下的明暗分界。

```vmt
"Gmod-lilToon"
{
    "$model" "1"
    "$basetexture" "models/example/coat_base"
    "$useshadow" "1"
    "$shadowcolor" "[0.78 0.72 0.94]"
    "$shadowborder" "0.5"
    "$shadowblur" "0.08"
    "$shadowstrength" "0.85"
}
```

贴图路径相对于 `materials/`，省略 `.vtf` 后缀。换成自己的模型时，同时核对模型查找的 VMT 路径和 `$basetexture` 指向的 VTF 路径。示例中的 `$shadowcolor` 将阴影设为淡紫色。

调试时固定光源和视角，先用 `$shadowborder` 调整明暗分界，再用 `$shadowblur` 调整过渡宽度，最后用 `$shadowstrength` 控制阴影强度。

上述示例假定玩家已安装核心。要兼容未安装核心的客户端，请在同一份增强 VMT 中添加 `$fallbackmaterial`，指向可独立显示的原生 VMT。引擎在加载材质时选择，模型无需 Lua 切换。见[完整文件示例](docs/vmt-fallback.md#最小可回退示例)。

## 效果示例

以下示例随核心安装。建议先选最接近目标效果的一份，在自己的 addon 中修改副本，避免改动管理器校验的公共文件。

| 材质效果 | 参考 VMT |
| --- | --- |
| 用分段阴影和 MatCap 表现体积 | [demo.vmt](src/materials/demo.vmt) |
| 调整主图颜色、动画、Alpha 遮罩和法线 | [surface_demo.vmt](src/materials/surface_demo.vmt) |
| 让发梢、网布等边缘以网点过渡 | [coverage_demo.vmt](src/materials/coverage_demo.vmt) |
| 处理透明表面的深度预绘 | [prepass_demo.vmt](src/materials/prepass_demo.vmt) |
| 叠加图案、贴花和发光层 | [layers_demo.vmt](src/materials/layers_demo.vmt) |
| 组合各向异性高光、阴影和描边 | [style_demo.vmt](src/materials/style_demo.vmt) |
| 在多层主图中加入样式贴图 | [joint_demo.vmt](src/materials/joint_demo.vmt) · [multi_demo.vmt](src/materials/multi_demo.vmt) |

### 兼容范围

- **从 Unity 迁移**　项目以 lilToon 2.4.1 为对照。Unity 的 `.mat` 不能直接加载，需准备 Source 的 VMT/VTF。通用转换器仍在规划中，逐项支持情况见[属性对照表](docs/liltoon-2.4.1.csv)和[路线图](docs/roadmap.md)。
- **多贴图组合**　DX9 的纹理槽有限，多层主图、发光、遮罩和样式贴图会共享槽位。单项效果可用并不保证任意组合都能同时生效。请按[材质指南](docs/materials.md)逐层添加，并核对[采样器分配](docs/architecture.md)。
- **透明与双面**　裁切、抖动和透明预绘适用于不同表面。预绘无法保证所有透明层的排序。请参考[表面设置](docs/surface.md)，在目标地图中旋转视角检查正反面、重叠处和轮廓。

按外观查找设置可用[视觉效果索引](docs/effects.md)。已知字段名时查[原生参数表](docs/parameters.md)，需要在一个参数中表达多项设置时查[扩展参数格式](docs/packed.md)。

## 常见问题

| 现象 | 建议按顺序检查 |
| --- | --- |
| 管理器提示安装包不完整 | 重新完整解压可信的 setup 包，确认核心 ZIP、JSON 清单与脚本同级 |
| 检测到修改 | 确认路径后输入 Y，回车取消 |
| 状态显示已启用，但控制台提示未知命令 | 确认已进入地图，核对游戏副本以及 `garrysmod/addons/lilsource_core/lua/autorun/client/lilsource_status.lua` 是否已挂载 |
| `lil_status` 报告公共材质不可用 | 确认运行的是 64 位客户端，检查 DLL 位置、游戏根目录下的 `lilsource_library_load.log` 和控制台报错 |
| 示例正常，角色仍是原来的样子 | 检查皮肤表、VMT 实际路径、第三方材质覆盖和控制台中的 `PS32 profile missing` |
| 只有部分衣物出现黑紫格 | 检查客户端是否装齐贴图，逐项核对模型引用、VMT 路径和 VTF 文件名 |
| 更新中断或提示回退不完整 | 保留管理记录、备份和报错信息，按[部署说明](docs/deployment.md#文件归属与备份)核对文件归属 |

反馈问题时，请附上管理包版本或摘要、查看状态的输出、`lil_status` 结果和复现步骤。画面问题请补充地图、模型、显卡、相关 VMT 和截图，并说明公共预览是否也异常。分享日志前可遮去本机用户名和私人目录。

## 源码构建

以下命令生成默认包，只纳入基础组合与内置示例。已有自定义材质时请先阅读[多模型构建](docs/vmt-fallback.md#公共包维护者如何合并模型)。默认构建不会继承上一次使用的材质目录。

开发环境需要 Windows x64、Python 3.11+、MSVC x64 C++ 工具、Windows SDK、Valve Source SDK 和 GMod。按[开发手册](docs/development.md#搭建环境)配置 `LILSOURCE_GAME`、`LILSOURCE_SDK` 和 `VSDEVCMD`，然后在仓库根目录用 PowerShell 执行。

```powershell
python -m pip install -r requirements.txt
python -B build.py
python -B tools/check_runtime.py
python -B tools/package_core.py
python -B -m unittest discover -s tests -v
```

默认构建输出到 `payload/`，打包后在 `build/dist/` 生成管理包、核心包和校验文件。构建不会自动安装到游戏。管理器测试依赖实际管理包，请先打包再运行测试，并检查是否有跳过项。

| 开发任务 | 代码入口 |
| --- | --- |
| 修改参数注册、材质状态和渲染流程 | [src/native/](src/native/) · [src/shaders/](src/shaders/) |
| 调整公共示例或客户端诊断 | [src/materials/](src/materials/) · [lilsource_status.lua](runtime/lilsource_core/lua/autorun/client/lilsource_status.lua) |
| 修改安装、打包或验证逻辑 | [manager/](manager/) · [tools/](tools/) · [tests/](tests/) |

修改渲染代码后，按[开发手册](docs/development.md)补做采样预算、离屏像素和引擎检查。最终画面与帧耗时仍需在目标模型、地图和显卡上实测。

## 许可

项目自有代码采用 [MIT License](LICENSE)。适配 lilToon 的部分保留[原许可与版权声明](LICENSE-lilToon.txt)，Valve Source SDK 组件遵循[单独许可](LICENSE-Valve-SDK.txt)。
