# 响应式状态模型

本手册面向使用 NandinaUI 1.0 开发桌面应用的 C++26 开发者，系统说明响应式子系统的**核心调度模型**、**全部核心原语语义与对比**、**事务性批处理**、**`ReactiveScope` 与 `BuildContext` 生命周期保护**、**重入与异常恢复规则**，以及**文本绑定单源契约**。

> 如需从零跟随实例编写第一个响应式页面，可先阅读 [入门指南：用信号驱动界面更新](../getting_started/6_signal_system.md)。

| 头文件 | 命名空间 | 核心符号 |
| --- | --- | --- |
| `<nandina/reactive/reactive.hpp>` | `nandina::reactive` | 伞形头文件，聚合以下全部响应式原语 |
| `<nandina/reactive/graph.hpp>` | `nandina::reactive` | `Graph`、`Graph::DeferredEffects`、`Graph::ReadScope` |
| `<nandina/reactive/signal.hpp>` | `nandina::reactive` | `Signal<T>`、`ReadSignal<T>`、`UniqueSignal<T>` |
| `<nandina/reactive/computed.hpp>` | `nandina::reactive` | `Computed<T>`、`make_computed` |
| `<nandina/reactive/effect.hpp>` | `nandina::reactive` | `Effect`、`EffectScope`、`make_effect` |
| `<nandina/reactive/event.hpp>` | `nandina::reactive` | `Event<Args...>`、`Subscription` |
| `<nandina/reactive/property.hpp>` | `nandina::reactive` | `Property<T>`、`ReadProperty<T>` |
| `<nandina/reactive/batch.hpp>` | `nandina::reactive` | `batch` |
| `<nandina/reactive/scope.hpp>` | `nandina::reactive` | `ReactiveScope` |
| `<nandina/widget/build_context.hpp>` | `nandina::widget` | `BuildContext`（`ui.signal*`、`ui.computed`、`ui.effect`、`ui.bind`、`ui.connect`、`ui.when`、`ui.for_each`、`ui.make`） |
| `<nandina/widget/label.hpp>` | `nandina::widget` | `Label::bind_text`、`unbind_text`、`text_is_bound` |

---

## 1. 核心心智模型：显式 `Graph` 与「推失效 + 拉求值」

### 1.1 为什么没有全局隐式状态

NandinaUI 的响应式内核全部托管在一个显式的 `reactive::Graph` 实例中——不存在进程级或线程局部的全局追踪栈与调度队列。

- 在完整桌面应用中，`NanApplication` 持有单一的 `Graph`，并通过 `BuildContext`（通常命名为 `ui`）透传给所有页面与组件。
- 在业务领域模型测试或独立模块中，你可以直接实例化局部 `reactive::Graph`，不同测试之间天然隔离、互不污染。
- **所有权分工**：
  - `Signal<T>` 由调用方或 `ReactiveScope` 持有；析构时自动向 `Graph` 解绑全部订阅边，因此 **`Signal<T>` 必须在所属 `Graph` 之前析构**。
  - `Computed<T>` 与 `Effect` 的内存由 `Graph` 统一持有（对外提供裸指针或引用句柄），既可以调用 `dispose()` 提前释放，也可交给 `ReactiveScope` / `EffectScope` 或 `Graph` 析构统一回收。
  - `Graph`、`Signal`、`Computed`、`Effect`、`ReactiveScope`、`EffectScope` 与 `Property` 均**不可拷贝、不可移动**，避免悬垂地址与半转移状态。

### 1.2 推失效 + 拉求值（Push Invalidation + Pull Evaluation）

依赖图由两类内部角色构成：**数据源（`Source`）**与**响应者（`Reactor`）**。`Signal` 是纯数据源，`Effect` 是纯响应者，而 **`Computed` 同时兼具两者身份**（订阅上游，同时被下游订阅）。

```mermaid
flowchart LR
    S["Signal&lt;T&gt; (Source)"] -->|"1. set() 推送 dirty 失效"| C["Computed&lt;U&gt; (Reactor + Source)"]
    C -->|"2. 透传 dirty（不立刻重算）"| E["Effect (Reactor)"]
    E -->|"3. flush 时执行，调用 get() 拉取"| C
    C -->|"4. 若 dirty 才重算并缓存"| S
```

