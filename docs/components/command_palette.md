# CommandPalette

`CommandPalette` 是键盘优先的模态命令启动器（典型入口为 `Ctrl+K` / `Cmd+K`）。它把应用内分散的命令收敛到一个带实时筛选的居中靠上面板中，让用户无需离开键盘即可搜索、定位并执行命令；同时复用菜单族共享的 `MenuItem` 模型与 `MenuSelection` 勾选规则。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/command_palette_dark.png">
  <img alt="CommandPalette 组件外观预览" src="images/command_palette_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/command_palette.hpp>`（自动包含 `menu_item.hpp`） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl`（内部组合 `DismissLayer → FocusScope → Shell → Panel { TextField, ResultSurface }`） |
| 声明式入口 | `ui.make<widget::CommandPalette>(items = {}, placeholder = {})` |
| 直接工厂 | `widget::CommandPalette::create(items = {}, placeholder = {}, theme = theme::default_theme())` |
| 语义角色 | 浮层面板 `dialog`（`label = "命令面板"`）；结果列表 `list`；条目 `list_item` / `checkbox` / `radio` |
| 主题配方 | `theme::CommandPaletteRecipe` / `theme::CommandPaletteRecipeRule` / `theme::ResolvedCommandPaletteStyle` |

---

## 何时使用

当应用拥有较多跨页面命令、快捷导航或设置切换，希望提供统一的“输入关键字 → 回车即执行”入口时使用 `CommandPalette`。

| 场景 | 建议 |
| --- | --- |
| 全局命令启动器、快捷跳转、键盘搜索执行动作或切换偏好 | **本组件**（`CommandPalette`） |
| 附着在特定按钮旁的少数固定命令或层级子菜单 | 改用 [`DropdownMenu`](dropdown_menu.md) |
| 右键目标区域弹出的局部上下文操作 | 改用 [`ContextMenu`](context_menu.md) |
| 在表单输入框里边搜边选一个**数据值**（而非执行命令） | 改用 [`Combobox`](combobox.md) |
| 需要用户确认危险操作或填写结构化表单 | 改用 [`Dialog`](dialog.md) 或 [`AlertDialog`](alert_dialog.md) |

---

## 快速开始

### 声明式写法（推荐）

`CommandPalette` 不依赖触发控件，将它挂入页面（浮层模式下自身占位为 `0×0` 且不可见），再由应用按键或按钮调用 `open()` / `toggle()` 唤起：

```cpp
#include <nandina/widget/button.hpp>
#include <nandina/widget/command_palette.hpp>

auto palette = ui.make<widget::CommandPalette>(
                   std::vector<widget::MenuItem> {
                       {.id = "group.file", .label = "文件", .kind = widget::MenuItemKind::label},
                       {.id = "file.new", .label = "新建文件", .shortcut = "Ctrl+N"},
                       {.id = "file.open", .label = "打开文件…", .shortcut = "Ctrl+O"},
                       {.id = "sep.1", .kind = widget::MenuItemKind::separator},
                       {.id = "group.view", .label = "视图", .kind = widget::MenuItemKind::label},
                       {.id = "view.zoom_reset", .label = "重置缩放", .shortcut = "Ctrl+0"},
                   },
                   "搜索命令…"
               )
                   .on_select([](std::string_view id) {
                       // 按命令 id 分发动作
                   })
                   .build();

auto open_btn = ui.make<widget::Button>("命令面板 (Ctrl+K)")
                    .on_click([weak = std::weak_ptr<widget::CommandPalette>(palette)] {
                        if (auto p = weak.lock()) {
                            p->open();
                        }
                    })
                    .build();
```

### 直接构造写法

```cpp
auto palette = widget::CommandPalette::create(
    {
        {.id = "theme.toggle", .label = "切换深色/浅色主题"},
        {.id = "help.docs", .label = "打开组件文档"},
    },
    "输入命令名称…"
);
palette->set_on_select([](std::string_view id) {
    // 执行命令
});
palette->open();
```

---

## 常见用法

### 动态更新命令列表（打开时无感重过滤）

当应用根据用户输入异步加载命令或动态增删命令时，可在面板打开状态下调用 `set_items(...)`；面板会**就地**重过滤结果列表，不重建浮层，也不会打断当前查询输入与焦点：

```cpp
palette->set_on_query_change([weak = std::weak_ptr<widget::CommandPalette>(palette)](
                                 std::string_view query
                             ) {
    if (auto p = weak.lock()) {
        // 可结合 query 动态补充最近文件或远程命令
        (void)query;
    }
});
```

