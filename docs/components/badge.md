# Badge

`Badge` 是不可交互的轻量状态与分类胶囊徽章，用于在标题旁、列表项尾或表格单元格内快速标示状态（如“已完成”“告警”“Beta”）或数量标签。它以正交的**语义色调（`BadgeTone`）**与**视觉画法（`BadgeTreatment`）**表达状态层级，并内置描边对比度自适应保护。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/badge_dark.png">
  <img alt="Badge 组件外观预览" src="images/badge_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/badge.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Badge>(text = {})` |
| 直接工厂 | `widget::Badge::create(std::string text = {}, theme::NanTheme theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::static_text` |
| 主题配方 | `theme::BadgeRecipe` / `theme::BadgeRecipeRule` / `theme::ResolvedBadgeStyle` |

---

## 何时使用

当需要以紧凑胶囊呈现**纯展示**的状态、分类或版本标记时使用 `Badge`。若需要关闭移除动作、开关切换或完整说明文本，应改用对应组件：

| 场景 | 建议 |
| --- | --- |
| 状态标示（运行中/成功/告警/失败）、版本标记、只读分类胶囊 | **本组件**（`Badge`） |
| 支持用户点击关闭或键盘删除的可移除筛选标签 | 改用 [`Chip`](chip.md) |
| 承载标题、详细说明文本及可选动作/关闭按钮的内联消息条 | 改用 [`Alert`](alert.md) |
| 普通段落或无胶囊底板的行内文字 | 改用 [`Label`](label.md) |
| 可点击切换开关状态的工具栏按钮 | 改用 [`Toggle`](toggle.md) |

---

## 快速开始

### 声明式写法（推荐）

```cpp
#include <nandina/widget/badge.hpp>

auto status = ui.make<widget::Badge>("已完成")
                  .tone(theme::BadgeTone::success)
                  .treatment(theme::BadgeTreatment::filled)
                  .build();
```

### 直接构造写法

```cpp
auto badge = widget::Badge::create("v1.0.0");
badge->set_tone(theme::BadgeTone::info);
badge->set_treatment(theme::BadgeTreatment::outlined);
```

---

## 常见用法

### 六档语义色调与实心/描边画法

同一界面中可用 `filled` 强调关键状态，用 `outlined` 作为低视觉噪声的辅助标记：

```cpp
auto status_row = ui.row(
    ui.make<widget::Badge>("草稿")
        .tone(theme::BadgeTone::neutral),
    ui.make<widget::Badge>("主线")
        .tone(theme::BadgeTone::primary),
    ui.make<widget::Badge>("已通过")
        .tone(theme::BadgeTone::success),
    ui.make<widget::Badge>("需复核")
        .tone(theme::BadgeTone::warning)
        .treatment(theme::BadgeTreatment::outlined),
    ui.make<widget::Badge>("构建失败")
        .tone(theme::BadgeTone::danger),
    ui.make<widget::Badge>("同步中")
        .tone(theme::BadgeTone::info)
        .treatment(theme::BadgeTreatment::outlined)
).gap(8.0F);
```

### 响应式状态文案与色调联动

`Badge` 无交互事件，但可以通过 `ui.bind(...)` 将状态信号绑定到 `set_text` 或 `set_tone`：

```cpp
auto& healthy = ui.signal<bool>(true);
auto& status_text = ui.computed<std::string>([&healthy] {
    return healthy.get() ? "服务正常" : "连接中断";
});
auto& status_tone = ui.computed<theme::BadgeTone>([&healthy] {
    return healthy.get() ? theme::BadgeTone::success : theme::BadgeTone::danger;
});

auto badge = ui.make<widget::Badge>(status_text.get())
                 .tone(status_tone.get())
                 .build();

ui.bind(badge, &widget::Badge::set_text, status_text);
ui.bind(badge, &widget::Badge::set_tone, status_tone);
```

### 紧凑方形标签覆盖

若需要将默认全圆角胶囊调整为圆角矩形小标，可通过 `set_override(...)` 仅覆盖圆角与水平内边距：

```cpp
auto tag = ui.make<widget::Badge>("C++26")
               .tone(theme::BadgeTone::neutral)
               .treatment(theme::BadgeTreatment::outlined)
               .configure([](widget::Badge& b) {
                   b.set_override(theme::BadgeRecipeRule {
                       .container_radius = theme::ThemeScalar::token(
                           theme::ScalarToken::radius_sm
                       ),
                       .metrics_padding_x = theme::ThemeScalar::literal(6.0F),
                   });
               })
               .build();
```

---

## 外观、变体与状态

