# DropdownMenu

`DropdownMenu` 是锚定在触发控件旁的操作菜单。它组合 [`Popover`](popover.md) 完成浮层托管、锚点定位、翻转夹取与外部关闭，并在内容层基于共享的 `MenuItem` 模型提供动作条目、多选勾选项、单选项、递归子菜单、分组标题、分隔线、快捷键提示、视口滚动与键盘漫游。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/dropdown_menu_dark.png">
  <img alt="DropdownMenu 组件外观预览" src="images/dropdown_menu_light.png" width="720">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/dropdown_menu.hpp>`（自动包含 `menu_item.hpp` 与 `overlay_placement.hpp`） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl`（内部组合 `Popover` + `MenuSurface`） |
| 声明式入口 | `ui.make<widget::DropdownMenu>(trigger = nullptr, items = {})` |
| 直接工厂 | `widget::DropdownMenu::create(trigger = nullptr, items = {}, theme = theme::default_theme())` |
| 语义角色 | 根节点 `generic`（`state.expanded`）；浮层表面 `menu`；条目 `menu_item` / `menu_item_checkbox` / `menu_item_radio` |
| 主题配方 | `theme::DropdownMenuRecipe` / `theme::DropdownMenuRecipeRule` / `theme::ResolvedDropdownMenuStyle`（外层面板由 `PopoverRecipe` 负责） |

---

## 何时使用

当需要从按钮或工具栏触发一组临时命令、嵌套子菜单或勾选/单选视图选项时使用 `DropdownMenu`。

| 场景 | 建议 |
| --- | --- |
| 点击触发按钮展开命令列表、分组操作或二级子菜单 | **本组件**（`DropdownMenu`） |
| 右键或菜单键在指针位置打开上下文操作菜单 | 改用 [`ContextMenu`](context_menu.md) |
| 从固定候选列表中选择一个表单值并回显在输入框上 | 改用 [`Select`](select.md) |
| 需要边输入边筛选候选项 | 改用 [`Combobox`](combobox.md) |
| 全局键盘优先的模态命令搜索与执行 | 改用 [`CommandPalette`](command_palette.md) |
| 展示任意自定义表单或复杂非菜单内容 | 改用 [`Popover`](popover.md) |
| 页面上持续可见的并列切换或操作栏 | 改用 [`Tabs`](tabs.md) 或 [`ButtonGroup`](button_group.md) |

---

## 快速开始

### 声明式写法（推荐）

`ui.make<widget::DropdownMenu>(...)` 会自动注入当前主题和窗口级 `OverlayHost`，并通过 `NodeBuilder` 链式方法安装带作用域守卫的回调：

```cpp
#include <nandina/widget/button.hpp>
#include <nandina/widget/dropdown_menu.hpp>

std::vector<widget::MenuItem> items {
    {.id = "new", .label = "新建", .shortcut = "Ctrl+N"},
    {.id = "open", .label = "打开…", .shortcut = "Ctrl+O"},
    {.id = "sep_1", .kind = widget::MenuItemKind::separator},
    {
        .id = "export",
        .label = "导出为",
        .kind = widget::MenuItemKind::submenu,
        .children = {
            {.id = "export_pdf", .label = "PDF 文档"},
            {.id = "export_png", .label = "PNG 图像"},
        },
    },
};

auto menu = ui.make<widget::DropdownMenu>(
                ui.make<widget::Button>("文件").build(),
                std::move(items)
            )
                .on_select([](std::string_view id) {
                    // 按激活条目的 leaf id 分发命令
                })
                .build();
```

### 直接构造写法

```cpp
auto trigger = widget::Button::create("更多");
auto menu = widget::DropdownMenu::create(
    trigger,
    {
        {.id = "rename", .label = "重命名"},
        {.id = "delete", .label = "删除"},
    }
);
menu->set_on_select([](std::string_view id) {
    // 处理命令
});
```

---

## 常见用法

### 多选勾选与单选分组（`MenuSelectionMode`）

