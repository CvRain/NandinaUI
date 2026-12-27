# 布局与尺寸模型

本手册面向使用 NandinaUI 1.0 开发桌面应用的 C++26 开发者，系统说明场景树控件的**两步布局协议**、**约束与尺寸原语**、**优先级与单次收敛规则**、**预排与虚拟化高度契约**、**溢出裁剪模型**以及**锚点布局系统**。

> 如需查阅全部内置布局容器（`Column`、`Row`、`Flex`、`Wrap`、`Stack`、`Grid`、`Padding`、`Center`、`ScrollView`、`AnchorCanvas` 等）的逐项方法表，请配套阅读 [布局容器与尺寸原语参考](../components/layout_containers.md)。

| 头文件 | 命名空间 | 核心符号 |
| --- | --- | --- |
| `<nandina/foundation/geometry.hpp>` | `nandina::foundation` | `NanPoint`、`NanSize`、`NanRect`、`NanInsets` |
| `<nandina/foundation/layout_constraints.hpp>` | `nandina::foundation` | `NanLayoutConstraints` |
| `<nandina/scene/control.hpp>` | `nandina::scene` | `NanControl`、`ControlSizeSpec`、`LayoutLength`、`content`、`fill`、`percent`、`ControlOverflow`、`LayoutFlexPolicy`、`ChildAxisAssignment` |
| `<nandina/scene/scene_tree.hpp>` | `nandina::scene` | `NanSceneTree::layout_root`、`layout_pass_active`、`post_layout` |
| `<nandina/scene/frame_scheduler.hpp>` | `nandina::scene` | `FramePhase`、`DirtyFlags`、`layout_size_epsilon` |
| `<nandina/scene/anchors.hpp>` / `<nandina/scene/node_ref.hpp>` | `nandina::scene` | `AnchorLine`、`AnchorTarget`、`AnchorLines`、`AnchorSpec`、`NodeRef<T>` |
| `<nandina/scene/anchor_canvas.hpp>` | `nandina::scene` | `AnchorCanvas` |
| `<nandina/widget/layout.hpp>` | `nandina::widget` | `LayoutAlignment`、`LayoutAxis`、`Column`、`Row`、`Flex`、`Wrap`（`Flow`）、`Stack`、`Padding`、`Center`、`Expanded`、`FlexItem` |

---

## 1. 核心心智模型：两步布局协议

NandinaUI 所有参与排版的控件均继承自 `scene::NanControl`。控件的局部坐标系以**自身左上角 `(0, 0)` 为原点**，局部矩形为 `[0, 0, width, height]`（`local_rect()`）。

整套布局系统遵循一条简单而严格的原则：**约束向下传递，尺寸向上汇报，位置由父容器决定**。

```mermaid
flowchart LR
    P["父容器 on_measure / on_layout"] -->|"1. measure_layout(constraints)"| C["子控件 on_measure(effective)"]
    C -->|"2. 返回测量尺寸 NanSize"| P
    P -->|"3. 计算落点并调用 layout_to(rect)"| C2["子控件 on_layout()"]
```

### 1.1 `measure_layout` 与 `layout_to`

一次完整的布局由两个公开入口驱动，自定义控件只需覆写对应的受保护钩子：

| 阶段 | 公开入口（父容器调用） | 子类覆写钩子 | 职责与契约 |
| --- | --- | --- | --- |
| 测量（Measure） | `measure_layout(constraints)` 或 `measure_layout_with_basis(constraints, percentage_basis)` | `on_measure(effective_constraints)` | 解析自身 `ControlSizeSpec`，合成有效约束并调用 `on_measure()`，把返回值夹紧后缓存为 `measured_size()` 并返回给父容器 |
| 排列（Arrange） | `layout_to(rect)` | `on_layout()` | 清除当前节点的布局脏标志，写入 `position()` 与 `size()`，调用 `on_layout()` 摆放全部可见子控件 |

