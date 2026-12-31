# 用信号驱动界面更新

上一章我们已经搭好了计数器界面的完整布局，但点击 `-1`、`+1`、`-5`、`+5`、`OK` 和 `Reset` 时界面还不会有任何反应。如果每次状态变化都要把控件指针传进各个回调、手动逐个调用 `set_text()` / `set_disabled()` / `set_treatment()`，界面稍微复杂一点就会迅速变得难以维护。

NandinaUI 的响应式系统把“状态是什么”与“界面如何展示状态”解耦开来：`Signal` 保存可变源状态，`Computed` 从其他状态惰性派生新结果，`Effect` 在依赖变化时运行副作用，而声明式属性绑定则自动把最新状态同步到控件上。

本章直接延续第 5 章的计数器布局，接入响应式信号，让它成为一个真正可交互、可锁定、可复位的完整页面，同时讲清楚响应式开发中最关键的写法差异与生命周期规则。

## 本章目标

- 使用 `ui.signal<T>(...)` / `ui.signal_value(...)` 在页面作用域中创建状态。
- 掌握 `get()`、`peek()`、`set()`、`update()` 与 `reactive::batch(...)` 多种读写和更新方式。
- 使用 `ui.computed(...)` 创建惰性缓存的派生值（如显示文本、取反布尔值与动态按钮样式）。
- 直接将 `Signal` / `Computed` 传给 `.text(...)`、`.disabled(...)`、`.treatment(...)` 等控件 DSL 属性，告别手动改控件指针。
- 彻底分清“传信号本身”、“传 `.get()` 快照”与“`.configure(...)`”的差别，并理解 `Graph`、`ReactiveScope` 与 `BuildContext` 的所有权关系。

> 本章聚焦**页面内局部状态**；如何在多页面切换之间保留并共享应用级状态（`NanStore`），会在 [下一章：页面、路由与常驻框架](7_page_and_navigation.md) 中展开。

---

## 1. 核心心智模型：状态流向界面，而不是按钮互相改指针

在命令式写法里，点一下 `OK` 按钮，你往往要把另外四个按钮的指针都捕获进 `ok_button` 的回调里，再挨个 `set_disabled(true)`、`set_treatment(...)`；一旦新增第五个按钮，就得回头改 `OK` 和 `Reset` 两处回调。

在响应式模型中，数据始终单向流动：

```text
用户点击按钮 ──▶ 修改源状态 (Signal)
                      │
                      ▼
               派生状态 (Computed，按需重算并缓存)
                      │
        ┌─────────────┴─────────────┐
        ▼                           ▼
  控件 DSL 属性绑定            副作用 (Effect)
(.text / .disabled / .treatment)  (写日志、发通知等)
```

按钮回调**只关心修改状态本身**，界面上的每一个控件**只关心声明自己依赖哪些状态**。四个核心角色的分工如下：

| 概念 | 创建方式 | 职责与特性 |
| --- | --- | --- |
| `Signal<T>` | `ui.signal<T>(...)` / `ui.signal_value(v)` | 可写源状态；通过 `set()` / `update()` 修改，值变化时通知下游 |
| `Computed<T>` | `ui.computed([&] { ... })` | 惰性派生值；仅在被读取且上游变脏时重算，结果自动缓存 |
| 控件属性绑定 | `.text(src)` / `.disabled(src)` / `.treatment(src)` 等 | 底层自动挂接作用域内 `effect`，状态变化时自动把最新值写回控件 |
| `Effect` | `ui.effect([&] { ... })` | 响应式副作用；首次立即执行并自动收集依赖，此后任一依赖变化都会重新执行 |

---

## 2. 声明源状态与派生值：`signal` 与 `computed`

回顾第 5 章的计数器界面，它真正需要维护的**最小源状态**其实只有两个：
1. 当前计数值 `value`（初始为 `114`）；
2. 当前是否处于锁定状态 `locked`（初始为 `false`，点 `OK` 锁定、点 `Reset` 解锁）。

