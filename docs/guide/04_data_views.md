# 构建高性能数据列表、表格与树

展示几十条静态数据时，用 [`Table`](../components/table.md) 或 `ui.for_each(...)` 最省事；一旦面对成百上千行日志、任务表或目录树，就需要虚拟化数据视图（[`DataTable`](../components/data_table.md)、[`ListView`](../components/list_view.md)、[`TreeView`](../components/tree_view.md)），它们只物化当前可见视口内的行和单元格。

## 你会学到

- 继承 `TypedRowModelBase` / `TypedTreeModelBase` 提供稳定 `RowId` 与精准变更通知。
- 为 `DataTable` 配置文本列、本地排序（`set_local_sort`）、自定义单元格列与整行选择。
- 编写自定义 `TypedItemDelegate`（遵守 `create_typed` 建节点、`update_typed` 仅原地更新的铁律）。
- 同一份模型在 `DataTable` / `ListView` 间复用，以及用 `TreeView` 展示层级目录。

## 开始之前

- 建议先阅读：[用信号驱动界面更新](../getting_started/6_signal_system.md)、[02 · 搭建常见桌面端页面版式](02_desktop_layouts.md)
- 涉及组件：[`DataTable`](../components/data_table.md)、[`ListView`](../components/list_view.md)、[`TreeView`](../components/tree_view.md)、[`Table`](../components/table.md)
- 原理延伸：[布局与尺寸模型](../references/layout_and_constraints.md)、[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)

---

## 第一步：实现行模型（稳定 `RowId` 与精准通知）

模型继承 `widget::TypedRowModelBase<Derived>`，统一用 `std::shared_ptr` 持有。`row_id(row)` 返回业务主键（**不要返回当前行下标**），修改单行内容调 `notify_data_changed`，增删/重排调 `notify_reset`：

```cpp
#include <nandina/widget/row_model.hpp>

struct ServiceRow {
    std::uint64_t id = 0;
    std::string name;
    std::string status; // "running" | "degraded" | "stopped"
    int latency_ms = 0;
};

class ServiceRowModel final : public nandina::widget::TypedRowModelBase<ServiceRowModel> {
public:
    [[nodiscard]] auto row_count() const noexcept -> std::size_t override {
        return rows_.size();
    }

    [[nodiscard]] auto row_id(const std::size_t row) const -> nandina::widget::RowId override {
        return nandina::widget::RowId{rows_.at(row).id}; // 绑定业务唯一主键
    }

    [[nodiscard]] auto at(const std::size_t row) const -> const ServiceRow& {
        return rows_.at(row);
    }

    // 原地更新字段：不丢滚动位置与选中态
    void update_status(const std::size_t row, std::string next_status) {
        rows_.at(row).status = std::move(next_status);
        notify_data_changed(nandina::widget::RowRange{row, row + 1});
    }

    // 行数或顺序变化：完整对账
    void append(ServiceRow item) {
        rows_.push_back(std::move(item));
        notify_reset();
    }

private:
    std::vector<ServiceRow> rows_;
};
```

---

## 第二步：配置 `DataTable` 列、排序与整行选择

文本列直接用 `widget::text_column<Model>`，需要本地排序时加上 `widget::set_local_sort<Model>`。**务必将 `DataTable` 放进有限高度容器（如 `ui.expanded(...)`）**：

```cpp
#include <nandina/widget/data_table.hpp>

auto name_col = widget::text_column<ServiceRowModel>(
    widget::ColumnId{"name"},
    "节点名称",
    [](const ServiceRowModel& m, std::size_t r) { return m.at(r).name; },
    widget::TableColumn{.flex = 2.0F} // 权重列宽
);
widget::set_local_sort<ServiceRowModel>(
    name_col,
    [](const ServiceRowModel& m, std::size_t a, std::size_t b) {
        return m.at(a).name <=> m.at(b).name;
    }
);

auto latency_col = widget::text_column<ServiceRowModel>(
    widget::ColumnId{"latency"},
    "延迟 (ms)",
    [](const ServiceRowModel& m, std::size_t r) {
        return std::to_string(m.at(r).latency_ms) + " ms";
    },
    widget::TableColumn{.width = 110.0F} // 固定逻辑宽度
);
widget::set_local_sort<ServiceRowModel>(
    latency_col,
    [](const ServiceRowModel& m, std::size_t a, std::size_t b) {
        return m.at(a).latency_ms <=> m.at(b).latency_ms;
    }
);

auto table = widget::DataTable::create(
    ui,
    {name_col, status_col, latency_col},
    widget::SelectionMode::multiple,
    widget::SelectionBehavior::rows
);
table->set_width(scene::fill);
table->set_height(scene::fill);
table->set_model(model);

auto table_weak = std::weak_ptr<widget::DataTable>(table);
table->set_on_selection_changed([table_weak] {
    if (const auto t = table_weak.lock()) {
        const auto selected = t->selected_rows(); // 稳定 RowId 列表
        // 读取选中项...
    }
});

// 放进 ui.expanded(...) 以提供有限视口高度
auto page = ui.column(toolbar, ui.expanded(table))
    .width(scene::fill)
    .height(scene::fill);
```

如果数据需要交给后端或后台线程排序，把列的 `col.sort = widget::SortStrategy::external;` 并监听 `table->set_on_sort_requested(...)`。

---

## 第三步：编写自定义 `TypedItemDelegate` 渲染徽章/复合单元格

继承 `widget::TypedItemDelegate<ModelT>`，在 `create_typed()` 中创建一次单元格控件，在 `update_typed()` 中根据新 `binding` 和 `binding.state.{selected, current}` 原地刷新外观（避免 `dynamic_cast`，兼容 `-fno-rtti` 构建）：

