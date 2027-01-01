# 主题、设计系统与样式覆盖

NandinaUI 将视觉风格抽象为一套分层、外观感知且不可变快照驱动的设计系统。应用开发者既可以直接切换内置主题族与亮暗外观，也可以通过 `styles.toml`、主题方案派生、组件配方规则、单实例覆盖与 `visual::*` 表现层动效，在不同粒度上精确控制界面外观。

本文面向使用 NandinaUI 1.0 的 C++26 应用开发者，系统说明设计系统的四层架构、色彩与排版体系、主题目录管理、只读观察通道、对比度校验策略以及四级样式定制优先级。

> 如果你是第一次接触主题与字体接入，可以先阅读 [入门指南：主题、字体与资源入门](../getting_started/8_theme_and_resources.md)；多页面壳层中的主题控制栏组织方式可参阅 [路由、页面与状态共享](routing_and_pages.md)。

---

## 1. 四层设计系统架构

NandinaUI 的主题与组件样式遵循严格的单向分层流：

```text
第 1 层：Primitive Tokens（基础令牌与参考色阶）
    NanTokens（spacing / radius / border / opacity / typography / motion）
    NanReferencePalette（7 组 × 11 档参考色阶，仅作作者输入）
                        │
                        ▼
第 2 层：Semantic Palette（语义色板）
    NanColorScheme（34 个语义 ColorToken：background / card / primary / …）
    —— 组件唯一允许消费的颜色层
                        │
                        ▼
第 3 层：Component Recipes（共享视觉片段与组件配方）
    BoxStyle / TypeStyle / FocusRingStyle / TrackStyle / ThumbStyle / ShadowStyle …
    ComponentRecipes（各控件的 base 默认配方 + 选择器 rules 规则表）
    ThemeSchemeContent（单外观不可变快照）→ DesignSystem（双外观解析适配快照）
                        │
                        ▼
第 4 层：Resolved Styles（按状态与外观解析的具体视觉值）
    ResolvedBoxStyle / ResolvedTypeStyle / ResolvedFocusRing / ResolvedControlMetrics …
    —— 交由渲染层非节点绘制器直接绘制
```

### 各层核心类型与职责

| 层级 | 核心类型 | 所在头文件 | 职责说明 |
| --- | --- | --- | --- |
| 第 1 层 | `NanTokens`、`NanReferencePalette`、`NanColorScale` | `<nandina/theme/tokens.hpp>`、`<nandina/theme/theme.hpp>` | 声明间距、圆角、边框、不透明度、排版尺度、动效时长及品牌色阶；参考色阶不直接暴露给控件 |
| 第 2 层 | `NanColorScheme`、`SemanticColorSpec`、`ColorToken` | `<nandina/theme/theme.hpp>`、`<nandina/theme/nan_style.hpp>` | 把外观与角色语义固定为 34 个规范颜色槽位，保证明暗切换与无障碍对比度的一致性 |
| 第 3 层 | `ThemeSchemeContent`、`DesignSystem`、`ComponentRecipes`、`ThemeColor`、`ThemeScalar` | `<nandina/theme/theme_scheme.hpp>`、`<nandina/theme/design_system.hpp>` | 以 token/字面量/浅层颜色变换组合组件配方，并通过 `std::shared_ptr<const DesignSystem>` 零拷贝共享给挂载控件 |
| 第 4 层 | `ResolvedBoxStyle`、`ResolvedTypeStyle`、`ResolvedFocusRing` 等 | `<nandina/theme/design_system.hpp>` | 结合当前 `ColorAppearance`、组件变体（如 `tone` / `treatment` / `size`）和交互态（如 `hovered` / `focused` / `disabled`）求值 |

### 默认基础令牌（`NanTokens`）

| 令牌分组 | 字段与默认值 | 对应 `ScalarToken` |
| --- | --- | --- |
| `NanSpacingTokens` | `xs = 4`、`sm = 8`、`md = 12`、`lg = 16`、`xl = 24`（逻辑 px） | `spacing_xs` … `spacing_xl` |
| `NanRadiusTokens` | `sm = 6`、`md = 8`、`lg = 10`、`full = 9999`（逻辑 px） | `radius_sm` … `radius_full` |
| `NanBorderTokens` | `thin = 1`、`medium = 2`、`focus_ring = 2`（逻辑 px） | `border_thin`、`border_medium`、`border_focus_ring` |
| `NanOpacityTokens` | `disabled = 0.45`、`hover_overlay = 0.10`、`pressed_overlay = 0.16` | `opacity_disabled`、`opacity_hover_overlay`、`opacity_pressed_overlay` |
| `NanTypographyTokens` | `NanTypeScale scale`（13 档字号比例、6 档行高、7 档语义角色） | `typography_role_display` … `typography_role_caption` |
| `NanMotionTokens` | `short_duration = 0.12`、`medium_duration = 0.20`、`long_duration = 0.32`（秒） | `motion_short_duration`、`motion_medium_duration`、`motion_long_duration` |

### 参考色阶与语义色板的两种作者路径

主题作者有两种方式构建 `NanColorScheme`（或整份 `ThemeSchemeContent`）：

1. **参考色阶派生路径**：适合「一组品牌色阶同时派生亮/暗两套外观」。构造 7 组 11 档（`ColorShade::shade_50` 至 `shade_950`）的 `NanReferencePalette`（可用 `theme::nan_color_scale(NanHexScale{...})` 快速编写），再经 `make_color_scheme(reference, appearance, policy)` 或 `ThemeSchemeContent::from_reference(...)` 生成语义色板。可通过 `PaletteVariantPolicy` 控制亮暗主色档位与前景翻转（如 `PaletteVariantPolicy::material_dark_tone()`）。
2. **直接语义声明路径**：适合为亮、暗外观分别精调非对称表面层次。完整填写 `SemanticColorSpec` 的全部 34 个语义字段（无默认构造，编译期防止漏填），经 `NanColorScheme(spec)` 或 `ThemeSchemeContent::from_semantic_colors(spec)` 构造。

