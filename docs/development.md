# 开发手册

[首页](../README.md) · [渲染架构](architecture.md) · [材质指南](materials.md) · [部署](deployment.md)

## 新模型如何复用核心

先查[新模型接入、原生 VMT 回退和多模型构建](vmt-fallback.md)。公共源码无模型依赖。运行时只有一套 DLL 和 VCS，可以覆盖多个模型。发行版能否完整表现某个材质，要看该程序的固定常量是否匹配。

默认 `python -B build.py` 和当前发布工作流只使用内置示例与基础组合。重复传入 `--materials` 才会额外采集指定目录，所有输入都需在同一次构建中列出。发布前记录各目录、VMT 版本、输出摘要和实测范围。安装器只替换整套核心，没有追加材质组合的功能。

## 搭建环境

使用 Windows x64、Python 3.11 或更新版本、MSVC x64 C++ 工具、Windows SDK、Valve Source SDK 源码和 GMod。示例纹理生成需要 Pillow。可选输入只需导出的 VMT。公共构建无需 MDL、Unity 或 Blender 工程。

```powershell
python -m venv .venv
. ./.venv/Scripts/Activate.ps1
python -m pip install -r requirements.txt
```

在当前 PowerShell 会话设置本机路径。示例中游戏位于本项目上三级，SDK 和 MSVC 路径可以指向任意等效安装。只在指定文件存在时才使用这些值。

```powershell
$env:LILSOURCE_GAME = (Resolve-Path '../../..').Path
$env:LILSOURCE_SDK = 'C:/Path/To/ValveSourceSDK/src'
$env:VSDEVCMD = 'C:/Path/To/VisualStudio/Common7/Tools/VsDevCmd.bat'
```

[paths.py](../tools/lib/paths.py) 负责定位项目目录。请将两个示例路径替换为本机 Valve Source SDK 和 `VsDevCmd.bat` 的实际位置；这两项不再默认绑定某台开发机的目录。未设置游戏路径时从工程的上级目录寻找 `bin/win64/gmod.exe`。命令行可用 `--game`、`--sdk` 和 `--vsdevcmd` 覆盖。SDK 根应包含 `public/`、`mathlib/`、`tier1/` 和 `lib/public/x64/shaderlib.lib`。

## 构建与检查

```powershell
$env:LILSOURCE_PAYLOAD = Join-Path $PWD 'build/verify/payload'
python -B build.py
python -B tools/check_runtime.py
python -B tools/check_budget.py
python -B -m unittest discover -s tests -v
```

[build.py](../build.py) 调用游戏自带的 `d3dcompiler_47.dll` 编译 HLSL，生成 12 份顶点程序与 926 种逻辑像素程序。PS32 链接后，像素 VCS 可能有额外的参数变体。再编译 SDK 支持代码，链接原生 DLL，生成通用示例材质需要的八张纹理。默认输出 `payload/`，可用环境变量 `LILSOURCE_PAYLOAD` 或 `--out` 指定其他位置。中间文件留在 `build/`，程序缓存位于 `build/program_cache/`。

[原生检查](../tools/check_runtime.py) 在独立 Python 进程中加载 DLL，核对接口、参数总数、全部名称及顺序、自定义参数类型和默认值、程序数量和 SM3 标记。默认产生 `build/library_check.json`，临时目录产生 `build/staging_check.json`。使用 `--installed` 时检查实际游戏目录并写入 `build/installed_check.json`。该命令不启动游戏，也无法确认地图内最终成像。

构建日志的 `authored VMTs` 包含内置示例，`logical programs` 表示逻辑组合数。`build/ps32_plans.inc` 参与 DLL 编译，必须与对应的像素 VCS 配套。`tests/test_ps32.py` 核对寄存器、固定值和指令映射。多个构建共用 `build/`，请在下次构建前完成本批测试与打包。`--out` 仅改变构建输出，使用独立目录时需同步指定检查和打包的 `LILSOURCE_PAYLOAD`。示例使用当前 PowerShell 会话的环境变量，另开会话即可恢复默认路径。

## 验证参数容量

