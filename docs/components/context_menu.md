# ContextMenu

`ContextMenu` 包裹一个目标控件，在用户右键点击或按下键盘上下文菜单键（`Menu` / `Shift+F10`）时，在指针或目标控件位置弹出操作菜单。它直接复用 [`DropdownMenu`](dropdown_menu.md) 的全部条目模型、选择模式、递归子菜单、视口滚动、安全三角与键盘漫游能力，自身只负责目标槽位、禁用控制与右键/菜单键唤起策略。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/context_menu_dark.png">
  <img alt="ContextMenu 组件外观预览" src="images/context_menu_light.png" width="720">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/context_menu.hpp>`（自动包含 `dropdown_menu.hpp`、`menu_item.hpp`、`overlay_placement.hpp`） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl`（内部持有目标槽位 + 隐藏的 `DropdownMenu`） |
| 声明式入口 | `ui.make<widget::ContextMenu>(target = nullptr, items = {})` |
| 直接工厂 | `widget::ContextMenu::create(target = nullptr, items = {}, theme = theme::default_theme())` |
| 语义角色 | 根节点 `generic`（`state.expanded`、`state.disabled`）；弹出菜单复用 `DropdownMenu` 语义 |
| 主题配方 | 复用 `theme::DropdownMenuRecipe` / `theme::DropdownMenuRecipeRule`（外层面板由 `PopoverRecipe` 负责） |

---

## 何时使用

当某个内容区域（画布、卡片、列表行、文档编辑区）需要右键快捷菜单而非额外占用页面按钮空间时使用 `ContextMenu`。

| 场景 | 建议 |
| --- | --- |
| 在画布、卡片、文件项或表格区域上右键 / 按 `Shift+F10` 弹出上下文操作 | **本组件**（`ContextMenu`） |
| 由固定可见按钮点击展开的锚定操作菜单 | 改用 [`DropdownMenu`](dropdown_menu.md) |
| 全局键盘搜索并执行的命令面板 | 改用 [`CommandPalette`](command_palette.md) |
| 承载任意自定义表单或非菜单内容的锚定浮层 | 改用 [`Popover`](popover.md) |
| 悬停显示的只读说明或可交互预览卡 | 改用 [`Tooltip`](tooltip.md) 或 [`HoverCard`](hover_card.md) |

---

## 快速开始

### 声明式写法（推荐）

将需要响应右键的目标控件作为第一个参数传入 `ui.make<widget::ContextMenu>(...)`，并通过链式方法配置回调和选择模式：

```cpp
#include <nandina/widget/card.hpp>
#include <nandina/widget/context_menu.hpp>
#include <nandina/widget/label.hpp>

auto card = ui.make<widget::Card>()
                .child(ui.make<widget::Label>("在此卡片上右键或按 Shift+F10"))
                .build();

std::vector<widget::MenuItem> items {
    {.id = "copy", .label = "复制", .shortcut = "Ctrl+C"},
    {.id = "duplicate", .label = "创建副本", .shortcut = "Ctrl+D"},
    {.id = "sep", .kind = widget::MenuItemKind::separator},
    {.id = "delete", .label = "删除", .shortcut = "Del"},
};

auto context_menu = ui.make<widget::ContextMenu>(card, std::move(items))
                        .on_select([](std::string_view id) {
                            // 按 id 执行目标区域对应的操作
                        })
                        .build();
```

### 直接构造写法

```cpp
auto target = widget::Label::create("右键目标区域");
auto menu = widget::ContextMenu::create(
    target,
    {
        {.id = "inspect", .label = "检查元素"},
        {.id = "reload", .label = "重新加载"},
    }
);
menu->set_on_select([](std::string_view id) {
    // 处理操作
});
```

---

## 常见用法

### 勾选视图选项与多级子菜单

`ContextMenu` 与 [`DropdownMenu`](dropdown_menu.md) 共享完整的 `MenuItem` 与 `MenuSelectionMode` 能力，包括分组标题、多选/单选勾选与递归子菜单：

```cpp
std::vector<widget::MenuItem> canvas_items {
    {.id = "group_view", .label = "画布视图", .kind = widget::MenuItemKind::label},
    {.id = "snap", .label = "对齐网格", .kind = widget::MenuItemKind::checkbox, .checked = true},
    {.id = "guides", .label = "显示参考线", .kind = widget::MenuItemKind::checkbox},
    {.id = "sep", .kind = widget::MenuItemKind::separator},
    {
        .id = "arrange",
        .label = "排列",
        .kind = widget::MenuItemKind::submenu,
        .children = {
            {.id = "bring_front", .label = "置于顶层"},
            {.id = "send_back", .label = "置于底层"},
        },
    },
};

auto canvas_menu = ui.make<widget::ContextMenu>(canvas_target, std::move(canvas_items))
                       .selection_mode(widget::MenuSelectionMode::multiple)
                       .max_list_height(280.0F)
                       .build();

ui.connect(canvas_menu->item_selected(), [weak = std::weak_ptr<widget::ContextMenu>(canvas_menu)](
                                             const std::string& id
                                         ) {
    if (auto m = weak.lock()) {
        const auto active_flags = m->checked_ids();
        // 同步画布配置
    }
});
```

