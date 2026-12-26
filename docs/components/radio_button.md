# RadioButton / RadioGroup

`RadioButton` 是互斥单选控件，配合非场景节点协调对象 `RadioGroup` 在多个可见选项中保证**至多一项被选中**，适用于设置项单选、配送方式、计费周期等需要同时展示全部选项以便直观比较的场景。组内原生支持方向键循环漫游、首尾键跳转、按标签前缀（typeahead）快速定位、自动跳过禁用成员，以及完整的无障碍集合位置语义（`pos_in_set` / `set_size`）。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/radio_button_dark.png">
  <img alt="RadioButton 组件外观预览" src="images/radio_button_light.png" width="740">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/radio_button.hpp>` 与 `#include <nandina/widget/radio_group.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `RadioButton`：`widget::primitives::Pressable` → `scene::NanControl`；`RadioGroup`：`std::enable_shared_from_this<RadioGroup>`（非场景节点） |
| 声明式入口 | `ui.make<widget::RadioButton>(label)` / `ui.make<widget::RadioButton>(label, group)`（`RadioGroup` 直接调用 `widget::RadioGroup::create()`） |
| 直接工厂 | `widget::RadioButton::create(label = {}, group = nullptr, theme = ...)` / `widget::RadioGroup::create()` |
| 语义角色 | `RadioButton`：`semantics::Role::radio`（含 `collection` 位置信息）；`RadioGroup`：非节点，不进入无障碍树 |
| 主题配方 | `theme::RadioButtonRecipe` / `theme::RadioButtonRecipeRule` / `theme::ResolvedRadioButtonStyle`（`RadioGroup` 无独立配方） |

---

## 何时使用

当候选项数量适中（通常 2~6 项）、用户需要一眼扫视全部选项并从中单选其一时，使用 `RadioButton` + `RadioGroup`：

| 场景 | 建议 |
| --- | --- |
| 表单中 2~6 个直观展开的互斥单选项（如主题模式、计费方案、排序基准） | **本组件**（`RadioButton` + `RadioGroup`） |
| 多个可独立勾选的布尔选项，或需要半选（`indeterminate`）态 | 改用 [`Checkbox`](checkbox.md) |
| 即时生效的单个开/关设置项 | 改用 [`Switch`](switch.md) |
| 工具栏中按钮外观的单选/多选组（方向键只移焦点不改值） | 改用 [`ToggleGroup`](toggle_group.md) + [`Toggle`](toggle.md) |
| 候选项较多（如 7 项以上或省市列表），需要折叠为下拉弹层 | 改用 [`Select`](select.md) |

---

## 快速开始

### 声明式写法（推荐）

先创建共享的 `RadioGroup`，再将同一个 `group` 传入每个 `RadioButton`；监听 `group->selection_changed()` 可统一接收点击、回车/空格、方向键与 typeahead 触发的全部单选变更：

```cpp
#include <nandina/widget/radio_button.hpp>
#include <nandina/widget/radio_group.hpp>

auto plan_group = widget::RadioGroup::create();
auto& selected_plan = ui.signal<int>(0);

ui.connect(plan_group->selection_changed(), [&selected_plan](int index) {
    selected_plan.set(index);
});

auto plans = ui.column(
    ui.make<widget::RadioButton>("个人版（免费）", plan_group).checked(true),
    ui.make<widget::RadioButton>("专业版", plan_group),
    ui.make<widget::RadioButton>("企业版", plan_group)
).gap(6.0F);
```

### 直接构造写法

```cpp
auto group = widget::RadioGroup::create();
auto opt_a = widget::RadioButton::create("按时间排序", group);
auto opt_b = widget::RadioButton::create("按名称排序", group);

opt_a->set_checked(true); // 静默设定默认选中项
```

---

## 常见用法

### 横向或网格自由排布

`RadioGroup` 不是场景节点，成员可以放进 `Row`、`Column`、`Grid` 甚至带说明文案的复合卡片中，只要按视觉顺序注册到同一个 `group` 即可：

