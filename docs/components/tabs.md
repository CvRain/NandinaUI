# Tabs

`Tabs` 是水平单选标签栏，用于在同一视图区域内切换互斥分组或子面板（如“概览 / 详情 / 日志”或“常规 / 外观 / 快捷键”）。它内置平滑移动的下划线指示条动画、全单元命中热区、支持单项与整栏两种禁用粒度、`RovingFocus` 键盘漫游与类型前缀跳转，并为每个标签自动维护 `Role::tab` 无障碍子节点。

> `Tabs` 仅负责标签栏本体，**不包含内容面板（tabpanel）槽位**；内容区由调用方根据选中下标或绑定的 `Signal<int>` 自由组合。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/tabs_dark.png">
  <img alt="Tabs 组件外观预览" src="images/tabs_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/tabs.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Tabs>(labels, selected)` / `ui.make<widget::Tabs>(signal, labels)` |
| 直接工厂 | `widget::Tabs::create(labels = {}, theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::tab_list`（根）+ 逐项子 `semantics::Role::tab` |
| 主题配方 | `theme::TabsRecipe` / `theme::TabsRecipeRule` / `theme::ResolvedTabsStyle` |

---

## 何时使用

| 场景 | 建议 |
| --- | --- |
| 在同一页面区域内切换若干互斥内容视图 | **本组件**（`Tabs`） |
| 工具栏风格的按钮式单选/多选开关组（如左/中/右对齐） | 改用 [`ToggleGroup`](toggle_group.md) |
| 表单字段中从下拉列表选择单个选项 | 改用 [`Select`](select.md) |
| 展示当前层级路径并支持向上跳转 | 改用 [`Breadcrumb`](breadcrumb.md) |
| 跨页面路由跳转（独立生命周期与返回栈） | 使用 `NanRouter` 配合导航栏 [`Button`](button.md) |

---

## 快速开始

### 声明式写法（推荐）

传入 `reactive::Signal<int>` 可建立双向绑定，再配合 `ui.computed(...)` 与 `ui.when(...)` 联动内容面板：

```cpp
#include <nandina/widget/tabs.hpp>

auto& active_tab = ui.signal<int>(0);
auto& is_general = ui.computed<bool>([&active_tab] { return active_tab.get() == 0; });

auto page = ui.column(
    ui.make<widget::Tabs>(active_tab, std::vector<std::string> {"常规", "高级"}),
    ui.when(
        is_general,
        [](widget::BuildContext branch) {
            return branch.make<widget::Label>("常规设置内容").build();
        },
        [](widget::BuildContext branch) {
            return branch.make<widget::Label>("高级设置内容").build();
        }
    )
).gap(12.0F);
```

### 直接构造写法

```cpp
auto tabs = widget::Tabs::create({"概览", "指标", "日志"});
tabs->set_selected_index(0);
tabs->set_on_change([](int index) {
    // 响应用户点击、键盘切换或语义动作导致的标签变更
});
```

---

## 常见用法

### 单项禁用（保留整栏可交互）

使用 `.tab_disabled(index, true)` 或 `set_tab_disabled(index, true)` 可单独禁用某个未开放或无权限的标签；键盘漫游会自动跳过禁用项，点击禁用项区域也不会误切到相邻标签：

```cpp
auto& tab = ui.signal<int>(0);

auto bar = ui.make<widget::Tabs>(tab, std::vector<std::string> {"概览", "账单（无权限）", "日志"})
               .tab_disabled(1, true)
               .build();
```

### Segmented / Pill 风格标签栏定制

默认配方采用底部下划线风格（容器与选中背景均透明）。借助 `TabsRecipeRule`，可把同一个 `Tabs` 组件轻松定制为 shadcn 风格的胶囊分段（Segmented Pill）外观：

```cpp
auto segmented = ui.make<widget::Tabs>(active_tab, std::vector<std::string> {"日", "周", "月"})
                     .configure([](widget::Tabs& tabs) {
                         tabs.set_override(theme::TabsRecipeRule {
                             .container_fill = theme::ThemeColor::token(theme::ColorToken::muted),
                             .container_radius = theme::ThemeScalar::token(
                                 theme::ScalarToken::radius_md
                             ),
                             .selected_background_fill = theme::ThemeColor::token(
                                 theme::ColorToken::background
                             ),
                             .selected_background_radius = theme::ThemeScalar::token(
                                 theme::ScalarToken::radius_sm
                             ),
                             .indicator_color = theme::ThemeColor::transparent(
                                 theme::ColorToken::primary
                             ),
                             .metrics_padding_x = theme::ThemeScalar::literal(6.0F),
                         });
                     })
                     .build();
```

