# Checkbox

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。

<!-- TODO: 一句话说明 Checkbox（独立布尔复选框）解决什么问题，以及与 Switch / RadioButton 的分界。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`Checkbox`） |
| 即时生效的系统/偏好开关 | 改用 [`Switch`](switch.md) |
| 多选一互斥选项 | 改用 [`RadioButton`](radio_button.md) |
| 按钮式切换开关 | 改用 [`Toggle`](toggle.md) |

## 快速开始

<!-- TODO: 最小可运行示例（优先 `ui.make<widget::Checkbox>(agreed_signal, "同意协议")`）。 -->

```cpp
// TODO
```

## 外观与变体

无独立语义变体枚举；交互视觉状态为 `theme::CheckboxVisualState`（优先级 `disabled > pressed > hovered > focused > normal`），值态由 `checked` 与 `indeterminate` 两个正交布尔组成（不变量 `!(checked && indeterminate)`）。焦点环独立按 focused 规则解析，悬停/按下不会让已聚焦勾选框的焦点环消失。

| 状态 | 默认规则表现 |
| --- | --- |
| `normal`（未选 / 选中） | 未选透明底 + `input` 边框；选中 `primary` 底与边框 + `primary_foreground` 勾号 |
| `hovered` / `pressed`（未选） | 指示框叠加 `primary` + `0.10F` / `0.16F` alpha |
| `focused` | 整个控件外围绘制焦点环（`border_focus_ring = 2.0F`） |
| `indeterminate` | 值态：与选中相同的 `primary` 指示块 + 居中水平横杠（不是独立的交互状态枚举） |
| `disabled` | `indicator`、`check`、`label` alpha 乘 `opacity_disabled = 0.45F` |

## 公开 API

头文件：`nandina/widget/checkbox.hpp`（`namespace nandina::widget`，继承 `primitives::Pressable`）。

| 成员 | 说明 |
| --- | --- |
| `Checkbox::create(label, checked = false, theme = default_theme())` | 工厂入口 |
| `ui.make<Checkbox>(label, checked = false)` | 声明式入口；支持 `.checked(bool)`、`.indeterminate(bool)`、`.disabled(bool)`、`.on_change(...)` 及 `Pressable` 事件 builder |
| `ui.make<Checkbox>(Signal<bool>& checked, label)` | 双向绑定声明式入口（同步 `set_checked` 与 `checked_changed`） |
| `set_label(std::string)` / `label()` | 设置或查询右侧完整标签文本 |
| `set_label_max_lines(int)` / `label_max_lines()` | builder 简写 `.label_max_lines(n)`。默认 1 行，0 不限，负数按 0 处理。大于 1 时最多显示指定行数 |
| `set_checked(bool)` / `checked()` | 静默设置（不触发事件，**总是清 indeterminate**）或查询勾选态（默认 `false`；indeterminate 时返回 `false`） |
| `set_indeterminate(bool)` / `indeterminate()` | 静默设置/查询半选态；`true` 时清 `checked`，`false` 清除半选态（原半选回到未选，已勾选时保持不变）；不触发事件 |
| `toggle()` | 非禁用时按平台/ARIA 惯例转换：indeterminate → checked，checked → unchecked，unchecked → checked；触发一次 `on_change` 与 `checked_changed` |
| `set_disabled(bool)` / `disabled()` | 继承自 `Pressable`（禁用时清除悬停/按下/焦点） |
| `set_on_change(std::function<void(bool)>)` / `checked_changed()` | 状态变化回调与 `const reactive::Event<bool>&` |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(CheckboxRecipeRule)` / `visual_state()` / `resolved_style()` | 主题、实例覆盖与解析样式 |
| `set_text_pipeline(...)` / `text_pipeline()` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | 文本布局管线配置 |

## 槽位与组合

无槽位（叶子控件，内部绘制方形复选框 + 勾号 + 右侧 `primitives::Text`）。

## 事件与绑定

- 回调：`set_on_change(std::function<void(bool)>)`、builder `.on_change(...)`，及继承自 `Pressable` 的 `.on_click(...)` 等。
- 响应式事件：`checked_changed()`（`const reactive::Event<bool>&`）。
- 双向绑定：`ui.make<widget::Checkbox>(checked_signal, label)`。

<!-- TODO: 补充双向绑定与多选表单示例。 -->

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| Tab | `!disabled()` 时可聚焦 |
| Enter / Space | 非 repeat 按下时激活并调用 `toggle()` |
| 指针左键 | 在控件内按下并悬停抬起时调用 `toggle()`（按下时捕获指针，移出取消按下态）；indeterminate 下同样按上述转换 |
| disabled 时 | 不可聚焦，`toggle()` 为 no-op，忽略所有键鼠事件 |

## 无障碍语义

- `role`：`semantics::Role::checkbox`
- `label`：完整的 `label()`，不受折行和截断影响
- `state`：`focusable = !disabled()`、`focused`、`disabled`、`checked`（indeterminate 时为 `false`）、`mixed`（indeterminate 时为 `true`；消费方优先看 `mixed`）
- `actions`：`disabled() ? Action::none : (Action::activate | Action::focus)`；已覆写 `on_semantics_action()` 支持 `Action::activate`

<!-- TODO: 补充无障碍实践说明。 -->

## 主题与覆盖

配方类型：`theme::CheckboxRecipe` / `theme::CheckboxRecipeRule` / `theme::ResolvedCheckboxStyle`（`default_checkbox_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `indicator` | 透明底（选中 `primary`）、`input` 边框（`1.0F`）、`radius = 4.0F` | 复选框指示块 |
| `check` | `primary_foreground` | 选中勾号颜色；实例级可通过 `CheckboxRecipeRule::check_color` 覆盖 |
| `label` | `foreground`、`TypographyRole::label`（14 px） | 标签文本，行数由实例控制 |
| `focus` | `ring` / 默认 `0.0F`（`focused` 规则设为 `2.0F`） | 围绕整体控件的焦点环 |
| `metrics` | `box_size = 16.0F`、`gap = spacing_sm`（`8.0F`）、`min_height = 32.0F` | 勾选框边长、间距与默认单行最小高度 |

默认单行标签按自然文本宽度绘制，指示块与文本在控件内垂直居中。
行数上限设为 0 或大于 1 时，标签按控件最终宽度扣除 `box_size` 和 `gap` 后的剩余宽度折行，超出行数上限的内容裁剪。
此时自然高度取指示块与标签文本高度的较大值，再应用父布局约束。
剩余宽度为零时，跳过标签排版和绘制，按指示块高度测量，保留完整的无障碍标签。
多行标签的首行中心与指示块中心对齐，较大的指示块最多上移到控件顶边。

`CheckboxRecipeRule` 支持可选选择器 `checked`、`indeterminate` 与交互 `state`（三者各自严格匹配）；默认配方为 `indeterminate = true` 单独提供 `primary` 指示块规则。
勾选态、半选态或交互状态切换时，指示块边长、间距或实际字号变化会触发重排。仅颜色变化时无需重排。

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

- 默认单行模式沿用文本自身的裁剪范围。控件较窄时，长标签可能延伸到控件右侧，覆盖相邻内容。需要按可用宽度折行时可用 `.label_max_lines(0)`。

## 相关组件

- [`Switch`](switch.md) —— 即时拨动开关
- [`RadioButton`](radio_button.md) —— 互斥单选按钮组
- [`Toggle`](toggle.md) —— 按钮外观切换开关

## 已知空白

- `on_change`/`checked_changed` 仍为二态 bool；三态事件留给后续需要时再扩展。
