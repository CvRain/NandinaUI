# Button

`Button` 用于触发一次即时操作——提交表单、确认对话框、执行工具栏命令或发起页面跳转。它以正交的**语义色调（`ButtonTone`）**、**视觉权重（`ButtonTreatment`）**与**尺寸档位（`ButtonSize`）**表达操作层级，内置按下波纹（Ripple）、键盘激活、焦点环以及无障碍语义支持。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/button_dark.png">
  <img alt="Button 组件外观预览（视觉权重、语义色调、禁用态与尺寸档位）" src="images/button_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/button.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `widget::primitives::Pressable` → `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Button>(text)` / `ui.make<widget::Button>(text_signal)` |
| 直接工厂 | `widget::Button::create(text = {}, theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::button` |
| 主题配方 | `theme::ButtonRecipe` / `theme::ButtonRecipeRule` / `theme::ResolvedButtonStyle` |

---

## 何时使用

当用户需要主动触发一个明确动作时使用 `Button`。如果交互的核心是“持久状态切换”或“在一组视图/选项间切换”，应选用语义更匹配的控件：

| 场景 | 建议 |
| --- | --- |
| 提交表单、保存数据、打开弹窗、执行危险删除 | **本组件**（`Button`） |
| 若干关联操作需要统一间距横向/纵向编组 | [`ButtonGroup`](button_group.md) 组合多个 `Button` |
| 需要按下/弹起两种持久状态的开关按钮（如工具栏加粗） | 改用 [`Toggle`](toggle.md) 或 [`ToggleGroup`](toggle_group.md) |
| 即时生效的布尔设置开关（开/关） | 改用 [`Switch`](switch.md) 或 [`Checkbox`](checkbox.md) |
| 在一组互斥内容页或视图间切换 | 改用 [`Tabs`](tabs.md) |
| 从若干选项中单选一个表单值 | 改用 [`RadioButton`](radio_button.md) 或 [`Select`](select.md) |
| 在页内触发轻量文本链接动作 | 本组件配合 `ButtonTreatment::link`（页面路由跳转请在回调中调用 `NanRouter`） |

---

## 快速开始

### 声明式写法（推荐）

通过 `BuildContext`（`ui`）构造会自动继承当前主题，并由构建作用域自动守卫通过 `.on_click(...)` 等链式方法安装的回调生命周期：

```cpp
#include <nandina/widget/button.hpp>

auto save_button = ui.make<widget::Button>("保存更改")
                       .tone(theme::ButtonTone::primary)
                       .treatment(theme::ButtonTreatment::filled)
                       .on_click([] {
                           // 执行保存逻辑
                       })
                       .build();
```

### 直接构造写法

脱离 `BuildContext`（如自定义复合控件内部或单元测试）时，可使用静态工厂 `Button::create(...)`：

```cpp
auto button = widget::Button::create("确定");
button->set_tone(theme::ButtonTone::primary);
button->set_treatment(theme::ButtonTreatment::filled);
button->set_on_click([] {
    // 处理点击
});
```

---

## 常见用法

### 语义色调与视觉权重组合

在同一个对话框或页面区域内，通常只保留**一个** `primary + filled` 作为主行动点，其余操作使用 `outlined`、`tonal`、`ghost` 或 `danger` 形成清晰视觉层级：

```cpp
auto action_bar = ui.row(
    ui.make<widget::Button>("取消")
        .treatment(theme::ButtonTreatment::outlined)
        .on_click([] { /* 关闭或撤销 */ }),
    ui.make<widget::Button>("删除记录")
        .tone(theme::ButtonTone::danger)
        .treatment(theme::ButtonTreatment::tonal)
        .on_click([] { /* 弹出二次确认 */ }),
    ui.make<widget::Button>("保存")
        .tone(theme::ButtonTone::primary)
        .treatment(theme::ButtonTreatment::filled)
        .on_click([] { /* 提交表单 */ })
).gap(8.0F);
```

### 尺寸档位与禁用态

`ButtonSize` 提供 `small`（32 px）、`medium`（36 px，默认）、`large`（40 px）三档。由于 `NodeBuilder` 未提供 `.button_size(...)` 独立简写，在声明式构建中通过 `.configure(...)` 设置：

