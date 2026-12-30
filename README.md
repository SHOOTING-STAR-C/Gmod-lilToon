# Gmod-lilToon

Gmod-lilToon 是给 Garry's Mod 用的原生模型着色器，把 lilToon 的二次元渲染带到了 Source 引擎：支持分段阴影、各向异性高光、MatCap、描边、多层贴图、发光和透明裁切。模型作者通过 VMT 配置效果，贴图继续使用 VTF。

支持的环境是 Windows x64、64 位 GMod 客户端、DirectX 9、Shader Model 3.0。

项目采用**公共核心与模型 VCS 包分离**的设计：公共核心（原生 DLL、顶点程序、公共像素程序和内置示例）玩家安装一次即可；每个模型的材质由[模型作者工具](docs/addon-vcs.md)离线编译成该模型专用的 VCS 像素程序包，生成的 VMT 通过 `$lowlightlift` 字符串绑定包名和像素程序槽位。模型作者发布模型、增强 VMT、VCS 包、贴图和原生回退 VMT，玩家共用同一套核心 DLL，更换模型无需重装核心。

新增模型只需用作者工具 `liltoon-vcs.exe` 生成模型专用的 VCS 包。修改材质的静态数值、开关、布局或扩展字段后需要重编模型包。替换同路径、同用途的 VTF 内容无需重编。

新版核心可同时绘制不同光照版本的模型。已有 1.1.5 标准包和 1.1.6 双程序包按 ABI 自动保留原光照，无需重编。维护旧模型时，按[版本选择说明](docs/addon-vcs.md)指定 `--shader-version 1.1.5` 或 `--shader-version 1.1.6`。省略该选项会使用新版光照。

## 安装

1. 下载 **`Gmod-lilToon-setup.zip`** 并完整解压到普通文件夹，不需要 Python、Unity 或编译器。其中的 `manage.ps1`、`Gmod-lilToon-core.zip` 和 `Gmod-lilToon-core.sha256.json` 均需保留。不要解压内层 ZIP，也不要把整个文件夹放入 `addons/`。

   管理包包含游戏会加载的原生 DLL，请从可信来源获取。如发布者提供了 `Gmod-lilToon-setup.sha256`，可核对文件哈希：

   ```powershell
   Get-FileHash .\Gmod-lilToon-setup.zip -Algorithm SHA256
   ```

   如果获取的是带 `src/` 和 `build.py` 的源码仓库，需要自行构建（见文末“源码构建”）或向发布者获取完整的管理包。仅下载仓库中的 CMD 脚本无法安装。

2. 在解压后的文件夹中双击 **ShaderSwitcher.exe**，核对顶部的游戏目录。可通过「更换目录」手动选择外层 `GarrysMod` 文件夹。
3. 保存进度，退出 GMod 和本机服务端，选 **Gmod-lilToon → 安装并启用**，确认脚本来源和版本。安装完成后会自动保存到版本库，可在同一窗口停用、检查文件、更新、卸载或切换版本。
4. 启动 64 位客户端并进入本地地图。

存在多个 GMod 副本或脚本找不到游戏时，可将外层 `GarrysMod` 文件夹拖到要运行的 CMD 文件上。查看状态和安装需指定同一目录。

玩家版 `Gmod-lilToon-setup.zip` 包含切换器、安装脚本和核心。模型作者另需下载作者版 `Gmod-lilToon-author.zip`，其中包含 **`材质开发文档/`**、`liltoon-vcs.exe` 和 `packed.schema.json`。

## 验证安装

进入游戏后打开开发者控制台，依次运行：

| 命令 | 正常结果 | 说明 |
| --- | --- | --- |
| `lil_status` | 显示“Gmod-lilToon 已注册，示例材质识别成功” | 客户端能正常加载这个着色器和公共材质 |
| `lil_p1_preview` | 弹出预览窗口，并排两个油桶：左边是 4×4 抖动裁切，右边是透明预绘 | 拖动旋转滑块，能从不同角度看镂空和透明效果 |
| `lil_diagnose lilsource/coverage_demo` | 控制台显示材质参数、基础纹理和裁切标记 | 可替换成出问题的材质名，省略 materials/ 和 .vmt |