在配方声明中，`ThemeColor` 除 `ThemeColor::token(ColorToken)` 和 `ThemeColor::literal(NanColor)` 外，还支持当前按钮 tone 引用（`ThemeColor::accent()`、`ThemeColor::on_accent()`）和浅层非嵌套变换：

- `ThemeColor::with_alpha(source, factor)`：调整透明度；
- `ThemeColor::transparent(source)`：完全透明（保留色相供渐变/插值）；
- `ThemeColor::mix(lhs, rhs, factor)`：在 OKLCH 空间内混合两种颜色。

---

## 2. 颜色体系

### 2.1 OKLCH 色彩模型与 `NanColor`

`nandina::foundation::NanColor`（`<nandina/foundation/nandina_color.hpp>`）内部统一以感知均匀的 **OKLCH** 空间存储颜色：

- `light`：感知明度，归一化至 `[0.0, 1.0]`；
- `chroma`：彩度，`>= 0.0`（0 表示无彩色中性灰）；
- `hue`：色相角，归一化至 `[0.0, 360.0)` 度；
- `alpha`：不透明度，归一化至 `[0.0, 1.0]`。

常用构造与运算接口：

```cpp
#include <nandina/foundation/nandina_color.hpp>
#include <nandina/theme/theme.hpp>

using namespace nandina;

// 常用构造入口
auto brand   = foundation::NanColor::from_oklch(0.62F, 0.18F, 255.0F);
auto hex_col = foundation::NanColor::from_hex(0x0067C0, 0.90F);
auto rgb_col = foundation::NanColor::from_rgb(0.15F, 0.45F, 0.85F);
auto shorthand = theme::nan_color(0.75F, 0.12F, 70.0F, 1.0F);

// 感知一致的派生与混合
auto hover_bg = brand.lighten(0.06F);
auto pressed  = brand.darken(0.08F);
auto soft_bg  = brand.with_alpha(0.16F);
auto blended  = brand.mix(hex_col, 0.35F);

// 读取分量与导出 sRGB
auto oklch = brand.oklch();
auto srgb  = brand.to<foundation::NanRgb>();
```

### 2.2 语义 `ColorToken` 分组速查

全部 34 个规范语义角色定义于 `nandina::theme::ColorToken`（`<nandina/theme/nan_style.hpp>`），遵循底色 `x` 配前景色 `x_foreground` 的对称命名：

| 分组 | 语义角色（`ColorToken`） | 典型用途 |
| --- | --- | --- |
| **画布与容器表面** | `background` / `foreground` | 窗口根背景与默认正文前景 |
| | `surface` / `surface_foreground` | 侧栏、工具条等基础平面容器与前景 |
| | `surface_variant` / `surface_variant_foreground` | 次级表面、分组底板与次级文本 |
| | `card` / `card_foreground` | [Card](../components/card.md) 等内容卡片背景与前景 |
| | `popover` / `popover_foreground` | [Popover](../components/popover.md)、[Dialog](../components/dialog.md)、下拉菜单等浮层表面 |
| **品牌与操作** | `primary` / `primary_foreground` | 品牌主强调色（主按钮、激活态指示）及反色前景 |
| | `secondary` / `secondary_foreground` | 中性次操作底色（次按钮、胶囊贴片）及前景 |
| | `tertiary` / `tertiary_foreground` | 品牌辅助强调色及前景 |
| **中性与交互态** | `muted` / `muted_foreground` | 静默底色（表头、滑轨、骨架屏）与弱化辅助说明文字 |
| | `accent` / `accent_foreground` | **悬停 / 选中 / 下拉高亮底色**及前景（注意：品牌强调色是 `primary`，不是 `accent`） |
| | `selection` | 文本与列表选区半透明高亮 |
| **语义反馈** | `destructive` / `destructive_foreground` | 危险/删除类破坏性操作按钮与警示前景 |
| | `success` / `success_foreground` | 成功状态提示与徽章 |
| | `warning` / `warning_foreground` | 警告状态提示与徽章 |
| | `error` / `error_foreground` | 校验错误、表单异常提示 |
| | `info` / `info_foreground` | 信息提示与中性通知 |
| **边框与焦点** | `border` | 通用容器边框与分割线（[Divider](../components/divider.md)） |
| | `input` | 输入类控件边框（[TextField](../components/text_field.md)、[Select](../components/select.md) 等） |
| | `ring` | 键盘焦点环（Focus Ring） |

> **语义色与参考色阶读取**：程序内读取或批量覆盖某个 `NanColorScheme` 的语义色时，可使用 `theme::semantic_color(palette, role)`、`theme::set_semantic_color(palette, role, color)` 与原子化的 `theme::apply_semantic_colors(palette, overrides)`（先校验所有分量有限后再写入，非法 `NaN`/`Inf` 返回 `ThemeColorErrorKind::non_finite_color` 且不污染原色板）。访问参考色阶某档位可使用 `theme::reference_color(ref_palette, ReferenceColorFamily::primary, ColorShade::shade_500)`。

### 2.3 作者显式色与 CSS Color 4 148 命名色

当主题作者或业务场景需要固定色值时，除 OKLCH 与十六进制外，框架在 `<nandina/foundation/named_color.hpp>` 内置了 **CSS Color 4 规范的全部 148 个不透明命名颜色**（从 `aliceblue` 到 `yellowgreen`，含 `rebeccapurple` 及 `aqua`/`cyan`、`gray`/`grey` 等标准别名）。

定位与边界：

- 命名颜色是**显式色字面量入口**，不是新的语义 token；组件默认配方仍然只消费 `ColorToken`。
- `transparent` 与 `currentColor` 不属于固定不透明色值，不在命名色表中。
- `NanNamedColor` 枚举值按字母序声明，其整数序号不承诺跨版本持久化稳定；持久化时应使用 `nan_named_color_name()` 返回的小写规范字符串。

