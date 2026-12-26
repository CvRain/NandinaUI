# Label

`Label` 是用于展示静态或响应式只读文本的语义文本控件。它在共享文本原语 `primitives::Text` 之上接入主题排版尺度（`TypographyRole` / `TextSize` / `Leading`）与语义色令牌（`ColorToken`），支持单行/多行自动折行、省略截断、盒内两轴对齐、响应式文本绑定以及逐字段样式覆盖与分层清除。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/label_dark.png">
  <img alt="Label 组件外观预览" src="images/label_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/label.hpp>`（基类原语在 `<nandina/widget/primitives/text.hpp>`） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `widget::primitives::Text` → `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Label>(text = {})` / `ui.make<widget::Label>(source)` |
| 直接工厂 | `widget::Label::create(reactive::Graph& graph, std::string text = {}, theme::NanTheme theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::static_text` |
| 主题配方 | 无独立组件配方；字号、行高与字重/斜体由主题排版尺度 `theme::NanTypeScale` 驱动，文本颜色由 `theme::ColorToken` 驱动 |

---

## 何时使用

当界面需要展示标题、正文段落、表单字段说明、辅助提示或跟随状态变化的动态文案时，使用 `Label`。当文本承担状态胶囊、可移除标签、交互链接或可编辑输入等更高层语义时，应选用专用控件：

| 场景 | 建议 |
| --- | --- |
| 页面标题、正文段落、表单字段名、动态状态说明与多行文案 | **本组件**（`Label`） |
| 简短状态或分类胶囊徽章（如“已完成”“Beta”） | 改用 [`Badge`](badge.md) |
| 可关闭或可移除的筛选/属性标签 | 改用 [`Chip`](chip.md) |
| 触发点击动作的文本按钮或行内链接 | 改用 [`Button`](button.md)（配合 `ButtonTreatment::link`） |
| 允许用户选中、复制或编辑的单行/多行文本 | 改用 [`TextField`](text_field.md)（可设 `read_only`）或 [`TextArea`](text_area.md) |
| 带语义底色、图标或关闭按钮的内联反馈提示条 | 改用 [`Alert`](alert.md) |

---

## 快速开始

### 声明式写法（推荐）

通过 `BuildContext`（`ui`）构造会自动注入 `ui.graph()` 与 `ui.theme()`；传入 `Signal<std::string>` 或 `Computed<std::string>` 时还会自动建立作用域托管的文本绑定：

```cpp
#include <nandina/widget/label.hpp>

auto title = ui.make<widget::Label>("外观与排版")
                 .typography_role(theme::TypographyRole::heading)
                 .color_token(theme::ColorToken::foreground)
                 .build();

auto& status = ui.signal<std::string>("就绪");
auto status_label = ui.make<widget::Label>(status)
                        .typography_role(theme::TypographyRole::caption)
                        .color_token(theme::ColorToken::muted_foreground)
                        .build();
```

### 直接构造写法

脱离 `BuildContext` 时，通过 `Label::create(...)` 显式传入响应式图 `reactive::Graph&`：

```cpp
auto label = widget::Label::create(graph, "欢迎使用 NandinaUI");
label->set_typography_role(theme::TypographyRole::title);
label->set_color_token(theme::ColorToken::foreground);
```

---

## 常见用法

### 语义排版角色与颜色令牌

优先使用 `typography_role(...)` 表达文案在信息层级中的角色（而非硬编码像素字号），使字体大小与行高自动响应主题尺度与无障碍字体缩放（`NanTypeScale::text_scale`）：

```cpp
auto header = ui.column(
    ui.make<widget::Label>("项目概览")
        .typography_role(theme::TypographyRole::title)
        .color_token(theme::ColorToken::foreground),
    ui.make<widget::Label>("所有模块均已通过门禁验证，可随时打包发布。")
        .typography_role(theme::TypographyRole::body)
        .color_token(theme::ColorToken::muted_foreground)
        .text_wrap(text::TextWrap::wrap)
).gap(4.0F);
```

### 响应式文本绑定与解绑

