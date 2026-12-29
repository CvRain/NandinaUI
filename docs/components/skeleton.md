# Skeleton

`Skeleton` 用于在真实内容加载完成前预先占据最终版式——例如文章段落、资料卡片、列表行或缩略图区域，使数据到达后能够原地替换而不引起布局跳动。它提供**文本行占位（`text`）**与**整块矩形占位（`rectangle`）**两种形状，纯展示、无交互，且在无障碍语义上明确表达“内容尚未就绪”。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/skeleton_dark.png">
  <img alt="Skeleton 组件外观预览" src="images/skeleton_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/skeleton.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Skeleton>(variant = SkeletonVariant::text, lines = 1)` |
| 直接工厂 | `widget::Skeleton::create(theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::progress_bar` |
| 主题配方 | `theme::SkeletonRecipe` / `theme::SkeletonRecipeRule` / `theme::ResolvedSkeletonStyle` |

---

## 何时使用

当最终页面的视觉结构已知、内容正在异步拉取且希望减少版式抖动时使用 `Skeleton`。如果无法预知版式、内容已确认为空，或需要告知明确进度，应选用其他反馈组件：

| 场景 | 建议 |
| --- | --- |
| 卡片、列表项、详情正文、图片封面的异步加载占位 | **本组件**（`Skeleton`） |
| 局部短等待或没有固定版式可预占的忙碌态 | 改用 [`Spinner`](spinner.md) |
| 已知完成比例或需要展示长任务推进过程 | 改用 [`ProgressBar`](progress_bar.md) |
| 加载已完成，但结果集合为空需要引导用户操作 | 改用 [`EmptyState`](empty_state.md) |

---

## 快速开始

### 声明式写法（推荐）

默认创建单行文本占位；可直接传入变体与行数：

```cpp
#include <nandina/widget/skeleton.hpp>

// 三行文本段落占位（末行自动按配方比例收窄）
auto paragraph = ui.make<widget::Skeleton>(widget::SkeletonVariant::text, 3)
                     .width(widget::authoring::fill)
                     .configure([](widget::Skeleton& s) {
                         s.set_label("正在加载正文");
                     })
                     .build();
```

### 直接构造写法

```cpp
auto skeleton = widget::Skeleton::create();
skeleton->set_variant(widget::SkeletonVariant::text);
skeleton->set_lines(3);
skeleton->set_label("正在加载正文");
```

---

## 常见用法

### 组合卡片骨架（封面 + 标题 + 摘要）

将 `rectangle` 变体与多行 `text` 变体组合在 [`Card`](card.md) 与布局容器中，精准复刻真实卡片的几何高度，避免数据到达时整页跳动：

```cpp
auto card_skeleton =
    ui.make<widget::Card>()
        .width(320.0F)
        .child(
            ui.column(
                // 封面矩形占位（显式指定宽高）
                ui.make<widget::Skeleton>(widget::SkeletonVariant::rectangle)
                    .width(widget::authoring::fill)
                    .height(140.0F),
                // 标题占位（覆盖单行高度模拟标题行高）
                ui.make<widget::Skeleton>(widget::SkeletonVariant::text, 1)
                    .width(180.0F)
                    .configure([](widget::Skeleton& s) {
                        s.set_override(theme::SkeletonRecipeRule {
                            .metrics_height = theme::ThemeScalar::literal(18.0F),
                        });
                    }),
                // 正文三行占位
                ui.make<widget::Skeleton>(widget::SkeletonVariant::text, 3)
                    .width(widget::authoring::fill)
            ).gap(12.0F).width(widget::authoring::fill)
        );
```

### 头像圆形占位

`SkeletonVariant::rectangle` 配合 `radius_full` 实例覆盖即可构造圆形头像占位，与真实 [`Avatar`](avatar.md) 保持相同尺寸：

```cpp
auto avatar_placeholder =
    ui.make<widget::Skeleton>(widget::SkeletonVariant::rectangle)
        .width(40.0F)
        .height(40.0F)
        .configure([](widget::Skeleton& s) {
            s.set_override(theme::SkeletonRecipeRule {
                .surface_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_full),
            });
        });
```

### 数据就绪后切换真实内容

`Skeleton` 本身不持有数据或响应式绑定，典型模式是由页面级状态信号驱动条件替换（加载中显示 `Skeleton`，加载完成后替换为真实内容或 [`EmptyState`](empty_state.md)）：

