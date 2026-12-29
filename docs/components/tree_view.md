# TreeView

`TreeView` 是基于 `ITreeModel` 的**层级等高虚拟化树视图**：模型只描述父子拓扑与稳定 `RowId`，展开/折叠状态由视图自身持有，框架自动将已展开子树拍平为统一行高窗口并仅物化可见行。每行左侧由框架统一绘制缩进槽与展开指示三角，右侧主体直接复用 `IItemDelegate`（内置 `TextItemDelegate` 或自定义 `TypedItemDelegate`），支持稳定身份选择与完整的树形键盘导航。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/tree_view_dark.png">
  <img alt="TreeView 组件外观预览" src="images/tree_view_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/tree_view.hpp>`（数据契约头全部为 `public`，见[数据视图分层](#数据视图分层与辅助头文件)） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::TreeView>(selection_mode = SelectionMode::multiple, row_height = 36.0F)` |
| 直接工厂 | `widget::TreeView::create(ui, selection_mode = SelectionMode::multiple, row_height = 36.0F)` |
| 语义角色 | 根 `semantics::Role::tree`，各可见行包装为 `semantics::Role::tree_item` |
| 主题与视觉 | 无独立 `TreeViewRecipe`；展开三角消费 `ColorToken::muted_foreground`，行主体由 `IItemDelegate` 渲染 |

---

## 何时使用

| 场景 | 建议 |
| --- | --- |
| 文件资源管理器、场景大纲树、嵌套分类目录等任意深度的层级数据与虚拟化滚动 | **本组件**（`TreeView`） |
| 无层级关系的扁平一维列表数据 | 改用 [`ListView`](list_view.md) |
| 多列、带表头排序与二维网格导航的数据表 | 改用 [`DataTable`](data_table.md) |
| 少量静态内容折叠面板（每个区段承载任意不同表单/说明） | 改用 [`Accordion`](accordion.md) 或 [`Collapsible`](collapsible.md) |

---

## 数据视图分层与辅助头文件

```text
ITreeModel / TypedTreeModelBase<M> ──▶ 继承 IRowModel，补充 parent()/child_count()/child() 拓扑查询
TreeView 视图持有展开集             ──▶ 维护 expanded_ 集合并拍平可见行（多视图可共享同一模型不同展开态）
IItemDelegate / TypedItemDelegate  ──▶ 渲染行主体，通过 ItemState::{depth, has_children, expanded} 感知树态
SelectionModel<RowId>              ──▶ 按稳定 RowId 维护单选/多选，折叠分支不丢失选中状态
```

| 头文件 | 核心导出符号 |
| --- | --- |
| `<nandina/widget/tree_view.hpp>` | `TreeView` |
| `<nandina/widget/tree_model.hpp>` | `ITreeModel`、`TypedTreeModelBase<Derived>` |
| `<nandina/widget/row_model.hpp>` | `IRowModel`、`RowRange`、`model_type_token_of<T>()` |
| `<nandina/widget/data_identity.hpp>` | `RowId`、`ModelIndex` |
| `<nandina/widget/item_delegate.hpp>` | `ItemState`、`ItemBinding`、`IItemDelegate`、`TypedItemDelegate<M>`、`TextItemDelegate` |
| `<nandina/widget/selection_model.hpp>` | `SelectionMode`、`SelectionModel<Key>` |

---

## 快速开始

### 声明式写法（推荐）

继承 `TypedTreeModelBase<Derived>` 实现无环树模型，再将模型与委托注入 `TreeView`：