这套混合模型带来三个直接的工程收益：

1. **自动且动态的依赖追踪**：`Computed` 与 `Effect` 每次执行前都会**先清空上一次的全部依赖边**，再进入 `Graph` 的读取上下文（`ReadScope`）；执行期间调用的任何 `Signal::get()` 或 `Computed::get()` 都会自动登记双向依赖（单次执行内对同一数据源去重）。如果条件分支从读取 `a` 切换到读取 `b`，旧依赖 `a` 会自动脱钩，后续修改 `a` 不会造成无效重算。
2. **零浪费的惰性派生**：修改 `Signal` 时只沿图推送 `dirty` 标志，**不会立刻执行 `Computed` 的计算函数**。未被任何活跃 `Effect` 或界面读取的 `Computed` 即使上游高频变动也零计算开销；多次读取未变动的 `Computed` 直接命中缓存。
3. **天然无中间态闪烁（Glitch-free）**：对于菱形依赖（`A → B`、`A → C`、`B + C → D`），`A` 更新后推送失效到 `B`、`C`、`D`（幂等去重，下游只入队一次）；当 `Effect` 拉取 `D.get()` 时，调用顺序自然保证先算完最新的 `B` 与 `C` 再算 `D`，界面永远不会短暂看到「新 `B` 配旧 `C`」的撕裂状态。

---

## 2. 核心原语速查与语义对比

### 2.1 一图看懂如何选型

| 原语 | 属于 `Graph`？ | 读写与求值时机 | 典型用途 |
| --- | --- | --- | --- |
| `Signal<T>` | 是（`Source`） | 可写；`set()` 同步写入并推失效 | 可变业务与 UI 状态（计数器、筛选词、当前选中项） |
| `ReadSignal<T>` | 视图（非拥有） | 只读（支持追踪 `get()` 与非追踪 `peek()`） | 向子组件只读暴露状态，不泄漏写权限 |
| `Computed<T>` | 是（`Reactor` + `Source`） | 只读；**惰性求值并缓存** | 派生展示文本、过滤结果、表单校验是否通过 |
| `Effect` | 是（`Reactor`） | 创建即跑一次；依赖变更后由调度队列批量重跑 | 将状态同步到控件属性、日志或外部副作用 |
| `Event<Args...>` | **否** | 多播同步分发；订阅返回 RAII `Subscription` | 一次性动作与通知（按钮点击、表单提交、属性变更事件） |
| `Property<T>` | **否** | 控件侧值容器 + `Apply` 落点 + `changed()` 事件 + 单源绑定 | 控件自身可被绑定又可被显式 setter 覆盖的属性（如 `Label` 文本） |

### 2.2 `Signal<T>` 与 `ReadSignal<T>`

| 方法 | 行为与关键语义 |
| --- | --- |
| `get() -> const T&` | 返回当前值；若处于 `Computed`/`Effect` 执行上下文中，自动登记依赖 |
| `peek() const -> const T&` | 返回当前值，**绝不建立依赖边**（适合调试日志或防止意外自订阅） |
| `set(T new_value)` | 若 `T` 满足 `std::equality_comparable` 且 `value == new_value`，**直接返回不通知**；否则写入新值并通知下游。不满足相等比较的类型每次 `set` 都会保守通知 |
| `update(Fn&& fn)` | 原地调用 `fn(T&)` 修改值后**总是通知**（因无法判断原地修改是否改变了内容）；需要精确抑制无效通知时优先使用 `set()` |
| `as_readonly() -> ReadSignal<T>` | 返回非拥有只读视图；调用方须保证源 `Signal` 的生命周期长于 `ReadSignal` |

### 2.3 `Computed<T>`

| 方法 | 行为与关键语义 |
| --- | --- |
| `make_computed(graph, fn)` / `ui.computed(fn)` | 构造派生值；**构造时不执行 `fn`**，首次读取才求值并缓存 |
| `get() -> const T&` | 在追踪上下文中建立依赖，若当前为 `dirty` 则重算并更新缓存 |
| `peek() -> const T&` | **不建立依赖**，但若当前为 `dirty` **仍会重算**以确保返回最新一致值 |
| `dispose()` | 幂等提前释放并解绑上下游依赖（释放后不可再访问） |

