# DataTable

`DataTable` 是面向大数据集的**虚拟化二维数据表格**：表头固定在顶部，表体仅物化当前可见视口内的单元格，可稳定承载数千行数据。它采用非模板的数据视图契约——行数据由 `IRowModel` 提供，列轨道与排序策略由 `DataTableColumn` 定义，单元格与表头视觉分别由 `IItemDelegate` / `IHeaderDelegate` 渲染，并内置按稳定身份（`CellId`）驱动的单元格/整行/整列选择与二维键盘网格导航。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/data_table_dark.png">
  <img alt="DataTable 组件外观预览（本地升序排序、整行选中与自定义 Badge 委托列）" src="images/data_table_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/data_table.hpp>`（完整数据视图契约头全部为 `public`，见[辅助头文件一览](#数据视图分层与辅助头文件)） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::DataTable>(columns, selection_mode, selection_behavior)` |
| 直接工厂 | `widget::DataTable::create(ui, columns = {}, selection_mode = multiple, selection_behavior = cells)` |
| 语义角色 | 表根 `semantics::Role::table`、表头行 `Role::row`、表头格 `Role::column_header` |
| 主题与视觉 | 无独立 `DataTableRecipe`；单元格与表头视觉分别由 `IItemDelegate` / `IHeaderDelegate` 消费语义 Token |

---

## 何时使用

| 场景 | 建议 |
| --- | --- |
| 行数较多（数十至数千行）、需要虚拟化、点击表头排序、选择行/列/单元格或键盘网格导航 | **本组件**（`DataTable`） |
| 行数很少（如属性对照表、摘要表）、每行高度不固定或需放任意静态控件 | 改用 [`Table`](table.md) |
| 单列虚拟化列表（无需多列表头与二维网格导航） | 改用 [`ListView`](list_view.md) |
| 带展开/折叠层级的树形虚拟化数据 | 改用 [`TreeView`](tree_view.md) |

---

## 数据视图分层与辅助头文件

`DataTable` 由一组解耦的 `public` 契约头协作构成（全部位于 `nandina::widget`）：

```text
IRowModel / TypedRowModelBase<M>   ──▶ 提供 row_count()、稳定 RowId、reset/data_changed 事件
DataTableColumn                    ──▶ 定义列 ID、标题、轨道宽、可见性、排序策略与委托
IItemDelegate / IHeaderDelegate    ──▶ 仅负责单元格/表头视觉创建与更新，不拥有焦点或选择
TableSelectionModel + GridNavigation ──▶ 按稳定 CellId 管理单选/多选（格/行/列）与二维键盘游标
```

| 头文件 | 核心导出符号 |
| --- | --- |
| `<nandina/widget/data_table.hpp>` | `DataTable` |
| `<nandina/widget/row_model.hpp>` | `IRowModel`、`RowModelBase`、`TypedRowModelBase<Derived>`、`RowRange`、`model_type_token_of<T>()` |
| `<nandina/widget/data_identity.hpp>` | `RowId`、`ColumnId`、`CellId`、`ModelIndex`（含 `std::hash` 特化） |
| `<nandina/widget/data_table_column.hpp>` | `DataTableColumn`、`SortDirection`、`SortStrategy`、`SortSpec`、`SortRequest`、`SortRequestReason`、`text_column<M>`、`set_local_sort<M>`、`custom_column` |
| `<nandina/widget/item_delegate.hpp>` | `ItemState`、`ItemBinding`、`IItemDelegate`、`TypedItemDelegate<M>`、`TextItemDelegate` |
| `<nandina/widget/header_delegate.hpp>` | `HeaderState`、`HeaderBinding`、`IHeaderDelegate`、`TextHeaderDelegate` |
| `<nandina/widget/table_selection_model.hpp>` | `SelectionBehavior`、`SelectionOp`、`ITableSelectionModel`、`TableSelectionModel` |
| `<nandina/widget/selection_model.hpp>` | `SelectionMode` |
| `<nandina/widget/grid_navigation.hpp>` | `GridNavigation`、`GridDirection` |

---

## 快速开始

使用 `TypedRowModelBase<Derived>` 定义模型，并用 `text_column<ModelT>(...)` 声明列即可完成最小虚拟化表格：

