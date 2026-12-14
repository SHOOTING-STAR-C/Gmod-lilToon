# 新模型接入与原生材质回退

**先用现有公共包验证。新增模型不自动触发编译。** 模型作者只需发布自己的模型、VMT 和 VTF。若现有包无法完整呈现某组参数，核心维护者可以把多个模型的材质一起纳入下一次构建。玩家安装一个兼容的公共包即可。

## 哪些改动需要重新编译

| 改动 | 对公共着色器的影响 |
|---|---|
| 新增模型、皮肤、手模、掉落物，沿用已支持的材质组合 | 直接复用。无需登记模型名或增加绘制钩子 |
| 只换底图或其他贴图，保持贴图类型、绑定槽、开关和参数不变 | 通常只需更新模型包。核对贴图路径和透明通道 |
| 调整颜色、光照、遮罩数值，或用代理动态改值 | 若仍匹配已有方案，无需重编。同一参数在不同程序中可能占用不同的常量行 |
| 新增贴图层、开启不同效果，或修改了编译时固定的值 | 先检查实际绘制。若所有现有方案都不匹配，需改用已支持的组合，或把相关 VMT 纳入公共构建 |
| 功能尚未实现，或提示找不到采样器布局 | 单独增加构建输入无法解决。需调整效果组合或扩展着色器代码 |

模型网格与 QC 的编译属于模型工程，和本表讨论的公共 DLL、VCS 构建相互独立。

## 最小可回退示例

假设 MDL 使用 `models/example/coat`。把以下三个文件放入同一个模型 addon。两个材质共用一张贴图。

**`materials/models/example/coat.vmt`** 是 MDL 直接引用的增强材质。

```vmt
"Gmod-lilToon"
{
    "$model" "1"
    "$basetexture" "models/example/coat_base"
    "$fallbackmaterial" "example_source/coat"
}
```

**`materials/example_source/coat.vmt`** 保留能独立显示的原生材质。

```vmt
"VertexLitGeneric"
{
    "$model" "1"
    "$basetexture" "models/example/coat_base"
}
```

**`materials/models/example/coat_base.vtf`** 是两份材质引用的底图。VMT 内路径相对 `materials/`，省略扩展名。发布时将示例目录换成自己的唯一前缀。已有原生 VMT 可以原样保留其法线、透明度和代理配置，避免循环回退。

模型正常使用同一材质路径时，玩家、预览和分身都会沿用引擎选择。其他模组主动覆盖材质、缺少贴图或 DLL 加载后崩溃，均无法靠 `$fallbackmaterial` 修复。

## 如何判断效果是否完整

| 观察结果 | 含义与处理 |
|---|---|
| 停用或卸载核心后，重启游戏显示原生材质 | 引擎按 `$fallbackmaterial` 找到了备用 VMT |
| `lil_status` 识别公共示例，模型材质的 `GetShader()` 为 `Gmod-lilToon` | 核心和材质入口可用，还需观察各个效果 |
| 控制台出现 `PS32 profile missing for …, using basic lighting.` | 已加载的着色器退到基础光照。此时仍可能返回 `Gmod-lilToon`，不会因此切到备用 VMT |
| 出现 `no matching style sampler layout` 或 `no layer sampler layout` | 当前贴图组合没有对应布局。先减少冲突的贴图或调整组合 |

首次排查时在同一张地图逐一显示相关皮肤、手模、掉落物和预览，固定光源并转动视角，比较反射、MatCap、闪粉和描边。缺失提示按线程只打印一次，编号是逻辑程序号，不能用警告条数统计受影响的材质。即使没有提示，也应检查画面。

## 公共包维护者如何合并模型

当前 GMod Win64 DX95 客户端报告 32 行像素常量。环境光占 c0–5，实时参数用 c6–11 和 c13–28，保留 c12、c29–31。构建器将其余固定值写入像素程序，并把匹配表编入 DLL。绘制时按逻辑程序号和固定行的值逐字节匹配，不检查模型名。这样可复用同一套代码，也使某些材质依赖构建时纳入的参数组合。

在已配置 SDK 的公共工程根目录执行以下命令。路径替换为模型发布用的材质目录。使用独立输出和同一套环境变量，避免把默认产物误打进包。

```powershell
$env:LILSOURCE_PAYLOAD = Join-Path $PWD 'build/combined/payload'
python -B build.py --materials "D:\addons\model_a\materials" --materials "D:\addons\model_b\materials"
python -B tools/check_runtime.py
python -B tools/check_budget.py
python -B -m unittest discover -s tests -p test_ps32.py
python -B tools/package_core.py
```

- **每次列出所有需要保留的材质目录。** 构建器不会继承上次的输入，也不会扫描已安装的全部 addon。只传模型 B 可能使模型 A 的部分效果降级。保留合并构建时的目录清单、VMT 版本与完整管理包。
- 构建器递归查找 `*.vmt`，只选去掉前导空白后以 `"Gmod-lilToon"` 开始的文件。使用双引号键值，将 Patch、条件和代理需要的静态值预先写明。核对日志中的 `authored VMTs`，其中包含公共示例。动态变化仍需实测。
- 省略 `--materials` 会使用内置示例和基础组合。默认发布流程也走这条路径。更新前先确认新包覆盖需要的组合，版本号或程序数量无法证明某份 VMT 已匹配。
- 命令会在 `build/dist/` 生成新发布包。保留旧包用于回滚，完整部署同批 DLL、两份 VCS 和公共示例。只替换 DLL、叠加两个模型各自的核心包或单独重新打包旧文件，都无法合并参数组合。

源码中的 `tools.lib.vmt_fallback.fallback_pair` 可批量生成材质对。离线测试验证常量和程序映射，游戏内的最终呈现仍取决于实际加载的材质和光照。
