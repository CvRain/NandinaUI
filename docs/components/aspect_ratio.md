# AspectRatio

`AspectRatio` 是**单子项固定宽高比容器**，始终将唯一子控件布局在满足 `width / height == ratio()` 的最大内接矩形中。它专门解决外层布局容器（如 `Expanded`、`Stack`、`Grid`、`Resizable`）施加紧约束槽位时子控件被拉伸变形的问题，常用于视频/图片预览、地图画布、缩略图卡片与等比仪表盘。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/aspect_ratio_dark.png">
  <img alt="AspectRatio 组件外观预览" src="images/aspect_ratio_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/aspect_ratio.hpp>`（也可经 `<nandina/widget/controls.hpp>` 引入） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` → `scene::NanNode2D` → `scene::NanNode` |
| 声明式入口 | `ui.aspect_ratio(...)` / `authoring::aspect_ratio(...)` / `ui.make<widget::AspectRatio>(...)` |
| 直接工厂 | `widget::AspectRatio::create(ratio = 1.0F, alignment = LayoutAlignment::center)` |
| 语义角色 | 继承默认 `semantics::Role::none`（纯布局容器，透传子控件语义） |
| 主题配方 | 无独立主题配方 |

---

## 何时使用

`AspectRatio` 容器与 `NanControl::set_aspect_ratio(float)`（或构建器 `.aspect_ratio(float)`）有着明确的分工：

- 节点级的 `NanControl::set_aspect_ratio(float)` 仅作用于自身的 `measure_layout()` 阶段；当父容器（如 `Expanded`、`Stack`、`Grid`、`Resizable`）在 `layout_to(rect)` 阶段分配一个与目标比例不符的紧约束槽位时，节点最终尺寸仍会被父槽位覆盖。
- **`AspectRatio` 容器**在 `on_layout()` 内部吸收外层槽位，并在该槽位中计算出严格满足 `ratio()` 的**最大内接矩形（`content_rect()`）**，再按 `alignment()` 将子控件紧约束摆放在该内接矩形中。

