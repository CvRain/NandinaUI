# Toggle

`Toggle` 是**按钮外观、两态开关语义**的控件，适用于工具栏格式开关（加粗、斜体、对齐）、视图面板显隐切换以及静音/锁定等需要明确「已按下 / 未按下」视觉反馈的场景。它复用 `ButtonTone` 与 `ButtonTreatment` 表达未选中态外观，并在选中态统一切换为对应 `tone` 的强调色实底，也可加入 [`ToggleGroup`](toggle_group.md) 获得单选/多选协调与键盘漫游能力。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/toggle_dark.png">
  <img alt="Toggle 组件外观预览" src="images/toggle_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/toggle.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `widget::primitives::Pressable` → `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Toggle>(text)` / `ui.make<widget::Toggle>(text, group)` / `ui.make<widget::Toggle>(signal, text)` |
| 直接工厂 | `widget::Toggle::create(text = {}, theme = ...)` / `widget::Toggle::create(text, group, theme = ...)` |
| 语义角色 | `semantics::Role::toggle` |
| 主题配方 | `theme::ToggleRecipe` / `theme::ToggleRecipeRule` / `theme::ResolvedToggleStyle` |

---

## 何时使用

当开关需要与工具栏里的 [`Button`](button.md) 保持一致的按钮节奏和尺寸，但代表持久的「开 / 关」状态时使用 `Toggle`：

| 场景 | 建议 |
| --- | --- |
| 工具栏开/关按钮（加粗、斜体、显示网格、静音、置顶） | **本组件**（`Toggle`） |
| 多个开关需要协同单选/多选以及方向键漫游与前缀查找 | 配合 [`ToggleGroup`](toggle_group.md) 使用 |
| 触发一次性动作（提交、保存、删除），无持久开关态 | 改用 [`Button`](button.md) |
| 设置页中即时生效的拨动开关 | 改用 [`Switch`](switch.md) |
| 表单勾选或需要半选（`indeterminate`）三态 | 改用 [`Checkbox`](checkbox.md) |

---

## 快速开始

### 声明式写法（推荐）

传入 `reactive::Signal<bool>` 可一键建立双向绑定；独立使用时默认外观为 `ButtonTone::primary` + `ButtonTreatment::ghost`：

```cpp
#include <nandina/widget/toggle.hpp>

auto& bold = ui.signal<bool>(false);

auto bold_toggle = ui.make<widget::Toggle>(bold, "粗体")
                       .treatment(theme::ButtonTreatment::outlined)
                       .build();
```

### 直接构造写法

```cpp
auto mute = widget::Toggle::create("静音");
mute->set_tone(theme::ButtonTone::danger);
mute->set_treatment(theme::ButtonTreatment::ghost);
mute->set_on_change([](bool muted) {
    // 切换音频静音状态
});
```

---

## 常见用法

### 未选中态权重（`ButtonTreatment`）与色调（`ButtonTone`）

`treatment` 仅描述**未选中**时的外观；一旦 `checked == true`，任意 `treatment` 都会统一切换为对应 `tone` 的强调色实底与 `on_accent` 文字（`link` 的零内边距也会在选中态恢复为 `spacing_lg`），确保开启与关闭状态在所有变体下都一目了然：

```cpp
auto toolbar = ui.row(
    ui.make<widget::Toggle>("网格")
        .treatment(theme::ButtonTreatment::ghost),
    ui.make<widget::Toggle>("标尺")
        .treatment(theme::ButtonTreatment::outlined)
        .checked(true),
    ui.make<widget::Toggle>("录制")
        .tone(theme::ButtonTone::danger)
        .treatment(theme::ButtonTreatment::tonal)
).gap(4.0F);
```

### 双向信号绑定与事件监听

`ui.make<widget::Toggle>(signal, text)` 自动同步 `set_checked` 与 `checked_changed()`；若同时需要副作用日志，可继续连接 `checked_changed()` 或安装 `.on_change(...)`：

```cpp
auto& show_preview = ui.signal<bool>(true);

auto preview_btn = ui.make<widget::Toggle>(show_preview, "实时预览")
                       .treatment(theme::ButtonTreatment::outlined)
                       .on_change([](bool visible) {
                           // 用户点击或按键切换预览窗格
                       })
                       .build();
```

### 加入 `ToggleGroup` 组成协同工具条

