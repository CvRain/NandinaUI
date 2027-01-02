# 性能诊断与常见排错清单（进阶）

进入联调或上线前打磨阶段，如果遇到**切页变慢、长列表掉帧、待机耗电偏高或回调崩溃**，可以直接按这份清单逐项自检，定位后再做针对性优化。

## 你会学到

- 用 `NANDINA_PAGE_TIMING=1` 与 `set_page_timing_sink()` 精准定位慢页面与延迟节耗时。
- 一眼识别虚拟化视口未约束、多余重排与重复文本整形问题。
- 避开回调循环引用、`PageContext&` 悬垂引用与跨线程写 UI 这三类高频崩溃。
- 用 `NanWindow::is_idle()` 排查界面静止却持续占 CPU/GPU 的唤醒源。

## 开始之前

- 建议先阅读：[04 · 数据视图](04_data_views.md)、[05 · 多页面架构](05_app_architecture_and_routing.md)、[06 · 异步任务](06_async_and_loading_states.md)
- 原理延伸：[窗口与应用生命周期](../references/application_and_window.md)、[布局与尺寸模型](../references/layout_and_constraints.md)、[响应式状态](../references/reactive_state.md)

---

## 第一步：用 `NANDINA_PAGE_TIMING` 定位切页卡顿

零改代码启动即可在 `app.router.timing` 日志通道看到每次切页与延迟节的 `build_ms` / `mount_ms` / `total_ms`：

```bash
NANDINA_PAGE_TIMING=1 ./buildDir/myapp
```

需要把慢页面上报到自己的诊断面板时，在 `NanWindow::on_setup()` 里挂载结构化回调（未开启时零采样、零格式化开销）：

```cpp
router.set_page_timing_sink([](const app::PageTimingEvent& event) {
    if (event.total_ms > 16.0) {
        log::warn("慢页面事件：{}", app::format_page_timing(event));
    }
});
```

发现单页 `build_ms` 偏高时，把首屏以下的次要卡片拆进 `ctx.defer_section(fixed_height_skeleton, builder, "section-name")`，做法见 [05 · 多页面架构](05_app_architecture_and_routing.md)。

---

## 第二步：排查虚拟化失效、布局震荡与文本重整形

### 1. 检查 `DataTable` / `ListView` / `TreeView` 是否全量物化

虚拟化数据视图**必须拿到有限高度视口**。打印 `table->item_count()`：如果 1000 行表格的 `item_count()` 等于 `1000 × 列数` 而非几十个可见单元格，说明外层缺少高度约束：

```cpp
// ❌ 错误：放进外层 ScrollView，数据视图失去视口上限并出现双滚动条
auto bad = ui.scroll_view(ui.column(toolbar, data_table));

// ✅ 正确：由 ui.expanded(...) 提供剩余有限高度，DataTable 自带纵向虚拟滚动
auto good = ui.column(toolbar, ui.expanded(data_table))
    .width(scene::fill)
    .height(scene::fill);
```

### 2. 检查其他高频性能坑

- **只变视觉不变尺寸，调 `mark_paint_dirty()`**：自定义控件悬停变色或进度推进时不要误调 `mark_layout_dirty()`。
- **缩放视觉用 `visual::scale`，不要逐帧改 `font_size`**：逐帧改字号会不断触发 HarfBuzz 整形与字形光栅化。
- **一次改多个信号包 `reactive::batch(graph, [&] { ... })`**：在持久回调内使用前先提取 `auto& graph = ui.graph();`，避免中间态反复跑 `Effect`。
- **更新表格单行内容用 `notify_data_changed(RowRange{r, r + 1})`**：不要每次修改字段都调用全量 `notify_reset()`。
- **`TypedItemDelegate::update_typed()` 禁止装新 `Effect` / 订阅**：滚动复用会高频调用它，订阅必须放在 `create_typed()` 中。

---

## 第三步：排查回调悬垂、循环引用与跨线程崩溃

对照下面三组最常见的错误与修正写法：

```cpp
// 1) ❌ 在持久回调（on_click / computed / when）里用 [&] 捕获 BuildContext（ui）、PageContext& 或局部 std::vector
//    ✅ 提前提取长生命周期引用（graph / themes / theme_state / nav），局部容器按值捕获
auto& graph = ui.graph();
auto& themes = ui.theme_manager();
const auto nav = ctx.navigation();
auto btn = ui.make<widget::Button>("跳转").on_click([nav, &themes] {
    (void)themes.toggle_appearance();
    (void)nav.navigate<NextPage>();
});

// 2) ❌ 在控件自身回调里按值捕获指向自己的 shared_ptr（形成引用环、切页不释放）
//    ✅ 使用 std::weak_ptr 捕获再 lock()
auto dialog_weak = std::weak_ptr<widget::Dialog>(dialog);
close_btn->set_on_click([dialog_weak] {
    if (const auto d = dialog_weak.lock()) {
        d->close();
    }
});

// 3) ❌ 在后台线程里直接 signal.set(...) 或修改控件
//    ✅ 通过 ctx.async_scope().run(...) 的第二个回调（UI 线程）或 UiDispatcher::post(...) 更新
```

---

## 第四步：排查待机耗电与高 DPI 模糊

- **保持默认 `FrameMode::on_demand` 与 `GpuPowerPreference::low_power`**：桌面工具不要随手改成 `FrameMode::continuous`。
- **界面静止但 CPU/GPU 仍持续占用**：
  1. 在调试日志里检查 `window.is_idle()` 是否一直为 `false`；
  2. 检查所有自定义 `NanControl::on_process(float dt)` 是否无条件调用了 `request_next_frame()`（稀疏定时任务应改用 `request_wakeup_after_ms(delay_ms)`，空闲或 `reduced_motion()` 启用时应停止请求下一帧）；
  3. 检查是否有永不停止的 `AnimationHost` 循环或高频 `UiDispatcher::post`。
- **高 DPI**：保持默认 `WindowConfig::high_dpi = true`，所有布局都用逻辑像素书写即可，不要手动乘以显示缩放比。

---

## 什么时候不要这样做

- **没有测量数据就盲目手写底层 `NanControl` 或开启 `FrameMode::continuous`**：先用 `NANDINA_PAGE_TIMING` 与 `item_count()` 找到真正热点。
- **修改一个表单项后直接整页 `navigate<SamePage>()` 刷新**：会丢失焦点、滚动位置并放大构建开销；改用细粒度 `Signal` 或 `notify_data_changed()`。

## 常见问题

- **Q：为什么 Debug 构建测出来的切页耗时明显偏慢？**
  A：Debug（`-O0`）下 STL 容器检查与 HarfBuzz 整形开销远高于优化构建；评估真实性能请务必使用 `meson setup build-rel --buildtype=release`。
- **Q：窗口拖动缩放时偶发掉帧怎么排查？**
  A：优先检查是否把大段动态文本或未缓存图片解码绑在了布局尺寸变化路径上，以及是否有昂贵的 `Computed` 在每次事件后全量扫描大数据集合。

## 延伸阅读

- 相关专题：[04 · 数据视图](04_data_views.md)、[05 · 多页面架构](05_app_architecture_and_routing.md)、[06 · 异步任务](06_async_and_loading_states.md)
- 组件参考：[`DataTable`](../components/data_table.md)、[`ListView`](../components/list_view.md)、[`TreeView`](../components/tree_view.md)
- 原理参考：[窗口与应用生命周期](../references/application_and_window.md)、[响应式状态](../references/reactive_state.md)