### 多标签联动与 `selection_changed()` 事件

```cpp
auto tabs = ui.make<widget::Tabs>(std::vector<std::string> {"代码", "预览", "控制台"}, 0)
                .build();

ui.connect(tabs->selection_changed(), [](int index) {
    // 多个观察者监听标签切换
});
```

---

## 外观、变体与状态

`Tabs` 无独立语义变体枚举，整栏交互状态由 `theme::TabsVisualState` 控制（优先级 `disabled > focused > normal`）：

| 状态 | 触发条件 | 默认配方效果 |
| --- | --- | --- |
| `normal` | 默认态 | 未选中标签 `muted_foreground`，选中标签 `foreground` + 底部 `2.0F` px `primary` 指示条 |
| `focused` | 持有键盘焦点且存在可用标签 | 启用 `border_focus_ring`（`2.0F`）焦点环；画在当前选中标签上（若当前选中项处于单项禁用但仍有其他可用项，则回退画在整栏容器上） |
| `disabled` | `set_disabled(true)` | `label` / `label_selected` / `indicator` 颜色 alpha 乘 `opacity_disabled`（`0.45F`） |

**单项禁用着色规则**：单项禁用时，仅该标签的 `label` / `label_selected` 颜色 alpha 乘以 `opacity_disabled`（`0.45F`）；整栏禁用时统一走整栏配方，避免重复衰减。两种禁用均在 `set_override()` 之前施加，因此实例覆盖中显式指定的文字颜色仍优先生效。

---

## 结构与槽位

`Tabs` **无内容面板槽位**，标签文案通过 `std::vector<std::string>` 提供：

- 内部以 `primitives::Text` 列表绘制各标签文字；
- 内部自动创建并同步等数量的轻量语义子节点（`TabSemanticsNode`，`Role::tab`，不参与指针命中，专责为无障碍树提供每项标签的独立边界、选中态与 `Action::activate`）；
- 用户切换选中项且处于挂载状态（`label_count() > 1`）时，下划线指示条的 `x` 与宽度由 `motion::AnimatedProperty<float>` 经 `AnimationHost` 在 `tokens.motion.medium_duration`（`0.20F` 秒）内平滑过渡（程序化 `set_selected_index()` 或未挂载时直接吸附，无动画）。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式静态构造 | `ui.make<widget::Tabs>(std::vector<std::string> labels = {}, int selected = 0)` | 创建 `NodeBuilder<Tabs>`，自动注入 `ui.theme()` 并静默设置初始下标 |
| 声明式双向绑定 | `ui.make<widget::Tabs>(reactive::Signal<int>& selected, std::vector<std::string> labels)` | 初始同步 `selected.get()`，并双向绑定 `set_selected_index` 与 `selection_changed()` |
| 静态工厂 | `Tabs::create(std::vector<std::string> labels = {}, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Tabs>`（默认选中下标 `0`） |
| 构造函数 | `explicit Tabs(std::vector<std::string> labels = {}, theme::NanTheme theme = theme::default_theme())` | 直接构造 |