**在 C++ 中使用**：

```cpp
#include <nandina/foundation/named_color.hpp>
#include <nandina/theme/theme_scheme.hpp>

using namespace nandina;

// 1. 编译期类型化枚举入口
auto coral = foundation::nan_named_color(foundation::NanNamedColor::coral);

// 2. 运行时字符串入口（ASCII 大小写不敏感；拒绝空白、非 ASCII、#hex 与 rgb()）
if (auto purple = foundation::nan_named_color("RebeccaPurple")) {
    // 赋给既有语义角色
    auto scheme_palette = theme::default_light_palette();
    (void)theme::set_semantic_color(scheme_palette, theme::ColorToken::tertiary, *purple);
}

// 3. 获取小写规范名（用于日志或序列化）
auto name = foundation::nan_named_color_name(foundation::NanNamedColor::cornflowerblue);
// -> "cornflowerblue"
```

**在 `styles.toml` 中使用**：

命名色字符串可直接写在 `[themes.<name>.palette]` 与 `[[styles.*]]` 规则中，与 OKLCH 数组 `[L, C, H(, A)]` 和 `$palettes.*` / `$palette.*` 引用并存：

```toml
[themes.studio.palette]
primary = "rebeccapurple"
primary_foreground = "snow"
accent = [0.92, 0.03, 290.0]

[[styles.button]]
tone = "danger"
treatment = "outlined"
border_color = "crimson"
foreground = "$palette.destructive"
```

---

## 3. 排版尺度体系与无障碍文字缩放

NandinaUI 所有字号均采用**逻辑像素（DIP）**：平台缩放因子负责将逻辑像素映射为物理像素。框架**不提供 `pt` 换算糖**，也不暴露物理像素字号，避免跨平台 DPI 歧义。头文件位于 `<nandina/theme/typography_scale.hpp>`。

### 3.1 13 档 `TextSize` 尺度

以主题可配的 `root_base`（默认 `16.0F` 逻辑 px）乘以各档比例构成：

| C++ 枚举（`TextSize`） | 规范名 / TOML 名 | 默认比例 | 默认逻辑字号（`root_base = 16`） |
| --- | --- | --- | --- |
| `TextSize::xs` | `"xs"` | `0.75` | `12 px` |
| `TextSize::sm` | `"sm"` | `0.875` | `14 px` |
| `TextSize::base` | `"base"` | `1.0` | `16 px` |
| `TextSize::lg` | `"lg"` | `1.125` | `18 px` |
| `TextSize::xl` | `"xl"` | `1.25` | `20 px` |
| `TextSize::xl_2` | `"2xl"` | `1.5` | `24 px` |
| `TextSize::xl_3` | `"3xl"` | `1.875` | `30 px` |
| `TextSize::xl_4` | `"4xl"` | `2.25` | `36 px` |
| `TextSize::xl_5` | `"5xl"` | `3.0` | `48 px` |
| `TextSize::xl_6` | `"6xl"` | `3.75` | `60 px` |
| `TextSize::xl_7` | `"7xl"` | `4.5` | `72 px` |
| `TextSize::xl_8` | `"8xl"` | `6.0` | `96 px` |
| `TextSize::xl_9` | `"9xl"` | `8.0` | `128 px` |

### 3.2 6 档 `Leading` 行高乘数

| C++ 枚举（`Leading`） | 规范名 / TOML 名 | 默认行高乘数 | 适用场景 |
| --- | --- | --- | --- |
| `Leading::none` | `"none"` | `1.0` | 单行大数字、紧凑图标标尺 |
| `Leading::tight` | `"tight"` | `1.25` | 大标题、紧凑标签与按钮文本 |
| `Leading::snug` | `"snug"` | `1.375` | 章节标题、副说明与辅助注释 |
| `Leading::normal` | `"normal"` | `1.5` | **CJK 友好的正文默认行高** |
| `Leading::relaxed` | `"relaxed"` | `1.625` | 长文档阅读段落 |
| `Leading::loose` | `"loose"` | `2.0` | 极宽松排版与展示文案 |

### 3.3 7 档语义 `TypographyRole`

应用界面应优先声明文本的语义角色，而非硬编码具体字号。角色只决定排版度量（字号、行高、字重、斜体），颜色仍由 `ColorToken` 独立控制：

| 语义角色（`TypographyRole`） | TOML 角色名 | 默认 `TextSize` | 默认 `Leading` | 默认字重（`font_weight`） | 默认斜体（`slant`） |
| --- | --- | --- | --- | --- | --- |
| `TypographyRole::display` | `"display"` | `xl_4`（36 px） | `tight`（1.25） | `600` | `FontSlant::normal` |
| `TypographyRole::heading` | `"heading"` | `xl_2`（24 px） | `snug`（1.375） | `600` | `FontSlant::normal` |
| `TypographyRole::title` | `"title"` | `xl`（20 px） | `snug`（1.375） | `600` | `FontSlant::normal` |
| `TypographyRole::subtitle` | `"subtitle"` | `lg`（18 px） | `normal`（1.5） | `500` | `FontSlant::normal` |
| `TypographyRole::body` | `"body"` | `base`（16 px） | `normal`（1.5） | `400` | `FontSlant::normal` |
| `TypographyRole::label` | `"label"` | `sm`（14 px） | `tight`（1.25） | `500` | `FontSlant::normal` |
| `TypographyRole::caption` | `"caption"` | `xs`（12 px） | `snug`（1.375） | `400` | `FontSlant::normal` |

在 [Label](../components/label.md) 上声明排版角色与显式覆盖：

