# 布局容器与尺寸原语参考

本手册集中说明 NandinaUI 的全部内置布局容器、尺寸原语（`fill` / `content` / `percent` / `min_*` / `max_*`）与锚点布局系统（`AnchorCanvas`）。所有布局容器均为 `scene::NanControl` 子类，全部头文件均属于冻结的 `public` API 表面，可通过 `BuildContext`（`ui.*`）、`nandina::widget::authoring::*` 自由函数工厂或静态 `create(...)` 构造。

| 头文件 | 命名空间 | API 级别 | 包含符号 |
| --- | --- | --- | --- |
| `<nandina/scene/control.hpp>` | `nandina::scene` | `public` | `NanControl`、`ControlSizeSpec`、`ControlOverflow`、`LayoutFlexPolicy`、`ChildAxisAssignment`、`content`、`fill`、`percent(float)` |
| `<nandina/widget/layout.hpp>` | `nandina::widget` | `public` | `LayoutAlignment`、`LayoutAxis`、`Column`、`Row`、`Flex`、`Wrap`（别名 `Flow`）、`Stack`、`Padding`、`Center`、`Expanded`、`FlexItem` |
| `<nandina/widget/grid.hpp>` | `nandina::widget` | `public` | `Grid` |
| `<nandina/widget/scroll_view.hpp>` | `nandina::widget` | `public` | `ScrollView`、`ScrollAxis` |
| `<nandina/scene/anchor_canvas.hpp>` | `nandina::scene` | `public` | `AnchorCanvas` |
| `<nandina/scene/anchors.hpp>` / `<nandina/scene/node_ref.hpp>` | `nandina::scene` | `public` | `AnchorLine`、`AnchorTarget`、`AnchorLines`、`AnchorSpec`、`NodeRef<T>` |
| `<nandina/widget/authoring.hpp>` / `<nandina/widget/build_context.hpp>` | `nandina::widget` / `nandina::widget::authoring` | `public` | `NodeBuilder<T>`、`BuildContext`、`ui.*` 与 `authoring::*` 全部布局简写，并 re-export `content` / `fill` / `percent` |

---

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/layout_containers_dark.png">
  <img alt="NandinaUI 核心布局容器外观预览（Row + Expanded、Wrap、Grid 与 AnchorCanvas）" src="images/layout_containers_light.png" width="800">
</picture>

## 概览与快速选型矩阵

根据版式结构选择最匹配的布局容器：

