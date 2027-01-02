# 异步任务、后台线程与加载反馈

耗时超过几毫秒的磁盘扫描、网络请求或数据聚合放到 UI 线程会立刻卡死窗口；裸开 `std::thread` 又很容易在页面切走后访问已销毁的 `Signal`。本篇给出 1.0 推荐的异步标准写法：`PageContext::async_scope()` + 四态界面反馈。

## 你会学到

- 遵守 UI 线程边界：后台线程只算纯值结果，经 `AsyncScope` 完成回调或 `UiDispatcher::post` 回写 `Signal`。
- 用 `ctx.async_scope().run(work, completion)` 发起可取消、带代际去重的后台任务。
- 组合 `Skeleton`、`Spinner`、`ProgressBar`、`EmptyState` 与 `Alert` 搭建「加载 / 有数据 / 空结果 / 错误重试」四态闭环。

## 开始之前

- 建议先阅读：[用信号驱动界面更新](../getting_started/6_signal_system.md)、[05 · 组织多页面应用与状态分层](05_app_architecture_and_routing.md)
- 涉及组件：[`Skeleton`](../components/skeleton.md)、[`Spinner`](../components/spinner.md)、[`ProgressBar`](../components/progress_bar.md)、[`EmptyState`](../components/empty_state.md)、[`Alert`](../components/alert.md)、[`Button`](../components/button.md)
- 原理延伸：[窗口与应用生命周期](../references/application_and_window.md)、[响应式状态](../references/reactive_state.md)

---

## 第一步：建立显式四态状态机

在 `Page::build(app::PageContext& ctx)` 里明确建模状态枚举与页面级信号，并缓存一份 `ui.scope().lifetime()` 令牌（供后台回报进度时安全判活）：

```cpp
enum class LoadState { idle, loading, ready, empty, error };

const auto ui = ctx.ui();
auto& graph = ctx.graph(); // Graph 存活于 NanApplication 上，持久回调中安全按引用捕获
auto& async = ctx.async_scope();
auto& dispatcher = ctx.dispatcher();

auto& state = ui.signal<LoadState>(LoadState::idle);
auto& progress = ui.signal<float>(0.0F);
auto& items = ui.signal<std::vector<std::string>>();
auto& error_message = ui.signal<std::string>("");
auto scope_lifetime = ui.scope().lifetime();
```

---

## 第二步：用 `AsyncScope::run` 执行后台任务与节流进度回报

- 第一个 lambda（`work`）跑在后台线程池，轮询 `token.stop_requested()` 支持取消；
- 第二个 lambda（`completion`）自动切回 UI 线程，接收 `std::expected<Result, std::exception_ptr>`；
- 再次调用 `async.run(...)` 会自动取消前一代任务并丢弃旧回调，彻底避免“旧请求晚到覆盖新结果”；离开页面时同样自动取消。

```cpp
auto start_load = [&graph, &async, &dispatcher, &state, &progress, &items, &error_message, scope_lifetime]() {
    reactive::batch(graph, [&] {
        state.set(LoadState::loading);
        progress.set(0.0F);
        error_message.set("");
    });

    async.run(
        [&dispatcher, &progress, scope_lifetime](
            app::CancellationToken token
        ) -> std::vector<std::string> {
            // 后台线程：按步长节流回报进度，切勿在每字节循环里高频 post
            constexpr int kSteps = 10;
            for (int step = 1; step <= kSteps; ++step) {
                if (token.stop_requested()) {
                    return {};
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(80));
                const float ratio = static_cast<float>(step) / static_cast<float>(kSteps);
                (void)dispatcher.post([scope_lifetime, token, &progress, ratio] {
                    // 同时检查页面存活与当前任务未被取消/覆写，避免过期进度回写
                    if (!scope_lifetime.expired() && !token.stop_requested()) {
                        progress.set(ratio);
                    }
                });
            }
            return {"构建产物 #1042", "构建产物 #1043", "构建产物 #1044"};
        },
        [&state, &items, &error_message](std::expected<std::vector<std::string>, std::exception_ptr> outcome) {
            // 已回到 UI 线程：直接更新 Signal
            if (!outcome) {
                try {
                    std::rethrow_exception(outcome.error());
                } catch (const std::exception& ex) {
                    error_message.set(ex.what());
                } catch (...) {
                    error_message.set("发生未知后台错误");
                }
                state.set(LoadState::error);
                return;
            }
            if (outcome->empty()) {
                items.set({});
                state.set(LoadState::empty);
                return;
            }
            items.set(std::move(*outcome));
            state.set(LoadState::ready);
        }
    );
};

// 用户主动取消：
auto cancel_load = [&async, &state] {
    async.clear();
    state.set(LoadState::idle);
};
```

