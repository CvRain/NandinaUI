# Collapsible

`Collapsible` 提供“触发按钮 + 可折叠单内容槽位”的展开/收起区域，适用于高级设置区、长详情摘要或辅助说明面板。收起时通过隐藏内部宿主来**保留内容控件实例及其全部状态**（文本输入、绑定、自身可见性等），同时确保隐藏内容不参与测量、命中、Tab 顺序与无障碍语义树。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/collapsible_dark.png">
  <img alt="Collapsible 组件外观预览" src="images/collapsible_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/collapsible.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl`（`final`） |
| 声明式入口 | `ui.make<widget::Collapsible>(text)` / `ui.make<widget::Collapsible>(open_signal, text)` |
| 直接工厂 | `widget::Collapsible::create(text, theme = theme::default_theme())` |
| 语义角色 | 容器 `semantics::Role::generic`；内部触发器 `semantics::Role::button`（含 `state.expanded`） |
| 主题配方 | 无独立配方；内部触发器复用 `theme::ButtonRecipe`（默认 `ghost` + `TextAlign::start`） |

---

## 何时使用

当页面上有一个独立的次要内容区需要按需展开/收起，且收起后希望保留内容内部状态时使用 `Collapsible`。如需多个折叠区段协同互斥与键盘漫游，应使用建立在其之上的 `Accordion`：

| 场景 | 建议 |
| --- | --- |
| 单个可展开/收起的高级选项区、详情预览或日志块 | **本组件**（`Collapsible`） |
| 多个纵向折叠区段需要单选互斥（`single`）/ 多选（`multiple`）与 `Up`/`Down`/`Home`/`End` 焦点漫游 | 改用 [`Accordion`](accordion.md) |
| 多个同级内容页始终互斥展示其一，顶部以标签栏切换 | 改用 [`Tabs`](tabs.md) |
| 需要覆盖在页面之上的非模态浮层或模态侧边抽屉 | 改用 [`Popover`](popover.md) 或 [`Sheet`](sheet.md) |
| 仅需要静态视觉分组容器，无需折叠交互 | 改用 [`Card`](card.md) 或 [`Surface`](surface.md) |

---

## 快速开始

### 声明式写法（推荐）

传入 `reactive::Signal<bool>&` 可建立双向展开状态绑定；静态构造则默认处于收起态（`open == false`）：

```cpp
#include <nandina/widget/collapsible.hpp>

auto& expanded = ui.signal<bool>(false);

auto section = ui.make<widget::Collapsible>(expanded, "高级网络设置")
                   .gap(8.0F)
                   .child(ui.column(
                       ui.make<widget::TextField>("", "代理地址"),
                       ui.make<widget::Switch>("忽略证书错误")
                   ).gap(8.0F))
                   .build();
```

### 直接构造写法

脱离 `BuildContext` 时使用 `Collapsible::create(...)`，注意触发器标签 `text` 不能为空字符串：

```cpp
auto collapsible = widget::Collapsible::create("查看详细日志");
collapsible->set_gap(8.0F);
collapsible->set_child(widget::Label::create("构建完成，耗时 1.42s"));
collapsible->set_on_change([](bool open) {
    // 响应用户展开或收起
});
```

---

## 常见用法

### 保留内容状态（收起不销毁输入框与绑定）

收起 `Collapsible` 仅隐藏内部内容宿主，内容节点仍留在场景树中，用户在其中输入的内容、勾选状态和响应式绑定都会完整保留，再次展开即可恢复：

```cpp
auto& notes = ui.signal<std::string>("");

auto extra_notes = ui.make<widget::Collapsible>("附加备注（可选）")
                       .gap(6.0F)
                       .child(ui.make<widget::TextArea>(notes, "输入补充说明…")
                                  .width(widget::authoring::fill))
                       .build();
```

### 静默同步 vs 用户事件监听

`set_open(bool)`（以及构建器 `.open(bool)`）用于程序化同步，**不会**触发 `on_change` 或 `open_changed()`；仅用户点击触发器、键盘 `Enter`/`Space`、语义 `Action::activate` 或调用 `toggle()` 时才会发出通知：

```cpp
auto panel = ui.make<widget::Collapsible>("环境变量")
                 .open(true) // 初始展开，不触发 on_change
                 .on_change([](bool is_open) {
                     // 仅在用户主动切换时记录偏好
                 })
                 .child(ui.make<widget::Label>("PATH=/usr/local/bin"))
                 .build();

ui.connect(panel->open_changed(), [](bool is_open) {
    // 多播订阅用户切换事件
});
```

