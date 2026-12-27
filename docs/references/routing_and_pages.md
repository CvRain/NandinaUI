# 路由、页面与状态共享

NandinaUI 的应用壳层围绕一套**强类型、单当前页、无 RTTI** 的路由与状态模型构建：页面类型本身就是路由身份，参数在编译期校验，每次进入构建全新页面，离开即干净销毁；跨页面保留的业务数据则收敛到应用级 `NanStore`。

本文面向使用 NandinaUI 1.0 的 C++26 应用开发者，完整介绍 `app::Page` 协议与生命周期、`Routes` 路由注册表、`NanRouter` 与 `Navigation` 导航机制、`set_shell` 常驻壳层、`NanStore` 状态分层以及重页面的渐进式加载与耗时诊断。

> 如果你是第一次搭建多页面桌面应用，建议结合 [入门指南：页面、路由与常驻框架](../getting_started/7_page_and_navigation.md) 一起阅读；常驻壳层中的主题控制与外观观察可参阅 [主题、设计系统与样式覆盖](theme_and_styling.md)。

---

## 1. 应用入口与所有权模型

NandinaUI 按应用复杂度提供三种启动入口，均定义于 `<nandina/app/nan_application.hpp>` 与 `<nandina/app/nan_window.hpp>`：

| 入口 | 适用场景 | 路由与 Store 能力 |
| --- | --- | --- |
| `app::run(RunConfig, [](widget::BuildContext& ui) { ... })` / `app.run(WindowConfig, factory)` | 快速原型、极简单视图工具 | 无路由、无 `PageContext` |
| `app::run<PageT>(RunConfig)` / `app.run_page<PageT>(WindowConfig[, params])` | 单页应用（内部托管单路由） | 有 `PageContext` 与可选 `NanStore`，不暴露多页路由 |
| 继承 `app::NanWindow`，在 `on_setup()` 中调用 `use_routes` + `set_shell` + `router.start<InitialPage>()` | 完整的多页面桌面应用 | 完整路由表、常驻壳层、`Navigation` 与 `NanStore` |

在多页面应用中，对象所有权与生命周期严格遵循从外到内的树形结构：

```text
NanApplication（进程级最长寿命：Graph、NanStore、ThemeManager、ResourceManager、UiDispatcher、BackgroundExecutor）
└── NanWindow（窗口级：OverlayHost、DragController、Shell ReactiveScope、NanRouter）
    └── Shell 根节点（常驻，页面切换期间不重建）
        ├── 导航控件（侧边栏 / 顶栏 / 状态栏，由应用自由组合）
        └── RouterOutlet（稳定挂载槽，始终只持有 0 或 1 个当前页面根节点）
            └── 当前 Page 实例 + 页面 ReactiveScope + 页面 AsyncScope
```

窗口关闭时先销毁当前页面与 Shell，再销毁 `NanRouter`；`Graph` 与 `NanStore` 由 `NanApplication` 持有，保证晚于任何窗口和页面析构。

---

## 2. `app::Page` 协议与完整生命周期

头文件：`<nandina/app/nan_page.hpp>`。

### 2.1 定义无参页面与带参页面

所有页面均继承自类模板 `app::Page<ParamsT = app::NoParams>`，并只需实现一个虚函数 `build(app::PageContext&)`：

- **无参页面**：继承 `app::Page<>`（须可默认构造），可直接放进侧边栏或命令面板一键进入。
- **带参页面**：定义一个可移动/可拷贝的值类型参数结构体并继承 `app::Page<MyParams>`，通过 `using Page::Page;` 继承带参构造，在 `build()` 中调用 `params()` 读取只读或可变参数。

```cpp
#include <nandina/app/nan_page.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/label.hpp>

using namespace nandina;

// 无参页面
class OverviewPage final: public app::Page<> {
public:
    auto build(app::PageContext& ctx) -> widget::View override {
        auto ui = ctx.ui();
        auto nav = ctx.navigation(); // 按值拷贝弱句柄，供回调安全捕获
        return ui.column()
            .gap(12.0F)
            .children(
                ui.make<widget::Label>("概览")
                    .typography_role(theme::TypographyRole::heading),
                ui.make<widget::Button>("查看 42 号详情")
                    .on_click([nav]() {
                        (void)nav.navigate<DetailPage>(DetailParams {.item_id = 42});
                    })
            )
            .build();
    }
};

// 带强类型参数的页面
struct DetailParams {
    int item_id = 0;
};

class DetailPage final: public app::Page<DetailParams> {
public:
    using Page::Page; // 继承 explicit Page(DetailParams)

    auto build(app::PageContext& ctx) -> widget::View override {
        auto ui = ctx.ui();
        const int id = params().item_id;
        return ui.make<widget::Label>("条目 #" + std::to_string(id))
            .typography_role(theme::TypographyRole::title)
            .build();
    }
};
```

