# 安装、切换和恢复

[首页](../README.md) · [双击使用说明](../manager/README_使用说明.md) · [开发手册](development.md) · [材质效果索引](effects.md)

## 选择发布包

| 文件 | 用途 |
|---|---|
| `Gmod-lilToon-setup.zip` | 日常管理。完整解压到普通文件夹，用中文 CMD 入口操作。不需要 Python |
| `Gmod-lilToon-setup.sha256` | 管理包的 SHA-256，可用 `Get-FileHash` 与可信来源提供的摘要对照 |
| `Gmod-lilToon-core.zip` | 与游戏目录对齐的核心文件，供安装器和开发者使用。管理包已包含它，无需单独展开 |
| `Gmod-lilToon-core.sha256.json` | 对应 25 个核心及版本信息文件的 SHA-256 清单，供管理器和外部集成读取 |

脚本使用 Windows PowerShell 5.1，支持 PowerShell 7。双击入口仅为本次进程选择 RemoteSigned，不更改系统策略。如果系统阻止执行，请核实发布者和本机安全策略。原生 DLL 需要可信来源。不要把整个管理包解压到 addons 内。

## 快速操作

1. 双击 **05-查看状态**。核对显示的游戏根目录。要指定目标，可将 GarrysMod 文件夹拖到相应 CMD 上。
2. 首次使用时保存并退出游戏及本机服务端，双击 **01-一键安装**。日常暂停和恢复使用 **03-一键关闭** 和 **02-一键打开**。彻底移除运行文件用 **04-一键卸载**。
3. 客户端进入地图时会自动检查一次稳定版。有更新提示时，保存并退出 GMod 及本机服务端，再双击 **06-检查更新**；脚本会自动下载、校验并安装新版。
4. 打开游戏进入本地地图后输入 `lil_status`。用 `lil_p1_preview` 检查透明和网点裁切。磁盘状态检查只能验证文件，不代表游戏已加载或渲染正确。

开关只管理公共核心。模型在自己的客户端脚本中决定是否使用自定义材质，默认材质应能独立运行。

## 命令行和目录选择

从工程根目录执行。解压管理包的用户把 `./manager/manage.ps1` 换为 `./manage.ps1` 即可。

```powershell
$game = 'D:/SteamLibrary/steamapps/common/GarrysMod'
./manager/manage.ps1 -Action Status -Game $game
./manager/manage.ps1 -Action Install -Game $game -CheckOnly
```

将 `-Action` 选为下表中的值。变更前可带 `-CheckOnly` 预检，预检不会写入游戏目录，也无法提前保证文件可写或未锁定。返回码 0 表示完成或已在目标状态，1 表示中止。

| 操作 | 未安装 | 已启用 | 已关闭 |
|---|---|---|---|
| `Install` | 安装并启用 | 同版本保持不变，版本不同先备份再替换 | 启用包内版本 |
| `Enable` | 提示安装 | 保持 | 恢复暂存版本 |
| `Disable` | 提示安装 | 暂存并停止加载 | 保持 |
| `Uninstall` | 保持 | 备份后移除 | 备份后移除 |
| `Update` | 提示先安装 | 自动下载并更新，保留启用状态 | 自动下载并更新，保留关闭状态 |
| `Status` | 只读检查 | 只读检查 | 只读检查 |

目标查找顺序为显式 `-Game` 或拖入的路径、环境变量 `LILSOURCE_GAME`、脚本所在目录的上级、Steam 库。显式目录无效时中止。多份 Steam 安装无法唯一确定时需指定目录。目标必须有 `bin/win64/gmod.exe` 和 `garrysmod/gameinfo.txt`。

## 文件归属与备份

管理器只维护下列 25 个核心文件和管理记录。不会递归删除插件目录，额外文件与空目录可能保留。

```text
GarrysMod/
├── bin/win64/game_shader_dx9.dll
└── garrysmod/
    ├── shaders/fxc/lilsrc_model_vs30.vcs
    ├── shaders/fxc/lilsrc_surface_ps30.vcs
    └── addons/lilsource_core/
        ├── lua/autorun/client/lilsource_status.lua
        ├── materials/lilsource/     8 份 VMT 和 8 份 VTF
        ├── README_使用说明.md
        └── LICENSE、LICENSE-lilToon.txt、LICENSE-Valve-SDK.txt
```

- 独立记录位于游戏目录的 `artifacts/Gmod-lilToon/installed.json`。关闭后文件暂存在同级 `disabled/`，请保留此目录。
- 版本替换、卸载时旧文件放在 `history/<操作编号>/before/`。卸载后仍保留这些备份。回退到旧版本时，建议使用相应旧管理包执行安装，先核对依赖此版本的材质。不要混用 DLL 与不同版本的 VCS。
- 仅使用独立核心清单。没有安装记录时，仅当磁盘文件与当前可信发布包完全一致才可识别。旧版升级前可使用相同版本的管理包关闭再打开一次，生成独立记录。
- 遇到陌生 DLL、核心文件缺失、散列不符、路径联接或两个位置同时有文件时会停止。操作过程中若抛出异常，按反向顺序撤销已完成的移动。断电、强制结束或回退失败可能需要人工核对，先保留整个管理记录目录。

## 模型自行选择材质

将 Source VMT 保留在模型原生路径。模型客户端 Lua 可先用 `file.Exists("materials/lilsource/demo.vmt", "GAME")` 检查示例文件，再检查 `Material("lilsource/demo")` 的 `IsError()` 和 `GetShader()`。确认返回 `Gmod-lilToon` 后，再加载模型独立路径下的扩展材质。示例缺失、着色器未注册或模型资源不完整时沿用 Source。不要要求管理器识别模型名、交换 VMT 或运行模型脚本。模型适配需自行测试全部皮肤、第一人称、掉落物、预览和其他插件的材质覆盖。

## 打包

开发者先按[开发手册](development.md)完成构建，再运行 `python -B tools/package_core.py`。输出目录为 `build/dist/`。发布前请验证管理包与核心文件的校验值，并保留三份许可文本：项目自有代码使用 MIT；lilToon 与 Valve SDK 继续适用各自许可。

## 常见现象

| 现象 | 首先核对 |
|---|---|
| 找不到 `lil_status` | 核心插件目录是否多套了一层，客户端脚本是否挂载 |
| 示例材质未识别 | 64 位客户端、DLL 的实际路径、游戏根目录下的 `lilsource_library_load.log` 和引擎日志 |
| 模型黑紫或贴图缺失 | VMT 路径、VTF 的实际资源名、配套材质是否装到客户端 |
| 金属发黑 | 反射图是否有效、两个 HDR 高低位纹理及范围值是否匹配、金属遮罩是否按正确的颜色空间采样 |
| 暗处偏色或过亮 | 检查光照上下限、暗光补偿、场景曝光与材质颜色空间 |
| 模型特定预览命令不存在 | 公共插件提供 `lil_status` 和 `lil_p1_preview`，其他命令由模型适配器提供 |