预览窗口仅绘制示例，不会修改现有材质。检查通过后，再替换为自己的模型，并按模型作者的说明选择材质或外观。如果只是某个模型显示异常，请先检查它的模型包和贴图。

## 闪退时怎么查

1. 先保存游戏根目录 `liltoon_logs/` 中的 `shader.log` 和 `draws.log`。若已重启一次，取带 `previous-` 前缀的两份。每次启动新版着色器会轮换日志。
2. 运行管理包的 **05-查看状态.cmd**，检查是否有崩溃记录。需要核对时间和出错模块时，在切换器里点「检查文件 → 查看原始日志」，或在管理包目录运行 `.\manage.ps1 -Action Status -Details`。
3. 已知问题材质时，在安全的测试地图输入 `lil_diagnose 材质名`，保存 `garrysmod/data/liltoon_diagnose.txt`。命令只读取指定材质，不替换模型材质。反馈时附上复现步骤、时间和上述记录。日志保存在本机，分享前检查材质名和贴图路径。

日志内容、大小限制及关闭方法见[开发手册](docs/development.md#闪退诊断)。

## 更新和卸载

请保留解压好的管理包。打开 **ShaderSwitcher.exe** 后在 Gmod-lilToon 页面点击「检查更新」，或通过「更多 → 卸载核心」移除游戏里的核心。版本库中的副本会保留。更改文件前需退出游戏和本机服务端。下表列出备用脚本入口，使用后在窗口内点「刷新」。

| 目的 | 双击 | 结果 |
| --- | --- | --- |
| 首次安装或换版本 | [01-一键安装.cmd](manager/01-一键安装.cmd) | 安装并启用包中的版本。遇到被修改的文件时会先请求确认 |
| 恢复使用 | [02-一键打开.cmd](manager/02-一键打开.cmd) | 恢复上次关闭时暂存的核心 |
| 暂时停用 | [03-一键关闭.cmd](manager/03-一键关闭.cmd) | 将核心暂存，模型及模型自带材质保持不变 |
| 移除游戏中的核心 | [04-一键卸载.cmd](manager/04-一键卸载.cmd) | 启用或关闭状态下均可卸载，不影响切换器版本库 |
| 确认状态 | [05-查看状态.cmd](manager/05-查看状态.cmd) | 只读检查文件位置和 SHA-256。游戏内是否实际加载需用 `lil_status` 确认 |
| 升级 | [06-检查更新.cmd](manager/06-检查更新.cmd) | 游戏内会提示新版本；退出游戏后双击该脚本，自动下载、校验并安装 |

客户端每次进入地图会自动检查一次 GitHub 上的稳定版。更新前需退出 GMod 和本机服务端。如需回退旧版，请使用对应版本的完整管理包。关闭或卸载核心后，模型能否自动回退到原生材质取决于模型是否配置了回退材质。

管理器的记录位于游戏根目录的 `artifacts/Gmod-lilToon/`，其中的 `disabled/`（暂存文件）和 `history/`（历史备份）不要删除。命令行用法与恢复方法见[部署说明](docs/deployment.md)，随包说明见[玩家手册](manager/README_使用说明.md)。

## 写第一个材质

完整解压作者版 `Gmod-lilToon-author.zip`，把模型目录拖到 `Compile_Gmod_lilToon.cmd` 上，或双击它选择目录。已有绑定按原 ABI 编译，未绑定的源材质按提示选择版本。生成的 `lilToon_输出` 与 `materials` 同级。单独拖入 VCS 可查看版本和核对摘要。详见[一键转换](docs/addon-vcs.md#一键转换)和[准备输入](docs/addon-vcs.md#准备输入)。

以名为 `my_model/coat` 的材质为例，在工作区准备两份 VMT 和贴图：

```text
work/materials/
├── my_model/coat.vmt          增强 VMT（源文件，交给作者工具编译）
├── native/my_model/coat.vmt   原生回退 VMT（普通 Source 材质）
└── my_model/coat_base.vtf     底色贴图，路径相对 materials/
```

增强 VMT 最小示例：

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

原生回退 `native/my_model/coat.vmt` 写一份普通的 `VertexLitGeneric`（或别的原生材质），指向同一张贴图。`$fallbackmaterial` 让没装核心的玩家由引擎自动使用原生材质，装了核心的玩家使用 `Gmod-lilToon`，不需要 Lua 切换。额外参数可以写在同名的 `coat.packed.json` 旁边，工具会一起展开（见[扩展参数格式](docs/packed.md)）。

使用作者工具编译（第三个参数必须是尚不存在的新目录）：

```powershell
.\liltoon-vcs.exe .\work\materials my_model .\out\my_model
```

输出包含生成的增强 VMT、原生回退 VMT，以及 `shaders/fxc/glt_<ABI>_<摘要>_ps30.vcs`。工具会在增强 VMT 中写入 `$lowlightlift` 绑定串，例如：

```text
"$lowlightlift" "0.65|d1|00020006ffff0000|glt_93aeadd5a85a_905cfc28d46fde74_ps30"
```

该绑定串指向模型自己的 VCS 包及其中的像素程序槽位（示例中为主程序 0002、槽位 0006，无透明预绘），由工具生成，不要手写。将这些输出合入模型 addon，并保留模型原有的 MDL、贴图、代理和原生材质；不要向模型 addon 放入公共 DLL、编译器或其他模型的 VCS。修改静态数值、开关、图层、透明预绘或扩展字段后，需要重新编译并替换生成的 VMT 和 VCS；仅替换同路径、同用途的 VTF 内容时无需重编。输出格式和限制见[编译和发布](docs/addon-vcs.md#编译和发布)。

先使用 `lil_status` 确认核心已加载。调整效果时固定光源和视角，按以下顺序操作：先用 `$shadowborder` 确定明暗分界的位置，再用 `$shadowblur` 调整分界的柔和程度，最后用 `$shadowstrength` 控制阴影强度。

## 示例材质

下表列出源 VMT 示例，可先选择最接近目标效果的一项参考写法，再使用作者工具编译为模型的 VCS 包。仓库中为未绑定源文件，公共核心安装的是绑定后的版本（材质名如 `lilsource/demo`）。请勿直接修改公共文件，管理器会对其进行校验。

| 用途 | 参考 VMT |
| --- | --- |
| 分段阴影 + MatCap 的体积感 | [demo.vmt](src/materials/demo.vmt) |
| 主图调色、动画、Alpha 遮罩和法线 | [surface_demo.vmt](src/materials/surface_demo.vmt) |
| 发梢、网布这种边缘用网点过渡 | [coverage_demo.vmt](src/materials/coverage_demo.vmt) |
| 透明表面的深度预绘 | [prepass_demo.vmt](src/materials/prepass_demo.vmt) |
| 图案、贴花和发光层叠上去 | [layers_demo.vmt](src/materials/layers_demo.vmt) |
| 各向异性高光 + 阴影 + 描边 | [style_demo.vmt](src/materials/style_demo.vmt) |
| 多层主图里再加样式贴图 | [joint_demo.vmt](src/materials/joint_demo.vmt) · [multi_demo.vmt](src/materials/multi_demo.vmt) |

## 兼容范围和限制

- **从 Unity 迁移**：项目对照的是 lilToon 2.4.1。Unity 的 `.mat` 不能直接使用，需要准备 Source 的 VMT/VTF。通用转换器仍在计划中。各原版属性的支持情况见[属性对照表](docs/liltoon-2.4.1.csv)和[路线图](docs/roadmap.md)。
- **功能组合限制**：DX9 仅有 16 个纹理槽，多层主图、发光、遮罩和样式贴图需要共享这些槽位；单个功能可用不代表任意组合都可用。请按[材质指南](docs/materials.md)逐层添加，槽位分配见[架构说明](docs/architecture.md)。
- **透明和双面**：裁切、抖动和透明预绘适用的表面不同，透明预绘也无法保证所有透明层的深度排序正确。详见[表面设置](docs/surface.md)；进入地图后应旋转视角，检查正反面、重叠处和轮廓。

按外观查找设置见[视觉效果索引](docs/effects.md)；按字段名查找默认值见[参数表](docs/parameters.md)；将多个设置合并写入单个参数的格式见[扩展参数格式](docs/packed.md)。

## 常见问题

| 现象 | 按顺序检查 |
| --- | --- |
| 管理器提示安装包不完整 | 重新完整解压可信的 setup 包，确认核心 ZIP、JSON 清单和脚本位于同一目录 |
| 管理器提示文件被修改 | 确认路径无误后输入 Y 覆盖，直接回车则取消 |
| 状态显示已启用，但控制台提示未知命令 | 确认已进入地图，核对游戏副本，以及 `garrysmod/addons/lilsource_core/lua/autorun/client/lilsource_status.lua` 是否已挂载 |
| `lil_status` 提示公共材质不可用 | 确认使用 64 位客户端；检查 DLL 位置、游戏根目录的 `lilsource_library_load.log` 和控制台报错 |
| 示例正常，角色外观未变化或退回原生材质 | 确认模型材质已用作者工具编译，生成的 VMT 中包含 `$lowlightlift` 绑定串，模型自己的 VCS 位于 addon 的 `shaders/fxc/` 下，且 ABI 与核心配套；检查控制台是否出现 `Gmod-lilToon: mounted` 或 `invalid addon binding` |
| 只有部分衣服变成黑紫格 | 客户端可能缺少贴图。逐项核对模型引用的路径、VMT 路径和 VTF 文件名 |
| 更新中断，或者回退不完整 | 请勿先删除管理记录和备份，携带报错信息按[部署说明](docs/deployment.md#文件归属与备份)核对文件归属 |

反馈问题时请提供：管理包版本或摘要、查看状态的输出、`lil_status` 的结果和复现步骤。画面问题还需补充地图、模型、显卡、相关 VMT 和截图，并说明公共预览是否正常。发送日志前请遮蔽本机用户名和私人目录。

## 源码构建

开发版打包时，默认从同级目录 `../ShaderSwitcher` 编译切换器，也可设置 `SHADER_SWITCHER_SOURCE` 指向源码根目录。将 `LILSOURCE_VERSION` 设为正式版本标签时，打包工具会下载 [ShaderSwitcher v0.2.1](https://github.com/SHOOTING-STAR-C/Gmod-ShaderSwitcher/releases/tag/v0.2.1) 的独立程序，校验 SHA-256 后再放入玩家包。

单次构建可同时生成公共核心和[模型作者工具](docs/addon-vcs.md)（`--author`）：

```powershell
python -m pip install -r requirements.txt
python -B build.py --author
python -B tools/check_runtime.py
python -B tools/package_core.py
python -B -m unittest discover -s tests -v
```

开发环境需要 Windows x64、Python 3.11+、MSVC x64 C++ 工具、Windows SDK、Valve Source SDK、GMod，以及 `x86_64-pc-windows-msvc` 目标的 rustc。按[开发手册](docs/development.md#搭建环境)配置 `LILSOURCE_GAME`、`LILSOURCE_SDK` 和 `VSDEVCMD`，然后在仓库根目录使用 PowerShell 运行上述命令。

默认输出位于 `payload/`。打包后在 `build/dist/` 生成玩家版 `Gmod-lilToon-setup.zip`（管理器、核心包和校验文件）、作者版 `Gmod-lilToon-author.zip`（作者工具、字段 schema、材质开发文档和校验文件）以及核心包 `Gmod-lilToon-core.zip`。构建不会自动安装到游戏。管理器测试使用真实管理包，因此需要先打包再运行测试，并确认没有跳过项。

| 修改内容 | 参考位置 |
| --- | --- |
| 参数注册、材质状态、渲染流程 | [src/native/](src/native/) · [src/shaders/](src/shaders/) |
| 公共示例、客户端诊断 | [src/materials/](src/materials/) · [lilsource_status.lua](runtime/lilsource_core/lua/autorun/client/lilsource_status.lua) |
| 安装、打包、验证逻辑 | [manager/](manager/) · [tools/](tools/) · [tests/](tests/) |

修改渲染代码后，请按[开发手册](docs/development.md)补充执行采样预算、离屏像素和引擎检查。最终画面和帧耗时仍需在目标模型、地图和显卡上实测。

## 许可

项目自身代码采用 [MIT License](LICENSE)。适配 lilToon 的部分保留[原许可与版权声明](LICENSE-lilToon.txt)，Valve Source SDK 组件遵循[单独许可](LICENSE-Valve-SDK.txt)。
