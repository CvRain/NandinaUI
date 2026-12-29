# 开发路线

> **2026-12-04 更新**：P1–P4 核心能力已基本成型，当前推进主线正式切换为**迈向 1.0 版本的收口路线**（见下方「当前主线」）；具体执行项跟踪见 [工程待办清单](todo.md)。
> 历史阶段表与已完成基线保留在本文后半部分与 [项目进度与下一步](project_status.md) 中供回查；
> 组件之间的依赖顺序见 [组件开发路线图](component_roadmap.md)；性能与视觉门禁见 [性能预算](performance_budget.md) 与 [视觉回归](visual_regression.md)。
> 本文不承诺具体日期，也不把"计划"写成"已实现"。

## 当前主线：迈向 1.0 的推进路线（2026-12-04 更新）

当前策略是**先收敛并稳定 1.0 核心 API，再基于稳定的 API 重写 `showcase`、完善面向人类读者的文档，并在独立仓库填充示例与扩展**。

### 阶段 0：仓库瘦身与文档重组（已完成）

- 移除主仓 `examples/` 目录及 Meson `examples` 选项；独立示例应用与系统扩展分别由外部仓库 `NandinaExample` 与 `NandinaExtension` 承担，待 1.0 稳定后全面填充。
- 原 `docs/references/` 里的工程契约与 AI 协作设计文档整体迁入 `docs/engineering/`，剔除过期一次性草稿与历史调试截图；`docs/references/` 留空供维护者手工编写面向人类读者的清晰参考手册。
- 精简并重写 `README.md` 与 `docs/README.md`，用贴合应用开发者的语言描述项目现状与上手方式。

### 阶段 1：1.0 API 冻结前的三批收口（✅ 已完成 2026-12-08）

进入 1.0 冻结前只做高杠杆、涉及破坏性 API/行为边界的三批收口，避免 1.0 范围膨胀：

| 批次 | 目标与范围 | 退出条件 |
| --- | --- | --- |
| **批 1：安全、封装与历史包袱清理（✅ 已完成 2026-12-05，提交 `69db4d4`）** | (1) `TextField` 在 `TextInputPurpose::password` 下语义 `value` 改为字形掩码（含预编辑不泄露、purpose 切换即时刷新，`TextArea` 经 `EditableText` 同样生效）；(2) `OverlayPlacement`/`OverlayAlignment` 升格到公开头 `widget/overlay_placement.hpp`，`RowWindow`/`UniformRowWindow` 从 `DataTable`/`ListView`/`TreeView` 公开头隐藏到 `.cpp`；(3) 移除 `NanColorScheme` 14 个旧兼容别名（字段 + `ColorToken` + TOML 别名）、`ThemeManager::set_style()/style()` 与 `ScalarToken::typography_label_*` | 无公开头签名暴露 `internal::`；密码语义不再暴露明文；旧别名清零；header-surface 221（201 experimental + 20 internal）；全套门禁与测试通过 |
| **批 2：高频表单/弹层实用性与配方补齐（✅ 已完成 2026-12-07：2A `3699f18`、2B `dda37b9`、2C `329d5d3`）** | (1) 补齐 `Select`（placeholder、hover/pressed 视觉态、选项悬停高亮、长列表滚动）；(2) 补齐菜单族（`DropdownMenu`/`ContextMenu`/`Combobox`/`CommandPalette`）长列表滚动与 `ContextMenu` 构建器补全；(3) 补齐 `Checkbox` `indeterminate` 三态与 `Chip` 禁用/交互态；(4) 修复配方字段不一致（`TextField` `read_only` 状态、`Checkbox` `check_color`、`Badge` `min_height`、`ProgressBar` 边框、`Divider` 双线测量等） | 对应组件补齐红先单测与文档更新；已有 Linux 页面 golden 无意外回归（有视觉预期变化时显式审阅重采） |
| **批 3：1.0 公开契约拍板与冻结（✅ 已完成：3A/3B-1/3C 提交 `ce69161`，3B-2 语义收口已提交本批）** | (1) D6 文本/锚点冻结：`TextWrap` + `TextOverflow` 正交拆分（删 `scale`）、`max_lines=0` 默认无限、`wrap+ellipsis` 含 `max_height` 夹取、`.anchors(...)` 改名 `.anchor_to(...)`；(2) 核心 `semantics::Role` 冻结与收口（3B-1 追加 11 个角色并接入菜单/导航/告警/开关/树根；3B-2 补齐 `Tabs` `tab_list`+子 `tab`、`ListView` `list_item` 行包装、`TreeView` `tree_item` 行包装与展开动作，33 个角色全接线）；(3) H1+ 字体解耦（`NanApplication::register_font_family`、公开 opaque `FontContext`、清零公开头实验字体符号）+ `header_surface.toml` 升格（**225 = 178 public + 22 experimental + 25 internal**）+ `check_headers.py` `public ↛ experimental` 与符号泄露门禁 | 破坏性 API 边界定稿；`header_surface.toml` 升格并经 `check_headers.py` 与下游 SDK fixture 验证通过 |

### 阶段 2：重写 `showcase` 与重建视觉回归基线（✅ 已完成 2026-12-10）

- 基于冻结后的 1.0 API 全面重写 `showcase/`，确立为**框架官方组件视觉验收与回归基准应用**（现代前端文档 / 组件实验室风格，居中弹性 1040px 阅读列 + `LabShell` 侧栏与实时设计系统控制坞）。
- **S2-B 基础设施（`d78a4e5`）**：`showcase_lib` 静态库统一页面源码，`showcase/pages.toml` 与 C++ `page_registry` 单一注册表 + `golden_manifest_test.py` 逐项元数据校验。
- **S2-C 组件族页面（`fe91057`、`18e51fc`、`653f543`；另独立修复 `Breadcrumb`/`Pagination`/`Tabs`/`Select` 离树文本动态重建缺失管线/字体上下文缺陷 `7b77313`）**：落地 `actions` / `inputs` / `display` / `feedback` / `data_views` / `navigation` / `overlays` / `dialogs` / `layout` 共 9 个组件专题页。
- **S2-D 系统与基础页面（`f59783c`）**：落地 `overview` / `foundations` / `interaction` / `theme_motion` 最后 4 页并删除临时骨架，完整覆盖 **46/46** 公开组件。
- **S2-E 切换、清理与基线重批（2026-12-10，提交本批）**：默认入口切至 13 页 + `LabShell`，删除旧 9 页 / 旧 `Sidebar` / 8 个旧 showcase 测试（`DisplayPage` 纹理缓存复用与 `LabShell` 外部主题同步迁入 `showcase_registry_tests`），`NANDINA_PROBE_INTERACTION` 迁至 `overview ↔ actions`；清除旧 32 条历史 golden，人工审阅并批准 **26 条 Linux Light 基线**（13 页 × CPU/SDF，双采 `deterministic=True`、0 像素差异）；Windows 基线保持 0 条待阶段 4 真机重拍。

- **系统默认字体发现（Linux 2026-12-10；Windows 与 0 子模块收口 2026-12-20）**：Linux 由 `app/detail/desktop_font_preferences` + `text/detail/fontconfig_api`（运行时 `dlopen`）读取 GNOME/GTK、KDE 与纯 WM 偏好；Windows 由 `text/detail/windows_font_backend`（运行时 `LoadLibraryW("dwrite.dll")` + `SPI_GETNONCLIENTMETRICS`，零额外链接依赖）发现系统桌面 UI/等宽字体与 CJK/符号回退链（Windows 11 实机已验收：默认选中 `Microsoft YaHei UI` 2 faces + 2 fallbacks + `Cascadia Mono`，环境变量覆盖选中 `Segoe UI` 5 faces + `Consolas`，MSVC `/W4 /WX` 零警告，`system-fonts` 10/10 与 `header-surface` 229 头通过）；`font_family` 事务性提交 `apply_system_font_plan()`，并移除未被引用的 24 MB `subprojects/caskaydia-cove` Git 子模块（保留 250 KB 内嵌 `default-ui.ttf` 安全网与确定性 `legacy_builtin` 路径），既有 26 条 Linux golden 保持 0 差异。详见 [SDK 表面](sdk_surface.md) 与 [排版尺度](typography_scale.md) §9。

