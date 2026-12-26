# Breadcrumb

`Breadcrumb` 用于以“可点击上级链接 + 分隔符 + 当前页文本”的横向路径展示用户在层级结构中的当前位置，方便快速回溯任意祖先层级。可点击条目由内部 `BreadcrumbLink` 子控件承担键盘焦点与激活，当前页及无回调条目以静态文本呈现。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/breadcrumb_dark.png">
  <img alt="Breadcrumb 组件外观预览" src="images/breadcrumb_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/breadcrumb.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Breadcrumb>()` |
| 直接工厂 | `widget::Breadcrumb::create(theme = theme::default_theme())` |
| 语义角色 | 容器 `semantics::Role::navigation`；可点击条目 `semantics::Role::link` |
| 主题配方 | `theme::BreadcrumbRecipe` / `theme::BreadcrumbRecipeRule` / `theme::ResolvedBreadcrumbStyle` |

---

## 何时使用

当页面处于两层及以上的目录、文档、设置或面包屑路由层级，且用户需要理解当前位置并一键返回上级时使用 `Breadcrumb`。对于同级视图切换或序列分页，应选用更贴合语义的导航控件：

| 场景 | 建议 |
| --- | --- |
| 展示多级路径（如“工作区 / 项目 / 成员权限”）并支持跳转上级 | **本组件**（`Breadcrumb`） |
| 在同一层级下的多个平行面板或视图之间切换 | 改用 [`Tabs`](tabs.md) |
| 在大量分页结果之间按页码前后翻页 | 改用 [`Pagination`](pagination.md) |
| 展示可展开/收起的深层树形目录供持续浏览与选择 | 改用 [`TreeView`](tree_view.md) |
| 仅需要单个独立的返回动作或工具栏操作 | 改用 [`Button`](button.md) 或 [`ButtonGroup`](button_group.md) |

---

## 快速开始

### 声明式写法（推荐）

通过 `BuildContext`（`ui`）构造会自动继承当前主题，并在 `.configure(...)` 中按层级顺序追加路径条目。最后一项通常不传回调，作为当前页静态文本展示：

```cpp
#include <nandina/widget/breadcrumb.hpp>

auto trail = ui.make<widget::Breadcrumb>()
                 .configure([](widget::Breadcrumb& bc) {
                     bc.add_item("工作区", [] { /* 跳转工作区首页 */ });
                     bc.add_item("设计系统", [] { /* 跳转设计系统 */ });
                     bc.add_item("色彩令牌");
                 })
                 .build();
```

### 直接构造写法

脱离 `BuildContext` 时可使用静态工厂 `Breadcrumb::create(...)`：

```cpp
auto trail = widget::Breadcrumb::create();
trail->set_separator(">");
trail->add_item("首页", [] { /* 导航至首页 */ });
trail->add_item("设置", [] { /* 导航至设置 */ });
trail->add_item("外观");
```

---

## 常见用法

### 自定义分隔符与路径层级

分隔符默认为 `"/"`，可通过 `set_separator(...)` 替换为 `">"`、`"›"` 或其他短文本字形；更换分隔符会同步更新无障碍完整路径文本：

```cpp
auto docs_trail = ui.make<widget::Breadcrumb>()
                      .configure([](widget::Breadcrumb& bc) {
                          bc.set_separator(">");
                          bc.add_item("文档", [] { /* 返回文档根目录 */ });
                          bc.add_item("组件参考", [] { /* 返回组件列表 */ });
                          bc.add_item("Breadcrumb");
                      })
                      .build();
```

### 结合路由或状态动态刷新路径

当当前目录路径由响应式状态驱动时，可先调用 `clear()` 清空旧条目（连同旧的内部链接子控件），再按新路径重建：

```cpp
auto& segments = ui.signal<std::vector<std::string>>({"根目录", "资源", "图标"});
auto trail = ui.make<widget::Breadcrumb>().build();

ui.effect([weak = std::weak_ptr<widget::Breadcrumb>(trail), &segments] {
    const auto bc = weak.lock();
    if (!bc) {
        return;
    }
    const auto& current = segments.get();
    bc->clear();
    for (std::size_t i = 0; i < current.size(); ++i) {
        if (i + 1 < current.size()) {
            bc->add_item(current[i], [&segments, depth = i + 1] {
                auto next = segments.peek();
                next.resize(depth);
                segments.set(std::move(next));
            });
        }
        else {
            bc->add_item(current[i]);
        }
    }
});
```

