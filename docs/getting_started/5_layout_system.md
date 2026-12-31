# 使用布局系统组织界面

当窗口中只有一个控件时，位置似乎不是问题；一旦标题、展示区和多个按钮同时出现，界面就需要一套稳定的空间规则。NandinaUI 提供了两套互补的界面排布方式：**`Layout`（排列容器布局）** 与 **`Anchor`（锚定画布）**。日常开发中，绝大多数常规界面都以 `Layout` 为主力。

NandinaUI 的布局系统通过 `Row`、`Column`、`Grid`、`Center`、`Padding`、`Expanded` 等容器表达父子关系和尺寸约束，让控件树本身就能说明每个元素应当如何排列。

本章会以一个**计数器界面**为例（并与下一章联动，在下一章接入响应式信号让它真正动起来），带你一步步把多个控件组织成结构清晰、缩放自适应的完整界面，并理解“约束向下传递、尺寸向上返回、位置由父级安排”的布局思路。

## 本章目标

- 使用 `ui.row(...)`、`ui.column(...)`、`ui.grid(...)`、`ui.center(...)` 和 `ui.padding(insets, child)` 组合控件。
- 掌握构造期子项简写（如 `ui.column(a, b)`）与 `.child()` / `.children()` 的分工。
- 理解 `content`、固定数值、`fill`、`percent` 四种尺寸表达以及 `gap` / `cross_alignment`。
- 分清 **`fill`**（占满父容器该轴 100% 约束上限）与 **`Expanded`**（在 `Row` / `Column` 主轴上分摊剩余空间）的区别。
- 了解 `Flex`、`Wrap`、`Stack`、`ScrollView` 与 `AnchorCanvas`（锚定画布）各自的适用场景。

---

## 1. 先看目标界面与结构拆解

为了把常用容器串在一起，本章先搭出下面这个计数器界面：它包含一个数值展示区和六个按钮——中间四个按钮（`-1`、`+1`、`-5`、`+5`）用于增减数值，底部的 `Ok` 与 `Reset` 用于锁定和重置状态。本节聚焦“如何画出这个布局”，具体的数据与交互状态将在下一章接入。

![计数器目标布局草图](images/5_layout_system_1.png)

拿到任何界面草图，动手写代码前先按**从外到内、从主轴到局部**拆成树形结构：

1. **最外层留白与纵向主干**：整个窗口四周保留均匀边距（`Padding`），内部自上而下是一列（`Column`）；
2. **顶部弹性留白 + 数值展示卡**：上方放一个弹性空白（`ui.expanded()`），下面是一张横跨可用宽度的 `Card`，里面居中显示 `114`（`Label`）；
3. **中部 2×2 增减按钮区**：四个等宽按钮排成两行两列（`Grid`），整体水平居中；
4. **中部弹性留白 + 底部操作栏**：再用一个 `ui.expanded()` 把底栏推到窗口底部；底栏是一行（`Row`），`Ok` 贴左、`Reset` 贴右，中间靠一个空的 `ui.expanded()` 撑开距离。

---

## 2. 从空白窗口模板出发

沿用上一章的 `NanWindow` + `app::Page<>` 结构，先准备一个 600×450 的最小窗口骨架：

```cpp
#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_page.hpp>
#include <nandina/app/nan_window.hpp>
#include <nandina/widget/controls.hpp>

#include <utility>

using namespace nandina;

namespace {
    class MainPage : public app::Page<> {
    public:
        [[nodiscard]] auto build(app::PageContext& context) -> widget::View override;
    };

    class MainWindow : public app::NanWindow {
    public:
        MainWindow(app::NanApplication& app, const app::WindowConfig& config)
            : NanWindow(app, config) {}

    protected:
        void on_setup() override;
    };
} // namespace

auto main() -> int {
    app::NanApplication app;
    const app::WindowConfig config{
        .title = "05_layout_system",
        .width = 600,
        .height = 450,
    };

    MainWindow window{app, config};
    return app.run(window);
}

namespace {
    auto MainPage::build(app::PageContext& context) -> widget::View {
        const auto ui = context.ui();
        return ui.center().build();
    }

    void MainWindow::on_setup() {
        app::Routes routes{};
        routes.add<MainPage>();

        auto& router = this->use_routes(std::move(routes));
        const auto& _ = router.start<MainPage>();
    }
} // namespace
```

