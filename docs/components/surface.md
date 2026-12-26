# Surface

`Surface` 是**带主题解析背景盒子的单子项布局与绘制原语**。它在继承 [`Padding`](layout_containers.md#padding-与-center) 布局能力的基础上叠加了 `theme::BoxStyle`（填充、描边、线宽、圆角）与 `primitives::BoxPresentation` 表现层覆写端点，既可以随全局主题动态切换语义色，也支持对填充色、边框色、边框宽与圆角做声明式属性绑定和弹簧/缓动动画。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/surface_dark.png">
  <img alt="Surface 组件外观预览" src="images/surface_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/surface.hpp>`（也可经 `<nandina/widget/controls.hpp>` 引入） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `widget::Padding` → `scene::NanControl` → `scene::NanNode2D` → `scene::NanNode` |
| 声明式入口 | `ui.surface()` / `ui.surface(child)` / `authoring::surface(...)`（不提供 `ComponentTraits`） |
| 直接工厂 | `widget::Surface::create(theme = theme::default_theme())` |
| 语义角色 | 继承默认 `semantics::Role::none`（纯布局/视觉底面，不新增角色或动作） |
| 样式模型 | `theme::BoxStyle` + `primitives::BoxPresentation`（`visual::container.*`） |

---

## 何时使用

`Surface` 是构建自定义面板、工具条底板、状态色块、圆角预览盒以及带背景动效容器的基础积木；当你需要统一设计系统的语义卡片时则应优先选用 [`Card`](card.md)：

| 场景 | 建议 |
| --- | --- |
| 自定义底色、描边、圆角、内边距的面板/色块，或需要对背景色/圆角/描边做表现层动画 | **本组件**（`Surface`） |
| 需要跟随主题卡片配方（默认 `card` 底、`border` 描边、`radius_lg`、`spacing_lg` 内边距与主题家族阴影）的内容分组 | 改用 [`Card`](card.md) |
| 仅需要给单个子控件加内边距，无需背景或描边 | 改用 [`Padding`](layout_containers.md#padding-与-center) |
| 仅需快速调试纯色矩形背景（无圆角、无描边、不跟主题 Token） | `NanControl::set_background(NanColor)` |

---

## 快速开始

### 声明式写法（推荐）

`ui.surface(...)` 会自动注入当前 `ui.theme()`，并支持直接内联单个子控件：

```cpp
#include <nandina/widget/controls.hpp>
#include <nandina/widget/surface.hpp>

auto panel = ui.surface(
                   ui.make<widget::Label>("自定义语义表面")
               )
                 .padding(foundation::NanInsets::symmetric(16.0F, 12.0F))
                 .box_style(theme::BoxStyle {
                     .fill = theme::ThemeColor::token(theme::ColorToken::surface_variant),
                     .border = theme::ThemeColor::token(theme::ColorToken::border),
                     .border_width = theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                     .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_md),
                 })
                 .build();
```

### 直接构造写法

```cpp
auto surface = widget::Surface::create();
surface->set_padding(foundation::NanInsets::all(12.0F));
surface->set_child(widget::Label::create(graph, "直接构造的表面"));
```

---

## 常见用法

### 零边距纯色块与带边距容器

`Surface` 默认内边距为 `0`、描边宽为 `0`、圆角为 `0`，填充色为 `ColorToken::surface`。因此无子控件时它可以作为纯色占位/装饰块；有子控件时按需加 `.padding(...)` 防止内容盖住描边：

```cpp
// 纯色色块（例如颜色样本或状态指示块）
auto swatch = ui.surface()
                  .width(40.0F)
                  .height(40.0F)
                  .box_style(theme::BoxStyle {
                      .fill = theme::ThemeColor::token(theme::ColorToken::primary),
                      .border = theme::ThemeColor::token(theme::ColorToken::border),
                      .border_width = theme::ThemeScalar::literal(1.0F),
                      .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_sm),
                  });

// 带边距的工具栏容器
auto toolbar_bg = ui.surface(
                        ui.row(btn_a, btn_b).gap(8.0F)
                    )
                      .padding(foundation::NanInsets::symmetric(12.0F, 8.0F))
                      .box_style(theme::BoxStyle {
                          .fill = theme::ThemeColor::token(theme::ColorToken::muted),
                          .border = theme::ThemeColor::token(theme::ColorToken::border),
                          .border_width = theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                          .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_md),
                      });
```

### 表现层覆写与声明式动效（`visual::container.*`）

`Surface` 暴露 `visual::container` 部件，支持通过 `.set(...)`、`.bind(...)`、`.behavior(...)` 或 `.spring(...)` 对填充色、边框色、边框宽与圆角做实例级覆写或动画：

```cpp
auto& highlighted = ui.signal<bool>(false);
auto& target_radius = ui.computed<float>([&highlighted] {
    return highlighted.get() ? 18.0F : 8.0F;
});

auto animated_box =
    ui.surface(ui.make<widget::Label>("可动画圆角与边框的面板"))
        .padding(foundation::NanInsets::all(16.0F))
        .box_style(theme::BoxStyle {
            .fill = theme::ThemeColor::token(theme::ColorToken::card),
            .border = theme::ThemeColor::token(theme::ColorToken::border),
            .border_width = theme::ThemeScalar::literal(1.5F),
            .radius = theme::ThemeScalar::literal(8.0F),
        })
        .spring(widget::visual::container.radius, motion::spring().stiffness(280.0F))
        .bind(widget::visual::container.radius, target_radius)
        .build();
```

### 动态主题跟随

当 `BoxStyle` 字段使用 `ThemeColor::token(...)` 与 `ThemeScalar::token(...)` 声明时，挂载入树的 `Surface` 会在 `ThemeManager` 切换亮暗模式或主题方案时自动在 `on_theme_changed()` 中刷新并重绘；若在表现层（`visual::container.*`）上写了具体值，则实例表现层覆写始终优先于 `BoxStyle` 的对应字段。

---

## 结构、绘制次序与可视化部件

- **测量与布局**：完全复用基类 [`Padding`](layout_containers.md#padding-与-center) 的 `on_measure()` 与 `on_layout()`。盒子尺寸仅由子控件测量尺寸与 `padding()` 决定——**圆角与描边宽度均为纯绘制属性（paint-only），不占用布局空间**。
- **绘制次序**：先由 `BoxPainter::paint(...)` 绘制背景填充与描边，再由场景树绘制子控件。因此当 `padding()` 为 `0` 且 `border_width > 0` 时，不透明子控件可能覆盖描边；需要视觉留白时请显式设置 `.padding(...)`。
- **圆角与裁剪边界**：`Surface` 默认 `overflow() == ControlOverflow::visible`，不裁剪子控件。即使显式调用 `set_overflow(scene::ControlOverflow::clip)`，裁剪边界仍是轴对齐**矩形**，设置圆角不会生成圆角子内容遮罩（rounded child mask）。

### 可视化部件路径（`visual_part`）

| 部件路径 | 属性类型 | 校验规则 | 支持动画 |
| --- | --- | --- | --- |
| `widget::visual::container.fill` | `foundation::NanColor` | 任意颜色 | `behavior`（缓动） |
| `widget::visual::container.border_color` | `foundation::NanColor` | 任意颜色 | `behavior`（缓动） |
| `widget::visual::container.border_width` | `float` | 有限且 `>= 0`（否则抛 `std::invalid_argument`） | `behavior` / `spring` |
| `widget::visual::container.radius` | `float` | 有限且 `>= 0`（否则抛 `std::invalid_argument`） | `behavior` / `spring` |
| 继承自 `NanNode2D` | `visual::opacity`、`translate`、`scale` | 节点级表现属性 | `behavior` / `spring` / `group` |

---

## 完整 API 参考

### 构造与声明式入口

> `Surface` 是布局/绘制原语，刻意不特化 `ComponentTraits<Surface>`；在声明式代码中请使用 `ui.surface(...)` 或 `widget::authoring::surface(...)`。

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| `ui.surface()` | `ui.surface()` | 创建空 `NodeBuilder<Surface>`，自动注入 `ui.theme()` |
| `ui.surface(child)` | `ui.surface(Child&& child)` | 创建并直接挂载唯一子控件，自动注入 `ui.theme()` |
| `authoring::surface(...)` | `authoring::surface(theme = default_theme())` / `authoring::surface(child)` / `authoring::surface(theme, child)` | 无 `BuildContext` 时的自由函数工厂 |
| 静态工厂 | `Surface::create(theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Surface>` |
| 构造函数 | `explicit Surface(theme::NanTheme theme = theme::default_theme())` | 默认 `padding = 0`、`fill = ColorToken::surface`、`border = ColorToken::border`、`border_width = 0.0F`、`radius = 0.0F` |

### 构建器链式方法（`NodeBuilder<Surface>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、表现层方法（`.set(...)`、`.bind(...)`、`.behavior(...)`、`.spring(...)`、`.opacity(...)`、`.scale(...)`）与 `.configure(...)` 均适用。
> 注意：`set_overflow(...)` 无独立链式简写，请使用 `.configure([](widget::Surface& s) { s.set_overflow(scene::ControlOverflow::clip); })`。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.child(child)` | `std::shared_ptr<scene::NanControl>` 或 `NodeBuilder<T>` | 调用继承自 `Padding` 的 `set_child(...)` |
| `.padding(insets)` | `foundation::NanInsets` | 调用 `Surface::set_padding(insets)` |
| `.box_style(style)` | `theme::BoxStyle` | 调用 `set_box_style(style)` |

### 实例方法参考

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_padding(foundation::NanInsets insets)` | `Surface&` | 校验并设置四侧内边距；任一侧非有限、`< 0` 或水平/垂直之和非有限时抛 `std::invalid_argument`（相比基类 `Padding` 增加了严格校验） |
| `padding() const`（继承自 `Padding`） | `foundation::NanInsets` | 查询当前四侧内边距（默认全 `0`） |
| `set_child(std::shared_ptr<scene::NanControl>)`（继承自 `Padding`） | `Padding&` | 设置或替换唯一子控件；传入 `nullptr` 抛 `std::runtime_error` |
| `child() const`（继承自 `Padding`） | `scene::NanControl*` | 只读查询当前子控件指针（未挂载时为 `nullptr`） |
| `set_box_style(theme::BoxStyle style)` | `void` | 校验并更新声明式盒子样式；在当前主题下解析出的 `border_width` 或 `radius` 为非有限或 `< 0` 时抛 `std::invalid_argument` 且保留原配置不变 |
| `box_style() const noexcept` | `const theme::BoxStyle&` | 查询当前声明式 `BoxStyle`（保留 Token 引用） |
| `resolved_style() const` | `theme::ResolvedBoxStyle` | 按当前生效主题解析 `BoxStyle`，再叠加上 `BoxPresentation` 表现层覆写后返回具体值 |
| `visual_part(visual::container_t) noexcept` | `primitives::BoxPresentation&` | 访问底层盒子表现层对象（通常推荐通过 `NodeBuilder::set/bind/behavior/spring` 或 `widget::property` 操作） |

### 辅助类型：`theme::BoxStyle` 与 `theme::ResolvedBoxStyle`

| 字段 | `BoxStyle` 类型 | `Surface` 默认值 | `ResolvedBoxStyle` 类型 |
| --- | --- | --- | --- |
| `fill` | `theme::ThemeColor` | `ThemeColor::token(ColorToken::surface)` | `foundation::NanColor` |
| `border` | `theme::ThemeColor` | `ThemeColor::token(ColorToken::border)` | `foundation::NanColor` |
| `border_width` | `theme::ThemeScalar` | `ThemeScalar::literal(0.0F)` | `float` |
| `radius` | `theme::ThemeScalar` | `ThemeScalar::literal(0.0F)` | `float` |

---

## 交互行为与无障碍语义

- **输入与焦点**：`Surface` 自身不获取焦点、不拦截指针或键盘事件，完整透传给子控件。
- **无障碍语义**：继承 `NanNode` 默认 `semantics::Role::none`、`Action::none`，不会在无障碍树中新增装饰性角色，子控件的语义树结构不受影响。

---

## 最佳实践与常见陷阱

- **不要尝试 `ui.make<widget::Surface>()`**：`Surface` 作为布局原语没有 `ComponentTraits` 特化，正确声明式入口是 `ui.surface()` 或 `ui.surface(child)`。
- **使用语义 Token 而非写死 RGB 颜色**：在 `BoxStyle` 中优先填写 `ThemeColor::token(ColorToken::...)` 与 `ThemeScalar::token(ScalarToken::...)`，以确保切换深浅主题时自动保持对比度。
- **需要描边留白时别忘了 `.padding(...)`**：`border_width` 不缩减子控件的布局框；如果内部是不透明子控件且内边距为 `0`，描边会被子控件盖住。
- **注意表现层覆写的优先级**：一旦通过 `.set(visual::container.fill, ...)` 写入了表现层字面颜色，即便后续切换全局主题，该字段仍会以表现层颜色为准；需要随主题变化的颜色请写在 `BoxStyle` 中或响应主题信号更新。

---

## 相关组件

- [`Card`](card.md) —— 基于 `CardRecipe` 的语义卡片容器（带默认内边距、边框与主题软阴影）
- [`布局容器参考`](layout_containers.md) —— `Padding`、`Center`、`Column`、`Row`、`Stack`、`AnchorCanvas` 等布局容器参考
- [`AspectRatio`](aspect_ratio.md) —— 锁定 `Surface` 或媒体内容的宽高比
- [`PointerArea` / `GestureArea`](pointer_and_gesture_areas.md) —— 为 `Surface` 附加点击、悬停与手势交互

---

## 已知边界

- 不包含内置阴影字段（软阴影请使用 [`Card`](card.md)）。
- 圆角仅作用于自身背景与描边绘制，不提供子内容圆角遮罩（rounded child mask）；`ControlOverflow::clip` 始终为矩形裁剪。
- 不支持同时管理多个子节点；多子节点请在内部组合 `Column`、`Row`、`Stack` 等多子项容器。
