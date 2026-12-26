# Checkbox

`Checkbox` 是独立布尔复选框控件，支持**未选 / 已选 / 半选（`indeterminate`）**三态展示，适用于表单选项勾选、条款确认、批量选择中的「全选 / 部分选中」联动以及多选配置列表。它内置键盘激活、焦点环、可选多行标签折行与完整无障碍语义（含 `state.mixed`）。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/checkbox_dark.png">
  <img alt="Checkbox 组件外观预览" src="images/checkbox_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/checkbox.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `widget::primitives::Pressable` → `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Checkbox>(label, checked)` / `ui.make<widget::Checkbox>(signal, label)` |
| 直接工厂 | `widget::Checkbox::create(label = {}, checked = false, theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::checkbox` |
| 主题配方 | `theme::CheckboxRecipe` / `theme::CheckboxRecipeRule` / `theme::ResolvedCheckboxStyle` |

---

## 何时使用

当用户需要从零个、一个或多个独立选项中勾选状态，或需要表达父子勾选聚合后的「部分选中（半选）」状态时使用 `Checkbox`。若选项属于即时生效的开关或互斥单选，应选用语义更明确的控件：

| 场景 | 建议 |
| --- | --- |
| 表单勾选、同意协议、多选列表、支持「全选 / 部分选中」半选态的层级选择 | **本组件**（`Checkbox`） |
| 拨动后立即生效的系统/偏好开关（如开启深色模式、启用自动保存） | 改用 [`Switch`](switch.md) |
| 从若干互斥选项中单选其一 | 改用 [`RadioButton`](radio_button.md) 或 [`Select`](select.md) |
| 工具栏中的按钮形态两态开关（如加粗、静音） | 改用 [`Toggle`](toggle.md) 或 [`ToggleGroup`](toggle_group.md) |

---

## 快速开始

### 声明式写法（推荐）

传入 `reactive::Signal<bool>` 可直接建立双向绑定，自动继承当前主题并由构建作用域守卫回调生命周期：

```cpp
#include <nandina/widget/checkbox.hpp>

auto& agreed = ui.signal<bool>(false);

auto agreement = ui.make<widget::Checkbox>(agreed, "我已阅读并同意服务条款")
                     .build();
```

### 直接构造写法

脱离 `BuildContext` 时，可使用静态工厂 `Checkbox::create(...)` 并安装变更回调：

```cpp
auto checkbox = widget::Checkbox::create("记住登录状态", true);
checkbox->set_on_change([](bool checked) {
    // 处理用户勾选状态变化
});
```

---

## 常见用法

### 双向绑定与表单条款校验

通过 `ui.make<widget::Checkbox>(signal, label)` 将复选框绑定到 `Signal<bool>`，并派生 `Computed<bool>` 控制提交按钮的可用状态：

```cpp
auto& agreed = ui.signal<bool>(false);
auto& can_submit = ui.computed<bool>([&agreed] { return !agreed.get(); });

auto agree_box = ui.make<widget::Checkbox>(agreed, "同意隐私政策与使用条款").build();
auto submit_btn = ui.make<widget::Button>("创建账号")
                      .tone(theme::ButtonTone::primary)
                      .treatment(theme::ButtonTreatment::filled)
                      .build();

ui.bind(submit_btn, &widget::Button::set_disabled, can_submit);
```

### 半选三态（`indeterminate`）实现全选联动

`Checkbox` 维护不变量 `!(checked() && indeterminate())`：
- 当子项仅部分勾选时，调用 `set_indeterminate(true)`（静默设置，同时将 `checked()` 清为 `false`），勾选框绘制居中横杠；
- 用户点击或键盘激活半选复选框时，`toggle()` 按平台 / ARIA 惯例从**半选转为已选（`true`）**并触发一次 `on_change(true)` 与 `checked_changed(true)`；
- 随后调用 `set_checked(bool)` 总是静默清除半选态。

