# Combobox

`Combobox` 将单行输入框与锚定候选浮层合二为一，适用于国家/城市选择、标签检索、成员分配或大批量候选项筛选场景。用户可直接在输入框内实时键入以大小写不敏感子串过滤列表，并通过键盘导航或点击选中条目；也支持按需开启自由文本模式（`allow_custom_value`）保留未匹配候选项的自定义输入。

> 条目模型与浮层键盘约定可进一步参阅 [菜单族条目模型](../engineering/menu_model.md) 与 [选择与导航的键盘模型](selection_and_navigation.md)。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/combobox_dark.png">
  <img alt="Combobox 组件外观预览" src="images/combobox_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/combobox.hpp>`（条目模型在 `<nandina/widget/menu_item.hpp>`） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Combobox>(items = {}, value = {}, placeholder = {})` |
| 直接工厂 | `widget::Combobox::create(items = {}, value = {}, placeholder = {}, theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::combobox`（候选列表：`Role::list` + 子行 `Role::list_item`） |
| 主题配方 | `theme::ComboboxRecipe` / `theme::ComboboxRecipeRule` / `theme::ResolvedComboboxStyle`（浮层外壳由 `PopoverRecipe` 承担） |

---

## 何时使用

| 场景 | 建议 |
| --- | --- |
| 选项较多需要输入过滤，或允许在候选与自定义文本之间二选一 | **本组件**（`Combobox`） |
| 选项较少且固定，不需要输入筛选 | 改用 [`Select`](select.md) |
| 全局居中模态搜索并执行命令动作（如 `Ctrl+K`） | 改用 [`CommandPalette`](command_palette.md) |
| 纯单行文本输入（无下拉候选列表） | 改用 [`TextField`](text_field.md) |
| 触发操作、勾选或子菜单（无输入框） | 改用 [`DropdownMenu`](dropdown_menu.md) |

---

## 快速开始

### 声明式写法（推荐）

`ui.make<widget::Combobox>(...)` 会自动注入 `OverlayHost` 与当前主题：

```cpp
#include <nandina/widget/combobox.hpp>

std::vector<widget::MenuItem> frameworks {
    {.id = "cpp", .label = "C++26"},
    {.id = "rust", .label = "Rust"},
    {.id = "zig", .label = "Zig"},
    {.id = "legacy", .label = "Legacy C++98", .disabled = true},
};

auto picker = ui.make<widget::Combobox>(frameworks, "", "搜索语言…")
                  .width(240.0F)
                  .on_change([](std::string_view text, std::string_view id) {
                      // id 非空表示已匹配到可激活条目；为空表示未匹配输入
                  })
                  .build();
```

### 直接构造写法

```cpp
auto combo = widget::Combobox::create(frameworks, "C++26", "搜索语言…");
combo->set_on_change([](std::string_view text, std::string_view id) {
    // 处理文本与匹配 ID 变化
});
```

---

## 常见用法

### 严格匹配模式（默认）vs 自由文本模式

- **严格匹配（默认 `allow_custom_value == false`）**：用户在输入框内键入未匹配任何可激活条目的字符后，若关闭浮层或失焦，输入框会**静默回退**到最近一次确认的选项，不会再触发额外 `on_change`。
- **自由文本（`set_allow_custom_value(true)`）**：允许保留未匹配任何条目的自定义文本；关闭、失焦或按 `Enter` 时通过 `on_change(text, "")` 带出（且与实时输入相同的 `(text, id)` 会自动去重）。

```cpp
auto& chosen_tag = ui.signal<std::string>("");

auto tag_box = ui.make<widget::Combobox>(preset_tags, "", "输入或选择标签…")
                   .width(widget::authoring::fill)
                   .configure([](widget::Combobox& box) {
                       box.set_allow_custom_value(true);
                   })
                   .on_change([&chosen_tag](std::string_view text, std::string_view /*id*/) {
                       chosen_tag.set(std::string(text));
                   })
                   .build();
```

### 监听明确选中事件（`item_selected()`）与动态刷新条目

如果业务只关心用户明确点击或回车选中某个候选项（而不关心过滤打字过程中的每次按键），可订阅 `item_selected()`：