接下来我们在 `MainPage::build()` 中自内向外把四个区域拼出来。

---

## 3. 逐块构建计数器布局

### 3.1 顶部数值展示卡：`Card` + `Label` 与尺寸表达

数值展示区希望呈现为一个带边框/圆角的卡片，高度固定为 `65`，宽度填满可用内容区，里面的数字 `114` 在卡片内水平和垂直双居中：

```cpp
auto label = ui.make<widget::Label>("114")
    .font_size(28)
    .width(scene::fill)
    .height(scene::fill)
    .text_align(theme::TextAlign::center)
    .text_vertical_align(theme::TextVerticalAlign::center);

auto label_container = ui.make<widget::Card>()
    .child(label)
    .width(scene::fill)
    .height(65);
```

这里用到了 NandinaUI 中最常见的尺寸表达。所有继承自 `scene::NanControl` 的控件在宽、高两个轴上都支持以下四种规格（`scene::fill` / `percent` / `content` 在 `widget::authoring` 命名空间也有同名重导出）：

| 写法 | 含义 | 典型用途 |
| --- | --- | --- |
| `.width(240)` / `.height(65)` | 固定逻辑像素尺寸 | 固定高度卡片、定宽侧栏 |
| `.width(scene::content)`（默认） | 收缩包裹自身内容 | 普通按钮、标签、紧凑容器 |
| `.width(scene::fill)` | 占满父容器给该轴的 100% 约束上限 | 横跨整行的输入栏、展示卡片 |
| `.width(scene::percent(50))` | 占父容器该轴有限约束的指定百分比 | 响应式半宽面板（需父级提供有限约束） |

此外还可以通过 `.min_width(...)` / `.max_width(...)` / `.min_height(...)` / `.max_height(...)` 给自适应控件加上下限。

> 注意一个小细节：对 `Label` 而言，`.text_align(theme::TextAlign::center)` 与 `.text_vertical_align(theme::TextVerticalAlign::center)` 是**在分配给它的盒子内对齐文字**。如果 `Label` 保持默认的 `content` 收缩包裹尺寸（盒子刚好和字一样大），对齐就没有多余空间可移动，因此需要把 `Label` 的宽高设为 `scene::fill` 让它撑满 `Card` 的内部区域。

### 3.2 中部 2×2 按钮区：`Grid`

四个增减按钮排成两行两列，希望它们保持相同宽度，并且整体紧凑居中在屏幕中间：

```cpp
auto decrease_button_1 = ui.make<widget::Button>("-1");
auto increase_button_1 = ui.make<widget::Button>("+1");
auto decrease_button_5 = ui.make<widget::Button>("-5");
auto increase_button_5 = ui.make<widget::Button>("+5");

auto button_grid = ui.grid(2)
    .width(240)
    .gap(12)
    .children(decrease_button_1, increase_button_1, decrease_button_5, increase_button_5);
```

`ui.grid(2)` 创建一个默认 2 列的网格容器，子项按从左到右、逐行自动填入：
- `Grid` 会把自身宽度扣除列间距后**均分给每一列**，并把计算出的列宽作为紧约束传给每个格子里的子控件。
- 间距可以直接通过链式 DSL 配置：`.gap(12)` 同时设置列/行间距，需要分别控制时用 `.gap(12, 8)` 或 `.column_gap(12).row_gap(8)`；如果界面需要根据窗口宽度在运行时动态调整列数，也可以调用 `.columns(3)`，甚至直接传入响应式信号 `.columns(cols_signal)`（下一章会介绍信号）。
- 因此只要给 `button_grid` 指定一个合适的总宽（如 `.width(240)` 或 `.width(scene::percent(45))`），四个按钮会自动等宽平铺成规整的 2×2 网格，不必逐个去算每个按钮的宽度；同时把 `button_grid` 放进 `.cross_alignment(widget::LayoutAlignment::center)` 的 `Column` 中，它就会自然水平居中。