### 2.4 `Effect`、`EffectScope` 与窗口帧提交点

- **独立 `Graph`（单元测试/纯逻辑模式）**：调用 `Signal::set()` 时，若不在 `batch()` 且不在延迟域中，会**立即同步 `flush()`**，写入语句返回时受影响的 `Effect` 已经执行完毕。
- **窗口帧循环（`NanWindow::tick()`）**：每一帧开始时，窗口会通过 `graph.defer_effects()` 进入延迟域，直到固定帧阶段再统一提交：

```mermaid
flowchart LR
    I["input"] --> T["tasks"] --> P["process"] --> TC["tree_commit"] --> PH["physics"]
    PH --> R["reactive（统一 flush 一波 Effect）"]
    R --> A["animation"] --> L["layout / post_layout"] --> S["semantics"] --> D["paint"]
```

这意味着在 `input`、`tasks`、`process`、`physics` 任一阶段写入 `Signal` 时：
- 新值**立刻同步可读**（后续代码调用 `signal.get()` / `computed.get()` 拿到的是最新值）；
- 所有受影响的 `Effect` 会被自动去重合并，统一在 **`FramePhase::reactive`** 阶段跑完一波，紧接着进入动画与布局计算，绝不会因为一帧内多次交互写状态而反复刷新界面。

> **关键细节**：`Effect` 在创建时（`make_effect` / `ui.effect`）总会立即执行一次以建立初始依赖；在窗口帧延迟域内创建新 `Effect`（例如点击按钮触发页面切换并构建新页面）不会丢弃延迟域中已经排队的既有 `Effect`。

`EffectScope` 是一组 `Effect` 的轻量生命周期容器（`add(fn)`、`clear()`、`count()`），析构时整体释放，适合自定义组件管理局部副作用。

### 2.5 `Event<Args...>` 与 `Subscription`

`Event<Args...>` 独立于 `Graph`，用于离散事件的多播同步分发：

- `subscribe(handler)` 返回 move-only 的 `Subscription` 令牌；`Subscription` 析构时自动断开连接，也可手动调用 `disconnect()` 或查询 `connected()`。
- `emit(args...)` 先对当前处理器列表做一份快照，再逐个确认订阅依然有效后调用——因此**在事件回调里断开自己、断开其他订阅者、甚至销毁事件所有者本身都是安全的**（一旦事件所有者销毁，尚未调用的后续处理器会立即停止分发，关联的 `Subscription::connected()` 随之变为 `false`）。

### 2.6 `Property<T>` 与 `ReadProperty<T>`

`Property<T>` 是控件侧的属性适配层，组合了「当前值 + 生效落点 `Apply` + `changed()` 事件 + 单源绑定」：

| 方法 | 行为 |
| --- | --- |
| `get() const -> const T&` | 读取当前值 |
| `set(T value) -> bool` | **先解除当前绑定**（即使写入与当前完全相等的值也会解绑），若值发生变化则先执行 `Apply` 落点、再发出 `changed()` 事件并返回 `true`；若 `Apply` 期间销毁了宿主目标，则跳过 `changed()` 事件 |
| `bind(scope, source)` | 接受 `EffectScope&` 或 `ReactiveScope&`；立即替换旧绑定并拉取一次 `source.get()`，此后自动跟踪源变化并更新属性（内部更新绕过公开 `set()` 而不自解绑） |
| `unbind()` / `is_bound()` | `unbind()` 解除绑定并保留当前值；`is_bound()` 查询当前绑定是否仍然有效（若承载绑定的作用域被清空，`is_bound()` 自动返回 `false`） |
| `changed()` / `as_readonly()` | 访问变更事件 `Event<const T&>`，或导出只读视图 `ReadProperty<T>`（支持 `get()`、`is_bound()`、`observe(handler)`） |

---

## 3. `batch(...)` 事务性合并通知

当你需要在一次业务操作中连续修改多个相关 `Signal`（例如同时更新筛选条件、页码与排序方式，或同时设置起点与终点坐标），应使用 `reactive::batch(graph, fn)` 将它们包裹为一个事务：