### 构建器链式方法（`NodeBuilder<Tabs>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束与 `.configure([](widget::Tabs& t) { ... })` 同样适用。
> 注意：`set_labels(...)`、`set_selected_index(...)`、`set_override(...)` 与 `set_theme(...)` 无独立链式简写，请通过 `.configure(...)` 调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.tab_disabled(index, value)` | `std::size_t, bool` | 调用 `set_tab_disabled(index, value)` |
| `.on_change(handler)` | `std::function<void(int)>` | 安装作用域守卫的切换回调（`set_on_change`） |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### 实例方法参考

#### 标签列表与选中控制

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_labels(std::vector<std::string> labels)` | `void` | 替换全部标签文案，**清空所有单项禁用标记**，保留整栏 `disabled()` 状态，重置 typeahead 缓冲并将 `selected_index()` 夹取到新范围（空列表置 `0`）；若变为空列表则释放焦点 |
| `label_count() const` / `label(std::size_t index) const` | `std::size_t` / `std::string_view` | 查询标签总数或指定下标文案（越界返回空串） |
| `set_tab_disabled(std::size_t index, bool disabled)` / `tab_disabled(std::size_t index) const` | `void` / `bool` | 设置或查询单项禁用标记（默认 `false`，独立于整栏禁用）。越界写入忽略，越界查询返回 `false`。禁用当前选中项会保留当前选中值与指示条且不触发事件；若禁用最后一项可用标签，会先完成状态与语义更新再释放焦点 |
| `set_selected_index(int index)` | `void` | **静默**设置选中下标（夹取至 `[0, label_count() - 1]`），**允许同步到禁用项**，立即停止旧指示条动画并直接吸附到新目标，不触发事件 |
| `selected_index() const` / `selected_label() const` | `int` / `std::string_view` | 查询当前选中下标与文案 |
| `select(int index)` | `void` | 用户激活切换：先夹取下标；若整栏禁用、目标项禁用或下标未变化则不操作；变化时启动指示条平滑动画并触发 `on_change` 与 `selection_changed()` |

#### 状态与事件

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_disabled(bool disabled)` / `disabled() const` | `void` / `bool` | 整栏禁用或启用；设为 `true` 时清除悬停与焦点并释放场景树焦点 |
| `set_on_change(std::function<void(int)> callback)` | `void` | 用户切换选中项时触发。执行期间控件自保活并拷贝回调，允许在回调内销毁控件或替换标签 |
| `selection_changed() const` | `const reactive::Event<int>&` | 同一次用户切换发出的多播响应式事件（在 `on_change` 之后触发） |

#### 主题、样式与文本管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::TabsRecipeRule rule)` | `void` | 实例级类型化配方覆盖，主题切换时保留并重解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题覆盖（不再跟随全局切换） |
| `visual_state() const` / `resolved_style() const` | `TabsVisualState` / `ResolvedTabsStyle` | 查询整栏视觉状态与解析后的常规样式 |
| `set_text_pipeline(...)` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 配置全部标签文本的排版与字体上下文（后续 `set_labels()` 重建文本时自动继承） |

---

## 交互行为（键盘、指针与焦点）

内部使用 `RovingFocus`（`RovingMovement::selection_only`、`RovingOrientation::horizontal`、键盘模式默认循环）：

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 整栏未禁用且至少存在一个可用标签时可获焦点；焦点落在 `Tabs` 上 |
| `Left` / `Right` | 从当前选中下标出发，循环切换到上一个 / 下一个**可用**标签（跳过禁用项，支持按键 repeat） |
| `Home` / `PageUp` | 跳至首个可用标签 |
| `End` / `PageDown` | 跳至末个可用标签 |
| `Up` / `Down` | 不处理 |
| 非空格 ASCII 字符输入 | 仅在可用标签中执行大小写不敏感前缀匹配（`0.5F` 秒超时由 `on_process(dt)` 衰减） |
| 鼠标左键按下 | 按全单元命中热区激活对应可用标签；禁用项占用其自身热区且点击不产生切换 |
| 整栏禁用或全部标签禁用 | 自动释放焦点（先更新状态与语义子节点，再自保活分发失焦事件），忽略键鼠与文本输入；恢复任意可用项后可重新聚焦 |

**全单元命中热区规则**：`hit_index()` 与 `Role::tab` 语义子节点共用完全一致的单元边界——每个单元占标签栏全高，水平区间左闭右开 `[left, right)`；首项包含左侧 `padding_x`，末项包含右侧 `padding_x`，相邻标签文字之间的 `gap` 平分且中点归右侧标签；末项右缘截断于控件右界，拉伸超出自然宽度的尾部空白不会误触切换。

---

## 无障碍语义

