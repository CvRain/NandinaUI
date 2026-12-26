# PointerArea 与 GestureArea

NandinaUI 将**控件语义**、**原始指针输入**和**复合手势识别**清晰分为三个层次：内置语义控件只公开自身应有的意图事件（如 `Button::on_click`），当任意控件或画布需要附加底层指针观察或双击、长按、拖拽手势时，通过组合 `PointerArea` 或 `GestureArea` 透明包装单个子控件获得能力。

| 属性 | `PointerArea` | `GestureArea` |
| --- | --- | --- |
| 头文件 | `#include <nandina/widget/pointer_area.hpp>` | `#include <nandina/widget/gesture_area.hpp>` |
| 命名空间 | `nandina::widget` | `nandina::widget` |
| API 级别 | `public` | `public` |
| 继承链 | `scene::NanControl` | `widget::PointerArea` → `scene::NanControl` |
| 声明式入口 | `ui.make<widget::PointerArea>()` | `ui.make<widget::GestureArea>()` |
| 直接工厂 | `widget::PointerArea::create()` | `widget::GestureArea::create()` |
| 语义角色 | 透明（默认 `Role::none`，由子控件承载语义） | 透明（默认 `Role::none`，由子控件承载语义） |
| 主题配方 | 无独立配方（纯交互包装器，不绘制外观） | 无独立配方（纯交互包装器，不绘制外观） |

---

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/pointer_and_gesture_areas_dark.png">
  <img alt="PointerArea & GestureArea 组件外观预览" src="images/pointer_and_gesture_areas_light.png" width="780">
</picture>

## 何时使用

只有在业务确实需要**设备级坐标/按键细节**或**时间与位移驱动的复合手势**时才使用这两个包装器；对于标准 UI 语义操作，应优先使用对应的语义控件以保留键盘可达性与无障碍支持：

| 场景 | 建议 |
| --- | --- |
| 观察任意控件上的原始指针按下、移动、释放、移入、移出坐标与按键 | **本组件**（`PointerArea`） |
| 为图片、画布、标签或卡片附加单击、双击、长按或拖拽手势 | **本组件**（`GestureArea`） |
| 点击按钮执行保存、提交、打开弹窗等语义动作 | 改用 [`Button`](button.md)（保留键盘、焦点、取消规则与无障碍语义） |
| 右键或菜单键在指针处打开上下文操作菜单 | 改用 [`ContextMenu`](context_menu.md) |
| 需要带主题背景/边框/圆角的视觉容器 | 使用 [`Surface`](surface.md) 或 [`Card`](card.md)，再按需外包 `PointerArea` / `GestureArea` |
| 需要带可拖拽分隔条的双栏可调布局 | 改用 [`Resizable`](resizable.md) |

---

## 快速开始

### 声明式写法（推荐）

通过 `BuildContext`（`ui`）构造会自动为所有 `.on_*` 回调安装构建作用域生命周期守卫：

```cpp
#include <nandina/widget/gesture_area.hpp>
#include <nandina/widget/pointer_area.hpp>

// 观察原始指针轨迹
auto tracker = ui.make<widget::PointerArea>()
                   .on_pointer_down([](const scene::MouseButtonEvent& event) {
                       const auto pos = event.screen_pos();
                       // 记录落点坐标
                   })
                   .on_pointer_move([](const scene::MouseMoveEvent& event) {
                       const auto delta = event.delta();
                       // 处理指针移动增量
                   })
                   .on_pointer_up([](const scene::MouseButtonEvent&) {
                       // 处理释放
                   })
                   .child(ui.make<widget::Image>("res://preview.png"))
                   .build();

// 识别双击、长按与拖拽手势
auto interactive = ui.make<widget::GestureArea>()
                       .on_double_click([](const scene::MouseButtonEvent&) {
                           // 双击重命名或放大
                       })
                       .on_long_press([](const scene::MouseButtonEvent&) {
                           // 长按触发预览
                       })
                       .on_drag_move([](const scene::MouseMoveEvent& event) {
                           const auto delta = event.delta();
                           // 随拖拽位移更新位置
                       })
                       .child(ui.make<widget::Label>("双击或拖拽我"))
                       .build();
```

### 直接构造写法

脱离 `BuildContext` 时可使用静态工厂 `PointerArea::create()` / `GestureArea::create()`：

```cpp
auto area = widget::GestureArea::create();
area->set_child(widget::Label::create("可交互区域"));
area->set_on_click([](const scene::MouseButtonEvent&) {
    // 处理左键单击
});
```

