# Divider

`Divider` 是纯展示的水平或垂直分隔线控件，用于在表单区块、卡片段落、列表项与工具栏按钮组之间建立清晰的视觉边界。它支持水平/垂直双方向、四种线型（实线、虚线、双实线、双虚线）与可配置虚线段长，并向辅助技术暴露 `separator` 语义角色。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/divider_dark.png">
  <img alt="Divider 组件外观预览" src="images/divider_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/divider.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Divider>()` |
| 直接工厂 | `widget::Divider::create(theme::NanTheme theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::separator` |
| 主题配方 | `theme::DividerRecipe` / `theme::DividerRecipeRule` / `theme::ResolvedDividerStyle` |

---

## 何时使用

当需要用一条轻量线条把同一容器内的相关内容划分为逻辑分组时使用 `Divider`。如果需要整体边框、底色或阴影包裹一个独立内容块，应选用容器组件：

| 场景 | 建议 |
| --- | --- |
| 表单分区、菜单段落、工具栏组间的水平或垂直细分隔线 | **本组件**（`Divider`） |
| 为一组控件提供完整外框、背景底色、圆角与阴影 | 改用 [`Card`](card.md) 或 [`Surface`](surface.md) |
| 需要带可拖拽分隔条、让用户调整左右/上下双栏比例 | 改用 [`Resizable`](resizable.md) |

---

## 快速开始

### 声明式写法（推荐）

默认创建一条水平实线分隔符；在 `Column` 等提供有限宽度上限（或开启交叉轴拉伸）的容器中自动铺满可用宽度：

```cpp
#include <nandina/widget/divider.hpp>

auto section = ui.column(
    ui.make<widget::Label>("账户信息")
        .typography_role(theme::TypographyRole::subtitle),
    ui.make<widget::Divider>()
        .width(widget::authoring::fill),
    ui.make<widget::Label>("邮箱与登录偏好设置")
        .color_token(theme::ColorToken::muted_foreground)
).gap(12.0F);
```

### 直接构造写法

```cpp
auto divider = widget::Divider::create();
divider->set_orientation(widget::Divider::Orientation::horizontal);
divider->set_pattern(widget::Divider::Pattern::dashed);
```

---

## 常见用法

### 工具栏中的垂直分隔线

在 `Row` 中使用垂直分隔线时，通常需要显式指定高度（如 `.height(20.0F)`）或让父 `Row` 在交叉轴施加有限高度约束，防止无界主轴回退到默认 `preferred_length = 0.0F`：

```cpp
auto toolbar = ui.row(
    ui.make<widget::Button>("新建")
        .treatment(theme::ButtonTreatment::ghost),
    ui.make<widget::Divider>()
        .height(20.0F)
        .configure([](widget::Divider& d) {
            d.set_orientation(widget::Divider::Orientation::vertical);
        }),
    ui.make<widget::Button>("导出")
        .treatment(theme::ButtonTreatment::ghost)
).gap(8.0F);
```

### 四种线型与自定义虚线段长

由于 `NodeBuilder` 未对 `Divider` 提供独立简写，在声明式构建中通过 `.configure(...)` 配置方向、线型与虚线段长：

```cpp
auto dashed = ui.make<widget::Divider>()
                  .width(widget::authoring::fill)
                  .configure([](widget::Divider& d) {
                      d.set_pattern(widget::Divider::Pattern::dashed);
                      d.set_dash_length(6.0F);
                  })
                  .build();

auto double_sep = ui.make<widget::Divider>()
                      .width(widget::authoring::fill)
                      .configure([](widget::Divider& d) {
                          d.set_pattern(widget::Divider::Pattern::double_line);
                      })
                      .build();
```

### 加粗与强调色分隔线

通过 `set_override(theme::DividerRecipeRule { ... })` 定制颜色、线粗与无界主轴下的默认长度：

```cpp
auto accent_rule = ui.make<widget::Divider>()
                       .configure([](widget::Divider& d) {
                           d.set_override(theme::DividerRecipeRule {
                               .color = theme::ThemeColor::token(
                                   theme::ColorToken::primary
                               ),
                               .thickness = theme::ThemeScalar::literal(2.0F),
                               .preferred_length = theme::ThemeScalar::literal(120.0F),
                           });
                       })
                       .build();
```

---

## 外观、变体与状态

`Divider` 是纯展示控件，无交互状态枚举，提供方向（`Orientation`）与线型（`Pattern`）两个嵌套枚举：

### 方向（`Divider::Orientation`）

| 枚举值 | 默认 | 测量行为 |
| --- | --- | --- |
| `Divider::Orientation::horizontal` | 是 | 主轴为水平宽（有限 `max_width` 时取 `max_width`，无界时取 `preferred_length`）；交叉轴为垂直高（单线 `1× thickness`，双线 `3× thickness`） |
| `Divider::Orientation::vertical` | 否 | 主轴为垂直高（有限 `max_height` 时取 `max_height`，无界时取 `preferred_length`）；交叉轴为水平宽（单线 `1× thickness`，双线 `3× thickness`） |

### 线型（`Divider::Pattern`）

| 枚举值 | 默认 | 视觉表现与交叉轴厚度 |
| --- | --- | --- |
| `Divider::Pattern::solid` | 是 | 单条连续实线，交叉轴占 `1× thickness` |
| `Divider::Pattern::dashed` | 否 | 单条虚线（线段长与间隙相等），交叉轴占 `1× thickness` |
| `Divider::Pattern::double_line` | 否 | 两条平行实线（中心上下/左右各偏移 `±thickness`，中间留 `1× thickness` 间隙），交叉轴占 `3× thickness` |
| `Divider::Pattern::double_dashed` | 否 | 两条平行虚线，交叉轴占 `3× thickness` |

