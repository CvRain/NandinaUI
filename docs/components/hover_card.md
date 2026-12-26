# HoverCard

`HoverCard` 在指针悬停于触发控件一段时间后，于其旁边展开一张**可交互**的浮动预览卡片，常用于头像资料卡、链接预览、任务摘要或统计浮窗。它不加遮罩、不阻断下层输入、也不抢占键盘焦点，并通过 `open_delay` 与 `close_delay` 允许指针跨过间隙平滑移入卡片内部继续交互。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/hover_card_dark.png">
  <img alt="HoverCard 组件外观预览" src="images/hover_card_light.png" width="720">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/hover_card.hpp>`（自动包含 `overlay_placement.hpp`） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::HoverCard>(trigger = nullptr, content = nullptr)` |
| 直接工厂 | `widget::HoverCard::create(trigger = nullptr, content = nullptr, theme = theme::default_theme())` |
| 语义角色 | 根节点 `none`（仅占位）；卡片表面 `generic`（`label = "悬停卡片"`），内容控件自行暴露语义 |
| 主题配方 | `theme::HoverCardRecipe` / `theme::HoverCardRecipeRule` / `theme::ResolvedHoverCardStyle` |

---

## 何时使用

`HoverCard` 与 [`Tooltip`](tooltip.md) 的核心分界在于**内容是否需要指针移入交互**：纯只读短提示请用 `Tooltip`，需要承载富文本排版、按钮、链接或统计卡片时使用 `HoverCard`。

| 场景 | 建议 |
| --- | --- |
| 悬停头像、作者名或链接时展开资料卡、详情摘要或快捷关注按钮 | **本组件**（`HoverCard`） |
| 只需要一行只读说明文字、指针无需移入浮层 | 改用 [`Tooltip`](tooltip.md) |
| 需要显式点击触发并带焦点作用域与 `Escape` 关闭的补充面板 | 改用 [`Popover`](popover.md) |
| 需要展示动作、勾选或子菜单列表 | 改用 [`DropdownMenu`](dropdown_menu.md) |
| 必须阻断页面并等待用户确认的模态弹窗 | 改用 [`Dialog`](dialog.md) |

---

## 快速开始

### 声明式写法（推荐）

`ui.make<widget::HoverCard>(trigger, content)` 会自动注入主题和窗口级 `OverlayHost` 服务：

```cpp
#include <nandina/widget/avatar.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/hover_card.hpp>
#include <nandina/widget/label.hpp>

auto avatar = ui.make<widget::Avatar>("林晚").build();

auto card_content = ui.column(
    ui.make<widget::Label>("林晚"),
    ui.make<widget::Label>("负责渲染后端与字体管线").text_size(theme::TextSize::xs),
    ui.make<widget::Button>("关注")
        .treatment(theme::ButtonTreatment::tonal)
        .on_click([] { /* 执行关注 */ })
).gap(6.0F).build();

auto profile_card = ui.make<widget::HoverCard>(avatar, card_content)
                        .placement(widget::OverlayPlacement::bottom)
                        .alignment(widget::OverlayAlignment::center)
                        .configure([](widget::HoverCard& card) {
                            card.set_open_delay(0.3F);
                            card.set_close_delay(0.2F);
                        })
                        .build();
```

上述配置中，`open_delay = 0.3F` 避免鼠标快速划过触发器时误弹卡片；`close_delay = 0.2F` 则提供充足的时间窗口，让指针穿过触发器与卡片之间的 `gap` 移入卡片点击“关注”而不中途闪退。

### 直接构造写法

```cpp
auto trigger = widget::Label::create("@nandina");
auto content = widget::Label::create("NandinaUI 1.0 桌面 GUI 框架");

auto hover_card = widget::HoverCard::create(trigger, content);
hover_card->set_placement(widget::OverlayPlacement::right);
hover_card->set_open_delay(0.25F);
hover_card->set_close_delay(0.15F);
```

---

## 常见用法

### 调整停靠方向、间距与视口边距

默认停靠为 `bottom + center`（注意与 `Popover` 的 `bottom + start` 不同），`gap` 未显式覆盖时自动跟随配方的 `metrics.gap`（默认 `spacing_sm` = 8 px）：

```cpp
auto preview = ui.make<widget::HoverCard>(trigger, preview_body)
                   .placement(widget::OverlayPlacement::top)
                   .alignment(widget::OverlayAlignment::start)
                   .gap(10.0F)
                   .configure([](widget::HoverCard& card) {
                       card.set_viewport_padding(12.0F);
                   })
                   .build();
```

### 禁止移入卡片（退化为富内容提示）