```cpp
auto& item_a = ui.signal<bool>(true);
auto& item_b = ui.signal<bool>(false);

auto select_all = ui.make<widget::Checkbox>("全选通知渠道")
                      .on_change([&item_a, &item_b](bool next) {
                          item_a.set(next);
                          item_b.set(next);
                      })
                      .build();

ui.effect([weak = std::weak_ptr<widget::Checkbox>(select_all), &item_a, &item_b] {
    const auto box = weak.lock();
    if (!box) {
        return;
    }
    const bool a = item_a.get();
    const bool b = item_b.get();
    if (a && b) {
        box->set_checked(true); // 自动清除 indeterminate
    }
    else if (!a && !b) {
        box->set_checked(false); // 自动清除 indeterminate
    }
    else {
        box->set_indeterminate(true); // 静默进入半选，自动清 checked
    }
});

auto group = ui.column(
    select_all,
    ui.make<widget::Checkbox>(item_a, "邮件通知"),
    ui.make<widget::Checkbox>(item_b, "桌面推送")
).gap(6.0F);
```

### 长标签多行折行与禁用态

默认模式（`label_max_lines == 1`）按自然单行宽度绘制，不会自动折行。在窄容器内展示说明较长的选项时，通过 `.label_max_lines(0)` 开启不限行折行（或传入 `> 1` 限制最大行数）：

```cpp
auto consent = ui.make<widget::Checkbox>(
                   "允许应用在后台匿名收集崩溃堆栈与性能指标以改进稳定性"
               )
                   .width(widget::authoring::fill)
                   .label_max_lines(0);

auto locked = ui.make<widget::Checkbox>("企业策略强制启用（不可修改）", true)
                  .disabled(true);
```

多行模式下，标签按 `控件宽度 - box_size - gap` 的剩余宽度折行，首行中心与复选框指示块垂直居中对齐（若指示块比首行更高，最多上移至控件顶边不越界）。

### 多订阅者响应式监听

除 `.on_change(...)` 单回调外，还可通过 `checked_changed()` 连接多个订阅者：

```cpp
auto opt = ui.make<widget::Checkbox>("启用实验性渲染路径").build();
ui.connect(opt->checked_changed(), [](bool enabled) {
    // 与其他状态或日志联动
});
```

---

## 外观、变体与状态

`Checkbox` 无独立的 tone / treatment 枚举；外观由**值态（`checked`、`indeterminate`）**与**交互视觉状态（`theme::CheckboxVisualState`）**共同决定。

### 值态不变量

`checked()` 与 `indeterminate()` 永远不会同时为 `true`：
- **未选**：`checked == false && indeterminate == false`
- **已选**：`checked == true && indeterminate == false`（绘制 `primary` 实底 + `primary_foreground` 对勾）
- **半选**：`checked == false && indeterminate == true`（绘制 `primary` 实底 + `primary_foreground` 居中水平横杠）

### 交互视觉状态（`theme::CheckboxVisualState`）

按优先级从高到低依次解析：`disabled` > `pressed` > `hovered` > `focused` > `normal`。

| 状态 | 默认规则表现 |
| --- | --- |
| `normal`（未选） | 透明底 + `input` 细边框（`border_thin = 1.0F`）+ `4.0F` 圆角 |
| `normal`（已选 / 半选） | `primary` 实底与边框 + `primary_foreground` 勾号或横杠 |
| `hovered`（未选且非半选） | 指示框叠加 `primary` @ `opacity_hover_overlay`（`0.10F`） |
| `pressed`（未选且非半选） | 指示框叠加 `primary` @ `opacity_pressed_overlay`（`0.16F`） |
| `focused` | 围绕整个控件边界绘制焦点环（`border_focus_ring = 2.0F`） |
| `disabled` | 解析末尾将 `indicator.fill`、`indicator.border`、`check`、`label.color` 的 alpha 乘以 `opacity_disabled`（`0.45F`） |

> 焦点环在绘制期独立按 `CheckboxVisualState::focused` 解析，因此鼠标悬停或按下已聚焦的复选框时，键盘焦点提示不会被指针状态覆盖。

---

## 结构与槽位

