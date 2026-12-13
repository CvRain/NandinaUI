# Select

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。

<!-- TODO: 一句话说明 Select（下拉单选框）解决什么问题，以及与 Combobox / DropdownMenu / RadioButton 的分界。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`Select`） |
| 选项较多且需要输入过滤或允许自定义文本 | 改用 [`Combobox`](combobox.md) |
| 触发命令动作/勾选/子菜单的弹出菜单 | 改用 [`DropdownMenu`](dropdown_menu.md) |
| 少量固定选项且希望直接全部平铺可见 | 改用 [`RadioButton`](radio_button.md) |

## 快速开始

<!-- TODO: 最小可运行示例（优先 `ui.make<widget::Select>(selected_signal, options)`）。 -->

```cpp
// TODO
```

## 外观与变体

无独立语义变体枚举；视觉状态为位掩码 `theme::SelectVisualState`（支持 `operator|` 组合）：

| 状态 | 说明 |
| --- | --- |
| `normal` | 默认状态（0） |
| `focused` | 获得键盘焦点时启用焦点环（`border_focus_ring = 2.0F`） |
| `disabled` | 禁用态（`container` / `value` / `placeholder` alpha 乘 `opacity_disabled = 0.45F`） |
| `hovered` | 指针悬停在触发框上（默认 `accent` 底 + `ring` 边框） |
| `pressed` | 指针按下（在 hover 底上再叠 `opacity_pressed_overlay`） |

## 公开 API

头文件：`nandina/widget/select.hpp`（`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `Select::create(options = {}, theme = default_theme())` | 工厂入口 |
| `ui.make<Select>(options, selected = 0)` | 声明式入口（自动注入 `OverlayHost`）；支持 `.on_change(...)`、`.disabled(bool)` |
| `ui.make<Select>(Signal<int>& selected, options)` | 双向绑定声明式入口（同步 `set_selected_index` 与 `selection_changed`） |
| `set_options(std::vector<std::string>)` / `option_count()` / `option(std::size_t)` | 设置或查询字符串选项列表；无选中态在替换选项后保持无选中，清空选项强制无选中。打开时替换选项会同步翻页使用的视口高度 |
| `set_placeholder(std::string)` / `placeholder()` | 无选中时的占位文本（触发字段显示，并作为无障碍 label） |
| `set_selected_index(int)` / `selected_index()` / `selected_label()` | 静默设置（`-1` 清空；其他值夹取至合法范围）或查询；构造时若有选项默认选首项以保持兼容 |
| `has_selection()` / `clear_selection()` | 是否有选中；静默清空选中并回到 placeholder 态（不触发事件） |
| `set_max_list_height(float)` / `max_list_height()` | 弹出列表视口最大高度（默认 `320.0F`；`0` 表示只受屏幕可用空间限制；负数/非有限抛 `std::invalid_argument`） |
| `select(int)` | 非禁用时关闭弹层、更新下标；相对打开前已提交下标（关闭态下为当前下标；无选中按 `-1` 计）变化时触发一次 `on_change` 与 `selection_changed` |
| `open()` / `close()` / `is_open()` | 弹出或收起选项浮层（禁用时 `open()` 为 no-op；`open()` 记录已提交下标，未提交预览在 `close()` / 失焦 / 禁用 / 离树时静默回退；无选中打开时预览首项，取消后回到 placeholder） |
| `set_disabled(bool)` / `disabled()` | 禁用态（禁用时关闭弹层并释放焦点） |
| `set_on_change(std::function<void(int)>)` / `selection_changed()` | 选中下标变更回调与 `const reactive::Event<int>&` |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(SelectRecipeRule)` / `visual_state()` / `resolved_style()` | 主题、实例覆盖与解析样式 |
| `set_text_pipeline(...)` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | 文本布局管线配置 |

## 槽位与组合

无槽位（选项为 `std::vector<std::string>`）。有 `OverlayHost` 时通过 `DismissLayer` 将弹出面板挂到 `OverlayLevel::popup`（嵌套浮层内自动抬升为 `nested_popup`）；无 `OverlayHost` 时回退为树内直接绘制（`z_index_hint() = 1`）。

## 事件与绑定

- 回调：`set_on_change(std::function<void(int)>)` 或 builder `.on_change(...)`。
- 响应式事件：`selection_changed()`（`const reactive::Event<int>&`）。
- 双向绑定：`ui.make<widget::Select>(selected_signal, options)`。