---

## 常见用法

### 可拖拽移动的画布元素（结合 `GestureArea` 与表现位移）

通过 `on_drag_start` / `on_drag_move` / `on_drag_end` 累加 `MouseMoveEvent::delta()` 驱动位移：

```cpp
auto& offset = ui.signal<foundation::NanPoint>(foundation::NanPoint::zero());

auto card = ui.make<widget::Card>()
                .child(ui.make<widget::Label>("按住并拖拽此卡片"))
                .build();

auto draggable = ui.make<widget::GestureArea>()
                     .on_drag_start([](const scene::MouseButtonEvent&) {
                         // 开始拖拽（参数为初始按下事件）
                     })
                     .on_drag_move([&offset](const scene::MouseMoveEvent& event) {
                         const auto current = offset.peek();
                         const auto delta = event.delta();
                         offset.set(foundation::NanPoint(
                             current.get_x() + delta.get_x(),
                             current.get_y() + delta.get_y()
                         ));
                     })
                     .on_drag_end([](const scene::MouseButtonEvent&) {
                         // 结束拖拽
                     })
                     .child(card)
                     .build();

ui.effect([weak = std::weak_ptr<widget::GestureArea>(draggable), &offset] {
    if (const auto node = weak.lock()) {
        node->set_presentation_translate(offset.get());
    }
});
```

### 调整手势时间与位移阈值

`GestureArea` 默认双击间隔 `0.30` 秒、长按间隔 `0.50` 秒、拖拽阈值 `5.0` 逻辑像素、双击位置容差 `5.0` 逻辑像素。这些参数无 `NodeBuilder` 独立简写，在声明式代码中通过 `.configure(...)` 调整：

```cpp
auto canvas_gesture = ui.make<widget::GestureArea>()
                          .configure([](widget::GestureArea& area) {
                              area.set_double_click_interval(0.25F);
                              area.set_long_press_interval(0.65F);
                              area.set_drag_threshold(8.0F);
                              area.set_double_click_distance(6.0F);
                          })
                          .on_drag_move([](const scene::MouseMoveEvent&) { /* ... */ })
                          .child(ui.make<widget::Image>("res://map.png"))
                          .build();
```

### 同一节点同时处理左键手势与右键/中键原始输入

因为 `GestureArea` 继承自 `PointerArea` 并在 `on_input_capture` 末尾继续委托给 `PointerArea::on_input_capture`，可以在同一个 `GestureArea` 上把左键交给手势回调、把中键或右键交给原始指针回调：

```cpp
auto viewport = ui.make<widget::GestureArea>()
                    .on_click([](const scene::MouseButtonEvent&) {
                        // 左键选中对象
                    })
                    .on_drag_move([](const scene::MouseMoveEvent&) {
                        // 左键框选
                    })
                    .on_pointer_down([](const scene::MouseButtonEvent& event) {
                        if (event.button() == scene::MouseButtonEvent::Button::middle) {
                            // 中键按下开始平移画布
                        }
                    })
                    .child(ui.make<widget::Surface>())
                    .build();
```

---

## 外观、变体与状态

`PointerArea` 与 `GestureArea` 均是**视觉完全透明的交互包装器**：

- 两者不覆写 `on_draw()`，不持有主题配方，也没有 `VisualState` 枚举；
- 所有背景、描边、圆角、悬停高亮或按压反馈均应由包裹的子控件（如 [`Surface`](surface.md)、[`Card`](card.md) 或其 `visual::*` 表现层属性）负责。

---

## 结构与槽位

- **单子控件槽位**：通过 `set_child(std::shared_ptr<scene::NanControl>)` 设置唯一子控件；传入 `nullptr` 会抛出 `std::invalid_argument`。再次调用 `set_child(...)` 会通过 `replace_child(...)` 替换旧子控件并标记布局脏。
- **布局透传**：`on_measure()` 直接采用子控件在当前约束下的测量尺寸（无子控件时为 `0 × 0`）；`on_layout()` 以自身尺寸紧约束（`tight(size())`）在局部原点 `(0, 0)` 排布子控件。
- **排布容器与锚点协作**：`child_axis_assignment()` 对已挂载子控件返回 `scene::ChildAxisAssignment::pass_through`，确保放入 `Row` / `Column` / `AnchorCanvas` 等容器时父轴分配语义无损透传。
- **拖放目标透传**：`PointerArea` 构造时主动调用 `set_accepts_drop(false)`，避免把单子包装器误识别为拖放落点容器，让拖放落点正确解析到外层真实容器。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造（原始指针） | `ui.make<widget::PointerArea>()` | 创建 `NodeBuilder<PointerArea>`，自动启用构建作用域回调守卫 |
| 声明式构造（复合手势） | `ui.make<widget::GestureArea>()` | 创建 `NodeBuilder<GestureArea>`，自动启用构建作用域回调守卫 |
| 静态工厂 | `PointerArea::create()` / `GestureArea::create()` | 分别返回 `std::shared_ptr<PointerArea>` / `std::shared_ptr<GestureArea>` |
| 构造函数 | `PointerArea()` / `GestureArea()` | 直接默认构造 |

