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

无独立语义变体枚举；视觉状态为 `theme::SwitchVisualState`（优先级 `disabled > pressed > hovered > focused > normal`，搭配 `checked` 布尔态）。焦点环独立按 focused 规则解析，悬停/按下不会让已聚焦开关的焦点环消失。

| 状态 | 默认规则表现 |
| --- | --- |
| `normal`（关 / 开） | 轨道 `input` / `primary`，圆形滑块 `background` |
| `hovered` / `pressed`（关） | 轨道为 `mix(muted, primary, 0.10F / 0.16F)` |
| `hovered` / `pressed`（开） | 轨道为 `mix(primary, primary_foreground, 0.10F / 0.16F)` |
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
| `set_checked(bool)` / `checked()` | 静默设置或查询逻辑状态（默认 `false`）。挂载完成后更改会过渡。构建、进出树回调、离树设置与重新挂载直接显示终态 |
| `toggle()` | 非禁用时立即翻转 `checked()` 并同步触发 `on_change` 与 `checked_changed` |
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

用户激活时先更新 `checked()`，再调用 `on_change`。`checked_changed` 同步发送回调返回时的实际值，因此回调内用 `set_checked` 撤销切换时，双向绑定也会保留撤销后的值。程序写入与动画结束均不单独发出变更事件。

每次挂载时，开关自身与全部祖先的 `on_ready()` 返回后才启用过渡。父节点可以在 `on_ready()` 内设置子开关的初值。离树回调中的写入直接到位，换树时沿用该值。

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
- `state`：`focusable = !disabled()`、`focused`、`disabled`、`checked`（立即反映目标值）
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
| `thumb_transition_duration` | `motion_short_duration`（`0.12F` 秒） | 目标状态的过渡时长，使用有限非负秒数，`0` 立即到位 |

默认滑块行程为 16 px，120 ms 的短动效让这段位移可见并保持操作反馈紧凑。滑块左缘、滑块尺寸、轨道宽高和填色共用 `ease_in_out` 进度。两端几何与填色按当前主题和交互态分别解析。即使开、关两态的轨道宽度不同，中途反向也从当前显示位置重新计时。开启减弱动效会立即完成在途过渡，后续切换直接到位。

实例级覆盖示例：

```cpp
control->set_override({
    .thumb_transition_duration = theme::ThemeScalar::literal(0.2F),
});
```

## 常见坑

<!-- TODO: 补充真实踩过的坑。 -->

- <!-- TODO -->

## 相关组件

- [`Checkbox`](checkbox.md) —— 表单复选框
- [`Toggle`](toggle.md) —— 按钮式开关
- [`RadioButton`](radio_button.md) —— 互斥单选组

## 已知空白

- 标签样式、标签间距、滑块填色与焦点环样式随状态直接更新。
- 标签仅支持单行截断（`TextOverflow::clip`、`max_lines = 1`）。
