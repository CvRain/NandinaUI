# Alert

`Alert` 是嵌入页面内容流中的**内联消息横幅**，用于以清晰的语义色调向用户传达信息提示、成功反馈、注意事项或错误告警。它采用 `[icon] [标题 + 描述] [action] [dismiss]` 的四列水平排布，支持命名槽位、可选键盘可达的关闭按钮以及描述行数/省略号控制；标题、描述与图标全为空时自动塌缩为 `0 × 0`。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/alert_dark.png">
  <img alt="Alert 组件外观预览" src="images/alert_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/alert.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Alert>(tone = AlertTone::info, title = {}, description = {})` |
| 直接工厂 | `widget::Alert::create(theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::alert`（内部关闭按钮为 `semantics::Role::button`） |
| 主题配方 | `theme::AlertRecipe` / `theme::AlertRecipeRule` / `theme::ResolvedAlertStyle` |

---

## 何时使用

当需要在表单、卡片或页面内持续呈现一条状态反馈且不打断用户当前操作流时使用 `Alert`。若需要阻断操作确认、展示简短悬停说明或空列表占位，请选用对应组件：

| 场景 | 建议 |
| --- | --- |
| 表单提交失败原因、权限不足提醒、配置已保存提示、版本升级横幅 | **本组件**（`Alert`） |
| 必须用户明确选择“确认/取消”才能继续的危险或关键操作 | 改用 [`AlertDialog`](alert_dialog.md) 或 [`Dialog`](dialog.md) |
| 控件旁简短的悬停说明文字 | 改用 [`Tooltip`](tooltip.md) |
| 列表或页面无内容时的整块占位与引导 | 改用 [`EmptyState`](empty_state.md) |
| 紧贴标题或表格单元格的轻量状态标签 | 改用 [`Badge`](badge.md) |

---

## 快速开始

### 声明式写法（推荐）

`ui.make<widget::Alert>(tone, title, description)` 自动注入当前主题并按语义色调解析浅色底面、实色边框与图标色：

```cpp
#include <nandina/widget/alert.hpp>

auto banner = ui.make<widget::Alert>(
                    theme::AlertTone::warning,
                    "磁盘剩余空间不足",
                    "当前缓存目录已占用超过 90% 的配额，建议尽快清理历史构建产物。"
                )
                  .width(widget::authoring::fill)
                  .build();
```

### 直接构造写法

```cpp
auto alert = widget::Alert::create();
alert->set_tone(theme::AlertTone::success);
alert->set_title("配置已保存");
alert->set_description("新的快捷键方案已立即生效。");
```

---

## 常见用法

### 四种语义色调对照

`theme::AlertTone` 对应框架的四对语义色角色，亮暗主题切换时自动保持文本可读性：

```cpp
auto alerts = ui.column(
    ui.make<widget::Alert>(theme::AlertTone::info, "同步已开启", "设置将在登录设备间自动同步。")
        .width(widget::authoring::fill),
    ui.make<widget::Alert>(theme::AlertTone::success, "导出完成", "已生成 12 份报表文件。")
        .width(widget::authoring::fill),
    ui.make<widget::Alert>(theme::AlertTone::warning, "证书即将过期", "请在 7 天内更新签名证书。")
        .width(widget::authoring::fill),
    ui.make<widget::Alert>(theme::AlertTone::error, "连接失败", "无法连接到远端构建服务，请检查网络。")
        .width(widget::authoring::fill)
).gap(12.0F).width(widget::authoring::fill);
```

### 可关闭消息条与中文化无障碍关闭标签

`Alert` 触发关闭回调时**只通知调用方，不自行从场景树移除节点**；在回调中安全地销毁或隐藏 `Alert`（例如更新外层 `Signal<bool>`）已做自保活处理：

```cpp
auto& visible = ui.signal<bool>(true);

auto dismissible_alert = ui.when(visible, [&visible](const widget::BuildContext& ctx) {
    return ctx.make<widget::Alert>(
                  theme::AlertTone::info,
                  "发现新版本 1.0.0",
                  "包含文本排版与高分屏渲染改进。"
              )
        .dismiss_label("关闭版本提示")
        .width(widget::authoring::fill)
        .configure([&visible](widget::Alert& a) {
            a.set_dismissible(true);
            a.set_on_dismiss([&visible] {
                visible.set(false);
            });
        })
        .build();
});
```

