# 异步任务、后台线程与加载反馈

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与避坑提要；示例代码与正文由维护者补充后协作完善。

<!-- 导语：任何耗时超过几毫秒的磁盘扫描、网络请求或数据聚合如果直接跑在 UI 线程，都会让窗口失去响应；而裸开 `std::thread` 又很容易在页面切换或窗口关闭后触发悬垂写入。 -->

## 你会学到

- 理解 `BackgroundExecutor`（后台线程池）与 `UiDispatcher`（UI 线程任务队列）的线程边界，绝不在后台线程触碰控件或 `Signal`。
- 用 `PageContext::async_scope()`（`app::AsyncScope`）与 `app::CancellationToken` 发起可取消、带代际去重的异步任务，并在页面离场时自动取消。
- 用明确的状态机（`idle` / `loading` / `ready` / `empty` / `error`）驱动 `Skeleton`、`Spinner`、`ProgressBar`、`EmptyState` 与 `Alert` 组成完整的加载反馈闭环。

## 开始之前

- 建议先阅读：[用信号驱动界面更新](../getting_started/6_signal_system.md)、[组织多页面应用与状态分层](05_app_architecture_and_routing.md)
- 涉及组件：[`Skeleton`](../components/skeleton.md)、[`Spinner`](../components/spinner.md)、[`ProgressBar`](../components/progress_bar.md)、[`EmptyState`](../components/empty_state.md)、[`Alert`](../components/alert.md)、[`Button`](../components/button.md)
- 相关原理：[窗口与应用生命周期](../references/application_and_window.md)、[响应式状态](../references/reactive_state.md)

## 第一步：守住 UI 线程边界并建立异步状态机

- NandinaUI 的场景树、`Signal`、`ThemeManager` 与所有控件均绑定在 UI 线程；后台工作只应处理纯数据（值拷贝/共享不可变数据），完成后由 `UiDispatcher::post(...)` 回到 UI 线程更新状态（窗口处于 `FrameMode::on_demand` 休眠时会自动被唤醒）。
- 在页面中定义明确的异步状态枚举与结果 `Signal`（例如 `LoadState { loading, ready, empty, error }`、错误文案、数据列表或进度值），把“加载中 / 成功有数据 / 成功但为空 / 失败可重试”四种界面状态显式建模。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 定义 LoadState 枚举与页面级 Signal（state / items / error_message / progress），
// 说明后台任务只产出纯值结果 std::expected<Result, std::exception_ptr>。
```

## 第二步：用 `AsyncScope::run` 发起可取消的后台任务

- 在页面中获取 `auto& async = ctx.async_scope();`，调用 `async.run(work, completion)`：
  - `work` 接收 `app::CancellationToken token` 并在 `BackgroundExecutor` 线程执行；长循环中应定期检查 `token.stop_requested()` 尽早退出。
  - `completion` 在 UI 线程接收 `std::expected<Result, std::exception_ptr> outcome`，可以直接安全写入 `Signal` 触发界面更新。
- 连续发起新请求（如搜索防抖或点击刷新）时，`AsyncScope::run` 会自动向旧一代任务发取消信号并丢弃过期的 UI 回调，避免“旧请求晚到覆盖新结果”的竞态。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示 ctx.async_scope().run(
//   [query](app::CancellationToken token) -> SearchResult { ... },
//   [&state, &items, &error](std::expected<SearchResult, std::exception_ptr> outcome) { ... }
// );
```

## 第三步：组装四态反馈界面（加载、进度、空态与错误重试）

- **首次加载**：用 [`Skeleton`](../components/skeleton.md) 模拟目标版式轮廓，减少数据到达时的布局跳动；局部按钮提交或轻量刷新用 [`Spinner`](../components/spinner.md)。
- **可量化长任务**（导出、扫描、下载）：后台通过 `UiDispatcher::post(...)` 节流回报进度（切勿每次迭代都高频投递），界面用 [`ProgressBar`](../components/progress_bar.md) 展示百分比并提供调用 `async.clear()` 的取消按钮。
- **空态与错误态**：结果为空时展示 [`EmptyState`](../components/empty_state.md) 引导操作；`!outcome` 时解包 `outcome.error()` 并用 [`Alert`](../components/alert.md) + 重试按钮允许用户一键重新加载。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 使用 ui.when(...) 或状态切换逻辑组合 Skeleton / ProgressBar / EmptyState / Alert
// 与正常数据视图，演示“重试”与“取消”按钮联动。
```

## 完整示例

<!-- TODO: 补充一个带模拟耗时加载、取消、失败重试与结果展示的完整页面示例，或链接至 NandinaExample。 -->

## 什么时候不要这样做

- **在 `BackgroundExecutor` 线程里直接调用 `signal.set(...)` 或修改控件属性**：响应式图与场景树都不是线程安全的，直接跨线程写入会导致数据竞争或崩溃；务必经 `AsyncScope` 回调或 `UiDispatcher::post(...)` 切回 UI 线程。
- **在 `Page` 内自己 `std::thread(...).detach()` 而不绑定 `AsyncScope`**：页面切换或窗口关闭后，分离线程仍可能访问已销毁的 `Signal` / `Graph`；`PageContext::async_scope()` 会在页面退役时自动取消并屏蔽旧回调。
- **在后台高频循环里对每个字节/每条记录都调用 `UiDispatcher::post(...)` 更新 `ProgressBar`**：海量 UI 任务会淹没事件队列并引发高频重绘；应按时间间隔（如每 50~100ms）或进度步长（如变化 ≥1%）节流汇报。
- **需要同时并行运行多个互不取消的独立任务却全部塞进同一个 `AsyncScope`**：单个 `AsyncScope::run` 遵循“最新一代取消前一代”语义；若页面需要多条独立异步通道（例如同时拉取用户信息与公告列表），请为各自独立任务维护独立的 `app::AsyncScope(ctx.dispatcher(), executor)` 实例并纳入页面生命周期管理。

## 常见问题

- **Q：页面离开后，`work` 回调里的后台计算会立刻被强行杀死吗？**
  A：<!-- TODO: 说明协作式取消语义：`AsyncScope` 会置位 `CancellationToken::stop_requested()` 并确保 `completion` 不再执行，但 `work` 本身需主动轮询 `stop_requested()` 才能提前结束。 -->
- **Q：`work` 抛出异常时会导致整个应用崩溃吗？**
  A：<!-- TODO: 说明 `AsyncScope::run` 会捕获 `work` 的异常并封装为 `std::unexpected(std::current_exception())` 交给 UI 线程的 `completion`，不会跨线程终止进程。 -->
- **Q：窗口处于 `FrameMode::on_demand` 低功耗休眠时，后台任务完成后界面会立即刷新吗？**
  A：<!-- TODO: 说明 `NanWindow` 通过 `UiDispatcher::set_wake_callback(...)` 接入平台事件唤醒机制，后台 `post` 会立刻唤醒主循环。 -->

## 延伸阅读

- 相关专题：[组织多页面应用与状态分层](05_app_architecture_and_routing.md)、[构建高性能数据列表、表格与树](04_data_views.md)
- 组件参考：[`Skeleton`](../components/skeleton.md)、[`Spinner`](../components/spinner.md)、[`ProgressBar`](../components/progress_bar.md)、[`EmptyState`](../components/empty_state.md)、[`Alert`](../components/alert.md)
- 原理参考：[窗口与应用生命周期](../references/application_and_window.md)、[响应式状态](../references/reactive_state.md)