```cpp
auto& loading = ui.signal<bool>(true);

auto content = ui.when(
    loading,
    [](const widget::BuildContext& ctx) {
        return ctx.make<widget::Skeleton>(widget::SkeletonVariant::text, 4)
            .width(widget::authoring::fill)
            .configure([](widget::Skeleton& s) {
                s.set_label("正在加载文章详情");
            })
            .build();
    },
    [](const widget::BuildContext& ctx) {
        return ctx.make<widget::Label>("已加载的真实文章正文内容")
            .text_wrap(theme::TextWrap::wrap)
            .width(widget::authoring::fill)
            .build();
    }
);
```

---

## 外观、变体与状态

### 形状变体（`widget::SkeletonVariant`）

| 枚举值 | 默认 | 视觉与测量行为 |
| --- | --- | --- |
| `SkeletonVariant::text` | 是 | 纵向堆叠 `lines()` 条圆角占位条，行间以 `metrics.line_gap` 分隔。单行时占满 `100%` 宽度；多行时（`lines > 1`）前 `lines - 1` 行占满宽度，末行按 `metrics.last_line_ratio`（默认 `0.6F`）收窄 |
| `SkeletonVariant::rectangle` | 否 | 绘制单个铺满控件矩形的占位块，忽略 `lines()`；高度优先尊重显式 `.height(...)` / 紧约束，无界高度时回退为 `metrics.height`（默认 `12.0F`） |

### 视觉状态（`theme::SkeletonVisualState`）

当前仅包含 `SkeletonVisualState::normal` 一种状态（纯展示，无交互或禁用状态）。

---

## 结构与内部原语

`Skeleton` 是**无子槽位的纯展示叶子控件**，直接调用 `primitives::BoxPainter` 按 `style.surface` 绘制矩形或逐行条块。

测量规则（`on_measure`）：

- **宽度**：有界约束下铺满 `constraints.max_width`；无界约束下取配方 `metrics.preferred_width`（默认 `240.0F` 逻辑像素）；
- **高度**：
  - `text` 变体：`lines × metrics.height + (lines − 1) × metrics.line_gap`（默认 1 行为 `12.0F` px，3 行为 `52.0F` px）；
  - `rectangle` 变体：有界约束下取 `constraints.max_height`（显式 `.height(...)` 会转为紧约束并被直接尊重）；无界约束下回退为 `metrics.height`（默认 `12.0F` px）；