### 禁用触发器但不冻结已展开内容

`set_disabled(true)` 只禁止通过触发器或 `toggle()` 改变展开态，不会阻止程序化 `set_open(...)`，也不会连带禁用已展开内容内部的子控件：

```cpp
auto locked = ui.make<widget::Collapsible>("强制展开的配置区")
                  .open(true)
                  .disabled(true) // 用户不可收起，但内部输入框仍可编辑
                  .gap(8.0F)
                  .child(ui.make<widget::TextField>("default", "工作目录"))
                  .build();
```

### 定制触发器外观与表现层覆盖

通过 `set_trigger_override(theme::ButtonRecipeRule)` 增量覆盖触发器配方，或通过 `visual::container` / `visual::label` 直接作用于内部触发按钮的表现层：

```cpp
auto styled = ui.make<widget::Collapsible>("诊断详情")
                  .gap(8.0F)
                  .configure([](widget::Collapsible& c) {
                      c.set_trigger_override(theme::ButtonRecipeRule {
                          .container_fill = theme::ThemeColor::token(theme::ColorToken::muted),
                          .container_radius = theme::ThemeScalar::token(
                              theme::ScalarToken::radius_md
                          ),
                      });
                  })
                  .child(ui.make<widget::Label>("全部 12 项自检通过"))
                  .build();
```

---

## 外观、变体与状态

`Collapsible` 没有独立变体枚举，整体表现由**展开状态**与**内部触发器 `Button`** 共同决定：

- **内部触发器默认外观**：实例化时固定为 `ButtonTreatment::ghost` + `TextAlign::start`，其余视觉状态（`normal` / `hovered` / `pressed` / `focused` / `disabled`）、焦点环、波纹与主题切换行为完全沿用 [`Button`](button.md)。
- **展开态（`open == true`）**：按 `触发器自然高度 + gap + 内容自然高度` 垂直堆叠（仅当存在内容且内容自身 `visible() == true` 时加入 `gap`）。
- **收起态（`open == false`）**：隐藏内部内容宿主，自然高度仅等于触发器高度，不保留 `gap`。
- **溢出裁剪**：容器自身与内部内容宿主均默认开启 `scene::ControlOverflow::clip`，当父级施加紧高度约束时按矩形裁剪内容。

---

## 结构与槽位

`Collapsible` 内部由两个固定子节点构成：

1. **触发器（`trigger_`）**：内部私有派生类 `Collapsible::Trigger`（继承自 `Button`），向外部以只读 `const Button& trigger() const` 暴露，防止外部覆盖内部点击回调。
2. **内容宿主（`body_`）**：内部 `scene::NanControl`（开启 `ControlOverflow::clip`），随 `open()` 切换自身 `visible`。调用 `set_child(...)` 挂载的唯一内容控件成为 `body_` 的子节点，因此隐藏 `body_` 时**不会改写内容控件自己的 `visible()` 标志**，也不会让内容退出场景树。

### 内容槽位校验约束

`set_child(child)` 会严格校验以下前置条件，失败时保持原有内容不变：
- `child` 为 `nullptr` → 抛 `std::invalid_argument`；
- `child` 等于 `this` / 内部宿主 / 触发器、是 `this` 的祖先、或已有父节点 / 已在树中 → 抛 `std::logic_error`；
- `child` 设置了 `AnchorSpec` 锚点约束（无法挂载到非 `AnchorCanvas` 宿主）→ 抛 `validate_anchor_parent` 对应异常；
- 传入与当前相同的 `child` 指针 → 空操作直接返回。

### 命名可视化部件（`visual_part`）