```cpp
auto compact = ui.make<widget::Button>("筛选")
                   .treatment(theme::ButtonTreatment::outlined)
                   .configure([](widget::Button& btn) {
                       btn.set_button_size(theme::ButtonSize::small);
                   });

auto submitting = ui.make<widget::Button>("提交中…")
                      .disabled(true);
```

### 响应式文本与禁用状态绑定

`ui.make<widget::Button>(source)` 支持直接传入 `reactive::Signal<std::string>` 或 `reactive::Computed<std::string>`，文本随状态自动刷新；禁用状态可通过 `ui.bind(...)` 绑定：

```cpp
auto& count = ui.signal<int>(0);
auto& label = ui.computed<std::string>([&count] {
    return "已点击 " + std::to_string(count.get()) + " 次";
});
auto& locked = ui.signal<bool>(false);

auto counter_btn = ui.make<widget::Button>(label)
                       .treatment(theme::ButtonTreatment::tonal)
                       .on_click([&count] { count.set(count.peek() + 1); })
                       .build();

ui.bind(counter_btn, &widget::Button::set_disabled, locked);
```

### 左对齐导航条目与多行折行

侧栏导航或宽按钮需要文本左对齐时，使用 `.label_align(theme::TextAlign::start)`；需要长文案折行时开启 `.text_wrap(text::TextWrap::wrap)`：

```cpp
auto nav_item = ui.make<widget::Button>("工作区与外观设置")
                    .treatment(theme::ButtonTreatment::ghost)
                    .width(widget::authoring::fill)
                    .label_align(theme::TextAlign::start)
                    .text_overflow(text::TextOverflow::ellipsis);
```

### 动效强调（使用 `visual::scale`）

需要表达悬停或点击强调时，通过 `visual::scale` 绑定表现层弹簧/缓动动画（避免动画 `font_size`）：

```cpp
auto hero_btn = ui.make<widget::Button>("立即开始")
                    .spring(widget::visual::scale, motion::spring().stiffness(320.0F))
                    .on_hover_changed([&weak_btn](bool hovered) {
                        if (auto btn = weak_btn.lock()) {
                            widget::property::write(
                                *btn,
                                widget::visual::scale,
                                hovered ? foundation::NanPoint(1.03F, 1.03F)
                                        : foundation::NanPoint(1.0F, 1.0F)
                            );
                        }
                    });
```

---

## 外观、变体与状态

`Button` 的外观由三个完全正交的维度与交互状态共同决定：

### 语义色调（`theme::ButtonTone`）

| 枚举值 | 默认 | 适用语义 |
| --- | --- | --- |
| `ButtonTone::primary` | 是 | 页面或弹窗中的核心主操作（品牌/强调色） |
| `ButtonTone::secondary` | 否 | 中性次级操作（消费语义色 `secondary`，并非品牌辅色） |
| `ButtonTone::neutral` | 否 | 低视觉干扰的中性操作（如工具栏、辅助区） |
| `ButtonTone::danger` | 否 | 破坏性或不可逆操作（删除、清空、强制终止） |

### 视觉权重（`theme::ButtonTreatment`）

| 枚举值 | 默认 | 视觉表现与典型用途 |
| --- | --- | --- |
| `ButtonTreatment::filled` | 是 | 实心强调底 + 高对比前景色，用于最高优先级操作 |
| `ButtonTreatment::tonal` | 否 | `secondary` 与强调色 30% 混色底 + 强调色文字，用于中等权重操作 |
| `ButtonTreatment::outlined` | 否 | 透明底 + `border` 细描边 + `foreground` 文字，用于常规次操作 |
| `ButtonTreatment::ghost` | 否 | 无底无边 + `muted_foreground` 文字，悬停显现 `accent` 状态层，适合工具栏与侧栏 |
| `ButtonTreatment::link` | 否 | 无底无边、水平内边距为 `0`、强调色文字，适合行内轻动作 |

### 尺寸档位（`theme::ButtonSize`）

| 枚举值 | 默认 | 高度（逻辑 px） | 水平内边距 `padding_x` |
| --- | --- | --- | --- |
| `ButtonSize::small` | 否 | `32.0F` | `ScalarToken::spacing_md`（默认 12 px） |
| `ButtonSize::medium` | 是 | `36.0F` | `ScalarToken::spacing_lg`（默认 16 px） |
| `ButtonSize::large` | 否 | `40.0F` | `ScalarToken::spacing_xl`（默认 24 px） |

