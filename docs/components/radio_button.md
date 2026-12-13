# RadioButton / RadioGroup

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。
> 组内键盘漫游模型见 [选择与导航的键盘模型](selection_and_navigation.md)。

<!-- TODO: 一句话说明 RadioButton 与 RadioGroup（共享互斥协调对象，非场景节点）解决什么问题，以及与 Checkbox / ToggleGroup / Select 的分界。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`RadioButton` + `RadioGroup`） |
| 独立布尔开/关，可多选 | 改用 [`Checkbox`](checkbox.md) / [`Switch`](switch.md) |
| 按钮外观的单选/多选工具条 | 改用 [`ToggleGroup`](toggle_group.md) |
| 选项较多需折叠为下拉菜单 | 改用 [`Select`](select.md) |

## 快速开始

<!-- TODO: 最小可运行示例（`RadioGroup::create()` + 多个 `ui.make<widget::RadioButton>(label, group)`）。 -->

```cpp
// TODO
```

## 外观与变体

无独立语义变体枚举；视觉状态为 `theme::RadioButtonVisualState`（搭配 `checked` 布尔状态）：

| 状态 | 默认规则表现 |
| --- | --- |
| `normal`（未选中） | 透明底、`input` 边框（`1.0F`）、`radius_full` |
| `normal`（选中） | `primary` 边框 + `primary` 实心圆点（半径 `box_size * 0.25F`） |
| `hovered` / `pressed`（未选中） | 指示器填充叠加 `primary` + `opacity_hover_overlay`（`0.10F`） / `opacity_pressed_overlay`（`0.16F`） |
| `focused` | 开启焦点环（`border_focus_ring = 2.0F`） |
| `disabled` | 禁用态（`indicator`、`dot`、`label` alpha 乘 `opacity_disabled = 0.45F`） |

焦点环独立按 `RadioButtonVisualState::focused` 规则解析：鼠标悬停/按下不会让已聚焦选项的
焦点环消失（与 Switch / Checkbox / Slider / Toggle 同一约定）。

## 公开 API

头文件：`nandina/widget/radio_button.hpp`（`RadioButton` 继承 `primitives::Pressable`）与 `nandina/widget/radio_group.hpp`（`RadioGroup` 为非节点协调对象）。

### `RadioButton`

