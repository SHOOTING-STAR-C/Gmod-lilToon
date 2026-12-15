# 新模型怎么接入，以及原生材质回退

## 哪些改动要重新编译

新增材质、改静态参数或者改布局，就用[作者工具](addon-vcs.md)重新编译模型自己的材质包。只是把同路径、同用途的贴图换掉，不用重编。下面例子都是编译前的输入。

## 最小可回退示例

假设 MDL 要用 `models/example/coat`。在同一个模型 addon 里放三个文件，两份材质共用一张贴图。

**`materials/models/example/coat.vmt`**：MDL 直接引用的增强材质。

```vmt
"Gmod-lilToon"
{
    "$model" "1"
    "$basetexture" "models/example/coat_base"
    "$fallbackmaterial" "example_source/coat"
}
```

**`materials/example_source/coat.vmt`**：能单独显示的原生材质。

```vmt
"VertexLitGeneric"
{
    "$model" "1"
    "$basetexture" "models/example/coat_base"
}
```

**`materials/models/example/coat_base.vtf`**：两份材质共用的底图。

VMT 里的路径都相对 `materials/`，不带扩展名。发布时把示例里的目录换成自己独有的前缀。如果模型本来就有原生 VMT，可以直接保留它原来的法线、透明和代理配置，但别让它又指回来形成循环回退。

模型按正常路径用这份材质时，玩家、预览和分身都会跟着引擎的选择走。其他模组主动覆盖了材质、贴图缺失、或者 DLL 加载后崩了，`$fallbackmaterial` 都救不了。

## 怎么确认效果是完整的

确认发布的是编译工具输出的增强 VMT 和配套 VCS。没编译过、缺包或者 ABI 对不上时，客户端会去请求原生回退，不会按增强效果画。
