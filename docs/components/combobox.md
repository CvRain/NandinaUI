# Combobox

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。
> 条目模型与浮层键盘约定见 [菜单族条目模型](../engineering/menu_model.md) 与 [选择与导航的键盘模型](selection_and_navigation.md)。

<!-- TODO: 一句话说明 Combobox（组合 TextField 与 Popover 的可筛选下拉选择框，可选自由文本）解决什么问题。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`Combobox`） |
| 选项较少且不需要输入筛选 | 改用 [`Select`](select.md) |
| 模态居中搜索并执行命令动作 | 改用 [`CommandPalette`](command_palette.md) |
| 纯单行文本输入（无候选项列表） | 改用 [`TextField`](text_field.md) |

## 快速开始

<!-- TODO: 最小可运行示例（`ui.make<widget::Combobox>(items, "", "搜索选项...")`）。 -->

```cpp
// TODO
```

## 外观与变体

复用 `MenuItem` 作为候选项列表（自动过滤掉 `separator`/`label`，保留 `disabled` 项可见可聚焦但不可激活）；视觉状态为 `theme::ComboboxVisualState`（优先级 `disabled > focused > normal`）：

| 状态 | 说明 |
| --- | --- |
| `normal` | 默认态（输入框样式同步覆写到内部 `TextField`） |
| `focused` | 启用焦点环（`border_focus_ring = 2.0F`） |
| `disabled` | 禁用态（同时禁用内部 `TextField`、关闭弹层，并将输入框底/边框/文本与占位文本 alpha 乘 `opacity_disabled = 0.45F`） |

## 公开 API

头文件：`nandina/widget/combobox.hpp`（`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `Combobox::create(items = {}, value = {}, placeholder = {}, theme = default_theme())` | 工厂入口 |
| `ui.make<Combobox>(items = {}, value = {}, placeholder = {})` | 声明式入口（自动注入 `OverlayHost`）；支持 `.text(std::string)`、`.placeholder(std::string)`、`.on_change(...)`、`.disabled(bool)` |
| `set_items(std::vector<MenuItem>)` / `items()` / `item_count()` / `filtered_ids()` | 按标签做大小写不敏感的子串匹配。遍历场景树期间替换条目时，可见列表在树变更提交时更新 |
| `set_text(std::string)` / `text()` | 静默设置（若恰好匹配某可激活条目 `label` 则同步 `selected_id()`）或查询输入框文本 |
| `set_placeholder(std::string)` / `placeholder()` | 设置或查询输入框占位文案（亦作无障碍 `label`） |
| `selected_id()` / `set_selected_id(std::string_view)` / `clear_selection()` | 查询、静默选中（未知或不可激活返回 `false`）或清空选择与文本。同名项优先保留仍可激活且标签匹配的已选 ID |
| `set_allow_custom_value(bool)` / `allow_custom_value()` | 是否允许保留未匹配任何条目的自由文本（默认 `false`） |
| `open()` / `close()` / `is_open()` / `active_index()` | 开合候选浮层及查询当前过滤列表中的高亮下标（无高亮为 `-1`） |
| `set_max_list_height(float)` / `max_list_height()` | 候选列表视口最大高度（默认 `320.0F`；`0` 只受屏幕可用空间限制；负数/非有限抛 `std::invalid_argument`） |
| `set_on_change(std::function<void(std::string_view text, std::string_view id)>)` / `item_selected()` / `set_on_close(std::function<void()>)` | 变更回调（按 `(text, id)` 去重）、选中事件（`const reactive::Event<std::string>&`）与关闭回调 |
| `set_disabled(bool)` / `disabled()` | 禁用态（默认 `false`，禁用时关闭弹层） |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(ComboboxRecipeRule)` / `visual_state()` / `resolved_style()` | 主题、实例覆盖与解析样式 |

## 槽位与组合

无槽位（内部组合单个 `Popover` 子节点，以隐藏语义的 `TextField` 为触发器、内部 `ComboboxListSurface` 为候选列表内容）。

## 事件与绑定

- 变更回调：`set_on_change(std::function<void(std::string_view text, std::string_view id)>)` 或 builder `.on_change(...)`。
- 选中事件：`item_selected()`（`const reactive::Event<std::string>&`，携带条目 `id`）。
- 关闭回调：`set_on_close(std::function<void()>)`。回调可以释放最后一个外部引用。

<!-- TODO: 补充严格匹配模式与 `allow_custom_value(true)` 模式的事件处理示例。 -->

## 键盘与指针行为

键盘焦点停留在内部 `TextField` 上（打开弹层时 `Combobox` 将焦点从 `FocusScope` 交回输入框），`Combobox::on_input_capture` 在 `TextField` 之前截获导航与提交按键：

