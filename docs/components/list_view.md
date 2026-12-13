# ListView（experimental）

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。
> 契约见 [数据组件与虚拟化 §9](../engineering/data_components_and_virtualization.md#9-p42d-数据视图契约datatable-与-listviewv31-定稿)。

<!-- TODO: 一句话说明 ListView（基于 IRowModel 的一维等高虚拟化列表）解决什么问题，以及与 ForEach / DataTable / TreeView 的分界。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`ListView`） |
| 需要多列、表头与排序的虚拟化表格 | 改用 [`DataTable`](data_table.md) |
| 需要父子层级与展开/折叠的树形数据 | 改用 [`TreeView`](tree_view.md) |
| <!-- TODO：少量静态或声明式全量渲染列表 --> | 改用 `ForEach` / `Column` |

## 快速开始

<!-- TODO: 最小可运行示例（基于 `TypedRowModelBase` + `ui.make<widget::ListView>()`）。 -->

```cpp
// TODO
```

## 外观与变体

`ListView` 无独立外观变体或主题配方，视觉由通过 `set_delegate(...)` 注入的 `IItemDelegate`（默认为 `nullptr`，未设置时不物化任何行；可配合内置 `TextItemDelegate` 或自定义 `TypedItemDelegate`）决定。

| 枚举 / 选项 | 可选值与默认 | 说明 |
| --- | --- | --- |
| `SelectionMode` | `single` / `multiple`（默认 `multiple`） | 构造期指定选择模式 |
| `row_height` | 默认 `36.0F`（须有限且 `> 0`） | 统一行高 |
| `wheel_step` | 默认 `40.0F`（须有限且 `>= 0`） | 每次滚轮步长 |

## 公开 API

头文件：`nandina/widget/list_view.hpp`（experimental，`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `ListView::create(ui, selection_mode = SelectionMode::multiple, row_height = 36.0F)` | 工厂入口（必须通过 `std::shared_ptr` 持有） |
| `ui.make<ListView>(selection_mode = SelectionMode::multiple, row_height = 36.0F)` | 声明式入口（`ComponentTraits<ListView>`）；支持 `.wheel_step(float)`、`.disabled(bool)` |
| `set_model(std::shared_ptr<IRowModel>)` / `model()` | 绑定或查询行模型（`model()` 返回裸指针；与当前 delegate 的模型类型令牌不匹配时 `set_model` 抛 `std::invalid_argument`） |
| `set_delegate(std::shared_ptr<IItemDelegate>)` / `delegate()` | 替换或查询行代理（类型不匹配抛 `std::invalid_argument`） |
| `set_row_height(float)` / `row_height()` | 设置或查询统一行高（非有限或 `<= 0` 抛 `std::invalid_argument`） |
| `row_count()` / `item_count()` | 模型总行数 / 当前窗口物化的行节点数 |
| `row_node(RowId)` / `display_row_for(RowId)` / `row_id_for_display(std::size_t)` | 查询已物化节点或行身份与显示序的映射 |
| `selection()` / `select(RowId)` / `clear_selection()` | 只读 `SelectionModel<RowId>`、选中单行与清空选择 |
| `scroll_offset()` / `maximum_scroll_offset()` / `set_scroll_offset(float)` / `scroll_to_row(std::size_t)` | 纵向滚动状态与滚动定位 |
| `set_wheel_step(float)` | 滚轮步长（非有限或 `< 0` 抛 `std::invalid_argument`） |
| `selection_changed()` / `set_on_selection_changed(std::function<void()>)` | 选择变更事件与回调 |
| `activated()` / `set_on_activated(std::function<void(RowId)>)` | 激活事件（Enter）与回调 |
| `set_disabled(bool)` / `disabled()` | 设置或查询禁用态（默认 `false`）；禁用时拒绝指针/键盘/语义激活交互并清理 hover 与焦点 |
| `has_pending_notifications()` | 查询是否存在待处理的模型通知 |

## 槽位与组合

无公开子控件槽位。内部持有单个 `ItemHost`，按视口可见窗口通过 `IItemDelegate::create_item(ui, ItemBinding)` 物化行控件（`ItemBinding::column == nullptr`，`ItemState::depth == 0`）。

<!-- TODO: 补充自定义 `TypedItemDelegate` 组合说明。 -->

## 事件与绑定

- 选择变更：`selection_changed()`（`const reactive::Event<>&`）与 `set_on_selection_changed(...)`。
- 行激活：`activated()`（`const reactive::Event<RowId>&`）与 `set_on_activated(...)`。

遍历期间收到模型重置通知后，`select()` 暂时返回 `false`，待布局同步新行序后再选择。
重置引发的选择回调若抛出异常，视图会先按新模型更新滚动范围和可见行，再向调用方抛出异常。

<!-- TODO: 补充 `ui.connect(...)` 订阅与模型更新示例。 -->

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| Tab | 控件本身可聚焦（`is_focusable() == true`） |
| Enter | 非 repeat 按下且存在当前行时触发 `activated()` |
| Space | 非 repeat 按下且存在当前行时切换当前行选中态（`selection_.toggle()`） |
| Home / End | 即使尚无当前行，也移至首行或末行并滚入视口；`SelectionMode::single` 同步选中，`multiple` 仅移动游标 |
| Up / Down / PageUp / PageDown | 移动当前行并滚动入视口；`SelectionMode::single` 同步选中，`multiple` 仅移动焦点游标 |
| 指针移动 / 离开 | 追踪悬停行并仅对受影响行向 delegate 传入 `ItemState::hovered`（不触发节点重建）；移出控件、滚动脱离视口、模型重置或禁用时清理 |
| 指针左键 | 聚焦列表并设置当前行；普通点击独占选中，`Ctrl+Click`（多选模式）切换，`Shift+Click` 范围选中 |
| 滚轮 | 按 `wheel_step`（默认 `40.0F`）纵向滚动并同步指针下悬停行；仅当偏移实际变化时消费事件 |
| disabled 时 | 不可聚焦（`is_focusable() == false`），清理 hover/focus，拒绝指针/键盘/滚轮/语义激活交互，向 delegate 传入 `ItemState::enabled = false` |

## 无障碍语义

- 根容器：`role = semantics::Role::list`，`state.{focusable, focused, disabled}`，`actions = disabled() ? Action::none : Action::focus`
- 行包装节点：每个已物化的可见行由内部 `SemanticSlot` 包装为 `semantics::Role::list_item`（按显示顺序排列、占整行边界、不拦截指针命中），暴露 `state.{selected, focused, disabled}` 与 `disabled() ? Action::none : Action::activate`（可用时激活后聚焦并选中该行，且对回调释放宿主安全）
- 行节点的 `collection.pos_in_set` 为模型行下标加 1，`collection.set_size` 为 `row_count()`，`collection.level` 为 0。滚动只改变物化窗口，行号和总数按整个模型计算。位置或总数超出 `uint32_t` 范围时，仅超范围的字段记为 0（未知）。
- 行包装节点不设置 `label` 和 `value`。

<!-- TODO: 补充外部提供可访问名称的建议。 -->

## 主题与覆盖

无独立主题配方（无 `set_theme()` / `set_override()` / `resolved_style()`）。主题变化通过 `ItemState::theme_revision` 转发给行代理；内置 `TextItemDelegate` 消费主题语义色绘制选中（`accent`）、悬停（`muted`）、禁用（`muted_foreground` 与 `opacity_disabled`）与当前行边框（`ring`）。

## 常见坑

<!-- TODO: 补充真实踩过的坑（如栈上构造触发 `bad_weak_ptr`、`FillLength` 离树预排边界等）。 -->

- <!-- TODO -->

## 相关组件

- [`DataTable`](data_table.md) —— 多列虚拟化数据表格
- [`TreeView`](tree_view.md) —— 虚拟化层级树视图
- [`Table`](table.md) —— 静态全量布局表格

## 已知空白

- 仅支持统一行高（`row_height`），不支持变高行或内置滚动条外观。
- 无横向滚动。
