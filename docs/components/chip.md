# Chip

`Chip` 是轻量胶囊标签控件，支持纯展示模式与可移除模式（`removable = true`）。开启可移除模式后，标签右侧显示关闭图标，并自动获得指针悬停/按下反馈、键盘聚焦与 `Enter` / `Space` / `Backspace` / `Delete` 移除交互及完整无障碍语义，适用于已选筛选条件、收件人列表与动态标签集合。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/chip_dark.png">
  <img alt="Chip 组件外观预览" src="images/chip_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/chip.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Chip>(text = {}, removable = false)` |
| 直接工厂 | `widget::Chip::create(std::string text = {}, bool removable = false, theme::NanTheme theme = theme::default_theme())` |
| 语义角色 | `removable() ? semantics::Role::button : semantics::Role::generic` |
| 主题配方 | `theme::ChipRecipe` / `theme::ChipRecipeRule` / `theme::ResolvedChipStyle` |

---

## 何时使用

当需要展示一组实体、关键字或已应用筛选条件，并允许用户逐项移除时使用 `Chip`：

| 场景 | 建议 |
| --- | --- |
| 已选筛选条件、收件人/成员标签、可删除关键字胶囊 | **本组件**（`Chip`） |
| 仅展示静态状态或分类、带六档语义色调的只读徽章 | 改用 [`Badge`](badge.md) |
| 需要按下/弹起切换选中状态的开关按钮或筛选条 | 改用 [`Toggle`](toggle.md) 或 [`ToggleGroup`](toggle_group.md) |
| 触发常规页面命令或提交操作 | 改用 [`Button`](button.md) |

---

## 快速开始

### 声明式写法（推荐）

```cpp
#include <nandina/widget/chip.hpp>

auto filter_chip = ui.make<widget::Chip>("状态：进行中", true)
                       .on_remove([] {
                           // 从筛选条件集合中移除该项
                       })
                       .build();
```

### 直接构造写法

```cpp
auto chip = widget::Chip::create("Linux", true);
chip->set_on_remove([] {
    // 响应移除请求
});
```

---

## 常见用法

### 管理可移除筛选标签集合

`Chip` 触发移除回调时**不会自动从父容器删除自身**，而是交由应用层更新状态数据（例如配合 `ui.for_each(...)` 或重建父容器子项）。由于 `remove()` 执行期间持有自身强引用并拷贝回调，在回调中直接销毁当前 `Chip` 或清空所属列表是完全安全的：

```cpp
auto& tags = ui.signal<std::vector<std::string>>(
    std::vector<std::string> {"C++26", "Meson", "Wayland"}
);

auto tag_bar = ui.for_each(
                     tags,
                     [](const std::string& tag) { return tag; },
                     [&tags](widget::BuildContext item_ui, const std::string& tag) {
                         return item_ui.make<widget::Chip>(tag, true)
                             .on_remove([&tags, tag] {
                                 auto next = tags.peek();
                                 std::erase(next, tag);
                                 tags.set(std::move(next));
                             })
                             .build();
                     }
                 )
                   .axis(widget::LayoutAxis::horizontal)
                   .gap(8.0F);
```

### 静态标签与禁用态

不传 `removable = true` 时为纯展示胶囊；开启 `removable` 后可通过 `.disabled(true)` 暂时锁定标签禁止删除：

```cpp
auto readonly_tag = ui.make<widget::Chip>("系统内置");

auto locked_tag = ui.make<widget::Chip>("必选条件", true)
                      .disabled(true);
```

### 使用响应式 `removed()` 事件连接多个监听者

除单回调 `.on_remove(...)` 外，还可通过 `removed()` 连接多播订阅：

```cpp
auto chip = ui.make<widget::Chip>("标签 A", true).build();
ui.connect(chip->removed(), [] {
    // 联动刷新统计或记录日志
});
```

---

## 外观、变体与状态

`Chip` 无独立色调枚举；是否显示右侧 `×` 关闭图标由 `removable()` 控制，交互视觉状态由可组合位掩码 **`theme::ChipVisualState`** 表达：

### 视觉状态位掩码（`theme::ChipVisualState`）

支持按位或（`|`）组合与 `theme::has_chip_state(value, state)` 查询：

| 状态位 | 生效条件 | 默认配方效果 |
| --- | --- | --- |
| `normal` | 常规态（或非 `removable` 的纯展示标签） | `secondary` 胶囊底、`secondary_foreground` 文字、`muted_foreground` 关闭图标 |
| `hovered` | `removable && !disabled` 且指针悬停 | `accent` 底、`ring` 细描边、`accent_foreground` 文字与关闭图标 |
| `pressed` | `removable && !disabled` 且左键按在正文区 | `accent` 与 `foreground` 按 `opacity_pressed_overlay`（16%）混色底 + `ring` 细描边 |
| `focused` | `removable && !disabled` 且持有键盘焦点 | 按框架焦点提示策略绘制 `ring` 焦点环（`border_focus_ring` = `2.0F`） |
| `disabled` | `disabled() == true`（与 `hovered`/`pressed`/`focused` 互斥） | 解析末尾将容器填充/描边、文本、关闭图标与焦点环颜色 alpha 乘以 `opacity_disabled`（`0.45F`） |

