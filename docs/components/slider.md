# Slider

`Slider` 用于在连续或离散的数值区间内选取一个值——音量、缩放比例、阈值、不透明度或采样参数。它内置数值规范化与步长对齐、可选轨道上方值标签与格式化器、键盘微调、指针拖动、可选精确滚轮调节以及完整的 `Role::slider` 无障碍语义。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/slider_dark.png">
  <img alt="Slider 组件外观预览" src="images/slider_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/slider.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Slider>(label, value, min, max, step)` / `ui.make<widget::Slider>(signal, label, min, max, step)` |
| 直接工厂 | `widget::Slider::create(label = {}, value = 0.0F, minimum = 0.0F, maximum = 1.0F, step = 0.01F, theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::slider` |
| 主题配方 | `theme::SliderRecipe` / `theme::SliderRecipeRule` / `theme::ResolvedSliderStyle` |

---

## 何时使用

当用户需要在一定数值范围内连续或按固定步进调节，并且希望通过拖动直观感知当前相对位置时使用 `Slider`。若重点是精确键入数字或少量枚举选项切换，应选用更合适的控件：

| 场景 | 建议 |
| --- | --- |
| 在连续或步进区间内直观调节（音量、缩放、透明度、阈值） | **本组件**（`Slider`） |
| 精确输入具体数值（金额、端口号、坐标像素） | 改用 [`TextField`](text_field.md) |
| 在少量互斥档位里选择（低 / 中 / 高） | 改用 [`RadioButton`](radio_button.md) 或 [`ToggleGroup`](toggle_group.md) |
| 从下拉列表中选择命名选项 | 改用 [`Select`](select.md) |
| 二值开关 | 改用 [`Switch`](switch.md) 或 [`Checkbox`](checkbox.md) |
| 只读展示任务完成进度（不可拖拽） | 改用 [`ProgressBar`](progress_bar.md) |

---

## 快速开始

### 声明式写法（推荐）

传入 `reactive::Signal<float>` 可自动建立双向绑定；通过 `.show_value_label(true)`、`.value_formatter(...)` 和 `.value_suffix(...)` 可以在轨道上方展示格式化后的当前值：

```cpp
#include <format>
#include <nandina/widget/slider.hpp>

auto& scale = ui.signal<float>(1.0F);

auto zoom = ui.make<widget::Slider>(scale, "缩放比例", 0.5F, 2.0F, 0.1F)
                .show_value_label(true)
                .value_formatter([](float value) { return std::format("{:.1f}", value); })
                .value_suffix("×")
                .wheel_enabled(true)
                .build();
```

### 直接构造写法

脱离 `BuildContext` 时可使用静态工厂 `Slider::create(...)`：

```cpp
auto slider = widget::Slider::create("音量", 40.0F, 0.0F, 100.0F, 1.0F);
slider->set_show_value_label(true);
slider->set_value_suffix("%");
slider->set_on_change([](float value) {
    // 响应用户拖动、按键、滚轮或语义动作导致的数值变更
});
```

---

## 常见用法

### 百分比与带单位后缀显示

只需要在默认数字后附加单位时，无需编写自定义格式化器，直接设置 `.value_suffix(...)` 即可；需要数字与单位之间留空格时，把空格写进后缀字符串：

```cpp
auto& opacity = ui.signal<float>(80.0F);

auto opacity_slider = ui.make<widget::Slider>(opacity, "不透明度", 0.0F, 100.0F, 5.0F)
                          .width(widget::authoring::fill)
                          .show_value_label(true)
                          .value_suffix("%")
                          .build();

auto delay_slider = ui.make<widget::Slider>("延迟", 250.0F, 0.0F, 1000.0F, 50.0F)
                        .show_value_label(true)
                        .value_suffix(" ms")
                        .build();
```

### 动态区间、步长与响应式联动

运行期可动态调整范围和步长；调整时 `Slider` 会自动按新区间与步长重新规范化当前值，并清空精确滚轮残留小数：

```cpp
auto& bitrate = ui.signal<float>(128.0F);
auto& summary = ui.computed<std::string>([&bitrate] {
    return std::format("目标码率：{:.0f} kbps", bitrate.get());
});

auto panel = ui.column(
    ui.make<widget::Label>(summary),
    ui.make<widget::Slider>(bitrate, "音频码率", 64.0F, 320.0F, 32.0F)
        .width(widget::authoring::fill)
        .show_value_label(true)
        .value_suffix(" kbps")
).gap(8.0F);
```