```cpp
auto assignee = ui.make<widget::Combobox>(members, "", "指派负责人…")
                    .max_list_height(240.0F)
                    .width(240.0F)
                    .on_close([] {
                        // 候选面板收起时执行收尾逻辑
                    })
                    .build();

ui.connect(assignee->item_selected(), [](const std::string& member_id) {
    // 仅在用户激活某条可激活候选项时触发
});
```

### 预选值打开时的全量展示行为

当通过 `set_selected_id(...)` 或构造初始 `value` 匹配到某条目时，用户再次点击打开下拉列表会**先展示全部可聚焦候选项并高亮当前选中项**（而不是只过滤出那一条）；一旦用户开始编辑文本或程序化调用 `set_text(...)`，才按当前输入启用子串过滤：

```cpp
auto city = ui.make<widget::Combobox>(cities, "", "选择城市…")
                .width(220.0F)
                .configure([](widget::Combobox& box) {
                    (void)box.set_selected_id("shanghai");
                })
                .build();
```

---

## 外观、变体与状态

`Combobox` 复用 `widget::MenuItem` 模型作为候选项：过滤时自动跳过结构性条目（`MenuItemKind::separator`、`MenuItemKind::label`），保留 `disabled = true` 的条目（可见、可被方向键高亮，但不可激活）。

输入框外壳的视觉状态由 `theme::ComboboxVisualState` 控制（优先级 `disabled > focused > normal`），并自动同步为内部 `TextField` 的实例覆盖：

| 状态 | 触发条件 | 默认配方效果 |
| --- | --- | --- |
| `normal` | 默认态 | `background` 底、`input` 边框、`radius_md` 圆角 |
| `focused` | 内部输入框持有焦点 | 开启 `ScalarToken::border_focus_ring`（`2.0F`）焦点环 |
| `disabled` | `set_disabled(true)` | 同时禁用内部输入框并关闭弹层；输入框底、边框、文本与占位文本 alpha 乘 `opacity_disabled`（`0.45F`） |

> 候选行的悬停与键盘高亮是逐条目状态，直接读取配方的 `hover_fill`（默认 `muted`）与 `focus_fill`（默认 `accent`），不进入 `ComboboxVisualState`。

---

## 结构与组合

`Combobox` **无外部子槽位**，内部组合一个 [`Popover`](popover.md) 子节点：

- **触发器**：内部 `TextField`（通过 `set_semantics_composition(semantics::Composition::hidden)` 隐藏自身语义节点，由 `Combobox` 统一对外暴露语义）。
- **浮层内容**：内部 `ComboboxListSurface`，持有过滤后 `MenuItem` 的值副本与若干 `ComboboxOptionNode` 子行，保证 `set_items()` 替换原列表时不会留下悬垂引用。
- **焦点委托链**：`Combobox` 与列表表面自身均不可聚焦，`Combobox::focus_delegate()` 和列表表面的 `focus_delegate()` 都指向内部 `TextField`——因此 `request_focus()`、无障碍 `Action::focus` 以及点击候选行均会将焦点留在输入框上，避免 `Tab` 在同一控件停留两次或打开浮层后无法继续打字筛选。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式入口 | `ui.make<widget::Combobox>(std::vector<MenuItem> items = {}, std::string value = {}, std::string placeholder = {})` | 创建 `NodeBuilder<Combobox>`，自动注入 `ui.theme()` 与 `OverlayHost` 并开启作用域回调守卫 |
| 静态工厂 | `Combobox::create(std::vector<MenuItem> items = {}, std::string value = {}, std::string placeholder = {}, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Combobox>`；若初始 `value` 恰好等于某可激活条目的 `label`，自动同步 `selected_id()` |
| 构造函数 | `explicit Combobox(std::vector<MenuItem> items = {}, std::string value = {}, std::string placeholder = {}, theme::NanTheme theme = theme::default_theme())` | 直接构造 |

