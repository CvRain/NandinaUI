# 模块依赖规则

NandinaUI 按模块组织，模块之间的方向决定了改动会扩散到哪里。只要依赖始终单向向下，底层修改就不会牵动上层，上层可以单独替换或测试，也不会出现互相等待的循环。本文记录当前生效的 11 模块单向无环依赖约束、机械门禁，以及历史偏离的收口记录。

## 分层与职责

框架自底向上分为五层，共 11 个模块：

| 层 | 模块 | 职责 |
| --- | --- | --- |
| 基础层 | `foundation` | 几何、纯布局约束、颜色、色彩空间、变换、纯值 motion、UTF-8、JSON、日志 |
| | `reactive` | 信号图与依赖追踪，纯逻辑，不接触渲染与场景 |
| | `resource` | 资源清单、多后端与运行时管理 |
| 主题层 | `theme` | 设计令牌、内置主题、样式文档 |
| 呈现层 | `render` | 渲染设备、绘制上下文、纹理缓存与裁剪栈 |
| | `text` | 文本布局协议、字体加载、整形、字形图集与文本绘制 |
| | `scene` | 场景树、节点、控件、锚定布局内核、画布层、动画宿主与帧调度 |
| | `semantics` | 无障碍语义树 |
| 控件与扩展层 | `widget` | 布局原语、primitives 与组件库 |
| | `physics2d` | 可选的 Box2D 场景物理桥（默认关闭；桥接 `scene::NanNode2D`） |
| 应用层 | `app` | 窗口、Router / Page、异步作用域与入口 |

依赖只允许沿这张表**向下**（且同层之间禁止形成环，完整有向无环图由 `tools/check_headers.py` 在全部 `.hpp`/`.cpp` 上机械校验）：上层可以使用下层的类型，下层不得反向引用上层。

> 原 `animation` 层的值实现已下移到 `foundation/motion/`，调度已下移到 `scene/`；
> 旧命名空间和转发头现已退出。声明式规格由 `foundation/motion/spec.hpp` 定义，
> `motion::TweenSpec`、`tween()`、`spring()` 与缓动常量只保留一个公开归属。
> 迁移与验证边界见[项目进度与下一步](project_status.md)。

## 约束

1. **禁止向上依赖**：底层模块不得引用高层模块的类型。例如 `scene` 不应引用 `widget`，`theme` 不应引用 `widget` / `app`。
2. **禁止循环依赖**：若 A 依赖 B，则 B 及其所有子依赖都不得反过来依赖 A。
3. **`foundation` 没有上游依赖**，只提供与框架无关的基础类型。
4. **`reactive` 保持纯逻辑**：它不依赖 `render` / `scene` / `widget`，因此可以完全脱离窗口做单元测试。
5. **第三方库只出现在实现单元**：SDL3、SQLite、toml++、spdlog 等只被 `.cpp` 或它们自己的包装头引用，不进入面向上层的接口头文件。`foundation/json.hpp` 是 nlohmann/json 的包装，属于有意暴露的接口。
6. **每层可单测**：纯逻辑层应有不依赖窗口的 Catch2 测试；新增公共 API 时同步补测试。

违反上述方向的提交按项目约定视为**技术债**，需要在进入下一个里程碑前收口。如果因为阶段安排暂时保留，必须在文档或提交里写清原因与收口方向，不能默认接受。

## 当前偏离（已于 2026-11-27 全部清零）

当前仓库 11 个模块在 `.hpp` 与 `.cpp` 两个层面上均已实现 **0 条向上或环形依赖**，并由 `tools/check_headers.py`（`ALLOWED_MODULE_DEPS` 与 `ALLOWED_PUBLIC_THIRD_PARTY_INCLUDES`）机械守门。历史两条偏离的收口记录保留如下：