### 2.2 `PageContext` 提供的构建期服务

`PageContext` 仅在 `build()`（以及延迟节 `defer_section` 的 `builder`）调用期间有效，**绝不可在控件回调或异步任务中按引用捕获 `PageContext&`**。

| 方法 | 返回值 | 用途 |
| --- | --- | --- |
| `ui()` | `widget::BuildContext` | 构建控件树、创建页面级 `signal`/`computed`/`effect`、观察主题投影 |
| `navigation()` | `app::Navigation` | 获取可按值复制的弱导航句柄 |
| `store<StoreT>()` / `has_store()` | `StoreT&` / `bool` | 强类型访问应用级 `NanStore`（类型不匹配或未安装时抛 `std::runtime_error`） |
| `graph()` / `scope()` | `reactive::Graph&` / `ReactiveScope&` | 访问全局调度图与当前页面专属的响应式作用域 |
| `theme()` / `theme_manager()` | `const NanTheme&` / `ThemeManager&` | 读取当前主题或修改全局主题状态 |
| `resources()` / `has_resource_services()` | `resource::ResourceManager&` / `bool` | 访问资源管理器 |
| `async_scope()` / `has_async_scope()` | `app::AsyncScope&` / `bool` | 启动与本页面寿命绑定的后台异步任务（离页自动取消） |
| `dispatcher()` / `has_dispatcher()` | `app::UiDispatcher&` / `bool` | 向 UI 线程投递任务 |
| `overlay_host()` / `has_overlay_host()` | `scene::OverlayHost&` / `bool` | 访问窗口浮层托管（一般通过 `ui().overlay_host()` 供浮层组件使用） |
| `defer_section(placeholder, builder, label = {})` | `widget::View` | 注册首帧后逐帧挂载的延迟内容节（见第 7 节） |

### 2.3 完整生命周期：每次进入重建，离开即销毁

NandinaUI 1.0 采用**单当前页、无 keep-alive 缓存**的页面生命周期模型（没有 `on_enter` / `on_leave` / `on_activate` / `on_deactivate` 驻留钩子）。一次完整的页面生命周期严格按事务顺序执行：

```text
1. 导航请求生效
   └─ 构造新 PageT（传入 Params），创建独立的页面 ReactiveScope 与 AsyncScope
2. 构建阶段（事务隔离）
   └─ 调用 page->build(page_ctx) 生成新根节点（此时尚未挂载，旧页面仍完好显示）
      ├─ 若抛出异常：回滚新作用域并销毁未提交对象，保持旧页面与当前路由不变，
      │              将异常交给 NanWindow::on_error()（或 set_page_error_handler）
      └─ 若成功：进入提交与退役事务
3. 旧页面退役（先断行为，再拆节点）
   ├─ 清理旧页面 ReactiveScope（依次失效回调守卫 → 断开外部事件 → 释放 signal/computed/effect）
   ├─ 调用旧页面 AsyncScope::clear()（向后台发取消信号，丢弃在途完成回调）
   └─ 释放旧页面内持有的键盘焦点
4. 原子换页与挂载
   ├─ RouterOutlet 原子替换子节点（先摘旧根、后挂新根，绝不出现双页共存）
   ├─ 旧根节点随析构触发子控件 on_exit_tree()，并自动关闭由页面控件持有的浮层（OverlayHandle）
   ├─ 析构旧 PageT 实例；更新 router.current_page() 信号
   └─ 按默认焦点规则将键盘焦点交接至新页面
5. 渐进分节（可选）
   └─ 若页面注册了 defer_section，首帧之后按帧逐节替换占位；换页时未执行节自动丢弃
```