`ui.make<Label>(source)`、`ui.bind(label, &Label::set_text, source)` 与 `.bind_text(source)`（在 `BuildContext` 内）均将绑定挂在页面作用域上；页面卸载或节点离树时自动停止更新，避免悬空写入：

```cpp
auto& items_count = ui.signal<int>(3);
auto& summary = ui.computed<std::string>([&items_count] {
    return "共 " + std::to_string(items_count.get()) + " 项待处理";
});

auto count_label = ui.make<widget::Label>()
                       .bind_text(summary)
                       .typography_role(theme::TypographyRole::label)
                       .build();

// 主动解除绑定并保留最后一次同步的值：
// count_label->unbind_text();
// 直接调用 set_text("手动覆盖") 也会先解除旧绑定。
```

### 有限宽度多行折行与行数上限

`TextWrap` 与 `TextOverflow` 是两个正交字段：单行（`no_wrap`）或有限行/有限高度多行（`wrap`）都可以独立选择末尾省略号（`ellipsis`）或裁剪（`clip`）：

```cpp
auto excerpt = ui.make<widget::Label>(
                   "这是一段较长的描述文本，在卡片宽度受限时会自动换行，超过两行后以省略号收尾。"
               )
                   .width(widget::authoring::fill)
                   .text_wrap(text::TextWrap::wrap)
                   .text_overflow(text::TextOverflow::ellipsis)
                   .max_lines(2)
                   .build();
```

### 盒内两轴对齐

当 `Label` 获得的布局盒子比文本自然尺寸更宽或更高（例如设置固定尺寸或 `.width(fill)`）时，可通过 `.text_align(...)` 与 `.text_vertical_align(...)` 控制文本块在盒内的位置：

```cpp
auto centered_banner = ui.make<widget::Label>("暂无新通知")
                           .width(widget::authoring::fill)
                           .height(72.0F)
                           .text_align(theme::TextAlign::center)
                           .text_vertical_align(text::TextVerticalAlign::center)
                           .color_token(theme::ColorToken::muted_foreground)
                           .build();
```

### 逐字段覆盖与一键清除回退

字体子字段（`family` / `weight` / `slant`）、颜色、字号与行高均可独立覆盖与清除，清除后立即回退到样式上下文或语义排版角色默认值：

```cpp
auto emphasis = ui.make<widget::Label>("重要提醒")
                    .typography_role(theme::TypographyRole::body)
                    .font_weight(700)
                    .configure([](widget::Label& lbl) {
                        lbl.set_color(foundation::NanColor::from_hex(0xD97706));
                    })
                    .build();

// 仅恢复字重为 body 角色默认（400），保留显式颜色：
emphasis->clear_font_weight();

// 或一次清除全部实例显式样式覆盖（颜色/字号/行高/字体三字段），保留 color_token 与排版角色：
emphasis->clear_style_overrides();
```

---

## 外观、变体与状态

`Label` 是纯展示控件，无交互状态枚举。其排版外观由**语义排版角色（`theme::TypographyRole`）**、**尺寸尺度（`theme::TextSize`）**、**行高尺度（`theme::Leading`）**、**颜色令牌（`theme::ColorToken`）**与**折行/溢出/对齐枚举**共同决定。

### 语义排版角色（`theme::TypographyRole`）

未显式指定角色时默认按 `TypographyRole::body` 解析。所有角色均通过当前主题的 `NanTypeScale` 解析（默认根基准 `16.0F` 逻辑 px）：

| 枚举值 | 默认尺寸步级 | 默认字号（16 px 根） | 默认行高步级（倍率） | 默认字重 |
| --- | --- | --- | --- | --- |
| `TypographyRole::display` | `TextSize::xl_4` | `36.0F` | `Leading::tight`（`1.25`） | `600` |
| `TypographyRole::heading` | `TextSize::xl_2` | `24.0F` | `Leading::snug`（`1.375`） | `600` |
| `TypographyRole::title` | `TextSize::xl` | `20.0F` | `Leading::snug`（`1.375`） | `600` |
| `TypographyRole::subtitle` | `TextSize::lg` | `18.0F` | `Leading::normal`（`1.5`） | `500` |
| `TypographyRole::body`（默认） | `TextSize::base` | `16.0F` | `Leading::normal`（`1.5`） | `400` |
| `TypographyRole::label` | `TextSize::sm` | `14.0F` | `Leading::tight`（`1.25`） | `500` |
| `TypographyRole::caption` | `TextSize::xs` | `12.0F` | `Leading::snug`（`1.375`） | `400` |

