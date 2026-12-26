# ToggleGroup

`ToggleGroup` 是协调一组 [`Toggle`](toggle.md) 成员的共享状态与键盘漫游对象（**非场景节点**），支持单选（`single`，可选是否允许全部取消）与多选（`multiple`）两种选中模式，并通过共享的 [`RovingFocus`](selection_and_navigation.md) 驱动方向键、首尾键与前缀字符（typeahead）焦点漫游。成员通过 `std::shared_ptr<ToggleGroup>` 持有组，可自由放置在 `Row`、`Column`、`Wrap` 等任意布局容器中。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/toggle_group_dark.png">
  <img alt="ToggleGroup 组件外观预览" src="images/toggle_group_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/toggle_group.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | 无（非场景节点，纯协调对象） |
| 声明式入口 | `widget::ComponentTraits<widget::ToggleGroup>::make(ui)`（不可调用 `ui.make<widget::ToggleGroup>()`） |
| 直接工厂 | `widget::ToggleGroup::create()` |
| 语义角色 | 无（非场景节点，不进入无障碍树；各成员暴露 `semantics::Role::toggle`） |
| 主题配方 | `theme::ToggleGroupRecipe` / `theme::ToggleGroupRecipeRule` / `theme::ResolvedToggleGroupStyle` |

---

## 何时使用

当多个 [`Toggle`](toggle.md) 构成一组关联选项（如文本对齐单选条、粗体/斜体/下划线多选工具栏、视图密度切换器），需要统一管理选中集合与组内键盘漫游时使用 `ToggleGroup`：

| 场景 | 建议 |
| --- | --- |
| 工具栏中的按钮形态单选（可取消或必选）或多选切换组，方向键仅移动焦点 | **本组件**（`ToggleGroup` + [`Toggle`](toggle.md)） |
| 表单里的互斥单选选项（方向键移动焦点时立即切换选中值） | 改用 [`RadioButton` / `RadioGroup`](radio_button.md) |
| 在多个互斥内容面板或视图页间切换 | 改用 [`Tabs`](tabs.md) |
| 若干命令按钮只需统一排列间距，无开关选中态 | 改用 [`ButtonGroup`](button_group.md) |
| 候选项较多、需要折叠收纳为下拉列表 | 改用 [`Select`](select.md) |

---

## 快速开始

### 声明式写法（推荐）

`ToggleGroup` 不是场景节点，因此先通过 `ToggleGroup::create()`（或 `ComponentTraits<ToggleGroup>::make(ui)`）创建共享协调器，再在构造每个 [`Toggle`](toggle.md) 时传入该 `group` 并放进任意布局容器：

```cpp
#include <nandina/widget/toggle.hpp>
#include <nandina/widget/toggle_group.hpp>

auto align_group = widget::ToggleGroup::create();
align_group->set_mode(widget::ToggleGroupMode::single);
align_group->set_orientation(widget::RovingOrientation::horizontal);

ui.connect(align_group->selection_changed(), [](const std::vector<int>& selected) {
    // selected 为当前选中成员的升序注册索引集合（可为空）
});

auto toolbar = ui.row(
    ui.make<widget::Toggle>("左对齐", align_group).treatment(theme::ButtonTreatment::outlined),
    ui.make<widget::Toggle>("居中", align_group).treatment(theme::ButtonTreatment::outlined),
    ui.make<widget::Toggle>("右对齐", align_group).treatment(theme::ButtonTreatment::outlined)
).gap(align_group->resolved_style().metrics.gap);
```

### 直接构造写法

```cpp
auto group = widget::ToggleGroup::create();
group->set_mode(widget::ToggleGroupMode::multiple);
group->set_orientation(widget::RovingOrientation::horizontal);

auto bold = widget::Toggle::create("粗体", group);
auto italic = widget::Toggle::create("斜体", group);
auto underline = widget::Toggle::create("下划线", group);

group->select(0); // 程序化打开「粗体」
```

---

## 常见用法

### 单选必选模式（分段切换器）

默认处于 `ToggleGroupMode::single` 且 `allow_empty == true`（再点已选中项可恢复全未选）。若希望始终保持恰好一项选中（如视图切换「列表 / 网格 / 看板」），关闭 `allow_empty` 并显式调用 `select(0)` 设定初值：

