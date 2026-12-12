# Slider

`Slider` 在连续或离散的数值区间里选一个值：音量、缩放比例、阈值、透明度。它自带数值语义（`Role::slider`），可用方向键、Home / End 与指针拖动调节，也可按需启用滚轮。

## 与其它输入的分工

| 场景 | 用哪个 |
| --- | --- |
| 在较宽区间内连续调节、希望"随手拖到大概位置" | `Slider` |
| 在少量互斥选项里选择（低 / 中 / 高） | `RadioGroup` |
| 精确输入一个数字（金额、端口号） | `TextField` |
| 二值开关 | `Switch` / `Checkbox` |

`Slider` 没有上下方向（垂直滑块）与双拇指区间变体，也不显示刻度；需要这些请提需求或自绘。

## 最小示例

```cpp
// 声明式（BuildContext），绑定 float signal
auto& scale = ui.signal<float>(1.0F);
auto zoom = ui.make<widget::Slider>(scale, "Scale", 0.5F, 2.0F, 0.1F)
                .show_value_label(true)
                .value_formatter([](float value) { return std::format("{:.1f}", value); })
                .value_suffix("×")
                .wheel_enabled(true)
                .build();

// 直接构造
auto slider = widget::Slider::create("Volume", 40.0F, 0.0F, 100.0F, 1.0F);
slider->set_on_change([](float value) { /* ... */ });
```

值在每次变化时被规范到 `[minimum, maximum]` 并以 `minimum` 为起点按 `step` 对齐。`set_range()` 要求 `minimum < maximum`，`set_step()` 要求有限且为正，否则抛 `std::invalid_argument`。

## 公开 API

| 接口 | 说明 |
| --- | --- |
| `Slider(label, value, minimum, maximum, step, theme)` / `create(...)` | 构造；默认 `0.0F / 0.0F / 1.0F / 0.01F` |
| `set_value()` / `value()` | 当前值（规范后） |
| `set_range()` / `minimum()` / `maximum()` | 区间 |
| `set_step()` / `step()` | 步长 |
| `set_wheel_enabled(bool)` / `wheel_enabled()` | 滚轮调值开关，默认关闭 |
| `set_label()` / `label()` | 无障碍标签 |
| `set_disabled()` / `disabled()` | 禁用：清除 hover / 拖动 / 焦点并释放指针捕获 |
| `set_on_change(std::function<void(float)>)` | 用户操作使规范后的值发生变化时触发，程序化 setter 静默更新 |
| `value_changed()` | 值变化的响应式事件 |
| `set_show_value_label()` / `show_value_label()` | 是否在轨道上方显示数值标签（默认关闭） |
| `set_value_formatter(std::function<std::string(float)>)` | 用规范后的值生成单行文本，传 `{}` 恢复默认数字格式 |
| `set_value_suffix(std::string)` | 在格式化结果后原样追加单位等文本，默认空串。需要空格时写入后缀 |
| `value_label_text()` | 与语义 `value` 共用的格式化文本，隐藏标签时仍更新 |
| `set_text_pipeline()` / `text_pipeline()` / `apply_font_context()` | 值标签文本管线 |
| `set_override(SliderRecipeRule)` | 类型化字段覆盖，系统切换后跟随新快照重解析 |
| `set_theme(NanTheme)` / `theme_ref()` | 整份主题覆盖（不再跟随系统） |
| `visual_state()` / `resolved_style()` | 当前视觉状态与解析后的具体样式 |
| `is_focusable()` / `on_input()` / `on_draw()` / `on_measure()` | 控件协议实现 |

## 值标签与测量

默认用 `std::to_chars` 的 `general` 格式，精度为 6 位有效数字。只加单位可直接用 `.value_suffix("%")`。
示例中的 `std::format` 需要 `<format>`，会将 `1.0F` 显示为 `1.0×`。格式化和后缀都不改变数值或步长。

值或格式配置变化时生成文本，绘制和语义查询直接读取结果。格式化器和 `on_change` 在连续调用间保留各自的可变捕获状态。
如果格式化器在调用中改值或替换自身，以内层更新的文本为准。格式化器抛异常时，本次使用默认数字并保留后缀，
同一格式化器每次安装最多记录一条警告，下次更新仍会尝试调用。通过 Builder 安装的回调在构建作用域清理后停止调用，后续更新使用默认数字。

最小高度来自 `metrics.min_height`（默认 32）。开启标签且文本非空时增加标签高度和 4 的间距。
宽度有界时沿用可用宽度，长标签按控件宽度裁剪。宽度无界时取 `metrics.preferred_width`（默认 240）和可见标签宽度中的较大值。
可见标签尺寸或空态变化时重新布局，等宽等高换值只更新绘制与语义。