其余信息——比如卡片里要显示的文字 `"114"`、以及按钮在锁定态下要切成的视觉风格——都可以从这两个源状态**派生**出来：

```cpp
// 1. 源状态：显式指定类型 ui.signal<T>(args...)，或让编译器推导 ui.signal_value(initial)
auto& value = ui.signal<int>(114);
auto& locked = ui.signal_value(false);

// 2. 派生值：显示文本与按钮视觉权重（惰性求值 + 自动缓存）
auto& text_value = ui.computed([&value] {
    return std::to_string(value.get());
});

auto& button_treatment = ui.computed([&locked] {
    return locked.get() ? theme::ButtonTreatment::ghost
                        : theme::ButtonTreatment::filled;
});
```

这里有三个值得记住的细节：
- **`ui.signal<T>(...)` 与 `ui.signal_value(initial)` 等价**：前者适合需要显式指明类型（或多参就地构造）的场景，后者适合按初值自动推导类型（如 `ui.signal_value(false)` 直接得到 `Signal<bool>&`）。
- **如果更习惯正向命名 `button_enable` 怎么办？** 比如你想声明 `auto& button_enable = ui.signal_value(true);`，而控件属性是 `.disabled(...)`，同样可以用 `ui.computed` 派生一个取反值：
  ```cpp
  auto& is_disabled = ui.computed([&button_enable] {
      return !button_enable.get();
  });
  ```
  之后直接 `.disabled(is_disabled)` 即可，完全不需要在按钮上手动取反或手写回调。
- **为什么 `Computed` 适合给多个按钮复用？** `Computed` 采用惰性拉取（lazy pull）并缓存计算结果。即使四个按钮都绑定了同一个 `button_treatment`，每次 `locked` 变化时 `button_treatment` 的计算函数也只会重跑**一次**，四个按钮直接共享缓存好的结果。

---

## 3. 把信号直接绑进控件 DSL（以及两个最常见的新手坑）

拿到状态和派生值后，直接把**信号/派生对象本身**传给控件的链式方法即可：

```cpp
auto label = ui.make<widget::Label>()
    .text(text_value)
    .font_size(28)
    .width(scene::fill)
    .height(scene::fill)
    .text_align(theme::TextAlign::center)
    .text_vertical_align(theme::TextVerticalAlign::center);

auto decrease_button_1 = ui.make<widget::Button>("-1")
    .disabled(locked)
    .treatment(button_treatment)
    .on_click([&value] {
        value.set(value.get() - 1);
    });
```

### 重点区分：为什么不能写 `.disabled(!button_enable.get())` 或在 `.configure(...)` 里改属性？

这是从命令式转向声明式 UI 时最容易踩中的两个坑：

1. **传 `signal` 本身 vs 传 `signal.get()`**：
   - `.disabled(locked)`：传入的是 `Signal<bool>&`（或 `Computed<bool>&`），命中响应式绑定重载，框架会在当前页面的作用域里自动注册监听，之后每次 `locked` 改变都会刷新按钮状态。
   - `.disabled(!button_enable.get())`：**错误示范**。在 C++ 中 `Signal<bool>` 没有重载 `operator!`，如果你为了取反而顺手写了 `.get()`，表达式会在 `build()` 那一刻立刻求值成一个普通的静态 `bool`（`false`），命中静态重载 `disabled(bool)`——按钮只会应用初始值，之后再也不会随信号更新。
   > 小提示：`NodeBuilder` 的响应式重载是通过受约束的模板方法提供的，部分 IDE 的代码补全会把非模板重载（例如 `disabled(bool)`）排在第一位；遇到常见控件属性（如 `.text`、`.value`、`.disabled`、`.checked`、`.tone`、`.treatment`、`.opacity`、`.gap`、`.columns` 等）时，放心直接传 `Signal` 或 `Computed` 对象本身即可。