### 交互视觉状态（`theme::ButtonVisualState`）

按优先级从高到低依次解析：`disabled` > `pressed` > `hovered` > `focused` > `normal`。

---

## 结构与可视化部件

`Button` 是**无子槽位的叶子控件**：文本内容由内部值成员 `primitives::Text` 渲染；复杂图文混排按钮可由 [`Surface`](surface.md) / [`PointerArea`](pointer_and_gesture_areas.md) 或容器组合实现。

`Button` 暴露两个命名视觉部件（`visual_part(...)`），支持类型化表现层写入与动画（`widget::property::write` / `NodeBuilder::set` / `behavior` / `spring`）：

| 部件路径 | 支持属性 | 说明 |
| --- | --- | --- |
| `widget::visual::container` | `.fill`、`.border_color`、`.border_width`、`.radius` | 按钮背景容器表现层覆盖 |
| `widget::visual::label` | `.color`、`.font_size` | 按钮标签文字表现层覆盖（`set_font_size(float)` 即写入此路径） |
| 继承自 `NanNode2D` | `widget::visual::opacity`、`translate`、`scale` | 节点级透明度与仿射变换 |

绘制层次从底到顶严格为：**基础容器填充 → 交互状态层（`hover`/`pressed`）→ 波纹层（Ripple，圆角裁剪）→ 容器描边 → 标签文本 → 焦点环**，保证半透明状态层与波纹不会污染描边颜色。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式文本构造 | `ui.make<widget::Button>(std::string text = {})` | 创建 `NodeBuilder<Button>`，自动注入 `ui.theme()` 并开启作用域回调守卫 |
| 声明式响应式构造 | `ui.make<widget::Button>(Source& source)` | 要求 `source.get()` 可转为 `const std::string&`（如 `Signal<std::string>` / `Computed<std::string>`），自动初始赋值并绑定 `Button::set_text` |
| 静态工厂 | `Button::create(std::string text = {}, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Button>` |
| 构造函数 | `explicit Button(std::string text = {}, theme::NanTheme theme = theme::default_theme())` | 直接构造，默认 `primary` + `filled` + `medium` |

### 构建器链式方法（`NodeBuilder<Button>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、表现层方法（`.opacity(...)`、`.scale(...)`、`.set(...)`、`.bind(...)`、`.behavior(...)`、`.spring(...)`）与 `.configure(...)` 均可用。
> 注意：`set_button_size(...)` 与 `set_override(...)` 无独立链式简写，请使用 `.configure([](widget::Button& b) { ... })`。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.text(value)` | `std::string` | 调用 `set_text(value)` |
| `.tone(tone)` | `theme::ButtonTone` | 调用 `set_tone(tone)` |
| `.treatment(treatment)` | `theme::ButtonTreatment` | 调用 `set_treatment(treatment)` |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.label_align(align)` | `theme::TextAlign` | 调用 `set_label_align(align)`（合并入配方覆盖） |
| `.font(request)` | `theme::FontRequest` | 调用 `set_font(request)` |
| `.font_family(family)` | `resource::ResourceKey` | 调用 `set_font_family(family)` |
| `.font_weight(weight)` | `int` | 调用 `set_font_weight(weight)` |
| `.font_slant(slant)` | `theme::FontSlant` | 调用 `set_font_slant(slant)` |
| `.font_size(size)` | `float` 或 `scene::PercentLength` | 调用对应 `set_font_size(...)` 重载 |
| `.text_wrap(wrap)` | `text::TextWrap` | 调用 `set_text_wrap(wrap)` |
| `.text_overflow(overflow)` | `text::TextOverflow` | 调用 `set_text_overflow(overflow)` |
| `.on_click(handler)` | `std::function<void()>` | 安装作用域守卫的点击回调（`set_on_click`） |
| `.on_press(handler)` | `std::function<void()>` | 安装作用域守卫的按下回调（`set_on_press`） |
| `.on_release(handler)` | `std::function<void()>` | 安装作用域守卫的释放回调（`set_on_release`） |
| `.on_cancel(handler)` | `std::function<void()>` | 安装作用域守卫的取消回调（`set_on_cancel`） |
| `.on_hover_changed(handler)` | `std::function<void(bool)>` | 安装作用域守卫的悬停状态变化回调 |
| `.on_focus_changed(handler)` | `std::function<void(bool)>` | 安装作用域守卫的焦点状态变化回调 |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### 实例方法参考