> **为什么没有 keep-alive 钩子？** 页面每次进入都从干净的 `build()` 开始、离开即彻底释放所有订阅、异步任务与浮层，天然杜绝后台页面偷偷改状态、悬垂回调与内存持续累积。需要跨页面保留的数据请放在 `NanStore`（见第 6 节）。

---

## 3. `Routes` 路由注册表与 `use_routes`

头文件：`<nandina/app/nan_router.hpp>`。

### 3.1 编译期分类类型令牌（无 RTTI）

路由匹配不依赖字符串 URL，也不依赖 C++ RTTI，而是使用带类别标签的编译期类型令牌：

- `app::PageKey`（`app::page_key<PageT>()`）：页面身份键；
- `app::ParamsKey`（`app::params_key<ParamsT>()`）：参数类型键；
- `app::StoreKey`（`app::store_key<StoreT>()`）：应用 Store 类型键。

三种键属于不同类型，把参数键或 Store 键误传给路由查询会在编译期直接报错。

### 3.2 `RouteOptions` 与 `RouteEntry`

路由的导航元数据全部声明在 `Routes` 中，而非散落在各个 `Page` 子类上：

```cpp
struct RouteOptions {
    std::string address;     // 静态显示地址（日志/面包屑/窗口标题用；不参与路由匹配或参数解析；
                             // 留空时自动回退到 title，二者皆空也合法）
    std::string title;       // 导航显示标题
    std::string icon;        // 可选图标名
    std::string nav_group;   // 可选导航分组名（空串归入无标题组；原样精确匹配，不裁剪不折叠）
    bool show_in_nav = true; // 是否出现在 nav_entries()/nav_sections() 中（false 不阻止程序跳转）
};
```

通过 `app::route<PageT>(options)` 或 `Routes::add<PageT>(options)` 创建 `RouteEntry` 时，框架会自动生成类型擦除激活入口 `RouteEntry::activate`：

- 若 `PageT` 可默认构造（如 `Page<>` 或全部参数有默认值的页面），`activate` 为非空函数指针，可被侧边栏/命令面板一键进入；
- 若 `PageT` 必须带参构造，`activate` 在编译期即为 `nullptr`，自动被 `nav_entries()` 过滤掉，避免出现“点了没反应”的死条目。

### 3.3 链式注册、子表合并与分组规则

`Routes` 支持初始化列表、链式 `.add<PageT>()` 以及按模块拆分后合并子路由表：

```cpp
auto system_routes = app::Routes {}
    .add<SettingsPage>({.address = "settings", .title = "设置", .icon = "settings", .nav_group = "系统"})
    .add<AboutPage>({.address = "about", .title = "关于", .icon = "info", .nav_group = "系统"});

auto routes = app::Routes {}
    .add<OverviewPage>({.address = "overview", .title = "概览", .icon = "home"})
    .add<ProjectsPage>({.address = "projects", .title = "项目", .icon = "folder", .nav_group = "工作区"})
    .add<DetailPage>({.address = "project/detail", .title = "项目详情", .show_in_nav = false})
    .add(std::move(system_routes)); // 移动合并子表（也支持 const Routes& 拷贝合并）
```

**`nav_sections()` 分组与合并规则**：

- `routes.nav_entries()` 只返回满足 `options.show_in_nav && activate != nullptr` 的条目指针视图；
- `routes.nav_sections()` 对 `nav_entries()` 按 `options.nav_group` 的**精确字符串值**全局归段，返回 `std::vector<NavSection>`（每段包含 `std::string_view group` 与 `std::vector<const RouteEntry*> entries`）；
- **分段顺序 = 各 `nav_group` 首次出现的顺序**，段内严格保持路由表声明顺序；
- 省略 `nav_group` 与显式空串 `""` 归入同一个无标题段；即使中间穿插有名分组，后续未分组条目仍合并到首个无标题段。

### 3.4 校验、查询与 `NanWindow::use_routes`

调用 `NanWindow::use_routes(std::move(routes))` 会创建 `NanRouter`、调用 `router.configure(routes)` 执行一次性校验，并把页面错误处理器接到 `NanWindow::on_error()`。路由表配置完成后不可变。

`Routes::validate()` / `NanRouter::configure()` 返回 `std::expected<void, RoutesError>`（`use_routes` 在失败时抛出携带 `describe(error)` 的 `std::invalid_argument`），拒绝以下错误：

