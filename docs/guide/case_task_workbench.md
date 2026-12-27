# 案例：任务管理工作台

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与结构提要；示例程序与正文由维护者补充后协作完善。

<!-- TODO: 一句话介绍成品效果：一个面向高密度日常办公的任务管理工作台，融合搜索框与标签筛选、可排序虚拟化数据表格、右侧贴边详情编辑抽屉，以及 Ctrl/Cmd+K 快捷命令面板。建议读完 03 浮层、04 数据视图与 05 架构专题后动手。 -->

<!-- TODO: 可选成品截图（支持 <picture> 亮/暗切换）。 -->

## 目标与能力清单

| 维度 | 使用的 NandinaUI 能力 |
| --- | --- |
| 布局与容器 | `Column`、`Row`、`Wrap`（筛选标签区）、`Expanded`（给表格提供有限视口高度）、[`EmptyState`](../components/empty_state.md) |
| 搜索与筛选 | [`TextField`](../components/text_field.md)（关键字过滤）、[`Chip`](../components/chip.md)（状态/优先级筛选）、[`Button`](../components/button.md)、[`Badge`](../components/badge.md) |
| 数据视图 | [`DataTable`](../components/data_table.md)（`SelectionMode::single` + `SelectionBehavior::rows`、列排序 `SortSpec`）、`TypedRowModelBase`、`DataTableColumn`、`TypedItemDelegate` / `TextItemDelegate` |
| 浮层与快捷操作 | [`Sheet`](../components/sheet.md)（`SheetSide::right` 右侧详情编辑抽屉）、[`CommandPalette`](../components/command_palette.md)（`MenuItem` 命令集、`Ctrl/Cmd+K` 唤起） |

## 界面结构与状态设计

```text
Column (工作台整页)
├── Row (顶部工具栏：标题 + 新建任务 Button + "命令面板 Ctrl+K" Button)
├── Row (筛选栏：搜索 TextField + Wrap[状态 Chip 组] + 清除筛选 Button)
├── Expanded (数据主区：严格提供有限高度供 DataTable 虚拟化)
│   └── DataTable (过滤后的 TaskRowModel：标题 / 状态Badge委托 / 优先级 / 截止日)
│       └── [空结果时切换展示] EmptyState ("没有匹配的任务" + 重置按钮)
├── Sheet (SheetSide::right, extent = 420：选中任务的标题/状态/备注编辑表单 + 保存/删除 footer)
└── CommandPalette (全局动作：新建任务 / 切换状态筛选 / 打开设置 / 切换亮暗主题)
```

- **核心状态流**：
  - 源数据 `TaskStore`（完整任务列表，每条具备稳定 `RowId`）
  - 筛选信号：`search_query`、`active_status_filter`、`selected_task_id`
  - `TaskRowModel` 继承 `TypedRowModelBase<TaskRowModel>`：过滤条件变化时重建可见索引并调用 `notify_reset()`；仅在 `Sheet` 内修改单条任务属性时精确调用 `notify_data_changed({row, row + 1})`

## 核心实现拆解

### 1. `TaskRowModel` 与自定义 `TypedItemDelegate` 状态列

- 继承 `widget::TypedRowModelBase<TaskRowModel>`，以任务业务 ID 作为稳定 `widget::RowId`（排序、筛选或原地更新后选中态不会漂移）
- 配置 `std::vector<widget::DataTableColumn>`：
  - 普通文本列直接使用 `widget::TextItemDelegate`
  - 状态/优先级列实现 `widget::TypedItemDelegate<TaskRowModel>`：在 `create_typed()` 中创建含 [`Badge`](../components/badge.md) 的单元节点，在 `update_typed()` 中仅更新文本、变体与 `ItemState::{selected, current}` 视觉态
- 为标题、优先级、截止日期列配置本地排序比较器（`SortSpec`），交由 `DataTable` 原生表头点击切换升降序

<!-- TODO: 补充 TaskRowModel 与 StatusBadgeDelegate（TypedItemDelegate）的代码切片。 -->

### 2. 搜索、[`Chip`](../components/chip.md) 筛选与右侧 [`Sheet`](../components/sheet.md) 详情编辑

- 监听搜索 `TextField` 与状态 `Chip` 选中变更，刷新 `TaskRowModel` 的过滤索引；过滤后行数为 0 时显示 [`EmptyState`](../components/empty_state.md)
- 订阅 `DataTable::selection_changed()`（`SelectionBehavior::rows`），取 `selected_rows()` 中的 `RowId` 加载任务草稿并打开 `Sheet`（`SheetSide::right`、`set_extent(420.0F)`）
- `Sheet` 使用语义槽位 `set_header()` / `set_content()` / `set_footer()`：footer 放“取消 / 保存”，保存后写回模型并调用 `notify_data_changed()`，关闭抽屉并还原焦点

<!-- TODO: 补充筛选 Effect、DataTable::selection_changed 联动 Sheet 打开与保存回写代码切片。 -->

### 3. [`CommandPalette`](../components/command_palette.md) 快捷指令与键盘闭环

- 用统一的 `widget::MenuItem`（含 `MenuItemKind::label` 分组、`action` 动作项与 `shortcut` 提示文本）组装工作台命令集（新建任务、按状态筛选、跳转定位、切换主题）
- 在窗口/页面根监听 `Ctrl+K`（或 `Cmd+K`）快捷键打开 `CommandPalette`；在 `on_select` 回调中按条目 `id` 分发动作
- 打开命令面板或右侧 `Sheet` 时依赖内置 `FocusScope` 自动接管与归还焦点，保证全程纯键盘流畅操作

<!-- TODO: 补充 CommandPalette 条目定义、快捷键唤起与动作分发代码切片。 -->

## 实战踩坑与优化要点

- **`DataTable` 外层必须套 `ui.expanded(...)` 或显式有限高度**：切勿把 `DataTable` 直接塞进 `ScrollView`；`DataTable` 自带纵向虚拟化滚动视口，提供有限高度后即使上万条任务也只物化当前可见窗口内的单元格。
- **区分 `notify_data_changed()` 与 `notify_reset()`**：在右侧 `Sheet` 修改任务标题/状态但未改变行集合顺序时，调用 `notify_data_changed({row, row + 1})` 可原地刷新并保留滚动位置与选中态；只有增删行或重算筛选列表时才调用 `notify_reset()`。
- **保持 `RowId` 稳定且绝不用行下标充当身份**：点击表头排序或筛选后行下标会改变；绑定业务主键作为 `RowId`，`Sheet` 保存回写与 `DataTable` 选中状态才不会错位。
- **`TypedItemDelegate::update_typed()` 禁止注册新的 `Effect` 或订阅**：滚动时单元格会被反复复用并频繁调用 `update_typed()`，任何一次性绑定只应放在 `create_typed()` 中。

## 完整可运行工程

- 计划同步至 `NandinaExample/task_workbench`（含示例任务生成器、键盘快捷键表、状态过滤与完整 Meson 工程）。
- 关联指南：[03 · 组织浮层、弹窗与菜单交互](03_overlays_and_menus.md)、[04 · 构建高性能数据列表、表格与树](04_data_views.md)、[11 · 性能诊断与常见排错清单](11_troubleshooting_and_performance.md)
- 关联组件：[`DataTable`](../components/data_table.md)、[`Sheet`](../components/sheet.md)、[`CommandPalette`](../components/command_palette.md)、[`Chip`](../components/chip.md)、[`TextField`](../components/text_field.md)、[`EmptyState`](../components/empty_state.md)
- 原理参考：[布局与尺寸模型](../references/layout_and_constraints.md)、[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)
