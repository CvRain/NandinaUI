# 组织多页面应用与状态分层

当页面超过三五个、侧边栏需要分组且跨页共享状态增多时，把路由和状态全塞在 `main.cpp` 会迅速变乱。本篇给出一套可直接套用的多页面骨架：模块化路由、自动分组侧边栏、清晰的状态分层，以及重页面首帧拆分。

## 你会学到

- 用 `Routes::add(...)` 拆分模块化子路由表，并用 `shell.routes().nav_sections()` 自动生成分组侧边栏。
- 划清三层状态归属：页面局部 `Signal`、向下传参 `Page<ParamsT>`、跨页共享 `NanStore`。
- 用 `PageContext::defer_section(...)` 拆解重页面首帧，并用 `set_page_timing_sink` / `NANDINA_PAGE_TIMING` 观测切页耗时。

## 开始之前

- 建议先阅读：[页面、路由与常驻框架](../getting_started/7_page_and_navigation.md)、[更完整的窗口](../getting_started/4_more_complete_window.md)
- 涉及组件：[`布局容器`](../components/layout_containers.md)、[`Tabs`](../components/tabs.md)、[`Breadcrumb`](../components/breadcrumb.md)、[`Skeleton`](../components/skeleton.md)
- 原理延伸：[路由、页面与状态共享](../references/routing_and_pages.md)、[窗口与应用生命周期](../references/application_and_window.md)

---

## 第一步：按业务域拆分 `Routes` 并自动生成分组侧栏

每个业务模块导出一个返回 `app::Routes` 的函数，入口按声明顺序用 `routes.add(...)` 合并。需要传参的详情页设置 `.show_in_nav = false`，侧栏遍历 `shell.routes().nav_sections()` 即可自动按 `nav_group` 分段：

```cpp
// 按业务域拆分路由表
auto workspace_routes() -> app::Routes {
    app::Routes routes{};
    routes
        .add<OverviewPage>(app::RouteOptions{
            .address = "workspace/overview",
            .title = "工作台概览",
            .nav_group = "工作区",
        })
        .add<ProjectDetailPage>(app::RouteOptions{
            .address = "workspace/project-detail",
            .title = "项目详情",
            .show_in_nav = false, // 需传参，不展示在侧栏
        });
    return routes;
}

// 在 NanWindow::on_setup() 内合并路由并安装外壳
app::Routes routes{};
routes.add(workspace_routes()).add(system_routes());
auto& router = use_routes(std::move(routes));

set_shell([](app::ShellContext& shell) {
    const auto& ui = shell.ui();
    const auto nav = shell.navigation();
    auto& current_page = shell.current_page();

    auto sidebar_col = ui.column().width(200.0F).gap(6.0F).build();
    for (const auto& section : shell.routes().nav_sections()) {
        if (!section.group.empty()) {
            sidebar_col->add(
                ui.make<widget::Label>(std::string(section.group))
                    .typography_role(theme::TypographyRole::caption)
                    .color_token(theme::ColorToken::muted_foreground)
                    .build()
            );
        }
        for (const auto* entry : section.entries) {
            const auto target_key = entry->page_key;
            auto btn = ui.make<widget::Button>(entry->options.title)
                .width(scene::fill)
                .text_align(theme::TextAlign::start)
                .on_click([nav, target_key] { (void)nav.navigate_to(target_key); })
                .build();
            auto& treatment = ui.computed([&current_page, target_key] {
                return current_page.get() == target_key
                    ? theme::ButtonTreatment::tonal
                    : theme::ButtonTreatment::ghost;
            });
            ui.bind(btn, &widget::Button::set_treatment, treatment);
            sidebar_col->add(std::move(btn));
        }
    }

    return ui.row(sidebar_col, ui.expanded(shell.outlet()))
        .width(scene::fill)
        .height(scene::fill)
        .build();
});

(void)router.start<OverviewPage>();
```

---

## 第二步：划清三层状态（`Signal` / `Params` / `NanStore`）

| 状态类型 | 放哪里 | 生命周期 | 适用场景 |
| --- | --- | --- | --- |
| 页面内临时态 | `Page::build()` 内的 `ui.signal<T>()` | 切页自动清理 | 搜索框草稿、展开折叠、临时勾选 |
| 向下跳转参数 | `struct DetailParams` + `app::Page<DetailParams>` | 绑定单次导航 | 从列表点进某条记录的 ID / 标题 |
| 跨页共享状态 | 继承 `app::NanStore` + `app.use_store<T>()` | 跟随 `NanApplication` | 登录会话、工作区配置、全局未读数 |

定义并消费跨页 `NanStore` 与带参页：

