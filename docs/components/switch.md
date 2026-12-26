# Switch

`Switch` 是用于表达**即时生效**布尔状态的拨动开关控件（胶囊轨道 + 圆形滑块 + 右侧单行标签），适用于系统偏好、功能开关与实时状态切换。它内置滑块位移与轨道混色平滑过渡动画，支持自动遵循 `reduced_motion` 减弱动效设置，并在挂载就绪前跳过首帧过渡以避免界面闪动。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/switch_dark.png">
  <img alt="Switch 组件外观预览" src="images/switch_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/switch.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `widget::primitives::Pressable` → `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Switch>(label, checked)` / `ui.make<widget::Switch>(signal, label)` |
| 直接工厂 | `widget::Switch::create(label = {}, checked = false, theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::switch_control` |
| 主题配方 | `theme::SwitchRecipe` / `theme::SwitchRecipeRule` / `theme::ResolvedSwitchStyle` |

---

## 何时使用

当切换动作代表「打开 / 关闭某项功能或系统设置」且通常立即生效时使用 `Switch`；若属于需随表单一并提交的多项勾选或工具栏按钮开关，应改用对应组件：

| 场景 | 建议 |
| --- | --- |
| 即时生效的功能或偏好开关（如开启自动保存、启用通知、暗色模式） | **本组件**（`Switch`） |
| 表单勾选、同意协议、多选列表或需要半选（`indeterminate`）态 | 改用 [`Checkbox`](checkbox.md) |
| 工具栏中按钮形态的两态开关（如加粗、静音、网格对齐） | 改用 [`Toggle`](toggle.md) 或 [`ToggleGroup`](toggle_group.md) |
| 在多个互斥选项中单选其一 | 改用 [`RadioButton`](radio_button.md) 或 [`Select`](select.md) |

---

## 快速开始

### 声明式写法（推荐）

传入 `reactive::Signal<bool>` 即可建立双向绑定，自动继承当前主题并由构建作用域守卫回调生命周期：

```cpp
#include <nandina/widget/switch.hpp>

auto& auto_save = ui.signal<bool>(true);

auto sw = ui.make<widget::Switch>(auto_save, "自动保存工作区")
              .build();
```

### 直接构造写法

脱离 `BuildContext` 时，可使用静态工厂 `Switch::create(...)`：

```cpp
auto sw = widget::Switch::create("启用硬件加速", false);
sw->set_on_change([](bool enabled) {
    // 应用新的开关状态
});
```

---

## 常见用法

### 设置面板中的双向绑定开关

多个 `Switch` 配合 `Column` 与 `Signal<bool>` 构建设置列表：

```cpp
auto& notifications = ui.signal<bool>(true);
auto& compact_mode = ui.signal<bool>(false);

auto settings = ui.column(
    ui.make<widget::Switch>(notifications, "允许桌面通知"),
    ui.make<widget::Switch>(compact_mode, "紧凑行高模式")
).gap(8.0F);
```

### 在回调中按条件拦截或撤销切换

`Switch::toggle()` 会先更新 `checked()`，调用 `on_change(next)`，最后以**回调返回时的实时 `checked()`** 触发 `checked_changed()`。这意味着若应用在 `on_change` 中校验权限失败并调用 `set_checked(false)` 撤销切换，双向绑定的 `Signal<bool>` 也会保留撤销后的值：

```cpp
auto& root_mode = ui.signal<bool>(false);
std::weak_ptr<widget::Switch> weak_sw;

auto sw = ui.make<widget::Switch>(root_mode, "启用管理员调试模式")
              .on_change([&weak_sw](bool next) {
                  if (next && !has_admin_permission()) {
                      if (auto control = weak_sw.lock()) {
                          control->set_checked(false); // 撤销切换，root_mode 保持 false
                      }
                  }
              })
              .build();
weak_sw = sw;
```

### 滑块过渡动画、`on_ready()` 初值与减弱动效（`reduced_motion`）

- **初值无闪烁**：在构造期间、离树状态、重新挂载期间，以及节点自身与所有祖先的 `on_ready()` 返回之前，调用 `set_checked(...)` 都会**直接到位**而不播放滑块动画；因此父容器可以在 `on_ready()` 中安全初始化子开关状态。
- **树内平滑过渡**：挂载就绪（`is_tree_ready() == true`）后，无论是用户点击还是程序调用 `set_checked(...)`，只要显示位置与目标位置不同，滑块都会按 `thumb_transition_duration`（默认 `motion_short_duration = 0.12F` 秒）使用 `ease_in_out` 曲线平滑过渡；滑块左缘、滑块尺寸、轨道宽高与轨道填色同步插值，且中途反向时会从当前显示位置重新计时。
- **减弱动效（`reduced_motion`）**：当系统或 `ThemeManager` 开启 `reduced_motion` 时，`AnimationHost` 会立即完成在途滑块过渡，后续切换直接到位，不产生逐帧动画开销。

