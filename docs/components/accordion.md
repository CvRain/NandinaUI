# Accordion

`Accordion` 将多个可折叠区段（Section）纵向堆叠为统一分组，在复用 [`Collapsible`](collapsible.md) 保留式内容生命周期与无障碍触发器的基础上，补充了稳定的字符串区段标识（`id`）、`single` / `multiple` 展开协调、聚合变更事件以及触发器间的 `Up` / `Down` / `Home` / `End` 键盘焦点漫游。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/accordion_dark.png">
  <img alt="Accordion 组件外观预览" src="images/accordion_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/accordion.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl`（`final`） |
| 声明式入口 | `ui.make<widget::Accordion>()` |
| 直接工厂 | `widget::Accordion::create(theme = theme::default_theme())` |
| 语义角色 | 容器 `semantics::Role::generic`（配合 `set_label`）；各区段触发器 `semantics::Role::button`（含 `state.expanded`） |
| 主题配方 | 无独立配方；区段复用 `Collapsible` / `Button` 视觉，边框与分隔线由调用方组合 |

---

## 何时使用

当多个相关主题区段需要纵向排布、按需展开，且希望统一协调互斥规则或支持触发器键盘漫游时使用 `Accordion`：

| 场景 | 建议 |
| --- | --- |
| FAQ 列表、分节设置面板、侧栏分组属性检查器 | **本组件**（`Accordion`） |
| 页面中仅有一个孤立的可折叠区域，无需分组互斥或方向键漫游 | 改用 [`Collapsible`](collapsible.md) |
| 同一时刻必须展示且仅展示一个同级主视图，头部横向切换 | 改用 [`Tabs`](tabs.md) |
| 需要展示不确定深度的多层树形数据并进行节点选择 | 改用 [`TreeView`](tree_view.md) |
| 需要展示成百上千条同构折叠项并依赖虚拟化复用 | 改用 [`TreeView`](tree_view.md) 或 [`ListView`](list_view.md) |

---

## 快速开始

### 声明式写法（推荐）

通过 `ui.make<widget::Accordion>()` 创建实例，并在 `.configure(...)` 中一次性提交全部 `AccordionSection` 定义（每个区段由唯一 `id`、非空 `title` 与已脱离树的 `content` 组成）：

```cpp
#include <nandina/widget/accordion.hpp>

auto accordion = ui.make<widget::Accordion>()
                     .gap(4.0F)
                     .configure([&ui](widget::Accordion& acc) {
                         acc.set_label("常见问题");
                         acc.set_sections({
                             {
                                 .id = "install",
                                 .title = "如何安装依赖？",
                                 .content = ui.make<widget::Label>("使用 Meson 配置并构建即可。").build(),
                             },
                             {
                                 .id = "theme",
                                 .title = "如何切换暗色主题？",
                                 .content = ui.make<widget::Label>("调用 ThemeManager::set_appearance()。").build(),
                             },
                             {
                                 .id = "enterprise",
                                 .title = "企业扩展（敬请期待）",
                                 .content = ui.make<widget::Label>("暂未开放").build(),
                                 .disabled = true,
                             },
                         });
                         acc.set_open("install", true);
                     })
                     .build();
```

### 直接构造写法

脱离 `BuildContext` 时可使用 `Accordion::create(...)`：

```cpp
auto accordion = widget::Accordion::create();
accordion->set_mode(widget::AccordionMode::multiple);
accordion->set_sections({
    {.id = "general", .title = "通用", .content = widget::Label::create("常规选项")},
    {.id = "network", .title = "网络", .content = widget::Label::create("代理与超时")},
});
accordion->set_on_open_changed([weak = std::weak_ptr<widget::Accordion>(accordion)] {
    if (const auto acc = weak.lock()) {
        const auto opened = acc->open_ids();
        // 读取当前全部展开区段 id（按区段声明顺序）
    }
});
```

---

## 常见用法

### `single` 互斥模式 vs `multiple` 多展开模式