在构造时将共享的 `std::shared_ptr<widget::ToggleGroup>` 传给每个 `Toggle`，即可自动注册成员、按组模式管理选中态并开启方向键漫游与 typeahead 查找：

```cpp
#include <nandina/widget/toggle_group.hpp>

auto align_group = widget::ToggleGroup::create();
align_group->set_mode(widget::ToggleGroupMode::single);
align_group->set_allow_empty(false);
align_group->set_orientation(widget::RovingOrientation::horizontal);

auto align_bar = ui.row(
    ui.make<widget::Toggle>("左对齐", align_group).treatment(theme::ButtonTreatment::outlined),
    ui.make<widget::Toggle>("居中", align_group).treatment(theme::ButtonTreatment::outlined),
    ui.make<widget::Toggle>("右对齐", align_group).treatment(theme::ButtonTreatment::outlined)
).gap(align_group->resolved_style().metrics.gap);

align_group->select(0); // 初始选中第一项
```

### 禁用态与动态切换组归属

```cpp
auto locked_toggle = ui.make<widget::Toggle>("只读视图")
                         .treatment(theme::ButtonTreatment::outlined)
                         .checked(true)
                         .disabled(true);
```

---

## 外观、变体与状态

`Toggle` 复用 `Button` 的语义色调与视觉权重枚举，但默认权重为 `ButtonTreatment::ghost`（更贴合工具栏安静底面）：

### 语义变体与默认解析

| 维度 | 默认值 | 说明 |
| --- | --- | --- |
| `tone`（`theme::ButtonTone`） | `ButtonTone::primary` | 决定选中态实底、部分未选中态着色及状态层基准色（`primary` / `secondary` / `neutral` / `danger`） |
| `treatment`（`theme::ButtonTreatment`） | `ButtonTreatment::ghost` | 描述**未选中态**容器外观（`filled` / `tonal` / `outlined` / `ghost` / `link`） |
| `checked`（`bool`） | `false` | 解析入参而非状态枚举；为 `true` 时覆盖任意 `treatment` 的底色与文字色 |

| 外观组合 | 容器填充 | 容器边框 | 标签颜色 | 水平内边距 |
| --- | --- | --- | --- | --- |
| `filled`（未选） | `secondary` | 透明 | `secondary_foreground` | `spacing_lg`（16 px） |
| `tonal`（未选） | `mix(secondary, accent, 0.30F)` | 透明 | `accent()` | `spacing_lg`（16 px） |
| `outlined`（未选） | 透明 | `border` + `border_thin` | `foreground` | `spacing_lg`（16 px） |
| `ghost`（未选，默认） | 透明 | 透明 | `muted_foreground` | `spacing_lg`（16 px） |
| `link`（未选） | 透明 | 透明 | `accent()` | `0.0F` |
| 任意 `treatment`（`checked = true`） | `accent()` | `accent()` | `on_accent()` | `spacing_lg`（16 px） |

### 交互视觉状态（`theme::ToggleVisualState`）

按优先级从高到低依次解析：`disabled` > `pressed` > `hovered` > `focused` > `normal`。

- `hovered` / `pressed` 通过独立的 `state_layer` 叠加层绘制在基础容器之上、边框之下：未选中时按 `accent()` 叠加 `0.10F` / `0.16F`，已选中时按 `on_accent()` 叠加 `0.10F` / `0.16F`。
- `focused` 在绘制期独立按 `ToggleVisualState::focused` 解析焦点环（`border_focus_ring = 2.0F`），悬停或按下不会吃掉焦点提示。
- `disabled` 在解析末尾将容器填充、描边与文字颜色乘以 `opacity_disabled`（`0.45F`），并将焦点环 alpha 置 `0`。

---

## 结构与槽位

