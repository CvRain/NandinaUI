# Guide：场景实战与综合案例

[`getting_started/`](../getting_started/README.md) 带你跑通第一个多页桌面应用；本目录解决**入门之后**的问题——面向真实开发场景，提供**可直接复制到项目里使用的代码切片**，并通过 4 个综合实战案例串联完整交互闭环。

## 与其他目录的分工

| 目录 | 定位 | 面向读者 | 阅读时机 |
| --- | --- | --- | --- |
| [`getting_started/`](../getting_started/README.md) | 入门教程 | 初次使用者 | 第一次接触 NandinaUI，循序渐进跑通基础应用（已 8/8 完成） |
| **`guide/`（本目录）** | **场景实战与案例** | 应用开发者 | 已经能跑起来，要直接落地表单、数据视图、浮层、异步、打包等具体任务（已 16/16 完成） |
| [`components/`](../components/README.md) | 组件手册 | 应用开发者 | 查阅单个组件与布局容器的 API、配图、交互与配方（已 47/47 完成） |
| [`references/`](../references/README.md) | 概念与机制手册 | 应用开发者 | 系统查阅布局算法、信号图、设计系统、窗口生命周期等底层原理（已 8/8 完成） |
| [`engineering/`](../engineering/README.md) | 工程契约 | 框架维护者 | 内部架构决策、路线图、验收记录与门禁（非应用开发教程） |