实测 Windows x64 GMod 的原生注册、材质解析、Lua 查找有不同限制。正式构建和打包前的[接口检查](../tools/lib/registration.py) 要求总数不超过 **255**，含 13 个继承项、242 个自定义项。[兼容测试](../tests/test_capacity.py) 固定旧名称、类型和顺序。

| 总数 | 实测结果 |
|---:|---|
| 255 | 两份测试 VMT 的原生取值、Lua 查询和颜色输出一致。每份 `GetKeyValues()` 枚举到 221 项，不要求所有未赋值参数均列出 |
| 256 | 原生动态绘制能读取索引 255，输出预期颜色。但 `GetKeyValues()` 两次都为空，`GetFloat` 连旧项也读不到 |
| 257、1024 | 解析 VMT 时引擎报告 `ParseMaterialVars got more than 256 variables!`，该进程无法继续加载材质 |
| 1024，仅 SDK | `ShaderDLL004` 能枚举到索引 1023。此结果仅验证接口 |

```powershell
python -B -m tools.probe_capacity --total 1024
python -B -m tools.check_engine --total 255
python -B -m tools.check_engine --total 256 --surface
python -B -m tools.check_engine --release
```

第一条只做离线检查。其余命令运行[隔离客户端](../tools/check_engine.py)，需要 Steam 已登录、游戏已退出、系统临时目录有约 10 GB 空间。脚本复制必要的游戏资源到临时目录，禁用创意工坊、插件和联网对战，打开 `gm_flatgrass` 单人地图，测试后结束该副本。不要把测试 DLL 安装到正常游戏。`--total 257` 为预期触发引擎错误的负对照，仅用于隔离测试。

[客户端脚本](../tests/engine_capacity.lua) 先用两份 VMT 分别检查标量与打包写法，再通过原生动态路径把参数写入 c64。默认使用只输出 c64 的测试 PS，分别检查红、蓝两组颜色，报告保存在 `build/engine-check/constants/`。`--surface` 使用发行 PS，报告位于 `build/engine-check/surface/`。前两种模式均使用测试版原生 DLL。`--release` 直接复制当前产物的 DLL 和两份 VCS，原样加载多层示例并检查纹理、参数、颜色和回退日志。该模式在 `build/engine-check/release/` 保存三张 128 × 128 读回图和 JSON。测试结束由脚本关闭自己的子进程，结果以检查项为准。此测试未覆盖目标模型、全地图灯光或帧耗时。

## 离屏渲染回归

在项目根目录运行 `python -B -m tools.check_surface --payload build/verify/payload`。验证默认产物时省略 `--payload`。需要本机 Direct3D 9 HAL、Windows SDK 和 MSVC，无需启动游戏或安装模型。

[检查工具](../tools/check_surface.py) 使用所选目录的顶点 VCS 和本次构建的逻辑像素程序 `build/reference_ps30.vcs`，交给 [DX9 测试](../tests/render_surface.cpp) 创建全部程序，再用 VS 4 和 PS 96、97 和六种多层布局的基础组合绘制合成三角形。读取线性 RGBA8 目标，每通道允许 2 级误差。检查调制、色相、饱和度、明度、伽马、渐变解码、旋转、滚动、遮罩、双法线、压缩解码、受光分阶段混合、贴花、MSDF 和双发光。另测原生分组、闪烁、负速度滚动和贴花边界。测试直接提供常量和采样数据，未覆盖游戏中的材质解析、原生绘制状态、地图光源和帧耗时。

### 采样器和画面回归

```powershell
python -B tools/check_budget.py --payload build/verify/payload
python -B -m tools.check_surface --payload build/verify/payload --preview
```

[静态检查](../tools/check_budget.py) 反汇编实际 VCS 中每个 PS，在 `build/ps_budget.json` 记录采样器、字节数和指令槽估计，核对新增布局与编译输出。布局维护在 [style_profiles.inc](../src/native/style_profiles.inc)，由 Python 和原生 C++ 共用。新增一行后需要重新构建 DLL 和 VCS，更新数量测试，并确认原先布局不会提前匹配。各组可以在不同变体中复用同一个槽。需要借用 s9 时直接指定 9，编译器会省略该行的闪粉开启变体，原生查表也会排除冲突。改变此表的程序总数会移动后面的紧凑变体起点。