默认为 `AccordionMode::single`（至多展开一项，且允许再次点击已展开项将全部区段收起）。切换为 `AccordionMode::multiple` 后可同时展开多项；若从 `multiple` 切回 `single`，框架会静默保留**按区段顺序排在最前面**的那个已展开区段，其余自动收起：

```cpp
auto acc = ui.make<widget::Accordion>()
               .configure([&ui](widget::Accordion& a) {
                   a.set_mode(widget::AccordionMode::multiple);
                   a.set_sections({
                       {.id = "cpu", .title = "处理器", .content = ui.make<widget::Label>("8 核").build()},
                       {.id = "mem", .title = "内存", .content = ui.make<widget::Label>("32 GiB").build()},
                   });
                   a.set_open_ids({"cpu", "mem"});
               })
               .build();
```

### 与页面 `Signal` 同步聚合状态

`open_changed()` 为无载荷聚合事件，仅在用户操作后触发；订阅后从 `open_ids()` 读取最新状态即可与外部 `Signal` 保持同步，同时利用程序化 setter 的静默特性避免回环：

```cpp
auto& active_ids = ui.signal<std::vector<std::string>>({"general"});

auto acc = ui.make<widget::Accordion>()
               .configure([&ui](widget::Accordion& a) {
                   a.set_sections({
                       {.id = "general", .title = "通用", .content = ui.make<widget::Label>("基本设置").build()},
                       {.id = "advanced", .title = "高级", .content = ui.make<widget::Label>("实验选项").build()},
                   });
               })
               .build();

ui.effect([weak = std::weak_ptr<widget::Accordion>(acc), &active_ids] {
    if (const auto a = weak.lock()) {
        (void)a->set_open_ids(active_ids.get());
    }
});

ui.connect(acc->open_changed(), [weak = std::weak_ptr<widget::Accordion>(acc), &active_ids] {
    if (const auto a = weak.lock()) {
        active_ids.set(a->open_ids());
    }
});
```

### 事务性更新区段与组合外框/分隔线

重新调用 `set_sections(...)` 时，新列表中若存在与旧列表相同的 `id`，其展开状态会被自动保留（`single` 模式下保留新顺序中的首个）。`Accordion` 本身不画外框或分隔线，推荐外包 [`Card`](card.md) / [`Surface`](surface.md) 并在内容中按需加入 [`Divider`](divider.md)：

```cpp
auto framed = ui.make<widget::Card>()
                  .child(
                      ui.make<widget::Accordion>()
                          .gap(2.0F)
                          .configure([&ui](widget::Accordion& a) {
                              a.set_sections({
                                  {
                                      .id = "s1",
                                      .title = "第一部分",
                                      .content = ui.column(
                                          ui.make<widget::Label>("正文内容"),
                                          ui.make<widget::Divider>()
                                      ).gap(8.0F).build(),
                                  },
                                  {
                                      .id = "s2",
                                      .title = "第二部分",
                                      .content = ui.make<widget::Label>("补充说明").build(),
                                  },
                              });
                          })
                  )
                  .build();
```

---

## 外观、变体与状态

`Accordion` 没有独立视觉变体或配方：

- **展开模式（`AccordionMode`）**：
  - `AccordionMode::single`（默认）：同一时刻至多一个区段展开，允许全部收起；
  - `AccordionMode::multiple`：允许任意数量区段同时展开。
- **区段外观与禁用态**：每个区段由内部 [`Collapsible`](collapsible.md) 渲染（触发器为 `ghost` + 左对齐 `Button`）。`set_section_disabled(id, true)` 使该区段触发器呈禁用外观且不可用户切换，但不影响程序化 `set_open()` 或其他区段。
- **裁剪与自然高度**：容器默认开启 `scene::ControlOverflow::clip`，高度等于所有区段当前测量高度之和加上相邻区段间的 `gap`。

---

## 结构与槽位

`Accordion` 内部按声明顺序持有若干 `Collapsible` 子节点，每个区段由 `AccordionSection` 描述。

