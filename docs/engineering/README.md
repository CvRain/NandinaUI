# 工程文档（Engineering）

本目录存放**面向框架维护者与 AI 协作**的工程契约、开发流程、路线图、架构设计与验收记录（由原 `docs/references/` 迁入）。

> 如果你是**应用开发者**，请阅读面向使用者的文档：[入门指南](../getting_started/README.md)、[组件文档](../components/README.md) 与 [参考手册](../references/README.md)。

## 推进路线与流程

- [开发路线](development_roadmap.md)：**迈向 1.0 版本的当前主线排期**（阶段 0–4 与 1.0 API 冻结前三批收口）以及历史 P1–P4 记录。
- [工程待办清单](todo.md)：**当前活跃待办队列**（1.0 前开发者体验收口、发布前必办、1.1.0 特性规划与内部可读性整理）。
- [开发流程](development_loop.md)：仓库与文档分工、六步开发循环、验证关卡、红先测试与审核重点。
- [项目进度与下一步](project_status.md)：阶段状态汇总、历史批次边界与验收清单。
- [项目演进与当前形态](project_evolution.md)：项目历代形态与早期技术取舍背景。
- [编码与 API 规范](coding_conventions.md)：命名、头文件、API 形态、格式化与测试门槛。
- [SDK 表面与导出策略](sdk_surface.md)：公开/实验性/内部头文件分级、导出边界与破坏性变更记录。

## 架构、构建与依赖

- [模块依赖规则](module_dependency.md)：11 个模块的单向 DAG 依赖约束与第三方头文件隔离规则。
- [构建系统与 Modules 范围](build_system_scope.md)：Meson 主线说明以及暂缓 C++ Modules / CMake package 的条件。
- [第三方依赖策略](dependency_policy.md)：wrap 固定版本、vendored/system 来源切换与 `deps.json` 报告。
- [资源构建、部署与运行时定位](resource_build_and_deployment.md)：资源工具链拆分、作用域查询、身份/lock 与常量头契约。
- [平台与后端契约](platform_backend_contract.md)：`IPlatformWindow`、SDL3 宿主与图片解码/上传能力查询。
- [渲染设备路径契约](render_device_path_contract.md)：生产 SDF 参数提交策略、状态缓存与降级边界。

## 布局、文本与渲染质量

- [Anchors 布局设计](anchors.md)：`AnchorCanvas`、父/兄弟锚线约束、依赖排序与排列容器组合规则。
- [布局收敛与文本测量](layout_convergence_and_text_measurement.md)：约束传递、`max_width`/`max_height` 优先级与一趟收敛契约。
- [溢出与裁剪](overflow_and_clip.md)：滚动容器、文本截断与圆角裁剪边界。
- [文本布局协议](text_pipeline.md)：文本布局协议类型、默认后端与迁移边界。
- [轻量字体请求](font_request.md)：主题层字体描述与文本层依赖解耦。
- [合成字重/斜体回退](font_synthesis.md)：单 face 字体族的分级合成加粗与倾斜策略。
- [排版尺度与单位](typography_scale.md)：逻辑像素、`TextSize`/`Leading`/`TypographyRole` 与 OS 文本缩放桥接。
- [文本整形成本与缩放优化](text_shaping_cost.md)：整形缓存、输入合并、切页与窗口实时缩放性能优化。
- [页面加载响应性](page_load_responsiveness.md)：`defer_section` 渐进挂载与 `NanRouter` 结构化耗时诊断。

## 状态、主题、动效与路由

- [响应式内部模型](reactive_model.md)：`Signal`/`Computed`/`Effect` 依赖图、批量调度与清理顺序。
- [设计令牌与主题系统](design_tokens.md)：三层令牌、语义角色、组件配方与对比度基线。
- [主题方案、作者入口与状态订阅](theme_authoring_and_state.md)：多方案目录、作者颜色入口、对比度策略门槛与窄广播。
- [节点表现层](node_presentation.md)：L2 表现层属性（opacity/translate/scale 等）与布局解耦。
- [动画作者入口](animation_authoring.md)：值级 motion 与节点级动画调度入口及边界。
- [页面与路由契约](page_and_router.md)：`app::Page` 生命周期、导航分组与状态归属。
- [作者 DSL、文本能力与内容测量](authoring_dsl_and_content_measurement.md)：构建器 DSL 简写、Label 绑定与样式覆盖/重置契约。
- [作者配置接口](authoring_configuration.md)：回调、属性配置与 DSL 设计取舍。

## 组件、输入与浮层

- [组件公共契约](component_contract.md)：组件状态、事件、主题、输入与无障碍的统一门槛。
- [新增一个组件](adding_a_component.md)：在仓库内新增组件时的标准文件与门禁清单。
- [组件开发路线图](component_roadmap.md)：组件分层盘点、依赖关系与实现顺序。
- [统一输入、焦点与文本编辑](focus_and_input.md)：输入模态、焦点环策略、键身份、文本输入会话与 IME。
- [浮层架构](overlay_architecture.md)：`OverlayHost`、portal 生命周期、锚定定位与焦点作用域。
- [菜单族条目模型](menu_model.md)：`MenuItem` 模型、漫游焦点与勾选/激活语义。
- [浮层长列表滚动契约](popup_list_scrolling.md)：Select/菜单族/Combobox/CommandPalette 的共享滚动模型、高度/flip、裁剪/命中与 Select 无选中态契约（已实现，待审）。
- [Dialog 与 Sheet 契约](dialog_migration.md)：模态对话框与边缘抽屉的槽位、关闭与焦点恢复规则。
- [折叠内容组件](disclosure_components.md)：`Collapsible` 与 `Accordion` 的展开状态与键盘漫游契约。
- [数据组件与虚拟化](data_components_and_virtualization.md)：`SelectionModel`、`DataTable`、`ListView`、`TreeView` 与 `Table` 契约。

## 平台、性能与视觉验证

- [视觉回归](visual_regression.md)：页面 golden 清单、CPU/SDF 双路径比较与审批流程。
- [性能预算](performance_budget.md)：release 性能采样协议、确定性门禁与阈值规则。
- [高 DPI 与多显示器](high_dpi_and_multi_display.md)：逻辑坐标契约、混合 DPI 跨屏缩放与待验边界。
- [Windows 人工验收清单](windows_acceptance.md)：需要交互式桌面会话的 Windows GUI/GPU 验证步骤与历史记录。

## 历史清理说明

早期的一次性讨论稿、已完成迁移记录与历史调试截图（如 `anchor_draft.md`、`reference_draft.md`、`tooltip_migration.md`、`cross_platform_backend_probe.md`、`pr15_review_followups.md`、`linux_window_scaling.md`、`dual_platform_verification.md` 及 `docs/images/` 下的日期调试目录）已于 2026-12-04 移出工作区以保持主仓轻量，历史记录仍完整保留在 git 提交历史中。