[紧凑表](../src/native/compact_profiles.inc) 依次声明 MatCap 数量、反射开关和细节位集。细节位 0 表示调色，位 1 表示第二法线。`NONE`、`PAIRS`、`ALL` 分别允许零个、任意两个、四个独立混合遮罩。省略的遮罩按白色处理。每个布局按闪粉开关生成两份 PS。用 `build/ps_budget.json` 的 `bindings` 查看每个扩展程序实际核对过的槽位。

[选择器回归](../tests/allocator_checks.h) 遍历 49,152 组样式输入，对照逐行匹配结果。再按预留规则核对 384 种多层组合，并逐项比对 C++ 绑定与 HLSL 编译宏。[像素测试](../tests/compact_pixels.inc) 逐个验证四个遮罩的黑白响应、调色和第二法线强度。

离屏检查还为新增表面程序逐个绘制，验证三段阴影及遮罩、两束高光与流向、贴图满载、发光叠加、外壳方向、透明裁切和近距离修正。可选 `--preview` 调用[球面场景](../tests/style_preview.inc)，将同一几何和灯光下逐项开启效果的渲染结果保存到 `build/surface_test/style.png`。测试使用合成常量和纹理，未通过引擎的 VMT 加载流程。

## 增加一个参数

[初始化表](../src/native/material_defaults.inc) 复用同一套 `SHADER_PARAM` 声明，在首次初始化时解析数字和向量。GMod 不会自动把 SDK 提示中的默认值写入未赋值变量。仅给 `IsDefined()` 为假的数值参数写入默认值，保留显式的零、材质代理与可选纹理的缺省状态。

1. 已用满安全容量。新增数值优先复用已有语义或用版本化的组合字段，参考[打包器](../tools/pack_outline.py)和[原生解析器](../src/native/outline_options.h)。不能通过增加 `SHADER_PARAM` 绕开限制。新增贴图还需要独立核对纹理槽和纹理对象的加载。
2. 在 [lil_model.cpp](../src/native/lil_model.cpp) 的初始化阶段加载纹理，声明采样器状态和颜色空间。动态阶段设置常量和纹理绑定。缺少可选贴图时定义明确的回退逻辑。
3. 在 [像素程序](../src/shaders/surface_ps30.hlsl) 或 [顶点程序](../src/shaders/model_vs30.hlsl) 中读取相同位置的寄存器。先核对[分配表](architecture.md)中的保留区域。
4. 新增编译分支时同步调整 C++ 程序选择、[编译组合](../tools/lib/contract.py) 和 [接口测试](../tests/test_project.py)。避免为连续数值参数创建静态变体。
5. 在 [文档分类](../tools/lib/catalog.py) 中检查参数前缀，运行下方命令。下游模型导出器按需扩展映射，公共工程中不写模型名称和材质槽。

```powershell
python -B tools/parameter_docs.py
python -B tools/parameter_docs.py --check
python -B -m unittest discover -s tests -v
```

## 源码规范与回归

Python 采用 [Ruff 配置](../pyproject.toml)，C++ 采用 [clang-format 配置](../.clang-format)。两种格式化工具均为开发辅助依赖。

```powershell
ruff check .
ruff format --check .
clang-format --dry-run --Werror src/native/lil_model.cpp src/native/registry.cpp
```

变更后重新编译并验证。重新链接可能只改变 DLL 的 PE 时间戳，因此安装时使用同一批产物。实机验证应覆盖基础 VMT、普通与拆分 HDR、透明预绘、动态灯光、旋转相机和暗处表现。模型专用的截图、导入资源和 Lua 模拟测试保存在对应模型工程。

## 增加扩展参数和采样语义

