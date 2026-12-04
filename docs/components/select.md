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

无独立语义变体枚举；视觉状态为 `theme::SelectVisualState`：

| 状态 | 说明 |
| --- | --- |
| `normal` | 默认状态 |
| `focused` | 获得键盘焦点时启用焦点环（`border_focus_ring = 2.0F`） |
| `disabled` | 禁用态（`container` 与 `value` alpha 乘 `opacity_disabled = 0.45F`） |

## 公开 API

头文件：`nandina/widget/select.hpp`（`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `Select::create(options = {}, theme = default_theme())` | 工厂入口 |
| `ui.make<Select>(options, selected = 0)` | 声明式入口（自动注入 `OverlayHost`）；支持 `.on_change(...)`、`.disabled(bool)` |
| `ui.make<Select>(Signal<int>& selected, options)` | 双向绑定声明式入口（同步 `set_selected_index` 与 `selection_changed`） |
| `set_options(std::vector<std::string>)` / `option_count()` / `option(std::size_t)` | 设置或查询字符串选项列表 |
| `set_selected_index(int)` / `selected_index()` / `selected_label()` | 静默设置（夹取至合法范围，默认 `0`）或查询选中下标与文案 |
| `select(int)` | 非禁用时关闭弹层、更新下标；相对打开前已提交下标（关闭态下为当前下标）变化时触发一次 `on_change` 与 `selection_changed` |
| `open()` / `close()` / `is_open()` | 弹出或收起选项浮层（禁用时 `open()` 为 no-op；`open()` 记录已提交下标，未提交预览在 `close()` / 失焦 / 禁用 / 离树时静默回退） |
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
| Up / Down / Home / End / PageUp / PageDown | 打开时经 `RovingFocus`（纵向循环）更新预览高亮项（不触发变更事件） |
| 字符输入（非空格 ASCII） | 打开时前缀 typeahead 预览匹配（`0.5F` s 超时，不触发变更事件） |
| 指针左键 | 点击触发器切换开关（打开态点击触发器或浮层外关闭并静默回退未提交预览）；点击选项行调用 `select(index)` 提交 |
| disabled 时 | 不可聚焦，`open()` / `select()` 为 no-op，忽略键鼠事件 |

## 无障碍语义

- `role`：`semantics::Role::combobox`
- `label`：当前 `selected_label()`
- `value`：`std::to_string(selected_index())`
- `state`：`focusable = !disabled() && option_count() > 0`、`focused`、`disabled`、`expanded = is_open()`
- `actions`：`(!disabled() && option_count() > 0) ? (Action::focus | Action::activate | Action::increment | Action::decrement | Action::set_value) : Action::none`；已覆写 `on_semantics_action()`（`activate` 切换弹层开关，`increment`/`decrement`/`set_value` 切换并提交下标）

<!-- TODO: 补充无障碍实践说明。 -->

## 主题与覆盖

配方类型：`theme::SelectRecipe` / `theme::SelectRecipeRule` / `theme::ResolvedSelectStyle`（`default_select_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `container` | `fill = background`、`border = input`（`1.0F`）、`radius = radius_md`（`8.0F`） | 触发框 |
| `popup` | `fill = popover`、`border = border`（`1.0F`）、`radius = radius_md`（`8.0F`） | 下拉面板 |
| `value` / `option` / `option_selected` | `foreground` / `foreground` / `accent_foreground`（`TypographyRole::label` 14 px） | 触发框文本与选项文本 |
| `focus` | `ring` / 默认 `0.0F`（`focused` 规则设为 `2.0F`） | 焦点环 |
| `metrics` | `height = 36.0F`、`padding_x = 12.0F`、`gap = 4.0F`、`min_height = 32.0F`（单选项行高）、`preferred_width = 160.0F` | 触发框与下拉行尺寸 |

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

- 无占位文案支持、下拉列表不支持内部滚动、下拉选项行无独立悬停底色。
- 无 `hovered` / `pressed` 视觉状态。
