# 案例：用户登录与注册页

一个居中卡片式认证入口，串联了登录/注册双标签切换、实时表单校验、异步提交防连点、错误横幅提示，以及登录成功后写入会话 `NanStore` 并跳转工作区首页。建议读完 [01 · 表单](01_forms_and_validation.md)、[05 · 路由](05_app_architecture_and_routing.md) 与 [06 · 异步](06_async_and_loading_states.md) 后动手。

## 目标与能力清单

| 维度 | 使用的 NandinaUI 能力 |
| --- | --- |
| 布局与容器 | `Center`、[`Card`](../components/card.md)（`.max_width(420)`）、`Column`、`Row`、[`Tabs`](../components/tabs.md) |
| 表单与输入 | [`TextField`](../components/text_field.md)（邮箱、密码掩码、`invalid` 校验态）、[`Checkbox`](../components/checkbox.md)、[`Button`](../components/button.md) |
| 状态与数据 | `Signal`、`Computed`、`app::NanStore`（保存登录会话） |
| 异步与反馈 | `PageContext::async_scope()`（`AsyncScope::run` + `CancellationToken`）、[`Spinner`](../components/spinner.md)、[`Alert`](../components/alert.md) |
| 页面与导航 | `app::Routes`、`Navigation::navigate<DashboardPage>()` |

## 界面结构与状态设计

```text
Center
└── Card (max_width = 420)
    └── Column (gap = 12)
        ├── Label (品牌标题 / 提示)
        ├── Tabs ("登录" | "注册")
        ├── Alert (仅在 server_error 非空时显示)
        ├── Column (邮箱 / 密码 / [注册态] 确认密码)
        ├── Checkbox ("保持登录状态并同意服务条款")
        └── Row ([提交中] Spinner + Button 提交)
```

## 核心实现拆解

### 1. 会话 `AuthStore` 与派生校验

只把非敏感的会话摘要放进 `AuthStore`，明文密码留在 `AuthPage` 局部作用域随切页销毁：

```cpp
class AuthStore final : public app::NanStore {
public:
    explicit AuthStore(reactive::Graph& graph)
        : logged_in(graph, false), email(graph, ""), display_name(graph, "") {}

    void set_session(std::string user_email, std::string name) {
        email.set(std::move(user_email));
        display_name.set(std::move(name));
        logged_in.set(true);
    }

    reactive::Signal<bool> logged_in;
    reactive::Signal<std::string> email;
    reactive::Signal<std::string> display_name;
};
```

切换 `Tabs` 时在 `reactive::batch(...)` 内原子重置错误提示与确认密码，保留已输入的邮箱：

```cpp
auto& graph = ctx.graph(); // 提前绑定应用级 Graph，切勿在持久回调中按引用捕获栈上的 ui

auto tabs = ui.make<widget::Tabs>(std::vector<std::string>{"登录", "注册"})
    .width(scene::fill)
    .configure([&graph, &mode, &server_error, &confirm_pwd, &touched](widget::Tabs& t) {
        t.set_on_change([&graph, &mode, &server_error, &confirm_pwd, &touched](int next) {
            reactive::batch(graph, [&] {
                mode.set(next);
                server_error.set("");
                confirm_pwd.set("");
                touched.set(false);
            });
        });
    });
```

### 2. 密码框与回车提交

为密码框开启 `TextInputPurpose::password`，并在密码框回车与主按钮点击间复用同一 `submit` 闭包：

```cpp
auto pwd_field = ui.make<widget::TextField>(password, "请输入密码")
    .width(scene::fill)
    .configure([](widget::TextField& f) {
        f.set_input_purpose(scene::TextInputPurpose::password);
    })
    .build();

pwd_field->set_on_submit([submit](std::string_view /*value*/) { submit(); });
```

### 3. `AsyncScope` 异步鉴权与路由跳转

在 `Page::build` 内提前按值拷贝 `const auto nav = ctx.navigation()`；异步完成后在 UI 线程写入 `AuthStore` 并跳转：

```cpp
submitting.set(true);
async.run(
    [e, p, reg](app::CancellationToken token) -> std::string {
        for (int i = 0; i < 6; ++i) {
            if (token.stop_requested()) {
                return {};
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(60));
        }
        if (!reg && p != "12345678") {
            throw std::runtime_error("演示账号密码错误（提示：使用 12345678 登录）");
        }
        const auto at = e.find('@');
        return at == std::string::npos ? e : e.substr(0, at);
    },
    [&submitting, &server_error, &auth, nav, e](
        std::expected<std::string, std::exception_ptr> outcome
    ) {
        submitting.set(false);
        if (!outcome) {
            try {
                std::rethrow_exception(outcome.error());
            } catch (const std::exception& ex) {
                server_error.set(ex.what());
            }
            return;
        }
        auth.set_session(e, *outcome);
        (void)nav.navigate<DashboardPage>();
    }
);
```

## 实战踩坑与优化要点

- **绝不在按钮或异步回调里按引用捕获 `PageContext&`**：提前拷贝值语义 `const auto nav = ctx.navigation()`。
- **避免初始空表单满屏标红**：用 `touched` 门控校验文案与 `set_invalid(...)`，在首次提交或输入后再提示错误。
- **明文密码不进全局 `NanStore`**：登录成功切到 `DashboardPage` 后，`AuthPage` 的 `ReactiveScope` 会自动释放密码信号。

## 完整可运行工程

- 源码：[`guides/case_auth_flow/main.cpp`](https://github.com/CvRain/NandinaExample/tree/main/guides/case_auth_flow)
- 本地编译运行：

```bash
meson compile -C buildDir case_auth_flow
./buildDir/guides/case_auth_flow/case_auth_flow
```

- 关联指南：[01 · 构建响应式表单与实时校验](01_forms_and_validation.md)、[05 · 组织多页面应用与状态分层](05_app_architecture_and_routing.md)、[06 · 异步任务、后台线程与加载反馈](06_async_and_loading_states.md)
- 原理参考：[响应式状态](../references/reactive_state.md)、[路由、页面与状态共享](../references/routing_and_pages.md)