```cpp
auto theme_group = widget::RadioGroup::create();

auto appearance_row = ui.row(
    ui.make<widget::RadioButton>("浅色", theme_group).checked(true),
    ui.make<widget::RadioButton>("深色", theme_group),
    ui.make<widget::RadioButton>("跟随系统", theme_group)
).gap(16.0F);
```

### 组内含禁用成员时的键盘漫游与前缀跳转（Typeahead）

`RadioGroup` 每次执行键盘漫游、步进或前缀查找前，都会按成员的实时 `!disabled()` 状态同步过滤条件：
- 方向键（`Up`/`Down`/`Left`/`Right`）、`Home`/`End`/`PageUp`/`PageDown` 会自动跳过所有 `disabled()` 成员；
- 输入可打印字符（如连续输入 `pr`）会按成员 `label()` 的 ASCII 大小写不敏感前缀匹配，同样跳过禁用项，并将焦点与选中态一并移动到匹配成员；
- 当焦点离开整个单选组时，typeahead 缓冲会立即重置；停留在组内时，0.5 秒无新输入后自动清空。

```cpp
auto shipping_group = widget::RadioGroup::create();

auto shipping = ui.column(
    ui.make<widget::RadioButton>("Standard 常规快递", shipping_group).checked(true),
    ui.make<widget::RadioButton>("Priority 当日达（已满额）", shipping_group).disabled(true),
    ui.make<widget::RadioButton>("Pickup 门店自提", shipping_group)
).gap(6.0F);
```

### 静默程序化同步 vs 触发事件选中

- **静默同步初值 / 外部状态**：调用 `radio->set_checked(true)`。即使成员已加入 `RadioGroup`，`set_checked()` 仍会通过内部 `sync_checked()` **自动取消组内旧选中项并维护 `group->selected()` 互斥不变量**，但**不会**触发 `on_change`、`checked_changed()` 或 `group->selection_changed()`；
- **带组通知的程序化切换**：调用 `group->select(radio.get())` 会互斥切换并触发 `group->selection_changed()`（不触发单个成员的 `on_change`）；
- **模拟单个选项用户激活**：调用 `radio->select()` 会经由 `group->select(this)` 完成互斥并额外触发该成员的 `on_change(true)` 与 `checked_changed_(true)`。

```cpp
auto group = widget::RadioGroup::create();
auto light = ui.make<widget::RadioButton>("浅色", group).build();
auto dark = ui.make<widget::RadioButton>("深色", group).build();

// 1. 静默恢复配置，不触发任何业务回调
dark->set_checked(true); // light 保持 false，group->selected_index() == 1

// 2. 触发 group->selection_changed(0)
group->select(light.get());
```

### 响应外部状态变化（`selection_changed`）

```cpp
auto& delivery = ui.signal<int>(0);
auto group = widget::RadioGroup::create();

auto standard = ui.make<widget::RadioButton>("普通配送", group).checked(true).build();
auto express = ui.make<widget::RadioButton>("加急配送", group).build();

ui.connect(group->selection_changed(), [&delivery](int index) {
    delivery.set(index);
});
```

---

## 外观、变体与状态

`RadioButton` 无独立的 tone / treatment 枚举；外观由 `checked` 布尔态与交互视觉状态 `theme::RadioButtonVisualState` 共同决定。

### 交互视觉状态（`theme::RadioButtonVisualState`）

按优先级从高到低依次解析：`disabled` > `pressed` > `hovered` > `focused` > `normal`。

| 状态 | 默认规则表现 |
| --- | --- |
| `normal`（未选） | 透明底 + `input` 圆形边框（`border_thin = 1.0F`、`radius_full`） |
| `normal`（已选） | `primary` 圆形边框 + 居中 `primary` 实心圆点（半径 `box_size * 0.25F`） |
| `hovered`（未选） | 圆形指示器叠加 `primary` @ `opacity_hover_overlay`（`0.10F`） |
| `pressed`（未选） | 圆形指示器叠加 `primary` @ `opacity_pressed_overlay`（`0.16F`） |
| `focused` | 围绕整体控件绘制焦点环（`border_focus_ring = 2.0F`） |
| `disabled` | 解析末尾将 `indicator.fill`、`indicator.border`、`dot`、`label.color` 的 alpha 乘以 `opacity_disabled`（`0.45F`） |