```cpp
#include <nandina/widget/data_table.hpp>

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct TaskRow {
    std::uint64_t id = 0;
    std::string title;
    std::string status;
};

class TaskModel final: public nandina::widget::TypedRowModelBase<TaskModel> {
public:
    std::vector<TaskRow> rows;

    [[nodiscard]] auto row_count() const noexcept -> std::size_t override {
        return rows.size();
    }

    [[nodiscard]] auto row_id(const std::size_t row) const -> nandina::widget::RowId override {
        return {.value = rows.at(row).id};
    }

    void rename(const std::size_t row, std::string title) {
        rows.at(row).title = std::move(title);
        notify_data_changed({.first = row, .last_exclusive = row + 1});
    }

    void replace_all(std::vector<TaskRow> next) {
        rows = std::move(next);
        notify_reset();
    }
};

// 在页面构建函数中：
auto model = std::make_shared<TaskModel>();
model->rows = {
    {.id = 1, .title = "冻结 1.0 公开头文件", .status = "已完成"},
    {.id = 2, .title = "编写组件使用手册", .status = "进行中"},
};

auto table = ui.make<widget::DataTable>(
                 std::vector<widget::DataTableColumn> {
                     widget::text_column<TaskModel>(
                         {.value = "title"},
                         "任务",
                         [](const TaskModel& m, const std::size_t row) { return m.rows.at(row).title; },
                         widget::TableColumn {.flex = 2.0F}
                     ),
                     widget::text_column<TaskModel>(
                         {.value = "status"},
                         "状态",
                         [](const TaskModel& m, const std::size_t row) { return m.rows.at(row).status; },
                         widget::TableColumn {.width = 120.0F}
                     ),
                 },
                 widget::SelectionMode::multiple,
                 widget::SelectionBehavior::rows
             )
                 .width(widget::authoring::fill)
                 .height(320.0F)
                 .build();

table->set_model(model);
```

---

## 常见用法

### 本地排序与外部排序

点击可排序表头会按 **无排序 → 升序（`ascending`）→ 降序（`descending`）→ 无排序** 三态循环：

```cpp
// 1. 本地排序：由 DataTable 在显示索引上执行 std::stable_sort，不改动模型内部顺序
auto title_col = widget::text_column<TaskModel>(
    {.value = "title"},
    "任务",
    [](const TaskModel& m, std::size_t row) { return m.rows.at(row).title; },
    widget::TableColumn {.flex = 1.0F}
);
widget::set_local_sort<TaskModel>(
    title_col,
    [](const TaskModel& m, std::size_t lhs, std::size_t rhs) -> std::weak_ordering {
        return m.rows.at(lhs).title <=> m.rows.at(rhs).title;
    }
);

// 2. 外部排序：由数据库或后端重新查询后调用 model->notify_reset()
auto updated_col = widget::text_column<TaskModel>(
    {.value = "updated"},
    "更新时间",
    [](const TaskModel& m, std::size_t row) { return m.rows.at(row).status; },
    widget::TableColumn {.width = 140.0F}
);
updated_col.sort = widget::SortStrategy::external;

table->set_on_sort_requested([model](const widget::SortRequest& req) {
    // req.sort 为 std::nullopt 表示清除排序；req.reason 区分点击表头或程序调用
    // 重排数据后调用 model->notify_reset()
});

table->set_on_sort_changed([weak_table = std::weak_ptr<widget::DataTable>(table)] {
    if (auto t = weak_table.lock()) {
        const auto& current_sort = t->sort_spec();
        // 同步外部状态栏或持久化当前排序
    }
});
```

### 整行 / 整列 / 单元格选择与监听

构造时传入 `SelectionMode`（`single` / `multiple`）与 `SelectionBehavior`（`cells` / `rows` / `columns`），通过 `selected_rows()` / `selected_columns()` 或 `selection().selected()` 获取去重且保持首次选中顺序的身份列表：

```cpp
table->set_on_selection_changed([weak_table = std::weak_ptr<widget::DataTable>(table)] {
    if (auto t = weak_table.lock()) {
        const auto rows = t->selected_rows();      // std::vector<RowId>
        const auto cols = t->selected_columns();   // std::vector<ColumnId>
        const auto& cells = t->selection().selected(); // const std::vector<CellId>&
    }
});
```

