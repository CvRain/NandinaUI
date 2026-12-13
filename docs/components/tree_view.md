# TreeView（experimental）

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。
> 契约见 [数据组件与虚拟化 §10](../engineering/data_components_and_virtualization.md#10-treeview-契约批-6v1)。

<!-- TODO: 一句话说明 TreeView（基于 ITreeModel、视图持有展开态的统一行高虚拟化树）解决什么问题。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`TreeView`） |
| 扁平一维列表数据 | 改用 [`ListView`](list_view.md) |
| 多列表格数据 | 改用 [`DataTable`](data_table.md) |
| 少量静态折叠区块 | 改用 [`Accordion`](accordion.md) / [`Collapsible`](collapsible.md) |

## 快速开始

<!-- TODO: 最小可运行示例（基于 `ITreeModel` + `ui.make<widget::TreeView>()`）。 -->

```cpp
// TODO
```

## 外观与变体

`TreeView` 无独立外观变体或主题配方；展开三角由框架按 `ColorToken::muted_foreground` 绘制，行主体由通过 `set_delegate(...)` 注入的 `IItemDelegate`（默认为 `nullptr`，未设置时不物化任何行；可配合内置 `TextItemDelegate` 或自定义 `TypedItemDelegate`）渲染。

| 枚举 / 选项 | 可选值与默认 | 说明 |
| --- | --- | --- |
| `SelectionMode` | `single` / `multiple`（默认 `multiple`） | 构造期指定选择模式 |
| `row_height` | 默认 `36.0F`（须有限且 `> 0`） | 统一行高 |
| `indent_width` | 默认 `18.0F`（须有限且 `>= 0`） | 每层缩进宽度 |
| `expander_gutter` | 默认 `18.0F`（须有限且 `>= 0`） | 展开三角槽位宽度 |
| `wheel_step` | 默认 `40.0F`（须有限且 `>= 0`） | 每次滚轮步长 |

## 公开 API

头文件：`nandina/widget/tree_view.hpp`（experimental，`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `TreeView::create(ui, selection_mode = SelectionMode::multiple, row_height = 36.0F)` | 工厂入口（必须通过 `std::shared_ptr` 持有） |
| `ui.make<TreeView>(selection_mode = SelectionMode::multiple, row_height = 36.0F)` | 声明式入口（`ComponentTraits<TreeView>`）；支持 `.wheel_step(float)` |
| `set_model(std::shared_ptr<ITreeModel>)` / `model()` | 绑定或查询树模型（`model()` 返回裸指针；与当前 delegate 令牌不匹配时 `set_model` 抛 `std::invalid_argument`） |
| `set_delegate(std::shared_ptr<IItemDelegate>)` / `delegate()` | 替换或查询行代理 |
| `set_row_height(float)` / `row_height()` | 设置或查询统一行高 |
| `set_indent_width(float)` / `indent_width()` | 设置或查询层级缩进宽度 |
| `set_expander_gutter(float)` / `expander_gutter()` | 设置或查询展开图标区域宽度 |
| `row_count()` / `node_count()` / `item_count()` | 当前可见（已展开）行数 / 模型总节点数 / 已物化行节点数 |
| `row_node(RowId)` / `display_row_for(RowId)` / `row_id_for_display(std::size_t)` / `depth_for_display(std::size_t)` | 行节点、显示序与层级深度查询 |
| `is_expanded(RowId)` / `expand(RowId)` / `collapse(RowId)` / `toggle_expanded(RowId)` / `expand_all()` / `collapse_all()` | 视图持有的展开/折叠控制 |
| `expansion_changed()` / `set_on_expansion_changed(std::function<void()>)` | 展开态变更事件与回调 |
| `selection()` / `select(RowId)` / `clear_selection()` | 选择模型访问与操作（`select()` 自动展开祖先并滚入视口） |
| `selection_changed()` / `set_on_selection_changed(std::function<void()>)` | 选择变更事件与回调 |
| `scroll_offset()` / `maximum_scroll_offset()` / `set_scroll_offset(float)` / `scroll_to_row(std::size_t)` / `set_wheel_step(float)` | 纵向滚动控制 |
| `activated()` / `set_on_activated(std::function<void(RowId)>)` | 激活事件（Enter）与回调 |
| `has_pending_notifications()` | 查询是否存在待处理的模型通知 |

## 槽位与组合

无公开子控件槽位。内部持有单个 `ItemHost`，可见行控件布置在 `x = depth * indent_width + expander_gutter`，框架在其左侧槽位绘制展开指示三角并向代理传递 `ItemState::{depth, has_children, expanded}`。

<!-- TODO: 补充自定义 delegate 与 `ITreeModel` 组合说明。 -->

## 事件与绑定

- 展开变更：`expansion_changed()`（`const reactive::Event<>&`）与 `set_on_expansion_changed(...)`。
- 选择变更：`selection_changed()`（`const reactive::Event<>&`）与 `set_on_selection_changed(...)`。
- 行激活：`activated()`（`const reactive::Event<RowId>&`）与 `set_on_activated(...)`。

遍历期间收到模型重置通知后，`select()` 暂时返回 `false`，待布局同步新行序后再选择。
重置引发的选择回调若抛出异常，视图会先按新模型更新滚动范围和可见行，再向调用方抛出异常。

<!-- TODO: 补充事件订阅示例。 -->

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| Tab | 控件本身可聚焦（`is_focusable() == true`） |
| Enter | 非 repeat 按下且当前行可见时触发 `activated()` |
| Space | 非 repeat 按下且当前行可见时切换当前行选中态 |
| Left | 当前行已展开则折叠；否则若存在可见父节点则将当前行移至父节点（单选模式同步选中） |
| Right | 当前行有子节点且已折叠则展开；已展开则移至首个子节点（单选模式同步选中） |
| Home / End | 即使尚无当前行，也移至首行或末行并滚入视口。单选模式同步选中，多选模式仅移动游标 |
| Up / Down / PageUp / PageDown | 在可见展开行序列中移动并滚入视口；单选模式同步选中，多选模式仅移动游标 |
| 指针左键 | 点击展开槽位（有子节点）切换展开态且不改选择；点击行主体按普通 / `Ctrl` / `Shift` 更新选择 |
| 滚轮 | 按 `wheel_step`（默认 `40.0F`）纵向滚动 |
| disabled 时 | 无内置 `disabled` 状态 |

## 无障碍语义

- 根容器：`role = semantics::Role::tree`，`state.{focusable, focused}`，`actions = Action::focus`
- 行包装节点：每个已物化的可见行由内部 `SemanticSlot` 包装为 `semantics::Role::tree_item`（按显示顺序排列、占整行宽度含折叠指示器区域、不拦截指针命中），暴露 `state.{selected, focused}` 与分支行的 `state.expanded`（叶子行为 `nullopt`）；`actions` 暴露 `Action::activate`（聚焦并选中该行），折叠分支额外暴露 `Action::increment`（展开），已展开分支额外暴露 `Action::decrement`（收起）
- 行节点的 `collection.level` 为 `depth_for_display(i) + 1`，根行为第 1 层。`collection.pos_in_set` 从 1 开始，`collection.set_size` 包含该行在内的全部同父兄弟。所有根行构成一组。展开子树或滚动视口时，其他兄弟的编号保持不变。层级、位置、总数分别转换，超出 `uint32_t` 范围的字段记为 0（未知）。
- 行包装节点不设置 `label`。

<!-- TODO: 补充后续语义角色升级说明。 -->

## 主题与覆盖

无独立主题配方（无 `set_theme()` / `set_override()` / `resolved_style()`）。展开三角使用主题令牌 `ColorToken::muted_foreground`（线宽 `1.2F`，半边 `3.5F`），行视觉通过 `IItemDelegate` 与 `ItemState::theme_revision` 同步。

## 常见坑

<!-- TODO: 补充真实踩过的坑。 -->

- <!-- TODO -->

## 相关组件

- [`ListView`](list_view.md) —— 扁平一维虚拟化列表
- [`DataTable`](data_table.md) —— 多列虚拟化表格
- [`Accordion`](accordion.md) —— 静态分组折叠面板

## 已知空白

- v1 仅支持统一行高，不支持变高行、懒加载子节点、内置滚动条或 `disabled` 状态。