### 尺寸尺度（`theme::TextSize`）与行高尺度（`theme::Leading`）

- **`TextSize`（13 档）**：`xs`（0.75 / 12 px）、`sm`（0.875 / 14 px）、`base`（1.0 / 16 px）、`lg`（1.125 / 18 px）、`xl`（1.25 / 20 px）、`xl_2`（1.5 / 24 px）、`xl_3`（1.875 / 30 px）、`xl_4`（2.25 / 36 px）、`xl_5`（3.0 / 48 px）、`xl_6`（3.75 / 60 px）、`xl_7`（4.5 / 72 px）、`xl_8`（6.0 / 96 px）、`xl_9`（8.0 / 128 px）。解析公式为 `root_base * ratio * text_scale`（受可选 `max_text_px` 封顶）；显式 `set_font_size(px)` 为绝对逻辑像素，不乘 `text_scale`。
- **`Leading`（6 档）**：`none`（`1.0`）、`tight`（`1.25`）、`snug`（`1.375`）、`normal`（`1.5`）、`relaxed`（`1.625`）、`loose`（`2.0`）。

### 样式优先级规则

每个样式维度的解析优先级从高到低如下：

- **字号**：显式 `set_font_size(px)` > 继承 `StyleContext` 字号 > `set_text_size(...)` > `set_typography_role(...)` > `body` 默认（16 px）。
- **行高**：显式正值 `set_line_height(factor)` > `set_leading(...)` > `set_typography_role(...)` > 未设置 `text_size`/显式字号/上下文继承字号时的 `body` 默认（`1.5`） > 后端字体度量默认（`0.0F`）。
- **颜色**：显式 `set_color(...)` > 继承 `StyleContext` 文本色 > `set_color_token(...)`（默认 `ColorToken::surface_foreground`）。
- **字体三字段（`family` / `weight` / `slant`）**：三字段正交独立——各自按“显式单字段覆盖 > 继承 `StyleContext` 字体 > 排版角色默认字重/斜体（默认 `400` / `normal`）”解析。缺少对应真实字面时自动启用合成回退（500/600/700+ 分级合成加粗、约 12° 合成倾斜并同步 advance）。

### 换行、溢出与盒内对齐枚举

| 枚举 | 可选值与默认 | 说明 |
| --- | --- | --- |
| `text::TextWrap` | `no_wrap`（默认） / `wrap` | `no_wrap` 恒为单行并忽略 `max_lines`（遇硬换行 LF/CRLF 仅显示首行且 `overflowed()` 为真）；`wrap` 在有限 `max_width` 下自动折行 |
| `text::TextOverflow` | `ellipsis`（默认） / `clip` | 空间不足时末行加省略号或直接裁剪；`wrap + ellipsis` 在有限高度下取可完整放下的行数与 `max_lines` 较小值（至少保留一行，若连省略号也放不下则末行为空） |
| `theme::TextAlign` | `start`（默认） / `center` / `end` | 每行在指派盒子宽度内的水平位置；盒子比行窄时偏移归 `0` |
| `text::TextVerticalAlign` | `top`（默认） / `center` / `bottom` | 整个文本块按自然高度在指派盒子高度内的垂直位置；余量不足时偏移归 `0` |

---

## 结构与可视化部件

`Label` 是**无子槽位的叶子控件**，直接继承 `primitives::Text`。

### 可视化部件与表现层属性

