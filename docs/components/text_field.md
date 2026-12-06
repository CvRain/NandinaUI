# TextField

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。
> 输入会话与预编辑契约见 [统一输入、焦点与文本编辑](../engineering/focus_and_input.md)。

<!-- TODO: 一句话说明 TextField（单行文本输入框）解决什么问题，以及与 TextArea / Combobox 的分界。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`TextField`） |
| 需要多行文本编辑或换行 | 改用 [`TextArea`](text_area.md) |
| 输入筛选并从候选项列表中选择 | 改用 [`Combobox`](combobox.md) |
| 仅展示静态或响应式文本 | 改用 [`Label`](label.md) |

## 快速开始

<!-- TODO: 最小可运行示例（优先 `ui.make<widget::TextField>(value_signal, "请输入...")`）。 -->

```cpp
// TODO
```

## 外观与变体

无独立语义变体枚举；视觉状态为位掩码 `theme::TextFieldVisualState`（`focused`/`disabled`/`invalid`/`hovered`/`read_only`，支持 `operator|` 组合），同时支持通过 `set_input_purpose()` 声明平台输入法用途 `scene::TextInputPurpose`：

| 枚举 | 可选值与默认 | 说明 |
| --- | --- | --- |
| `theme::TextFieldVisualState` | `normal`（默认）/ `focused` / `disabled` / `invalid` / `hovered` | 可组合位掩码（`hovered` 切 `accent`/`ring`；`focused` 启焦点环 `2.0F`；`invalid` 切 `error` 边框与焦点环；`disabled` 乘 `0.45F` alpha） |
| `scene::TextInputPurpose` | `text`（默认）/ `password` / `email` / `number` | 会话启动时的输入法提示；`password` 按字素掩码显示为 `•`（`U+2022`） |

## 公开 API

头文件：`nandina/widget/text_field.hpp`（`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `TextField::create(value = {}, placeholder = {}, theme = default_theme())` | 工厂入口 |
| `ui.make<TextField>(value, placeholder)` | 声明式入口（`ComponentTraits<TextField>` 需显式传 `value` 与 `placeholder`）；支持 `.placeholder(std::string)`、`.read_only(bool)`、`.invalid(bool)`、`.on_change(...)`、`.on_submit(...)`、`.disabled(bool)` 及 `.font*` |
| `ui.make<TextField>(Signal<std::string>& value, placeholder)` | 双向绑定声明式入口（同步 `set_value` 与 `value_changed`） |
| `set_value(std::string)` / `value()` | 静默设置（清空撤销栈与组合态，不触发 `on_change` / `value_changed`）或查询原始文本 |
| `set_placeholder(std::string)` / `placeholder()` | 设置或查询单行省略占位文本（亦作无障碍 `label`） |
| `set_read_only(bool)` / `read_only()` | 只读态（默认 `false`，允许聚焦/选区/复制，禁止编辑；视觉为 `muted` 弱化底，与禁用态区分） |
| `set_disabled(bool)` / `disabled()` | 禁用态（默认 `false`，禁用时清除拖拽/悬停并释放焦点） |
| `set_invalid(bool)` / `invalid()` | 校验错误态（默认 `false`） |
| `hovered()` | 查询悬停态（禁用时恒为 `false`） |
| `set_input_purpose(scene::TextInputPurpose)` | 声明平台输入法用途提示（`password` 启用掩码显示） |
| `set_on_change(std::function<void(std::string_view)>)` / `value_changed()` | 文本变更回调与 `const reactive::Event<std::string_view>&` |
| `set_on_submit(std::function<void(std::string_view)>)` | 按下 `Enter` 时触发 |
| `editable_text()` / `placeholder_text()` | 访问内部 `primitives::EditableText` 与 `primitives::Text` |
| `set_font(...)` / `set_font_family(...)` / `set_font_weight(...)` / `set_font_slant(...)` | 字体覆盖 |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(TextFieldRecipeRule)` / `visual_state()` / `resolved_style()` | 主题、实例覆盖与解析样式 |
| `set_text_pipeline(...)` / `text_pipeline()` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | 文本布局管线配置 |

## 槽位与组合

无槽位（叶子控件，值成员持有 `primitives::EditableText` 与 `primitives::Text`）。

## 事件与绑定

