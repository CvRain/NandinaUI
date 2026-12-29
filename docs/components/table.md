# Table

`Table` 是面向小型静态内容的**全量物化二维表格容器**：所有列共享统一的列轨道（固定宽或弹性 `flex` 权重），每一行按该行单元格的最大自然高度自适应增高，单元格可以是任意 `scene::NanControl`（文本、徽标、开关、按钮或复合容器）。它自身不持有行模型、不负责选择/排序/虚拟化，专注于干净的静态表格式排版与结构化无障碍语义。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/table_dark.png">
  <img alt="Table 组件外观预览" src="images/table_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/table.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Table>(columns = {{}, {}})` |
| 直接工厂 | `widget::Table::create(columns = {{}, {}})` |
| 语义角色 | 根 `semantics::Role::table` → 行 `Role::row` → 表头格 `Role::column_header` / 数据格 `Role::cell` |
| 主题与视觉 | 无独立 `TableRecipe`；排版、底色、边框与内边距由单元格控件或外层容器（[`Card`](card.md) / [`Surface`](surface.md)）决定 |

---

## 何时使用

当表格行数有限、结构在构建时基本确定、或每行需要自然折行/放置任意交互控件时使用 `Table`。数据量较大或需要排序、选择与滚动虚拟化时，应升级为 [`DataTable`](data_table.md)：

