# 更完整的窗口

在前一章中，我们已经为单个按钮写了很长一段配置与回调代码。不难发现，真正开始开发一个完整应用时，把所有视图和交互逻辑都塞进一个 `lambda` 函数里很快就会显得拥挤且难以维护。随着页面与窗口逻辑变多，我们需要用更清晰的结构把“应用”“窗口”和“页面”拆分开来。

本章会带你走出最轻量的 `app::run(...)`，依次认识 `NanApplication::run_page()` 与继承 `app::NanWindow` 配合 `NanApplication::run()` 的完整写法，并理清这三种启动方式的分工与适用边界。

## 本章目标

- 理解 `app::run(...)`、`NanApplication::run_page<PageT>()` 与 `NanApplication::run(window)` 三种启动方式的区别与选用时机。
- 定义第一个继承自 `app::Page<>` 的页面类，了解 `build(app::PageContext&)` 的职责。
- 继承 `app::NanWindow`，在 `on_setup()` 中通过 `Routes` 与 `use_routes()` 组织多页面窗口。
- 了解 `WindowConfig` 常用配置与 `NanWindow` 的生命周期钩子（`on_setup` / `on_frame` / `on_teardown` / `on_error`）。
- 避开回调捕获 `context.navigation()` 时的悬垂引用等常见坑。

---

## 1. 三种启动方式怎么选

在动手写代码之前，先看清 NandinaUI 提供的三种渐进式启动入口：

| 启动方式 | 典型场景 | 特点 |
| --- | --- | --- |
| `app::run(RunConfig, factory)` | 极简原型、教学示例、单回调小工具 | 零样板，直接传一个接收 `BuildContext` 的回调生成根视图 |
| `NanApplication::run_page<PageT>(WindowConfig)` | 单页面工具应用 | 把界面封装进独立的 `app::Page<>` 类，无需为一次性初始化专门继承 `NanWindow` |
| 继承 `app::NanWindow` + `NanApplication::run(window)` | 多页面应用、需要常驻外壳（Shell）或自定义窗口生命周期 | 完整掌控窗口初始化（`on_setup`）、多路由切换、帧钩子与错误处理 |

如果你只需要一个单页程序，`run_page()` 往往刚刚好；一旦出现多个页面切换、共享导航栏或全局状态初始化，就应该切换到继承 `NanWindow` 的完整模式。

---

## 2. `NanApplication::run_page()`：单页面应用

当应用程序只需要一个主页面、没有太复杂的窗口级逻辑时，使用 `NanApplication::run_page()` 是一个简洁的选择。

首先定义一个页面类，并继承 `app::Page<>`：

```cpp
class MainPage : public app::Page<> {
};
```

这里可能会有一个疑问：为什么 `app::Page` 后面要带上尖括号 `<>`？查看它的模板声明就能明白：

```cpp
template<typename ParamsT = NoParams>
class Page : public detail::PageBase
```

模板参数 `ParamsT` 用于页面之间的强类型参数传递——例如从页面 A 跳转到页面 B 时携带一条记录 ID 或筛选条件；默认实参 `NoParams` 表示该页面不需要参数。关于带参导航，我们会在第 7 章详细介绍。

回到代码中，如果你使用 CLion、VS Code（配 clangd）等较智能的 IDE，编辑器会提示你覆写必需的纯虚函数：

```cpp
[[nodiscard]] auto build(app::PageContext& context) -> widget::View override
```

这和前面在 `app::run(...)` 里写的 `lambda` 非常相似：职责同样是构造当前页面的视图树并安装交互逻辑，只不过 `BuildContext` 现在通过 `context.ui()` 获取。我们先写一个最简单的页面：

```cpp
[[nodiscard]] auto build(app::PageContext& context) -> widget::View override {
    const auto ui = context.ui();

    return ui.center(
        ui.make<widget::Label>("04 more complete window").font_size(28)
    ).build();
}
```

接下来回到 `main()`：首先实例化进程级应用对象 `app::NanApplication`：

```cpp
app::NanApplication application;
```

然后调用模板函数 `run_page<MainPage>()`，传入 `app::WindowConfig` 配置窗口启动参数，并将返回值作为进程退出码返回：

```cpp
return application.run_page<MainPage>(app::WindowConfig{
    .title = "04 more complete window",
    .width = 800,
    .height = 600,
});
```

至此，一个结构清晰的单页面应用就完成了：

![单页面运行效果](images/4_more_complete_window_1.png)

### 单页面完整代码