### 构建器链式方法（`NodeBuilder<Combobox>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束与 `.configure([](widget::Combobox& c) { ... })` 同样适用。
> 注意：`set_items(...)`、`set_selected_id(...)`、`clear_selection()`、`set_allow_custom_value(...)`、`set_override(...)` 与 `set_theme(...)` 无独立链式简写，请通过 `.configure(...)` 调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.text(value)` | `std::string` | 调用 `set_text(value)` |
| `.placeholder(value)` | `std::string` | 调用 `set_placeholder(value)` |
| `.max_list_height(height)` | `float` | 调用 `set_max_list_height(height)`（默认 `320.0F`） |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.on_change(handler)` | `std::function<void(std::string_view, std::string_view)>` | 安装作用域守卫的变更回调（`set_on_change`） |
| `.on_close(handler)` | `std::function<void()>` | 安装作用域守卫的浮层关闭回调（`set_on_close`） |
| `.autofocus()` | 无 | 委托焦点到内部输入框 |

### 实例方法参考

#### 条目模型与过滤查询

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_items(std::vector<MenuItem> items)` | `void` | 替换条目列表并就地重算过滤结果（不重建浮层，不打断输入焦点）；若场景树处于遍历保护期（`defers_tree_mutation()`），列表子节点重建自动推迟到树变更提交阶段 |
| `items() const` / `item_count() const` | `const std::vector<MenuItem>&` / `std::size_t` | 查询原始条目列表与条目总数 |
| `filtered_ids() const` | `std::vector<std::string>` | 按当前显示顺序返回过滤后列表的条目 `id` |

#### 文本、选中与自由文本模式

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_text(std::string text)` / `text() const` | `void` / `std::string_view` | **静默**设置或查询输入框文本（不触发 `on_change`）；设置后启用过滤，若恰好等于某可激活条目的 `label` 会静默同步 `selected_id()` |
| `set_placeholder(std::string)` / `placeholder() const` | `void` / `std::string_view` | 设置或查询输入框占位文本（同时作为无障碍 `label`） |
| `selected_id() const` | `std::string_view` | 返回当前已匹配的可激活条目 `id`（未匹配时为空串） |
| `set_selected_id(std::string_view id)` | `bool` | **静默**按 `id` 选中：写入该条目的 `label`、更新已提交基线并暂停过滤；未知 `id` 或不可激活条目返回 `false`。同名项优先保留仍可激活且标签匹配的已选 `id` |
| `clear_selection()` | `void` | **静默**清空输入框文本、选中 `id` 与已提交基线 |
| `set_allow_custom_value(bool allow)` / `allow_custom_value() const` | `void` / `bool` | 开关自由文本模式（默认 `false`） |

#### 浮层与交互状态

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `open()` / `close()` / `is_open() const` | `void` / `void` / `bool` | 展开或收起候选浮层（禁用时 `open()` 为 no-op） |
| `set_max_list_height(float height)` / `max_list_height() const noexcept` | `void` / `float` | 设置或查询候选列表最大视口高度（默认 `320.0F`；`0.0F` 仅受视口空间限制）；非有限或 `< 0.0F` 抛 `std::invalid_argument` |
| `active_index() const` | `int` | 查询当前高亮项在**过滤后列表**中的下标（无高亮为 `-1`） |
| `set_disabled(bool disabled)` / `disabled() const` | `void` / `bool` | 禁用或启用控件（同步禁用内部 `TextField` 并在禁用时关闭弹层） |

#### 事件与响应式通知

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_change(std::function<void(std::string_view text, std::string_view id)>)` | `void` | 用户输入、选中条目或自由文本提交导致 `(text, id)` 变化时触发（按 `(text, id)` 自动去重）；程序化 setter 静默 |
| `item_selected() const` | `const reactive::Event<std::string>&` | 用户激活某条可激活候选项时触发，携带条目 `id` |
| `set_on_close(std::function<void()>)` | `void` | 候选浮层关闭时触发。激活与关闭路径均会自保活并拷贝回调，允许在回调内安全销毁控件或替换条目 |

#### 主题与样式

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::ComboboxRecipeRule rule)` | `void` | 实例级类型化配方覆盖，同时同步到内部输入框与候选列表 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题覆盖（同步下发给内部 `TextField` 与 `Popover`，不再跟随全局切换） |
| `visual_state() const` / `resolved_style() const` | `ComboboxVisualState` / `ResolvedComboboxStyle` | 查询当前视觉状态与已解析样式 |