### 条件禁用上下文菜单

在只读模式或编辑锁定时，可通过 `.disabled(bool)` 或 `ui.bind(...)` 动态禁用右键和键盘唤起；禁用时若菜单已打开会自动关闭：

```cpp
auto& locked = ui.signal<bool>(false);
auto menu = ui.make<widget::ContextMenu>(target, items).build();
ui.bind(menu, &widget::ContextMenu::set_disabled, locked);
```

### 在指定屏幕坐标程序化弹出

对于自定义画布或需要统一右键入口的场景，可以直接调用 `open_at(screen_pos)` 在任意屏幕坐标处弹出：

```cpp
menu->open_at(foundation::NanPoint(320.0F, 180.0F));
```

---

## 条目模型与选择模式

`ContextMenu` 完全复用 [`DropdownMenu`](dropdown_menu.md) 的条目与选择模型（定义于 `<nandina/widget/menu_item.hpp>`，规则见 [菜单族条目模型](../engineering/menu_model.md)）：

| 枚举 | 可选值与默认 | 说明 |
| --- | --- | --- |
| `MenuItemKind` | `action`（默认）/ `checkbox` / `radio` / `submenu` / `separator` / `label` | 条目语义类型；`separator` 与 `label` 不可聚焦 |
| `MenuSelectionMode` | `none`（默认）/ `single` / `multiple` | `none` 仅触发选中事件不改 `checked`；`single` 同层 `radio` 互斥（`checkbox` 独立）；`multiple` 各自独立切换 |

---

## 结构、槽位与定位托管

- **单目标槽位（`target`）**：`ContextMenu` 将全部布局测量与 `local_rect()` 直接委托给 `target`，自身不增加任何视觉边框或额外占位；内部隐藏挂载一个布局矩形为空的 `DropdownMenu` 实例。
- **指针处锚定**：调用 `open_at(pos)` 时，内部构造一个位于 `pos` 的 `1×1` 屏幕坐标锚定矩形，同时保留 `target` 作为浮层父级查找与焦点恢复的宿主。默认 `placement = bottom`、`alignment = start`、`gap = 2.0F`（更贴近鼠标指针，不同于 `Popover` 的 `8.0F`），靠近屏幕边缘时自动翻转和夹取。
- **键盘唤起锚点**：当焦点位于 `target` 子树内并按下 `Menu` 键或 `Shift+F10` 时，菜单锚定在 `target->global_bounds().get_bottom_left()`。
- **列表滚动与子菜单**：默认 `max_list_height = 320.0F`，超出时内部滚动；支持递归子菜单和 280 ms 安全三角轨迹容错。
- **无窗口上下文**：透传至内部 `DropdownMenu` / `Popover` 的树内回退路径（`z_index_hint()` 同步转发），可完成显示、键盘导航与程序化关闭，但不保证全屏外部点击关闭。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::ContextMenu>(std::shared_ptr<Control> target = nullptr, std::vector<MenuItem> items = {})` | 创建 `NodeBuilder<ContextMenu>`，`Control` 为任意 `scene::NanControl` 派生类；自动注入 `ui.theme()` 与 `OverlayHost` |
| 静态工厂 | `ContextMenu::create(std::shared_ptr<scene::NanControl> target = nullptr, std::vector<MenuItem> items = {}, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<ContextMenu>` |
| 构造函数 | `explicit ContextMenu(std::shared_ptr<scene::NanControl> target = nullptr, std::vector<MenuItem> items = {}, theme::NanTheme theme = theme::default_theme())` | 直接构造（内部菜单默认 `gap = 2.0F`） |

### 构建器链式方法（`NodeBuilder<ContextMenu>`）

> 通用布局约束与 `.configure([](widget::ContextMenu& m) { ... })` 同样适用。
> 注意：`set_target(...)`、`set_items(...)`、`set_override(...)`、`set_theme(...)` 无独立链式简写，请通过构造参数、`.configure(...)` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.on_select(handler)` | `std::function<void(std::string_view)>` | 安装作用域守卫的选择回调（`set_on_select`） |
| `.on_submenu(handler)` | `std::function<void(std::string_view)>` | 安装作用域守卫的子菜单激活回调（`set_on_submenu`） |
| `.on_close(handler)` | `std::function<void()>` | 安装作用域守卫的关闭回调（`set_on_close`） |
| `.selection_mode(mode)` | `widget::MenuSelectionMode` | 调用 `set_selection_mode(mode)`（默认 `none`） |
| `.checked(id, value)` | `std::string_view`, `bool` | 调用 `set_checked(id, value)` 静默设置勾选 |
| `.max_list_height(height)` | `float` | 调用 `set_max_list_height(height)`（默认 `320.0F`） |
| `.placement(value)` | `widget::OverlayPlacement` | 调用 `set_placement(value)`（默认 `bottom`） |
| `.alignment(value)` | `widget::OverlayAlignment` | 调用 `set_alignment(value)`（默认 `start`） |
| `.gap(value)` | `float` | 调用 `set_gap(value)`（默认 `2.0F`） |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)`（默认 `false`） |

### 实例方法参考

#### 目标槽位与条目模型

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_target(std::shared_ptr<scene::NanControl> target)` | `ContextMenu&` | 替换被包裹的目标控件（先关闭已打开菜单）；传入 `nullptr` 抛 `std::invalid_argument` |
| `target() const` | `std::shared_ptr<scene::NanControl>` | 返回当前目标控件 |
| `set_items(std::vector<MenuItem> items)` | `void` | 替换菜单条目列表（透传至内部 `DropdownMenu`） |
| `items() const` / `item_count() const` | `const std::vector<MenuItem>&` / `std::size_t` | 查询根层条目列表与数量 |

