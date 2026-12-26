# Card

`Card` 是面向语义分组的**单子项卡片容器**，用于把关联信息、表单区块、指标摘要或媒体内容收纳在一个带背景填充、描边、圆角与可选软阴影的视觉表面内。它是纯粹的展示与布局容器，本身不参与键盘焦点或指针交互，视觉外观由主题配方 `CardRecipe` 驱动并随全局主题自动切换。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/card_dark.png">
  <img alt="Card 组件外观预览" src="images/card_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/card.hpp>`（也可经 `<nandina/widget/controls.hpp>` 引入） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` → `scene::NanNode2D` → `scene::NanNode` |
| 声明式入口 | `ui.make<widget::Card>()` |
| 直接工厂 | `widget::Card::create(theme = theme::default_theme())` |
| 语义角色 | 继承默认 `semantics::Role::none`（透明容器，保留子控件自身语义） |
| 主题配方 | `theme::CardRecipe` / `theme::CardRecipeRule` / `theme::ResolvedCardStyle` |

---

## 何时使用

需要用统一主题卡片样式承载一个逻辑内容块（例如设置分组、统计卡片、媒体图文卡片、侧栏信息面板）时使用 `Card`。若不需要卡片语义配方或需要浮层/交互行为，请按场景选用更贴合的组件：