### 在命令面板中嵌入开关与单选偏好

配合 `.selection_mode(...)`，`checkbox` 和 `radio` 条目在面板中激活后会原地切换勾选态并**保持面板打开**，而 `action` 条目激活后自动关闭面板：

```cpp
auto prefs_palette = ui.make<widget::CommandPalette>(
                         std::vector<widget::MenuItem> {
                             {
                                 .id = "pref.wrap",
                                 .label = "自动折行",
                                 .kind = widget::MenuItemKind::checkbox,
                                 .checked = true,
                             },
                             {
                                 .id = "pref.minimap",
                                 .label = "显示缩略图",
                                 .kind = widget::MenuItemKind::checkbox,
                             },
                             {.id = "sep", .kind = widget::MenuItemKind::separator},
                             {.id = "cmd.format", .label = "格式化文档", .shortcut = "Shift+Alt+F"},
                         },
                         "搜索命令或偏好…"
                     )
                         .selection_mode(widget::MenuSelectionMode::multiple)
                         .max_list_height(280.0F)
                         .build();
```

### 多播订阅与程序化查询

```cpp
ui.connect(palette->item_selected(), [](const std::string& id) {
    // 审计日志或全局命令总线监听
});

// set_query() 静默过滤，不会触发 on_query_change
palette->set_query("缩放");
const auto matches = palette->filtered_ids();
```

---

## 过滤、分组与条目模型

`CommandPalette` 复用 `<nandina/widget/menu_item.hpp>` 中的 `MenuItem` 与 `MenuSelectionMode`（详见 [菜单族条目模型](../engineering/menu_model.md)），并针对命令检索场景应用以下规则：

- **匹配目标与大小写**：仅对 `MenuItem::label` 执行 ASCII 大小写不敏感的子串匹配；`MenuItem::shortcut` **只用于右侧展示，不参与过滤**（避免输入 `c` 同时误中所有 `Ctrl+...` 快捷键）。
- **分组保留与空组收敛**：`MenuItemKind::label` 开启一个分组，`MenuItemKind::separator` 结束当前分组。过滤后若某个分组存在至少一条匹配项，则保留该组标题与组间分隔线；若整组无匹配，则该组标题与关联分隔线自动消失，相邻重复分隔线折叠，末尾悬空分隔线移除。
- **跳过子菜单**：命令面板强调“一次激活即执行”，`MenuItemKind::submenu` 条目在过滤阶段会被直接跳过。
- **全量可达与空态提示**：不再按条数截断结果，超出 `max_list_height`（默认 `320.0F`）时在列表内滚动并随键盘漫游自动 reveal。无结果时展示提示文案（查询非空显示 `"没有匹配的命令"`，查询为空显示 `"输入以搜索命令"`）。
- **打开重置**：每次调用 `open()` 都会自动清空上一次查询（`clear_query()`）、复位滚动位置，并高亮首个可聚焦结果。

---

## 结构与浮层托管

`CommandPalette` 采用与 [`Dialog`](dialog.md) 同款的模态浮层承载链路：

```text
DismissLayer（全屏半透明遮罩 / Escape / 点击外部 / block_below = true）
└── FocusScope（焦点限制与关闭后焦点恢复）
    └── CommandPaletteShell（水平居中 + 距顶 panel_top_offset，底部预留 16 px 边距）
        └── CommandPalettePanel（面板底 + 内边距）
            ├── TextField（无壳内嵌查询框，始终持有焦点）
            └── CommandPaletteResultSurface（可滚动结果列表 + 空态提示）
                └── CommandPaletteRow（单行绘制与语义节点）
```