设置 `selection_mode` 后，`checkbox` 与 `radio` 条目在用户点击或按 `Enter` / `Space` 激活后会保持菜单打开，方便连续调整多项设置：

```cpp
std::vector<widget::MenuItem> view_items {
    {.id = "group_panel", .label = "显示选项", .kind = widget::MenuItemKind::label},
    {.id = "grid", .label = "显示网格", .kind = widget::MenuItemKind::checkbox, .checked = true},
    {.id = "rulers", .label = "显示标尺", .kind = widget::MenuItemKind::checkbox},
    {.id = "sep", .kind = widget::MenuItemKind::separator},
    {.id = "group_density", .label = "密度", .kind = widget::MenuItemKind::label},
    {.id = "compact", .label = "紧凑", .kind = widget::MenuItemKind::radio},
    {.id = "comfortable", .label = "舒适", .kind = widget::MenuItemKind::radio, .checked = true},
};

auto view_menu = ui.make<widget::DropdownMenu>(
                     ui.make<widget::Button>("视图").build(),
                     std::move(view_items)
                 )
                     .selection_mode(widget::MenuSelectionMode::single)
                     .build();

// 需要读回 checked_ids() 时务必通过 weak_ptr 避免引用环
view_menu->set_on_select([weak = std::weak_ptr<widget::DropdownMenu>(view_menu)](std::string_view id) {
    if (auto m = weak.lock()) {
        const auto selected = m->checked_ids();
        // 根据 id 和 selected 同步视图状态
    }
});
```

> 说明：`MenuSelectionMode::single` 仅对同层的 `radio` 项执行互斥清理，同层中的 `checkbox` 仍可独立切换。

### 响应式事件监听与子菜单显式激活

除单回调 `on_select` 外，还可通过 `item_selected()` 连接多个监听者，或监听 `on_submenu` 响应显式展开的子菜单：

```cpp
auto menu = ui.make<widget::DropdownMenu>(trigger, items)
                .on_submenu([](std::string_view submenu_id) {
                    // 仅键盘 Enter/Space/Right 或点击展开子菜单时触发；单纯悬停不触发
                })
                .on_close([] {
                    // 整棵菜单关闭后触发
                })
                .build();

ui.connect(menu->item_selected(), [](const std::string& id) {
    // 多播响应式订阅
});
```

### 长列表滚动与定位控制

当菜单条目较多时，通过 `.max_list_height(...)` 限制可视列表高度，超出部分在面板内滚动（支持鼠标滚轮与键盘自动滚入视口）：

```cpp
auto long_menu = ui.make<widget::DropdownMenu>(trigger, many_items)
                     .placement(widget::OverlayPlacement::bottom)
                     .alignment(widget::OverlayAlignment::end)
                     .gap(6.0F)
                     .max_list_height(240.0F)
                     .build();
```

---

## 条目模型与选择模式

### `MenuItem` 共享模型

`MenuItem`（`<nandina/widget/menu_item.hpp>`）是菜单族共享的纯值类型（完整契约见 [菜单族条目模型](../engineering/menu_model.md)）：

| 字段 | 类型与默认 | 说明 |
| --- | --- | --- |
| `id` | `std::string` | 同一层内稳定且唯一的身份标识，也是事件参数；跨层共用集中回调时建议保持整树唯一 |
| `label` | `std::string` | 展示文本与 typeahead 前缀匹配文本 |
| `shortcut` | `std::string` | 仅供右对齐展示的快捷键提示（如 `"Ctrl+N"`），**不参与** typeahead 匹配 |
| `icon` | `std::string` | 可选资源名；当前 `DropdownMenu` 尚未绘制图标 |
| `kind` | `MenuItemKind::action` | `action` / `checkbox` / `radio` / `submenu` / `separator` / `label` |
| `disabled` | `false` | 禁用条目仍可被方向键漫游与读屏发现，但不可激活 |
| `checked` | `false` | `checkbox` / `radio` 勾选状态的唯一事实来源 |
| `children` | `std::vector<MenuItem>` | `kind == MenuItemKind::submenu` 时的递归子条目 |