**2026-12-12 文本/输入修复与表格选择增强（PR #16 `91ccfd7`、PR #17 `0ac3ab7`）**：校正声明字体的资源键，允许 DAG 共享回退族并增加 `FontFamilyRegistry::revision()` 缓存失效，调整主题校验与字体注册提交顺序（`theme/detail/style_import.hpp` 归入 `internal`，头文件总计 228），补齐跨行预编辑下划线、`TextArea` 手动滚轮保持与 golden 探针 `NANDINA_PROBE_GOLDEN=1`；为 `DataTable` 补齐 `SelectionBehavior::rows`/`columns` 与 `selected_rows()`/`selected_columns()` 投影，并修复选择订阅者抛异常导致派生状态失步。阶段 4 的独立 Xorg、Windows 与候选窗实机验收仍单独跟踪。

- **路由注册体验收口（2026-12-12）**：`Routes` 移除对左值歧义的 `push_back()` 并新增可链式增量接口 `add<PageT>()` / `add(RouteEntry)` / `add(Routes)`，`NanWindow::use_router(Routes)` 更名为 `NanWindow::use_routes(Routes)`。
- **1.0 前开发者体验收口（2026-12-12）**：(1) 15 个非非空不变量组件统一补齐无参 `create()` / `ui.make<T>()` 默认空文本/空选项（保留 `Collapsible`/`AlertDialog` 无障碍非空不变量）；(2) `NanApplication{}` 与 `NanApplicationConfig` 默认策略切至 `DefaultFontPolicy::system`，确定性单测与 `page_probe` 显式隔离 `legacy_builtin`；(3) 移除公开无参 `NanWindow::use_router()`，窗口挂载面收敛为 `set_content()` / `use_routes(Routes)` / `set_shell()`；(4) 明确布局容器 `.add()` 与 `NanNode::add_child()` 分工并补齐布局一致性回归。
- **2026-12-12 至 2026-12-14 质量加固与兼容增量（PR #18–#39，基线 `0ca94b3`）**：
  - 组件实用性与无障碍增强：`Slider` 值格式化与可选滚轮调值（#18）、`ProgressBar` 不定长模式与 `Switch` 滑块过渡（#19）、`semantics::CollectionInfo` 集合元数据（#20）、`Alert` 描述/关闭配方与 `Tooltip` 四向定位折行（#21）、`Tabs` 单标签禁用与整格命中（#22）、`TextArea` 输入用途 / `Checkbox` 多行标签 / `Avatar` 多词首字（#24）、`Badge` 语义变体（#25）、单选组前缀导航 / 子菜单安全三角宽限 / `ListView` 禁用与悬停态（#32）、`AlertDialog` 描述行数/溢出与面板宽度覆盖（#34）；
  - 全模块边界修复：响应式重入与异常恢复（#23）、排列容器布局边界（#26）、文本测量与字形图集恢复（#27）、`styles.toml` 严格校验与原子应用（#28）、资源域校验与缓存复用（#31）、Foundation 数值与 UTF-8/JSON 边界（#33）、场景树离树/锚点/浮层生命周期（#36）、数据视图缩容/排序/滚动错位（#37）、浮层焦点恢复与延迟菜单重建（#39）；
  - 平台与视觉同步：Windows 11 双屏混合 DPI（100% ↔ 200%）与 DXIL/D3D12 优先后端实机复验修复（#30，Windows 全量 136/136）；Butter 亮暗配色对比度与 1px 边框微调（#29）及 Linux `theme_motion` CPU/SDF golden 重采批准（`0ca94b3`）；
  - 提前合入的非破坏性增量（头文件维持 228 = 178 public + 22 experimental + 28 internal）：`physics2d` 刚体动力学/空间查询/关节生命周期（#35）、动效 L2 跨节点编排/组内 `Spring`/`Keyframes` 与 `Popover` 过渡（#38）。

### 阶段 3：人类友好文档与外部生态完善