| 路径 | 支持操作 | 说明 |
| --- | --- | --- |
| `widget::visual::label`（`visual_part(visual::label)` 返回自身） | `.color`、`.font_size` | 支持 `widget::property::write`、`NodeBuilder::set` / `.bind` / `.behavior` / `.spring`（`color` 仅支持 `behavior` 缓动，`font_size` 支持 `behavior` 与 `spring`） |
| 直接端点 `property(visual::color)` / `property(visual::font_size)` | `set(...)`、`set_behavior(...)`、`value()`、`target()` | 访问颜色与字号表现层端点 |
| 继承自 `NanNode2D` | `widget::visual::opacity`、`translate`、`scale` | 节点级透明度与仿射变换（放缩动效请优先使用 `visual::scale`） |

### 排版测量缓存

内部 `primitives::Text` 维护 8 槽位记忆化缓存（单节点 64 KiB 字节预算，超出预算的长文本仅保留最近 1 条），支持无折行宽度无关命中以及纯 LTR 折行文本的断行宽度区间命中；颜色与两轴对齐修改**仅标重绘**，不触发重新整形或重排。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式静态构造 | `ui.make<widget::Label>(std::string text = {})` | 注入 `ui.graph()` 与 `ui.theme()`，返回 `NodeBuilder<Label>` |
| 声明式响应式构造 | `ui.make<widget::Label>(Source& source)` | 要求 `source.get()` 可转为 `const std::string&`（如 `Signal<std::string>` / `Computed<std::string>`），初始赋值并通过 `ui.bind` 绑定 `Label::set_text` |
| 静态工厂 | `Label::create(reactive::Graph& graph, std::string text = {}, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Label>` |
| 构造函数 | `explicit Label(reactive::Graph& graph, std::string text = {}, theme::NanTheme theme = theme::default_theme())` | 直接构造并按当前主题与默认 `body` 角色解析样式 |

### 构建器链式方法（`NodeBuilder<Label>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、表现层方法（`.opacity(...)`、`.scale(...)`、`.set(...)`、`.bind(...)`、`.behavior(...)`）与 `.configure(...)` 均可用。
> 注意：`set_color(...)`、`set_style(...)`、`apply_derived_style(...)`、`clear_style_overrides()` 与所有 `clear_*()` 方法无独立构建器简写，请通过 `.configure([](widget::Label& lbl) { ... })` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.text(value)` | `std::string` | 调用 `set_text(value)`（会先解除已有文本绑定） |
| `.bind_text(source)` | 可读字符串源 | 在 `BuildContext` 内绑定到构建作用域（`bind_text(*scope, source)`），否则绑定到控件自有作用域 |
| `.unbind_text()` | 无 | 调用 `unbind_text()` |
| `.color_token(token)` | `theme::ColorToken` | 调用 `set_color_token(token)` |
| `.typography_role(role)` | `theme::TypographyRole` | 调用 `set_typography_role(role)` |
| `.text_size(size)` | `theme::TextSize` | 调用 `set_text_size(size)` |
| `.leading(leading)` | `theme::Leading` | 调用 `set_leading(leading)` |
| `.line_height(factor)` | `float` | 调用 `set_line_height(factor)` |
| `.font(request)` | `theme::FontRequest` | 调用 `set_font(request)` |
| `.font_family(family)` | `resource::ResourceKey` | 调用 `set_font_family(family)` |
| `.font_weight(weight)` | `int` | 调用 `set_font_weight(weight)` |
| `.font_slant(slant)` | `theme::FontSlant` | 调用 `set_font_slant(slant)` |
| `.font_size(size)` | `float` | 调用 `set_font_size(size)` |
| `.text_wrap(wrap)` | `text::TextWrap` | 调用 `set_wrap(wrap)` |
| `.text_overflow(overflow)` | `text::TextOverflow` | 调用 `set_overflow(overflow)` |
| `.max_lines(lines)` | `int` | 调用 `set_max_lines(lines)` |
| `.text_align(align)` | `theme::TextAlign` | 调用 `set_align(align)` |
| `.text_vertical_align(align)` | `text::TextVerticalAlign` | 调用 `set_vertical_align(align)` |

### 实例方法参考

#### 文本内容与响应式绑定

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_text(std::string text)` | `void` | 更新文本并先解除任何已存在的文本绑定（即使写入同值也会解除绑定，但不额外标脏）；文本变化时标布局与语义脏 |
| `text() const` | `std::string_view` | 读取当前完整原文 |
| `text_property()` / `text_property() const` | `reactive::Property<std::string>&` / `ReadProperty<std::string>` | 访问底层响应式属性 |
| `bind_text(Source& source)` | `void` | 立即同步并绑定到控件自有 `EffectScope`，替代旧源；`source` 须存活至解绑或控件销毁，离树时自动解绑 |
| `bind_text(reactive::ReactiveScope& scope, Source& source)` | `void` | 将绑定生命周期托管到外部作用域（如页面作用域），作用域清理即停止更新 |
| `unbind_text() noexcept` | `void` | 解除当前文本绑定，保留最后一次文本值 |
| `text_is_bound() const noexcept` | `bool` | 查询当前是否处于响应式绑定状态 |