### 启用滚轮调值与禁用态控制

滚轮默认关闭以避免在 `ScrollView` 内滚动页面时误改数值；在工具面板或非滚动设置卡片中可显式启用 `.wheel_enabled(true)`：

```cpp
auto& muted = ui.signal<bool>(false);
auto& volume = ui.signal<float>(60.0F);

auto volume_slider = ui.make<widget::Slider>(volume, "主音量", 0.0F, 100.0F, 2.0F)
                         .wheel_enabled(true)
                         .show_value_label(true)
                         .value_suffix("%")
                         .build();

ui.bind(volume_slider, &widget::Slider::set_disabled, muted);
```

---

## 外观、变体与状态

`Slider` 无独立语义变体枚举，交互外观由 `theme::SliderVisualState` 驱动：

### 交互视觉状态（`theme::SliderVisualState`）

按优先级从高到低依次解析：`disabled` > `dragging` > `hovered` > `focused` > `normal`。

| 状态 | 触发条件 | 默认配方效果 |
| --- | --- | --- |
| `normal` | 默认常规态 | `muted` 非活动轨道、`primary` 活动轨道、`background` 填充 + `primary` 细描边拇指（半径 `9.0F` px） |
| `hovered` | 指针悬停（非禁用、非拖动） | 拇指半径放大至 `10.0F` px |
| `dragging` | 左键按下并拖动中 | 拇指半径放大至 `11.0F` px |
| `focused` | 持有键盘焦点（非禁用、非悬停/拖动） | 焦点环线宽开启为 `ScalarToken::border_focus_ring`（`2.0F` px） |
| `disabled` | `set_disabled(true)` | 未填充轨道、已填充轨道、拇指填充与焦点环颜色 alpha 乘 `ScalarToken::opacity_disabled`（`0.45F`） |

> 焦点环在绘制期独立按 `SliderVisualState::focused` 解析（只要 `focused() && !disabled() && focus_hint_visible(*this)` 即绘制），因此悬停或拖动期间不会被互斥的 `hovered` / `dragging` 状态吃掉。

---

## 值标签与测量

- **默认格式化**：使用 `std::to_chars(..., std::chars_format::general, 6)`（6 位有效数字）。`std::format` 需要 `<format>`，可将 `1.0F` 显示为 `1.0×`。格式化与后缀仅影响显示和语义 `value`，不会改变内部数值与步长。
- **缓存与重入安全**：仅在值或格式配置变化时重新生成文本，绘制与无障碍语义查询直接读取缓存结果（`value_label_text()`）。格式化器与 `on_change` 回调在连续调用间各自保留可变捕获状态；若格式化器在调用期间修改值或替换自身，以内层更新产生的最新文本为准。
- **异常与作用域守卫**：格式化器抛出异常时，本次自动回退为默认数字文本并保留后缀；同一格式化器每次安装最多记录一条警告日志，后续值变化仍会继续尝试调用。通过 `NodeBuilder::value_formatter(...)` 安装的格式化器在构建作用域清理后自动停止调用，后续更新回退到默认数字格式。
- **高度与宽度测量**：
  - 最小高度取 `metrics.min_height`（默认 `32.0F` px）；当 `show_value_label() == true` 且 `value_label_text()` 非空时，在轨道上方增加标签测量高度与 `4.0F` px 间距（标签默认 `12.0F` px 字号，颜色取自样式上下文或 `surface_variant_foreground`）。
  - 宽度有界（`std::isfinite(constraints.max_width)`）时直接沿用可用宽度，过长的值标签按控件宽度裁剪；宽度无界时取 `metrics.preferred_width`（默认 `240.0F` px）与可见标签宽度中的较大值。
  - 可见标签尺寸或空/非空状态变化时才触发布局重排；等宽等高换值仅更新绘制与无障碍语义。

---

## 结构与槽位

`Slider` 是**无子槽位的叶子控件**：轨道与拇指直接通过 `BoxPainter` / `DrawContext` 绘制，可选的上方数值标签由内部值成员 `primitives::Text` 渲染。