`Badge` 是纯展示控件，无交互视觉状态枚举，外观由两个正交维度决定：

### 语义色调（`theme::BadgeTone`）与画法（`theme::BadgeTreatment`）

默认组合为 `BadgeTone::neutral` + `BadgeTreatment::filled`。

| `theme::BadgeTone` | `filled` 底色 / 文本令牌 | `outlined` 默认描边基色 |
| --- | --- | --- |
| `BadgeTone::neutral`（默认） | `secondary` / `secondary_foreground` | `border` |
| `BadgeTone::primary` | `primary` / `primary_foreground` | `primary` |
| `BadgeTone::danger` | `error` / `error_foreground` | `error` |
| `BadgeTone::success` | `success` / `success_foreground` | `success` |
| `BadgeTone::warning` | `warning` / `warning_foreground` | `warning` |
| `BadgeTone::info` | `info` / `info_foreground` | `info` |

- **`BadgeTreatment::filled`（默认）**：使用对应色调的强调底色与高对比前景色（非 `neutral` 时边框同步取强调色，默认线宽 `0.0F`）。
- **`BadgeTreatment::outlined`**：保留中性底色（`secondary`）与中性文本（`secondary_foreground`），以 `border_thin`（默认 `1.0F`）描边表达语义。对于非 `neutral` 色调，若未在主题规则中显式指定 `container_border`，解析器会自动校验描边色与容器底色以及页面 `surface` 的对比度；若低于 3∶1（`nan_contrast_aa_large_text`），会在 OKLCH 空间沿 `secondary_foreground` 方向插值明度（50%）同时保持色相不变。

---

## 结构与内部原语

`Badge` 是**无子槽位的叶子控件**：

