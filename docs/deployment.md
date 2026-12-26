# 安装、切换和恢复

管理器只管公共着色器，不碰模型。模型在主 VMT 里写 `$fallbackmaterial`，没有着色器时由引擎自己去选原生材质。改完安装状态要重启游戏。

[首页](../README.md) · [双击使用说明](../manager/README_使用说明.md) · [开发手册](development.md) · [按效果查材质](effects.md)

## 发布包里都有什么

| 文件 | 干什么用 |
|---|---|
| `Gmod-lilToon-setup.zip` | 玩家版。完整解压后运行 ShaderSwitcher.exe，包含管理脚本、核心包和校验清单 |
| `Gmod-lilToon-setup.sha256` | 玩家版的 SHA-256，用 `Get-FileHash` 算一下就能和发布者给的摘要对照 |
| `Gmod-lilToon-author.zip` | 作者版。给模型和材质作者，里面有 `liltoon-vcs.exe`、`packed.schema.json`、`材质开发文档/` 和许可 |
| `Gmod-lilToon-author.sha256` | 作者版的 SHA-256 |
| `Gmod-lilToon-core.zip` | 按游戏目录排好的核心文件，给安装器和开发者用。玩家版里已经带了，不用另外解压 |
| `Gmod-lilToon-core.sha256.json` | 25 个核心及版本文件的 SHA-256 清单，管理器和外部集成工具会读它 |

脚本用 Windows PowerShell 5.1 的语法，PowerShell 7 也能跑。双击入口只是给本次进程临时设 RemoteSigned，不会改系统策略。系统不放行的话，先确认发布者和本机安全策略。原生 DLL 只该来自可信来源。整个管理包别解压进 `addons/`。

## 日常操作

打开 `ShaderSwitcher.exe`，核对游戏目录，在左侧选 Gmod-lilToon，即可安装、启停、检查文件、更新或卸载。切换到其他着色器时，已登记的核心会移入 `disabled/`。切回保存的完整版本时会同步恢复安装记录。切换器的版本库独立保存在 `%LOCALAPPDATA%\ShaderSwitcher`，卸载核心不会清空版本库。

也可以继续使用以下命令脚本。操作后在切换器中点「刷新」。

1. 双击 **05-查看状态**，核对显示的游戏根目录。想指定目录，把 `GarrysMod` 文件夹拖到对应的 CMD 上。
2. 第一次用：保存退出游戏和本机服务端，双击 **01-一键安装**。平时暂停用 **03-一键关闭**，恢复用 **02-一键打开**，彻底删掉运行文件用 **04-一键卸载**。
3. 客户端每次进地图会自动查一次稳定版。看到更新提示，就保存退出 GMod 和本机服务端，双击 **06-检查更新**，脚本会自己下载、校验、安装。
4. 进游戏开本地地图，控制台输 `lil_status`。再用 `lil_p1_preview` 看透明和网点裁切。磁盘上的状态检查只能证明文件对，证明不了游戏里加载和渲染正常。

开关管的是公共核心，模型那边靠两份 VMT 让 Source 在加载时按着色器可不可用自动选。

## 命令行和目录选择

在工程根目录执行。如果是解压后的管理包，把 `./manager/manage.ps1` 换成 `./manage.ps1`：

```powershell
$game = 'D:/SteamLibrary/steamapps/common/GarrysMod'
./manager/manage.ps1 -Action Status -Game $game
./manager/manage.ps1 -Action Status -Game $game -Details
./manager/manage.ps1 -Action Install -Game $game -CheckOnly
```

默认显示当前版本、处理结果和下一步。加上 `-Details` 可查看 DLL 校验值、最近的崩溃摘要和具体报错。查看状态不会改动游戏文件。

`-Action` 能取的值：

| 操作 | 未安装时 | 已启用时 | 已关闭时 |
|---|---|---|---|
| `Install` | 安装并启用 | 版本一样就不动，不一样就换 | 启用包里这个版本 |
| `Enable` | 提示先安装 | 不动 | 恢复暂存的版本 |
| `Disable` | 提示先安装 | 暂存并停用 | 不动 |
| `Uninstall` | 不动 | 删除 | 删除 |
| `Update` | 提示先安装 | 自动下载更新，保持启用 | 自动下载更新，保持关闭 |
| `Status` | 只读检查 | 只读检查 | 只读检查 |

