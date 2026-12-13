# 方案 C 实验记录

本目录独立验证 Windows x64 GMod 的共享材质切换。实验日期 2026-12-13，本机 PatchVersion 2026.04.29。仅作可行性实验，不进入安装包。没有修改模型工程、正式游戏、公共着色器或安装脚本。

## 结论与范围

同一个 IMaterial 被修改后，持有该路径的旧实例、新实例和标准 DModelPanel 的 Paint 都能看到新状态。换回原材质后，测试模型和面板各自的 PNG 与各自切换前逐字节相同。换到未登记的第二套 skin 会显示它自己的黄色原材质，切回后重新显示绿色。强制覆盖时两个区域都是蓝色，取消覆盖后只恢复左侧绿色。该结果可解释为什么很多第三方模型副本可以共享效果，也说明不能用该办法保证所有全息效果都显示 lilToon。

- 原生入口始终是 VertexLitGeneric，增强参数是单独的 Gmod-lilToon VMT。仅在模块加载、引擎确实注册了目标 shader、VCS 在场、原材质和候选校验通过时，使用 IMaterial::SetShaderAndParams 原地修改唯一的测试路径。没有改写原 VMT。关闭使用缓存的原始 KeyValues 副本重建。
- 只允许 lt_lab/target。蓝色对照、黄色替代 skin 与独立候选各有路径。第三方主动使用其他路径、MaterialOverride 或独立特效时应尊重其选择。**相同路径的所有使用者都会一起变化**，正式实现需要明确登记每个配色的专属路径，不能登记地图、UI 或其他包也在使用的通用路径。
- 仅实验驱动使用短期 PostRender、材质代理计数、截图和手动绘制。模块不扫描实体，不注册逐帧渲染回调，不改模型选择器。预热组仅对临时预热实例使用 SetSubMaterial。外部 mod 的处决、登机、选择器及轮盘投影均没有逐个实测。

## 渲染时机是硬约束

测试先向离屏目标提交一次 DrawModel，再切换材质，最后才读回画面。默认队列模式下，仅用材质锁的 8 轮双向测试中，16 张已提交画面全变成了切换后的颜色。额外调用 GMOD_FlushQueue 或 ExecuteQueued 也未通过。单看 GetShader 或先截屏再切换会漏掉此问题。

最终的 queued 组在提交绘制后先退出离屏目标，推迟到下一帧的一次性 PreRender 回调，再获取材质锁并检查实际上下文，最后读回上帧目标。8 轮共 16 张画面分别与预期的红色或绿色参考图完全一致，队列模式保持不变。常规测试组在读回之后切换，专门的 queued 组才检验延迟提交。原生模块自己不提供调度，调用者必须保证时机。

建议只在内容挂载、用户启停和资源变更时安排一次批量操作。加载阶段先核对资源并预热，渲染阶段的请求合并到下一帧。避免对每个实例加锁或在 DrawModel 中途切换。实际接入时还需验证 PreRender 之前已有其他插件向同一材质提交绘制的情况。

## 隔离实测

| 模式 | 验证项 | 结果 |
| --- | --- | --- |
| default | 默认队列模式，旧实例、新实例、面板、代理、换肤和覆盖 | 通过 |
| warm | 临时实例先绘制一次增强材质并保持到测试结束 | 通过 |
| enabled | 显式单线程对照组 | 通过 |
| queued | 无预先读回的一次性跨帧切换 | 16 张图通过 |
| absent | 不复制着色器 DLL，保留候选 VMT 和客户端模块 | 注册检查拒绝，显示原材质 |
| broken | 候选 VMT 使用错误的 shader | 校验拒绝，显示原材质 |
| nomodule | 只缺客户端二进制模块 | 不触发切换，显示原材质 |
| loss | 已启用后移除临时副本的 PS VCS，模拟收到资源变更通知 | 再次请求启用时自动恢复，关闭请求幂等 |

loss 组由实验驱动发起复查，未实现文件监视器。模块不存在时由原生路径自然接管。以上结果不表示 DLL 能在运行中安全卸载。