| 历史偏离 | 原位置 | 收口方式（2026-11-27） |
| --- | --- | --- |
| `theme` 引用 `text` | `theme/style_document.hpp` 的 `text::FontFaceSpec` 与 `FontFamilyRegistry` 应用接口 | 纯声明值 `FontFaceDeclaration` / `FontFamilyDeclaration` 下沉至 `theme/font_request.hpp`（仅依赖 `resource`），`StyleDocument::apply(ThemeManager&)` 只提交主题状态；字体族注册移至 `text::apply_font_declarations(FontFamilyRegistry&, std::span<const theme::FontFamilyDeclaration>)`（合法向下 `text → theme`），由 `NanApplication::apply_styles` 组合调用。 |
| `physics2d` 引用 `scene` 及公开头暴露 `<box2d/box2d.h>` | `physics2d/physics_world2d.hpp` | `PhysicsWorld2D` 本质是 `scene::NanNode2D` 的可选场景物理桥（无任何下层模块反向依赖 `physics2d`），归位至 `scene` 之上的控件与扩展层（仅允许依赖 `foundation` 与 `scene`）；同时将 `<box2d/box2d.h>` 彻底隔离进 `physics_world2d.cpp`，公开/实验头不再泄漏 Box2D C 头。 |

修改这些位置时，如果需要新增一条向上依赖，正确做法通常是**把被引用的类型下移**，而不是让下层头文件命名上层类型；`docs/engineering/component_contract.md` 第 8 节对类型识别访问器也给出了同一条规则。

## 文本管线迁移的前置：纯布局约束

在移动 TextPipeline 协议之前，先将与节点无关的四个布局边界值抽到
`foundation::NanLayoutConstraints`（`foundation/layout_constraints.hpp`）。
迁移期 `scene/control.hpp` 曾保留 `scene::LayoutConstraints` 别名；当前已决定退出，公开签名
与调用方统一使用 foundation 拼写。`TextLayoutInput::constraints` 直接使用 foundation
类型，因此 `widget/primitives/text_layout.hpp` 不再仅为约束值包含整个 Control。

本步骤只迁移 `loose()`、`tight()`、`constrain()` 和 `deflated()`，保留四个字段的顺序、
默认值与现有数值行为。有限/无限上界、反向上下界、非有限上界的既有处理，以及四向
inset 缩减后下限归零，均用具体数值回归覆盖；不增加约束校验或节点职责。
新 foundation 头只依赖 foundation 几何值和标准库，以独立 include 的测试单元守住边界。

该迁移保持源码类型别名兼容，但具名类型的命名空间变化会改变相关 C++ 符号，例如
`NanControl::measure_layout` 的参数类型。因此库和调用方都需要重新编译；本步骤不提供
旧已编译二进制的 ABI 兼容保证。

这是纯约束类型的前置收口。在该步骤完成时，`text -> widget::primitives` 与
`scene -> widget::primitives` 两条 TextPipeline 依赖尚待协议迁移；删除一个 Control
include 本身不足以完成收口。后续协议迁移见下一节。主题字体描述与 physics2d 分层
不属于纯约束步骤。

本步骤已完成（2026-10-05）。`Text` 原语显式包含自己的 Control 基类定义，不再依靠
文本布局值头的传递 include。验证使用既有 Clang 21.1.8 / GNU libstdc++ 14 头文件环境：

| 验证 | 结果 |
| --- | --- |
| 普通、ASan/UBSan、no-RTTI 完整构建（含 showcase） | 三套通过 |
| 三套构建的 unit suite | 各 73/73 通过 |
| 新约束值与源码兼容测试 | 每套 12 个用例、92 项断言通过 |
| SDK 来源核验 | 13,812 个导出输入原始哈希、HEAD、12 项递归 submodule 状态一致 |
| 三格式 SDK 导出 | 新 `.hpp` / `.cpp` 均存在，档案内文件哈希与源码一致 |
| 导出后的纯值消费者 | 仅使用 ZIP 中的约束与 geometry 文件编译、运行通过 |

SDK 检查为单次打包与纯 foundation 消费者，不等同于重跑全部 SDK 可复现性 fixture。
窗口测试关闭、clipboard 的一个内部用例跳过、ASan leak 检测关闭及未运行远程 CI 的
限制与上一轮验证相同。随后只更新此验证记录，执行代码保持冻结时的内容。