如果不希望指针停留在卡片内阻止收起，可将 `hoverable_content` 设为 `false`，卡片将在离开触发器并经过 `close_delay` 后收起：

```cpp
auto quick_preview = ui.make<widget::HoverCard>(trigger, summary_widget)
                         .configure([](widget::HoverCard& card) {
                             card.set_hoverable_content(false);
                             card.set_close_delay(0.1F);
                         })
                         .build();
```

### 懒加载数据与程序化控制

结合 `set_on_open(...)` 在卡片真正展开时再拉取或刷新摘要数据；测试或快捷操作中也可以直接调用 `open()` / `close()` / `toggle()`：

```cpp
auto card = ui.make<widget::HoverCard>(trigger, detail_view)
                .on_close([] {
                    // 卡片收起后清理临时态
                })
                .build();

card->set_on_open([weak = std::weak_ptr<widget::HoverCard>(card)] {
    if (auto c = weak.lock()) {
        // 按需刷新 detail_view 内容
    }
});
```

---

## 开合时机与状态机

`HoverCard` 的延迟计时全部在 `on_process(dt)` 中推进（与帧率无关，并通过低功耗 `request_wakeup_after_ms` 精确预约下一次唤醒）：

| 事件 | 行为 |
| --- | --- |
| 指针进入触发器 | 立即清零关闭计时；若未打开，则累计停留时长达到 `open_delay`（默认 `0.3F` 秒）后展开 |
| 指针离开触发器 | 清零打开计时；若已打开且指针不在卡片内（或 `hoverable_content == false`），累计 `close_delay`（默认 `0.2F` 秒）后收起 |
| 指针进入卡片表面 | 当 `hoverable_content == true` 时立即清零关闭计时，保持卡片展开 |
| 指针离开卡片表面 | 若指针不在触发器上，累计 `close_delay` 后收起 |

> 为什么跨过 `gap` 不会闪烁：触发器与卡片之间存在 `gap` 空隙，指针移入卡片的短暂瞬间既不在触发器内也不在卡片内；`close_delay` 正是用来兜住这段跨越时间。若将 `close_delay` 设为 `0.0F` 且 `gap > 0`，指针移入卡片前卡片就会在离开触发器时立即关闭。

---

## 结构、槽位与定位托管

### 双槽位模型

| 槽位 | 接口 | 说明 |
| --- | --- | --- |
| 触发器（`trigger`） | `set_trigger(...)` / `trigger()` | 挂载在页面原布局中，决定 `HoverCard` 自身测量尺寸与锚点；**不可为 `nullptr`** |
| 卡片内容（`content`） | `set_content(...)` / `content()` | 挂在持久的内部 `HoverCardSurface` 中，开合时仅托管/撤出浮层，不销毁重建内容节点；**不可为 `nullptr`** |

### 浮层托管与无窗口上下文