---

## 交互行为（键盘、指针与焦点）

键盘焦点始终停留在内部 `TextField` 上（打开弹层时 `FocusScope` 短暂接管后由 `Combobox` 自动交还输入框）；`Combobox::on_input_capture` 在 `TextField` 之前捕获导航与提交键：

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 经 `focus_delegate()` 聚焦内部输入框；关闭态失焦时按 `allow_custom_value` 提交或回退未匹配文本 |
| `Alt+Down` / `Alt+Up` | 显式打开 / 关闭候选浮层（不移动高亮） |
| `Down` / `Up` | 关闭时打开浮层并分别高亮首项 / 末项；打开时在过滤列表中上下移动高亮并滚入视口（支持 repeat） |
| `Home` / `End` / `PageUp` / `PageDown` | 打开时在过滤列表中跳转或按视口高度翻页（整表可见时直接落至首/末可聚焦项）；关闭时透传给内部 `TextField` 移动光标 |
| `Enter` | 打开时激活当前高亮项（禁用项忽略）并关闭；关闭时若文本精确匹配某可激活项则提交，若 `allow_custom_value() == true` 则带出自由文本，否则为 no-op |
| `Space` | 捕获阶段消费键码阻止 `Popover` 把空格误当成开合开关；空格字符本身仍经平台 `TextInputEvent` 写入输入框 |
| `Escape` | 打开时关闭弹层；关闭时继续冒泡给外层（例如关闭所在 [`Dialog`](dialog.md)） |
| 可打印字符 / `Backspace` / 左右键 / 编辑快捷键 | 透传给内部 `TextField` 并按 `label` 实时做 ASCII 大小写不敏感子串过滤 |
| 指针操作 | 点击输入框切换弹层、定位光标并保持输入焦点；在候选列表悬停同步更新高亮；点击可激活选项行选中并关闭（禁用行无操作）；滚轮按 `item_height` 滚动列表并消费事件；点击外部关闭并按 `allow_custom_value` 收尾 |
| 禁用态（`disabled == true`） | 内部输入框禁用、`focus_delegate()` 返回 `nullptr`、`open()` 为 no-op、`on_input_capture` 忽略输入 |

---

## 无障碍语义

| 层级 | 属性与说明 |
| --- | --- |
| 根节点（`Combobox`） | `role = Role::combobox`，`label = placeholder()`，`value = text()`，`state = {focusable = !disabled(), focused, disabled, expanded = is_open()}`，`actions = disabled() ? none : (focus \| set_value \| activate)`。`on_semantics_action`：`activate` 打开弹层，`set_value` 静默调用 `set_text(request.value)`；`Action::focus` 经 `focus_delegate()` 落到内部 `TextField` |
| 内部输入框（`TextField`） | `semantics::Composition::hidden`，从语义树隐藏以避免读屏器听到双层输入框 |
| 候选列表容器 | `role = Role::list`，`label = "options"`，`focusable = false` |
| 候选行（每项） | `role = Role::list_item`，`label = item.label`，`state = {focusable = false, focused = highlighted, disabled}`，`actions = disabled ? none : Action::activate`（均覆写 `on_semantics_action(Action::activate)` 复用选中路径）；`collection.pos_in_set` 从 `1` 起，`collection.set_size` 为当前过滤后总数（含禁用项与视口外项），`level = 0` |

---

## 主题、配方与实例级定制

