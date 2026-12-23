# NandinaUI 入门指南

这组文档通过一个逐步完善的小型桌面应用，介绍 NandinaUI 最常用的开发路径。每一章只增加一个核心概念，并延续上一章的代码，使读者能够在较短时间内建立从最小窗口到多页面、带主题与资源的完整应用认识。

## 学习路线

1. [认识 NandinaUI](1_overview.md)：项目定位、支持平台、环境与工程接入。
2. [创建第一个窗口](2_first_window.md)：Meson 工程配置、`app::RunConfig`、`app::run` 与第一个控件。
3. [添加一个按钮](3_button_interaction.md)：语义控件、交互回调、设计系统外观与手势边界。
4. [更完整的窗口](4_more_complete_window.md)：`app::run` / `run_page` / `NanApplication::run`、继承 `NanWindow`、`on_setup()` 与第一个 `app::Page`。
5. [使用布局系统组织界面](5_layout_system.md)：控件树、尺寸约束、常用排列容器以及 `AnchorCanvas` 简介。
6. [用信号驱动界面更新](6_signal_system.md)：`Signal`、`Computed`、`Effect`、属性绑定与页面级响应式作用域。
7. [页面、路由与常驻框架](7_page_and_navigation.md)：`Routes` / `RouteOptions` / `NanRouter`、强类型页面参数、`set_shell` 侧边栏与 `NanStore`。
8. [主题、字体与资源入门](8_theme_and_resources.md)：内置主题族与亮暗外观、加载本地图片与自定义字体，以及资源打包概述。

## 完成后你将理解

- NandinaUI 应用从启动到绘制界面的完整链路与窗口生命周期。
- 如何使用声明式构建器组合控件、编排自适应布局。
- 如何通过响应式状态让数据变化自动反映到界面。
- 如何组织多页面应用、常驻导航框架与跨页面共享状态。
- 如何切换主题外观并引入本地图片、自定义字体等应用资源。

这套入门指南只聚焦最常用、推荐的默认路径；自定义主题配方、`nanres` 打包工作流、数据视图、浮层体系、自定义组件与异步任务等进阶内容将在 [主题指南](../guide/README.md) 与 [组件手册](../components/README.md) 中展开。