| 输入 | 行为 |
| --- | --- |
| Tab | 聚焦内部输入框 |
| `Alt+Down` / `Alt+Up` | 显式打开 / 关闭弹层（不移动高亮） |
| `Down` / `Up` | 关闭时打开并分别高亮首/末项；打开时在过滤列表中上下移动高亮 |
| `Home` / `End` / `PageUp` / `PageDown` | 打开时在候选列表跳转（PageUp/PageDown 按视口高度翻页并 reveal；整表可见时落首/末项）；关闭时透传给内部 `TextField` 移动光标 |
| `Enter` | 打开时激活当前高亮项并关闭；关闭时提交精确匹配项（或 `allow_custom_value() == true` 时提交自由文本） |
| `Space` | 截获键码防止 `Popover` 误切换开关，空格字符仍经 `TextInputEvent` 写入输入框 |
| `Escape` | 打开时关闭弹层；关闭时继续冒泡给外层（如 `Dialog`） |
| 可打印字符 / `Backspace` / 左右键 / 编辑快捷键 | 透传给内部 `TextField` 并实时按文本筛选候选列表（仅携带已提交选中项标签打开时先展示全部选项，开始编辑后才过滤） |
| 指针点击输入框 / 候选项 / 外部 | 点击输入框切换弹层、定位光标并保持输入焦点；点击候选项激活并关闭；点击外部关闭并按 `allow_custom_value` 处理未匹配文本 |
| disabled 时 | 内部输入框禁用、`open()` 为 no-op、`on_input_capture` 忽略输入 |

## 无障碍语义

- `role`：`semantics::Role::combobox`（内部 `TextField` 从语义树隐藏，由 `Combobox` 统一暴露）
- `label`：当前 `placeholder()`
- `value`：当前 `text()`
- `state`：`focusable = !disabled()`、`focused`、`disabled`、`expanded = is_open()`（结构化展开态；`checked` 只属于可勾选控件）
- `actions`：`disabled() ? Action::none : (Action::focus | Action::set_value | Action::activate)`；已覆写 `on_semantics_action()`（`activate` 打开弹层，`set_value` 静默调用 `set_text()`）；`Action::focus` 经 `focus_delegate()` 落到内部 `TextField`
- 候选行（`list_item`）各自实现 `on_semantics_action(Action::activate)`，复用与点击/回车相同的选中路径；禁用行不声明 action
- 候选行的 `collection.pos_in_set` 从 1 开始，`collection.set_size` 为当前过滤后的候选总数，包含禁用项和滚动视口外的候选，`level` 为 0。

<!-- TODO: 补充无障碍实践说明。 -->

## 主题与覆盖

配方类型：`theme::ComboboxRecipe`（含 `ComboboxMetrics`）/ `theme::ComboboxRecipeRule` / `theme::ResolvedComboboxStyle`（`default_combobox_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `input` | `fill = background`、`border = input`（`1.0F`）、`radius = radius_md`（`8.0F`） | 同步覆写到内部输入框外壳 |
| `value` / `placeholder` / `option` | `foreground` / `muted_foreground` / `foreground`（`TypographyRole::label` 14 px） | 输入文本、占位文本与候选项文本 |
| `selection` / `disabled_label` / `hover_fill` / `focus_fill` | `selection` / `muted_foreground` / `muted` / `accent` | 选区、禁用项与候选高亮色 |
| `focus` | `ring` / 默认 `0.0F`（`focused` 规则设为 `2.0F`） | 焦点环 |
| `metrics` | `height = 36.0F`、`padding_x = 12.0F`、`preferred_width = 200.0F`、`gap = 8.0F`、`item_height = 32.0F`、`list_padding_x/y = 4.0F`、`item_radius = 6.0F`、`min_width = 160.0F` | 输入框与候选列表度量 |

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

<!-- TODO: 补充真实踩过的坑（例如严格模式下关闭弹层时未匹配文本的回退逻辑、`active_index()` 是过滤后下标而非原 `items()` 下标等）。 -->

- <!-- TODO -->

## 相关组件

- [`Select`](select.md) —— 不可输入的静态下拉单选框
- [`TextField`](text_field.md) —— 单行文本输入框
- [`CommandPalette`](command_palette.md) —— 模态命令搜索面板
- [`Popover`](popover.md) —— 底层非模态浮层容器

## 已知空白

- 过滤列表中的 `separator` / `label` 分组条目会被跳过不显示；子菜单（`submenu`）不在下拉列表内展开。
- 候选浮层不做行虚拟化/可见滚动条；长列表在视口内滚动（过滤变化后 Popover 会重新测量高度与命中框）。
- 展开态已迁移到结构化 `state.expanded`，不再借 `state.checked`；依赖旧映射的读屏适配需同步。