```cpp
// 推荐：语义角色 + 语义颜色（自动响应主题切换与用户文字缩放）
auto title = ui.make<widget::Label>("项目概览")
    .typography_role(theme::TypographyRole::heading)
    .color_token(theme::ColorToken::foreground);

// 按需微调单字段：显式设置 text_size / leading 仅覆盖对应项
auto dense_body = ui.make<widget::Label>("紧凑正文内容")
    .typography_role(theme::TypographyRole::body)
    .leading(theme::Leading::snug);

// 显式像素字号：绝对固定，不参与用户文字缩放（仅用于等宽标尺等特殊场景）
auto fixed_badge = ui.make<widget::Label>("v1.0")
    .font_size(12.0F);
```

当需要撤销 `Label` 实例级覆盖、恢复主题继承时，可调用 `clear_typography_role()`、`clear_text_size()`、`clear_leading()`、`clear_color_token()`，或传入 `set_line_height(0.0F)` 清除数值行高覆盖。

### 3.4 `NanTypeScale` 与用户文字缩放

`NanTypeScale` 同时承载主题级排版表和用户级缩放参数：

```cpp
// text_size_px(scale, size) 的求值规则：
float px = root_base * ratios[size] * text_scale;
if (max_text_px > 0.0F) {
    px = std::min(px, max_text_px);
}
```

运行时控制文字缩放有两处入口：

| 入口 | 行为与适用场景 |
| --- | --- |
| `ThemeManager::set_text_scaling(float text_scale, float max_text_px = 0.0F)` | 直接重建有效 `DesignSystem` 快照并发布一次 revision；该设置**跨主题方案与亮暗切换持久保留**。`max_text_px <= 0` 关闭上限；非正或非有限因子自动回退为 `1.0F` |
| `NanApplication::set_text_scale_override(std::optional<float> scale, float max_text_px = 0.0F)` | 应用级覆盖入口（优先级：**显式覆盖 > OS 系统文字缩放 > 1.0**）。传入 `std::nullopt` 恢复跟随操作系统无障碍缩放设置 |

> **重要边界**：所有经由 `TextSize`、`TypographyRole` 或组件配方 `ScalarToken::typography_role_*` 解析的文字，都会随 `text_scale` 等比缩放并受 `max_text_px` 封顶；而直接调用 `.font_size(px)` / `set_font_size(px)` 的显式逻辑像素值**永远保持固定**，不受 `text_scale` 与 `max_text_px` 影响。

---

## 4. 主题目录、方案与选择模型

`ThemeManager`（`<nandina/theme/theme_manager.hpp>`）与 `ThemeSchemeCatalog`（`<nandina/theme/theme_scheme.hpp>`）管理所有主题族、主题方案和当前选择状态。

### 4.1 稳定标识：`ThemeSchemeId` 与 `ThemeFamilyId`

方案与家族不再用裸字符串做模糊匹配，而是通过强类型、带语法校验的 ID 标识：

- 格式：`namespace:name`，总长度不超过 `255` 字节；
- `namespace`：以 `.` 分段，每段匹配 `[a-z][a-z0-9-]*`（如 `nandina`、`com.acme`）；
- `name`：以 `/` 分段，每段匹配 `[a-z][a-z0-9-_]*`（如 `default/light`、`brand/paper_dark`）；
- 默认构造的 `ThemeSchemeId{}` / `ThemeFamilyId{}` 是无效哨兵（`valid() == false`），绝不会隐式代表默认主题；
- 通过 `ThemeSchemeId::parse(text)` / `ThemeFamilyId::parse(text)` 构造，失败返回 `ThemeSchemeIdError`（可用 `describe(error)` 获取诊断信息）。

### 4.2 4 套内置主题族与自动注册

`NanApplication` 构造时默认开启 `NanApplicationConfig::register_builtin_themes = true`，会自动把全部 4 套亮暗成对内置主题族注册进 `app.theme_manager()` 并默认选中 `nandina:default`（跟随系统外观）；若你独立构造裸 `ThemeManager`（例如单元测试或工具程序），也可按需调用幂等的 `theme::register_default_theme_families(manager)`（`<nandina/theme/builtin_themes.hpp>`）。

内置主题族提供强类型枚举 `theme::BuiltInFamily`（`default_theme` / `butter` / `fluent` / `material`）及 `theme::builtin_family_id(BuiltInFamily)`：

| 枚举（`BuiltInFamily`） | 主题族 ID | 亮色方案 ID | 暗色方案 ID | 视觉特点 |
| --- | --- | --- | --- | --- |
| `default_theme` | `nandina:default` | `nandina:default/light` | `nandina:default/dark` | 默认内置；三阶清晰中性/冷灰层次、高可读性基线 |
| `butter` | `nandina:butter` | `nandina:butter/light` | `nandina:butter/dark` | 2D 扁平暖纸画布 + 焦糖琥珀主色（亮色）/ 暖炭黑 + 黄油金（暗色），零柔阴影、利落 1 px 描边 |
| `fluent` | `nandina:fluent` | `nandina:fluent/light` | `nandina:fluent/dark` | Fluent 2 风格：冷灰中性表面 + 蓝色品牌强调、紧凑圆角（`4 / 8 / 12 px`） |
| `material` | `nandina:material` | `nandina:material/light` | `nandina:material/dark` | Material 3 风格：灰紫中性表面 + 紫主色与粉辅色、较大圆角（`8 / 12 / 16 px`） |

目录同时提供面向 UI 选择器的查询接口：

- `catalog.find_family(ThemeFamilyId)`：按家族 ID 查询元数据；
- `catalog.family_pair(ThemeFamilyId)`：若该家族同时具备亮/暗方案，返回 `ThemeFamilyPair { id, display_name, light, dark }`；
- `catalog.paired_families()`：按注册顺序返回所有已配齐亮/暗方案的 `ThemeFamilyPair` 列表（可直接驱动主题下拉框）。

### 4.3 高层切换 API 与底层 `ThemeSelection` 模型

日常应用推荐优先使用 `ThemeManager` 的意图化高层接口，避免手工拆装 `std::variant`：