#### 内容与排版

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_text(std::string text)` | `void` | 更新按钮标签文本，标记布局与无障碍语义脏 |
| `text() const` | `std::string_view` | 读取当前标签文本 |
| `set_label_align(theme::TextAlign align)` | `void` | 覆盖标签水平对齐（`start` / `center` / `end`），自动**合并**进已有 `override_` 而不清除其他覆盖字段 |
| `set_font(theme::FontRequest request)` | `void` | 显式设置字体请求并锁定不随上下文隐式覆盖 |
| `set_font_family(resource::ResourceKey family)` | `void` | 显式设置字体族 |
| `set_font_weight(int weight)` | `void` | 显式设置字重（如 `400`、`500`、`700`） |
| `set_font_slant(theme::FontSlant slant)` | `void` | 显式设置字形倾斜度 |
| `set_font_size(float size)` | `void` | 设置显式逻辑字号（写入 `visual::label.font_size` 并清除百分比字号）；非有限值或 `<= 0` 抛 `std::invalid_argument` |
| `set_font_size(scene::PercentLength size)` | `void` | 按按钮最终高度的百分比解析字号（如 `percent(45)`）；与固定字号互斥；非有限值或 `< 0` 抛 `std::invalid_argument` |
| `clear_font_size()` | `void` | 清除固定与百分比字号覆盖，回退到样式上下文或主题配方 |
| `font_size() const` | `float` | 返回最近一次样式应用后内部文本原语实际生效的字号 |
| `set_text_wrap(text::TextWrap wrap)` / `text_wrap() const` | `void` / `text::TextWrap` | 切换单行（`no_wrap`，默认，`max_lines=1`）或自动折行（`wrap`，`max_lines=0` 无限行） |
| `set_text_overflow(text::TextOverflow overflow)` / `text_overflow() const` | `void` / `text::TextOverflow` | 溢出裁剪（`clip`）或省略号（`ellipsis`，默认） |

#### 外观变体与主题覆盖

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_tone(theme::ButtonTone tone)` / `tone() const` | `void` / `theme::ButtonTone` | 设置或查询语义色调（默认 `primary`） |
| `set_treatment(theme::ButtonTreatment treatment)` / `treatment() const` | `void` / `theme::ButtonTreatment` | 设置或查询视觉权重（默认 `filled`） |
| `set_button_size(theme::ButtonSize size)` / `button_size() const` | `void` / `theme::ButtonSize` | 设置或查询尺寸档位（默认 `medium`） |
| `set_override(theme::ButtonRecipeRule rule)` | `void` | 整体替换实例级类型化覆盖规则；全局主题或亮暗模式切换时保留并重新解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 以完整 `NanTheme` 快照覆盖控件主题；调用后该实例不再随全局 `ThemeManager` 切换外观 |
| `visual_state() const` | `theme::ButtonVisualState` | 查询当前生效交互态 |
| `resolved_style() const` | `theme::ResolvedButtonStyle` | 解析并返回当前状态叠加实例覆盖与 `visual_part` 后的具体样式 |
| `ripple_active() const noexcept` / `ripple_progress() const noexcept` | `bool` / `float` | 查询当前波纹动画是否进行中及其归一化进度 `[0, 1]` |