`Checkbox` 是**无子槽位的叶子控件**：
- 左侧绘制方形指示块（`BoxPainter`）与选中对勾 / 半选横杠（2 逻辑像素线宽）；
- 右侧由内部值成员 `primitives::Text` 渲染标签文本；
- 焦点环包裹整个控件外框（`world` 矩形），圆角取 `style.indicator.radius`。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式静态构造 | `ui.make<widget::Checkbox>(std::string label = {}, bool checked = false)` | 创建 `NodeBuilder<Checkbox>`，自动注入 `ui.theme()` 并守卫回调生命周期 |
| 声明式双向绑定 | `ui.make<widget::Checkbox>(reactive::Signal<bool>& checked, std::string label = {})` | 初始同步 `checked.get()`，并双向绑定 `set_checked` 与 `checked_changed()` |
| 静态工厂 | `Checkbox::create(std::string label = {}, bool checked = false, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Checkbox>` |
| 构造函数 | `explicit Checkbox(std::string label = {}, bool checked = false, theme::NanTheme theme = theme::default_theme())` | 直接构造，默认未选中、单行标签 |

### 构建器链式方法（`NodeBuilder<Checkbox>`）

> 通用 `scene::NanControl` 布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、表现层方法（`.opacity(...)`、`.scale(...)` 等）与 `.configure(...)` 同样适用。
> 注意：`set_label(...)`、`set_override(...)`、`set_theme(...)` 无独立 `NodeBuilder` 链式简写，请在构造参数中传入或通过 `.configure([](widget::Checkbox& c) { ... })` 调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.checked(value)` | `bool` | 调用 `set_checked(value)`（静默，清除半选态） |
| `.indeterminate(value)` | `bool` | 调用 `set_indeterminate(value)`（静默，`true` 时清除已选态） |
| `.label_max_lines(lines)` | `int` | 调用 `set_label_max_lines(lines)`（默认 `1`，`0` 不限行，负数按 `0` 处理） |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.on_change(handler)` | `std::function<void(bool)>` | 安装作用域守卫的勾选变化回调（`set_on_change`） |
| `.on_click(handler)` | `std::function<void()>` | 安装作用域守卫的点击回调（继承自 `Pressable`，在 `toggle()` 之后触发） |
| `.on_press(handler)` / `.on_release(handler)` / `.on_cancel(handler)` | `std::function<void()>` | 指针按压生命周期回调（继承自 `Pressable`） |
| `.on_hover_changed(handler)` / `.on_focus_changed(handler)` | `std::function<void(bool)>` | 悬停与焦点变化回调（继承自 `Pressable`） |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### 实例方法参考

#### 内容与排版

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_label(std::string label)` / `label() const` | `void` / `std::string_view` | 设置或查询右侧完整标签文本，更新布局与无障碍语义 |
| `set_label_max_lines(int lines)` / `label_max_lines() const` | `void` / `int` | 设置或查询标签最大行数。默认 `1`（单行不折行）；`0` 不限行，负数自动归为 `0`；`> 1` 按可用宽度折行并裁剪超出部分 |

#### 值态与交互

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_checked(bool checked)` / `checked() const` | `void` / `bool` | **静默**设置或查询勾选态（默认 `false`）。**不触发** `on_change` 与 `checked_changed()`；写入时总是清除 `indeterminate` 态；半选时 `checked()` 返回 `false` |
| `set_indeterminate(bool indeterminate)` / `indeterminate() const` | `void` / `bool` | **静默**设置或查询半选态（默认 `false`）。**不触发**事件；设为 `true` 时自动清 `checked_`；设为 `false` 时仅清除半选态（原半选回到未选，已勾选保持不变） |
| `toggle()` | `void` | 非禁用时按平台/ARIA 惯例转换：`indeterminate → checked(true)`、`checked → unchecked(false)`、`unchecked → checked(true)`，随后触发一次 `on_change(next)` 与 `checked_changed_.emit(next)`。执行期间控件自保活并拷贝回调，允许在回调内安全销毁控件；禁用时为 no-op |
| `set_disabled(bool disabled)` / `disabled() const` | `void` / `bool` | 继承自 `Pressable`；设为 `true` 时取消按下态、清除 hover/focus，并在持有场景树焦点时释放焦点 |
| `hovered() const` / `pressed() const` / `focused() const` | `bool` | 继承自 `Pressable`，查询当前交互状态 |