```cpp
auto& themes = app.theme_manager();

// 1. 亮暗外观偏好（与 set_motion_preference 对称）
(void)themes.set_appearance_preference(theme::ThemePreference::dark);
(void)themes.set_appearance_preference(theme::ThemePreference::system);
(void)themes.toggle_appearance(); // 在当前实际亮/暗之间一键翻转

// 2. 切换主题族（自动保留当前的 system/light/dark 偏好）
(void)themes.select_family(theme::BuiltInFamily::butter);
(void)themes.select_family(families[idx].id);
(void)themes.select_family("nandina:fluent");

// 3. 切到单个固定方案（无视系统亮暗切换）
(void)themes.select_scheme("nandina:material/dark");

// 4. 只读状态快捷查询
const bool dark = themes.is_dark();
const auto pref = themes.appearance_preference();    // std::optional<ThemePreference>
const auto fam  = themes.active_family_id();         // std::optional<ThemeFamilyId>
```

上述高层入口底层都统一落到 `ThemeManager::select(ThemeSelection)`；在需要混合不同家族的亮/暗槽位或预览未注册匿名快照时，仍可直接使用底层 `ThemeSelection`（包含两种模式的 `std::variant`）：

1. **外观配对模式（`AppearanceThemeSelection`）**（推荐）：
   ```cpp
   struct AppearanceThemeSelection {
       ThemeSchemeId light;
       ThemeSchemeId dark;
       ThemePreference preference = ThemePreference::system;
   };
   ```
   - `ThemePreference::system`：跟随 `SystemPreferences::appearance`（由平台窗口自动同步操作系统亮/暗模式；无平台输入时回退 `ColorAppearance::light`）；
   - `ThemePreference::light` / `ThemePreference::dark`：强制使用亮色或暗色槽位。
2. **固定模式（`FixedThemeSelection`）**：
   - 指定单个已注册 `ThemeSchemeId`（忽略系统亮暗切换）；
   - 或传入 `UnregisteredThemeSource { std::shared_ptr<const ThemeSchemeContent> content, ColorAppearance appearance }` 用于未注册匿名快照的临时预览。

批量注册自定义亮/暗成对主题族时，也可使用事务性的 `ThemeManager::register_family_pair(ThemeFamilyMetadata, ThemeScheme light, ThemeScheme dark)`（任一校验失败则原子回滚，不留半注册状态）。

### 4.4 注册与派生自定义主题方案

`ThemeSchemeContent` 是不可变值，派生总是深拷贝，因此修改派生方案不会污染基础方案：

```cpp
#include <nandina/theme/builtin_themes.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/theme/theme_scheme.hpp>

using namespace nandina;

void setup_custom_theme(theme::ThemeManager& manager) {
    // 1. 注册全部内置主题族（幂等）
    theme::register_default_theme_families(manager);

    // 2. 基于默认亮色方案深拷贝派生品牌方案
    const auto base_id = theme::ThemeSchemeId::parse("nandina:default/light").value();
    const auto* base = manager.catalog().find(base_id);

    auto content = theme::derive_content(*base->content);
    content.tokens.radius = {.sm = 4.0F, .md = 6.0F, .lg = 8.0F, .full = 9999.0F};
    (void)theme::set_semantic_color(
        content.palette,
        theme::ColorToken::primary,
        foundation::NanColor::from_hex(0x2563EB)
    );
    (void)theme::set_semantic_color(
        content.palette,
        theme::ColorToken::primary_foreground,
        foundation::NanColor::from_hex(0xFFFFFF)
    );

    const auto fam_id = theme::ThemeFamilyId::parse("app:acme").value();
    const auto light_id = theme::ThemeSchemeId::parse("app:acme/light").value();
    const auto dark_id = theme::ThemeSchemeId::parse("nandina:default/dark").value();

    (void)manager.register_family({fam_id, "Acme Brand"});
    auto reg = manager.register_scheme(theme::ThemeScheme {
        .id = light_id,
        .display_name = "Acme Light",
        .appearance = theme::ColorAppearance::light,
        .family = fam_id,
        .content = std::make_shared<const theme::ThemeSchemeContent>(std::move(content)),
    });
    if (!reg) {
        // 处理 ThemeCatalogError（重复 ID、对比度未通过等）
        return;
    }

    // 3. 切换为跟随系统的亮暗配对选择
    (void)manager.select(theme::AppearanceThemeSelection {
        .light = light_id,
        .dark = dark_id,
        .preference = theme::ThemePreference::system,
    });
}
```

> **目录安全规则**：
> - `manager.catalog()` 返回借用视图，任何成功的目录写入都可能使此前取得的 `const ThemeScheme*` 指针失效；跨写入持有时请拷贝 `ThemeScheme` 或其 `content` 共享指针。
> - 当前正在被 `selection()` 引用的方案或仍包含方案的家族不能被 `remove_scheme()` / `remove_family()` 删除（返回 `scheme_in_use` / `family_in_use`）。

---

## 5. 观察通道、窄化失效与减弱动效

### 5.1 维度化失效：`ThemeInvalidation`

每次生效主题变化时，`ThemeManager` 会精确计算失效维度，避免无关更新引发整树重排重绘：

```cpp
struct ThemeInvalidation {
    bool appearance = false; // 有效亮/暗外观切换
    bool content = false;    // 方案内容、styles.toml 规则或文字缩放变更
    bool motion = false;     // 有效 reduced_motion 变化

    constexpr auto any() const noexcept -> bool;
    constexpr auto visual() const noexcept -> bool; // appearance || content
};
```

不同更新产生的失效范围：

| 变更场景 | `ThemeInvalidation` | `revision()` 是否递增 | 运行时效果 |
| --- | --- | --- | --- |
| 切换外观 / 切换方案 / 修改文字缩放 | `appearance` 和/或 `content` 为 `true` | 是 | 场景树重新解析挂载节点样式，呈现与变化通道通知 |
| 仅切换 `MotionPreference` 或 OS 减弱动效 | `{false, false, true}` | 是 | **跳过**全树样式重建；仅通知动效感知节点（如冻结 [Spinner](../components/spinner.md)、收敛动画轨道、取消按钮水波纹） |
| 修改未生效槽位（如亮色下改暗色槽位）或注册未选中方案 | 不触发内部视觉失效（staged 发布） | 否 | 仅更新 `theme_selection()` / `theme_catalog()` 投影，零视觉重绘 |