配方类型：`theme::ComboboxRecipe`（含 `theme::ComboboxMetrics`）/ `theme::ComboboxRecipeRule` / `theme::ResolvedComboboxStyle`（由 `default_combobox_recipe()` 定义基准值）。外层浮层面板的底色、边框与圆角由 `PopoverRecipe` 负责。默认规则在 `ComboboxVisualState::focused` 下将 `focus_ring_width` 设为 `ScalarToken::border_focus_ring`（`2.0F`）。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `input` | `fill = background`、`border = input`（`1.0F`）、`radius = radius_md`（`8.0F`） | 同步覆写到内部输入框外壳 |
| `value` / `placeholder` / `option` | `foreground` / `muted_foreground` / `foreground`（`TypographyRole::label`，`14.0F`） | 输入文本、占位文本与候选项文本 |
| `selection` / `disabled_label` | `ColorToken::selection` / `ColorToken::muted_foreground` | 输入选区色与禁用选项文字色 |
| `hover_fill` / `focus_fill` | `ColorToken::muted` / `ColorToken::accent` | 候选行指针悬停底色与键盘高亮底色 |
| `focus` | `ColorToken::ring` / `literal(0.0F)`（`focused` 规则为 `border_focus_ring = 2.0F`） | 输入框焦点环 |
| `metrics.height` / `padding_x` / `preferred_width` / `gap` | `36.0F` / `spacing_md`（`12.0F`） / `200.0F` / `spacing_sm`（`8.0F`） | 输入框尺寸与浮层间距（逻辑 px） |
| `metrics.item_height` / `list_padding_x` / `list_padding_y` / `item_radius` / `min_width` | `32.0F` / `spacing_xs`（`4.0F`） / `spacing_xs`（`4.0F`） / `radius_sm`（`6.0F`） / `160.0F` | 候选列表行高、内边距、高亮圆角与最小宽度（逻辑 px） |

### 实例级配方覆盖示例

```cpp
auto dense_combo = ui.make<widget::Combobox>(items, "", "快速筛选…")
                       .configure([](widget::Combobox& box) {
                           box.set_override(theme::ComboboxRecipeRule {
                               .metrics_height = theme::ThemeScalar::literal(32.0F),
                               .metrics_item_height = theme::ThemeScalar::literal(28.0F),
                               .metrics_min_width = theme::ThemeScalar::literal(220.0F),
                           });
                       })
                       .build();
```

---

## 最佳实践与常见陷阱

- **`active_index()` 是过滤后列表的下标，不是原始 `items()` 下标**：如需获取当前高亮条目的身份，请对照 `filtered_ids()`，切勿直接用 `active_index()` 索引 `items()`。
- **区分严格回退与自由输入**：默认 `allow_custom_value == false` 时，用户输入了半截未匹配字符串后点空白处关闭弹层，文本会按上一次确认的 `id` 静默恢复；若业务允许新建条目或自由关键字，务必调用 `set_allow_custom_value(true)`。
- **确认与临时匹配**：编辑中恰好匹配标签只更新 `selected_id()`。关闭状态下按 `Enter`、失焦或关闭列表时的精确匹配才会更新回退目标。再次打开时显示全部候选项并高亮确认项。
- **刷新选项**：已确认的选项按 `id` 跟随标签改名。若该项被删除或禁用，清除回退目标，避免误选同名项。正在编辑的查询会保留并重新过滤。
- **保持 `MenuItem::id` 在列表内唯一**：`selected_id()`、`set_selected_id()` 与 `item_selected()` 均以 `id` 作为稳定身份；同名 `label` 条目依赖 `id` 消歧。
- **不要直接修改内部输入框样式**：`Combobox` 在主题/焦点变化时会调用 `sync_field_style()` 用 `ComboboxRecipe` 重写内部 `TextField` 的 `set_override(...)`；样式微调请始终通过 `Combobox::set_override(ComboboxRecipeRule{...})` 进行。

---

## 相关组件

- [`Select`](select.md) —— 不可输入的静态下拉单选框
- [`TextField`](text_field.md) —— 纯单行文本输入控件
- [`CommandPalette`](command_palette.md) —— 居中模态命令搜索面板
- [`DropdownMenu`](dropdown_menu.md) —— 动作、勾选与子菜单弹出列表
- [`Popover`](popover.md) —— 底层非模态锚定浮层容器

---

## 已知边界

- 过滤列表会自动忽略 `MenuItemKind::separator` / `label` 分组条目；`submenu` 条目不在下拉列表中展开子菜单。
- 过滤匹配目前为 ASCII 大小写不敏感子串匹配（仅匹配 `label`，不匹配 `shortcut`）。
- 候选浮层不做行虚拟化，也不绘制独立可见滚动条；超长列表在视口内通过滚轮与键盘滚动浏览。
- 展开态通过结构化 `state.expanded` 表达，不复用 `state.checked`。
