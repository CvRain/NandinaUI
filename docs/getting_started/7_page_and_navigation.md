# 页面、路由与常驻框架

在第 4 章中，我们已经通过继承 `app::NanWindow` 并在 `on_setup()` 里调用 `use_routes` 与 `router.start<FirstPage>()` 搭起了第一个页面。到了真实的桌面应用，界面很快会演进为**多个业务页面 + 强类型页面参数 + 常驻导航侧边栏 + 登录访问控制 + 跨页面共享状态**——此时再把全部代码塞进单个 `main.cpp` 就不再合适了。

本章以一个完整的**账号中心(用户登录、个人信息与强类型详情页)**多文件工程为例，系统讲清 NandinaUI 路由与框架层的全部核心机制：定义与合并路由、路由加载策略、强类型与表驱动导航、读取路由状态、受保护页面重定向、常驻外壳 `set_shell()` 以及应用级 `NanStore`。

> 从本章开始示例升级为标准多文件工程，正文只摘录最关键的设计片段与原理解析；完整可编译运行的源码与无头回归测试位于配套仓库的 [`getting_started/07_page_and_navigation/`](https://github.com/CvRain/NandinaExample/tree/main/getting_started/07_page_and_navigation)。

## 本章目标

- 按多文件工程方式拆分应用入口、`NanStore`、路由表、主窗口壳层与独立页面。
- 掌握无参页、可选参数页与必填参数页的定义方式，以及子路由表合并与启动前校验。
- 理解页面按需新建销毁模型，以及使用 `PageContext::defer_section()` 渐进分帧加载重区块的策略。
- 区分编译期强类型导航 `navigate<PageT>()` 与运行期表驱动导航 `navigate_to(PageKey)`。
- 使用 `set_shell()`、`ShellContext::routes()`、`shell.current_page()` 与 `RouterOutlet` 搭建常驻分组侧边栏与实时顶栏。
- 掌握受保护路由的重定向守卫惯用法，以及页面局部状态（`ReactiveScope`）与应用共享状态（`NanStore`）的职责分层。

---

## 1. 从单文件迈向多文件工程

账号中心包含 4 个页面与 1 个应用级状态容器，在 `NandinaExample` 中按职责拆分为以下结构：

```text
getting_started/07_page_and_navigation/
├── meson.build                  # 将业务代码编成静态库，同时供可执行程序与无头测试链接
├── main.cpp                     # 装配 NanApplication、AppStore 与 MainWindow
├── app_store.hpp                # 应用级 NanStore：登录态、用户档案、sign_in / sign_out
├── routes.hpp / routes.cpp      # 拆分 public / account 两个子路由表并合并校验
├── main_window.hpp / .cpp       # use_routes -> set_shell（常驻侧边栏+顶栏）-> start
└── pages/
    ├── home_page.hpp / .cpp         # 概览首页（无参路由）
    ├── login_page.hpp / .cpp        # 登录页（可选参数：重定向原因 + 回跳目标 PageKey）
    ├── profile_page.hpp / .cpp      # 个人信息页（受保护路由 + defer_section 渐进加载）
    └── user_detail_page.hpp / .cpp  # 账号详情页（必填强类型参数，侧边栏不可直达）
```

在 `meson.build` 中，把页面和窗口实现抽成 `static_library` 再通过 `declare_dependency` 暴露，既能让主程序直接链接，也能让无头测试无需打开真实窗口就能复测完整跳转闭环：

```meson
page_and_navigation_lib = static_library(
    '07_page_and_navigation_lib',
    page_and_navigation_sources,
    include_directories: include_directories('.'),
    dependencies: nandina_dep,
)
page_and_navigation_dep = declare_dependency(
    link_with: page_and_navigation_lib,
    include_directories: include_directories('.'),
    dependencies: nandina_dep,
)
executable('07_page_and_navigation', 'main.cpp', dependencies: page_and_navigation_dep)
```

---

## 2. 定义路由：类型身份、三种页面形态与模块化合并

### 2.1 路由身份是 C++ 页面类型，而不是字符串路径

与 Web 前端常见框架不同，NandinaUI 的路由匹配**不解析 URL 字符串，也不依赖 RTTI**。每个页面类型在编译期拥有唯一的分类类型令牌 `app::PageKey`（`app::page_key<HomePage>()`）。`RouteOptions::address` 只是给顶栏、面包屑与日志展示的静态可读名字，不参与路由匹配——因此重命名显示地址永远不会导致跳转失效。

### 2.2 三种页面声明形态

按是否需要参数，页面基类 `app::Page<ParamsT>` 支持三种非常清晰的表达：

1. **无参页面（`app::Page<>`）**：如 `HomePage`、`ProfilePage`，默认可构造，可直接出现在导航菜单中。
2. **可选参数页面（参数结构体可默认构造）**：如 `LoginPage`——平时可以从侧边栏无参点进；被其他页面重定向进来时又能携带提示文案与回跳目标：
   ```cpp
   struct LoginParams {
       std::string reason;
       nandina::app::PageKey redirect_to = {};
   };

   class LoginPage final : public nandina::app::Page<LoginParams> {
   public:
       using Page::Page; // 允许无参构造与带 LoginParams 构造
       [[nodiscard]] auto build(nandina::app::PageContext& context)
           -> nandina::widget::View override;
   };
   ```
3. **必填参数页面（显式禁用默认构造）**：如 `UserDetailPage`——没有参数时页面没有意义，直接 `UserDetailPage() = delete;`：
   ```cpp
   struct UserDetailParams {
       std::string section;
       std::string username;
       std::string role;
   };

   class UserDetailPage final : public nandina::app::Page<UserDetailParams> {
   public:
       UserDetailPage() = delete;
       explicit UserDetailPage(UserDetailParams params);
       [[nodiscard]] auto build(nandina::app::PageContext& context)
           -> nandina::widget::View override;
   };
   ```
   当 `PageT` 不可默认构造时，`app::route<PageT>()` 会在编译期把 `RouteEntry::activate` 置为 `nullptr`；即使忘了设 `show_in_nav = false`，`Routes::nav_entries()` 也会自动把它过滤掉，彻底杜绝侧边栏出现“点了没反应”的死菜单项。

### 2.3 拆分模块子路由表与启动前校验

中大型项目可以按业务域各自返回一份 `app::Routes`，最后经 `Routes::add(Routes)` 按声明顺序合并，并用 `routes.validate()` 提前自查（拒绝空表、重复页面类型或重复非空 `address`）：

```cpp
auto build_public_routes() -> app::Routes {
    app::Routes routes{};
    routes
        .add<HomePage>({.address = "home", .title = "概览首页", .nav_group = "常规"})
        .add<LoginPage>({.address = "auth/login", .title = "账号登录", .nav_group = "常规"});
    return routes;
}

auto build_account_routes() -> app::Routes {
    app::Routes routes{};
    routes
        .add<ProfilePage>({
            .address = "account/profile", .title = "个人信息", .nav_group = "账号中心",
        })
        .add<UserDetailPage>({
            .address = "account/detail",
            .title = "账号详情",
            .nav_group = "账号中心",
            .show_in_nav = false,
        });
    return routes;
}

auto build_app_routes() -> app::Routes {
    app::Routes routes{};
    routes.add(build_public_routes()).add(build_account_routes());
    if (const auto valid = routes.validate(); !valid) {
        throw std::logic_error("invalid app routes: " + app::describe(valid.error()));
    }
    return routes;
}
```

路由表在交给 `use_routes(std::move(routes))` 后即**冻结为只读**，运行期查表全程无锁且确定。

---

## 3. 路由加载策略：单页按需重建与 `defer_section` 分帧加载

### 3.1 页面级策略：每次进入新建，离开即退役销毁

`NanRouter` 采用**单当前页**模型（不维护隐式历史页面栈）：
1. 每次导航都会先构造全新的 `Page` 实例、独立 `ReactiveScope` 和 `AsyncScope`，并调用 `build(context)`；
2. 如果新页面 `build()` 期间抛出异常，错误会送往 `NanWindow::on_error()`（或 `set_page_error_handler`），**旧页面保持完好不被破坏**；
3. 新页面构建成功后，旧页面才进入退役流程：回调守卫失效、取消异步任务、清理焦点、由 `RouterOutlet` 原子替换根节点，最后销毁旧 `ReactiveScope`；
4. 因此，页面内的局部状态（如 `LoginPage` 的密码输入与错误提示）在离开后会自动释放，不会在后台持续占用内存或泄露订阅。

### 3.2 重区块级策略：`PageContext::defer_section()` 渐进分帧挂载

如果某个页面下半区包含大量卡片、报表或明细列表，一次性全在首帧建完容易让换页出现卡顿。NandinaUI 提供了 `PageContext::defer_section(placeholder, builder, label)`：
- **首帧**：先把一个**固定高度的轻量占位**（例如 `Card` + `Skeleton`）挂入页面树，立刻出画面；
- **后续帧**：`NanRouter` 经 `UiDispatcher` 每帧泵送一个延迟节，在原兄弟位置把占位替换成真实视图；
- **中途离开安全**：如果用户还没等延迟节建完就切去别的页面，队列会自动清空，已排队的任务直接丢弃。

在 `ProfilePage::build()` 中的典型用法：

```cpp
auto activity_placeholder = ui.make<widget::Card>()
    .width(scene::fill)
    .height(168)
    .child(ui.column(
        ui.make<widget::Label>("正在加载最近活动...")
            .typography_role(theme::TypographyRole::caption),
        ui.make<widget::Skeleton>(widget::SkeletonVariant::text, 3).width(scene::fill)
    ).width(scene::fill).gap(10))
    .build();

auto activity_section = std::static_pointer_cast<scene::NanControl>(
    context.defer_section(
        std::move(activity_placeholder),
        [activities = profile.recent_activities](app::PageContext& deferred_ctx) {
            const auto section_ui = deferred_ctx.ui();
            auto list = section_ui.column().width(scene::fill).gap(8);
            for (const auto& item : activities) {
                list.children(section_ui.make<widget::Label>("• " + item).width(scene::fill));
            }
            return section_ui.make<widget::Card>().width(scene::fill).child(list).build();
        },
        "profile.activity"
    )
);
```

### 3.3 观测页面与分节耗时

想排查哪一页或哪一节变慢时，无需手工打点：启动程序时设置环境变量 `NANDINA_PAGE_TIMING=1`（或在代码里调用 `router.set_page_timing_sink(...)`），框架就会按每次导航与每个 `defer_section` 输出 `build_ms`、`mount_ms` 与 `total_ms`（未开启时零时钟与格式化开销）。

### 3.4 常见架构疑问：切页时如何不中断后台请求、不丢失现场？

NandinaUI `1.0` 的 `NanRouter` 刻意保持“单当前页、离开即销毁”，不内置页面级 `keep-alive` 缓存，以防后台隐藏页持续泄漏订阅、定时器和内存。那么遇到下面这类真实需求该怎么组织？

> **典型场景**：应用联网运行，页面 A 和页面 B 都需要持续与服务器通信（例如每 3 秒发一次 `http.get` 心跳检测），同时用户会频繁在 A、B 之间来回切换查看和操作数据。

按需求性质，在 `1.0` 中有三种清晰的分层解法：

1. **后台轮询 / 联网心跳与业务状态（最推荐）：放进应用服务或 `NanStore`，页面只做订阅视图**
   - 心跳检测本质上是**应用/会话级数据流**，不应绑在某一个页面实例上——即便框架支持页面缓存，把轮询绑在页面里也容易因切页反复起停或重复启动多个定时任务。
   - 正确做法：在应用级服务（或 `NanStore` 配套后台任务）中维持唯一一条每 3 秒心跳轮询，收到响应后通过 `UiDispatcher` 把最新数据写入 `NanStore` 中的 `Signal<T>`；页面 A 和页面 B 只需在 `build()` 里订阅该 `Signal<T>`。无论用户在 A/B 之间切换多少次，心跳既不会中断也不会重复发起，切换后还能立刻看到最新服务端状态；表单草稿、筛选条件等交互现场同样可以放进 `NanStore` 随重建自动还原。
2. **同一工作区内确实需要保留整棵控件树（如复杂画布、滚动位置、选区/撤销栈）**：用 `Tabs` 或 `Stack` + `set_visible(bool)`
   - 把高频互切的视图作为同一路由内的多个子面板挂载在 `Tabs` 或 `Stack` 中，切换时仅调整可见性而不走 `NanRouter` 重建，整棵控件树和内部焦点/选区都会原样留在内存里。
3. **跨全窗口的常驻条带或工具面板**：放进 `set_shell()` 外壳
   - 像全局连接状态灯、心跳延迟指示器、底部日志抽屉，直接构建在 `set_shell()` 里，整个窗口生命周期只建一次，切换任何页面都不会销毁。

---

## 4. 导航到路由：编译期强类型 vs 运行期表驱动

NandinaUI 将导航入口统一收敛在轻量可拷贝的 `app::Navigation` 句柄上（由 `context.navigation()` 或 `shell.navigation()` 获取）：

| 调用方式 | 返回值 | 适用场景 |
| --- | --- | --- |
| `nav.navigate<ProfilePage>()` | `bool` | 编译期已知目标无参页面（或可默认构造页面） |
| `nav.navigate<UserDetailPage>(params)` | `bool` | 编译期已知目标页面，向下传递强类型参数 |
| `nav.navigate_to(page_key)` | `std::expected<bool, NavigationError>` | 运行期从路由表枚举（侧边栏、命令面板）或重定向回跳 |

两种写法的对比：

```cpp
// 1. 编译期强类型传参（字段类型错误直接编译失败）
const auto nav = context.navigation();
(void)nav.navigate<UserDetailPage>(UserDetailParams{
    .section = "permissions",
    .username = profile.username,
    .role = profile.role,
});

// 2. 运行期按 PageKey 跳转（精确处理失败原因）
if (const auto res = nav.navigate_to(target_key); !res) {
    // 可能值：unavailable / invalid_key / unknown_route / requires_params
    log::warn("Navigation failed: {}", app::describe(res.error()));
}
```

> **重要约定**：
> 1. 回调里永远**按值捕获 `const auto nav = context.navigation()`**，切勿按引用捕获 `PageContext&`（`PageContext` 仅在 `build()` 期间有效）。
> 2. 在带 `UiDispatcher` 的窗口中，`navigate()` 会把请求排入下一个 UI 任务并在帧内安全换页；如果在同一帧里连续触发多次导航，路由器会自动**合并请求、只生效最后一次**，避免无谓重建中间页面。

---

## 5. 常驻外壳与读取路由状态：`set_shell` 与 `RouterOutlet`

真实桌面应用通常有常驻侧边栏与顶栏，切换页面时只替换右侧内容区，而不是把整棵窗口树推倒重来。

### 5.1 严格的三步初始化顺序

在 `MainWindow::on_setup()` 中必须严格按以下顺序配置：

```cpp
void MainWindow::on_setup() {
    // 1. 注册并冻结路由表
    auto& router = use_routes(build_app_routes());

    // 2. 安装常驻外壳（必须在 start() 之前；只构建一次，跨页面常驻）
    set_shell([this](app::ShellContext& shell) {
        return build_shell(shell);
    });

    // 3. 启动初始页面，将首屏挂载进 shell.outlet()
    if (!router.start<HomePage>()) {
        throw std::runtime_error("07_page_and_navigation: failed to start HomePage");
    }
}
```

### 5.2 用 `ShellContext` 读取路由元数据与响应式当前页

因为 `set_shell()` 执行在 `start()` 之前（此时还没有任何当前页面），外壳必须通过响应式信号观察“当前在哪一页”：

- **`shell.routes().nav_sections()`**：把 `show_in_nav == true` 且可默认构造的路由条目按 `nav_group` 首次出现顺序分好组，侧边栏直接遍历生成菜单，新增页面时**无需改侧边栏代码**；
- **`shell.current_page()`**：返回 `reactive::Signal<app::PageKey>&`，每次成功换页自动更新——直接用 `ui.computed(...)` 派生菜单高亮样式与顶栏当前标题/地址；
- **`shell.outlet()`**：返回 `std::shared_ptr<app::RouterOutlet>`，把它放进布局槽位（如 `ui.expanded(shell.outlet())`），活跃页面就会自动渲染在这里。

```cpp
const auto& routes = shell.routes();
auto& current_page = shell.current_page();

// 侧边栏单项：订阅 current_page 自动高亮，点击走表驱动 navigate_to
for (const auto* entry : section.entries) {
    const auto target_key = entry->page_key;
    auto& item_tone = ui.computed([&current_page, target_key] {
        return current_page.get() == target_key ? theme::ButtonTone::primary
                                                : theme::ButtonTone::secondary;
    });
    auto& item_treatment = ui.computed([&current_page, target_key] {
        return current_page.get() == target_key ? theme::ButtonTreatment::filled
                                                : theme::ButtonTreatment::ghost;
    });

    nav_list.children(
        ui.make<widget::Button>(entry->options.title)
            .width(scene::fill)
            .text_align(theme::TextAlign::start)
            .tone(item_tone)
            .treatment(item_treatment)
            .on_click([nav, target_key] {
                if (const auto res = nav.navigate_to(target_key); !res) {
                    log::warn("Navigation failed: {}", app::describe(res.error()));
                }
            })
    );
}

// 顶栏状态：实时显示当前路由的 title 与 address
auto& current_title = ui.computed([&routes, &current_page] {
    if (const auto* entry = routes.find(current_page.get()); entry != nullptr) {
        return entry->options.title;
    }
    return std::string("未选择页面");
});
```

在窗口或测试代码中，也可以通过 `NanRouter` 直接同步查询当前路由状态：`router.current_page_key()`、`router.current_address()`、`router.current_entry()` 与 `router.is_current(app::page_key<ProfilePage>())`。

![概览首页与常驻分组侧边栏：顶栏实时显示当前标题与 route://home，左下角显示未登录访客态](images/7_page_and_navigation_1.png)

---

## 6. 重定向与访问守卫：受保护路由的显式写法

很多开发者会问：“用户没登录时点了侧边栏的‘个人信息’，怎么拦截并重定向到登录页，登录完再自动跳回去？”

NandinaUI 刻意**不内置黑盒式的字符串路由守卫中间件**，而是鼓励在受保护页面的 `build()` 入口用普通、可单步调试的 C++ 逻辑直接完成检查与重定向：

```cpp
// pages/profile_page.cpp
auto ProfilePage::build(app::PageContext& context) -> widget::View {
    const auto ui = context.ui();
    const auto nav = context.navigation();
    auto& store = context.store<AppStore>();

    // 1. 访问守卫：未登录则立刻提交异步重定向，并把“原本想去的页面键”传给登录页
    if (!store.logged_in.peek()) {
        (void)nav.navigate<LoginPage>(LoginParams{
            .reason = "个人信息页需要登录后才能查看，已自动重定向到登录页。",
            .redirect_to = app::page_key<ProfilePage>(),
        });
        return ui.center(
            ui.make<widget::Label>("正在重定向到登录页...")
                .typography_role(theme::TypographyRole::caption)
        ).width(scene::fill).height(scene::fill).build();
    }
    // ... 已登录：正常渲染个人信息卡片与 defer_section ...
}
```

而在 `LoginPage` 登录成功后，只要检查 `params().redirect_to` 是否有效，就可以用 `nav.navigate_to(redirect_target)` 无缝带用户回到刚才被拦截的目标页：

```cpp
// pages/login_page.cpp
if (redirect_target.valid()) {
    if (const auto result = nav.navigate_to(redirect_target); !result) {
        log::warn("Redirect target failed: {}", app::describe(result.error()));
        (void)nav.navigate<ProfilePage>();
    }
    return;
}
(void)nav.navigate<ProfilePage>();
```

同理，在侧边栏或个人信息页点击“退出登录”时，只需先 `store.sign_out()` 再 `nav.navigate<LoginPage>(LoginParams{.reason = "已安全退出..."})` 即可完成登出重定向。整条链路没有隐藏配置、不拼 URL query，全程受编译器类型检查保护。

![账号登录页：密码输入采用 TextInputPurpose::password 掩码，表单草稿托管在页面级 ReactiveScope 中](images/7_page_and_navigation_2.png)

![登录成功后进入个人信息页：常驻外壳左下角实时同步为 Alice Chen，下半区最近活动由 defer_section 分帧挂载完成](images/7_page_and_navigation_3.png)

---

## 7. 跨页面共享状态：`NanStore` 与状态分层

因为页面离开就会销毁自身的 `ReactiveScope`，像“当前登录账号”这种需要跨页面持久存在的状态，应当放进继承自 `app::NanStore` 的应用级存储中，并在 `main.cpp` 中通过 `app.use_store<AppStore>()` 安装：

```cpp
// main.cpp
app::NanApplication app;
auto& store = app.use_store<account_portal::AppStore>();
account_portal::MainWindow window{app, store, config};
return app.run(window);
```

- 在任意页面内通过 `auto& store = context.store<AppStore>();` 读取与修改（底层用类型令牌 `StoreKey` 校验类型匹配，同样无需 RTTI）；
- 在常驻外壳 `MainWindow::build_shell()` 中可以直接使用窗口持有的 `store_` 引用，让侧边栏底部的用户名和“退出登录”按钮实时跟随登录态变化；
- `AppStore::sign_in()` / `sign_out()` 内部用 `reactive::batch(graph_, ...)` 包裹多条信号写入，确保顶栏、侧边栏和页面只刷新一次。

### 状态到底该放哪里？

| 状态归属 | 承载机制 | 生命周期 | 典型例子 |
| --- | --- | --- | --- |
| 页面局部状态 | `ui.signal` / `ui.computed`（`ReactiveScope`） | 进入页面创建，离开即销毁 | 登录表单草稿、报错提示、折叠展开态 |
| 向下路由传参 | `app::Page<ParamsT>` + `params()` | 绑定于本次进入的页面实例 | `LoginParams{reason, redirect_to}`、`UserDetailParams{section, ...}` |
| 跨页应用状态 | `app::NanStore` + `app.use_store<T>()` | 跟随 `NanApplication` 存活 | 登录会话、当前用户档案、全局通知列表 |

---

## 8. 完整参考代码与运行体验

完整工程已收录在配套仓库 `NandinaExample` 中，可直接拉取并运行：

- 工程目录：[`getting_started/07_page_and_navigation/`](https://github.com/CvRain/NandinaExample/tree/main/getting_started/07_page_and_navigation)
  - 入口与 Store：[`main.cpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/07_page_and_navigation/main.cpp) · [`app_store.hpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/07_page_and_navigation/app_store.hpp)
  - 路由与常驻壳层：[`routes.cpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/07_page_and_navigation/routes.cpp) · [`main_window.cpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/07_page_and_navigation/main_window.cpp)
  - 页面实现：[`home_page.cpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/07_page_and_navigation/pages/home_page.cpp) · [`login_page.cpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/07_page_and_navigation/pages/login_page.cpp) · [`profile_page.cpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/07_page_and_navigation/pages/profile_page.cpp) · [`user_detail_page.cpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/07_page_and_navigation/pages/user_detail_page.cpp)
- 无头回归测试：[`tests/page_and_navigation.cpp`](https://github.com/CvRain/NandinaExample/blob/main/tests/page_and_navigation.cpp)

在 `NandinaExample` 根目录编译并运行：

```bash
meson compile -C buildDir 07_page_and_navigation
NANDINA_PAGE_TIMING=1 ./buildDir/getting_started/07_page_and_navigation/07_page_and_navigation
```

也可以直接运行无头测试，不打开原生窗口即自动验证路由分组、`requires_params` 保护、未登录重定向、`defer_section` 挂载与退出登录闭环：

```bash
meson test -C buildDir page_and_navigation --print-errorlogs
```

运行窗口后推荐按这个顺序体验一遍：
1. 启动位于「概览首页」，直接点击左侧「个人信息」——观察顶栏自动跳到 `route://auth/login`，登录页顶部出现黄色访问提示；
2. 点击「一键填充演示账号」再点「立即登录」——观察自动回跳到「个人信息」页，侧边栏底部实时显示 `Alice Chen (平台架构师)`，下半区最近活动经 `defer_section` 平滑挂载（同时终端打印 `profile.activity` 耗时）；
3. 点击「查看权限详情（带参路由）」进入 `route://account/detail`，在权限清单与安全摘要间切换，再点「退出登录」验证会话清空与重定向守卫。

![强类型参数详情页：由 UserDetailParams 传入 section=permissions，顶栏同步为账号详情且侧边栏不展示该必填参数页](images/7_page_and_navigation_4.png)

---

## 9. 路由与外壳常见坑速查

1. **在 `start()` 之后才调 `set_shell()`**：会导致启动顺序错误或首屏挂载异常，请始终保持 `use_routes()` → `set_shell()` → `start()`。
2. **在按钮回调中按引用捕获 `PageContext&`**：`PageContext` 是构建期临时对象，回调中应按值捕获 `context.navigation()`，需要持久化状态请通过 `context.store<AppStore>()` 或页面信号持有。
3. **把强类型必填参数页留在侧边栏并忽略 `navigate_to()` 返回值**：必填参数页应显式禁用默认构造并设 `show_in_nav = false`，表驱动调用点应检查 `std::expected<bool, NavigationError>`。
4. **给 `defer_section` 使用零高度占位**：若占位高度为 `0`，延迟节挂载完成时会引起滚动区域突然跳动；请为占位指定接近真实区块的固定高度（如 `Skeleton` 卡片）。

---

## 最后

到这里，你已经具备搭建真实多页桌面应用的完整骨架：模块化的路由表、类型安全的页面参数、常驻导航壳层、受保护路由重定向、跨页 `NanStore` 以及分帧加载策略。

在 [下一章：主题、设计令牌与资源打包](8_theme_and_resources.md) 中，我们会继续完善应用的外观与资产管理：动态切换亮暗外观与内置主题家族、使用语义令牌，以及用 `nanres` 打包字体与图片资源。

如需查阅 `Routes`、`NanRouter`、`ShellContext` 与 `PageTimingEvent` 的全部底层签名，请参阅 [路由与页面参考](../references/routing_and_pages.md)。

## 本章涉及的核心 API

- 页面与参数：`app::Page<>`、`app::Page<ParamsT>`、`Page::params()`、`app::PageKey`、`app::page_key<PageT>()`。
- 路由注册与校验：`app::Routes`、`app::RouteOptions`、`Routes::add<PageT>()`、`Routes::add(Routes)`、`Routes::validate()`、`Routes::nav_sections()`。
- 导航与加载：`app::Navigation`、`Navigation::navigate<PageT>()`、`Navigation::navigate_to(PageKey)`、`app::NavigationError`、`PageContext::defer_section()`、`NANDINA_PAGE_TIMING`。
- 常驻壳层与共享状态：`NanWindow::use_routes()`、`NanWindow::set_shell()`、`app::ShellContext`、`app::RouterOutlet`、`app::NanStore`、`NanApplication::use_store<StoreT>()`、`PageContext::store<StoreT>()`。