| 场景 | 建议 |
| --- | --- |
| 带统一主题卡片底色、描边、圆角、内边距与主题级阴影的内容分组容器 | **本组件**（`Card`） |
| 需要自定义任意 `BoxStyle`（无默认圆角/描边/内边距、支持 `visual::container.*` 表现层动画）的通用轻量底面 | 改用 [`Surface`](surface.md) |
| 仅需要给单个子控件加留白，不需要背景、描边或阴影 | 改用 [`Padding`](layout_containers.md#padding-与-center) |
| 需要整张卡片可点击、悬停反馈或手势响应 | 用 [`PointerArea`](pointer_and_gesture_areas.md) 或 [`GestureArea`](pointer_and_gesture_areas.md) 包裹或组合 |
| 悬停触发的浮动预览卡片 | 改用 [`HoverCard`](hover_card.md) |
| 模态弹窗或边缘抽屉 | 改用 [`Dialog`](dialog.md) 或 [`Sheet`](sheet.md) |

---

## 快速开始

### 声明式写法（推荐）

通过 `BuildContext`（`ui`）构造会自动继承当前主题，并使用 `.child(...)` 挂载单个内容子控件（通常是一个 `Column` 或 `Row`）：

```cpp
#include <nandina/widget/card.hpp>
#include <nandina/widget/controls.hpp>

auto card = ui.make<widget::Card>()
                .width(widget::authoring::fill)
                .child(
                    ui.column(
                          ui.make<widget::Label>("项目概览")
                              .typography_role(theme::TypographyRole::title),
                          ui.make<widget::Label>("已就绪：12 个模块，0 个未解决告警。")
                              .color_token(theme::ColorToken::muted_foreground)
                    )
                        .gap(6.0F)
                )
                .build();
```

### 直接构造写法

脱离 `BuildContext` 时可使用静态工厂 `Card::create(...)`：

```cpp
auto card = widget::Card::create();
auto content = widget::Column::create();
content->set_gap(8.0F);
content->add(widget::Label::create(graph, "摘要"));
card->set_child(content);
```

---

## 常见用法

### 零内边距媒体卡片（通栏封面 + 内容区独立留白）

默认情况下，`Card` 使用当前主题配方的 `metrics.padding_x` / `metrics.padding_y`（默认四侧均为 `16.0F`）。当卡片顶部需要铺满无边距封面图、仅下方正文留白时，显式将卡片设为 `.content_insets(foundation::NanInsets::all(0.0F))`，再为正文区包一层 `ui.padding(...)`：

```cpp
auto media_card =
    ui.make<widget::Card>()
        .width(320.0F)
        .content_insets(foundation::NanInsets::all(0.0F))
        .configure([](widget::Card& c) {
            c.set_overflow(scene::ControlOverflow::clip);
        })
        .child(
            ui.column(
                ui.aspect_ratio(
                      16.0F / 9.0F,
                      ui.make<widget::Image>("asset://covers/demo.png")
                          .image_scale(widget::ImageScale::cover)
                )
                    .width(widget::authoring::fill),
                ui.padding(
                    foundation::NanInsets::all(16.0F),
                    ui.column(
                          ui.make<widget::Label>("设计系统更新")
                              .typography_role(theme::TypographyRole::title),
                          ui.make<widget::Label>("查看最新组件配色与排版尺度。")
                              .color_token(theme::ColorToken::muted_foreground)
                    )
                        .gap(4.0F)
                )
            )
        )
        .build();
```

> **提示**：调用 `card->clear_content_insets()` 可撤销显式四侧边距覆写，恢复跟随当前主题与实例配方的 `metrics.padding_x` / `metrics.padding_y`。

### 非对称四侧内容边距

需要仅调整某一侧留白（例如顶部紧凑、底部预留操作栏间距）时，传入四侧独立的 `foundation::NanInsets(left, right, top, bottom)` 或命名工厂：

```cpp
auto compact_card = ui.make<widget::Card>()
                        .content_insets(foundation::NanInsets::symmetric(20.0F, 12.0F))
                        .child(ui.make<widget::Label>("紧凑横向内边距 20 px，纵向 12 px"));
```

### 实例级配方覆写（自定义圆角、边框与阴影）

通过 `.configure(...)` 调用 `set_override(theme::CardRecipeRule)` 仅覆盖关心的字段，未覆盖字段继续随亮暗模式与主题家族切换自动重解析：

```cpp
auto elevated_card =
    ui.make<widget::Card>()
        .configure([](widget::Card& c) {
            c.set_override(theme::CardRecipeRule {
                .container_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_lg),
                .shadow_color = theme::ThemeColor::literal(
                    foundation::NanColor::from_hex(0x000000, 0.12F)
                ),
                .shadow_offset_y = theme::ThemeScalar::literal(4.0F),
                .shadow_spread = theme::ThemeScalar::literal(12.0F),
            });
        })
        .child(ui.make<widget::Label>("带软阴影强调的卡片"))
        .build();
```

---

## 内容布局、绘制与裁剪规则

- **绘制层次**：先由 `ShadowPainter` 在世界包围盒绘制软阴影（`style.shadow`），再由 `BoxPainter` 绘制容器填充、圆角与描边（`style.container`），最后由场景树按子节点顺序绘制唯一子控件。
- **尺寸测量（`on_measure`）**：
  - 实际内边距优先取显式 `content_insets_`，否则取当前解析配方的 `NanInsets::symmetric(style.metrics.padding_x, style.metrics.padding_y)`。
  - 无子控件时，自然尺寸为 `(insets.horizontal_sum(), std::max(style.metrics.min_height, insets.vertical_sum()))`，再经父约束夹紧。
  - 有子控件时，用 `constraints.deflated(insets)` 测量子控件，自然尺寸为 `(measured.width + horizontal, std::max(style.metrics.min_height, measured.height + vertical))`。
- **子控件排列（`on_layout`）**：将子控件摆放在 `(insets.get_left(), insets.get_top())`，宽高取 `std::min(child_measured, std::max(0.0F, card_extent - inset_sum))`；当四侧边距之和超过卡片可用尺寸时，内容区尺寸安全归零而不会出现负值。
- **轴向透传（`child_axis_assignment`）**：对已挂载的唯一子控件返回 `ChildAxisAssignment::pass_through`，使内嵌的 `AnchorCanvas` 等容器能够准确继承外层父链赋予的确定轴向尺寸。
- **圆角与裁剪边界**：`Card` 默认 `overflow() == ControlOverflow::visible`。卡片圆角仅作用于背景与描边绘制，**不会**自动创建圆角子内容遮罩（rounded child mask）；若需防止子内容超出卡片边界，请显式调用 `set_overflow(scene::ControlOverflow::clip)`，但裁剪区域为矩形。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式入口 | `ui.make<widget::Card>()` | 创建 `NodeBuilder<Card>`，自动注入 `ui.theme()` |
| 静态工厂 | `Card::create(theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Card>` |
| 构造函数 | `explicit Card(theme::NanTheme theme = theme::default_theme())` | 直接构造，默认跟随 `ThemeManager` |

### 构建器链式方法（`NodeBuilder<Card>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、表现层方法（`.opacity(...)`、`.scale(...)`、`.translate(...)`）与 `.configure(...)` 均适用。
> 注意：`clear_content_insets()`、`set_override(...)`、`set_theme(...)`、`set_overflow(...)` 无独立链式简写，请使用 `.configure([](widget::Card& c) { ... })`。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.child(child)` | `std::shared_ptr<scene::NanControl>` 或 `NodeBuilder<T>` | 调用 `set_child(...)`，设置或替换唯一内容子控件 |
| `.content_insets(insets)` | `foundation::NanInsets` | 调用 `set_content_insets(insets)`，覆写四侧内容边距 |

### 实例方法参考

#### 内容与内边距

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_child(std::shared_ptr<scene::NanControl> child)` | `Card&` | 设置或替换唯一子控件并触发布局刷新；传入空指针抛 `std::runtime_error` |
| `set_content_insets(foundation::NanInsets insets)` | `void` | 显式设置四侧内容边距；任一侧非有限、`< 0` 或水平/垂直之和非有限时抛 `std::invalid_argument` |
| `clear_content_insets()` | `void` | 清除显式四侧边距覆盖，恢复跟随当前主题与实例配方的 `metrics.padding_x` / `metrics.padding_y` |
| `content_insets() const` | `foundation::NanInsets` | 返回当前生效的四侧内容边距（显式覆写值或解析后的配方值） |

#### 主题与样式配方

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::CardRecipeRule rule)` | `void` | 整体替换实例级类型化覆盖规则；全局主题或亮暗外观切换后自动保留并重新解析 |
| `resolved_style() const` | `theme::ResolvedCardStyle` | 返回当前主题系统叠加 `override_` 解析后的具体样式（`container`、`shadow`、`metrics`） |
| `set_theme(theme::NanTheme theme)` | `void` | 以完整 `NanTheme` 快照冻结该实例主题；调用后不再随全局 `ThemeManager` 切换外观 |
| `theme_ref() const` | `const theme::NanTheme&` | 读取当前生效主题视图 |

---

## 交互行为与无障碍语义

- **输入与焦点**：`Card` 是纯展示容器，`is_focusable()` 为 `false`，不消费键盘、指针或滚轮事件；所有输入正常分发给其内部子控件。
- **无障碍语义**：`Card` 继承 `NanNode` 默认语义（`role = semantics::Role::none`、`actions = Action::none`），自身不引入冗余语义层，完整保留内部标题、文本与交互控件的无障碍树结构。

---

## 主题、配方与实例级定制

默认配方由 `default_card_recipe()` 定义（默认主题采用简洁的 `bg-card + border` 平面风格，默认无阴影；部分内置主题家族如 `butter` 会通过家族配方规则为卡片添加柔和阴影与粗边框）。

| 配方字段（`CardRecipe`） | 默认值 | `CardRecipeRule` 对应覆盖字段 | 说明 |
| --- | --- | --- | --- |
| `container.fill` | `ColorToken::card` | `container_fill` | 卡片背景填充色 |
| `container.border` | `ColorToken::border` | `container_border` | 卡片描边颜色 |
| `container.border_width` | `ScalarToken::border_thin`（默认 `1.0F`） | `container_border_width` | 卡片描边宽度（逻辑 px） |
| `container.radius` | `ScalarToken::radius_lg`（默认 `10.0F`） | `container_radius` | 卡片圆角半径（逻辑 px） |
| `shadow.color` | `#000000` @ `0.0F` alpha（透明） | `shadow_color` | 软阴影颜色与透明度 |
| `shadow.offset_x` | `0.0F` | `shadow_offset_x` | 阴影水平偏移（逻辑 px） |
| `shadow.offset_y` | `0.0F` | `shadow_offset_y` | 阴影垂直偏移（逻辑 px） |
| `shadow.spread` | `0.0F` | `shadow_spread` | 阴影软边衰减宽度（逻辑 px） |
| `metrics.padding_x` | `ScalarToken::spacing_lg`（默认 `16.0F`） | `metrics_padding_x` | 默认左右内边距（未设 `content_insets` 时生效） |
| `metrics.padding_y` | `ScalarToken::spacing_lg`（默认 `16.0F`） | `metrics_padding_y` | 默认上下内边距（未设 `content_insets` 时生效） |
| `metrics.min_height` | `0.0F` | `metrics_min_height` | 卡片最小高度（即便零边距也依然生效） |