2. **`.configure(...)` 只在构建期执行一次**：
   - 像 `.configure([&locked](widget::Button& btn) { if (locked.get()) btn.set_treatment(...); })` 这样的写法，lambda 只会在构造按钮的那一瞬间执行一次，**不是**响应式 `effect`，后续 `locked` 变化时不会再次进入 `.configure(...)`。
   - 需要随状态变化而更新的属性，优先直接传 `Signal` / `Computed` 给 DSL 方法；如果目标属性没有单独的 DSL 简写，还可以用 `.bind(visual::..., source)` 绑定类型安全的共享视觉属性，或用 `ui.effect(...)` 执行自定义联动。

---

## 4. 多种更新与观测方式：`set`、`update`、`batch`、`effect` 与 `peek`

计数器里的 6 个按钮刚好可以把 NandinaUI 提供的几种状态更新与观测手段都演示一遍，方便你在不同场景下挑最顺手的写法：

### 4.1 `set(new_value)`：按值替换 + 自动同值去重

```cpp
auto decrease_button_1 = ui.make<widget::Button>("-1")
    .disabled(locked)
    .treatment(button_treatment)
    .on_click([&value] {
        value.set(value.get() - 1);
    });
```

- 当 `T` 支持相等比较（`std::equality_comparable`，例如 `int`、`bool`、`std::string`、枚举）时，`set()` 会自动比较新旧值；**如果新值等于旧值，不会触发任何下游重算或重绘**。
- 比如 `locked` 已经是 `false` 时，再次调用 `locked.set(false)` 是零开销的空操作。

### 4.2 `update(fn)`：原地修改，适合自增/自减或容器字段

```cpp
auto decrease_button_5 = ui.make<widget::Button>("-5")
    .disabled(locked)
    .treatment(button_treatment)
    .on_click([&value] {
        value.update([](int& number) {
            number -= 5;
        });
    });
```

- `update` 把内部值的可变引用 `T&` 直接交给回调原地修改，不需要先拷贝一份再 `set` 回去（在 `T` 是 `std::vector` 或较大结构体时尤其方便）。
- 注意一点语义区别：`update` 无法在回调前后自动对比值是否变化，因此**每次调用 `update()` 都会通知订阅者**。

### 4.3 `reactive::batch(...)`：把多次写入合并为一次刷新

`Reset` 按钮需要同时做两件事：解除锁定（`locked.set(false)`）并把数值还原为 `114`（`value.set(114)`）。把这两次写入包进 `reactive::batch`：

```cpp
auto reset_button = ui.make<widget::Button>("Reset")
    .on_click([&graph = ui.graph(), &locked, &value] {
        reactive::batch(graph, [&] {
            locked.set(false);
            value.set(114);
        });
    });
```

- 在 `batch` 作用域内对多个信号执行写入时，只会标记下游失效而暂缓执行 `effect`；等到 `batch` 退出时统一刷新一次。
- 如果某个 `effect` 同时订阅了 `locked` 和 `value`，不加 `batch` 可能会观察到“已解锁但数值还没复位”的中间态并执行两次；加上 `batch` 后，它只会在最终一致状态上执行一次。
- 注意这里捕获的是 `&graph = ui.graph()`（应用持有的 `Graph&`），而不是局部变量 `ui` 的引用——原因见第 6 节的生命周期说明。

### 4.4 `ui.effect(...)` 与 `get()` vs `peek()`

如果我们想在终端日志里持续观察数值变化，同时顺便打印当前是否锁定，但**不希望仅仅切换锁定态也触发这条数值日志**，就可以结合 `ui.effect` 与 `peek()`：

```cpp
ui.effect([&value, &locked] {
    nandina::log::info("counter value={} (locked={})", value.get(), locked.peek());
});
```

- **`value.get()`**：在 `effect` / `computed` 执行期间调用，会自动把 `value` 注册为当前 `effect` 的依赖——只要 `value` 变化，这条日志就会自动重新打印。
- **`locked.peek()`**：只读取当前值，**不建立依赖关系**——单独点击 `OK` 修改 `locked` 时，不会触发这条数值日志；而当 `Reset` 同时修改 `locked` 与 `value` 时，它又总能读到最新的 `locked` 状态。