```cpp
class StatusBadgeCell final : public widget::Surface {
public:
    explicit StatusBadgeCell(const widget::BuildContext& ui) : Surface(ui.theme()) {
        set_width(scene::fill);
        set_height(scene::fill);
        set_padding(foundation::NanInsets::symmetric(8.0F, 0.0F));
        badge_ = ui.make<widget::Badge>("").build();
        set_child(
            ui.row(badge_)
                .width(scene::fill)
                .height(scene::fill)
                .cross_alignment(widget::LayoutAlignment::center)
                .build()
        );
    }

    void apply(const std::string& status, const widget::ItemState& state) {
        set_box_style(theme::BoxStyle{
            .fill = state.selected
                ? theme::ThemeColor::token(theme::ColorToken::accent)
                : theme::ThemeColor::transparent(theme::ColorToken::background),
            .border = state.current
                ? theme::ThemeColor::token(theme::ColorToken::ring)
                : theme::ThemeColor::transparent(theme::ColorToken::border),
            .border_width = state.current
                ? theme::ThemeScalar::token(theme::ScalarToken::border_thin)
                : theme::ThemeScalar::literal(0.0F),
            .radius = theme::ThemeScalar::literal(0.0F),
        });
        badge_->set_text(status);
        badge_->set_tone(
            status == "running" ? theme::BadgeTone::success : theme::BadgeTone::warning
        );
    }

private:
    std::shared_ptr<widget::Badge> badge_;
};

class StatusBadgeDelegate final : public widget::TypedItemDelegate<ServiceRowModel> {
protected:
    auto create_typed(
        const widget::BuildContext& ui,
        const ServiceRowModel& model,
        const widget::ItemBinding& binding
    ) -> std::shared_ptr<scene::NanControl> override {
        auto cell = std::make_shared<StatusBadgeCell>(ui);
        cell->apply(model.at(binding.model_row).status, binding.state);
        return cell;
    }

    void update_typed(
        scene::NanControl& control,
        const ServiceRowModel& model,
        const widget::ItemBinding& binding
    ) override {
        static_cast<StatusBadgeCell&>(control).apply(
            model.at(binding.model_row).status,
            binding.state
        );
    }
};

// 挂进 DataTableColumn：
auto status_col = widget::custom_column(
    widget::ColumnId{"status"},
    "状态",
    widget::TableColumn{.width = 120.0F},
    std::make_shared<StatusBadgeDelegate>()
);
```

同一份 `ServiceRowModel` 也可以直接交给 `widget::ListView::create(ui, SelectionMode::single, 36.0F)`；层级数据则继承 `widget::TypedTreeModelBase<Derived>` 配合 `widget::TreeView::create(ui, ...)`，展开/折叠状态由 `TreeView` 自动管理（`expand()` / `collapse()` / `expand_all()`）。

---

## 完整可运行示例

包含 1000 行可排序 `DataTable`（含 `StatusBadgeDelegate` 徽章列与原地状态更新）、复用同模型的 `ListView` 以及 `TreeView` 目录树的完整工程：

- 源码：[`guides/04_data_views/main.cpp`](https://github.com/CvRain/NandinaExample/tree/main/guides/04_data_views)
- 本地编译运行：

```bash
meson compile -C buildDir guide_04_data_views
./buildDir/guides/04_data_views/guide_04_data_views
```

---

## 什么时候不要这样做

- **只有 5~30 条静态展示行却硬上 `DataTable` + `IRowModel`**：少量静态表用 [`Table`](../components/table.md)，少量动态列表用 `ui.for_each(...)` 更简洁。
- **在 `update_typed()` 中安装 `ui.effect(...)` 或新建子控件**：滚动复用时会高频触发 `update_typed()`，只允许原地更新属性；一次性构造和订阅必须放在 `create_typed()` 中。
- **把 `ItemBinding` 引用或 `model_row` 下标存到回调里跨帧使用**：排序和复用会改变行下标，长期标识某一行一律保存 `binding.row`（`RowId`）。
- **把 `DataTable` / `ListView` / `TreeView` 塞进外层 `ScrollView`**：三者自身就是纵向虚拟化视口，放进无界滚动容器会失去虚拟化高度上限并出现双滚动条。

## 常见问题

- **Q：为什么 `ListView` / `DataTable` / `TreeView` 必须用 `::create(...)` 或 `std::make_shared` 持有？**
  A：三者在布局阶段会通过 `shared_from_this()` 注册延迟窗口物化动作，直接建在栈上会在首次布局时触发 `std::bad_weak_ptr`。
- **Q：`TreeView` 的展开状态应该存在模型里还是交给视图？**
  A：交给 `TreeView` 自身管理（视图拥有）。模型只描述无环父子结构，展开变化通过 `tree->expansion_changed()` 观察即可。
- **Q：为什么调用 `set_columns()` 或 `set_model()` 抛出 `std::invalid_argument`？**
  A：框架内置了无 RTTI 类型令牌检查（`model_type_token()`），确保列取值器、`TypedItemDelegate` 与模型类型完全匹配；校验失败时会原子回滚，原状态不受破坏。

## 延伸阅读

- 综合案例：[案例 4 · 任务管理工作台](case_task_workbench.md)
- 相关专题：[02 · 搭建常见桌面端页面版式](02_desktop_layouts.md)、[11 · 性能诊断与常见排错清单](11_troubleshooting_and_performance.md)
- 组件参考：[`DataTable`](../components/data_table.md)、[`ListView`](../components/list_view.md)、[`TreeView`](../components/tree_view.md)、[`Table`](../components/table.md)
- 原理参考：[布局与尺寸模型](../references/layout_and_constraints.md)、[响应式状态](../references/reactive_state.md)