- **模态浮层与淡入淡出**：打开时向 `OverlayHost` 提交 `OverlayLevel::modal`（`block_below = true`），遮罩与面板使用 `tokens.motion.short_duration`（默认 `0.12F` 秒，进场 `ease_out`，退场 `ease_in`）淡入淡出；淡出期间 `is_open()` 立即为 `false` 并忽略新的条目激活，淡出结束后卸载浮层并触发一次 `on_close`。
- **无窗口上下文回退**：若无 `OverlayHost`（未注入且无祖先 `OverlayHost`），首次打开固定为树内回退模式（`MountMode::tree`）：`CommandPalette` 根节点变为可见并铺满父容器，通过 `z_index_hint() == 1` 压过后续兄弟维持模态遮罩与焦点限制；淡入淡出同步跳至目标值。
- **离树清理**：`on_exit_tree()` 直接卸载浮层并隐藏节点，不触发 `on_close`。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::CommandPalette>(std::vector<MenuItem> items = {}, std::string placeholder = {})` | 创建 `NodeBuilder<CommandPalette>`；自动注入 `ui.theme()` 与 `OverlayHost` |
| 静态工厂 | `CommandPalette::create(std::vector<MenuItem> items = {}, std::string placeholder = {}, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<CommandPalette>` |
| 构造函数 | `explicit CommandPalette(std::vector<MenuItem> items = {}, std::string placeholder = {}, theme::NanTheme theme = theme::default_theme())` | 直接构造 |

### 构建器链式方法（`NodeBuilder<CommandPalette>`）

> 通用布局约束与 `.configure([](widget::CommandPalette& p) { ... })` 同样适用。
> 注意：`set_items(...)`、`set_query(...)`、`clear_query()`、`set_on_query_change(...)`、`set_override(...)`、`set_theme(...)` 无独立链式简写，请通过 `.configure(...)` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.placeholder(value)` | `std::string` | 调用 `set_placeholder(value)` |
| `.max_list_height(height)` | `float` | 调用 `set_max_list_height(height)`（默认 `320.0F`） |
| `.selection_mode(mode)` | `widget::MenuSelectionMode` | 调用 `set_selection_mode(mode)`（默认 `none`） |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)`（默认 `false`） |
| `.on_select(handler)` | `std::function<void(std::string_view)>` | 安装作用域守卫的激活回调（`set_on_select`） |
| `.on_close(handler)` | `std::function<void()>` | 安装作用域守卫的关闭回调（`set_on_close`） |

### 实例方法参考

#### 条目与勾选

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_items(std::vector<MenuItem> items)` | `void` | 替换条目列表；打开时就地重过滤（树遍历期延迟至安全提交点），不打断查询与焦点 |
| `items() const` / `item_count() const` | `const std::vector<MenuItem>&` / `std::size_t` | 查询原始条目列表与数量 |
| `filtered_ids() const` | `std::vector<std::string>` | 按当前过滤结果顺序返回所有可聚焦条目的 id（不含 `label`/`separator`） |
| `set_selection_mode(MenuSelectionMode mode)` / `selection_mode() const` | `void` / `MenuSelectionMode` | 设置或查询勾选模式（默认 `none`）；变更不回溯清理已有勾选 |
| `checked_ids() const` | `std::vector<std::string>` | 从 `items()` 返回当前所有已勾选的 `checkbox`/`radio` 条目 id |

#### 查询与结果视口

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_query(std::string query)` | `void` | **静默**设置查询文本并重新过滤（不触发 `on_query_change`） |
| `query() const` | `std::string_view` | 返回当前查询文本 |
| `clear_query()` | `void` | 静默清空查询文本 |
| `set_placeholder(std::string placeholder)` / `placeholder() const` | `void` / `std::string_view` | 设置或查询内嵌查询框占位文本 |
| `set_max_list_height(float height)` / `max_list_height() const noexcept` | `void` / `float` | 设置或查询结果列表视口最大高度（默认 `320.0F`；`0.0F` 仅受面板与窗口可用高度限制；负数或非有限抛 `std::invalid_argument`） |

#### 开关、高亮与禁用

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `open()` / `close()` / `toggle()` | `void` | 控制模态面板开合；`open()` 每次清空查询、重置滚动并聚焦查询框；禁用时 `open()` 为 no-op |
| `is_open() const` | `bool` | 打开中或已打开时为 `true`，关闭中或已关闭时为 `false` |
| `active_index() const` | `int` | 当前高亮项在**过滤后渲染行（含组标题与分隔线）**中的下标；无高亮时为 `-1` |
| `active_id() const` | `std::string_view` | 当前高亮项的稳定条目 id（无歧义，无高亮时为空） |
| `set_disabled(bool disabled)` / `disabled() const` | `void` / `bool` | 禁用时同步禁用查询框与结果列表，拒绝打开，若已打开则立即关闭 |

#### 事件回调

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_select(std::function<void(std::string_view id)> callback)` | `void` | 用户经 `Enter`、点击或语义 `activate` 激活条目时触发；淡出期间忽略激活；执行期间自保活并拷贝 id，允许回调内释放面板或替换条目 |
| `item_selected() const` | `const reactive::Event<std::string>&` | 同一次激活发出的多播响应式事件（在 `on_select` 之后触发） |
| `set_on_query_change(std::function<void(std::string_view query)> callback)` | `void` | 仅用户输入导致查询文本变化时触发；`set_query()` / `clear_query()` 不触发 |
| `set_on_close(std::function<void()> callback)` | `void` | 淡出完成并卸载面板后触发一次；允许在回调中释放最后一个外部引用 |