### 构建器链式方法（`NodeBuilder`）

> 通用 `scene::NanControl` 布局约束（`.width(...)`、`.height(...)`、`.anchor_to(...)` 等）、`scene::NanNode2D` 表现方法（`.opacity(...)`、`.translate(...)`、`.scale(...)` 等）与 `.configure(...)` 同样适用。
> 注意：`GestureArea` 的 4 个阈值设置方法（`set_double_click_interval`、`set_long_press_interval`、`set_drag_threshold`、`set_double_click_distance`）无 `NodeBuilder` 独立简写，请通过 `.configure(...)` 或实例指针调用。

| 构建器方法 | 适用组件 | 参数类型 | 说明 |
| --- | --- | --- | --- |
| `.child(child)` | `PointerArea` / `GestureArea` | `NodeBuilder` 或 `std::shared_ptr<scene::NanControl>` | 调用 `set_child(...)` |
| `.on_pointer_down(handler)` | `PointerArea` / `GestureArea` | `std::function<void(const scene::MouseButtonEvent&)>` | 安装作用域守卫的任意鼠标键按下回调 |
| `.on_pointer_up(handler)` | `PointerArea` / `GestureArea` | `std::function<void(const scene::MouseButtonEvent&)>` | 安装作用域守卫的任意鼠标键释放回调 |
| `.on_pointer_move(handler)` | `PointerArea` / `GestureArea` | `std::function<void(const scene::MouseMoveEvent&)>` | 安装作用域守卫的指针移动回调（含捕获后边界外移动） |
| `.on_pointer_enter(handler)` | `PointerArea` / `GestureArea` | `std::function<void(const scene::MouseEnterEvent&)>` | 安装作用域守卫的指针进入回调 |
| `.on_pointer_leave(handler)` | `PointerArea` / `GestureArea` | `std::function<void(const scene::MouseLeaveEvent&)>` | 安装作用域守卫的指针离开回调 |
| `.on_click(handler)` | `GestureArea` | `std::function<void(const scene::MouseButtonEvent&)>` | 安装作用域守卫的左键单击手势回调 |
| `.on_double_click(handler)` | `GestureArea` | `std::function<void(const scene::MouseButtonEvent&)>` | 安装作用域守卫的左键双击手势回调 |
| `.on_long_press(handler)` | `GestureArea` | `std::function<void(const scene::MouseButtonEvent&)>` | 安装作用域守卫的左键长按手势回调 |
| `.on_drag_start(handler)` | `GestureArea` | `std::function<void(const scene::MouseButtonEvent&)>` | 安装作用域守卫的左键拖拽开始回调 |
| `.on_drag_move(handler)` | `GestureArea` | `std::function<void(const scene::MouseMoveEvent&)>` | 安装作用域守卫的左键拖拽移动回调 |
| `.on_drag_end(handler)` | `GestureArea` | `std::function<void(const scene::MouseButtonEvent&)>` | 安装作用域守卫的左键拖拽结束回调 |

### 实例方法参考

