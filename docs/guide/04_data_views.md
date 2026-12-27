# 构建高性能数据列表、表格与树

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与避坑提要；示例代码与正文由维护者补充后协作完善。

<!-- 导语：几十条静态数据用 `Table` 或 `ui.for_each(...)` 就够了；一旦面对成百上千条日志、资产表或层级目录，就需要虚拟化数据视图只物化可见窗口内的行与单元格。 -->

## 你会学到

- 在 `Table` / `ui.for_each(...)` 与虚拟化组件 `ListView` / `DataTable` / `TreeView` 之间准确选型。
- 继承 `TypedRowModelBase<Derived>` 与 `TypedTreeModelBase<Derived>` 实现稳定 `RowId` 与精准变更通知（`notify_data_changed` vs `notify_reset`）。
- 为 `DataTable` 配置列定义（`text_column` / `custom_column`）、本地与外部排序（`set_local_sort` / `SortStrategy::external`）及整行/整列/单元格选择（`SelectionBehavior`）。
- 编写自定义 `TypedItemDelegate<ModelT>`，遵守 `create_item` / `update_item` 作用域边界并响应 `ItemState` 选中与当前态。

## 开始之前

- 建议先阅读：[用信号驱动界面更新](../getting_started/6_signal_system.md)、[搭建常见桌面端页面版式](02_desktop_layouts.md)
- 涉及组件：[`DataTable`](../components/data_table.md)、[`ListView`](../components/list_view.md)、[`TreeView`](../components/tree_view.md)、[`Table`](../components/table.md)
- 相关原理：[布局与尺寸模型](../references/layout_and_constraints.md)、[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)

## 第一步：实现行模型与树模型（稳定 `RowId` 与变更通知）

- 列表与表格模型继承 `widget::TypedRowModelBase<MyModel>`，实现 `row_count()` 与 `row_id(row)`；树模型继承 `widget::TypedTreeModelBase<MyTreeModel>`，补充 `parent(row)`、`child_count(row)`、`child(row, index)`（可选覆盖 `depth(row)`）。
- `RowId` 必须绑定业务实体的稳定唯一标识，而不要直接拿当前行下标充当 `RowId`，否则排序、过滤或增删行后选中态与展开态会串行。
- 仅字段内容变更且行数/顺序/`RowId` 不变时调用 `notify_data_changed(RowRange{first, last_exclusive})` 局部刷新；增删行、重排或树结构变化时调用 `notify_reset()`。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示一个继承 widget::TypedRowModelBase<TaskModel> 的示例模型，
// 以及更新单行状态（notify_data_changed）与增删行（notify_reset）的方法。
```

## 第二步：配置 `DataTable` 列、排序与选择模型

- 用 `DataTable::create(ui, columns, SelectionMode::multiple, SelectionBehavior::rows)` 创建表格（需以 `shared_ptr` 持有，并放置在有限高度视口内，如 `ui.expanded(...)` 或固定高度）。
- 纯文本列使用 `widget::text_column<MyModel>(...)` 搭配默认 `TextItemDelegate`；需要本地排序时调用 `widget::set_local_sort<MyModel>(col, compare)`，服务端/后台排序则将 `col.sort = SortStrategy::external` 并监听 `set_on_sort_requested(...)`。
- 订阅 `set_on_selection_changed(...)` 后通过 `selected_rows()` / `selected_columns()` / `selection()` 读取最新选中身份；`DataTable` 内置 `GridNavigation` 支持方向键、Home/End、PageUp/PageDown 与 Shift 扩选。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 组装 DataTableColumn 列表（text_column + set_local_sort + custom_column），
// 注入 model 并绑定 selection_changed 与 sort_changed。
```

## 第三步：编写自定义 `TypedItemDelegate` 渲染复杂单元格与列表行

- 继承 `widget::TypedItemDelegate<MyModel>`，在 `create_typed(ui, model, binding)` 中创建控件树（仅此处拿到的 `ui` 绑定了条目级 `ReactiveScope`），在 `update_typed(control, model, binding)` 中根据新 `binding` 更新文本、徽章、进度等显示。
- 务必在 `update_typed` 中消费 `binding.state.selected` 与 `binding.state.current` 绘制选中与焦点视觉（或参考 `TextItemDelegate` 复用主题语义色）。
- 同一套 `TypedRowModelBase` / `TypedItemDelegate` 也可直接复用到 `ListView::create(ui, ...)`；层级数据则用 `TreeView::create(ui, ...)`，框架自动绘制缩进与展开器，并通过 `expand()` / `collapse()` / `is_expanded()` 由视图自身维护展开态。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 实现一个继承 TypedItemDelegate<TaskModel> 的状态徽章单元格委托，
// 展示 create_typed 与 update_typed 的职责分离。
```

## 完整示例

<!-- TODO: 补充包含 1000+ 行数据的 DataTable（带排序、自定义委托与选行详情）或 TreeView 示例，并链接至 NandinaExample。 -->

## 什么时候不要这样做

- **只有 5~30 条静态展示行却硬上 `DataTable` + 自定义 `IRowModel`**：少量静态表格用 [`Table`](../components/table.md)，少量动态列表用 `ui.for_each(...)` 更简洁，无需额外编写模型与委托样板。
- **在 `update_item` / `update_typed` 中安装 `ui.effect(...)` 或反复新建子控件**：`update_item` 会在滚动复用、状态刷新与数据更新时高频调用，只允许原地更新控件属性；任何一次性构造与订阅必须留在 `create_item` 中。
- **在委托控件里长期保存 `ItemBinding` 引用或 `model_row` 下标**：`ItemBinding` 是当次调用期间的同步借用，且排序/复用后 `model_row` 会变化；如需跨回调识别条目，应存储稳定的 `RowId`。
- **把 `DataTable` / `ListView` / `TreeView` 塞进外层 `ScrollView` 或未限高的 `Column`**：数据视图自身就是纵向滚动视口；嵌套在外层无界滚动容器里会导致双滚动条或丧失虚拟化窗口边界。

## 常见问题

- **Q：为什么把 `ListView` / `DataTable` / `TreeView` 放在栈上或直接裸构造成员会在首布局崩溃？**
  A：<!-- TODO: 说明三者布局期延迟物化依赖 `shared_from_this()`，必须通过 `::create(...)` 或 `std::make_shared` 持有。 -->
- **Q：`TreeView` 的展开状态应该存进 `ITreeModel` 还是交给视图？**
  A：<!-- TODO: 说明 1.0 设计中展开态由 `TreeView` 持有（视图拥有），模型只描述无环父子结构，并说明 `expansion_changed()` 的用法。 -->
- **Q：为什么调用 `set_columns` 或 `set_model` 时抛出 `std::invalid_argument`？**
  A：<!-- TODO: 说明无 RTTI `model_type_token()` 校验机制（`TypedRowModelBase` 与 `text_column` / `TypedItemDelegate` 类型必须一致）及事务性回滚保证。 -->

## 延伸阅读

- 相关专题：[搭建常见桌面端页面版式](02_desktop_layouts.md)、[异步任务、后台线程与加载反馈](06_async_and_loading_states.md)
- 组件参考：[`DataTable`](../components/data_table.md)、[`ListView`](../components/list_view.md)、[`TreeView`](../components/tree_view.md)、[`Table`](../components/table.md)
- 原理参考：[布局与尺寸模型](../references/layout_and_constraints.md)、[响应式状态](../references/reactive_state.md)