```cpp
#include <nandina/widget/tree_view.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

struct TreeNodeData {
    widget::RowId id;
    std::optional<widget::RowId> parent;
    std::string name;
    std::vector<widget::RowId> children;
};

class OutlineTreeModel final: public widget::TypedTreeModelBase<OutlineTreeModel> {
public:
    std::vector<TreeNodeData> nodes;
    std::unordered_map<widget::RowId, std::size_t> by_id;

    void rebuild_index() {
        by_id.clear();
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            by_id.emplace(nodes[i].id, i);
        }
        notify_reset();
    }

    [[nodiscard]] auto row_count() const noexcept -> std::size_t override {
        return nodes.size();
    }

    [[nodiscard]] auto row_id(const std::size_t row) const -> widget::RowId override {
        return nodes.at(row).id;
    }

    [[nodiscard]] auto parent(const widget::RowId row) const
        -> std::optional<widget::RowId> override {
        return nodes.at(by_id.at(row)).parent;
    }

    [[nodiscard]] auto child_count(const widget::RowId row) const -> std::size_t override {
        return nodes.at(by_id.at(row)).children.size();
    }

    [[nodiscard]] auto child(const widget::RowId row, const std::size_t index) const
        -> widget::RowId override {
        return nodes.at(by_id.at(row)).children.at(index);
    }
};

// 在页面构建函数中：
auto model = std::make_shared<OutlineTreeModel>();
model->nodes = {
    {.id = {1}, .parent = std::nullopt, .name = "src", .children = {{2}, {3}}},
    {.id = {2}, .parent = widget::RowId {1}, .name = "main.cpp", .children = {}},
    {.id = {3}, .parent = widget::RowId {1}, .name = "app.hpp", .children = {}},
};
model->rebuild_index();

auto delegate = std::make_shared<widget::TextItemDelegate>(
    [](const widget::IRowModel& raw, const std::size_t row) {
        return static_cast<const OutlineTreeModel&>(raw).nodes.at(row).name;
    }
);

auto tree = ui.make<widget::TreeView>(widget::SelectionMode::single, 36.0F)
                .width(widget::authoring::fill)
                .height(360.0F)
                .configure([&](widget::TreeView& tv) {
                    tv.set_model(model);
                    tv.set_delegate(delegate);
                    (void)tv.expand({1});
                })
                .build();
```

### 直接构造写法

```cpp
auto tree = widget::TreeView::create(ui, widget::SelectionMode::multiple, 32.0F);
tree->set_model(model);
tree->set_delegate(delegate);
tree->expand_all();
```

---

## 常见用法

### 展开控制与自动定位深层节点

`select(RowId)` 会自动展开目标节点的所有祖先分支并滚动至可见，非常适合“从搜索结果跳转定位到树节点”的交互：

```cpp
// 定位到折叠子树中的深层文件：自动展开所有祖先并滚入视口
(void)tree->select(widget::RowId {2});

// 监听展开变化（事件无载荷，订阅方通过 is_expanded() / row_count() 读取最新状态）
ui.connect(tree->expansion_changed(), [weak_tree = std::weak_ptr<widget::TreeView>(tree)] {
    if (auto tv = weak_tree.lock()) {
        const auto visible_rows = tv->row_count();
        const auto total_nodes = tv->node_count();
        (void)visible_rows;
        (void)total_nodes;
    }
});
```

### 利用 `ItemState` 区分文件夹与叶子节点样式

框架在调用委托时会自动填充 `ItemState::{depth, has_children, expanded}`，自定义 `TypedItemDelegate` 可据此切换目录/文件标签或徽标：

```cpp
class OutlineRowDelegate final: public widget::TypedItemDelegate<OutlineTreeModel> {
protected:
    auto create_typed(
        const widget::BuildContext& ui,
        const OutlineTreeModel& model,
        const widget::ItemBinding& binding
    ) -> std::shared_ptr<scene::NanControl> override {
        return ui.make<widget::Label>(format_text(model, binding)).build();
    }

    void update_typed(
        scene::NanControl& control,
        const OutlineTreeModel& model,
        const widget::ItemBinding& binding
    ) override {
        static_cast<widget::Label&>(control).set_text(format_text(model, binding));
    }

private:
    static auto format_text(const OutlineTreeModel& model, const widget::ItemBinding& binding)
        -> std::string {
        const auto& node = model.nodes.at(binding.model_row);
        if (binding.state.has_children) {
            return (binding.state.expanded ? "[展开] " : "[折叠] ") + node.name;
        }
        return node.name;
    }
};
```

### 调整缩进与展开槽位宽度