```cpp
#include <nandina/reactive/reactive.hpp>

void reset_filters(
    nandina::reactive::Graph& graph,
    nandina::reactive::Signal<std::string>& keyword,
    nandina::reactive::Signal<int>& page,
    nandina::reactive::Signal<bool>& only_active
) {
    nandina::reactive::batch(graph, [&] {
        keyword.set("");
        page.set(1);
        only_active.set(false);
    });
    // 三个 signal 在块内同步完成写入，所有依赖它们的 Effect 只在退出最外层 batch 时统一刷新一次。
}
```

- **嵌套支持**：`batch()` 内部可继续嵌套 `batch()`，只有最外层退出时才触发 `flush()`（若当时外层正处于窗口帧的 `defer_effects()` 延迟域内，则交由帧内 `FramePhase::reactive` 统一提交）。
- **异常安全**：即使 `fn()` 抛出异常，`batch()` 依然保证调用 `end_batch()` 退出批量模式并刷新已写入的值；若批体和刷新双双抛异常，优先向调用方传播批体中的原始异常，绝不会让 `Graph` 卡死在批量模式。

---

## 4. `ReactiveScope` 与 `BuildContext` 绑定生命周期

在实际应用中，页面会切换、条件分支会隐藏、列表项会被删除或回收。手动逐一 `dispose()` 每个 `Computed`/`Effect` 或保存每个 `Subscription` 既繁琐又极易遗漏。NandinaUI 通过 **`ReactiveScope`** 与 **`BuildContext`** 将响应式资源与页面/组件生命周期严密绑定。

### 4.1 `ReactiveScope` 的五类托管资源与严格清理顺序

`reactive::ReactiveScope` 托管五类资源，并在 `clear()` 或析构时按**刻意设计的安全逆序**拆除：

1. **代际失效**：先释放 `lifetime_`（使所有通过 `lifetime()` 导出的 `std::weak_ptr<void>` 守卫立刻过期）；
2. **断开外部事件订阅**（`subscriptions_`）：防止拆除后续资源时外部事件重入当前作用域；
3. **释放 `Effect`**（`effects_`）：停止全部副作用；
4. **释放 `Computed`**（`computeds_`）：解绑全部派生节点；
5. **销毁托管服务**（`own<T>(args...)` 注册的非响应式服务）：服务析构时可安全注销外部观察者，且此时它引用的作用域信号仍存活；
6. **释放 `Signal`**（`signals_`）：最后释放数据源，保证不存在任何悬挂的下游边。

调用 `clear()` 会在清理完成后生成一个**新代际**以便复用该作用域；析构时直接终止不再续期。

### 4.2 `BuildContext`（`ui`）绑定与生命周期入口

页面构建函数收到的 `widget::BuildContext ui` 是一个轻量、非拥有服务视图，封装了 `Graph`、当前 `ReactiveScope`、回调守卫作用域、主题管理器、资源管理器、浮层宿主与拖拽服务：

| `BuildContext` 方法 | 归属与生命周期 | 说明 |
| --- | --- | --- |
| `ui.signal<T>(args...)` / `ui.signal_value(val)` | 当前 `scope` | 创建作用域托管的 `Signal<T>&` |
| `ui.computed(fn)` | 当前 `scope` | 创建作用域托管的 `Computed<T>&` |
| `ui.effect(fn)` | 当前 `scope` | 创建作用域托管的 `Effect&`（立即执行一次） |
| `ui.connect(event, handler)` | 当前 `scope` | 订阅 `Event`，作用域清理时自动断开 |
| `ui.bind(target, setter, source)` | 当前 `scope` | 将数据源绑定到控件普通 setter（内部以 `std::weak_ptr<Node>` 弱持目标，不反向延长离树控件寿命；针对 `&Label::set_text` 自动走单源 `bind_text`） |
| `ui.bind(target, visual_path, source)` / `builder.bind(path, source)` | 当前 `scope` | 将数据源绑定到类型化视觉属性路径（支持编译期 `property::Writable` 检查） |
| `ui.when(source, when_true[, when_false])` | 独立分支 `scope` | 声明式条件区域（`IfRegion`）；分支切换或离树时自动清理旧分支的专属 `ReactiveScope` |
| `ui.for_each(source, key_fn, create_fn[, update_fn])` | 按 key 独立 `scope` | 带键列表区域（`ForEach`）；每个 key 拥有独立控件实例与 `ReactiveScope`，重排保留焦点与输入态，移除自动清理 |
| `ui.make<CustomNode>(args...)` | 独立组件 `scope` | 构造自定义组件时自动分配专属 `ReactiveScope`，并通过 `shared_ptr` 自定义删除器保证**先 `scope->clear()` 再 `delete node`** |
| `ui.theme_state()` / `ui.theme_selection()` / `ui.theme_catalog()` / `ui.on_theme_change(...)` | 页面回调作用域 | 只读主题响应式投影与事件订阅，随页面作用域自动注销 |