---

## 5. 完整代码

把上面的片段组合进第 5 章的计数器骨架，就得到本章完整的可运行示例（需要额外包含 `<nandina/foundation/nan_logger.hpp>` 与 `<nandina/reactive/batch.hpp>`）：

```cpp
#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_page.hpp>
#include <nandina/app/nan_window.hpp>
#include <nandina/foundation/nan_logger.hpp>
#include <nandina/reactive/batch.hpp>
#include <nandina/widget/controls.hpp>

#include <string>
#include <utility>

using namespace nandina;

namespace {
    class MainPage : public app::Page<> {
    public:
        [[nodiscard]] auto build(app::PageContext& context) -> widget::View override;
    };

    class MainWindow : public app::NanWindow {
    public:
        MainWindow(app::NanApplication& app, const app::WindowConfig& config)
            : NanWindow(app, config) {}

    protected:
        void on_setup() override;
    };
} // namespace

auto main() -> int {
    app::NanApplication app;
    const app::WindowConfig config{
        .title = "06_signal_system",
        .width = 600,
        .height = 450,
    };

    MainWindow window{app, config};
    return app.run(window);
}

namespace {
    auto MainPage::build(app::PageContext& context) -> widget::View {
        const auto ui = context.ui();

        // 1. 页面级源状态
        auto& value = ui.signal<int>(114);
        auto& locked = ui.signal_value(false);

        // 2. 惰性派生值：文本与按钮风格
        auto& text_value = ui.computed([&value] {
            return std::to_string(value.get());
        });
        auto& button_treatment = ui.computed([&locked] {
            return locked.get() ? theme::ButtonTreatment::ghost
                                : theme::ButtonTreatment::filled;
        });

        // 3. 副作用观测：get() 追踪 value 变化，peek() 读取 locked 但不订阅它
        ui.effect([&value, &locked] {
            nandina::log::info("counter value={} (locked={})", value.get(), locked.peek());
        });

        // 4. 展示区：直接绑定派生文本
        auto label = ui.make<widget::Label>()
            .text(text_value)
            .font_size(28)
            .width(scene::fill)
            .height(scene::fill)
            .text_align(theme::TextAlign::center)
            .text_vertical_align(theme::TextVerticalAlign::center);

        auto label_container = ui.make<widget::Card>()
            .child(label)
            .width(scene::fill)
            .height(65);

        // 5. 增减按钮区：演示 set() 与 update()，并直接绑定 disabled 与 treatment
        auto decrease_button_1 = ui.make<widget::Button>("-1")
            .disabled(locked)
            .treatment(button_treatment)
            .on_click([&value] {
                value.set(value.get() - 1);
            });

        auto increase_button_1 = ui.make<widget::Button>("+1")
            .disabled(locked)
            .treatment(button_treatment)
            .on_click([&value] {
                value.set(value.get() + 1);
            });

        auto decrease_button_5 = ui.make<widget::Button>("-5")
            .disabled(locked)
            .treatment(button_treatment)
            .on_click([&value] {
                value.update([](int& number) {
                    number -= 5;
                });
            });

        auto increase_button_5 = ui.make<widget::Button>("+5")
            .disabled(locked)
            .treatment(button_treatment)
            .on_click([&value] {
                value.update([](int& number) {
                    number += 5;
                });
            });

        auto button_grid = ui.grid(2)
            .width(240)
            .gap(12)
            .children(decrease_button_1, increase_button_1, decrease_button_5, increase_button_5);

        // 6. 底栏按钮：只修改状态本身，完全不持有其他控件指针
        auto ok_button = ui.make<widget::Button>("OK")
            .disabled(locked)
            .on_click([&locked] {
                locked.set(true);
            });

        auto reset_button = ui.make<widget::Button>("Reset")
            .on_click([&graph = ui.graph(), &locked, &value] {
                reactive::batch(graph, [&] {
                    locked.set(false);
                    value.set(114);
                });
            });

        auto bottom_bar = ui.row(
                ok_button,
                ui.expanded(),
                reset_button
            )
            .width(scene::fill)
            .cross_alignment(widget::LayoutAlignment::center);

        auto main_container = ui.column(
                ui.expanded(),
                label_container,
                button_grid,
                ui.expanded(),
                bottom_bar
            )
            .width(scene::fill)
            .height(scene::fill)
            .cross_alignment(widget::LayoutAlignment::center)
            .gap(20);

        return ui.padding(foundation::NanInsets::all(16), main_container).build();
    }

    void MainWindow::on_setup() {
        app::Routes routes{};
        routes.add<MainPage>();

        auto& router = this->use_routes(std::move(routes));
        const auto& _ = router.start<MainPage>();
    }
} // namespace
```