### `set_sections(...)` 的事务性校验契约

在替换现有区段前，`Accordion` 会先完整校验并预构建（staging）全部新 `Collapsible` 与内容挂载；只要任一项不合法就会在调用点同步抛出异常，且**原区段列表与展开状态丝毫不受影响**：

| 校验规则 | 违规抛出异常 |
| --- | --- |
| `section.id` 为空，或存在重复 `id` | `std::invalid_argument` |
| `section.title` 为空 | `std::invalid_argument` |
| `section.content` 为 `nullptr`，或不同区段复用了同一个 `content` 指针 | `std::invalid_argument` |
| `section.content` 等于 `this`、是 `this` 的祖先/后代，或已挂载在任意父节点 / 场景树中 | `std::logic_error` |
| `section.content` 设置了 `AnchorSpec` 锚点约束 | 预构建挂载阶段同步抛出锚点校验异常 |

- **树遍历期延迟提交**：若在场景树禁止即时变更的阶段（`tree->defers_tree_mutation()`）调用 `set_sections(...)`，校验与预构建仍同步执行（非法输入当场抛错），而旧子节点卸载与新子节点挂载通过 `defer_tree_mutation` 安全延后提交。
- **只读查询设计**：`section_node(id)` 与 `trigger_node(id)` 刻意返回 `const` 指针，避免外部篡改内部触发器回调破坏互斥协调；状态变更请使用 `Accordion` setter，程序化聚焦请使用 `focus_section(id)`。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::Accordion>()` | 创建 `NodeBuilder<Accordion>`，自动注入 `ui.theme()`，默认 `AccordionMode::single` |
| 静态工厂 | `Accordion::create(theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Accordion>` |
| 构造函数 | `explicit Accordion(theme::NanTheme theme = theme::default_theme())` | 直接构造 |

### 构建器链式方法（`NodeBuilder<Accordion>`）

> 通用 `scene::NanControl` 布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、`scene::NanNode2D` 表现方法与 `.configure(...)` 同样适用。
> 注意：`set_sections(...)`、`set_mode(...)`、`set_open(...)`、`set_open_ids(...)`、`set_on_open_changed(...)`、`set_label(...)` 等无独立链式简写，请通过 `.configure([](widget::Accordion& acc) { ... })` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.gap(gap)` | `float` | 调用 `set_gap(gap)`（非有限或 `< 0` 抛 `std::invalid_argument`） |

### 实例方法参考

#### 区段管理与查询

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_sections(std::vector<AccordionSection> sections)` | `void` | 事务性校验并替换全部区段；相同 `id` 的展开态保留（`single` 模式保留新顺序首个）。程序化替换**不触发** `open_changed` |
| `clear_sections()` | `void` | 清空全部区段（等价于 `set_sections({})`），不触发 `open_changed` |
| `sections() const` | `std::vector<AccordionSection>` | 返回当前区段描述快照（按当前顺序） |
| `section_count() const noexcept` | `std::size_t` | 返回当前区段数量 |
| `section_node(std::string_view id) const` | `const Collapsible*` | 按 `id` 只读查询对应内部 `Collapsible`；未知 `id` 返回 `nullptr` |
| `trigger_node(std::string_view id) const` | `const Button*` | 按 `id` 只读查询对应区段触发器 `Button`；未知 `id` 返回 `nullptr` |
| `focus_section(std::string_view id)` | `bool` | 将场景树焦点移到目标区段触发器；未知 `id`、脱离树、触发器不可见或被禁用时返回 `false` |

#### 展开模式与状态控制

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_mode(AccordionMode mode)` / `mode() const noexcept` | `void` / `AccordionMode` | 设置或查询展开模式（默认 `single`）；非法枚举值抛 `std::invalid_argument`。从 `multiple` 切到 `single` 时静默关闭除首个已展开区段外的其余区段 |
| `set_open(std::string_view id, bool open)` | `bool` | **静默**同步单个区段展开态，不受 `disabled` 限制；未知 `id` 返回 `false`。`single` 模式下打开一项会静默关闭其余项 |
| `toggle(std::string_view id)` | `bool` | **用户式切换**：未知 `id` 返回 `false`；经内部 `Collapsible::toggle()` 执行（禁用区段不切换也不发事件；启用区段收敛 `single` 互斥并触发 `open_changed()`） |
| `is_open(std::string_view id) const` | `bool` | 查询指定区段当前是否展开；未知 `id` 返回 `false` |
| `open_ids() const` | `std::vector<std::string>` | 按区段声明顺序返回当前所有已展开区段的 `id` |
| `set_open_ids(std::vector<std::string> ids)` | `bool` | **静默**批量设置展开集合；若任一 `id` 未知则整体返回 `false` 且不修改任何状态；`single` 模式仅保留按区段顺序首个命中项 |
| `clear_open()` | `void` | 静默收起全部区段（等价于 `set_open_ids({})`） |

#### 事件通知

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `open_changed() const noexcept` | `const reactive::Event<>&` | 无载荷多播聚合事件；仅在用户动作或 `toggle()` 引起状态变化后触发，执行期间自保活（允许回调内销毁 `Accordion`，后续订阅者仍安全执行） |
| `set_on_open_changed(std::function<void()> callback)` | `void` | 安装或替换单个聚合变更回调（内部订阅 `open_changed()`；传空回调即取消订阅） |

#### 单项更新、布局与语义标签

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_section_disabled(std::string_view id, bool disabled)` | `bool` | 更新指定区段禁用态；未知 `id` 返回 `false`。仅限制触发器与用户 `toggle()`，不阻止程序化 `set_open()` |
| `set_section_title(std::string_view id, std::string title)` | `bool` | 更新指定区段触发器标题；未知 `id` 返回 `false`；空标题抛 `std::invalid_argument`（失败时原描述与控件保持不变） |
| `set_gap(float gap)` / `gap() const noexcept` | `void` / `float` | 设置或查询相邻区段之间的垂直间距（默认 `0.0F`）；非有限或 `< 0` 抛 `std::invalid_argument` |
| `set_label(std::string label)` / `label() const` | `void` / `std::string_view` | 设置或查询容器无障碍名称，标记语义脏 |

### 辅助类型与枚举

| 类型 | 定义与默认值 |
| --- | --- |
| `enum class AccordionMode : std::uint8_t` | `single`（互斥，允许全收起）、`multiple`（可多开） |
| `struct AccordionSection` | `{ std::string id; std::string title; std::shared_ptr<scene::NanControl> content; bool disabled = false; }` |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 容器自身不可聚焦；焦点按顺序依次进入各启用区段的触发器及已展开区段内的可聚焦控件 |
| `Enter` / `Space` | 聚焦在某个启用触发器上时，首次按下（非 repeat）切换该区段；`single` 模式下展开新项会静默收起先前展开项 |
| `Up` / `Down` | 当焦点位于某区段触发器上时，冒泡到 `Accordion` 并在启用触发器之间向上 / 向下移动焦点（支持 repeat），跳过 `disabled` 区段，**到首尾边界不环绕**；焦点位于展开内容内部时不会截获方向键 |
| `Home` / `End` | 当焦点位于某区段触发器上时，分别跳到首个 / 末个启用区段的触发器（支持 repeat） |
| `Escape` | 不处理，交由外层容器处理 |
| 鼠标点击触发器 | 复用内部 `Collapsible` / `Button` 点击逻辑，切换对应区段并触发聚合 `open_changed()` |
| 收起时的焦点恢复 | 若被收起区段的内容子树内持有焦点（含 `single` 模式下被互斥收起的旧区段），焦点恢复与指针捕获释放沿用 [`Collapsible`](collapsible.md) 规则 |
| 禁用区段（`section.disabled == true`） | 触发器跳过 Tab 与 `Up`/`Down`/`Home`/`End` 漫游，忽略点击/键盘/语义激活；仍可经程序化 `set_open()` 控制 |

---

## 无障碍语义

| 节点 | 属性 | 值与说明 |
| --- | --- | --- |
| 容器（`Accordion`） | `role` / `label` | `semantics::Role::generic`；`label` 来自 `set_label(...)`（默认空，建议提供有意义的分组名称） |
| 容器（`Accordion`） | `value` / `hint` / `actions` | 均为空 / `Action::none` |
| 各区段触发器 | `role` / `state` / `actions` | 沿用 [`Collapsible`](collapsible.md)：`semantics::Role::button`，`state.expanded` 与当前展开态同步，启用时支持 `Action::focus \| Action::activate` |
| 各区段内容子树 | 可见性隔离 | 仅已展开区段的内容暴露在语义树中，收起区段的内容被隐藏 |

---

## 主题、配方与实例级定制

`Accordion` 不定义独立配方（无 `AccordionRecipe`），其视觉由三部分自然组合：

- **区段触发器与内容**：直接沿用内部 [`Collapsible`](collapsible.md) 与 [`Button`](button.md) 的当前主题，并随全局 `ThemeManager` 实时切换（`Accordion::on_theme_changed` 同步保存最新主题快照供后续 `set_sections()` 使用）。
- **间距控制**：通过 `.gap(...)` / `set_gap(...)` 控制区段间距。
- **外框与分隔线**：使用外层 [`Card`](card.md) / [`Surface`](surface.md) 提供背景、圆角与描边，或在区段内容首尾放置 [`Divider`](divider.md) 形成经典手风琴分割样式。

---

## 最佳实践与常见陷阱

- **使用稳定业务 `id`，避免用标题或数组下标充当 `id`**：调用 `set_sections(...)` 刷新数据或本地化切换标题时，`Accordion` 依据 `id` 保留原有展开状态；稳定的逻辑 `id`（如 `"network"`、`"security"`）能保证刷新后不丢失用户展开进度。
- **保持 `Accordion` 由 `std::shared_ptr` 管理**：请通过 `ui.make<Accordion>()` 或 `Accordion::create()` 构造；在树遍历期调用 `set_sections(...)` 时内部使用 `shared_from_this()` 排入延迟变更队列，栈对象或裸 `new` 对象将无法使用该路径。
- **不要尝试绕过 `Accordion` 直接修改子 `Collapsible`**：`section_node()` 与 `trigger_node()` 刻意只返回 `const` 指针；一切展开、禁用、标题更新与焦点跳转都应走 `Accordion` 的成员方法以维持索引与互斥不变量。
- **区分 `set_open` / `set_open_ids` 与 `toggle`**：程序初始化或同步外部状态用 `set_open` / `set_open_ids`（静默）；仅在希望执行用户式切换并通知 `open_changed()` 时使用 `toggle`。

---

## 相关组件

- [`Collapsible`](collapsible.md) —— `Accordion` 内部复用的单个保留式折叠区域组件
- [`Tabs`](tabs.md) —— 横向标签栏切换互斥同级视图
- [`TreeView`](tree_view.md) —— 模型驱动的虚拟化多级层级树视图
- [`Card`](card.md) / [`Surface`](surface.md) / [`Divider`](divider.md) —— 为手风琴组合外框、底色与区段分隔线

---

## 已知边界

- 不提供独立主题配方、内置区段分隔线或展开/收起过渡动画。
- 不支持数据模型 / delegate 虚拟化、多列排布、字符 typeahead 查找、多级内置嵌套或区段拖拽重排。
- `set_on_open_changed(...)` 通过实例方法安装，不经过 `NodeBuilder` 自动作用域守卫；若回调捕获页面状态或自身 `Accordion`，请使用 `ui.connect(accordion->open_changed(), ...)` 或 `std::weak_ptr`。
- 尚无跨节点 ARIA `controls` / `labelledby` 语义关联属性（当前语义协议暂未定义该字段）。