- [ListView](../components/list_view.md#交互行为键盘指针与焦点) 与 [TreeView](../components/tree_view.md#交互行为键盘指针与焦点) 已补充多选锚点、反向范围选择及事件触发规则。

- 由维护者手工编写（AI 协作润色）[docs/getting_started/](../getting_started/README.md) 后 3 章正文、[docs/references/](../references/README.md)、[docs/guide/](../guide/README.md) 与 [docs/components/](../components/coverage.md) 剩余 37 篇 `🟡` 提纲的正文。
- 在 `NandinaExample` 中基于 1.0 API 编写完整、可直接运行的桌面应用示例，并与主仓文档互相链接。
- 在 `NandinaExtension` 中沉淀系统信息、桌面环境集成等可选扩展能力，保持主仓轻量化。

### 阶段 4：1.0 平台验收与发布（当前处于 `1.0.0-rc.1` 稳定化阶段）

- 完成 Windows 真机复验残余项（2026-12-13 已通过双屏混合 DPI、D3D12/DXIL 与全量 136/136；2026-12-29 已完成新版 13 页 CPU+SDF 共 26 条 Windows golden 采集审批与 MSYS2/MSVC 双工具链复验；仍待系统文字缩放设置实时重排目检与桌面 `sdf-state-probe` 复跑）。
- 补齐 P3.3b2b 平台 IME 验收（独立 Xorg / Windows / 候选窗定位）与 P4.5 高 DPI 残余验收（Wayland 分数缩放、热插拔、在线缩放变更）。
- 升级版本号与发版元数据、编写 `CHANGELOG.md`（已切入 `1.0.0-rc.1`），待上述实机验收与阶段 3 文档收口后执行完整发布检查与多配置矩阵，正式发布 `1.0.0`。

### 明确留给 1.1+ 的增量能力（不阻塞 1.0）

- **窗口与交互扩展**：自定义标题栏（Client-Side Decorations / SDL3 hit-test + `TitleBar` 组件，归 `1.1.0`）；
- **图形绘制与物理特效**：扩展 `IRenderDevice` 多边形/折线能力、公开 `widget::Canvas`（含 `PaintContext` 与自定义命中测试）与基础图形原语；`physics2d` 刚体动力学/空间查询/关节已于 PR #35 提前合入 `main`，与 `NodePresentation` 表现层联动及 2D 小游戏场景留待后续；
- 动画 L2 其余扩展（跨节点编排、浮点 `Spring` 进组、`Keyframes` DSL 与 `Popover` 过渡已于 PR #38 提前合入 `main`；其余组件/浮层过渡按需扩展）；
- 数据视图 v2（变高行、滚动条、横向滚动、`DataTable` 拖拽列宽/冻结列/内联编辑、`TreeView` 懒加载/拖拽）；
- 扩展组件与文本增强（Chart/DatePicker/Calendar、多字重真实字体资源、golden CJK Regular 独立重拍批、圆角子树裁剪、异步文本整形）；
- 构建与分发扩展（C++ Modules、CMake package、后端拆库、发行版打包）。

---

## 1. 历史基线（2026-11-14 复核；2026-12-14 同步当前门禁：140 项测试、Linux 26 条 golden、228 头文件）

| 方向 | 结论 | 证据入口 |
| --- | --- | --- |
| 平台 | **Linux 正式支持**（Wayland/X11，主套件 140 项测试）；**Windows 实验性**（2026-12-13 双屏混合 DPI + D3D12/DXIL 复验，全量套件 136/136 通过、showcase 可运行、DXIL 设备级验收通过）；**macOS 不支持**（无硬件，不承诺） | README“在 Windows 上构建”、[Windows 验收清单](windows_acceptance.md) |
| 渲染 | SDL3 为默认后端；生产 SDF 已接入**填充/描边/圆/线段/圆环扇区**，Vulkan(SPIR-V) 与 Windows D3D12(DXIL) 均通过设备级像素验收，直线 AA 数值逐位一致；其余图元仍走 CPU 几何 | 路径契约 §10、§14 |
| 视觉回归 | **Linux 26 条**新版 13 页组件实验室页面 golden 已批准（13 页 × CPU/SDF，2026-12-10 S2-E 切换、2026-12-14 Butter `theme_motion` 重批）；**Windows 0 条**（旧 14 条已随 S2-E 清理，待阶段 4 真机重拍 13 页）；平台隔离；Linux 13 条 CPU 基线由 CI `visual-golden` 阻断门禁自动采集比较 | [视觉回归](visual_regression.md) |
| 性能 | Linux release Stage 2 v2 基线 8 配置（2026-12-12）+ 确定性门禁（布局 0、稳态 miss 0、binds 上限）+ 候选计时阈值（`--enforce` 启用）；Windows 历史参考基线（2026-10-22 旧页面）已归档，不参与跨平台比较或计时门禁 | [性能预算](performance_budget.md) |
| 依赖与分发 | 10 个 wrap + 0 Git 子模块 + SQLite/stb/250 KB 兜底字体入库源码；raylib 已删除；vendored SDL3 默认静态、可选共享；头文件门禁 229 个（178 public + 22 experimental + 29 internal） | [依赖策略](dependency_policy.md)、[SDK 表面](sdk_surface.md) |
| 工程门禁 | format / suite / header / shader artifact / golden manifest / backend budget；CI 无 GPU（CPU 页面 golden 由独立 workflow 阻断，SDF/GPU 与性能采样仍在本地/发布检查） | README、路径契约 §13 |

## 2. 推进原则

1. **先定行为与边界，再写实现**：需要用户判断的未定项在实施前收敛，不把实验性约定写进公开承诺。
2. **测试必须证明会红**：每批交付要说明"改坏哪里、什么会红"；没有回归证据的修复不算完成。
3. **平台结论分开记录**：Linux 的验收不能替代 Windows/DXIL；Windows 的验收不能替代 MSL；每个平台各自有证据。
4. **不静默降级**：能力缺失要写进 `sdf_unavailable_reason()`、capability 查询或文档，而不是悄悄换路径。
5. **CI 与发布门禁分工**：无 GPU 的检查（format、header、artifact、golden 清单、预算确定性门禁）
   与 **CPU 路径页面 golden** 进 CI（后者自 2026-11-14 起阻断）；需要 GPU/窗口的检查
   （SDF/GPU 页面 golden、性能采样、设备级像素）是发布检查或本地门禁。

## 3. 阶段划分

### P1 收口与平台补齐（已交付；剩余平台边界单列）

| 编号 | 交付 | 前置 | 退出条件 |
| --- | --- | --- | --- |
| P1.1 | **发布检查脚本**：把 format、header、artifact、golden 清单、budget 确定性门禁串成一条 `tools/release_check.py`（本地/发布用，CI 可复用无 GPU 部分） | 各门禁已就绪 | **已完成（2026-10-20）**：8 项逐条 PASS/SKIP/FAIL、失败非零退出；`--ci` 跳过 GPU 项，`--report` 追加性能预算；已写进[开发流程](development_loop.md) §2 |
| P1.2 | **Windows 页面 golden**：`capture_backend_golden.py --platform windows` 采集 → 人工审阅 → 批准（不替换 Linux 基线） | Windows 构建可跑（已满足） | **已完成（2026-10-22）**：Windows 6 条 approved（home/label/anchors，CPU 3 + SDF 3）；CPU 路径在 SSH 会话以 `--renderer sdl2d` 采集，SDF 路径两次采集逐字节一致；DXIL 设备级验收通过（含新增 shadow/clip 断言） |
| P1.3 | **Windows 性能参考基线**：同协议在 Windows release 构建采样，作为对照而非跨平台比较 | P1.2 同前置 | **已完成（2026-10-22，参考基线）**：CPU 路径（SSH + `--renderer sdl2d`）与 SDF 路径（桌面会话 + DXIL）各 4 组配置；8 条参考基线在 `probe/cross_platform/results/backend-baseline-windows-release-2026-10-22.json`，不跨平台比较、不参与计时门禁；SDF 能力行确认软阴影/圆角裁剪生效 |
| P1.4 | **CLI 端到端**（**已移出本仓库**：CLI 由独立仓库 NandinaCLI 承担，主仓库只保留库、模板契约与框架开发工具） | — | 本仓库不再构建/测试 CLI；`new/build/run` 的端到端与 SDK 获取在 NandinaCLI 验收。2026-10-20 移除 `tools/nandina`、`nandina-cli` 集成测试与 `NANDINA_SOURCE_ROOT` 注入 |
| P1.5a | **SDF 线段 + 环形扇区**：复用 32 字节参数块（模式 2/5），修正 CPU 弧角度约定与 sweep>π 的角向公式 | 现有 SDF 参数策略与产物链 | **已完成（2026-10-20）**：`sdf-device` 覆盖内部/圆头/整环 seam/270° 缺口/立方 AA/缓存命中（misses==2→hits==2）；golden 逐字节不变；release 预算 0 失败；产物三格式再生并经固定工具链验证 |
| P1.5b | **阴影（mode 4）+ 涟漪圆角裁剪**：先做 D7 批次 6 的涟漪专用圆角交集，再按用例定形通用裁剪 | P1.5a 已落地 | **已完成（2026-10-21）**：48 字节参数块（bounds/style/extra），mode 3 = 圆 ∩ 圆角矩形、mode 4 = 圆角矩形 SDF + spread 衰减；`sdf-device` 覆盖软边解析覆盖率、矩形/圆/圆角三向裁剪、缓存命中和 CPU 降级；页面 golden 逐字节不变（当前页面没有启用阴影的卡片）；MSL 产物同步再生但未实机验收 |
| P1.6 | **图片路径**：共享 CPU 解码器、SDL RGBA 上传、删除 `IPlatformWindow::make_image_decoder()`（破坏性，按 SDK 表面记录） | 解码库来源定形 | **已完成（2026-10-20）**：vendored stb 解码（PNG/JPEG/BMP/GIF/TGA + crop/resize/tint）、`make_cpu_image_decoder()` + 应用注入、SDL `create_rgba_texture`、三项能力拆分、旧钩子删除；`image-decoder` 8 用例 + `sdl-visual` 上传像素断言；套件 98/98。**未做**：SDL 页面级 Image 端到端采样 |
| P1.7 | **raylib 完整退役**：窗口测试宿主换 SDL3；删除旧后端、工厂、枚举项、wrap 与依赖，不保留临时开关；vendored SDL3 默认静态、可选共享 | P1.6 已完成（图像路径不再依赖 raylib） | **实现与 Linux 验收已完成（2026-10-20）**：本轮非 SDK 99/99；两个离线 SDK fixture 前轮通过；静态 ASan/lld 84/84 与 GPU 设备验收通过，no-RTTI 前轮 84/84；无后端全套 94 通过、1 SKIP。原 raylib CI 改为无后端全套门禁，窗口跳过、系统 SDL DLL 搜索补充回归测试。Windows 静态模式仍须真机复验，详见[依赖策略](dependency_policy.md) |

### P2 应用闭环（资源与工具，已交付）

> 实施契约（目标依赖图、选项真值表、启动策略、lock/revision/ID 语义、子批与门禁）见
> [D5 §8](resource_build_and_deployment.md#8-p2-实施契约2026-10-22-定稿p21ap24c-已实施)。
> **状态：P2.1a/P2.1b/P2.2a–P2.2d/P2.3a–P2.4c 已实施（2026-10-22 至 10-25）；P2 应用闭环完成，后续进入 P3。**
> **2026-10-28 方向调整**：示例应用由 P2.4 的 `examples/lab` 改造为 `examples/notebook`（综合笔记软件）。
> 数据层（SQLite + 资源驱动迁移 + 仓储）已落地；notebook 的服务与 UI、showcase 组件由维护者手工编写，
> 不属于本轮框架实现代写范围。UI 测试在本地未跟踪的 `playground/`，仓库内保留数据层等确定性测试；P2.4 的验收记录保留为历史证据。

| 编号 | 交付 | 前置 | 退出条件 |
| --- | --- | --- | --- |
| P2.1a | 目标拆分：`resource_core` / 运行时后端 / `resource_build` / `nanres` + 包格式协议头 + 选项真值表（`build_ui`、`resource_sqlite`、`resource_tools`、`examples`） | 无 | **已完成（2026-10-22）**：`nandina/resource/meson.build` 四层目标，`nanres` 只链 `resource_build_dep`；`resource_package_format.hpp` 解除打包器对运行时 SQLite 后端的依赖；5 组 `build_ui=false` 组合在固定 Meson 1.7.2 下干净配置/构建/测试；checker 覆盖直接/间接 UI 注入、归档篡改、缺 introspection/response file；旧 nanres 被拒绝、旧配置因选项不存在失败 |
| P2.1b | 启动策略：默认不自动开包、注入时机、SQLite 关闭诊断、外部 `nanres` 版本/schema 兼容检查 | P2.1a | **已完成（2026-10-22）**：`resource_package` 默认空 + `mount_resource_backend()`；`resource_sqlite=disabled` 时自动开包分支不编译并给出 `backend_unavailable`；`-Dexternal_nanres` 配置期 schema/version 握手、helper 构建期二次握手；`sdk_surface` 记录破坏性变更；主套件 104/104、无 SQLite 的 UI 构建单元套件 81/81、Windows 构建与 unit 通过（需按升级说明清理一次 stale thin archive） |
| P2.2a | 后端发布代次与快照一致性（结果与代次同一临界区，失败不发布半份状态） | P2.1 | **已完成（2026-10-23）**：后端协议返回 `ResourceSnapshot`/`ResourceStreamSnapshot`（代次 + 一致性类别 + 可选句柄）；MemoryBackend 在同一锁内读取结果与代次，成功发布才推进 64 位代次且拒绝回绕；失败路径不推进、不改映射；内存/内置、SQLite 内嵌/外置与目录来源分别标注快照类别；管理器公开八入口保持裸句柄，只在内部解包。并发配对用例在拆开读锁时稳定失败，恢复后主套件 104/104；ASan 配置 83/83 + window-lifecycle SKIP（真实 GPU 窗口触发驱动侧 LSan 泄漏，非项目代码） |
| P2.2b | 管理器八入口作用域：`ResolvedResource`/`ResolvedStream`、不透明域令牌、歧义/过期错误 | P2.1 | **已完成（2026-10-23）**：八入口返回域令牌 + MountId + 发布代次 + 一致性类别 + 记录 ID + 句柄；`ResourceDomainToken` 只弱引用域并按控制块所有权比较，manager 移动保持同一域；MountId 域内不复用、耗尽抛诊断；裸 ID 扫描全部挂载并报 `ambiguous_resource_id`（消息列出冲突挂载），同一后端挂两次也不去重，后端错误不被忽略；key/别名按挂载优先级解析；新增 `resolve(...)` 只按原作用域重解析，域/挂载/代次过期返回 `expired_scope`；消费者完成编译级迁移。红测：ID 扫描短路与令牌 `lock()` 比较分别使歧义/域身份用例失败。主套件 104/104、ASan 单元 83/83 + window-lifecycle SKIP（驱动侧 LSan）、Windows 构建与 unit 通过 |
| P2.2c | 消费者迁移：FontLoader 缓存键、图片/流/主题消费者 | P2.2b | **已完成（2026-10-23）**：`ResourceScopeIdentity` + `scope_identity(...)`；FontLoader 键为作用域 + face_index，非快照与直接句柄绕过缓存，失效分 scoped/wide；TextureCache 资源键为作用域 + options，新增 `load_resolved`，异步路径在后台解析后再定键，非快照上传但不索引/保留；Image 同步/异步均使用作用域身份。先写六条红测确认旧实现失败，修复后转绿；作用域失效只影响自身 scope。验证：主套件 104/104、无 SQLite UI 单元 81/81（+1 SKIP）、纯工具 7/7、ASan 83/83 + window SKIP、no-RTTI 84/84、release check 8/8、Windows 构建与 unit 82/82 |
| P2.2d | 缓存回收与并发：有限容量淘汰 + expired 域清扫 | P2.2c | **已完成（2026-10-24）**：FontLoader 新增 `FontLoaderLimits` + LRU，访问时清扫 expired 域/weak face，淘汰不销毁外部持有 face；TextureCache 在帧边界与 trim 清扫 expired 域，新增 `invalidate(resolved)` 定向清理，保留既有 retained 容量淘汰；卸载不广播，重叠中的异步完成可交付。异步资源加载改为“后台解析 → UI 查缓存 → 后台解码 → UI 上传”，命中不再解码/上传。红测注入：禁用容量循环/短路 sweep/跳过命中检查均使用例失败。验证：主套件 104/104、无 SQLite UI 单元 81/81（+1 SKIP）、纯工具 7/7、ASan 83/83 + window SKIP、no-RTTI 84/84、release check 8/8 |
| P2.3a | 策略 key 映射与生成算法、ID 编码（版本前缀/长度编码/固定测试向量） | P2.2 | **已完成（2026-10-24）**：`[[resources]] key + path` 显式映射优先于派生 key；`derive_resource_key` 冻结前缀+相对路径规则；`derive_resource_id` 使用版本前缀 + NUL + big-endian u32 长度 + SHA-256 前 128 bit，固定三组向量；lock 按 key 匹配，内容变化保 ID、派生重命名换 ID，不同 key 同内容独立 ID；旧随机 ID 暂按同 key 保留。先改 CLI 断言确认旧实现失败，修复后转绿；复核修复扫描器把归一化槽位登记误移到 key 验证之后的顺序变化（大写名先遍历时丢失碰撞诊断），复用 `resource_scan_options` 的 media-type 规则；新增 `ResourceScanOptions::mapped_paths` 让显式映射文件不派生 key/不报诊断，路径身份统一走 `resource_path_identity`（Windows ASCII 折叠大小写），拒绝 rooted `path`；补映射错误路径、扫描根外/根内不可派生映射、同 key 保 ID/revision、旧随机 ID 保留与长度前缀测试。主套件 104/104、无 SQLite UI 单元 81/81（+1 SKIP）、纯工具 7/7、ASan 83/83 + window SKIP、no-RTTI 84/84、release check 8/8；Windows 在 `8bb7fec` 上构建 0 错误、unit 82/82，定向脚本复验映射 ID 向量/根内映射/rooted 拒绝/大小写折叠；Windows 打包曾因数据库句柄/CRLF 指纹失败，已由 D5 §8.18 修复，`nanres-cli`/`nanres-build-workflow`/`portable-stage` 通过 |
| P2.3b | lock 迁移（生成数据移入 build 目录）、碰撞（同 ID 不同逻辑记录）、revision、无变化不重写 | P2.3a | **已完成（2026-10-24）**：`nanres --lock` 统一 lock 路径，helper 写到 `<output>.lock.toml`，源码树不再生成 lock；普通 scan/validate/pack 遇到旧随机 ID 失败并提示 `scan --rewrite-lock`，仅显式 flag（scan）重写；加载 lock 对同 ID 不同 key / 同 key 不同 ID 列出冲突；独立目录重建得到逐字节相同 lock；无变化跳过 lock 与 location 描述写入。先加迁移/碰撞/确定性断言确认旧实现失败，修复后转绿；fixture lock/expected ID 已迁移。复核补：`--lock`/`--rewrite-lock` 仅在 manifest 模式生效（原始扫描覆盖下报用法错误），lock 包不匹配先于迁移检查报错，新增同 key 不同 ID 碰撞与 legacy validate 迁移断言。验证：主套件 104/104、无 SQLite UI 81/81（+1 SKIP）、纯工具 7/7、ASan 83/83 + window SKIP、no-RTTI 84/84、release check 8/8；Windows（bundle 同步）构建 0 错误、packaging 3/3、unit 82/82 |
| P2.3c | 最小常量头（只含逻辑 key）+ 编译依赖测试 | P2.3b | **已完成（2026-10-25）**：`nanres keys --header` 从 policy + scan 生成 `inline constexpr std::string_view`；只含规范 key 与别名，不含 ID/摘要/源路径/安装位置。符号规则 `RESOURCE_*`，包级命名空间可逆转义；符号碰撞列出双方并失败，不静默改名。删除 `[[resources]]` 后重生成移除符号，消费者编译失败；无变化不重写头文件。新增真实 C++ 编译 integration 测试，并先注入碰撞检查/无变化写入失败确认红测；复核补包名 `.`/`-`/`_` 转义编译断言、空 policy 与源路径缺失断言。验证：主套件 105/105、无 SQLite UI 81/81（+1 SKIP）、no-RTTI 84/84、纯工具 8/8、ASan 83/83 + window SKIP、release check 8/8；Windows（bundle 同步）构建 0 错误、unit 82/82、`nanres-keys` 与 packaging 测试 4/4 通过 |
| P2.4a | 示例资源链路：`examples/lab` 的 resources.toml/资产；增量发现、成套发布、定向构建资源就绪、portable stage 重定位运行 | P2.1（完整验收在 P2.2/P2.3 后） | **已完成（2026-10-25）**：单可执行多路由示例；`nanres_build_helper build/keys` 产出资源包与常量头，`link_depends` + generated header source 使定向构建就绪；新增 `example-lab-incremental` 覆盖新增/删除资源、无变化不重写、失败保留旧包；`example-lab-run` 先用构建树包运行 Preview，再 staging → 移动后四路由运行并断言无错误日志；干净 `buildDir-examples`（离线、`-Dshowcase=false`；仅为验收证据，不是独立配置要求）构建通过 |
| P2.4b | 示例应用功能：登录/注册、番茄钟、笔记列表/编辑、预览图片、确认弹窗（导航/滚动贯穿） | P2.4a | **已完成（2026-10-25）**：Notes 起始页 + Account/Workspace 分组导航；登录/注册本地校验与 demo 预填；笔记 keyed list、TextArea 长文、保存/新增/删除与 AlertDialog；Focus 25/5 帧驱动计时（启动/暂停/重置/切换）；Preview 从 `res://` 加载生成常量 key；交互验收证据入库 `docs/images/lab/`（登录后会话行、长文编辑、删除弹窗、计时器、预览），合成指针（ydotool）+ 截图采集覆盖导航、笔记选择、新增/删除确认、倒计时/跳过、登录→Notes 状态传递；键盘文本输入未自动化，表单提交走 demo 预填 |
| P2.4c | 测试脚本与文档：构建检查与运行检查分别记录，失败可复现证据入库 | P2.4b | **已完成（2026-10-25）**：`tests/example_lab_test.py` 分 build/run/incremental；`example-lab-build`、`example-lab-run`（无 display 返回 SKIP）、`example-lab-incremental` 入库；`examples/lab/README.md` 记录构建、资源链、portable stage、测试钩子与边界；showcase 保留组件视觉验收职责。复核补：run 断言错误标记并覆盖构建树+四路由、SQL `ORDER BY`/`closing`、lab-store 随 `build_ui` 注册、外部 nanres `keys` 握手、helper 跨盘符回退、Notes 选中同步与 demo invalid 清理。验证：主套件 109/109、release check 8/8；干净离线配置与定向重建通过；单元矩阵 ASan 84/84（+SKIP）、no-RTTI 85/85、no-SQLite 82/82（+1 SKIP），no-RTTI 下完整示例 app 亦编译通过。Windows（bundle 同步）：构建 0 错误（lab exe/包/头齐备）、unit 83/83、lab build/incremental 通过、资源 4/4、run 无 display 为 SKIP |

### P3 输入与焦点（主体已交付，P3.3b2b 待补）

当前批次按维护者安排只做 Linux 验证；Windows 调试设备可用后另行通知并恢复对应验收。
已有 Windows 历史证据保留，不作为本批变更的验证结果，也不阻塞当前 Linux 施工。

| 编号 | 交付 | 前置 | 退出条件 |
| --- | --- | --- | --- |
| P3.1a | **D8 每事件坐标与修饰键快照**（已实施，2026-10-29）：按钮/滚轮使用事件坐标，经 viewport 映射派发；SDL 键盘使用事件 mod，鼠标使用按队列推进的修饰键状态；帧级状态保留 | 无 | `sdl-platform-input` 4 用例/160 断言通过，覆盖 A 处点击/滚轮后移动到 B、2×/letterbox、同帧与跨帧修饰键及过滤事件；红测与验证矩阵见 git 历史 D8 记录 |
| P3.1b | **D8 键身份与键生命周期**（已实施，2026-10-29）：`LogicalKey`/`PhysicalKey`、press/repeat/release、独立 unknown 计数，SDL scancode/keycode 映射，全部消费者迁移 | 精确键契约已定形 | `sdl-platform-input` 覆盖合成布局差异、左右修饰键、小键盘、unknown 与身份稳定；`key-lifecycle` 覆盖重复/单次激活；红测与验证矩阵见 git 历史 D8 记录。实机布局与 Windows 未验收；不并入 P3.1a |
| P3.1c | **D8 跨类型事件保序**（已实施，2026-10-31）：`FrameInput::events` 按平台队列顺序保存变体事件，宿主顺序派发，不再按类型分组 | 有序事件契约已定形 | 同帧“点击 A → 文本 → 点击 B”中文本到达 A；SDL 顺序断言与真实 `NanWindow::tick()` 回归通过（红测见 git 历史 D8 记录）。Windows 已补验（2026-10-31：构建 0 错误、unit 85/85、输入测试通过） |
| P3.2a | **D1 焦点核心与提示策略（已实施，2026-10-31）**：`InputModality`/请求上下文、`should_show_focus_hint()`、窗口失活/激活、paint-only、组件绘制迁移 | P3.1 事件语义 | `focus-hint` 8 用例/45 断言 + 真实窗口激活与 button 绘制用例通过；红测见 [D1 §6](focus_and_input.md#第一阶段实施记录2026-10-31p32a-核心批次) |
| P3.2b | **D1 第一阶段收尾（已实施，2026-11-01）**：Showcase 输入与焦点页、Tabs 活动项提示、弹窗进入/恢复显式原因、只读字段能力与“始终显示”开关 | P3.2a | `input-focus-showcase` 构建/布局回归与页面 probe 渲染通过；`focus-hint`/`tabs`/`dialog` 回归覆盖同节点模态、恢复与只读能力；红测见 [D1](focus_and_input.md#第一阶段实施记录2026-10-31p32a-核心批次)。真实设备与 IME 仍待验收 |
| P3.3a | **D1 文本会话协议与 SDL 合成路径（已实施，2026-11-01）**：`ITextInputService`/`ITextInputTarget`、会话身份与迟到过滤、committed 唯一路径、SDL_TEXT_EDITING 入帧事件 | P3.2 事件语义 | `text-input-session` 10 用例/48 断言、`sdl-platform-input` 16 用例/417 断言与真实窗口 tick 用例通过；预编辑绘制由 P3.3b1、caret 区域由 P3.3b2a 补齐，真实平台验收留给 P3.3b2b |
| P3.3b1 | **D1 预编辑与密码用途显示（已实施，2026-11-02）** 覆盖内联预编辑与下划线、组合期占位符抑制、密码掩码和指针命中映射 | P3.3a | `widget`、`text-area` 补充密码按词与首尾导航、预编辑随光标移动、行间命中及选区替换回归。真实 IME 归 P3.3b2b |
| P3.3b2a | **D1 caret 输入区域（已实施，2026-11-02）**：编辑目标局部 caret → 外层控件/viewport → 窗口逻辑坐标；SDL 声明 `input_area` 并转发 | P3.3b1 | mock 断言祖先/viewport/letterbox/滚动后的窗口坐标；SDL GetTextInputArea 回读与 resize 回归；无能力保持 unsupported；无 widget 平台旁路 |
| P3.3b2b | **D1 平台验收（进行中，2026-11-03）**：SDL 用途/多行属性转发与 composition UI 声明已实施；Linux Wayland 真实 IME 组合/提交/取消、多行与密码策略已测 | P3.3b2a | X11（XWayland）提交/取消已测，inline preedit 受当前 XIM 配置限制；独立 Xorg/Windows 与候选窗位置视觉验收待补；桌面软键盘/遮挡仍 unsupported，见 D1 §5.5 |

应用侧并行：维护者手工编写 `examples/notebook`（数据层已完成；服务与 UI 后续）及 `showcase/` 组件，
不改变 P3 的框架优先级；组件先在 showcase 进行视觉验收，再由 notebook 组合。

### P4 作者与组件

| 编号 | 交付 | 前置 | 退出条件 |
| --- | --- | --- | --- |
| P4.1 | **D6 首批**：Label 作者能力、绑定覆盖、有限宽度自然长高、**文本在指派盒子内的垂直对齐**与缓存契约 | 详细 API 审阅 | Label 页与 ComponentInfoTable 验收；纯绘制变动不无谓整形 |
| P4.1a | **D6 盒内对齐子批（2026-11-03，已实施）**：Text/Label top/center/bottom、两轴构建器入口、paint-only/缓存与 viewport 单次缩放 | 对齐契约见 D6 §16 | 多行/短盒/renderer/缓存回归；Label 页和 ComponentInfoTable 默认行为/宽度变化验收。P4.1 其余绑定覆盖、作者能力表与完整测量契约仍待定形 |
| P4.1 文本作者/绑定子批 | **已实施（2026-11-03）**：字体/溢出/行数 builder，当前布局结果查询，单源文本绑定、直接写入替代与作用域/退出树清理 | D6 §17 | Property/Label/BuildContext 共用绑定身份；迟到/重入回调不会复活旧源；字体请求失效回归。逐字段 reset 与完整 D6 仍保留 |
| P4.1b | **视觉表面作者能力（已提交 `d1f2d28`，代码复核完成，2026-11-03；2026-11-13 Showcase 视觉验收完成）**：可设圆角/内容的 `Surface` 原语、Card content inset、Image cover 的百分比裁剪锚点 | P4.1 的测量稳定；不新增第二套绘制路径 | 登录页可让图片真正贴边；Image 可用百分比锚点裁剪 cover；`showcase/pages/surface_page.cpp` + `[surface][showcase]` 页面测试 + 双平台 CPU/SDF 4 条新 golden 已批准（圆角不裁剪子内容如实展示） |
| P4.2a | **阶段 5 数据基础（已提交 `6890544`，维护者复核完成，2026-11-04）**：SelectionModel + VirtualListView（后者已于批 6 退役），布局/选择/虚拟化依据 | P4.1 与布局稳定 | 复合数据组件基础有虚拟化与选择回归；契约见 [数据组件：选择模型与虚拟化依据](data_components_and_virtualization.md) |
| P4.2b | **静态 Table 布局（2026-11-05，代码复核收口；2026-11-13 Showcase 视觉验收完成）**：共享列宽、自然行高、表头/单元格语义与 Builder 槽位 | P4.2a 数据基础 | 有限宽度 wrap、列轨道一致、树语义与滚动组合回归；`showcase/pages/table_page.cpp` + `[table][showcase]` 页面测试；双平台 CPU+SDF 8 条新 golden 已批准（与 Collapsible 合并计数） |
| P4.2c | **Collapsible（2026-11-05，已随 `f08fd7d` 提交；2026-11-13 Showcase 视觉验收完成）**：保留内容的折叠、统一激活、焦点恢复、Signal 与语义 expanded | P4.2b 代码收口；既有 Button/布局/绑定 | 布局收敛、内容生命周期、键盘/语义/回调重入与作用域回归；`showcase/pages/collapsible_page.cpp` + `[collapsible][showcase]` 页面测试；双平台 CPU+SDF 8 条新 golden 已批准（与 Table 合并计数） |
| P4.3 | **D2 主题状态订阅**、**D3 nav_group**、**作者颜色入口（新增）**：显式 `NanColor` 覆盖与 primitive palette 访问，不为 red/blue 等追加语义 token | D2 通知与生命周期定形；D3 无跨专题前置 | Shell 无重复事实来源；自定义组件可设任意颜色；语义 token 仍是默认；空组/合并/顺序/typed navigation 回归 |
| P4.3 D2 首批 | **主题呈现窄投影（2026-11-05，已随 `de6e246` 提交）**：§5.5 两字段只读投影、作用域绑定投影与 `ui.theme_state()`、showcase 开关跟随 | 已接受的 §5.5 契约；既有 ThemeManager 观察者 | 具名/家族发布修复、分阶段通知、重入拒绝、异常与通知中销毁、showcase 外部外观跟随 |
| P4.3 D2 Shell 框架准备 | **多方案设置页依赖收敛（2026-11-08，已随 `732f06a` 提交）**：scheme/family typed errors、选择/目录作用域订阅便利入口、Shell 动作链回归 | 第 4 步观察通道；§20 定形 | 固定/双槽/system、当前与非当前替换、动态目录、外部同步、失败原子性与页面解绑；不改页面正文 |
| P4.3 D2 第 4d 步 | **TOML 命名颜色字面量（2026-11-08，已随 `a228f41` 提交）**：颜色字面量字段接受命名颜色字符串，引用语义与校验不变 | §19 定形；4c foundation 双入口 | 名称与 C++ 同值、`$palette.*`/`$palettes.*` 语义保持、规范名优先、规则下标/校验错误完整路径、实际 parse/apply 失败不修改活动状态 |
| P4.3 D2 第 4c 步 | **foundation 命名颜色字面量（2026-11-08 复核完成，已随 `e05f572` 提交）**：CSS Color 4 148 色快照、类型化/字符串双入口、私有表 | §18 定形；foundation 颜色基础 | 全表独立期望与实际枚举身份、RGBA 字节、大小写/有界字符串/全字节拒绝；SVG 147 项与 CSS Color 4 固定快照 148 项原文补验通过，TOML 简写另排期 |
| P4.3 D2 第 4b 步 | **作者颜色入口（2026-11-07 复核补修，已随 `8ac49f4` 提交）**：primitive 色阶类型化访问、显式 `NanColor` 语义覆盖、`from_reference`/`from_semantic_colors`、与文件导入相等性 | §17 定形；第 4 步方案/内容模型 | 别名规范化、批量原子性、派生保留来源、全族/全档寻址、C++/TOML 共用校验；不新增原始色 token，Shell 设置页与视觉验收另排期 |
| P4.3 D2 第 4a 步 | **合成器、对比度诊断与后端读回（CPU 侧 `aa3f4ed`；读回 2026-11-09 复核完成，2026-12-01 补齐 Linux Wayland 默认 swapchain 复验）**：foundation 唯一合成器、显式规则/档案、三态诊断、软件与 GPU 离屏及默认 swapchain 生产绘制路径 framebuffer 读回 | §6.5–§6.8 定形；第 4 步角色/目录模型 | 编码空间手算、解析/采样在背景终点停止、显式 tone 与配置记录、三态诊断、阈值边界；软件 ±2、Linux Wayland+RADV 离屏与默认 swapchain ±4、Windows 11/D3D12 离屏与默认 swapchain ±4 读回对照共享合成器及错误空间拒绝（默认目标非 8 位 sRGB/读回不可用时打印 SKIP）；注册门槛已由 P4.3 D2 收口接通；未测 GPU 驱动/X11/HDR 读回待后续 |
| P4.3 D2 收口 | **注册对比度策略、哨兵守卫与动效生命周期收口（2026-11-30 `887fc25`，2026-12-01 补强）**：`ThemeContrastMode::{off,shadow,enforce,strict}`、显式方案/规则例外与空规则/无效哨兵拒绝、注册/替换/匿名选择/TOML 原子门槛、未通过诊断查询；视觉与动效维度独立失效及 `Button`/`Spinner`/`AlertDialog` 减弱动效与离树恢复 | §6.4–§6.8、§21；既有观察通道与后端读回 | 默认 shadow 不阻断；enforce 阻断必需实测失败；strict 区分上下文不足；拒绝不改 live 状态；视觉/动效/同外观换方案 ID 准确派发；无关组件不重解析样式、活动动画与 ripple/`Spinner` 归约及离树恢复正确 |
| P4.3 D2 第 4 步 | **观察通道与作者入口（2026-11-07，已随 `d0d6383` 提交推送）**：选择/目录投影、明确变化事件、派生/结构校验、staged-only 发布 | 第 3 步目录/选择模型；§14 定形 | 三通道触发边界、事件端点与去重、深层派生隔离、结构校验错误分类；4a 与广播收窄另行排期 |
| P4.3 D2 第 3 步 | **方案目录与选择（2026-11-06 复核补修，已随 `40d0721` 提交）**：`ThemeSchemeId`/`ThemeSelection`/catalog、legacy 写入口移除与调用点迁移、styles.toml 编译为规范 ID | 已接受的 §12 API 形状；D2 首批窄投影 | 失败原子提交、槽位类型校验、in_use 移除保护、匿名来源、内容替换发布、家族目录与查询 |
| P4.3 D3 子批 | **导航分组（2026-11-05，复核完成并随 `f08fd7d` 提交）**：`nav_group` / `NavSection::group`、空组无标题、精确值全局合并 | 已接受的 D3 契约；既有 Routes/Sidebar | 默认/显式空串、交错合并、精确组名、导航过滤与真实 Sidebar 分隔线/typed navigation 回归；D2 与颜色入口仍独立待实施 |
| P4.4 | **视觉质量扩展**：页面 golden 覆盖面（更多页面/组件状态）、混合叠层验证 | P1.1 | 新页面有 approved 基线或明确不纳入的理由 |
| P4.5 | **高 DPI 与多显示器（P4.5a 已实施 2026-11-09；P4.5b 已验收 2026-11-10）**：P4.5a 定形逻辑单位契约、平台 seam 归一化（逻辑 screen_size/事件）、窗口按 content_scale 放大、渲染 scale、文本物理密度栅格、IME 输入区换算与固定 1× 模式；P4.5b 在真实双屏（2880×1800@175% + 2560×1440@125%）验证混合 DPI 跨屏 | P4.5a 依赖已存在的 `WindowMetrics`/`screen_to_physical` 与 SDL display scale；P4.5b 需第二块显示器（已具备） | P4.5a：本机 175% 真实窗口（1200×800 逻辑 → 2100×1400 物理、文字清晰、命中正确）、1× 回归与映射单测；P4.5b：双向跳转、真实标题栏拖动跨屏、125% resize 后回 175% 均保持逻辑尺寸并更新 framebuffer/render scale，两个缩放下物理坐标命中正确、钳入各自可用区域；真实 IME 候选窗、Linux Wayland 分数缩放、热插拔与系统缩放在线变化仍待；见 [高 DPI 与多显示器](high_dpi_and_multi_display.md) |
| P4.6 | **排版尺度与单位（Step 1 已实施 2026-11-10；Step 2a 已实施 2026-11-10；Step 2b 已实施 2026-11-11，收口 2026-11-12；Step 3 模型已实施 2026-11-12）**：Step 1 落地 Tailwind 兼容 13 档 `TextSize`、6 档 `Leading`、主题可覆盖 `NanTypeScale`（root_base/ratio/leading）、`TextStyle` 行高乘数与 `Label::text_size()/leading()/line_height()` 作者入口；Step 2a 增加语义 `TypographyRole`（display/heading/title/subtitle/body/label/caption）与 `Label::set_typography_role()`；**不提供 pt 糖，也不提供物理像素字号**，OS 内容缩放始终跟随；Step 2b 已实施：role 表纳入可覆盖 `NanTypeScale::roles`、Label 默认 body role（16 px/normal 1.5）、默认组件配方改为消费语义 role 尺寸 token（styles.toml 可引用 `$tokens.typography.role.*`）、新增 showcase Typography 展示页（字号/行高/role/body 默认四节）；role 的 leading/weight/斜体已进入 `TypeStyle`/`ResolvedTypeStyle` 并由统一文本桥消费；默认组件配方仍只消费尺寸，剩余组件迁移与视觉验收待；文件主题 role 表覆盖已支持；Step 3 已实施：`NanTypeScale::text_scale` 用户文字缩放 + `max_text_px` cap（显式 px fixed），以及 `ThemeManager::set_text_scaling()` 运行时宿主入口（重建 `DesignSystem`、发布 revision、跨外观保持）；OS 无障碍来源/持久化待接入 | 依赖 P4.5 逻辑单位契约与 P4.1/D6 文本作者入口；Label 默认 body 与 role 尺寸 token 迁移保持 8 条页面 golden 0 差异；中文版展示页 golden 已批准 | Step 1/2a：13 档映射/非法值/主题覆盖/行高后端/role 映射单测（含红先）、Label 与 builder 测试、全量套件；Step 2b：role 表覆盖/越界回退、Label body 默认与显式字号行为、组件 role 尺寸消费、styles.toml role 尺寸引用与 role 表覆盖；双平台 8 条页面 golden 重批与审批完成；Step 3：缩放/cap 与显式 px fixed 单测；OS 无障碍验收待；weight/slant 视觉差异依赖 P4.7，未完成时在验收中标注。契约见 [排版尺度与单位](typography_scale.md)；**2026-11-12 收口批**：默认组件配方消费 role 的 leading/weight/slant（手工文本样式组件迁移到 `widget::internal::apply_type_metrics()`），双平台各 8 条页面 golden 重采并由维护者批准（label/typography 0 像素差异），OS 无障碍字号来源 Windows 已接（2026-11-13，注册表 TextScaleFactor 首帧前应用）、Linux/持久化待、真实多 face 资产按决策暂缓 |
| P4.7 | **字体族字重/斜体覆盖（合成回退已实施 2026-11-10）**：内置默认字体族只有 Regular；现在缺 face 时用 FreeType 合成加粗/倾斜（分级强度 500/600/700+），并用 HarfBuzz synthetic bold 同步 advance；**不改默认字体资产/许可** | 合成质量不等同真实 face；不支持变细、bitmap/color 面倾斜；真实多 face 资源仍是后续增强 | 已实施：`[text][synthesis]` 决策/分级/栅格/HarfBuzz/图集测试（含红先）、Label 页高视口目检（Medium/Bold/Italic 可见）、P4.7 当时页面 golden 6 条保持 0 差异（现每平台 14 条，见视觉回归）；后续：真实多 face 资源与许可决策、bitmap/color 面边界验收 |
| P4.8 | **页面加载响应性（P4.8b 渐进式分节挂载已实施 2026-11-11；P4.8a 结构化计时诊断已实施 2026-12-01）**：文本密集型页面（showcase Label）导航时原本在 UI 线程一次同步完成整页构建+首次整形+布局，实测比轻页面多阻塞约 0.2–0.4 s；P4.8b 新增 `PageContext::defer_section` + Router 每帧最多构建一节、原位置替换占位、换页丢弃/异常上报/无 dispatcher 同步 fallback，showcase Label 页迁移后首帧页面成本 Windows 约 85 ms、Linux 约 38 ms（probe `FRAMES=1` 差值），完整页面 golden 0 差异；Linux 短帧 probe 暴露的“泵任务强引用页面根导致设备后析构”已修为弱引用并加回归。P4.8a（2026-12-01）补齐 `PageTimingEvent`、`NanRouter::set_page_timing_sink`/`set_page_timing_logging`、`NANDINA_PAGE_TIMING` 与 `defer_section(..., label)` 逐节 `build/mount` 计时（2026-12-02 二次复核：API 契约文档、showcase Label 页显式节名与边界用例）。方案与验收见 [页面加载响应性](page_load_responsiveness.md)；P4.8c opt-in 构建期批量测量与长期异步整形按实测瓶颈按需评估。2026-11-23 数据工作台切页/实时缩放批（已提交，本地非 CI 证据）见 [整形成本 §14](text_shaping_cost.md) | 依赖 Router/Page 与 dispatcher 任务阶段；分节 API 改变页面作者写法；异步整形受 FreeType/HarfBuzz 线程所有权与图集 UI 线程上传约束 | 已完成：`[app][router][deferred]` 首帧/逐帧/同步/退役/异常/页面生命周期用例、`[app][router][timing]` 结构化计时/异常隔离/`NANDINA_PAGE_TIMING` 用例（均含红先）、Label 页迁移与逐节耗时采样、P4.8b 当时双平台 6 条 golden 0 差异（现 Linux 18 条 + Windows 14 条）；后续：P4.8c 与异步整形（如需要） |

## 4. 建议的近期切入顺序

（2026-11-14 复核）

1. **CI 门禁收尾**：CPU 页面 golden 已于 2026-11-14 由非阻断升级为阻断（连续 5 次 Actions 绿后删除
   `continue-on-error`）；保持 `CI` 全绿（2026-11-13 修复 clang-21 shared 配置的 `portable-bundle`
   soname 断言后 9/9 job 通过）。
2. **OS 桌面偏好与无障碍文本缩放收口**：Windows 注册表来源已接（2026-11-13），Linux 桌面设置与
   跨平台系统外观/减弱动效桥接已实施、独立复核并完成 GNOME Wayland 实机验收（2026-11-24，
   XDG Portal / `gsettings` / KDE / GTK + SDL3 `SDL_GetSystemTheme`，Windows 外观联动待实机复验）；
   持久化归应用决策保持不变。
3. **平台验收清账（P3.3b2b + P4.5 残余）**：X11 inline preedit/独立 Xorg、Windows 交互桌面 IME、
   候选窗位置；Wayland 分数缩放、显示器热插拔与系统缩放在线变化。无硬件时只列 checklist，
   不把 SKIP 当通过。
4. **P4.3 D2 收口**：注册期对比度策略（shadow/enforce/strict）、内部视觉/动效窄广播与 `Button`/`Spinner`
   动效生命周期已实施并复核（`887fc25` + 2026-12-01 补强），Linux GNOME Wayland + Vulkan(RADV)
   默认 swapchain 读回已实机验证通过；剩余其他 GPU 驱动/X11/HDR 目标 readback。
   Theme Shell 页正文与视觉验收由维护者交付后并入。
5. **视觉验收已清账（2026-11-13）**：B2a Table/Collapsible、B2b Surface/Card 均完成；notebook
   最小垂直切片已实现（2026-11-13：工作区列表/编辑器/CRUD + `[notebook][store]`），UI 视觉验收
   与后续业务页另批。仅 Theme Shell 页另排。
6. **组件扩展**：DataTable/ListView 契约 v3.1 已于 2026-11-15 定稿，**1A TrackSolver + 静态
   Table 接入已完成并提交**（[数据组件 §9](data_components_and_virtualization.md#9-p42d-数据视图契约datatable-与-listviewv31-定稿)：
   `IRowModel`/`DataTableColumn`/`IItemDelegate`/选择模型）；1B 行窗口已完成并提交（2026-11-16）；2A/2B 已完成并提交（2026-11-16）、3a 内部虚拟化已完成并提交（2026-11-17）、3b① 输入/导航/表头语义已完成并提交（2026-11-17）、3b② 作者 HeaderDelegate/主题重解析已完成并提交（2026-11-17）、3b③ DataTable 公共导出已完成并提交（2026-11-18）、批 4 `BuildContext::for_each()` 改 `ForEach` 直接实现已完成并提交（2026-11-19，`68b54df`）、批 5 新虚拟化 `ListView` + notebook 迁移 + 旧 `ListView` 退役已完成并提交（2026-11-19，`f280b4f`）、批 6 `VirtualListView` 退役 + TreeView v1 已完成（实现 + 验证）、批 7 Accordion 已完成（实现 + 验证，`cce9ce2`）、数据视图与布局 DSL 作者体验两子批已提交（`a3a8107`、`425d899`）、批 8 Sheet v1（四边贴靠模态抽屉，覆盖桌面 Sheet/Drawer）已提交（`a7b1479`）、批 9 AspectRatio v1 + Resizable v1（固定宽高比单子项容器与双栏可调分割容器）已完成（实现 + 验证）。静态 Table 保持 experimental。
7. **P4.4 视觉覆盖**：`input_focus` golden；`image` 页进 probe 并挂载 showcase 资源包（当前无
   golden）；新页面 approved 后自动进入 CI CPU 门禁。
8. **P4.8a/P4.8c**：P4.8a（`PageTimingEvent` / `set_page_timing_sink` / `NANDINA_PAGE_TIMING` 逐节计时诊断）已于 2026-12-01 落地并完成 `LabelPage` 实测（离树单节 `build` 仅 `0.51–1.36 ms`，见 [页面加载响应性 §8](page_load_responsiveness.md#8-p48a-结构化路由与延迟节计时诊断2026-12-01)）；P4.8c opt-in 构建期批量测量与长期异步整形维持按需评估。
9. **单独立项**：`AnchorCanvas` 嵌入排列容器（`Expanded` / `fill` / `percent`）与非循环 `content`
   内容自适应已于 2026-11-25 落地并提交（`f8ceb27`，见 [Anchors §5.1/§5.3](anchors.md)，0 张页面 golden 变动）；
   `NanControl` 的 `max_width` / `max_height` 优先于父级紧约束（[布局收敛 §11](layout_convergence_and_text_measurement.md)）
   已于 2026-11-26 独立实施并通过全矩阵验证，Linux 受影响的 10 条页面 golden（5 页 × CPU/SDF）已由维护者实机审阅重采批准（Windows 基线保持平台隔离待同步重采）。
10. **保留的 P1 边界**：退役后的 Windows 静态构建/窗口生命周期复验、P1.6 完整 Image 页面
    端到端采样仍分别记录；不把它们混同于已交付的 Windows golden 与参考性能基线。
11. **已交付记录**：P1.2 Windows CPU/SDF 首批 6 条 approved（现每平台 14 条）、P1.3 Windows
    参考性能基线、P1.5b 阴影/圆角裁剪及 P2 应用闭环均已归档；P1.4 归 NandinaCLI。

模板唯一归属 NandinaCLI，并按兼容 SDK 版本发布。框架仅维护
[`tests/fixtures/sdk_app`](../../tests/fixtures/sdk_app/README.md) 的消费契约 fixture；
CLI 仓库负责真实模板生成与 SDK 配对验收，主仓库 fixture 不替代跨仓库测试。

## 5. 非目标（明确不做，或只保留探测）

- **macOS**：没有硬件与测试环境，不提供构建/运行承诺；MSL 产物仅静态校验。
- **Web**：探测保留，不作为应用交付路径。
- **C++ Modules / CMake package**：暂缓，条件见[构建系统与 Modules 范围](build_system_scope.md)。
- **OS 包 / 安装器 / 后端拆库**：长期项，当前没有应用安装路径。
- **跨平台像素基线共用**：不比较不同平台像素，只比较结构/调用序列。

## 6. 风险与对策

| 风险 | 影响 | 对策 |
| --- | --- | --- |
| CI 无 GPU；CPU 页面 golden 已进 CI 阻断，SDF/GPU 与性能采样仍靠发布检查 | 回归发现晚 | P1.1 确定性门禁自动化 + CPU golden CI 阻断；发布检查清单化 |
| Windows 无持续构建环境 | 实验性路径可能再次腐化 | 每次改动涉及跨平台代码时本地跑一次 Windows 构建 + unit；DXIL 验收记录在案 |
| golden 平台隔离带来维护成本 | 新平台基线缺失 | 按需建立（P1.2），不追求所有平台同步 |
| 文档数字随代码漂移 | 结论过期 | 门禁输出为准；本目录更新时同步索引与状态行 |