### 5.2 四条作用域绑定的只读观察通道

在页面或壳层中，不要直接手写 `ThemeObserver` 子类；请通过 `widget::BuildContext`（`ui`）获取作用域绑定的只读投影。这些通道与当前 `ReactiveScope` 绑定，离开页面自动注销观察者；即使 `ThemeManager` 先于作用域销毁，投影也只是 `valid()` 变为 `false`，最后一次读取值仍安全可读：

| `BuildContext` 入口 | 返回类型 | 观察载荷与触发条件 | 典型用途 |
| --- | --- | --- | --- |
| `ui.theme_state()` | `ThemePresentation&` | `ThemePresentationState { appearance, revision }` + 便捷方法 `is_dark()` / `appearance()` / `reduced_motion()` / `active_scheme()` / `active_family()`；有效外观、内容或动效变化时更新 | 亮暗开关同步、主题族下拉框当前项联动、减弱动效指示 |
| `ui.theme_selection()` / `ui.on_theme_selection_change(fn)` | `ThemeSelectionPresentation&` | `ThemeSelection` + `preference()`（含未生效槽位和偏好）；即使生效外观未变也会更新 | 主题设置面板（区分「跟随系统」与强制亮/暗） |
| `ui.theme_catalog()` / `ui.on_theme_catalog_change(fn)` | `ThemeCatalogPresentation&` | `ThemeCatalogState { version, schemes, families }`；注册/替换/移除条目时更新 | 动态主题列表选择器 |
| `ui.theme_changes()` / `ui.on_theme_change(fn)` | `ThemeChangeHub&` | `ThemeChange { before, after }`（含 `scheme`、`appearance`、`system` 快照）；**仅在生效主题身份、外观或内容变化时触发**（纯动效与非生效目录编辑不触发） | 外部渲染缓存失效、日志审计 |

**发布协议规则**：

- 所有通道均为同步通知，且在通知回调执行期间**禁止重入写入** `ThemeManager`（会抛出 `std::logic_error`）；
- `subscribe()` 仅响应订阅之后的真实变化，不伪造“初始事件”；
- 单个订阅者回调抛出异常会被隔离，不会阻断其他观察者与投影更新。

**示例：在界面中响应式观察亮暗外观与主题选择**

```cpp
auto& theme_state = ui.theme_state();
auto& is_dark = ui.computed([&theme_state]() {
    return theme_state.is_dark();
});

auto& status_text = ui.computed([&is_dark]() -> std::string {
    return is_dark.get() ? "当前外观：暗色" : "当前外观：亮色";
});
auto status_label = ui.make<widget::Label>().text(status_text);
```

### 5.3 减弱动效（`MotionPreference`）

`<nandina/theme/motion.hpp>` 定义了三态动效偏好：

- `MotionPreference::system`（默认）：跟随平台同步的 `SystemPreferences::reduced_motion`（无主机输入时默认 `false`，即完整动效）；
- `MotionPreference::full`：强制启用完整动效；
- `MotionPreference::reduced`：强制启用减弱动效。

常用读写接口：

```cpp
auto& themes = app.theme_manager();

// 应用内切换减弱动效偏好
themes.set_motion_preference(theme::MotionPreference::reduced);

// 读取最终解析后的减弱动效状态
bool reduced = themes.reduced_motion();

// 在 UI 中响应式追踪（reduced_motion() 自动订阅 revision）
auto& theme_state = ui.theme_state();
auto& reduced_signal = ui.computed([&theme_state]() {
    return theme_state.reduced_motion();
});
```

当 `reduced_motion()` 变为 `true` 时，框架会自动将场景树中在途的 `AnimationHost` 动画收敛到终态、取消按钮点击水波纹，并冻结 `Spinner` 旋转动画以停止逐帧绘制唤醒。

---

## 6. 对比度诊断与注册策略

主题系统通过 `<nandina/theme/contrast_diagnostics.hpp>` 提供显式、场景化的 WCAG 2.x 对比度评估与注册门槛。**该模块只做诊断与准入判定，绝不静默篡改作者配色。**

### 6.1 显式规则档案（`ContrastProfile`）与评估结果

- 规则以 `ContrastRule` 显式声明前景 `ThemeColor`、从近到远的背景栈 `std::vector<ThemeColor>`、阈值 `required_ratio`（常用 `foundation::nan_contrast_aa_text = 4.5F` 与 `nan_contrast_aa_large_text = 3.0F`）及 `required` 级别；
- `theme::default_contrast_profile()` 提供 15 条覆盖核心语义对的默认规则（如 `foreground/background`、`card_foreground/card`、`popover_foreground/popover`、`muted_foreground/background`、`muted_foreground/muted`、`primary_foreground/primary`、`destructive_foreground/destructive`、`ring/background` 等）；
- `theme::evaluate_contrast(content, appearance, profile, scheme, config)` 返回 `std::vector<ContrastDiagnostic>`，每条诊断保留解析后的 OKLCH 与 sRGB 值、实测比值以及明确区分的状态：
  - `ContrastStatus::passed`：满足所需阈值；
  - `ContrastStatus::failed`：实测对比度不足；
  - `ContrastStatus::insufficient_context`：缺少不透明背景终点或 tone 上下文，无法可靠测量（不伪报为实测失败）。

### 6.2 `ThemeContrastPolicy` 四种模式

通过 `ThemeManager::set_contrast_policy(ThemeContrastPolicy)` 配置注册、替换、匿名快照选择与 `StyleDocument::apply` 的统一策略：