> 焦点环在绘制期独立按 `RadioButtonVisualState::focused` 解析，鼠标悬停或按下已聚焦的单选项时不会让焦点环消失。

---

## 结构与槽位

- `RadioButton` 是**无子槽位的叶子控件**：左侧绘制圆形指示器（`BoxPainter`）与选中时的居中实心圆点（`draw_circle`，半径为 `box_size * 0.25F`），右侧由内部值成员 `primitives::Text` 渲染单行裁剪标签（`max_lines = 1`、`TextOverflow::clip`），焦点环围绕整个控件外框。
- `RadioGroup` 是**非场景节点协调对象**（继承 `std::enable_shared_from_this<RadioGroup>`）：每个成员通过 `std::shared_ptr<RadioGroup>` 持有组，构造或 `set_group()` 时自动注册，析构或换组时自动注销；持焦点的成员在 `on_process(dt)` 中代为推进组的 typeahead 超时时钟。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式独立构造 | `ui.make<widget::RadioButton>(std::string label = {})` | 创建独立 `NodeBuilder<RadioButton>`（不属任何组） |
| 声明式组内构造 | `ui.make<widget::RadioButton>(std::string label, std::shared_ptr<RadioGroup> group)` | 创建并立即注册到共享 `RadioGroup` |
| `RadioButton` 静态工厂 | `RadioButton::create(std::string label = {}, std::shared_ptr<RadioGroup> group = nullptr, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<RadioButton>` |
| `RadioButton` 构造函数 | `explicit RadioButton(std::string label = {}, std::shared_ptr<RadioGroup> group = nullptr, theme::NanTheme theme = theme::default_theme())` | 直接构造 |
| `RadioGroup` 静态工厂 | `RadioGroup::create()` | 返回 `std::shared_ptr<RadioGroup>`（无 `ComponentTraits`，不可用 `ui.make<RadioGroup>()`） |

### 构建器链式方法（`NodeBuilder<RadioButton>`）

> 通用 `scene::NanControl` 布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、表现层方法与 `.configure(...)` 同样适用。
> 注意：`set_label(...)`、`set_group(...)`、`set_override(...)`、`set_theme(...)` 无独立 `NodeBuilder` 简写；标签与组请通过构造参数传入或在 `.configure([](widget::RadioButton& r) { ... })` 中调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.checked(value)` | `bool` | 调用 `set_checked(value)`（静默设置初值并同步所属 `RadioGroup` 互斥状态） |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.on_change(handler)` | `std::function<void(bool)>` | 安装作用域守卫的选中回调（`set_on_change`） |
| `.on_click(handler)` | `std::function<void()>` | 安装作用域守卫的点击回调（继承自 `Pressable`） |
| `.on_press(handler)` / `.on_release(handler)` / `.on_cancel(handler)` | `std::function<void()>` | 指针按压生命周期回调（继承自 `Pressable`） |
| `.on_hover_changed(handler)` / `.on_focus_changed(handler)` | `std::function<void(bool)>` | 悬停与焦点变化回调（继承自 `Pressable`） |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### `RadioButton` 实例方法参考