---

## 最佳实践与常见陷阱

- **区分 `Card` 与 `Surface`**：如果希望卡片外观自动契合当前主题体系（包含主题家族自带的卡片圆角、边框和阴影风格），优先使用 `Card`；如果需要完全自定义的色块底面或对背景色/圆角做逐帧表现层动画（`visual::container.*`），请使用 [`Surface`](surface.md)。
- **不要指望圆角自动裁切内部图片**：在 `Card` 内放零边距通栏图片时，开启 `ControlOverflow::clip` 只能按矩形裁剪，图片四角会压过卡片圆角。如需视觉整洁，建议保留一定内边距或让图片位于带圆角的独立区域内。
- **使用 `set_override(...)` 而非 `set_theme(...)` 做局部微调**：`set_theme(...)` 会把实例锁定到调用时的静态快照，用户切换深色模式时该卡片将不再响应；`set_override(...)` 则会在主题切换后按新调色板重新解析所有 Token。
- **注意 `NanInsets` 构造函数参数顺序**：`NanInsets(left, right, top, bottom)` 的顺序是「左、右、上、下」（而非 CSS 的上右下左）；优先使用 `NanInsets::all(...)`、`NanInsets::symmetric(h, v)` 等命名工厂以避免混淆。

---

## 相关组件

- [`Surface`](surface.md) —— 可自由定制 `BoxStyle` 与表现层动效的轻量底面原语
- [`布局容器参考`](layout_containers.md) —— `Column`、`Row`、`Padding`、`Grid`、`Stack` 等内置布局容器手册
- [`Image`](image.md) —— 配合零边距 `Card` 与 `AspectRatio` 呈现封面与媒体内容
- [`AspectRatio`](aspect_ratio.md) —— 锁定卡片内媒体预览区宽高比
- [`HoverCard`](hover_card.md) —— 悬停触发的浮层信息卡片

---

## 已知边界

- `Card` 当前未公开 `child()` 只读查询方法，也未提供 `clear_child()`；替换内容请直接再次调用 `set_child(...)`。
- 当前无内置 header / body / footer 预设多槽位结构，卡片内部版式由唯一子控件（通常为 `Column` + `Divider` + `Row`）自由组合。
- 不支持按卡片圆角对子内容做非矩形抗锯齿裁剪（rounded child mask），`ControlOverflow::clip` 始终为轴对齐矩形裁剪。
- 不支持 `visual::container.*` 表现层动画端点；若需对容器背景/边框/圆角做属性动画，请改用 [`Surface`](surface.md)。