### 自定义单元格委托（`TypedItemDelegate<ModelT>`）

需要渲染徽标、图标或多控件组合时，继承 `TypedItemDelegate<ModelT>` 并配合 `custom_column(...)`：

```cpp
#include <nandina/widget/badge.hpp>

class StatusBadgeDelegate final: public widget::TypedItemDelegate<TaskModel> {
protected:
    auto create_typed(
        const widget::BuildContext& ui,
        const TaskModel& model,
        const widget::ItemBinding& binding
    ) -> std::shared_ptr<scene::NanControl> override {
        // 这里的 ui 已绑定到该单元格独立作用域，可安装 effect/subscription
        return ui.make<widget::Badge>(model.rows.at(binding.model_row).status).build();
    }

    void update_typed(
        scene::NanControl& control,
        const TaskModel& model,
        const widget::ItemBinding& binding
    ) override {
        // update_typed 会被复用反复调用：只更新控件属性，不要安装新订阅
        auto& badge = static_cast<widget::Badge&>(control);
        const auto& status = model.rows.at(binding.model_row).status;
        badge.set_text(status);
        badge.set_tone(
            status == "已完成" ? theme::BadgeTone::success : theme::BadgeTone::info
        );
    }
};

auto status_col = widget::custom_column(
    {.value = "status"},
    "状态",
    widget::TableColumn {.width = 120.0F},
    std::make_shared<StatusBadgeDelegate>()
);
```

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式入口 | `ui.make<widget::DataTable>(columns = {}, selection_mode = SelectionMode::multiple, selection_behavior = SelectionBehavior::cells)` | 创建 `NodeBuilder<DataTable>`，自动注入 `BuildContext` |
| 静态工厂 | `DataTable::create(const BuildContext& ui, std::vector<DataTableColumn> columns = {}, SelectionMode = multiple, SelectionBehavior = cells)` | 返回 `std::shared_ptr<DataTable>` |
| 构造函数 | `explicit DataTable(const BuildContext& ui, ...)` | 构造时校验 `columns`（允许空列数组，后续需通过 `set_columns` 提供至少一列） |

> `DataTable` 构造期以外的配置均使用实例方法或在构建器中经 `.configure([](widget::DataTable& t) { ... })` 调用；布局宽高建议使用 `.width(widget::authoring::fill)` 与显式高度或 `.height(widget::authoring::fill)`（置于有界高度父容器中，如 `Expanded`）。

### 实例方法参考

#### 模型与列配置

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_model(std::shared_ptr<IRowModel> model)` | `void` | 事务性替换模型：先用新模型类型令牌校验现有 `columns`（`value`/`comparator`/`delegate`），不匹配则抛 `std::invalid_argument` 且原状态全部不变；成功后断开旧订阅、清理已物化单元并重建 |
| `model() const noexcept` | `IRowModel*` | 获取当前绑定的模型指针（未设置时为 `nullptr`） |
| `set_columns(std::vector<DataTableColumn> columns)` | `void` | 事务性替换列配置：要求**非空**、列 ID 非空且唯一、轨道合法、`value`/`comparator` 令牌与回调成对、与当前模型令牌一致，失败抛 `std::invalid_argument` 且原状态不变；若移除或禁用了当前排序列，自动清除排序并发出 `sort_changed` |
| `columns() const noexcept` | `const std::vector<DataTableColumn>&` | 返回全部列定义（含 `visible == false` 隐藏列） |
| `column(const ColumnId& id) const noexcept` | `const DataTableColumn*` | 按 `ColumnId` 查找列定义，未找到返回 `nullptr` |

#### 排序控制与事件

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_sort(std::optional<SortSpec> sort, SortRequestReason reason = programmatic)` | `bool` | 应用或清除（`std::nullopt`）排序；幂等或目标列不支持排序时返回 `false`。`local` 模式在临时索引上 `stable_sort`（比较器抛异常时强异常保证，原序不变）；`external` 模式先提交 `sort_spec()` 再同步发出 `sort_requested()` 与 `sort_changed()` |
| `sort_spec() const noexcept` | `const std::optional<SortSpec>&` | 查询当前已提交排序规格 |
| `sort_requested() noexcept` | `reactive::Event<SortRequest>&` | 外部排序请求多播事件 |
| `set_on_sort_requested(std::function<void(const SortRequest&)>)` | `void` | 外部排序便捷回调（自动按 `BuildContext` 作用域守卫） |
| `sort_changed() const noexcept` | `const reactive::Event<>&` | 排序状态（local/external/清除/列变更清除）提交后的多播事件 |
| `set_on_sort_changed(std::function<void()>)` | `void` | 排序状态变更便捷回调 |