## 键盘、指针、滚轮与无障碍

- **键盘**（需先获得焦点）：`←` / `↓` 减一个 `step`，`→` / `↑` 加一个 `step`，`Home` 跳到最小值，`End` 跳到最大值。
- **指针**：在轨道上按下即把值设为指针位置对应的值并开始拖动；拖动期间通过指针捕获持续更新，即使指针移出控件边界仍跟随；松开释放捕获。
- **滚轮**默认关闭，避免滚动外层 `ScrollView` 时误改数值。启用后，指针命中即可调值，无需聚焦。向上、向右增加，向下、向左减少，每刻度一个 `step`。斜向取绝对值较大的轴，相等取纵轴。按步长索引移动，若最后一步被上限截短，反向一格回到前一个刻度。
- **精确滚轮**在可调方向上累积并消费分数刻度，避免父容器同时滚动。满一刻度才改值，保留余量，反向时重新累积。一次事件即使跨越多步，也只在值实际变化时调用一次 `on_change` 并发出一次 `value_changed`。关闭滚轮、禁用控件或沿当前方向无法再调时，事件留给父容器。
- **焦点**：`focus_enter` 置为可聚焦，`focus_leave` 取消焦点并结束拖动。
- **semantics**：`Role::slider`，`value` 为含后缀的显示文本，`hint` 保留原始数字范围 `"min to max"`，动作集为 `focus | set_value | increment | decrement`（禁用时为空）。`Action::set_value` 只接受能完整解析为有限浮点数的原始文本，例如 `"1.5"`，拒绝 `"1.5×"`。

## 主题与配方字段

配方遵循组件四步同步：`SliderVisualState` → `SliderRecipe` / `SliderRecipeRule` / `ResolvedSliderStyle` / `SliderRecipes` → `resolve_slider()` → `default_slider_recipe()`。`SliderVisualState` 为 `normal` / `hovered` / `dragging` / `focused` / `disabled`（优先级：disabled > dragging > hovered > focused）。焦点环独立按 `focused() && !disabled() && focus_hint_visible()` 解析 focused 规则，不会被 hovered/dragging 的互斥状态吃掉。

| 配方字段 | 默认值 | 语义 |
| --- | --- | --- |
| `inactive_track.box.fill` | `token(muted)` | 未填充轨道底色 |
| `active_track.box.fill` | `token(primary)` | 已填充轨道底色 |
| `track_thickness` | `literal(4.0F)` | 轨道厚度 |
| `thumb_fill` | `token(background)` | 拇指填充色 |
| `thumb_radius` | `literal(9.0F)`（dragging 11 / hovered 10） | **拇指圆的像素半径** |
| `thumb_border` | `token(primary)` | 拇指描边环颜色 |
| `thumb_border_width` | `token(border_thin)` | 拇指环线宽；`0` 或全透明时跳过环 |
| `focus_ring_color` | `token(ring)` | 焦点环颜色 |
| `focus_ring_width` | `literal(0.0F)`（focused 规则用 `token(border_focus_ring)` 开启） | 焦点环线宽 |
| `metrics.min_height` / `metrics.preferred_width` | `literal(32.0F)` / `literal(240.0F)` | 最小高度 / 首选宽度 |

> **`thumb_radius` 是像素长度，不是圆角半径。** 它与其他 `BoxStyle.radius` 字段的"圆角"语义不同，直接作为 `draw_circle()` 的半径使用。不要填 `radius_full`（"胶囊"圆角档，解析为 9999）——虽然绘制与命中都会把半径夹紧到 `min(宽, 高) / 2` 兜底，不会越出控件，但会退化成"拇指直径等于控件高度"的错误造型。拇指的 `box.radius` 现在不再承载像素半径。

拇指按 shadcn 风格绘制为**填充圆 + 描边环**：环用「半边长等于半径」的正方形圆角描边表达（该正方形在圆角等于半边长时即一个圆），描边落在半径内侧，因此不会越出已夹紧的拇指范围。

实例级微调：

```cpp
slider->set_override(theme::SliderRecipeRule {
    .thumb_fill = theme::ThemeColor::token(theme::ColorToken::background),
    .thumb_radius = theme::ThemeScalar::literal(12.0F),
    .thumb_border = theme::ThemeColor::token(theme::ColorToken::primary),
    .thumb_border_width = theme::ThemeScalar::literal(2.0F),
});
```

## 已知空白

- `thumb_radius` 没有对应的尺度 token（语义上就是组件几何），只能用 `literal`；这是刻意的。
- 无垂直方向、无双拇指区间、无刻度/吸附点、无 `prefers-reduced-motion` 相关行为（拖动本身无动画）。