```cpp
auto view_group = widget::ToggleGroup::create();
view_group->set_mode(widget::ToggleGroupMode::single);
view_group->set_allow_empty(false);
view_group->set_orientation(widget::RovingOrientation::horizontal);

auto& active_view = ui.signal<int>(0);
ui.connect(view_group->selection_changed(), [&active_view](const std::vector<int>& indices) {
    if (!indices.empty()) {
        active_view.set(indices.front());
    }
});

auto switcher = ui.row(
    ui.make<widget::Toggle>("列表", view_group).treatment(theme::ButtonTreatment::outlined),
    ui.make<widget::Toggle>("网格", view_group).treatment(theme::ButtonTreatment::outlined),
    ui.make<widget::Toggle>("看板", view_group).treatment(theme::ButtonTreatment::outlined)
).gap(view_group->resolved_style().metrics.gap);

view_group->select(0); // 初值由宿主显式指定
```

### 多选工具栏模式（`ToggleGroupMode::multiple`）

多选模式下每个成员独立开/关，`allow_empty` 不生效，组在每次变化时汇总所有已选索引按注册升序通过 `selection_changed()` 发出：

```cpp
auto format_group = widget::ToggleGroup::create();
format_group->set_mode(widget::ToggleGroupMode::multiple);
format_group->set_orientation(widget::RovingOrientation::horizontal);

auto format_bar = ui.row(
    ui.make<widget::Toggle>("粗体", format_group).treatment(theme::ButtonTreatment::ghost),
    ui.make<widget::Toggle>("斜体", format_group).treatment(theme::ButtonTreatment::ghost),
    ui.make<widget::Toggle>("下划线", format_group).treatment(theme::ButtonTreatment::ghost)
).gap(format_group->resolved_style().metrics.gap);

ui.connect(format_group->selection_changed(), [](const std::vector<int>& active) {
    // active 例如 {0, 2} 表示「粗体」与「下划线」同时开启
});
```

### 消费分组配方绘制可见外框

`ToggleGroup` 默认容器完全透明，且自身不绘制；当宿主希望用统一的外框包裹工具栏时，可通过 `set_override(...)` 定制并读取 `resolved_style()` 交给 [`Surface`](surface.md) 与 `Row`：

```cpp
auto group = widget::ToggleGroup::create();
group->set_orientation(widget::RovingOrientation::horizontal);
group->set_override(theme::ToggleGroupRecipeRule {
    .container_fill = theme::ThemeColor::token(theme::ColorToken::muted),
    .container_border = theme::ThemeColor::token(theme::ColorToken::border),
    .container_border_width = theme::ThemeScalar::token(theme::ScalarToken::border_thin),
    .metrics_gap = theme::ThemeScalar::token(theme::ScalarToken::spacing_xs),
    .metrics_padding_x = theme::ThemeScalar::literal(4.0F),
});

const auto style = group->resolved_style();
auto frame = ui.surface(
    ui.padding(
        foundation::NanInsets::symmetric(style.metrics.padding_x, 4.0F),
        ui.row(
            ui.make<widget::Toggle>("日", group),
            ui.make<widget::Toggle>("周", group),
            ui.make<widget::Toggle>("月", group)
        ).gap(style.metrics.gap)
    )
).box_style(theme::BoxStyle {
    .fill = theme::ThemeColor::literal(style.container.fill),
    .border = theme::ThemeColor::literal(style.container.border),
    .border_width = theme::ThemeScalar::literal(style.container.border_width),
    .radius = theme::ThemeScalar::literal(style.container.radius),
});
```

---

## 外观、变体与状态

`ToggleGroup` 的行为由三个配置维度控制，视觉状态枚举 `theme::ToggleGroupVisualState` 当前仅包含 `normal`（成员按钮的外观仍由各自 [`Toggle`](toggle.md) 的 `tone` / `treatment` / `checked` 决定）：

| 配置项 | 默认值 | 说明 |
| --- | --- | --- |
| `mode`（`ToggleGroupMode`） | `ToggleGroupMode::single` | `single`：至多一个成员选中；`multiple`：成员独立开关，组汇总选中集合 |
| `allow_empty`（`bool`） | `true` | 仅对 `single` 生效：`true` 允许再点已选中项取消为全空；`false` 忽略取消唯一选中项的用户操作 |
| `orientation`（`RovingOrientation`） | `RovingOrientation::vertical` | 委托给内部 `RovingFocus`，控制哪些方向键参与漫游（`vertical` / `horizontal` / `both`） |