| 模式（`ThemeContrastMode`） | 评估是否执行 | 阻断条件（提交前原子拒绝） | 说明 |
| --- | --- | --- | --- |
| `off` | 否 | 无 | 完全跳过对比度检查 |
| `shadow`（默认） | 是 | 无 | 仅将未通过项记录到 `manager.shadow_contrast_diagnostics()`，不阻断写入 |
| `enforce` | 是 | 未豁免的 `required` 规则实测失败（`contrast_failed`） | 推荐用于 CI 与生产主题准入；建议项与上下文不足仅记录 |
| `strict` | 是 | 未豁免的 `required` 规则失败（`contrast_failed`）**或**上下文不足（`insufficient_contrast_context`） | 两类错误独立上报，适合需要完整可验证背景栈的严格主题体系 |

被门槛拒绝的写入会在修改 live 目录、当前选择、`revision()` 与 `shadow_contrast_diagnostics()` **之前**中止，并在 `ThemeCatalogError::detail` / `ThemeSelectionError::detail` 中返回格式化后的失败诊断明细。

### 6.3 显式豁免（`ContrastExemption`）

当某条规则因设计意图需要刻意放行时，必须使用 `ContrastExemption` 显式声明，绝不按主题显示名或家族名隐式豁免：

```cpp
theme::ThemeContrastPolicy policy;
policy.mode = theme::ThemeContrastMode::enforce;
policy.exemptions.push_back(theme::ContrastExemption {
    // 限定仅对指定方案生效；留空（std::nullopt）则对该策略下所有方案豁免此规则
    .scheme = theme::ThemeSchemeId::parse("app:editorial/light").value(),
    .rule = "primary/background",
});
app.theme_manager().set_contrast_policy(std::move(policy));
```

> 豁免只免于阻断提交，不会篡改 `evaluate_contrast()` 的实测比值与状态；未通过项仍保留在诊断结果中便于审计。

---

## 7. 样式定制的四级优先级

在 NandinaUI 中，组件最终呈现的视觉样式由低到高经历四个定制层级。推荐按「尽量靠上层、只在必要时下沉」的原则选择定制位置：

```text
低优先级                                                                  高优先级
──────────────────────────────────────────────────────────────────────────────────►
1. 主题方案与 styles.toml    → 2. 主题配方规则         → 3. 单实例覆盖         → 4. visual::* 表现层
   StyleDocument /              ComponentRecipes /        widget.set_override     visual::container.* /
   StyleContext 继承            ThemeFamilyDefinition     (RecipeRule)            visual::label.* / 动效
```

### 第 1 级：`styles.toml`（`StyleDocument`）与子树 `StyleContext`

适用于应用级外部换肤、令牌微调、语义排版角色重映射与字体族声明（`<nandina/theme/style_document.hpp>`）。

一个完整的 `styles.toml` 示例：

```toml
active_family = "brand"
appearance = "system" # system | light | dark

[palettes.acme.primary]
50  = [0.97, 0.02, 250.0]
100 = [0.93, 0.04, 250.0]
200 = [0.86, 0.08, 250.0]
300 = [0.76, 0.12, 250.0]
400 = [0.66, 0.16, 250.0]
500 = [0.56, 0.18, 250.0]
600 = [0.48, 0.16, 250.0]
700 = [0.40, 0.13, 250.0]
800 = [0.32, 0.10, 250.0]
900 = [0.24, 0.07, 250.0]
950 = [0.16, 0.04, 250.0]

[themes.brand_light.palette]
primary = "$palettes.acme.primary.500"
primary_foreground = "white"
ring = "$palettes.acme.primary.400"

[themes.brand_light.tokens.radius]
sm = 4
md = 8
lg = 12

[themes.brand_light.roles.heading]
size = "3xl"
leading = "tight"
weight = 700
slant = "normal"

[theme_families.brand]
light = "brand_light"
dark = "default"

# 全局控件样式规则（支持 button 与 text_field）
[[styles.button]]
tone = "primary"
treatment = "filled"
radius = "$tokens.radius.lg"
height = 38

[[styles.text_field]]
state = "focused"
border_color = "$palette.ring"
border_width = "$tokens.border.focus_ring"
```

在 C++ 中加载并应用（所有校验通过后原子提交，失败不污染运行中状态）：

```cpp
// 方式 A：直接从文件加载并同时注册 [[fonts.family]] 声明
if (auto loaded = app.load_styles("assets/styles.toml"); !loaded) {
    // loaded.error() 包含行列号或键路径诊断
}

// 方式 B：先解析再显式应用
if (auto doc = theme::parse_style_document(toml_text, "inline.toml")) {
    (void)app.apply_styles(*doc); // 或仅更新主题层：doc->apply(app.theme_manager())
}
```

> **子树文本继承（`StyleContext`）**：除全局主题外，任意容器节点还可通过 `theme::StyleContext` 向下传递可继承的文本属性（`font`、`font_size`、`text_color`、`locale`、`direction`）。每个字段都是四态 `StyleValue<T>`（`unset` / `inherit` / `initial` / `explicit_value`），用于局部切换正文语言、书写方向或代码区等宽字体。

### 第 2 级：主题配方规则（`ComponentRecipes`）

当需要为整套主题定制某一类控件在不同状态下的外观（如给某主题的 `outlined` 按钮统一加纸卡底色、调整 `Dialog` 遮罩色），可在 `ThemeSchemeContent::components.<widget>.rules` 或 `ThemeFamilyDefinition` 的 `card_rules` / `button_rules` / `badge_rules` / `dialog_rules` 中追加规则。所有匹配当前选择器的规则按追加顺序叠加在 `base` 默认配方之上：

```cpp
auto content = theme::derive_content(*base->content);
content.components.button.rules.push_back(theme::ButtonRecipeRule {
    .selector = {
        .tone = theme::ButtonTone::primary,
        .treatment = theme::ButtonTreatment::outlined,
    },
    .container_fill = theme::ThemeColor::token(theme::ColorToken::card),
    .container_border = theme::ThemeColor::token(theme::ColorToken::border),
    .container_border_width = theme::ThemeScalar::token(theme::ScalarToken::border_thin),
});
```