### 带背景条与内边距的面包屑栏

`Breadcrumb` 容器默认透明且内边距为 `0`，适合直接嵌入页眉；如需独立背景条，可通过 `set_override(...)` 为容器添加背景、边框、圆角与水平内边距：

```cpp
auto bar = ui.make<widget::Breadcrumb>()
               .configure([](widget::Breadcrumb& bc) {
                   bc.set_override(theme::BreadcrumbRecipeRule {
                       .container_fill = theme::ThemeColor::token(theme::ColorToken::muted),
                       .container_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_md),
                       .metrics_gap = theme::ThemeScalar::token(theme::ScalarToken::spacing_sm),
                       .metrics_padding_x = theme::ThemeScalar::token(theme::ScalarToken::spacing_md),
                       .metrics_min_height = theme::ThemeScalar::literal(32.0F),
                   });
                   bc.add_item("项目", [] { /* ... */ });
                   bc.add_item("构建记录");
               })
               .build();
```

---

## 外观、变体与状态

`Breadcrumb` 不设独立的 tone/treatment 枚举；外观通过**条目类型**与**链接交互反馈**区分层次：

| 视觉元素 | 触发条件 | 默认外观与用途 |
| --- | --- | --- |
| 可点击链接（`link`） | `add_item(label, on_click)` 中 `on_click` 非空 | 默认 `muted_foreground` 弱化色；悬停与按下切至 `link_hover`（默认 `foreground`），按下时叠加 `20%` 透明度的直角按压底色；聚焦时显示直角焦点环 |
| 当前页 / 纯文本（`current`） | `add_item(label)` 或传入空回调 | `foreground` 主前景色、不可点击、不可聚焦，明确标识当前所在位置 |
| 分隔符（`separator`） | 相邻两项之间自动插入（默认 `"/"`） | `muted_foreground` 颜色，复用 `current` 字号与排版度量 |

### 容器视觉状态（`theme::BreadcrumbVisualState`）

`Breadcrumb` 容器自身仅负责排布与绘制，交互状态归属各内部链接条目，因此 `BreadcrumbVisualState` 目前仅包含 `normal`，没有容器级 `disabled` 状态。

---

## 结构与槽位

`Breadcrumb` 没有命名子槽位，而是按追加顺序维护扁平条目列表：