- 外层胶囊由 `primitives::BoxPainter` 按 `style.container` 绘制；
- 内部以值成员持有离树 `primitives::Text`（`overflow = TextOverflow::clip`、`max_lines = 1`），绘制时在容器内水平与垂直居中；
- `on_measure()` 将宽度测为 `padding_x * 2 + text_width`，高度测为 `max(metrics.height, metrics.min_height, text_height)` 并受父约束收敛。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::Badge>(std::string text = {})` | 注入 `ui.theme()`，返回 `NodeBuilder<Badge>` |
| 静态工厂 | `Badge::create(std::string text = {}, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Badge>` |
| 构造函数 | `explicit Badge(std::string text = {}, theme::NanTheme theme = theme::default_theme())` | 直接构造，默认 `neutral + filled` |

### 构建器链式方法（`NodeBuilder<Badge>`）

> 所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、表现层方法（`.opacity(...)`、`.scale(...)`）与 `.configure(...)` 均适用。
> 注意：`set_override(...)`、`set_theme(...)` 与 `set_text_pipeline(...)` 无独立链式简写，请通过 `.configure([](widget::Badge& b) { ... })` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.text(value)` | `std::string` | 调用 `set_text(value)` |
| `.tone(tone)` | `theme::BadgeTone` | 调用 `set_tone(tone)` |
| `.treatment(treatment)` | `theme::BadgeTreatment` | 调用 `set_treatment(treatment)` |

### 实例方法参考

#### 内容与变体

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_text(std::string text)` / `text() const` | `void` / `std::string_view` | 设置或查询单行徽章文案，重新度量尺寸并标布局脏与无障碍语义脏 |
| `set_tone(theme::BadgeTone tone)` / `tone() const noexcept` | `void` / `theme::BadgeTone` | 设置或查询语义色调（默认 `neutral`）；仅颜色/描边变化时只标重绘，不触发重排 |
| `set_treatment(theme::BadgeTreatment treatment)` / `treatment() const noexcept` | `void` / `theme::BadgeTreatment` | 设置或查询视觉画法（默认 `filled`）；仅颜色/描边变化时只标重绘，度量或字号变化时标布局脏 |

#### 主题、覆盖与文本管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::BadgeRecipeRule rule)` | `void` | 整体替换实例级类型化覆盖规则，主题或亮暗切换时保留并重新解析；仅颜色/描边/圆角变化时只标重绘 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（调用后不再跟随全局 `ThemeManager` 切换，也不受离树回退影响） |
| `resolved_style() const` | `theme::ResolvedBadgeStyle` | 解析并返回当前变体叠加实例覆盖后的具体样式 |
| `set_text_pipeline(text::TextPipeline pipeline)` / `text_pipeline() const` | `void` / `text::TextPipeline` | 显式设置或查询内部文本管线 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 场景树默认文本管线与字体上下文注入钩子 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 纯展示控件，`is_focusable()` 为 `false`，不获取焦点 |
| 键盘与指针 | 不消费键鼠事件；如需可点击或可移除的标签请改用 [`Chip`](chip.md) 或 [`Button`](button.md) |

---

## 无障碍语义

以 `Badge::semantics_properties()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::static_text` |
| `label` | 当前徽章文本 `text()` |
| `value` / `hint` | 空 |
| `state` | `focusable = false`、`focused = false`、`disabled = false` |
| `actions` | `semantics::Action::none` |

> 无障碍建议：`BadgeTone` 与 `BadgeTreatment` 仅影响视觉外观，不会自动向读屏器播报色调名称。请务必用清晰文案表达状态含义（如“构建失败”而非仅放一个红色圆点或数字）。

---

## 主题、配方与实例级定制

配方类型：`theme::BadgeRecipe` / `theme::BadgeRecipeRule` / `theme::ResolvedBadgeStyle`。基准由 `default_badge_recipe()` 定义，默认 `DesignSystem` 追加两条 `outlined` 规则：为 `neutral + outlined` 设 `container_border = border`，为全部 `outlined` 设 `container_border_width = border_thin`。

规则解析顺序：`base` → 语义 `filled` 强调色映射 → 依次应用所有匹配 `tone`/`treatment`（`std::nullopt` 表示通配）的主题规则 → 未被主题规则覆写边框的语义 `outlined` 自动对比度描边 → 实例 `set_override(...)`。当控件离树或移除 `ThemeManager` 时，非显式 `set_theme()` 的实例恢复构造时传入的回退主题，同时保留当前 `tone` / `treatment` 与 `override_`。

| 配方字段 | 基础默认（`default_badge_recipe()`） | 说明 |
| --- | --- | --- |
| `container.fill` | `ColorToken::secondary` | 容器底色（非中性 `filled` 替换为对应语义色） |
| `container.border` / `border_width` | `transparent(secondary)` / `0.0F`（`outlined` 规则设为 `border_thin` = `1.0F`） | 描边色与线宽 |
| `container.radius` | `ScalarToken::radius_full`（`9999.0F`） | 全圆角胶囊 |
| `label.color` | `ColorToken::secondary_foreground`（非中性 `filled` 替换为对应 `*_foreground`） | 单行文本颜色 |
| `label.font_size` / `role` | `ScalarToken::typography_role_label`（默认 14 px） / `TypographyRole::label` | 排版尺度与角色 |
| `metrics.height` | `22.0F` | 默认高度（逻辑 px） |
| `metrics.min_height` | `20.0F` | 最小高度（可经 `BadgeRecipeRule::metrics_min_height` 覆盖） |
| `metrics.padding_x` | `ScalarToken::spacing_sm`（默认 `8.0F`） | 左右内容内边距 |

### 实例级配方覆盖示例

```cpp
badge->set_override(theme::BadgeRecipeRule {
    .container_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_sm),
    .metrics_height = theme::ThemeScalar::literal(24.0F),
    .metrics_padding_x = theme::ThemeScalar::literal(10.0F),
});
```

---

## 最佳实践与常见陷阱

- **不要仅靠颜色区分状态**：色觉障碍用户与读屏器无法感知 `BadgeTone`；请让文案自身清楚表达状态（如“警告”“已过期”）。
- **保持文案简短**：`Badge` 内部文本固定为单行裁剪（`max_lines = 1`、`TextOverflow::clip`），长句子在窄容器中会被直接裁断且不显示省略号；多字说明请使用 [`Label`](label.md) 或 [`Alert`](alert.md)。
- **不要把 `Badge` 当按钮或筛选开关**：`Badge` 不可聚焦也不接收点击；可移除标签请用 [`Chip`](chip.md)，可切换筛选请用 [`Toggle`](toggle.md)。
- **`set_override()` 替换整条覆盖规则**：需要同时微调多个字段时，请把它们放入同一个 `BadgeRecipeRule` 中一次性传入。

---

## 相关组件

- [`Chip`](chip.md) —— 支持移除交互与键盘聚焦的胶囊标签
- [`Alert`](alert.md) —— 含标题、描述与可选关闭动作的内联反馈条
- [`Label`](label.md) —— 通用单行/多行语义文本控件
- [`Avatar`](avatar.md) —— 圆形首字母头像占位

---

## 已知边界

- 仅支持单行文本（`TextOverflow::clip`、`max_lines = 1`），不支持多行折行或省略号截断。
- `Badge` 配方规则目前通过 C++ `DesignSystem` 配置，`styles.toml` 暂无 `[[styles.badge]]` 声明入口。