```cpp
auto smooth_sw = ui.make<widget::Switch>("平滑滚动", false)
                     .configure([](widget::Switch& s) {
                         // 覆盖过渡时长为 200ms；设为 0.0F 可彻底关闭该实例的滑块动画
                         s.set_override(theme::SwitchRecipeRule {
                             .thumb_transition_duration = theme::ThemeScalar::literal(0.20F),
                         });
                     })
                     .build();
```

### 禁用态联动

```cpp
auto& network_online = ui.signal<bool>(false);
auto& offline = ui.computed<bool>([&network_online] { return !network_online.get(); });

auto sync_sw = ui.make<widget::Switch>("云端实时同步", false).build();
ui.bind(sync_sw, &widget::Switch::set_disabled, offline);
```

---

## 外观、变体与状态

`Switch` 无独立的 tone / treatment 枚举；外观由 `checked` 布尔态与交互视觉状态 `theme::SwitchVisualState` 共同决定。

### 交互视觉状态（`theme::SwitchVisualState`）

按优先级从高到低依次解析：`disabled` > `pressed` > `hovered` > `focused` > `normal`。

| 状态 | 默认规则表现 |
| --- | --- |
| `normal`（关 / 开） | 胶囊轨道 `input`（关）或 `primary`（开），圆形滑块 `background` |
| `hovered`（关） | 轨道为 `mix(muted, primary, opacity_hover_overlay)`（`0.10F`） |
| `pressed`（关） | 轨道为 `mix(muted, primary, opacity_pressed_overlay)`（`0.16F`） |
| `hovered`（开） | 轨道为 `mix(primary, primary_foreground, opacity_hover_overlay)`（`0.10F`） |
| `pressed`（开） | 轨道为 `mix(primary, primary_foreground, opacity_pressed_overlay)`（`0.16F`） |
| `focused` | 围绕胶囊轨道外缘绘制焦点环（`border_focus_ring = 2.0F`） |
| `disabled` | 解析末尾将 `track.fill`、`track.border`、`thumb.fill`、`label.color` 的 alpha 乘以 `opacity_disabled`（`0.45F`） |

> 焦点环在绘制期独立按 `SwitchVisualState::focused` 解析，鼠标悬停或按下已聚焦的开关时不会遮盖或消除焦点环。

---

## 结构与槽位

`Switch` 是**无子槽位的叶子控件**：
- 左侧绘制圆角胶囊轨道（`BoxPainter`）与内嵌圆形滑块（`BoxPainter`，未勾选靠左、勾选靠右，过渡期在两端解析出的几何与填色间实时插值）；
- 右侧由内部值成员 `primitives::Text` 绘制单行裁剪标签（`max_lines = 1`、`TextOverflow::clip`）；
- 焦点环仅围绕左侧轨道矩形（`track`）绘制，圆角沿用 `style.track.radius`。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式静态构造 | `ui.make<widget::Switch>(std::string label = {}, bool checked = false)` | 创建 `NodeBuilder<Switch>`，自动注入 `ui.theme()` 并守卫回调生命周期 |
| 声明式双向绑定 | `ui.make<widget::Switch>(reactive::Signal<bool>& checked, std::string label = {})` | 初始同步 `checked.get()`，并双向绑定 `set_checked` 与 `checked_changed()` |
| 静态工厂 | `Switch::create(std::string label = {}, bool checked = false, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Switch>` |
| 构造函数 | `explicit Switch(std::string label = {}, bool checked = false, theme::NanTheme theme = theme::default_theme())` | 直接构造，默认关闭 |

### 构建器链式方法（`NodeBuilder<Switch>`）

> 通用 `scene::NanControl` 布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、表现层方法与 `.configure(...)` 同样适用。
> 注意：`set_label(...)`、`set_override(...)`、`set_theme(...)` 无独立 `NodeBuilder` 简写，请在构造参数中传入或通过 `.configure([](widget::Switch& s) { ... })` 调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.checked(value)` | `bool` | 调用 `set_checked(value)`（静默设置初值，构建期无动画） |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.on_change(handler)` | `std::function<void(bool)>` | 安装作用域守卫的切换回调（`set_on_change`） |
| `.on_click(handler)` | `std::function<void()>` | 安装作用域守卫的点击回调（继承自 `Pressable`，在 `toggle()` 之后触发） |
| `.on_press(handler)` / `.on_release(handler)` / `.on_cancel(handler)` | `std::function<void()>` | 指针按压生命周期回调（继承自 `Pressable`） |
| `.on_hover_changed(handler)` / `.on_focus_changed(handler)` | `std::function<void(bool)>` | 悬停与焦点变化回调（继承自 `Pressable`） |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### 实例方法参考

