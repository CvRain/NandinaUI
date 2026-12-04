# 组件开发路线图

NandinaUI 不以逐项复制其他组件库为目标。[shadcn/ui Components](https://ui.shadcn.com/docs/components)、Qt、Angular 等项目用于帮助识别常见需求，但组件是否进入核心库取决于桌面应用价值、可复用性和现有基础设施。

## 当前判断

2026-10-20：此文的阶段号是组件依赖顺序，不是全项目排期。默认后端的混合、生产 SDF（填充/
描边/圆）已完成并验收；图片解码与输入仍在[开发路线](development_roadmap.md)的 P1/P3。
不把新增组件数量作为这一阶段的完成指标。


作者 DSL 与文本测量的 D6 方向已接受：P4.1a 盒内对齐与两轴作者入口、P4.1 文本作者/绑定、
P4.6 排版尺度与语义 role 指标已交付；剩余样式 reset、完整测量契约与 Section/组合入口待审阅。
进入 Section 或扩充布局工厂之前，先把 Label 的推荐属性表、跨组件 part 规则，以及有限宽度下
文字自然长高的测量协议落到测试和 showcase；具体分期见
[作者 DSL、文本能力与内容测量](authoring_dsl_and_content_measurement.md)。

项目已经拥有一套可运行的内容、输入、布局、主题和响应式基础。阶段 1 的定位、关闭与焦点设施已经落地，阶段 2 的 Tooltip、Select 与 Dialog 也全部接入，因此「每个浮层组件各自处理定位与关闭」的重复逻辑已经消除。

阶段 1 的基础设施已全部落地：roving focus / typeahead（`widget::RovingFocus`，接入
`RadioGroup` / `Tabs` / `Select` / `ToggleGroup`，见 [选择与导航的键盘模型](../components/selection_and_navigation.md)）、
嵌套浮层的父子关闭关系（`OverlayOptions::parent` + `OverlayCloseReason`，`Select` / `Tooltip` 已接入），
键码常量也收敛到单一定义处。

阶段 4 的 Popover、DropdownMenu、Combobox、CommandPalette 与 HoverCard 均已落地。D1 的鼠标/键盘焦点提示与文本输入会话已接入（P3.2/P3.3a），预编辑与密码用途显示已落地（P3.3b1）；caret 区域与真实 IME/软键盘/候选窗验收归 P3.3b2b。P4.1/P4.1b 代码批次、D2 作者颜色入口（步骤 4b）与 P4.2a 数据依据均已交付；P4.1b Surface/Card 与 P4.2b 静态 Table 的 Showcase 视觉验收已于 2026-11-13 完成（B2a/B2b，新页面 + 双平台 CPU/SDF golden），仅 Theme Shell 页另排。旧源码入口退出已有阶段成果，Anchors 剩余空间测量仍需独立设计；具体进度与后续排序见[项目进度与下一步](project_status.md)。

## 阶段 0：稳定公共边界

- 使用 [组件公共契约](component_contract.md) 评审新增或重构组件；
- 明确 recommended、experimental 与 internal API；
- 统一值组件的 setter、callback、reactive event 和 Signal 绑定；
- 统一 disabled、read-only、invalid、focus 和语义行为；
- 让 Getting Started 只依赖 recommended API。

完成标准：新增组件可以套用统一检查表，而不是重新决定一遍命名和生命周期。

## 阶段 1：浮层基础设施

当前进度：`OverlayHost` / portal、`AnchoredPositioner`、窗口服务接入、关闭和焦点能力均已完成基础实现。

优先实现内部能力，而不是立即增加多个公开控件：

- `OverlayHost` / portal：将浮层托管到顶层，避免父级裁剪（内部基础已完成）；
- `AnchoredPositioner`：anchor、placement、alignment、offset、flip 和 shift（已完成）；
- `DismissLayer`：点击外部、Escape、模态阻断与关闭原因（基础已完成）；
- `FocusScope`：焦点限制、初始焦点和关闭后的焦点恢复（基础已完成）；
- 嵌套浮层父子关闭：`OverlayOptions::parent` 声明从属关系，父层关闭时先递归关闭后代并带上
  `OverlayCloseReason::parent`（已完成，`Select` / `Tooltip` 接入）；
- roving focus/typeahead：菜单和列表选择的键盘导航（已完成：`RovingFocus`，显式移动模型
  `focus_and_selection` / `focus_only` / `selection_only` 与键码无关的 `step()`，含 Home/End
  与 typeahead；RTL 极性列为已知空白）。

完成标准：嵌套浮层、窗口边缘定位、Escape、点击外部与焦点恢复具有独立测试。

## 阶段 2：迁移已有浮层组件（已完成）

- Tooltip 使用统一定位和 OverlayHost（已完成，原有 API 与 detached 绘制保持兼容）；
- Select popup 使用统一定位、外部关闭和 OverlayHost（已完成，保留无窗口上下文下的 detached 行为）；
- Dialog 使用 FocusScope、DismissLayer 和命名槽位（已完成，保留无窗口上下文下的树内模态回退）；
- 保持已有应用层构建方式兼容，内部实现迁移不要求教程改写。

三个组件的迁移都已完成。阶段 1 的基础设施至此全部落地：roving focus / typeahead（`Select` 的
弹出列表同时获得了 Home/End 与 typeahead）与嵌套浮层的父子关闭关系均已接入，阶段 1 不再有遗留项。

## 阶段 3：高频基础组件

推荐顺序：

1. `Spinner`、`Skeleton`、`EmptyState`；
2. `Alert`（已完成）与基于 Dialog 语义约束的 `AlertDialog`（已完成：组合 `Dialog` 并固定
   `dismissible=false` 与 `alertdialog` role；描述与确认文案为必填；契约测试
   `tests/alert_dialog_tests.cpp`）；
3. `Toggle`、`ToggleGroup`、`ButtonGroup`（均已完成）；
4. `TextArea`（已完成），与 TextField 共享 EditableText primitive；
5. `Breadcrumb` 与 `Pagination`（均已完成）。

这些组件能补齐常见应用页面，同时不会引入庞大的新子系统。

## 阶段 4：菜单与选择组件族

已完成。五项公共依赖已落地，后续组件直接消费它们：

- 统一 MenuItem model（`nandina/widget/menu_item.hpp`，规则见
  [菜单族条目模型](menu_model.md)，契约测试 `tests/menu_item_tests.cpp`）；
- `Popover` 浮层基座（锚定、外部关闭、焦点作用域、内容为任意控件；契约测试
  `tests/popover_tests.cpp`），菜单族把它当作自己的浮层表面；
- `DropdownMenu`（动作 / 勾选 / 单选条目，键盘漫游、typeahead 与无障碍语义；契约测试
  `tests/dropdown_menu_tests.cpp`；playground 有「菜单与下拉」演示页）；
- `DropdownMenu` 递归子菜单（悬停与 Right/Left/Escape、父子浮层关闭、焦点返回、父层点击
  穿透及子层选择状态回写均已覆盖测试）；
- `ContextMenu`（右键 / 菜单键 / Shift+F10 在指针处打开；包装 `DropdownMenu`，自身只负责
  目标槽位与调用策略；契约测试 `tests/context_menu_tests.cpp`）；
- `Combobox`（组合 `TextField` + `Popover`，输入即筛选、方向键漫游、Enter 选中、自由文本可选；
  契约测试 `tests/combobox_tests.cpp`；playground 有演示单元）；
- `CommandPalette`（模态命令面板：内嵌 `TextField` + 同一份 `MenuItem` 模型与 `MenuSelection`；
  过滤保留分组结构、超上限只截断并如实提示；契约测试 `tests/command_palette_tests.cpp`）；
- `HoverCard`（悬停触发的卡片，内容可交互：双延迟状态机、指针可移入内容区、不抢焦点、
  不自带 `DismissLayer`；契约测试 `tests/hover_card_tests.cpp`）。

阶段 4 的组件清单已全部落地。

这一阶段应复用统一 MenuItem model、roving focus、typeahead 和 selection model，避免每个组件定义不同的选项结构。

## 阶段 5：信息组织与数据展示

- `Accordion`（批 7，experimental，已实现）：组合 `Collapsible` 的 single/multiple、
  Up/Down/Home/End 漫游、section 身份与静默程序状态；契约见
  [折叠内容组件](disclosure_components.md) §7；`Collapsible` 已随 `095336b` 提交，
  **Showcase 视觉验收已于 2026-11-13 完成**
  （双平台 CPU+SDF 8 条新基线批准，见 [折叠内容组件契约](disclosure_components.md)）；
- `Sheet`（批 8，experimental，已实现）：四边停靠（`SheetSide { top, right, bottom, left }`，
  默认 `right`）模态抽屉面板，桌面端统一覆盖 Sheet 与 Drawer 场景；复用 `OverlayHost` /
  `DismissLayer` / `FocusScope` 与 `DialogRecipe`（默认直角贴边），提供 `header`（或
  `set_title`/`set_description`）/ `content` / `footer`（贴底）三槽位与 `set_extent(float)`；
  契约见 [Dialog 与 Sheet 契约](dialog_migration.md#sheet贴边模态抽屉v1)；
- `AspectRatio` 与 `Resizable`（批 9，experimental，已实现）：
  - `AspectRatio`：单子项固定宽高比容器（`ratio = width / height`），在 `on_layout()` 内吸收父容器紧槽位并按 `LayoutAlignment` 将子控件布局于最大内接 `ratio` 矩形中，同时提供 `ui.aspect_ratio(...)` 布局简写与 `ComponentTraits<AspectRatio>`；
  - `Resizable`：双栏（`first` / `second`）比例驱动可调分割容器（`LayoutAxis::horizontal` / `vertical`，三栏通过嵌套组合），带 `min_first_extent` / `min_second_extent` 钳制与窄容器回退、指针拖拽（记录抓取偏移无跳变）、双击分隔条重置 `default_ratio`、键盘 `Left`/`Right`/`Up`/`Down`/`Home`/`End` 调节与无障碍 `Role::slider` 语义，直接复用语义色不新增配方，同时提供 `ui.resizable(...)` 简写与 `ComponentTraits<Resizable>`（含 `Signal<float>` 双向绑定）；
  - 契约与实现记录见 [D6 §20](authoring_dsl_and_content_measurement.md#20-批-9aspectratio-与-resizable-容器2026-11-23)；
- 静态 `Table`（P4.2b 代码于 2026-11-05 复核完成，**Showcase 视觉验收已于 2026-11-13 完成**；
  当前保持 experimental，是否进入推荐级待组件契约评审；契约见
  [数据组件：选择模型与虚拟化依据](data_components_and_virtualization.md) §8）；
- `DataTable`/新 `ListView`：**2026-11-15 契约 v3.1 定稿；1A、1B、2A、2B、3a、3b①、3b② 均已提交；3b③ DataTable 公共导出已完成并提交（2026-11-18）；批 4 `BuildContext::for_each()` 改 `ForEach` 直接实现已完成并提交（2026-11-19，`03783cf`）；批 5 新虚拟化 `ListView` + notebook 迁移 + 旧 `ListView` 退役已完成并提交（2026-11-19，`e96542f`）；批 6 `VirtualListView` 退役 + TreeView v1 已完成（2026-11-19，实现 + 验证）**
  （[数据组件 §9](data_components_and_virtualization.md#9-p42d-数据视图契约datatable-与-listviewv31-定稿)）：
  非模板组件 + `IRowModel` + `DataTableColumn` + `IItemDelegate` + 显式选择模型；九个作者/
  组件头已迁入正式 `widget/` 路径并标 experimental，`ItemHost` 保持 internal；新 `ListView`、
  TreeView v1、Accordion v1、Sheet v1、AspectRatio v1 与 Resizable v1 均已交付。

## 暂不进入核心优先级

Chart、Calendar、DatePicker、Carousel、Sidebar、Questionnaire、Message、Bubble 和 Attachment 更适合作为后续 recipes、扩展包或独立子系统。它们不应阻塞核心组件契约和浮层基础设施。

## 新增组件时

机制（改哪些文件、四步同步清单、什么时候不需要配方）见 [新增一个组件](adding_a_component.md)；
质量标准见 [组件公共契约](component_contract.md)。

## 每个阶段的交付要求

- 公开头文件与 ComponentTraits；
- 语义状态和键盘行为说明；
- 主题 recipe 与实例覆盖路径；
- 针对组件契约的测试；
- `docs/components/` 中的使用参考；
- 若建立新的跨组件规则，同步更新 `docs/engineering/`。