#### 内容、状态与分组

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_label(std::string label)` / `label() const` | `void` / `std::string_view` | 设置或查询单行标签文本（同时作为无障碍 `label` 与 typeahead 匹配文本） |
| `set_checked(bool checked)` / `checked() const` | `void` / `bool` | **静默**设置或查询选中态（默认 `false`），**不触发** `on_change`、`checked_changed()` 或 `group->selection_changed()`。若已加入 `RadioGroup`，会经 `sync_checked()` 静默维护组内互斥（置 `true` 取消原选中项，置 `false` 若自身是当前选中项则清空 `group->selected()`） |
| `select()` | `void` | 用户/语义激活入口：禁用时为 no-op；非禁用时若属于组则调用 `group->select(this)`，否则将自身置 `true`。仅在由 `false → true` 时触发 `on_change(true)` 与 `checked_changed_.emit(true)`（再次选中已选中的项不会取消、也不重复发事件）。执行期间持有自身与组的局部强引用并拷贝回调，允许回调内销毁控件 |
| `set_group(std::shared_ptr<RadioGroup> group)` / `group() const` | `void` / `const std::shared_ptr<RadioGroup>&` | 加入、切换或退出（传 `nullptr`）单选组；自动注销旧组并注册新组，同时更新组内所有成员的无障碍 `collection` 索引 |
| `set_disabled(bool disabled)` / `disabled() const` | `void` / `bool` | 继承自 `Pressable`；禁用时取消按下态、清除 hover/focus 并释放焦点 |
| `hovered() const` / `pressed() const` / `focused() const` | `bool` | 继承自 `Pressable`，查询当前交互状态 |

#### 事件、主题与文本管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_change(std::function<void(bool)> callback)` | `void` | 仅当经本控件 `select()`（点击、`Enter`/`Space`、语义 `Action::activate`）由未选变为选中时以 `true` 触发；方向键/typeahead 漫游或兄弟选项互斥取消**不会**触发此回调（整组监听请改用 `RadioGroup::selection_changed()`） |
| `checked_changed() const` | `const reactive::Event<bool>&` | 同一次 `select()` 发出的多播事件 |
| `set_override(theme::RadioButtonRecipeRule rule)` | `void` | 类型化增量覆盖；主题切换时保留并重新解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（不再跟随全局切换） |
| `visual_state() const` / `resolved_style() const` | `RadioButtonVisualState` / `ResolvedRadioButtonStyle` | 查询当前交互态与解析样式 |
| `set_text_pipeline(...)` / `text_pipeline() const` | `void` / `text::TextPipeline` | 设置或查询内部文本管线 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 注入默认文本管线与字体上下文 |

### `RadioGroup` 实例方法参考

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `RadioGroup::create()` | `std::shared_ptr<RadioGroup>` | 创建共享单选协调对象 |
| `register_radio(RadioButton* radio)` | `void` | 由 `RadioButton` 构造与 `set_group()` 自动维护；仅接受 `radio->group().get() == this` 且未注册的成员（跨组或独立注册直接忽略）。若新成员已选中且组尚无选中项则记为 `selected_`，否则将其静默置 `false` |
| `unregister_radio(RadioButton* radio)` | `void` | 由 `RadioButton` 析构与 `set_group()` 自动维护；清零退出成员的 `collection` 并重算其余成员的 `pos_in_set` / `set_size` |
| `select(RadioButton* radio)` | `void` | 互斥选中指定成员：`nullptr`、已选中、未注册或 `disabled()` 均为 no-op。执行期间自保活组与目标控件，静默取消旧选中项、选中目标项，并发出 `selection_changed_.emit(selected_index())`（不触发成员自身的 `on_change`/`checked_changed`） |
| `selected() const` / `selected_index() const` | `RadioButton*` / `int` | 查询当前选中成员指针（无选中为 `nullptr`）或注册索引（无选中返回 `-1`） |
| `move_focus(RadioButton* from, int direction)` | `bool` | 组内方向步进（`direction < 0` 上一项 / `> 0` 下一项，`0` 返回 `false`），按实时 `!disabled()` 过滤循环移动焦点并同步选中；回调内若释放组或禁用目标，落地焦点前会做安全校验 |
| `handle_key(RadioButton* from, const scene::KeyEvent& event)` | `bool` | 真实按键漫游入口（由 `RadioButton::on_input()` 转发）：处理四向方向键、`Home`/`End`/`PageUp`/`PageDown`，同步移动焦点与选中；非导航键返回 `false` |
| `handle_text(RadioButton* from, const scene::TextInputEvent& event)` | `bool` | 真实文本输入 typeahead 入口（由 `RadioButton::on_input()` 转发）：按成员 `label()` 前缀匹配跳过禁用项并同步移动焦点与选中 |
| `handle_text(std::string_view text)` | `bool` | 便捷 typeahead 入口：自动以当前聚焦成员、其次当前选中成员、最后以首项前一位（从索引 0 开始查找）为起点按前缀匹配并同步选中 |
| `advance_time(float dt)` | `void` | 推进 typeahead 超时时钟（默认 `0.5F` 秒；由持焦点的成员在 `on_process(dt)` 中自动转发） |
| `typeahead_buffer() const` | `std::string_view` | 查询当前 typeahead 前缀缓冲 |
| `selection_changed() const` | `const reactive::Event<int>&` | 当前选中索引变化事件（载荷为新选中成员的注册索引） |

