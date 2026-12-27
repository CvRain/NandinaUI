# 11 · 性能诊断与常见排错清单（进阶）

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与结构提要；示例程序与正文由维护者补充后协作完善。

<!-- TODO: 导语：面向进入联调、压测与上线前打磨阶段的开发者，汇总 NandinaUI 1.0 的内置性能观测入口，以及布局、数据视图、内存生命周期与帧调度中最常踩到的坑。 -->

## 你会学到

- 使用 `NANDINA_PAGE_TIMING` 与 `NanRouter::set_page_timing_sink()` 定位页面切换与 `defer_section` 瓶颈
- 识别并消除多余布局重算、重复文本整形与虚拟化视图的全量物化问题
- 排查回调捕获引发的悬垂引用、`shared_ptr` 循环引用与跨线程 UI 误写
- 正确配置 `FrameMode::on_demand`、`GpuPowerPreference` 与 `high_dpi`，降低桌面端待机功耗

## 开始之前

- 建议先阅读：[04 · 构建高性能数据列表、表格与树](04_data_views.md)、[05 · 组织多页面应用与状态分层](05_app_architecture_and_routing.md)、[06 · 异步任务、后台线程与加载反馈](06_async_and_loading_states.md)
- 涉及组件：[`DataTable`](../components/data_table.md)、[`ListView`](../components/list_view.md)、[`TreeView`](../components/tree_view.md)、[`ScrollView` 与布局容器](../components/layout_containers.md)
- 原理参考：[窗口与应用生命周期](../references/application_and_window.md)、[布局与尺寸模型](../references/layout_and_constraints.md)、[响应式状态](../references/reactive_state.md)

## 第一步：用 `NANDINA_PAGE_TIMING` 剖析切页与首帧耗时

- 零改代码快速开启：启动前设置环境变量 `NANDINA_PAGE_TIMING=1`（支持 `1/true/on/yes`），路由会在 `app.router.timing` 通道输出每次切页与延迟节耗时
- 程序化接入：`NanRouter::set_page_timing_logging(true)` 或 `NanRouter::set_page_timing_sink(...)` 接收结构化 `app::PageTimingEvent`：
  - 区分 `PageTimingKind::page_navigation` 与 `PageTimingKind::deferred_section`
  - 重点观测 `build_ms`、`mount_ms`、`total_ms`、`section_label` 与 `pending_sections`
  - 两通道均关闭时零采样、零格式化开销，可放心留存在正式代码里
- 优化手法：将重型页面次要区块拆入 `PageContext::defer_section(placeholder, builder, "section-label")`，配合固定高度占位稳定首帧滚动条

<!-- TODO: 补充设置 PageTimingSink 并打印/上报慢页面的代码片段，以及一次典型日志输出解读。 -->

## 第二步：排查布局震荡、文本重排与虚拟化失效

- **布局与重绘分级**：
  - 仅变颜色/透明度/自绘进度时调 `mark_paint_dirty()`，不要误调 `mark_layout_dirty()`
  - 高频动效优先走 `scene::visual::scale` / `translate` / `opacity`，避免逐帧修改 `font_size` 或触发大段文字重复整形（HarfBuzz/FreeType）
  - 批量更新多个关联 `Signal` 时包一层 `reactive::batch(...)`，避免中途触发多次多余 `Effect` 与重排
- **虚拟化数据视图（`DataTable` / `ListView` / `TreeView`）防全量物化**：
  - 必须给视图有限的视口高度（如外层 `ui.expanded(...)` 或显式 `height`）；若错误放进无界 `ScrollView` / `Column` 且未限定高度，布局阶段会按全量行高展开，失去虚拟化收益
  - 检查 `DataTable::item_count()`：应约等于“可见行数 × 可见列数”，而非全表规模
  - 仅行内数据变化时调用 `notify_data_changed(RowRange)`，不要滥用全量重置 `notify_reset()`
  - `TypedItemDelegate::update_item` 会随滚动复用频繁执行，**严禁**在其中注册 `Effect` 或事件订阅（应放在 `create_item` 的子作用域 `BuildContext` 中）