`Toggle` 是**无子槽位的叶子控件**：
- 绘制顺序严格分层：**基础容器填充 → 状态层叠加（`toggle_state_layer_color`）→ 容器描边 → 居中单行文本（`primitives::Text`，`max_lines = 1`、`TextOverflow::clip`）→ 焦点环**；
- 没有内置图标槽位或子内容槽位；
- 若属于 `ToggleGroup`，`Toggle` 通过 `std::shared_ptr<ToggleGroup>` 持有组，析构时自动注销；同时在 `on_theme_changed()` 中代为向非节点的 `ToggleGroup` 转发主题刷新，并在持焦点时的 `on_process(dt)` 中代为推进组的 typeahead 超时时钟。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式独立构造 | `ui.make<widget::Toggle>(std::string text = {})` | 创建 `NodeBuilder<Toggle>`，自动注入 `ui.theme()` 并守卫回调 |
| 声明式组内构造 | `ui.make<widget::Toggle>(std::string text, std::shared_ptr<ToggleGroup> group)` | 构造并立即注册到共享 `ToggleGroup` |
| 声明式双向绑定 | `ui.make<widget::Toggle>(reactive::Signal<bool>& checked, std::string text = {})` | 初始同步 `checked.get()`，并双向绑定 `set_checked` 与 `checked_changed()`（独立模式） |
| 静态工厂（独立） | `Toggle::create(std::string text = {}, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Toggle>` |
| 静态工厂（组内） | `Toggle::create(std::string text, std::shared_ptr<ToggleGroup> group, theme::NanTheme theme = theme::default_theme())` | 返回已注册到 `group` 的 `std::shared_ptr<Toggle>` |
| 构造函数 | `explicit Toggle(std::string text = {}, theme::NanTheme theme = ...)` / `Toggle(std::string text, std::shared_ptr<ToggleGroup> group, theme::NanTheme theme = ...)` | 直接构造，默认 `primary` + `ghost` + `checked = false` |

### 构建器链式方法（`NodeBuilder<Toggle>`）

> 通用 `scene::NanControl` 布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、表现层方法与 `.configure(...)` 同样适用。
> 注意：`set_group(...)`、`set_override(...)`、`set_theme(...)` 无独立 `NodeBuilder` 简写；加入组请使用构造重载 `ui.make<widget::Toggle>(text, group)` 或通过 `.configure([](widget::Toggle& t) { ... })` 设置。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.text(value)` | `std::string` | 调用 `set_text(value)` |
| `.checked(value)` | `bool` | 调用 `set_checked(value)`（静默设置初值） |
| `.tone(tone)` | `theme::ButtonTone` | 调用 `set_tone(tone)` |
| `.treatment(treatment)` | `theme::ButtonTreatment` | 调用 `set_treatment(treatment)` |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.on_change(handler)` | `std::function<void(bool)>` | 安装作用域守卫的状态变更回调（`set_on_change`） |
| `.on_click(handler)` | `std::function<void()>` | 安装作用域守卫的点击回调（继承自 `Pressable`） |
| `.on_press(handler)` / `.on_release(handler)` / `.on_cancel(handler)` | `std::function<void()>` | 指针按压生命周期回调（继承自 `Pressable`） |
| `.on_hover_changed(handler)` / `.on_focus_changed(handler)` | `std::function<void(bool)>` | 悬停与焦点变化回调（继承自 `Pressable`） |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### 实例方法参考

#### 内容与外观

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_text(std::string text)` / `text() const` | `void` / `std::string_view` | 设置或查询按钮标签文本（同时作为无障碍 `label` 与组内 typeahead 匹配文本） |
| `set_tone(theme::ButtonTone tone)` / `tone() const` | `void` / `theme::ButtonTone` | 设置或查询语义色调（默认 `ButtonTone::primary`） |
| `set_treatment(theme::ButtonTreatment treatment)` / `treatment() const` | `void` / `theme::ButtonTreatment` | 设置或查询未选中态视觉权重（默认 `ButtonTreatment::ghost`） |

#### 状态、分组与交互

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_checked(bool checked)` / `checked() const` | `void` / `bool` | **静默**设置或查询选中态（默认 `false`），**不触发** `on_change` / `checked_changed()`；**不**经过 `ToggleGroup` 模式检查（程序化改组选态请用 `ToggleGroup::select()`） |
| `toggle()` | `void` | 非禁用时执行用户激活：若有所属 `ToggleGroup` 则交由 `group_->toggle_member(this)` 按组模式落地，否则直接翻转 `checked_`；仅当实际状态变化时触发 `on_change(checked_)` 与 `checked_changed_.emit(checked_)`（例如 `single + allow_empty == false` 下点击已选中项不会发事件）。通过点击/键盘/语义激活时由 `Pressable::emit_click()` 持有自保活；直接程序化调用 `toggle()` 时请勿在 `on_change` 内释放外部持有的最后一个 `shared_ptr<Toggle>` |
| `set_group(std::shared_ptr<ToggleGroup> group)` / `group() const` | `void` / `const std::shared_ptr<ToggleGroup>&` | 切换或查询所属 `ToggleGroup`（传 `nullptr` 退出组成为独立控件）；自动从旧组注销并注册到新组 |
| `set_disabled(bool disabled)` / `disabled() const` | `void` / `bool` | 继承自 `Pressable`；禁用时取消按下态、清除 hover/focus 并释放焦点；组内漫游自动跳过禁用成员 |
| `hovered() const` / `pressed() const` / `focused() const` | `bool` | 继承自 `Pressable`，查询当前交互状态 |