#### `PointerArea` 实例方法

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_child(std::shared_ptr<scene::NanControl> child)` | `PointerArea&` | 设置或替换唯一子控件；`child == nullptr` 时抛 `std::invalid_argument` |
| `set_on_pointer_down(std::function<void(const scene::MouseButtonEvent&)>)` | `void` | 任意鼠标按键（左/中/右）按下时触发（捕获阶段） |
| `set_on_pointer_up(std::function<void(const scene::MouseButtonEvent&)>)` | `void` | 任意鼠标按键释放时触发（捕获阶段） |
| `set_on_pointer_move(std::function<void(const scene::MouseMoveEvent&)>)` | `void` | 指针移动时触发，含建立指针捕获后的区域外移动 |
| `set_on_pointer_enter(std::function<void(const scene::MouseEnterEvent&)>)` | `void` | 指针进入区域悬停链时触发 |
| `set_on_pointer_leave(std::function<void(const scene::MouseLeaveEvent&)>)` | `void` | 指针离开区域悬停链时触发 |

#### `GestureArea` 扩展实例方法（继承全部 `PointerArea` 方法）

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_click(std::function<void(const scene::MouseButtonEvent&)>)` | `void` | 左键单击确认后触发（参数为释放事件；若同时配置了 `on_double_click`，会延迟到双击窗口结束确认未发生双击后触发） |
| `set_on_double_click(std::function<void(const scene::MouseButtonEvent&)>)` | `void` | 在时间与距离容差内完成两次左键点击时触发（参数为第二次释放事件） |
| `set_on_long_press(std::function<void(const scene::MouseButtonEvent&)>)` | `void` | 左键持续按住且未进入拖拽达到 `long_press_interval` 时触发一次（参数为初始按下事件） |
| `set_on_drag_start(std::function<void(const scene::MouseButtonEvent&)>)` | `void` | 左键按下后移动距离达到 `drag_threshold` 时触发一次（参数为初始按下事件） |
| `set_on_drag_move(std::function<void(const scene::MouseMoveEvent&)>)` | `void` | 进入拖拽状态后的每次指针移动触发（含刚跨过阈值当帧） |
| `set_on_drag_end(std::function<void(const scene::MouseButtonEvent&)>)` | `void` | 处于拖拽状态且左键释放时触发（参数为释放事件） |
| `set_double_click_interval(float seconds)` | `void` | 设置双击最大时间窗口（秒），默认 `0.30F`，负值钳制为 `0.0F` |
| `set_long_press_interval(float seconds)` | `void` | 设置长按触发时长（秒），默认 `0.50F`，负值钳制为 `0.0F` |
| `set_drag_threshold(float pixels)` | `void` | 设置进入拖拽的欧氏位移阈值（逻辑像素），默认 `5.0F`，负值钳制为 `0.0F` |
| `set_double_click_distance(float pixels)` | `void` | 设置两次点击落点的最大欧氏距离容差（逻辑像素），默认 `5.0F`，负值钳制为 `0.0F` |

---

## 交互行为（捕获阶段、指针捕获与手势竞争规则）

### 事件分发与指针捕获

输入事件在场景树中先沿“根 → 目标”经历 **capture（捕获）阶段**，再沿“目标 → 根”经历 **bubbling（冒泡）阶段**：

- `PointerArea` 与 `GestureArea` 均在 `on_input_capture()` 中观察输入，且默认返回 `false`（**只观察、不消费**）。因此即使子控件在冒泡阶段消费了事件，包装器依然能收到输入；同时子控件的固有行为（如内部按钮点击或文本选区）也不会被包装器截断。
- 任意鼠标按钮在 `PointerArea` 内按下且控件位于场景树中时，会调用 `get_tree()->set_pointer_capture(child ? child.get() : this)` 建立指针捕获，使按下后移出边界的 `mouse_move` 与 `mouse_button` 释放事件仍沿同一捕获路径持续送达。

### `GestureArea` 手势竞争规则

`GestureArea` 仅对鼠标主键（`MouseButtonEvent::Button::left`）运行手势状态机；中键与右键直接透传给 `PointerArea` 的原始回调：

| 情境 | 识别与仲裁行为 |
| --- | --- |
| 仅配置 `on_click`（未配置 `on_double_click`） | 左键释放且未触发拖拽或长按时，立即触发 `on_click`（无等待延迟） |
| 同时配置 `on_click` 与 `on_double_click` | 第一次左键释放进入待定状态并预约低功耗定时器唤醒；窗口内收到距离 `<= double_click_distance` 的第二次释放时触发 `on_double_click` 并取消两次单击；超过 `double_click_interval` 后仍无第二次点击则触发延迟的 `on_click` |
| 第二次点击超出距离容差 | 立即补发第一次待定的 `on_click`，并把本次点击记为新的待定单击 |
| 移动距离 `>= drag_threshold` | 立即进入拖拽状态，取消待定单击候选，先触发 `on_drag_start`（携带初始按下事件）再触发 `on_drag_move`；释放时触发 `on_drag_end`，不触发 `on_click` |
| 持续按住 `>= long_press_interval` 且未拖拽 | 在 `on_process(dt)` 中触发一次 `on_long_press`（携带初始按下事件）并取消待定单击候选；随后释放不再触发 `on_click` |
| 定时器唤醒 | `GestureArea::on_process(dt)` 在存在待定长按或待定双击窗口时主动调用 `request_wakeup_after_ms(...)`，确保低功耗事件循环按时唤醒而不空转 |

