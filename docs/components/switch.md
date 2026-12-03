# Switch

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。

<!-- TODO: 一句话说明 Switch（即时生效的布尔拨动开关）解决什么问题，以及与 Checkbox / Toggle 的分界。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`Switch`） |
| 需提交表单生效的多项勾选 | 改用 [`Checkbox`](checkbox.md) |
| 按钮形态的工具栏开关 | 改用 [`Toggle`](toggle.md) |

## 快速开始

<!-- TODO: 最小可运行示例（优先 `ui.make<widget::Switch>(enabled_signal, "自动保存")`）。 -->

```cpp
// TODO
```

## 外观与变体

无独立语义变体枚举；视觉状态为 `theme::SwitchVisualState`（优先级 `disabled > pressed > hovered > focused > normal`，搭配 `checked` 布尔态）：

| 状态 | 默认规则表现 |
| --- | --- |
| `normal`（关 / 开） | 轨道 `input` / `primary`，圆形滑块 `background` |
| `hovered` / `pressed`（关） | 轨道为 `mix(muted, primary, 0.10F / 0.16F)` |
| `hovered` / `pressed`（开） | 轨道为 `mix(primary, on_primary, 0.10F / 0.16F)` |
| `focused` | 轨道外绘制焦点环（`border_focus_ring = 2.0F`） |
| `disabled` | `track`、`thumb`、`label` alpha 乘 `opacity_disabled = 0.45F` |

## 公开 API

头文件：`nandina/widget/switch.hpp`（`namespace nandina::widget`，继承 `primitives::Pressable`）。

| 成员 | 说明 |
| --- | --- |
| `Switch::create(label, checked = false, theme = default_theme())` | 工厂入口 |
| `ui.make<Switch>(label, checked = false)` | 声明式入口；支持 `.checked(bool)`、`.disabled(bool)`、`.on_change(...)` 及 `Pressable` 事件 builder |
| `ui.make<Switch>(Signal<bool>& checked, label)` | 双向绑定声明式入口（同步 `set_checked` 与 `checked_changed`） |
| `set_label(std::string)` / `label()` | 设置或查询右侧单行标签文本 |
| `set_checked(bool)` / `checked()` | 静默设置（不触发事件）或查询开关状态（默认 `false`） |
| `toggle()` | 非禁用时翻转 `checked()` 并触发 `on_change` 与 `checked_changed` |
| `set_disabled(bool)` / `disabled()` | 继承自 `Pressable`（禁用时清除悬停/按下/焦点） |
| `set_on_change(std::function<void(bool)>)` / `checked_changed()` | 状态变化回调与 `const reactive::Event<bool>&` |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(SwitchRecipeRule)` / `visual_state()` / `resolved_style()` | 主题、实例覆盖与解析样式 |
| `set_text_pipeline(...)` / `text_pipeline()` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | 文本布局管线配置 |

## 槽位与组合

无槽位（叶子控件，内部绘制胶囊轨道 + 圆形滑块 + 右侧 `primitives::Text`）。

## 事件与绑定

- 回调：`set_on_change(std::function<void(bool)>)`、builder `.on_change(...)`，及继承自 `Pressable` 的 `.on_click(...)` 等。
- 响应式事件：`checked_changed()`（`const reactive::Event<bool>&`）。
- 双向绑定：`ui.make<widget::Switch>(checked_signal, label)`。

<!-- TODO: 补充双向绑定示例。 -->

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| Tab | `!disabled()` 时可聚焦 |
| Enter / Space | 非 repeat 按下时激活并调用 `toggle()` |
| 指针左键 | 在控件内按下并悬停抬起时调用 `toggle()`（按下时捕获指针，移出取消按下态） |
| disabled 时 | 不可聚焦，`toggle()` 为 no-op，忽略所有键鼠事件 |

## 无障碍语义

- `role`：`semantics::Role::switch_control`
- `label`：当前 `label()`
- `state`：`focusable = !disabled()`、`focused`、`disabled`、`checked`
- `actions`：`disabled() ? Action::none : (Action::activate | Action::focus)`；已覆写 `on_semantics_action()` 支持 `Action::activate`

<!-- TODO: 补充无障碍实践说明。 -->

## 主题与覆盖

配方类型：`theme::SwitchRecipe`（含 `SwitchMetrics`）/ `theme::SwitchRecipeRule` / `theme::ResolvedSwitchStyle`（`default_switch_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `track` | `fill = input`（开态 `primary`），`radius = radius_full` | 胶囊轨道 |
| `thumb.box` | `fill = background`，`radius = radius_full` | 圆形滑块 |
| `label` | `foreground`、`TypographyRole::label`（14 px） | 单行标签 |
| `focus` | `ring` / 默认 `0.0F`（`focused` 规则设为 `2.0F`） | 围绕轨道的焦点环 |
| `metrics` | `track_width = 36.0F`、`track_height = 20.0F`、`thumb_size = 16.0F`、`gap = 8.0F`、`min_height = 32.0F` | 轨道、滑块与间距尺寸 |

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

<!-- TODO: 补充真实踩过的坑。 -->

- <!-- TODO -->

## 相关组件

- [`Checkbox`](checkbox.md) —— 表单复选框
- [`Toggle`](toggle.md) —— 按钮式开关
- [`RadioButton`](radio_button.md) —— 互斥单选组

## 已知空白

- 滑块位置按 `checked()` 直接切换，暂无滑动过渡动画。
- `visual_state()` 为单一互斥枚举（`pressed > hovered > focused`），聚焦同时悬停/按下时 `state = focused` 规则不命中。
- 标签仅支持单行截断（`TextOverflow::clip`、`max_lines = 1`）。