#### 事件与响应式通知

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_change(std::function<void(bool)> callback)` | `void` | 仅当用户激活本 `Toggle` 且其 `checked_` 实际变化时触发（`ToggleGroup` 中被其他成员连带取消的兄弟成员**不会**触发 `on_change` 与 `checked_changed`） |
| `checked_changed() const` | `const reactive::Event<bool>&` | 同一次状态变化发出的多播响应式事件 |
| `set_on_click` / `set_on_press` / `set_on_release` / `set_on_cancel` / `set_on_hover_changed` / `set_on_focus_changed` | `void` | 继承自 `Pressable` 的底层交互回调 |

#### 主题、样式与文本管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::ToggleRecipeRule rule)` | `void` | 类型化增量覆盖；主题切换时保留并重新解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（不再跟随全局 `ThemeManager` 切换） |
| `visual_state() const` | `theme::ToggleVisualState` | 查询当前生效交互态 |
| `resolved_style() const` | `theme::ResolvedToggleStyle` | 解析并返回当前状态叠加实例覆盖后的具体样式 |
| `set_text_pipeline(text::TextPipeline)` / `text_pipeline() const` | `void` / `text::TextPipeline` | 显式设置或查询内部文本管线 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 由场景树或测试宿主注入默认文本管线与字体上下文 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `!disabled()` 时可获焦点，焦点变化触发 `on_focus_changed` 并按焦点提示策略绘制焦点环 |
| `Enter` / `Space` | 聚焦状态下**首次按下**（非 `repeat`）调用 `toggle()` 并消费事件 |
| 方向键 / `Home` / `End` / `PageUp` / `PageDown` | 独立控件不处理；属于 `ToggleGroup` 时转发给 `group_->handle_key(this, key)`（支持按键 repeat），**仅移动焦点、不改选中态**，按组配置的 `RovingOrientation` 过滤方向键 |
| 可打印单字符输入（typeahead） | 独立控件不处理；属于 `ToggleGroup` 时转发给 `group_->handle_text(this, event)`，按成员 `text()` 前缀移动焦点（不改选中态），由持焦点成员在 `on_process(dt)` 中推进超时 |
| `Escape` | 不处理，交由父容器处理 |
| 鼠标左键按下 / 释放 | 按下置 `pressed = true` 并捕获指针（不切换值）；在控件内悬停释放时才调用 `toggle()`；移出控件取消按压 |
| 禁用态（`disabled == true`） | `is_focusable()` 返回 `false`，`toggle()` 为 no-op，忽略全部键鼠与语义动作 |

---

## 无障碍语义

以 `Toggle::semantics_properties()` 与 `Toggle::on_semantics_action()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::toggle`（两态压按切换按钮，区别于 `Role::checkbox` 与 `Role::switch_control`） |
| `label` | 当前 `text()` |
| `value` | 空 |
| `hint` | 空 |
| `state` | `focusable = !disabled()`、`focused = focused()`、`disabled = disabled()`、`checked = checked_` |
| `actions` | 禁用时为 `Action::none`；非禁用时为 `Action::activate \| Action::focus` |
| 语义动作执行 | `on_semantics_action(Action::activate)` 在非禁用时调用 `activate()`，经 `Pressable::emit_click()` 触发 `toggle()` |

---

## 主题、配方与实例级定制

配方类型：`theme::ToggleRecipe` / `theme::ToggleRecipeRule` / `theme::ResolvedToggleStyle`（基准由 `default_toggle_recipe()` 定义）。

