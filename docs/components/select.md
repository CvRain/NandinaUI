# Select

`Select` 是从固定字符串列表中单选一项的下拉选择框，适用于表单枚举、排序方式、主题/语言切换与紧凑工具栏筛选。它在关闭态仅占单行触发框高度，展开后优先经由 `OverlayHost` 锚定浮层呈现选项列表（支持视口自动翻转、最大高度滚动与嵌套弹窗层级），并在键盘预览与显式确认/取消之间保持清晰边界。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/select_dark.png">
  <img alt="Select 组件外观预览" src="images/select_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/select.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Select>(options, selected)` / `ui.make<widget::Select>(signal, options)` |
| 直接工厂 | `widget::Select::create(options = {}, theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::combobox` |
| 主题配方 | `theme::SelectRecipe` / `theme::SelectRecipeRule` / `theme::ResolvedSelectStyle` |

---

## 何时使用

当候选项集合固定、不需要用户输入关键词过滤，且希望节省页面纵向空间时使用 `Select`：

| 场景 | 建议 |
| --- | --- |
| 从固定字符串选项中单选一个表单值（地区、排序规则、优先级） | **本组件**（`Select`） |
| 选项数量较多，需要输入关键字过滤或允许保留自由文本 | 改用 [`Combobox`](combobox.md) |
| 触发命令动作、勾选状态或嵌套子菜单 | 改用 [`DropdownMenu`](dropdown_menu.md) |
| 少量（2~5 个）固定选项，希望平铺展示并一眼对比全部选项 | 改用 [`RadioButton`](radio_button.md) |
| 切换同级视图或内容页 | 改用 [`Tabs`](tabs.md) |

---

## 快速开始

### 声明式写法（推荐）

使用 `ui.make<widget::Select>(...)` 会自动注入当前窗口的 `OverlayHost`（支持越过父级裁剪与自动翻转定位）；传入 `reactive::Signal<int>` 即可建立双向绑定：

```cpp
#include <nandina/widget/select.hpp>

auto& region = ui.signal<int>(0);

auto picker = ui.make<widget::Select>(
                  region,
                  std::vector<std::string> {"华东（上海）", "华北（北京）", "华南（深圳）"}
              )
                  .width(220.0F)
                  .build();
```

### 直接构造写法

```cpp
auto select = widget::Select::create({"低", "中", "高"});
select->set_selected_index(1);
select->set_on_change([](int index) {
    // 仅在用户确认选中且下标相对已提交值变化时触发
});
```

---

## 常见用法

### 无初始选中与占位提示（Placeholder 态）

传入非空选项构造时，为了兼容性 `Select` 默认选中下标 `0`。若需要“未选择”初始态并显示占位提示，可在声明式构建中传入 `selected = -1`（或调用 `clear_selection()`）并设置 `.placeholder(...)`：

```cpp
auto& role_index = ui.signal<int>(-1);

auto role_select = ui.make<widget::Select>(
                       role_index,
                       std::vector<std::string> {"访客", "编辑者", "管理员"}
                   )
                       .placeholder("请选择角色…")
                       .width(widget::authoring::fill)
                       .build();
```

### 长列表限制最大高度与滚轮浏览

弹出列表默认最大高度为 `320.0F` 逻辑 px，超出后在列表视口内支持滚轮滚动与 `PageUp` / `PageDown` 翻页；传 `0.0F` 表示只受当前窗口可用空间限制：

```cpp
auto tz_select = ui.make<widget::Select>(timezones, 0)
                     .max_list_height(240.0F)
                     .width(260.0F)
                     .on_change([](int index) {
                         // 响应确认后的时区下标
                     })
                     .build();
```

### 动态更新选项与禁用态联动

调用 `set_options(...)` 替换选项列表时：若此前处于无选中态（`-1`），替换后仍保持无选中；若选项被清空，会强制清空选中、关闭浮层并释放焦点：

```cpp
auto& locked = ui.signal<bool>(false);
auto env_select = ui.make<widget::Select>(
                      std::vector<std::string> {"开发", "预发", "生产"},
                      0
                  )
                      .width(180.0F)
                      .build();

ui.bind(env_select, &widget::Select::set_disabled, locked);
```

---

## 外观、变体与状态

`Select` 无独立语义变体枚举，触发框外观由**可组合位掩码状态 `theme::SelectVisualState`** 驱动（支持 `operator|` 与 `theme::has_select_state()`）：