`separator` 和 `label` 属于结构条目，不参与键盘漫游与 typeahead。

### 选择模式（`MenuSelectionMode`）

| 枚举值 | 默认 | 行为 |
| --- | --- | --- |
| `MenuSelectionMode::none` | 是 | 纯动作菜单：激活 `checkbox`/`radio` 仍会触发 `on_select` 和 `item_selected()`，但不修改 `checked` |
| `MenuSelectionMode::single` | 否 | 选中一个 `radio` 时清除**同层**其他 `radio`；同层 `checkbox` 独立切换不受影响 |
| `MenuSelectionMode::multiple` | 否 | `checkbox` 与 `radio` 各自独立切换 |

- 切换 `selection_mode` 不会回溯清理已有的 `checked` 标记，且会自动同步给后续或已打开的子菜单。
- `set_checked(id, bool)` 是静默的程序同步入口：**不触发** `on_select` / `item_selected()`，也**不执行** `single` 互斥清理。
- 子菜单内由用户触发的 `checkbox` / `radio` 状态变更会自动写回根 `items()` 对应的 `children`。

---

## 结构、槽位与定位托管

- **触发器槽位**：内部组合一个 [`Popover`](popover.md)，触发控件挂载在 `Popover` 下并留在原布局中，决定 `DropdownMenu` 的尺寸与锚点。
- **菜单表面与滚动**：条目列表由内部 `MenuSurface` 渲染并作为 `Popover` 的内容。默认 `max_list_height = 320.0F`（设为 `0.0F` 表示仅受锚点与窗口可用空间限制）。面板高度按锚点上下可用空间与上限夹取，超出时在面板内裁剪滚动；父列表滚动会自动关闭已打开的子菜单（树遍历期延迟至安全提交点）。
- **递归子菜单**：子菜单默认以 `OverlayPlacement::right`、`OverlayAlignment::start`、`gap = 4.0F` 锚定在对应父条目行旁，靠近视口右缘时水平翻转，并开启外侧指针透传（`pointer_passthrough_outside`）使指针移回父菜单时无需二次点击。子菜单自动继承当前层的运行时主题快照、配方覆盖、选择模式与 `max_list_height`。
- **动态替换条目**：在菜单打开时调用 `set_items(...)` 会先关闭子菜单，并在安全的场景树提交点重建条目节点、重新测量面板并重置高亮与焦点。
- **无窗口上下文**：底层复用 `Popover` 的树内回退路径（`z_index_hint()` 透传自 `Popover`），保证基本展示、键盘漫游与程序关闭，但不提供全屏范围的点击外部关闭。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::DropdownMenu>(std::shared_ptr<Control> trigger = nullptr, std::vector<MenuItem> items = {})` | 创建 `NodeBuilder<DropdownMenu>`；自动注入 `ui.theme()` 与 `OverlayHost` |
| 静态工厂 | `DropdownMenu::create(std::shared_ptr<scene::NanControl> trigger = nullptr, std::vector<MenuItem> items = {}, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<DropdownMenu>` |
| 构造函数 | `explicit DropdownMenu(std::shared_ptr<scene::NanControl> trigger = nullptr, std::vector<MenuItem> items = {}, theme::NanTheme theme = theme::default_theme())` | 直接构造 |

### 构建器链式方法（`NodeBuilder<DropdownMenu>`）

> 通用布局约束与 `.configure([](widget::DropdownMenu& m) { ... })` 同样适用。
> 注意：`set_trigger(...)`、`set_items(...)`、`set_override(...)`、`set_theme(...)` 无独立链式简写，请通过构造参数、`.configure(...)` 或实例指针调用。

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
| `.gap(value)` | `float` | 调用 `set_gap(value)`（默认 `8.0F`） |

### 实例方法参考

#### 触发器与条目模型

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_trigger(std::shared_ptr<scene::NanControl> trigger)` | `DropdownMenu&` | 替换触发控件（透传至 `Popover::set_trigger`，传 `nullptr` 抛 `std::runtime_error`） |
| `trigger() const` | `std::shared_ptr<scene::NanControl>` | 返回当前触发控件 |
| `set_items(std::vector<MenuItem> items)` | `void` | 替换根层条目；打开时自动关闭子菜单并在安全提交点重建表面与重新测量 |
| `items() const` / `item_count() const` | `const std::vector<MenuItem>&` / `std::size_t` | 查询根层条目列表与数量 |

#### 选择与状态控制

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_selection_mode(MenuSelectionMode mode)` / `selection_mode() const` | `void` / `MenuSelectionMode` | 设置或查询勾选模式（默认 `none`）；不回溯清理已有勾选 |
| `checked_ids() const` | `std::vector<std::string>` | 按条目顺序返回根层当前已勾选的 `checkbox`/`radio` 条目 id |
| `set_checked(std::string_view id, bool checked)` | `bool` | 静默设置根层指定可勾选项的状态（不触发事件、不做 `single` 互斥）；找不到或非可勾选项返回 `false` |
| `open()` / `close()` / `toggle()` | `void` | 幂等展开、收起或切换菜单；每次打开复位滚动、清空 typeahead 并高亮首个可聚焦项 |
| `is_open() const` | `bool` | 查询根菜单是否处于展开态 |
| `active_index() const` | `int` | 返回当前高亮项在 `items()` 中的下标；无可用可聚焦项时为 `-1` |

#### 定位与视口高度

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_placement(OverlayPlacement placement)` | `void` | 转发给内部 `Popover`（默认 `bottom`） |
| `set_alignment(OverlayAlignment alignment)` | `void` | 转发给内部 `Popover`（默认 `start`） |
| `set_gap(float gap)` | `void` | 转发给内部 `Popover`（默认 `8.0F`；负数或非有限抛 `std::invalid_argument`） |
| `set_max_list_height(float height)` / `max_list_height() const noexcept` | `void` / `float` | 设置或查询列表视口最大高度（默认 `320.0F`；`0.0F` 不设额外上限；负数或非有限抛 `std::invalid_argument`） |

#### 事件回调

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_select(std::function<void(std::string_view id)> callback)` | `void` | 用户激活 `action` / `checkbox` / `radio` 时以 leaf id 回调；执行期间自保活并保护根菜单，允许回调内释放控件 |
| `item_selected() const` | `const reactive::Event<std::string>&` | 同一次激活发出的多播响应式事件（在 `on_select` 之后触发） |
| `set_on_submenu(std::function<void(std::string_view id)> callback)` | `void` | 用户经 `Enter`/`Space`/`Right` 或点击激活 `submenu` 时以 leaf id 回调；单纯悬停展开不触发 |
| `set_on_close(std::function<void()> callback)` | `void` | 菜单关闭后触发（含程序关闭、`Escape`、外部点击与动作条目关闭）；支持在回调中释放最后一个外部引用 |

#### 主题与覆盖

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::DropdownMenuRecipeRule rule)` | `void` | 增量覆盖条目列表样式与度量，并自动同步给已创建的子菜单 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题覆盖（同时下发给内部 `Popover` 与子菜单，不再跟随全局切换） |
| `resolved_style() const` | `theme::ResolvedDropdownMenuStyle` | 返回当前解析后的条目列表样式 |

---

## 交互行为（键盘、指针与焦点）

菜单打开后，键盘焦点落在 `MenuSurface` 容器自身；各条目行通过 `active_index` 表达键盘高亮，方向键漫游**不会**隐式修改 `checked`。

| 输入 | 行为 |
| --- | --- |
| 左键单击触发器 / 触发器聚焦按 `Enter`、`Space` | 打开或关闭菜单 |
| `Up` / `Down` | 在可聚焦条目间循环移动高亮，跳过 `separator` 和 `label`（含 `disabled` 项），自动滚入视口并清除鼠标悬停态 |
| `Home` / `End` | 跳到首个或最后一个可聚焦条目（首项连带展示前导分组标题与顶部内边距） |
| `PageUp` / `PageDown` | 按列表视口高度（约一屏高度）翻页移动高亮，不环绕，始终落在可聚焦项上；列表未溢出时直接跳首/尾 |
| 文本输入（typeahead） | 按 `MenuItem::label` 前缀做大小写不敏感匹配（`0.5F` 秒超时，忽略 `shortcut`） |
| `Enter` / `Space`（初次按下）/ 左键点击条目 | 激活当前或点击的条目：`action` 触发选中并关闭整棵菜单；`checkbox`/`radio` 按 `selection_mode` 切换并保持打开；`submenu` 展开子菜单并回调 `on_submenu`；`disabled` 项为 no-op |
| `Right` | 当前项为可用且非空的 `submenu` 时展开并进入子菜单（并触发 `on_submenu`） |
| `Left` | 在子菜单中关闭当前层并把焦点还给父菜单 |
| `Escape` | 在子菜单中返回父层；在根层中关闭整棵菜单并恢复触发器焦点 |
| 点击外部 | 关闭整棵菜单并恢复触发器焦点 |
| 鼠标滚轮 | 在列表内以单行高度步进滚动并消费事件；父列表滚动会关闭已打开的子菜单 |
| 鼠标悬停与子菜单安全三角 | 移动高亮，进入可用 `submenu` 行时立即展开子层。若子菜单已打开，指针从触发父行沿**安全三角**（当前起点到子菜单面板近侧上下角）斜向移向子菜单面板时，在 **280 ms** 宽限期（由 `on_process(dt)` 驱动）内暂缓切换/关闭；继续朝子菜单推进会重置宽限计时，离开安全三角、明显反向回撤（> 2 px）、宽限超时、点击条目或触发键盘输入时立即提交切换或关闭 |

---

## 无障碍语义

| 节点 | `role` | 关键属性与行为 |
| --- | --- | --- |
| `DropdownMenu` 根 | `semantics::Role::generic` | `value = is_open() ? "expanded" : "collapsed"`，`state.expanded = is_open()` |
| `MenuSurface` 表面 | `semantics::Role::menu` | `label = "menu"`，`state.focusable = true`，`state.focused`，`actions = Action::focus` |
| `action` / `submenu` 行 | `semantics::Role::menu_item` | `label = item.label`，`hint = item.shortcut`，`state.focused = highlighted`，`state.disabled`，非禁用声明 `Action::activate` |
| `checkbox` 行 | `semantics::Role::menu_item_checkbox` | 同上，额外暴露 `state.checked` |
| `radio` 行 | `semantics::Role::menu_item_radio` | 同上，额外暴露 `state.checked` |
| `separator` 行 | `semantics::Role::separator` | 不可聚焦，无动作，`collection` 全零 |
| `label` 分组标题 | `semantics::Role::static_text` | `label = item.label`，不可聚焦，无动作，`collection` 全零 |

- **集合编号（`collection`）**：每个菜单表面独立编号。`menu_item`、`menu_item_checkbox`、`menu_item_radio` 共用从 `1` 开始的 `collection.pos_in_set` 与本层总数 `collection.set_size`（**包含**禁用项，跳过分隔线和分组标题）；子菜单重新从 `1` 开始计数，各层 `collection.level` 均为 `0`。
- **语义动作**：条目行覆写 `on_semantics_action(Action::activate)`，复用与指针/键盘相同的自保活激活路径（动作关闭整树 / 勾选切换 / 子菜单展开）。

---

## 主题、配方与实例级定制

外层面板（背景、边框、圆角、面板内边距）由 `PopoverRecipe` 控制；`DropdownMenuRecipe`（`default_dropdown_menu_recipe()`）专责内部条目列表：

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `item_label` | `foreground` / `typography_role_label`（14 px） / `TypographyRole::label` | 常规条目文本 |
| `item_shortcut` | `muted_foreground` / `typography_role_label`（14 px） / `TypographyRole::label` | 右侧快捷键提示文本 |
| `group_label` | `muted_foreground` / `typography_role_label`（14 px） / `TypographyRole::label` | 分组标题文本 |
| `disabled_label` | `ColorToken::muted_foreground` | 禁用条目文本色 |
| `hover_fill` | `ColorToken::muted` | 指针悬停行背景（指针悬停时优先于 `focus_fill`） |
| `focus_fill` | `ColorToken::accent` | 键盘高亮行背景 |
| `checked_indicator` | `ColorToken::accent_foreground` | 对勾 / 单选圆点颜色 |
| `separator` | `ColorToken::border` | 分隔线颜色 |
| `metrics.item_height` | `32.0F` | 单个条目行高（逻辑 px） |
| `metrics.padding_x` / `padding_y` | `ScalarToken::spacing_xs`（4 px） | 条目列表水平 / 垂直内边距 |
| `metrics.gap` | `4.0F` | 分隔线上下留白（逻辑 px） |
| `metrics.item_radius` | `ScalarToken::radius_sm`（6 px） | 高亮条目背景圆角 |
| `metrics.separator_thickness` | `ScalarToken::border_thin`（1 px） | 分隔线厚度 |
| `metrics.min_width` | `160.0F` | 列表最小宽度（逻辑 px） |

### 实例级配方覆盖示例

```cpp
menu->set_override(theme::DropdownMenuRecipeRule {
    .metrics_item_height = theme::ThemeScalar::literal(36.0F),
    .metrics_min_width = theme::ThemeScalar::literal(200.0F),
    .metrics_item_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_md),
});
```

---

## 最佳实践与常见陷阱

- **回调内切勿强捕获自身 `shared_ptr<DropdownMenu>`**：`DropdownMenu` 持有 `on_select` / `on_submenu` / `on_close` 闭包；若需在回调中读取 `checked_ids()` 或调用 `set_items()`，务必捕获 `std::weak_ptr<DropdownMenu>`。
- **跨层子菜单请保持条目 `id` 全局唯一**：`on_select`、`item_selected()` 与 `on_submenu` 只传递被激活条目的 leaf id，不携带父级路径；若多层共用同一回调，建议用带前缀的命名（如 `"export.pdf"`）。
- **`set_checked()` 只作用于根层且静默**：它不触发回调，也不清理同层其他 `radio` 项；需要初始化单选组时请确保传入的 `MenuItem` 数据本身互斥。
- **禁用状态写在触发器或条目上**：`DropdownMenu` 本身不提供 `set_disabled()`；禁用整份菜单请直接禁用触发控件，禁用个别命令请设置 `MenuItem::disabled = true`。

---

## 相关组件

- [`Popover`](popover.md) —— 底层锚定浮层容器，适合承载任意非菜单内容
- [`ContextMenu`](context_menu.md) —— 包装 `DropdownMenu` 的右键 / 菜单键上下文菜单
- [`Select`](select.md) —— 固定选项的表单单选下拉框
- [`Combobox`](combobox.md) —— 带输入过滤的可搜索下拉选择器
- [`CommandPalette`](command_palette.md) —— 全局键盘优先的模态命令搜索面板
- [`selection_and_navigation.md`](selection_and_navigation.md) —— 选择类组件共享的键盘漫游与 typeahead 规范

---

## 已知边界

- `MenuItem::icon` 已纳入共享模型，但 `DropdownMenu` 暂未渲染条目图标。
- 子菜单悬停即展开（已内置 280 ms 安全三角轨迹容错），暂未提供自定义的“悬停打开前延时”配置项。
- 选择回调仅提供 leaf id，尚未提供完整路径数组事件。
- 暂未提供菜单打开/关闭与子菜单切换过渡动画。
- 无 `placement()` / `alignment()` / `gap()` 查询 getter（仅提供对应 setter 转发给内部 `Popover`）。
