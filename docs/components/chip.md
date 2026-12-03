# Chip

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。

<!-- TODO: 一句话说明 Chip（胶囊标签与可选移除动作）解决什么问题，以及与 Badge / Toggle 的分界。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`Chip`） |
| 不可交互的静态状态/分类徽章 | 改用 [`Badge`](badge.md) |
| 需要按下切换选中状态的开关按钮 | 改用 [`Toggle`](toggle.md) |

## 快速开始

<!-- TODO: 最小可运行示例（优先 `ui.make<widget::Chip>("标签", true)`）。 -->

```cpp
// TODO
```

## 外观与变体

无独立语义变体或视觉状态枚举；通过布尔开关 `removable`（默认 `false`）控制是否显示右侧关闭图标并启用移除交互。

## 公开 API

头文件：`nandina/widget/chip.hpp`（`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `Chip::create(text, removable = false, theme = default_theme())` | 工厂入口 |
| `ui.make<Chip>(text, removable = false)` | 声明式入口；支持 `.text(std::string)` |
| `set_text(std::string)` / `text()` | 设置或查询标签文本（单行截断） |
| `set_removable(bool)` / `removable()` | 开启或关闭移除图标与可聚焦移除交互 |
| `set_on_remove(std::function<void()>)` / `removed()` | 移除回调与 `const reactive::Event<>&`（仅触发通知，不自动从父节点摘除自身） |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(ChipRecipeRule)` / `resolved_style()` | 主题、实例覆盖与解析样式 |
| `set_text_pipeline(...)` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | 文本布局管线配置 |

## 槽位与组合

无槽位（内部持有单个离树 `primitives::Text`）。

## 事件与绑定

- 移除回调：`set_on_remove(std::function<void()>)`（通过 `.configure(...)` 配置）。
- 响应式事件：`removed()`（`const reactive::Event<>&`）。

<!-- TODO: 补充移除标签并更新数据集合的示例。 -->

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| Tab | 仅在 `removable() == true` 时可聚焦 |
| Enter / Space / Backspace / Delete | `removable() == true` 且非 repeat 按下时触发 `on_remove` 与 `removed()` |
| 指针左键 | `removable() == true` 且命中右侧关闭热区（边长 `style.metrics.height * 0.4F`，默认 `28.0F * 0.4F`）时触发移除；点击文本区域不触发 |
| `removable() == false` 时 | 不可聚焦，忽略所有键鼠事件 |

## 无障碍语义

- `role`：`removable() ? semantics::Role::button : semantics::Role::generic`
- `label`：当前 `text()`
- `state`：`focusable = removable()`，`focused`
- `actions`：`removable() ? semantics::Action::activate : semantics::Action::none`

<!-- TODO: 补充无障碍实践说明。 -->

## 主题与覆盖

配方类型：`theme::ChipRecipe` / `theme::ChipRecipeRule` / `theme::ResolvedChipStyle`（`default_chip_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `container` | `fill = secondary`，无边框，`radius = radius_full`（`9999.0F`） | 胶囊底板 |
| `label` | `secondary_foreground`、`TypographyRole::label`（14 px） | 标签文本 |
| `remove_color` | `muted_foreground` | 右侧关闭图标颜色 |
| `focus` | `ring` / `border_focus_ring`（`2.0F`） | 焦点环 |
| `metrics` | `height = 28.0F`、`padding_x = 8.0F`、`gap = 6.0F`、`min_height = 24.0F` | 尺寸与内边距 |

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

<!-- TODO: 补充真实踩过的坑（例如 `Chip` 触发移除事件后不会自动把自己从父容器删除）。 -->

- <!-- TODO -->

## 相关组件

- [`Badge`](badge.md) —— 轻量状态与分类徽章
- [`Toggle`](toggle.md) —— 可切换开关按钮
- [`Button`](button.md) —— 语义操作按钮

## 已知空白

- 无 `disabled` 状态、无悬停/按下视觉态、不支持可勾选/可选中模式。
- `semantics_properties()` 在可移除时声明了 `Action::activate`，但当前未覆写 `on_semantics_action()`。
- `set_removable(false)` 尚未主动清除已持有的焦点状态。
