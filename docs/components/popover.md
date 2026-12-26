# Popover

`Popover` 用于将一块非模态补充内容锚定在触发控件旁边，适合承载轻量筛选器、快捷设置面板、补充说明或少量表单操作。它托管内容的浮层呈现、四向定位与翻转夹取、淡入淡出过渡、外部点击 / `Escape` 关闭以及焦点作用域管理，页面作者无需直接创建或操作 `OverlayHost`。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/popover_dark.png">
  <img alt="Popover 组件外观预览" src="images/popover_light.png" width="720">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/popover.hpp>`（定位枚举在 `<nandina/widget/overlay_placement.hpp>`） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Popover>(trigger = nullptr, content = nullptr)` |
| 直接工厂 | `widget::Popover::create(trigger = nullptr, content = nullptr, theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::generic`（通过 `state.expanded` 表达展开态） |
| 主题配方 | `theme::PopoverRecipe` / `theme::PopoverRecipeRule` / `theme::ResolvedPopoverStyle` |

---

## 何时使用

当用户需要点击某个控件展开一块可交互的补充面板，且不希望像对话框那样阻断整个页面时使用 `Popover`。

| 场景 | 建议 |
| --- | --- |
| 点击按钮后展示筛选表单、属性微调面板或少量补充操作 | **本组件**（`Popover`） |
| 展示带动作、勾选、单选、快捷键和键盘漫游的标准菜单列表 | 改用 [`DropdownMenu`](dropdown_menu.md) |
| 右键或菜单键在指针处打开上下文操作列表 | 改用 [`ContextMenu`](context_menu.md) |
| 悬停触发的可交互预览卡片（不抢焦点） | 改用 [`HoverCard`](hover_card.md) |
| 仅展示一句只读悬停提示 | 改用 [`Tooltip`](tooltip.md) |
| 必须阻断页面并要求用户明确响应的模态窗口 | 改用 [`Dialog`](dialog.md) 或 [`AlertDialog`](alert_dialog.md) |
| 边缘停靠的模态抽屉工作区 | 改用 [`Sheet`](sheet.md) |

---

## 快速开始

### 声明式写法（推荐）

通过 `BuildContext`（`ui`）构造时，框架会自动注入当前主题和窗口级 `OverlayHost` 服务，并由构建作用域守卫 `.on_close(...)` 等回调的生命周期：

```cpp
#include <nandina/widget/button.hpp>
#include <nandina/widget/checkbox.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/popover.hpp>

auto trigger = ui.make<widget::Button>("筛选")
                   .treatment(theme::ButtonTreatment::outlined)
                   .build();

auto content = ui.column(
    ui.make<widget::Label>("筛选条件"),
    ui.make<widget::Checkbox>("只看未完成")
).gap(8.0F).build();

auto popover = ui.make<widget::Popover>(trigger, content)
                   .placement(widget::OverlayPlacement::bottom)
                   .alignment(widget::OverlayAlignment::start)
                   .build();
```

触发控件收到左键单击或聚焦时的 `Enter` / `Space` 按键后会自动切换展开状态。

### 直接构造写法

脱离 `BuildContext`（如自定义复合控件或单元测试）时，可使用 `Popover::create(...)`；若控件挂载在含 `OverlayHost` 祖先的窗口树中，仍会自动发现窗口浮层服务：

```cpp
auto trigger = widget::Button::create("详情");
auto content = widget::Label::create("补充说明内容");

auto popover = widget::Popover::create(trigger, content);
popover->set_placement(widget::OverlayPlacement::right);
popover->set_gap(8.0F);
popover->set_on_open([] {
    // 面板展开后触发
});
```

---

## 常见用法

### 定位、对齐与过渡淡入淡出

通过 `.placement(...)`、`.alignment(...)`、`.gap(...)` 调整停靠关系，通过 `.transition_duration(...)` 启用面板淡入淡出过渡（系统或主题开启 `reduced_motion` 时自动跳过动画）：

```cpp
auto popover = ui.make<widget::Popover>(trigger, content)
                   .placement(widget::OverlayPlacement::top)
                   .alignment(widget::OverlayAlignment::end)
                   .gap(10.0F)
                   .transition_duration(0.15F)
                   .on_close([] {
                       // 淡出完成并卸载后触发一次
                   })
                   .build();
```

### 程序化开关与非自动关闭面板

需要表单提交按钮显式关闭、禁用外部点击和 `Escape` 误关时，将 `dismissible` 设为 `false`，并在内部按钮回调中通过 `std::weak_ptr<Popover>` 调用 `close()`：