- **可点击条目**：在 `add_item()` 时创建内部 `internal::BreadcrumbLink`（继承自 `primitives::Pressable`）并作为真实子控件挂载到场景树中，自动获得 Tab 焦点、指针命中、hover/pressed 反馈与无障碍语义节点。
- **非交互条目与分隔符**：由 `Breadcrumb` 内部持有 `primitives::Text` 并在 `on_draw()` 阶段直接绘制，不创建独立场景子节点。
- **生命周期**：调用 `clear()` 会通过 `remove_and_delete(...)` 卸载并释放所有内部 `BreadcrumbLink` 子控件，同时清空条目与分隔符布局缓存；文本管线与字体上下文由 `Breadcrumb` 缓存，后续动态 `add_item()` 新建的条目会自动继承。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::Breadcrumb>()` | 创建 `NodeBuilder<Breadcrumb>`，自动注入 `ui.theme()` |
| 静态工厂 | `Breadcrumb::create(theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Breadcrumb>` |
| 构造函数 | `explicit Breadcrumb(theme::NanTheme theme = theme::default_theme())` | 直接构造空面包屑，默认分隔符 `"/"` |

### 构建器链式方法（`NodeBuilder<Breadcrumb>`）

> `Breadcrumb` 暂无组件专属的 `NodeBuilder` 链式简写；通用 `scene::NanControl` 布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、`scene::NanNode2D` 表现方法（`.opacity(...)`、`.scale(...)` 等）及 `.expose(...)` 均可直接使用。
> 追加条目（`add_item`）、设置分隔符（`set_separator`）与配方覆盖（`set_override` / `set_theme`）请通过 `.configure([](widget::Breadcrumb& bc) { ... })` 或构建后的实例指针调用。

### 实例方法参考

#### 条目与分隔符管理

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `add_item(std::string label, std::function<void()> on_click = {})` | `void` | 在末尾追加一个条目；`on_click` 非空时创建可点击链接子控件，为空时作为当前页静态文本绘制。回调执行期间内部 `Pressable` 自保活并拷贝回调，允许在回调内安全调用 `clear()` 或切换路由 |
| `clear()` | `void` | 移除全部条目（调用 `remove_and_delete` 清理内部链接子控件），标记布局与语义脏并重新布局 |
| `item_count() const` | `std::size_t` | 返回当前条目总数 |
| `item_label(std::size_t index) const` | `std::string_view` | 查询指定下标条目的显示文本；越界时返回空 `std::string_view{}` |
| `item_clickable(std::size_t index) const` | `bool` | 查询指定下标条目是否带回调可交互；越界时返回 `false` |
| `set_separator(std::string separator)` | `void` | 替换全部条目间的分隔符文本（默认 `"/"`）；值未变化时直接返回 |
| `separator() const` | `std::string_view` | 查询当前分隔符文本 |

#### 主题、样式与文本管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::BreadcrumbRecipeRule rule)` | `void` | 整体替换实例级类型化覆盖规则；全局主题或亮暗模式切换时保留并重新解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 以完整 `NanTheme` 快照覆盖控件主题；调用后该实例不再随全局 `ThemeManager` 切换外观 |
| `visual_state() const` | `theme::BreadcrumbVisualState` | 查询当前容器视觉态（恒返回 `BreadcrumbVisualState::normal`） |
| `resolved_style() const` | `theme::ResolvedBreadcrumbStyle` | 解析并返回叠加实例覆盖后的具体样式 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 供场景树或测试宿主注入默认文本管线与字体上下文（作用于分隔符与纯文本条目，链接子控件由场景树自行传播） |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 容器本身不可聚焦；焦点按追加顺序依次进入每个可点击条目的内部 `BreadcrumbLink`，自动跳过无回调的纯文本条目与分隔符 |
| `Enter` / `Space` | 聚焦在某个可点击条目上时，首次按下（非 repeat）触发该条目的 `on_click` 并消费事件 |
| `Escape` / 方向键 | 不处理，交由外层容器处理 |
| 指针悬停 / 移出 | 悬停到可点击条目时文字切换为 `link_hover` 色；按下期间指针移出该条目会取消本次点击 |
| 鼠标左键按下 / 释放 | 按下时请求指针捕获并叠加按压底色；仅当左键仍在同一条目范围内释放时触发 `on_click` |
| 禁用态 | `Breadcrumb` 容器无 `disabled` 状态；如需将某条目变为不可点击状态，请在重建路径时不为其传入回调 |

---

## 无障碍语义

| 节点 | 属性 | 值与说明 |
| --- | --- | --- |
| 容器（`Breadcrumb`） | `role` | 非空时为 `semantics::Role::navigation`；无任何条目时返回空语义（`Role::none`） |
| 容器（`Breadcrumb`） | `label` | 所有条目标签按 `" " + separator() + " "` 拼接而成的完整路径（如 `"工作区 / 设计系统 / 色彩令牌"`） |
| 容器（`Breadcrumb`） | `value` / `hint` / `actions` | 均为空 / `Action::none` |
| 可点击条目（内部 `BreadcrumbLink`） | `role` | `semantics::Role::link` |
| 可点击条目（内部 `BreadcrumbLink`） | `label` | 该条目的 `label` 文本 |
| 可点击条目（内部 `BreadcrumbLink`） | `state` | `focusable = true`、`focused`、`disabled = false` |
| 可点击条目（内部 `BreadcrumbLink`） | `actions` 与动作执行 | `Action::focus \| Action::activate`；`on_semantics_action(Action::activate)` 调用与点击相同的自保活激活路径 |

---

## 主题、配方与实例级定制

默认配方由 `default_breadcrumb_recipe()` 定义，默认 `DesignSystem` 中无额外条件规则（`rules = {}`）。规则选择器支持 `state`（`BreadcrumbVisualState::normal`）。容器内文本同时尊重祖先 `ResolvedStyleContext` 注入的字体、字号与颜色上下文。

| 配方字段（`BreadcrumbRecipeRule`） | 默认值 | 说明 |
| --- | --- | --- |
| `container_fill` | `ThemeColor::transparent(ColorToken::background)` | 容器背景填充（默认透明） |
| `container_border` / `container_border_width` | `transparent(background)` / `0.0F` | 容器描边颜色与线宽 |
| `container_radius` | `0.0F` | 容器圆角半径 |
| `link_color` | `ThemeColor::token(ColorToken::muted_foreground)` | 可点击条目常态文字色 |
| `link_font_size` | `ThemeScalar::token(ScalarToken::typography_role_label)`（默认 14 px） | 可点击条目字号（`TypographyRole::label`） |
| `link_hover_color` | `ThemeColor::token(ColorToken::foreground)` | 链接悬停与按下时的文字色（按下底色为其 `20%` alpha） |
| `current_color` | `ThemeColor::token(ColorToken::foreground)` | 当前页 / 无回调条目文字色 |
| `current_font_size` | `ThemeScalar::token(ScalarToken::typography_role_label)`（默认 14 px） | 当前页与分隔符字号（`TypographyRole::label`） |
| `separator_color` | `ThemeColor::token(ColorToken::muted_foreground)` | 分隔符字形颜色 |
| `link_focus_ring_color` | `ThemeColor::token(ColorToken::ring)` | 链接聚焦时的焦点环颜色 |
| `link_focus_ring_width` | `ThemeScalar::token(ScalarToken::border_focus_ring)`（默认 2 px） | 链接焦点环线宽（默认常开，聚焦且焦点提示可见时绘制） |
| `metrics_gap` | `ThemeScalar::token(ScalarToken::spacing_xs)`（默认 4 px） | 每个条目与相邻分隔符之间的水平间距 |
| `metrics_padding_x` | `0.0F` | 容器左右水平内边距 |
| `metrics_min_height` | `0.0F` | 容器最小高度（逻辑 px） |

### 实例级配方覆盖示例

```cpp
trail->set_override(theme::BreadcrumbRecipeRule {
    .link_color = theme::ThemeColor::token(theme::ColorToken::primary),
    .link_hover_color = theme::ThemeColor::token(theme::ColorToken::foreground),
    .metrics_gap = theme::ThemeScalar::token(theme::ScalarToken::spacing_sm),
});
```

---

## 最佳实践与常见陷阱

- **当前页条目不要传 `on_click` 回调**：最后一项表示用户当前所在页面，省略回调即可自动套用 `current` 前景色且移出 Tab 顺序；如果传入空操作的 lambda（`[] {}`），`std::function` 会判定为非空，从而错误生成可点击链接与 `Role::link`。
- **`add_item()` 的回调不受 `NodeBuilder` 自动守卫**：因为 `add_item()` 是通过 `.configure(...)` 或实例指针安装的，而非 `NodeBuilder::on_*` 链式方法，若回调捕获了页面局部状态或自身 `Breadcrumb`，请使用 `std::weak_ptr` 或稳定的路由句柄，避免悬空引用或引用环。
- **长路径需在应用层提前裁剪或放入横向滚动容器**：`Breadcrumb` 按单行自然宽度排布且默认不换行、不自动折叠中间层级；层级很深时建议由业务层将中间层级收拢为一个静态 `"…"` 条目或配合 [`DropdownMenu`](dropdown_menu.md) 提供快捷跳转。

---

## 相关组件

- [`Tabs`](tabs.md) —— 同一层级下多个平行内容视图的切换导航
- [`Pagination`](pagination.md) —— 大量分页数据的前后翻页与页码跳转
- [`Button`](button.md) —— 独立返回操作或 `ButtonTreatment::link` 行内文本链接
- [`TreeView`](tree_view.md) —— 持续展示并交互式浏览深层树形层级

---

## 已知边界

- 当前页条目以容器自绘静态文本呈现，尚无独立语义子节点与 `aria-current="page"` 语义属性（容器级 `Role::navigation` 与完整路径 `label` 已覆盖整条路径播报）。
- 条目超出父容器宽度时不做自动换行或中间项省略折叠，可能水平溢出父容器。
- 不提供容器级 `disabled` 状态，也不支持通过 `NodeBuilder` 链式直接添加条目或修改分隔符。