编译运行后，可以按这个顺序体验整个响应式闭环：
1. 点击 `-1`、`+1`、`-5`、`+5`，观察卡片数字实时更新，同时终端每次都打印最新计数值；
2. 点击 `OK`，观察 4 个增减按钮和 `OK` 本身同时自动禁用，增减按钮统一切换为 `ghost` 风格，且终端**不会**因为 `locked` 改变而多打一条无关的数值日志；
3. 点击 `Reset`，观察全部按钮同时恢复可用与 `filled` 风格、数值回到 `114`，且日志只在单次 `batch` 结束后输出一次最新状态（如果当前已经是 `114`，`set(114)` 同值去重甚至不会重复触发日志）。

下面分别是点击 `+5` 后的正常可交互状态，以及点击 `OK` 锁定后的自动禁用与 `ghost` 切换效果：

![正常交互状态：数值更新为 119，按钮均为可用 filled 样式](images/6_signal_system_1.png)

![点击 OK 锁定后：四个增减按钮自动禁用并切换为 ghost 样式，OK 同步禁用](images/6_signal_system_2.png)

---

## 6. 生命周期与所有权：`Graph`、`ReactiveScope` 与 `BuildContext`

很多 C++ 开发者第一次看到下面这两行代码都会心里一紧：

```cpp
auto& value = ui.signal<int>(114);
auto btn = ui.make<widget::Button>("+1").on_click([&value] {
     value.set(value.get() + 1);
});
```

**`MainPage::build()` 返回之后，lambda 里按引用捕获的 `&value` 不会悬垂吗？**

答案是**不会**，前提是这个状态确实是通过 `ui.signal(...)` / `ui.computed(...)` 创建的。三者的所有权链条非常清晰：

- **`reactive::Graph`**：整张响应式调度图，负责依赖追踪、`batch` 与 `effect` 刷新，由应用/路由器层统一持有。
- **`reactive::ReactiveScope`**：页面（或派生区域）专属的生命周期容器。每次进入页面时创建，通过 `ui.signal` / `ui.computed` / `ui.effect` 分配的所有节点都托管在当前页面的 `ReactiveScope` 中；离开页面时，作用域自动按安全顺序销毁所有 `effect`、`computed`、`signal` 并失效回调守卫（`guard_callbacks`），既不会内存泄漏，也不会在页面销毁后误入悬垂回调。
- **`widget::BuildContext`（即 `ui`）**：构建期临时值对象，只是对 `Graph`、`ReactiveScope` 与 `ThemeManager` 的轻量非拥有视图。