| `RoutesErrorKind` | 触发原因 |
| --- | --- |
| `empty` | 路由表为空 |
| `already_configured` | 已配置过路由表或已存在活动页面 |
| `invalid_entry` | 存在未经过 `route<PageT>()` 的默认构造无效条目 |
| `duplicate_page` | 同一 `PageT` 重复注册（携带 `index` 与 `conflict` 下标） |
| `duplicate_key` | 两条路由使用了相同的非空显示 `address` |

常用只读查询 API：

- `routes.find(page_key)`：`noexcept`，未命中返回 `nullptr`；
- `routes.at(page_key)` / `routes.at(index)`：未命中或越界抛 `std::out_of_range`；
- `routes.contains(page_key)`、`routes.index_of(page_key)`、`routes.entries()`、`routes.length()`、`routes.empty()`、`begin()`/`end()`。

---

## 4. `NanRouter` 与 `Navigation` 导航机制

### 4.1 单当前页导航接口

NandinaUI 1.0 的路由器采用**单当前页模型**：

- **启动首页**：在 `NanWindow::on_setup()` 中通过 `router.start<InitialPage>()` 或 `router.start<InitialPage>(params)` 显式指定初始页面（与路由表注册顺序无关）。
- **编译期强类型跳转**：在页面或壳层回调中通过按值捕获的 `Navigation` 句柄调用：
  - `nav.navigate<OverviewPage>()`（无参页面）
  - `nav.navigate<DetailPage>(DetailParams {.item_id = 42})`（带参页面，参数类型在编译期与 `DetailPage::Params` 严格匹配）
  - 返回 `bool`：`true` 表示请求已被接受并排入任务队列（尚不代表已完成切页）；未注册页面、窗口已关闭时返回 `false`。
- **运行时类型擦除跳转**：当目标来自遍历 `Routes::nav_entries()` / `nav_sections()` 时，使用 `nav.navigate_to(entry->page_key)`，返回 `std::expected<bool, NavigationError>`，明确区分四种失败原因（配合 `describe(error)`）：
  - `NavigationError::unavailable`：窗口已关闭或路由器已销毁；
  - `NavigationError::invalid_key`：传入默认构造的空 `PageKey`；
  - `NavigationError::unknown_route`：该页面类型未在 `Routes` 中注册；
  - `NavigationError::requires_params`：目标页面需要构造参数，必须改用 `navigate<PageT>(params)`。

> **关于历史栈与 URL 路径**：1.0 **不提供**隐式页面历史栈（无 `back()` / `replace()` / `can_go_back()` / `push()` / `pop()`），也不做字符串路径解析（`RouteOptions::address` 仅是静态展示文字，不会解析 `"/items/:id"`）。重复导航到当前页也会触发一次完整重建。若业务需要“返回上一页”或向导步骤回退，直接调用 `nav.navigate<TargetPage>()`，或在 `NanStore` 中显式保存返回目标与参数即可，状态流向完全透明可控。

### 4.2 异步提交、请求合并与线程安全

- **不阻塞事件派发**：存在 `UiDispatcher` 时，按钮回调里调用 `navigate()` 不会在输入事件遍历期间直接修改场景树，而是排入 UI 线程的下一个任务阶段执行。
- **同帧多次请求自动合并**：同一个任务阶段内连续发起多次导航，仅提交最后一次请求，跳过中间页面的无效构建；页面 `build()` 期间发起的导航会排到下一轮任务阶段，防止递归换页。
- **弱句柄安全**：`Navigation` 内部仅持有弱引用，不延长 `NanWindow` 或 `NanRouter` 寿命；可通过 `nav.valid()` 检查有效性，窗口关闭后调用安全返回失败。
- **跨线程规则**：后台线程不能直接操作 UI；应通过 `ctx.async_scope().run(work, completion)` 或 `UiDispatcher::post(...)` 回到 UI 线程后再发起导航。

### 4.3 `NanRouter` 运行时查询与控制速查

