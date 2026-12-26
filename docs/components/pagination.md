# Pagination

`Pagination` 用于在多页数据集之间执行上一页、下一页与指定页码跳转。它根据总页数、当前页与邻页数量自动计算可见页码窗口并插入省略号（`…`），以单一 Tab 停靠点配合组内水平键盘漫游（`RovingFocus`）完成无障碍与键鼠导航。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/pagination_dark.png">
  <img alt="Pagination 组件外观预览" src="images/pagination_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/pagination.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Pagination>(page_count, current_page)` / `ui.make<widget::Pagination>(signal, page_count)` |
| 直接工厂 | `widget::Pagination::create(theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::navigation`（`page_count < 1` 时为 `Role::none`） |
| 主题配方 | `theme::PaginationRecipe` / `theme::PaginationRecipeRule` / `theme::ResolvedPaginationStyle` |

---

## 何时使用

当数据按固定页大小分批加载或分页展示，且用户需要感知总页数并跳转到指定页码时使用 `Pagination`。如果列表数据已在客户端全量就绪且适合连续滚动浏览，应优先考虑虚拟化视图：

| 场景 | 建议 |
| --- | --- |
| 搜索结果、审计日志、服务端分页表格的页码切换 | **本组件**（`Pagination`） |
| 数千行本地/流式数据的连续滚动浏览（无需分页条） | 改用虚拟化 [`DataTable`](data_table.md) 或 [`ListView`](list_view.md) |
| 展示多级目录路径并回溯上级页面 | 改用 [`Breadcrumb`](breadcrumb.md) |
| 在固定数量的同级内容分类之间切换 | 改用 [`Tabs`](tabs.md) |
| 在若干互斥工具栏选项中单选 | 改用 [`ToggleGroup`](toggle_group.md) |

---

## 快速开始

### 声明式写法（推荐）

传入 `reactive::Signal<int>&` 与总页数即可一键建立双向绑定；未绑定信号时可直接传入总页数与初始当前页（1-based）：

```cpp
#include <nandina/widget/pagination.hpp>

auto& current_page = ui.signal<int>(1);

auto pager = ui.make<widget::Pagination>(current_page, 12)
                 .build();
```

### 直接构造写法

脱离 `BuildContext` 时可使用静态工厂 `Pagination::create(...)` 并分别配置页数与事件回调：

```cpp
auto pager = widget::Pagination::create();
pager->set_page_count(10);
pager->set_current_page(1);
pager->set_on_page_change([](int page) {
    // 响应用户翻页（1-based）
});
```

---

## 常见用法

### 双向信号绑定与数据联动

通过 `ui.make<widget::Pagination>(signal, page_count)` 建立双向同步后，既可由用户点击/键盘翻页自动写回 `signal`，也可在业务重置筛选条件时直接 `signal.set(1)` 静默回到首页：

```cpp
auto& page = ui.signal<int>(1);
auto& summary = ui.computed<std::string>([&page] {
    return "当前显示第 " + std::to_string(page.get()) + " 页数据";
});

auto section = ui.column(
    ui.make<widget::Label>(summary),
    ui.make<widget::Pagination>(page, 20),
    ui.make<widget::Button>("回到第 1 页")
        .treatment(theme::ButtonTreatment::outlined)
        .on_click([&page] { page.set(1); })
).gap(12.0F);
```

### 调整邻页数量与监听多播事件

`set_sibling_count(int)` 控制当前页左右两侧各显示多少个紧邻页码（默认 `1`）；除单回调 `set_on_page_change(...)` 外，也可通过 `page_changed()` 挂载多个订阅者：

```cpp
auto pager = ui.make<widget::Pagination>(25, 10)
                 .configure([](widget::Pagination& p) {
                     p.set_sibling_count(2); // 展示 1 … 8 9 [10] 11 12 … 25
                 })
                 .build();

ui.connect(pager->page_changed(), [](int next_page) {
    // 拉取对应页数据或记录埋点
});
```

### 条件隐藏与禁用态

当 `page_count < 1`（例如空结果集设为 `0`）时，`Pagination` 自动塌缩为 `0 × 0`、不绘制且不可聚焦，无需额外的条件包装节点；在异步加载新页期间则可开启 `.disabled(true)` 冻结输入：

```cpp
auto& loading = ui.signal<bool>(false);
auto pager = ui.make<widget::Pagination>(8, 1).build();
ui.bind(pager, &widget::Pagination::set_disabled, loading);
```

---

## 外观、变体与状态

`Pagination` 的可见序列由四种绘制槽位组成，按配方区分视觉层次：

