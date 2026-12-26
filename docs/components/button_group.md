# ButtonGroup

`ButtonGroup` 是用于将一组相关按钮（或任意子控件）按**统一主轴方向与主题节奏间距**编排为一行或一列的场景容器节点。它把按钮组的间距与可选分组外框收口到主题配方中，避免在每个工具栏或弹窗底部重复手写硬编码 `gap`，同时在输入与无障碍语义上保持完全透明，由各个子按钮直接承载焦点与交互。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/button_group_dark.png">
  <img alt="ButtonGroup 组件外观预览" src="images/button_group_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/button_group.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::ButtonGroup>(LayoutAxis axis = LayoutAxis::horizontal)` |
| 直接工厂 | `widget::ButtonGroup::create(LayoutAxis axis = LayoutAxis::horizontal, theme::NanTheme theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::none`（透明布局容器，直接暴露子按钮） |
| 主题配方 | `theme::ButtonGroupRecipe` / `theme::ButtonGroupRecipeRule` / `theme::ResolvedButtonGroupStyle` |

---

## 何时使用

当多个关联动作按钮（如弹窗确认/取消、表单提交/重置、工具条命令组）需要共享一致的排版方向、统一间距以及可由主题控制的分组外框时使用 `ButtonGroup`：

| 场景 | 建议 |
| --- | --- |
| 一组关联命令按钮按统一主题间距水平或垂直排布 | **本组件**（`ButtonGroup`） |
| 通用任意子控件排布，需要 `Expanded` 弹性伸缩、自定义对齐或折行 | 改用 `Row` / `Column` / `Flex` / `Wrap`（参见 [布局容器](layout_containers.md)） |
| 一组具有持久选中态与方向键漫游的开关按钮 | 改用 [`ToggleGroup`](toggle_group.md) + [`Toggle`](toggle.md) |
| 从若干互斥表单选项中单选一个值 | 改用 [`RadioButton` / `RadioGroup`](radio_button.md) |

---

## 快速开始

### 声明式写法（推荐）

`ui.make<widget::ButtonGroup>()` 默认按水平方向（`LayoutAxis::horizontal`）排布，自动继承当前主题。由于 `ButtonGroup` 使用 `add_button(...)` 挂载成员（而非通用的 `add(...)`），在声明式写法中通过 `.configure(...)` 添加子按钮：

```cpp
#include <nandina/widget/button.hpp>
#include <nandina/widget/button_group.hpp>

auto actions = ui.make<widget::ButtonGroup>()
                   .configure([&ui](widget::ButtonGroup& group) {
                       group
                           .add_button(
                               ui.make<widget::Button>("取消")
                                   .treatment(theme::ButtonTreatment::outlined)
                                   .build()
                           )
                           .add_button(
                               ui.make<widget::Button>("保存更改")
                                   .tone(theme::ButtonTone::primary)
                                   .treatment(theme::ButtonTreatment::filled)
                                   .build()
                           );
                   })
                   .build();
```

### 直接构造写法

```cpp
auto group = widget::ButtonGroup::create(widget::LayoutAxis::horizontal);
group->add_button(widget::Button::create("撤销"))
     .add_button(widget::Button::create("重做"));
```

---

## 常见用法

### 垂直动作组与显式间距覆盖

传入 `LayoutAxis::vertical` 构建纵向按钮列；可通过 `.gap(...)` 覆盖主题默认的 `spacing_sm`（8 px），需要恢复主题节奏时调用 `clear_gap()`：

```cpp
auto sidebar_actions = ui.make<widget::ButtonGroup>(widget::LayoutAxis::vertical)
                           .gap(4.0F)
                           .configure([&ui](widget::ButtonGroup& group) {
                               group
                                   .add_button(
                                       ui.make<widget::Button>("新建文档")
                                           .treatment(theme::ButtonTreatment::ghost)
                                           .label_align(theme::TextAlign::start)
                                           .build()
                                   )
                                   .add_button(
                                       ui.make<widget::Button>("导入项目")
                                           .treatment(theme::ButtonTreatment::ghost)
                                           .label_align(theme::TextAlign::start)
                                           .build()
                                   );
                           })
                           .build();
```