#### 语义排版角色、尺度与颜色令牌（`Label` 专有）

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_color_token(theme::ColorToken token)` / `clear_color_token()` / `color_token() const noexcept` | `void` / `void` / `theme::ColorToken` | 设置、重置（回退 `surface_foreground`）或查询颜色令牌；`set_color_token` 会清除显式 `set_color()` 覆盖，跟随主题切换；仅标重绘 |
| `set_typography_role(theme::TypographyRole role)` / `clear_typography_role()` / `typography_role() const noexcept` | `void` / `void` / `std::optional<theme::TypographyRole>` | 设置、清除或查询语义排版角色；清除后按 `body` 默认解析 |
| `set_text_size(theme::TextSize size)` / `clear_text_size()` / `text_size() const noexcept` | `void` / `void` / `std::optional<theme::TextSize>` | 设置、清除或查询 Tailwind 风格尺寸步级；不覆盖已设置的显式 `set_font_size(px)` |
| `set_leading(theme::Leading leading)` / `clear_leading()` / `leading() const noexcept` | `void` / `void` / `std::optional<theme::Leading>` | 设置、清除或查询行高步级；`set_leading` 会清除显式 `set_line_height` 覆盖 |
| `set_line_height(float factor)` / `line_height() const noexcept` | `void` / `float` | 设置显式行高倍率（`0.0F` 等价清除显式覆盖）；非有限值或 `< 0` 抛 `std::invalid_argument` |

#### 字体、字号与实例显式覆盖（继承自 `primitives::Text`）

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_font_size(float size)` / `clear_font_size()` / `has_font_size_override() const noexcept` / `font_size() const` | `void` / `void` / `bool` / `float` | 显式绝对逻辑字号（不乘 `text_scale`），并重新评估默认行高；非有限值或 `<= 0` 抛 `std::invalid_argument` |
| `set_color(foundation::NanColor color)` / `clear_color()` / `has_color_override() const noexcept` / `color() const` | `void` / `void` / `bool` / `NanColor` | 实例显式颜色覆盖与清除（均仅标重绘，不触发重排） |
| `clear_line_height()` / `has_line_height_override() const noexcept` | `void` / `bool` | 清除或查询显式行高覆盖 |
| `set_font(theme::FontRequest)` / `clear_font()` / `has_font_override() const noexcept` / `font() const` | `void` / `void` / `bool` / `const FontRequest&` | 一次设置或清除全部三个字体子字段；字重超出 `[1, 1000]` 抛 `std::invalid_argument`，字体解析失败强异常回滚 |
| `set_font_family(...)` / `clear_font_family()` / `has_font_family_override() const noexcept` | `void` / `void` / `bool` | 单独覆盖、清除或查询字体族（清除后恢复上下文/默认继承） |
| `set_font_weight(int)` / `clear_font_weight()` / `has_font_weight_override() const noexcept` | `void` / `void` / `bool` | 单独覆盖、清除或查询字重（`[1, 1000]`，越界抛 `std::invalid_argument`） |
| `set_font_slant(theme::FontSlant)` / `clear_font_slant()` / `has_font_slant_override() const noexcept` | `void` / `void` / `bool` | 单独覆盖、清除或查询斜体风格 |
| `clear_style_overrides()` | `void` | 单次扫描清除全部实例显式样式覆盖（`color`、`font_size`、`line_height`、`font` 三字段），保留 `color_token`/`typography_role`/`text_size`/`leading` 及盒配置（`wrap`/`overflow`/`max_lines`/`align`/`vertical_align`） |
| `set_style(text::TextStyle)` / `style() const` | `void` / `const text::TextStyle&` | 整体设置样式快照并将全部字段标记为显式覆盖；非法字号/行高/字重抛 `std::invalid_argument` |
| `apply_derived_style(text::TextStyle)` / `clear_derived_style()` / `has_derived_style() const noexcept` | `void` / `void` / `bool` | 设置非显式派生基线（面向 `primitives::Text` 组合部件；`Label` 自身语义颜色/尺度基线仍优先覆盖） |