#### 内容与状态

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_label(std::string label)` / `label() const` | `void` / `std::string_view` | 设置或查询右侧单行标签文本，触发布局与语义更新 |
| `set_checked(bool checked)` / `checked() const` | `void` / `bool` | **静默**设置或查询逻辑状态（默认 `false`），**不触发** `on_change` 与 `checked_changed()`。在节点及其全部祖先 `on_ready()` 返回后更改会启动滑块过渡；构建期、进出树回调内与离树写入均直接到位 |
| `toggle()` | `void` | 非禁用时立即翻转 `checked()`（启动滑块过渡），先调用 `on_change(next)`，再以当前 `checked()` 发出 `checked_changed()`。执行期间控件自保活并共享持有一份回调副本，允许回调内销毁控件或撤销状态；禁用时为 no-op |
| `set_disabled(bool disabled)` / `disabled() const` | `void` / `bool` | 继承自 `Pressable`；设为 `true` 时取消按下态、清除 hover/focus，并在持有场景树焦点时释放焦点 |
| `hovered() const` / `pressed() const` / `focused() const` | `bool` | 继承自 `Pressable`，查询当前交互状态 |

#### 事件与响应式通知

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_change(std::function<void(bool)> callback)` | `void` | 用户激活或调用 `toggle()` 时同步触发（程序化 `set_checked` 与过渡动画结束均不触发）；支持回调内安全销毁控件 |
| `checked_changed() const` | `const reactive::Event<bool>&` | 同一次 `toggle()` 在 `on_change` 返回后发出的多播事件，载荷为当前实时 `checked()` |
| `set_on_click` / `set_on_press` / `set_on_release` / `set_on_cancel` / `set_on_hover_changed` / `set_on_focus_changed` | `void` | 继承自 `Pressable` 的底层交互回调 |

#### 主题、样式与文本管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::SwitchRecipeRule rule)` | `void` | 类型化增量覆盖；主题切换时保留并重新解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（不再跟随全局 `ThemeManager` 切换） |
| `visual_state() const` | `theme::SwitchVisualState` | 查询当前生效交互态 |
| `resolved_style() const` | `theme::ResolvedSwitchStyle` | 解析并返回当前状态叠加实例覆盖后的具体样式 |
| `set_text_pipeline(text::TextPipeline)` / `text_pipeline() const` | `void` / `text::TextPipeline` | 显式设置或查询内部文本管线 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 由场景树或测试宿主注入默认文本管线与字体上下文 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `!disabled()` 时可获焦点，焦点变化触发 `on_focus_changed` 并围绕轨道绘制焦点环 |
| `Enter` / `Space` | 聚焦状态下**首次按下**（非 `repeat`）调用 `toggle()` 并消费事件 |
| `Escape` / 方向键 | 不处理，交由父容器处理 |
| 鼠标左键按下 / 释放 | 按下置 `pressed = true`、请求指针捕获并触发 `on_press`；在控件内悬停释放时调用 `toggle()` 并依次触发 `on_release`、`on_change`、`checked_changed`、`on_click`；移出控件时取消按下态并触发 `on_cancel` |
| 禁用态（`disabled == true`） | `is_focusable()` 返回 `false`，`toggle()` 为 no-op，忽略全部键鼠与语义动作 |
| 减弱动效（`reduced_motion`） | 开启时立即完成在途滑块过渡；后续切换跳过动画直接到位 |

---

## 无障碍语义

以 `Switch::semantics_properties()` 与 `Switch::on_semantics_action()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::switch_control` |
| `label` | 当前 `label()` |
| `value` | 空 |
| `hint` | 空 |
| `state` | `focusable = !disabled()`、`focused = focused()`、`disabled = disabled()`、`checked = checked_`（立即反映逻辑目标值，不等待滑块动画完成） |
| `actions` | 禁用时为 `Action::none`；非禁用时为 `Action::activate \| Action::focus` |
| 语义动作执行 | `on_semantics_action(Action::activate)` 在非禁用时调用 `activate()`，复用与点击相同的自保活 `toggle()` 路径 |