---

## 结构与绘制规则

`Divider` 是**无子槽位的叶子控件**：

- 线条在控件分配的 `world` 矩形交叉轴居中绘制；若解析后的 `thickness <= 0`，不发出任何绘制命令；
- 虚线每段长度与段间距相等：当 `dash_length() > 0.0F` 时按该逻辑像素值换算到屏幕像素，否则（默认 `0.0F`）自动按 `thickness * 4.0F` 推导；
- 切换 `Pattern` 会在单线（`1×`）与双线（`3×`）间改变交叉轴占用空间，因此 `set_pattern(...)` 会标脏布局；调整 `set_dash_length(...)` 仅标重绘。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::Divider>()` | 注入 `ui.theme()`，返回 `NodeBuilder<Divider>` |
| 静态工厂 | `Divider::create(theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Divider>` |
| 构造函数 | `explicit Divider(theme::NanTheme theme = theme::default_theme())` | 直接构造，默认 `horizontal`、`solid`、`dash_length = 0.0F` |

### 构建器链式方法（`NodeBuilder<Divider>`）

> `Divider` 无专属 `NodeBuilder` 链式简写；所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、表现层方法（`.opacity(...)`、`.scale(...)`）与 `.configure([](widget::Divider& d) { ... })` 均可用。`set_orientation(...)`、`set_pattern(...)`、`set_dash_length(...)`、`set_override(...)` 与 `set_theme(...)` 请在 `.configure(...)` 或实例指针上调用。

### 实例方法参考

#### 方向与线型

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_orientation(Divider::Orientation orientation)` / `orientation() const` | `void` / `Orientation` | 设置或查询水平/垂直方向（默认 `horizontal`），标布局脏 |
| `set_pattern(Divider::Pattern pattern)` / `pattern() const` | `void` / `Pattern` | 设置或查询线型（默认 `solid`）；同值无操作，变更时标布局脏 |
| `set_dash_length(float length)` / `dash_length() const` | `void` / `float` | 设置或查询虚线段长（逻辑像素，默认 `0.0F`，`<= 0` 时按 `thickness * 4.0F` 推导）；非有限值（NaN / Inf）抛 `std::invalid_argument`；仅标重绘 |

#### 主题与覆盖

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::DividerRecipeRule rule)` | `void` | 整体替换实例级类型化覆盖规则，主题或亮暗切换时保留并重新解析；标重绘与布局脏 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（调用后不再跟随全局 `ThemeManager` 切换） |
| `resolved_style() const` | `theme::ResolvedDividerStyle` | 解析并返回当前外观下叠加实例覆盖后的样式 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 纯展示控件，`is_focusable()` 为 `false`，不获取焦点 |
| 键盘与指针 | 不消费任何输入事件 |

---

## 无障碍语义

以 `Divider::semantics_properties()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::separator`（告知辅助技术此处存在内容分组边界） |
| `label` / `value` / `hint` | 空 |
| `state` | `focusable = false`、`focused = false`、`disabled = false` |
| `actions` | `semantics::Action::none` |

---

## 主题、配方与实例级定制

配方类型：`theme::DividerRecipe` / `theme::DividerRecipeRule` / `theme::ResolvedDividerStyle`（由 `default_divider_recipe()` 定义基准值，默认设计系统无额外规则）。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `color` | `ColorToken::border` | 分隔线颜色（随节点 `opacity` 合成） |
| `thickness` | `ScalarToken::border_thin`（默认 `1.0F`） | 单线粗细（逻辑 px）；双线模式交叉轴测量高度/宽度为 `3 × thickness` |
| `preferred_length` | `0.0F` | 主轴处于无界约束（`max == +∞`）时的回退长度 |

### 实例级配方覆盖示例

```cpp
divider->set_override(theme::DividerRecipeRule {
    .color = theme::ThemeColor::token(theme::ColorToken::muted_foreground),
    .thickness = theme::ThemeScalar::literal(1.5F),
    .preferred_length = theme::ThemeScalar::literal(160.0F),
});
```

---

## 最佳实践与常见陷阱

- **无界主轴下分隔线会收缩为 0**：`preferred_length` 默认为 `0.0F`。当水平 `Divider` 放在无宽度上限的容器（如默认 `Row`）或垂直 `Divider` 放在未限高的 `Row` / `Column` 中时，测得长度为 `0` 从而看不见。请显式设置 `.width(widget::authoring::fill)` / 固定长度（垂直线用 `.height(...)`），或经 `DividerRecipeRule::preferred_length` 提供默认长度。
- **不要把 `Divider` 当留白撑开器**：单纯拉开组件间距请使用父容器的 `.gap(...)` 或 `Padding`，只在需要视觉边界与 `separator` 语义时插入 `Divider`。
- **双线模式会自动占据 3 倍厚度**：切换 `double_line` / `double_dashed` 时布局会自动为中间间隙预留 3 倍 `thickness`，无需手动加高或加宽。

---

## 相关组件

- [`Card`](card.md) —— 带边框、圆角与可选阴影的单子内容容器
- [`Surface`](surface.md) —— 通用视觉底板容器原语
- [`Resizable`](resizable.md) —— 可交互拖拽调节双栏比例的分割容器

---

## 已知边界

- `preferred_length` 默认 `0.0F`，在无界主轴约束下需由父容器提供有限主轴约束、显式尺寸或配方覆盖。
- 不内置中间文字插槽（如 `── 或 ──` 样式）；如需带文字的分隔线，请用 `Row` 组合两根 `ui.expanded(ui.make<widget::Divider>().width(fill))` 与一个居中 [`Label`](label.md)。
