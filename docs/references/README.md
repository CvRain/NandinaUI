# 参考手册（References）

这里存放**面向应用开发者的核心概念与机制参考手册**，对照 NandinaUI 1.0 公开头文件与实现逐项核对编写，系统讲清框架各个核心子系统的心智模型、行为契约、公开接口与工程边界。

> 如果你在寻找框架内部的架构设计、开发规范、测试门禁与演进记录，请查看 [工程文档](../engineering/README.md)。

## 定位与目录分工

- [入门指南](../getting_started/README.md)：从零开始跑通第一个桌面应用，一步步建立整体概念。
- [主题指南](../guide/README.md)：围绕常见开发场景的专题实践与综合案例。
- [组件文档](../components/README.md)：全部 46 个内置组件与布局容器的 API、配图与交互参考。
- **参考手册（本目录）**：面向应用开发者的核心概念与机制参考（共 8 篇，已全部完成）。
- [工程文档](../engineering/README.md)：框架维护者与人机协作使用的设计契约、路线图与验收记录。

---

## 核心参考手册（8 / 8 ✅）

| 手册 | 核心内容 | 推荐查阅时机 |
| --- | --- | --- |
| [构建与工程接入](build_and_integration.md) | 平台支持矩阵（Linux 正式 / Windows 实验性）、C++26 工具链、Meson subproject/wrap 接入、13 项构建选项与组合真值表、`public`/`experimental`/`internal` 头文件分级与排错 | 新建工程、裁剪依赖或配置跨平台构建时 |
| [窗口与应用生命周期](application_and_window.md) | 三级启动入口（`app::run` / `run<PageT>` / `NanWindow` 子类）、服务所有权模型、`NanApplicationConfig`/`WindowConfig`、每帧 12 阶段管线与延迟树变更、高 DPI 逻辑坐标、异步调度与按需低功耗重绘 | 理解应用启动/关闭链路、跨线程更新 UI 或自定义 `NanWindow` 时 |
| [布局与尺寸模型](layout_and_constraints.md) | `measure_layout` → `layout_to` 单次收敛协议、`NanLayoutConstraints`、`SizeSpec` 四种长度与 `min`/`max` 优先级、线性容器 `fill` vs `Expanded`、预排与虚拟化高度契约、矩形裁剪与 `AnchorCanvas` 锚点求解 | 遇到布局尺寸不符合预期、编写复合布局或自定义控件测量时 |
| [响应式状态模型](reactive_state.md) | 推失效 + 拉求值、`Graph`、`Signal`（`get`/`peek`）、`Computed`、`Effect`、`Event`、`Property`、`batch()`、`ReactiveScope` 销毁序、`BuildContext` 绑定与回调守卫、重入/异常恢复与防循环引用铁律 | 组织复杂状态依赖、排查重复更新或回调生命周期问题时 |
| [主题、设计系统与样式覆盖](theme_and_styling.md) | 四层设计系统架构、OKLCH 语义色与 CSS Color 4 148 命名色、排版尺度与 `set_text_scaling`、4 套内置主题族与目录选择、`ThemeInvalidation` 窄化通知、`ThemeContrastPolicy` 对比度门禁、四级样式覆盖与 `visual::*` 动效 | 定制品牌主题、接入 `styles.toml` 或调试对比度与减弱动效时 |
| [路由、页面与状态共享](routing_and_pages.md) | `app::Page<ParamsT>` 构建与替换生命周期、`Routes::add` 与 `nav_group`、`NanRouter`/`Navigation` 强类型导航、`set_shell` 与 `ShellContext`、`NanStore` 跨页存储、`defer_section` 渐进挂载与 `NANDINA_PAGE_TIMING` 诊断 | 搭建多页面应用壳层、拆分路由或优化重页面切换性能时 |
| [资源系统、字体与纹理缓存](resources_and_fonts.md) | `ResourceKey`/`ResourceId`/`res://` URI、`ResourceManager` 多挂载与作用域快照一致性、4 种后端、`nanres` CLI / `nanres keys` 与 `portable_stage`、`DefaultFontPolicy` 与字体注册、`TextWrap`/`TextOverflow`、两阶段异步 `TextureCache` | 接入图片/字体资源、配置 `nanres` 打包与跨机发布时 |
| [输入、焦点、IME 与无障碍语义](input_focus_and_accessibility.md) | 跨类型保序 `FrameInput`、捕获/冒泡分发与指针捕获、`InputModality` 与 `FocusHintRequirement`、`FocusScope` 焦点陷阱、`RovingFocus`、平台 IME 预编辑与 `TextInputPurpose`、全部 33 个 `semantics::Role` 与 `on_semantics_action` 契约 | 定制键盘交互、接入自定义控件焦点/IME 或核对无障碍语义时 |