| 配方字段 | 基础默认（`default_toggle_recipe()`） | 说明 |
| --- | --- | --- |
| `container.fill` | `transparent(background)`（`filled`/`tonal`/`checked=true` 等由默认规则覆写） | 容器背景填充 |
| `container.border` / `border_width` | 透明 / `0.0F`（`outlined` 规则设 `border` / `border_thin`；`checked=true` 设 `accent()`） | 容器描边与线宽 |
| `container.radius` | `ScalarToken::radius_md`（`8.0F`） | 容器圆角半径（逻辑 px） |
| `label.color` / `font_size` / `role` | `ColorToken::foreground`（`ghost` 规则改为 `muted_foreground`、`checked=true` 改为 `on_accent()`） / `typography_role_label`（`14.0F`） / `TypographyRole::label` | 标签排版 |
| `focus.color` / `width` | `ColorToken::ring` / `0.0F`（`focused` 规则设为 `border_focus_ring = 2.0F`） | 焦点环（绘制期独立按 `focused` 解析） |
| `state_layer.hover` / `pressed` | 默认透明；未选规则为 `accent()` @ `0.10F`/`0.16F`，已选规则为 `on_accent()` @ `0.10F`/`0.16F` | 悬停/按下叠加层 |
| `metrics.height` | `36.0F` | 默认高度（与 `Button` 默认高度一致，便于工具栏对齐） |
| `metrics.padding_x` | `ScalarToken::spacing_lg`（`16.0F`；`link` 未选规则设为 `0.0F`，选中态恢复 `spacing_lg`） | 水平内边距（逻辑 px） |
| `metrics.min_height` | `32.0F` | 最小高度（逻辑 px） |
| `metrics.gap` | `0.0F` | 无次级内容槽位，恒为 `0` |

`ToggleRecipeRule` 支持四个可选选择器：`tone`、`treatment`、`checked`、`state`（均严格匹配）。

### 实例级配方覆盖示例

```cpp
auto pill_toggle = ui.make<widget::Toggle>("紧凑模式")
                       .treatment(theme::ButtonTreatment::outlined)
                       .configure([](widget::Toggle& t) {
                           t.set_override(theme::ToggleRecipeRule {
                               .container_radius = theme::ThemeScalar::token(
                                   theme::ScalarToken::radius_full
                               ),
                               .metrics_height = theme::ThemeScalar::literal(32.0F),
                               .metrics_padding_x = theme::ThemeScalar::token(
                                   theme::ScalarToken::spacing_md
                               ),
                           });
                       })
                       .build();
```

---

## 最佳实践与常见陷阱

- **组内成员监听请优先订阅 `ToggleGroup::selection_changed()`**：在单选 `ToggleGroup` 中，点击成员 B 取消成员 A 时，成员 A 由组调用静默 `set_checked(false)` 取消，**不会**触发 A 的 `on_change` 或 `checked_changed()`；若需要完整感知整组状态变化，请监听 `group->selection_changed()`。
- **不要对组内成员直接调用 `set_checked(true)` 来代替 `ToggleGroup::select()`**：`Toggle::set_checked()` 只改自身布尔值而不通知所属 `ToggleGroup`，在 `single` 模式下会破坏「至多一个选中」不变量；程序化选中组内成员应使用 `group->select(index)`。
- **注意 `Toggle::set_override()` 不区分 `checked` 态**：实例级 `override_` 在全部配方规则之后无条件套用；若在 `set_override` 中覆盖了 `container_fill`，未选中与选中态将共享该底色。只覆盖圆角、尺寸等与选中态正交的度量最安全。

---

## 相关组件

- [`ToggleGroup`](toggle_group.md) —— 协调多个 `Toggle` 的单选/多选与键盘漫游
- [`Button`](button.md) —— 触发一次性动作的命令按钮
- [`Switch`](switch.md) —— 即时生效的设置拨动开关
- [`Checkbox`](checkbox.md) —— 独立表单复选框（含半选三态）
- [`selection_and_navigation`](selection_and_navigation.md) —— 组内漫游与 typeahead 键盘模型说明

---

## 已知边界

- 当前无内置图标或前缀槽位；纯图标或图文混排切换按钮需自行通过容器或 [`PointerArea`](pointer_and_gesture_areas.md) 组合实现。
- RTL 文本方向下，所属 `ToggleGroup` 的水平方向键极性暂未自动反转（与 `RovingFocus` 现状一致）。
- 直接程序化调用 `Toggle::toggle()` 本身不含内部 `weak_from_this()` 保活（用户点击/键盘/语义路径由 `Pressable::emit_click()` 保活）。