## 文本布局协议收口

以纯约束提交 `d7acce93a002e8933a270242baf29d11756febc7` 为基线，文本值、caret 查询、
`ITextLayoutBackend`、`ITextLayoutRenderer`、`TextPipeline` 与 deterministic backend
已迁入 `text/text_layout*`。text 适配器、scene node/tree 与 NanWindow 使用 canonical
text 类型；迁移期 `widget/primitives/text_layout*.hpp` 曾重导出相同类型与函数，
现已退出。Meson 只编译新实现一次，原两份 widget `.cpp` 已删除。

因此上述两条 TextPipeline 上行引用已消除。设计、旧头的源码兼容边界、具名类型
迁移后的 ABI 重编译要求与验证记录见 [文本布局协议](text_pipeline.md)。
`theme -> text` 的字体描述债务与 physics2d 分层债务继续保留；既有 `TextAlign` 对
theme 枚举的引用也未改变。本步骤不宣称整个依赖图无环。

## 轻量字体请求拆分

以文本协议提交 `0706449d65c6516198602699297604dd224fd6ec` 为基线，
FontRequest / FontSlant 的唯一类型定义归 `theme/font_request.hpp`；迁移期 text
曾通过同类型别名保留兼容入口，现已退出。StyleContext 不再引用字体引擎，TextLayout 与内部文本样式桥也
只包含轻量请求头。family 保持 ResourceKey，合法依赖为 `theme -> resource`；
直接放入 foundation 会新增反向边，故本步骤不作这项迁移。

设计、值语义、ABI 与 include 兼容边界及验证记录见 [轻量字体请求](font_request.md)。
该步骤当时只完成请求描述值的拆分；`StyleDocument` 的字体声明与注册解耦随后于 2026-11-27 收口（见上文「当前偏离（已于 2026-11-27 全部清零）」）。

## D5 资源构建边界（P2 已交付）

解耦前 `nanres` 链接完整 `nandina_dep`，SQLite 依赖无条件进入库；manifest/packager 的部分
实现在 tools，公开声明在 resource。这是构建目标的耦合，不能仅凭基础层的源码 include 方向
认定工具已独立。P2.1a 已拆出 `resource_core`、运行时后端与 `resource_build`，`nanres` 只链
`resource_build_dep` 并有依赖闭包门禁；具体证据与验收见 [D5 §2–4](resource_build_and_deployment.md)。

目标分为资源核心、可选运行时后端、资源构建核心、CLI/构建部署适配四项职责。构建核心与
后端复用资源核心，nanres 不依赖 render/text/scene/widget/app 或完整 UI 库；配置阶段也不能
强制发现 UI/窗口依赖。目标依赖闭包与实际链接输入须有机械门禁，关闭组合须运行资源消费者。
这不是新增 C++ Modules 或独立发布项目的承诺。

先解耦且保持 ID/包格式/扫描行为，作用域批随后独立迁移：后端交付本地结果及一致的发布代次
（P2.2a），manager 包装域身份与 MountId（P2.2b），FontLoader/纹理缓存的键使用完整作用域
（P2.2c），并有界淘汰与 expired 域清扫（P2.2d）。`resources.toml` 的显式 key→路径映射、key
生成规则与版本化 128-bit 派生 ID 已落地（P2.3a）；lock 写入 build 目录、旧 ID 显式迁移与
重建确定性已完成（P2.3b）；生成常量头已完成（P2.3c，`nanres keys --header`，只含逻辑
key）。后端不认识 manager 的挂载身份，挂载字段不写进包格式。方向与八入口契约见 D5 §6.2、§11。