#### 状态与事件（继承自 `primitives::Pressable`）

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_disabled(bool disabled)` / `disabled() const` | `void` / `bool` | 启用或禁用控件；设为 `true` 时立即取消按下态与波纹、清除 hover/focus，并在持有场景树焦点时释放焦点 |
| `hovered() const` / `pressed() const` / `focused() const` | `bool` | 查询当前悬停、按下与焦点状态 |
| `set_on_click(std::function<void()>)` | `void` | 点击激活回调（左键在按钮内释放、键盘 `Enter`/`Space` 或语义 `Action::activate` 触发）。执行期间控件自保活并拷贝回调，允许在回调内安全销毁按钮或切换路由 |
| `set_on_press(std::function<void()>)` | `void` | 鼠标左键按下瞬间触发 |
| `set_on_release(std::function<void()>)` | `void` | 曾处于按下态且左键释放时触发（早于 `on_click`） |
| `set_on_cancel(std::function<void()>)` | `void` | 按下后指针移出按钮、失焦或被禁用导致本次按压取消时触发 |
| `set_on_hover_changed(std::function<void(bool)>)` | `void` | 悬停状态切换时触发 |
| `set_on_focus_changed(std::function<void(bool)>)` | `void` | 焦点状态切换时触发 |

#### 内部节点、可视化部件与文本管线（高级）

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `visual_part(visual::label_t)` / `visual_part(visual::container_t)` | `primitives::TextPresentation&` / `BoxPresentation&` | 访问底层表现层对象（通常推荐经 `widget::property` 或 `NodeBuilder::set/behavior/spring` 操作） |
| `text_node()` / `text_node() const` | `primitives::Text&` / `const primitives::Text&` | 访问内部文本原语（高级/测试；直接修改对齐或颜色会被下次样式应用覆盖） |
| `set_text_pipeline(text::TextPipeline)` / `text_pipeline() const` | `void` / `text::TextPipeline` | 显式设置或查询内部文本布局与渲染管线 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 由场景树或测试宿主注入默认文本管线与字体上下文 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `!disabled()` 时可获焦点，焦点变化触发 `on_focus_changed` 并按框架焦点提示策略绘制焦点环 |
| `Enter` / `Space` | 聚焦状态下**首次按下**（非 `repeat`）立即触发 `on_click` 并消费事件（不启动鼠标波纹） |
| `Escape` / 方向键 | 不处理，交由父容器（如 [`Dialog`](dialog.md) 或 [`ButtonGroup`](button_group.md) 外层导航）处理 |
| 鼠标悬停 / 移出 | 切换 `hovered` 并触发 `on_hover_changed`；若按下期间移出按钮，取消按下态并触发 `on_cancel` |
| 鼠标左键按下 | 置 `pressed = true`、请求指针捕获、触发 `on_press`；若未启用 `reduced_motion` 且 `ripple.duration > 0`，从点击局部坐标启动波纹动画 |
| 鼠标左键释放 | 清除 `pressed`、触发 `on_release`；仅当释放时仍处于 `pressed && hovered` 才触发 `on_click`（移出按钮外释放不会误触） |
| 禁用态（`disabled == true`） | `is_focusable()` 返回 `false`，忽略所有键鼠与语义动作；从启用切到禁用时主动释放焦点并中止波纹 |
| 减弱动效（`reduced_motion`） | 跳过新波纹启动；运行期间开启 `reduced_motion` 时立即清掉在途波纹（仅重绘，不触发布局） |

---

## 无障碍语义

以 `Button::semantics_properties()` 与 `Button::on_semantics_action()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::button` |
| `label` | 当前按钮文本 `text()` |
| `value` | 空 |
| `hint` | 空 |
| `state` | `focusable = !disabled()`、`focused = focused()`、`disabled = disabled()` |
| `actions` | 禁用时为 `Action::none`；否则为 `Action::activate \| Action::focus` |
| 语义动作执行 | `on_semantics_action(Action::activate)` 在非禁用时调用 `activate()`，复用与点击相同的自保活触发路径 |

---

## 主题、配方与实例级定制

默认配方由 `default_button_recipe()` 定义，并由默认 `DesignSystem` 中的尺寸（`small` / `large`）与视觉权重（`filled` / `tonal` / `outlined` / `ghost` / `link`）规则按顺序叠写；禁用态由解析器在规则循环之后统一将容器与文字颜色乘以 `ScalarToken::opacity_disabled`。

| 配方字段 | 基础默认（`default_button_recipe()`） | 说明 |
| --- | --- | --- |
| `container.fill` | `transparent(background)`（`filled` 改为 `accent()`，`tonal` 为 30% `secondary`/`accent` 混色） | 容器背景填充 |
| `container.border` / `border_width` | 透明 / `0.0F`（`outlined` 为 `border` / `border_thin`） | 容器描边色与线宽 |
| `container.radius` | `ScalarToken::radius_md`（默认 8 px） | 容器圆角半径 |
| `label.color` | `ColorToken::primary`（随 `treatment` 规则覆写，如 `filled` 用 `on_accent()`） | 标签文字颜色 |
| `label.font_size` / `role` | `ScalarToken::typography_role_label`（默认 14 px） / `TypographyRole::label` | 标签排版尺度与语义角色 |
| `label.align` | `TextAlign::center` | 标签在内容区内的水平对齐 |
| `focus.color` / `width` | `ColorToken::ring` / `ScalarToken::border_focus_ring` | 焦点环颜色与线宽 |
| `state_layer.hover` / `pressed` | 默认透明，各 `treatment` 规则按各自语义给出叠加色 | 悬停/按下状态叠加层 |
| `ripple.color` / `duration` | `on_accent` @ 20% alpha / `ScalarToken::motion_medium_duration` | 点击波纹颜色与时长（秒） |
| `metrics.height` | `36.0F`（`small`: `32.0F`，`large`: `40.0F`） | 按钮默认高度 |
| `metrics.padding_x` | `spacing_lg`（`small`: `spacing_md`，`large`: `spacing_xl`，`link`: `0.0F`） | 左右内容内边距 |
| `metrics.min_height` | `32.0F` | 最小高度 |

### 实例级配方覆盖示例

只填写需要微调的字段，未填写字段仍保持 `std::nullopt` 并在主题切换时自动重解析：

```cpp
auto pill_button = ui.make<widget::Button>("升级方案")
                       .tone(theme::ButtonTone::primary)
                       .treatment(theme::ButtonTreatment::filled)
                       .configure([](widget::Button& btn) {
                           btn.set_override(theme::ButtonRecipeRule {
                               .container_radius = theme::ThemeScalar::token(
                                   theme::ScalarToken::radius_full
                               ),
                               .metrics_padding_x = theme::ThemeScalar::literal(24.0F),
                           });
                       })
                       .build();