#### 主题与覆盖

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::CommandPaletteRecipeRule rule)` | `void` | 实例级类型化增量覆盖，并同步更新内嵌查询框、面板与遮罩样式 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（不再跟随全局切换） |
| `resolved_style() const` | `theme::ResolvedCommandPaletteStyle` | 返回当前解析后的完整样式 |

---

## 交互行为（键盘、指针与焦点）

焦点模型与 [`Combobox`](combobox.md) 保持一致：**焦点始终留在查询输入框**，结果行不抢焦点也不启用 typeahead（查询输入本身即过滤器）。

| 输入 | 行为 |
| --- | --- |
| 可打印字符、`Backspace`、`Left` / `Right`、`Ctrl+A`、`Space` 等 | 全部落入内嵌 [`TextField`](text_field.md) 编辑查询文本，实时重过滤并将高亮重置到首个可聚焦结果 |
| `Up` / `Down` | 在过滤后的可聚焦结果间循环移动高亮，跳过 `separator` 和 `label`（含 `disabled` 项），自动滚入视口并清除鼠标悬停 |
| `Home` / `End` | 跳至首个或最后一个可聚焦结果 |
| `PageUp` / `PageDown` | 按列表视口高度翻页移动高亮（不环绕，未溢出时跳首/尾） |
| `Enter`（初次按下） | 激活当前高亮结果：`action` 触发回调并关闭面板；`checkbox`/`radio` 按 `selection_mode` 切换并保持打开；`disabled` 项为 no-op |
| `Escape` / 点击面板外遮罩 | 由 `DismissLayer` 关闭面板并在卸载后恢复打开前的焦点 |
| `Tab` / `Shift+Tab` | 由 `FocusScope` 限制在模态面板内部循环 |
| 鼠标移动 / 左键按下结果行 | 移动实时更新悬停与 `active_index`（跳过结构行）；左键按下激活可激活行（禁用行消费事件且不激活） |
| 鼠标滚轮 | 在结果列表内按行高步进滚动并消费事件，同时清除悬停态 |

---

## 无障碍语义

| 节点 | `role` | 属性与行为 |
| --- | --- | --- |
| `CommandPalettePanel` 面板 | `semantics::Role::dialog` | `label = "命令面板"` |
| 内嵌查询框 | `semantics::Role::text_field` | 完整暴露 `TextField` 语义（`Composition::expose`） |
| `CommandPaletteResultSurface` | `semantics::Role::list` | 有结果时 `label = "命令结果"`（无结果为空），`state = {focusable = false, disabled}` |
| `action` 结果行 | `semantics::Role::list_item` | `label = item.label`，`value = item.shortcut`，`state = {focusable = false, focused = highlighted, disabled = item.disabled \|\| palette.disabled}`，非禁用声明 `Action::activate` |
| `checkbox` / `radio` 结果行 | `semantics::Role::checkbox` / `radio` | 同上，额外暴露 `state.checked` |
| 分组标题 / 分隔线 | `semantics::Role::static_text` / `separator` | 不可聚焦，无动作，`collection` 全零 |
| `CommandPalette` 根（仅树内回退可见） | `semantics::Role::generic` | `label = "命令面板"`，`state = {focusable = false, disabled}`；仅在展开且当前高亮条目可激活时声明 `Action::activate` 并经 `on_semantics_action` 激活高亮项 |

- **集合编号（`collection`）**：过滤结果中的所有可聚焦行跨分组连续从 `1` 开始编号（`pos_in_set`），`set_size` 为当前过滤结果总数（含禁用项与视口外可滚达项），分组标题与分隔线全零，所有行 `level = 0`。
- **浮层模式激活路径**：浮层托管时 `CommandPalette` 根节点不可见，语义树以面板 `dialog` 为根，结果行各自覆写 `on_semantics_action(Action::activate)` 并复用与指针/键盘一致的激活路径。

---

## 主题、配方与实例级定制

默认配方由 `default_command_palette_recipe()` 提供（无额外状态规则）：

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `panel` | `fill = popover`、`border = border`、`border_width = border_thin`（1 px）、`radius = radius_md`（8 px） | 面板外壳样式 |
| `scrim` | `#000000` @ `50%` alpha | 全屏遮罩色（固定深色，避免亮色主题下出现白罩） |
| `query` / `placeholder` | `foreground` / `muted_foreground`，`typography_role_body`（16 px），`TypographyRole::body` | 下发给内嵌查询框的输入与占位排版 |
| `item_label` / `item_shortcut` / `group_label` / `empty` | `foreground` / `muted_foreground` / `muted_foreground` / `muted_foreground`，`typography_role_label`（14 px），`TypographyRole::label` | 结果行、快捷键、分组标题与空态提示排版 |
| `disabled_label` / `hover_fill` / `focus_fill` | `muted_foreground` / `muted` / `accent` | 禁用文本、悬停底、键盘高亮底 |
| `highlight_text` / `checked_indicator` / `separator` | `accent_foreground` / `foreground` / `border` | 高亮行前景（与 `accent` 满足对比度）、勾选指示、分隔线 |
| `metrics.panel_width` / `min_width` | `560.0F` / `320.0F` | 面板首选宽度与最小宽度（逻辑 px） |
| `metrics.panel_top_offset` | `96.0F` | 面板距视口顶部的偏移量（逻辑 px） |
| `metrics.panel_padding` / `gap` | `ScalarToken::spacing_sm`（8 px） | 面板内边距与查询框/列表间距 |
| `metrics.panel_radius` | `ScalarToken::radius_md`（8 px） | 面板圆角度量字段（绘制面板圆角请覆盖 `panel_radius`） |
| `metrics.item_height` / `item_padding_x` / `item_radius` | `32.0F` / `spacing_sm`（8 px） / `radius_sm`（6 px） | 结果行高、水平内边距与高亮圆角 |
| `metrics.separator_thickness` | `ScalarToken::border_thin`（1 px） | 分隔线厚度 |