| 模式与 `allow_empty` 组合 | 用户激活已选中成员时的行为 |
| --- | --- |
| `single` + `allow_empty = true`（默认） | 取消该成员，选中集合变为 `{}`，触发 `selection_changed({})` 与该成员 `on_change(false)` |
| `single` + `allow_empty = false` | 忽略本次取消请求（no-op），不触发组或成员事件 |
| `multiple` + 任意 `allow_empty` | `allow_empty` 不参与判断，自由翻转该成员状态 |

---

## 结构与槽位

`ToggleGroup` **不是场景节点、没有子槽位**：
- 成员通过构造参数 `Toggle(text, group)` 或 `Toggle::set_group(group)` 注册到组内，注册顺序即逻辑索引顺序、漫游顺序与 `checked_indices()` 排序依据；
- 每个成员持有 `std::shared_ptr<ToggleGroup>`，成员析构或换组时自动调用 `unregister_toggle(this)`，避免悬垂指针；
- 成员的场景树归属与几何布局完全由应用自行通过 `Row` / `Column` / `Wrap` 等容器决定；
- 组内主题刷新由树内成员的 `Toggle::on_theme_changed()` 幂等转发给 `ToggleGroup::on_theme_changed()`；typeahead 超时时钟由当前持焦点的成员在 `Toggle::on_process(dt)` 中转发给 `ToggleGroup::advance_time(dt)`。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 静态工厂 | `ToggleGroup::create()` | 返回 `std::shared_ptr<ToggleGroup>`（推荐） |
| 构造函数 | `ToggleGroup()` | 使用默认主题、单选模式（`single`）、`allow_empty = true`、`orientation = vertical` |
| Traits 入口 | `widget::ComponentTraits<widget::ToggleGroup>::make(const BuildContext& ui)` | 返回 `std::shared_ptr<ToggleGroup>`；因 `ToggleGroup` 非 `scene::NanNode`，无法通过 `ui.make<widget::ToggleGroup>()` 调用 |

### 构建器链式方法（`NodeBuilder`）

`ToggleGroup` 不是场景节点，不提供 `NodeBuilder` 包装；所有配置直接通过 `std::shared_ptr<ToggleGroup>` 实例方法完成。

### 实例方法参考

#### 成员管理

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `register_toggle(Toggle* toggle)` | `void` | 注册成员（通常由 `Toggle` 构造 / `set_group()` 自动调用；重复或 `nullptr` 为 no-op）。`single` 模式下若新成员已为 `checked()`，会静默取消先前其他选中成员，**不触发** `selection_changed()` |
| `unregister_toggle(Toggle* toggle)` | `void` | 注销成员（由 `Toggle` 析构 / `set_group()` 自动调用）并重建焦点索引 |
| `member_count() const` | `std::size_t` | 查询当前已注册成员总数 |
| `index_of(const Toggle* toggle) const` | `int` | 查询成员注册索引；未找到返回 `-1` |