### 搭配图标与行内操作按钮

`icon` 与 `action` 槽位可装入任意未挂载的 `scene::NanControl`：

```cpp
auto retry_banner =
    ui.make<widget::Alert>(
          theme::AlertTone::error,
          "同步中断",
          "远端服务器返回 503，稍后可手动重试。"
      )
        .width(widget::authoring::fill)
        .configure([&ui](widget::Alert& a) {
            a.set_icon(
                ui.make<widget::Badge>("ERR")
                    .tone(theme::BadgeTone::danger)
                    .treatment(theme::BadgeTreatment::filled)
                    .build()
            );
            a.set_action(
                ui.make<widget::Button>("重试")
                    .tone(theme::ButtonTone::danger)
                    .treatment(theme::ButtonTreatment::outlined)
                    .configure([](widget::Button& b) {
                        b.set_button_size(theme::ButtonSize::small);
                    })
                    .on_click([] { /* 触发重试 */ })
                    .build()
            );
        })
        .build();
```

### 限制描述行数并开启末行省略号

通过实例配方覆盖可控制描述最大行数与溢出省略行为（视觉截断不影响无障碍 `hint` 完整播报）：

```cpp
auto compact_alert =
    ui.make<widget::Alert>(
          theme::AlertTone::info,
          "详细日志摘要",
          "这是一段较长的诊断说明文本，在空间紧凑的侧边栏里希望最多展示两行并在末尾自动显示省略号。"
      )
        .width(widget::authoring::fill)
        .configure([](widget::Alert& a) {
            a.set_override(theme::AlertRecipeRule {
                .description_max_lines = 2,
                .description_overflow = theme::AlertDescriptionOverflow::ellipsis,
            });
        })
        .build();
```

---

## 外观、变体与状态

### 语义色调（`theme::AlertTone`）

`AlertTone` 是 `Alert` 的唯一语义变体；默认设计系统通过四条有序规则为每档色调分别赋予 12% 透明度浅底、实色边框与同色图标/关闭字形：

| 枚举值 | 默认 | 对应语义色 Token | 适用语义 |
| --- | --- | --- | --- |
| `AlertTone::info` | 是 | `ColorToken::info` | 一般说明、功能指引、非阻断系统公告 |
| `AlertTone::success` | 否 | `ColorToken::success` | 保存成功、任务完成、校验通过 |
| `AlertTone::warning` | 否 | `ColorToken::warning` | 潜在风险、配额预警、即将过期提醒 |
| `AlertTone::error` | 否 | `ColorToken::error` | 失败报错、校验错误、阻断性故障说明 |

### 视觉状态（`theme::AlertVisualState`）

仅包含 `AlertVisualState::normal`：`Alert` 自身不接收输入，刻意不设 `disabled` 状态；内部关闭按钮（`AlertDismissButton`）在悬停/按下时以 `icon` 色按 `12%` / `20%` 透明度绘制圆形反馈底，并在键盘聚焦时绘制圆形焦点环。

---

## 结构与槽位

`Alert` 采用四列水平排布 `[icon] [标题 + 描述] [action] [dismiss]`，各列垂直居中，列间以 `metrics.gap` 分隔：

| 槽位 / 成员 | 类型 | 缺省 | 替换与布局规则 |
| --- | --- | --- | --- |
| `icon` | `std::shared_ptr<scene::NanControl>` | 空（不占位） | `set_icon(...)` 接受游离节点；传空抛 `std::invalid_argument`，已挂载抛 `std::logic_error`；替换时立即销毁旧内容 |
| `title` | 内部 `primitives::Text` | 空 | 单行不换行（`no_wrap` + `clip`，`max_lines = 1`）；与 `description` 同列纵向堆叠，间距 `metrics.gap` |
| `description` | 内部 `primitives::Text` | 空 | 按扣除固定列宽与列间距后的剩余宽度折行，受 `description_max_lines`（默认 `4`）与 `description_overflow`（默认 `clip`）约束 |
| `action` | `std::shared_ptr<scene::NanControl>` | 空（不占位） | 替换与异常约定同 `icon` |
| `dismiss` | 内部 `AlertDismissButton` | `dismissible == false` 时不挂载 | 由 `set_dismissible(bool)` 管理挂载与销毁；不对外暴露节点指针。`Alert` 为空时自动隐藏避免残留 0 尺寸可聚焦按钮 |