| 槽位类型 | 视觉外观（默认配方） | 说明 |
| --- | --- | --- |
| 普通页码 / `<` / `>`（`item` + `label`） | 透明底、`radius_md`（8 px）圆角、`foreground` 文本；悬停叠 `item_hover`（`accent` @ 10% alpha） | 边界处不可用的 `<`（第 1 页）与 `>`（末页）文字乘以 `opacity_disabled`（`0.45`）并跳过悬停与漫游 |
| 当前页（`item_active` + `label_active`） | `primary` 实心底、`primary_foreground` 反色文本 | 明确高亮当前所在页码 |
| 省略号 `…`（`ellipsis`） | 透明底、`muted_foreground` 文本（受 `enabled = false` 弱化） | 仅作视觉截断提示，不可点击、不可悬停、不可聚焦 |

### 视觉状态（`theme::PaginationVisualState`）

按优先级依次为：`disabled` > `focused` > `normal`。

- `focused`：通过默认规则把 `focus_ring_width` 从 `0` 开启为 `border_focus_ring`（2 px），在当前漫游焦点的槽位外绘制焦点环。
- `disabled`：解析末尾由 `apply_pagination_disabled` 将容器、普通槽位、悬停层、激活槽位、文本与省略号颜色 alpha 统一乘以 `ScalarToken::opacity_disabled`（`0.45`），并将焦点环 alpha 置为 `0`。

---

## 结构与槽位

`Pagination` 没有子控件槽位，所有槽位均按内部模型直接绘制：

- **页码窗口规则**：
  - `page_count < 1`：无可见槽位，尺寸塌缩为 `0 × 0`，`current_page()` 为 `0`。
  - `page_count <= sibling_count * 2 + 5`：全量展开 `1..page_count`，避免出现只省略 1 页的“伪省略号”（如 `1 … 3`）。
  - 其余情况：保留首页 `1`、末页 `page_count` 以及 `[current_page - sibling_count, current_page + sibling_count]`，并在相邻页码差值 `> 1` 处插入 `…`（`U+2026`）。
  - 首尾始终附带上一页（`<`）与下一页（`>`）槽位（使用 ASCII 尖括号避免字体缺字）。
- **几何排布**：所有槽位均为 `metrics.box_size × metrics.box_size`（默认 `32 × 32` px）正方形，按 `metrics.gap`（默认 4 px）水平排布并垂直居中。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式静态构造 | `ui.make<widget::Pagination>(int page_count = 0, int current_page = 1)` | 创建 `NodeBuilder<Pagination>`，自动注入 `ui.theme()` 并配置总页数与初始页 |
| 声明式双向绑定 | `ui.make<widget::Pagination>(reactive::Signal<int>& current_page, int page_count)` | 初始同步 `current_page.get()`，并双向绑定 `set_current_page` 与 `page_changed()` |
| 静态工厂 | `Pagination::create(theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Pagination>`（初始 `page_count = 0`） |
| 构造函数 | `explicit Pagination(theme::NanTheme theme = theme::default_theme())` | 直接构造 |

### 构建器链式方法（`NodeBuilder<Pagination>`）

> 通用 `scene::NanControl` 布局约束（`.width(...)`、`.height(...)`、`.anchor_to(...)` 等）、表现方法与 `.configure(...)` 同样适用。
> 注意：`set_page_count(...)`、`set_current_page(...)`、`set_sibling_count(...)`、`set_on_page_change(...)`、`set_override(...)` 与 `set_theme(...)` 无独立链式简写，请在 `ui.make<Pagination>(...)` 传参或通过 `.configure(...)` / 实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### 实例方法参考