<!-- TODO: 补充“受约束视口 vs 无界 ScrollView 包裹 DataTable”的对错代码对比。 -->

## 第三步：排查回调生命周期、循环引用与线程边界

- **防引用环与悬垂指针**：
  - 控件回调捕获自身或其他节点时使用 `std::weak_ptr`（或 `scene::NodeRef<T>`），切忌直接按值捕获拥有自身的 `std::shared_ptr`
  - 不要在异步或点击回调里按引用捕获 `PageContext&`（它只在 `build()` 期间有效）；导航应按值捕获 `context.navigation()`
  - 优先使用 `ui.bind()` / `ui.connect()` 让绑定归属 `ReactiveScope`，页面销毁时自动解除
- **防跨线程误碰 UI**：
  - 后台计算放到 `BackgroundExecutor` 或 `PageContext::async_scope()`（`AsyncScope::run`），仅在回到 `UiDispatcher` 的完成回调中读写 `Signal` 与场景树
  - 确认长任务定期轮询 `CancellationToken::stop_requested()`，避免离页后继续占用后台线程

<!-- TODO: 补充错误捕获与正确 weak_ptr / AsyncScope / Navigation 捕获的对比示例。 -->

## 第四步：排查高 DPI、按需重绘与待机功耗问题

- **核对窗口配置（`app::WindowConfig`）**：
  - 桌面应用保持默认 `frame_mode = FrameMode::on_demand` 与 `gpu_power = GpuPowerPreference::low_power`；仅游戏/连续实时渲染场景切换 `FrameMode::continuous`
  - 保持默认 `high_dpi = true`（逻辑坐标写布局，平台自动按 display scale 缩放）；排查像素对齐或确定性截图问题时再临时关闭对比
- **诊断“界面静止却持续占 CPU/GPU”**：
  - 检查 `NanWindow::is_idle()` 是否一直返回 `false`
  - 排查自定义 `NanControl::on_process(float dt)` 是否无条件调用 `request_next_frame()`，或忘记在 `reduced_motion()` 启用时停止轮询动画；稀疏定时任务应改用 `request_wakeup_after_ms(delay_ms)`

<!-- TODO: 补充定位非空闲唤醒源的排查步骤清单。 -->

## 完整示例

<!-- TODO: 给出一个汇总诊断片段（启用 PageTimingSink + 批量信号更新 + 受约束 DataTable 视口），或链接至 NandinaExample 对应压测/排错示例。 -->

## 什么时候不要这样做

- **没有测量数据就盲目手写底层 `NanControl` 或开启 `FrameMode::continuous`**：前者增加维护与无障碍成本，后者会让普通桌面工具空转拉高笔记本风扇与耗电；先用 `NANDINA_PAGE_TIMING` 与 `item_count()` 确认真正热点。
- **为了“省事”在所有表单/列表改动后直接整页 `navigate<SamePage>()` 重建**：会丢失滚动位置、焦点与局部状态并放大首帧开销；应改用细粒度 `Signal` 或 `notify_data_changed()`。

## 常见问题

- **Q：为什么窗口拖动缩放时偶发掉帧？**
  A：<!-- TODO: 提示排查是否在布局尺寸变动时触发了大段动态文本重排、未缓存图片解码或昂贵的 `Computed`/`Effect` 重算。 -->
- **Q：Debug 构建测出来的切页耗时能否代表上线表现？**
  A：<!-- TODO: 提醒 Debug (`-O0`) 下 HarfBuzz/STL 开销显著高于 Release，性能基准务必在 `buildtype=release` 下对比。 -->

## 延伸阅读

- 相关专题：[04 · 构建高性能数据列表、表格与树](04_data_views.md)、[05 · 组织多页面应用与状态分层](05_app_architecture_and_routing.md)、[06 · 异步任务、后台线程与加载反馈](06_async_and_loading_states.md)
- 组件参考：[`DataTable`](../components/data_table.md)、[`ListView`](../components/list_view.md)、[`TreeView`](../components/tree_view.md)
- 原理参考：[窗口与应用生命周期](../references/application_and_window.md)、[响应式状态](../references/reactive_state.md)