### 3.3 底部左右操作栏：`Row` + 空 `Expanded` 弹簧

底栏要把 `Ok` 推到最左、`Reset` 推到最右，哪怕窗口被用户拉宽或拉窄也始终贴紧左右边缘：

```cpp
auto bottom_bar = ui.row(
        ui.make<widget::Button>("Ok"),
        ui.expanded(),
        ui.make<widget::Button>("Reset")
    )
    .width(scene::fill)
    .cross_alignment(widget::LayoutAlignment::center);
```

这里巧妙地用了一个不带子控件的 `ui.expanded()` 充当“弹性弹簧”：
- `Row` 先测量 `Ok` 和 `Reset` 的固有宽度；
- 再把整行扣除两个按钮与间距后的**剩余水平空间**全部分配给中间的 `ui.expanded()`；
- 于是无论窗口变成 600px 还是 1200px，`Ok` 永远贴左、`Reset` 永远贴右。

#### 关键区分：`fill` vs `Expanded`

这是初学者最容易混用的两个概念：
- **`scene::fill`** 告诉控件“把自己撑到父容器允许的最大尺寸（100%）”。如果你在同一个 `Row` 里把两个按钮都写成 `.width(scene::fill)`，它们**不会** 50/50 平分宽度，而是各自申请 100% 导致溢出。
- **`ui.expanded(child)`**（或带权重的 `ui.expanded(2, child)`）是专门给 `Row` / `Column` / `Flex` 主轴用的弹性包装器：父容器先安排所有固定或内容尺寸的子项，再把**剩余空间**按 `flex_factor` 比例分摊给各个 `Expanded`。不传 `child` 时，`ui.expanded()` 就是一根纯空白弹簧。

### 3.4 用 `Column` 和 `Padding` 拼装整页

最后把上面三块加上两根纵向 `ui.expanded()` 弹簧放进纵向 `Column`，并在最外层套一层均匀内边距 `Padding`：

```cpp
auto main_container = ui.column(
        ui.expanded(),
        label_container,
        button_grid,
        ui.expanded(),
        bottom_bar
    )
    .width(scene::fill)
    .height(scene::fill)
    .cross_alignment(widget::LayoutAlignment::center)
    .gap(20);

return ui.padding(foundation::NanInsets::all(16), main_container).build();
```

这里有两个值得留意的布局细节：
1. **为什么最外层用 `ui.padding(...)` 而不是 `ui.center(...)`？** `NanWindow` 会把当前窗口的精确尺寸作为紧约束交给根节点。根节点是 `Padding` 时，扣除四周 `16px` 边距后仍把剩余精确宽高传给 `main_container`，所以内部的 `label_container`（`width(fill)`）和 `bottom_bar`（`width(fill)`）都会自动和窗口边缘保持一致的 `16px` 留白，完全不需要手写 `percent(95)` 去凑边距；同时两根纵向 `ui.expanded()` 也能拿到真正的剩余高度，把 `bottom_bar` 稳稳推到窗口底部。
2. **为什么给 `main_container` 显式写了 `.width(scene::fill).height(scene::fill)`？** 显式声明占满父容器，能明确表达“整列填满窗口工作区、由内部 `Expanded` 分摊纵向剩余空间”的意图；如果把它放进一个收缩包裹的容器里，剩余空间就是 `0`，`Expanded` 自然无法展开。

---

## 4. 完整代码

把上面的片段组合起来，就得到了本章完整的可运行示例（可以拖动窗口边缘缩放，观察卡片、2×2 按钮组与底栏的自适应表现）：

