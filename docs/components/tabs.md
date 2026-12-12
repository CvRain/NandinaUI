# Tabs

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。

<!-- TODO: 一句话说明 Tabs 解决什么问题（水平标签栏切换），以及当前不包含内容面板槽位的边界。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`Tabs`） |
| 工具栏风格的开关按钮组 | 改用 [`ToggleGroup`](toggle_group.md) |
| 从下拉列表中选择单个选项 | 改用 [`Select`](select.md) |
| 多页路由导航 | 使用 `NanRouter` + 侧边栏导航 |

## 快速开始

<!-- TODO: 最小可运行示例（优先 `ui.make<widget::Tabs>(selected_signal, labels)`）。 -->

```cpp
// TODO
```

## 外观与变体

无独立语义变体枚举；视觉状态为 `theme::TabsVisualState`：

| 状态 | 说明 |
| --- | --- |
| `normal` | 默认状态 |
| `focused` | 获得键盘焦点时启用焦点环（`border_focus_ring = 2.0F`） |
| `disabled` | 禁用态（`label` / `label_selected` / `indicator` alpha 乘 `opacity_disabled = 0.45F`） |

## 公开 API

头文件：`nandina/widget/tabs.hpp`（`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `Tabs::create(labels = {}, theme = default_theme())` | 工厂入口 |
| `ui.make<Tabs>(labels, selected = 0)` | 声明式入口；支持 `.on_change(...)`、`.disabled(bool)` |
| `ui.make<Tabs>(Signal<int>& selected, labels)` | 双向绑定声明式入口（同步 `set_selected_index` 与 `selection_changed`） |
| `set_labels(std::vector<std::string>)` / `label_count()` / `label(std::size_t)` | 设置或查询标签文案列表 |
| `set_selected_index(int)` / `selected_index()` / `selected_label()` | 静默设置（夹取至合法范围、无动画）或查询当前选中下标/文案 |
| `select(int)` | 带指示条动画（`motion.medium_duration = 0.20F`）切换选中项并触发事件（禁用或未变化时为 no-op） |
| `set_disabled(bool)` / `disabled()` | 禁用状态（禁用时清除悬停与焦点） |
| `set_on_change(std::function<void(int)>)` / `selection_changed()` | 选中下标变化回调与 `const reactive::Event<int>&` |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(TabsRecipeRule)` / `visual_state()` / `resolved_style()` | 主题、实例覆盖与解析样式 |
| `set_text_pipeline(...)` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | 文本布局管线配置 |

## 槽位与组合

无槽位（标签文本以 `std::vector<std::string>` 传入，内部以 `primitives::Text` 绘制）；内容区需由调用方按 `selected_index` 自行切换（例如配合 `IfRegion`）。

## 事件与绑定

- 回调：`set_on_change(std::function<void(int)>)` 或 builder `.on_change(...)`。
- 响应式事件：`selection_changed()`（`const reactive::Event<int>&`）。
- 双向绑定：`ui.make<widget::Tabs>(selected_signal, labels)`。

<!-- TODO: 补充响应式内容面板联动示例。 -->

## 键盘与指针行为

内部使用 `RovingFocus`（`RovingMovement::selection_only`、`RovingOrientation::horizontal`、默认循环）。

| 输入 | 行为 |
| --- | --- |
| Tab | 聚焦整个 `Tabs` 控件（`!disabled() && label_count() > 0` 时可聚焦） |
| Left / Right | 水平循环切换选中标签并触发变化事件（支持 repeat） |
| Home / PageUp | 跳至首个标签 |
| End / PageDown | 跳至末个标签 |
| Up / Down | 不处理 |
| 字符输入（非空格 ASCII） | 大小写不敏感前缀 typeahead 匹配（`0.5F` s 超时） |
| 指针左键 | 命中单个标签文本宽度范围时调用 `select(index)` |
| disabled 时 | 不可聚焦，忽略指针、键盘与文本输入，`select()` 为 no-op |

## 无障碍语义

- `role`：`semantics::Role::tab_list`（根容器）与逐项子 `semantics::Role::tab` 节点
- 根容器：`label` 为当前 `selected_label()`，`value` 为 `std::to_string(selected_index())`，`state` 暴露 `focusable = !disabled && !labels.empty()` / `focused` / `disabled`，`actions` 为 `focus | increment | decrement | set_value`（空列表或禁用时为 `none`）
- 子标签节点：每个标签对应一个非指针拦截的 `Role::tab` 子节点，带独立边界矩形、`label = labels[i]`、`state.{selected, focused, disabled}` 与 `Action::activate`（激活时以 owner-release 安全方式调用 `select(i)`）
- 子标签的 `collection.pos_in_set` 为标签下标加 1，`collection.set_size` 为 `label_count()`，`level` 为 0。替换标签列表时同步更新。

<!-- TODO: 补充无障碍实践说明。 -->

## 主题与覆盖

配方类型：`theme::TabsRecipe` / `theme::TabsRecipeRule` / `theme::ResolvedTabsStyle`（`default_tabs_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `container` | 透明底、无边框、`radius = 0.0F` | 整体栏容器 |
| `selected_background` | 透明底、无边框、`radius = 0.0F` | 选中项背景 |
| `label` | `muted_foreground`、`TypographyRole::label`（14 px） | 未选中标签文本 |
| `label_selected` | `foreground`、`TypographyRole::label`（14 px） | 选中标签文本 |
| `indicator` / `indicator_thickness` | `primary` / `2.0F` | 底部选中指示条 |
| `focus` | `ring` / `2.0F`（基础配方已设为 `2.0F`，仅在聚焦且未禁用时绘制） | 焦点环 |
| `metrics.padding_x` / `metrics.gap` / `metrics.min_height` | `0.0F` / `spacing_lg`（`16.0F`） / `36.0F` | 水平内边距、标签间距与最小高度 |

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

<!-- TODO: 补充真实踩过的坑。 -->

- <!-- TODO -->

## 相关组件

- [`ToggleGroup`](toggle_group.md) —— 按钮式互斥/多选切换组
- [`Select`](select.md) —— 下拉单选框
- [`Breadcrumb`](breadcrumb.md) —— 层级路径导航
- [`Pagination`](pagination.md) —— 页码导航

## 已知空白

- 仅提供标签栏，不包含 tabpanel 内容槽位。
- 不支持单个标签页独立禁用、溢出滚动或 RTL 方向键反转；命中区域仅覆盖标签文本宽度。
