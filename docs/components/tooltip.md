# Tooltip

`Tooltip` 在指针悬停（经可配置延时）或触发控件获得键盘焦点时，通过窗口统一浮层（`OverlayHost`）在触发控件旁展示简短说明气泡。气泡本身不拦截指针命中、支持首选方向不足时自动同轴翻转与视口夹取、支持限宽多行折行省略，并遵循 WCAG 1.4.13 支持焦点内 `Escape` 即时关闭。

> 浮层定位与生命周期契约详见 [浮层架构](../engineering/overlay_architecture.md)。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/tooltip_dark.png">
  <img alt="Tooltip 组件外观预览" src="images/tooltip_light.png" width="720">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/tooltip.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Tooltip>(text, trigger)` |
| 直接工厂 | `widget::Tooltip::create(text, trigger = nullptr, theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::tooltip` |
| 主题配方 | `theme::TooltipRecipe` / `theme::TooltipRecipeRule` / `theme::ResolvedTooltipStyle` |

---

## 何时使用

当需要为按钮、图标或紧凑控件补充简短纯文本说明（如快捷键、截断标题全文或状态解释）时使用 `Tooltip`。如果气泡内需要放按钮、链接或富布局内容，或需要点击展开，请改用更适合的浮层组件：

| 场景 | 建议 |
| --- | --- |
| 为按钮、缩写、图标补充简短纯文本说明或快捷键提示 | **本组件**（`Tooltip`） |
| 悬停展开且内部包含用户头像、操作链接等可交互富内容 | 改用 [`HoverCard`](hover_card.md) |
| 点击触发的非模态锚定面板（筛选表单、颜色选择器等） | 改用 [`Popover`](popover.md) |
| 需要持续展示在页面内、无需悬停即可看到的反馈信息 | 改用 [`Alert`](alert.md) |

---

## 快速开始

### 声明式写法（推荐）

`ui.make<widget::Tooltip>(text, trigger)` 会自动注入当前主题与窗口的 `OverlayHost` 服务；触发控件需传入具象化后的 `std::shared_ptr`（调用 `.build()`）：

```cpp
#include <nandina/widget/button.hpp>
#include <nandina/widget/tooltip.hpp>

auto save_btn = ui.make<widget::Button>("保存")
                    .on_click([] { /* 保存 */ })
                    .build();

auto with_tip = ui.make<widget::Tooltip>("保存当前文档（Ctrl+S）", save_btn)
                    .placement(widget::Tooltip::Placement::bottom)
                    .build();
```

### 直接构造写法

脱离 `BuildContext` 时，挂载到带窗口 `OverlayHost` 根节点的场景树后会自动沿祖先链查找最近的 `OverlayHost`：

```cpp
auto trigger = widget::Button::create("刷新");
auto tooltip = widget::Tooltip::create("重新拉取最新数据", trigger);
tooltip->set_placement(widget::Tooltip::Placement::top);
tooltip->set_delay(0.3F);
```

---

## 常见用法

### 四个停靠方向与视口自适应翻转

设置首选停靠方向后，当该方向超出窗口视口且对侧溢出更少时，定位器会自动同轴翻转（`top ↔ bottom`、`left ↔ right`），并将气泡平移夹取到视口边界内：

```cpp
auto toolbar = ui.row(
    ui.make<widget::Tooltip>("上方提示", ui.make<widget::Button>("上").build())
        .placement(widget::Tooltip::Placement::top),
    ui.make<widget::Tooltip>("下方提示", ui.make<widget::Button>("下").build())
        .placement(widget::Tooltip::Placement::bottom),
    ui.make<widget::Tooltip>("左侧提示", ui.make<widget::Button>("左").build())
        .placement(widget::Tooltip::Placement::left),
    ui.make<widget::Tooltip>("右侧提示", ui.make<widget::Button>("右").build())
        .placement(widget::Tooltip::Placement::right)
).gap(8.0F);
```

### 限宽多行折行与末行省略

默认情况下气泡不限宽且保持单行（`bubble_max_width() == 0`）。需要展示稍长解释时，使用 `.bubble_max_width(...)` 限制气泡外宽，配合 `.max_lines(...)` 启用自动折行与末行省略号（注意 `.max_width(...)` 限制的是触发区域而非气泡）：

```cpp
auto info_btn = ui.make<widget::Button>("自动保存策略")
                    .treatment(theme::ButtonTreatment::outlined)
                    .build();

auto multi_line_tip =
    ui.make<widget::Tooltip>(
          "开启后每 30 秒在后台写入一次本地快照，断电或异常退出时可从最近快照恢复。",
          info_btn
    )
        .max_width(140.0F)           // 限制触发按钮区域宽度 <= 140 px
        .bubble_max_width(240.0F)    // 限制气泡外宽（含水平内边距）<= 240 px
        .max_lines(3)                // 最多折 3 行，超出时末行省略号
        .build();
```

### 调整悬停延时与程序化显隐

`set_delay(...)` 目前需通过 `.configure(...)` 或实例指针配置；调试或新手引导场景下也可直接调用 `show()` / `hide()`：

```cpp
auto help_tip = ui.make<widget::Tooltip>("点击复制当前构建版本号", copy_btn)
                    .configure([](widget::Tooltip& tip) {
                        tip.set_delay(0.2F);
                    })
                    .build();

// 程序化显示与关闭（show() 会清除此前 Escape 导致的抑制态）
help_tip->show();
help_tip->hide();
```

---

## 外观、变体与状态

`Tooltip` 没有独立的视觉状态枚举，通过停靠方向枚举 `Tooltip::Placement` 控制气泡相对触发控件的首选位置：

| 枚举值 | 默认 | 说明 |
| --- | --- | --- |
| `Tooltip::Placement::top` | 是 | 显示在触发控件正上方，水平居中 |
| `Tooltip::Placement::bottom` | 否 | 显示在触发控件正下方，水平居中 |
| `Tooltip::Placement::left` | 否 | 显示在触发控件正左侧，垂直居中 |
| `Tooltip::Placement::right` | 否 | 显示在触发控件正右侧，垂直居中 |

定位与层级规则：

- 有可用 `OverlayHost` 时，气泡挂载到独立浮层节点（`TooltipBubble`，`contains_point()` 恒为 `false`，永不抢占指针命中），按 `metrics.gap`（默认 `8.0F` px）与触发控件留白，自动开启 `flip`（同轴翻转）与 `shift`（视口平移夹取）；
- 当 `Tooltip` 位于外层浮层（如 [`Dialog`](dialog.md) 或 [`Popover`](popover.md)）内部时，气泡自动登记为 `OverlayLevel::nested_popup` 并绑定外层浮层 ID，随外层关闭一并回收；
- 窗口缩放或触发控件重排时，气泡在当帧布局完成后的 `post_layout` 回调中按新视口与新锚点重新定位；锚点、视口与方向均未变化时跳过文本整形与重算。

---

## 结构与槽位

`Tooltip` 拥有**单个触发子控件槽位**：

- 触发控件通过构造参数或 `set_trigger(...)` 装入，`Tooltip` 的 `on_measure` 与 `on_layout` 直接委托给触发控件（未设触发控件时测得 `0 × 0`）；
- 气泡文案由内部 `primitives::Text` 承载，并在通过 `OverlayHost` 弹出时将解析后的样式、文本管线与限宽参数同步传入浮层气泡节点；
- 离开场景树（`on_exit_tree()`）时自动关闭浮层、释放 `OverlayHandle` 并重置所有悬停、焦点与计时状态。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::Tooltip>(std::string text, std::shared_ptr<Control> trigger)` | 要求 `Control` 派生自 `scene::NanControl`；自动注入 `ui.theme()` 与窗口 `OverlayHost` |
| 静态工厂 | `Tooltip::create(std::string text, std::shared_ptr<scene::NanControl> trigger = nullptr, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Tooltip>` |
| 构造函数 | `explicit Tooltip(std::string text, std::shared_ptr<scene::NanControl> trigger = nullptr, theme::NanTheme theme = theme::default_theme())` | 直接构造，默认 `Placement::top`、延时 `0.4F` s、不限宽单行 |

### 构建器链式方法（`NodeBuilder<Tooltip>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束与 `.configure(...)` 均可用。
> 注意：`set_delay(...)`、`set_trigger(...)`、`set_override(...)` 与 `set_theme(...)` 无独立 `NodeBuilder` 链式简写，请通过 `.configure([](widget::Tooltip& t) { ... })` 调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.text(value)` | `std::string` | 调用 `set_text(value)` |
| `.placement(placement)` | `Tooltip::Placement` | 调用 `set_placement(placement)` |
| `.bubble_max_width(width)` | `float` | 调用 `set_bubble_max_width(width)`，限制气泡外宽（逻辑 px，含水平内边距） |
| `.max_lines(lines)` | `int` | 调用 `set_max_lines(lines)`，限制气泡最大行数 |
| `.max_width(width)` | `float` 或 `scene::PercentLength` | 继承自 `NanControl::set_max_width(...)`，限制**触发控件区域**的布局宽度（不影响气泡宽度） |

### 实例方法参考

#### 文本、触发控件与排版

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_text(std::string text)` / `text() const` | `void` / `std::string_view` | 设置或查询完整提示文本；显示中修改会立即重建气泡并标脏语义 |
| `set_trigger(std::shared_ptr<scene::NanControl> trigger)` | `Tooltip&` | 替换触发子控件；传 `nullptr` 抛 `std::runtime_error`。替换为不同节点且当前由交互驱动显示时，自动重置交互态并关闭气泡 |
| `set_placement(Tooltip::Placement placement)` / `placement() const` | `void` / `Tooltip::Placement` | 设置或查询首选停靠方向（默认 `Placement::top`）；显示中立即重定位 |
| `set_bubble_max_width(float width)` / `bubble_max_width() const` | `Tooltip&` / `float` | 设置或查询气泡外宽上限（逻辑 px，含 `2 × padding_x`，默认 `0.0F` 表示不限宽单行）；负数或非有限值抛 `std::invalid_argument`。显示中修改会重测并重定位 |
| `set_max_lines(int lines)` / `max_lines() const` | `void` / `int` | 设置或查询限宽时的最大行数（默认 `1`，`0` 为不限行数）；负数抛 `std::invalid_argument`。仅在 `bubble_max_width() > 0 && max_lines() != 1` 时折行，超出时末行显示省略号 |
| `set_delay(float seconds)` / `delay() const` | `void` / `float` | 设置或查询指针悬停显示延时（秒，默认 `0.4F`）；负数或非有限值抛 `std::invalid_argument` |

#### 可见性控制

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `show()` | `void` | 程序化显示气泡，清除此前 `Escape` 带来的抑制态并同步浮层 |
| `hide()` | `void` | 关闭气泡并置位抑制态（直至指针或焦点重新进入触发控件前不会再自动弹出），重置悬停计时 |
| `visible() const` | `bool` | 查询气泡当前是否处于显示状态 |

#### 主题、配方与管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::TooltipRecipeRule rule)` | `void` | 整体替换实例级类型化覆盖规则；显示中立即重建气泡，主题切换时保留并重解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（不再跟随全局切换） |
| `resolved_style() const` | `theme::ResolvedTooltipStyle` | 解析并返回当前主题叠加实例覆盖后的具体样式 |
| `set_text_pipeline(...)` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 配置或注入文本布局与渲染管线、字体上下文 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `Tooltip` 自身不可聚焦，焦点落到内部触发控件。捕获阶段观察到非指针来源的 `focus_enter`（键盘或程序化聚焦）时，**立即**显示气泡（不受 `delay()` 限制）；鼠标点击产生的指针焦点不抢先弹出，仍走悬停延时 |
| `Escape` | 冒泡阶段处理：气泡可见且焦点仍在触发控件或其后代内时，立即 `hide()` 并消费该按键，焦点不移动；冒泡顺序确保展开中的子控件（如 [`Select`](select.md) / [`Combobox`](combobox.md)）优先消费 `Escape`。关闭后直到重新悬停或重新聚焦前不会再次自动弹出 |
| 指针进入 / 离开（`mouse_enter` / `mouse_leave`） | 观察悬停但不消费事件（触发控件正常接收点击）；悬停期间通过低功耗定时唤醒等待满 `delay()`（默认 `0.4F` s）后调用 `show()`；指针移出时仅当未持有键盘焦点才隐藏 |
| 焦点离开（`focus_leave`） | 焦点离开触发子树时，仅当指针未悬停时才隐藏（悬停与键盘焦点为组合条件） |
| 气泡区域指针命中 | 浮层气泡 `contains_point()` 恒为 `false`，鼠标可穿透操作下方元素，不会抢占触发控件点击 |
| 禁用态 | `Tooltip` 本身无独立 `disabled` 属性；若内部触发控件被禁用，仍遵循场景树的指针与焦点派发规则 |

---

## 无障碍语义

以 `Tooltip::semantics_properties()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::tooltip` |
| `label` | 完整的 `text()`（即使视觉上因限宽或行数上限被省略号截断，语义标签仍保留全文） |
| `value` | 空 |
| `hint` | 空 |
| `state` | 全默认 |
| `actions` | `Action::none` |

触发控件作为 `Tooltip` 的子节点，在语义树中保留自身角色、标签与动作（例如按钮仍暴露 `Role::button` 与 `Action::activate`）。由于气泡内容在浮层中不可聚焦，请勿把必需的操作说明或关键错误信息仅藏在 `Tooltip` 里，而应保持触发控件自身具备可理解的无障碍名称。

---

## 主题、配方与实例级定制

默认配方由 `default_tooltip_recipe()` 定义，采用 `popover` 表面与 `border` 描边（暗色主题下自动转为 elevated 表面，避免亮暗错位）；解析路径为 `base` → `DesignSystem.components.tooltip.rules`（默认为空）→ 实例 `override_`：

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `container.fill` | `ColorToken::popover` | 气泡背景填充色 |
| `container.border` / `border_width` | `ColorToken::border` / `ScalarToken::border_thin`（`1.0F`） | 气泡边框色与线宽（逻辑 px） |
| `container.radius` | `ScalarToken::radius_md`（`8.0F`） | 气泡**圆角半径**（逻辑 px） |
| `label.color` | `ColorToken::popover_foreground` | 提示文字颜色 |
| `label.font_size` / `role` | `ScalarToken::typography_role_label`（`14.0F` px） / `TypographyRole::label` | 提示文字字号与排版角色 |
| `metrics.padding_x` | `ScalarToken::spacing_sm`（`8.0F`） | 气泡左右水平内边距（逻辑 px）；限宽时文字裁剪在水平内边距以内，若内边距占满宽度则仅画背景与边框 |
| `metrics.gap` | `ScalarToken::spacing_sm`（`8.0F`） | 气泡与触发控件之间的间距（逻辑 px） |
| `metrics.min_height` | `literal(24.0F)` | 气泡最小高度（逻辑 px）；限宽时取文本总高与最小高度的较大值 |

### 实例级配方覆盖示例

```cpp
tooltip->set_override(theme::TooltipRecipeRule {
    .container_fill = theme::ThemeColor::token(theme::ColorToken::primary),
    .container_border = theme::ThemeColor::transparent(theme::ColorToken::primary),
    .label_color = theme::ThemeColor::token(theme::ColorToken::primary_foreground),
    .metrics_padding_x = theme::ThemeScalar::literal(10.0F),
    .metrics_gap = theme::ThemeScalar::literal(6.0F),
});
```

---

## 最佳实践与常见陷阱

- **分清 `.max_width(...)` 与 `.bubble_max_width(...)`**：`.max_width(...)` 继承自 `NanControl`，约束的是**触发控件区域**的布局宽度；要限制悬浮气泡本身的最大宽度，必须使用 `.bubble_max_width(...)`。
- **多行折行需要同时设置 `bubble_max_width > 0` 与 `max_lines != 1`**：`max_lines` 默认为 `1`，因此只设置 `.bubble_max_width(240.0F)` 会表现为“单行超宽省略号”；要多行折行，请同时传入 `.max_lines(0)`（不限行）或 `.max_lines(3)` 等大于 1 的值。
- **不要把必需信息或交互按钮放进 `Tooltip`**：气泡不接收指针事件且仅渲染纯文本；需要点击交互或复杂卡片预览请改用 [`HoverCard`](hover_card.md) 或 [`Popover`](popover.md)。
- **在非 `BuildContext` 场景中确保树根存在 `OverlayHost`**：若脱离窗口直接用 `Tooltip::create(...)` 挂载到普通容器，缺少 `OverlayHost` 时会回退为本地绘制，无法跨裁剪区域置顶，也不会自动翻转或夹取到视口边界。

---

## 相关组件

- [`HoverCard`](hover_card.md) —— 悬停展开的可交互富内容浮层卡片
- [`Popover`](popover.md) —— 点击触发的非模态锚定浮层面板
- [`Alert`](alert.md) —— 页面内持久可见的语义消息横幅
- [`Button`](button.md) —— 最常配合 `Tooltip` 使用的触发控件

---

## 已知边界

- 框架没有全局快捷键监听层：纯指针悬停且键盘焦点不在触发控件（或其后代）时，`Escape` 按键不会派发到 `Tooltip`；键盘用户经 `Tab` 聚焦触发控件后，聚焦即显与 `Escape` 关闭完整可用。
- 无可用 `OverlayHost` 时回退为控件本地 `on_draw` 直接绘制，不做视口边界翻转与平移夹取，且可能受祖先裁剪区域影响。
- 当前不支持在气泡上绘制指向触发控件的小箭头（arrow），也不提供打开/关闭状态变更回调事件。
