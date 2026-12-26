# Spinner

`Spinner` 是用于表达**不定量进行中状态**的旋转圆环弧线指示器——适合页面初次加载、请求处理中、按钮旁内联忙碌态等无法预估完成比例的短等待场景。它在启用且可见时以恒定角速度连续旋转，并在开启减弱动效（`reduced_motion`）或禁用时立即冻结角度并停止每帧重绘唤醒。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/spinner_dark.png">
  <img alt="Spinner 组件外观预览" src="images/spinner_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/spinner.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Spinner>(label = {})` |
| 直接工厂 | `widget::Spinner::create(theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::progress_bar` |
| 主题配方 | `theme::SpinnerRecipe` / `theme::SpinnerRecipeRule` / `theme::ResolvedSpinnerStyle` |

---

## 何时使用

当操作只有“正在进行”而无法提供可靠完成比例，且需要紧凑的局部视觉占位时使用 `Spinner`。如果能估算进度或需要保留目标版式结构，请改用更具体的反馈组件：

| 场景 | 建议 |
| --- | --- |
| 按钮旁内联提交中、轻量请求加载、未知时长的局部等待 | **本组件**（`Spinner`） |
| 已知完成比例，或长时间可估算的后台任务 | 改用 [`ProgressBar`](progress_bar.md)（确定性进度更能降低等待焦虑） |
| 需要整条水平宽度表达未知时长的后台任务 | 改用 [`ProgressBar`](progress_bar.md)（`.indeterminate(true)`） |
| 加载卡片、列表或文章正文前预占最终版式，避免跳动 | 改用 [`Skeleton`](skeleton.md) |
| 数据已经加载完毕但结果集为空 | 改用 [`EmptyState`](empty_state.md) |

---

## 快速开始

### 声明式写法（推荐）

`ui.make<widget::Spinner>(label)` 自动继承当前主题，并可直接传入无障碍标签：

```cpp
#include <nandina/widget/spinner.hpp>

auto spinner = ui.make<widget::Spinner>("正在加载数据").build();
```

### 直接构造写法

```cpp
auto spinner = widget::Spinner::create();
spinner->set_label("正在加载数据");
```

---

## 常见用法

### 与提示文案横向居中排布

将 `Spinner` 与 [`Label`](label.md) 放入居中对齐的 `Row`，构建常见的内联忙碌状态条：

```cpp
auto loading_row = ui.row(
    ui.make<widget::Spinner>("正在同步云端配置"),
    ui.make<widget::Label>("正在同步云端配置…")
        .color_token(theme::ColorToken::muted_foreground)
).gap(8.0F).cross_alignment(widget::LayoutAlignment::center);
```

### 自定义尺寸、环厚与语义色

默认外径为 `16.0F` 逻辑像素（贴近正文/按钮行高）。作为大面积加载指示使用时，可通过 `set_override(...)` 调整直径、线宽、弧长、转速与语义颜色：

```cpp
auto hero_spinner = ui.make<widget::Spinner>("正在初始化工作区")
                        .configure([](widget::Spinner& s) {
                            s.set_override(theme::SpinnerRecipeRule {
                                .indicator = theme::ThemeColor::token(theme::ColorToken::info),
                                .metrics_diameter = theme::ThemeScalar::literal(28.0F),
                                .metrics_thickness = theme::ThemeScalar::literal(3.0F),
                                .metrics_rotation_speed = theme::ThemeScalar::literal(3.2F),
                            });
                        })
                        .build();
```

### 响应式绑定禁用态或条件挂载

`Spinner` 在挂入树中且可见时会持续请求帧刷新；任务结束后应将其隐藏、移除，或在需要保留占位时切换到禁用态以停止每帧唤醒：

```cpp
auto& paused = ui.signal<bool>(false);
auto spinner = ui.make<widget::Spinner>("后台任务运行中").build();
ui.bind(spinner, &widget::Spinner::set_disabled, paused);
```

---

## 外观、变体与状态

`Spinner` 没有独立的语义变体枚举，支持两种视觉状态（`theme::SpinnerVisualState`）：