#### 换行、溢出与盒内对齐（继承自 `primitives::Text`）

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_wrap(text::TextWrap)` / `clear_wrap()` / `has_wrap_override() const noexcept` / `wrap() const` | `void` / `void` / `bool` / `TextWrap` | 设置、清除或查询换行模式（默认 `no_wrap`） |
| `set_overflow(text::TextOverflow)` / `clear_overflow()` / `has_overflow_override() const noexcept` / `overflow() const` | `void` / `void` / `bool` / `TextOverflow` | 设置、清除或查询溢出处理（默认 `ellipsis`） |
| `set_max_lines(int lines)` / `clear_max_lines()` / `has_max_lines_override() const noexcept` / `max_lines() const` | `void` / `void` / `bool` / `int` | 设置、清除或查询最大行数（负值夹取到 `0`，`0` 表示不限；`no_wrap` 下忽略） |
| `set_align(theme::TextAlign)` / `clear_align()` / `has_align_override() const noexcept` / `align() const` | `void` / `void` / `bool` / `TextAlign` | 水平对齐（默认 `start`）；等值不标脏，变更仅标重绘 |
| `set_vertical_align(text::TextVerticalAlign)` / `clear_vertical_align()` / `has_vertical_align_override() const noexcept` / `vertical_align() const` | `void` / `void` / `bool` / `TextVerticalAlign` | 垂直对齐（默认 `top`）；等值不标脏，变更仅标重绘 |

#### 测量输出与文本管线（继承自 `primitives::Text`）

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `measured_text_width() const` / `measured_text_height() const` | `float` | 当前布局结果的自然逻辑内容宽/高（非被指派盒尺寸） |
| `laid_out_font_size() const` | `float` | 最近一次排版实际使用的逻辑字号 |
| `layout_result() const` | `const text::TextLayoutResult&` | 完整行列表、字形运行与光标停靠点结果 |
| `line_count() const noexcept` / `overflowed() const noexcept` | `std::size_t` / `bool` | 当前已布局行数与是否发生溢出截断 |
| `set_text_pipeline(text::TextPipeline)` / `text_pipeline() const` | `void` / `text::TextPipeline` | 显式设置或查询文本布局与渲染管线（`backend == nullptr` 抛 `std::invalid_argument`） |
| `set_layout_backend(...)` / `layout_backend() const` / `set_layout_renderer(...)` / `layout_renderer() const` | 见签名 | 独立配置后端或渲染器（引用的 backend 须长于本实例） |
| `draw_at(DrawContext&, NanPoint)` / `draw_in(DrawContext&, NanRect)` | `void` | 底层绘制入口：`draw_in` 在 screen-space 目标矩形内施加两轴对齐，`draw_at` 按自然盒绘制且不施加对齐 |
| `metrics_cache_hits() const noexcept` / `metrics_cache_misses() const noexcept` | `long` | 排版记忆化缓存命中/未命中诊断计数 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 纯展示控件，`is_focusable()` 为 `false`，不参与焦点遍历 |
| 键盘与指针 | 不消费任何键鼠事件，也不支持文本划词选中（如需可复制文本请使用只读 [`TextField`](text_field.md) / [`TextArea`](text_area.md)） |

---

## 无障碍语义

继承自 `primitives::Text::semantics_properties()`：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::static_text` |
| `label` | 完整原始文本 `text()`（即使视觉上因宽度或 `max_lines` 被省略截断，语义仍暴露完整原文） |
| `value` | 空 |
| `hint` | 空 |
| `state` | `focusable = false`、`focused = false`、`disabled = false` |
| `actions` | `semantics::Action::none` |