---

## 结构与内部原语

`Chip` 是**无子槽位的叶子控件**：

- 外层胶囊由 `primitives::BoxPainter` 绘制，聚焦且可见焦点提示时由 `primitives::FocusRingPainter` 沿胶囊圆角绘制焦点环；
- 内部以值成员持有离树 `primitives::Text`（`overflow = TextOverflow::clip`、`max_lines = 1`），左侧留出 `padding_x` 并垂直居中；
- `removable == true` 时在右侧内边距内绘制 `×` 关闭热区，热区为边长 `style.metrics.height * 0.4F`（默认 `28.0F * 0.4F = 11.2F`）的正方形，与文本间隔 `style.metrics.gap`（默认 `6.0F`）。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::Chip>(std::string text = {}, bool removable = false)` | 注入 `ui.theme()` 并启用构建作用域回调守卫，返回 `NodeBuilder<Chip>` |
| 静态工厂 | `Chip::create(std::string text = {}, bool removable = false, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Chip>` |
| 构造函数 | `explicit Chip(std::string text = {}, bool removable = false, theme::NanTheme theme = theme::default_theme())` | 直接构造 |

### 构建器链式方法（`NodeBuilder<Chip>`）

> 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、表现层方法（`.opacity(...)`、`.scale(...)`）与 `.configure(...)` 均可用。
> 注意：`set_override(...)`、`set_theme(...)` 与 `set_text_pipeline(...)` 无独立构建器简写，请通过 `.configure([](widget::Chip& c) { ... })` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.text(value)` | `std::string` | 调用 `set_text(value)` |
| `.removable(value)` | `bool` | 调用 `set_removable(value)` |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.on_remove(handler)` | `std::function<void()>` | 安装作用域守卫的移除回调（`set_on_remove`） |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### 实例方法参考

#### 内容与状态

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_text(std::string text)` / `text() const` | `void` / `std::string_view` | 设置或查询标签单行文本，标布局脏与语义脏 |
| `set_removable(bool removable)` / `removable() const` | `void` / `bool` | 开启或关闭移除图标与可聚焦交互（默认 `false`）；设为 `false` 时主动清除 `focused`/`hovered`/`pressed`、释放场景树焦点与指针捕获，并标重绘/布局/语义脏 |
| `set_disabled(bool disabled)` / `disabled() const` | `void` / `bool` | 启用或禁用控件（默认 `false`）；设为 `true` 时主动清除 `focused`/`hovered`/`pressed`、释放焦点与指针捕获，拒绝一切移除动作 |
| `visual_state() const` | `theme::ChipVisualState` | 查询当前生效的位掩码交互态 |
| `is_focusable() const` | `bool` | 返回 `removable() && !disabled()` |

#### 事件与响应式通知

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_remove(std::function<void()> callback)` | `void` | 设置移除回调（点击关闭热区、键盘 `Enter`/`Space`/`Backspace`/`Delete` 或语义 `Action::activate` 触发）。执行期间控件自保活并拷贝回调，允许在回调内安全移除/销毁本节点 |
| `removed() const` | `const reactive::Event<>&` | 移除触发的多播响应式事件（在 `on_remove` 之后发出）；两者均只发送通知，不会自动把节点从父容器摘除 |

#### 主题、覆盖与文本管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::ChipRecipeRule rule)` | `void` | 整体替换实例级类型化覆盖规则，主题或亮暗切换时保留并重新解析；标重绘与布局脏 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（调用后不再跟随全局 `ThemeManager` 切换） |
| `resolved_style() const` | `theme::ResolvedChipStyle` | 解析并返回当前状态叠加实例覆盖后的具体样式 |
| `set_text_pipeline(text::TextPipeline pipeline)` | `void` | 显式设置内部文本管线并标布局脏 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 场景树默认文本管线与字体上下文注入钩子 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 仅当 `removable() == true && !disabled()` 时可获焦点；切换为 `disabled` 或 `removable == false` 时立即释放焦点 |
| `Enter` / `Space` / `Backspace` / `Delete` | 聚焦且 `removable && !disabled` 时，首次按下（非 repeat，`KeyEvent::Action::press`）触发 `on_remove` 与 `removed()` 并消费事件 |
| 鼠标悬停 / 移动 / 移出 | 仅在 `removable && !disabled` 时更新 `hovered`；按下期间移出边界则清除 `pressed` 并释放指针捕获 |
| 鼠标左键点击右侧关闭热区 | 命中右侧 `×` 正方形热区（边长 `metrics.height * 0.4F`）时在按下瞬间触发 `on_remove` 与 `removed()` 并消费事件 |
| 鼠标左键按下正文区域 | 仅设置 `pressed` 视觉反馈并捕获指针（释放时清除），**不会**触发移除，防止误删 |
| `removable() == false` 或 `disabled() == true` | 不可聚焦，忽略所有键鼠与语义动作 |
| 离树（`on_exit_tree`） | 自动清空 `focused` / `hovered` / `pressed` 并释放指针捕获 |

---

## 无障碍语义

以 `Chip::semantics_properties()` 与 `Chip::on_semantics_action()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `removable() ? semantics::Role::button : semantics::Role::generic` |
| `label` | 当前标签文本 `text()` |
| `value` / `hint` | 空 |
| `state` | `focusable = removable() && !disabled()`、`focused = focused_`、`disabled = disabled()` |
| `actions` | `removable() && !disabled()` 时为 `Action::focus \| Action::activate`；否则为 `Action::none` |
| 语义动作执行 | `on_semantics_action(Action::activate)` 在 `removable() && !disabled()` 时调用 `remove()` 并返回 `true`；否则返回 `false` |

---

## 主题、配方与实例级定制

配方类型：`theme::ChipRecipe` / `theme::ChipRecipeRule` / `theme::ResolvedChipStyle`（由 `default_chip_recipe()` 定义基准值）。默认 `DesignSystem` 为 `hovered` 与 `pressed` 提供状态规则，并在解析器末尾对 `disabled` 执行透明度衰减。

| 配方字段 | 基础默认（`default_chip_recipe()`） | 说明 |
| --- | --- | --- |
| `container.fill` | `ColorToken::secondary`（`hovered`: `accent`，`pressed`: `mix(accent, foreground, opacity_pressed_overlay)`） | 胶囊底色 |
| `container.border` / `border_width` | `transparent(secondary)` / `0.0F`（`hovered`/`pressed`: `ring` / `border_thin`） | 描边色与线宽 |
| `container.radius` | `ScalarToken::radius_full`（`9999.0F`） | 胶囊全圆角 |
| `label.color` | `ColorToken::secondary_foreground`（`hovered`/`pressed`: `accent_foreground`） | 单行文本颜色 |
| `label.font_size` / `role` | `ScalarToken::typography_role_label`（默认 14 px） / `TypographyRole::label` | 排版尺度与角色 |
| `remove_color` | `ColorToken::muted_foreground`（`hovered`/`pressed`: `accent_foreground`） | 右侧 `×` 关闭图标颜色 |
| `focus.color` / `width` | `ColorToken::ring` / `ScalarToken::border_focus_ring`（`2.0F`） | 焦点环颜色与线宽 |
| `metrics.height` / `min_height` | `28.0F` / `24.0F` | 默认高度与最小高度（`ChipRecipeRule` 可覆盖 `metrics_height`，不暴露 `metrics_min_height`） |
| `metrics.padding_x` / `gap` | `ScalarToken::spacing_sm`（`8.0F`） / `6.0F` | 水平内边距与文本到关闭图标间距 |

### 实例级配方覆盖示例

```cpp
auto accent_chip = ui.make<widget::Chip>("优先处理", true)
                       .configure([](widget::Chip& chip) {
                           chip.set_override(theme::ChipRecipeRule {
                               .container_fill = theme::ThemeColor::token(
                                   theme::ColorToken::accent
                               ),
                               .label_color = theme::ThemeColor::token(
                                   theme::ColorToken::accent_foreground
                               ),
                               .remove_color = theme::ThemeColor::token(
                                   theme::ColorToken::accent_foreground
                               ),
                               .metrics_height = theme::ThemeScalar::literal(32.0F),
                               .metrics_padding_x = theme::ThemeScalar::literal(12.0F),
                           });
                       })
                       .build();
```

---

## 最佳实践与常见陷阱

- **移除回调里记得自己更新数据或移除节点**：`Chip` 是无状态视图事件源，触发 `on_remove` / `removed()` 后不会自动从父容器摘除自身；请在回调中删除对应数据项（或从父容器移除节点）。
- **关闭图标热区是右侧 `×` 区域，而非整个胶囊**：鼠标点击标签文字区域只会触发 `pressed` 视觉反馈而不删除，避免浏览或点击时误删；若通过键盘操作，聚焦后直接按 `Enter` / `Space` / `Backspace` / `Delete` 即可移除。
- **避免在 `on_remove` 中强捕获自身 `shared_ptr<Chip>`**：强捕获自身会造成循环引用；需要引用自身时请使用 `std::weak_ptr<Chip>`。
- **使用 `Wrap` 编排多枚标签**：多个 `Chip` 排列时优先放入 `ui.wrap(...)`，避免行宽不足时挤出可视区。

---

## 相关组件

- [`Badge`](badge.md) —— 带六档语义色调的静态状态/分类胶囊徽章
- [`Toggle`](toggle.md) / [`ToggleGroup`](toggle_group.md) —— 可切换选中状态的单选/多选筛选按钮
- [`Button`](button.md) —— 常规操作按钮

---

## 已知边界

- 不支持勾选/选中态（selectable/checkable）或正文点击动作；可交互模式下的唯一语义动作是“移除”。
- 仅支持单行裁剪文本（`TextOverflow::clip`、`max_lines = 1`），且不支持自定义前缀头像或自定义关闭图标槽位。
