# 组织多页面应用与状态分层

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与避坑提要；示例代码与正文由维护者补充后协作完善。

<!-- 导语：当页面数量超过三五个、侧边栏需要分组且页面间开始共享草稿与会话状态时，把所有路由和状态堆在单个 `main.cpp` 会迅速失控。本篇介绍 1.0 推荐的多页面工程骨架与状态分层边界。 -->

## 你会学到

- 用 `Routes::add(...)` 拆分模块化子路由表，并通过 `RouteOptions::nav_group` 与 `Routes::nav_sections()` 自动驱动分组侧边栏。
- 用 `NanWindow::set_shell(...)` 与 `ShellContext` 搭建跨页常驻外壳（侧边栏、顶栏、全局状态栏与 `RouterOutlet`）。
- 清晰划分四层状态：局部 `Signal`、页面参数 `Page<ParamsT>`、跨页共享 `NanStore`，以及路由当前页信号 `current_page()`。
- 用 `PageContext::defer_section(...)` 拆分重页面首帧，并用 `NANDINA_PAGE_TIMING` / `set_page_timing_sink` 观测切页耗时。

## 开始之前

- 建议先阅读：[页面、路由与常驻框架](../getting_started/7_page_and_navigation.md)、[更完整的窗口](../getting_started/4_more_complete_window.md)
- 涉及组件：[`布局容器`](../components/layout_containers.md)、[`Tabs`](../components/tabs.md)、[`Breadcrumb`](../components/breadcrumb.md)、[`Skeleton`](../components/skeleton.md)
- 相关原理：[路由与页面组织](../references/routing_and_pages.md)、[窗口与应用生命周期](../references/application_and_window.md)、[响应式状态](../references/reactive_state.md)

## 第一步：按业务域拆分 `Routes` 并自动生成分组导航

- 每个业务模块提供返回 `app::Routes` 的注册函数，在入口用 `routes.add(sub_routes)` 按声明顺序合并；`NanWindow::use_routes(std::move(routes))` 会调用 `Routes::validate()` 校验非空、页面类型不重复、非空显示地址不重复。
- 路由身份是编译期类型键 `PageKey`（而非字符串 `address`）；需要参数的详情页继承 `app::Page<DetailParams>`（非默认可构造），并将其 `RouteOptions::show_in_nav` 设为 `false`。
- 侧边栏直接消费 `shell.routes().nav_sections()`，无需手写 `if/else` 分发链：点击项直接调用 `shell.navigation().navigate_to(entry->page_key)`，高亮状态绑定 `shell.current_page()`。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示模块化 Routes::add(...)、RouteOptions{.nav_group = ...}、
// 以及在 set_shell 中遍历 shell.routes().nav_sections() 构建侧边栏。
```

## 第二步：划分状态分层（`Signal` / `Params` / `NanStore`）

- **页面内临时状态**（筛选词、折叠态、输入草稿）：放进 `Page::build(PageContext& ctx)` 中的 `ui.signal<T>(...)`，随页面退役的 `ReactiveScope` 自动清理。
- **向下传参**（如从列表进入详情页的实体 ID）：定义为强类型 `struct DetailParams` 并经 `navigation.navigate<DetailPage>(params)` 传入，页面内用 `params()` 读取。
- **跨页共享与持久化状态**（登录用户、全局筛选、未保存工作区）：定义继承自 `app::NanStore` 的应用 Store，在启动期通过 `app.use_store<AppStore>()` 安装，页面中经 `ctx.store<AppStore>()` 访问。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 定义 AppStore : app::NanStore，展示 app.use_store<AppStore>() 安装、
// ctx.store<AppStore>() 读写与 navigate<DetailPage>(DetailParams{...}) 传参。
```

## 第三步：用 `defer_section` 拆解重页面首帧并接入错误与耗时钩子

- 当某页包含多个复杂分区导致切页卡顿时，用 `ctx.defer_section(placeholder, builder, "section_label")` 先挂载固定高度占位（如 [`Skeleton`](../components/skeleton.md)），让路由在首帧后的后续帧逐节构建并原位替换；中途切走页面会自动丢弃剩余待建节。
- 覆写 `NanWindow::on_error(std::exception_ptr)`（或测试中调用 `NanRouter::set_page_error_handler`）兜底页面构建期异常：构建失败时旧页面保持完整不白屏。
- 性能排查时可设置环境变量 `NANDINA_PAGE_TIMING=1` 或调用 `router.set_page_timing_sink(...)` 收集 `PageTimingEvent`（`build_ms` / `mount_ms` / `total_ms`）。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示 PageContext::defer_section(placeholder, builder, "metrics")
// 与 NanWindow::on_error / NanRouter::set_page_timing_sink 的用法。
```

## 完整示例

<!-- TODO: 补充包含 3 个页面（概览页、列表页、带参详情页）+ 分组侧栏外壳 + AppStore 的精简示例，或链接至 NandinaExample。 -->

## 什么时候不要这样做

- **在按钮回调中按引用捕获 `PageContext&`**：`PageContext` 仅在 `build()` 当次调用期间有效；回调中如需触发导航，必须按值捕获可拷贝的 `app::Navigation`（`auto nav = ctx.navigation()`）。
- **把所有页面局部状态都塞进全局 `NanStore`**：这会让已经离开的页面持续占用内存、破坏状态隔离，甚至下次进入页面时残留旧输入；只有真正跨页共享的状态才放进 `NanStore`。
- **拿 `RouteOptions::address` 当作路由匹配键**：`address` 仅用于显示和日志，页面身份永远是 `PageKey`；不要自己维护字符串到页面的映射表。
- **给 `defer_section` 传入高度为 0 的占位节点**：延迟节逐一挂载时会造成严重的滚动条跳动与布局抖动；应尽量给占位符设定接近真实内容的固定高度。

## 常见问题

- **Q：为什么在 `set_shell(...)` 里调用 `shell.navigation().navigate_to(...)` 时，某些页面会返回 `NavigationError::requires_params`？**
  A：<!-- TODO: 说明不可默认构造的带参页面无法通过无参 `navigate_to(key)` 进入，应通过 `nav_entries()`/`nav_sections()` 自动过滤并用 `navigate<PageT>(params)` 跳转。 -->
- **Q：页面内点击按钮触发 `navigate<NextPage>()` 后，旧页面的 `Effect` 和异步任务什么时候停止？**
  A：<!-- TODO: 说明路由异步/事务换页与 `retire_frame` 退役顺序：先失效旧页面 `ReactiveScope` 与 `AsyncScope`，再交由 `RouterOutlet` 原子替换根节点。 -->
- **Q：为什么不在启动后动态往 `NanRouter` 里追加新路由？**
  A：<!-- TODO: 说明 1.0 路由表在 `configure()` / `use_routes()` 时一次性校验并冻结的设计原因，以及按权限控制侧栏可见性的推荐做法。 -->

## 延伸阅读

- 相关专题：[异步任务、后台线程与加载反馈](06_async_and_loading_states.md)、[组织浮层、弹窗与菜单交互](03_overlays_and_menus.md)
- 组件参考：[`Tabs`](../components/tabs.md)、[`Breadcrumb`](../components/breadcrumb.md)、[`Skeleton`](../components/skeleton.md)
- 原理参考：[路由与页面组织](../references/routing_and_pages.md)、[窗口与应用生命周期](../references/application_and_window.md)
