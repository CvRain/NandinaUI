# ListView

`ListView` 是基于非模板数据视图契约的**一维等高虚拟化数据列表**：行数据由 `IRowModel` 提供，行视觉由可复用的 `IItemDelegate`（内置 `TextItemDelegate` 或自定义 `TypedItemDelegate`）渲染，选中状态由 `SelectionModel<RowId>` 按稳定行身份维护。`ListView` 自带纵向滚动视口并仅物化当前可见窗口内的行控件，可稳定承载数千至上万行列表数据。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/list_view_dark.png">
  <img alt="ListView 组件外观预览" src="images/list_view_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/list_view.hpp>`（数据契约头全部为 `public`，见[数据视图分层](#数据视图分层与辅助头文件)） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::ListView>(selection_mode = SelectionMode::multiple, row_height = 36.0F)` |
| 直接工厂 | `widget::ListView::create(ui, selection_mode = SelectionMode::multiple, row_height = 36.0F)` |
| 语义角色 | 根 `semantics::Role::list`，各可见行包装为 `semantics::Role::list_item` |
| 主题与视觉 | 无独立 `ListViewRecipe`；行视觉由 `IItemDelegate` 消费主题并随 `ItemState::theme_revision` 同步更新 |

---

## 何时使用

| 场景 | 建议 |
| --- | --- |
| 单列数据列表（几十至数万行），需要等高虚拟化、单选/多选、键盘导航与 `Enter` 激活 | **本组件**（`ListView`） |
| 多列数据、固定表头、点击表头排序或二维网格导航 | 改用 [`DataTable`](data_table.md) |
| 带父子层级与展开/折叠控制的树形虚拟化数据 | 改用 [`TreeView`](tree_view.md) |
| 少量静态或变高声明式条目，需要全量渲染 | 改用 `ForEach` / `Column` 搭配 `ScrollView` |
| 静态多列内容对照表 | 改用 [`Table`](table.md) |

---

## 数据视图分层与辅助头文件

`ListView` 与 [`DataTable`](data_table.md)、[`TreeView`](tree_view.md) 共享同一套 `public` 数据视图契约（全部位于 `nandina::widget`）：

```text
IRowModel / TypedRowModelBase<M>  ──▶ 提供 row_count()、稳定 RowId、reset/data_changed 事件
IItemDelegate / TypedItemDelegate ──▶ 负责可见窗口内行控件的创建（create_item）与复用更新（update_item）
SelectionModel<RowId>             ──▶ 按稳定 RowId 管理 single/multiple 选中集合与 Shift 范围锚点
```

| 头文件 | 核心导出符号 |
| --- | --- |
| `<nandina/widget/list_view.hpp>` | `ListView` |
| `<nandina/widget/row_model.hpp>` | `IRowModel`、`RowModelBase`、`TypedRowModelBase<Derived>`、`RowRange`、`model_type_token_of<T>()` |
| `<nandina/widget/data_identity.hpp>` | `RowId`、`ModelIndex`（含 `std::hash` 特化） |
| `<nandina/widget/item_delegate.hpp>` | `ItemState`、`ItemBinding`、`IItemDelegate`、`TypedItemDelegate<M>`、`TextItemDelegate` |
| `<nandina/widget/selection_model.hpp>` | `SelectionMode`、`SelectionModel<Key>` |

---

## 快速开始

### 声明式写法（推荐）

定义继承自 `TypedRowModelBase<Derived>` 的模型，将模型与 `IItemDelegate` 注入 `ListView` 即可运行（注意：默认 `delegate` 为 `nullptr`，**必须同时设置 `set_model` 和 `set_delegate`** 才会物化行控件）：