---

## 交互行为（键盘、指针与焦点）

组内漫游由共享的 [`RovingFocus`](selection_and_navigation.md) 以 `RovingMovement::focus_and_selection` + `RovingOrientation::both` 模式驱动：

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `!disabled()` 时可获焦点；焦点离开整个 `RadioGroup` 时自动清空 typeahead 缓冲 |
| `Enter` / `Space` | 聚焦状态下**首次按下**（非 `repeat`）调用 `select()`（再次激活已选中项不取消选中） |
| `Left` / `Up` | 属于 `RadioGroup` 时跳过 `disabled()` 成员循环移动焦点并**同步选中**上一个可用成员（支持按键 repeat） |
| `Right` / `Down` | 属于 `RadioGroup` 时跳过 `disabled()` 成员循环移动焦点并**同步选中**下一个可用成员（支持按键 repeat） |
| `Home` / `End` / `PageUp` / `PageDown` | 跳到首个 / 最后一个非禁用成员并同步移动焦点与选中（支持 repeat；`PageUp`/`PageDown` 等价于 `Home`/`End`） |
| 可打印单字符（typeahead） | 属于 `RadioGroup` 时按非禁用成员 `label()` 执行 ASCII 大小写不敏感前缀匹配，同步移动焦点与选中；无匹配不改变焦点；0.5 秒无输入或焦点离组后清空缓冲 |
| `Escape` | 不处理，交由外层容器 |
| 鼠标左键按下 / 释放 | 在控件内按下并悬停释放时调用 `select()`（再次点击已选中项不取消选中） |
| 禁用态（`disabled == true`） | `is_focusable()` 返回 `false`，`RadioButton::on_input()` 在方向键分支前优先守卫 `disabled()`；`RadioButton::select()` 与 `RadioGroup::select()` 均为 no-op，漫游与 typeahead 实时跳过禁用成员 |

---

## 无障碍语义

以 `RadioButton::semantics_properties()` 与 `RadioButton::on_semantics_action()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::radio` |
| `label` | 当前 `label()` |
| `value` / `hint` | 空 |
| `state` | `focusable = !disabled()`、`focused = focused()`、`disabled = disabled()`、`checked = checked_` |
| `actions` | 禁用时为 `Action::none`；非禁用时为 `Action::activate \| Action::focus` |
| `collection` | 属于 `RadioGroup` 时自动填充：`pos_in_set`（1-based 注册位置）、`set_size`（组内已注册成员总数，含禁用项）、`level = 0`，增删成员时同步刷新整组；独立 `RadioButton` 三个字段均为 `0` |
| 语义动作执行 | `on_semantics_action(Action::activate)` 在非禁用时调用 `activate()`，经 `Pressable::emit_click()` 触发自保活 `select()` |

---

## 主题、配方与实例级定制