#### 事件与响应式通知

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_change(std::function<void(bool)> callback)` | `void` | 用户激活或调用 `toggle()` 导致状态切换时触发（静默 setter `set_checked` / `set_indeterminate` 不触发）；支持回调内销毁控件 |
| `checked_changed() const` | `const reactive::Event<bool>&` | 同一次 `toggle()` 发出的多播响应式事件（在 `on_change` 之后触发） |
| `set_on_click` / `set_on_press` / `set_on_release` / `set_on_cancel` / `set_on_hover_changed` / `set_on_focus_changed` | `void` | 继承自 `Pressable` 的底层交互回调；注意 `on_click` 在 `on_change` 与 `checked_changed` 之后触发 |

#### 主题、样式与文本管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::CheckboxRecipeRule rule)` | `void` | 类型化增量覆盖；全局主题或亮暗切换时保留并重新解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（调用后不再跟随全局 `ThemeManager` 切换） |
| `visual_state() const` | `theme::CheckboxVisualState` | 查询当前生效交互态 |
| `resolved_style() const` | `theme::ResolvedCheckboxStyle` | 解析并返回当前状态叠加实例覆盖后的具体样式 |
| `set_text_pipeline(text::TextPipeline)` / `text_pipeline() const` | `void` / `text::TextPipeline` | 显式设置或查询内部文本管线 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 由场景树或测试宿主注入默认文本管线与字体上下文 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `!disabled()` 时可获焦点，焦点变化触发 `on_focus_changed` 并按焦点提示策略绘制焦点环 |
| `Enter` / `Space` | 聚焦状态下**首次按下**（非 `repeat`）调用 `toggle()` 并消费事件 |
| `Escape` / 方向键 | 不处理，交由父容器处理 |
| 鼠标左键按下 / 释放 | 按下时置 `pressed = true`、请求指针捕获并触发 `on_press`；在控件内悬停释放时调用 `toggle()` 并依次触发 `on_release`、`on_change`、`checked_changed`、`on_click`；移出控件时取消按下态并触发 `on_cancel` |
| 禁用态（`disabled == true`） | `is_focusable()` 返回 `false`，`toggle()` 为 no-op，忽略全部键鼠与语义动作 |

---

## 无障碍语义

以 `Checkbox::semantics_properties()` 与 `Checkbox::on_semantics_action()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::checkbox` |
| `label` | 完整的 `label()` 文本，不受多行折行、裁剪或窄宽度隐藏标签影响 |
| `value` | 空 |
| `hint` | 空 |
| `state` | `focusable = !disabled()`、`focused = focused()`、`disabled = disabled()`、`checked = indeterminate_ ? false : checked_`、`mixed = indeterminate_`（消费方应优先检查 `mixed` 以识别半选态） |
| `actions` | 禁用时为 `Action::none`；非禁用时为 `Action::activate \| Action::focus` |
| 语义动作执行 | `on_semantics_action(Action::activate)` 在非禁用时调用 `activate()`，复用与点击相同的自保活 `toggle()` 路径 |

---

## 主题、配方与实例级定制