| 枚举值 | 默认 | 说明 |
| --- | --- | --- |
| `SpinnerVisualState::normal` | 是 | 常规状态；在树内可见且未开启 `reduced_motion` 时按 `rotation_speed` 持续旋转 |
| `SpinnerVisualState::disabled` | 否 | 禁用状态；解析末尾将 `indicator` 颜色 alpha 乘以 `ScalarToken::opacity_disabled`（默认 `0.45F`），并**停止转动与逐帧重绘请求** |

---

## 结构与内部原语

`Spinner` 是**无子槽位的纯展示叶子控件**，通过 `primitives::ArcPainter` 在控件包围盒内绘制圆环弧线：

- **测量尺寸（`on_measure`）**：始终以配方 `metrics.diameter` 为边长的正方形（默认 `16.0F × 16.0F` 逻辑像素），再经 `constraints.constrain(...)` 钳制；
- **绘制参数（`on_draw`）**：半径为 `diameter * 0.5F`、环厚为 `thickness`、起始角为当前 `rotation()`、扫掠角为 `arc_radians`（默认 `3π/2`，留出 `90°` 缺口以便感知旋转）。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::Spinner>(std::string label = {})` | 创建 `NodeBuilder<Spinner>`，自动注入 `ui.theme()`；`label` 非空时自动调用 `set_label(...)` |
| 静态工厂 | `Spinner::create(theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Spinner>` |
| 构造函数 | `explicit Spinner(theme::NanTheme theme = theme::default_theme())` | 直接构造，初始尺寸为 `diameter × diameter` |

### 构建器链式方法（`NodeBuilder<Spinner>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.anchor_to(...)` 等）、表现层方法（`.opacity(...)`、`.scale(...)` 等）与 `.configure(...)` 均可用。
> 注意：`set_label(...)`、`set_override(...)` 与 `set_theme(...)` 无独立 `NodeBuilder` 链式简写；初始标签可直接作为 `ui.make<widget::Spinner>("加载中")` 的构造参数传入，其余通过 `.configure([](widget::Spinner& s) { ... })` 设置。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |

### 实例方法参考

#### 标签与状态

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_label(std::string label)` | `void` | 设置无障碍语义名称（仅进入语义树，不绘制到画面），标记语义脏 |
| `label() const` | `std::string_view` | 查询当前无障碍标签 |
| `set_disabled(bool disabled)` | `void` | 启用或禁用控件（默认 `false`）；禁用时淡化指示环并停止推进角度与每帧唤醒 |
| `disabled() const` | `bool` | 查询禁用状态 |
| `rotation() const` | `float` | 查询当前弧线起始角（单位：弧度，初始 `0.0F`）；主要用于测试与调试，生产中由 `on_process` 自动推进 |

#### 主题、配方与生命周期

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::SpinnerRecipeRule rule)` | `void` | 整体替换实例级类型化覆盖规则；全局主题或亮暗模式切换时保留并重新解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 以完整 `NanTheme` 快照覆盖控件主题；调用后不再跟随全局 `ThemeManager` 切换外观 |
| `visual_state() const` | `theme::SpinnerVisualState` | 查询当前生效视觉态（`normal` 或 `disabled`） |
| `resolved_style() const` | `theme::ResolvedSpinnerStyle` | 解析并返回当前状态叠加实例覆盖后的具体样式 |
| `on_theme_changed(...)` / `on_theme_motion_changed(...)` / `on_theme_context_removed()` | `void` | 同步主题快照与 `reduced_motion` 动效状态；离开主题上下文时复位 `reduced_motion = false` |
| `on_process(float dt)` | `void` | 每帧将 `dt * metrics.rotation_speed` 累加到 `rotation_`，标记绘制脏并调用 `request_next_frame()`；在禁用、减弱动效或树内不可见时直接返回 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 纯展示控件，不可聚焦，不参与焦点链 |
| 键盘 / 指针 / 滚轮 | 不消费任何输入事件 |
| 禁用态（`disabled == true`） | 指示环按 `opacity_disabled` 淡化、设置无障碍 `state.disabled = true`，并冻结当前角度且不再请求每帧重绘 |
| 隐藏（含祖先隐藏） | 在树内但 `!is_visible_in_tree()` 时跳过角度推进并停止请求下一帧，避免离屏空转 |
| 减弱动效（`reduced_motion`） | 立即冻结在当前弧线角度，不推进 `rotation()` 也不触发每帧重绘唤醒；恢复完整动效后从当前角度继续旋转 |

---

## 无障碍语义

以 `Spinner::semantics_properties()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::progress_bar`（与 `ProgressBar` 共用，表达“进度指示”） |
| `label` | 当前 `label()`（非空时由辅助技术播报） |
| `value` | 空（不定量加载，无百分比可播报） |
| `hint` | 空 |
| `state` | `disabled = disabled()` |
| `actions` | `Action::none` |

持续旋转属于纯视觉重绘，不会标记语义脏，因此读屏用户只会在标签或禁用状态真正变化时收到通知，不会产生逐帧语义噪音。

---

## 主题、配方与实例级定制

默认配方由 `default_spinner_recipe()` 定义，使用组件专属度量结构体 `theme::SpinnerMetrics`；解析路径为 `base` → `DesignSystem.components.spinner.rules`（默认为空）→ `disabled` 透明变换 → 实例 `override_`：

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `indicator` | `ColorToken::primary` | 指示环弧线颜色 |
| `metrics.diameter` | `literal(16.0F)` | 指示环外径（逻辑像素，组件几何字面量） |
| `metrics.thickness` | `literal(2.0F)` | 指示环线宽/环厚（逻辑像素） |
| `metrics.arc_radians` | `literal(4.712389F)`（`3π/2`） | 弧长（**单位为弧度**，`2π` 为完整闭合圆环） |
| `metrics.rotation_speed` | `literal(4.0F)` | 角速度（**单位为弧度/秒**，约 `0.64` 圈/秒） |

### 实例级配方覆盖示例

```cpp
spinner->set_override(theme::SpinnerRecipeRule {
    .indicator = theme::ThemeColor::token(theme::ColorToken::error),
    .metrics_diameter = theme::ThemeScalar::literal(24.0F),
    .metrics_thickness = theme::ThemeScalar::literal(2.5F),
    .metrics_rotation_speed = theme::ThemeScalar::literal(2.0F),
});
```

---

## 最佳实践与常见陷阱

- **任务完成后务必隐藏或卸载 `Spinner`**：只要可见且未禁用的 `Spinner` 留在场景树里，它就会每帧调用 `request_next_frame()` 保持重绘循环活跃。不要仅仅把透明度设为 `0.0F` 来隐藏它（`opacity == 0` 仍属于 `is_visible_in_tree() == true`），应使用 `set_visible(false)` 或条件区域移除节点。
- **区分角度单位（弧度而非角度）**：`metrics_arc_radians` 与 `metrics_rotation_speed` 均使用**弧度**制；若误填 `270.0F` 作为弧长，会画出超过 40 圈的重叠圆环。
- **需要更大尺寸时改配方 `metrics_diameter`，而不是仅改 `.width()` / `.height()`**：`on_draw` 的外径取自 `resolved_style().metrics.diameter`，仅拉大节点布局框不会放大圆环本身。

---

## 相关组件

- [`ProgressBar`](progress_bar.md) —— 确定性百分比进度条与水平往返不定长进度条
- [`Skeleton`](skeleton.md) —— 保留目标页面版式的静态骨架占位块
- [`EmptyState`](empty_state.md) —— 数据为空时的图文占位与引导操作
- [`Button`](button.md) —— 常在提交中与 `Spinner` 组合展示内联忙碌态

---

## 已知边界

- 在软件/CPU 回退渲染路径下，弧线以多边形折线段环带（`SDL_RenderGeometry`，6–96 段）绘制，边缘无解析抗锯齿；GPU SDF 路径走解析圆环扇区渲染。
- 不提供确定性 `progress` 变体（如环形百分比仪表）；需要确定进度请使用 [`ProgressBar`](progress_bar.md)。
- 默认设计系统的 `SpinnerRecipes::rules` 为空（`disabled` 仅做统一 alpha 淡化）；若主题需要为禁用态指定独立色值，需由主题作者自行补充带 `.state = SpinnerVisualState::disabled` 的规则。