```

---

## 最佳实践与常见陷阱

- **不要直接写 `text_node().set_align(...)`**：按钮在每次绘制或状态变更时都会从 `style.label.align` 重新应用文本样式，直接改内部 `Text` 节点会被静默覆盖。请始终使用 `set_label_align(...)` 或构建器 `.label_align(...)`。
- **避免在 `on_click` 中强捕获自身 `shared_ptr<Button>`**：`Button` 持有回调闭包，强捕获自身会构成引用环导致内存泄漏；若需在回调内访问自身，请捕获 `std::weak_ptr<Button>`。
- **不要在异步或事件回调中按值/引用捕获 `BuildContext`**：`BuildContext` 仅在页面构建阶段有效，回调内需要导航或跨页面动作请提前捕获稳定的路由句柄或状态引用。
- **不要对 `visual::label.font_size` 做逐帧动画**：修改字号会每帧触发布局测量与 HarfBuzz 文本整形；放大/强调动效请改用 `visual::scale`。
- **`set_override()` 是整条替换，而 `set_label_align()` 是合并**：若同时使用两者，请先调用 `set_override(...)` 再调用 `set_label_align(...)`，或直接把 `.label_align` 写进同一个 `ButtonRecipeRule` 中。

---

## 相关组件

- [`ButtonGroup`](button_group.md) —— 将一组关联按钮按统一间距与方向编排
- [`Toggle`](toggle.md) —— 按钮外观的两态开关，表达“已开启/未开启”持久状态
- [`ToggleGroup`](toggle_group.md) —— 协调一组 `Toggle` 的单选/多选与键盘漫游
- [`Spinner`](spinner.md) —— 异步提交进行中配合展示忙碌指示
- [`Chip`](chip.md) —— 轻量可移除标签或筛选徽标

---

## 已知边界

- 当前无内置前后缀图标槽位（`leading_icon` / `trailing_icon`）；纯文字以外的复合按钮需通过容器或 [`PointerArea`](pointer_and_gesture_areas.md) 组合，并自行维护无障碍标签。
- 当前无内置 `loading` 复合态；提交中状态需由调用方组合 `set_disabled(true)`、`set_text(...)` 或外侧 [`Spinner`](spinner.md) 实现。
- `NodeBuilder` 尚未提供 `.button_size(...)` 独立简写，需在声明式代码中通过 `.configure(...)` 调用 `set_button_size(...)`。
