# ContextMenu

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。
> 条目模型与菜单族约束见 [菜单族条目模型](../engineering/menu_model.md)。

<!-- TODO: 一句话说明 ContextMenu（右键 / 菜单键在指针处打开的上下文菜单，包装 DropdownMenu）解决什么问题。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`ContextMenu`） |
| 点击固定按钮展开的锚定菜单 | 改用 [`DropdownMenu`](dropdown_menu.md) |
| 全局键盘搜索执行的命令面板 | 改用 [`CommandPalette`](command_palette.md) |
| 承载任意自定义非菜单内容的浮层 | 改用 [`Popover`](popover.md) |

## 快速开始

<!-- TODO: 最小可运行示例（`ui.make<widget::ContextMenu>(target, items)`）。 -->

```cpp
// TODO
```

## 外观与变体

复用 `MenuItem` 模型（`nandina/widget/menu_item.hpp`）与 `DropdownMenuRecipe`（无独立视觉状态枚举）：

| 枚举 | 可选值与默认 | 说明 |
| --- | --- | --- |
| `MenuItemKind` | `action`（默认）/ `checkbox` / `radio` / `submenu` / `separator` / `label` | 菜单条目类型 |
| `MenuSelectionMode` | `none`（默认）/ `single` / `multiple` | 勾选/单选条目协调模式 |

## 公开 API

头文件：`nandina/widget/context_menu.hpp`（`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `ContextMenu::create(target = nullptr, items = {}, theme = default_theme())` | 工厂入口（内部 `DropdownMenu` 默认 `gap = 2.0F`） |
| `ui.make<ContextMenu>(target = nullptr, items = {})` | 声明式入口（自动注入 `OverlayHost`，通过 `.configure(...)` 绑定回调） |
| `set_target(std::shared_ptr<scene::NanControl>)` / `target()` | 替换或查询被包裹的目标控件（传 `nullptr` 抛 `std::invalid_argument`；替换前自动关闭菜单） |
| `set_items(std::vector<MenuItem>)` / `items()` / `item_count()` | 设置或查询菜单条目列表 |
| `set_selection_mode(MenuSelectionMode)` / `selection_mode()` / `checked_ids()` / `set_checked(id, bool)` | 勾选模式与静默勾选控制（`set_checked` 不做 `single` 模式互斥） |
| `open_at(foundation::NanPoint screen_position)` / `close()` / `is_open()` / `active_index()` | 在屏幕坐标处锚定 `1×1` 矩形弹出菜单（无目标时为 no-op）、关闭及状态查询 |
| `set_max_list_height(float)` / `max_list_height()` | 条目列表视口最大高度（默认 `320.0F`；`0` 只受屏幕可用空间限制；负数/非有限抛 `std::invalid_argument`） |
| `set_placement(OverlayPlacement)` / `set_alignment(OverlayAlignment)` / `set_gap(float)` | 透传内部 `DropdownMenu` 的锚定定位（默认 `bottom/start`、`gap = 2.0F`） |
| `set_disabled(bool)` / `disabled()` | 禁用后拒绝 `open_at`/键盘打开并关闭已打开菜单；语义 `state.disabled` |
| `set_on_select(std::function<void(std::string_view)>)` / `item_selected()` | 选中回调与 `const reactive::Event<std::string>&` |
| `set_on_submenu(std::function<void(std::string_view)>)` / `set_on_close(std::function<void()>)` | 子菜单展开与关闭回调 |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(DropdownMenuRecipeRule)` / `resolved_style()` | 复用 `DropdownMenuRecipe` 主题、实例覆盖与解析样式 |

## 构建器

`ui.make<ContextMenu>(...)` 返回通用 `NodeBuilder`，除 `.configure(...)` 外还支持菜单族简写：
`.on_select(...)`、`.on_submenu(...)`、`.on_close(...)`、`.selection_mode(...)`、
`.checked(id, bool)`、`.max_list_height(float)`、`.placement(...)`、`.alignment(...)`、
`.gap(float)`、`.disabled(bool)`。回调走统一的 owner-release 保护包装。