<!-- TODO: 补充双向绑定示例。 -->

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| Tab | `!disabled() && option_count() > 0` 时可聚焦；失焦自动关闭弹层并静默回退未提交预览 |
| Enter / Space | 关闭时打开弹层；打开时以当前预览项调用 `select(...)` 提交并关闭（相对打开前已提交下标变化时触发一次 `on_change` 与 `selection_changed`） |
| Escape | 打开时关闭弹层并静默回退至打开前已提交下标 |
| Up / Down / Home / End | 打开时经 `RovingFocus` 更新预览高亮项并滚动进视口（不触发变更事件） |
| PageUp / PageDown | 打开时按 `max(1 行高, 视口高度 - 行高)` 翻页并同步预览高亮；整表可见时落到首/末项；在 `RovingFocus` 之前拦截 |
| 关闭态 Up / Down | 无选中时 Down 选中首项、Up 选中末项（有选中时仍只打开弹层，不移动） |
| 字符输入（非空格 ASCII） | 打开时前缀 typeahead 预览匹配（`0.5F` s 超时，不触发变更事件） |
| 指针左键 | 点击触发器切换开关（打开态点击触发器或浮层外关闭并静默回退未提交预览）；点击选项行调用 `select(index)` 提交 |
| 指针滚轮 | 打开时在列表视口内滚动（始终消费事件；选项 hover 高亮不改变预览下标） |
| disabled 时 | 不可聚焦，`open()` / `select()` 为 no-op，忽略键鼠事件 |

## 无障碍语义

- `role`：`semantics::Role::combobox`
- 弹出选项由控件直接绘制，没有独立的选项语义节点。根节点的 `collection` 保持全零，当前选择仍由 `label` 和 `value` 表达。
- `label`：有选中时为 `selected_label()`，无选中时为 `placeholder()`
- `value`：有选中时为 `std::to_string(selected_index())`，无选中时为空串
- `state`：`focusable = !disabled() && option_count() > 0`、`focused`、`disabled`、`expanded = is_open()`
- `actions`：`(!disabled() && option_count() > 0) ? (Action::focus | Action::activate | Action::increment | Action::decrement | Action::set_value) : Action::none`；已覆写 `on_semantics_action()`（`activate` 切换弹层开关；`increment`/`decrement` 无选中时分别选首/末项；`set_value` 只接受合法下标的十进制字符串，空串/负数/越界返回 `false`，不借空串清空选中）

<!-- TODO: 补充无障碍实践说明。 -->

## 主题与覆盖

配方类型：`theme::SelectRecipe` / `theme::SelectRecipeRule` / `theme::ResolvedSelectStyle`（`default_select_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `container` | `fill = background`、`border = input`（`1.0F`）、`radius = radius_md`（`8.0F`） | 触发框 |
| `popup` | `fill = popover`、`border = border`（`1.0F`）、`radius = radius_md`（`8.0F`） | 下拉面板 |
| `value` / `placeholder` / `option` / `option_selected` | `foreground` / `muted_foreground` / `foreground` / `accent_foreground`（`TypographyRole::label` 14 px） | 触发框文本、无选中占位文本与选项文本 |
| `option_hover_fill` | `accent` | 选项行 hover 高亮底（与选中态分离） |
| `focus` | `ring` / 默认 `0.0F`（`focused` 规则设为 `2.0F`） | 焦点环 |
| `metrics` | `height = 36.0F`、`padding_x = 12.0F`、`gap = 4.0F`、`min_height = 32.0F`（单选项行高）、`preferred_width = 160.0F` | 触发框与下拉行尺寸 |

默认规则：`hovered` / `pressed` 分别覆盖触发框底色与边框，`focused` 只开启焦点环；`SelectRecipeRule` 可覆盖 `placeholder_color` 与 `option_hover_fill` 等字段。

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

<!-- TODO: 补充真实踩过的坑（例如未提交预览在取消关闭时会静默回退，以及未挂载 OverlayHost 时的树内回退层级）。 -->

- <!-- TODO -->

## 相关组件

- [`Combobox`](combobox.md) —— 可输入筛选的下拉组合框
- [`DropdownMenu`](dropdown_menu.md) —— 命令/勾选/子菜单浮层
- [`RadioButton`](radio_button.md) —— 平铺单选按钮组

## 已知空白

- 弹出列表不做独立滚动条；长列表靠 wheel / 键盘漫游滚动，后续如需可见指示器可基于 `can_scroll_up/down` 增加。
- RTL 下方向键极性沿用共享 `RovingFocus` 的已知空白。