> 配合外部示例仓库：本目录聚焦简洁、可直接复制的核心代码切片；所有较长或多文件可运行工程已同步收录在 [`NandinaExample/guides/`](https://github.com/CvRain/NandinaExample/tree/main/guides) 中，可直接编译运行。

---

## 高频操作速查（可直接复制）

> 如果你已经熟悉基础流程，只想快速找一段干净代码直接复制（切亮/暗色、切内置主题族、导入本地图片与字体、弹出弹窗/抽屉、后台线程回写 UI、组件选型防混用），直接看这里：

| 篇目 | 文档 | 核心内容 | 状态 |
| --- | --- | --- | --- |
| 00 · 高频操作速查（Quick Recipes） | [00_quick_recipes.md](00_quick_recipes.md) | 亮暗/主题族切换、`mount_directory` 与 `Image`/自定义字体、居中限宽与 `Grid`、`Dialog`/`AlertDialog`/`Sheet`、路由与 `AsyncScope`，以及高频组件选型防混用速查表 | ✅ 完成 |

---

## 专题实战目录（11 篇专题 + 4 篇案例 ✅）

### 一、界面组合与交互实战

| 篇目 | 文档 | 核心内容与关联组件 | 状态 |
| --- | --- | --- | --- |
| 01 · 构建响应式表单与实时校验 | [01_forms_and_validation.md](01_forms_and_validation.md) | 组合 [`TextField`](../components/text_field.md) / [`TextArea`](../components/text_area.md) / [`Select`](../components/select.md) / [`Combobox`](../components/combobox.md) / [`Checkbox`](../components/checkbox.md) / [`Switch`](../components/switch.md) / [`RadioButton`](../components/radio_button.md)；`Signal` 双向绑定、`Computed` 派生校验态、`invalid`/`read_only`/`password`、回车提交与错误聚焦 | ✅ 完成 |
| 02 · 搭建常见桌面端页面版式 | [02_desktop_layouts.md](02_desktop_layouts.md) | 三栏工作台（[`Resizable`](../components/resizable.md) + 侧栏）、居中弹性阅读列（`.max_width(...)`）、卡片与媒体网格（[`Card`](../components/card.md) / [`AspectRatio`](../components/aspect_ratio.md) / [`布局容器`](../components/layout_containers.md)）、`AnchorCanvas` 角标叠层，以及 `fill` vs `ui.expanded` 等高频排错 | ✅ 完成 |
| 03 · 组织浮层、弹窗与菜单交互 | [03_overlays_and_menus.md](03_overlays_and_menus.md) | 浮层家族 9 组件选型决策（[`Dialog`](../components/dialog.md) / [`AlertDialog`](../components/alert_dialog.md) / [`Sheet`](../components/sheet.md) / [`Popover`](../components/popover.md) / [`DropdownMenu`](../components/dropdown_menu.md) / [`ContextMenu`](../components/context_menu.md) / [`CommandPalette`](../components/command_palette.md) / [`HoverCard`](../components/hover_card.md) / [`Tooltip`](../components/tooltip.md)）、弹窗内嵌套下拉与回调所有权安全 | ✅ 完成 |
| 04 · 构建高性能数据列表、表格与树 | [04_data_views.md](04_data_views.md) | 从 [`Table`](../components/table.md) 升级到 [`DataTable`](../components/data_table.md) / [`ListView`](../components/list_view.md) / [`TreeView`](../components/tree_view.md)；`TypedRowModelBase`/`TypedTreeModelBase` 稳定 `RowId`、`notify_data_changed` vs `notify_reset`、本地/外部排序、自定义 `TypedItemDelegate` 与整行选择 | ✅ 完成 |

### 二、应用架构、异步与动效

| 篇目 | 文档 | 核心内容与关联组件 | 状态 |
| --- | --- | --- | --- |
| 05 · 组织多页面应用与状态分层 | [05_app_architecture_and_routing.md](05_app_architecture_and_routing.md) | 模块化 `Routes::add(...)` 与 `nav_group` 侧栏分组、`set_shell` 常驻外壳、状态分层（局部 `Signal` / 强类型路由参数 / `NanStore`），以及用 `PageContext::defer_section` 优化重页面切换首帧 | ✅ 完成 |
| 06 · 异步任务、后台线程与加载反馈 | [06_async_and_loading_states.md](06_async_and_loading_states.md) | `BackgroundExecutor` + `UiDispatcher` 线程边界、`AsyncScope` 页面离场自动取消，以及 [`Skeleton`](../components/skeleton.md) / [`Spinner`](../components/spinner.md) / [`ProgressBar`](../components/progress_bar.md) / [`EmptyState`](../components/empty_state.md) / [`Alert`](../components/alert.md) 四态加载闭环 | ✅ 完成 |
| 07 · 添加过渡动画并尊重减弱动效偏好 | [07_motion_and_reduced_motion.md](07_motion_and_reduced_motion.md) | 声明式 `.behavior(...)` / `.spring(...)` 与动画组 `.group(...)`、推荐动效路径（`visual::scale` / `opacity` / `translate` / `container.*`）、避免逐帧动画 `font_size` 与响应 `reduced_motion` | ✅ 完成 |

### 三、视觉定制、打包分发与扩展

| 篇目 | 文档 | 核心内容与关联组件 | 状态 |
| --- | --- | --- | --- |
| 08 · 定制品牌主题、明暗切换与 `styles.toml` | [08_theming_and_branding.md](08_theming_and_branding.md) | 覆盖层级选型（实例 `set_override` → `styles.toml` → 自定义 `ThemeSchemeFamily`）、双槽亮/暗主题族 `register_family_pair`、`ThemeContrastPolicy` 对比度把关 | ✅ 完成 |
| 09 · 管理图片/字体资源与 `nanres` 发布打包 | [09_resources_fonts_and_packaging.md](09_resources_fonts_and_packaging.md) | 开发期 `mount_directory` vs 发布期 `nanres` 包、`nanres keys` 编译期键头、[`Image`](../components/image.md) 异步加载与预取、`register_font_family` 与 `portable_stage.py` 可重定位发布 | ✅ 完成 |
| 10 · 编写可复用的自定义组件 | [10_custom_widgets.md](10_custom_widgets.md) | 组合函数 vs 继承 `NanControl`、`on_measure`/`on_draw`/`on_input` 最小契约、接入 `ThemeManager`、特化 `ComponentTraits<T>` 接入 `ui.make<T>()` 与补齐无障碍 `semantics_properties()` | ✅ 完成 |
| 11 · 性能诊断与常见排错清单（进阶） | [11_troubleshooting_and_performance.md](11_troubleshooting_and_performance.md) | `NANDINA_PAGE_TIMING` 切页剖析、虚拟化视口未约束排查、回调悬垂/`weak_ptr` 防引用环、高 DPI 与 `FrameMode::on_demand` 低功耗排查 | ✅ 完成 |

### 四、综合实战案例（配套可运行工程）

> 每个案例聚焦界面结构、状态设计与核心代码切片；完整可运行工程均位于 [`NandinaExample/guides/`](https://github.com/CvRain/NandinaExample/tree/main/guides)。

| 案例 | 文档 | 串联能力 | 状态 |
| --- | --- | --- | --- |
| 案例 1 · 用户登录与注册页 | [case_auth_flow.md](case_auth_flow.md) | [`Card`](../components/card.md) + [`Tabs`](../components/tabs.md) + [`TextField`](../components/text_field.md)（密码/校验） + [`Checkbox`](../components/checkbox.md) + [`Spinner`](../components/spinner.md) + [`Alert`](../components/alert.md) + `AsyncScope` 异步鉴权与路由跳转 | ✅ 完成 |
| 案例 2 · 连连看小游戏 | [case_link_game.md](case_link_game.md) | `Grid` 棋盘 + [`AspectRatio`](../components/aspect_ratio.md) + [`PointerArea`](../components/pointer_and_gesture_areas.md) + [`ProgressBar`](../components/progress_bar.md)（`on_process(dt)` 倒计时） + `visual::scale`/`opacity` 消除动效 + [`Dialog`](../components/dialog.md) 结算 + `Stack` 自定义折线绘制层 | ✅ 完成 |
| 案例 3 · 桌面应用设置中心 | [case_settings_center.md](case_settings_center.md) | 双栏分组导航 + [`Switch`](../components/switch.md) / [`Slider`](../components/slider.md) / [`Select`](../components/select.md) / [`RadioButton`](../components/radio_button.md) + 实时切换主题族/亮暗/文字缩放/动效 + 脏检测与未保存 [`AlertDialog`](../components/alert_dialog.md) 回滚 | ✅ 完成 |
| 案例 4 · 任务管理工作台 | [case_task_workbench.md](case_task_workbench.md) | [`TextField`](../components/text_field.md) + 可移除 [`Chip`](../components/chip.md) 筛选 + [`DataTable`](../components/data_table.md)（排序/整行选/徽章委托） + 右侧 [`Sheet`](../components/sheet.md) 详情编辑 + [`CommandPalette`](../components/command_palette.md) 快捷指令 | ✅ 完成 |

---

## 写作约定

- 按**读者要达成的任务**命名篇目，不按框架内部模块命名；
- 示例均基于冻结后的 1.0 `public` API，已在 `NandinaExample` 编译验证；
- 每篇专题均包含**「什么时候不要这样做」**反例与替代方案；
- 单个组件的参数细节直接链接到 [`components/`](../components/README.md)，底层原理链接到 [`references/`](../references/README.md)。