```cpp
tree->set_row_height(32.0F);
tree->set_indent_width(20.0F);
tree->set_expander_gutter(20.0F);
```

---

## 行几何与结构布局

`TreeView` 无公开子控件槽位。每条可见行的水平排布如下：

```text
|<── depth * indent_width ──>|<── expander_gutter ──>|<──── 剩余宽度：delegate 行控件 ────>|
          层级缩进               展开三角绘制与命中区              IItemDelegate 输出
```

- **默认几何参数**：`row_height = 36.0F`、`indent_width = 18.0F`、`expander_gutter = 18.0F`、`wheel_step = 40.0F`。
- **展开指示三角**：仅对 `model->has_children(row) == true` 的分支行绘制，由 `TreeView::on_draw` 以 `ColorToken::muted_foreground` 绘制空心三角（线宽 `1.2F`，半边 `3.5F`，折叠朝右、展开朝下）。
- **语义行包装宽度**：无障碍 `SemanticSlot` 覆盖整行全宽（含左侧缩进与展开槽位），便于辅助技术正确识别整行边界。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式入口 | `ui.make<widget::TreeView>(SelectionMode selection_mode = SelectionMode::multiple, float row_height = 36.0F)` | 注入 `BuildContext`；`row_height` 非有限或 `<= 0` 抛 `std::invalid_argument` |
| 静态工厂 | `TreeView::create(const BuildContext& ui, SelectionMode selection_mode = SelectionMode::multiple, float row_height = 36.0F)` | 返回 `std::shared_ptr<TreeView>`（必须由 `shared_ptr` 持有） |
| 构造函数 | `explicit TreeView(const BuildContext& ui, SelectionMode = SelectionMode::multiple, float row_height = 36.0F)` | 直接构造（须配合 `std::make_shared`） |

### 构建器链式方法（`NodeBuilder<TreeView>`）

> 除下表与通用 `NanControl` 布局约束外，`set_model`、`set_delegate`、`set_row_height`、`set_indent_width`、`set_expander_gutter`、`expand*`/`collapse*` 与事件回调请通过 `.configure([](widget::TreeView& tv) { ... })` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.wheel_step(step)` | `float` | 调用 `set_wheel_step(step)` |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### 实例方法参考

#### 模型、委托与几何度量

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_model(std::shared_ptr<ITreeModel> model)` / `model() const noexcept` | `void` / `ITreeModel*` | 事务性替换树模型；与当前 `delegate` 令牌不匹配抛 `std::invalid_argument` 且原状态不变；模型 `reset` 时自动裁剪已消失或变成叶子的展开项并触发 `expansion_changed` |
| `set_delegate(std::shared_ptr<IItemDelegate> delegate)` / `delegate() const noexcept` | `void` / `const std::shared_ptr<IItemDelegate>&` | 替换行委托（默认 `nullptr`）；令牌不匹配抛 `std::invalid_argument`；替换后销毁旧控件与作用域并重建可见窗口 |
| `set_row_height(float row_height)` / `row_height() const noexcept` | `void` / `float` | 统一行高（默认 `36.0F`，须有限且 `> 0`） |
| `set_indent_width(float width)` / `indent_width() const noexcept` | `void` / `float` | 每层缩进宽度（默认 `18.0F`，须有限且 `>= 0`） |
| `set_expander_gutter(float width)` / `expander_gutter() const noexcept` | `void` / `float` | 展开三角槽位宽度（默认 `18.0F`，须有限且 `>= 0`） |

#### 行数、可见序与深度查询

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `row_count() const noexcept` | `std::size_t` | 当前**可见（已展开）**行数（折叠子树不计入） |
| `node_count() const noexcept` | `std::size_t` | 模型全部节点总数（含折叠子树） |
| `item_count() const noexcept` | `std::size_t` | 当前可见窗口内已物化的行控件数 |
| `row_node(RowId row) const` | `scene::NanControl*` | 查询指定 `RowId` 已物化的行控件；窗口外或处于折叠子树内返回 `nullptr` |
| `display_row_for(RowId row) const` | `std::optional<std::size_t>` | 查询 `RowId` 在当前可见展开序列中的下标；未展开或不存在返回 `std::nullopt` |
| `row_id_for_display(std::size_t display_row) const` | `std::optional<RowId>` | 查询可见下标对应的 `RowId`；越界返回 `std::nullopt` |
| `depth_for_display(std::size_t display_row) const` | `std::size_t` | 查询可见下标的缩进深度（根行为 `0`；越界返回 `0`） |
| `has_pending_notifications() const noexcept` | `bool` | 诊断查询：是否存在推迟到 `post_layout` 处理的通知、结构或窗口同步 |