| 场景 | 建议 |
| --- | --- |
| 在 `Expanded`、`Resizable`、`Grid`、`Stack` 或任意可变宽高槽位中严格保持 `16:9`、`4:3`、`1:1` 等比例 | **本组件**（`AspectRatio`） |
| 在普通流式测量中仅给叶子控件自身附加一个宽高比测量提示 | `NodeBuilder::aspect_ratio(float)` / `NanControl::set_aspect_ratio(float)` |
| 仅需要把固定尺寸子控件居中，不按比例缩放 | 改用 [`Center`](layout_containers.md#padding-与-center) |

---

## 快速开始

### 声明式写法（推荐）

`BuildContext`（`ui`）提供多组工厂简写，可直接传入比例、对齐方式与唯一子控件：

```cpp
#include <nandina/widget/aspect_ratio.hpp>
#include <nandina/widget/controls.hpp>

// 1. 工厂简写（默认居中对齐）
auto preview = ui.aspect_ratio(
    16.0F / 9.0F,
    ui.surface(ui.center(ui.make<widget::Label>("16:9 预览区")))
        .box_style(theme::BoxStyle {
            .fill = theme::ThemeColor::token(theme::ColorToken::muted),
            .border = theme::ThemeColor::token(theme::ColorToken::border),
            .border_width = theme::ThemeScalar::token(theme::ScalarToken::border_thin),
            .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_md),
        })
);

// 2. ui.make<AspectRatio> 入口（支持链式配置对齐方式）
auto aligned = ui.make<widget::AspectRatio>(4.0F / 3.0F)
                   .alignment(widget::LayoutAlignment::start)
                   .child(ui.make<widget::Label>("左上对齐 4:3"));
```

### 直接构造写法

```cpp
auto frame = widget::AspectRatio::create(16.0F / 9.0F, widget::LayoutAlignment::center);
frame->set_child(widget::Surface::create());
```

---

## 常见用法

### 在紧约束工作台分栏中锁定媒体比例

把 `AspectRatio` 放进 [`Resizable`](resizable.md) 或 [`Expanded`](layout_containers.md#expanded) 内时，无论用户怎么拖拽分栏或缩放窗口，内部画面始终维持 `16:9` 居中显示（多余空间作为留白）：

```cpp
auto viewport = ui.resizable(
    sidebar,
    ui.padding(
        foundation::NanInsets::all(16.0F),
        ui.aspect_ratio(
            16.0F / 9.0F,
            ui.make<widget::Image>("asset://video/poster.png")
                .image_scale(widget::ImageScale::cover)
        )
    )
);
```

### 控制多余空间的对齐方向（`start` / `center` / `end`）

当外层槽位比目标比例更宽（左右多出空间）或更高（上下多出空间）时，通过 `.alignment(...)` 指定内接盒子停靠在槽位的左上（`start`）、居中（`center`，默认）还是右下（`end`）：

```cpp
auto top_left_thumb = ui.aspect_ratio(
    1.0F,
    widget::LayoutAlignment::start,
    ui.make<widget::Image>("asset://avatars/cover.png")
        .image_scale(widget::ImageScale::cover)
)
                          .width(240.0F)
                          .height(160.0F);
// 槽位 240×160 中，内接 1:1 矩形为 160×160，停靠在 (0, 0)
```

### 动态切换比例并查询实际内接矩形

可以通过 `set_ratio(...)` 在运行时切换画幅（例如 `16:9` ↔ `4:3` ↔ `1:1`），并通过 `content_rect()` 获取最近一次布局后分配给子控件的局部坐标与尺寸：

```cpp
auto frame = ui.aspect_ratio(16.0F / 9.0F, canvas).build();
// 切换为正方形画幅
frame->set_ratio(1.0F);
// 布局完成后查询子控件局部矩形
const foundation::NanRect inner = frame->content_rect();
```

---

## 测量与布局规则

### `on_measure` 与 `on_layout` 行为矩阵

`AspectRatio` 在不同父级约束组合下遵循确定性的几何求解规则：

| 父级约束情形 | `on_measure` 返回尺寸 | `on_layout` 子项落位（`content_rect()`） |
| --- | --- | --- |
| 宽度有限、高度无界（如垂直 `Column`、`ScrollView`） | `w = max(min_w, max_w)`，`h = w / ratio()`（若 `h < min_h` 则回拉 `h = min_h`、`w = min(max_w, h * ratio())`） | 在实际 `size()` 内求最大内接 `ratio()` 矩形并按 `alignment()` 定位 |
| 高度有限、宽度无界（如水平 `Row`） | `h = max(min_h, max_h)`，`w = h * ratio()`（若 `w < min_w` 则回拉 `w = min_w`、`h = min(max_h, w / ratio())`） | 同上 |
| 两轴均有限（loose / bounded） | 在 `max_width × max_height` 内求最大内接 `ratio()` 矩形，再满足 `min_width` / `min_height` 夹紧 | 同上 |
| 两轴均有限且父级赋予紧槽位（`Expanded`、`Stack`、`Resizable`） | 容器接受父级紧槽位尺寸；比例约束下沉到 `on_layout()` | 即使外层 `size()` 比例不等于 `ratio()`，子控件仍以紧约束布局于内接 `content_rect()` |
| 两轴均无界（`loose()`） | 先以 `loose()` 测量子控件自然尺寸 `(cw, ch)`，取 `width = max(base_w, base_h * ratio())`、`height = width / ratio()` 包络子控件 | 同上 |

### 内接矩形与对齐偏移

设容器当前实际尺寸为 `(avail_w, avail_h)`：

1. 若任一轴 `<= 0`，`content_rect()` 退化为空矩形 `(0, 0, 0, 0)`。
2. 否则先尝试铺满宽 `target_w = avail_w`、`target_h = target_w / ratio()`；若 `target_h > avail_h`，改为铺满高 `target_h = avail_h`、`target_w = target_h * ratio()`。
3. 偏移量按 `alignment()` 计算：`start` 为 `(0, 0)`，`center` 为 `((avail_w - target_w) * 0.5, (avail_h - target_h) * 0.5)`，`end` 为 `(avail_w - target_w, avail_h - target_h)`。
4. `on_layout()` 对可见子控件以 `NanLayoutConstraints::tight(content_rect_.get_size())` 重新测量并调用 `layout_to(...)`（若子控件自身设置了更小的 `max_width`/`max_height`，将遵循其测量结果）。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| `ui.aspect_ratio(...)` | `ui.aspect_ratio(float ratio = 1.0F, LayoutAlignment alignment = center)` | 空容器构造简写（`authoring::aspect_ratio` 同签名） |
| `ui.aspect_ratio(child)` | `ui.aspect_ratio(Child&& child)` | 默认 `1:1` 居中并直接挂载子控件 |
| `ui.aspect_ratio(ratio, child)` | `ui.aspect_ratio(float ratio, Child&& child)` | 指定比例（默认居中）并挂载子控件 |
| `ui.aspect_ratio(ratio, align, child)` | `ui.aspect_ratio(float ratio, LayoutAlignment alignment, Child&& child)` | 同时指定比例、对齐与子控件 |
| `ui.make<AspectRatio>(...)` | `ui.make<widget::AspectRatio>(float ratio = 1.0F, LayoutAlignment alignment = center)` | `ComponentTraits` 入口 |
| `ui.make<AspectRatio>(ratio, child)` | `ui.make<widget::AspectRatio>(float ratio, std::shared_ptr<scene::NanControl> child)` | `ComponentTraits` 带子控件重载（`child` 非空时挂载） |
| 静态工厂 | `AspectRatio::create(float ratio = 1.0F, LayoutAlignment alignment = LayoutAlignment::center)` | 返回 `std::shared_ptr<AspectRatio>` |
| 构造函数 | `explicit AspectRatio(float ratio = 1.0F, LayoutAlignment alignment = LayoutAlignment::center)` | 非法 `ratio` 或 `alignment` 抛 `std::invalid_argument` |

### 构建器链式方法（`NodeBuilder<AspectRatio>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）与 `.configure(...)` 均适用。
> 注意：`clear_child()` 与 `relayout()` 无独立链式简写，请通过 `.configure(...)` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.ratio(value)` | `float` | 调用 `set_ratio(value)` |
| `.alignment(value)` | `widget::LayoutAlignment` | 调用 `set_alignment(value)`（仅接受 `start` / `center` / `end`） |
| `.child(child)` | `std::shared_ptr<scene::NanControl>` 或 `NodeBuilder<T>` | 调用 `set_child(...)` |

### 实例方法参考

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_ratio(float ratio)` / `ratio() const noexcept` | `AspectRatio&` / `float` | 设置或查询目标 `width / height` 比例（默认 `1.0F`）；非有限或 `<= 0` 抛 `std::invalid_argument` |
| `set_alignment(LayoutAlignment alignment)` / `alignment() const noexcept` | `AspectRatio&` / `LayoutAlignment` | 设置或查询内接矩形对齐方式（默认 `center`）；仅允许 `start`、`center`、`end`，传入 `stretch` 或 `space_between` 抛 `std::invalid_argument` |
| `set_child(std::shared_ptr<scene::NanControl> child)` | `AspectRatio&` | 设置或替换唯一子控件；传入 `nullptr`、自身、祖先节点、已有父节点或已在树中的节点均抛 `std::invalid_argument`；若子控件携带非 `AnchorCanvas` 锚点则抛 `std::logic_error`；替换旧子控件前自动释放旧子树上的指针捕获与焦点 |
| `clear_child()` | `AspectRatio&` | 移除并销毁当前子控件，释放其输入捕获/焦点，并将 `content_rect()` 重置为空矩形 |
| `child() const noexcept` | `scene::NanControl*` | 只读查询当前子控件指针（无子控件时返回 `nullptr`） |
| `content_rect() const noexcept` | `foundation::NanRect` | 返回最近一次布局计算得到的子控件局部矩形 |
| `child_axis_assignment(child, horizontal) const` | `scene::ChildAxisAssignment` | 上次约束任一轴有限时返回 `assigned`，否则返回 `pass_through` |
| `relayout()` | `void` | 以 `ProvisionalRelayoutScope` 按 `loose()` 约束触发一次临时测量与排列 |

---

## 交互行为与无障碍语义

- **输入与焦点**：`AspectRatio` 本身不可聚焦、不拦截事件；槽位内的留白区域不会把点击转发给子控件，子控件仅在 `content_rect()` 内响应命中。
- **子树安全释放**：调用 `set_child(...)` 替换旧子控件或 `clear_child()` 移除子控件时，若场景树的 `pointer_capture()` 或 `focused_node()` 落在被移除子树内，会自动释放捕获并清空焦点，防止悬空状态。
- **无障碍语义**：继承 `NanNode` 默认 `semantics::Role::none`，子控件语义完整保留。

---

## 最佳实践与常见陷阱

- **不要混淆 `.ratio(...)` 与 `.aspect_ratio(...)`**：在 `NodeBuilder<AspectRatio>` 上，`.ratio(16.0F / 9.0F)` 设置的是 `AspectRatio` 容器自身的内接比例，而 `.aspect_ratio(...)` 调用的是基类 `NanControl::set_aspect_ratio(...)`（作用在外层尺寸规格上）。配置 `AspectRatio` 请始终使用 `.ratio(...)` 或构造参数。
- **`alignment` 仅支持 `start` / `center` / `end`**：传入 `LayoutAlignment::stretch` 或 `LayoutAlignment::space_between` 会直接抛出 `std::invalid_argument`。
- **配合 `Image` 使用 `ImageScale::cover`**：把未知原始比例的图片放入 `AspectRatio` 时，给 `Image` 设置 `.image_scale(widget::ImageScale::cover)`（按需再配 `.cover_anchor(...)`）可避免图片内部再次留黑边。
- **在无界双轴下需要有尺寸的子控件**：如果 `AspectRatio` 同时处于宽高都无界的容器中且内部子控件自然尺寸为 `0×0`（例如空的 `Surface`），容器会测量为 `0×0`；请给 `AspectRatio` 至少一个有限轴约束（如 `.width(widget::authoring::fill)` 或固定宽/高）。

---

## 相关组件

- [`布局容器参考`](layout_containers.md) —— `Expanded`、`Stack`、`Grid`、`Center` 等内置布局容器与尺寸约束说明
- [`Image`](image.md) —— 配合 `AspectRatio` 实现等比封面与裁剪定位
- [`Card`](card.md) —— 组合零边距卡片与 `AspectRatio` 构建媒体卡片
- [`Resizable`](resizable.md) —— 在可拖拽分栏中嵌入 `AspectRatio` 保证视口比例稳定
- [`Surface`](surface.md) —— 为比例画布提供底色、边框与圆角背景

---

## 已知边界

- 仅支持单个子控件；若要在等比区域上叠加角标或浮层控件，请在 `AspectRatio` 内部嵌套一个 [`Stack`](layout_containers.md#stack) 或 [`AnchorCanvas`](layout_containers.md#anchorcanvas)。
- `alignment` 为单值枚举，同时作用于多余空间的水平与垂直方向（`start` = 左上、`center` = 居中、`end` = 右下），暂不支持横纵两轴分别指定不同对齐。