| 方法 | 返回类型 | 说明 |
| --- | --- | --- |
| `router.start<PageT>([params])` | `bool` | 在已配置的路由表上启动初始页面 |
| `router.current_page()` | `reactive::Signal<PageKey>&` | 当前页面身份的响应式信号（换页成功后更新） |
| `router.current_page_key()` | `PageKey` | 当前页面类型键；无当前页时为空键 |
| `router.current_address()` | `std::string_view` | 当前页面的静态显示地址 |
| `router.current_entry()` | `const RouteEntry*` | 当前页面对应的路由条目（可用于读取标题/图标） |
| `router.is_current(PageKey)` | `bool` | 判断指定页面是否为当前页 |
| `router.routes()` / `router.route<PageT>()` | `const Routes&` / `const RouteEntry*` | 只读查询已配置路由表 |
| `router.navigation()` | `Navigation` | 获取可复制的导航弱句柄 |
| `router.outlet()` | `std::shared_ptr<RouterOutlet>` | 获取页面挂载槽 |
| `router.set_page_error_handler(handler)` | `void` | 自定义页面构建/切换错误处理（`NanWindow` 默认接到 `on_error()`） |
| `router.clear()` | `void` | 销毁当前页面并从 `RouterOutlet` 摘除根节点 |

---

## 5. `set_shell`、`ShellContext` 与 `RouterOutlet`

常驻外壳（Shell）用于承载导航侧边栏、顶部标题栏、状态栏等在页面切换期间保持不动的框架界面。

### 5.1 配置顺序与约束

在 `NanWindow::on_setup()` 中，必须按以下顺序配置：

1. 调用 `auto& router = use_routes(std::move(routes));`（路由表必须先就绪）；
2. 调用 `set_shell([](app::ShellContext& ctx) -> widget::View { ... });`（每个窗口只可安装一次 Shell）；
3. 调用 `router.start<InitialPage>();` 启动首屏页面（也可放在 `set_shell` 之前，但放在之后可确保首屏变化立刻同步到壳层绑定）。

`set_shell` 会验证三条约束，违反时明确抛出异常：

- 必须先通过 `use_routes` 配置路由表；
- 工厂返回的根节点必须非空且为 `scene::NanControl`；
- 返回的视图树中必须挂载了 `ctx.outlet()`（且同一窗口仅有一个 `RouterOutlet`）。

### 5.2 `ShellContext` 与 `RouterOutlet`

`ShellContext`（`<nandina/app/shell_context.hpp>`）把常驻壳层所需的全部只读与导航服务聚合在一起：

- `ctx.ui()`：绑定到**窗口级 Shell `ReactiveScope`** 的 `BuildContext`（存活至窗口关闭）；
- `ctx.routes()`：只读路由表，供侧边栏/命令面板作为数据驱动生成导航项；
- `ctx.current_page()`：`reactive::Signal<PageKey>&`，用于响应式高亮当前导航项；
- `ctx.navigation()`：可按值捕获的弱导航句柄；
- `ctx.outlet()`：返回 `std::shared_ptr<RouterOutlet>`，作为普通子控件放入 Shell 布局（通常包在 `ui.expanded(ctx.outlet())` 中占满剩余主内容区）；
- `ctx.overlay_host()` / `ctx.has_overlay_host()`：窗口级浮层托管。

`RouterOutlet`（`<nandina/app/router_outlet.hpp>`）保证换页的**原子性**与**遍历安全性**：若换页请求发生在场景树 `process` / `layout` / `post_layout` / `paint` 遍历阶段，`Outlet` 会记录目标并排入一次延迟换页，同一阶段内多次换页自动合并为最后一次；可通过 `outlet->page()` 查看已挂载页面根节点，`outlet->pending_page()` 查看排队中的待挂页面。

### 5.3 完整示例：带分组侧边栏的常驻壳层