```cpp
auto apply_btn = ui.make<widget::Button>("应用并关闭").build();

auto popover = ui.make<widget::Popover>(
                   ui.make<widget::Button>("高级参数").build(),
                   ui.column(
                       ui.make<widget::Label>("确认后关闭"),
                       apply_btn
                   ).gap(8.0F).build()
               )
                   .configure([](widget::Popover& p) {
                       p.set_dismissible(false);
                       p.set_viewport_padding(12.0F);
                   })
                   .build();

apply_btn->set_on_click([weak = std::weak_ptr<widget::Popover>(popover)] {
    if (auto p = weak.lock()) {
        p->close();
    }
});
```

### 在打开后动态替换内容

`set_content(...)` 支持在浮层已展开时热替换面板内容。替换会立刻刷新浮层尺寸与位置，且不会重新触发一次入场淡入动画：

```cpp
popover->set_content(
    ui.make<widget::Label>("筛选结果已更新").build()
);
```

---

## 外观与过渡行为

`Popover` 是非模态浮层容器，**没有**独立的语义变体枚举或组件级交互状态枚举；面板外观由 `theme::PopoverRecipe` 决定，内部控件自行呈现各自的交互状态。

### 淡入淡出与减弱动效（`reduced_motion`）

- **`transition_duration`（默认 `0.0F` 秒）**：控制面板淡入与淡出各自的持续时间（入场 `ease_out`，退场 `ease_in`）。默认 `0.0F` 时打开与关闭均同步完成。
- **`is_open()` 语义**：调用 `open()` 后立即返回 `true`；调用 `close()` 后立即返回 `false`。
- **淡出中途反向重开**：若面板正在淡出，再次调用 `open()` 会从当前透明度平滑反向淡入、恢复交互并取消本次关闭（不会触发 `on_close`）。
- **淡出期间状态**：关闭过渡进行时，浮层设为不可交互并清除浮层内的焦点，面板保留到淡出结束后的下一次 `on_process`（或安全树变更提交点）再卸载并恢复焦点，随后触发一次 `on_close`。
- **`reduced_motion` 响应**：开启减少动效时开关直接到达终态；若在淡出中途动态开启 `reduced_motion`，`on_theme_motion_changed()` 会立即完成关闭收尾。
- **离开场景树**：`on_exit_tree()` 会直接取消在途过渡并释放浮层，**不触发** `on_close`，也不会尝试把焦点恢复到已离树的触发器。

---

## 结构、槽位与定位托管

### 双槽位模型

`Popover` 提供两个单子节点槽位：

| 槽位 | 接口 | 说明 |
| --- | --- | --- |
| 触发器（`trigger`） | `set_trigger(...)` / `trigger()` | 始终挂载在页面原布局中，决定 `Popover` 自身测量尺寸与锚点矩形；**不可为 `nullptr`** |
| 浮层内容（`content`） | `set_content(...)` / `content()` | 由 `Popover` 强持有；打开时挂入持久面板 `PopoverSurface` 托管至浮层，关闭后保留节点以便再次打开复用 |

替换触发器或内容时，旧节点会从当前承载位置安全移除。

### 定位策略与自动翻转

定位由内部 `position_anchored_overlay` 驱动，默认 `bottom + start`、`gap = 8.0F`、`viewport_padding = 8.0F`：

- 首选停靠方向空间不足时自动向对侧**翻转（flip）**；
- 沿交叉轴超出视口边界时自动向视口内**移位夹取（shift）**并保留 `viewport_padding` 边距；
- 打开期间若发生窗口缩放、触发器滚动或重新布局，`on_process()` 会检测锚点或视口变化并自动重新定位（未变化时跳过重测）。

### 浮层层级与无窗口上下文回退

