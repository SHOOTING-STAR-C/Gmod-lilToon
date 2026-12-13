# Gmod-lilToon 材质开发文档

本目录随管理包提供，面向模型和材质作者。无需下载或构建项目源码即可查阅参数、组合限制和 VMT 示例。

## 建议阅读顺序

1. [材质编写指南](docs/materials.md)：从 VMT 入门，了解贴图、光照、主色、阴影、反射、MatCap、多层效果与采样器限制。
2. [按效果查参数](docs/effects.md)：按想实现的外观查找参数和验证方法。
3. [完整参数索引](docs/parameters.md)：查看 242 个自定义参数的类型、默认值和说明。
4. [双面、透明和遮罩](docs/surface.md)：选择裁切、半透明、预绘及双面设置。
5. [扩展参数格式](docs/packed.md)：阅读把多个设置组合到一个 VMT 参数中的格式。

`docs/` 中还附有安装部署说明、渲染架构、兼容性和开发参考。可加载的 VMT 示例位于 `src/materials/`。安装公共核心后，这些示例对应的材质也位于游戏目录 `garrysmod/addons/lilsource_core/materials/lilsource/`。

新模型建议保留可独立工作的 Source 原生材质，再为已安装公共核心的用户提供 `Gmod-lilToon` 材质。公共核心只提供着色器；模型、VMT 和自定义贴图由模型作者自己的 addon 分发。