## 槽位与组合

单目标子控件槽位（`target`）：通过构造参数或 `set_target(...)` 提供（不接受 `nullptr`）。`ContextMenu` 的测量与布局直接委托给 `target`，内部隐藏挂载一个 `DropdownMenu` 负责浮层弹出与条目渲染。

## 事件与绑定

- 选中动作/勾选项：`set_on_select(std::function<void(std::string_view id)>)` 与 `item_selected()`（`const reactive::Event<std::string>&`）。
- 展开子菜单 / 关闭：`set_on_submenu(...)`、`set_on_close(...)`。

<!-- TODO: 补充事件连接与勾选状态读取示例。 -->

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| 指针右键按下（`target` 内） | 在 `on_input_capture` 中捕获并调用 `open_at(screen_pos)` |
| `Menu` 键 / `Shift+F10` | 在 `target->global_bounds().get_bottom_left()` 处打开菜单 |
| Up / Down / Home / End / PageUp / PageDown | 打开时由 `DropdownMenu` 纵向循环漫游（跳过 `separator`/`label`，保留 `disabled` 项可聚焦） |
| Enter / Space / 左键点击条目 | `action` 触发选中并关闭整棵菜单；`checkbox`/`radio` 切换勾选并保持打开；`submenu` 展开子菜单 |
| Right / Left（及悬停） | `Right`/悬停展开子菜单；`Left` 关闭当前子菜单层 |
| Escape / 外部点击 | 由内部 `Popover` / `DismissLayer` 关闭菜单 |
| 字符输入（非空格 ASCII） | 按 `MenuItem::label` 前缀 typeahead 匹配（`0.5F` s 超时） |
| disabled 时 | `ContextMenu` 自身无全局禁用开关；单个 `MenuItem::disabled` 项可聚焦但不可激活 |

## 无障碍语义

- `role`：`semantics::Role::generic`
- `value`：`is_open() ? "expanded" : "collapsed"`
- `state`：`expanded = is_open()`（沿用 `Popover`/`DropdownMenu` 的结构化展开态；内部浮层条目语义由 `DropdownMenu` 提供）
- 条目沿用 `DropdownMenu` 的 `collection`。每个面板从 1 开始计算 `pos_in_set`，`set_size` 包含本层禁用项，跳过分隔线和标题，`level` 为 0。

<!-- TODO: 补充上下文菜单无障碍使用说明。 -->

## 主题与覆盖

无独立 `ContextMenuRecipe`，直接复用 `theme::DropdownMenuRecipe` / `theme::DropdownMenuRecipeRule` / `theme::ResolvedDropdownMenuStyle`（面板外壳来自 `PopoverRecipe`）：

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `item_label` / `item_shortcut` / `group_label` | `foreground` / `muted_foreground` / `muted_foreground`（`TypographyRole::label` 14 px） | 条目文案、快捷键与分组标题 |
| `disabled_label` / `hover_fill` / `focus_fill` / `checked_indicator` / `separator` | `muted_foreground` / `muted` / `accent` / `accent_foreground` / `border` | 交互与分隔颜色 |
| `metrics` | `item_height = 32.0F`、`padding_x/y = 4.0F`、`gap = 4.0F`、`item_radius = 6.0F`、`separator_thickness = 1.0F`、`min_width = 160.0F` | 条目与菜单面板度量 |

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

<!-- TODO: 补充真实踩过的坑（例如 `set_target(nullptr)` 抛 `std::invalid_argument`、`set_checked()` 静默不触发互斥等）。 -->

- <!-- TODO -->

## 相关组件

- [`DropdownMenu`](dropdown_menu.md) —— 点击触发器展开的锚定菜单（底层实现）
- [`Popover`](popover.md) —— 通用锚定非模态浮层容器
- [`CommandPalette`](command_palette.md) —— 键盘优先模态命令搜索面板

## 已知空白

- `MenuItem::icon` 字段已定义，但尚无自定义图标绘制槽位。
- 子菜单 hover 延时/safe-polygon、打开/关闭动画仍不在 1.0 收尾范围。