- **只读尺寸查询**：`measured_size()` 返回最近一次测量的结果；`size()` / `width()` / `height()` 返回已提交的布局尺寸；`last_layout_constraints()` 返回最近一次传入的原始约束。
- **单次收敛与 `layout_size_epsilon`**：框架内定义 `scene::layout_size_epsilon = 0.001F`（千分之一逻辑像素）。当 `set_size()` 写入的新旧尺寸差不超过该阈值时，虽然仍会精确记录数值，但不会触发 `DirtyFlags::paint | DirtyFlags::transform` 或向上标脏，避免浮点运算顺序差异（如折行文本高度与紧约束反推值之间的 `1e-5` 噪声）引发无限重排。
- **布局期内的尺寸写入不反向标脏**：在 `NanSceneTree::layout_root()` 执行期间（`tree->layout_pass_active() == true`），`set_size()` 被视为布局输出而非输入变更，不会把父容器重新标脏；在布局期外（例如外部 setter 改变控件属性）调用则会正常向上传播脏标志。
- **异常安全**：若 `on_layout()` 抛出异常（例如 `AnchorCanvas` 检测到非法锚点循环），`layout_to()` 会先重新调用 `mark_layout_dirty()` 再向外传播异常，防止节点停留在「已清脏却未完成排版」的不一致状态。

### 1.2 帧内布局执行与 `post_layout`

在窗口主循环中，`NanSceneTree::layout_root(viewport_size)` 负责驱动整棵树的布局：

1. 进入 `FramePhase::layout` 阶段：若根节点（或嵌套 `LayerStack` 中的屏幕空间图层）布局脏或视口尺寸发生变化，向其传入 `NanLayoutConstraints::tight(viewport_size)` 执行 `measure_layout()` 与 `layout_to()`。
2. 刷出布局期间产生的延迟树变更（`flush_tree_mutations()`）。
3. 进入 `FramePhase::post_layout` 阶段：执行所有通过 `tree.post_layout(action)` 登记的一次性回调（典型例子是 `ScrollView::request_scroll_to_end()`，它在确定内容总高后再把滚动偏移移到底部）。
4. 若 `post_layout` 回调触发了新的布局需求，框架**最多在当前帧再补跑一轮** `FramePhase::layout`；若之后仍有新增标脏，则自然留待下一帧处理，保证单帧开销有界。
5. 若本帧实际执行了布局，自动标记无障碍语义树脏（`mark_semantics_dirty()`）。

### 1.3 基础几何类型速查

`<nandina/foundation/geometry.hpp>` 提供了四个值语义几何类型，全部使用逻辑像素（`float`）：

| 类型 | 关键构造与方法 | 注意事项 |
| --- | --- | --- |
| `NanPoint` | `NanPoint(x, y)`、`zero()`、`get_x()`、`get_y()`、`length()`、`lerp()` | 屏幕坐标系：`x` 向右递增，`y` 向下递增 |
| `NanSize` | `NanSize(w, h)`、`zero()`、`one()`、`is_empty()`、`is_valid()`、`constrain(min, max)` | 约定宽高非负 |
| `NanRect` | `from_xywh(x, y, w, h)`、`from_ltrb(l, t, r, b)`、`from_origin_size(o, s)`、`inset_by(insets)`、`intersected(r)`、`united(r)` | 内部按 `(left, top, right, bottom)` 存储 |
| `NanInsets` | `all(v)`、`symmetric(h, v)`、`horizontal(v)`、`vertical(v)`、`only_left(v)` / `only_right(v)` / `only_top(v)` / `only_bottom(v)`、`horizontal_sum()`、`vertical_sum()` | 原始构造函数顺序是 **`NanInsets(left, right, top, bottom)`**，请优先使用命名工厂避免顺序写反 |

---

## 2. `NanLayoutConstraints` 约束体系

`foundation::NanLayoutConstraints` 描述父容器允许子控件取用的最小与最大逻辑尺寸区间：

```cpp
struct NanLayoutConstraints {
    float min_width  = 0.0F;
    float max_width  = std::numeric_limits<float>::infinity();
    float min_height = 0.0F;
    float max_height = std::numeric_limits<float>::infinity();

    [[nodiscard]] static auto loose() -> NanLayoutConstraints;
    [[nodiscard]] static auto tight(NanSize size) -> NanLayoutConstraints;
    [[nodiscard]] auto constrain(NanSize size) const -> NanSize;
    [[nodiscard]] auto deflated(NanInsets insets) const -> NanLayoutConstraints;
};
```

### 2.1 四种典型约束形态