由此得出三条铁律：
1. **由 `ui.signal` / `ui.computed` 返回的引用可以安全地按引用捕获进本页的 `on_click`、`computed` 与 `effect`**——它们的寿命与页面一致；
2. **切勿在回调里按引用捕获 `build()` 里的普通栈局部变量**（包括 `const auto ui = context.ui();`、局部 `int count = 0;` 以及各种局部 `NodeBuilder` 对象本身）——这些栈变量随 `build()` 结束立刻销毁，如需使用 `Graph&` 请像上文那样显式捕获 `&graph = ui.graph()`；
3. **如果确实需要在 `on_click()` 等回调中命令式操作某个控件**（例如手动调用 `request_focus()` 或 `request_scroll_to_end()`），**请通过 `button.build()`（或 `.expose(ptr)`）先取出底层的 `std::shared_ptr` 再捕获**（推荐再包一层 `std::weak_ptr` 以防控件与回调之间形成循环引用），**切勿按引用捕获局部 `NodeBuilder` 再在回调里调用 `button.get()`**：
   ```cpp
   // ❌ 危险：button 是 build() 里的局部 NodeBuilder，返回后已析构，
   //    回调触发时再调 button.get() 会访问悬垂对象并导致段错误（SIGSEGV）！
   auto ok_bad = ui.make<widget::Button>("Bad")
       .on_click([&decrease_button_1] {
           decrease_button_1.get().set_disabled(true); // 💥 段错误
       });

   // ✅ 安全（仅在确实需要命令式方法如 request_focus() 时使用；普通属性仍优先用信号绑定）：
   auto target_weak = std::weak_ptr(decrease_button_1.build());
   auto ok_safe = ui.make<widget::Button>("Focus")
       .on_click([target_weak] {
           if (auto target = target_weak.lock()) {
               target->request_focus();
           }
       });
   ```

---

## 7. 新手最容易踩的 5 个响应式与回调坑

1. **在 DSL 里传 `.get()` 结果而不是信号本身**：`.disabled(locked.get())` 只在构建期读一次快照，不会响应后续变化；要动态联动请直接传 `.disabled(locked)`，需要转换或取反时用 `ui.computed(...)`。
2. **把随状态变化的逻辑写进 `.configure(...)`**：`.configure(...)` 是一次性构建期配置钩子，不是响应式监听器；动态属性请使用 DSL 响应式重载、`.bind(visual::..., source)` 或 `ui.effect(...)`。
3. **在 `effect` 里无意使用 `get()` 引入多余依赖**：如果只想顺手读取某个辅助状态的当前值、不希望它变化时重跑 `effect`，请改用 `peek()`。
4. **在回调里按引用捕获局部 `NodeBuilder` 并调用 `.get()`**：`NodeBuilder` 是构建期栈对象，离开 `build()` 即销毁，回调内调 `button.get()` 会直接段错误；需要命令式操作控件请先用 `button.build()` 取出共享指针（优先以 `std::weak_ptr` 捕获）。
5. **在异步或点击回调中引用捕获其他 `build()` 栈局部变量**：只应按引用捕获由 `ReactiveScope` 或应用层托管的对象（`Signal&`、`Computed&`、`Graph&`），普通值应按值捕获。

---

## 最后

现在这个计数器已经用声明式状态完整驱动起来了：界面只描述“状态如何映射为视图”，交互只描述“事件如何改变状态”。不过目前 `value` 和 `locked` 都属于当前页面的 `ReactiveScope`——一旦切到另一个页面再切回来，页面重建后它们就会回到初始值。

在 [下一章：页面、路由与常驻框架](7_page_and_navigation.md) 中，我们会为应用加上多页面跳转、强类型页面参数、常驻导航侧边栏，并引入应用级 `NanStore` 来跨页面保留共享状态。

想深入了解底层调度规则、条件区域 `ui.when(...)`、`ui.for_each(...)` 以及只读视图 `ReadSignal<T>`，请参阅 [响应式状态参考](../references/reactive_state.md)。

## 本章涉及的核心 API

- 状态与派生：`ui.signal<T>(...)`、`ui.signal_value(...)`、`ui.computed(...)`、`ui.effect(...)`。
- 读写与批量更新：`Signal::get()`、`Signal::peek()`、`Signal::set(...)`、`Signal::update(...)`、`reactive::batch(graph, fn)`。
- 控件响应式绑定：`NodeBuilder::text(source)`、`disabled(source)`、`treatment(source)` 等统一属性重载，以及 `.bind(visual::path, source)`。
- 日志辅助：`nandina::log::info(...)`（`<nandina/foundation/nan_logger.hpp>`）。