#### 展开状态控制（视图持有）

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `is_expanded(RowId row) const` | `bool` | 查询某节点在当前视图中是否已展开 |
| `expand(RowId row)` / `collapse(RowId row)` / `toggle_expanded(RowId row)` | `bool` | 展开、折叠或切换单个节点；未知节点、叶子节点（展开时）、幂等无变化或 `pending_reset` 期返回 `false`；状态变化时发出 `expansion_changed`（执行期自保活） |
| `expand_all()` / `collapse_all()` | `void` | 展开全部有子节点的节点或全部折叠；仅在集合实际变化时触发 `expansion_changed` |
| `expansion_changed() const noexcept` / `set_on_expansion_changed(std::function<void()>)` | `const reactive::Event<>&` / `void` | 展开状态变更事件与便捷单回调 |

#### 选择、滚动与激活

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `selection() const noexcept` | `const SelectionModel<RowId>&` | 只读访问底层选择模型 |
| `select(RowId row)` | `bool` | 程序化选中节点：未知身份或 `pending_reset` 返回 `false`；自动展开所有祖先（若有祖先展开则触发 `expansion_changed`）、滚入视口并选中目标行（执行期自保活） |
| `clear_selection()` | `void` | 清空选中集合与范围锚点 |
| `selection_changed() const noexcept` / `set_on_selection_changed(std::function<void()>)` | `const reactive::Event<>&` / `void` | 选中集合变更事件与便捷单回调 |
| `scroll_offset() const noexcept` / `maximum_scroll_offset() const noexcept` | `float` / `float` | 查询当前与最大纵向滚动偏移 |
| `set_scroll_offset(float offset)` / `scroll_to_row(std::size_t display_row)` / `set_wheel_step(float step)` | `void` | 设置偏移、滚动揭示指定可见行（首布局前挂起落位）与滚轮步长（默认 `40.0F`，须有限且 `>= 0`） |
| `activated() const noexcept` / `set_on_activated(std::function<void(RowId)>)` | `const reactive::Event<RowId>&` / `void` | `Enter` 激活当前可见行事件与便捷单回调 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `TreeView` 自身可聚焦（`is_focusable() == true`）；获焦/失焦同步刷新可见行的语义焦点态 |
| `Enter` | 非 repeat 按下且当前行可见时触发 `activated(*current_row_)` |
| `Space` | 非 repeat 按下且当前行可见时切换当前行选中态（`selection_.toggle()`） |
| `Right` | 当前行有子节点且折叠时展开它；若已展开则将当前行移至其首个子节点（`single` 模式同步选中） |
| `Left` | 当前行已展开时折叠它；否则若存在可见父节点则将当前行移至父节点（`single` 模式同步选中） |
| `Up` / `Down` / `PageUp` / `PageDown` / `Home` / `End` | 在当前可见展开行序列中移动并滚入视口（支持 repeat；无当前行时自动播种游标）。`single` 模式同步选中，`multiple` 模式仅移动焦点游标 |
| 指针左键点击展开槽位 | 当点击落在分支行的 `[depth * indent_width, depth * indent_width + expander_gutter)` 区间内时，仅切换该行展开态，**不改变**既有选择集合 |
| 指针左键点击行主体 | 聚焦树视图并把当前行滚入视口。普通点击只选该行。在 `multiple` 模式下，`Ctrl+Click` 切换该行，`Shift+Click` 从锚点到目标行按展开后的行序选中（含两端），跳过折叠分支内的行 |
| 鼠标滚轮 | 按 `-delta.y * wheel_step_` 纵向滚动；仅在偏移量实际变化时消费事件 |