| 输入 | 行为 |
| --- | --- |
| 键盘与焦点（`Tab` / `Enter` / `Space` / 方向键） | `PointerArea` 与 `GestureArea` 本身不可聚焦，也不处理键盘事件；键盘交互完全由被包裹的子控件处理 |
| 滚轮（`mouse_wheel`） | 不拦截，正常流向子控件与祖先（如 `ScrollView`） |

---

## 无障碍语义

| 属性 | 值与说明 |
| --- | --- |
| `role` | 继承默认空语义（`semantics::Role::none`），在语义树中透明透传 |
| `label` / `value` / `hint` | 空 |
| `state` / `actions` | 默认空（不可聚焦、无语义动作） |

> 如果使用 `PointerArea` 或 `GestureArea` 把一个纯展示控件（如 `Surface` 或 `Image`）包装成按钮式可点击元素，该控件不会自动获得键盘 `Tab` 焦点、焦点环和读屏激活能力；除非业务本身就是纯指针画布，否则请优先使用 [`Button`](button.md) 或为自定义语义控件补充完整的键盘与无障碍实现。

---

## 主题、配方与实例级定制

`PointerArea` 与 `GestureArea` 不定义任何主题配方或 `set_override(...)` 接口。需要随指针或手势变化展示视觉状态时，请把外观交给内部 [`Surface`](surface.md) 或子控件的 `visual::*` 表现属性与动画（如 `.spring(widget::visual::scale, ...)`）。

---

## 最佳实践与常见陷阱

- **不要用 `PointerArea` 重新发明 `Button`**：用 `on_pointer_down` / `on_pointer_up` 拼出来的“假按钮”会天然丢失键盘 `Enter`/`Space` 激活、按下移出取消、焦点环与无障碍 `Role::button` 语义。标准交互请直接使用语义控件。
- **仅在确实需要双击时才注册 `on_double_click`**：只要安装了 `on_double_click` 回调，`on_click` 就必须等待 `double_click_interval`（默认 300 ms）超时后才会触发，以免误判。不需要双击时不要传入空回调，否则会白白引入单击延迟。
- **`set_child(nullptr)` 会直接抛异常**：`PointerArea` 要求子控件非空，如需动态切换内容请直接传入新的有效 `NanControl` 替换。
- **避免在回调中强捕获自身 `shared_ptr`**：与所有持有闭包的控件相同，若需在手势回调内操作自身或子控件，请捕获 `std::weak_ptr`。
- **注意 `on_drag_start` 与 `on_long_press` 的事件参数**：两者传入的是最初按下时的 `MouseButtonEvent`（其 `screen_pos()` 为落点坐标），而 `on_drag_move` 传入实时 `MouseMoveEvent`，`on_drag_end` 传入释放时的 `MouseButtonEvent`。

---

## 相关组件

- [`Button`](button.md) —— 带完整键盘、取消规则、波纹与无障碍语义的标准点击控件
- [`Surface`](surface.md) —— 轻量主题视觉容器，常与 `PointerArea` / `GestureArea` 搭配构成自定义交互区域
- [`ContextMenu`](context_menu.md) —— 右键与菜单键触发的锚定上下文菜单
- [`Resizable`](resizable.md) —— 内置拖拽手柄与键盘调整能力的双栏分割容器
- [`Image`](image.md) / [`Label`](label.md) —— 常借助 `GestureArea` 扩展双击、长按或拖拽行为的内容展示控件

---

## 已知边界

- `GestureArea` 当前仅针对鼠标左键（`MouseButtonEvent::Button::left`）识别 click / double-click / long-press / drag，不支持多指触摸、捏合缩放或旋转手势。
- 不提供 `clear_child()`、`child()` 只读访问器、包装器级 `disabled` 开关或事件消费（`event.accept()`）配置项；事件在捕获阶段始终只观察而不拦截冒泡。
- `PointerArea` / `GestureArea` 回调执行期间未做自保活包装，切勿在回调中同步销毁自身最后一个 `shared_ptr` 引用。
