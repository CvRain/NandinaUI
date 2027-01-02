# 搭建常见桌面端页面版式

掌握单个容器后，实际桌面产品最常需要四类版式：**可拖拽三栏工作台**、**居中限宽阅读/设置页**、**等比媒体卡片网格**，以及**局部角标叠层**。本篇直接给出这四种版式的可复制写法。

## 你会学到

- 用固定宽度侧栏 + `ui.expanded(ui.resizable(...))` + 局部 `ui.scroll_view(...)` 搭建桌面三栏工作台。
- 用 `.max_width(...)` 配合水平居中，写出窄屏贴满、宽屏限宽的阅读/设置页。
- 用 `ui.grid(...)`、`ui.wrap(...)`、`Card` 与 `ui.aspect_ratio(...)` 组织媒体卡片与流式标签。
- 用 `ui.anchor_canvas(...)` + `.anchor_to(...)` 实现角标叠层，并避开 `fill` 与 `ui.expanded(...)` 混用陷阱。

## 开始之前

- 建议先阅读：[使用布局系统组织界面](../getting_started/5_layout_system.md)
- 涉及组件：[`布局容器`](../components/layout_containers.md)、[`Resizable`](../components/resizable.md)、[`Card`](../components/card.md)、[`AspectRatio`](../components/aspect_ratio.md)、[`Surface`](../components/surface.md)、[`Divider`](../components/divider.md)
- 原理延伸：[布局与尺寸模型](../references/layout_and_constraints.md)

---

## 第一步：搭建可拖拽的三栏工作台

固定最左导航栏宽度，把剩余宽度交给 `ui.expanded(...)` 包裹的 `ui.resizable(...)`。中间与右侧各自包一层 `ui.scroll_view(...)`，让面板独立滚动：

```cpp
// 1. 左侧固定宽导航栏（180px）
auto sidebar = ui.surface(
        ui.padding(foundation::NanInsets::all(12.0F), nav_column)
            .width(scene::fill)
            .height(scene::fill)
    )
    .width(180.0F)
    .height(scene::fill);

// 2. 中栏与右栏各自独立滚动
auto middle_pane = ui.scroll_view(
        ui.padding(foundation::NanInsets::all(12.0F), list_column)
    )
    .width(scene::fill)
    .height(scene::fill);

auto right_pane = ui.scroll_view(
        ui.padding(foundation::NanInsets::all(20.0F), detail_column)
    )
    .width(scene::fill)
    .height(scene::fill);

// 3. 可拖拽分栏：设默认比例、两翼最小宽度，双击分隔条自动复位
auto split_view = ui.resizable(widget::LayoutAxis::horizontal, middle_pane, right_pane)
    .width(scene::fill)
    .height(scene::fill)
    .configure([&](widget::Resizable& r) {
        r.set_ratio(0.36F);
        r.set_default_ratio(0.36F);
        r.set_min_panes_extent(220.0F, 360.0F);
        r.set_on_ratio_changed([&](float next) {
            // 可按需持久化保存分栏比例
        });
    });

// 4. 关键：在 Row 主轴上用 ui.expanded(...) 承接剩余空间
auto workbench = ui.row(sidebar, ui.expanded(split_view))
    .width(scene::fill)
    .height(scene::fill);
```

---

## 第二步：构建居中限宽的阅读与设置页

在宽屏显示器上，表单或文档若直接拉满 `1400px` 会很难阅读。只需给内容列设 `.width(scene::fill).max_width(760.0F)`，再放进 `cross_alignment(LayoutAlignment::center)` 的外层列即可：

```cpp
auto reading_column = ui.column(
        ui.make<widget::Label>("账户设置").typography_role(theme::TypographyRole::title),
        ui.make<widget::Divider>().width(scene::fill),
        settings_card
    )
    .width(scene::fill)
    .max_width(760.0F) // 窄屏时贴满可用宽，宽屏时停在 760px
    .gap(16.0F);

auto page = ui.scroll_view(
        ui.padding(
            foundation::NanInsets::all(24.0F),
            ui.column(reading_column)
                .width(scene::fill)
                .cross_alignment(widget::LayoutAlignment::center)
        )
    )
    .width(scene::fill)
    .height(scene::fill);
```

---

## 第三步：组织等比卡片网格与流式标签区

- **等列宽卡片网格**用 `ui.grid(columns, ...)`，缩略图套 `ui.aspect_ratio(16.0F / 9.0F, ...)` 锁定比例；
- **标签、筛选胶囊或窄屏自动换行的按钮行**用 `ui.wrap(...)`。

