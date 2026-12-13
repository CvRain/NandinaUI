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
| `ui.make<Tabs>(labels, selected = 0)` | 声明式入口；支持 `.on_change(...)`、`.disabled(bool)`、`.tab_disabled(index, bool)` |
| `ui.make<Tabs>(Signal<int>& selected, labels)` | 双向绑定声明式入口（同步 `set_selected_index` 与 `selection_changed`） |
| `set_labels(std::vector<std::string>)` / `label_count()` / `label(std::size_t)` | 替换列表时清空所有单项禁用标记，保留整栏禁用状态，选中下标夹取到新范围 |
| `set_tab_disabled(std::size_t index, bool disabled)` / `tab_disabled(std::size_t index) const` | 设置或查询单项禁用标记，默认 `false`，独立于整栏禁用。越界写入忽略，越界查询返回 `false` |
| `set_selected_index(int)` / `selected_index()` / `selected_label()` | 静默设置（夹取至合法范围，允许选中禁用项，无动画）或查询当前选中下标/文案 |
| `select(int)` | 带指示条动画（`motion.medium_duration = 0.20F`）切换选中项并触发事件（先夹取下标，整栏或目标项禁用、选中值未变化时不操作） |
| `set_disabled(bool)` / `disabled()` | 禁用状态（禁用时清除悬停与焦点） |
| `set_on_change(std::function<void(int)>)` / `selection_changed()` | 选中下标变化回调与 `const reactive::Event<int>&` |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(TabsRecipeRule)` / `visual_state()` / `resolved_style()` | 主题、实例覆盖与解析样式 |
| `set_text_pipeline(...)` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | 文本布局管线配置 |

## 槽位与组合

无槽位（标签文本以 `std::vector<std::string>` 传入，内部以 `primitives::Text` 绘制）；内容区需由调用方按 `selected_index` 自行切换（例如配合 `IfRegion`）。

## 事件与绑定

- 回调：`set_on_change(std::function<void(int)>)` 或 builder `.on_change(...)`。
- 响应式事件：`selection_changed()`（`const reactive::Event<int>&`）。
- 双向绑定使用 `ui.make<widget::Tabs>(selected_signal, labels)`。Signal 写入与 `set_selected_index()` 一样可以静默同步到禁用项。选中值变化时立即停止旧指示条动画并对齐新目标。
- 禁用当前标签时保留选中值和指示条。修改禁用状态不会触发 `on_change` 或 `selection_changed`。

<!-- TODO: 补充响应式内容面板联动示例。 -->

## 键盘与指针行为

内部使用 `RovingFocus`（`RovingMovement::selection_only`、`RovingOrientation::horizontal`、默认循环）。

| 输入 | 行为 |
| --- | --- |
| Tab | 整栏启用且至少有一个可用项时，焦点落在 `Tabs` 上 |
| Left / Right | 从选中下标出发，循环切换到上一个或下一个可用项（支持 repeat） |
| Home / PageUp | 跳至首个可用标签 |
| End / PageDown | 跳至末个可用标签 |
| Up / Down | 不处理 |
| 字符输入（非空格 ASCII） | 仅在可用标签中作大小写不敏感前缀匹配（`0.5F` s 超时） |
| 指针左键 | 按下时激活命中的可用标签，禁用项占用自己的区域 |
| 整栏禁用或全部标签禁用 | 释放焦点，忽略指针、键盘与文本输入，恢复可用项后可再次聚焦 |

`hit_index` 与语义子节点使用同一组边界。每个单元占标签栏全高，水平区间左闭右开。
首项包含左内边距，末项包含右内边距，相邻文字之间的间距平分，中点归右项。
单元止于控件右缘，拉伸超出自然宽度的空白不触发切换。文字、选中背景和指示条仍按原位置绘制。

清空标签或禁用最后一个可用项时，先更新选中值、标签和语义子节点，再分发失焦事件。
当选中项禁用且仍有可用项时，键盘焦点提示环画在标签栏上。切换到可用项后，提示环跟随该项。

## 无障碍语义

- `role`：`semantics::Role::tab_list`（根容器）与逐项子 `semantics::Role::tab` 节点
- 根容器的 `label` 为 `selected_label()`，`value` 为 `std::to_string(selected_index())`。
  整栏禁用或非空列表全部禁用时，`state.disabled` 为真。空列表或禁用时不可聚焦，`actions` 为 `none`。
- 可聚焦时根容器支持 `focus | increment | decrement | set_value`。步进跳过禁用项，到边界保持原选择，不循环。
  `set_value` 沿用整数解析和下标夹取规则，目标禁用时返回 `false`。
- 每个 `Role::tab` 子节点的边界与命中区一致，指针由根容器处理。子节点的 `label` 为对应文案，
  `state.selected` 跟随选中值。整栏或该项禁用时，子节点 `state.disabled` 为真，`focused` 为假且无动作。
  可用项支持 `Action::activate`，其中选中项在根容器持有焦点时标记为 `focused`。
- 子标签的 `collection.pos_in_set` 为标签下标加 1，`collection.set_size` 为 `label_count()`，`level` 为 0（禁用项仍参与计数，替换标签列表时同步更新）。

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

单项禁用时，`label` 或 `label_selected` 的文字透明度乘以主题 `opacity_disabled`（默认 `0.45F`）。
整栏禁用时只应用整栏配方，避免重复衰减。两种禁用均先处理透明度，再应用实例 `set_override()` 中指定的文字颜色。
单项禁用本身不改变度量。聚焦、失焦或整栏禁用切换时，若实际字体度量、间距、内边距或最小高度变化，
则重新布局并同步命中区和语义边界。仅颜色变化时无需重排。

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
- 暂不支持溢出滚动或 RTL 方向键反转。