### 动态重建组内按钮

通过 `clear()` 一次性安全移除并销毁全部子控件，再按新业务状态重新 `add_button(...)`：

```cpp
void rebuild_toolbar(widget::ButtonGroup& group, bool editing) {
    group.clear();
    if (editing) {
        group.add_button(widget::Button::create("放弃修改"))
             .add_button(widget::Button::create("提交"));
    }
    else {
        group.add_button(widget::Button::create("编辑"));
    }
}
```

### 为按钮组开启可见分组背景与边框

默认配方中容器底色与边框均为完全透明；通过 `set_override(theme::ButtonGroupRecipeRule{...})` 可为工具条按钮组添加浅底外框与主轴内边距：

```cpp
auto pill_group = ui.make<widget::ButtonGroup>()
                      .configure([&ui](widget::ButtonGroup& group) {
                          group.set_override(theme::ButtonGroupRecipeRule {
                              .container_fill = theme::ThemeColor::token(theme::ColorToken::muted),
                              .container_border = theme::ThemeColor::token(
                                  theme::ColorToken::border
                              ),
                              .container_border_width = theme::ThemeScalar::token(
                                  theme::ScalarToken::border_thin
                              ),
                              .container_radius = theme::ThemeScalar::token(
                                  theme::ScalarToken::radius_lg
                              ),
                              .metrics_gap = theme::ThemeScalar::token(
                                  theme::ScalarToken::spacing_xs
                              ),
                              .metrics_padding_x = theme::ThemeScalar::literal(6.0F),
                          });
                          group.add_button(ui.make<widget::Button>("放大").build())
                               .add_button(ui.make<widget::Button>("100%").build())
                               .add_button(ui.make<widget::Button>("缩小").build());
                      })
                      .build();
```

---

## 外观、变体与状态

`ButtonGroup` 的方向复用布局系统的 `widget::LayoutAxis`，无独立色调枚举；视觉状态 `theme::ButtonGroupVisualState` 仅包含 `normal`（组自身不接收输入）。

| 方向变体 | 默认 | 说明 |
| --- | --- | --- |
| `LayoutAxis::horizontal` | 是 | 沿水平方向依次排布子按钮，交叉轴（垂直方向）居中对齐 |
| `LayoutAxis::vertical` | 否 | 沿垂直方向依次排布子按钮，交叉轴（水平方向）居中对齐 |

---

## 结构与槽位