| 容器 | 子节点数 | 定位与典型场景 | 专篇 / 章节 |
| --- | --- | --- | --- |
| `Column` | 多子项 | 垂直线性排列（表单、页面主干、卡片内文） | [`Column` 与 `Row`](#column-与-row) |
| `Row` | 多子项 | 水平线性排列（工具栏、按钮栏、标题+操作行） | [`Column` 与 `Row`](#column-与-row) |
| `Flex` | 多子项 | 可动态切换主轴方向（`horizontal` / `vertical`）的线性容器 | [`Flex` 与 `FlexItem`](#flex-与-flexitem) |
| `Expanded` | 单子项 | 线性容器内按整数权重瓜分剩余主轴空间（`basis = 0, grow = flex`） | [`Expanded`](#expanded) |
| `FlexItem` | 单子项 | 精细控制弹性策略（`basis` / `grow` / `shrink` / `limits`） | [`Flex` 与 `FlexItem`](#flex-与-flexitem) |
| `Wrap`（`Flow`） | 多子项 | 主轴放不下时自动折行/折列（标签云、筛选芯片、响应式卡片组） | [`Wrap`（别名 `Flow`）](#wrap别名-flow) |
| `Stack` | 多子项 | 多层重叠摆放，全部子项共享容器原点与尺寸（角标叠加、背景+前景） | [`Stack`](#stack) |
| `Grid` | 多子项 | 固定列数、等宽列轨道、行高随行内最高子项自适应的二维网格 | [`Grid`](#grid) |
| `Padding` | 单子项 | 为单个子控件增加四侧内边距（纯留白，无背景） | [`Padding` 与 `Center`](#padding-与-center) |
| `Center` | 单子项 | 将单个子控件在自身可用空间内水平与垂直居中 | [`Padding` 与 `Center`](#padding-与-center) |
| `ScrollView` | 单子项 | 裁剪视口并支持鼠标滚轮与程序化偏移的单/双轴滚动容器 | [`ScrollView`](#scrollview) |
| `AnchorCanvas` | 多子项 | 显式兄弟相对约束与父边缘锚定（拓扑求解，无隐式循环） | [`AnchorCanvas`](#anchorcanvas) |
| `Surface` | 单子项 | 继承 `Padding`，叠加 `BoxStyle` 与 `visual::container.*` 动效底面 | [`surface.md`](surface.md) |
| `Card` | 单子项 | 主题卡片配方容器（底色、描边、圆角、默认内边距与软阴影） | [`card.md`](card.md) |
| `AspectRatio` | 单子项 | 紧约束槽位内严格保持 `width / height` 最大内接矩形 | [`aspect_ratio.md`](aspect_ratio.md) |
| `Resizable` | 双栏 | 可拖拽、可双击重置、支持键盘与无障碍调幅的双栏分割容器 | [`resizable.md`](resizable.md) |

---

## 尺寸原语与布局约束参考

### 1. 类型化长度（`LayoutLength`）与 `ControlSizeSpec`

每个 `scene::NanControl` 都持有 `ControlSizeSpec`，支持通过实例 setter 或 `NodeBuilder` 链式方法声明尺寸规格。`nandina::widget::authoring` 已将 `scene::content`、`scene::fill`、`scene::percent` 重新导出，声明式代码中可直接使用 `widget::authoring::fill` 等：

| 长度表达 | 底层类型 | 含义与解析规则 |
| --- | --- | --- |
| `content`（默认） | `scene::ContentLength` | 由控件自身的 `on_measure()` 自然尺寸决定，再受父约束与自身 `min`/`max` 夹紧 |
| 固定浮点数（如 `240.0F`） | `scene::LogicalLength` | 固定逻辑像素尺寸；非有限或 `< 0` 抛 `std::invalid_argument` |
| `percent(p)`（如 `percent(50.0F)`） | `scene::PercentLength` | 按父级提供的有限百分比基准（`percentage_basis * p * 0.01F`）解析；父轴无界时回退为未指定（退化为内容尺寸）；`p` 非有限或 `< 0` 抛 `std::invalid_argument` |
| `fill` | `scene::FillLength` | 请求占满父约束在对应轴提供的**全部有限上界**（`available`）；父轴无界时回退为未指定 |

#### 通用 `NodeBuilder` / `NanControl` 尺寸约束方法

| 构建器方法 | 实例方法 | 说明 |
| --- | --- | --- |
| `.width(v)` / `.height(v)` | `set_width(v)` / `set_height(v)` | 接受 `float`、`PercentLength`、`FillLength`、`ContentLength` |
| `.min_width(v)` / `.max_width(v)` | `set_min_width(v)` / `set_max_width(v)` | 接受 `float` 或 `PercentLength` |
| `.min_height(v)` / `.max_height(v)` | `set_min_height(v)` / `set_max_height(v)` | 接受 `float` 或 `PercentLength` |
| `.aspect_ratio(r)` | `set_aspect_ratio(r)` / `clear_aspect_ratio()` | 测量期宽高比约束（`r` 须有限且 `> 0`）；若需在紧约束父槽位中保比请改用 [`AspectRatio`](aspect_ratio.md) |
| 无简写（经 `.configure(...)`） | `set_overflow(ControlOverflow)` / `overflow()` | `visible`（默认）或 `clip`（矩形裁剪子树） |
| 无简写（经 `.configure(...)`） | `set_background(NanColor)` / `clear_background()` | 可选纯色矩形背景 |

#### `max_width` / `max_height` 与父级紧 `min` 约束的优先级规则

在 `NanControl::measure_layout_with_basis()` 中，约束求解遵循以下收敛规则：

1. 自身 `min` 与自身 `max` 冲突时，**自身 `min` 优先**（`resolved_own_max = max(resolved_own_min, own_max)`）。
2. 有限的自身 `max_width` / `max_height` 会**封顶父级传入的 `parent_min`**（`capped_parent_min = min(parent_min, resolved_own_max)`）。因此即使处于 `stretch` 交叉轴或根节点全屏紧约束下，给页面内容列设置 `.max_width(960.0F)` 也会在单次布局内收敛到 `960 px` 而不会来回抖动。
3. 线性容器（`Column`、`Row`、`Flex`、`Wrap`）的交叉轴 `stretch` **仅对未显式声明固定值或百分比的子项生效**，且仍受子项自身 `min`/`max` 夹紧。

### 2. 关键区分：线性主轴上的 `width(fill)` / `height(fill)` vs `ui.expanded(child)`

这是初学者最容易混淆的概念——**`fill` 不是弹性分配（flex）**：

| 维度 | `.width(fill)` / `.height(fill)` | `ui.expanded(flex, child)` / `ui.flex_item(...)` |
| --- | --- | --- |
| 语义 | 请求占满父容器给当前轴传入的**整个可用上界** | 先测量固定/内容兄弟，再按 `grow` 权重瓜分**剩余主轴空间** |
| 在 `Row` 中放 `[固定 200px 侧栏, 内容区]` | 若内容区写 `.width(fill)`，内容区会直接按整个 `Row` 宽度测量，导致总宽 `200 + Row宽` 溢出！ | 内容区包一层 `ui.expanded(content)`，精确拿到 `Row宽 - 200 - gap` |
| 在 `Column` 中放 `[顶部工具栏, 虚拟化表格]` | 若表格直接写 `.height(fill)`，表格按整列高度测量而挤出底部 | 用 `ui.expanded(table)` 精确占据工具栏下方的剩余高度 |
| 适用场景 | **交叉轴**拉满（如 `Column` 内子项写 `.width(fill)`）、单子项容器内部、或根视图占满窗口 | `Row` / `Column` / `Flex` **主轴**上与兄弟控件共存并瓜分余量 |

```cpp
// ✅ 正确：Row 主轴上侧栏固定宽，主内容用 ui.expanded 瓜分剩余宽度；
//          Column 交叉轴上标题栏与内容区用 .width(fill) 拉满宽度。
auto layout = ui.row(
                    sidebar.width(240.0F),
                    ui.expanded(
                        ui.column(
                            header.width(widget::authoring::fill),
                            ui.expanded(body.width(widget::authoring::fill))
                        )
                    )
                )
                  .width(widget::authoring::fill)
                  .height(widget::authoring::fill);
```

### 3. `.add(...)` 与底层 `NanNode::add_child(...)` 的区别

| 方法 | 返回值 | 行为差异 |
| --- | --- | --- |
| `container.add(child)` | 容器自身引用（如 `Column&`） | **布局容器推荐入口**：校验空指针（`Column`/`Row`/`Flex`/`Wrap`/`Stack` 拒绝 `nullptr` 抛 `std::runtime_error`），标记布局脏并触发临时 `relayout()`，便于链式追加；也被 `NodeBuilder::children(...)` 与 `ui.row(a, b)` 内部调用 |
| `node.add_child(child)` | `std::shared_ptr<NanNode>`（被挂载子节点） | 底层通用场景树挂载接口，不校验特定容器约束，也不自动调用容器的 `relayout()` 或内部槽位登记（例如在单子项容器 `Padding`/`Center`/`Card`/`ScrollView` 上直接调用 `add_child()` 不会更新其 `child_` 槽位，切勿混用） |

### 4. 共享枚举与结构体速查

#### `widget::LayoutAlignment`

| 枚举值 | 主轴语义（`main_alignment` / `run_alignment`） | 交叉轴语义（`cross_alignment`） |
| --- | --- | --- |
| `LayoutAlignment::start`（默认） | 靠主轴起点排列 | 靠交叉轴起点对齐 |
| `LayoutAlignment::center` | 整体在主轴剩余空间居中 | 在交叉轴可用空间居中 |
| `LayoutAlignment::end` | 靠主轴终点排列 | 靠交叉轴终点对齐 |
| `LayoutAlignment::stretch` | 等同 `start`（`Wrap::run_alignment` 下会将多余交叉轴空间均分给各行/列） | 拉伸未显式声明固定/百分比尺寸的子项至交叉轴可用宽度/高度 |
| `LayoutAlignment::space_between` | 将主轴剩余空间均匀插入相邻子项之间（子项 `< 2` 时等同 `start`） | 交叉轴上等同 `start`（`Wrap` 单子项覆写禁止传此值，抛 `std::invalid_argument`） |

#### `widget::LayoutAxis` 与 `widget::ScrollAxis`

- `LayoutAxis`：`LayoutAxis::horizontal`（水平）、`LayoutAxis::vertical`（垂直）。
- `ScrollAxis`：`ScrollAxis::vertical`（仅纵向滚动，默认）、`ScrollAxis::horizontal`（仅横向滚动）、`ScrollAxis::both`（双轴自由滚动）。

#### `scene::LayoutFlexPolicy`

```cpp
struct LayoutFlexPolicy {
    std::optional<float> basis;              // 主轴基准尺寸（nullopt 表示用子项自然测量尺寸）
    float grow = 0.0F;                       // 主轴有余量时的放大权重（>= 0）
    float shrink = 0.0F;                     // 主轴不足时的收缩权重（>= 0，按 shrink * base 加权）
    foundation::NanLayoutConstraints limits; // 子项在主轴与交叉轴上的最小/最大钳制边界
};
```

> `Expanded(flex)` 的默认 `layout_flex_policy()` 等价于 `LayoutFlexPolicy { .basis = 0.0F, .grow = static_cast<float>(flex) }`（`shrink = 0.0F`）。

#### `foundation::NanInsets`

构造函数参数顺序为 **`NanInsets(left, right, top, bottom)`**（全部默认 `0`）。推荐优先使用命名工厂避免顺序混淆：
- `NanInsets::all(v)`
- `NanInsets::symmetric(horizontal, vertical)`
- `NanInsets::horizontal(v)` / `NanInsets::vertical(v)`
- `NanInsets::only_left(v)` / `only_right(v)` / `only_top(v)` / `only_bottom(v)`

---

## `Column` 与 `Row`

`Column`（垂直线性容器）与 `Row`（水平线性容器）是应用界面中使用频率最高的容器，共享同一套两阶段线性测量与弹性分配引擎：测量阶段即执行与排列阶段一致的弹性空间分配并重测弹性子项，确保多行折行文本在分得最终宽度后上报准确高度，不发生截断或每帧震荡。

- **头文件**：`#include <nandina/widget/layout.hpp>`（API 级别：`public`）
- **声明式工厂简写**：
  - `ui.column()` / `ui.column(c1, c2, ...)`（`authoring::column(...)` 同签名）
  - `ui.row()` / `ui.row(c1, c2, ...)`（`authoring::row(...)` 同签名）
- **`NodeBuilder` 专属链式方法**：`.children(c1, c2, ...)`、`.gap(float)`、`.cross_alignment(LayoutAlignment)`。
  > `set_main_alignment(...)` 无独立 `NodeBuilder` 简写，请通过 `.configure([](widget::Row& r) { r.set_main_alignment(...); })` 设置。

### 实例方法参考（`Column` 与 `Row` 对称）

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `Column::create()` / `Row::create()` | `std::shared_ptr<...>` | 静态工厂 |
| `add(std::shared_ptr<scene::NanControl> child)` | `Column&` / `Row&` | 追加子控件并触发 `relayout()`；空指针抛 `std::runtime_error` |
| `set_gap(float gap)` / `gap() const` | `Self&` / `float` | 相邻可见子项之间的主轴间距（默认 `0.0F`） |
| `set_main_alignment(LayoutAlignment)` / `main_alignment() const` | `Self&` / `LayoutAlignment` | 主轴对齐方式（默认 `start`；支持 `space_between`） |
| `set_cross_alignment(LayoutAlignment)` / `cross_alignment() const` | `Self&` / `LayoutAlignment` | 交叉轴对齐方式（默认 `start`；`stretch` 自动拉伸未显式定尺寸的子项） |
| `relayout()` | `void` | 以 `ProvisionalRelayoutScope` 按 `loose()` 约束刷新临时布局 |

### 布局细节与边界

- 隐藏子控件（`!child->visible()`）不参与测量、排列与间距计数。
- 主轴上存在 `Expanded` 或 `FlexItem` 且主轴约束有限时，先按非弹性子项计算占用，再按 `grow` 分配剩余空间或按 `shrink * base` 缩减溢出，并用最终主轴宽度/高度重测弹性子项。

### 示例

```cpp
auto header = ui.row(
                    ui.make<widget::Label>("设置中心")
                        .typography_role(theme::TypographyRole::title),
                    ui.row(
                          ui.make<widget::Button>("恢复默认")
                              .treatment(theme::ButtonTreatment::outlined),
                          ui.make<widget::Button>("保存")
                              .tone(theme::ButtonTone::primary)
                    )
                        .gap(8.0F)
                )
                  .width(widget::authoring::fill)
                  .cross_alignment(widget::LayoutAlignment::center)
                  .configure([](widget::Row& r) {
                      r.set_main_alignment(widget::LayoutAlignment::space_between);
                  });
```

---

## `Flex` 与 `FlexItem`

`Flex` 是可运行时切换主轴方向的通用线性容器（行为与 `Row` / `Column` 共享同一线性求解器）；`FlexItem` 是单子项包装器，用于在 `Row`、`Column`、`Flex` 或 `Grid` 中向父容器声明完整的 `scene::LayoutFlexPolicy`（基准尺寸 `basis`、放大系数 `grow`、收缩系数 `shrink` 与 `limits` 边界）。

- **头文件**：`#include <nandina/widget/layout.hpp>`（API 级别：`public`）
- **声明式工厂简写**：
  - `ui.flex(LayoutAxis axis = horizontal)` / `ui.flex(c1, c2, ...)` / `ui.flex(axis, c1, c2, ...)`（`authoring::flex(...)` 同签名）
  - `ui.flex_item(LayoutFlexPolicy policy = {})` / `ui.flex_item(child)` / `ui.flex_item(policy, child)`（`authoring::flex_item(...)` 同签名）
- **`NodeBuilder` 专属链式方法**：
  - `Flex`：`.axis(LayoutAxis)`、`.children(c1, c2, ...)`、`.gap(float)`、`.cross_alignment(LayoutAlignment)`（`set_main_alignment` 经 `.configure(...)` 调用）。
  - `FlexItem`：`.child(child)`（`set_policy` 在构造时传入或经 `.configure(...)` 调用）。

### 实例方法参考

#### `Flex`

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `Flex::create(LayoutAxis axis = horizontal)` / `Flex(axis)` | `std::shared_ptr<Flex>` | 构造默认水平或垂直弹性容器 |
| `add(std::shared_ptr<scene::NanControl>)` | `Flex&` | 追加子控件；空指针抛 `std::runtime_error` |
| `set_axis(LayoutAxis)` / `axis() const` | `Flex&` / `LayoutAxis` | 切换主轴方向（默认 `horizontal`） |
| `set_gap(float)` / `gap() const` | `Flex&` / `float` | 相邻子项间距（默认 `0.0F`） |
| `set_main_alignment(LayoutAlignment)` / `main_alignment() const` | `Flex&` / `LayoutAlignment` | 主轴对齐（默认 `start`） |
| `set_cross_alignment(LayoutAlignment)` / `cross_alignment() const` | `Flex&` / `LayoutAlignment` | 交叉轴对齐（默认 `start`） |
| `relayout()` | `void` | 触发临时布局刷新 |

#### `FlexItem`

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `FlexItem::create(LayoutFlexPolicy policy = {})` / `FlexItem(policy)` | `std::shared_ptr<FlexItem>` | 构造弹性策略包装器；非法策略抛 `std::invalid_argument` |
| `set_child(std::shared_ptr<scene::NanControl>)` | `FlexItem&` | 设置或替换唯一子控件；空指针抛 `std::runtime_error` |
| `child() const` | `scene::NanControl*` | 只读查询当前子控件指针 |
| `set_policy(scene::LayoutFlexPolicy policy)` / `policy() const` | `FlexItem&` / `LayoutFlexPolicy` | 校验并设置策略；`basis`（若有值）、`grow`、`shrink` 非有限或 `< 0` 抛 `std::invalid_argument`；自动将 `limits.min_*` 夹紧至 `>= 0` 且保证 `max_* >= min_*` |
| `layout_flex_policy() const` | `scene::LayoutFlexPolicy` | 返回当前弹性策略供父容器读取 |

### 布局细节与边界

- 当总基准超出可用主轴空间时，线性容器仅对 `shrink > 0` 的子项按 `shrink * base` 权重收缩，且不会低于其 `min_main`（`limits` 与子项自身 `min` 共同决定）。
- `FlexItem` 放置在 `AnchorCanvas` 中时会被拒绝（`AnchorCanvas` 不支持 flex/Expanded 子项，求解时抛 `std::logic_error`）。

### 示例

```cpp
// 侧栏基础宽 240 px，空间不足时可收缩至最小 160 px，不放大；主区按剩余空间自由伸缩
auto responsive_row = ui.flex(
    widget::LayoutAxis::horizontal,
    ui.flex_item(
        scene::LayoutFlexPolicy {
            .basis = 240.0F,
            .grow = 0.0F,
            .shrink = 1.0F,
            .limits = {.min_width = 160.0F, .max_width = 320.0F},
        },
        sidebar
    ),
    ui.flex_item(
        scene::LayoutFlexPolicy {.basis = 0.0F, .grow = 1.0F, .shrink = 1.0F},
        workspace
    )
).gap(12.0F);
```

---

## `Expanded`

`Expanded` 是最常用的弹性快捷包装器，用于在 `Row`、`Column` 或 `Flex` 中按正整数权重瓜分主轴剩余空间。它等价于 `FlexItem({ .basis = 0.0F, .grow = flex })`，并在双轴紧约束测量下直接短路以优化拖拽缩放性能。

- **头文件**：`#include <nandina/widget/layout.hpp>`（API 级别：`public`）
- **声明式工厂简写**：
  - `ui.expanded(int flex_factor = 1)`
  - `ui.expanded(child)`（默认 `flex_factor = 1`）
  - `ui.expanded(int flex_factor, child)`
  - （`authoring::expanded(...)` 同签名）
- **`NodeBuilder` 专属链式方法**：`.child(child)`（`set_flex(int)` 在构造时传入或经 `.configure(...)` 调用）。

### 实例方法参考

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `Expanded::create(int flex = 1)` / `Expanded(int flex = 1)` | `std::shared_ptr<Expanded>` | 构造弹性包装器，`flex` 自动夹紧为 `std::max(1, flex)` |
| `set_child(std::shared_ptr<scene::NanControl>)` | `Expanded&` | 设置或替换唯一子控件；空指针抛 `std::runtime_error` |
| `child() const` | `scene::NanControl*` | 只读查询当前子控件指针 |
| `set_flex(int flex)` / `flex() const` | `Expanded&` / `int` | 设置或查询整数权重（自动夹紧 `>= 1`） |
| `layout_flex_factor() const` | `int` | 返回 `flex()`；基类据此生成 `{.basis = 0.0F, .grow = flex}` |
| `relayout()` | `void` | 触发临时布局刷新 |

### 布局细节与边界

- 在 `on_layout()` 中，`Expanded` 向子控件传递紧约束 `NanLayoutConstraints::tight(size())`，并尊重子控件自身 `max_width` / `max_height` 封顶。
- 置于主轴无界容器（例如纵向 `ScrollView` 内的 `Column`）中时，由于主轴无有限余量可分配，`Expanded` 退化为按子项自身约束测量；请勿指望无界主轴下的 `Expanded` 撑开视口。

### 示例

```cpp
// 1:2 比例切分水平空间，并让底部表格占满纵向剩余高度
auto dashboard = ui.column(
    ui.row(
          ui.expanded(1, left_summary_card),
          ui.expanded(2, right_chart_card)
    ).gap(12.0F),
    ui.expanded(data_table)
).gap(12.0F).width(widget::authoring::fill).height(widget::authoring::fill);
```

---

## `Wrap`（别名 `Flow`）

`Wrap`（提供类型别名 `using Flow = Wrap;`）是自动折行/折列的流式容器：当当前行（水平主轴）或当前列（垂直主轴）放不下下一个子控件时自动开启下一段（run），支持独立的段内间距（`gap`）、段间间距（`run_gap`）、三轴对齐以及**单个子控件级交叉轴对齐覆写**。

- **头文件**：`#include <nandina/widget/layout.hpp>`（API 级别：`public`）
- **声明式工厂简写**：
  - `ui.wrap(LayoutAxis axis = horizontal)` / `ui.wrap(c1, c2, ...)` / `ui.wrap(axis, c1, c2, ...)`（`authoring::wrap(...)` 同签名）
- **`NodeBuilder` 专属链式方法**：`.axis(LayoutAxis)`、`.children(c1, c2, ...)`、`.gap(float)`、`.cross_alignment(LayoutAlignment)`。
  > `set_run_gap(...)`、`set_main_alignment(...)`、`set_run_alignment(...)` 与 `set_child_cross_alignment(...)` 经 `.configure(...)` 或实例指针调用。

### 实例方法参考

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `Wrap::create(LayoutAxis axis = horizontal)` / `Wrap(axis)` | `std::shared_ptr<Wrap>` | 默认水平折行 |
| `add(std::shared_ptr<scene::NanControl> child)` | `Wrap&` | 追加子控件；空指针抛 `std::runtime_error` |
| `add(std::shared_ptr<scene::NanControl> child, std::optional<LayoutAlignment> cross_alignment)` | `Wrap&` | 追加子控件并可指定该子项在所在行/列内的交叉轴对齐；传 `space_between` 抛 `std::invalid_argument` |
| `set_child_cross_alignment(scene::NanControl& child, std::optional<LayoutAlignment> alignment)` | `Wrap&` | 运行时设置或清除（`std::nullopt`）指定子控件的交叉轴对齐覆写；传 `space_between` 抛 `std::invalid_argument` |
| `set_axis(LayoutAxis)` / `axis() const` | `Wrap&` / `LayoutAxis` | 切换水平折行或垂直折列 |
| `set_gap(float)` / `gap() const` | `Wrap&` / `float` | 同一行/列内相邻子项的间距（默认 `0.0F`） |
| `set_run_gap(float)` / `run_gap() const` | `Wrap&` / `float` | 相邻行/列之间的间距（默认 `0.0F`） |
| `set_main_alignment(LayoutAlignment)` / `main_alignment() const` | `Wrap&` / `LayoutAlignment` | 每行/列内部子项的主轴对齐（默认 `start`；支持 `space_between`） |
| `set_cross_alignment(LayoutAlignment)` / `cross_alignment() const` | `Wrap&` / `LayoutAlignment` | 行/列内子项默认交叉轴对齐（默认 `start`） |
| `set_run_alignment(LayoutAlignment)` / `run_alignment() const` | `Wrap&` / `LayoutAlignment` | 所有行/列整体在交叉轴上的分布（默认 `start`；`stretch` 会将多余交叉轴空间均分给各段） |
| `relayout()` | `void` | 触发临时布局刷新 |

### 布局细节与边界

- 当父容器主轴无界时不会折行，全部可见子项排成单段；单个子项本身比容器主轴更宽时独占一段。
- 测量结果为主轴取最宽段长度、交叉轴取各段高度之和加 `run_gap`。

### 示例

```cpp
auto tag_cloud = ui.wrap(
                       ui.make<widget::Chip>("C++26"),
                       ui.make<widget::Chip>("SDL3"),
                       ui.make<widget::Chip>("HarfBuzz"),
                       ui.make<widget::Chip>("Wayland")
                   )
                     .width(widget::authoring::fill)
                     .gap(8.0F)
                     .configure([](widget::Wrap& w) {
                         w.set_run_gap(8.0F);
                         w.set_cross_alignment(widget::LayoutAlignment::center);
                     });
```

---

## `Stack`

`Stack` 是**层叠容器**，所有可见子控件共享同一左上角原点 `(0, 0)`，按添加顺序从底到顶绘制（后添加的显示在上方，并优先命中指针事件）。

- **头文件**：`#include <nandina/widget/layout.hpp>`（API 级别：`public`）
- **声明式工厂简写**：`ui.stack()` / `ui.stack(c1, c2, ...)`（`authoring::stack(...)` 同签名）
- **`NodeBuilder` 专属链式方法**：`.children(c1, c2, ...)`。

### 实例方法参考

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `Stack::create()` | `std::shared_ptr<Stack>` | 静态工厂 |
| `add(std::shared_ptr<scene::NanControl> child)` | `Stack&` | 追加一层子控件；空指针抛 `std::runtime_error` |
| `relayout()` | `void` | 触发临时布局刷新 |

### 布局细节与边界

- **测量**：若父约束某轴为紧约束，该轴紧约束会下传给所有子层；否则以 `min = 0, max = parent_max` 测量每个可见子层，取最大宽与最大高作为容器自然尺寸。
- **排列**：每个可见子层均按 `NanLayoutConstraints::tight(size())` 测量并摆放在 `(0, 0)`；若某子层设置了更小的固定宽/高或 `max_width`/`max_height`，则只占左上角对应区域（如需居中或停靠在边角，可在该层包一层 `Center` / `Padding` 或直接改用 `AnchorCanvas`）。

### 示例

```cpp
// 背景图 + 右下角半透明文字角标
auto banner = ui.stack(
                    ui.make<widget::Image>("asset://hero.png")
                        .image_scale(widget::ImageScale::cover),
                    ui.center(
                        ui.surface(ui.make<widget::Label>("NandinaUI 1.0"))
                            .padding(foundation::NanInsets::symmetric(16.0F, 8.0F))
                    )
                )
                  .width(widget::authoring::fill)
                  .height(220.0F);
```

---

## `Grid`

`Grid` 是**固定列数的均分网格容器**：子控件按添加顺序从左到右、逐行填入网格，行数随子控件数量自动增长（`ceil(count / columns)`）。所有列共享相等的列宽轨道，每行高度取该行内所有可见子项的最大测量高度。

- **头文件**：`#include <nandina/widget/grid.hpp>`（API 级别：`public`）
- **声明式工厂简写**：`ui.grid(int columns = 2)` / `ui.grid(int columns, c1, c2, ...)`（`authoring::grid(...)` 同签名）
- **`NodeBuilder` 专属链式方法**：`.children(c1, c2, ...)`、`.cross_alignment(LayoutAlignment)`。
  > **注意**：`Grid::set_gap(float column_gap, float row_gap)` 是双参数方法，不匹配 `NodeBuilder::gap(float)`；设置网格列/行间距或运行时改列数请使用 `.configure([](widget::Grid& g) { g.set_gap(12.0F, 12.0F); })`。

### 实例方法参考

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `Grid::create(int columns = 2)` / `Grid(int columns = 2)` | `std::shared_ptr<Grid>` | 构造网格，列数自动夹紧为 `std::max(1, columns)` |
| `add(std::shared_ptr<scene::NanControl> child)` | `Grid&` | 追加子控件（内部调用 `add_child` 并标脏） |
| `set_columns(int columns)` / `columns() const` | `Grid&` / `int` | 设置或查询列数（自动夹紧 `>= 1`，默认 `2`） |
| `set_column_gap(float gap)` / `column_gap() const` | `Grid&` / `float` | 列间距（默认 `0.0F`，自动夹紧 `>= 0.0F`） |
| `set_row_gap(float gap)` / `row_gap() const` | `Grid&` / `float` | 行间距（默认 `0.0F`，自动夹紧 `>= 0.0F`） |
| `set_gap(float column_gap, float row_gap)` | `Grid&` | 同时设置列间距与行间距（均自动夹紧 `>= 0.0F`） |
| `set_cross_alignment(LayoutAlignment)` / `cross_alignment() const` | `Grid&` / `LayoutAlignment` | 单元格内子控件的垂直对齐方式（默认 `start`；`stretch` 将未声明固定/百分比高度的子项拉伸至整行高） |
| `relayout()` | `void` | 已入树时以 `ProvisionalRelayoutScope` 仅重排网格自身（不干扰外层窗口视口） |

### 布局细节与边界

- **等宽列轨道**：给定总宽时，`cell_width = max(0, total_width - column_gap * (columns - 1)) / columns`；松约束下先发现所有可见子项中的最宽值 `widest`，再按 `total_column_gap + widest * columns` 夹紧计算统一列宽，然后按该列宽重测所有子项以得到准确的折行行高。
- **尊重子项 `LayoutFlexPolicy::limits`**：单元格约束会与子项自身的 `layout_flex_policy().limits` 取交集。
- **仅重排自身**：`Grid` 不支持跨列（colspan）/跨行（rowspan）；若需不规则列宽或表格语义请改用 [`Table`](table.md) 或 [`DataTable`](data_table.md)。

### 示例

```cpp
auto kpi_grid = ui.grid(3, card_cpu, card_mem, card_disk, card_net, card_io, card_fps)
                    .width(widget::authoring::fill)
                    .cross_alignment(widget::LayoutAlignment::stretch)
                    .configure([](widget::Grid& g) {
                        g.set_gap(16.0F, 12.0F);
                    });
```

---

## `Padding` 与 `Center`

两者均为极轻量的单子项包装器，不绘制任何视觉内容，也不引入无障碍角色。

- **头文件**：`#include <nandina/widget/layout.hpp>`（API 级别：`public`）
- **声明式工厂简写**：
  - `ui.padding(NanInsets insets)` / `ui.padding(NanInsets insets, child)`（`authoring::padding(...)` 同签名）
  - `ui.center()` / `ui.center(child)`（`authoring::center(...)` 同签名）
- **`NodeBuilder` 专属链式方法**：
  - `Padding`：`.child(child)`、`.padding(NanInsets)`
  - `Center`：`.child(child)`

### 实例方法参考

#### `Padding`

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `Padding::create(NanInsets insets = all(0.0F))` / `Padding(insets)` | `std::shared_ptr<Padding>` | 构造内边距包装器 |
| `set_child(std::shared_ptr<scene::NanControl>)` / `child() const` | `Padding&` / `scene::NanControl*` | 设置/替换或只读查询唯一子控件；空指针抛 `std::runtime_error` |
| `set_padding(foundation::NanInsets)` / `padding() const` | `Padding&` / `NanInsets` | 设置或查询四侧内边距 |
| `relayout()` | `void` | 触发临时布局刷新 |

#### `Center`

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `Center::create()` | `std::shared_ptr<Center>` | 构造居中包装器 |
| `set_child(std::shared_ptr<scene::NanControl>)` / `child() const` | `Center&` / `scene::NanControl*` | 设置/替换或只读查询唯一子控件；空指针抛 `std::runtime_error` |
| `relayout()` | `void` | 触发临时布局刷新 |

### 布局细节与边界

- `Padding` 用 `constraints.deflated(insets)` 测量子控件，自身自然尺寸加上 `insets.horizontal_sum()` / `vertical_sum()`；排列时子控件置于 `(left, top)` 且宽高夹紧不超过 `max(0, width - h_sum)` / `max(0, height - v_sum)`。
- `Center` 在测量时以 `min = 0, max = parent_max` 测量子控件并返回受父约束夹紧的尺寸；排列时将子控件置于 `((width - child_w) * 0.5, (height - child_h) * 0.5)`（当外层给 `Center` 更大的紧约束槽位如 `width(fill)` 或 `Expanded` 时即产生居中效果）。

### 示例

```cpp
auto centered_empty = ui.padding(
    foundation::NanInsets::all(24.0F),
    ui.center(
        ui.make<widget::EmptyState>("暂无记录", "点击右上角按钮创建第一条数据。")
    )
).width(widget::authoring::fill).height(widget::authoring::fill);
```

---

## `ScrollView`

`ScrollView` 是**单子项裁剪滚动视口**，默认开启 `ControlOverflow::clip`，支持纵向（`vertical`）、横向（`horizontal`）与双轴（`both`）鼠标滚轮滚动、程序化偏移以及布局后延迟滚到底部（`request_scroll_to_end()`）。

- **头文件**：`#include <nandina/widget/scroll_view.hpp>`（API 级别：`public`）
- **声明式工厂简写**：
  - `ui.scroll_view(ScrollAxis axis = ScrollAxis::vertical)`
  - `ui.scroll_view(child)`（默认 `ScrollAxis::vertical`）
  - `ui.scroll_view(ScrollAxis axis, child)`
  - （`authoring::scroll_view(...)` 同签名）
- **`NodeBuilder` 专属链式方法**：`.child(child)`、`.wheel_step(float)`。
  > `set_axis(ScrollAxis)`、`set_scroll_offset(...)`、`scroll_by(...)`、`request_scroll_to_end()` 在构造时传入或经 `.configure(...)`/实例指针调用（`NodeBuilder::axis(LayoutAxis)` 仅面向 `LayoutAxis` 容器，不适用于 `ScrollAxis`）。

### 实例方法参考

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `ScrollView::create(ScrollAxis axis = vertical)` / `ScrollView(axis)` | `std::shared_ptr<ScrollView>` | 构造滚动视口，默认开启 `ControlOverflow::clip` |
| `set_child(std::shared_ptr<scene::NanControl>)` / `child() const` | `ScrollView&` / `scene::NanControl*` | 设置/替换或查询唯一内容子控件；空指针抛 `std::runtime_error` |
| `set_axis(ScrollAxis axis)` / `axis() const` | `ScrollView&` / `ScrollAxis` | 设置或查询滚动方向（默认 `vertical`），自动重夹紧偏移 |
| `set_scroll_offset(foundation::NanPoint offset)` / `scroll_offset() const` | `ScrollView&` / `NanPoint` | 设置或查询当前滚动偏移，自动夹紧在 `[0, maximum_scroll_offset()]` 并立即平移子控件 |
| `scroll_by(foundation::NanPoint delta)` | `ScrollView&` | 相对增量滚动 |
| `maximum_scroll_offset() const` | `foundation::NanPoint` | 允许的最大滚动偏移（非滚动轴恒为 `0`，滚动轴为 `max(0, content - viewport)`） |
| `content_size() const` | `foundation::NanSize` | 最近一次测量/布局得到的内部内容总尺寸 |
| `set_wheel_step(float step)` / `wheel_step() const` | `ScrollView&` / `float` | 滚轮单刻度逻辑像素步长（默认 `40.0F`）；非有限或 `< 0` 抛 `std::invalid_argument` |
| `request_scroll_to_end()` | `void` | 预约在下次布局完成后的 `post_layout` 滚到内容末尾（适用于日志流/聊天列表）；脱离树时调用也会被记住，待入树后自动执行；离树时自动取消挂起请求 |

### 布局与交互细节

- **非滚动轴约束透传**：
  - `ScrollAxis::vertical`：对子控件固定横向宽为视口宽（`min_width = max_width = viewport_width`），纵向保持无界，确保内部多行文字按视口宽正确折行并在单次布局收敛。
  - `ScrollAxis::horizontal`：纵向受视口高约束，横向无界；当鼠标仅有纵向滚轮事件（`delta.x == 0`）时自动把纵向滚轮映射为横向滚动。
  - `ScrollAxis::both`：两轴均保持 `loose()` 无界测量。
- **滚轮冒泡**：如果当前方向已经滚到边界导致偏移未变化，`on_input()` 返回 `false` 不消费事件，让外层嵌套的 `ScrollView` 可以继续接管滚动。

### 示例

```cpp
auto page_scroll = ui.scroll_view(
                         ui.padding(
                             foundation::NanInsets::all(20.0F),
                             ui.column(section_a, section_b, section_c).gap(16.0F)
                         )
                     )
                       .width(widget::authoring::fill)
                       .height(widget::authoring::fill)
                       .wheel_step(48.0F)
                       .build();
```

---

## `AnchorCanvas`

`AnchorCanvas` 是**显式相对锚点布局容器**，允许子控件声明相对于父画布边缘/中心或其他同级兄弟边缘/中心的几何关系（`left`、`right`、`top`、`bottom`、`horizontal_center`、`vertical_center`，配合 `+ offset` / `- offset` 偏移量）。容器在布局期构建依赖图并进行拓扑排序求解：任何悬空引用、跨容器引用、同轴冲突或循环依赖都会**确定性地抛出异常**，绝不静默产生错位布局。

- **头文件**：`#include <nandina/scene/anchor_canvas.hpp>`、`#include <nandina/scene/anchors.hpp>`、`#include <nandina/scene/node_ref.hpp>`（API 级别：全部 `public`）
- **声明式工厂简写**：
  - `ui.anchor_canvas()` / `ui.anchor_canvas(c1, c2, ...)`（`authoring::anchor_canvas(...)` 同签名）
  - 节点引用工厂：`ui.ref<T>()`（创建 `scene::NodeRef<T>`，用于前向引用或跨表达式绑定）
- **`NodeBuilder` 相关成员与方法**：
  - `builder.anchor`（`const scene::AnchorLines`）：暴露当前节点的 6 条锚点线 `.left`、`.right`、`.top`、`.bottom`、`.horizontal_center`、`.vertical_center`
  - `builder.parent.anchor`（`const scene::AnchorLines`）：暴露当前节点**直接父画布**的 6 条锚点线
  - `.bind(const scene::NodeRef<Target>& ref)`：将节点绑定到外部声明的 `NodeRef`（单次绑定，重复绑定抛 `std::logic_error`）
  - `.anchor_to(scene::AnchorSpec spec)`：设置静态锚点规格
  - `.anchor_to(Source& source)`：绑定响应式 `Signal<AnchorSpec>` / `Computed<AnchorSpec>`（需要 `BuildContext`）
  - `.children(c1, c2, ...)`：依次调用 `AnchorCanvas::add(...)`

### 实例方法与核心类型参考

#### `scene::AnchorCanvas`

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `add(std::shared_ptr<NanControl> child)` | `AnchorCanvas&` | 仅挂载子控件而不立即求解，允许表达式后面的节点完成前向 `NodeRef` 绑定 |
| `set_child_anchors(std::span<const Update> updates)` | `void` | **原子事务性批量更新**多个直接子项的 `AnchorSpec`：先按当前画布尺寸完整预求解校验（失败则抛异常且全部子项保持原状），通过后一次性提交并标脏；适用于运行时切换多控件布局模式避免中间态出现环 |
| `is_anchor_canvas() const` | `bool` | 恒返回 `true` |

#### `scene::AnchorSpec` 与 `scene::AnchorTarget`

```cpp
struct AnchorSpec {
    std::optional<AnchorTarget> left;
    std::optional<AnchorTarget> right;
    std::optional<AnchorTarget> top;
    std::optional<AnchorTarget> bottom;
    std::optional<AnchorTarget> horizontal_center;
    std::optional<AnchorTarget> vertical_center;
};
```

- `AnchorTarget` 支持 `+ float` 与 `- float` 运算符附加像素偏移（例如 `toolbar.anchor.bottom + 12.0F`、`badge.parent.anchor.right - 16.0F`）。
- 同一轴上不能同时设置中心锚点与边缘锚点（如 `horizontal_center` + `left`），且不能混用横纵线（如把 `top` 赋给 `left`），否则 `validate()` 抛 `std::invalid_argument`。

### 非循环 `content` 轴向测量与排列容器组合

`AnchorCanvas` 既可作为固定/填满尺寸画布，也能自然嵌在 `Column`、`Row`、`Expanded`、`Card`、`ScrollView` 等排列容器中：

- **确定尺寸轴**：当画布自身在某轴声明了固定值、`fill` / `percent`（父轴有限）或由外层容器赋予紧约束（如 `Expanded`、`Stack`、`Resizable`）时，该轴按确定尺寸求解；子项可自由引用 `parent.anchor.right` / `bottom` / `horizontal_center` / `vertical_center` 与百分比尺寸。
- **非循环 `content` 轴**：当某轴为默认 `content` 且**没有任何子项**引用该轴上的父远端/中心线（`right`/`horizontal_center` 或 `bottom`/`vertical_center`）或百分比尺寸时，画布自动求解并收缩为 `max(0, 所有子项最远边)`，从而可以在 `Column` / `ScrollView` 中按内容自适应高度。
- **确定性报错规则**（均抛 `std::logic_error`）：
  1. 在非 `AnchorCanvas` 父容器下给子控件设置非空锚点，或带着未清除的锚点把子控件移入线性容器。
  2. 子项在 `AnchorCanvas` 中使用 `fill`（请改用双边锚点 `left` + `right` 或 `top` + `bottom`）或使用 `Expanded` / `FlexItem`。
  3. 同一轴同时指定双边锚点（如 `left` + `right`）和显式固定/百分比尺寸（请保持该轴默认 `content`）。
  4. 任何兄弟循环依赖（包括跨轴循环：A 的 X 依赖 B，B 的 Y 依赖 A）、自引用、引用已过期或不属于当前画布的节点。
  5. 在无界轴上使用 `fill`/`percent`，或在 `content` 轴上引用父远端/中心锚点或子项百分比尺寸。

### 示例

```cpp
#include <nandina/scene/anchor_canvas.hpp>
#include <nandina/widget/controls.hpp>

// 前向引用：允许先写依赖关系，稍后绑定目标节点
auto header_ref = ui.ref<widget::Surface>();
auto sidebar_ref = ui.ref<widget::Surface>();

auto header = ui.surface(ui.make<widget::Label>("顶部标题栏"))
                  .padding(foundation::NanInsets::symmetric(16.0F, 10.0F))
                  .bind(header_ref);
header.anchor_to({
    .left = header.parent.anchor.left,
    .right = header.parent.anchor.right,
    .top = header.parent.anchor.top,
});

auto sidebar = ui.surface(ui.make<widget::Label>("导航栏"))
                   .width(200.0F)
                   .padding(foundation::NanInsets::all(12.0F))
                   .bind(sidebar_ref);
sidebar.anchor_to({
    .left = sidebar.parent.anchor.left,
    .top = header_ref.anchor.bottom + 8.0F,
    .bottom = sidebar.parent.anchor.bottom,
});

auto content = ui.surface(ui.make<widget::Label>("主内容区"))
                   .padding(foundation::NanInsets::all(16.0F));
content.anchor_to({
    .left = sidebar_ref.anchor.right + 8.0F,
    .right = content.parent.anchor.right,
    .top = header_ref.anchor.bottom + 8.0F,
    .bottom = content.parent.anchor.bottom,
});

auto canvas = ui.anchor_canvas(header, sidebar, content)
                  .width(widget::authoring::fill)
                  .height(widget::authoring::fill)
                  .build();
```

---

## 最佳实践与常见陷阱

- **线性主轴用 `Expanded`，交叉轴用 `fill`**：在 `Row` 里让某一栏吃满剩余宽度请用 `ui.expanded(child)` 而非 `.width(fill)`；在 `Column` 里让整行卡片撑满列宽则用 `.width(fill)` 或给 `Column` 设 `.cross_alignment(LayoutAlignment::stretch)`。
- **不要把虚拟化视图直接塞进无界 `ScrollView`**：[`DataTable`](data_table.md)、[`ListView`](list_view.md) 和 [`TreeView`](tree_view.md) 自身自带视口与滚轮滚动，依赖有限高度才能仅物化可见行；放入纵向 `ScrollView` 会使其按全量行数展开而失去虚拟化收益。正确做法是放在有界高度的 `ui.expanded(...)` 或固定高度槽位中。
- **给 `ScrollView` 本身一个有限视口高度**：`ScrollView` 自身如果没有有限高度（例如被直接放进无限高容器），它会把整个内容高度上报出来而不会产生滚动条行为；常规页面用法是把外层 `ScrollView` 放进根容器或 `Expanded` 中并设 `.height(fill)`。
- **在 `Grid` 上配置间距请用 `.configure(...)`**：`NodeBuilder::gap(float)` 仅适用于单参数 `set_gap(float)` 的容器（`Column`、`Row`、`Flex`、`Wrap`）；`Grid` 的接口是 `set_gap(column_gap, row_gap)`、`set_column_gap(float)` 与 `set_row_gap(float)`。
- **切勿在单子项容器上直接调 `NanNode::add_child()`**：`Padding`、`Surface`、`Center`、`Expanded`、`FlexItem`、`ScrollView`、`Card`、`AspectRatio` 都依赖 `set_child(...)` 维护唯一子槽位，绕过 `set_child()` 会导致容器测不到子控件。
- **跨容器迁移带锚点节点前先清空锚点**：把曾放在 `AnchorCanvas` 里的子控件移入 `Column` / `Row` 前，必须先调用 `node->set_anchors({})`，否则挂载或布局时会因父容器校验失败而抛 `std::logic_error`。
- **运行时成对修改锚点请用 `AnchorCanvas::set_child_anchors(...)`**：若要在 A 依赖 B 与 B 依赖 A 之间切换布局模式，逐个调用 `set_anchors()` 会在中间状态触发临时环校验；使用 `set_child_anchors(updates)` 可原子完成切换。

---

## 相关文档

- [`Surface`](surface.md) —— 继承 `Padding` 的主题底面与表现层动画原语
- [`Card`](card.md) —— 主题配方驱动的单子项卡片容器
- [`AspectRatio`](aspect_ratio.md) —— 紧约束槽位内保比布局容器
- [`Resizable`](resizable.md) —— 可拖拽与键盘调节的双栏分割容器
- [`DataTable`](data_table.md) / [`ListView`](list_view.md) / [`TreeView`](tree_view.md) —— 自带纵向虚拟化滚动的数据视图组件
- [`Table`](table.md) —— 静态全量物化多列表格
- [`组件文档索引`](README.md) —— 全部内置组件导航