配方类型：`theme::CheckboxRecipe` / `theme::CheckboxRecipeRule` / `theme::ResolvedCheckboxStyle`（基准由 `default_checkbox_recipe()` 定义）。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `indicator.fill` | `transparent(background)`（`checked` 或 `indeterminate` 规则覆写为 `primary`；未选 `hovered`/`pressed` 为 `primary` @ `0.10F`/`0.16F`） | 复选框指示块底色 |
| `indicator.border` / `border_width` | `ColorToken::input`（`checked`/`indeterminate` 覆写为 `primary`） / `ScalarToken::border_thin`（`1.0F`） | 指示块描边与线宽（逻辑 px） |
| `indicator.radius` | `4.0F` | 指示块圆角半径（逻辑 px） |
| `check` | `ColorToken::primary_foreground` | 选中对勾与半选横杠颜色（实例可通过 `CheckboxRecipeRule::check_color` 覆盖） |
| `label.color` / `font_size` / `role` | `ColorToken::foreground` / `ScalarToken::typography_role_label`（`14.0F`） / `TypographyRole::label` | 标签文本样式 |
| `focus.color` / `width` | `ColorToken::ring` / `0.0F`（`focused` 规则设为 `border_focus_ring = 2.0F`） | 围绕整体控件的焦点环 |
| `metrics.box_size` | `16.0F` | 复选框指示块边长（逻辑 px） |
| `metrics.gap` | `ScalarToken::spacing_sm`（`8.0F`） | 指示块与标签间距（逻辑 px） |
| `metrics.min_height` | `32.0F` | 单行模式最小高度（多行模式自然高度取 `max(box_size, 文本高度)`，再套用父布局约束） |

`CheckboxRecipeRule` 支持三个可选选择器字段：`checked`、`indeterminate`、`state`（均严格匹配，留空为通配）。当勾选态、半选态或交互态切换时，仅在 `box_size`、`gap` 或非上下文覆盖的 `font_size` 发生变化时触发布局重排，纯颜色变化只标记重绘。

### 实例级配方覆盖示例

```cpp
auto accent_box = ui.make<widget::Checkbox>("接收重要安全警报", true)
                      .configure([](widget::Checkbox& box) {
                          box.set_override(theme::CheckboxRecipeRule {
                              .indicator_fill = theme::ThemeColor::token(theme::ColorToken::info),
                              .indicator_border = theme::ThemeColor::token(theme::ColorToken::info),
                              .indicator_radius = theme::ThemeScalar::literal(6.0F),
                              .check_color = theme::ThemeColor::token(
                                  theme::ColorToken::info_foreground
                              ),
                              .metrics_box_size = theme::ThemeScalar::literal(18.0F),
                          });
                      })
                      .build();
```

---

## 最佳实践与常见陷阱

- **默认单行模式不会自动折行且可能溢出窄容器**：`label_max_lines` 默认为 `1`，标签按自然文本宽度绘制。在窄侧栏或卡片中展示较长文案时，请搭配 `.width(widget::authoring::fill).label_max_lines(0)` 开启折行；当可用宽度扣除 `box_size + gap` 后为 `0` 时，多行模式会跳过文本排版与绘制但仍保留完整无障碍 `label`。
- **注意双向绑定 `Signal<bool>` 与半选态的交互**：`ui.make<Checkbox>(signal, label)` 会在 `signal` 变化时调用 `set_checked(...)`，而 `set_checked(...)` 总是清除 `indeterminate`。需要管理三态「全选」复选框时，应使用无信号构造并在 `ui.effect(...)` 中显式调用 `set_checked` / `set_indeterminate`（见上方三态示例）。
- **`set_checked()` 与 `set_indeterminate()` 均为静默写入**：两者都不会触发 `on_change` 或 `checked_changed()`，避免状态同步死循环。

---

## 相关组件

- [`Switch`](switch.md) —— 即时生效的布尔拨动开关
- [`RadioButton`](radio_button.md) —— 共享 `RadioGroup` 的互斥单选按钮
- [`Toggle`](toggle.md) —— 按钮外观的两态切换开关
- [`ToggleGroup`](toggle_group.md) —— 协调一组 `Toggle` 的单选/多选与键盘漫游

---

## 已知边界

- `on_change` 与 `checked_changed()` 的载荷固定为二态 `bool`，不包含「进入半选态」的事件类型（半选态只能由程序通过 `set_indeterminate(true)` 进入）。
- 当前无内置自定义指示器图标或副标题描述槽位；如需带说明副文案的选项项，请在 `Column` 中组合 `Checkbox` 与 [`Label`](label.md)。