#### 选择、开关与禁用态

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_selection_mode(MenuSelectionMode mode)` / `selection_mode() const` | `void` / `MenuSelectionMode` | 设置或查询勾选模式（默认 `none`） |
| `checked_ids() const` | `std::vector<std::string>` | 返回根层已勾选的 `checkbox`/`radio` 条目 id |
| `set_checked(std::string_view id, bool checked)` | `bool` | 静默设置根层指定可勾选项的状态（不触发事件、不做 `single` 互斥） |
| `open_at(foundation::NanPoint screen_position)` | `void` | 在屏幕坐标处以 `1×1` 锚点弹出菜单；禁用或无 `target` 时为安全 no-op |
| `close()` | `void` | 关闭已打开菜单（执行期间自保活） |
| `is_open() const` / `active_index() const` | `bool` / `int` | 查询展开态与当前高亮项下标（`-1` 表示无） |
| `set_disabled(bool disabled)` / `disabled() const noexcept` | `void` / `bool` | 禁用或启用上下文菜单；禁用后拒绝右键/键盘/`open_at` 唤起并立即关闭已打开菜单 |

#### 定位与视口高度

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_max_list_height(float height)` / `max_list_height() const noexcept` | `void` / `float` | 列表视口最大高度（默认 `320.0F`；`0.0F` 不设额外上限；负数或非有限抛 `std::invalid_argument`） |
| `set_placement(OverlayPlacement placement)` | `void` | 首选停靠方向（默认 `bottom`） |
| `set_alignment(OverlayAlignment alignment)` | `void` | 交叉轴对齐方式（默认 `start`） |
| `set_gap(float gap)` | `void` | 与 `1×1` 锚点之间的间距（默认 `2.0F`；负数或非有限抛 `std::invalid_argument`） |

#### 事件回调

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_select(std::function<void(std::string_view id)> callback)` | `void` | 用户激活条目时回调 leaf id（owner-release 安全） |
| `item_selected() const` | `const reactive::Event<std::string>&` | 同一次激活发出的多播响应式事件 |
| `set_on_submenu(std::function<void(std::string_view id)> callback)` | `void` | 子菜单被显式激活时回调 leaf id |
| `set_on_close(std::function<void()> callback)` | `void` | 菜单关闭后触发（owner-release 安全） |

#### 主题与覆盖

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::DropdownMenuRecipeRule rule)` | `void` | 实例级增量覆盖条目列表样式 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题覆盖（不再跟随全局切换） |
| `resolved_style() const` | `theme::ResolvedDropdownMenuStyle` | 返回解析后的条目列表样式 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| 指针右键按下（`target` 区域内） | 在 `on_input_capture` 中捕获、消费事件并在指针屏幕坐标处调用 `open_at(screen_pos)` |
| `Menu` 键 / `Shift+F10`（焦点在 `target` 子树内） | 在 `on_input_capture` 中捕获、消费事件并在 `target->global_bounds().get_bottom_left()` 处弹出菜单 |
| `Up` / `Down` / `Home` / `End` / `PageUp` / `PageDown` | 打开后由内部 `DropdownMenu` 纵向漫游与翻页，跳过 `separator`/`label`，保留 `disabled` 项可聚焦 |
| `Enter` / `Space` / 左键点击条目 | `action` 触发选中并关闭整树；`checkbox`/`radio` 切换勾选并保持打开；`submenu` 展开子菜单 |
| `Right` / `Left` / 悬停子菜单 | `Right` 或悬停展开子菜单（含 280 ms 安全三角容错）；`Left` 返回父层 |
| 字符输入（typeahead） | 按 `MenuItem::label` 前缀大小写不敏感匹配（`0.5F` 秒超时，不匹配 `shortcut`） |
| `Escape` / 点击外部 | 关闭整棵菜单并把焦点恢复回原处（兜底回 `target`） |
| 禁用态（`disabled() == true`） | 忽略右键、`Menu`/`Shift+F10` 与 `open_at()`；单条 `MenuItem::disabled` 项可聚焦但不可激活 |