```cpp
class WorkspaceStore final : public app::NanStore {
public:
    explicit WorkspaceStore(reactive::Graph& graph)
        : workspace_name(graph, "Nandina Studio") {}

    reactive::Signal<std::string> workspace_name;
};

// main() 启动时注册（NanApplication 自动传入 graph）
(void)application.use_store<WorkspaceStore>();

// 带参页面定义与跳转
struct ProjectDetailParams {
    int project_id = 0;
    std::string title;
};

class ProjectDetailPage final : public app::Page<ProjectDetailParams> {
public:
    // 显式只提供带参构造（不可默认构造），从而在无参 navigate_to() 时触发 requires_params 保护
    explicit ProjectDetailPage(ProjectDetailParams p)
        : Page(std::move(p)) {}

    auto build(app::PageContext& ctx) -> std::shared_ptr<scene::NanNode2D> override {
        auto& store = ctx.store<WorkspaceStore>();
        const auto nav = ctx.navigation(); // 回调中按值捕获 nav，切勿捕获 ctx&
        const auto& p = params();
        // ...
    }
};

// 跳转时强类型传参：
(void)nav.navigate<ProjectDetailPage>(ProjectDetailParams{.project_id = 101, .title = "客户端重构"});
```

---

## 第三步：用 `defer_section` 拆解重页面首帧并观测耗时

如果某个页面下方有复杂的图表/列表区块导致切页卡顿，先放一个**固定高度**的 `Skeleton` 占位，再用 `ctx.defer_section(...)` 让路由在首帧后的下一帧原位替换；中途切走页面会自动丢弃待建任务：

```cpp
auto metrics_placeholder =
    ui.make<widget::Skeleton>(widget::SkeletonVariant::rectangle)
        .width(scene::fill)
        .height(140.0F)
        .build();

(void)ctx.defer_section(
    metrics_placeholder,
    [](app::PageContext& section_ctx) -> std::shared_ptr<scene::NanNode2D> {
        const auto& section_ui = section_ctx.ui();
        return section_ui.make<widget::Card>()
            .width(scene::fill)
            .height(140.0F)
            .child(section_ui.make<widget::Label>("延迟挂载完成的指标面板"))
            .build();
    },
    "metrics-panel"
);
```

排查切页慢时，可以设置环境变量 `NANDINA_PAGE_TIMING=1` 零改代码输出日志，或在 `on_setup()` 里挂回调：

```cpp
router.set_page_timing_sink([](const app::PageTimingEvent& event) {
    log::info("{}", app::format_page_timing(event));
});
```

---

## 完整可运行示例

包含模块化子路由、自动分组侧边栏、`WorkspaceStore`、`ProjectDetailPage` 带参跳转、`defer_section` 与耗时回调的完整工程：

- 源码：[`guides/05_app_architecture/main.cpp`](https://github.com/CvRain/NandinaExample/tree/main/guides/05_app_architecture)（更完整的多文件账号中心另见 [`getting_started/07_page_and_navigation/`](https://github.com/CvRain/NandinaExample/tree/main/getting_started/07_page_and_navigation)）
- 本地编译运行：

```bash
meson compile -C buildDir guide_05_app_architecture
./buildDir/guides/05_app_architecture/guide_05_app_architecture
```

---

## 什么时候不要这样做

- **在按钮回调中按引用捕获 `PageContext&`**：`PageContext` 只在 `build()` 期间有效；跳转前务必先拷贝值语义的 `auto nav = ctx.navigation()`。
- **把所有页面的局部输入框状态都塞进全局 `NanStore`**：这会破坏页面隔离并残留脏草稿；仅跨页共享的数据才进 `NanStore`。
- **拿 `RouteOptions::address` 当作路由匹配键**：`address` 仅用于显示与日志，页面唯一身份永远是编译期类型键 `PageKey`。
- **给 `defer_section` 传入高度为 `0` 的占位节点**：延迟替换时会引起整页滚动条剧烈跳动，尽量给占位符设定接近目标区块的固定高度。

## 常见问题

- **Q：为什么调用 `shell.navigation().navigate_to(key)` 时返回 `NavigationError::requires_params`？**
  A：不可默认构造的 `Page<ParamsT>` 无法无参进入（路由表在注册时自动把它标记为必填参数页，`nav_sections()` 也会自动过滤掉它；同时显式设 `.show_in_nav = false` 可以更清晰表达意图），代码里用 `nav.navigate<DetailPage>(params)` 传参跳转即可。
- **Q：点击按钮跳到下一页后，旧页面的 `Effect` 和异步任务什么时候停止？**
  A：路由换页时会先失效旧页面的 `ReactiveScope` 和 `AsyncScope`，再交由 `RouterOutlet` 原子替换根节点，不会把过期回调送进已销毁页面。
- **Q：为什么不能在应用运行中途往 `NanRouter` 动态追加路由？**
  A：路由表在 `use_routes()` 时一次性校验并冻结以保证无重复/无坏路由；如需按权限隐藏菜单，在 `set_shell` 渲染侧栏时用 `Signal` / `ui.when(...)` 控制可见性即可。

## 延伸阅读

- 综合案例：[案例 1 · 用户登录与注册页](case_auth_flow.md)
- 相关专题：[06 · 异步任务、后台线程与加载反馈](06_async_and_loading_states.md)、[11 · 性能诊断与常见排错清单](11_troubleshooting_and_performance.md)
- 原理参考：[路由、页面与状态共享](../references/routing_and_pages.md)、[窗口与应用生命周期](../references/application_and_window.md)
