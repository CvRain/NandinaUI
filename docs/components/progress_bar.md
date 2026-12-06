# ProgressBar

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。

<!-- TODO: 一句话说明 ProgressBar（确定性进度指示条）解决什么问题，以及与 Spinner / Slider 的分界。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`ProgressBar`） |
| 未知时长的等待指示 | 改用 [`Spinner`](spinner.md) |
| 需要用户拖拽或按键调节数值 | 改用 [`Slider`](slider.md) |
| 内容结构加载占位 | 改用 [`Skeleton`](skeleton.md) |

## 快速开始

<!-- TODO: 最小可运行示例（优先 `ui.make<widget::ProgressBar>(progress_signal)`）。 -->

```cpp
// TODO
```

## 外观与变体

无语义变体枚举；视觉状态为 `theme::ProgressBarVisualState`：

| 状态 | 说明 |
| --- | --- |
| `normal` | 默认状态 |
| `disabled` | 禁用态（`track` 与 `fill` alpha 乘 `opacity_disabled = 0.45F`） |

## 公开 API

头文件：`nandina/widget/progress_bar.hpp`（`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `ProgressBar::create(value = 0.0F, theme = default_theme())` | 工厂入口 |
| `ui.make<ProgressBar>(value = 0.0F)` | 声明式入口；支持 `.value(float)`、`.disabled(bool)` |
| `ui.make<ProgressBar>(Signal<float>& value)` | 单向响应式绑定入口（`ui.bind(..., &ProgressBar::set_value, value)`） |
| `set_value(float)` / `value()` | 设置或查询进度值（非有限归 `0.0F`，有限值夹取到 `[0.0F, 1.0F]`） |
| `set_label(std::string)` / `label()` | 设置或查询仅用于无障碍语义的名称（不绘制到画面） |
| `set_disabled(bool)` / `disabled()` | 禁用状态 |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(ProgressBarRecipeRule)` / `visual_state()` / `resolved_style()` | 主题、实例覆盖与解析样式 |

## 槽位与组合

无槽位（纯展示叶子控件）。

## 事件与绑定

纯展示组件，无用户交互事件；支持 `ui.make<widget::ProgressBar>(signal)` 单向绑定或 `ui.bind(bar, &ProgressBar::set_value, signal)`。

<!-- TODO: 补充响应式绑定示例。 -->

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| Tab / 键盘 / 指针 | 纯展示控件，不可聚焦，不消费输入事件 |
| disabled 时 | 仅改变视觉透明度与无障碍 `state.disabled` |

## 无障碍语义

- `role`：`semantics::Role::progress_bar`
- `label`：`label()`（由调用方通过 `set_label(...)` 提供）
- `value`：百分比字符串（如 `"0%"` ~ `"100%"`，四舍五入）
- `state`：`disabled = disabled()`

<!-- TODO: 补充读屏标签使用说明。 -->

## 主题与覆盖

配方类型：`theme::ProgressBarRecipe` / `theme::ProgressBarRecipeRule` / `theme::ResolvedProgressBarStyle`（`default_progress_bar_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `track` | `fill = muted`，`radius = radius_full`（`9999.0F`） | 进度轨道；`track_border` / `track_border_width` 参与绘制 |
| `fill` | `fill = primary`，`radius = radius_full`（`9999.0F`） | 已完成填充条；`fill_border` / `fill_border_width` 参与绘制 |
| `metrics.height` / `metrics.min_height` / `metrics.preferred_width` | `8.0F` / `8.0F` / `240.0F` | 高度与无界测量默认宽度；测量取 `max(height, min_height)` |

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

<!-- TODO: 补充真实踩过的坑。 -->

- <!-- TODO -->

## 相关组件

- [`Spinner`](spinner.md) —— 不定量加载等待指示器
- [`Skeleton`](skeleton.md) —— 骨架占位块
- [`Slider`](slider.md) —— 可交互数值滑块

## 已知空白

- 仅支持 `[0.0F, 1.0F]` 确定性进度，无不定长动画模式。
- `label` 仅进入无障碍语义，不渲染可见文字。