---

## 第三步：组装四态反馈界面

用 `ui.computed(...)` 派生各状态布尔信号，配合 `ui.when(...)` 分别展示加载态（`Spinner` + `ProgressBar` + `Skeleton`）、成功列表、空态（`EmptyState`）和错误重试（`Alert` + 重试按钮）：

```cpp
auto& is_loading = ui.computed([&state] { return state.get() == LoadState::loading; });
auto& is_ready = ui.computed([&state] { return state.get() == LoadState::ready; });
auto& is_empty = ui.computed([&state] { return state.get() == LoadState::empty; });
auto& is_error = ui.computed([&state] { return state.get() == LoadState::error; });

auto loading_view = ui.when(is_loading, [&progress](widget::BuildContext b) {
    return b.make<widget::Card>().width(scene::fill).child(
        b.column(
            b.row(b.make<widget::Spinner>(), b.make<widget::Label>("正在加载…")).gap(10.0F),
            b.make<widget::ProgressBar>(progress).width(scene::fill),
            b.make<widget::Skeleton>(widget::SkeletonVariant::text, 3).width(scene::fill)
        ).width(scene::fill).gap(12.0F)
    );
});

auto empty_view = ui.when(is_empty, [](widget::BuildContext b) {
    return b.make<widget::EmptyState>(
        "没有找到符合条件的记录",
        "尝试调整条件或点击重新拉取。"
    ).width(scene::fill);
});

auto error_view = ui.when(is_error, [&error_message, start_load](widget::BuildContext b) {
    return b.column(
        b.make<widget::Alert>(theme::AlertTone::error, "拉取失败", error_message.peek())
            .width(scene::fill),
        b.make<widget::Button>("重试").tone(theme::ButtonTone::primary).on_click(start_load)
    ).width(scene::fill).gap(10.0F);
});
```

---

## 完整可运行示例

包含成功、空结果、网络异常三种模拟场景，以及进度条实时更新、取消与一键重试的完整工程：

- 源码：[`guides/06_async_and_loading_states/main.cpp`](https://github.com/CvRain/NandinaExample/tree/main/guides/06_async_and_loading_states)
- 本地编译运行：

```bash
meson compile -C buildDir guide_06_async_and_loading_states
./buildDir/guides/06_async_and_loading_states/guide_06_async_and_loading_states
```

---

## 什么时候不要这样做

- **在后台线程里直接调用 `signal.set(...)` 或操作控件**：响应式图与场景树都不是线程安全的，所有 UI 读写必须回到 `completion` 或 `UiDispatcher::post(...)`。
- **在页面里手写 `std::thread(...).detach()`**：页面销毁后脱离线程仍可能访问悬空指针；务必优先使用 `ctx.async_scope()`。
- **在后台紧凑循环里每次迭代都 `dispatcher.post(...)`**：会淹没 UI 队列造成掉帧；按 50~100 ms 间隔或 ≥1% 步长节流回报即可。
- **把两条需要并行且互不取消的请求塞进同一个 `AsyncScope`**：单个 `AsyncScope` 遵循“新任务顶掉旧任务”语义；需要独立并发通道时，创建独立的 `app::AsyncScope(ctx.dispatcher(), executor)` 实例即可。

## 常见问题

- **Q：页面离开后，`work` 里的后台计算会被强行杀掉吗？**
  A：不会强杀线程，而是协作式取消：`AsyncScope` 会立即置位 `token.stop_requested()` 并确保 `completion` 不再执行；在长循环中检查 `stop_requested()` 即可干净退出。
- **Q：`work` 抛出异常会导致程序崩溃吗？**
  A：不会。`AsyncScope::run` 会捕获异常并以 `std::unexpected(std::current_exception())` 交回 UI 线程的 `completion` 统一处理。
- **Q：窗口处于 `FrameMode::on_demand` 低功耗休眠时，后台完成能立刻刷新画面吗？**
  A：可以。`UiDispatcher::post(...)` 会自动唤醒处于事件等待中的窗口主循环。

## 延伸阅读

- 综合案例：[案例 1 · 用户登录与注册页](case_auth_flow.md)
- 相关专题：[05 · 组织多页面应用与状态分层](05_app_architecture_and_routing.md)、[11 · 性能诊断与常见排错清单](11_troubleshooting_and_performance.md)
- 组件参考：[`Skeleton`](../components/skeleton.md)、[`Spinner`](../components/spinner.md)、[`ProgressBar`](../components/progress_bar.md)、[`EmptyState`](../components/empty_state.md)、[`Alert`](../components/alert.md)
- 原理参考：[窗口与应用生命周期](../references/application_and_window.md)、[响应式状态](../references/reactive_state.md)