#### 分页数据与状态

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_page_count(int count)` / `page_count() const` | `void` / `int` | 设置或查询总页数；负值按 `0` 处理。**静默**钳制 `current_page` 到 `[1, page_count]`（无页时为 `0`）；设为 `< 1` 时清空悬停与焦点（若持有场景树焦点则主动释放） |
| `set_current_page(int page)` / `current_page() const` | `void` / `int` | **静默**设置或查询 1-based 当前页（自动钳制到 `[1, page_count]`，无页时为 `0`），**不会**触发 `on_page_change` 与 `page_changed()` |
| `set_sibling_count(int siblings)` / `sibling_count() const` | `void` / `int` | 设置或查询当前页两侧各自显示的邻页数量（默认 `1`，负值钳制为 `0`） |
| `set_disabled(bool disabled)` / `disabled() const` | `void` / `bool` | 启用或禁用分页器；设为 `true` 时清除悬停与焦点，并在持有场景树焦点时释放焦点 |

#### 翻页激活与事件

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `go_to_page(int page)` | `void` | **用户激活路径**：非禁用且 `page_count >= 1` 时钳制目标页；仅当目标页与当前页不同时更新状态并同步触发 `on_page_change` 与 `page_changed()`。执行期间自保活并拷贝回调，允许回调内销毁控件或切换页面 |
| `set_on_page_change(std::function<void(int)> callback)` | `void` | 安装翻页单回调（接收 1-based 新页码）；仅由用户交互、语义动作或 `go_to_page()` 触发 |
| `page_changed() const` | `const reactive::Event<int>&` | 多播翻页响应式事件（在 `on_page_change` 之后触发） |

#### 槽位内省查询（测试与辅助工具）

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `visible_item_count() const` | `std::size_t` | 返回当前可见槽位总数（含 `<`、页码、`…`、`>`） |
| `roving_member_count() const` | `std::size_t` | 返回内部 `RovingFocus` 成员数（与 `visible_item_count()` 一致） |
| `focused_item_index() const` | `int` | 返回当前持有漫游焦点的槽位下标（`-1` 表示无） |
| `item_is_page(std::size_t index) const` | `bool` | 判断指定槽位是否为数字页码（`<` / `>` / `…` 或越界返回 `false`） |
| `item_page(std::size_t index) const` | `int` | 查询指定槽位对应的页码（非数字页码或越界返回 `0`） |

#### 主题、样式与管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::PaginationRecipeRule rule)` | `void` | 类型化增量覆盖；全局主题或亮暗模式切换时保留并重新解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（不再跟随全局切换） |
| `visual_state() const` / `resolved_style() const` | `PaginationVisualState` / `ResolvedPaginationStyle` | 查询当前视觉态与已解析样式 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 注入默认文本管线与字体上下文（翻页重建槽位文本时自动沿用） |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `!disabled() && page_count() >= 1` 时整条分页器作为一个焦点停靠点获取焦点；默认漫游焦点落在当前页码槽位 |
| `Left` / `Right` | 经 `RovingFocus`（`focus_only` + `horizontal` + `loop = true`）在可用槽位间水平移动焦点环（支持按键 repeat），自动跳过 `…` 与边界禁用的 `<`/`>`，两端环绕；**不直接翻页** |
| `Home` / `PageUp`、`End` / `PageDown` | 分别跳到首个 / 末个可用槽位（支持 repeat） |
| `Enter` / `Space` | 首次按下（非 repeat）激活当前漫游焦点所在槽位，触发翻页与事件并消费事件 |
| `Escape` / `Up` / `Down` | 不处理，交由外层容器处理 |
| 指针移动 / 移出 | 命中某个可用槽位时绘制 `item_hover` 叠加态；移出控件时清除悬停 |
| 鼠标左键按下 | 命中槽位时将漫游焦点移至该槽位并立即激活（对禁用的 `<`/`>` 或 `…` 无效），消费事件 |
| 禁用态（`disabled == true`） | `is_focusable()` 返回 `false`，忽略所有键鼠与语义动作 |

---

## 无障碍语义

当 `page_count() < 1` 时返回空语义（`Role::none`）；`page_count() >= 1` 时以 `Pagination::semantics_properties()` 与 `on_semantics_action()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::navigation` |
| `label` | `"Page X of Y"`（其中 `X = current_page()`，`Y = page_count()`） |
| `value` | 当前页码字符串（`std::to_string(current_page())`） |
| `hint` | 空 |
| `state` | `focusable = !disabled()`、`focused`、`disabled` |
| `actions` | 禁用时为 `Action::none`；启用时为 `Action::focus \| Action::activate \| Action::increment \| Action::decrement \| Action::set_value` |
| 语义动作执行 | `increment` 在未达末页时调用 `go_to_page(current_page + 1)`；`decrement` 在未达首页时调用 `go_to_page(current_page - 1)`；`activate` 激活当前漫游槽位（若该槽位无效或禁用返回 `false`）；`set_value` 以 `std::from_chars` 严格解析完整十进制整数（含非法字符或溢出返回 `false`）后调用 `go_to_page(requested)` |

---

## 主题、配方与实例级定制

默认配方由 `default_pagination_recipe()` 定义；默认 `DesignSystem` 包含 1 条内置规则：当 `state == PaginationVisualState::focused` 时将 `focus_ring_width` 设为 `ScalarToken::border_focus_ring`（2 px）。