折叠分支会保留子节点的选中状态。如果锚点藏在折叠分支内，或已被取消选中，
下一次 Shift 点击只选目标行，并把它设为新锚点。反向选择相同范围时，
锚点跟随最后点击的行，选中序列不变，不会重复触发 `selection_changed()`。

---

## 无障碍语义

| 节点 | `role` | 属性、集合信息与动作说明 |
| --- | --- | --- |
| `TreeView` 根 | `semantics::Role::tree` | `state.{focusable = true, focused}`、`actions = Action::focus` |
| 可见行包装（`SemanticSlot`） | `semantics::Role::tree_item` | 占整行全宽（含缩进与展开槽位），不设置 `label`，暴露 `state.{selected, focused = view_focused && current}`；分支行额外暴露 `state.expanded = bool`，叶子行为 `std::nullopt` |
| 行语义动作 | `on_semantics_action` | 全部行暴露 `Action::activate`（聚焦并选中该行）；折叠分支额外暴露 `Action::increment`（调用 `expand(id)`）；已展开分支额外暴露 `Action::decrement`（调用 `collapse(id)`）；回调均具备宿主释放安全保护 |
| 树集合信息（`collection`） | `level` / `pos_in_set` / `set_size` | `level = depth + 1`（根行为第 `1` 层）；`pos_in_set` 从 `1` 起算；`set_size` 为同父全部兄弟数（所有根行构成一组）。展开子树或滚动视口不会改变其他兄弟编号；超 `uint32_t` 范围的单字段记为 `0`（未知） |

---

## 主题与视觉定制

`TreeView` 无独立配方（无 `set_theme` / `set_override` / `resolved_style`）：

- 展开指示三角自动跟踪主题 `ColorToken::muted_foreground`（主题切换时在 `on_theme_changed` 中重新解析并重绘）；
- 行主体视觉由 `IItemDelegate` 渲染并通过 `ItemState::theme_revision` 感知主题更新（内置 `TextItemDelegate` 的默认配色规则见 [`ListView` 主题与视觉定制](list_view.md#主题与视觉定制)）。

---

## 最佳实践与常见陷阱

- **确保 `ITreeModel` 严格无环且 `RowId` 全局唯一**：`TreeView` 在展开遍历时虽带有 `visited` 集合防止死循环，但错误的有环模型或重复 `RowId` 会导致部分节点被跳过或状态错位。
- **多个 `TreeView` 可以安全共享同一个 `ITreeModel`**：展开状态存储在每个 `TreeView` 实例内部，两个并排树视图展示同一棵目录树时可以各自独立展开与选中。
- **不要在栈上构造 `TreeView`，并记得设置 `set_delegate(...)`**：原因与 [`ListView`](list_view.md#最佳实践与常见陷阱) 相同。
- **合理覆盖 `ITreeModel::depth()` / `has_children()`**：默认 `depth()` 会沿 `parent()` 向上遍历；若节点数量庞大或嵌套很深，可在自定义模型中缓存深度以获得 `O(1)` 查询。
- **为树视图提供有限高度**：同 `ListView`，需置于显式高度或 `Expanded` / `.height(fill)` 有界父容器中以保持虚拟化。

---

## 相关组件

- [`ListView`](list_view.md) —— 扁平一维虚拟化数据列表
- [`DataTable`](data_table.md) —— 多列虚拟化数据表格
- [`Accordion`](accordion.md) —— 静态分组折叠面板（非数据模型驱动）
- [`Collapsible`](collapsible.md) —— 单个可展开/折叠内容区域

---

## 已知边界

- v1 仅支持统一行高（`row_height`），不支持变高行、懒加载子节点、内置滚动条外观或横向滚动。
- v1 暂未提供内置 `disabled` 状态，也未接入行级 `hovered` 跟踪（`ItemState::hovered` 恒为 `false`，`ItemState::enabled` 恒为 `true`）。
- 仅已展开且位于当前可见窗口内的行会出现在场景树与语义树中。