---

## 主题、排版尺度与实例级定制

`Label` 不使用独立的 `*Recipe` 结构，而是直接消费当前生效主题的**调色板令牌**与 **`NanTypeScale` 排版尺度**：

| 维度 | 默认来源 | 响应主题切换 / 缩放 |
| --- | --- | --- |
| 颜色 | `ColorToken::surface_foreground` | 是（亮暗切换与主题切换自动重解析；调用 `set_color(...)` 锁定显式色值，调用 `set_color_token(...)` 或 `clear_color()` 恢复跟随） |
| 排版角色 | `TypographyRole::body`（`base` 16 px / `normal` 1.5× / `400`） | 是（跟随 `NanTypeScale::root_base`、`ratios`、`leading`、`roles`、`text_scale`、`max_text_px`） |
| 显式像素字号 | 未设置 | 否（`set_font_size(px)` 视为绝对逻辑像素，不受 `text_scale` 缩放；`clear_font_size()` 恢复跟随） |

```cpp
// 实例级配色与排版覆盖，必要时可一键回退到主题默认值：
auto note = ui.make<widget::Label>("按 Ctrl+S 保存当前文档")
                .typography_role(theme::TypographyRole::caption)
                .color_token(theme::ColorToken::muted_foreground)
                .configure([](widget::Label& lbl) {
                    lbl.set_font_slant(theme::FontSlant::italic);
                })
                .build();
```

---

## 最佳实践与常见陷阱

- **对齐需要“比文本更宽/更高的盒子”**：在收缩包裹的容器里（如默认 `Row` 中未指定宽度），`Label` 的盒宽等于自然文本宽，此时 `TextAlign::start/center/end` 视觉完全一致。要看到居中或右对齐效果，请先给 `Label` 分配明确宽度（如 `.width(widget::authoring::fill)` 或固定像素宽）。
- **页面内绑定优先使用 `BuildContext` 入口**：页面持有的 `Signal` / `Computed` 应通过 `ui.make<Label>(source)`、`ui.bind(...)` 或 `bind_text(scope, source)` 绑定，确保页面切换清理作用域后不再向残留节点写入；离树后再重新挂载不会自动恢复旧绑定。
- **不要对 `visual::font_size` 做逐帧动画**：字号变化每帧都会触发布局重排与 HarfBuzz 文本整形，开销显著高于几何变换；强调/放大动效请使用 `visual::scale`。
- **`set_text_size()` 不会附带 `body` 的 1.5× 行高**：只有未指定 `text_size`、显式字号和上下文继承字号的默认 `Label` 才自动套用 `body` 的 1.5× 行高；手动指定了 `set_text_size(...)` 或 `set_font_size(...)` 时，若需要特定行距请同时设置 `.leading(...)` 或 `.typography_role(...)`。
- **区分 `Label` 对齐与 [`Button`](button.md) 对齐**：`Label` 使用 `.text_align(...)` / `.text_vertical_align(...)`；复合控件内部标签（如 `Button`）应使用各自公开的配方接口（如 `.label_align(...)`）。

---

## 相关组件

- [`Badge`](badge.md) —— 轻量状态与分类胶囊徽章
- [`Chip`](chip.md) —— 带可选移除动作的胶囊标签
- [`TextField`](text_field.md) —— 单行文本输入与只读可复制字段
- [`TextArea`](text_area.md) —— 多行文本编辑与滚动区域
- [`Alert`](alert.md) —— 带语义底色、图标与关闭按钮的内联消息条

---

## 已知边界

- 不支持单节点内富文本混排（同一段文本内混用多种颜色、字号或行内链接）；此类场景请通过 `Row` / `Wrap` 组合多个 `Label` 与 [`Button`](button.md)（`ButtonTreatment::link`）。
- 盒内两轴对齐针对轴对齐屏幕空间矩形设计，未覆盖局部旋转或非均匀缩放下的斜交对齐。
- 纯展示控件不支持鼠标划词选中或复制文本。