---

## 主题、配方与实例级定制

配方类型：`theme::SwitchRecipe`（含专属度量 `theme::SwitchMetrics`）/ `theme::SwitchRecipeRule` / `theme::ResolvedSwitchStyle`（基准由 `default_switch_recipe()` 定义）。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `track.fill` | `ColorToken::input`（开态规则覆写为 `primary`；悬停/按下按 `checked` 混色） | 胶囊轨道填充色 |
| `track.border` / `border_width` / `radius` | 透明 / `0.0F` / `ScalarToken::radius_full` | 轨道描边与胶囊圆角 |
| `thumb.box.fill` / `radius` | `ColorToken::background` / `ScalarToken::radius_full` | 圆形滑块颜色与圆角 |
| `label.color` / `font_size` / `role` | `ColorToken::foreground` / `ScalarToken::typography_role_label`（`14.0F`） / `TypographyRole::label` | 单行标签样式 |
| `focus.color` / `width` | `ColorToken::ring` / `0.0F`（`focused` 规则设为 `border_focus_ring = 2.0F`） | 围绕轨道的焦点环 |
| `metrics.track_width` | `36.0F` | 轨道总宽度（逻辑 px） |
| `metrics.track_height` | `20.0F` | 轨道高度 / 胶囊直径（逻辑 px） |
| `metrics.thumb_size` | `16.0F` | 圆形滑块直径（逻辑 px，默认行程 16 px） |
| `metrics.gap` | `ScalarToken::spacing_sm`（`8.0F`） | 轨道与标签间距（逻辑 px） |
| `metrics.min_height` | `32.0F` | 控件最小高度（逻辑 px） |
| `thumb_transition_duration` | `ScalarToken::motion_short_duration`（`0.12F` 秒） | 滑块位移与轨道填色过渡时长（有限非负秒数；`<= 0` 或非有限值视为 `0.0F` 立即到位） |

`SwitchRecipeRule` 支持可选选择器 `checked` 与 `state`（严格匹配）。

### 实例级配方覆盖示例

```cpp
auto custom_sw = ui.make<widget::Switch>("启用低延迟模式", true)
                     .configure([](widget::Switch& s) {
                         s.set_override(theme::SwitchRecipeRule {
                             .track_fill = theme::ThemeColor::token(theme::ColorToken::success),
                             .metrics_track_width = theme::ThemeScalar::literal(44.0F),
                             .metrics_track_height = theme::ThemeScalar::literal(24.0F),
                             .metrics_thumb_size = theme::ThemeScalar::literal(20.0F),
                             .thumb_transition_duration = theme::ThemeScalar::literal(0.18F),
                         });
                     })
                     .build();
```

---

## 最佳实践与常见陷阱

- **逻辑值与视觉过渡分离**：`checked()` 和无障碍 `state.checked` 在 `toggle()` / `set_checked()` 调用瞬间即已更新为目标值，过渡动画仅影响绘制期的滑块位置与轨道插值，且动画结束不会再发一次事件。
- **避免在未说明状态含义的情况下省略 `label`**：无标签的 `Switch` 在设置行中使用时（如左侧已有独立文字说明），读屏器将读到空的无障碍名称；请尽量将开关文字直接作为 `Switch` 的 `label`，或确保外层布局与语义标注清晰。
- **通过 `SwitchRecipeRule` 覆盖 `track_fill` 时注意 `checked` 态**：`set_override(...)` 会在所有规则之后应用且不按 `checked` 过滤规则选择器；若在 `set_override` 中无条件写死 `.track_fill`，开关在开启与关闭态会呈现同一轨道颜色。仅需改变颜色时，更推荐通过主题配方规则按 `checked = true / false` 区分，或结合响应式更新覆盖规则。

---

## 相关组件

- [`Checkbox`](checkbox.md) —— 表单复选框（支持半选三态与多行标签）
- [`Toggle`](toggle.md) —— 按钮外观的两态开关
- [`RadioButton`](radio_button.md) —— 共享 `RadioGroup` 的互斥单选按钮

---

## 已知边界

- 滑块过渡动画对滑块左缘、滑块尺寸、轨道宽高和轨道填色进行插值；标签样式、标签间距、滑块填色与焦点环样式随状态直接切换，不参与插值。
- 标签仅支持单行裁剪（`TextOverflow::clip`、`max_lines = 1`），无多行折行选项；需长文案折行时可改用 [`Checkbox`](checkbox.md) 或将 `Switch` 与独立多行 [`Label`](label.md) 组合排布。