- **窗口浮层模式**：优先使用 `BuildContext` 注入的 `OverlayHost`，否则沿祖先链查找最近的 `OverlayHost`。卡片挂载在 `OverlayLevel::popup`（若位于外层浮层内部则自动登记为 `OverlayLevel::nested_popup` 并随外层一起关闭），不会被 `ScrollView` / `Card` 等裁剪容器截断。
- **不抢焦点、不阻断输入**：卡片不加遮罩、不阻断下层点击，`HoverCard` 与 `HoverCardSurface` 均不可聚焦且不进入 `Tab` 序列；但卡片内容内部的按钮、输入框等仍可正常接收点击与焦点。
- **滚动与重排跟随**：打开期间若触发器移动或视口尺寸变化，`on_process()` 会自动重新定位，首选方向空间不足时自动翻转（`flip`）并沿交叉轴夹取回视口（`shift`）。
- **无窗口上下文（无树内回退）**：当既无注入的 `OverlayHost` 也无祖先 `OverlayHost` 时，**不会显示卡片**（与 [`Tooltip`](tooltip.md) 一致，避免在裁剪容器内出现错位或被裁切一半的残缺卡片）。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::HoverCard>(std::shared_ptr<scene::NanControl> trigger = nullptr, std::shared_ptr<scene::NanControl> content = nullptr)` | 创建 `NodeBuilder<HoverCard>`；自动注入 `ui.theme()` 与 `OverlayHost` |
| 静态工厂 | `HoverCard::create(std::shared_ptr<scene::NanControl> trigger = nullptr, std::shared_ptr<scene::NanControl> content = nullptr, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<HoverCard>` |
| 构造函数 | `explicit HoverCard(std::shared_ptr<scene::NanControl> trigger = nullptr, std::shared_ptr<scene::NanControl> content = nullptr, theme::NanTheme theme = theme::default_theme())` | 直接构造 |

### 构建器链式方法（`NodeBuilder<HoverCard>`）

> 通用布局约束与 `.configure([](widget::HoverCard& c) { ... })` 同样适用。
> 注意：`set_trigger(...)`、`set_content(...)`、`set_open_delay(...)`、`set_close_delay(...)`、`set_hoverable_content(...)`、`set_viewport_padding(...)`、`set_on_open(...)`、`set_override(...)`、`set_theme(...)` 无独立链式简写，请通过 `.configure(...)` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.placement(value)` | `widget::OverlayPlacement` | 调用 `set_placement(value)`（默认 `bottom`） |
| `.alignment(value)` | `widget::OverlayAlignment` | 调用 `set_alignment(value)`（默认 `center`） |
| `.gap(value)` | `float` | 调用 `set_gap(value)`（未调用时跟随配方 `metrics.gap`） |
| `.on_close(handler)` | `std::function<void()>` | 安装作用域守卫的关闭回调（`set_on_close`） |

### 实例方法参考

#### 槽位管理

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_trigger(std::shared_ptr<scene::NanControl> trigger)` | `HoverCard&` | 替换触发控件并同步浮层；传入 `nullptr` 抛 `std::invalid_argument` |
| `trigger() const` | `std::shared_ptr<scene::NanControl>` | 返回当前触发控件 |
| `set_content(std::shared_ptr<scene::NanControl> content)` | `HoverCard&` | 替换卡片内容；传入 `nullptr` 抛 `std::invalid_argument` |
| `content() const` | `scene::NanControl*` | 返回当前卡片内容原始指针 |

#### 开合时机配置

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_open_delay(float seconds)` / `open_delay() const` | `void` / `float` | 悬停展开延迟（默认 `0.3F` 秒，`0.0F` 立即展开）；负数或非有限抛 `std::invalid_argument` |
| `set_close_delay(float seconds)` / `close_delay() const` | `void` / `float` | 离开收起延迟（默认 `0.2F` 秒）；负数或非有限抛 `std::invalid_argument` |
| `set_hoverable_content(bool hoverable)` / `hoverable_content() const` | `void` / `bool` | 指针移入卡片是否保持展开（默认 `true`）；设为 `false` 时立即清除“指针在卡片内”标记 |

#### 定位配置

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_placement(OverlayPlacement placement)` / `placement() const` | `void` / `OverlayPlacement` | 首选停靠方向（默认 `OverlayPlacement::bottom`） |
| `set_alignment(OverlayAlignment alignment)` / `alignment() const` | `void` / `OverlayAlignment` | 交叉轴对齐方式（默认 `OverlayAlignment::center`） |
| `set_gap(float gap)` / `gap() const` | `void` / `float` | 覆盖卡片与触发器间距（负值夹取到 `0.0F`）；未覆盖时 `gap()` 返回当前配方的 `metrics.gap`（默认 8 px） |
| `set_viewport_padding(float padding)` / `viewport_padding() const` | `void` / `float` | 卡片与视口边缘最小距离（默认 `0.0F`；负值夹取到 `0.0F`） |

#### 状态与事件

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `open()` / `close()` / `toggle()` | `void` | 程序化开合（幂等）；`close()` 同时重置计时器与 `pointer_in_content` 状态 |
| `is_open() const` | `bool` | 查询卡片是否处于展开状态 |
| `set_on_open(std::function<void()> callback)` | `void` | 从关闭变为打开后触发一次；允许在回调中释放最后一个外部引用 |
| `set_on_close(std::function<void()> callback)` | `void` | 从打开变为关闭后触发一次；允许在回调中释放最后一个外部引用；`on_exit_tree()` 自动卸载时不触发 |

#### 主题与覆盖

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::HoverCardRecipeRule rule)` | `void` | 实例级类型化增量覆盖，主题切换时保留并重解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（不再跟随全局切换） |
| `resolved_style() const` | `theme::ResolvedHoverCardStyle` | 返回当前解析后的外壳样式与度量 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| 指针移入 / 移出触发器 | 仅观察 `mouse_enter` / `mouse_leave` 推进状态机，**不消费事件**，触发器本身的点击与悬停不受影响 |
| 指针移入 / 移出卡片表面 | 卡片表面同样只观察 `mouse_enter` / `mouse_leave` 并上报给状态机，不消费事件，卡片内控件照常响应点击与交互 |
| 键盘与 `Tab` 焦点 | `HoverCard` 自身与卡片表面均不接收焦点、不进入 `Tab` 序列；触发器与卡片内容中的可聚焦控件保持各自的键盘行为 |
| `Escape` | **不处理**：因卡片刻意不抢焦点，不截获按键事件（详见「已知边界」） |

---

## 无障碍语义

| 节点 | `role` | 属性与说明 |
| --- | --- | --- |
| `HoverCard` 根 | `semantics::Role::none` | 仅作为触发控件在布局中的占位外壳，不新增多余语义包装 |
| `HoverCardSurface` 卡片表面 | `semantics::Role::generic` | `label = "悬停卡片"`，`state.focusable = false`；ARIA 中无悬停卡片专用角色且其内容可交互（不同于只读 `tooltip`） |
| 触发器与卡片内容 | 各自决定 | 由传入的触发控件和内容子控件分别暴露完整语义与动作 |

---

## 主题、配方与实例级定制

`HoverCardRecipe`（`default_hover_card_recipe()`）仅描述卡片外壳与布局度量，**不含任何文字样式字段**——卡片内部文本的字号、颜色和排版由内容区控件（如 [`Label`](label.md)、[`Button`](button.md)）各自的配方负责：

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `panel.fill` | `ColorToken::popover` | 卡片背景色 |
| `panel.border` / `border_width` | `ColorToken::border` / `ScalarToken::border_thin`（1 px） | 卡片边框色与线宽 |
| `panel.radius` | `ScalarToken::radius_md`（8 px） | 卡片圆角半径 |
| `metrics.max_width` | `320.0F` | 卡片最大宽度（逻辑 px） |
| `metrics.min_width` | `200.0F` | 卡片最小宽度（逻辑 px） |
| `metrics.padding_x` / `padding_y` | `ScalarToken::spacing_md`（12 px） | 卡片水平 / 垂直内边距 |
| `metrics.gap` | `ScalarToken::spacing_sm`（8 px） | 默认卡片与触发器间距（未调用 `set_gap()` 时生效） |

### 实例级配方覆盖示例

`HoverCardRecipeRule` 支持覆盖 `panel_fill`、`panel_border`、`panel_border_width`、`panel_radius`、`metrics_max_width`、`metrics_min_width`、`metrics_padding_x`、`metrics_padding_y`、`metrics_gap`：

```cpp
hover_card->set_override(theme::HoverCardRecipeRule {
    .panel_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_lg),
    .metrics_max_width = theme::ThemeScalar::literal(380.0F),
    .metrics_padding_x = theme::ThemeScalar::literal(16.0F),
});
```

---

## 最佳实践与常见陷阱

- **不要把 `close_delay` 设为 `0.0F` 同时允许移入卡片**：只要 `gap > 0`，指针从触发器移向卡片的过程中必然短暂离开触发器，过短的 `close_delay` 会导致用户来不及移入卡片就收起；推荐保持 `0.15F ~ 0.25F` 秒。
- **不要把关键主操作只放进 `HoverCard`**：纯悬停触发对键盘用户不够友好；关键操作应同时能通过点击触发器进入详情页，或改用支持键盘激活与焦点作用域的 [`Popover`](popover.md)。
- **`set_trigger(nullptr)` 与 `set_content(nullptr)` 均会抛 `std::invalid_argument`**：两个槽位都要求非空控件。
- **回调避免强捕获自身 `shared_ptr<HoverCard>`**：在 `on_open`、`on_close` 或内容区按钮回调中操作 `HoverCard` 时请捕获 `std::weak_ptr<HoverCard>`。

---

## 相关组件

- [`Tooltip`](tooltip.md) —— 悬停触发的只读短文本提示气泡（不可移入交互）
- [`Popover`](popover.md) —— 点击触发的锚定非模态浮层，带 `FocusScope` 与 `Escape` 关闭
- [`Card`](card.md) —— 静态内联内容卡片容器
- [`Avatar`](avatar.md) —— 常作为 `HoverCard` 触发器的头像控件
- [`Dialog`](dialog.md) —— 需要模态确认的居中对话框

---

## 已知边界

- **`Escape` 不关闭卡片**：卡片刻意不抢占焦点，因此不接收按键事件（若让卡片抢焦点会打断用户当前的键盘操作）；如需 `Escape` 关闭，请在触发控件或页面级快捷键中调用 `close()`。
- **无窗口浮层服务时不显示**：与 `Tooltip` 相同，detached 上下文不提供树内回退渲染。
- **不单独监听“指针离开窗口”**：指针移出窗口边界按普通 `mouse_leave` 处理，经 `close_delay` 后收起。
- **RTL 停靠极性**：`OverlayPlacement::left` / `right` 尚未按书写方向自动镜像。
- **无内置显隐动画**：当前版本按延迟计时直接显示/隐藏浮层。