| 配方字段（`PaginationRecipeRule`） | 默认值 | 说明 |
| --- | --- | --- |
| `container_fill` / `container_border` / `container_border_width` | `transparent(background)` / `transparent(background)` / `0.0F` | 整条容器背景与边框 |
| `container_radius` | `ScalarToken::radius_md`（默认 8 px） | 整条容器圆角 |
| `item_fill` / `item_border` / `item_border_width` / `item_radius` | 透明 / 透明 / `0.0F` / `radius_md`（8 px） | 普通页码与 `<`/`>` 槽位外观 |
| `item_hover` | `ThemeColor::with_alpha(ColorToken::accent, ScalarToken::opacity_hover_overlay)`（alpha `0.10`） | 可用槽位悬停叠加层 |
| `item_active_fill` / `item_active_border` / `item_active_border_width` / `item_active_radius` | `ColorToken::primary` / `transparent(primary)` / `0.0F` / `radius_md`（8 px） | 当前页码高亮槽位外观 |
| `label_color` / `label_font_size` | `ColorToken::foreground` / `typography_role_label`（默认 14 px） | 普通槽位文本样式（`TypographyRole::label`） |
| `label_active_color` / `label_active_font_size` | `ColorToken::primary_foreground` / `typography_role_label`（默认 14 px） | 当前页文本样式（`TypographyRole::label`） |
| `ellipsis_color` | `ColorToken::muted_foreground` | 省略号 `…` 文本颜色 |
| `focus_ring_color` / `focus_ring_width` | `ColorToken::ring` / `0.0F`（`focused` 规则开启 `border_focus_ring`，2 px） | 聚焦槽位外框焦点环 |
| `metrics_box_size` | `32.0F` | 单个方形槽位边长（逻辑 px） |
| `metrics_gap` | `ScalarToken::spacing_xs`（默认 4 px） | 相邻槽位水平间距 |
| `metrics_padding_x` / `metrics_min_height` | `0.0F` / `0.0F` | 容器左右内边距与最小高度 |

### 实例级配方覆盖示例

```cpp
auto round_pager = ui.make<widget::Pagination>(15, 3)
                       .configure([](widget::Pagination& p) {
                           p.set_override(theme::PaginationRecipeRule {
                               .item_radius = theme::ThemeScalar::token(
                                   theme::ScalarToken::radius_full
                               ),
                               .item_active_radius = theme::ThemeScalar::token(
                                   theme::ScalarToken::radius_full
                               ),
                               .metrics_box_size = theme::ThemeScalar::literal(36.0F),
                           });
                       })
                       .build();
```

---

## 最佳实践与常见陷阱

- **`set_current_page()` 静默、`go_to_page()` 触发事件**：外部根据路由参数或筛选重置同步页码请用 `set_current_page()`（或写回绑定的 `Signal<int>`），避免触发二次请求；仅当希望模拟用户翻页并驱动所有订阅者时调用 `go_to_page()`。
- **页码为 1-based，且空集合时 `current_page()` 为 `0`**：不要把 `0` 当作第一页下标传入；先 `set_page_count(N)` 再 `set_current_page(p)`，否则在 `page_count == 0` 期间调用 `set_current_page(3)` 会被立即钳制为 `0`。
- **大页码（如 4~5 位数）下适当增大 `metrics_box_size`**：默认槽位为 `32 × 32` 逻辑像素且文本按 `clip` 单行绘制；若总页数可能达到数千页，建议通过 `set_override({.metrics_box_size = ThemeScalar::literal(40.0F)})` 为数字留出余量。
- **翻页后漫游焦点自动同步到新当前页**：如果用户在第 1 页时点按 `>` 翻到第 2 页，或翻到末页导致 `>` 禁用，模型重建后会重新把漫游焦点对齐到当前页槽位，防止焦点悬空在失效槽位上。

---

## 相关组件

- [`Breadcrumb`](breadcrumb.md) —— 表达页面在多级层级结构中的位置与回溯链接
- [`Tabs`](tabs.md) —— 在有限个平级视图或分类之间切换
- [`ToggleGroup`](toggle_group.md) —— 协调一组开关按钮的单选/多选与键盘漫游
- [`DataTable`](data_table.md) —— 支持虚拟化滚动、排序与选择的数据表格
- [选择与导航的键盘模型](selection_and_navigation.md) —— `RovingFocus` 在各导航组件中的统一键盘规范

---

## 已知边界

- 页码与 `<` / `>` 槽位为容器直接绘制，不作为独立场景子控件存在，因此辅助技术仅能读取容器级 `Role::navigation` 与 `"Page X of Y"`，无法逐个播报或聚焦单个页码子节点（可通过语义 `increment` / `decrement` / `set_value` / `activate` 完整翻页）。
- 内置不提供“每页条数选择器”或“跳页输入框”；如需此类复合分页栏，请在水平 `Row` 中与 [`Select`](select.md) 或 [`TextField`](text_field.md) 组合。
- 尚无针对 RTL 书写方向的左右方向键反转逻辑。
