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

<!-- TODO: 最小可运行示例（优先 `ui.make<widget::Badge>("Beta")`）。 -->

```cpp
// TODO
```

## 外观与变体

无内置 `tone` / `variant` / 视觉状态枚举；默认采用 `secondary` 底色 + `secondary_foreground` 文本的圆角胶囊样式，自定义外观通过主题 `badge.rules` 或实例 `set_override(BadgeRecipeRule)` 调整。

## 公开 API

头文件：`nandina/widget/badge.hpp`（`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `Badge::create(text, theme = default_theme())` | 工厂入口 |
| `ui.make<Badge>(text)` | 声明式入口；支持 `.text(std::string)` |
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

<!-- TODO: 补充徽章与宿主文案的无障碍配合说明。 -->

## 主题与覆盖

配方类型：`theme::BadgeRecipe` / `theme::BadgeRecipeRule` / `theme::ResolvedBadgeStyle`（`default_badge_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `container` | `fill = secondary`，无边框，`radius = radius_full`（`9999.0F`） | 胶囊容器 |
| `label` | `secondary_foreground`、`TypographyRole::label`（14 px） | 单行文本 |
| `metrics` | `height = 22.0F`、`padding_x = spacing_sm`（`8.0F`）、`min_height = 20.0F` | 高度与水平内边距；`BadgeRecipeRule::metrics_min_height` 可覆盖最小高度，测量取 `max(height, min_height, 文本高)` |

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

<!-- TODO: 补充真实踩过的坑。 -->

- <!-- TODO -->

## 相关组件

- [`Chip`](chip.md) —— 支持移除动作的标签
- [`Alert`](alert.md) —— 内联状态提示条
- [`Label`](label.md) —— 通用展示文本

## 已知空白

- 无内置语义变体（如 `primary` / `destructive` / `outline`），需经 `set_override(BadgeRecipeRule)` 或主题规则定制。
- 仅支持单行文本（`TextOverflow::clip`、`max_lines = 1`）。