执行变更前可以加 `-CheckOnly` 预检。预检不写游戏目录，但也没法提前保证文件能写、没被占用。返回码 0 表示做完了或者本来就在目标状态，1 表示中止。

找游戏目录的顺序：`-Game` 或拖进来的路径 → 环境变量 `LILSOURCE_GAME` → 脚本所在目录的上级 → Steam 库。显式给的目录无效会直接中止。Steam 装了好几份分不清时，得手动指定。目标目录里必须有 `garrysmod/gameinfo.txt`，以及 `gmod_win64.exe`、`bin/win64/gmod.exe` 或 `bin/win64/gmod_win64.exe` 之一。

## 文件归属与备份

管理器只管下面这 27 个核心文件（加上管理记录）。它不会递归删 addon 目录，多出来的文件和空文件夹可能留着。

```text
GarrysMod/
├── bin/win64/game_shader_dx9.dll
└── garrysmod/
    ├── shaders/fxc/lilsrc_model_vs30.vcs
    ├── shaders/fxc/lilsrc_geometry_vs30.vcs
    ├── shaders/fxc/lilsrc_flashlight_ps30.vcs
    ├── shaders/fxc/lilsrc_surface_ps30.vcs
    └── addons/lilsource_core/
        ├── lua/autorun/client/lilsource_status.lua
        ├── materials/lilsource/     8 份 VMT 和 8 份 VTF
        ├── Gmod-lilToon-version.txt
        ├── README_使用说明.md
        └── LICENSE、LICENSE-lilToon.txt、LICENSE-Valve-SDK.txt
```

- 管理记录单独放在 `artifacts/Gmod-lilToon/installed.json`。关闭时文件挪到同级的 `disabled/`，这个目录要留着。
- 若外部安装脚本替换了主 DLL，停用和卸载 lilToon 会保留当前 DLL。用管理脚本安装或启用 lilToon 时，确认后先将外部 DLL 备份到 `artifacts/Gmod-lilToon/backups/`，再恢复 lilToon。列出的其他改动请自行备份，直接回车可取消。
- 只认自己的核心清单，不会把别人的文件当成自己的。没有安装记录的时候，只有磁盘上的文件和当前可信发布包完全一致才会认。旧版升级前，可以先用同版本管理包关一次再开一次，让它生成记录。
- 若游戏和停用目录中有相同副本，只有两份文件都符合安装记录时才会合并。内容不同的重复配套文件和目录联接会中止操作。操作失败时会按相反顺序撤销移动。断电、强杀进程或者回退本身失败时，请保留管理记录目录以便手动核对。

## 模型接入和更新

把增强 VMT 放在 MDL 引用的位置，用 `$fallbackmaterial` 指向另一条路径下完整的原生 VMT。玩家不用另装材质切换模块，模型也不用做登记、逐帧换材质或者借默认皮肤。文件示例见[最小可回退示例](vmt-fallback.md#最小可回退示例)。

核心升级后，确认模型材质包的 ABI 和新核心对得上。更新前把上一版管理包留着。

## 打包

打包工具只收已经构建好的文件。开发者按[开发手册](development.md)运行 `python -B build.py --author` 构建完，再跑 `python -B tools/package_core.py`，输出在 `build/dist/`：玩家版 `Gmod-lilToon-setup.zip`、作者版 `Gmod-lilToon-author.zip`、核心包及各自校验文件。发布前核对两份包的校验值，三份许可文本都要留着：项目自己的代码用 MIT，lilToon 和 Valve SDK 各按各自的许可。

## 常见现象

| 现象 | 先查什么 |
|---|---|
| 找不到 `lil_status` | 核心插件目录是不是多套了一层；客户端脚本有没有挂载 |
| 示例材质识别不了 | 是不是 64 位客户端；DLL 实际在哪；游戏根目录的 `lilsource_library_load.log` 和引擎日志 |
| 模型黑紫格或贴图丢了 | VMT 路径、VTF 的实际资源名、配套材质有没有装到客户端 |
| 金属发黑 | 反射图有没有效；拆分 HDR 的高低两张图和范围值是不是配套；金属遮罩颜色空间对不对 |
| 暗处偏色或太亮 | 光照上下限、暗光补偿、场景曝光、材质颜色空间 |
| 模型专属的预览命令找不到 | 公共插件只带 `lil_status` 和 `lil_p1_preview`，其他命令是模型适配器提供的 |
