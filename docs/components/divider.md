# Divider

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。

<!-- TODO: 一句话说明 Divider 解决什么问题（水平/垂直分隔线与线型）。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`Divider`） |
| 需要整体边框与背景包裹一组内容 | 改用 [`Card`](card.md) / [`Surface`](surface.md) |

## 快速开始

<!-- TODO: 最小可运行示例（优先 `ui.make<widget::Divider>()`）。 -->

```cpp
// TODO
```

## 外观与变体

提供方向枚举 `Divider::Orientation` 与线型枚举 `Divider::Pattern`：

| 枚举 | 可选值与默认 | 说明 |
| --- | --- | --- |
| `Divider::Orientation` | `horizontal`（默认） / `vertical` | 水平或垂直分隔 |
| `Divider::Pattern` | `solid`（默认） / `dashed` / `double_line` / `double_dashed` | 实线、虚线、双实线、双虚线 |
| `dash_length` | 默认 `0.0F`（`<= 0` 时取 `thickness * 4.0F`） | 虚线段长与段间距（相等） |

## 公开 API

头文件：`nandina/widget/divider.hpp`（`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `Divider::create(theme = default_theme())` | 工厂入口 |
| `ui.make<Divider>()` | 声明式入口（通过 `.configure(...)` 设置方向与线型） |
| `set_orientation(Divider::Orientation)` / `orientation()` | 设置或查询水平/垂直方向 |
| `set_pattern(Divider::Pattern)` / `pattern()` | 设置或查询线型 |
| `set_dash_length(float)` / `dash_length()` | 设置或查询虚线段长（非有限抛 `std::invalid_argument`） |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(DividerRecipeRule)` / `resolved_style()` | 主题、实例覆盖与解析样式 |

## 槽位与组合

无槽位（纯展示叶子控件）。

## 事件与绑定

纯展示组件，无用户交互事件。

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| Tab / 键盘 / 指针 | 纯展示控件，不可聚焦，不消费输入事件 |

## 无障碍语义

- `role`：`semantics::Role::separator`
- `state`：`focusable = false`

<!-- TODO: 补充分隔线在辅助技术中的说明。 -->

## 主题与覆盖

配方类型：`theme::DividerRecipe` / `theme::DividerRecipeRule` / `theme::ResolvedDividerStyle`（`default_divider_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `color` | `border` | 线条颜色 |
| `thickness` | `border_thin`（`1.0F`） | 单线粗细 |
| `preferred_length` | `0.0F` | 主轴无界约束时的回退长度 |

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

<!-- TODO: 补充真实踩过的坑（例如无界主轴下 `preferred_length = 0` 会测成 0，需显式约束或 stretch）。 -->

- <!-- TODO -->

## 相关组件

- [`Card`](card.md) —— 带边框/背景的内容容器
- [`Surface`](surface.md) —— 布局与绘制原语

## 已知空白

- `preferred_length` 默认 `0.0F`，在无界主轴约束下需由父容器拉伸或显式给尺寸/覆盖。
- `double_line` / `double_dashed` 在中心两侧各偏移 `±thickness` 绘制两条线，但测量仍按单倍 `thickness` 计算交叉轴尺寸。