```cpp
#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_page.hpp>
#include <nandina/app/nan_window.hpp>
#include <nandina/widget/controls.hpp>

#include <utility>

using namespace nandina;

namespace {
    class MainPage : public app::Page<> {
    public:
        [[nodiscard]] auto build(app::PageContext& context) -> widget::View override;
    };

    class MainWindow : public app::NanWindow {
    public:
        MainWindow(app::NanApplication& app, const app::WindowConfig& config)
            : NanWindow(app, config) {}

    protected:
        void on_setup() override;
    };
} // namespace

auto main() -> int {
    app::NanApplication app;
    const app::WindowConfig config{
        .title = "05_layout_system",
        .width = 600,
        .height = 450,
    };

    MainWindow window{app, config};
    return app.run(window);
}

namespace {
    auto MainPage::build(app::PageContext& context) -> widget::View {
        const auto ui = context.ui();

        auto label = ui.make<widget::Label>("114")
            .font_size(28)
            .width(scene::fill)
            .height(scene::fill)
            .text_align(theme::TextAlign::center)
            .text_vertical_align(theme::TextVerticalAlign::center);

        auto label_container = ui.make<widget::Card>()
            .child(label)
            .width(scene::fill)
            .height(65);

        auto decrease_button_1 = ui.make<widget::Button>("-1");
        auto increase_button_1 = ui.make<widget::Button>("+1");
        auto decrease_button_5 = ui.make<widget::Button>("-5");
        auto increase_button_5 = ui.make<widget::Button>("+5");

        auto button_grid = ui.grid(2)
            .width(240)
            .gap(12)
            .children(decrease_button_1, increase_button_1, decrease_button_5, increase_button_5);

        auto bottom_bar = ui.row(
                ui.make<widget::Button>("Ok"),
                ui.expanded(),
                ui.make<widget::Button>("Reset")
            )
            .width(scene::fill)
            .cross_alignment(widget::LayoutAlignment::center);

        auto main_container = ui.column(
                ui.expanded(),
                label_container,
                button_grid,
                ui.expanded(),
                bottom_bar
            )
            .width(scene::fill)
            .height(scene::fill)
            .cross_alignment(widget::LayoutAlignment::center)
            .gap(20);

        return ui.padding(foundation::NanInsets::all(16), main_container).build();
    }

    void MainWindow::on_setup() {
        app::Routes routes{};
        routes.add<MainPage>();

        auto& router = this->use_routes(std::move(routes));
        const auto& _ = router.start<MainPage>();
    }
} // namespace
```

编译运行后，你将看到如下界面：

![完整示例代码运行效果](images/5_layout_system_2.png)

---

## 5. 深入一步：布局到底从根算还是从子算？

跑通上面的示例后，很多人心里会冒出一个非常根本的问题：

> **界面在布局和绘制时，到底是先定最外层根组件的尺寸再一层层往下画，还是从最里面的子组件算出大小再一路推回根节点？**

答案是：**都不是单向的，而是一趟“先向下传约束 → 再向上报尺寸 → 再向下发位置 → 最后从根到叶绘制”的双向协作**（这也是 Flutter、Slint 等现代声明式 UI 框架的通用模型）：

```text
1. 测量（自顶向下）  窗口 600×450 ──约束(min/max)──▶ Padding ──▶ Column ──▶ Grid ──▶ Button
2. 测量（自底向上）  Button 算出期望大小 ──尺寸(w,h)──▶ Grid ──▶ Column ──▶ Padding ──▶ 窗口
3. 安排（自顶向下）  父容器根据对齐 / Expanded 剩余空间，把最终 (x, y, w, h) 写入每个子节点
4. 绘制（自顶向下）  根先画背景 ──▶ 子节点依次绘制在上层 ──▶ 最后由 on_draw_overlay 绘制滚动条等顶层覆盖
```

理解了这条链路，就能一眼看懂**默认尺寸（`content`）、显式尺寸（固定值）与相对尺寸（`fill` / `percent`）**三者之间的真实关系：

1. **默认不写尺寸（`scene::content`）**：控件走“最小贴合内容”策略——叶子控件由文字和内边距决定大小，容器则由内部子项撑开。
2. **显式固定尺寸（如 `.width(300)`）**：并不是“无视父级的绝对命令”，而是“在父级允许的 `[min, max]` 约束区间内的强烈请求”。一旦超出父级给出的上限，会被父级安全夹取（clamp），不会莫名其妙撑破窗口。
3. **相对尺寸（`scene::fill` / `scene::percent(p)`）**：以父级下传的有限上限作为基准按比例计算（`fill` = 100%）。如果同时设置了 `.max_width(...)` 或 `.max_height(...)`，子控件自身的上限也会生效，常用于限制正文阅读列在大屏上不要无限拉宽。