配方类型：`theme::RadioButtonRecipe` / `theme::RadioButtonRecipeRule` / `theme::ResolvedRadioButtonStyle`（基准由 `default_radio_button_recipe()` 定义）。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `indicator.fill` | `transparent(background)`（未选 `hovered`/`pressed` 规则叠加 `primary` @ `0.10F`/`0.16F`） | 外圆指示器底色 |
| `indicator.border` / `border_width` / `radius` | `ColorToken::input`（`checked=true` 规则覆写为 `primary`） / `ScalarToken::border_thin`（`1.0F`） / `ScalarToken::radius_full` | 外圆描边与圆形圆角 |
| `dot` | `ColorToken::primary` | 选中时中心实心圆点颜色（半径 `box_size * 0.25F`） |
| `label.color` / `font_size` / `role` | `ColorToken::foreground` / `ScalarToken::typography_role_label`（`14.0F`） / `TypographyRole::label` | 单行标签样式 |
| `focus.color` / `width` | `ColorToken::ring` / `0.0F`（`focused` 规则设为 `border_focus_ring = 2.0F`） | 围绕整体控件的焦点环 |
| `metrics.box_size` | `16.0F` | 外圆指示器直径（逻辑 px） |
| `metrics.gap` | `ScalarToken::spacing_sm`（`8.0F`） | 指示器与标签间距（逻辑 px） |
| `metrics.min_height` | `32.0F` | 控件最小高度（逻辑 px） |

`RadioButtonRecipeRule` 支持可选选择器 `checked` 与 `state`（严格匹配）。

### 实例级配方覆盖示例

```cpp
auto accent_radio = ui.make<widget::RadioButton>("高优先级通道", group)
                        .configure([](widget::RadioButton& r) {
                            r.set_override(theme::RadioButtonRecipeRule {
                                .indicator_border = theme::ThemeColor::token(
                                    theme::ColorToken::info
                                ),
                                .dot_color = theme::ThemeColor::token(theme::ColorToken::info),
                                .metrics_box_size = theme::ThemeScalar::literal(18.0F),
                            });
                        })
                        .build();
```

---

## 最佳实践与常见陷阱

- **统一在 `RadioGroup::selection_changed()` 上监听单选变化，而不是只绑单个 `RadioButton::on_change()`**：方向键漫游与 typeahead 会经 `RadioGroup::select()` 直接切换选中项并触发 `group->selection_changed()`，但**不会**调用单个成员的 `on_change()` 或 `checked_changed()`；点击新选项取消旧选项时，旧选项也不会收到 `on_change(false)`。
- **成员创建/加入顺序决定键盘漫游与无障碍 `pos_in_set` 顺序**：务必让构造 `RadioButton(label, group)` 的顺序与它在 `Row` / `Column` 中的视觉顺序一致。
- **不要直接调用 `group->register_radio()` 替代 `set_group()`**：`register_radio()` 会校验 `radio->group().get() == this`，直接对未关联该组的 `RadioButton` 调用会被静默忽略；切换所属组请始终调用 `radio->set_group(new_group)`。
- **单选组一旦有选中项，用户无法通过再次点击把它变成「全未选」**：这是单选按钮的标准语义；若需要「允许全部取消」的互斥切换，请改用 [`ToggleGroup`](toggle_group.md)（`single` + `allow_empty = true`）或提供显式的「无 / 默认」单选项。

---

## 相关组件

- [`Checkbox`](checkbox.md) —— 独立布尔复选框（可多选、支持半选三态）
- [`Switch`](switch.md) —— 即时生效的布尔拨动开关
- [`ToggleGroup`](toggle_group.md) —— 按钮外观的单选/多选组（方向键只移焦点）
- [`Select`](select.md) —— 候选项较多时的下拉单选框
- [`selection_and_navigation`](selection_and_navigation.md) —— 组内漫游与 typeahead 键盘模型

---

## 已知边界

- `RadioGroup` 不是场景树节点：不会自动在无障碍树中生成 `radiogroup` 分组容器节点，也不支持 `ui.make<RadioGroup>()`。
- 标签仅支持单行裁剪（`TextOverflow::clip`、`max_lines = 1`），无多行折行选项。
- 组内键盘漫游固定为 `RovingOrientation::both`（四向方向键均响应），暂不支持单独限制为仅横向或仅纵向，且 RTL 下左右键极性暂未反转。