测量与空内容塌缩规则：

- **空内容判定**：当 `title().empty() && description().empty() && icon() == nullptr` 时，`on_measure` 返回 `0 × 0`（经 `constraints.constrain` 钳制），`on_draw` 直接返回，且若已开启 `dismissible`，内部关闭按钮会设为不可见；
- 有界宽度下铺满 `constraints.max_width`，无界宽度下取配方 `metrics.preferred_width`（默认 `320.0F`）；高度取 `max(metrics.min_height, 2 × padding_y + content_height)`。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::Alert>(theme::AlertTone tone = theme::AlertTone::info, std::string title = {}, std::string description = {})` | 创建 `NodeBuilder<Alert>`，自动注入 `ui.theme()` 并配置色调、标题与描述 |
| 静态工厂 | `Alert::create(theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Alert>`，默认 `AlertTone::info`、`dismissible = false` |
| 构造函数 | `explicit Alert(theme::NanTheme theme = theme::default_theme())` | 直接构造 |

### 构建器链式方法（`NodeBuilder<Alert>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）与 `.configure(...)` 均可用。
> 注意：`NodeBuilder::tone(...)` 仅重载了 `ButtonTone` 与 `BadgeTone`，**不支持** `AlertTone`；`tone`、`title`、`description` 请作为 `ui.make<widget::Alert>(tone, title, description)` 的参数传入。`set_icon(...)`、`set_action(...)`、`set_dismissible(...)`、`set_on_dismiss(...)`、`set_override(...)` 与 `set_theme(...)` 无独立链式简写，请通过 `.configure([](widget::Alert& a) { ... })` 调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.dismiss_label(label)` | `std::string` | 调用 `set_dismiss_label(label)`（可在启用 `set_dismissible(true)` 之前配置） |

### 实例方法参考

#### 内容、色调与槽位

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_tone(theme::AlertTone tone)` / `tone() const` | `void` / `theme::AlertTone` | 设置或查询语义色调（默认 `AlertTone::info`），同步更新关闭按钮字形色并重排 |
| `set_title(std::string title)` / `title() const` | `void` / `std::string_view` | 设置或查询标题；变更时标脏布局与语义 |
| `set_description(std::string description)` / `description() const` | `void` / `std::string_view` | 设置或查询描述文本 |
| `set_icon(std::shared_ptr<scene::NanControl> icon)` / `icon() const` | `void` / `scene::NanControl*` | 安装或替换图标槽位；传空抛 `std::invalid_argument`，已挂载抛 `std::logic_error` |
| `set_action(std::shared_ptr<scene::NanControl> action)` / `action() const` | `void` / `scene::NanControl*` | 安装或替换操作槽位；异常与替换语义同 `set_icon` |

#### 关闭行为

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_dismissible(bool on)` / `dismissible() const` | `void` / `bool` | 开关内置关闭按钮（默认 `false`）；切为 `false` 时从场景树移除并销毁按钮 |
| `set_dismiss_label(std::string label)` / `dismiss_label() const` | `void` / `std::string_view` | 设置或查询关闭按钮的无障碍标签（默认 `"Dismiss"`）；即时同步至已挂载按钮并跨开关周期保留 |
| `set_on_dismiss(std::function<void()> callback)` | `void` | 关闭按钮被激活时调用。执行期间 `Alert` 自保活并拷贝回调，允许在回调内安全销毁或从树中移除 `Alert`；组件自身不会自动隐藏或卸载 |

#### 主题、配方与管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::AlertRecipeRule rule)` | `void` | 整体替换实例级类型化覆盖规则（含 `description_max_lines` / `description_overflow` / `dismiss_focus_ring_color` 等）；主题切换时保留并重解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（不再跟随全局切换） |
| `visual_state() const` | `theme::AlertVisualState` | 查询当前视觉态（恒返回 `AlertVisualState::normal`） |
| `resolved_style() const` | `theme::ResolvedAlertStyle` | 解析并返回当前色调叠加实例覆盖后的具体样式 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 向内部标题与描述文本原语注入文本管线与字体上下文 |
| `on_style_context_changed(...)` / `on_theme_changed(...)` | `void` | 同步祖先 `StyleContext` 与全局主题并刷新关闭按钮配色 |

### 辅助类型与枚举

```cpp
enum class theme::AlertTone : std::uint8_t { info, success, warning, error };
enum class theme::AlertDescriptionOverflow : std::uint8_t { clip, ellipsis };
```

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `Alert` 自身不可聚焦；`dismissible()` 为真且内容非空时，焦点可落到内置关闭按钮；`icon` / `action` 槽位内的控件按各自规则参与焦点导航 |
| `Enter` / `Space` | 关闭按钮持有焦点时首次按下激活 `on_dismiss` 回调 |
| `Escape` / 方向键 | `Alert` 与关闭按钮均不处理 |
| 指针操作 | 关闭按钮继承自 `primitives::Pressable`，接收悬停、按下与释放，落点在其包围盒内释放时激活 `on_dismiss`；`icon` / `action` 槽位输入由对应子控件处理 |
| `dismissible == false` | 关闭按钮从场景树彻底移除，不可命中也不可聚焦 |

---

## 无障碍语义

### `Alert` 节点（`Alert::semantics_properties()`）

| 属性 | 值与说明 |
| --- | --- |
| `role` | 标题非空时为 `semantics::Role::alert`（仅角色标注，不触发平台 ARIA live-region 自动播报）；标题为空时返回 `{}`（不进入语义树） |
| `label` | `title()` |
| `value` | 空 |
| `hint` | 完整的 `description()`（视觉截断或省略不改变语义 `hint`） |
| `state` | 全默认 |
| `actions` | `Action::none` |

### 内置关闭按钮节点（`AlertDismissButton`，仅 `dismissible() == true` 且非空时存在）

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::button` |
| `label` | `dismiss_label()`（默认 `"Dismiss"`，建议在中文界面覆盖为 `"关闭提示"` 等本地化标签） |
| `value` / `hint` | 空 |
| `state` | `focusable = true`、`focused = focused()`、`disabled = false` |
| `actions` | `semantics::Action::focus \| semantics::Action::activate` |
| 语义动作执行 | `on_semantics_action(Action::activate)` 经 `Pressable::activate()` 触发与点击相同的自保活 `on_dismiss` 路径 |

---

## 主题、配方与实例级定制

默认配方由 `default_alert_recipe()` 定义中性基准，再由 `DesignSystem.components.alert.rules` 中四条按 `AlertTone` 匹配的规则覆盖容器底色、边框与图标色，最后叠加实例 `override_`：

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `container.fill` | 每档 tone：`with_alpha(<tone>, 0.12F)`（base 透明） | 低透明度柔和色调底面 |
| `container.border` | 每档 tone：`ColorToken::<tone>`（base 透明） | 实色语义边框 |
| `container.border_width` | `ScalarToken::border_thin`（`1.0F`） | 边框线宽（逻辑 px） |
| `container.radius` | `ScalarToken::radius_md`（`8.0F`） | 容器**圆角半径**（逻辑 px） |
| `title.color` | `ColorToken::foreground` | 刻意使用正文色而非 `*_foreground`，确保落在 12% 浅底上可读 |
| `title.font_size` / `role` | `ScalarToken::typography_role_subtitle`（`18.0F` px） / `TypographyRole::subtitle` | 标题字号与排版角色 |
| `description.color` | `ColorToken::muted_foreground` | 描述文本颜色 |
| `description.font_size` / `role` | `ScalarToken::typography_role_label`（`14.0F` px） / `TypographyRole::label` | 描述字号与排版角色 |
| `description_max_lines` | `4` | 描述折行上限，`0` 表示不限行数 |
| `description_overflow` | `AlertDescriptionOverflow::clip` | `clip` 按行数上限裁剪；`ellipsis` 扣除上下内边距、标题与间距后按剩余高度和行数上限更严格的一项末行省略（剩余高度为 0 时不绘制描述） |
| `icon` | 每档 tone：`ColorToken::<tone>`（base `foreground`） | 图标与内置关闭按钮 `×` 字形颜色（同时派生关闭按钮 hover 12% / pressed 20% 圆形底色） |
| `dismiss_focus_ring_color` | `ColorToken::ring` | 关闭按钮圆形焦点环颜色（环宽固定 `2.0F` 逻辑 px） |
| `metrics.gap` | `ScalarToken::spacing_sm`（`8.0F`） | 各列间距，同时用作标题与描述的垂直间距（逻辑 px） |
| `metrics.padding_x` / `padding_y` | `spacing_lg`（`16.0F`） / `spacing_md`（`12.0F`） | 水平与垂直内边距（逻辑 px） |
| `metrics.min_height` | `literal(0.0F)` | 最小高度（逻辑 px） |
| `metrics.box_size` | `literal(20.0F)` | 关闭按钮方形边长（逻辑 px） |
| `metrics.preferred_width` | `literal(320.0F)` | 无界宽度约束下的首选宽度（逻辑 px） |

### 实例级配方覆盖示例

```cpp
alert->set_override(theme::AlertRecipeRule {
    .dismiss_focus_ring_color = theme::ThemeColor::token(theme::ColorToken::primary),
    .description_max_lines = 2,
    .description_overflow = theme::AlertDescriptionOverflow::ellipsis,
});
```

---

## 最佳实践与常见陷阱

- **关闭按钮不会自动隐藏或移除 `Alert`**：仅调用 `set_dismissible(true)` 而不注册 `set_on_dismiss(...)` 会让用户点击 `×` 后毫无反应。请始终在回调中驱动状态信号隐藏或移除横幅。
- **中文界面记得覆盖默认 `dismiss_label`**：关闭按钮默认无障碍标签是英文 `"Dismiss"`，建议在构建时链式调用 `.dismiss_label("关闭提示")`。
- **只有描述、没有标题时不会暴露 `Role::alert` 语义节点**：虽然视觉上仅有 `description` 时横幅会正常绘制（不触发空塌缩），但 `semantics_properties()` 要求 `title` 非空才会产出 `Role::alert`。需要读屏器识别该告警时请始终提供简洁标题。
- **不要误用 `.tone(theme::AlertTone::...)` 或 `.description_max_lines(...)` 链式简写**：`NodeBuilder` 上这两个方法分别属于 `Button`/`Badge` 与 `Dialog`/`AlertDialog`，在 `Alert` 上会导致编译期约束不满足；请通过 `ui.make<widget::Alert>(tone, ...)` 与 `set_override(...)` 配置。

---

## 相关组件

- [`AlertDialog`](alert_dialog.md) —— 要求用户必须做出选择的模态确认对话框
- [`Dialog`](dialog.md) —— 通用模态对话框容器
- [`EmptyState`](empty_state.md) —— 集合无数据时的居中空态占位
- [`Badge`](badge.md) —— 轻量行内语义状态徽标
- [`Tooltip`](tooltip.md) —— 悬停触发的短文本浮层提示

---

## 已知边界

- 标题默认使用 `ColorToken::foreground` 而非 tone 的 `*_foreground`（后者面向实心底面，在 12% 透明浅底上对比度不足）；如需按色调着色标题，需通过 `set_override(...)` 覆盖 `title_color`。
- `semantics::Role::alert` 仅做语义树角色标注，尚未接入平台 ARIA live-region 主动打断播报。
- 当前样式文档（TOML）尚未暴露 `Alert` 专用规则入口，定制配方需通过 C++ `DesignSystem` 或实例 `set_override(...)` 完成。
- `Escape` 键不关闭 `Alert`，关闭操作只能通过内置关闭按钮或应用层自行移除节点完成。