### 一个小实验：删掉 `button_grid` 的固定宽，只给 `-1` 设 `.width(300)`

把第 4 节完整代码中的 `button_grid` 改成下面这样（**去掉 `button_grid` 自己的 `.width(240)`，只给第一个按钮 `-1` 加上 `.width(300)`**）：

```cpp
auto decrease_button_1 = ui.make<widget::Button>("-1").width(300);
auto increase_button_1 = ui.make<widget::Button>("+1");
auto decrease_button_5 = ui.make<widget::Button>("-5");
auto increase_button_5 = ui.make<widget::Button>("+5");

auto button_grid = ui.grid(2)
    .gap(12)
    .children(decrease_button_1, increase_button_1, decrease_button_5, increase_button_5);
```

运行结果如下：

![未固定 Grid 宽度、仅给单个子按钮设宽 300 时的轨道同步效果](images/5_layout_system_3.png)

如果刚才那个双向过程看懂了，这张图里的两个现象就完全顺理成章：

- **如果 `button_grid` 和 4 个按钮都不写宽度**：`Column`（`cross_alignment::center`）传给 `button_grid` 的是宽松宽度约束 `0..568`，每个按钮都按默认 `content` 汇报最小文字宽度，`button_grid` 就紧凑缩成贴合文字的小方块。
- **给 `-1` 单独加上 `.width(300)` 后，为什么它没变成 300px，且另外三个按钮也跟着变宽了？**
  1. 窗口宽 `600`，`Padding` 左右各扣 `16`，留给 `button_grid` 的最大宽度是 `568`；扣除 `12` 的列间距并分成 2 列，**每列允许的最大宽度上限是 `(568 - 12) / 2 = 278px`**；
  2. `-1` 请求 `300px`，被单列上限 `278px` 夹取，于是汇报 `278px`；
  3. `Grid` 自身未定宽，它要为所有列选出统一的轨道宽度，于是取全部子项里的最大值 `widest = 278px`，算出自身总宽 `12 + 278 × 2 = 568px`；
  4. 最后在安排阶段，`Grid` 把这个统一列宽 `278px` 作为紧约束下发给所有格子，于是 `+1`、`-5`、`+5` 也自动适配拉齐到了同样的宽度。

这就是“父定边界、子报需求、父统筹落位”的完整体现：写布局时，想控制一整块的体量就给容器设尺寸（如 `.width(240)` 或 `.width(scene::percent(45))`），想让容器随内容自然撑开就保持默认 `content`。

---

## 6. 常用布局容器速查与 `AnchorCanvas` 简介

### 6.1 布局容器怎么选

实际写页面时，不用记住所有细节，按场景对号入座即可：

| 容器 | 工厂简写 | 职责与适用场景 |
| --- | --- | --- |
| `Row` / `Column` | `ui.row(...)` / `ui.column(...)` | 水平或垂直线性排列（最常用），底层都是指定主轴的 `Flex` |
| `Flex` / `FlexItem` | `ui.flex(axis, ...)` / `ui.flex_item(...)` | 需要动态切换主轴方向，或精细控制 `grow` / `shrink` 弹性策略 |
| `Expanded` | `ui.expanded(...)` | `FlexItem` 的常用简写：在 `Row`/`Column` 主轴上分摊剩余空间，或做空白弹簧 |
| `Wrap` | `ui.wrap(...)` | 标签云、工具芯片组等放不下时自动折行的流式排列 |
| `Grid` | `ui.grid(cols, ...)` | 固定列数、等宽列轨道的规整网格（如数字键盘、卡片墙） |
| `Padding` / `Center` | `ui.padding(insets, child)` / `ui.center(child)` | 单子包装：增加四周内边距，或在可用空间内居中 |
| `Stack` | `ui.stack(...)` | 多子叠放（后加入的绘制在上层），如图片叠加角标 |
| `ScrollView` | `ui.scroll_view(child)` | 内容超出视口时提供滚轮与覆盖式滚动条（长列表/大数据请用 `ListView`/`DataTable`） |
| `AnchorCanvas` | `ui.anchor_canvas(...)` | 相对父画布边缘或兄弟控件的几何锚定定位（不依赖线性顺序） |