#### 选择与网格导航

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `selection() const noexcept` | `const TableSelectionModel&` | 只读访问底层二维选择模型（`current()`、`anchor()`、`is_selected()`、`selected()`） |
| `selection_behavior() const noexcept` | `SelectionBehavior` | 返回 `cells` / `rows` / `columns` |
| `selected_rows() const` | `std::vector<RowId>` | 按选中格首次出现顺序返回去重后的选中行 ID |
| `selected_columns() const` | `std::vector<ColumnId>` | 按选中格首次出现顺序返回去重后的选中列 ID |
| `selection_changed() const noexcept` | `const reactive::Event<>&` | 直接转发选择集合变更的多播事件 |
| `set_on_selection_changed(std::function<void()>)` | `void` | 选择变更便捷回调 |
| `navigation() const noexcept` | `const GridNavigation&` | 只读访问显示序二维键盘导航状态 |
| `apply_selection(SelectionOp op, CellId target, std::span<const CellId> extent = {})` | `bool` | 程序化应用选择（`replace` / `toggle` / `extend`）；`extent` 非空但不含 `target` 抛 `std::invalid_argument`；若任一单元格不在当前模型可见列中（或遍历期有挂起重置）返回 `false` 且不改状态；在 `rows`/`columns` 行为下自动按整行/整列展开 |
| `set_current_cell(std::optional<CellId> current)` | `bool` | 仅移动键盘当前格（不改变选中集合与锚点）；未知身份返回 `false` |
| `clear_selection()` | `void` | 清空选中集合与锚点，保留键盘 `current` 游标 |