### 4.3 `NodeBuilder::guard_callbacks` 与双作用域保护

通过 `BuildContext` 创建的每一个 `NodeBuilder` 都会自动执行两件事：

- `builder.bind_scope(ui.scope())`：让 `.bind(path, source)` 与 `.anchor_to(source)` 把绑定 `Effect` 注册到当前构建作用域（如条件分支或列表项自身的子作用域）。
- `builder.guard_callbacks(callback_scope.lifetime())`：为通过构建器安装的交互回调（如 `.on_click(...)`、`.on_change(...)`、`.value_formatter(...)`）自动包裹一层代际守卫——回调触发前先检查 `lifetime.expired()`，若所属页面或作用域已清理则直接安全返回。

这解释了为什么**页面离开、条件分支卸载或虚拟化单元格回收后不会出现悬垂引用**：
- 当 `ui.with_scope(sub_scope)` 创建派生上下文（如 `ui.when` 分支或 `ui.for_each` 条目）时，只替换数据绑定的 `scope_`，同时保留页面级的 `callback_scope_`；
- 离开页面时，页面 `ReactiveScope` 先令 `lifetime()` 失效，再按顺序清理全部绑定与信号——即便某个控件的 `shared_ptr` 因正在事件派发栈中或被动画/外层代码短暂保活，其回调也已提前失活，绝不会访问到已销毁的页面信号。

```cpp
// 完整示例：页面作用域状态、派生值、条件区域与自动守卫回调
auto build_counter_page(nandina::widget::BuildContext ui)
    -> std::shared_ptr<nandina::scene::NanControl> {
    using namespace nandina::widget::authoring;

    auto& count = ui.signal<int>(0);
    auto& summary = ui.computed([&count] {
        return "当前计数：" + std::to_string(count.get());
    });
    auto& is_positive = ui.computed([&count] {
        return count.get() > 0;
    });

    return ui.column(
                 // Label 自动通过 bind_text 绑定到页面作用域的 Computed
                 ui.make<nandina::widget::Label>(summary)
                     .typography_role(nandina::theme::TypographyRole::title),
                 ui.row(
                       // 回调由 BuildContext 的 guard_callbacks 自动守卫，离页后安全失活
                       ui.make<nandina::widget::Button>("加 1")
                           .on_click([&count] { count.set(count.peek() + 1); }),
                       ui.make<nandina::widget::Button>("清零")
                           .treatment(nandina::theme::ButtonTreatment::outlined)
                           .on_click([&count] { count.set(0); })
                   )
                     .gap(8.0F),
                 // 条件区域：当 is_positive 变为 false 时，分支内全部子绑定自动清理
                 ui.when(
                     is_positive,
                     [](nandina::widget::BuildContext branch_ui) {
                         return branch_ui.make<nandina::widget::Badge>("已激活");
                     }
                 )
             )
        .gap(12.0F)
        .build();
}
```

---

## 5. 重入、异常恢复与防循环引用铁律

### 5.1 重入与级联保护