拇指按 shadcn 风格绘制为**填充圆 + 描边环**：描边环用“半边长等于半径”的正方形圆角描边表达（圆角等于半边长即正圆），描边落在半径内侧，不会越出已夹紧的拇指范围。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式静态构造 | `ui.make<widget::Slider>(std::string label = {}, float value = 0.0F, float minimum = 0.0F, float maximum = 1.0F, float step = 0.01F)` | 创建 `NodeBuilder<Slider>`，自动注入 `ui.theme()` 并开启作用域回调守卫 |
| 声明式双向绑定 | `ui.make<widget::Slider>(reactive::Signal<float>& value, std::string label = {}, float minimum = 0.0F, float maximum = 1.0F, float step = 0.01F)` | 初始同步 `value.get()`，并双向绑定 `set_value` 与 `value_changed()`（按 `foundation::nan_epsilon` 判重） |
| 静态工厂 | `Slider::create(std::string label = {}, float value = 0.0F, float minimum = 0.0F, float maximum = 1.0F, float step = 0.01F, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Slider>`；若 `!(minimum < maximum)` 或 `step` 非有限/非正，抛 `std::invalid_argument` |
| 构造函数 | `explicit Slider(std::string label = {}, float value = 0.0F, float minimum = 0.0F, float maximum = 1.0F, float step = 0.01F, theme::NanTheme theme = theme::default_theme())` | 直接构造并立即规范化初始值 |

### 构建器链式方法（`NodeBuilder<Slider>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）与 `.configure([](widget::Slider& s) { ... })` 同样适用。
> 注意：`set_label(...)`、`set_override(...)`、`set_theme(...)` 与 `set_text_pipeline(...)` 无独立链式简写，请在构造参数传入或通过 `.configure(...)` 调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.value(value)` | `float` | 调用 `set_value(value)` |
| `.range(minimum, maximum)` | `float, float` | 调用 `set_range(minimum, maximum)` |
| `.step(step)` | `float` | 调用 `set_step(step)` |
| `.show_value_label(show)` | `bool` | 调用 `set_show_value_label(show)`（默认 `false`） |
| `.value_formatter(formatter)` | `std::function<std::string(float)>` | 安装作用域守卫的值格式化器（作用域过期后回退默认数字格式） |
| `.value_suffix(suffix)` | `std::string` | 调用 `set_value_suffix(suffix)` |
| `.wheel_enabled(on)` | `bool` | 调用 `set_wheel_enabled(on)`（默认 `false`） |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.on_change(handler)` | `std::function<void(float)>` | 安装作用域守卫的变更回调（`set_on_change`） |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### 实例方法参考

#### 数值、范围与步长

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_value(float value)` | `void` | **静默**设置当前值：非有限值回退到 `minimum()`，夹取至 `[minimum(), maximum()]` 并以 `minimum()` 为起点按 `step()` 四舍五入对齐；**不触发** `on_change` 与 `value_changed()` |
| `value() const` | `float` | 返回规范化后的当前值 |
| `set_range(float minimum, float maximum)` | `void` | 设置数值区间并重新规范化当前值、清空滚轮余量；要求 `minimum < maximum`，否则抛 `std::invalid_argument` |
| `minimum() const` / `maximum() const` | `float` | 查询当前下界 / 上界（默认 `0.0F` / `1.0F`） |
| `set_step(float step)` | `void` | 设置步长并重新规范化当前值、清空滚轮余量；要求有限且 `> 0.0F`，否则抛 `std::invalid_argument` |
| `step() const` | `float` | 查询当前步长（默认 `0.01F`） |

#### 标签与格式化

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_label(std::string label)` / `label() const` | `void` / `std::string_view` | 设置或查询无障碍语义标签 |
| `set_show_value_label(bool show)` / `show_value_label() const` | `void` / `bool` | 开关轨道上方的数值标签显示（默认 `false`）；关闭时不占额外高度 |
| `set_value_formatter(std::function<std::string(float)> formatter)` | `void` | 安装值格式化器（接收规范后的值并返回单行文本）；传空函数 `{}` 恢复默认数字格式；执行期间控件自保活 |
| `set_value_suffix(std::string suffix)` | `void` | 原样追加在格式化结果后的单位文本（默认空串） |
| `value_label_text() const` | `std::string_view` | 返回当前显示文本（与无障碍 `value` 共用；即使隐藏值标签也会随值同步更新） |