#### 选中模式与状态

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_mode(ToggleGroupMode mode)` / `mode() const` | `void` / `ToggleGroupMode` | 设置或查询选中模式（默认 `single`）。从 `multiple` 切回 `single` 时自动保留注册顺序中的第一个选中项、静默取消其余项；若选中集合实际收敛变化，触发 `selection_changed()` |
| `set_allow_empty(bool allow_empty)` / `allow_empty() const` | `void` / `bool` | 设置或查询 `single` 模式下是否允许取消唯一选中项（默认 `true`）；改为 `false` 不会自动选中首项，初值需由宿主调用 `select()` |
| `checked_indices() const` | `std::vector<int>` | 返回当前全部已选中成员的注册索引集合（严格升序） |
| `select(int index)` | `void` | 程序化选中指定索引成员（越界为 no-op；**不因成员 `disabled()` 而跳过**，便于外部状态还原）。`single` 模式下先静默取消其他成员，内部走 `Toggle::set_checked`（**不触发**单个成员的 `on_change`/`checked_changed`），集合变化时触发 `selection_changed()` |
| `toggle_member(Toggle* toggle)` | `void` | 用户激活入口（由 `Toggle::toggle()` 调用）；`nullptr` 或 `disabled()` 为 no-op；未注册成员退化为独立翻转；已注册成员按 `mode` 与 `allow_empty` 落地，集合变化时触发 `selection_changed()` |
| `selection_changed() const` | `const reactive::Event<std::vector<int>>&` | 选中索引集合变化事件（由 `toggle_member()`、`select()` 或 `set_mode()` 收敛触发），载荷为变化后的升序索引集合 |

#### 键盘漫游与 Typeahead

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_orientation(RovingOrientation orientation)` / `orientation() const` | `void` / `RovingOrientation` | 设置或查询参与漫游的方向键轴（默认 `RovingOrientation::vertical`；水平工具栏务必显式设为 `horizontal`） |
| `handle_key(Toggle* from, const scene::KeyEvent& event)` | `bool` | 真实按键导航入口（由 `Toggle::on_input()` 转发）：按 `orientation` 过滤方向键并处理 `Home`/`End`/`PageUp`/`PageDown`，命中时移动焦点（**不修改选中态**）并返回 `true` |
| `move_focus(Toggle* from, int direction)` | `bool` | 程序化漫游入口（`direction < 0` 上一项、`-1`/`+1`、`0` 返回 `false`），直接调用 `RovingFocus::step()` 跳过禁用成员并循环移动焦点 |
| `handle_text(Toggle* from, const scene::TextInputEvent& event)` | `bool` | 组内 typeahead 入口（由 `Toggle::on_input()` 转发）：按成员 `text()` ASCII 大小写不敏感前缀匹配并移动焦点（不改选中态） |
| `advance_time(float dt)` | `void` | 推进 typeahead 缓冲超时（默认 `0.5F` 秒）；通常由持焦点的成员在 `on_process(dt)` 中自动调用 |
| `typeahead_buffer() const` | `std::string_view` | 查询当前未过期的 typeahead 前缀缓冲 |