---

## 无障碍语义

| 节点 | 属性与说明 |
| --- | --- |
| `ContextMenu` 根 | `role = semantics::Role::generic`，`value = is_open() ? "expanded" : "collapsed"`，`state = {disabled = disabled(), expanded = is_open()}` |
| 弹出菜单与条目 | 完整复用 [`DropdownMenu`](dropdown_menu.md) 的语义树：表面 `menu`，条目 `menu_item` / `menu_item_checkbox` / `menu_item_radio` / `separator` / `static_text`；按层从 1 开始的 `collection.pos_in_set` / `set_size`（包含禁用项、跳过分隔线和标题，`level = 0`），条目行支持 `on_semantics_action(Action::activate)` |

> 无障碍建议：如需让键盘用户也能触达上下文菜单，请确保 `target` 内部至少包含一个可聚焦控件（如可聚焦卡片、按钮或输入区域），以便用户聚焦后通过 `Shift+F10` 或 `Menu` 键打开菜单。

---

## 主题、配方与实例级定制

`ContextMenu` 无独立配方类型，直接复用 `theme::DropdownMenuRecipe` / `theme::DropdownMenuRecipeRule`（条目样式与默认值详见 [`DropdownMenu`](dropdown_menu.md)），面板外壳由 `theme::PopoverRecipe` 负责：

| 配方分组 | 默认值摘要 | 说明 |
| --- | --- | --- |
| 文本排版 | `item_label`（`foreground`）、`item_shortcut` / `group_label`（`muted_foreground`），均为 `TypographyRole::label`（14 px） | 常规条目、快捷键与分组标题 |
| 状态与分隔色 | `disabled_label`（`muted_foreground`）、`hover_fill`（`muted`）、`focus_fill`（`accent`）、`checked_indicator`（`accent_foreground`）、`separator`（`border`） | 悬停/键盘高亮、勾选与分隔线 |
| 度量 | `item_height = 32.0F`、`padding_x/y = spacing_xs`（4 px）、`gap = 4.0F`、`item_radius = radius_sm`（6 px）、`separator_thickness = border_thin`（1 px）、`min_width = 160.0F` | 条目与列表尺寸 |

### 实例级配方覆盖示例

```cpp
context_menu->set_override(theme::DropdownMenuRecipeRule {
    .metrics_item_height = theme::ThemeScalar::literal(34.0F),
    .metrics_min_width = theme::ThemeScalar::literal(192.0F),
});
```

---

## 最佳实践与常见陷阱

- **`set_target(nullptr)` 会抛 `std::invalid_argument`**：如果构造时暂未传入 `target`，`open_at()` 会安全跳过；但一旦通过 `set_target(...)` 设置或替换目标，必须传入非空指针。
- **右键点击会被 `ContextMenu` 消费**：`on_input_capture` 会在捕获阶段消费鼠标右键按下事件并弹出菜单，因此 `target` 内部的普通右键处理不会同时触发。
- **`set_checked()` 是静默同步且不做互斥**：与 `DropdownMenu` 一致，`set_checked()` 不会触发 `on_select` 也不会清理同层其他 `radio` 项。
- **回调避免强捕获自身 `shared_ptr<ContextMenu>`**：需在回调内查询 `checked_ids()` 或更新 `set_items()` 时请捕获 `std::weak_ptr<ContextMenu>`。

---

## 相关组件

- [`DropdownMenu`](dropdown_menu.md) —— 点击触发器展开的锚定菜单（`ContextMenu` 的底层实现）
- [`Popover`](popover.md) —— 通用非模态锚定浮层容器
- [`CommandPalette`](command_palette.md) —— 全局键盘优先的模态命令搜索面板
- [`PointerArea`](pointer_and_gesture_areas.md) —— 为任意区域补充自定义指针交互

---

## 已知边界

- 继承 `DropdownMenu` 的菜单层边界：`MenuItem::icon` 暂未渲染；暂未提供自定义子菜单打开前悬停延时与开关过渡动画；事件参数为 leaf id。
- 仅在 `target` 存在有效屏幕边界时支持 `Menu` / `Shift+F10` 键盘唤起。
- 无 `placement()` / `alignment()` / `gap()` 查询 getter（仅提供 setter）。