| 形态 | 数值特征 | 常见来源 | 对子控件的含义 |
| --- | --- | --- | --- |
| **松无界（`loose()`）** | `min = 0, max = +inf` | 离树预排、`ScrollAxis::both` 视口 | 不限尺寸，按自身自然内容上报 |
| **紧约束（`tight(size)`）** | `min == max`（有限值） | 窗口根节点、`Expanded`、线性容器 `stretch` 交叉轴、`Stack`、`AspectRatio` | 父容器期望子控件采用精确尺寸（仍受子控件自身有限 `max_*` 封顶，见第 3.2 节） |
| **有界松约束（Bounded）** | `0 <= min < max < +inf` | 线性容器主轴剩余空间、`Wrap` 行宽限制、`Padding` 内区 | 子控件可按内容收缩，但不能超过 `max`（如多行文本据此折行） |
| **单轴无界** | 一轴有限、另一轴 `max = +inf` | 纵向 `ScrollView`（宽紧、高无界）、横向 `ScrollView`（高紧、宽无界） | 有限轴决定折行边界，无界轴允许内容自由伸展 |

### 2.2 `constrain()` 与 `deflated()` 行为

- `constrain(NanSize size)`：将宽度夹紧在 `[min_width, max(min_width, max_width)]`、高度夹紧在 `[min_height, max(min_height, max_height)]`。当 `max_width` / `max_height` 为非有限值（`+inf`）时，不设上界，仅保证不小于对应的 `min_*`。
- `deflated(NanInsets insets)`：用于 `Padding`、`Surface`、`Card` 等容器向子控件传递扣除内边距后的约束：
  - `min_*` 减去对应轴内边距之和后夹紧到 `>= 0.0F`；
  - 有限的 `max_*` 同样扣除内边距并夹紧到 `>= 0.0F`；
  - 无界的 `max_*`（`+inf`）保持 `+inf` 不变。

---

## 3. `ControlSizeSpec`、尺寸原语与优先级规则

每个 `NanControl` 内部持有 `ControlSizeSpec`，描述控件自身期望的尺寸意图：

```cpp
using LayoutLength = std::variant<ContentLength, LogicalLength, PercentLength, FillLength>;

struct ControlSizeSpec {
    LayoutLength width  = content;
    LayoutLength height = content;
    std::optional<LayoutLength> min_width;
    std::optional<LayoutLength> max_width;
    std::optional<LayoutLength> min_height;
    std::optional<LayoutLength> max_height;
    std::optional<float> aspect_ratio;
};
```

### 3.1 四种尺寸原语

`nandina::widget::authoring` 已重新导出 `scene::content`、`scene::fill` 和 `scene::percent`，声明式构建代码中可直接引入 `using namespace nandina::widget::authoring;` 或写完整限定名。

| 原语 | 类型 | 示例 | 解析规则（`resolve_layout_length(length, available)`） | 非法输入校验 |
| --- | --- | --- | --- | --- |
| `content`（默认） | `scene::ContentLength` | `.width(content)` | 返回 `std::nullopt`，尺寸完全由 `on_measure()` 自然结果与约束边界决定 | — |
| 固定浮点数 | `scene::LogicalLength` | `.width(240.0F)` | 直接返回该逻辑像素值 | 非有限（`NaN`/`inf`）或 `< 0` 抛 `std::invalid_argument` |
| `percent(p)` | `scene::PercentLength` | `.width(percent(50.0F))` | 若 `percentage_basis` 有限，解析为 `available * p * 0.01F`；若父轴无界则回退为 `std::nullopt`（退化为内容尺寸） | 非有限或 `< 0` 抛 `std::invalid_argument` |
| `fill` | `scene::FillLength` | `.width(fill)` | 若 `available` 有限，解析为 `available`（请求占满当前轴整个可用上界）；父轴无界时回退为 `std::nullopt` | — |

- `min_width` / `max_width` / `min_height` / `max_height` 同样接受固定 `float` 或 `percent(p)`，相对父布局对应轴的 `percentage_basis` 解析。
- `set_aspect_ratio(ratio)` / `.aspect_ratio(ratio)` 要求 `ratio` 有限且 `> 0`（否则抛 `std::invalid_argument`），在测量期按已知单轴推导另一轴；若父容器给出了双轴紧约束槽位并希望在槽位内按最大内接矩形保比居中/对齐，请使用专门的 [`AspectRatio`](../components/aspect_ratio.md) 容器。

### 3.2 `min_*` / `max_*` 与父约束的优先级规则

这是理解 NandinaUI 布局收敛的核心公式。在 `NanControl::measure_layout_with_basis()` 中，横纵两轴独立按以下四步求解：

1. **解决自身 `min` 与自身 `max` 冲突 —— 自身 `min` 胜出**：
   $$
   \text{own\_max}' = \max(\text{own\_min},\; \text{own\_max})
   $$
   例如同时设置了 `.min_width(300.0F).max_width(200.0F)`，有效上限会被抬升到 `300.0F`，绝不产生下界大于上界的非法区间。

