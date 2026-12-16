# Gmod-lilToon 公共着色器

公共光照参数适用于任何使用 Gmod-lilToon 的材质。`$lowlightlift` 默认 0.65，设为 0 可关闭 Source 暗光补偿。`$monochromelighting` 和 `$asunlit` 默认 0，分别控制光照去色和向无光照颜色的混合。`$reflectioncuberange` 默认 0，适用于普通线性立方体贴图。配套导出器会为 HDR 反射图生成一对线性 VTF，请同时保留 `$reflectioncubetex`、`$reflectioncubehigh` 和对应的范围值。

本机 Windows x64 GMod 使用公共的 `bin/win64/game_shader_dx9.dll` 和 `garrysmod/shaders/fxc/lilsrc_*.vcs`。本插件提供通用示例与状态命令。模型作者用作者工具把自己的材质编译成 VCS 包，生成的 VMT 在 `"Gmod-lilToon"` 下带 `$lowlightlift` 绑定串，再把增强 VMT、VCS、贴图和原生回退 VMT 放进模型 addon；玩家只装公共核心，参考 `materials/lilsource/demo.vmt`。普通 Source RGB 法线保持默认设置。只有按 Gmod-lilToon 的 Unity BC 方式导出的整套贴图才用 `$unitybc 1`。

完整重启游戏，进入本地地图，控制台输入 `lil_status` 查看公共材质识别情况。仅复制这个插件无法安装原生着色器。着色器依赖客户端本机的 DLL 与配套 VCS。卸载模型示例不影响其他使用 Gmod-lilToon 的模型。

输入 `lil_diagnose lilsource/coverage_demo` 可检查指定材质。参数为相对材质名，省略 materials/ 和 .vmt。最近一次结果写入 `garrysmod/data/liltoon_diagnose.txt`。闪退后请保留游戏根目录 `liltoon_logs/` 中的记录，若已重启一次请取带 previous- 前缀的日志。

## 多层与描边

`lilsource/joint_demo` 演示第一层 MatCap、第二法线、调色、分层遮罩、发光和阴影强度图共同生效。`lilsource/multi_demo` 在此基础上演示四张样式图和 v2 扩展参数。启用闪粉或透明遮罩会各减少一个可借用槽位，超过预算时保留基础图层并报告样式回退。普通描边继续写数字偏移，扩展描边可参考这份示例中的 `$outlinezbias` 整串设置。更换文件时请完全退出游戏，将 DLL、两份 VCS 与示例一同更新。

`lilsource/coverage_demo` 演示双面图集、背面染色、遮罩与 4×4 抖动。配套 VMT 可以直接查看写法。`lilsource/prepass_demo` 使用透明预绘，会多一次绘制。两者均需本包配套的原生 DLL 和着色器文件。旧材质的参数写法不变，模型作者用配套作者工具重新编译出模型 VCS 即可。

进入本地地图，在控制台输入 `lil_p1_preview`，可并排查看抖动裁切和透明预绘。下方滑杆同步旋转两个示例。窗口只绘制客户端预览，关闭后释放示例，不修改玩家、掉落物或地图。