```cpp
#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_page.hpp>
#include <nandina/widget/controls.hpp>

using namespace nandina;

namespace {
    class MainPage : public app::Page<> {
    public:
        [[nodiscard]] auto build(app::PageContext& context) -> widget::View override {
            const auto ui = context.ui();

            return ui.center(
                ui.make<widget::Label>("04 more complete window").font_size(28)
            ).build();
        }
    };
} // namespace

auto main() -> int {
    app::NanApplication application;
    return application.run_page<MainPage>(app::WindowConfig{
        .title = "04 more complete window",
        .width = 800,
        .height = 600,
    });
}
```

---

## 3. 继承 `NanWindow` 与 `NanApplication::run()`：完整的多页面窗口

在单页面应用中，`app::Page<>` 的真正威力还没有完全释放出来。要配置多页面路由、全局框架或自定义窗口生命周期，我们需要继承 `app::NanWindow` 并通过 `NanApplication::run(window)` 启动主循环。

### 3.1 定义自定义窗口类

```cpp
class MainWindow : public app::NanWindow {
public:
    MainWindow(app::NanApplication& app, const app::WindowConfig& config)
        : NanWindow(app, config) {}

protected:
    void on_setup() override;
};
```

这里至少需要实现两部分：
- **构造函数**：把 `NanApplication&` 与 `WindowConfig` 转发给基类 `NanWindow`。
- **`on_setup()`**：原生窗口和渲染设备就绪后由框架自动调用一次，是注册路由、挂载页面或搭建常驻外壳的正确时机。

### 3.2 新增第二个页面并串联导航

为了演示多页面切换，我们新增一个 `SecondPage`：

```cpp
class SecondPage : public app::Page<> {
public:
    [[nodiscard]] auto build(app::PageContext& context) -> widget::View override {
        const auto ui = context.ui();
        return ui.center(
            ui.make<widget::Label>("another page").font_size(28)
        ).build();
    }
};
```

同时修改 `MainPage`，把 `Label` 换成 `Button`，点击后导航到 `SecondPage`：

```cpp
auto MainPage::build(app::PageContext& context) -> widget::View {
    const auto ui = context.ui();
    const auto nav = context.navigation();
    return ui.center(
        ui.make<widget::Button>("04 more complete window")
            .font_size(28)
            .on_click([nav] {
                const auto& _ = nav.navigate<SecondPage>();
            })
    ).build();
}
```

> [!WARNING]
> **切勿在回调中按引用捕获 `[&nav]`（会触发悬垂引用崩溃）**
>
> `context.navigation()` 返回的是一个轻量值对象 `app::Navigation`（内部持有指向路由状态的 `std::weak_ptr`），而不是引用：
> 1. 即使写作 `const auto& nav = context.navigation();`，也只是把该临时对象的寿命延长到 `MainPage::build()` 结束；
> 2. 如果写成 `.on_click([&nav] { ... })`，回调保存的是指向栈上局部变量的悬垂引用；
> 3. `MainPage::build()` 返回后，临时 `Navigation` 对象立即析构；
> 4. 之后点击按钮触发回调时，`nav.navigate<SecondPage>()` 会对已销毁的 `std::weak_ptr` 调用 `lock()`，解引用无效内存并触发 `SIGSEGV`（退出码 139）。
>
> 正确做法是直接按值接收 `const auto nav = context.navigation();`，并在 lambda 中按值捕获 `[nav]`。拷贝 `Navigation` 几乎零成本，且其内部弱引用在路由失效后能够安全判空。

### 3.3 在 `on_setup()` 中注册路由并启动首页

为了让窗口知道有哪些页面、首次打开时加载哪一页，在 `on_setup()` 中组装 `app::Routes` 并交给 `use_routes()`：

```cpp
void MainWindow::on_setup() {
    app::Routes routes{};
    routes.add<MainPage>(app::RouteOptions{.address = "page::main", .title = "MainPage"});
    routes.add<SecondPage>(app::RouteOptions{.address = "page::second", .title = "SecondPage"});

    auto& router = this->use_routes(std::move(routes));
    const auto& _ = router.start<MainPage>();
}
```

#### 为什么这里要用 `const auto& _ = router.start<MainPage>();`？

初次看到这两行时，很多人会疑惑 `start()` 到底做了什么、返回了什么、又为什么要拿 `_` 接住它：