```cpp
#include <nandina/app/nan_window.hpp>
#include <nandina/foundation/nan_logger.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/surface.hpp>

using namespace nandina;

class MainWindow final: public app::NanWindow {
public:
    using NanWindow::NanWindow;

protected:
    void on_setup() override {
        auto routes = app::Routes {}
            .add<OverviewPage>({.address = "overview", .title = "概览"})
            .add<ProjectsPage>({.address = "projects", .title = "项目", .nav_group = "工作区"})
            .add<DetailPage>({.address = "detail", .title = "详情", .show_in_nav = false})
            .add<SettingsPage>({.address = "settings", .title = "设置", .nav_group = "系统"});

        auto& router = use_routes(std::move(routes));

        set_shell([](app::ShellContext& ctx) -> widget::View {
            auto ui = ctx.ui();
            auto nav = ctx.navigation();
            auto& current = ctx.current_page();

            auto sidebar = ui.column().gap(12.0F).width(220.0F);
            for (const auto& section: ctx.routes().nav_sections()) {
                auto group = ui.column().gap(4.0F).width(widget::authoring::fill);
                if (!section.group.empty()) {
                    group.children(
                        ui.make<widget::Label>(std::string(section.group))
                            .typography_role(theme::TypographyRole::caption)
                            .color_token(theme::ColorToken::muted_foreground)
                    );
                }
                for (const auto* entry: section.entries) {
                    const auto key = entry->page_key;
                    auto btn = ui.make<widget::Button>(entry->options.title)
                        .width(widget::authoring::fill)
                        .tone(theme::ButtonTone::primary)
                        .treatment(theme::ButtonTreatment::ghost)
                        .label_align(theme::TextAlign::start)
                        .on_click([nav, key]() {
                            if (auto res = nav.navigate_to(key); !res) {
                                log::error("导航失败：{}", app::describe(res.error()));
                            }
                        })
                        .build();

                    auto& active = ui.computed([&current, key]() {
                        return current.get() == key;
                    });
                    ui.bind(
                        btn,
                        [](widget::Button& node, const bool is_active) {
                            node.set_treatment(
                                is_active ? theme::ButtonTreatment::filled
                                          : theme::ButtonTreatment::ghost
                            );
                        },
                        active
                    );
                    group.children(std::move(btn));
                }
                sidebar.children(std::move(group));
            }

            return ui.row()
                .width(widget::authoring::fill)
                .height(widget::authoring::fill)
                .children(
                    ui.surface(ui.padding(foundation::NanInsets::all(12.0F), std::move(sidebar)))
                        .height(widget::authoring::fill),
                    ui.expanded(ctx.outlet())
                )
                .build();
        });

        (void)router.start<OverviewPage>();
    }
};
```

---

## 6. `NanStore` 跨页面共享存储与状态分层

头文件：`<nandina/app/nan_store.hpp>`。

### 6.1 定义与安装应用级 Store

`NanStore` 是进程级长寿命共享状态容器的基类（禁止拷贝与移动）。应用自定义子类时，在构造函数首个参数接收 `reactive::Graph&` 用来初始化各个 `reactive::Signal<T>` 成员，然后通过 `NanApplication::use_store<StoreT>(args...)` 安装（`use_store` 会自动把 `app.graph()` 作为第一个实参传入）：

```cpp
#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_store.hpp>
#include <nandina/reactive/signal.hpp>

#include <string>

using namespace nandina;

class AppStore final: public app::NanStore {
public:
    explicit AppStore(reactive::Graph& graph, std::string initial_workspace = "默认工作区"):
        workspace_name(graph, std::move(initial_workspace)),
        unsaved_count(graph, 0) {}

    reactive::Signal<std::string> workspace_name;
    reactive::Signal<int> unsaved_count;
};

// 启动入口中安装（早于窗口打开）
int main() {
    app::NanApplication application;
    application.use_store<AppStore>("Nandina Studio");
    MainWindow window(application, {.title = "Nandina Studio", .width = 1200, .height = 800});
    return application.run(window);
}
```

在任意页面内通过 `PageContext::store<AppStore>()` 强类型读取与修改：

```cpp
auto build(app::PageContext& ctx) -> widget::View override {
    auto ui = ctx.ui();
    auto& store = ctx.store<AppStore>();

    auto heading = ui.make<widget::Label>()
        .typography_role(theme::TypographyRole::heading)
        .build();
    ui.bind(heading, &widget::Label::set_text, store.workspace_name);

    return ui.column()
        .gap(12.0F)
        .children(
            std::move(heading),
            ui.make<widget::Button>("标记变更").on_click([&store]() {
                store.unsaved_count.set(store.unsaved_count.get() + 1);
            })
        )
        .build();
}
```

> **作用域安全提示**：上述回调直接捕获 `store` 引用是安全的，因为 `NanStore` 属于 `NanApplication`，寿命长于所有窗口和页面，且页面离开时 `ReactiveScope` 会自动使控件回调守卫失效并解除所有 `ui.bind` / `ui.effect`。在无窗口单元测试场景中，也可以通过 `router.set_store(store)` / `router.clear_store()` 手动绑定。