| 状态位 | 说明 | 默认配方效果 |
| --- | --- | --- |
| `normal` | 默认常规态（`0`） | `background` 底、`input` 细边框、`radius_md` 圆角 |
| `hovered` | 指针悬停在触发框上（`1 << 2`） | `accent` 底色、`ring` 边框 |
| `pressed` | 指针按下触发框（`1 << 3`） | 在 `accent` 上按 `opacity_pressed_overlay` 混入 `foreground` |
| `focused` | 持有键盘焦点（`1 << 0`） | 开启 `ScalarToken::border_focus_ring`（`2.0F`）焦点环 |
| `disabled` | 禁用态（`1 << 1`，与上述交互位互斥） | `container.fill` / `container.border` / `value.color` / `placeholder.color` alpha 乘 `opacity_disabled`（`0.45F`） |

---

## 结构与浮层托管

`Select` **无子槽位**，选项以 `std::vector<std::string>` 传入，内部以 `primitives::Text` 渲染触发框文本与选项文本。

- **标准浮层托管路径（推荐）**：当通过 `ui.make<widget::Select>(...)` 构造，或节点位于包含 `OverlayHost` 的窗口树中时，展开后会将内部 `SelectPopup` 包裹在 `DismissLayer` 中挂载到 `OverlayLevel::popup`。若 `Select` 自身位于 [`Dialog`](dialog.md)、[`Sheet`](sheet.md) 或 [`Popover`](popover.md) 等浮层内，会自动抬升至 `OverlayLevel::nested_popup` 并登记父浮层 ID，确保既能压过模态遮罩、又能在外层关闭时自动级联收起。`SelectPopup::focus_delegate()` 指向宿主 `Select`，因此点击弹出列表不会误清触发框焦点。
- **树内回退路径**：在未挂接 `OverlayHost` 的离屏或最小场景树测试中，展开时退化为树内直接绘制（`z_index_hint()` 返回 `1`，`global_bounds()` 与 `contains_point()` 临时扩展包含下拉面板区域）。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式静态构造 | `ui.make<widget::Select>(std::vector<std::string> options = {}, int selected = 0)` | 创建 `NodeBuilder<Select>`，自动注入 `ui.theme()` 与 `OverlayHost`，静默设置初始下标（传 `-1` 进入 placeholder 态） |
| 声明式双向绑定 | `ui.make<widget::Select>(reactive::Signal<int>& selected, std::vector<std::string> options)` | 初始同步 `selected.get()`，并双向绑定 `set_selected_index` 与 `selection_changed()` |
| 静态工厂 | `Select::create(std::vector<std::string> options = {}, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Select>`；非空选项默认选中 `0`，空选项为 `-1` |
| 构造函数 | `explicit Select(std::vector<std::string> options = {}, theme::NanTheme theme = theme::default_theme())` | 直接构造 |

### 构建器链式方法（`NodeBuilder<Select>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束与 `.configure([](widget::Select& s) { ... })` 同样适用。
> 注意：`set_options(...)`、`set_selected_index(...)`、`clear_selection()`、`set_override(...)` 与 `set_theme(...)` 无独立链式简写，请通过 `.configure(...)` 调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.placeholder(value)` | `std::string` | 调用 `set_placeholder(value)` |
| `.max_list_height(height)` | `float` | 调用 `set_max_list_height(height)`（默认 `320.0F`） |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.on_change(handler)` | `std::function<void(int)>` | 安装作用域守卫的确认变更回调（`set_on_change`） |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### 实例方法参考