`ButtonGroup` 是继承自 `scene::NanControl` 的真实场景节点，子按钮直接作为其场景树子节点挂载：
- **挂载方式**：通过 `add_button(std::shared_ptr<scene::NanControl>)` 添加（内部调用 `add_child(...)`、标记布局脏并立即 `relayout()`）；传入空指针会抛出 `std::runtime_error`；不允许挂载已有父节点的控件（遵循 `NanNode::add_child()` 约束）。
- **顺序与可见性**：按挂载顺序依次沿主轴排布；`visible() == false` 的子控件不占空间也不产生额外 `gap`。
- **交叉轴对齐**：自动按所有可见子项中的最大交叉轴尺寸在组交叉轴内居中（`cross_pos = std::max(0.0F, (group_cross - content_cross) * 0.5F)`）。
- **批量清理**：`clear()` 按逆序调用 `remove_and_delete(...)` 移除并销毁全部子节点。
- **绘制**：先经 `BoxPainter` 绘制可选容器底色与边框（默认透明时为 no-op），再由场景树正常绘制各个子按钮。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::ButtonGroup>(LayoutAxis axis = LayoutAxis::horizontal)` | 创建 `NodeBuilder<ButtonGroup>`，自动注入 `ui.theme()` |
| 静态工厂 | `ButtonGroup::create(LayoutAxis axis = LayoutAxis::horizontal, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<ButtonGroup>` |
| 构造函数 | `explicit ButtonGroup(LayoutAxis axis = LayoutAxis::horizontal, theme::NanTheme theme = theme::default_theme())` | 直接构造，默认水平方向、使用主题配方 `metrics.gap` |

### 构建器链式方法（`NodeBuilder<ButtonGroup>`）

> 通用 `scene::NanControl` 布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、表现层方法与 `.configure(...)` 同样适用。
> 注意：`ButtonGroup` **不提供** `.children(...)`、`.axis(...)`、`.orientation(...)` 或 `.override(...)` 链式简写（因其成员方法名为 `add_button` 与 `set_orientation`），请在 `.configure([](widget::ButtonGroup& g) { ... })` 中或通过已构建的 `shared_ptr<ButtonGroup>` 调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.gap(value)` | `float` | 调用 `set_gap(value)`，覆盖配方默认的成员间距 |

### 实例方法参考

#### 成员管理

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `add_button(std::shared_ptr<scene::NanControl> button)` | `ButtonGroup&` | 挂载一个尚未入树的控件并刷新布局，返回自身以支持链式调用；`button == nullptr` 时抛出 `std::runtime_error` |
| `clear()` | `void` | 逆序移除并销毁全部子节点，刷新布局 |
| `button_count() const` | `std::size_t` | 返回当前子节点总数（等价于 `child_count()`，含直接通过 `add_child` 挂载的节点） |

#### 方向与间距

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_orientation(LayoutAxis axis)` / `orientation() const` | `ButtonGroup&` / `LayoutAxis` | 设置或查询排布主轴方向（默认 `LayoutAxis::horizontal`），返回自身以便链式调用 |
| `set_gap(float gap)` | `ButtonGroup&` | 显式覆盖成员间距（逻辑 px），不再随主题配方 `metrics.gap` 变化 |
| `clear_gap()` | `void` | 清除显式间距覆盖，恢复跟随主题配方 `metrics.gap`（默认 `spacing_sm = 8.0F`） |
| `gap() const` | `float` | 查询当前生效的成员间距（显式值优先，否则返回已解析配方的 `metrics.gap`） |

#### 主题与样式

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::ButtonGroupRecipeRule rule)` | `void` | 实例级类型化覆盖，主题切换时保留并重新解析（会触发重排与重绘） |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（调用后不再跟随全局 `ThemeManager` 切换） |
| `visual_state() const` | `theme::ButtonGroupVisualState` | 固定返回 `ButtonGroupVisualState::normal` |
| `resolved_style() const` | `theme::ResolvedButtonGroupStyle` | 解析并返回容器与度量样式 |

---

## 交互行为（键盘、指针与焦点）

`ButtonGroup` 自身不接收输入、不承载焦点，也不提供任何组件级事件回调；全部交互行为由组内子按钮各自负责：

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 组容器本身 `is_focusable() == false`；焦点按场景树顺序依次进入各可聚焦子按钮 |
| `Enter` / `Space` | 由当前持焦点的子按钮处理 |
| 方向键 / `Escape` | 组不拦截方向键或 `Escape`，按场景树默认传播路径处理 |
| 鼠标指针 | 组本身不捕获指针；命中直接路由到对应子按钮 |
| 禁用控制 | 组没有整组 `disabled` 开关；如需禁用操作，请对各子按钮分别设置 `set_disabled(true)` |

---

## 无障碍语义

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::none`（继承 `scene::NanControl` 默认行为） |
| `label` / `value` / `hint` | 空 |
| `state` | `focusable = false` |
| `actions` | `semantics::Action::none` |
| 子节点暴露 | 透明容器语义，辅助技术直接访问各个子按钮自身的 `Role::button` 与标签 |

---

## 主题、配方与实例级定制

配方类型：`theme::ButtonGroupRecipe` / `theme::ButtonGroupRecipeRule` / `theme::ResolvedButtonGroupStyle`（基准由 `default_button_group_recipe()` 定义）。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `container.fill` | `transparent(background)` | 容器背景填充（默认透明） |
| `container.border` / `border_width` | 透明 / `0.0F` | 容器描边与线宽 |
| `container.radius` | `ScalarToken::radius_md`（`8.0F`） | 容器圆角半径（逻辑 px） |
| `metrics.gap` | `ScalarToken::spacing_sm`（`8.0F`） | 默认成员间距（逻辑 px，未调用 `set_gap()` 时生效） |
| `metrics.padding_x` | `0.0F` | 主轴两端内边距（逻辑 px；注意在 `horizontal` 与 `vertical` 模式下均作用于主轴起止两端） |
| `metrics.min_height` | `0.0F` | 容器最小高度（逻辑 px） |

规则选择器仅包含 `state`（`ButtonGroupVisualState`，当前仅 `normal`）。

### 实例级配方覆盖示例

```cpp
group->set_override(theme::ButtonGroupRecipeRule {
    .container_fill = theme::ThemeColor::token(theme::ColorToken::surface),
    .container_border = theme::ThemeColor::token(theme::ColorToken::border),
    .container_border_width = theme::ThemeScalar::token(theme::ScalarToken::border_thin),
    .metrics_gap = theme::ThemeScalar::token(theme::ScalarToken::spacing_md),
    .metrics_padding_x = theme::ThemeScalar::literal(8.0F),
});
```

---

## 最佳实践与常见陷阱

- **不要调用 `ui.make<ButtonGroup>().children(...)` 或 `.axis(...)`**：`ButtonGroup` 的公开成员函数是 `add_button(...)` 与 `set_orientation(...)`，与通用布局容器的 `add(...)` / `set_axis(...)` 命名不同；声明式构建时请通过构造函数参数指定方向，并在 `.configure(...)` 中调用 `add_button(...)`。
- **`set_gap()` 优先级高于配方 `metrics_gap`**：一旦调用过 `set_gap(...)`，后续主题切换或 `set_override({.metrics_gap = ...})` 不会再覆盖该实例的间距；若想恢复主题驱动，请调用 `clear_gap()`。
- **空指针防护**：`add_button(nullptr)` 会直接抛出 `std::runtime_error`，在动态拼装按钮前请确保句柄非空。
- **不适合承载需要弹性平分宽度的子项**：`ButtonGroup` 测量子项时清零最小约束并按子项自然测量尺寸依次排列（不实现 `Expanded` 主轴剩余空间分配）；若需要按钮等宽填满整行，请改用 `Row` + `ui.expanded(...)`。

---

## 相关组件

- [`Button`](button.md) —— `ButtonGroup` 最常编排的命令按钮成员
- [`ToggleGroup`](toggle_group.md) —— 协调一组 `Toggle` 的选中态与方向键漫游
- [布局容器](layout_containers.md) —— `Row`、`Column`、`Flex`、`Wrap` 等通用布局原语

---

## 已知边界

- **`attached`（相邻按钮共边拼接、仅外侧两角圆角）刻意未实现**：当前主题配方与 `BoxPainter` 模型由每个子按钮独立解析圆角并绘制完整闭合描边，父容器既不应对子控件做类型嗅探，也无法在不产生双像素接缝与重叠状态层的前提下抑制相邻边框，因此当前版本仅提供带间距的按钮编组。
- 容器不提供 `Expanded` 弹性分配、交叉轴拉伸对齐或整组 `disabled` 级联属性。
- `metrics.padding_x` 在纵向模式（`LayoutAxis::vertical`）下同样作用于主轴（上下）两端，且无独立的交叉轴内边距字段。
