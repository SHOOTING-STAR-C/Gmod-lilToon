# Gmod-lilToon 材质开发文档

这本说明随作者包 `Gmod-lilToon-author.zip` 提供，和 `liltoon-vcs.exe`、`packed.schema.json` 放在一起，写给模型和材质作者。不用下载或编译项目源码，就能查参数、组合限制和 VMT 示例。

## 模型怎么接入

把模型目录拖到 `Compile_Gmod_lilToon.cmd`，或双击它选择目录。已有绑定会保留原光照版本。没有绑定时按提示选版本。把 `lilToon_输出` 里的 `materials` 和 `shaders` 合并到发布用的模型插件，保留模型和贴图。详见[一键转换和 ABI 识别](addon-vcs.md)以及[原生回退材质](vmt-fallback.md)。

## 建议的阅读顺序

1. [材质编写指南](materials.md)：VMT 怎么写，贴图、光照、主色、阴影、反射、MatCap、多层效果和采样器限制。
2. [按效果查参数](effects.md)：常见外观分别对应哪些参数，怎么验证。
3. [完整参数索引](parameters.md)：242 个自定义参数的类型、默认值和说明。
4. [双面、透明和遮罩](surface.md)：裁切、半透明、预绘和双面设置。
5. [扩展参数格式](packed.md)：怎么把多个设置塞进一个 VMT 参数。

`docs/` 里还有安装部署、渲染架构、兼容进度和开发参考。VMT 示例在 `src/materials/`，是交给作者工具编译的输入；装好公共核心后，游戏目录 `garrysmod/addons/lilsource_core/materials/lilsource/` 里的那份才是绑定好的可加载示例。

新模型最好先留一套能独立工作的原生 Source 材质，再给装了核心的玩家提供 `Gmod-lilToon` 材质。公共核心只给着色器，模型、VMT 和自定义贴图都由模型作者自己的 addon 发布。
