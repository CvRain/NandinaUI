# Guide：场景实战与综合案例

[`getting_started/`](../getting_started/README.md) 带你跑通第一个多页桌面应用；本目录解决**入门之后**的问题——面向真实开发场景，讲清“如何把多个组件与框架能力组合起来做好一件事”，并通过轻量级综合案例串联完整交互闭环。

## 与其他目录的分工

| 目录 | 定位 | 面向读者 | 阅读时机 |
| --- | --- | --- | --- |
| [`getting_started/`](../getting_started/README.md) | 入门教程 | 初次使用者 | 第一次接触 NandinaUI，循序渐进跑通基础应用 |
| **`guide/`（本目录）** | **场景实战与案例** | 应用开发者 | 已经能跑起来，要落地表单、数据视图、浮层、异步、打包等具体任务 |
| [`components/`](../components/README.md) | 组件手册 | 应用开发者 | 查阅单个组件与布局容器的 API、配图、交互与配方（已 47/47 完成） |
| [`references/`](../references/README.md) | 概念与机制手册 | 应用开发者 | 系统查阅布局算法、信号图、设计系统、窗口生命周期等底层原理（已 8/8 完成） |
| [`engineering/`](../engineering/README.md) | 工程契约 | 框架维护者 | 内部架构决策、路线图、验收记录与门禁（非应用开发教程） |

> 配合外部示例仓库：本目录中的综合案例保持**轻量、聚焦设计思路与关键代码切片**；完整可直接编译运行的中等规模桌面应用与案例工程统一沉淀在外部仓库 `NandinaExample` 中，并与本目录互相链接。

---

## 专题实战目录（15 篇骨架已就绪）

> 全部 11 篇专题指南与 4 篇综合案例的写作骨架均已按 1.0 公开 API 建好（含章节结构、关键符号与避坑提要）；维护者补充示例程序与解释后协作完善为正式正文，并把状态从 `🟡 骨架就绪` 升级为 `✅ 完成`。新增篇目请参照 [`_template.md`](_template.md)。

### 一、界面组合与交互实战

| 篇目 | 文档 | 核心内容与关联组件 | 状态 |
| --- | --- | --- | --- |
| 01 · 构建响应式表单与实时校验 | [01_forms_and_validation.md](01_forms_and_validation.md) | 组合 [`TextField`](../components/text_field.md) / [`TextArea`](../components/text_area.md) / [`Select`](../components/select.md) / [`Combobox`](../components/combobox.md) / [`Checkbox`](../components/checkbox.md) / [`Switch`](../components/switch.md) / [`RadioButton`](../components/radio_button.md)；`Signal` 双向绑定、`Computed` 派生校验态、`invalid`/`read_only`/`password`、回车提交与错误聚焦 | 🟡 骨架就绪 |
| 02 · 搭建常见桌面端页面版式 | [02_desktop_layouts.md](02_desktop_layouts.md) | 三栏工作台（[`Resizable`](../components/resizable.md) + 侧栏）、居中弹性阅读列（`.max_width(...)`）、卡片与媒体网格（[`Card`](../components/card.md) / [`AspectRatio`](../components/aspect_ratio.md) / [`布局容器`](../components/layout_containers.md)）、`AnchorCanvas` 角标叠层，以及 `fill` vs `ui.expanded` 等高频排错 | 🟡 骨架就绪 |
| 03 · 组织浮层、弹窗与菜单交互 | [03_overlays_and_menus.md](03_overlays_and_menus.md) | 浮层家族 9 组件选型决策（[`Dialog`](../components/dialog.md) / [`AlertDialog`](../components/alert_dialog.md) / [`Sheet`](../components/sheet.md) / [`Popover`](../components/popover.md) / [`DropdownMenu`](../components/dropdown_menu.md) / [`ContextMenu`](../components/context_menu.md) / [`CommandPalette`](../components/command_palette.md) / [`HoverCard`](../components/hover_card.md) / [`Tooltip`](../components/tooltip.md)）、弹窗内嵌套下拉、快捷键唤起与回调所有权安全 | 🟡 骨架就绪 |
| 04 · 构建高性能数据列表、表格与树 | [04_data_views.md](04_data_views.md) | 从 [`Table`](../components/table.md) 升级到 [`DataTable`](../components/data_table.md) / [`ListView`](../components/list_view.md) / [`TreeView`](../components/tree_view.md)；`TypedRowModelBase`/`TypedTreeModelBase` 稳定 `RowId`、`notify_data_changed` vs `notify_reset`、本地/外部排序、自定义 `TypedItemDelegate` 作用域与选中态、整行/整列选择与网格键盘导航 | 🟡 骨架就绪 |