```cpp
#include <nandina/widget/list_view.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct FileEntry {
    std::uint64_t id = 0;
    std::string name;
};

class FileListModel final: public nandina::widget::TypedRowModelBase<FileListModel> {
public:
    std::vector<FileEntry> entries;

    [[nodiscard]] auto row_count() const noexcept -> std::size_t override {
        return entries.size();
    }

    [[nodiscard]] auto row_id(const std::size_t row) const -> nandina::widget::RowId override {
        return {.value = entries.at(row).id};
    }

    void rename(const std::size_t row, std::string name) {
        entries.at(row).name = std::move(name);
        notify_data_changed({.first = row, .last_exclusive = row + 1});
    }

    void replace_all(std::vector<FileEntry> next) {
        entries = std::move(next);
        notify_reset();
    }
};

// 在页面构建函数中：
auto model = std::make_shared<FileListModel>();
model->entries = {
    {.id = 101, .name = "README.md"},
    {.id = 102, .name = "meson.build"},
    {.id = 103, .name = "main.cpp"},
};

auto delegate = std::make_shared<widget::TextItemDelegate>(
    [](const widget::IRowModel& raw, const std::size_t row) {
        const auto& typed = static_cast<const FileListModel&>(raw);
        return typed.entries.at(row).name;
    }
);

auto list = ui.make<widget::ListView>(widget::SelectionMode::multiple, 36.0F)
                .width(widget::authoring::fill)
                .height(320.0F)
                .wheel_step(40.0F)
                .configure([&](widget::ListView& lv) {
                    lv.set_model(model);
                    lv.set_delegate(delegate);
                })
                .build();
```

### 直接构造写法

