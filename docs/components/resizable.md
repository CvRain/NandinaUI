# Resizable

`Resizable` 是**交互式双栏分割容器**，沿水平（左/右）或垂直（上/下）主轴将可用空间按比例分配给 `first` 与 `second` 两个子栏，中间嵌入可拖拽、可双击重置且支持键盘与无障碍调节的分隔条句柄（Handle）。三栏及以上工作台布局（如「左目录树 - 中编辑器 - 右属性面板」）通过嵌套多个 `Resizable` 组合实现。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/resizable_dark.png">
  <img alt="Resizable 组件外观预览" src="images/resizable_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/resizable.hpp>`（也可经 `<nandina/widget/controls.hpp>` 引入） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` → `scene::NanNode2D` → `scene::NanNode` |
| 声明式入口 | `ui.resizable(...)` / `authoring::resizable(...)` / `ui.make<widget::Resizable>(...)` |
| 直接工厂 | `widget::Resizable::create(axis = LayoutAxis::horizontal, theme = theme::default_theme())` |
| 语义角色 | 容器根 `semantics::Role::generic`；内部分隔条句柄 `semantics::Role::slider` |
| 主题配方 | 无独立配方；分隔条直接消费当前主题语义色并随主题自动重绘 |

---

## 何时使用

| 场景 | 建议 |
| --- | --- |
| 允许用户通过鼠标拖拽、双击或键盘方向键实时调整两栏/多栏工作台比例 | **本组件**（`Resizable`） |
| 固定权重或随内容自动伸缩、无需用户手工拖拽调宽的线性布局 | 改用 [`Row` / `Column` + `Expanded`](layout_containers.md#expanded) |
| 仅绘制一条静态视觉分隔线 | 改用 [`Divider`](divider.md) |
| 需要临时滑出的边缘模态抽屉而非常驻分栏 | 改用 [`Sheet`](sheet.md) |

---

## 快速开始

### 声明式写法（推荐）

使用 `ui.resizable(first, second)` 或 `ui.resizable(axis, first, second)` 直接传入两栏，并链式配置初始比例、默认重置比例与最小栏宽：

```cpp
#include <nandina/widget/controls.hpp>
#include <nandina/widget/resizable.hpp>

auto split = ui.resizable(left_sidebar, main_editor)
                 .width(widget::authoring::fill)
                 .height(widget::authoring::fill)
                 .ratio(0.25F)
                 .default_ratio(0.25F)
                 .min_panes_extent(180.0F, 360.0F)
                 .on_ratio_changed([](float effective) {
                     // 仅由用户拖拽、双击重置或键盘/语义调节触发
                 })
                 .build();
```

### 双向绑定 `Signal<float>`

`ui.make<widget::Resizable>(ratio_signal, axis)` 内置双向绑定：信号变更会静默驱动 `set_ratio(...)`，用户拖拽或键盘调幅产生 `ratio_changed()` 时自动回写信号：

```cpp
auto& split_ratio = ui.signal<float>(0.30F);

auto split = ui.make<widget::Resizable>(split_ratio, widget::LayoutAxis::horizontal)
                 .first_child(left_pane)
                 .second_child(right_pane)
                 .min_panes_extent(160.0F, 320.0F)
                 .width(widget::authoring::fill)
                 .height(widget::authoring::fill)
                 .build();
```

### 直接构造写法

```cpp
auto split = widget::Resizable::create(widget::LayoutAxis::vertical);
split->set_first_child(top_pane);
split->set_second_child(bottom_pane);
split->set_ratio(0.6F).set_min_panes_extent(120.0F, 120.0F);
```

---

## 常见用法

### 嵌套三栏工作台（左树 + 右侧上下双栏）

`Resizable` 本身只管理两栏，通过将第二个（或第一个）槽位设为另一个 `Resizable` 即可表达任意多栏工作台：

```cpp
auto workbench =
    ui.resizable(
          left_tree_panel,
          ui.resizable(widget::LayoutAxis::vertical, top_canvas, bottom_console)
              .ratio(0.70F)
              .default_ratio(0.70F)
              .min_panes_extent(180.0F, 120.0F)
    )
        .width(widget::authoring::fill)
        .height(widget::authoring::fill)
        .ratio(0.22F)
        .default_ratio(0.22F)
        .min_panes_extent(200.0F, 480.0F)
        .configure([](widget::Resizable& r) {
            r.set_label("侧栏与工作区分割线");
        })
        .build();
```

### 自定义分隔条厚度、键盘步长与禁用双击重置

```cpp
auto editor_split = ui.resizable(code_view, preview_view)
                        .handle_thickness(10.0F)
                        .keyboard_step(0.02F)
                        .reset_on_double_click(false)
                        .default_ratio(0.5F);
```

### 禁用态与程序化复位

需要锁定布局防止误拖时启用 `.disabled(true)`；需要提供「重置布局」按钮时调用 `reset_ratio()`（静默恢复到 `default_ratio()`）：

```cpp
auto reset_btn = ui.make<widget::Button>("重置分栏")
                     .on_click([weak_split = std::weak_ptr<widget::Resizable>(split)] {
                         if (auto s = weak_split.lock()) {
                             s->reset_ratio();
                         }
                     });
```

---

## 尺寸分配与布局规则

- **可用主轴空间**：`handle_main = min(handle_thickness(), total_main)`，`available = max(0.0F, total_main - handle_main)`。
- **比例与最小尺寸钳制**：
  - 正常情形（`min_first_extent() + min_second_extent() <= available`）：第一栏目标尺寸为 `clamp(available * ratio(), min_first_extent(), available - min_second_extent())`，第二栏得 `available - first_main`；`effective_ratio()` 返回 `first_main / available`。
  - **窄容器回退**（`available < min_first_extent() + min_second_extent()`）：按两侧最小尺寸权重 `fallback = min_first / (min_first + min_second)` 分配，确保 `first + handle + second == total_main`，永不产生负尺寸或越界，同时 `min_ratio == max_ratio == fallback`。
- **双轴紧约束短路优化**：当父容器赋予双轴紧约束时，`on_measure()` 直接返回该紧尺寸并跳过测量期递归，避免嵌套多层 `Resizable` 拖拽时发生指数级重复测量。
- **输入阶段延迟重排**：在窗口 `FramePhase::input` 期间调用 `set_ratio()` 仅执行 $O(1)$ 几何缓存更新并标脏，由本帧末尾的 `layout_root()` 统一排版一次；脱离窗口或空闲态调用则立即执行 `layout_panes()`。
- **默认裁剪**：`Resizable` 构造时默认开启 `set_overflow(scene::ControlOverflow::clip)`，防止子栏内容溢出到分隔条或相邻栏位。
- **无界主轴测量**：若主轴无界，自然主轴长度为 `max(min_first_extent(), first_main) + handle_thickness() + max(min_second_extent(), second_main)`。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| `ui.resizable(...)` | `ui.resizable(LayoutAxis axis = horizontal)` | 空容器工厂简写（自动注入 `ui.theme()`；`authoring::resizable(axis, theme)` 同理） |
| `ui.resizable(first, second)` | `ui.resizable(First&& first, Second&& second)` | 水平双栏工厂简写 |
| `ui.resizable(axis, first, second)` | `ui.resizable(LayoutAxis axis, First&& first, Second&& second)` | 指定方向并同时填充两栏 |
| `ui.make<Resizable>(axis)` | `ui.make<widget::Resizable>(LayoutAxis axis = horizontal)` | `ComponentTraits` 基础入口 |
| `ui.make<Resizable>(axis, first, second)` | `ui.make<widget::Resizable>(LayoutAxis axis, shared_ptr<NanControl> first, shared_ptr<NanControl> second = nullptr)` | `ComponentTraits` 带子栏重载 |
| `ui.make<Resizable>(ratio_signal, axis)` | `ui.make<widget::Resizable>(reactive::Signal<float>& ratio, LayoutAxis axis = horizontal)` | `ComponentTraits` 双向信号绑定重载 |
| 静态工厂 | `Resizable::create(LayoutAxis axis = horizontal, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Resizable>` |
| 构造函数 | `explicit Resizable(LayoutAxis axis = horizontal, theme::NanTheme theme = theme::default_theme())` | 非法 `axis` 抛 `std::invalid_argument` |

### 构建器链式方法（`NodeBuilder<Resizable>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）与 `.configure(...)` 均适用。
> 注意：`set_label(...)`、`reset_ratio()`、`clear_children()`、`set_theme(...)` 无独立链式简写，请通过 `.configure([](widget::Resizable& r) { ... })` 调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.axis(value)` | `widget::LayoutAxis` | 调用 `set_axis(value)` |
| `.first_child(child)` | `std::shared_ptr<scene::NanControl>` 或 `NodeBuilder<T>` | 调用 `set_first_child(...)` |
| `.second_child(child)` | `std::shared_ptr<scene::NanControl>` 或 `NodeBuilder<T>` | 调用 `set_second_child(...)` |
| `.children(first, second)` | 至多两个子控件或构建器 | 依次调用 `add(...)` 填充第一栏、第二栏（超过两项抛 `std::logic_error`） |
| `.ratio(value)` | `float` | 调用 `set_ratio(value)`（夹紧到 `[0, 1]`） |
| `.default_ratio(value)` | `float` | 调用 `set_default_ratio(value)` |
| `.min_first_extent(extent)` | `float` | 调用 `set_min_first_extent(extent)` |
| `.min_second_extent(extent)` | `float` | 调用 `set_min_second_extent(extent)` |
| `.min_panes_extent(first, second)` | `float, float` | 调用 `set_min_panes_extent(first, second)` |
| `.handle_thickness(thickness)` | `float` | 调用 `set_handle_thickness(thickness)` |
| `.keyboard_step(step)` | `float` | 调用 `set_keyboard_step(step)` |
| `.reset_on_double_click(enabled)` | `bool` | 调用 `set_reset_on_double_click(enabled)` |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.on_ratio_changed(handler)` | `std::function<void(float)>` | 安装作用域守卫的用户调幅回调（`set_on_ratio_changed`） |

### 实例方法参考

#### 方向与子栏槽位

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_axis(LayoutAxis axis)` / `axis() const noexcept` | `Resizable&` / `LayoutAxis` | 设置或查询分割方向（默认 `horizontal`）；非法枚举抛 `std::invalid_argument` |
| `set_first_child(std::shared_ptr<scene::NanControl>)` / `first_child() const noexcept` | `Resizable&` / `scene::NanControl*` | 设置或查询第一栏（左/上）；拒绝空指针、自身、分隔条句柄、祖先环、跨槽复用或已挂载节点（抛 `std::invalid_argument`）以及非 `AnchorCanvas` 锚点（抛 `std::logic_error`）；替换前自动释放旧子栏的焦点与指针捕获 |
| `set_second_child(std::shared_ptr<scene::NanControl>)` / `second_child() const noexcept` | `Resizable&` / `scene::NanControl*` | 设置或查询第二栏（右/下），校验与释放规则同 `set_first_child` |
| `add(std::shared_ptr<scene::NanControl>)` | `Resizable&` | 顺序填充第一栏、第二栏；两槽均满时再调用抛 `std::logic_error` |
| `clear_children()` | `Resizable&` | 移除并销毁两栏子控件（保留内部分隔条句柄）并释放其输入状态 |

#### 比例与尺寸约束

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_ratio(float ratio)` / `ratio() const noexcept` | `Resizable&` / `float` | 程序化静默设置目标比例（默认 `0.5F`），夹紧到 `[0.0F, 1.0F]`；非有限值抛 `std::invalid_argument` |
| `effective_ratio() const noexcept` | `float` | 返回经最小栏宽钳制后在当前容器尺寸下的实际生效比例 |
| `set_default_ratio(float ratio)` / `default_ratio() const noexcept` | `Resizable&` / `float` | 设置或查询双击/复位目标默认比例（默认 `0.5F`），夹紧到 `[0.0F, 1.0F]`；非有限值抛 `std::invalid_argument` |
| `reset_ratio()` | `Resizable&` | 程序化静默恢复为 `default_ratio()`（不触发 `ratio_changed`） |
| `set_reset_on_double_click(bool)` / `reset_on_double_click() const noexcept` | `Resizable&` / `bool` | 启用或禁用双击分隔条重置比例（默认 `true`） |
| `set_min_first_extent(float)` / `min_first_extent() const noexcept` | `Resizable&` / `float` | 第一栏最小主轴尺寸（默认 `48.0F` DIP）；非有限或 `< 0` 抛 `std::invalid_argument` |
| `set_min_second_extent(float)` / `min_second_extent() const noexcept` | `Resizable&` / `float` | 第二栏最小主轴尺寸（默认 `48.0F` DIP）；非有限或 `< 0` 抛 `std::invalid_argument` |
| `set_min_panes_extent(float first, float second)` | `Resizable&` | 原子校验并同时设置两栏最小主轴尺寸 |
| `set_handle_thickness(float thickness)` / `handle_thickness() const noexcept` | `Resizable&` / `float` | 分隔条命中槽宽（默认 `8.0F` DIP）；非有限或 `< 1.0F` 抛 `std::invalid_argument` |
| `set_keyboard_step(float step)` / `keyboard_step() const noexcept` | `Resizable&` / `float` | 键盘方向键与语义 `increment`/`decrement` 单步比例增量（默认 `0.05F`）；不在 `(0.0F, 1.0F]` 或非有限抛 `std::invalid_argument` |

#### 交互状态、事件与几何查询

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_disabled(bool)` / `disabled() const noexcept` | `Resizable&` / `bool` | 禁用时清除悬停/拖拽/焦点、释放指针捕获并忽略所有拖拽、键盘与语义调幅 |
| `set_label(std::string)` / `label() const noexcept` | `Resizable&` / `std::string_view` | 设置或查询语义标签（默认 `"Resizable divider"`），同步应用于根与分隔条句柄 |
| `set_on_ratio_changed(std::function<void(float)>)` | `Resizable&` | 用户交互导致 `effective_ratio()` 发生实质变化时触发；执行期间自保活并拷贝回调，允许回调释放外部最后一个 `shared_ptr<Resizable>` |
| `ratio_changed() const noexcept` | `const reactive::Event<float>&` | 同触发时机的多播响应式事件 |
| `first_pane_rect() const noexcept` / `handle_rect() const noexcept` / `second_pane_rect() const noexcept` | `foundation::NanRect` | 查询最近一次布局计算的两栏与分隔条局部矩形 |
| `handle()` / `handle() const` | `scene::NanControl&` / `const scene::NanControl&` | 访问内部分隔条控件 |
| `focus_handle()` | `bool` | 在非禁用、已入树且可见时将场景树焦点移至分隔条并返回是否成功 |
| `is_dragging()` / `is_handle_hovered()` / `is_handle_focused()` | `bool` | 查询分隔条当前拖拽、悬停与焦点状态 |
| `set_theme(theme::NanTheme)` / `theme_ref() const noexcept` | `void` / `const theme::NanTheme&` | 静态冻结实例主题快照或读取当前主题视图 |
| `relayout()` | `void` | 以 `ProvisionalRelayoutScope` 按 `loose()` 约束触发临时测量与排列 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| 鼠标左键按住分隔条拖拽 | 请求指针捕获并记录按下点与分隔条起点的偏移 `drag_grab_offset_`（点击瞬间不跳变）；移动超过 `3.0F` px 取消双击计时，按 `clamp((pointer_main - grab_offset) / available, min_ratio, max_ratio)` 实时更新比例 |
| 鼠标左键双击分隔条 | 在 `reset_on_double_click() == true` 且两次点击间隔 `<= 0.30` 秒、屏幕距离 `<= 5.0F` px 时，触发用户重置至 `default_ratio()`（若有效比例改变则发出 `ratio_changed`） |
| 鼠标左键释放 / 失焦 | 结束拖拽并释放指针捕获 |
| `Tab` / `Shift+Tab` | 内部子节点顺序恒为 `first_child → handle → second_child`；`Resizable::on_input_capture` 调用场景树 `focus_next()` / `focus_previous()`，焦点按「第一栏控件 → 分隔条 → 第二栏控件」顺序流转，并在两端自然走出容器，不形成焦点陷阱 |
| `Left` / `Right`（水平）或 `Up` / `Down`（垂直） | 分隔条聚焦时按下或长按（支持 repeat）以 `keyboard_step()` 递减/递增有效比例 |
| `Home` / `End` | 分隔条聚焦时立即跳至当前容器允许的 `min_ratio` / `max_ratio` |
| 禁用态（`disabled == true`） | 分隔条 `is_focusable()` 返回 `false`，忽略指针拖拽、双击、方向键与无障碍语义动作 |

---

## 无障碍语义

| 节点 | `role` | `label` / `value` / `hint` | `state` 与 `actions` |
| --- | --- | --- | --- |
| `Resizable` 容器根 | `semantics::Role::generic` | `label = label()` | 默认无交互状态 |
| 内部分隔条 `Handle` | `semantics::Role::slider` | `label = label()`；`value = effective_ratio()` 格式化字符串；`hint = "<min_ratio> to <max_ratio>"` | `focusable = !disabled()`、`focused`、`disabled`；非禁用时声明 `focus \| set_value \| increment \| decrement` |

`Handle::on_semantics_action()` 完整实现上述动作：`increment` / `decrement` 按 `keyboard_step()` 调整，`set_value` 通过严格 `std::from_chars` 解析有限浮点数后按用户路径更新（并同样触发 `ratio_changed`）。

---

## 主题与视觉表现

`Resizable` 不定义独立 `Recipe` 结构体，分隔条由 4 层构成并自动响应亮暗模式与主题切换：

1. **轨道高亮层**：非禁用悬停时叠加 `surface_variant`（60% alpha），拖拽中叠加 `accent`（85% alpha）。
2. **中央 1 DIP 分隔线**：常态 `border`，悬停或聚焦 `ring`，拖拽中 `primary`。
3. **中央握把胶囊（Grip Pill）**：逻辑尺寸约 `4 × 24` DIP（按轴旋转且不超过槽宽与槽长 60%），常态 `surface_variant_foreground`，聚焦或拖拽中切换为 `primary`。
4. **焦点环**：分隔条键盘聚焦且满足框架焦点提示策略时，由 `FocusRingPainter` 以 `palette.ring`（线宽 `2.0F`、圆角 `2.0F`）绘制。

禁用状态下整条分隔条以 `0.5F` 透明度降权显示。

---

## 最佳实践与常见陷阱

- **务必给 `Resizable` 赋予确定的主轴与交叉轴边界**：在页面主区域内通常使用 `.width(widget::authoring::fill).height(widget::authoring::fill)` 或放入 `ui.expanded(...)`；若放入无界父容器，分栏只能回退到各栏最小/自然尺寸，无法发挥比例分割优势。
- **区分「程序化设置」与「用户调幅」**：`set_ratio()` 与 `reset_ratio()` 是静默写入，不会触发 `on_ratio_changed` / `ratio_changed()`，避免与双向状态绑定构成死循环；只有用户拖拽、双击重置、键盘按键或语义动作导致有效比例改变时才会发出事件。
- **不要把一个 `Resizable` 当三栏容器塞三个子节点**：`add()` 在两个槽位都满后会抛出 `std::logic_error`；三栏或十字四格布局请嵌套组合多个 `Resizable`。
- **为每条分割线设置有意义的 `label`**：当页面存在多个嵌套 `Resizable` 时，使用 `.configure([](widget::Resizable& r) { r.set_label("..."); })` 区分各分隔条的无障碍名称，方便屏幕阅读器与键盘用户辨识。

---

## 相关组件

- [`布局容器参考`](layout_containers.md) —— `Row`、`Column`、`Expanded`、`ScrollView` 等静态布局容器
- [`Divider`](divider.md) —— 不可拖拽的静态分隔线
- [`AspectRatio`](aspect_ratio.md) —— 在可调分栏内部锁定画布/媒体宽高比
- [`DataTable`](data_table.md) / [`TreeView`](tree_view.md) —— 常见于 `Resizable` 工作台左右栏的数据视图组件

---

## 已知边界

- 单个 `Resizable` 仅支持两个子栏槽位（`first` / `second`），多栏需通过嵌套实现，不支持跨多层分栏的联动同步拖拽。
- 暂不支持单栏一键折叠（collapsible pane to 0）快捷按钮；如需零宽度折叠可将对应侧 `min_*_extent` 设为 `0.0F` 并配合外部按钮调用 `set_ratio(0.0F)`。
- `NodeBuilder<Resizable>` 未提供 `.label(...)` 独立简写，修改语义标签需经 `.configure(...)` 调用 `set_label(...)`。