### 实例级配方覆盖示例

```cpp
palette->set_override(theme::CommandPaletteRecipeRule {
    .panel_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_lg),
    .metrics_panel_width = theme::ThemeScalar::literal(640.0F),
    .metrics_panel_top_offset = theme::ThemeScalar::literal(72.0F),
});
```

---

## 最佳实践与常见陷阱

- **优先用 `active_id()` 而不是 `active_index()` 识别高亮命令**：`active_index()` 是渲染行数组（含分组标题和分隔线）中的下标，随过滤结果动态变化；`active_id()` 直接返回稳定命令 id。
- **打开面板需要应用主动触发**：框架不提供全局快捷键注册表，请在窗口或根页面的输入处理中监听 `Ctrl+K` / `Cmd+K` 后调用 `palette->toggle()`。
- **在浮层模式下不要给 `CommandPalette` 设置固定宽高作为页面布局元素**：它本身是 `0×0` 不可见锚点；面板尺寸请通过 `CommandPaletteRecipeRule::metrics_panel_width` 与 `set_max_list_height(...)` 调整。
- **修改面板圆角请使用 `panel_radius`**：面板背景由 `BoxPainter` 按 `style.panel.radius` 绘制，对应 `CommandPaletteRecipeRule::panel_radius`。
- **避免在回调中强捕获自身 `shared_ptr<CommandPalette>`**：需在 `on_select` / `on_query_change` 中调用 `set_items()` 或 `checked_ids()` 时，请捕获 `std::weak_ptr<CommandPalette>`。

---

## 相关组件

- [`DropdownMenu`](dropdown_menu.md) —— 锚定在触发控件旁的非模态菜单，支持递归子菜单
- [`ContextMenu`](context_menu.md) —— 右键或菜单键弹出的上下文菜单
- [`Combobox`](combobox.md) —— 带输入筛选的表单值下拉选择器
- [`Dialog`](dialog.md) —— 居中模态内容对话框
- [`TextField`](text_field.md) —— 内嵌查询框所使用的单行文本输入控件
- [`selection_and_navigation.md`](selection_and_navigation.md) —— 键盘漫游与焦点模型参考

---

## 已知边界

- **不绘制可见滚动条、不做行虚拟化**：所有过滤结果均可通过滚轮或键盘滚达，v1 版本不绘制独立滚动条。
- **不注册全局快捷键**：是否由 `Ctrl+K` / `Cmd+K` 唤起取决于应用自己的快捷键与焦点分发策略，需由应用侧调用 `open()` / `toggle()`。
- **不接受子菜单**：`MenuItemKind::submenu` 条目在过滤阶段会被跳过。
- **浮层模式根语义不可见**：浮层托管时 `CommandPalette` 根节点不可见，语义树以面板 `dialog` 为根；根级 `Action::activate` 仅在树内回退模式生效，浮层模式下通过各结果行的 `Action::activate` 激活。
- **RTL 方向键极性**：沿用 `RovingFocus` 的当前实现，尚未按 RTL 书写方向反转方向键极性。
