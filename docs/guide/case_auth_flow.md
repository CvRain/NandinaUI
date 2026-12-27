# 案例：用户登录与注册页

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与结构提要；示例程序与正文由维护者补充后协作完善。

<!-- TODO: 一句话介绍成品效果：一个居中卡片式认证入口，支持登录/注册双标签切换、实时表单校验、异步提交防连点、错误横幅提示，以及登录成功后写入会话 Store 并跳转工作区首页。建议读完 01 表单、05 路由与 06 异步专题后动手。 -->

<!-- TODO: 可选成品截图（支持 <picture> 亮/暗切换）。 -->

## 目标与能力清单

| 维度 | 使用的 NandinaUI 能力 |
| --- | --- |
| 布局与容器 | `Center`、[`Card`](../components/card.md)（`.max_width(...)`）、`Column`、`Row`、`Padding`、[`Tabs`](../components/tabs.md) |
| 表单与输入 | [`TextField`](../components/text_field.md)（邮箱、密码掩码、`invalid` 校验态）、[`Checkbox`](../components/checkbox.md)（记住登录 / 同意协议）、[`Button`](../components/button.md) |
| 状态与数据 | `Signal`、`Computed`、`app::NanStore`（保存当前登录用户会话） |
| 异步与反馈 | `PageContext::async_scope()`（`AsyncScope::run` + `CancellationToken`）、[`Spinner`](../components/spinner.md)、[`Alert`](../components/alert.md) |
| 页面与导航 | `app::Routes`、`app::route<PageT>()`、`app::Navigation::navigate<DashboardPage>()` |

## 界面结构与状态设计

```text
Center
└── Card (max_width = 420)
    └── Column (spacing = 16)
        ├── Label (品牌标题 / 副标题)
        ├── Tabs ("登录" | "注册")
        ├── Alert (仅在 server_error 非空时显示)
        ├── Column (表单字段区：邮箱 / 密码 / [注册态] 确认密码)
        │   ├── TextField (email + 校验提示 Label)
        │   ├── TextField (password, password 模式)
        │   └── [注册态] TextField (confirm_password)
        ├── Checkbox ("记住我" / "同意服务条款")
        └── Button (提交按钮：提交中禁用并内嵌 Spinner)
```

- **核心状态流**：
  - 原始输入：`mode`（登录/注册）、`email`、`password`、`confirm_password`、`agreed`、`submitting`、`server_error`
  - 派生状态（`Computed`）：`email_valid`、`password_valid`、`can_submit`（受 `submitting` 互斥门控）
  - 提交流程：点击提交或回车 → 置 `submitting = true` 并清空 `server_error` → `AsyncScope::run` 模拟后台鉴权 → 成功写入 `AuthStore` 并调用 `navigation.navigate<HomePage>()`，失败写回 `server_error`

## 核心实现拆解

### 1. 表单状态、派生校验与会话 `NanStore`

- 定义轻量 `AuthStore : public app::NanStore` 保存登录态与当前账号，通过 `NanApplication::use_store<AuthStore>()` 安装
- 在 `AuthPage::build(PageContext& ctx)` 中使用 `ui.signal` 与 `ui.computed` 建立邮箱格式、密码强度、二次确认密码一致性的实时派生校验
- 切回/切换 `Tabs` 时清空过期的 `server_error` 与 `confirm_password`，保留已输入的 `email` 提升体验

<!-- TODO: 补充 AuthStore 定义与 AuthPage 中 Signal / Computed 校验代码切片。 -->

### 2. 卡片布局、校验反馈与键盘提交联动

- 使用 `ui.center()` + `Card` + `.max_width(420)` 保证窗口拉伸时表单保持舒适阅读宽度
- 将 `TextField` 的 `invalid` 视觉态与下方错误提示 `Label` 绑定到对应派生信号（建议引入 `touched` 标志，避免刚打开页面就满屏标红）
- 支持在密码输入框按回车直接触发提交；提交失败后保留输入并引导用户修正

<!-- TODO: 补充表单控件组装、TextField 绑定与回车提交代码切片。 -->

### 3. `AsyncScope` 异步鉴权、加载反馈与路由跳转

- 通过 `ctx.async_scope().run(work, completion)` 在后台线程模拟网络校验，在 `work` 中检查 `CancellationToken::stop_requested()`
- 在 `completion` 回调中：
  - **按值捕获 `auto nav = ctx.navigation()`**（绝不捕获 `PageContext&`）
  - 解除 `submitting` 锁；成功时更新 `AuthStore` 并 `nav.navigate<HomePage>()`，失败时写入 `server_error` 展示 [`Alert`](../components/alert.md)
- 利用 `AsyncScope` 的代际取消语义：即使页面提前退出或重复触发，旧请求结果也不会回调到已销毁页面

<!-- TODO: 补充 AsyncScope::run 提交与完成回调代码切片。 -->

## 实战踩坑与优化要点

- **禁止在按钮或异步回调里捕获 `PageContext&`**：`PageContext` 仅在 `Page::build()` 期间有效；页面跳转应提前拷贝值语义的 `Navigation`，状态应归属 `ReactiveScope` 或 `NanStore`。
- **防止重复提交与过期结果回写**：除了把提交按钮 `disabled` 绑定到 `submitting`，更应依赖 `AsyncScope::run` 的代际替换机制防止快速连续触发导致的竞态。
- **区分“未输入”与“校验失败”**：直接把 `!email_valid` 绑给 `TextField::set_invalid()` 会导致初始空表单立刻标红；配合 `submitted || email_touched` 门控后再展示错误态。
- **切换页面时的焦点与密码清理**：登录跳转后由路由自动销毁 `AuthPage` 的 `ReactiveScope`，敏感明文密码不放入全局 `NanStore`。

## 完整可运行工程

- 计划同步至 `NandinaExample/auth_flow`（完整包含 `AuthPage`、`HomePage`、`AuthStore` 与 Meson 构建脚本）。
- 关联指南：[01 · 构建响应式表单与实时校验](01_forms_and_validation.md)、[05 · 组织多页面应用与状态分层](05_app_architecture_and_routing.md)、[06 · 异步任务、后台线程与加载反馈](06_async_and_loading_states.md)
- 关联组件：[`Card`](../components/card.md)、[`Tabs`](../components/tabs.md)、[`TextField`](../components/text_field.md)、[`Checkbox`](../components/checkbox.md)、[`Button`](../components/button.md)、[`Spinner`](../components/spinner.md)、[`Alert`](../components/alert.md)
- 原理参考：[响应式状态](../references/reactive_state.md)、[路由与页面组织](../references/routing_and_pages.md)