### 6.2 认识 `AnchorCanvas`（锚定画布）

常规界面 90% 用 `Row` / `Column` / `Grid` 就足够清晰；当你确实需要“把角标钉在面板右上角”或“让侧栏贴在某个兄弟控件右侧”这类**与树顺序无关的几何关系**时，可以使用 `ui.anchor_canvas()` 搭配 `ui.ref<T>()`、`.ref(...)` 与 `.anchor_to(...)`：

```cpp
auto card_ref = ui.ref<widget::Card>();
auto card = ui.make<widget::Card>().ref(card_ref).width(240).height(140);
card.anchor_to(scene::AnchorSpec{
    .horizontal_center = card.parent.anchor.horizontal_center,
    .vertical_center = card.parent.anchor.vertical_center,
});

auto badge = ui.make<widget::Badge>("NEW").anchor_to(scene::AnchorSpec{
    .right = card_ref.anchor.right - 8.0F,
    .top = card_ref.anchor.top + 8.0F,
});

auto canvas = ui.anchor_canvas(card, badge)
    .width(scene::fill)
    .height(scene::fill);
```

关于锚定约束、环检测与 `AnchorCanvas` 嵌入排列容器的详细规则，见 [布局容器手册](../components/layout_containers.md)。

---

## 7. 职责边界与常见坑

### 布局系统的核心规则

- **约束向下传递**：父容器把 `NanLayoutConstraints`（最小/最大宽高）传给子控件；
- **尺寸向上返回**：子控件在约束内计算自己的期望尺寸并返回给父容器；
- **位置由父级决定**：子控件不决定自己画在屏幕哪一点，位置统一由父容器在安排阶段写入。

### 新手最容易踩的 3 个布局坑

1. **在 `Row` / `Column` 里用 `fill` 代替 `Expanded` 去分摊空间**：两个相邻子项都写 `.width(scene::fill)` 会各自按 100% 宽度测量；要让多个子项平分剩余空间，请用 `ui.expanded(child)`。
2. **把 `Expanded` 或 `fill` 放进无界轴**：在 `ScrollView` 的滚动主轴方向上，可用空间是无限的（`infinity`），此时 `fill` / `percent` / `Expanded` 没有有限基准可算，应给滚动内容明确固有高度或固定尺寸。
3. **分清多子容器与单子容器**：`Row` / `Column` / `Flex` / `Wrap` / `Grid` / `Stack` / `AnchorCanvas` 接受多个子项（`.children(...)` 或构造期多参简写）；`Padding` / `Center` / `Expanded` / `Card` / `Surface` / `ScrollView` 只接受单个子项（`.child(...)` 或构造期单参简写）。

---

## 最后

现在计数器界面的骨架已经完整搭好，缩放窗口时各区块也能保持整洁的比例关系。不过现在点击 `+1`、`-1`、`Ok`、`Reset` 还不会有任何变化——因为按钮和显示的数值还没有连上状态。

在 [下一章：用信号驱动界面更新](6_signal_system.md) 中，我们会直接复用本章的界面代码，引入 `Signal`、`Computed` 与响应式属性绑定，让这个计数器真正活起来。

## 本章涉及的核心 API

- 线性与网格容器：`ui.row(...)`、`ui.column(...)`、`ui.flex(...)`、`ui.wrap(...)`、`ui.grid(columns)`。
- 包装与弹性容器：`ui.padding(insets, child)`、`ui.center(child)`、`ui.expanded(...)`、`ui.flex_item(...)`、`ui.stack(...)`、`ui.scroll_view(...)`。
- 尺寸与对齐：`scene::content`、`scene::fill`、`scene::percent(...)`、`min_width`/`max_width`、`gap(...)`、`column_gap(...)`/`row_gap(...)`、`columns(...)`、`main_alignment(...)`/`cross_alignment(widget::LayoutAlignment)`、`foundation::NanInsets`。
- 锚定画布：`ui.anchor_canvas(...)`、`ui.ref<T>()`、`NodeBuilder::ref(...)`、`NodeBuilder::anchor_to(...)` 与 `scene::AnchorSpec`。