- **单波单次执行**：一次 `flush()` 波次内，每个 `Effect` 最多运行一次。如果某个 `Effect` 在执行期间写入了自身依赖的 `Signal` 导致再次失效，它不会被无限同步重入，而是进入下一波待执行队列（`next_pending_`），避免自反馈死循环锁死 UI 线程。
- **级联熔断上限**：单次 `flush()` 执行总数达到 `10'000` 次时，抛出 `std::runtime_error("reactive effect cascade exceeded flush limit")`。
- **递归 `Computed` 检测**：`Computed` 直接或间接读取正在求值中的自身时，立即抛出 `std::logic_error("recursive computed read")`；求值期间自身被 `dispose()` 则抛出 `std::logic_error("computed disposed during evaluation")`。
- **`Computed` 内的意外写入**：规范写法不应在 `Computed` 中写入 `Signal`；若确实发生，其引起的同步刷新会被推迟到最外层 `Computed` 求值完成后再执行（不会破坏外层 `batch` 或帧延迟域的提交点）。
- **执行中自释放安全**：`Graph` 在运行 `Effect` 与重算 `Computed` 期间会通过临时 `std::shared_ptr` 保活当前节点，因此回调内安全调用 `dispose()` 或清理所属作用域不会导致立即 use-after-free，当前回调可安全返回且后续读取不再建边。

### 5.2 异常恢复保证

| 异常发生位置 | 框架恢复行为 |
| --- | --- |
| `make_effect` / `ui.effect` 首次执行抛异常 | 自动撤销作用域登记并 `dispose()` 该 `Effect`，再原样传播异常，绝不残留僵尸订阅（不回滚回调已造成的外部副作用） |
| `Computed` 求值抛异常 | 恢复为 `dirty` 状态并保留本次已读依赖，下次 `get()` / `peek()` 自动重试 |
| `flush()` 期间某个 `Effect` 抛异常 | 清空剩余待执行队列、复位全部 `in_queue` 与 `flushing_` 标志，并重新武装中间 `Computed` 的传播状态（`rearm_after_failure`），然后向上传播异常；调度器保持健康，后续写入仍可正常唤醒订阅者 |
| `batch()` 批体抛异常 | 仍退出批量模式并刷新已写入的值；若刷新也抛异常，优先保留并传播批体异常 |

### 5.3 单线程铁律

`nandina::reactive` 全部实现均无互斥锁与原子同步，**严格假定在 UI 主线程内顺序调用**。严禁在后台工作线程直接调用 `Signal::set()` / `update()` 或触发 `Event::emit()`；异步任务完成后请通过应用层的 UI 线程派发机制（如 `NanApplication::dispatcher()`）切回主线程，再更新信号。

### 5.4 防循环引用与悬垂引用的五条铁律

1. **严禁在控件回调或 `Effect` 中按值强捕获控件自身的 `std::shared_ptr`**
   否则会构成 `Control → callback / Effect → shared_ptr<Control>` 的强引用环，控件永远无法析构。请捕获 `std::weak_ptr<T>`，或直接使用内置弱引用的 `ui.bind(...)`。

   ```cpp
   // ❌ 强引用环：btn 持有 on_click，lambda 又按值强持有 btn
   auto btn = ui.make<nandina::widget::Button>("提交").build();
   btn->set_on_click([btn] { btn->set_disabled(true); }); // 内存泄漏！

   // ✅ 弱捕获：不延长控件生命，控件离树回收后自动失效
   btn->set_on_click([weak = std::weak_ptr(btn)] {
       if (auto self = weak.lock()) {
           self->set_disabled(true);
       }
   });
   ```

2. **严禁在异步回调或长寿命闭包中按值/按引用保存 `BuildContext`**
   `BuildContext` 只是构建期临时传递的轻量非拥有视图，构建函数返回后其内部指针可能不再指向有效构建态。回调中应直接捕获托管在 `ReactiveScope` 中的信号引用（且确保通过 `BuildContext` 构建以获得 `guard_callbacks` 守卫）或所需数据的所有权副本。

3. **严禁让长寿命作用域的 `Effect` 引用短寿命局部 `Signal`**
   允许「子作用域（如 `ui.when` 分支）的 `Effect` 读取父作用域/页面级的 `Signal`」（因为子作用域总是先于父作用域清理）；严禁反向操作（例如在页面 `ui.effect` 里引用函数栈上局部变量或某个条件分支内部的 `Signal`）。

4. **手写类同时持有 `Graph` 与 `Signal` 时，`Graph` 必须先于 `Signal` 声明**
   C++ 按成员声明的逆序析构；把 `Graph` 放在前面、`Signal` 放在后面，才能确保 `Signal` 先析构并安全向 `Graph` 解绑。更推荐直接把动态状态交给 `ReactiveScope` 托管。

