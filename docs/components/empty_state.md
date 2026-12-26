# EmptyState

`EmptyState` 用于在列表、表格、搜索结果或详情面板暂无数据时占据内容区，通过垂直居中的**图标（可选）→ 标题 → 描述（可选）→ 操作按钮（可选）**向用户解释当前状态并引导下一步动作。当标题为空且未设置图标时，组件自动塌缩为 `0 × 0` 且不绘制，便于条件挂载而不留下多余空隙。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/empty_state_dark.png">
  <img alt="EmptyState 组件外观预览" src="images/empty_state_light.png" width="720">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/empty_state.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::EmptyState>(title = {}, description = {})` |
| 直接工厂 | `widget::EmptyState::create(theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::generic`（标题为空时不暴露语义节点） |
| 主题配方 | `theme::EmptyStateRecipe` / `theme::EmptyStateRecipeRule` / `theme::ResolvedEmptyStateStyle` |

---

## 何时使用

当数据已就绪但集合为空、搜索无匹配项、或首次使用需要空态引导时使用 `EmptyState`。如果内容仍在加载、需要内联状态通知或阻断式确认，请选用更合适的组件：

| 场景 | 建议 |
| --- | --- |
| 列表/表格无数据、筛选无结果、首次创建引导 | **本组件**（`EmptyState`） |
| 数据仍在异步加载中、希望预占最终版式 | 改用 [`Skeleton`](skeleton.md) |
| 未知时长的轻量加载等待指示 | 改用 [`Spinner`](spinner.md) |
| 在表单或页面顶部传达内联告警/成功/错误消息 | 改用 [`Alert`](alert.md) |
| 需要打断当前流程并要求用户做出确认 | 改用 [`Dialog`](dialog.md) 或 [`AlertDialog`](alert_dialog.md) |
| 仅展示单行简短静态说明文字 | 改用 [`Label`](label.md) |

---

## 快速开始

### 声明式写法（推荐）

`ui.make<widget::EmptyState>(title, description)` 自动注入当前主题；命名槽位 `icon` / `action` 通过 `.configure(...)` 或构建后的实例指针装入（注意子控件需调用 `.build()` 具象化为游离 `shared_ptr`）：

```cpp
#include <nandina/widget/button.hpp>
#include <nandina/widget/empty_state.hpp>

auto empty = ui.make<widget::EmptyState>("暂无项目", "创建一个新项目，或从本地工作区导入。")
                 .width(widget::authoring::fill)
                 .configure([&ui](widget::EmptyState& state) {
                     state.set_action(
                         ui.make<widget::Button>("新建项目")
                             .tone(theme::ButtonTone::primary)
                             .on_click([] {
                                 // 打开创建流程
                             })
                             .build()
                     );
                 })
                 .build();
```

### 直接构造写法

```cpp
auto empty = widget::EmptyState::create();
empty->set_title("没有匹配的记录");
empty->set_description("试试放宽关键词或清空当前筛选条件。");
empty->set_action(widget::Button::create("重置筛选"));
```

---

## 常见用法

### 带图标与组合操作按钮的完整空状态

`icon` 与 `action` 槽位都接受任意尚未挂载的 `scene::NanControl`——可以放入 [`Badge`](badge.md)、[`Avatar`](avatar.md)、[`Image`](image.md) 作为图标，或在 `action` 槽位放入 [`ButtonGroup`](button_group.md) 承载主次两个按钮：

```cpp
auto empty =
    ui.make<widget::EmptyState>("尚未连接数据源", "连接本地目录或远端仓库后即可浏览资源。")
        .width(widget::authoring::fill)
        .configure([&ui](widget::EmptyState& state) {
            state.set_icon(
                ui.make<widget::Badge>("EMPTY")
                    .tone(theme::BadgeTone::neutral)
                    .treatment(theme::BadgeTreatment::outlined)
                    .build()
            );
            state.set_action(
                ui.row(
                    ui.make<widget::Button>("重置条件")
                        .treatment(theme::ButtonTreatment::outlined)
                        .on_click([] { /* 重置 */ }),
                    ui.make<widget::Button>("添加数据源")
                        .tone(theme::ButtonTone::primary)
                        .on_click([] { /* 打开配置 */ })
                ).gap(8.0F).build()
            );
        })
        .build();
```

### 在卡片内部嵌合与自定义边框背景

`EmptyState` 默认容器底色与边框均为**透明**，直接放进 [`Card`](card.md) 或列表视口内不会形成“框中框”。若独立放置在页面空白处需要外框与背景面，可通过 `set_override(...)` 开启容器底色与描边：

```cpp
auto standalone =
    ui.make<widget::EmptyState>("收件箱为空", "所有待办通知都已处理完毕。")
        .width(widget::authoring::fill)
        .configure([](widget::EmptyState& state) {
            state.set_override(theme::EmptyStateRecipeRule {
                .container_fill = theme::ThemeColor::token(theme::ColorToken::card),
                .container_border = theme::ThemeColor::token(theme::ColorToken::border),
                .container_border_width = theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                .metrics_padding_y = theme::ThemeScalar::literal(32.0F),
                .metrics_min_height = theme::ThemeScalar::literal(180.0F),
            });
        })
        .build();
```

### 动态切换空态内容与空内容自动塌缩

调用 `set_title("")` 且未设置 `icon` 时，组件自动测量为 `0 × 0` 且跳过绘制；重新赋予非空标题后立即恢复完整高度：

```cpp
auto empty = ui.make<widget::EmptyState>("", "").width(widget::authoring::fill).build();

// 搜索结果为 0 条时填入文案，立即展开占位
empty->set_title("未找到“" + keyword + "”相关结果");
empty->set_description("请检查拼写或尝试更短的关键词。");

// 有结果后清空标题，组件塌缩为 0 × 0（前提是未设置 icon）
empty->set_title("");
```

---

## 外观、变体与状态

`EmptyState` 没有语义变体枚举，视觉状态（`theme::EmptyStateVisualState`）仅包含 `EmptyStateVisualState::normal` 一种状态。组件自身为纯展示容器，所有交互视觉状态（悬停、按下、焦点、禁用）均由 `action` 槽位中的子控件独立表达。

---

## 结构与槽位

`EmptyState` 由两段内部文本原语与两个命名控件槽位组成，按**垂直堆叠、水平居中**顺序排布：

| 槽位 / 成员 | 类型 | 缺省 | 替换与布局规则 |
| --- | --- | --- | --- |
| `icon` | `std::shared_ptr<scene::NanControl>` | 空（不占位） | `set_icon(...)` 接受游离节点；传空抛 `std::invalid_argument`，传已挂载节点抛 `std::logic_error`；替换时旧节点立即经 `remove_and_delete` 销毁 |
| `title` | 内部 `primitives::Text` | 空 | 单行不换行（`no_wrap` + `clip`，`max_lines = 1`），跟随 `StyleContext` 覆盖与主题配方 |
| `description` | 内部 `primitives::Text` | 空 | 自动折行（`wrap` + `clip`），上限固定 `4` 行（非配方字段），防止超长说明撑爆容器 |
| `action` | `std::shared_ptr<scene::NanControl>` | 空（不占位） | 替换与异常约定与 `icon` 相同 |

排布与测量规则：

- 各非空块从上到下依次为 `icon → title → description → action`，相邻块间距为 `metrics.gap`，四周留白为 `metrics.padding_x` / `metrics.padding_y`，每块在 `inner_width = max(0, available_width - 2 × padding_x)` 内水平居中；
- 有界宽度下铺满 `constraints.max_width`，无界宽度下取配方 `metrics.preferred_width`（默认 `240.0F`）；高度取 `max(metrics.min_height, total_height)`；
- **空内容判定**：当 `title().empty() && icon() == nullptr` 时，`on_measure` 返回 `0 × 0`（经 `constraints.constrain` 钳制），`on_draw` 直接返回，且 `action` 槽位会被布局到 `0 × 0`。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::EmptyState>(std::string title = {}, std::string description = {})` | 创建 `NodeBuilder<EmptyState>`，自动注入 `ui.theme()` 并设置标题与描述 |
| 静态工厂 | `EmptyState::create(theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<EmptyState>` |
| 构造函数 | `explicit EmptyState(theme::NanTheme theme = theme::default_theme())` | 直接构造，标题/描述/槽位均为空 |

### 构建器链式方法（`NodeBuilder<EmptyState>`）

> `EmptyState` 没有专属的 `NodeBuilder` 链式简写；`title` 与 `description` 可直接传入 `ui.make<widget::EmptyState>(title, description)`，而 `set_icon(...)`、`set_action(...)`、`set_override(...)` 与 `set_theme(...)` 需通过 `.configure([](widget::EmptyState& e) { ... })` 或 `.build()` 后的实例指针调用。
> 所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.min_height(...)`、`.max_width(...)`、`.anchor_to(...)` 等）与表现层方法均适用。

### 实例方法参考

#### 文本与命名槽位

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_title(std::string title)` / `title() const` | `void` / `std::string_view` | 设置或查询标题文本；变更时标脏布局、语义并触发重排 |
| `set_description(std::string description)` / `description() const` | `void` / `std::string_view` | 设置或查询描述文本（自动折行，最多 4 行） |
| `set_icon(std::shared_ptr<scene::NanControl> icon)` / `icon() const` | `void` / `scene::NanControl*` | 安装或替换图标槽位；`icon == nullptr` 抛 `std::invalid_argument`，已挂载节点抛 `std::logic_error` |
| `set_action(std::shared_ptr<scene::NanControl> action)` / `action() const` | `void` / `scene::NanControl*` | 安装或替换操作槽位；异常与替换语义同 `set_icon` |

#### 主题、配方与管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::EmptyStateRecipeRule rule)` | `void` | 整体替换实例级类型化覆盖规则；全局主题或亮暗模式切换时保留并重新解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 以完整 `NanTheme` 快照覆盖控件主题；调用后不再跟随全局 `ThemeManager` 切换外观 |
| `visual_state() const` | `theme::EmptyStateVisualState` | 查询当前视觉态（恒返回 `EmptyStateVisualState::normal`） |
| `resolved_style() const` | `theme::ResolvedEmptyStateStyle` | 解析并返回当前主题叠加实例覆盖后的具体样式 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 向内部标题与描述文本原语注入文本管线与字体上下文 |
| `on_style_context_changed(...)` / `on_theme_changed(...)` | `void` | 同步祖先 `StyleContext` 与全局 `ThemeManager` 快照并重排 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `EmptyState` 自身不可聚焦；焦点直接进入 `action`（或 `icon`）槽位中可聚焦的子控件 |
| 键盘 / 指针 / 滚轮 | `EmptyState` 自身不消费输入事件，所有交互完全由槽位内的子控件按各自规则处理 |

---

## 无障碍语义

以 `EmptyState::semantics_properties()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | 标题非空时为 `semantics::Role::generic`；标题为空时返回 `{}`（不暴露自身语义节点） |
| `label` | `title()` |
| `value` | 空 |
| `hint` | `description()`（完整描述文本，不受视觉 4 行裁剪影响） |
| `state` | 全默认 |
| `actions` | `Action::none` |

`icon` 与 `action` 槽位内的子控件保持各自独立的无障碍语义（例如 `action` 中的 [`Button`](button.md) 保持 `Role::button` 与 `Action::activate`），不会被合并或遮蔽。

---

## 主题、配方与实例级定制

默认配方由 `default_empty_state_recipe()` 定义，使用组件专属度量结构体 `theme::EmptyStateMetrics`，解析顺序遵循[组件公共契约](../engineering/component_contract.md)（`base` → `DesignSystem.components.empty_state.rules` → 实例 `override_`）：

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `container.fill` | `transparent(background)` | 容器背景填充（默认透明，避免嵌在卡片中出现“框中框”） |
| `container.border` / `border_width` | `transparent(border)` / `0.0F` | 容器描边色与线宽（逻辑 px） |
| `container.radius` | `ScalarToken::radius_md`（`8.0F`） | 容器**圆角半径**（逻辑 px） |
| `title.color` | `ColorToken::foreground` | 标题颜色 |
| `title.font_size` / `role` | `ScalarToken::typography_role_subtitle`（`18.0F` px） / `TypographyRole::subtitle` | 标题字号与语义排版角色 |
| `description.color` | `ColorToken::muted_foreground` | 描述弱化文本色 |
| `description.font_size` / `role` | `ScalarToken::typography_role_label`（`14.0F` px） / `TypographyRole::label` | 描述字号与语义排版角色 |
| `metrics.gap` | `ScalarToken::spacing_md`（`12.0F`） | 图标、标题、描述、操作块之间的垂直间距（逻辑 px） |
| `metrics.padding_x` / `padding_y` | `ScalarToken::spacing_lg`（`16.0F`） / `ScalarToken::spacing_lg`（`16.0F`） | 水平与垂直内边距（逻辑 px） |
| `metrics.min_height` | `literal(0.0F)` | 整控件最小高度（逻辑 px） |
| `metrics.preferred_width` | `literal(240.0F)` | 无界宽度约束下的默认宽度（逻辑 px） |

### 实例级配方覆盖示例

```cpp
empty->set_override(theme::EmptyStateRecipeRule {
    .container_radius = theme::ThemeScalar::literal(12.0F),
    .description_color = theme::ThemeColor::token(theme::ColorToken::muted_foreground),
    .metrics_gap = theme::ThemeScalar::literal(8.0F),
    .metrics_padding_y = theme::ThemeScalar::literal(24.0F),
});
```

---

## 最佳实践与常见陷阱

- **传入 `set_icon()` / `set_action()` 时不要忘记 `.build()`**：两个槽位接口接受 `std::shared_ptr<scene::NanControl>`，`NodeBuilder` 不会隐式转换为 `shared_ptr`，必须显式调用 `.build()`，且不能传入已挂载到其他父节点的控件。
- **仅设置 `description` 或 `action` 而留空 `title` 与 `icon` 会导致整块塌缩**：`EmptyState` 以 `title.empty() && icon == nullptr` 判定空内容，此时测量为 `0 × 0` 且不绘制描述。正常展示空状态时至少应提供简洁的 `title`。
- **不要向 `set_icon(nullptr)` / `set_action(nullptr)` 传空指针试图清空槽位**：两接口拒绝空指针并抛出 `std::invalid_argument`；若业务上需要在“有/无操作按钮”之间动态切换，请通过状态条件重建空状态或在操作槽位内放条件区域控制。

---

## 相关组件

- [`Skeleton`](skeleton.md) —— 内容仍在加载时的版式占位骨架
- [`Spinner`](spinner.md) —— 不定量加载等待指示器
- [`Alert`](alert.md) —— 带语义色调与可选关闭按钮的内联消息横幅
- [`Card`](card.md) —— 常作为 `EmptyState` 外层承载面板的容器

---

## 已知边界

- `set_icon()` / `set_action()` 不提供独立的 `clear_icon()` / `clear_action()` 移除接口，且传 `nullptr` 会抛 `std::invalid_argument`。
- 描述文本的最大折行上限固定为 `4` 行（裁剪溢出），不可通过配方字段调整。
- 仅修改 `set_description()` 而不改动 `set_title()` 时不会主动标脏无障碍语义节点；如需动态变更提示并立即通知辅助技术，建议同时更新或重建节点。