`ListView` 必须以 `std::shared_ptr` 持有（禁止栈上构造，见[最佳实践与常见陷阱](#最佳实践与常见陷阱)）：

```cpp
auto list = widget::ListView::create(ui, widget::SelectionMode::single, 40.0F);
list->set_model(model);
list->set_delegate(delegate);
```

---

## 常见用法

### 自定义复合行委托（`TypedItemDelegate<ModelT>`）

需要为每行渲染图标、主副文案或状态徽标时，继承 `TypedItemDelegate<ModelT>`。它在每次转换前都会做无 RTTI 类型令牌校验，避免错误的 `static_cast`：

```cpp
#include <nandina/widget/badge.hpp>
#include <nandina/widget/label.hpp>

class FileRowDelegate final: public widget::TypedItemDelegate<FileListModel> {
protected:
    auto create_typed(
        const widget::BuildContext& ui,
        const FileListModel& model,
        const widget::ItemBinding& binding
    ) -> std::shared_ptr<scene::NanControl> override {
        // create_typed 收到的是该行专属 item-scoped BuildContext，可安全创建子控件或绑定
        return ui.row(
                     ui.make<widget::Label>(model.entries.at(binding.model_row).name),
                     ui.make<widget::Badge>(binding.state.selected ? "已选" : "文件")
                 )
            .gap(8.0F)
            .build();
    }

    void update_typed(
        scene::NanControl& control,
        const FileListModel& model,
        const widget::ItemBinding& binding
    ) override {
        // update_typed 会在滚动、悬停、选中与数据刷新时反复调用：只更新控件属性，不新建订阅
        auto& row = static_cast<widget::Row&>(control);
        auto* name_label = static_cast<widget::Label*>(row.get_child(0));
        auto* badge = static_cast<widget::Badge*>(row.get_child(1));
        name_label->set_text(model.entries.at(binding.model_row).name);
        badge->set_text(binding.state.selected ? "已选" : "文件");
        badge->set_tone(
            binding.state.selected ? theme::BadgeTone::primary : theme::BadgeTone::neutral
        );
    }
};
```

### 监听选中变化与 `Enter` 激活

使用 `ui.connect(...)` 订阅多播事件 `selection_changed()` / `activated()`，或直接调用 `set_on_selection_changed(...)` / `set_on_activated(...)`：

```cpp
ui.connect(list->selection_changed(), [weak_list = std::weak_ptr<widget::ListView>(list)] {
    if (auto lv = weak_list.lock()) {
        const auto& ids = lv->selection().selected(); // 按首次选中顺序排列的 std::vector<RowId>
        (void)ids;
    }
});

ui.connect(list->activated(), [](const widget::RowId id) {
    // 用户在当前行按下 Enter 时打开对应条目
    (void)id;
});
```

### 禁用态与滚动定位

```cpp
// 禁用列表交互：清理悬停与焦点，并向 delegate 传入 ItemState::enabled = false
list->set_disabled(true);

// 程序化选中并自动滚入视口（首布局前调用会挂起到 on_layout 自动落位）
list->set_disabled(false);
(void)list->select({.value = 103});
```

---

## 结构与数据流

`ListView` 无公开子控件槽位。内部持有一个 `ItemHost`，根据当前视口高度与 `scroll_offset()` 计算可见窗口 `[visible_first, visible_end)`，仅对该窗口内的行调用 `IItemDelegate::create_item` / `update_item`（传入的 `ItemBinding::column == nullptr`、`ItemState::depth == 0`、`has_children == false`、`expanded == false`）。

**帧遍历期通知延迟机制**：若模型在布局或绘制遍历期间发出 `reset` / `data_changed`，或程序在遍历期调用 `set_scroll_offset()` / `set_row_height()`，`ListView` 会将节点增删推迟到 `tree->post_layout(...)` 批量执行，避免遍历期间破坏场景树结构。若在 `pending_reset` 期间调用 `select()`，将暂时返回 `false`；重置引发的选择保留回调若抛出异常，视图仍会先按新模型完成视口同步，再重新抛出异常。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式入口 | `ui.make<widget::ListView>(SelectionMode selection_mode = SelectionMode::multiple, float row_height = 36.0F)` | 注入 `BuildContext`；`row_height` 非有限或 `<= 0` 抛 `std::invalid_argument` |
| 静态工厂 | `ListView::create(const BuildContext& ui, SelectionMode selection_mode = SelectionMode::multiple, float row_height = 36.0F)` | 返回 `std::shared_ptr<ListView>`（必须由 `shared_ptr` 持有） |
| 构造函数 | `explicit ListView(const BuildContext& ui, SelectionMode = SelectionMode::multiple, float row_height = 36.0F)` | 直接构造（须配合 `std::make_shared`） |

### 构建器链式方法（`NodeBuilder<ListView>`）

> 除下表与通用 `NanControl` 布局约束外，`set_model`、`set_delegate`、`set_row_height`、`set_on_selection_changed`、`set_on_activated` 等请通过 `.configure([](widget::ListView& lv) { ... })` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.wheel_step(step)` | `float` | 调用 `set_wheel_step(step)` |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### 实例方法参考

#### 模型与委托

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_model(std::shared_ptr<IRowModel> model)` / `model() const noexcept` | `void` / `IRowModel*` | 事务性替换模型：先校验与当前 `delegate` 的类型令牌匹配，不匹配抛 `std::invalid_argument` 且原状态不变；替换成功会重置全部已物化项并按新模型保留仍存活的选中 `RowId` |
| `set_delegate(std::shared_ptr<IItemDelegate> delegate)` / `delegate() const noexcept` | `void` / `const std::shared_ptr<IItemDelegate>&` | 替换行委托（默认 `nullptr`）；令牌与当前模型不匹配抛 `std::invalid_argument`；替换时会销毁旧委托创建的控件与作用域并重建可见窗口 |

#### 行高与节点查询

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_row_height(float row_height)` / `row_height() const noexcept` | `void` / `float` | 设置或查询统一行高（默认 `36.0F`）；非有限或 `<= 0` 抛 `std::invalid_argument`；行内控件自然高度不会撑高行高 |
| `row_count() const noexcept` | `std::size_t` | 模型总行数（含未物化行） |
| `item_count() const noexcept` | `std::size_t` | 当前已物化的可见窗口行数 |
| `row_node(RowId row) const` | `scene::NanControl*` | 查询指定 `RowId` 已物化的行控件；窗口外或未物化返回 `nullptr` |
| `display_row_for(RowId row) const` | `std::optional<std::size_t>` | 查询稳定 `RowId` 对应的行下标 |
| `row_id_for_display(std::size_t display_row) const` | `std::optional<RowId>` | 查询指定行下标的 `RowId`；越界返回 `std::nullopt` |
| `has_pending_notifications() const noexcept` | `bool` | 诊断查询：是否存在挂起到 `post_layout` 的模型通知或窗口同步 |

#### 选择与激活

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `selection() const noexcept` | `const SelectionModel<RowId>&` | 只读访问底层选择模型（`selected()`、`contains()`、`count()`、`first_selected()`、`anchor()`、`mode()`） |
| `select(RowId row)` | `bool` | 程序化选中并滚入视口；`pending_reset` 或未知 `RowId` 返回 `false`；有效身份（即便已选中）返回 `true`（`single` 替换、`multiple` 追加）；执行期自保活 |
| `clear_selection()` | `void` | 清空选中集合与范围锚点（执行期自保活） |
| `selection_changed() const noexcept` / `set_on_selection_changed(std::function<void()>)` | `const reactive::Event<>&` / `void` | 选中集合变更事件与便捷单回调 |
| `activated() const noexcept` / `set_on_activated(std::function<void(RowId)>)` | `const reactive::Event<RowId>&` / `void` | `Enter` 激活当前行事件与便捷单回调 |

#### 纵向视口与禁用态

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `scroll_offset() const noexcept` / `maximum_scroll_offset() const noexcept` | `float` / `float` | 查询当前与最大纵向滚动偏移（视口高度 `<= 0` 时最大偏移为 `0`） |
| `set_scroll_offset(float offset)` | `void` | 设置纵向滚动偏移（自动夹取到 `[0, maximum_scroll_offset()]` 并取消挂起的 `scroll_to_row`） |
| `scroll_to_row(std::size_t display_row)` | `void` | 滚动使目标行完整可见；首布局前（高度 `<= 0`）自动挂起至 `on_layout` 落位 |
| `set_wheel_step(float step)` | `void` | 设置滚轮单刻度步长（默认 `40.0F`）；非有限或 `< 0` 抛 `std::invalid_argument` |
| `set_disabled(bool disabled)` / `disabled() const noexcept` | `void` / `bool` | 切换或查询禁用态（默认 `false`）；禁用时清零悬停、若持有焦点则释放焦点、刷新语义并向委托传入 `ItemState::enabled = false` |

---

## 交互行为（键盘、指针与焦点）

行内委托创建的可交互子控件（如按钮）先于 `ListView` 处理事件；未被子控件消费的事件冒泡到 `ListView` 后按以下规则响应：

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `!disabled()` 时可获得焦点（`is_focusable() == true`）；获焦/失焦同步刷新可见行的语义焦点态 |
| `Enter` | 非 repeat 按下且存在当前行时触发 `activated(*current_row_)` |
| `Space` | 非 repeat 按下且存在当前行时切换当前行选中态（`selection_.toggle()`） |
| `Up` / `Down` / `PageUp` / `PageDown` / `Home` / `End` | 移动当前行游标并滚入视口（支持 repeat）；若尚无当前行则自动播种游标（`Home` 落首行、`End` 落末行、`Up`/`PageUp` 落可见窗底、`Down`/`PageDown` 落可见窗顶）。`single` 模式同步选中，`multiple` 模式仅移动焦点游标 |
| 指针移动 / 移出 | 追踪 `hovered_row_`，仅增量更新受影响的 1~2 行（不重建节点）；移出控件、滚动离窗、模型重置或禁用时清空 |
| 指针左键点击 | 聚焦列表并把当前行滚入视口。普通点击只选该行。在 `multiple` 模式下，`Ctrl+Click` 切换该行，`Shift+Click` 按模型行序选中从锚点到目标行的全部行（含两端）。没有锚点时只选目标行 |
| 鼠标滚轮 | 按 `-delta.y * wheel_step_` 纵向滚动并刷新指针下悬停行；仅在偏移量实际变化时消费事件（到顶/到底后冒泡给外层容器） |
| 禁用态（`disabled() == true`） | 不可聚焦，忽略全部指针、键盘、滚轮与语义激活操作 |

多选时，先点击第 2 行，按住 Shift 点击第 5 行，再按住 Shift 点击第 2 行。
最后一次点击仍选中第 2 到第 5 行，`selection().anchor()` 回到第 2 行，
因此下次范围选择从第 2 行开始。仅改变锚点不会触发 `selection_changed()`。
用 Ctrl 取消选中锚点行会清空锚点，取消其他行则保留锚点。

---

## 无障碍语义

| 节点 | `role` | 属性、集合信息与动作说明 |
| --- | --- | --- |
| `ListView` 根 | `semantics::Role::list` | `state.{focusable = !disabled(), focused, disabled}`；`actions = disabled() ? Action::none : Action::focus` |
| 可见行包装（`SemanticSlot`） | `semantics::Role::list_item` | 按显示序排列、占整行边界、不拦截指针命中；不设置 `label` / `value`；暴露 `state.{selected, focused = view_focused && current, disabled}` 与 `actions = disabled() ? Action::none : Action::activate`（激活时聚焦列表并选中该行，允许回调内释放宿主） |
| 行集合信息（`collection`） | `pos_in_set` / `set_size` / `level` | `pos_in_set = model_row + 1`、`set_size = row_count()`、`level = 0`；按整个模型计算不受滚动窗口影响；单字段超出 `uint32_t` 范围时仅该字段报 `0`（未知） |

---

## 主题与视觉定制

`ListView` 无独立配方（无 `set_theme` / `set_override` / `resolved_style`），行外观完全由委托负责并在全局主题变更时通过 `ItemState::theme_revision` 触发刷新：

- **内置 `TextItemDelegate` 默认视觉**：
  - 排版：`TypographyRole::label`、单行省略（`ellipsis`）、垂直居中、水平内边距 `6.0F`、圆角 `4.0F`；
  - 常规文字 `ColorToken::surface_foreground`；
  - 选中态底色 `ColorToken::accent` + 文字 `ColorToken::accent_foreground`；
  - 悬停态底色 `ColorToken::muted`（未选中且未禁用时）；
  - 当前游标行描边 `ColorToken::ring`（线宽 `1.5F`）；
  - 禁用态文字 `ColorToken::muted_foreground` 并整体乘以 `tokens.opacity.disabled`。

---

## 最佳实践与常见陷阱

- **不要在栈上构造 `ListView`**：窗口延迟同步依赖 `shared_from_this()` 注册 `post_layout` 回调，栈上对象在首次布局时会抛出 `std::bad_weak_ptr`；请始终使用 `ui.make<widget::ListView>(...)` 或 `ListView::create(...)`。
- **别忘了同时设置 `set_delegate(...)`**：默认 `delegate` 为空，仅调用 `set_model(...)` 时 `item_count()` 为 `0` 且界面空白。
- **为列表提供有界高度**：虚拟化依赖有界视口（显式 `.height(...)` 或放入 `Expanded` / `.height(widget::authoring::fill)`）。声明 `fill`/`percent` 高度的 `ListView` 在离树预排阶段会返回 `min_height` 避免全模型物化，但若在真实布局阶段将其直接塞进纵向无界的 `ScrollView`，仍会按全量行数撑开失去虚拟化收益。
- **不要在 `update_item` 中注册订阅**：`ItemBinding` 与 `BuildContext` 仅在当次调用有效；持久化绑定只能在 `create_item` 提供的 item-scoped `BuildContext` 中建立，行滑出视口或列表离树时会自动释放作用域。
- **使用稳定业务主键作为 `RowId`**：切忌把数组索引当 `RowId`，否则插入或删除前置行会导致选中态漂移。

---

## 相关组件

- [`DataTable`](data_table.md) —— 多列虚拟化数据表格，支持排序与二维网格导航
- [`TreeView`](tree_view.md) —— 基于 `ITreeModel` 的层级虚拟化树视图
- [`Table`](table.md) —— 静态全量物化表格

---

## 已知边界

- 仅支持统一行高（`row_height`），不支持变高行。
- 无内置滚动条滑块外观与横向滚动。
- 仅已物化的可见窗口行会出现在场景树与语义树中。
