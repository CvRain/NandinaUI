# 开发参考

本目录记录 NandinaUI 的开发约束和架构共识，主要读者是框架维护者及组件贡献者。应用开发者通常只需要阅读 `getting_started/` 与 `components/`。

## 当前文档

- [开发路线](development_roadmap.md)：**P1–P4 的排序与退出条件；P1/P2 已交付，P3 主体已交付（仅剩平台 IME 验收），当前推进 P4（P4.6 排版默认收口已完成 2026-11-12，剩余见路线图）**。已验收基线、推进原则、各阶段交付与验收、近期切入顺序、非目标与风险。
- [项目进度与下一步](project_status.md)：**统一实施排期与历史状态**。批次 1–3 的已完成范围、D1–D8 与依赖工程状态、剩余边界；下一阶段见[开发路线](development_roadmap.md)。

### 架构与约定

- [项目演进与当前形态](project_evolution.md)：四段形态的来龙去脉、迁移到正式仓库的过程，以及阅读旧文档时的注意事项。
- [模块依赖规则](module_dependency.md)：五层十一模块的分层、单向依赖约束，以及源码中仍然存在的偏离与收口方向。
- [文本布局协议](text_pipeline.md)：canonical text 类型、旧 widget 头的兼容入口、默认后端及迁移边界。
- [轻量字体请求](font_request.md)：主题描述值、text 兼容别名、字段语义与字体引擎依赖边界。
- [合成字重/斜体回退](font_synthesis.md)：**P4.7 已实施（2026-11-10）**：单 face 字体族按 500/600/700+ 分级合成加粗、italic/oblique 合成约 12° 倾斜，FreeType 栅格与 HarfBuzz advance 同步；不改默认字体资产，`NANDINA_PROBE_WIDTH/HEIGHT` 高视口人工采集，页面 golden 保持 0 差异。
- [构建系统与 Modules 范围](build_system_scope.md)：为什么当前主线使用 Meson/include，以及 Modules 和 CMake package 的暂缓条件。
- [D5：资源构建、部署与运行时定位](resource_build_and_deployment.md)：**P2 已交付（P2.1a–P2.4c）**。解耦/作用域/身份、管理器八入口、弱域令牌、后端发布与流生命周期，以及声明式构建、安装定位和故障注入；正式实施契约见 §8，过程见 [story 013](../../stories/013-resource-scope-before-identity.md)。
- [开发流程](development_loop.md)：每轮改动的六步循环、三套验证关卡、"测试必须证明会红"，以及审核会重点看什么。
- [编码与 API 规范](coding_conventions.md)：命名与命名空间、头文件与包含、API 形态、注释、格式化与测试门槛。
- [响应式内部模型](reactive_model.md)：依赖图结构、推入失效与拉取求值、effect 调度、作用域清理顺序与已知限制。
- [设计令牌与主题系统](design_tokens.md)：三层令牌模型、配方与解析优先级、外观切换，以及控件作者的样式规则。
- [排版尺度与单位](typography_scale.md)：**P4.6 Step 1 已实施（2026-11-10）**：逻辑 px 单位决定（无 pt、无物理像素字号）、Tailwind 兼容 13 档 `TextSize` + 主题可覆盖 `NanTypeScale`、6 档 `Leading` 行高 token、`Label::text_size()/leading()/line_height()` 与 `TextStyle` 行高乘数；**Step 2a 已实施（2026-11-10）**：语义 `TypographyRole` 7 角色；**Step 2b 已实施（2026-11-11）**：role 表纳入可覆盖 `NanTypeScale::roles`、Label 默认 body role（16 px/normal 1.5）、showcase Typography 展示页（字号/行高/role/body 默认），中文版双平台 golden 已批准；组件配方已改为消费语义 role 尺寸 token（styles.toml 可引用 `$tokens.typography.role.*`）；**Step 2b 收口已实施（2026-11-12）**：默认组件配方消费 role 的 leading/weight/slant（手工文本样式组件迁移到 `widget::internal::apply_type_metrics()`），双平台各 8 条页面 golden 重采并由维护者批准（label/typography 0 像素差异）；**Step 3 模型与运行时宿主入口已实施（2026-11-12）**：`NanTypeScale::text_scale` 用户文字缩放 + `max_text_px` cap（显式 px fixed），`ThemeManager::set_text_scaling()` 重建快照并发布 revision；OS 无障碍来源：Windows 已接（2026-11-13 子批，注册表 TextScaleFactor）、Linux/持久化待接入；真实多 face 资产按 2026-11-12 决策暂缓。
- [双平台验证：Windows + Linux 协作流程](dual_platform_verification.md)：**2026-11-10 双平台链路已打通，2026-11-12 经新 SSH 入口复验**：Linux（Arch、GNOME Wayland、RADV RX 6750 GRE）经 SSH 远程构建/测试，复验时全量 129 OK、页面 golden 0 差异（当前树为全量 140/140、每平台 14 条 approved，见[开发路线](development_roadmap.md)）；CPU 路径 golden 已进 CI（`visual-golden.yml` + `tools/visual_golden_ci.py`，headless `sdl2d`），2026-11-14 起为阻断门禁；远程会话环境、采集/审批流程、安全边界与后续平台验证入口计划。地址由维护者临时提供、只保存在本地会话，仓库不记录凭据。
- [页面加载响应性](page_load_responsiveness.md)：**P4.8b 渐进式分节挂载（2026-11-11）与 P4.8a 结构化路由/延迟节计时（2026-12-01）均已实施**：`PageContext::defer_section` + Router 每帧最多构建一节、原位置替换占位、换页丢弃/异常上报/无 dispatcher 同步 fallback，以及 `PageTimingEvent` / `set_page_timing_sink` / `NANDINA_PAGE_TIMING` 逐节 `build/mount` 采样；showcase Label 页首帧页面成本从约 0.2–0.4 s 降到约 85 ms（Windows probe 口径），完整页面 golden 保持 0 差异；P4.8c 构建期批量测量与长期异步整形按需评估。
- [D2：主题方案、作者入口与状态订阅](theme_authoring_and_state.md)：**首批窄投影已提交 `8920f3a`；第 3 步已提交 `995e6ae`；第 4 步观察/作者入口已提交 `4746173`；第 4a 步 CPU 合成器已提交 `fef829a`，软件、Linux Wayland/Vulkan(RADV) 与 Windows 11/D3D12 的离屏及默认 swapchain 读回均已实机复验**。规范身份、跨家族亮暗搭配、原子文件导入与只读投影；第 4b 步 `3e2542a`；第 4c 步命名颜色字面量已提交 `f383201`；第 4d 步 TOML 命名颜色字面量已提交 `5061b39`；Shell 多方案框架准备已提交 `f821f40`；**§21 注册对比度策略（默认 shadow、显式 enforce/strict、非空规则/有效方案例外）与视觉/动效窄广播及 `Button`/`Spinner` 动效生命周期已收口（`878c960` + 2026-12-01 补强）**；其他 GPU 驱动/X11/HDR 目标读回仍待覆盖。
- [溢出与裁剪契约](overflow_and_clip.md)：容器如何声明裁剪、render 如何执行，以及绘制与命中如何共享同一份语义。
- [节点表现层](node_presentation.md)：属性动画代价分级、已落地的 L2 `visual::Path`，以及形状家族与盒子模型规划；anchors 背景见 §2，规范见独立 reference。
- [同一节点的组合动画作者入口](animation_authoring.md)：组合规格、弱句柄的声明与触发、属性策略、生命周期和仲裁契约。
- [Anchors 布局设计](anchors.md)：作者模型、布局边界与百分比；scene 内核、作者入口、已知边界与故障注入见 §5。
- [锚点系统：历史草案](anchor_draft.md)：保留讨论脉络与旧建议；不是规范，冲突时以 [Anchors 布局设计](anchors.md) 为准。
- [配置与开发体验](authoring_configuration.md)：**作者侧规则**。回调的两类与 `guarded()` 的能力边界、handler 的 concept 化设计、组件的公开 API 表面、样式优先级。
- [SDK 表面：头文件分类与门禁](sdk_surface.md)：**已实施**。区分构建闭包与公共表面；213 个头文件（197 experimental + 16 internal）分类、包含方向与独立包含三类门禁已落地（Windows 的 `command`/反斜杠解析同样通过，2026-11-09）。3b③ 将八个 DataTable 作者/组件头提升为 experimental，仍暂留 `internal/` 路径；图片解码钩子与 raylib 后端已删除，公开签名检查仍需评审。
- [视觉回归：golden、容差与更新流程](visual_regression.md)：**Linux 14 条、Windows 14 条 approved 基线已交付（2026-11-13 B2b 新增 surface；平台隔离）**。两层预期、`tests/golden/backend/` 图与 manifest（`golden-manifest` 校验清单与审阅元数据）、比较器与审批工具手动运行；Linux debug 与 release 渲染逐像素一致；CPU 路径 golden 由 CI 阻断门禁自动采集比较（2026-11-14 起，见 §7）。
- [性能预算：采样协议与候选阈值](performance_budget.md)：**已实施（Linux release 基线 + 确定性门禁；Windows CPU/SDF 参考基线已归档）**。固定采样协议（预热 300/采样 1200/重复 5 次、p50/p95）、release 基线（8 配置）、确定性门禁（布局 0、稳态 miss 0、binds 上限）与候选计时阈值（`--enforce` 启用）；Windows 参考数据不跨平台比较、不参与计时门禁；CI 无 GPU，属发布/本地门禁。
- [渲染设备路径契约](render_device_path_contract.md)：**生产接入（填充/描边/圆/线段/弧）已完成并验收**。64 字节参数、4 KiB uniform 边界、三档缩放与纹理/字形交错、失败注入、嵌入产物、"不可变参数 state + 有界缓存"（§9）、审查修复（§10）、交互/性能协议（§11）、页面 golden（§12）、预算门禁（§13）、平台验收清单（§14）；阴影（mode 4）与涟漪圆角交集（mode 3）已实现并通过设备级测试；MSL 仍待实机验收；图片解码已迁到后端无关的 vendored stb。
- [Windows 人工验收清单](windows_acceptance.md)：**需要交互式桌面会话的 GUI/GPU 项与历史回报入口**。真实窗口回归、butter 主题软阴影与涟漪圆角裁剪目检；DXIL 设备级验收、Windows 14 条页面 golden（7 页 × SDF/CPU；2026-11-11 中文版重批后为 8 条，2026-11-13 增至 14 条）及 CPU/SDF 性能参考基线已交付，不是待采集项；含复验命令与回报方式。**§9 记录 2026-11-09 全量套件复验**：修复 5 项 Windows 工具链可移植性缺陷后全量 125 OK / 0 FAIL（2026-11-13 布局修复批最新记录 129/129），D3D12 离屏与默认 swapchain 合成读回通过；**§8 记录高 DPI 内容缩放（P4.5a 单屏 + P4.5b 混合 DPI 双屏均已验收，2026-11-09/10）**；**人工视觉验收（2026-11-10）已由维护者逐页审阅通过**（5 页 × 亮暗 + 6 状态，证据见 [windows_visual_2026-11-10](../images/windows_visual_2026-11-10/review.md)），期间修复 TextField 缺 hover 反馈，并记录默认字体单 face 导致 Font style 标本无差异（见 P4.7）。真实 IME、Linux Wayland 分数缩放与热插拔仍未验收。
- [第三方依赖策略](dependency_policy.md)：**批次 2 已完成，raylib 已退役**。10 个 wrap、字体 submodule、SDL3 三态来源、静态/共享选择、pin/dirty 与 SDK 消费门禁；GitHub 首次下载与逐平台应用打包仍需对应环境验收。
- [D6：作者 DSL、文本能力与内容测量](authoring_dsl_and_content_measurement.md)：**P4.1a 盒内对齐与文本作者/绑定子批已实施；P4.1b Surface、Card 内容边距与 Image cover 锚点代码已提交，2026-11-13 Showcase 视觉验收完成（surface 页 + 4 条新 golden）**。Text/Label 垂直对齐、paint-only 与 viewport 缩放回归；Label 能力表、共享属性归属、builder 子项简写、有限宽度自然长高，以及 border / Section 的阶段边界；过程见 [story 014](../../stories/014-the-dsl-that-kept-sending-authors-to-configure.md)。
- [待决设计草案](reference_draft.md)：**工作稿与历史设计记录**。D2 已汇总到[主题方案、作者入口与状态订阅](theme_authoring_and_state.md)；D3 的 `nav_group` / `group` 已复核并随 `095336b` 提交；D2 首批窄投影已提交 `8920f3a`，第 3 步 `995e6ae`，第 4 步 `4746173`，第 4a 步 `fef829a`，第 4b 步 `3e2542a`，第 4c 步命名颜色字面量 `f383201`，第 4d 步 TOML 命名颜色字面量 `5061b39`，Shell 多方案框架准备 `f821f40`；**D4 已归档**（历史 P3 默认后端换成 SDL3）；**D7** 混合、生产 SDF 与共享图片解码已交付，剩余边界见[项目状态](project_status.md)；**D8 P3.1a/b/c 已实施**：事件快照、键身份/生命周期与跨类型保序。D1 已定案为[统一输入、焦点与文本编辑](focus_and_input.md)。
- [布局收敛与文本测量](layout_convergence_and_text_measurement.md)：**已实施**。布局永不收敛的实测证据与四条根因（`Text` 写入原始尺寸、`ScrollView` 两个阶段跨轴契约不一致、`stretch` 越过子项显式尺寸、亚像素浮点噪声）、收敛契约、故障注入矩阵、未覆盖缺口与开放项（含整形成本与一次被实测否决的缓存方案）。
- [文本整形与页面打开成本](text_shaping_cost.md)：**已实施**。页面打开时间（Label 858 ms 构建 / 5000 汉字 6.4 s）的两个 O(n²)（caret 停靠点去重、逐簇推进重新分段）、空闲 CPU（`Expanded` 子项尺寸抖动导致每帧全量布局，72% → 9% 单核）与常驻内存构成（4 条字体管线 × 1024² 图集 ≈ 40 MB）、整形成本曲线、一次被实测否决的整形缓存，构建期 1.4 万次重复测量与按输入键控的文本记忆化（构建 378 → 159 ms）、按词换行（断行机会），以及剩余目标。
- [平台与后端契约（D4）](platform_backend_contract.md)：**后端替换已收尾，保留分平台能力与验收边界**（视觉质量剩余项见 [D7](reference_draft.md#d7-渲染质量与后端视觉一致性)）。目标平台与分层、`NanWindow` 所有权、capability 查询、shader 构建链契约及 D4 历史 P0–P4 阶段交付与验收；Windows 实验性、macOS 不支持，文本服务与规范键值仍独立推进。
- [跨平台后端探测：SDL3 GPU 与 Web 现状](cross_platform_backend_probe.md)：**按阶段保留的探测证据**。Vulkan GPU Renderer 与两条 Web 路径各自证明了什么、未验证清单、shader 构建链门槛，以及为什么不能用修复前的页面性能做后端结论。**D4 历史 P3 已落地**：`IPlatformWindow` seam + SDL3 宿主/SDL 渲染设备，SDL3 现为默认且唯一内置后端；探测源码已入库（[probe/cross_platform/](../../probe/cross_platform/README.md)），工具链固定点由 `tools/verify_toolchain.sh` 核对，`spirv-val` 已接进构建图；历史探测让真实 showcase 页面经 `NanSceneTree::draw()` 在 SDL 2D + CPU 几何设备上渲染（稳态 0 次布局，draw 1.85 ms/帧）。

### 应用层

- [Page / Router 合约](page_and_router.md)：三条入口路径的分工、单动作 `navigate` 路由，以及页面、参数与 Store 的状态职责边界。

### 组件与浮层

- [组件公共契约](component_contract.md)：新组件在进入推荐 API 前必须满足的状态、事件、绑定、主题、输入和无障碍要求。
- [统一输入、焦点与文本编辑](focus_and_input.md)：**第一阶段已实施（P3.2a/b），第二阶段协议与 SDL 合成事件路径已实施（P3.3a），预编辑/密码用途显示已实施（P3.3b1）**。事件映射、paint-only、无历史默认显示、窗口活动、roving 提示、弹窗恢复、注入式文本会话协议与视觉文本映射记录在案；caret 输入区域与 SDL input_area 已实施（P3.3b2a）；P3.3b2b 已接通 SDL 用途/多行属性与 preedit 声明，并记录部分 Linux 实机验收；X11 inline preedit/独立 Xorg、Windows 与候选窗位置验收仍待完成。取舍过程见 [story 012](../../stories/012-from-focus-rings-to-input-sessions.md)。
- [数据组件：选择模型与虚拟化依据](data_components_and_virtualization.md)：**P4.2a 已提交；P4.2b 静态 Table 已收口、2026-11-13 视觉验收完成**：SelectionModel 身份/模式/范围/retain 规则，ListView 窗口物化契约（原 VirtualListView，批 6 已退役），以及 Table 共享列轨道、自然行高、语义结构；**2026-11-15 §9 升级为数据视图契约 v3.1 定稿；1A/1B/2A/2B/3a/3b①/3b② 已提交；3b③ DataTable 公共导出（8 头 experimental、公共 hash、下游消费）已完成并提交（2026-11-18）；批 4 `for_each()` 改 `ForEach` 直接实现已完成并提交（2026-11-19，`03783cf`）；批 5 新虚拟化 `ListView` + notebook 迁移 + 旧 `ListView` 退役已完成并提交（2026-11-19，`e96542f`）；批 6 `VirtualListView` 退役 + TreeView v1 已完成（2026-11-19，实现 + 验证）**。
- [折叠内容组件](disclosure_components.md)：**P4.2c Collapsible 已随 `095336b` 提交**；保留内容的展开/收起、统一激活、焦点恢复、Signal 与页面作用域；**批 7 Accordion v1 已实现（组合 Collapsible、single/multiple、Up/Down/Home/End 漫游）**。
- [组件开发路线图](component_roadmap.md)：当前组件盘点、基础设施依赖和推荐开发顺序。
- [浮层架构](overlay_architecture.md)：OverlayHost、portal 生命周期、分层规则与后续基础设施边界。
- [菜单族条目模型](menu_model.md)：阶段 4 菜单组件共享的 MenuItem、聚焦/激活规则与勾选语义。
- [Tooltip 迁移契约](tooltip_migration.md)：Tooltip 接入统一浮层设施时的 API 兼容和验收条件。
- [Dialog 迁移契约](dialog_migration.md)：Dialog 模态内容接入统一浮层设施时的槽位、层级、生命周期和验收条件，以及批 8 `Sheet`（四边贴靠模态抽屉 v1）的契约与验证记录。

### 平台

- [Linux 窗口后端与缩放](linux_window_scaling.md)：Wayland/X11 选择与多显示器 DPI 验证。
- [高 DPI 与多显示器](high_dpi_and_multi_display.md)：**P4.5a 内容缩放基础已实施（2026-11-09）**：逻辑单位契约、平台 seam 归一化、窗口按内容缩放创建、渲染 scale、文本物理密度栅格、IME 输入区换算与固定 1× 模式；本机 175% 真实验收（1200×800 逻辑 → 2100×1400 物理）。**P4.5b 混合 DPI 多显示器已验收（2026-11-10）**：2880×1800@175% + 2560×1440@125% 双屏双向跳转、真实标题栏拖动跨屏、125% resize 后回 175% 均保持逻辑尺寸并更新 framebuffer/render scale，两缩放下物理坐标命中正确；真实 IME 候选窗、Linux Wayland 分数缩放、热插拔与系统缩放在线变化仍未验收。

## 编写原则

开发参考应记录可复用的决策，而不是某次实现过程。内容需要回答以下问题：

- 为什么选择当前设计，替代方案有什么代价；
- 哪些规则属于公共兼容承诺，哪些仍是实验性约定；
- 新组件如何复用已有 primitive，而不是重复实现输入、主题或布局；
- 设计变化会影响哪些组件、测试和公开文档；
- 何种条件满足后，功能才可以从 experimental 进入 recommended。

如果一次变更只修复局部实现且不产生长期约束，应写在提交和测试中，不必创建参考文档。若变更建立了跨组件规则，应同步更新本目录中对应文档。

## 文档状态

参考文档使用以下术语：

- **recommended**：推荐给应用开发者，避免破坏性调整；
- **experimental**：方向基本成立，但允许在 alpha 阶段调整接口；
- **internal**：实现细节，不构成兼容承诺；
- **planned**：已经进入路线图，但尚无可用实现。

Getting Started 只应依赖 recommended API。组件文档可以介绍 experimental API，但必须明确标注状态。
