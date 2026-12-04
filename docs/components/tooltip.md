# Tooltip

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。
> 浮层迁移与定位契约见 [Tooltip 迁移契约](../references/tooltip_migration.md)。

<!-- TODO: 一句话说明 Tooltip（悬停短文本提示）解决什么问题，以及与 HoverCard / Popover 的分界。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`Tooltip`） |
| 悬停展开且内部需要可交互富内容 | 改用 [`HoverCard`](hover_card.md) |
| 点击展开的非模态浮层面板 | 改用 [`Popover`](popover.md) |

## 快速开始

<!-- TODO: 最小可运行示例（优先 `ui.make<widget::Tooltip>("提示文本", trigger)`）。 -->

```cpp
// TODO
```

## 外观与变体

无独立视觉状态枚举；提供浮层位置枚举 `Tooltip::Placement`：

| 枚举值 | 默认 | 说明 |
| --- | --- | --- |
| `Tooltip::Placement::top` | 是 | 显示在触发控件上方（空间不足时浮层自动翻转） |
| `Tooltip::Placement::bottom` | 否 | 显示在触发控件下方 |

## 公开 API

头文件：`nandina/widget/tooltip.hpp`（`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `Tooltip::create(text, trigger = nullptr, theme = default_theme())` | 工厂入口 |
| `ui.make<Tooltip>(text, trigger)` | 声明式入口（自动注入窗口 `OverlayHost`）；支持 `.text(std::string)` |
| `set_text(std::string)` / `text()` | 设置或查询单行提示文本 |
| `set_trigger(std::shared_ptr<scene::NanControl>)` | 替换触发子控件（传空抛 `std::runtime_error`） |
| `set_placement(Tooltip::Placement)` / `placement()` | 设置或查询首选停靠方向（默认 `Placement::top`） |
| `set_delay(float seconds)` / `delay()` | 悬停显示延时，默认 `0.4F` 秒（非有限或 `< 0` 抛 `std::invalid_argument`） |
| `show()` / `hide()` / `visible()` | 程序化显示、隐藏与状态查询 |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(TooltipRecipeRule)` / `resolved_style()` | 主题、实例覆盖与解析样式 |
| `set_text_pipeline(...)` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | 文本布局管线配置 |

## 槽位与组合

单触发子控件槽位：通过构造参数或 `set_trigger(...)` 提供；`Tooltip` 的测量与布局直接委托给触发控件，离开场景树（`on_exit_tree()`）时自动关闭浮层并重置悬停计时。

## 事件与绑定

无独立打开/关闭事件；可见态可通过 `visible()` 查询并由 `show()` / `hide()` 控制。

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| Tab | `Tooltip` 自身不可聚焦（焦点归内部触发控件）；触发控件获得键盘/程序化焦点时**立即**显示气泡（不受 `delay()` 限制；鼠标点击产生的指针焦点不抢先弹出，仍走悬停延时） |
| Escape | 气泡可见且焦点位于触发控件（或其后代）时关闭气泡并消费该按键，焦点不移动；其余情况不响应 |
| 指针悬停（`mouse_enter` / `mouse_leave`） | 观察悬停但不消费事件；停留满 `delay()`（默认 `0.4F` s）后调用 `show()`，移出即 `hide()`；若焦点仍在触发控件内则保持显示（悬停与键盘焦点是组合条件） |
| 焦点离开（`focus_leave`） | 焦点离开触发子树时隐藏；若指针仍悬停则等指针移出后再隐藏 |
| 气泡区域指针命中 | 气泡节点 `contains_point() == false`，不抢占指针事件 |
| disabled 时 | 无独立 `disabled` 属性 |

## 无障碍语义

- `role`：`semantics::Role::tooltip`
- `label`：当前 `text()`

<!-- TODO: 补充触发控件与 Tooltip 的语义关联说明。 -->

## 主题与覆盖

配方类型：`theme::TooltipRecipe` / `theme::TooltipRecipeRule` / `theme::ResolvedTooltipStyle`（`default_tooltip_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `container` | `fill = popover`，`border = border`（`1.0F`），`radius = radius_md`（`8.0F`） | 气泡背景与边框 |
| `label` | `popover_foreground`、`TypographyRole::label`（14 px） | 单行提示文本 |
| `metrics.padding_x` / `metrics.gap` / `metrics.min_height` | `spacing_sm`（`8.0F`） / `spacing_sm`（`8.0F`） / `24.0F` | 水平内边距、与触发控件间距及气泡高度 |

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

<!-- TODO: 补充真实踩过的坑。 -->

- <!-- TODO -->

## 相关组件

- [`HoverCard`](hover_card.md) —— 可交互富内容悬停卡片
- [`Popover`](popover.md) —— 锚定非模态浮层容器

## 已知空白

- 仅支持单行文本（`TextOverflow::clip`、`max_lines = 1`），且仅暴露 `top` / `bottom` 两个方向。
- 框架没有全局快捷键层：纯指针悬停且键盘焦点不在触发控件（或其后代）时，Escape 事件不会
  派发到 `Tooltip`；键盘用户经 Tab 聚焦触发控件后，focus-show 与 Escape 关闭完整可用。
- 无 `OverlayHost` 时回退为本地直接绘制，不做视口边界翻转与平移夹取。