声明式构建、portable/当前平台 prefix 部署定位与下游资源消费者验收已随 P2.4a–P2.4c 交付；
实施契约与历史证据见 [D5 §8](resource_build_and_deployment.md#8-p2-实施契约2026-10-22-定稿p21ap24c-已实施)。
这不扩大为 CMake、Web 或其他平台部署支持。

## 判断一次改动是否越界

- 新增的头文件引用是在往下（可以用）还是往上（需要下移或记录债务）？
- 两个模块是否开始互相引用？如果会形成环，先把共享类型抽到更低的层。
- 第三方头文件是否出现在公开头里？如果是，先用包装头隔离。
- 新类型是否让某个底层模块获得了它不该有的职责（例如 `scene` 认识组件、`reactive` 认识窗口）？

这些问题在提交前回答一次，比事后重构便宜得多。

## P4.1b Surface 归属（2026-11-03）

Surface 位于 widget，继承同层 Padding，复用 BoxPainter 与 BoxPresentation；theme 的 BoxStyle
保持原有描述值，不新增 Surface recipe。BuildContext/authoring 仅导出工厂，不将其列入组件目录。
内部 inset_validation 只依赖 foundation 几何与标准库，供 Surface/Card 共享参数边界；
Image cover anchor 使用 scene 既有 PercentLength，无平台类型与新缓存身份，未新增向上依赖。
圆角子项 mask 仍不属于当前 ClipStack 的矩形 scissor 能力。

## P4.2a 数据组件依据归属（2026-11-03）

`SelectionModel<Key>` 位于 widget，只依赖 reactive::Event 与标准库（纯逻辑，可脱离窗口单测）；
`ListView`/`DataTable` 位于 widget，共享 `IRowModel`/`IItemDelegate`/`UniformRowWindow`/`ItemHost`，
只消费 scene/reactive/theme 同层或下层设施，未新增向上引用。旧模板 `VirtualListView` 已在
批 6 退役（其历史实现曾内部持有 `ForEach` 窗口区域）。场景层不感知数据列表，reactive 仍保持
纯逻辑。

## P4.2b Table 归属（2026-11-04）

`Table` 与 row/cell/header 语义包装均位于 widget，复用 scene NanControl 树与布局失效；
`semantics::Role` 增加平台无关的 table/row/column_header/cell 值，scene/render 不识别
widget Table。单元格 Text/Label 通过既有 StyleContext 继承字体和颜色，不新增主题配方或
颜色入口，未新增层间依赖。

## P4.2c Collapsible 归属（2026-11-05）

Collapsible 与内部 trigger/body 均属于 widget。触发器复用 Button，内容复用 NanControl
树、StyleContext 与布局失效，输入/焦点通过 scene 现有 API；scene 只接入平台无关的
State::expanded 合并规则，不引用 Collapsible。共享展开状态仅由 owner 持有，trigger 弱引用
读取；没有第二份展开布尔值、独立 painter/配方或平台旁路。

## P4.3 D2 主题呈现投影归属（2026-11-05）

`theme::ThemePresentation` 位于 theme 模块，消费既有 `ThemeManager` 观察者并桥接到
`reactive`（theme → reactive 是既有合法向下依赖，未新增层间依赖）。只读投影由
`ReactiveScope::own<T>()` 持有、经 `BuildContext::theme_state()` 暴露；widget 依赖 theme
的既有方向不变，scene/render 不感知该投影。没有第二份可写主题模型，写入仍统一经
`ThemeManager`。

2026-11-06 复核补修：ThemeObserver 在内部广播后返回仅由函数对象组成的临时投影更新任务，
由 manager 分阶段提交；Graph 的延迟令牌只由 ThemePresentation 适配器持有，manager 不包含
或保存 Graph。现有 SceneTree 只广播一次；通知阶段没有新增 widget/app 的上行引用。

## P4.3 D2 第 3 步方案目录与选择归属（2026-11-06）

`ThemeSchemeId`/`ThemeFamilyId`/`ThemeSchemeContent`/`ThemeSchemeCatalog`/`ThemeSelection`
均位于 theme 模块，theme 依赖 reactive 与 foundation 的既有方向不变；widget 经
`ThemeManager` 的公开目录/选择 API 消费，scene/render 不感知 scheme 身份。legacy 写入口
已移除，唯一可写状态链路是 scheme 目录 + selection；`DesignSystem` 退化为当前方案的组件
解析适配快照。`theme_test::Manager` 仅存在于 tests 层，不进入库。

第 3 步再次复核：StyleDocument 作为 theme 内部编译器，通过受限 friend 通道提交暂存的
目录/选择/style，沿用同一 manager 通知路径，不暴露第二份公开可写状态。字体注册仍使用
既有 text seam，不扩大此批的 theme→text 历史依赖。

## P4.3 D2 Shell 多方案框架准备归属（2026-11-08）

目录错误的 scheme/family 主体属于 theme 值模型；`BuildContext` 的两个便利订阅只把
已有的 `ThemeSelectionPresentation`/`ThemeCatalogPresentation` 连接交给页面回调作用域，
没有新增 Graph 注入、可写镜像或层间依赖。Shell 页面继续通过 widget→theme 的现有方向消费，
scene/render 不感知设置状态。

## P4.3 D2 第 4d 步文件导入命名颜色归属（2026-11-08）

文件导入在 theme 层消费 foundation 的命名颜色字面量（既有 theme → foundation 向下依赖），
不新增层间依赖：`$palette.*`/`$palettes.*` 引用仍由 theme 自己解析，命名字符串只作为
`NanColor` 字面量来源；路径传播和规则数组下标在文件导入层处理，foundation 查询
不感知 TOML 位置。widget/scene/render 不感知该写法。

## P4.3 D2 第 4c 步命名颜色字面量归属（2026-11-08）

命名颜色表与查询位于 foundation（`foundation/named_color.*`），只依赖 `nandina_color` 的
`from_hex`，不依赖 theme/widget；它提供的是显式 `NanColor` 的写法而非语义 token，因此
不改变层间依赖，也不影响组件继续只消费语义角色。TOML 字符串简写后续在文件导入层单独定形。

## P4.3 D2 第 4b 步作者颜色入口归属（2026-11-07，已随 `3e2542a` 提交）

primitive 色阶访问（`ReferenceColorFamily`/`reference_scale`/`reference_color`）与显式
`NanColor` 语义覆盖（`set_semantic_color`/`apply_semantic_colors`/`from_reference`/
`from_semantic_colors`）都在 theme 层：写入的是 `ThemeSchemeContent`/`NanColorScheme` 的
既有语义角色，不新增色值 token，也不建立运行时派生链；`NanColor` 归一化语义沿用
foundation。文件 palette 覆盖由 style_document 先编译为 `SemanticColorOverride` 列表，
复用同一批量校验与别名同步入口，再由原有路径提交目录/选择；不新增层间依赖。

## P4.3 D2 第 4a 步合成器与诊断归属（2026-11-07，已随 `fef829a` 提交）

纯颜色合成器位于 foundation（`foundation/composition.hpp`，与对比度计算同层），输入纯颜色与
显式合成配置，不认识组件、token 或场景树；主题角色与背景场景的解释位于 theme
（`theme/contrast_diagnostics.*`），先解析角色再调用 foundation，不存在第二份合成算法（既有
测试 helper 已收敛）。真实后端像素读回属于 integration 验收，未改变层间依赖；scene/render
不感知诊断结构。tone 上下文、变换角色路径和背景终止后的采样边界均在 theme 处理；
foundation 仍只接收纯颜色与显式合成策略。

## P4.3 D2 第 4 步观察通道与作者入口归属（2026-11-07，已随 `4746173` 提交）

选择/目录观察投影与变化事件位于 theme 模块（`theme_observation.*`），仍是 manager 无
Graph、作用域适配器桥接的既有形状；`ThemeManager` 增加 staged-only 发布分类，不向组件
广播无效失效。作者入口（派生、结构校验）属于 `theme_scheme.*` 的同一目录值模型，文件导入
与 C++ 作者共用目录/选择提交语义。widget 仅经 `BuildContext` 便利入口消费，scene/render
不感知观察通道；未新增层间依赖。

2026-11-07 第 4 步复核：等价目录替换按同一内容快照与元数据去重，版本先判定再构建目录
载荷；不增加 manager 对 Graph 的依赖。测试以真实 SceneTree 计数和生产 StyleDocument
集成验证 staged-only 不广播与多投影一致性，未改变既有层间方向。