#### 选项、选中与占位符

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_options(std::vector<std::string> options)` | `void` | 替换选项列表；清空选项会置 `-1`、关闭浮层并释放焦点；无选中态在非空替换后仍保持 `-1`；打开态替换会同步刷新浮层与视口高度 |
| `option_count() const` / `option(std::size_t index) const` | `std::size_t` / `std::string_view` | 查询选项数量或指定下标文案（越界返回空串） |
| `set_placeholder(std::string placeholder)` / `placeholder() const` | `void` / `std::string_view` | 设置或查询无选中时的占位文本（同时作为无选中时的无障碍 `label`） |
| `set_selected_index(int index)` | `void` | **静默**设置选中下标（`< 0` 清空选中；`>= 0` 夹取到合法范围），不触发事件；若弹层正打开，同步更新“已提交基线” |
| `selected_index() const` / `selected_label() const` | `int` / `std::string_view` | 查询当前下标（无选中为 `-1`）或对应文案（无选中为空串） |
| `has_selection() const noexcept` | `bool` | 判断当前是否选中合法选项 |
| `clear_selection()` | `void` | **静默**清空选中并回到 placeholder 态（若弹层打开则直接关闭，不触发事件） |
| `select(int index)` | `void` | 用户确认路径：禁用、空列表或下标越界时为 no-op；否则关闭弹层、更新下标，并相对打开前已提交基线（关闭态下为当前下标；无选中按 `-1` 计）发生变化时触发一次 `on_change` 与 `selection_changed()` |

#### 浮层、状态与事件

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `open()` / `close()` / `is_open() const` | `void` / `void` / `bool` | 展开或收起选项浮层。禁用或空选项时 `open()` 为 no-op；`open()` 记录已提交基线，若打开前无选中则预览首项 `0`；`close()` 关闭并**静默回退**未提交预览至已提交基线 |
| `set_max_list_height(float height)` / `max_list_height() const noexcept` | `void` / `float` | 设置或查询弹出列表最大视口高度（默认 `320.0F`；`0.0F` 表示仅受视口空间约束）；非有限值或 `< 0.0F` 抛 `std::invalid_argument` |
| `set_disabled(bool disabled)` / `disabled() const` | `void` / `bool` | 禁用或启用控件；设为 `true` 时关闭并回退预览、清除 hover/pressed/focus 并释放场景树焦点 |
| `set_on_change(std::function<void(int)> callback)` | `void` | 确认选中且下标相对已提交基线变化时触发。执行期间控件自保活并拷贝回调，允许在回调内销毁控件或切换页面 |
| `selection_changed() const` | `const reactive::Event<int>&` | 同一次确认变更发出的多播响应式事件（在 `on_change` 之后触发） |

#### 主题、样式与文本管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::SelectRecipeRule rule)` | `void` | 实例级类型化配方覆盖，主题切换时保留并重解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题覆盖（不再跟随全局切换） |
| `visual_state() const` / `resolved_style() const` | `SelectVisualState` / `ResolvedSelectStyle` | 查询当前位掩码状态与已解析样式 |
| `set_text_pipeline(...)` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 同步配置触发框文本、树内选项文本与 portal 浮层选项文本的排版管线 |

---

## 交互行为（键盘、指针与焦点）

`Select` 严格区分**打开态预览（Preview）**与**确认提交（Commit）/ 取消回退（Cancel）**：

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `!disabled() && option_count() > 0` 时可获焦点；失焦自动关闭弹层并**静默回退**未提交预览 |
| `Enter` / `Space` | 关闭时打开弹层；打开时以当前预览项调用 `select(...)` 提交并关闭（仅当相对打开前已提交基线变化时触发一次 `on_change` 与 `selection_changed()`；无选中态打开后直接回车确认第 0 项同样触发一次） |
| `Escape` | 打开时关闭弹层并**静默回退**至打开前已提交下标（打开前无选中则恢复 placeholder 态） |
| `Up` / `Down` / `Home` / `End`（打开态） | 经 `RovingFocus` 垂直移动预览高亮并滚动入视口（**不**触发变更事件） |
| `PageUp` / `PageDown`（打开态） | 在 `RovingFocus` 之前拦截，按 `max(1 行高, 视口高度 - 行高)` 翻页并更新预览高亮；若整表可见则落至首/末项 |
| `Up` / `Down`（关闭态） | 若当前无选中，`Down` 直接提交选中首项、`Up` 直接提交选中末项；若已有选中，仅打开弹层而不改写当前选项 |
| 非空格 ASCII 字符输入（打开态） | 前缀 typeahead 预览匹配（`0.5F` 秒超时由 `on_process(dt)` 衰减，**不**触发变更事件） |
| 鼠标左键 | 点击触发框切换开合（打开态再次点击触发框或浮层外部会关闭并静默回退未提交预览）；点击选项行调用 `select(index)` 立即提交并关闭 |
| 鼠标悬停与滚轮（打开态） | 悬停选项行绘制 `option_hover_fill` 视觉反馈（不改写键盘预览下标）；滚轮在列表视口内按单行高滚动并消费事件 |
| 禁用态或空选项 | 不可聚焦，`open()` / `select()` 为 no-op，忽略键鼠与语义事件 |

---