| 节点 | 属性与说明 |
| --- | --- |
| 根容器（`Tabs`） | `role = Role::tab_list`，`label = selected_label()`，`value = std::to_string(selected_index())`。`state`：`focusable = is_focusable()`、`focused`、`disabled = disabled() \|\| (!empty && !is_focusable())`。`actions`：可聚焦时为 `focus \| increment \| decrement \| set_value`，否则为 `none` |
| 根容器语义动作 | `increment` / `decrement` 跳过禁用项步进到下一/上一可用标签，**到边界保持原选且不循环**；`set_value` 严格按完整十进制整数解析并夹取范围，若目标项禁用则返回 `false` |
| 子标签节点（逐项） | `role = Role::tab`，几何边界与指针命中单元完全一致。`label = labels_[i]`，`state = {focusable = false, focused = owner_focused && selected && !disabled, disabled = whole_disabled \|\| tab_disabled(i), selected}`；`actions = disabled ? none : Action::activate`（激活复用用户切换路径并自保活）；`collection = {pos_in_set = i + 1, set_size = label_count(), level = 0}`（禁用项仍计入位置与总数） |

---

## 主题、配方与实例级定制

配方类型：`theme::TabsRecipe` / `theme::TabsRecipeRule` / `theme::ResolvedTabsStyle`（由 `default_tabs_recipe()` 定义基准值）。默认规则在 `TabsVisualState::focused` 下将 `focus_ring_width` 设为 `ScalarToken::border_focus_ring`（`2.0F`）。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `container` | 透明底、无边框、`radius = 0.0F` | 整条标签栏外壳 |
| `selected_background` | 透明底、无边框、`radius = 0.0F` | 选中标签胶囊背景（`fill.alpha() > 0` 时绘制） |
| `label` / `label_selected` | `muted_foreground` / `foreground`（`TypographyRole::label`，`14.0F`） | 未选中与选中标签排版 |
| `indicator` / `indicator_thickness` | `ColorToken::primary` / `literal(2.0F)` | 底部平滑过渡指示条颜色与厚度（透明或厚度 `<= 0` 时跳过） |
| `focus` | `ColorToken::ring` / `literal(2.0F)` | 焦点环样式（仅在聚焦、非禁用且焦点提示可见时绘制） |
| `metrics.padding_x` / `metrics.gap` / `metrics.min_height` | `literal(0.0F)` / `spacing_lg`（`16.0F`） / `literal(36.0F)` | 水平内边距、标签间距与最小高度（逻辑 px） |

> 性能细节：单项禁用本身不改变布局度量；聚焦、失焦或整栏禁用切换时，仅当实际字体度量、`gap`、`padding_x` 或 `min_height` 变化时才触发布局重排并更新语义边界，纯颜色变化仅触发重绘。

### 实例级配方覆盖示例

```cpp
auto tall_tabs = ui.make<widget::Tabs>(labels, 0)
                     .configure([](widget::Tabs& tabs) {
                         tabs.set_override(theme::TabsRecipeRule {
                             .indicator_thickness = theme::ThemeScalar::literal(3.0F),
                             .metrics_gap = theme::ThemeScalar::literal(24.0F),
                             .metrics_min_height = theme::ThemeScalar::literal(42.0F),
                         });
                     })
                     .build();
```

---

## 最佳实践与常见陷阱

- **替换标签会重置所有单项禁用状态**：调用 `set_labels(...)` 会清空先前通过 `set_tab_disabled(...)` 设置的禁用标记（整栏 `disabled()` 保留）；动态更新标签列表后如需继续禁用某些项，请重新调用 `set_tab_disabled(...)`。
- **程序化 `set_selected_index()` 允许落在禁用项上**：这是为了保持与外部 `Signal<int>` 的状态同步不失真；用户点击、键盘漫游与语义 `set_value` 均会拒绝禁用项。若不希望禁用当前标签后仍停留在禁用页，应在禁用时主动调用 `set_selected_index(...)` 切到可用标签。
- **在内容面板之间切换时留意构建上下文**：搭配 `ui.when(...)` 切换内容页时，分支 lambda 应使用参数传入的 `widget::BuildContext`，避免捕获外层 `ui` 引用。

---

## 相关组件

- [`ToggleGroup`](toggle_group.md) —— 按钮外观的单选/多选切换组
- [`Select`](select.md) —— 紧凑下拉单选框
- [`Breadcrumb`](breadcrumb.md) —— 层级路径面包屑导航
- [`Pagination`](pagination.md) —— 列表页码导航器

---

## 已知边界

- 仅提供标签栏本体，不内置 `tabpanel` 内容槽位与自动内容关联语义。
- 暂不支持超宽标签栏的横向溢出滚动或折叠菜单。
- 暂不支持 RTL 布局下的 `Left` / `Right` 方向键极性反转。
