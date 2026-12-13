# 共享材质运行时开发指南

[开发手册](development.md) · [VMT 参数](parameters.md) · [隔离实验与队列反例](../experiments/material-runtime/README.md)

## 适用范围

目标平台为 Windows x64 GMod。此扩展独立于公共着色器 DLL、核心安装器和具体模型。模型作者提供原生材质、增强材质、路径清单和启停请求。运行时只修改已登记的共享 IMaterial 对象，磁盘上的原始 VMT 始终保留。使用相同材质路径的角色、客户端副本、手模、面板和道具都能继承变更。

**路径决定作用域。** 不要登记通用皮肤、地图、图标、HUD 或被其他内容复用的路径。不同 skin 如果需要不同效果，编译模型时应为这些槽分别分配独立材质名。插件显式指定另一个材质、替换模型或做全息渲染时，继续由插件决定最终画面。运行时不抢占覆盖，不负责复制 skin、bodygroup、受伤状态或掉落物颜色。

## 编译和安装扩展

1. 按[开发手册](development.md)设置 Python、MSVC、游戏路径，安装并启用公共着色器。扩展独立使用社区 Win64 SDK 的 VMaterialSystem080。旧版 082 指针与此接口不可互换。
2. 首次编译时按[锁定的 SDK 版本和 sparse-checkout 命令](../experiments/material-runtime/README.md#测试与复现)准备 build/runtime-sdk 与 build/runtime-gmod。无需构建实验模块，也不要安装实验 DLL。
3. 退出游戏，在公共工程根目录执行以下命令。安装器验证已有文件与独立收据，遇到其他来源或被修改的文件时停止。

```powershell
python -B tools/build_material_runtime.py
python -B tools/material_addon.py install
python -B tools/material_addon.py status
```

产物为 `build/material-addon/gmcl_liltoon_runtime_win64.dll`。安装目标为游戏根下的 `garrysmod/lua/bin/gmcl_liltoon_runtime_win64.dll` 、`garrysmod/lua/liltoon/runtime.lua` 和 `garrysmod/addons/liltoon_material_runtime/lua/autorun/client/00_liltoon_runtime.lua`。自动入口与兼容入口来自同一份源码，整个客户端共用一个调度器。收据在 `artifacts/lilsource/material-runtime-v1.json`。退出游戏后用 `python -B tools/material_addon.py uninstall` 独立移除扩展。核心管理器只管理核心，关闭或卸载核心后扩展不得启用增强材质。

## 接入一个新模型

以下示例使用独立文件夹 addon。暂不支持仅存在于 GMA、下载缓存或远端挂载中的 VMT。所有名称使用小写 ASCII。目录名就是包 ID。

```text
garrysmod/addons/example_outfit/
    materials/example_outfit/coat.vmt
    materials/example_outfit/coat.vtf
    materials/example_enhanced/example_outfit/coat.vmt
    lua/autorun/client/example_outfit.lua
    liltoon_v1.txt
```

原生 coat.vmt 可以使用如下内容。模型和 QC 始终引用 example_outfit/coat。

```text
"VertexLitGeneric"
{
    "$model" "1"
    "$basetexture" "example_outfit/coat"
}
```

增强版本保留相同的相对路径，在 materials 下多一层独占前缀。下方给出最小接入示例，完整参数见[材质指南](materials.md)。

```text
"Gmod-lilToon"
{
    "$model" "1"
    "$basetexture" "example_outfit/coat"
    "$maincolor" "[1 1 1 1]"
    "$useshadow" "1"
}
```

在公共工程运行以下命令，按最终交付的字节生成模型自己的清单。修改原材质、增强材质或换行编码后都要重建。

```powershell
python -B tools/material_addon.py manifest --addon "$env:LILSOURCE_GAME/garrysmod/addons/example_outfit" --prefix example_enhanced
```

- 目录 ID 与前缀各 2 至 64 个字符，仅允许小写英文字母、数字和下划线。清单首行为前缀与数量，后续每行是原生相对路径、原 VMT 的 SHA-256、增强 VMT 的 SHA-256，以空格分隔。路径省略 materials/ 和 .vmt，使用正斜线，长度不超过 180，须以包 ID 接斜线或下划线开头。
- 每包 1 至 512 对材质，每个文件不超过 64 KiB。要求单个完整的 KeyValues 根，带 $basetexture。原生端支持 VertexLitGeneric 和 UnlitGeneric。禁止 Patch、#include 和 #base。生成器列出前缀目录下全部 VMT，请将不需要切换的参考材质放在其他目录。
- 只接入信任的本地文件夹，哈希用于发现配对漂移，不验证发行者身份。VTF、VCS 内容、外部代理行为和搜索路径冲突仍需单独检查。清单无法区分其他插件在同一路径、同一 shader 上做的运行时参数修改。

## 客户端接口

将下列代码放入模型自己的客户端 Lua。首个参数只接受包 ID。请勿传入可由网络消息指定的路径或 VMT 正文。

```lua
local id = "example_outfit"
local enabled = CreateClientConVar("example_liltoon", "1", true, false)
local function sync()
    local api = LilToonRuntimeV1
    if not api and file.Exists("liltoon/runtime.lua", "LUA") then
        local ok, result = pcall(include, "liltoon/runtime.lua")
        api = LilToonRuntimeV1 or (ok and result)
    end
    if not istable(api) or not isfunction(api.Request) then return end
    api.Request(id, enabled:GetBool(), function(code, count, ms)
        print(id, code, count, ms)
    end)
end
hook.Add("InitPostEntity", id, sync)
cvars.AddChangeCallback("example_liltoon", sync, id)
hook.Add("OnReloaded", id, sync)
hook.Add("LilToonRuntimeReadyV1", id, function()
    if IsValid(LocalPlayer()) then sync() end
end)
```

优先在进图时查找已经发布的全局接口。若需要兼容旧安装，再尝试显式 include。某些加载器可能不传回脚本返回值，所以要再检查全局接口。不要在文件顶层缓存一次失败的查找。后加载的调度器会发出 LilToonRuntimeReadyV1。每次刷新也应重新查找。

`Request(id, boolean, callback)` 是异步调用。同一帧同一包只保留最后一次请求和回调。一次性 PreRender 先移除自身再提交，正常游戏没有逐帧枚举或每个模型的渲染钩子。计时包含模块调用与准备，不含等到下一帧的时间。关闭请求无需着色器仍然可用。ShutDown 会尝试恢复已启用包，不支持游戏中强制卸载 DLL。

## 实现约束和诊断

[调度器](../runtime/material_runtime/lua/liltoon/runtime.lua) 管理请求时序，[原生模块](../src/material_runtime/module.cpp) 验证并应用材质。先读取两套本地 KeyValues，完成哈希、类型、注册状态、VCS 存在性和路径检查，随后持有目标引用并逐个调用 SetShaderAndParams。每包一次材质锁。某一项被引擎拒绝时尝试回滚已变更项。不能只依赖 Lock 或 ExecuteQueued 保证同帧已提交绘制的结果。不得从 DrawModel 或材质代理内直接进行原生切换。

| 回调状态 | 处理方式 |
| --- | --- |
| enabled | 已启用或重复启用，count 为该包当前条目数 |
| source、reverted | 正常关闭，或复查时丢失 VCS / 材质状态异常后恢复 |
| no-runtime | 模型适配器未找到调度器。检查自动入口 addon 是否启用、兼容入口是否存在。此时尚未调用原生模块 |
| no-module、unsupported、missing-shader、missing-vcs | 核对 Win64 模块、引擎版本、核心和两个 VCS，退出游戏再修复 |
| invalid-id、invalid-manifest、invalid-entry、invalid-count、invalid-vmt | 核对目录、前缀、数量、VMT 类型、文件哈希并重新生成清单 |
| conflict、foreign-material | 检查跨包重复声明、搜索路径、模型真实绑定和 shader 类型 |
| queued-context、rejected | 当前上下文不允许修改，或引擎拒绝了更新。检查日志，避免逐帧重试 |
| unavailable、runtime-error、restore-failed | 不保证全部恢复。停止继续切换，收集日志并重启客户端 |

已启用时再次请求开启仅检查 VCS 是否存在和内存中各材质的 shader 类型。更新 VMT 时先关闭，再重新生成清单并启用。没有文件轮询，必须由调用方在资源变更时请求复查。切换 Shader DLL 或 VCS 版本后重启游戏。

## 验收与性能

1. 在独立临时游戏中验证未装模块、缺核心、清单损坏和开关重复。验证旧实例、新实例、手模、面板、可掉落物、各个 skin 与第三方覆盖。预期用户没有安装增强组件时仍能看到完整的 Source 材质。
2. 在实际材质代理绑定时记录路径和 GetShader，固定相机、姿势与灯光复测两次关闭的截图。若有布料、头发或裙摆动态骨骼，只在测试客户端固定骨骼矩阵。
3. 冷启动加载贴图、初次恢复原贴图、缓存后的切换要分开计时。较大的材质包可能产生秒级停顿。优先在进图时初始化，不在技能、动画或换肤过程中反复切换。运行时会持有整包材质引用直至恢复，测试高分辨率贴图时监测显存与帧时间。
4. 每个内容包维护自己的装配和验证脚本。公共工程不读取具体模型，也不负责安装模型文件。