2. **解决自身有限 `max` 与父级紧 `min` 冲突 —— 有限自身 `max` 封顶父级 `min`**：
   $$
   \text{capped\_parent\_min} =
   \begin{cases}
   \min(\text{parent\_min},\; \text{own\_max}') & \text{若 } \text{own\_max}' \text{ 有限} \\
   \text{parent\_min} & \text{否则}
   \end{cases}
   $$
   这一规则极其关键：即使窗口根节点收到 `tight(1200, 800)`，或者 `Column` 设置了 `cross_alignment(LayoutAlignment::stretch)`，只要你在页面内容列上写了 `.max_width(960.0F)`，子项在单次测量和排列中就会稳定收敛在 `960 px`，而不会被父级紧 `min` 强行拉回 `1200 px`。

3. **合成有效区间并执行 `on_measure()`**：
   - `effective_min = max(capped_parent_min, resolved_own_min)`
   - `effective_max = max(effective_min, min(parent_max, resolved_own_max))`（`parent_max` 无界时取 `resolved_own_max`）
   - 若显式指定了 `width`/`height`（固定值、`percent` 或 `fill` 且解析成功），将其夹紧在 `[effective_min, effective_max]` 后同时作为紧约束传给 `on_measure()`；否则以 `[effective_min, effective_max]` 调用 `on_measure()` 并夹紧结果。

4. **父级边界兜底**：最终返回值再按 `[capped_parent_min, parent_max]` 夹紧，写入 `measured_size_`。

```cpp
// 场景：1200px 宽的窗口里，内容列在 stretch 交叉轴或全屏根下自动限宽为 960px 并水平居中
auto page = ui.center(
                ui.column(header, article_body)
                    .width(widget::authoring::fill)
                    .max_width(960.0F)
                    .gap(16.0F)
            )
                .width(widget::authoring::fill)
                .height(widget::authoring::fill);
```

### 3.3 百分比基准传递（`measure_layout_with_basis`）

线性容器（`Column`、`Row`、`Flex`、`Wrap`）在两阶段测量或排列子项时，可能会把经过计算的更窄/紧约束传给子项，但子项声明的 `percent(p)` 依然应该相对于**容器提供的可用基线**解析，而不是相对临时二次约束解析。`NanControl::measure_layout_with_basis(constraints, percentage_basis)` 正是为此设计：`constraints` 控制可取区间，`percentage_basis` 专用于解析 `percent(...)` 和 `fill`。普通直接调用 `measure_layout(constraints)` 时，`percentage_basis` 默认等于 `(constraints.max_width, constraints.max_height)`。

---

## 4. 线性容器中的关键辨析

本节聚焦开发者在 `Row`、`Column`、`Flex` 中最常混淆的两个机制。全部容器的完整构造函数与链式简写请见 [布局容器与尺寸原语参考](../components/layout_containers.md)。

### 4.1 `width(fill)` / `height(fill)` vs `ui.expanded(...)` vs `ui.flex_item(...)`

**核心结论：`fill` 是「索取整个可用轴长」，不是「瓜分剩余空间」。**

| 方案 | 底层机制 | 在 `Row`/`Column`/`Flex` 主轴上的表现 | 在交叉轴上的表现 | 推荐用途 |
| --- | --- | --- | --- | --- |
| `.width(fill)` / `.height(fill)` | `FillLength`，解析为父约束提供的全部有限 `available` | **不会扣除兄弟已占空间**：在 `Row` 中与 200px 侧栏并排时，子项会试图占满整行宽导致溢出 | 精确拉满交叉轴可用宽/高（与父容器 `cross_alignment(stretch)` 效果相近，且可按子项单独控制） | **交叉轴**拉满、单子项包装器内部、根容器占满视口 |
| `ui.expanded(flex, child)` | `Expanded` 覆写 `layout_flex_factor()`，等价 `LayoutFlexPolicy { .basis = 0.0F, .grow = flex, .shrink = 0.0F }` | 先测所有非弹性兄弟并扣除 `gap`，再按 `flex` 整数权重瓜分**剩余主轴空间**，随后以最终分配尺寸重测子项 | 透传交叉轴约束 | 线性容器**主轴**上与固定/内容兄弟共存并填满余量（如侧栏+主工作区、工具栏+表格） |
| `ui.flex_item(policy, child)` | `FlexItem` 覆写 `layout_flex_policy()`，完整支持 `basis`、`grow`、`shrink`、`limits` | 按 `basis`（缺省为自然尺寸）参与初算；有余量按 `grow` 放大，溢出时按 `shrink * base` 收缩，且不越出 `limits` | 同时可经 `limits` 约束交叉轴边界 | 响应窗口缩窄时需要**最小宽度保底 + 按比例收缩**的面板 |

```cpp
using namespace nandina::widget::authoring;

// ❌ 常见误用：Row 主轴上直接对主内容区写 .width(fill)
//    结果：content 按整行宽度测量，加上 sidebar 240px 后向右溢出。
// auto bad = ui.row(sidebar.width(240.0F), content.width(fill));

// ✅ 正确写法：主轴余量交给 ui.expanded / ui.flex_item，交叉轴拉满用 .width(fill) / .height(fill)
auto workspace = ui.row(
                       ui.flex_item(
                           scene::LayoutFlexPolicy {
                               .basis = 240.0F,
                               .grow = 0.0F,
                               .shrink = 1.0F,
                               .limits = {.min_width = 180.0F, .max_width = 320.0F},
                           },
                           sidebar.height(fill)
                       ),
                       ui.expanded(
                           ui.column(
                               toolbar.width(fill),
                               ui.expanded(editor.width(fill))
                           ).height(fill)
                       )
                   )
                     .width(fill)
                     .height(fill);
```

> **无界主轴边界**：如果把 `Expanded` 放进主轴无界的容器（例如纵向 `ScrollView` 里的 `Column`），由于剩余空间是无穷大无法切分，`Expanded` 会退化为按子项自身约束测量；同样，无界轴上的 `fill` 和 `percent(p)` 也会退化为内容尺寸。

### 4.2 容器 `.add(...)` / `.set_child(...)` vs 底层 `NanNode::add_child(...)`

| 接口 | 返回值 | 内部动作 | 使用建议 |
| --- | --- | --- | --- |
| `Column/Row/Flex/Wrap/Stack::add(child)` | 容器自身引用（可链式） | 校验非空（空指针抛 `std::runtime_error`）、挂载子节点、标脏并执行一次 `ProvisionalRelayoutScope` 下的临时 `relayout()` | **多子项布局容器的标准入口**（也是 `ui.row(a, b)` 与 `.children(...)` 底层调用的方法） |
| `Padding/Center/Expanded/FlexItem/ScrollView/Card/Surface/AspectRatio::set_child(child)` | 容器自身引用 | 校验非空、替换唯一槽位并更新内部 `child_` 弱引用指针 | **单子项容器唯一正确入口** |
| `AnchorCanvas::add(child)` | `AnchorCanvas&` | 仅挂载子控件而不立即求解，允许同一构建表达式中后面的节点完成前向 `NodeRef` 绑定 | `AnchorCanvas` 的标准添加入口 |
| `NanNode::add_child(child)` | `std::shared_ptr<NanNode>`（被挂载子节点） | 仅做底层场景树挂载，不更新单子项容器的 `child_` 槽位，也不触发容器的布局刷新 | 仅用于编写自定义底层 `NanNode` / `NanNode2D`；**切勿**绕过 `set_child()` 直接调用在单子项布局容器上 |

---

## 5. 预排（Pre-layout）vs 真实布局阶段与虚拟化视图高度契约

理解「预排」与「真实布局」的区别，是避免长列表/大数据表格在切换页面时卡顿或高度塌陷的关键。

### 5.1 两种测量时机

| 阶段 | 判定条件 | 典型触发场景 | 传入约束特点 |
| --- | --- | --- | --- |
| **预排（Pre-layout）** | `get_tree() == nullptr` **或** `!get_tree()->layout_pass_active()` | 构造期链式 `add()` / `set_child()` 触发的 `relayout()`；节点刚入树时 `on_ready()` 触发的 `ProvisionalRelayoutScope` 临时重排 | 往往是 `NanLayoutConstraints::loose()`（高宽无界） |
| **真实布局阶段** | `get_tree() != nullptr && get_tree()->layout_pass_active()` | `NanSceneTree::layout_root(viewport_size)` 驱动的正式帧布局 | 根节点持有精确窗口紧约束，逐层向下传递真实可用尺寸 |

### 5.2 虚拟化视图（`DataTable` / `ListView` / `TreeView`）的高度契约

[`DataTable`](../components/data_table.md)、[`ListView`](../components/list_view.md) 与 [`TreeView`](../components/tree_view.md) 都自带内部滚动视口与行虚拟化（只为可视区行创建与排版单元格）。它们在 `on_measure()` 中严格遵循同一高度契约：

1. **预排 + 无界高度 + 父决定高度（`height(fill)` 或 `height(percent(...))`）**：
   直接返回 `constraints.min_height`（通常为 `0`），**不按全量行数计算总高，也不会触发全模型单元格物化**。这保证了包含上万行数据的页面在构建和挂载瞬间保持毫秒级响应。
2. **真实布局阶段 + 有限高度（推荐）**：
   拿到父槽位分配的有限高度（例如外层 `ui.expanded(table)` 或 `.height(480.0F)`）后，仅按可视区高度物化可见行并启用内部滚轮滚动。
3. **真实布局阶段 + 无界高度（不推荐）**：
   如果真实布局时父容器依然给出无界高度（例如把 `DataTable` 直接放进纵向 `ScrollView` 内的 `Column`），组件会按全部行数（`row_count * row_height` + 可选表头高）上报完整内容高度，以免在无界容器中塌陷为 0 行——但这会让整个表格展开，**完全失去虚拟化性能收益**。

```cpp
using namespace nandina::widget::authoring;

// ✅ 正确：给虚拟化表格一个有界高度槽位（ui.expanded 分配剩余窗口高度），且声明 .height(fill)
auto data_page = ui.column(
                       filter_bar.width(fill),
                       ui.expanded(
                           data_table.width(fill).height(fill)
                       )
                   )
                     .width(fill)
                     .height(fill);

// ❌ 反例：把虚拟化 DataTable 放进纵向 ScrollView —— 真实布局下高度无界，会退化为全量展开！
// auto slow_page = ui.scroll_view(ui.column(filter_bar, data_table));
```

---

## 6. 溢出与裁剪模型

每个 `NanControl` 通过 `set_overflow(scene::ControlOverflow)` 控制子树的溢出行为：

| 枚举值 | 行为 | 默认归属 |
| --- | --- | --- |
| `ControlOverflow::visible`（默认） | 子控件越出自身 `local_rect()` 边界的部分正常绘制、正常命中指针事件 | 绝大多数容器（`Column`、`Row`、`Stack`、`Card`、`Surface` 等） |
| `ControlOverflow::clip` | 在**绘制**与**指针命中测试**两个通道上，均以自身世界空间矩形边界裁剪子树 | `ScrollView`、`ListView`、`DataTable`、`TreeView`、`TextField`、`TextArea` 等视口类控件 |

### 6.1 裁剪的两个生效通道

1. **绘制裁剪**：`NanNode::_propagate_draw()` 在调用完节点自身的 `on_draw()` **之后**、遍历绘制子节点**之前**，调用 `NanControl::_push_child_clip(ctx)` 将 `world_bounds_from_local(ctx.world_transform(), local_rect())` 压入渲染裁剪栈（`ClipStack`）。因此节点的自身背景与描边不受自身 `clip` 影响，只有子树被裁剪。
2. **命中测试裁剪**：`NanSceneTree::hit_test()` 在递归进入子节点前检查 `control->overflow() == ControlOverflow::clip`；若鼠标世界坐标不在 `control->global_bounds()` 内，直接剪枝整个子树，确保滚出视口外不可见的按钮或列表项绝不会截获点击和悬停事件。

### 6.2 重要边界：矩形裁剪与圆角、浮层

- **圆角不裁剪子树**：`ClipStack` 执行的是**轴对齐矩形裁剪**（AABB）。给 `Surface` 或 `Card` 设置了圆角并开启 `ControlOverflow::clip` 时，裁剪边界仍然是外接矩形，而不是圆角路径——紧贴四角的子内容（如铺满整张卡片的图片或高亮条）仍可能在圆角拐角处露出直角边。实践中请通过内边距（`Padding` / `Surface::set_padding`）将子内容缩进圆角半径之内，或为子控件配置相匹配的圆角样式。
- **浮层如何逃逸裁剪**：位于 `ScrollView` 或裁剪卡片内部的 [`Tooltip`](../components/tooltip.md)、[`Select`](../components/select.md)、[`Popover`](../components/popover.md)、[`Dialog`](../components/dialog.md) 与 [`Sheet`](../components/sheet.md) 通过 `BuildContext::overlay_host()` 挂载在顶层图层中，因此不会受到原父容器 `ControlOverflow::clip` 的截断。

---

## 7. 锚点布局模型（`AnchorCanvas`）

当界面需要**兄弟控件之间的精确边缘/中心对齐**（如标题栏下方紧贴侧栏与内容区、右下角悬浮徽章、或运行时在多种相对几何方案之间切换）时，使用 `scene::AnchorCanvas` 比多层嵌套 `Row`/`Column`/`Stack` 更直观。

### 7.1 锚点原语与 `NodeRef<T>`

- **6 条锚点线（`scene::AnchorLine`）**：横轴 `left`、`right`、`horizontal_center`；纵轴 `top`、`bottom`、`vertical_center`。
- **偏移运算（`scene::AnchorTarget`）**：支持 `+ float` 与 `- float` 附加逻辑像素偏移，例如 `header_ref.anchor.bottom + 12.0F` 或 `badge.parent.anchor.right - 16.0F`。
- **构建器内建引用**：每个 `NodeBuilder` 都自带 `builder.anchor`（自身 6 条线）和 `builder.parent.anchor`（直接父画布的 6 条线）。
- **前向引用（`scene::NodeRef<T>`）**：通过 `ui.ref<T>()` 创建类型安全、非拥有、单次绑定的节点身份槽位，允许在目标节点尚未构造前先在锚点表达式里引用其 `.anchor.*` 或 `.parent.anchor.*`，稍后通过 `.bind(ref)` 绑定节点（重复绑定或绑定空指针会抛异常）。
- **响应式锚点**：`.anchor_to(spec)` 既接受静态 `scene::AnchorSpec`，也接受 `Signal<AnchorSpec>` / `Computed<AnchorSpec>`（需要通过 `BuildContext` 构建）。

### 7.2 确定性校验与报错规则

`AnchorCanvas` 在布局期构建完整的横纵依赖图并拓扑求解。所有歧义或非法声明都会在验证或求解期**立即抛出异常**，不会静默错位：

| 违反的规则 | 异常类型 | 正确做法 |
| --- | --- | --- |
| 同轴混用中心线与边缘线（如 `horizontal_center` + `left`） | `std::invalid_argument` | 同轴只用单边、双边（`left`+`right`）或中心线三选一 |
| 跨轴赋线（如把 `top` 赋给 `left`）或偏移量为 `NaN`/`inf` | `std::invalid_argument` | 横向槽只接横线，纵向槽只接纵线，偏移保持有限值 |
| 非 `AnchorCanvas` 父容器下的子节点保留非空锚点，或带锚点迁入线性容器 | `std::logic_error` | 迁移前调用 `node->set_anchors({})` 清空锚点 |
| 子项在 `AnchorCanvas` 中使用 `fill` 或 `Expanded` / `FlexItem` | `std::logic_error` | 改用双边锚点 `left` + `right` 或 `top` + `bottom` |
| 同轴同时指定双边锚点与显式固定/百分比尺寸 | `std::logic_error` | 双边锚定拉伸时保持该轴默认的 `content` |
| 双边锚点跨度为负或违反子项 `min`/`max` | `std::logic_error` | 检查偏移量与画布尺寸或 `min`/`max` 范围 |
| 循环依赖（含跨轴循环：A 的 X 依赖 B，B 的 Y 依赖 A）、自引用、引用未绑定/过期/非同级节点 | `std::logic_error` | 保持有向无环图，仅引用当前 `AnchorCanvas` 或其直接子项 |

### 7.3 非循环 `content` 测量与排列容器嵌套

`AnchorCanvas` 不仅适合占满全屏，也可以直接放进 `Column`、`Row`、`Card`、`Padding`、`Expanded`、`ScrollView` 等排列容器中，并支持**单轴或双轴按内容自适应收缩**。

框架通过 `NanControl::child_axis_assignment(child, horizontal)`（`ChildAxisAssignment::{none, pass_through, assigned}`）让 `AnchorCanvas` 在测量时沿父链判断外层是否会为其指派确定尺寸：

- **确定尺寸轴（Definite）**：当画布自身在该轴声明了固定尺寸、`fill`/`percent`（父轴有限），或父链将赋予紧尺寸（例如放进 `Expanded`、`Stack`、`Resizable`，或在 `Column` 交叉轴 `stretch` 并经 `Padding`/`Card` 透传）时，该轴尺寸已知，子项可自由引用 `parent.anchor.right` / `bottom` / `horizontal_center` / `vertical_center` 与百分比尺寸。
- **非循环 `content` 轴**：当画布在该轴为默认 `content` 且**没有任何子项**引用该轴的父远端/中心线或百分比尺寸时，画布自动求解并收缩为 $\max(0,\; \text{所有子项在该轴的最远边})$。这样就可以在 `Column` 或纵向 `ScrollView` 里放一张「宽度拉满、高度随锚点内容自动撑开」的 `AnchorCanvas` 卡片。
- **循环/无界保护**：在 `content` 轴上引用父远端/中心线（如画布高度为 `content` 却把子项锚到 `parent.anchor.bottom`）构成尺寸自循环，求解时明确抛 `std::logic_error`。
- **预排期保护**：在容器组装触发的 `ProvisionalRelayoutScope` 临时重排中，`AnchorCanvas` 会延迟求值或复用上一次已提交尺寸，避免因外层尚未传入真实尺寸而误报异常。

### 7.4 运行时原子切换：`set_child_anchors`

如果需要在运行时成对翻转两个兄弟节点的依赖方向（例如从「B 锚在 A 右侧」切换到「A 锚在 B 右侧」），逐个调用 `set_anchors()` 会在第一句完成后产生临时环而抛异常。此时应使用 `AnchorCanvas::set_child_anchors(std::span<const Update>)`：

- 先在当前画布尺寸下对整批更新做完整预求解校验；
- 校验失败时抛出异常且**所有子项锚点保持原状**；
- 校验通过后一次性提交并标脏。

### 7.5 综合示例：嵌套在 `Column` 中的自适应 `AnchorCanvas`

```cpp
#include <nandina/scene/anchor_canvas.hpp>
#include <nandina/widget/controls.hpp>

auto build_profile_banner(nandina::widget::BuildContext ui) -> std::shared_ptr<nandina::scene::NanControl> {
    using namespace nandina::widget::authoring;

    auto avatar_ref = ui.ref<nandina::widget::Avatar>();
    auto title_ref = ui.ref<nandina::widget::Label>();

    auto avatar = ui.make<nandina::widget::Avatar>("NV")
                      .bind(avatar_ref);
    avatar.anchor_to({
        .left = avatar.parent.anchor.left + 16.0F,
        .top = avatar.parent.anchor.top + 16.0F,
    });

    auto title = ui.make<nandina::widget::Label>("NandinaUI 1.0")
                     .typography_role(nandina::theme::TypographyRole::title)
                     .bind(title_ref);
    title.anchor_to({
        .left = avatar_ref.anchor.right + 12.0F,
        .top = avatar_ref.anchor.top + 2.0F,
    });

    auto subtitle = ui.make<nandina::widget::Label>("原生 C++26 桌面界面框架");
    subtitle.anchor_to({
        .left = title_ref.anchor.left,
        .top = title_ref.anchor.bottom + 4.0F,
    });

    auto status = ui.make<nandina::widget::Badge>("稳定版");
    // 宽度由父级 .width(fill) 确定，因此水平轴允许锚到 parent.anchor.right；
    // 高度保持默认 content 且无子项引用 parent.anchor.bottom，画布自动按内容撑开高度。
    status.anchor_to({
        .right = status.parent.anchor.right - 16.0F,
        .vertical_center = avatar_ref.anchor.vertical_center,
    });

    auto banner_canvas = ui.anchor_canvas(avatar, title, subtitle, status)
                             .width(fill); // 宽确定，高为非循环 content

    return ui.column(
                 ui.make<nandina::widget::Card>().child(banner_canvas).width(fill)
             )
        .width(fill)
        .max_width(960.0F)
        .gap(16.0F)
        .build();
}
```

---

## 相关文档

- [布局容器与尺寸原语参考](../components/layout_containers.md) —— 全部内置布局容器的逐项 API 表与选型矩阵
- [响应式状态模型](reactive_state.md) —— `Signal`、`Computed`、`Effect` 与 `BuildContext` 绑定生命周期
- [入门指南：布局系统](../getting_started/5_layout_system.md) —— 从零上手页面排版的渐进教程
- [AspectRatio](../components/aspect_ratio.md) / [Resizable](../components/resizable.md) / [Card](../components/card.md) / [Surface](../components/surface.md) —— 专用布局与容器组件
- [DataTable](../components/data_table.md) / [ListView](../components/list_view.md) / [TreeView](../components/tree_view.md) —— 虚拟化数据视图组件
- [参考手册索引](README.md)