```cpp
// 流式自动换行的标签组
auto tags = ui.wrap(
        ui.make<widget::Chip>("桌面三栏"),
        ui.make<widget::Chip>("Resizable"),
        ui.make<widget::Chip>("AspectRatio 16:9")
    )
    .width(scene::fill)
    .gap(8.0F);

// 2 列等宽卡片网格，每张卡片内置 16:9 媒体区
auto media_grid = ui.grid(
        2,
        ui.make<widget::Card>().width(scene::fill).child(
            ui.column(
                ui.aspect_ratio(16.0F / 9.0F, preview_surface).width(scene::fill),
                ui.make<widget::Label>("设计评审录屏")
                    .typography_role(theme::TypographyRole::label)
            ).width(scene::fill).gap(8.0F)
        ),
        ui.make<widget::Card>().width(scene::fill).child(
            ui.column(
                ui.aspect_ratio(16.0F / 9.0F, preview_surface_2).width(scene::fill),
                ui.make<widget::Label>("性能压测报告")
                    .typography_role(theme::TypographyRole::label)
            ).width(scene::fill).gap(8.0F)
        )
    )
    .width(scene::fill)
    .gap(12.0F);
```

---

## 第四步：用 `AnchorCanvas` 放置角标与相对定位叠层

需要把角标精确钉在卡片右上角、或让兄弟控件相对对齐时，用 `ui.anchor_canvas(...)` 配合 `ui.ref<T>()` 与 `.anchor_to(...)`：

```cpp
#include <nandina/scene/anchor_canvas.hpp>

auto badge_ref = ui.ref<widget::Badge>();
auto caption_ref = ui.ref<widget::Label>();

auto overlay_canvas = ui.anchor_canvas(
        ui.make<widget::Badge>("HD")
            .tone(theme::BadgeTone::primary)
            .ref(badge_ref)
            .anchor_to({
                .right = badge_ref.parent.anchor.right - 10.0F,
                .top = badge_ref.parent.anchor.top + 10.0F,
            }),
        ui.make<widget::Label>("16:9 预览区")
            .typography_role(theme::TypographyRole::caption)
            .ref(caption_ref)
            .anchor_to({
                .horizontal_center = caption_ref.parent.anchor.horizontal_center,
                .vertical_center = caption_ref.parent.anchor.vertical_center,
            })
    )
    .width(scene::fill)
    .height(scene::fill);
```

---

## 完整可运行示例

包含三栏可拖拽工作台、居中限宽详情列、2 列 16:9 媒体网格、流式 `Wrap` 标签与 `AnchorCanvas` 角标叠层的完整程序：

- 源码：[`guides/02_desktop_layouts/main.cpp`](https://github.com/CvRain/NandinaExample/tree/main/guides/02_desktop_layouts)
- 本地编译运行：

```bash
meson compile -C buildDir guide_02_desktop_layouts
./buildDir/guides/02_desktop_layouts/guide_02_desktop_layouts
```

---

## 什么时候不要这样做

- **在 `Row` / `Column` 主轴上用 `.width(fill)` / `.height(fill)` 替代 `ui.expanded(...)`**：`fill` 不参与按权重瓜分剩余空间，容易与其他同级子项互相抢占或溢出；瓜分主轴剩余空间务必使用 `ui.expanded(flex_factor, ...)`。
- **把 `ScrollView` 或虚拟化数据视图放进无高度上限的 `Column` / `ScrollView`**：无界约束会让视口失去滚动基准；需要滚动的区域必须由外层 `ui.expanded(...)` 或显式 `height` 给出有限视口。
- **用 `AnchorCanvas` 手写整页常规表单**：常规流式排布一律优先 `Column` / `Row` / `Grid` / `Wrap`，只在局部角标或精确相对定位处使用 `AnchorCanvas`。
- **在 `AnchorCanvas` 的 `content` 自适应轴上引用父右/底/中锚点**：会形成循环尺寸依赖；给画布明确尺寸或由父容器分配轴向即可避免。

## 常见问题

- **Q：为什么给子控件设了 `.max_width(760.0F)`，在父列里依然能正确停在 `760px`？**
  A：1.0 布局协议中，子控件有限的 `max_width` / `max_height` 优先裁剪父容器传入的紧约束 `min`（自身显式 `min` 仍优先于自身 `max`），并在单次布局内收敛。详见 [布局与尺寸模型](../references/layout_and_constraints.md)。
- **Q：`Stack` 和 `AnchorCanvas` 都能叠放节点，怎么选？**
  A：只是把两层完全同尺寸叠在一起（例如棋盘 + 透明绘制覆盖层）用 `ui.stack(...)` 更轻；需要精确边距偏移（如 `right - 10`）或兄弟间相对对齐时用 `ui.anchor_canvas(...)`。
- **Q：拖拽 `Resizable` 分隔条时怎么防止一侧面板被压成 0 像素？**
  A：调用 `r.set_min_panes_extent(first_min, second_min)` 即可；当窗口本身窄到小于两翼最小和时，框架会自动按比例温和退让，不会布局报错。

## 延伸阅读

- 相关专题：[05 · 组织多页面应用与状态分层](05_app_architecture_and_routing.md)、[04 · 构建高性能数据列表、表格与树](04_data_views.md)
- 组件参考：[`布局容器`](../components/layout_containers.md)、[`Resizable`](../components/resizable.md)、[`AspectRatio`](../components/aspect_ratio.md)、[`Card`](../components/card.md)
- 原理参考：[布局与尺寸模型](../references/layout_and_constraints.md)