#### 交互状态与事件

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_wheel_enabled(bool on)` / `wheel_enabled() const` | `void` / `bool` | 启用或关闭鼠标滚轮调值（默认 `false`）；关闭时清空精确滚轮余量 |
| `set_disabled(bool disabled)` / `disabled() const` | `void` / `bool` | 禁用或启用控件；设为 `true` 时清零滚轮余量、清除 hover / 拖动 / 焦点、释放指针捕获与场景树焦点 |
| `set_on_change(std::function<void(float)> callback)` | `void` | 用户操作（键盘、指针拖动、滚轮、无障碍语义动作）导致规范化后的值实际变化时触发；执行期间控件自保活并持有回调副本，允许回调内释放控件 |
| `value_changed() const` | `const reactive::Event<float>&` | 同一次用户值变化发出的多播响应式事件（在 `on_change` 之后触发） |

#### 主题、样式与文本管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::SliderRecipeRule rule)` | `void` | 实例级类型化覆盖规则；全局主题或亮暗模式切换时保留并跟随新快照重解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题覆盖（不再跟随全局切换） |
| `visual_state() const` / `resolved_style() const` | `SliderVisualState` / `ResolvedSliderStyle` | 查询当前视觉状态与解析后的具体样式 |
| `set_text_pipeline(text::TextPipeline)` / `text_pipeline() const` | `void` / `text::TextPipeline` | 显式设置或查询值标签使用的文本管线 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 由场景树或宿主注入默认文本管线与字体上下文 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `!disabled()` 时可获焦点；`focus_leave` 取消焦点、结束拖动并释放指针捕获 |
| `Left` / `Down` | 聚焦状态下减少一个 `step`（支持按键 repeat） |
| `Right` / `Up` | 聚焦状态下增加一个 `step`（支持按键 repeat） |
| `Home` / `End` | 聚焦状态下跳至 `minimum()` / `maximum()` |
| 鼠标左键按下 / 拖动 / 释放 | 按下即按轨道局部坐标定位到对应值、开启拖动并请求指针捕获；拖动期间即使指针移出控件边界仍持续更新；左键释放结束拖动并释放捕获 |
| 鼠标悬停 / 移出 | 切换 `hovered` 状态；移出时清零精确滚轮小数余量 |
| 鼠标滚轮（`wheel_enabled() == true`） | 指针命中即可调值，无需先聚焦。向上/向右增加、向下/向左减少，每整刻度变化一个 `step`；斜向滚动取绝对值较大的主轴（相等取纵轴）。按步长索引移动，若末步被 `maximum()` 截短，反向一格可回到前一个步长刻度 |
| 精确滚轮（触控板/高分辨率滚轮） | 在可调方向上累积并消费分数刻度（阻止外层滚动容器同时滚动），满一整刻度才更新数值并保留余量，反向滚动时清零余量。单次跨多步的滚轮事件只在最终值变化时触发一次 `on_change` 与 `value_changed()`。关闭滚轮、禁用或沿该方向已达边界时返回 `false`，交由父级容器滚动 |
| 禁用态（`disabled == true`） | `is_focusable()` 返回 `false`，忽略全部键鼠、滚轮与语义动作 |

---