### 6.2 状态归属决策指南

在设计界面状态时，可以按“谁拥有它、离开页面后是否保留”快速决定存放位置：

| 状态存放位置 | 生命周期 | 适用数据 | 典型例子 |
| --- | --- | --- | --- |
| **强类型 `Page<Params>`** | 本次导航进入期间 | 向下传递的只读输入标识与筛选条件 | 要打开的记录 ID、只读查询条件 |
| **页面局部 `ui.signal(...)`** | 当前页面 `ReactiveScope`（离页自动销毁） | 仅本页关心的瞬态交互状态 | 局部筛选关键词、折叠开关、未提交表单局部态 |
| **页面类成员变量** | 当前 `Page` 实例（离页析构） | 页面级非响应式只读辅助配置 | 构造期计算好的常量配置 |
| **Shell 级 `ui.signal(...)`** | 窗口 Shell 作用域（切页保留，关窗销毁） | 常驻导航壳层自身的 UI 状态 | 侧边栏是否收起、顶栏搜索框展开态 |
| **应用级 `NanStore`** | `NanApplication`（跨页、跨窗口共享） | 跨页面协作的业务数据、全局配置、多步草稿 | 当前工作区、购物车/配置草稿、登录态 |

> **实践建议**：不要把可变业务对象的旧快照塞进 `Params` 当作跨页共享状态——深层页面修改 `NanStore` 后，返回概览页重建时自然能读到最新数据。若需要“编辑 / 取消 / 提交”事务语义，在 `NanStore` 内分别维护 `draft` 与 `committed` 信号即可。

---

## 7. 渐进式重页面加载与耗时诊断

对于包含大量文本段落、复杂卡片或众多表单项的重页面，如果把整页节点都在一次导航事务中同步构建并首次整形，容易在切页时造成明显的单帧卡顿。NandinaUI 提供了内置的分节延迟挂载机制与零稳态开销的结构化计时诊断。

### 7.1 `PageContext::defer_section` 渐进式分节挂载

在 `Page::build(ctx)` 中，只同步构建页面外壳、首屏核心内容以及若干固定高度的占位控件（如 [Skeleton](../components/skeleton.md)），把其余较重的内容节交给 `ctx.defer_section(placeholder, builder, label = {})`：

```cpp
#include <nandina/widget/skeleton.hpp>

auto build(app::PageContext& ctx) -> widget::View override {
    auto ui = ctx.ui();

    // 1. 同步构建首屏简介节
    auto intro = build_intro_section(ui);

    // 2. 创建固定高度占位（保持首帧滚动范围稳定，减少挂载跳动）
    auto charts_placeholder = ui.make<widget::Skeleton>()
        .width(widget::authoring::fill)
        .height(260.0F)
        .build();

    // 3. 注册延迟节：首帧后由 Router 逐帧调用 builder，并在原兄弟位置替换占位
    auto charts_slot = ctx.defer_section(
        std::move(charts_placeholder),
        [](app::PageContext& section_ctx) -> widget::View {
            auto section_ui = section_ctx.ui();
            return build_heavy_charts_section(section_ui);
        },
        "Charts" // 可选诊断标签；留空时自动回退为 placeholder->name()
    );

    return ui.scroll_view(
        ui.column()
            .gap(16.0F)
            .width(widget::authoring::fill)
            .children(std::move(intro), std::move(charts_slot))
    ).build();
}
```

**关键运行语义**：

- **原位替换与单帧预算**：存在 `UiDispatcher` 时，首帧仅绘制页面壳、同步节与占位；后续每个任务排空阶段最多构建并挂载一节，且在**原兄弟索引位置**替换占位，不打乱布局顺序，也不会导致滚动位置回跳。
- **自动取消与弱寿命**：用户在延迟节全部挂载完之前切换页面或关闭窗口，队列中未执行的延迟节会被直接丢弃；内部泵任务只弱引用页面根节点，绝不会延长页面寿命。
- **异常隔离**：单个延迟节的 `builder` 抛出异常时，错误会上报给页面错误处理器（`NanWindow::on_error()`），其余延迟节不受阻断继续挂载。
- **无调度器同步回退**：在没有 `UiDispatcher` 的宿主（例如离屏测试）中，`defer_section` 同步执行全部节，保证测试和离线渲染结果完全确定。
- **上下文寿命**：延迟节 `builder` 收到的 `PageContext&` 同样只在本次调用期间有效，不得跨帧捕获。