`Collapsible` 将 `widget::visual::container` 与 `widget::visual::label` 委托给内部触发器 `Button`，因此支持通过 `NodeBuilder::set/bind/behavior/spring` 定制触发器的容器与标签表现层属性（详见 [`Button`](button.md)）。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::Collapsible>(std::string text)` | 创建 `NodeBuilder<Collapsible>`，默认收起；`text` 为空抛 `std::invalid_argument` |
| 声明式双向绑定 | `ui.make<widget::Collapsible>(reactive::Signal<bool>& open, std::string text)` | 立即同步 `open.get()`，并双向绑定 `set_open` 与 `open_changed()`；页面构建作用域清理后自动停止同步 |
| 静态工厂 | `Collapsible::create(std::string text, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Collapsible>`；`text` 为空抛 `std::invalid_argument` |
| 构造函数 | `explicit Collapsible(std::string text, theme::NanTheme theme = theme::default_theme())` | 直接构造；`text` 为空抛 `std::invalid_argument` |

### 构建器链式方法（`NodeBuilder<Collapsible>`）

> 通用 `scene::NanControl` 布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、`scene::NanNode2D` 表现方法、触发器可视化部件方法（`.set/.bind/.behavior/.spring` 作用于 `visual::container.*` / `visual::label.*`）与 `.configure(...)` 均可使用。
> 注意：`clear_child()`、`toggle()` 与 `set_trigger_override(...)` 无独立链式简写，请通过 `.configure(...)` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.child(child)` | `NodeBuilder` 或 `std::shared_ptr<scene::NanControl>` | 调用 `set_child(...)` |
| `.open(value)` | `bool` | 调用 `set_open(value)`（静默同步） |
| `.text(value)` | `std::string` | 调用 `set_text(value)`（空串抛 `std::invalid_argument`） |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.gap(gap)` | `float` | 调用 `set_gap(gap)`（非有限或 `< 0` 抛 `std::invalid_argument`） |
| `.on_change(handler)` | `std::function<void(bool)>` | 安装作用域守卫的用户切换回调（`set_on_change`） |

### 实例方法参考

#### 内容槽位管理

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_child(std::shared_ptr<scene::NanControl> child)` | `Collapsible&` | 设置或替换保留式内容控件；先释放旧内容子树中的焦点与指针捕获（支持代次守卫以防焦点回调重入覆写），再通过 `replace_child` 挂载新内容。参数违规抛 `std::invalid_argument` / `std::logic_error` |
| `clear_child()` | `void` | 释放内容子树焦点/捕获后移除并销毁当前内容控件 |
| `child() const` | `scene::NanControl*` | 返回当前挂载内容控件的裸指针（无内容时为 `nullptr`） |

#### 展开状态与交互控制

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_open(bool open)` | `void` | **静默**设置展开态（默认 `false`），不受 `disabled()` 限制，**不会**触发 `on_change` 与 `open_changed()`；收起时恢复内容内焦点到触发器并释放指针捕获，执行期间自保活 |
| `open() const noexcept` | `bool` | 查询当前是否展开 |
| `toggle()` | `void` | **用户操作路径**：`disabled()` 时无操作；否则翻转展开态并同步触发 `on_change(next)` 与 `open_changed().emit(next)`。执行期间自保活且快照回调与事件载荷，回调内重入 `set_open` 或销毁控件均安全 |
| `set_text(std::string text)` / `text() const` | `void` / `std::string_view` | 设置或查询触发器标签文本；传入空字符串抛 `std::invalid_argument` |
| `set_disabled(bool disabled)` / `disabled() const` | `void` / `bool` | 启用或禁用触发器与 `toggle()`；不影响程序化 `set_open()`，也不禁用已展开内容 |
| `set_gap(float gap)` / `gap() const noexcept` | `Collapsible&` / `float` | 设置或查询触发器与可见内容间的垂直间距（默认 `0.0F`）；非有限或 `< 0` 抛 `std::invalid_argument` |

#### 事件、触发器查询与样式定制

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_change(std::function<void(bool)> callback)` | `void` | 安装用户切换单回调 |
| `open_changed() const noexcept` | `const reactive::Event<bool>&` | 多播用户切换事件（在 `on_change` 之后触发） |
| `trigger() const` | `const Button&` | 只读查询内部触发器按钮（用于读取尺寸、主题或语义身份） |
| `set_trigger_override(theme::ButtonRecipeRule rule)` | `void` | 整体替换内部触发器的类型化 `ButtonRecipeRule` 覆盖，主题切换时保留并重解析 |
| `visual_part(visual::container_t)` / `visual_part(visual::label_t)` | `BoxPresentation&` / `TextPresentation&` | 转发访问内部触发器的容器与标签表现层对象 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 容器自身不可聚焦；焦点先落在触发器 `Button`，展开后依次进入内容子树中的可聚焦控件；收起时隐藏内容不参与 Tab 顺序 |
| `Enter` / `Space` | 聚焦在触发器上时，首次按下（非 repeat）调用 `toggle()` 切换展开/收起并消费事件 |
| 方向键 / `Escape` | 不处理（如需在多个折叠区段间用 `Up`/`Down`/`Home`/`End` 漫游，请使用 [`Accordion`](accordion.md)） |
| 鼠标点击触发器 | 复用 `Button` 左键按下/释放与移出取消规则；点击完成调用 `toggle()` |
| 收起或替换内容时的焦点恢复 | 若当前场景树焦点位于内容子树内，自动以 `FocusRequestReason::restore` 将焦点恢复到触发器（触发器禁用或不可见时清空焦点）；同时释放内容子树持有的指针捕获。展开时**不会**主动抢占焦点 |
| 禁用态（`disabled == true`） | 触发器不可聚焦并忽略键鼠/语义激活，`toggle()` 无效；若此前已展开，内容子树按自身状态正常交互 |

---

## 无障碍语义

| 节点 | 属性 | 值与说明 |
| --- | --- | --- |
| 容器（`Collapsible`） | `role` / `label` | `semantics::Role::generic`，`label` 为当前 `text()`；无额外状态或动作 |
| 内部触发器（`Collapsible::Trigger`） | `role` / `label` | `semantics::Role::button`，`label` 为当前 `text()` |
| 内部触发器 | `state` | `focusable = !disabled()`、`focused`、`disabled`、`expanded = open()` |
| 内部触发器 | `actions` 与动作执行 | 禁用时 `Action::none`；启用时 `Action::focus \| Action::activate`，`on_semantics_action(Action::activate)` 调用 `toggle()` |
| 内容子树 | 可见性隔离 | 展开时纳入语义树；收起时因内部宿主不可见而从语义树中隐藏 |

---

## 主题、配方与实例级定制

`Collapsible` 不新增独立主题配方：内部触发器是真实 `Button`（预设 `ButtonTreatment::ghost` 与 `TextAlign::start`），自动响应全局 `ThemeManager` 的主题方案与亮暗模式切换。

- **配方级定制**：调用 `set_trigger_override(theme::ButtonRecipeRule)`，可用字段与默认值参见 [`Button`](button.md) 的「主题、配方与实例级定制」。
- **表现层定制**：通过 `visual::container`（填充、边框、圆角）与 `visual::label`（颜色、字号）或 `NanNode2D` 通用属性进行实例级调整与动效绑定。
- **外框与分隔线**：如需卡片式边框、内边距或底部分隔线，建议在外层使用 [`Surface`](surface.md) / [`Card`](card.md) 或 [`Divider`](divider.md) 组合。

---

## 最佳实践与常见陷阱

- **触发器文本 `text` 不可为空**：构造期和 `set_text("")` 都会抛出 `std::invalid_argument`，确保所有触发器均具备可点击文本与无障碍标签。
- **内容控件必须是已脱离树且无锚点的独立节点**：不要把已挂在别的父容器下或带 `.anchor_to(...)` 的控件直接传入 `set_child(...)`，否则会抛出异常。
- **在有限宽度容器内配合自动换行文本**：有限宽度下 `Collapsible` 以紧宽度同时测量触发器和展开内容；无界宽度下取两者自然宽度最大值。若内部放多行 [`Label`](label.md) 且希望按容器宽度折行，请确保父容器（或 `Collapsible` 自身）具备有限宽度约束（如 `.width(widget::authoring::fill)`）。
- **切勿在 `on_change` 中把 `set_open()` 当作回环**：双向信号绑定时 `set_open()` 刻意保持静默，因此不会引发信号死循环；若需要同时响应程序化改动，请直接观察绑定的 `reactive::Signal<bool>`。

---

## 相关组件

- [`Accordion`](accordion.md) —— 纵向编排多个 `Collapsible` 区段，提供 `single`/`multiple` 互斥与 `Up`/`Down`/`Home`/`End` 焦点漫游
- [`Button`](button.md) —— 内部触发器所复用的按钮控件与配方体系
- [`Tabs`](tabs.md) —— 同级多面板互斥切换
- [`Card`](card.md) / [`Surface`](surface.md) —— 为折叠区域提供外框、背景与内边距的视觉容器

---

## 已知边界

- 不内置折叠/展开指示箭头图标或高度过渡动画（即时切换高度与可见性）。
- 不支持替换为任意自定义触发控件节点（触发器固定为内部 `Button`）。
- 仅提供“隐藏并保留状态”的单一策略，不提供“收起即销毁并重建内容”的卸载模式。
- 尚无跨节点 ARIA `controls` / `labelledby` 语义关联字段（当前语义协议暂未定义该属性）。
