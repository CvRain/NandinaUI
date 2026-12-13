# Badge

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。

<!-- TODO: 一句话说明 Badge（静态轻量状态/分类胶囊徽章）解决什么问题，以及与 Chip / Alert 的分界。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`Badge`） |
| 需要可关闭/可移除的标签 | 改用 [`Chip`](chip.md) |
| 需要承载标题与说明的内联反馈条 | 改用 [`Alert`](alert.md) |

## 快速开始

```cpp
auto badge = ui.make<widget::Badge>("已完成")
                 .tone(theme::BadgeTone::success)
                 .treatment(theme::BadgeTreatment::outlined)
                 .build();
```

## 外观与变体

默认 `neutral + filled` 沿用中性胶囊样式。可独立选择语义色与画法。

| `theme::BadgeTone` | `filled` 底色 / 文字 | `outlined` 描边基色 |
| --- | --- | --- |
| `neutral`（默认） | `secondary` / `secondary_foreground` | `border` |
| `primary` | `primary` / `primary_foreground` | `primary` |
| `danger` | `error` / `error_foreground` | `error` |
| `success` | `success` / `success_foreground` | `success` |
| `warning` | `warning` / `warning_foreground` | `warning` |
| `info` | `info` / `info_foreground` | `info` |

`outlined` 使用中性底和文字，描边宽度取 `border_thin`。非中性描边与底色或表面的
对比度低于 3∶1 时，默认调整描边明度并保留色相。具体映射见[设计令牌](../engineering/design_tokens.md#badge-语义变体)。

## 公开 API

头文件：`nandina/widget/badge.hpp`（`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `Badge::create(text = {}, theme = default_theme())` | 工厂入口 |
| `ui.make<Badge>()` 或 `ui.make<Badge>(text)` | 声明式入口，支持 `.text(...)`、`.tone(...)`、`.treatment(...)` |
| `set_tone(theme::BadgeTone)` / `tone()` | 语义色，默认 `neutral` |
| `set_treatment(theme::BadgeTreatment)` / `treatment()` | `filled`（默认）或 `outlined` |
| `set_text(std::string)` / `text()` | 设置或查询单行徽章文案 |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(BadgeRecipeRule)` / `resolved_style()` | 主题、实例覆盖与解析样式 |
| `set_text_pipeline(...)` / `text_pipeline()` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | 文本布局管线配置 |

## 槽位与组合

无槽位（纯展示叶子控件，值成员持有 `primitives::Text`）。

## 事件与绑定

纯展示组件，无交互事件；可通过 `ui.bind(badge, &Badge::set_text, signal)` 绑定文本。

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| Tab / 键盘 / 指针 | 纯展示控件，不可聚焦，不消费输入事件 |

## 无障碍语义

- `role`：`semantics::Role::static_text`
- `label`：当前 `text()`

变体只影响外观。请用文案表达状态，避免仅靠颜色区分。

## 主题与覆盖

配方类型：`theme::BadgeRecipe` / `theme::BadgeRecipeRule` / `theme::ResolvedBadgeStyle`（`default_badge_recipe()`）。

`BadgeRecipeRule::tone` 和 `treatment` 都可省略。主题按声明顺序应用所有符合已指定条件的规则，后写字段优先。
实例 `set_override` 直接覆盖指定字段，切换主题后重新解析 token。调用 `set_tone()`、
`set_treatment()` 或 `set_override()` 时，若只有颜色或描边变化则只重绘。
高度、最小高度、水平内边距或字号变化会触发重新布局。

离树或清除主题管理器后，Badge 恢复构造时传入的主题，保留当前变体和实例覆盖。
显式调用 `set_theme()` 后，控件始终使用该主题。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `container` | `fill = secondary`，无边框，`radius = radius_full`（`9999.0F`） | 胶囊容器 |
| `label` | `secondary_foreground`、`TypographyRole::label`（14 px） | 单行文本 |
| `metrics` | `height = 22.0F`、`padding_x = spacing_sm`（`8.0F`）、`min_height = 20.0F` | 高度与水平内边距；`BadgeRecipeRule::metrics_min_height` 可覆盖最小高度，测量取 `max(height, min_height, 文本高)` |

实例级覆盖示例：

```cpp
badge->set_override(theme::BadgeRecipeRule {
    .container_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_sm),
});
```

## 常见坑

<!-- TODO: 补充真实踩过的坑。 -->

- <!-- TODO -->

## 相关组件

- [`Chip`](chip.md) —— 支持移除动作的标签
- [`Alert`](alert.md) —— 内联状态提示条
- [`Label`](label.md) —— 通用展示文本

## 已知空白

- Badge 配方规则通过 C++ 配置，`styles.toml` 暂无 `[[styles.badge]]` 入口。
- 仅支持单行文本（`TextOverflow::clip`、`max_lines = 1`）。