### 7.2 结构化计时诊断：`NANDINA_PAGE_TIMING` 与 `set_page_timing_sink`

`NanRouter` 内置了可按需开启的结构化计时通道，覆盖同步切页事务与每一个延迟节的耗时统计。**当日志开关与回调 sink 均未启用时，路由器跳过时钟采样与字符串格式化，稳态开销为零。**

#### 通道 1：环境变量与日志开关

运行应用前设置环境变量 `NANDINA_PAGE_TIMING=1`（通过 `app::parse_page_timing_env()` 解析，忽略首尾 ASCII 空白并大小写不敏感匹配 `1` / `true` / `on` / `yes`），或在运行时调用 `router.set_page_timing_logging(true)`：

```bash
NANDINA_PAGE_TIMING=1 ./my_app
```

路由器会向 `app.router.timing` 日志通道输出由 `app::format_page_timing()` 生成的单行摘要，例如：

```text
page_navigation route='overview' nav=1 status=ok mode=sync build=3.261ms mount=2.194ms total=5.455ms deferred=2
deferred_section route='overview' nav=1 section=0 ('Charts') status=ok mode=async build=1.355ms mount=1.248ms total=2.602ms pending=1
deferred_section route='overview' nav=1 section=1 ('Logs') status=ok mode=async build=0.888ms mount=0.990ms total=1.878ms pending=0
```

#### 通道 2：程序化计时回调（`set_page_timing_sink`）

若需接入自有性能面板、埋点系统或自动化基准测试，可安装 `PageTimingSink`（传空关闭；回调在 UI 线程同步触发，异常会被安全吞并记录，不影响导航返回值与后续延迟节）：

```cpp
router.set_page_timing_sink([](const app::PageTimingEvent& ev) {
    if (ev.total_ms > 16.0) {
        log::warn("慢页面事件：{}", app::format_page_timing(ev));
    }
});
```

#### `PageTimingEvent` 字段速查

| 字段 | 类型 | 含义 |
| --- | --- | --- |
| `kind` | `PageTimingKind` | `page_navigation`（同步换页事务）或 `deferred_section`（单个延迟节挂载） |
| `navigation_id` | `std::uint64_t` | 本 `NanRouter` 实例内从 `1` 单调递增的导航序号，用于串联一次进页及其所有延迟节 |
| `page_key` | `PageKey` | 目标页面的类型键 |
| `route_address` | `std::string` | 路由条目的显示地址（`RouteOptions::address`，未设时可为空） |
| `succeeded` | `bool` | 构建并完成 `RouterOutlet`/占位替换时为 `true`；异常或构建期间页面已退役/占位脱离时为 `false` |
| `async_dispatched` | `bool` | 经 `UiDispatcher` 异步派发为 `true`；`start()` 或无 dispatcher 同步执行为 `false` |
| `section_index` | `std::size_t` | 延迟节的 0 基序号（`page_navigation` 恒为 `0`） |
| `section_label` | `std::string` | 延迟节标签（优先 `defer_section` 传入的 `label`，为空时回退占位节点 `name()`） |
| `pending_sections` | `std::size_t` | 本步完成后队列中剩余待挂载的延迟节数量 |
| `build_ms` | `double` | `Page::build()` 或延迟节 `builder` 耗时（毫秒） |
| `mount_ms` | `double` | 旧帧退役 + `RouterOutlet`/占位替换耗时（毫秒；不含换页后的焦点交接） |
| `total_ms` | `double` | 本步墙钟总耗时（毫秒，不含 `on_error()` 处理耗时） |

---

## 相关文档

- [参考手册首页](README.md)
- [主题、设计系统与样式覆盖](theme_and_styling.md)
- [响应式状态模型](reactive_state.md)
- [布局与尺寸模型](layout_and_constraints.md)
- [入门指南：页面、路由与常驻框架](../getting_started/7_page_and_navigation.md)
- [组件手册：布局容器](../components/layout_containers.md) · [Button](../components/button.md) · [Skeleton](../components/skeleton.md) · [Dialog](../components/dialog.md) · [Breadcrumb](../components/breadcrumb.md)