- **窗口浮层模式（常规）**：优先使用 `BuildContext` 注入的 `OverlayHost`，否则沿祖先链查找最近的 `OverlayHost`。`block_below` 始终为 `false`（非模态）。若触发器本身位于另一个浮层（如 [`Dialog`](dialog.md) 或 [`Sheet`](sheet.md)）内部，`Popover` 会自动登记为 `OverlayLevel::nested_popup` 并绑定父浮层 ID，从而压过模态遮罩并在外层关闭时随之一并收起。
- **树内回退模式（无 `OverlayHost`）**：在 detached 或无窗口测试上下文中首次打开时，回退到将 `DismissLayer` / `FocusScope` / 面板直接挂在 `Popover` 自身子树内，并通过 `z_index_hint() == 1` 压过后续兄弟节点。此模式保证内容展示、焦点管理与程序化关闭正常工作，但因缺少窗口级视口，`DismissLayer` 仅覆盖 `Popover` 自身边界，**无法保证全屏范围的点击外部关闭**。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::Popover>(std::shared_ptr<Control> trigger = nullptr, std::shared_ptr<scene::NanControl> content = nullptr)` | 创建 `NodeBuilder<Popover>`，`Control` 为任意 `scene::NanControl` 派生类；自动注入 `ui.theme()` 与 `OverlayHost` |
| 静态工厂 | `Popover::create(std::shared_ptr<scene::NanControl> trigger = nullptr, std::shared_ptr<scene::NanControl> content = nullptr, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Popover>` |
| 构造函数 | `explicit Popover(std::shared_ptr<scene::NanControl> trigger = nullptr, std::shared_ptr<scene::NanControl> content = nullptr, theme::NanTheme theme = theme::default_theme())` | 直接构造 |

### 构建器链式方法（`NodeBuilder<Popover>`）

> 通用 `scene::NanControl` 布局约束（`.width(...)`、`.height(...)`、`.anchor_to(...)` 等）与 `.configure([](widget::Popover& p) { ... })` 同样适用。
> 注意：`set_trigger(...)`、`set_content(...)`、`set_viewport_padding(...)`、`set_dismissible(...)`、`set_on_open(...)`、`set_override(...)`、`set_theme(...)` 无独立 `NodeBuilder` 简写，请通过 `.configure(...)` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.placement(value)` | `widget::OverlayPlacement` | 调用 `set_placement(value)`（默认 `bottom`） |
| `.alignment(value)` | `widget::OverlayAlignment` | 调用 `set_alignment(value)`（默认 `start`） |
| `.gap(value)` | `float` | 调用 `set_gap(value)`（默认 `8.0F`） |
| `.transition_duration(seconds)` | `float` | 调用 `set_transition_duration(seconds)`（默认 `0.0F`） |
| `.on_close(handler)` | `std::function<void()>` | 安装作用域守卫的关闭回调（`set_on_close`） |

### 实例方法参考

#### 槽位管理

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_trigger(std::shared_ptr<scene::NanControl> trigger)` | `Popover&` | 替换触发控件并同步浮层锚点；传入 `nullptr` 抛 `std::runtime_error` |
| `trigger() const` | `std::shared_ptr<scene::NanControl>` | 返回当前触发控件（未设置时为空） |
| `set_content(std::shared_ptr<scene::NanControl> content)` | `Popover&` | 设置或替换浮层内容（可传 `nullptr` 清空）；打开状态下立即刷新浮层布局 |
| `content() const` | `scene::NanControl*` | 返回当前内容原始指针（未设置时为 `nullptr`） |

#### 开关、定位与过渡

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `open()` / `close()` / `toggle()` | `void` | 程序化展开、收起或切换；均幂等 |
| `is_open() const` | `bool` | 查询逻辑展开态（打开即 `true`，开始关闭即 `false`） |
| `set_transition_duration(float seconds)` / `transition_duration() const noexcept` | `void` / `float` | 设置或查询淡入淡出秒数（默认 `0.0F`）；非有限或 `< 0` 抛 `std::invalid_argument` |
| `set_placement(OverlayPlacement placement)` / `placement() const` | `void` / `OverlayPlacement` | 首选停靠方向（默认 `OverlayPlacement::bottom`） |
| `set_alignment(OverlayAlignment alignment)` / `alignment() const` | `void` / `OverlayAlignment` | 交叉轴对齐方式（默认 `OverlayAlignment::start`） |
| `set_gap(float gap)` / `gap() const` | `void` / `float` | 面板与触发器间的逻辑像素间距（默认 `8.0F`）；非有限或 `< 0` 抛 `std::invalid_argument` |
| `set_viewport_padding(float padding)` | `void` | 面板与视口边缘保留的最小距离（默认 `8.0F`）；非有限或 `< 0` 抛 `std::invalid_argument` |
| `set_dismissible(bool dismissible)` / `dismissible() const` | `void` / `bool` | 控制是否允许外部点击与 `Escape` 关闭（默认 `true`） |

#### 事件回调

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_open(std::function<void()> callback)` | `void` | 从关闭变为打开时触发一次；支持在回调中释放最后一个外部引用 |
| `set_on_close(std::function<void()> callback)` | `void` | 关闭收尾（淡出完成并卸载、恢复焦点）后触发一次；中途重开取消本次回调；支持释放最后一个外部引用 |

#### 主题与覆盖

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::PopoverRecipeRule rule)` | `void` | 实例级类型化增量覆盖；全局主题或亮暗切换时保留并重解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（调用后不再跟随全局 `ThemeManager` 切换） |
| `resolved_style() const` | `theme::ResolvedPopoverStyle` | 返回当前解析后的面板样式与度量 |

### 辅助枚举（`<nandina/widget/overlay_placement.hpp>`）

| 枚举 | 可选值 | 说明 |
| --- | --- | --- |
| `OverlayPlacement` | `top` / `right` / `bottom` / `left` | 浮层相对锚点的首选停靠边；空间不足时自动翻转 |
| `OverlayAlignment` | `start` / `center` / `end` | 沿停靠边垂直轴的对齐方式 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| 左键单击触发器 | 在捕获阶段观测按下并释放于触发器内后调用 `toggle()`；不消费事件，触发器自身仍可收到点击 |
| `Enter` / `Space`（触发器聚焦） | 首次按下（非 repeat）时调用 `toggle()`；不消费事件 |
| 点击面板外部 | `dismissible() == true` 时关闭浮层；非模态（`block_below == false`），页面其余区域仍可命中 |
| `Escape` | `dismissible() == true` 时关闭浮层 |
| `Tab` / `Shift+Tab` | 打开时由 `FocusScope` 将焦点移入浮层内容并在内部可聚焦控件间循环；关闭后恢复到打开前的焦点（若丢失则兜底回触发器） |
| 禁用触发器 | 通过检查触发器语义 `state.disabled` 忽略鼠标和键盘激活，不切换浮层 |

---

## 无障碍语义

以 `Popover::semantics_properties()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::generic` |
| `label` | 空（由触发器与内容各自提供可访问名称） |
| `value` | 展开时 `"expanded"`，收起时 `"collapsed"` |
| `hint` | 空 |
| `state` | `expanded = is_open()`（使用结构化 `expanded`，不借用 `checked`） |
| `actions` | `Action::none`（触发器与浮层内容中的交互控件各自暴露语义动作） |

---

## 主题、配方与实例级定制

默认配方由 `default_popover_recipe()` 提供（无额外状态规则）：

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `panel.fill` | `ColorToken::popover` | 浮层面板背景色 |
| `panel.border` / `border_width` | `ColorToken::border` / `ScalarToken::border_thin`（1 px） | 面板边框色与线宽 |
| `panel.radius` | `ScalarToken::radius_md`（8 px） | 面板圆角半径 |
| `metrics.padding_x` / `padding_y` | `ScalarToken::spacing_md`（12 px） | 面板左右 / 上下内边距 |
| `metrics.gap` | `ScalarToken::spacing_sm`（8 px） | 主题默认间距度量 |
| `metrics.min_height` | `0.0F` | 面板最小高度（逻辑 px） |

### 实例级配方覆盖示例

`PopoverRecipeRule` 支持覆盖 `panel_fill`、`panel_border`、`panel_border_width`、`panel_radius`、`metrics_padding_x`、`metrics_padding_y`、`metrics_gap`、`metrics_min_height`：

```cpp
popover->set_override(theme::PopoverRecipeRule {
    .panel_radius = theme::ThemeScalar::literal(4.0F),
    .metrics_padding_x = theme::ThemeScalar::literal(16.0F),
    .metrics_padding_y = theme::ThemeScalar::literal(12.0F),
});
```

---

## 最佳实践与常见陷阱

- **不要混淆 `set_gap()` 与 `PopoverRecipeRule::metrics_gap`**：当前定位器锚点间距由实例属性 `set_gap(float)` 控制（默认 `8.0F`）；配方里的 `metrics_gap` 属于主题度量字段，二者分属不同 API 层。
- **避免回调强捕获自身 `shared_ptr<Popover>`**：在 `on_open`、`on_close` 或内容区按钮回调中控制 `Popover` 时，请捕获 `std::weak_ptr<Popover>`，防止引用环造成泄漏。
- **不要把触发器的 `on_click` 再用来手动 `toggle()`**：`Popover` 已经在捕获阶段自动响应触发器的左键单击和 `Enter`/`Space`；若同时在触发按钮的 `on_click` 中再调用 `toggle()`，会导致开合被连续切换两次而看似“点不开”。
- **`set_trigger(nullptr)` 会抛异常**：触发器是必需的布局占位与锚点，传入空指针会抛出 `std::runtime_error`。

---

## 相关组件

- [`DropdownMenu`](dropdown_menu.md) —— 基于 `Popover` 组合的锚定操作菜单，内置菜单条目与键盘漫游
- [`ContextMenu`](context_menu.md) —— 右键或菜单键在指针处弹出的上下文菜单
- [`HoverCard`](hover_card.md) —— 悬停触发的可交互预览浮层，不抢焦点
- [`Tooltip`](tooltip.md) —— 悬停只读文本提示气泡
- [`Dialog`](dialog.md) —— 带遮罩与输入阻断的模态居中对话框
- [`Sheet`](sheet.md) —— 边缘停靠的模态抽屉面板

---

## 已知边界

- 无窗口浮层服务（树内回退模式）下无法获得全屏视口，不保证面板外全屏区域的点击外部关闭。
- `Popover` 不绘制指向触发器的三角箭头（caret/arrow）。
- `viewport_padding` 目前仅提供写入接口 `set_viewport_padding(float)`，无对应 getter。
