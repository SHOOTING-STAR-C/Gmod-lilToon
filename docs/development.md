# 开发手册

[首页](../README.md) · [渲染架构](architecture.md) · [材质指南](materials.md) · [部署](deployment.md)

## 加新模型不用重编核心

模型只走[独立 VCS](addon-vcs.md)。新增模型不会动到公共核心，也不需要重新编译它。

## 搭建环境

需要 Windows x64、Python 3.11 或更新版本、MSVC x64 C++ 工具、Windows SDK、Valve Source SDK 源码和 GMod。生成示例纹理要用 Pillow。打包作者包还要 `x86_64-pc-windows-msvc` 目标的 rustc，让 `build.py --author` 能生成 `liltoon-vcs.exe`。可选输入只有导出的 VMT 就够了——构建公共核心不需要 MDL、Unity 或 Blender 工程。

```powershell
python -m venv .venv
. ./.venv/Scripts/Activate.ps1
python -m pip install -r requirements.txt
```

下面三个路径只在当前 PowerShell 会话里生效。示例里游戏目录在项目上三级；SDK 和 MSVC 填你自己机器上的实际路径：

```powershell
$env:LILSOURCE_GAME = (Resolve-Path '../../..').Path
$env:LILSOURCE_SDK = 'C:/Path/To/ValveSourceSDK/src'
$env:VSDEVCMD = 'C:/Path/To/VisualStudio/Common7/Tools/VsDevCmd.bat'
```

[paths.py](../tools/lib/paths.py) 负责找项目目录。这两个路径没有默认值，不绑定任何开发机。没设游戏路径时，它会从工程的上级目录去找含 `garrysmod/gameinfo.txt` 和 `gmod_win64.exe` 或 `bin/win64/gmod.exe` 的游戏目录。命令行可以用 `--game`、`--sdk`、`--vsdevcmd` 覆盖。SDK 根目录里要有 `public/`、`mathlib/`、`tier1/` 和 `lib/public/x64/shaderlib.lib`。

## 构建和检查

```powershell
$env:LILSOURCE_PAYLOAD = Join-Path $PWD 'build/verify/payload'
python -B build.py
python -B tools/check_runtime.py
python -B tools/check_budget.py
python -B -m unittest discover -s tests -v
```

构建器生成 16 个普通顶点程序、16 个[几何扩展程序](geometry.md)和 926 个离线像素模板。表面像素包只保留基础槽、描边和内置示例。手电另有一个共享像素程序，使用独立的实时行表。

[原生检查](../tools/check_runtime.py) 会在单独的 Python 进程里加载 DLL，核对接口、参数总数、全部参数名和顺序、自定义参数的类型和默认值、程序数量和 SM3 标记。默认写 `build/library_check.json`，用临时目录时写 `build/staging_check.json`；加 `--installed` 则检查实际游戏目录并写 `build/installed_check.json`。它不启动游戏，所以确认不了地图里的最终画面。

构建目录里的 `addon_live.inc` 记着固定的实时行布局。用 `LILSOURCE_BUILD` 和 `LILSOURCE_PAYLOAD` 可以把构建目录和打包输出隔开。

