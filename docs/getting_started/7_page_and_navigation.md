# 页面、路由与常驻框架

在第 4 章中，我们已经通过继承 `app::NanWindow` 并在 `on_setup()` 里调用 `use_routes` 与 `router.start<FirstPage>()` 搭起了第一个页面。随着应用出现多个功能区域、页面参数、常驻侧边栏导航和跨页面共享状态，界面需要一套清晰的路由与框架结构。

本章会补齐第 4 章留下的路由知识：理清 `Routes`、`RouteOptions`、`RouteEntry` 与 `NanRouter` 的分工，为应用增加多个页面与强类型页面参数，使用 `set_shell()` 搭建常驻侧边栏，并引入应用级 `NanStore` 在页面切换之间保留共享状态。

## 本章目标

- 理解 `Routes`（静态路由表）与 `NanRouter`（运行时路由器），以及 `RouteOptions` / `RouteEntry` 的区别。
- 为页面声明强类型参数（`app::Page<Params>`），并在构建时读取参数。
- 在回调中按值捕获 `Navigation` 并调用 `navigate<PageT>()` 完成页面跳转。
- 使用 `NanWindow::set_shell()` 与 `RouterOutlet` 搭建常驻导航侧边栏，结合信号高亮当前页面。
- 理解页面级局部状态（离开即销毁）与应用级 `NanStore`（跨页保留）的职责边界。

## 建议覆盖的知识点

- `Routes`、`RouteOptions`、`route<PageT>()` / `routes.add<PageT>()` 与 `NanRouter` 的职责划分。
- 页面级 `ReactiveScope` 与单当前页生命周期（进入重建、离开销毁）。
- 类型安全的路由身份与参数传递；框架不依赖字符串路径解析或 RTTI。
- `ShellContext`、`RouterOutlet` 与常驻导航 UI 的所有权关系。
- 导航在 UI 任务阶段提交的原因，以及 `on_error()` 错误兜底。
- `NanApplication::use_store<StoreT>()` 与页面内访问共享 `NanStore`。

> 建议本章以“带侧边栏的 2~3 页小型桌面应用（含页面传参和跨页共享计数/状态）”作为结尾，下一章再为它补齐主题外观、图片与自定义字体。