#### 视口、滚动与节点查询

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_row_height(float row_height)` / `row_height() const noexcept` | `void` / `float` | 设置或查询统一行高（默认 `32.0F`；表头同步使用此高度）；非有限值或 `<= 0` 抛 `std::invalid_argument` |
| `set_show_header(bool show_header) noexcept` / `show_header() const noexcept` | `void` / `bool` | 显示或隐藏固定表头（默认 `true`） |
| `scroll_offset() const noexcept` | `float` | 当前纵向滚动偏移，始终夹取在 `[0, maximum_scroll_offset()]` |
| `maximum_scroll_offset() const noexcept` | `float` | 允许的最大纵向滚动偏移（无可见列或视口高度 `<= 0` 时为 `0`） |
| `set_scroll_offset(float offset)` | `void` | 设置纵向滚动偏移（自动夹取并取消挂起的 `scroll_to_row`）；遍历期内先平移已物化行并延迟窗口增删至 `post_layout` |
| `scroll_to_row(std::size_t display_row)` | `void` | 滚动使指定显示行完整可见；首布局前（视口未知）自动挂起至 `on_layout` 落位 |
| `row_count() const noexcept` | `std::size_t` | 当前显示行总数 |
| `column_count() const noexcept` | `std::size_t` | 当前**可见**列数 |
| `item_count() const noexcept` | `std::size_t` | 当前已物化的单元格节点数（仅为可见窗口行 × 可见列） |
| `cell_node(const CellId& id) const` | `scene::NanControl*` | 查询已物化单元格控件；窗口外或未物化返回 `nullptr` |
| `header_node(const ColumnId& id) const` | `scene::NanControl*` | 查询指定列的表头语义包装节点（隐藏列返回 `nullptr`） |
| `model_row_for_display(std::size_t display_row) const` | `std::optional<std::size_t>` | 显示行号 → 模型行号映射 |
| `display_row_for(RowId row) const` | `std::optional<std::size_t>` | 稳定 `RowId` → 当前显示行号映射 |
| `has_pending_notifications() const noexcept` | `bool` | 诊断接口：是否存在推迟到 `post_layout` 处理的模型通知或窗口同步 |

### 辅助类型与构建糖速查

| 符号 | 关键字段 / 签名 | 说明 |
| --- | --- | --- |
| `RowId` / `ColumnId` / `CellId` | `{ uint64_t value }` / `{ string value }` / `{ RowId row; ColumnId column; }` | 跨排序、过滤与插入保持稳定的身份类型；已特化 `std::hash` |
| `TableColumn` | `{ std::optional<float> width; float flex = 1.0F; }` | 复用静态 `Table` 的列轨道定义（固定宽优先，否则按 `flex` 分配；无界宽度下默认固有宽 `160.0F`） |
| `DataTableColumn` | `id`、`title`、`track`、`visible = true`、`sort = none`、`comparator`、`delegate`、`header_delegate`、`value` | 列结构唯一事实来源；`visible = false` 的列仍可被排序，但不参与布局、命中、选择或导航 |
| `text_column<ModelT>(id, title, getter, track = {}, visible = true)` | 自由函数模板 | 构建默认文本列并自动写入无 RTTI 类型令牌，无需手写 `static_cast` |
| `set_local_sort<ModelT>(column, compare)` | 自由函数模板 | 同时设置 `sort = SortStrategy::local`、比较器（返回 `std::weak_ordering`）与类型令牌 |
| `custom_column(id, title, track, delegate, visible = true)` | 自由函数 | 构建完全由自定义 `IItemDelegate` 渲染的列 |
| `ItemState` | `selected`、`current`、`hovered`、`enabled`、`theme_revision`（`depth`/`has_children`/`expanded` 在 `DataTable` 中恒为 `0`/`false`） | 传入 `IItemDelegate` 的单元格状态快照 |
| `HeaderState` | `std::optional<SortDirection> sort_direction`、`bool focused`、`uint64_t theme_revision` | 传入 `IHeaderDelegate` 的表头状态快照 |

---

## 交互行为（键盘、指针与焦点）

`DataTable` 包含两个可聚焦区域：**表头行（`DataTableHeaderHost`）**与**表体网格（`DataTable` 自身）**。

### 表体交互

| 输入 | 行为 |
| --- | --- |
| 鼠标左键点击单元格 | 聚焦表体并执行 `SelectionOp::replace`（按 `SelectionBehavior` 选中单元格/整行/整列） |
| `Ctrl+Click`（多选模式） | 执行 `SelectionOp::toggle` 切换点击单元（`single` 模式下退化为 `replace`） |
| `Shift+Click` | 从 `anchor` 到目标格按显示序矩形/整行/整列展开并执行 `SelectionOp::extend` |
| 鼠标滚轮 | 纵向滚动表体（步长 `40.0F` 逻辑像素/刻度）；已到达顶部或底部无法继续滚动时不消费事件，交给外层容器 |
| `Up` / `Down` / `Left` / `Right` | 移动二维网格游标（边界不环绕，支持 repeat）并自动滚入视口；若尚无 `current`，首次方向键自动落在当前可见窗口左上格 `(visible_first, 0)` |
| `Home` / `End` | 跳到当前行的第一列 / 最后一列（需已有 `current`） |
| `PageUp` / `PageDown` | 保持当前列按可见窗口行数翻页并滚动（需已有 `current`） |
| 导航键 + `Shift` | 在移动游标的同时从锚点扩展选区 |
| 未带 `Shift` 移动游标 | `single` 模式同步替换选中项；`multiple` 模式仅移动 `current` 游标而不清空既有选区 |

### 表头交互

| 输入 | 行为 |
| --- | --- |
| 鼠标左键点击表头格 | 聚焦表头并按 `none → ascending → descending → none` 切换该列排序（`SortStrategy::none` 的列点击仅聚焦不触发排序） |
| `Left` / `Right` / `Home` / `End` | 在可见表头列之间移动表头焦点指示（支持 repeat，边界不环绕） |
| `Enter` / `Space` | 非 repeat 按下时切换当前聚焦表头列的排序状态 |

---

## 无障碍语义

| 节点 | `role` | `value` / `state` 说明 |
| --- | --- | --- |
| `DataTable` 根 | `semantics::Role::table` | `state.focusable = true`、`state.focused` 反映表体焦点 |
| 表头行容器 | `semantics::Role::row` | `state.focusable = true`、`state.focused` 反映表头焦点 |
| 各可见表头格包装（`HeaderCellHost`） | `semantics::Role::column_header` | `value` 为 `""` / `"ascending"` / `"descending"`（对应 `aria-sort`）；自定义 `IHeaderDelegate` 只替换包装内部视觉，不影响框架表头语义 |
| 已物化单元格 | 由委托返回的控件决定 | 默认 `TextItemDelegate` 返回基于 `Label` 的单元格节点 |

---

## 主题与视觉定制

`DataTable` 本身不定义独立 `Recipe` 结构体，视觉定制通过 **Delegate + 主题 Token** 分层完成：

- **默认单元格（`TextItemDelegate`）**：
  - 字体遵循 `TypographyRole::label`，单行省略并垂直居中，左右内边距 `6.0F`，圆角 `4.0F`；
  - 常规文字色 `ColorToken::surface_foreground`，选中态填充 `ColorToken::accent` + 文字 `ColorToken::accent_foreground`，当前格游标描边使用 `ColorToken::ring`（线宽 `1.5F`），禁用态文字色 `muted_foreground` 并乘以 `opacity.disabled`。
- **默认表头（`TextHeaderDelegate`）**：
  - 使用单行省略 `Label`（`TypographyRole::label`）+ 右侧几何线段排序三角（`ColorToken::foreground`）+ 表头聚焦底线（`ColorToken::ring`）。
- **主题动态切换**：全局主题变更时，`DataTable` 会自动把新的 `theme` 与 `theme_revision` 同步至 `IHeaderDelegate::update_header` 与 `IItemDelegate::update_item`，无需重建单元格节点。

---

## 最佳实践与常见陷阱

- **务必保证 `RowId` 全局稳定且唯一**：排序、筛选或增删行后，同一逻辑记录必须返回相同的 `RowId`。切忌直接把数组下标 `row` 当作 `RowId`，否则排序或插入会导致选中状态错位。
- **区分 `notify_data_changed` 与 `notify_reset`**：仅更新现有行的字段内容且行数/顺序/`RowId` 不变时调用 `notify_data_changed(range)`（开销最小）；凡涉及增删行、外部重排或 `RowId` 变更必须调用 `notify_reset()`。
- **严禁在 `update_item` / `update_header` 中安装订阅或保存借用引用**：`ItemBinding`、`HeaderBinding`、`BuildContext` 与 `ColumnId*` 均为同步借用；持久化订阅只能在 `create_item` / `create_header` 传入的 item-scoped `BuildContext` 中安装，框架在单元格滑出视口或表格离树时会自动释放其作用域。
- **为虚拟化表格提供有限高度**：虚拟化依赖有限的视口高度（如 `.height(400.0F)` 或放入 `Expanded` / `.height(widget::authoring::fill)`）。若把 `DataTable` 直接放入纵向无界的 `ScrollView` 中，在布局阶段会按全量行数测量内容高度从而失去虚拟化收益。
- **列变更不要传空数组**：`set_columns({})` 会直接抛出 `std::invalid_argument`；若需暂时清空显示，请替换或清空 `IRowModel`。

---

## 相关组件

- [`Table`](table.md) —— 静态全量物化表格，支持自然行高与任意控件单元格
- [`ListView`](list_view.md) —— 单列虚拟化数据列表，共用 `IRowModel` 与 `IItemDelegate`
- [`TreeView`](tree_view.md) —— 层级虚拟化树视图，基于 `ITreeModel` 与视图持有展开态
- [`ScrollView`](layout_containers.md#scrollview) —— 通用内容滚动容器（非数据虚拟化场景使用）

---

## 已知边界

- 仅支持**统一行高**（`set_row_height()`）与**纵向虚拟化**；变高行、横向滚动条、内置滚动条轨道、拖拽调整列宽、冻结列与单元格内联编辑归属 1.1+ 数据视图 v2。
- 数据单元的 `hovered` 状态在 `DataTable` v1 中恒为 `false`（暂未接入单元格级悬停跟踪）。
- 仅已物化的可见窗口单元格会出现在场景树与语义树中，视口外单元格不生成语义节点。