#### 主题与配方

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::ToggleGroupRecipeRule rule)` | `void` | 实例级类型化覆盖，主题切换时保留并重新解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（调用后不再跟随全局切换） |
| `visual_state() const` | `theme::ToggleGroupVisualState` | 固定返回 `ToggleGroupVisualState::normal` |
| `resolved_style() const` | `theme::ResolvedToggleGroupStyle` | 解析并返回容器与间距样式（供宿主容器读取使用） |
| `on_theme_changed(const theme::ThemeManager& manager)` | `void` | 刷新组的设计系统快照（由树内 `Toggle` 成员在自身收到主题广播时幂等转发） |

### 辅助类型与枚举

| 类型 | 枚举值 | 说明 |
| --- | --- | --- |
| `widget::ToggleGroupMode` | `single`（默认）、`multiple` | 控制组内至多一项选中还是多项独立开关 |
| `widget::RovingOrientation` | `vertical`（默认）、`horizontal`、`both` | 控制方向键漫游接受的方向轴（定义在 `<nandina/widget/roving_focus.hpp>`） |

---

## 交互行为（键盘、指针与焦点）

组内漫游由共享的 [`RovingFocus`](selection_and_navigation.md) 以 `RovingMovement::focus_only` 模式驱动：

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `ToggleGroup` 自身不占焦点停靠点；按场景树顺序在可聚焦的 `Toggle` 成员间移动 |
| 方向键 | 按 `orientation()` 过滤（`vertical` 仅响应 `Up`/`Down`，`horizontal` 仅响应 `Left`/`Right`，`both` 全响应；支持 repeat）；循环跳过 `disabled()` 成员，**仅移动焦点、不改变 `checked`** |
| `Home` / `End` / `PageUp` / `PageDown` | 跳到首个 / 最后一个非禁用成员并移动焦点（`PageUp`/`PageDown` 等价于 `Home`/`End`），不改变 `checked` |
| 可打印单字符（typeahead） | 在非禁用成员的 `text()` 中做 ASCII 大小写不敏感前缀匹配并移动焦点（重复按同字母在同前缀成员间轮转，失配时自动回退单字符查找，0.5 秒超时清空），不改变 `checked` |
| `Enter` / `Space` / 鼠标点击 | 由当前聚焦或点击的 [`Toggle`](toggle.md) 自身处理，调用 `toggle()` → `group->toggle_member(this)` 按组模式切换选中态 |
| `Escape` | 不处理，交由外层容器 |
| 禁用成员（`disabled == true`） | 每次按键/步进前按实时 `!disabled()` 同步过滤条件，漫游与 typeahead 自动跳过禁用成员 |

---

## 无障碍语义

| 属性 | 值与说明 |
| --- | --- |
| 组自身 | 不进入无障碍语义树（`ToggleGroup` 不是场景节点） |
| 各 `Toggle` 成员 | 各自暴露 `role = semantics::Role::toggle`、`label = text()`、`state.checked = checked()`、`state.focusable = !disabled()`、`actions = activate \| focus`（禁用时 `none`） |
| 模式与集合信息 | 组的 `single`/`multiple` 模式及成员位置目前不会自动生成分组容器语义或 `collection` 信息 |

---

## 主题、配方与实例级定制

配方类型：`theme::ToggleGroupRecipe` / `theme::ToggleGroupRecipeRule` / `theme::ResolvedToggleGroupStyle`（基准由 `default_toggle_group_recipe()` 定义）。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `container.fill` | `transparent(background)` | 分组容器底色（默认透明，无可见外框） |
| `container.border` / `border_width` | 透明 / `0.0F` | 分组容器描边色与线宽 |
| `container.radius` | `ScalarToken::radius_md`（`8.0F`） | 分组容器圆角半径（逻辑 px） |
| `metrics.gap` | `ScalarToken::spacing_xs`（`4.0F`） | 建议成员间距（逻辑 px） |
| `metrics.padding_x` | `0.0F` | 建议水平内边距（逻辑 px） |
| `metrics.min_height` | `0.0F` | 建议最小高度（逻辑 px） |

规则选择器仅包含 `state`（`ToggleGroupVisualState`，当前仅 `normal`）。

### 实例级配方覆盖示例

```cpp
group->set_override(theme::ToggleGroupRecipeRule {
    .container_fill = theme::ThemeColor::token(theme::ColorToken::secondary),
    .container_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_lg),
    .metrics_gap = theme::ThemeScalar::token(theme::ScalarToken::spacing_sm),
    .metrics_padding_x = theme::ThemeScalar::literal(6.0F),
});
```

---

## 最佳实践与常见陷阱

- **横向工具栏务必调用 `set_orientation(RovingOrientation::horizontal)`**：内部 `RovingFocus` 默认方向为 `vertical`，若忘记修改，水平排布的工具栏按左右方向键不会移动焦点。
- **成员注册顺序必须与视觉排布顺序一致**：`RovingFocus` 按成员注册顺序决定索引与前后步进；请按从左到右（或从上到下）的布局顺序构造并注册 `Toggle`。
- **单选必选模式不会自动选中首项**：调用 `set_allow_empty(false)` 只阻止用户把最后一项取消，不会替宿主挑选默认值；请在注册完所有成员后显式调用 `group->select(0)`。
- **区分组事件与成员事件**：`group->selection_changed()` 在用户点击、程序调用 `select()`、以及 `set_mode(single)` 收敛时都会发出；而被单选互斥连带取消的兄弟 `Toggle` 不会触发自身的 `on_change` / `checked_changed()`。

---

## 相关组件

- [`Toggle`](toggle.md) —— 加入 `ToggleGroup` 的两态切换按钮成员
- [`RadioButton` / `RadioGroup`](radio_button.md) —— 方向键同步切换选中值的单选组
- [`ButtonGroup`](button_group.md) —— 仅做排列与间距协调的普通按钮组容器
- [`Tabs`](tabs.md) —— 切换互斥内容面板的标签条
- [`selection_and_navigation`](selection_and_navigation.md) —— `RovingFocus` 漫游与 typeahead 规范

---

## 已知边界

- `ToggleGroup` 不是场景节点：无法使用 `ui.make<widget::ToggleGroup>()`，不自动绘制分组外框（需由宿主消费 `resolved_style()`），也不在无障碍树中生成分组语义节点。
- 组没有自身的 `on_process(dt)` 驱动源：typeahead 超时依赖当前持焦点的 `Toggle` 成员在 `on_process(dt)` 中代为转发 `advance_time(dt)`，且成员失焦时不会主动重置缓冲（依赖 0.5 秒超时或下一次方向键清空）。
- RTL 文本方向下 `horizontal` 左右键极性暂未反转（与 `RovingFocus` 一致）。