- 最终结果经 `constraints.constrain(...)` 钳制。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::Skeleton>(SkeletonVariant variant = SkeletonVariant::text, int lines = 1)` | 创建 `NodeBuilder<Skeleton>`，自动注入 `ui.theme()` 并配置变体与行数 |
| 静态工厂 | `Skeleton::create(theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Skeleton>`，默认 `text`、1 行 |
| 构造函数 | `explicit Skeleton(theme::NanTheme theme = theme::default_theme())` | 直接构造，默认 `text`、1 行并完成初始测量 |

### 构建器链式方法（`NodeBuilder<Skeleton>`）

> `Skeleton` 没有专属的 `NodeBuilder` 链式简写；`variant` 与 `lines` 可直接作为 `ui.make<widget::Skeleton>(variant, lines)` 的参数传入，而 `set_label(...)`、`set_override(...)` 与 `set_theme(...)` 需通过 `.configure([](widget::Skeleton& s) { ... })` 设置。
> 所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）与表现层方法（`.opacity(...)` 等）均适用，尤其是 `rectangle` 变体常配合 `.width(...)` / `.height(...)` 使用。

### 实例方法参考

#### 形状与占位配置

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_variant(SkeletonVariant variant)` | `void` | 切换 `text` 或 `rectangle` 形状，标记绘制与布局脏 |
| `variant() const` | `SkeletonVariant` | 查询当前形状变体（默认 `SkeletonVariant::text`） |
| `set_lines(int lines)` | `void` | 设置文本占位行数（默认 `1`）；小于 `1` 的值钳制为 `1`。`rectangle` 变体忽略此值，但切回 `text` 时会保留已设行数 |
| `lines() const` | `int` | 查询当前行数（恒 `>= 1`） |
| `line_width_ratios() const` | `std::vector<float>` | 返回 `text` 变体下各行的相对宽度比例（单行为 `{1.0F}`；多行末行按夹取到 `[0, 1]` 的 `last_line_ratio` 收窄），便于布局校验与单元测试 |
| `set_label(std::string label)` | `void` | 设置无障碍语义名称（仅进入语义树，不绘制到画面），标记语义脏 |
| `label() const` | `std::string_view` | 查询当前无障碍标签 |

#### 主题与配方

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::SkeletonRecipeRule rule)` | `void` | 整体替换实例级类型化覆盖规则；全局主题或亮暗模式切换时保留并重新解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 以完整 `NanTheme` 快照覆盖控件主题；调用后不再跟随全局 `ThemeManager` 切换外观 |
| `visual_state() const` | `theme::SkeletonVisualState` | 查询当前视觉态（恒返回 `SkeletonVisualState::normal`） |
| `resolved_style() const` | `theme::ResolvedSkeletonStyle` | 解析并返回当前主题叠加实例覆盖后的具体样式 |

### 辅助类型与枚举

```cpp
enum class SkeletonVariant : std::uint8_t {
    text,       // 多行文本条占位（默认）
    rectangle,  // 整块矩形占位
};
```

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 纯展示控件，不可聚焦，不参与焦点链 |
| 键盘 / 指针 / 滚轮 | 不消费任何输入事件 |
| 动效与减弱动效 | 当前实现为静态弱化占位块，不驱动逐帧动画，不占用空闲帧唤醒 |

---

## 无障碍语义

以 `Skeleton::semantics_properties()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::progress_bar`（复用进度指示角色表达“内容未就绪”，不引入额外角色） |
| `label` | 当前 `label()`（建议为整组骨架区域的关键块或容器提供清晰标签，如 `"正在加载列表"`） |
| `value` | 空（表示不确定进度） |
| `hint` | 空 |
| `state` | 全默认（不可聚焦、无禁用态） |
| `actions` | `Action::none` |

---

## 主题、配方与实例级定制

默认配方由 `default_skeleton_recipe()` 定义，使用组件专属度量结构体 `theme::SkeletonMetrics`，解析顺序遵循[组件公共契约](../engineering/component_contract.md)（`base` → `DesignSystem.components.skeleton.rules` → 实例 `override_`）：

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `surface.fill` | `ColorToken::muted` | 占位块弱化填充色（`text` 行与 `rectangle` 块共用） |
| `surface.border` / `surface.border_width` | `transparent(muted)` / `0.0F` | 占位块描边色与线宽（逻辑 px） |
| `surface.radius` | `ScalarToken::radius_md`（`8.0F`） | 占位块**圆角半径**（逻辑 px） |
| `metrics.height` | `literal(12.0F)` | `text` 变体单行条高，以及 `rectangle` 变体无界高度时的回退高度（逻辑 px） |
| `metrics.line_gap` | `literal(8.0F)` | `text` 变体相邻占位行间距（逻辑 px） |
| `metrics.last_line_ratio` | `literal(0.6F)` | `text` 变体多行时末行宽度占比（比例值 `[0, 1]`，绘制时钳制） |
| `metrics.preferred_width` | `literal(240.0F)` | 无界宽度约束下的首选宽度（逻辑 px） |

### 实例级配方覆盖示例

```cpp
skeleton->set_override(theme::SkeletonRecipeRule {
    .surface_fill = theme::ThemeColor::token(theme::ColorToken::secondary),
    .surface_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_sm),
    .metrics_height = theme::ThemeScalar::literal(16.0F),
    .metrics_line_gap = theme::ThemeScalar::literal(10.0F),
    .metrics_last_line_ratio = theme::ThemeScalar::literal(0.5F),
});
```

---

## 最佳实践与常见陷阱

- **为 `rectangle` 变体显式设置高度**：在 `Column` 等纵向无界约束容器里，`SkeletonVariant::rectangle` 若未调用 `.height(...)`，会回退到 `metrics.height`（仅 `12.0F` px），看起来会像一条细线而非大图块。
- **避免给卡片里每个 `Skeleton` 都重复设无障碍 `label`**：一个骨架卡片通常包含 3–5 个 `Skeleton` 节点，若每个都设 `"正在加载"`，读屏器会连续播报多次；建议只在主骨架块设一次有意义的标签（或统一留空并由外层状态播报）。
- **单行 `text` 占位不会应用 `last_line_ratio`**：这是刻意设计，避免单个单行占位无故缩窄到 60%；如需更短的单行标题占位，请直接用 `.width(...)` 或百分比宽度控制。

---

## 相关组件

- [`Spinner`](spinner.md) —— 无需预占固定版式时的旋转忙碌指示器
- [`ProgressBar`](progress_bar.md) —— 确定性或水平往返不定长进度条
- [`EmptyState`](empty_state.md) —— 加载完成后结果为空时的空状态占位
- [`Card`](card.md) —— 组合骨架卡片外壳时的常用内容容器

---

## 已知边界

- 当前实现为静态弱化占位块，尚未内置 shimmer（微光扫过）或呼吸脉冲动画。
- 仅提供 `text` 与 `rectangle` 两种内置变体；圆形占位（如头像）需使用 `rectangle` 配合正方形尺寸及 `surface_radius = radius_full` 覆盖实现。