1. **`router.start<MainPage>()` 实际做了什么**：`use_routes(...)` 只是把路由表注册并校验好，此时窗口里还没有任何页面实例；调用 `start<MainPage>()` 才会真正执行首页启动——校验 `MainPage` 已注册且参数匹配 → 在独立页面作用域（`ReactiveScope`）里实例化并调用 `MainPage::build(context)` → 将生成的视图树原子挂载进路由出口 → 更新当前路由信号并交付初始键盘焦点。如果构建期抛异常，Router 会捕获并转发给 `NanWindow::on_error()`，不会直接崩掉主循环。
2. **它返回了什么**：`router.start<T>()`（以及 `nav.navigate<T>()`）的返回类型是标注了 **`[[nodiscard]]`** 的 **`bool`**——`true` 表示首页/目标页成功构建并挂载，`false` 表示路由未配置、目标页面未注册、参数类型不匹配，或 `build()` 执行失败。
3. **为什么要写 `const auto& _ = ...`（以及为什么这里忽略它）**：因为返回值带 `[[nodiscard]]`，直接裸调 `router.start<MainPage>();` 会触发编译器告警。在 C++26 中，`_` 是标准的占位符变量名，用 `const auto& _ = ...`（因为返回值本身是轻量 `bool`，写作按值 `const auto _ = ...` 或 `static_cast<void>(...)` 也完全等价且更简洁）是向编译器和读者明确表明“此处有意忽略返回值”。
   - 在本示例里，`MainPage` 刚刚在上一行由我们亲手注册，且 `build()` 仅构造一个静态居中按钮，为了不让额外的 `if` 样板分散注意力，这里选择显式忽略；
   - 在真实业务代码中，更建议检查结果或记录日志，例如：

```cpp
if (!router.start<MainPage>()) {
    log::error("Failed to start MainPage");
}
```

### 3.4 在 `main()` 中启动窗口

```cpp
auto main() -> int {
    app::NanApplication application;
    MainWindow main_window{
        application,
        app::WindowConfig{
            .title = "04 more complete window",
            .width = 800,
            .height = 600,
        },
    };
    return application.run(main_window);
}
```

运行程序并点击按钮，页面会平滑切换至 `SecondPage`：

![主页面按钮](images/4_more_complete_window_2.png)
![跳转后的第二页](images/4_more_complete_window_3.png)

### 多页面完整代码

```cpp
#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_page.hpp>
#include <nandina/app/nan_window.hpp>
#include <nandina/widget/controls.hpp>

#include <utility>

using namespace nandina;

namespace {
    class MainPage : public app::Page<> {
    public:
        [[nodiscard]] auto build(app::PageContext& context) -> widget::View override;
    };

    class SecondPage : public app::Page<> {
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
    app::NanApplication application;
    MainWindow main_window{
        application,
        app::WindowConfig{
            .title = "04 more complete window",
            .width = 800,
            .height = 600,
        },
    };
    return application.run(main_window);
}

namespace {
    auto MainPage::build(app::PageContext& context) -> widget::View {
        const auto ui = context.ui();
        const auto nav = context.navigation();
        return ui.center(
            ui.make<widget::Button>("04 more complete window")
                .font_size(28)
                .on_click([nav] {
                    static_cast<void>(nav.navigate<SecondPage>());
                })
        ).build();
    }

    auto SecondPage::build(app::PageContext& context) -> widget::View {
        const auto ui = context.ui();
        return ui.center(
            ui.make<widget::Label>("another page").font_size(28)
        ).build();
    }

    void MainWindow::on_setup() {
        app::Routes routes{};
        routes.add<MainPage>(app::RouteOptions{.address = "page::main", .title = "MainPage"});
        routes.add<SecondPage>(app::RouteOptions{.address = "page::second", .title = "SecondPage"});

        auto& router = this->use_routes(std::move(routes));
        const auto& _ = router.start<MainPage>();
    }
} // namespace
```

---

## 4. `WindowConfig` 与 `NanWindow` 生命周期速览

当你开始组织真实应用时，窗口还有两类常用扩展点值得提前建立概念：

### 4.1 常用 `WindowConfig` 字段

`WindowConfig` 的所有字段都有合理默认值，平时只需填写你关心的几项：

- `title` / `width` / `height`：窗口标题与逻辑尺寸（在高 DPI 屏幕上框架会自动按系统缩放倍率放大物理缓冲，应用代码始终使用逻辑坐标）。
- `resizable`（默认 `true`）与 `high_dpi`（默认 `true`）：是否允许调整大小以及是否跟随 OS 内容缩放。
- `background`（默认 `std::nullopt`）：留空时清屏背景自动跟随当前主题的 `palette.background`（切换亮暗主题实时生效）；显式指定颜色则固定清屏色。
- `frame_mode`（默认 `FrameMode::on_demand`）：桌面应用默认的事件驱动按需重绘模式，界面静止时自动休眠省电；实时动画或 2D 物理场景可按需切换为 `FrameMode::continuous`。