1. 先查看[扩展协议](packed.md)。向 [packed_fields.inc](../src/native/packed_fields.inc) 追加字段，并在 [packed_inputs.inc](../src/native/packed_inputs.inc) 或描边通道接入计算。原生和 Python 读取同一份名称、分量类型和默认值。字段声明本身不产生渲染效果。旧标签保留语义，破坏性变更另开版本。
2. 新增样式贴图时同步更新 [style_inputs.inc](../src/native/style_inputs.inc) 的启用条件、纹理初始化、颜色空间、[布局选择器](../src/native/style_layout.h)的位宽、[联合分配](../src/native/compact_layout.h)的需求表及 HLSL 常量。更改可借用槽位时同时更新空槽表、[分支采样](../src/shaders/style_routes.hlsl)和 Python 预算检查。固定表优先，避免为每个掩码组合生成独立程序。
3. 执行 `python -B -m unittest discover -s tests`，重新构建后执行 `python -B tools/check_runtime.py`、`python -B tools/check_budget.py` 和 `python -B -m tools.check_surface --preview`。DX9 工具同时执行[参数上传](../tests/field_checks.h)、[分配穷举](../tests/multi_checks.h)和[多图像素检查](../tests/multi_pixels.inc)。穷举把 46 个布局、15 个非空图层掩码、4 种闪粉与透明组合、512 个样式掩码独立组合，共 1,413,120 项，包含超出预算的输入。它检查空槽分配器，部分输入不会由真实材质产生。
4. 热重载测试需要在游戏内另做。检查从普通数值切换到 v2、同一变量改写、光照参数代理和显式重新加载材质。更改需要采样的贴图集合必须重建材质状态。离屏测试使用合成图元和模拟变量，不包含 GMod VMT 加载或帧耗时。

## P1 表面回归

[双面与裁切测试](../tests/pass_pixels.inc)直接调用原生常量上传函数。另有[双 MatCap](../tests/cap_pixels.inc)和[绘制状态记录](../tests/pass_state.h)。`tools.check_surface` 先运行旧程序，再运行新增程序，检查透明预绘对镂空的保留、反面剔除和颜色、4×4 覆盖率、独立遮罩与描边。状态记录检查 SDK 调用意图，需在 GMod 另测驱动行为、MSAA 和排序。

[预算检查](../tools/check_budget.py)使用反汇编逐一比较新增变体和对应旧程序。增加采样器、改变槽号或额外产生纹理读取指令均视为失败。不要按固定 415 偏移扩展程序表，使用 `P1_OFFSET` 和 `Compact::CoverageOffset`。

## 跨材质渲染检查

引擎保留的亮度、雾效等常量跨材质使用。c32–147 是逻辑地址。禁止通过引擎写入 c32 及以上位置，也不要覆盖 c12 和 c29–31。物理分配见[常量分配](vmt-fallback.md)。每次修改常量布局后，先重新构建，再运行以下检查。

    python -B tools/check_budget.py
    python -B -m tools.check_surface
    python -B -m tools.check_engine --release

预算检查解析发布字节码的外部常量读取和采样器。最后一项使用临时离线客户端，检查绘制模型前后同一 VGUI 色块的 RGB，并在每次撤销材质覆盖后重新绘制原生模型。检查结果见 build/engine-check/release/255.json 的 vgui_before_after 和 stock。测试色块仅出现在临时客户端。

## 管理器与发布包回归

[管理器](../manager/manage.ps1)只用 Windows PowerShell 5.1 可用的语法和系统类库。六个 CMD 共用一个入口。中文脚本采用 UTF-8 BOM，CMD 只写 ASCII，参数用英文动作名，避免在不同系统代码页下解析失败。

1. 修改核心文件集合时，同步维护 [打包工具](../tools/package_core.py) 的运行清单和管理器的独立路径白名单。路径集合变更还需要显式迁移旧版清单。
2. 运行打包后再测。管理器测试解压真实管理包，核对入口文件、中文路径、散列、版本更新、重复切换、外部文件冲突、锁定文件回退和模型文件与外部清单隔离。
3. 测试使用带有标记文件的临时目录。仅测试进程模拟游戏运行状态，不在真实目录切换文件。无管理包或非 Windows 平台会跳过这些用例，发布前确认没有跳过。

```powershell
python -B tools/package_core.py
python -B -m unittest discover -s tests -v
$env:TEST_POWERSHELL = 'pwsh.exe'
python -B -m unittest discover -s tests -p test_manager.py -v
Remove-Item Env:TEST_POWERSHELL
```

管理器先检查目标路径、现有文件归属和新包内容，再在同一游戏目录下暂存。旧文件移出后才放入新文件。每步记录逆向操作，校验失败会反向移动并核对散列。切换时不拷贝模型。文件锁、断电及备份说明见[部署手册](deployment.md)。