- 文本变更：`set_on_change(std::function<void(std::string_view)>)`、builder `.on_change(...)` 与 `value_changed()`（`const reactive::Event<std::string_view>&`）。
- 提交：`set_on_submit(std::function<void(std::string_view)>)`、builder `.on_submit(...)`。
- 双向绑定：`ui.make<widget::TextField>(signal, placeholder)`。

<!-- TODO: 补充表单校验与双向绑定示例。 -->

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| Tab | `!disabled()` 时可聚焦（`focus_hint_requirement() == always_required`） |
| Enter | 非 repeat 按下时触发 `on_submit(value())` |
| Left / Right / Up / Down / Home / End | 光标移动；配合 `Shift` 扩展选区（支持 repeat） |
| Backspace / Delete | 非只读时按字素簇或选区删除（支持 repeat） |
| `Ctrl+A` / `Ctrl+C` | 全选 / 复制（只读态同样可用） |
| `Ctrl+X` / `Ctrl+V` / `Ctrl+Z` / `Ctrl+Shift+Z` / `Ctrl+Y` | 非只读时剪切 / 粘贴 / 撤销 / 重做（撤销历史上限 `100` 步） |
| 文本输入 / IME 组合 | 非只读时写入文本并支持 inline 预编辑（离开焦点清除组合态） |
| 指针左键按下/拖拽 | 定位光标并支持拖拽选区（`Shift+Click` 扩展选区） |
| disabled 时 | 不可聚焦，`text_input_target()` 返回 `nullptr`，忽略所有键鼠编辑输入 |

## 无障碍语义

- `role`：`semantics::Role::text_field`
- `label`：当前 `placeholder()`
- `value`：当前 `value()`；`TextInputPurpose::password` 下按字形掩码为 `U+2022`（不含未提交的组合文本，不回传明文）
- `state`：`focusable = !disabled()`、`focused`、`disabled`、`read_only`、`invalid`
- `actions`：禁用时 `Action::none`；否则 `Action::focus`（非只读时附加 `Action::set_value`，已覆写 `on_semantics_action()` 经 `set_value()` 静默更新）

<!-- TODO: 补充表单无障碍标签与密码框注意事项。 -->

## 主题与覆盖

配方类型：`theme::TextFieldRecipe` / `theme::TextFieldRecipeRule` / `theme::ResolvedTextFieldStyle`（`default_text_field_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `container` | `fill = background`、`border = input`（`1.0F`）、`radius = radius_md`（`8.0F`） | 输入框外壳 |
| `value` | `foreground`、`TypographyRole::label`（14 px） | 输入文本 |
| `placeholder` | `muted_foreground`、`TypographyRole::label`（14 px） | 占位文本 |
| `selection` | `selection` | 选区高亮色 |
| `focus` | `ring` / 默认 `0.0F`（`focused` 规则设为 `2.0F`） | 焦点环 |
| `metrics` | `height = 36.0F`、`padding_x = spacing_md`（`12.0F`）、`min_height = 32.0F` | 高度与水平内边距 |

默认规则中 `read_only` 是最后匹配的视觉状态：只读字段始终使用 `container_fill = muted`，hover/focused 不会把它改回可编辑外观；`invalid` 的边框与 `focused` 的焦点环仍按规则独立生效。`TextFieldRecipeRule.state` 可直接写 `TextFieldVisualState::read_only`（或与其他位组合）做主题覆盖；遗留 `[[styles.text_field]]` 文件的 `state` 字段也接受 `"read_only"`。

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

<!-- TODO: 补充真实踩过的坑（例如 `set_value()` 静默不触发 `on_change`、`set_input_purpose` 不做字符过滤等）。 -->

- <!-- TODO -->

## 相关组件

- [`TextArea`](text_area.md) —— 多行纯文本输入框
- [`Combobox`](combobox.md) —— 可输入筛选的下拉组合框
- [`Label`](label.md) —— 静态与响应式展示文本

## 已知空白

- `TextInputPurpose::password` 影响视觉掩码与无障碍 `value`，但 `value()`、选区文本与剪贴板操作仍返回原文（编辑/程序化 API 需要）；`set_input_purpose()` 是会话提示与掩码选择，不会过滤输入字符。
- 密码 purpose 下无障碍 `value` 只反映已提交值（与非密码字段一致），活动组合文本不进入语义值。