### 本机耗时

单位为毫秒。每轮测量一个材质的启用、重复启用和恢复三次调用总耗时，取 64 轮统计值。首次启用单独测量。预热费用含临时材质绘制和图像读回，首次启用费用不含预检，也不含等待下一帧的时间。

| 模式 | 预检 | 预热 | 首次启用 | 首次恢复 | 每轮 P50 | 每轮 P95 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 默认队列 | 1.046 | — | 197.757 | 0.199 | 0.372 | 0.531 |
| 预热后 | 0.954 | 202.163 | 0.317 | 0.204 | 0.358 | 0.540 |
| 单线程 | 1.235 | — | 253.048 | 0.315 | 0.352 | 0.509 |

这只测量主线程调用耗时，不能据此推断帧率、多人场景成本或 GPU 开销。预热将约 0.2 秒的开销移到更早的阶段。旧实验曾在绘制后立即移除预热实例的流程中异常退出一次。改为保留预热实例至测试结束，后续三次预热测试都通过，尚未确认异常退出根因。

## 测试与复现

需要 Python 3.11+、MSVC x64、Steam、已构建的公共 payload 和本地 GMod。按主工程说明设置 VSDEVCMD 和 LILSOURCE_GAME。测试程序复用 tools.check_engine.prepare，创建临时游戏，调用 studiomdl 构造两块色板和两套 skin，不读取模型项目。使用 -insecure、-noaddons、-noworkshop、单人 gm_flatgrass。结束时只停止自己启动的临时客户端，未覆盖正常退出和引擎卸载流程。

在公共工程根目录执行。两个社区 SDK 只放在被忽略的 build 下。此实验使用 VMaterialSystem080，不可将 Valve 的 082 指针当成 080 使用。

```powershell
git clone --filter=blob:none --sparse --branch x86-64-branch https://github.com/danielga/sourcesdk-minimal.git build/runtime-sdk
git -C build/runtime-sdk sparse-checkout set public common tier1 thirdparty/telemetry/include lib/public/x64
git -C build/runtime-sdk checkout 99cafecf352ef5e6af6b1dade2566a8680039152
git clone --filter=blob:none --sparse https://github.com/danielga/garrysmod_common.git build/runtime-gmod
git -C build/runtime-gmod sparse-checkout set include
git -C build/runtime-gmod checkout d5d79f138fbef953aba8bc9c09edde65b6541af3
python -B experiments/material-runtime/compile_lab.py
python -B experiments/material-runtime/run.py
python -B experiments/material-runtime/verify.py
```

运行前退出 GMod。run.py 可在命令尾指定模式。verify.py 只复核 build/material-runtime/<模式>/lt_result.txt、PNG、材质身份、代理计数和对照色。原生模块有离线标记检查，仅使用固定路径。运行中缺文件的用例只移除临时副本里的像素着色器文件。

## 发布前还需要验证

1. 将路径和增强 VMT 作为内容包数据声明，模型保留可独立工作的原生 VMT。公共模块管理注册冲突、版本、启停和回退。禁止任意 Lua 传入材质路径或 KeyValues。
2. 验证挂载的 GMA、Patch、include、代理参数、法线和透明渲染队列。当前仅读取两个小于 4096 字节的本地完整 VMT，保留自定义计数代理，未保存其他插件运行中改过的参数。仅比对路径和 shader 名不能识别同类型的外部修改。
3. 批次内预检并绑定白名单，失败时回滚整个批次。增加资源版本和完整性检查。目前仅检查注册、VCS 是否存在和候选 shader 类型，未检测文件内容损坏。着色器注册结果只查一次，超过 1024 项时保守拒绝。
4. 评估多材质和多实例时的 CPU/GPU、帧时间、内存、换图与材质重载。模块关闭前应在引擎可用时主动恢复，当前实验只在显式关闭或资源复查时恢复。没有验证模块热卸载、崩溃恢复、多人服、其他游戏版本及平台。

