# 案例：任务管理工作台

面向高密度日常办公的任务管理工作台，组合了关键词搜索、状态筛选与可移除 [`Chip`](../components/chip.md)、可排序虚拟化 [`DataTable`](../components/data_table.md)（含自定义状态徽章列）、空结果 [`EmptyState`](../components/empty_state.md)、右侧 [`Sheet`](../components/sheet.md) 详情编辑抽屉，以及 [`CommandPalette`](../components/command_palette.md) 快捷指令面板。建议读完 [03 · 浮层](03_overlays_and_menus.md) 与 [04 · 数据视图](04_data_views.md) 后动手。

## 目标与能力清单

| 维度 | 使用的 NandinaUI 能力 |
| --- | --- |
| 布局与容器 | `Column`、`Row`、`Wrap`、`Expanded`（给 `DataTable` 提供有限视口高度）、[`EmptyState`](../components/empty_state.md) |
| 搜索与筛选 | [`TextField`](../components/text_field.md)、[`Button`](../components/button.md)、[`Chip`](../components/chip.md)（可移除激活筛选标签） |
| 数据视图 | [`DataTable`](../components/data_table.md)（`SelectionMode::single` + `SelectionBehavior::rows`、`set_local_sort`）、`TypedRowModelBase`、`TypedItemDelegate` |
| 浮层与指令 | [`Sheet`](../components/sheet.md)（`SheetSide::right`、`extent = 400`）、[`CommandPalette`](../components/command_palette.md)（分组 `MenuItem` 命令集） |

## 界面结构与状态设计

```text
Column (工作台整页)
├── Row (顶栏：标题 + 匹配数 + "命令面板" Button + "+ 新建任务" Button)
├── Row (筛选栏：搜索 TextField + 状态筛选按钮组 + [激活态] 可移除 Chip + 重置)
├── Expanded (数据主区：严格提供有限高度)
│   └── [is_empty ? EmptyState : DataTable]
├── Sheet (右侧 400px 抽屉：标题 / 状态 Select / 备注 TextArea + 取消 / 保存)
└── CommandPalette (新建任务 / 快速筛选 / 切换亮暗主题)
```

## 核心实现拆解

### 1. 支持筛选与精准原地刷新的 `TaskRowModel`

保留全量任务列表 `all_` 与当前过滤索引 `visible_`，并绑定稳定业务 ID 作为 `RowId`。当右侧 `Sheet` 保存修改时：若该行仍匹配当前筛选，只发 `notify_data_changed({row, row + 1})` 保留滚动位置；若状态变了不再匹配当前筛选，则重算 `visible_` 并 `notify_reset()`：

```cpp
void update_task(widget::RowId id, std::string title, std::string status, std::string notes) {
    for (auto& item : all_) {
        if (item.id == id.value) {
            item.title = std::move(title);
            item.status = std::move(status);
            item.notes = std::move(notes);
            break;
        }
    }
    for (std::size_t row = 0; row < visible_.size(); ++row) {
        const auto& item = all_.at(visible_[row]);
        if (item.id == id.value) {
            if (matches(item)) {
                notify_data_changed(widget::RowRange{row, row + 1});
                return;
            }
            break;
        }
    }
    rebuild_filter();
    notify_reset();
}
```

### 2. 选中行联动右侧 `Sheet` 编辑回写

监听 `DataTable::set_on_selection_changed(...)`，读取稳定 `RowId`，在 `reactive::batch(...)` 内填充草稿信号并打开抽屉：

```cpp
table->set_on_selection_changed([table_weak, open_editor] {
    if (const auto t = table_weak.lock()) {
        const auto rows = t->selected_rows();
        if (!rows.empty()) {
            open_editor(rows.front());
        }
    }
});

// Sheet 内部绑定草稿信号（注意第一个参数为 SheetSide）：
auto sheet = ui.make<widget::Sheet>(widget::SheetSide::right, "编辑任务详情").build();
sheet->set_extent(400.0F);
```

### 3. `CommandPalette` 分组快捷指令

用 `MenuItemKind::label` 分组与 `MenuItemKind::separator` 组织工作台命令，在 `set_on_select` 中统一分发新建任务、快速筛选与切换暗色模式：

```cpp
const std::vector<widget::MenuItem> commands{
    {.id = "grp_task", .label = "任务操作", .kind = widget::MenuItemKind::label},
    {.id = "new_task", .label = "新建任务并打开详情编辑", .shortcut = "Ctrl+N"},
    {.id = "filter_doing", .label = "筛选：只看进行中"},
    {.id = "sep", .kind = widget::MenuItemKind::separator},
    {.id = "toggle_dark", .label = "切换亮色 / 暗色模式"},
};
auto palette = ui.make<widget::CommandPalette>(commands, "搜索工作台命令…").build();
```

## 实战踩坑与优化要点

- **`DataTable` 必须包在 `ui.expanded(...)` 或固定高度容器内**：绝不要放进外层 `ScrollView`，否则失去虚拟化窗口上限。
- **区分 `notify_data_changed` 与 `notify_reset`**：原地改字段用前者保持滚动条与选行稳定；筛选或新增行用后者完整对账。
- **`Chip` 的核心语义是“可移除的激活标签”**：点击切换状态用 `Button`（`tonal`/`ghost`）或 `ToggleGroup`，把当前生效筛选条件展示为带关闭按钮的 `Chip`，交互更清晰。

## 完整可运行工程

- 源码：[`guides/case_task_workbench/main.cpp`](https://github.com/CvRain/NandinaExample/tree/main/guides/case_task_workbench)
- 本地编译运行：

```bash
meson compile -C buildDir case_task_workbench
./buildDir/guides/case_task_workbench/case_task_workbench
```

- 关联指南：[03 · 组织浮层、弹窗与菜单交互](03_overlays_and_menus.md)、[04 · 构建高性能数据列表、表格与树](04_data_views.md)、[11 · 性能诊断与常见排错清单](11_troubleshooting_and_performance.md)
- 原理参考：[布局与尺寸模型](../references/layout_and_constraints.md)、[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)