| 场景 | 建议 |
| --- | --- |
| 配置摘要表、键值对照表、价格对比表、少量静态记录且需要变高换行或任意子控件 | **本组件**（`Table`） |
| 数十至数千行数据集，需要虚拟化、固定表头、点击表头排序、行/列/格选择或键盘网格导航 | 改用 [`DataTable`](data_table.md) |
| 单列虚拟化数据列表 | 改用 [`ListView`](list_view.md) |
| 带展开/折叠层级的树形虚拟化数据 | 改用 [`TreeView`](tree_view.md) |
| 仅按等宽网格平铺卡片，无表格行/列语义 | 改用 [`Grid`](layout_containers.md#grid) |

---

## 快速开始

### 声明式写法（推荐）

`NodeBuilder<Table>` 提供 `.header_cells(...)` 与可重复链式的 `.row_cells(...)` 简写，直接接受子控件构建器或 `std::shared_ptr<scene::NanControl>`：

```cpp
#include <nandina/widget/badge.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/table.hpp>

auto table = ui.make<widget::Table>(std::vector<widget::TableColumn> {
                 {.width = 160.0F}, // 固定宽度列
                 {.flex = 2.0F},    // 弹性权重列（占剩余宽度的 2/3）
                 {.flex = 1.0F},    // 弹性权重列（占剩余宽度的 1/3）
             })
                 .width(widget::authoring::fill)
                 .configure([](widget::Table& t) {
                     t.set_column_gap(12.0F);
                     t.set_row_gap(8.0F);
                 })
                 .header_cells(
                     ui.make<widget::Label>("模块").typography_role(theme::TypographyRole::label),
                     ui.make<widget::Label>("职责").typography_role(theme::TypographyRole::label),
                     ui.make<widget::Label>("状态").typography_role(theme::TypographyRole::label)
                 )
                 .row_cells(
                     ui.make<widget::Label>("scene"),
                     ui.make<widget::Label>("场景树、布局测量、输入分发与无障碍语义")
                         .text_wrap(theme::TextWrap::wrap),
                     ui.make<widget::Badge>("稳定").tone(theme::BadgeTone::success)
                 )
                 .row_cells(
                     ui.make<widget::Label>("widget"),
                     ui.make<widget::Label>("内置组件、声明式构建器与数据视图")
                         .text_wrap(theme::TextWrap::wrap),
                     ui.make<widget::Badge>("稳定").tone(theme::BadgeTone::success)
                 )
                 .build();
```

### 直接构造写法

```cpp
auto table = widget::Table::create({{.width = 120.0F}, {.flex = 1.0F}});
table->set_column_gap(16.0F);
table->set_row_gap(8.0F);
table->set_header({
    widget::Label::create("键"),
    widget::Label::create("值"),
});
table->add_row({
    widget::Label::create("平台"),
    widget::Label::create("Linux Desktop (SDL3)"),
});
```

---

## 常见用法

### 在单元格内放置交互控件

`Table` 本身不可聚焦也不拦截事件，单元格内的 [`Switch`](switch.md)、[`Button`](button.md) 或 [`Select`](select.md) 可正常获得焦点并响应键盘与指针操作：

```cpp
auto& auto_save = ui.signal<bool>(true);

auto settings = ui.make<widget::Table>(std::vector<widget::TableColumn> {
                    {.flex = 1.0F},
                    {.width = 100.0F},
                })
                    .width(widget::authoring::fill)
                    .configure([](widget::Table& t) { t.set_row_gap(10.0F); })
                    .row_cells(
                        ui.make<widget::Label>("自动保存草稿"),
                        ui.make<widget::Switch>(auto_save, "")
                    )
                    .build();
```

### 配合 `ScrollView` 与 `Card` 构建带边框可滚动摘要表

`Table` 本身不包含背景、外边框与滚动条；将它放进 [`Card`](card.md) 或 `ScrollView` 即可按需获得容器外观与滚动能力：

```cpp
auto card = ui.make<widget::Card>()
                .child(
                    ui.scroll_view(table)
                        .width(widget::authoring::fill)
                        .height(260.0F)
                )
                .build();
```

### 动态整体替换行数据

如需在运行时一次性替换全部正文行，使用 `set_rows(...)`（具备强异常安全：先校验全部新单元格，再销毁旧行）：

```cpp
std::vector<widget::Table::Cells> next_rows;
next_rows.push_back({
    ui.make<widget::Label>("渲染后端").build(),
    ui.make<widget::Label>("SDL GPU SDF / SDL2D").build(),
});
table->set_rows(std::move(next_rows));
```

---

## 列轨道与布局规则

每一列由 `widget::TableColumn` 描述：

```cpp
struct TableColumn {
    std::optional<float> width; // 固定逻辑宽度（>= 0 且有限）；缺省时按 flex 参与弹性分配
    float flex = 1.0F;          // 弹性权重（> 0 且有限）
};
```

- **有限可用宽度（如 `.width(fill)` 或固定宽度父容器）**：固定列先占据各自 `*width` 与列间距 `column_gap * (columns - 1)`，剩余空间 `max(0, available - reserved)` 按各弹性列的 `flex` 权重比例分配。
- **无界可用宽度（如横向无界父容器）**：固定列取 `*width`；每个弹性列取表头与所有正文行在该列的自然（`loose()`）测量宽度最大值。若外层容器随后恰好按此固有宽度安排 `Table`，布局阶段会保持该固有列宽分配，不会二次切回权重重算。
- **自然行高**：列宽确定后，每行内每个单元格均在紧列宽约束（`min_width = max_width = col_width`）下测量高度，行高取该行所有单元格测量高度的最大值；换行文本会自动撑高所在行而不挤压相邻行。
- **裁剪与数值安全**：`Table` 与内部行/单元格包装节点默认启用 `ControlOverflow::clip`；当固定列宽与 `column_gap` 总和、行间距总和或自然总尺寸超出有限 `float` 范围时，相关配置或布局会抛出 `std::invalid_argument`，避免 `inf`/`NaN` 污染父级布局。

---

## 结构与槽位

`Table` 在内部自动维护三层结构（调用方只需传入普通内容控件，无需手动构建行或格包装）：

```text
Table (Role::table)
 ├─ Row host (Role::row)           ← 若有表头，始终排在首行
 │   ├─ Cell slot (Role::column_header) → 用户表头控件
 │   └─ ...
 └─ Row host (Role::row)           ← 正文行按添加顺序排列
     ├─ Cell slot (Role::cell)          → 用户正文控件
     └─ ...
```

**单元格合法性校验**：每行单元格数量必须等于当前列数（否则抛 `std::invalid_argument`）；每个单元格必须非空（`std::invalid_argument`）、在当次调用中互不重复、不是表格自身或其祖先、未挂载到任何父节点或场景树（`std::logic_error`），且不得携带与单元格槽位冲突的锚点约束。任何校验失败都会抛出异常且**完整保留原有表格内容**。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式入口 | `ui.make<widget::Table>(std::vector<TableColumn> columns = {{}, {}})` | 默认创建两列等权弹性表格 |
| 静态工厂 | `Table::create(std::vector<TableColumn> columns = {{}, {}})` | 返回 `std::shared_ptr<Table>`；空列数组或非法轨道抛 `std::invalid_argument` |
| 构造函数 | `explicit Table(std::vector<TableColumn> columns = {{}, {}})` | 直接构造 |

### 构建器链式方法（`NodeBuilder<Table>`）

> 除下表与通用 `NanControl` 布局约束外，`set_columns`、`set_rows`、`set_column_gap`、`set_row_gap`、`clear_header`、`clear_rows` 无独立简写，请通过 `.configure([](widget::Table& t) { ... })` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.header_cells(cell...)` | 任意数量 `NodeBuilder` 或 `shared_ptr<NanControl>` | 物化参数并调用 `set_header(...)`（数量须匹配列数） |
| `.row_cells(cell...)` | 任意数量 `NodeBuilder` 或 `shared_ptr<NanControl>` | 物化参数并调用 `add_row(...)`（可连续多次调用以添加多行） |

### 实例方法参考

#### 列与间距配置

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_columns(std::vector<TableColumn> columns)` | `void` | 更新列定义；要求非空、各列 `flex > 0`、`width >= 0` 且固定宽与列间距之和有限（否则抛 `std::invalid_argument`）；当已存在表头或正文行时禁止改变列数（抛 `std::logic_error`），但允许在列数不变时调整列宽或 `flex` |
| `columns() const noexcept` | `const std::vector<TableColumn>&` | 返回当前列轨道定义 |
| `set_column_gap(float gap)` / `column_gap() const noexcept` | `void` / `float` | 设置或查询列间距（默认 `0.0F`）；非有限、`< 0` 或轨道加间距和溢出抛 `std::invalid_argument` |
| `set_row_gap(float gap)` / `row_gap() const noexcept` | `void` / `float` | 设置或查询行间距（默认 `0.0F`）；非有限、`< 0` 或 `row_gap * (total_rows - 1)` 溢出抛 `std::invalid_argument` |

#### 表头、正文行与查询

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_header(Cells cells)` | `void` | 设置或替换单行表头（旧表头销毁）；即使在已有正文行之后设置，也会自动调整子节点顺序确保表头排在首行（布局遍历期安全延迟排布） |
| `clear_header()` / `has_header() const noexcept` | `void` / `bool` | 移除表头或查询是否存在表头 |
| `add_row(Cells cells)` | `void` | 追加一行正文 |
| `set_rows(std::vector<Cells> rows)` | `void` | 事务性替换全部正文行（先校验全部新行与行间距总和，再移除旧行） |
| `clear_rows()` | `void` | 清空全部正文行（等价于 `set_rows({})`，不影响表头） |
| `row_count() const noexcept` | `std::size_t` | 返回正文行数（不含表头） |
| `header_cell(std::size_t column) const` | `scene::NanControl*` | 查询指定列的原始表头内容节点；无表头或下标越界抛 `std::out_of_range` |
| `cell(std::size_t row, std::size_t column) const` | `scene::NanControl*` | 查询指定行列的原始正文内容节点；下标越界抛 `std::out_of_range` |

---

## 交互行为（键盘、指针与焦点）

`Table` 是纯布局与语义容器，自身不消费指针或键盘事件，也不可聚焦：

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 跳过 `Table` 自身，直接按文档顺序在单元格内的可聚焦子控件间移动 |
| 指针与滚轮 | 透传给单元格内容控件；需要滚动时由外层 `ScrollView` 处理 |

---

## 无障碍语义

| 节点层级 | `role` | 说明 |
| --- | --- | --- |
| `Table` 根 | `semantics::Role::table` | 不可聚焦，结构化表根 |
| 表头与正文行包装 | `semantics::Role::row` | 表头行始终位于正文行之前，确保读屏按“表头 → 逐行正文”顺序遍历 |
| 表头格包装 | `semantics::Role::column_header` | 包裹对应表头内容控件 |
| 正文格包装 | `semantics::Role::cell` | 包裹对应正文内容控件 |
| 单元格内部控件 | 保留原角色与动作 | 按钮、复选框、标签等语义与动作完整保留 |

---

## 主题与视觉定制

`Table` 不定义独立 `Recipe`，所有视觉样式均由组合实现：

- 文本与表头样式由单元格内的 [`Label`](label.md)（如 `.typography_role(theme::TypographyRole::label)` / `.color_token(...)`）控制；
- 行背景、斑马纹或单元格内边距可通过在单元格外包一层 [`Surface`](surface.md) 或 `Padding` 实现；
- 整体卡片边框与阴影通过外层 [`Card`](card.md) 承载。

---

## 最佳实践与常见陷阱

- **修改列数前先清空数据**：若需把 2 列表格改为 3 列，必须先调用 `clear_header()` 与 `clear_rows()`，否则 `set_columns(...)` 会抛出 `std::logic_error`。
- **不要把同一个控件实例放进多个单元格**：同一表格中重复传入同一个 `shared_ptr<NanControl>` 或传入已挂树节点都会触发 `std::logic_error`。
- **有限宽度下开启长文本换行**：若弹性列内放置较长 [`Label`](label.md)，建议显式设置 `.text_wrap(theme::TextWrap::wrap)`（或 `.text_overflow(theme::TextOverflow::ellipsis)`），避免在单元格裁剪边界被截断。
- **超过数十行的数据请迁移到 `DataTable`**：`Table` 会全量创建所有行和单元格节点；大数据集继续使用 `Table` 会显著增加首次构建与布局开销。

---

## 相关组件

- [`DataTable`](data_table.md) —— 虚拟化多列数据表格，支持 `IRowModel`、排序、选择与二维键盘导航
- [`ListView`](list_view.md) —— 虚拟化一维数据列表
- [`Card`](card.md) —— 常用于为 `Table` 提供外框、背景与阴影
- [`Divider`](divider.md) —— 在静态表头与正文间提供视觉分隔（配合单元格或外层容器）

---

## 已知边界

- 静态全量物化、不内置滚动、不支持虚拟化。
- 不支持行/单元格选择、列排序、合并单元格（`colspan`/`rowspan`）、粘性表头（sticky header）或拖拽调整列宽。