### 第 3 级：单实例覆盖（`set_override(...)`）

当只需要调整**某一个具体控件实例**，同时仍希望它跟随主题切色时，调用控件的 `set_override(...)` 传入该组件的 `*RecipeRule`（如 [Button](../components/button.md)、[Card](../components/card.md)、[TextField](../components/text_field.md)、[Dialog](../components/dialog.md)、[Select](../components/select.md)、[Chip](../components/chip.md) 等均提供此入口）：

```cpp
auto cta = ui.make<widget::Button>("立即发布")
    .tone(theme::ButtonTone::primary)
    .treatment(theme::ButtonTreatment::filled)
    .configure([](widget::Button& btn) {
        btn.set_override(theme::ButtonRecipeRule {
            .container_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_full),
            .metrics_height = theme::ThemeScalar::literal(44.0F),
            .metrics_padding_x = theme::ThemeScalar::token(theme::ScalarToken::spacing_xl),
        });
    });
```

因为 `set_override` 接收的是 `ThemeColor` / `ThemeScalar`，当用户切换亮暗模式或更改圆角令牌时，这个实例仍会自动按新主题重新求值。

### 第 4 级：`visual::*` 表现层属性与声明式动效

表现层位于样式解析之后、绘制之前（`<nandina/widget/visual_property.hpp>` 与 `<nandina/widget/animation_authoring.hpp>`），用于把响应信号直接绑定到视觉属性，或为属性赋予平滑过渡与编排动效。

#### 可用的类型化视觉路径（`nandina::widget::visual`）

| 路径 | 值类型 | 是否支持 `.behavior()` | 是否支持 `.spring()` | 适用目标 |
| --- | --- | --- | --- | --- |
| `visual::opacity` | `float` | 是 | 是 | 所有 `NanNode2D` 节点 |
| `visual::translate` | `foundation::NanPoint` | 是 | 否（仅浮点支持弹簧） | 所有 `NanNode2D` 节点 |
| `visual::scale` | `foundation::NanPoint` | 是 | 否 | 所有 `NanNode2D` 节点 |
| `visual::container.fill` | `foundation::NanColor` | 是 | 否 | 暴露 `container` 部件的控件（如 `Button`、`Surface` 等） |
| `visual::container.border_color` | `foundation::NanColor` | 是 | 否 | 同上 |
| `visual::container.border_width` | `float` | 是 | 是 | 同上 |
| `visual::container.radius` | `float` | 是 | 是 | 同上 |
| `visual::label.color` | `foundation::NanColor` | 是 | 否 | 暴露 `label` 部件的控件（如 `Label`、`Button` 等） |
| `visual::label.font_size` | `float` | 是 | 是 | 同上 |

不支持的「节点 × 属性」或「非浮点 × 弹簧」组合会在编译期被 `property::Writable` / `property::Animatable` / `property::Springable` 概念直接拒绝。

#### 三种声明式动效写法

1. **固定时长缓动（`.behavior(...)`）**：配合 `motion::tween(duration).easing(curve)`（曲线可选 `motion::ease_linear`、`ease_in`、`ease_out`、`ease_standard`），每次写入该属性时自动平滑插值。
2. **阻尼弹簧（`.spring(...)`）**：配合 `motion::spring().stiffness(280.0F).damping(26.0F).mass(1.0F)`，仅限浮点属性；中途连续改目标时保留当前速度（连续 retarget），手感自然。
3. **编排动画组（`.group(...)`）**：使用 `authoring::parallel(...)`、`authoring::sequential(...)` 或 `authoring::stagger(interval, ...)` 组合多个节点级步骤（`authoring::to(path, target, spec)` 或 `authoring::keyframes(path, frames)`）。`group()` 返回弱持有节点的 `NanAnimation` 句柄，可安全按值捕获进回调，挂载后调用 `.play()` 触发（节点未挂载或已销毁时安全返回 `false`）。

```cpp
#include <nandina/foundation/motion/spec.hpp>
#include <nandina/widget/animation_authoring.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/visual_property.hpp>

using namespace nandina;
using namespace nandina::widget;

auto& active = ui.signal_value(false);
auto& radius = ui.computed([&active]() { return active.get() ? 18.0F : 6.0F; });

auto card_btn_builder = ui.make<Button>("切换形状")
    // 1. 弹簧驱动圆角（浮点属性）
    .spring(visual::container.radius, motion::spring().stiffness(300.0F).damping(24.0F))
    // 2. 缓动驱动节点透明度
    .behavior(visual::opacity, motion::tween(0.18F).easing(motion::ease_out))
    // 3. 把响应式计算值绑定到视觉属性路径
    .bind(visual::container.radius, radius);

// 4. 声明可复用的动画组（弱句柄，不延长节点寿命）
auto pulse = card_btn_builder.group(authoring::sequential(
    authoring::to(visual::scale, foundation::NanPoint {0.97F, 0.97F}, motion::tween(0.08F)),
    authoring::to(visual::opacity, 0.90F, motion::tween(0.12F).easing(motion::ease_standard))
));

auto card_btn = card_btn_builder
    .on_click([&active, pulse]() {
        active.set(!active.get());
        (void)pulse.play();
    })
    .build();
```

---

## 相关文档

- [参考手册首页](README.md)
- [路由、页面与状态共享](routing_and_pages.md)
- [响应式状态模型](reactive_state.md)
- [布局与尺寸模型](layout_and_constraints.md)
- [组件手册：Label](../components/label.md) · [Button](../components/button.md) · [Card](../components/card.md) · [Surface](../components/surface.md) · [Spinner](../components/spinner.md)
- [入门指南：主题、字体与资源入门](../getting_started/8_theme_and_resources.md)