### 二、应用架构、异步与动效

| 篇目 | 文档 | 核心内容与关联组件 | 状态 |
| --- | --- | --- | --- |
| 05 · 组织多页面应用与状态分层 | [05_app_architecture_and_routing.md](05_app_architecture_and_routing.md) | 模块化 `Routes::add(...)` 与 `nav_group` 侧栏分组、`set_shell` 常驻外壳、状态分层（局部 `Signal` / 页面状态 / `NanStore` / 强类型路由参数），以及用 `PageContext::defer_section` 优化重页面切换首帧 | 🟡 骨架就绪 |
| 06 · 异步任务、后台线程与加载反馈 | [06_async_and_loading_states.md](06_async_and_loading_states.md) | `BackgroundExecutor` + `UiDispatcher` 线程边界、`AsyncScope` 页面离场自动取消，以及 [`Skeleton`](../components/skeleton.md) / [`Spinner`](../components/spinner.md) / [`ProgressBar`](../components/progress_bar.md) / [`EmptyState`](../components/empty_state.md) / [`Alert`](../components/alert.md) 四态加载闭环 | 🟡 骨架就绪 |
| 07 · 添加过渡动画并尊重减弱动效偏好 | [07_motion_and_reduced_motion.md](07_motion_and_reduced_motion.md) | 声明式 `.behavior(...)` / `.spring(...)` 与动画组 `group(...)`、推荐动效路径（`visual::scale` / `opacity` / `translate` / `container.*`）、避免逐帧动画 `font_size` 与响应 `reduced_motion` | 🟡 骨架就绪 |

### 三、视觉定制、打包分发与扩展

| 篇目 | 文档 | 核心内容与关联组件 | 状态 |
| --- | --- | --- | --- |
| 08 · 定制品牌主题、明暗切换与 `styles.toml` | [08_theming_and_branding.md](08_theming_and_branding.md) | 覆盖层级选型（实例 `set_override` → 配方规则 → `styles.toml` → 自定义 `ThemeSchemeFamily`）、双槽亮/暗主题族、`ThemeContrastPolicy` 对比度把关，以及语义 Token 与作者显式色的分界 | 🟡 骨架就绪 |
| 09 · 管理图片/字体资源与 `nanres` 发布打包 | [09_resources_fonts_and_packaging.md](09_resources_fonts_and_packaging.md) | 开发期目录挂载 vs 发布期 `nanres` 包、`nanres keys` 生成编译期常量头、[`Image`](../components/image.md) 同步/异步加载与 `TextureCache` 复用、`register_font_family` 与 `portable_stage` 可重定位发布 | 🟡 骨架就绪 |
| 10 · 编写可复用的自定义组件 | [10_custom_widgets.md](10_custom_widgets.md) | 组合函数 vs 继承 `NanControl` 的边界、`on_measure`/`on_layout`/`on_draw`/`on_input` 最小契约、接入 `ThemeManager`、特化 `ComponentTraits` 接入 `ui.make<T>()` 与补齐无障碍 `semantics_properties()` | 🟡 骨架就绪 |
| 11 · 性能诊断与常见排错清单（进阶） | [11_troubleshooting_and_performance.md](11_troubleshooting_and_performance.md) | `NANDINA_PAGE_TIMING` 切页剖析、布局震荡与无谓文本整形排查、虚拟化视口未约束导致全量物化、回调悬垂/`weak_ptr` 防引用环、高 DPI 与低功耗重绘注意项 | 🟡 骨架就绪 |