## 无障碍语义

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::combobox` |
| `label` | 有选中时为 `selected_label()`；无选中时为 `placeholder()` |
| `value` | 有选中时为 `std::to_string(selected_index())`；无选中时为空串 |
| `hint` | 空 |
| `collection` | 保持全零（弹出选项由控件直接绘制，无独立选项语义子节点） |
| `state` | `focusable = !disabled() && option_count() > 0`、`focused`、`disabled`、`expanded = is_open()` |
| `actions` | 可交互时为 `Action::focus \| Action::activate \| Action::increment \| Action::decrement \| Action::set_value`；禁用或空选项时为 `Action::none` |
| 语义动作执行 | `activate` 切换弹层开关；`increment` / `decrement` 步进并提交（无选中时分别选首项 / 末项）；`set_value` 仅接受合法下标的完整十进制整数字符串（空串、负数或越界返回 `false`，不可借空串清空选中） |

---

## 主题、配方与实例级定制

配方类型：`theme::SelectRecipe` / `theme::SelectRecipeRule` / `theme::ResolvedSelectStyle`（由 `default_select_recipe()` 定义基准值）。默认规则按序叠加：`hovered`（`accent` 底 + `ring` 边框）→ `pressed`（`accent` 混入 `foreground` @ `opacity_pressed_overlay`）→ `focused`（开启 `border_focus_ring`）。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `container` | `fill = background`、`border = input`（`1.0F`）、`radius = radius_md`（`8.0F`） | 触发框外壳 |
| `popup` | `fill = popover`、`border = border`（`1.0F`）、`radius = radius_md`（`8.0F`） | 下拉列表面板 |
| `value` / `placeholder` | `foreground` / `muted_foreground`（`TypographyRole::label`，`14.0F`） | 触发框选中值与无选中占位文本 |
| `option` / `option_selected` | `foreground` / `accent_foreground`（`TypographyRole::label`，`14.0F`） | 下拉面板未选中与选中项文本 |
| `option_hover_fill` | `ColorToken::accent` | 选项行指针悬停高亮底色 |
| `focus` | `ColorToken::ring` / `literal(0.0F)`（`focused` 规则为 `border_focus_ring = 2.0F`） | 触发框焦点环 |
| `metrics.height` / `padding_x` / `gap` | `36.0F` / `spacing_md`（`12.0F`） / `4.0F` | 触发框高度、水平内边距、触发框与浮层间距（逻辑 px） |
| `metrics.min_height` / `preferred_width` | `32.0F` / `160.0F` | 弹出列表单行高度 / 默认首选宽度（逻辑 px） |

### 实例级配方覆盖示例

```cpp
auto compact_select = ui.make<widget::Select>(options, 0)
                          .configure([](widget::Select& select) {
                              select.set_override(theme::SelectRecipeRule {
                                  .container_radius = theme::ThemeScalar::token(
                                      theme::ScalarToken::radius_sm
                                  ),
                                  .metrics_height = theme::ThemeScalar::literal(32.0F),
                                  .metrics_min_height = theme::ThemeScalar::literal(28.0F),
                              });
                          })
                          .build();
```

---

## 最佳实践与常见陷阱

- **优先用 `ui.make<widget::Select>(...)` 以自动接入 `OverlayHost`**：直接 `Select::create(...)` 挂入带裁剪的容器（如 `ScrollView`）且祖先树无 `OverlayHost` 时，会退化到树内绘制并受父级裁剪；通过 `BuildContext` 构造可确保弹出面板总能浮在最上层并自动翻转避让屏幕边缘。
- **预览高亮不等于已提交值**：弹层打开期间方向键与 typeahead 仅移动预览高亮，用户按 `Escape`、点击外部或失焦时会静默回退到打开前的已提交下标；业务逻辑应只响应 `on_change` / `selection_changed()`（或绑定的 `Signal<int>`），不要在弹层打开期间把 `selected_index()` 当成最终提交值。
- **无初始选中需显式传 `-1`**：`Select::create({"A", "B"})` 与 `ui.make<Select>({"A", "B"})` 默认选中第 0 项；若表单要求用户显式做出选择，请传入初始 `-1` 或调用 `clear_selection()` 并配置 `placeholder`。

---

## 相关组件

- [`Combobox`](combobox.md) —— 支持键入筛选与可选自由文本的下拉选择框
- [`DropdownMenu`](dropdown_menu.md) —— 用于命令动作、勾选状态与子菜单的弹出菜单
- [`RadioButton`](radio_button.md) —— 少量固定选项的平铺单选组
- [`Tabs`](tabs.md) —— 水平标签页切换栏

---

## 已知边界

- 弹出列表不绘制独立可见滚动条；长列表通过滚轮与键盘漫游/翻页滚动浏览。
- 弹出选项由控件直接绘制，不暴露逐项 `Role::list_item` 子语义节点。
- RTL 布局下的方向键极性沿用共享 `RovingFocus` 的既有边界。
