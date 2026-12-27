# 搭建常见桌面端页面版式

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与避坑提要；示例代码与正文由维护者补充后协作完善。

<!-- 导语：掌握单个排列容器只是开始；桌面应用往往需要在窗口拉伸、极宽屏与紧凑尺寸下同时保持分栏合理、阅读宽度舒适、媒体比例不失真且无布局抖动。 -->

## 你会学到

- 用 `ui.resizable(...)`、固定宽度侧栏与 `ui.expanded(...)` 搭建可拖拽调整的三栏工作台。
- 用 `.max_width(...)` 与居中容器构建自适应窗口宽度的单栏阅读与设置页。
- 用 `ui.grid(...)`、`ui.wrap(...)`、`Card` 与 `ui.aspect_ratio(...)` 组织响应式卡片与媒体画廊。
- 用 `ui.anchor_canvas(...)`（`scene::AnchorCanvas`）实现徽章角标、悬浮工具条等相对定位叠层，并避开 `fill` 与 `ui.expanded(...)` 混用陷阱。

## 开始之前

- 建议先阅读：[使用布局系统组织界面](../getting_started/5_layout_system.md)
- 涉及组件：[`布局容器`](../components/layout_containers.md)、[`Resizable`](../components/resizable.md)、[`Card`](../components/card.md)、[`AspectRatio`](../components/aspect_ratio.md)、[`Surface`](../components/surface.md)、[`Divider`](../components/divider.md)
- 相关原理：[布局与尺寸模型](../references/layout_and_constraints.md)

## 第一步：搭建可拖拽的三栏工作台

- 明确三栏的尺寸职责：最左侧导航栏给固定逻辑像素宽度，中间列表与右侧详情交给 `ui.resizable(...)` 按比例分配，并在嵌套 `Row` 中用 `ui.expanded(...)` 承接剩余空间。
- 为 `Resizable` 两翼设置合理最小尺寸，防止拖拽过头挤扁内容；需要联动保存分栏比例时监听 `ratio_changed` 回调。
- 长内容区各自包裹 `ui.scroll_view(...)`，确保只有需要滚动的面板产生局部滚动条，而非整窗一起滚。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示 ui.row + 固定导航栏 + ui.expanded(ui.resizable(list_pane, detail_pane))
// 以及局部 ui.scroll_view(...) 的组合方式。
```

## 第二步：构建居中限宽的阅读与设置页

- 结合 `ui.scroll_view(...)`、`ui.center(...)`（或水平居中对齐）与 `.max_width(...)`（如 `960.0F`），保证宽屏下文本行宽可控、窄屏下平滑收缩。
- 理解 1.0 布局约束规则：有限的 `max_width` / `max_height` 会上限裁剪父容器传入的紧约束 `min`（但自身显式 `min` 仍优先于冲突的自身 `max`），因此在单次布局内即可收敛。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示带 .max_width(960.0F) 的居中内容列，并在其中排布分区 Card 与 Divider。
```

## 第三步：组织等比卡片网格与流式标签区

- 等列宽仪表盘 / 媒体库用 `ui.grid(columns, ...)`，标签、筛选胶囊与窄屏自动换行的按钮行用 `ui.wrap(...)`。
- 卡片内缩略图或视频占位用 `ui.aspect_ratio(16.0F / 9.0F, ...)` 锁定宽高比，避免窗口缩放时图片变形或高度塌陷。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示 ui.grid + Card + ui.aspect_ratio(16.0F / 9.0F, ...) 与 ui.wrap(...) 标签区。
```

## 第四步：用 `AnchorCanvas` 处理相对定位与角标叠层

- 仅在需要**兄弟节点相对对齐**或**四角精确贴边**（如头像角标、画布悬浮控件）时引入 `ui.anchor_canvas(...)`（`scene::AnchorCanvas`），其余流式排布优先使用线性/网格容器。
- 在排列容器内嵌入 `AnchorCanvas` 时，通过 `ui.expanded(...)`、`fill` / `percent(...)` 给它明确轴向，或在无循环依赖时让其按内容尺寸求解；运行时切换锚点模式使用 `AnchorCanvas::set_child_anchors(...)`。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示在 Card 或媒体预览上使用 ui.anchor_canvas(...) 放置右上角 Badge 与底部悬浮操作条。
```

## 完整示例

<!-- TODO: 补充一个可调整窗口宽度观察响应效果的精简工作台示例，或链接至 NandinaExample。 -->

## 什么时候不要这样做

- **在 `Row` / `Column` 里用 `.width(fill)` / `.height(fill)` 替代 `ui.expanded(...)`**：`fill` 在线性容器主轴上不参与按权重分配剩余空间，容易与其他同级子项互相抢占或溢出；分摊主轴剩余空间请用 `ui.expanded(flex_factor, ...)` 或 `ui.flex_item(...)`。
- **把 `ScrollView` 或虚拟化数据视图放在无高度上限的 `Column` / `ScrollView` 里却不给明确高度**：无界约束会让视口失去滚动基准甚至触发全量展开；需要滚动的子区域必须通过外层 `ui.expanded(...)` 或固定/百分比高度获得有限视口。
- **用 `AnchorCanvas` 硬编码整页常规表单**：锚点布局不具备线性容器的自动流式重排与间距管理，维护成本高；仅在局部叠层或精确几何对齐处使用。
- **在 `AnchorCanvas` 的 `content` 自适应轴上引用父右/底/中锚点或 `percent(...)`**：这会形成循环尺寸依赖并在布局校验阶段失败，需显式给画布固定尺寸或由外层容器分配该轴。

## 常见问题

- **Q：为什么给子控件设了 `.max_width(960.0F)`，在 `stretch` 的父 `Column` 里仍然能正确停在 `960px`？**
  A：<!-- TODO: 结合 1.0 `max_width`/`max_height` 优先于父紧约束 `min` 的收敛规则说明原因及居中方式。 -->
- **Q：`Stack` 和 `AnchorCanvas` 都能叠放节点，应该怎么选？**
  A：<!-- TODO: 对比 `Stack`（简单按对齐叠放）与 `AnchorCanvas`（兄弟相对锚定、偏移与动态 `set_child_anchors`）。 -->
- **Q：拖拽 `Resizable` 分隔条时，如何避免一侧面板被压到 0 像素？**
  A：<!-- TODO: 说明为两翼配置最小尺寸与 `Resizable` 夹取/回退规则。 -->

## 延伸阅读

- 相关专题：[组织多页面应用与状态分层](05_app_architecture_and_routing.md)、[构建高性能数据列表、表格与树](04_data_views.md)
- 组件参考：[`布局容器`](../components/layout_containers.md)、[`Resizable`](../components/resizable.md)、[`AspectRatio`](../components/aspect_ratio.md)、[`Card`](../components/card.md)
- 原理参考：[布局与尺寸模型](../references/layout_and_constraints.md)