### 四、综合实战案例（轻量代表性作品）

> 每个案例串接多个子系统，聚焦需求拆解、界面结构、状态设计与关键代码片段；完整可运行工程放在 `NandinaExample` 中，后续可继续在 `NandinaExample` 扩展中等规模业务应用。

| 案例 | 文档 | 串联能力 | 状态 |
| --- | --- | --- | --- |
| 案例 1 · 用户登录与注册页 | [case_auth_flow.md](case_auth_flow.md) | [`Card`](../components/card.md) + [`Tabs`](../components/tabs.md) + [`TextField`](../components/text_field.md)（密码/校验） + [`Checkbox`](../components/checkbox.md) + [`Button`](../components/button.md)/[`Spinner`](../components/spinner.md) + [`Alert`](../components/alert.md) + `AsyncScope` 模拟异步鉴权与路由跳转 | 🟡 骨架就绪 |
| 案例 2 · 连连看小游戏 | [case_link_game.md](case_link_game.md) | `Grid` 棋盘 + [`AspectRatio`](../components/aspect_ratio.md) + [`PointerArea`](../components/pointer_and_gesture_areas.md) + [`ProgressBar`](../components/progress_bar.md)（`on_process(dt)` 倒计时） + 计分/连击 `Signal` + `visual::scale`/`opacity` 消除动效 + [`Dialog`](../components/dialog.md) 结算 + `Stack` 自定义 `NanControl` 折线路径绘制 | 🟡 骨架就绪 |
| 案例 3 · 桌面应用设置中心 | [case_settings_center.md](case_settings_center.md) | 分组导航 + [`Switch`](../components/switch.md) / [`Slider`](../components/slider.md) / [`Select`](../components/select.md) / [`RadioButton`](../components/radio_button.md) + 实时切换亮暗主题/主题族/字体缩放 + 脏检测与未保存离开 [`AlertDialog`](../components/alert_dialog.md) 确认 | 🟡 骨架就绪 |
| 案例 4 · 任务管理工作台 | [case_task_workbench.md](case_task_workbench.md) | [`TextField`](../components/text_field.md) + [`Chip`](../components/chip.md) 筛选 + [`DataTable`](../components/data_table.md)（排序/整行选/自定义委托） + 右侧 [`Sheet`](../components/sheet.md) 详情编辑 + [`CommandPalette`](../components/command_palette.md) 快捷指令 | 🟡 骨架就绪 |

---

## 建议编写顺序

1. **第一梯队（构建真实应用最高频）**：`01 表单与校验`、`02 桌面端版式`、`04 大数据视图`、`06 异步与加载反馈`、`09 资源与 nanres 打包`，配 `案例 1 登录注册页`；
2. **第二梯队（完整桌面产品体验）**：`03 浮层与菜单`、`05 多页面架构`、`08 主题定制`，配 `案例 2 连连看小游戏` 与 `案例 3 设置中心`；
3. **第三梯队（进阶与深度扩展）**：`07 动效`、`10 自定义组件`、`11 性能与排错`，配 `案例 4 任务管理工作台`。

## 写作约定

- 按**读者要达成的任务**命名篇目，不按框架内部模块命名；
- 示例必须基于冻结后的 1.0 `public` API，可编译、可运行；
- 每篇专题必写**「什么时候不要这样做」**一节，给出反例与替代方案；
- 单个组件的参数细节直接链接到 [`components/`](../components/README.md)，底层原理链接到 [`references/`](../references/README.md)，不在本目录重复抄写。