| 成员 | 说明 |
| --- | --- |
| `RadioButton::create(label, group = nullptr, theme = default_theme())` | 工厂入口 |
| `ui.make<RadioButton>(label)` / `ui.make<RadioButton>(label, group)` | 声明式入口；支持 `.checked(bool)`、`.disabled(bool)`、`.on_change(...)` 及 `Pressable` 事件 builder |
| `set_label(std::string)` / `label()` | 设置或查询单行标签文本 |
| `set_checked(bool)` / `checked()` | 静默设置（不通知 `RadioGroup` 也不触发事件）或查询选中态 |
| `select()` | 非禁用时经 `group->select(this)`（或单独置真）选中，由 `false -> true` 时触发 `on_change(true)` 与 `checked_changed(true)` |
| `set_group(std::shared_ptr<RadioGroup>)` / `group()` | 切换或查询所属单选组（析构时自动从组注销） |
| `set_disabled(bool)` / `disabled()` | 继承自 `Pressable` |
| `set_on_change(std::function<void(bool)>)` / `checked_changed()` | 选中态变化回调与 `const reactive::Event<bool>&` |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(RadioButtonRecipeRule)` / `visual_state()` / `resolved_style()` | 主题、实例覆盖与解析样式 |
| `set_text_pipeline(...)` / `text_pipeline()` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | 文本布局管线配置 |

### `RadioGroup`

| 成员 | 说明 |
| --- | --- |
| `RadioGroup::create()` | 创建共享单选协调器（无独立 `ComponentTraits`） |
| `register_radio(RadioButton*)` / `unregister_radio(RadioButton*)` | 由构造、析构及 `set_group` 自动维护注册顺序。只接受 `radio->group()` 指向本组的注册请求，独立或跨组注册无效。切换归属请调用 `set_group` |
| `select(RadioButton*)` / `selected()` / `selected_index()` | 互斥选中已注册且非禁用的成员（`nullptr`、未注册或 `disabled()` 为 no-op）、查询当前选中指针或索引（无选中返回 `-1`） |
| `move_focus(RadioButton* from, int direction)` | 组内方向键漫游（`-1` 上一项 / `+1` 下一项，按实时 `!disabled()` 过滤已注册成员循环移动焦点并同步选中；无可用成员返回 `false`） |
| `handle_key(RadioButton* from, const scene::KeyEvent&)` | 组内键盘导航入口（方向键 / Home / End / PageUp / PageDown），由 `RadioButton::on_input` 转发；非导航键返回 `false` |
| `handle_text(RadioButton* from, const scene::TextInputEvent&)` / `handle_text(std::string_view)` | 组内 typeahead 入口：按成员 `label()` 前缀跳转焦点并同步选中，跳过 `disabled()` 成员；空组或无匹配不改变焦点并返回 `false` |
| `advance_time(float dt)` / `typeahead_buffer()` | 推进 typeahead 缓冲超时（由持焦点的 `RadioButton::on_process(dt)` 自动转发）或查询当前缓冲 |
| `selection_changed()` | `const reactive::Event<int>&`（当前选中索引变化事件） |

## 槽位与组合

无槽位。多个 `RadioButton` 可自由放入 `Column` / `Row` 等任意布局容器，通过共享同一个 `std::shared_ptr<RadioGroup>` 协调互斥与方向键漫游。

## 事件与绑定

- 单个选项：`set_on_change(std::function<void(bool)>)` / `checked_changed()`。
- 整组索引：`group->selection_changed()`（`const reactive::Event<int>&`）。

<!-- TODO: 补充 `RadioGroup::selection_changed()` 与外部状态同步示例。 -->

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| Tab | 聚焦可交互的 `RadioButton` |
| Enter / Space | 继承自 `Pressable`：激活并调用 `select()` |
| Left / Up | 属于 `RadioGroup` 时跳过 `disabled()` 成员循环移动焦点并选中上一个可用成员（支持 repeat） |
| Right / Down | 属于 `RadioGroup` 时跳过 `disabled()` 成员循环移动焦点并选中下一个可用成员（支持 repeat） |
| Home / End | 跳到首个 / 最后一个可用成员（跳过 `disabled()`），焦点与选中一起移动 |
| PageUp / PageDown | 无可见项高度信息，语义等价于 Home / End |
| 输入文字 | 属于 `RadioGroup` 时按成员 `label()` 前缀执行大小写不敏感 typeahead，跳过 `disabled()` 成员并同步移动焦点与选中；无匹配不改变焦点，缓冲超时由持焦点成员 `on_process(dt)` 推进 |
| 指针左键 | 点击激活并调用 `select()`（再次点击已选中项不取消选中） |
| disabled 时 | 不可聚焦，不响应指针、激活与方向按键，`RadioButton::select()` / `RadioGroup::select()` 均为 no-op |

## 无障碍语义

- `role`：`semantics::Role::radio`
- 组内成员按注册顺序从 1 开始报告 `collection.pos_in_set`，`collection.set_size` 为注册成员总数（含禁用项），`level` 为 0。加入或退出组时同步更新组内其他成员，独立单选项的三个字段均为 0。
- `label`：当前 `label()`
- `state`：`focusable = !disabled()`、`focused`、`disabled`、`checked`
- `actions`：`disabled() ? Action::none : (Action::activate | Action::focus)`；已覆写 `on_semantics_action()` 支持 `Action::activate`

<!-- TODO: 补充 `radiogroup` 容器语义实践说明。 -->

## 主题与覆盖

配方类型：`theme::RadioButtonRecipe` / `theme::RadioButtonRecipeRule` / `theme::ResolvedRadioButtonStyle`（`default_radio_button_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `indicator` | 透明底、`input` 边框（`1.0F`）、`radius_full` | 外圆指示器 |
| `dot` | `primary` | 选中时中心圆点（半径 `box_size * 0.25F`） |
| `label` | `foreground`、`TypographyRole::label`（14 px） | 单行标签文本 |
| `focus` | `ring` / 默认 `0.0F`（`focused` 规则设为 `2.0F`） | 焦点环 |
| `metrics` | `box_size = 16.0F`、`gap = spacing_sm`（`8.0F`）、`min_height = 32.0F` | 指示器直径、间距与最小高度 |

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

<!-- TODO: 补充真实踩过的坑（例如 `set_checked(true)` 是静默写入，不会触发 `RadioGroup` 互斥取消其他项）。 -->

- <!-- TODO -->

## 相关组件

- [`Checkbox`](checkbox.md) —— 独立布尔复选框
- [`Switch`](switch.md) —— 即时拨动开关
- [`ToggleGroup`](toggle_group.md) —— 按钮式单选/多选组
- [`Select`](select.md) —— 下拉单选框

## 已知空白

- `RadioGroup` 不是场景树节点，不自动在无障碍树中生成 `radiogroup` 容器节点。
- 成员顺序按 `register_radio()` 注册顺序决定，与视觉排布不一致时需确保创建/加入顺序与布局一致。