玩家安装包从[切换器独立仓库](https://github.com/SHOOTING-STAR-C/Gmod-ShaderSwitcher)下载固定版本的 EXE，并核对 SHA-256。版本和校验值在 `tools/package_core.py` 中维护。首次打包需要联网，已校验的文件会缓存在构建目录。

## 闪退诊断

原生 DLL 从连接材质系统开始，按 DLL 所在的 `bin/win64` 定位游戏根目录。默认开启，日志目录为 `liltoon_logs/`。设置进程环境变量 `LILTOON_LOG=1` 只记事件与异常，设为 0 关闭原生文件日志，取消设置或设为 2 恢复默认。更改后需让游戏进程继承新环境。目录无法写入时保留原有控制台警告。没有启动到连接阶段的崩溃不会产生新日志。

| 文件 | 读法 |
|---|---|
| shader.log | 每次最多 4 MiB，预留警告和异常空间。按时间、线程 tid、材质 id 查接口连接、图形模块、VCS 校验、纹理来源、功能开关、回退和异常。init 仅用于参数初始化，可能复用。模块 other 仅表示位于系统目录之外。 |
| draws.log | 固定 12 KiB，循环保存最近 64 次绘制，按首列序号找最新记录。ms 从日志启动计时。snapshot 表示建立状态，dynamic 表示动态绘制。main、pre、line 分别记录主通道、预绘、描边的逻辑程序/槽位。done 表示回调返回，不能证明 GPU 已完成。 |
| previous-shader.log、previous-draws.log | 上一次运行的记录。重新启动两次后旧记录会被替换。 |

异常过滤只在本 DLL 的连接、材质初始化、回退和绘制调用内生效。遇到访问冲突时尽量记录 EXCEPTION、异常码、模块及相对偏移、操作和低地址，随后继续交给外层处理。不会替换全局处理器。突然断电、系统强杀、栈耗尽或驱动故障时不保证留下异常行。诊断不改变原有材质槽位或安装清单。

**投射灯阴影排查**　查 cutout 记录中的 registered、baseTexture、cutoff、fallback。registered 是着色器注册数，不能反映引擎追加的未知键。用 `lil_diagnose models/dlascheck/alpha` 可在装有复现材质的客户端单独读回参数。结果写入 `garrysmod/data/liltoon_diagnose.txt`，包括地图、渲染队列、多线程和可见的 DLaS 设置。keys 是能读回的键数，0 表示异常。dlas_max_lights 是上限，不能推算实际投射灯数量。

若 StudioRender 在深度绘制时先于着色器出错，查看管理包 **05-查看状态.cmd** 输出的最近三份 `crashes/*.dmp` 摘要。只读取异常和模块元数据，不读取进程内存。用时间、线程、模块时间戳和偏移比对，避免将其他版本的崩溃归到当前材质。同一个错误码可能有多种成因。

## 验证参数容量

Windows x64 GMod 的**材质解析总数**必须控制在 **255** 以内。当前 DLL 使用 13 个基础槽位和 242 个自定义槽位。[接口检查](../tools/lib/registration.py)核对槽位名称及回退路径的类型，[兼容测试](../tests/test_capacity.py)检查自定义参数的名称、类型和顺序。

引擎还会把 VMT 中的未注册变量追加到参数表。旧版把 `$fallbackmaterial` 追加为第 256 项，8 位计数归零。此时即使材质能显示，投射灯绘制 Alpha Test 模型的阴影深度时也可能因查不到 `$basetexture` 而崩溃。现在 [LilShaderBase](../src/native/engine/shader_base.h) 用闲置的 `$flashlighttextureframe` 槽位注册回退路径。不要在增强 VMT 中另写 `$flashlighttextureframe` 或追加未注册变量。原生回退 VMT 仍按原生着色器的规则编写。

`tools.check_engine --release` 的第一份测试材质同时启用回退和 Alpha Test，检查基础纹理、回退路径、裁切标记及阈值。若要验证投射灯阴影，还需在带阴影的投射灯下绘制该类模型。下表记录改动前的容量测试，已定义的键数会随材质变化。

| 总数 | 实测结果 |
|---:|---|
| 255 | 两份测试 VMT 的原生取值、Lua 查询和颜色输出都对得上。每份 `GetKeyValues()` 能列到 221 项，没赋值的参数不要求全列出来 |
| 256 | 原生动态绘制能读到索引 255，颜色也对；但 `GetKeyValues()` 两次都是空的，`GetFloat` 连旧参数都读不到了 |
| 257、1024 | 解析 VMT 时引擎报 `ParseMaterialVars got more than 256 variables!`，这个进程之后加载不了材质 |
| 1024，只有 SDK | `ShaderDLL004` 能列到索引 1023。这只是验证接口 |

```powershell
python -B -m tools.probe_capacity --total 1024
python -B -m tools.check_engine --total 255
python -B -m tools.check_engine --total 256 --surface
python -B -m tools.check_engine --release
python -B -m tools.check_engine --flashlight
```

`--flashlight` 并排放置 lilToon 和原生材质的油桶，比较关灯、玩家手电、红色投射灯、投射灯开启阴影和关灯恢复后的中心像素。截图、日志和 RGB 均值保存在 `build/engine-check/flashlight/`。它只验证受光和恢复，遮挡轮廓还需另测。

第一条只做离线检查。后面几条会跑[隔离客户端](../tools/check_engine.py)，需要 Steam 已登录、游戏已退出，系统临时目录还得有大约 10 GB 空余。脚本把必要的游戏资源复制到临时目录，禁掉创意工坊、插件和联机，打开 `gm_flatgrass` 单人地图，测完就结束这个副本。别把测试 DLL 装进正常的游戏目录。`--total 257` 是故意触发引擎报错的负对照，只能在隔离测试里用。

[客户端脚本](../tests/engine/engine_capacity.lua) 先用两份 VMT 分别测标量写法和打包写法，再通过原生动态路径把参数写进 c64。默认用一个只输出 c64 的测试 PS，分别测红、蓝两种颜色，报告存到 `build/engine-check/constants/`。`--surface` 改用发行版 PS，报告在 `build/engine-check/surface/`。前两种模式用的是测试版原生 DLL。`--release` 直接复制当前产物的 DLL 和两份 VCS，原样加载多层示例，检查纹理、参数、颜色和回退日志，三张 128 × 128 读回图和 JSON 存在 `build/engine-check/release/`。测完脚本会关掉自己起的子进程，结果看检查项。这套测试没有覆盖目标模型、整张地图的灯光和帧耗时。

## 离屏渲染回归

在项目根目录运行 `python -B -m tools.check_surface --payload build/verify/payload`；验证默认产物时省略 `--payload`。本机要有 Direct3D 9 HAL、Windows SDK 和 MSVC，不用开游戏，也不用装模型。

[检查工具](../tools/check_surface.py) 拿所选目录的顶点 VCS 和这次构建的 `build/reference_ps30.vcs`，交给 [DX9 测试](../tests/dx9/render_surface.cpp) 创建全部程序，再用 VS 4 和 PS 96、97 以及六种多层布局的基础组合画合成三角形。目标读回线性 RGBA8，每通道允许 2 级误差。覆盖的东西有：调制、色相、饱和度、明度、伽马、渐变解码、旋转、滚动、遮罩、双法线、压缩解码、受光分阶段混合、贴花、MSDF、双发光，另外还测原生分组、闪烁、负速度滚动和贴花边界。测试直接喂常量和采样数据，没走游戏里的材质解析、原生绘制状态、地图光源和帧耗时。

### 采样器和画面回归

```powershell
python -B tools/check_budget.py --payload build/verify/payload
python -B -m tools.check_surface --payload build/verify/payload --preview
```

[静态检查](../tools/check_budget.py) 反汇编实际 VCS 里的每个 PS，把采样器、字节数和估算指令槽记到 `build/ps_budget.json`，顺便核对新增布局和编译结果。布局表在 [style_profiles.inc](../src/native/layout/style_profiles.inc)，Python 和原生 C++ 共用同一份。加一行以后要重编 DLL 和 VCS、更新数量测试，并确认原来的布局不会提前匹配。不同变体可以复用同一个槽号：要借 s9 就直接写 9，编译器会省掉这一行的闪粉开启变体，原生查表也会排除冲突。改了这张表导致程序总数变化，后面的紧凑变体起点也会跟着挪。

[紧凑表](../src/native/layout/compact_profiles.inc) 每行写 MatCap 数量、反不反光、细节位。细节位 0 是调色，位 1 是第二法线。`NONE`、`PAIRS`、`ALL` 分别表示允许 0 个、任意 2 个、4 个独立混合遮罩，省略的遮罩当白色。每个布局按闪粉开、关各编两份 PS。想看每个扩展程序核对过哪些槽，用 `build/ps_budget.json` 里的 `bindings`。

[选择器回归](../tests/dx9/allocator_checks.h) 遍历 49,152 组样式输入，和逐行匹配的结果比对；再按预留规则核对 384 种多层组合，逐项比对 C++ 绑定和 HLSL 编译宏。[像素测试](../tests/dx9/compact_pixels.inc) 逐个验证四个遮罩的黑白响应、调色和第二法线强度。

离屏检查还会给每个新增的表面程序画一遍，验证三段阴影和遮罩、两束高光及流向、贴图占满、发光叠加、外壳方向、透明裁切和近距离修正。加 `--preview` 会调[球面场景](../tests/dx9/style_preview.inc)，把同一几何、同一灯光下逐项打开效果的结果存到 `build/surface_test/style.png`。这些测试用的是合成常量和纹理，没经过引擎的 VMT 加载流程。

## 加一个参数

[初始化表](../src/native/material/material_defaults.inc) 复用同一套 `SHADER_PARAM` 声明，第一次初始化时解析数字和向量。GMod 不会自动把 SDK 提示里的默认值写进没赋值的变量。只有 `IsDefined()` 为假的数值参数才会填默认值，显式写的 0、材质代理、可选纹理的缺省状态都保持原样。

1. 安全容量早就满了。要加新数值，优先复用已有语义，或者用带版本的组合字段：在 [packed_fields.inc](../src/native/material/packed_fields.inc) 的同一张字段表里加定义，原生解析器、[Python 打包器](../tools/lib/packed.py)、作者工具的 `packed.rs` 和生成的 `packed.schema.json` 都会按这张表走。多塞 `SHADER_PARAM` 是绕不过 255 的。加贴图还得另外核对纹理槽和纹理对象的加载。
2. 在 [lil_model.cpp](../src/native/lil_model.cpp) 的初始化阶段加载纹理、声明采样器状态和颜色空间；动态阶段设常量和纹理绑定。可选贴图没给时要定好回退行为。
3. 在[像素程序](../src/shaders/surface_ps30.hlsl)或[顶点程序](../src/shaders/model_vs30.hlsl)里读同一个寄存器位置。先查[分配表](architecture.md)里哪些区域是留着的。
4. 加了新的编译分支，C++ 程序选择、[编译组合](../tools/lib/contract.py)和[接口测试](../tests/test_project.py)要一起改。别为了连续变化的数值去建静态变体。
5. 去[文档分类](../tools/lib/catalog.py)看一眼参数前缀，然后跑下面的命令。下游模型导出器按需要扩映射，公共工程里不写模型名或材质槽。

```powershell
python -B tools/parameter_docs.py
python -B tools/parameter_docs.py --check
python -B -m unittest discover -s tests -v
```

## 代码格式和回归

Python 用 [Ruff](../pyproject.toml)，C++ 用 [clang-format](../.clang-format)，都是开发辅助工具：

```powershell
ruff check .
ruff format --check .
clang-format --dry-run --Werror src/native/lil_model.cpp src/native/registry.cpp
```

改完重新编译验证。重新链接可能只改了 DLL 的 PE 时间戳，所以安装时要用同一批产物。实机验证至少覆盖：基础 VMT、普通和拆分 HDR、透明预绘、动态灯光、旋转相机、暗处表现。模型专用的截图、导入资源和 Lua 模拟测试放在对应的模型工程里。

## 加扩展参数和采样语义

1. 先看[扩展协议](packed.md)。往 [packed_fields.inc](../src/native/material/packed_fields.inc) 加字段，在 [packed_inputs.inc](../src/native/material/packed_inputs.inc) 或描边通道里接上计算。原生和 Python 读同一份名称、分量类型和默认值。光声明字段不会有效果。旧标签的语义保持不变，要做破坏性修改就另开一个新版本号。
2. 加新的样式贴图时，这些地方要一起改：[style_inputs.inc](../src/native/material/style_inputs.inc) 的启用条件、纹理初始化、颜色空间，[布局选择器](../src/native/layout/style_layout.h)的位宽，[联合分配](../src/native/layout/compact_layout.h)的需求表，以及 HLSL 常量。如果动了可借用的槽位，空槽表、[分支采样](../src/shaders/include/style_routes.hlsl)和 Python 预算检查也要跟上。固定表优先，别为每种掩码组合单独生成程序。
3. 跑 `python -B -m unittest discover -s tests`，重新构建后再跑 `python -B tools/check_runtime.py`、`python -B tools/check_budget.py` 和 `python -B -m tools.check_surface --preview`。DX9 工具同时会跑[参数上传](../tests/dx9/field_checks.h)、[分配穷举](../tests/dx9/multi_checks.h)和[多图像素检查](../tests/dx9/multi_pixels.inc)。穷举把 46 个布局、15 个非空图层掩码、4 种闪粉与透明组合、512 个样式掩码单独组合，一共 1,413,120 项，也包括超预算的输入。它测的是空槽分配器，有些输入真实材质根本不会产生。
4. 热重载要在游戏里另测：从普通数值切到 v2、同一变量改写、光照参数代理、显式重新加载材质。模型 VCS 里的静态常量和程序槽位不能靠代理热改，变了要重新用作者工具编译并换包。改了需要采样的贴图集合，必须重建材质状态。离屏测试用的是合成图元和模拟变量，不含 GMod 的 VMT 加载和帧耗时。

## P1 表面回归

[双面与裁切测试](../tests/dx9/pass_pixels.inc) 直接调用原生常量上传函数，另外还有[双 MatCap](../tests/dx9/cap_pixels.inc)和[绘制状态记录](../tests/dx9/pass_state.h)。`tools.check_surface` 先跑旧程序再跑新增程序，检查透明预绘保不保留镂空、背面剔除和颜色、4×4 覆盖率、独立遮罩和描边。状态记录检查的是 SDK 调用意图，驱动实际行为、MSAA 和排序还得在 GMod 里测。

[预算检查](../tools/check_budget.py) 用反汇编把新增变体和对应的旧程序逐个比。多了采样器、槽号变了、或者多出纹理读取指令，都算失败。扩展程序表别按固定的 415 偏移去算，用 `P1_OFFSET` 和 `Compact::CoverageOffset`。

## 跨材质渲染检查

引擎保留的亮度、雾效这些常量会跨材质共用。文档里说的 c32–147 是逻辑地址。不要通过引擎往 c32 及以上写，c12 和 c29–31 也别覆盖。物理分配见[常量分配](architecture.md#常量分配)。每次改常量布局，先重新构建，再跑：

```text
python -B tools/check_budget.py
python -B -m tools.check_surface
python -B -m tools.check_engine --release
```

预算检查会解析发布字节码的对外常量读取和采样器。最后一条用临时离线客户端，检查画模型前后同一块 VGUI 色块的 RGB，并且每次撤掉材质覆盖后重画一次原生模型。结果看 `build/engine-check/release/255.json` 里的 `vgui_before_after` 和 `stock`。这块测试色块只出现在临时客户端里。

## 管理器和发布包回归

[管理器](../manager/manage.ps1)只能用手头的 Windows PowerShell 5.1 语法和系统类库。六个 CMD 共用一个入口。中文脚本存成 UTF-8 BOM，CMD 文件只写 ASCII，参数用英文动作名，免得不同系统代码页解析出错。

1. 改了核心文件集合，[打包工具](../tools/package_core.py)的运行清单和管理器自己的路径白名单要一起改。路径集合变了还得显式迁移旧版清单。打包前先运行 `python -B build.py --author`，否则会因为缺少 `build/liltoon-vcs.exe` 和 `packed.schema.json` 而中止。
2. 先打包再测。管理器测试会解压真实的管理包，检查入口文件、中文路径、散列、版本更新、反复切换、外部文件冲突、锁定文件回退，以及模型文件和外部清单互不干扰。
3. 测试在带标记文件的临时目录里跑，只在测试进程里模拟游戏在运行，不会去动真实目录。没有管理包或者不是 Windows 会跳过这些用例，发布前要确认没有跳过的。

```powershell
python -B tools/package_core.py
python -B -m unittest discover -s tests -v
$env:TEST_POWERSHELL = 'pwsh.exe'
python -B -m unittest discover -s tests -p test_manager.py -v
Remove-Item Env:TEST_POWERSHELL
```

管理器先检查目标路径、现有文件归谁、新包内容，然后在同一个游戏目录里暂存。旧文件先挪走，再放新文件。每一步都记了撤销操作，校验失败就反过来挪回去并核对散列。切换时不复制模型。文件被占用、断电和备份的处理见[部署说明](deployment.md)。