## 无障碍语义

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::slider` |
| `label` | 当前 `label()` |
| `value` | 当前 `value_label_text()`（包含自定义格式化与后缀文本） |
| `hint` | 原始数值区间 `"<min> to <max>"`（使用默认数字格式） |
| `state` | `focusable = !disabled()`、`focused`、`disabled` |
| `actions` | 禁用时为 `Action::none`；非禁用时为 `Action::focus \| Action::set_value \| Action::increment \| Action::decrement` |
| 语义动作执行 | `increment` / `decrement` 按 `±step()` 调整并触发用户变更事件；`set_value` 仅接受能完整解析为有限浮点数的原始数字字符串（如 `"1.5"`，拒绝带后缀的 `"1.5×"`），解析成功后经用户路径更新并触发事件 |

---

## 主题、配方与实例级定制

配方类型：`theme::SliderRecipe` / `theme::SliderRecipeRule` / `theme::ResolvedSliderStyle`（由 `default_slider_recipe()` 定义基准值）。默认 `DesignSystem` 规则：`dragging` 将 `thumb_radius` 设为 `11.0F`，`hovered` 设为 `10.0F`，`focused` 将 `focus_ring_width` 设为 `ScalarToken::border_focus_ring`（`2.0F`）。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `inactive_track.box.fill` / `radius` | `ColorToken::muted` / `ScalarToken::radius_full` | 未填充轨道底色与胶囊圆角 |
| `active_track.box.fill` / `radius` | `ColorToken::primary` / `ScalarToken::radius_full` | 已填充轨道底色与胶囊圆角 |
| `inactive_track.thickness` / `active_track.thickness` | `literal(4.0F)` | 轨道厚度（逻辑 px） |
| `thumb.box.fill` | `ColorToken::background` | 拇指内部填充色 |
| `thumb.box.border` / `border_width` | `ColorToken::primary` / `ScalarToken::border_thin`（`1.0F`） | 拇指描边环颜色与线宽；线宽 `<= 0` 或颜色全透明时跳过描边 |
| `thumb_radius` | `literal(9.0F)`（`hovered` `10.0F` / `dragging` `11.0F`） | **拇指圆的逻辑像素半径**（非圆角 token） |
| `focus.color` / `width` | `ColorToken::ring` / `literal(0.0F)`（`focused` 规则为 `border_focus_ring`） | 焦点环颜色与线宽 |
| `metrics.min_height` / `metrics.preferred_width` | `literal(32.0F)` / `literal(240.0F)` | 最小高度 / 无界宽度下的首选宽度（逻辑 px） |

> **注意单位语义：`thumb_radius` 是逻辑像素半径，不是圆角半径。** 它独立于 `thumb.box.radius`（`Slider` 不消费后者），直接作为 `draw_circle()` 的圆半径使用。**切勿**给 `thumb_radius` 传入 `ScalarToken::radius_full`（解析为 `9999.0F`）——虽然绘制与命中测试都会把半径夹紧到 `min(宽, 高) / 2` 兜底而不会画穿窗口，但会退化成“拇指直径等于整条控件高度”的错误造型。

### 实例级配方覆盖示例

```cpp
auto accent_slider = ui.make<widget::Slider>("增益", 0.0F, -12.0F, 12.0F, 0.5F)
                         .show_value_label(true)
                         .value_suffix(" dB")
                         .configure([](widget::Slider& slider) {
                             slider.set_override(theme::SliderRecipeRule {
                                 .thumb_fill = theme::ThemeColor::token(
                                     theme::ColorToken::background
                                 ),
                                 .thumb_radius = theme::ThemeScalar::literal(12.0F),
                                 .thumb_border = theme::ThemeColor::token(
                                     theme::ColorToken::primary
                                 ),
                                 .thumb_border_width = theme::ThemeScalar::literal(2.0F),
                             });
                         })
                         .build();
```

---

## 最佳实践与常见陷阱

- **滚动页面内谨慎开启 `wheel_enabled(true)`**：在可滚动表单里启用滚轮会导致鼠标路过滑块时意外改值并截断页面滚动；建议仅在无纵向滚动的工具栏或紧凑调试面板开启。
- **`set_value()` 静默不触发 `on_change`**：与 `TextField` 一致，程序化写值不会触发用户回调；若需对所有值变化作出响应，请直接订阅绑定的 `Signal<float>`。
- **始终填写 `label`**：即使视觉上滑块旁已有可见的 [`Label`](label.md)，仍应向 `Slider` 传入简洁的无障碍 `label`，确保读屏器能播报“滑块用途 + 格式化值 + 区间”。
- **不要把 `ScalarToken::radius_full` 传给 `thumb_radius`**：`thumb_radius` 没有对应的尺度 token，始终使用 `theme::ThemeScalar::literal(...)` 指定逻辑像素半径。

---

## 相关组件

- [`ProgressBar`](progress_bar.md) —— 不可交互的确定/不确定进度条
- [`TextField`](text_field.md) —— 需要精确键入数字时的单行输入框
- [`RadioButton`](radio_button.md) —— 少量固定档位单选
- [`Switch`](switch.md) —— 即时生效的布尔开关

---

## 已知边界

- `thumb_radius` 刻意没有尺度 token（本质为组件几何尺寸），需通过 `ThemeScalar::literal(...)` 配置。
- 暂不支持垂直方向滑块、双拇指区间选择（Range Slider）与刻度线/离散吸附点绘制。
- 拖动与按键调节为即时跟随，无过渡动画，因此不涉及 `reduced_motion` 行为。