5. **仅需读当前值而不想建立订阅时，显式使用 `peek()`**
   在 `Effect` 中做日志记录、或根据旧值计算新值（如 `count.set(count.peek() + 1)`）时，用 `peek()` 可清晰表达「不依赖该信号」，避免意外自触发波次。

---

## 6. 文本绑定单源契约（`Label`）

`widget::Label` 继承自 `primitives::Text`，其文本存储于 `primitives::Text::text_property()`（类型为 `reactive::Property<std::string>`）。NandinaUI 1.0 对 `Label` 的响应式文本确立了清晰的**单源覆盖契约**，避免「既绑定了信号又手动 `set_text()` 导致下次刷新把手动文本冲掉」的隐蔽 Bug。

### 6.1 四种绑定入口统一落点

| 写法 | 绑定归属的作用域 | 何时自动停止更新 |
| --- | --- | --- |
| `ui.make<widget::Label>(source)`（**推荐**） | 当前 `BuildContext` 作用域 | 页面/分支 `ReactiveScope` 清理，或 `Label` 退出场景树，或被新绑定/显式 `set_text` 替代 |
| `ui.bind(label, &widget::Label::set_text, source)` | 当前 `BuildContext` 作用域 | 同上（`BuildContext::bind` 编译期识别 `&Label::set_text` 并自动转调 `bind_text`） |
| `label->bind_text(scope, source)` | 指定的 `ReactiveScope` | 同上 |
| `label->bind_text(source)` | `Label` 自身的 `EffectScope` | `Label` 退出场景树（`on_exit_tree()`）或自身销毁，或被替代 |

> 以上所有入口均要求 `source.get()` 可转换为 `const std::string&`（适用于 `Signal<std::string>`、`ReadSignal<std::string>`、`Computed<std::string>`），且绑定后立刻同步一次初始值。

### 6.2 单源替代与显式写入规则

```cpp
auto& status = ui.signal<std::string>("准备就绪");
auto label = ui.make<nandina::widget::Label>(status).build();

// 1. 信号驱动阶段：label->text_is_bound() == true
status.set("同步中..."); // label->text() 变为 "同步中..."

// 2. 显式写入接管：set_text() 立即解除旧绑定（即使写入的文本与当前值完全相同也会解绑！）
label->set_text("已手动锁定");
// 此时 label->text_is_bound() == false

// 3. 原信号再变更不会覆盖手动写入的文本
status.set("后台完成"); // label->text() 仍为 "已手动锁定"

// 4. 如需仅断开同步但保留当前文本，直接调用 unbind_text()
// label->unbind_text();

// 5. 随时可以重新 bind_text() 切换到新源
label->bind_text(ui.scope(), status); // 立刻拉取 "后台完成"，text_is_bound() 恢复为 true
```

### 6.3 适用边界说明

上述「显式 setter 自动解除绑定」契约**专属于基于 `Property<T>` 实现的属性（典型代表即 `Label::text_property()`）**。对于其他通过 `ui.bind(widget, &Widget::set_foo, source)` 或 `ui.bind(widget, visual::..., source)` 安装的通用 `Effect` 绑定，它们本质上是作用域内的普通 `Effect`——手动调用一次 `widget->set_foo(...)` 不会取消该 `Effect`，上游信号下次变化时仍会覆盖为最新派生值。需要单源控制其他控件状态时，应统一改为修改上游 `Signal`，让界面始终成为状态的单一投影。

---

## 相关文档

- [布局与尺寸模型](layout_and_constraints.md) —— 了解 `FramePhase::reactive` 之后的布局阶段与 `AnchorCanvas` 响应式锚点
- [入门指南：用信号驱动界面更新](../getting_started/6_signal_system.md) —— 循序渐进的响应式界面上手教程
- [Label 组件参考](../components/label.md) —— 排版角色、颜色令牌与文本绑定详情
- [DataTable](../components/data_table.md) / [ListView](../components/list_view.md) / [TreeView](../components/tree_view.md) —— 虚拟化数据视图与单元格回收模型
- [参考手册索引](README.md)