### 4.2 `NanWindow` 可覆写的生命周期钩子

`app.run(window)` 会依次驱动 `open()` → `on_setup()` → 主循环 `tick()` → `on_teardown()` → `close()`。子类可以按需覆写以下钩子：

| 钩子 | 调用时机 | 常见用途 |
| --- | --- | --- |
| `on_setup()` | 原生窗口与渲染设备就绪后调用一次 | 调用 `use_routes()`、`set_shell()` 或 `set_content()` 装配界面 |
| `on_frame(float dt)` | 每帧 `process(dt)` 之后、绘制之前调用 | 推进窗口级自定义逻辑（如外部数据轮询） |
| `on_teardown()` | 窗口关闭时、释放渲染设备之前调用 | 保存窗口状态、释放与渲染设备关联的资源 |
| `on_error(std::exception_ptr)` | 页面构建或异步导航失败时由路由转发 | 统一记录错误、弹窗提示或回退到错误页（默认写 error 日志） |

---

## 5. 职责边界与常见坑

### 三者的职责边界

- **`NanApplication`（进程级）**：持有生命周期最长的基础服务——日志、响应式 `Graph`、主题管理器 `ThemeManager`、资源管理器与主循环；它不直接绘制控件。
- **`NanWindow`（窗口级）**：管理单个原生窗口、渲染设备、`NanSceneTree`、浮层托管 `OverlayHost` 与路由 `NanRouter`；它负责把页面装配进窗口，而不应堆砌具体页面的业务控件。
- **`app::Page`（页面级）**：负责单个页面的声明式构建与页面内局部状态；页面切换时，由当前页面 `BuildContext` 托管的信号与回调会自动清理，避免泄漏。

### 新手最容易踩的 3 个坑

1. **按引用捕获 `context.navigation()`**：如 3.2 节所述，必须按值捕获 `[nav]`，不要写 `[&nav]`。
2. **在 `on_frame()` 或按钮回调里直接调 `close()` 关窗**：直接 `close()` 会立刻销毁渲染设备，但当前帧后续绘制尚未结束；需要程序化关闭窗口时应调用 **`request_close()`**，框架会在本帧安全点收尾并退出主循环。
3. **把本应放在 `on_setup()` 的初始化提前写进 `MainWindow` 构造函数**：
   - 这是最隐蔽的坑之一——程序**往往不会立刻崩溃，窗口也能打开，但渲染和行为会偏离预期**。
   - 原因是 `MainWindow` 构造时尚未进入 `open()`，原生窗口、渲染设备（`IRenderDevice`）、纹理缓存以及基于 FreeType / HarfBuzz / FriBidi 的默认字体管线都还没有创建。如果你在构造函数里提前调用 `use_routes()` 和 `router.start<MainPage>()`，页面与控件会在缺少默认字体管线的状态下完成构建与挂载，文字只能退回到粗糙的内置位图回退字体，进而出现点阵锯齿与按钮测量溢出：

   ![将路由初始化错误放进构造函数导致的字体加载异常](images/4_more_complete_window_4.png)

   - 正确做法：构造函数只负责转发 `NanApplication&`、`WindowConfig` 以及保存纯 C++ 成员配置；所有路由注册、页面启动、外壳挂载和依赖窗口/设备资源的初始化，一律放在 **`on_setup()`** 中。

---

## 最后

现在我们已经告别了单回调的玩具结构，建立起 `NanApplication` → `NanWindow` → `app::Page` 的标准应用骨架，也能在多个页面之间完成基础跳转。

你也可以试一试在`SecondPage`中增加一个按钮，点击跳转回`MainPage`

不过到目前为止，每个页面里都还只有一个居中摆放的控件。在 [下一章：使用布局系统组织界面](5_layout_system.md) 中，我们会把标题、说明文字与多个操作按钮组合进同一页面，认识 `Row`、`Column`、`Padding`、`Expanded` 等容器的约束传递规则。

## 本章涉及的核心 API

- `app::NanApplication`：`run_page<PageT>()` 与 `run(NanWindow&)`。
- `app::NanWindow`：`on_setup()`、`on_frame()`、`on_teardown()`、`on_error()`、`use_routes()`、`set_content()` 与 `request_close()`。
- `app::WindowConfig`：`title`、`width`、`height`、`resizable`、`high_dpi`、`background` 与 `frame_mode`。
- `app::Page<>` 与 `app::PageContext`：`build()`、`ui()` 与按值返回的 `navigation()`。
- `app::Routes`、`app::RouteOptions` 与 `app::NanRouter::start<PageT>()`。
