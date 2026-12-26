# AlertDialog

`AlertDialog` 是面向不可逆或高风险决策的**断言式模态确认对话框**。它与 [`Dialog`](dialog.md) 的核心分界在于交互契约：`Dialog` 是“可以随时取消/关掉的模态容器”，而 `AlertDialog` 是“**必须由用户点击明确按钮给出答案的模态确认**”——固定禁止 `Escape` 与点击遮罩关闭，并以 `alertdialog` 无障碍角色提醒辅助技术立即播报。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/alert_dialog_dark.png">
  <img alt="AlertDialog 组件外观预览" src="images/alert_dialog_light.png" width="720">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/alert_dialog.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::AlertDialog>(title, description)` |
| 直接工厂 | `widget::AlertDialog::create(title, description, theme = theme::default_theme())` |
| 语义角色 | 面板暴露 `semantics::Role::alert_dialog`（`role_name()` 为 `"alertdialog"`） |
| 主题配方 | 复用 `theme::DialogRecipe` / `theme::DialogRecipeRule` / `theme::ResolvedDialogStyle`（无独立配方） |

---

## 何时使用

| 场景 | 建议 |
| --- | --- |
| 删除数据、覆盖文件、清空历史、退出登录等不可逆或高风险二次确认 | **本组件**（`AlertDialog`） |
| 阻断性系统警告，需用户阅读说明并明确点击“知道了”继续（省略取消按钮） | **本组件**（`AlertDialog`，`set_cancel_text("")`） |
| 需要用户填写表单、勾选多项配置，或允许按 `Escape`/点击遮罩关闭 | 改用 [`Dialog`](dialog.md) |
| 从屏幕边缘滑出的设置面板或详情检查器 | 改用 [`Sheet`](sheet.md) |
| 页内非阻断状态通知或警告条 | 改用 [`Alert`](alert.md) |

---

## 快速开始

### 声明式写法（推荐）

`ui.make<widget::AlertDialog>(title, description)` 自动注入主题与窗口级 `OverlayHost`：

```cpp
#include <nandina/widget/alert_dialog.hpp>
#include <nandina/widget/button.hpp>

auto alert = ui.make<widget::AlertDialog>(
                   "删除这个文件？",
                   "删除后无法恢复，也不会进入回收站。"
               )
                 .panel_width(400.0F)
                 .description_overflow(text::TextOverflow::ellipsis)
                 .configure([](widget::AlertDialog& dialog) {
                     dialog.set_confirm_text("删除");
                     // 破坏性动作用 danger 色调，让确认操作与默认安全动作在视觉上区分开。
                     dialog.set_confirm_tone(theme::ButtonTone::danger);
                     dialog.set_on_confirm([] {
                         // 执行不可逆删除
                     });
                 })
                 .build();

auto delete_btn = ui.make<widget::Button>("删除文件")
                      .tone(theme::ButtonTone::danger)
                      .on_click([alert] { alert->open(); });
```

### 直接构造写法

```cpp
auto alert = widget::AlertDialog::create(
    "保存会话已过期",
    "请重新登录后再提交更改。"
);
alert->set_cancel_text(""); // 隐藏取消按钮，仅保留确认按钮
alert->set_confirm_text("重新登录");
alert->set_on_confirm([] { /* 跳转登录 */ });
alert->open();
```

---

## 常见用法

### 单按钮强制知晓提示

将取消文案设为空字符串（`set_cancel_text("")`）会从底部动作行中移除取消按钮，仅保留确认一条出路，适合断网提示、权限失效或版本强制升级通告：

```cpp
auto notice = ui.make<widget::AlertDialog>(
                    "无法连接到同步服务",
                    "当前本地修改已暂存，请检查网络设置后重试。"
                )
                  .configure([](widget::AlertDialog& d) {
                      d.set_cancel_text("");
                      d.set_confirm_text("我知道了");
                  })
                  .build();
```

### 控制长描述截断与自适应最大宽度

长文案场景下可以结合 `.description_max_lines(...)`、`.description_overflow(text::TextOverflow::ellipsis)` 以及 `.panel_max_width(...)`，既允许宽屏展开阅读，又保证不越过视觉上限：

```cpp
auto alert = ui.make<widget::AlertDialog>(
                   "覆盖远程配置？",
                   "本次推送将替换生产环境中的 14 项路由规则与 3 项限流阈值，且立即对所有节点生效。"
               )
                 .panel_width(440.0F)
                 .panel_max_width(480.0F)
                 .description_max_lines(6)
                 .description_overflow(text::TextOverflow::ellipsis)
                 .configure([](widget::AlertDialog& d) {
                     d.set_cancel_text("再检查一下");
                     d.set_confirm_text("确认覆盖");
                     d.set_confirm_tone(theme::ButtonTone::danger);
                 })
                 .build();
```

### 区分“点击确认”“点击取消”与“卸载完成”

`on_confirm` 与 `on_cancel` 在按钮点击瞬间触发，随后对话框自动启动淡出关闭；`on_close` 则在淡出动画结束、面板卸载并恢复焦点后触发（无论经由确认、取消还是程序化 `close()`）：

```cpp
auto alert = ui.make<widget::AlertDialog>(
                   "重置全部快捷键？",
                   "所有自定义快捷键将恢复为出厂默认值。"
               )
                 .configure([](widget::AlertDialog& d) {
                     d.set_on_confirm([] { /* 执行重置 */ });
                     d.set_on_cancel([] { /* 记录用户放弃 */ });
                 })
                 .on_close([] {
                     // 淡出结束且焦点已恢复，可安全释放外部句柄
                 })
                 .build();
```

---

## 与 Dialog 的关系与结构约束

`AlertDialog` 内部组合一个 [`Dialog`](dialog.md)，将两项模态契约固定下来，其余外观、遮罩、居中定位、焦点限制、淡入淡出与无窗口树内回退能力全部复用 `Dialog`：

| 固定项 | 效果 |
| --- | --- |
| `set_dismissible(false)` | 点击遮罩与按 `Escape` 均被吞掉且**不会**关闭，用户必须点击动作按钮（`dismissible()` 恒为 `false`） |
| `set_alert_semantics(true)` | 内部面板暴露 `semantics::Role::alert_dialog`（`"alertdialog"`）而非普通 `dialog` |

面板内部结构固定为三段：
1. **标题区**：使用 `Dialog::set_title(...)`（单行裁剪、`TypographyRole::subtitle`）；
2. **描述区**：内部 `DescriptionSlot`（继承 `primitives::Text`，自动换行、消费 `DialogRecipe::description` 排版与行数/溢出策略）；
3. **底部动作行**：水平 `Flex`（右对齐、`gap = 8.0F`），依次放置取消按钮（`ButtonTone::neutral`，默认 `"取消"`）与确认按钮（默认 `ButtonTone::primary`，默认 `"确定"`）。

### 两条强制输入约束

构造期与对应 setter 都会严格校验以下两条约束，违反时抛出 `std::invalid_argument` 且保留原值：

1. **描述文本不能为空**：`alertdialog` 的无障碍契约要求同时说明后果；只有标题而无说明会让读屏用户无法判断确认对象。
2. **确认按钮文案不能为空**：由于对话框禁止外部关闭，缺少确认按钮会导致用户被困在模态中。取消按钮允许留空（`set_cancel_text("")`），此时组件会直接摘除取消按钮而非显示空按钮。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式入口 | `ui.make<widget::AlertDialog>(std::string title, std::string description)` | 注入 `ui.theme()` 与窗口 `OverlayHost`；`description` 为空抛 `std::invalid_argument` |
| 静态工厂 | `AlertDialog::create(std::string title, std::string description, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<AlertDialog>` |
| 构造函数 | `explicit AlertDialog(std::string title, std::string description, theme::NanTheme theme = theme::default_theme())` | 直接构造；初始关闭 |

### 构建器链式方法（`NodeBuilder<AlertDialog>`）

> 除下表与通用 `NanControl` 布局方法外，文案、色调与动作回调（`set_cancel_text`、`set_confirm_text`、`set_confirm_tone`、`set_on_confirm`、`set_on_cancel`、`set_override` 等）请通过 `.configure([](widget::AlertDialog& d) { ... })` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.description_max_lines(lines)` | `int` | 调用 `set_description_max_lines(lines)` |
| `.description_overflow(overflow)` | `text::TextOverflow` | 调用 `set_description_overflow(overflow)` |
| `.panel_width(width)` | `float` | 调用 `set_panel_width(width)` |
| `.panel_max_width(width)` | `float` | 调用 `set_panel_max_width(width)` |
| `.on_close(handler)` | `std::function<void()>` | 安装作用域守卫的关闭回调（`set_on_close`） |

### 实例方法参考

#### 标题、描述与动作文案

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_title(std::string title)` / `title() const` | `void` / `std::string_view` | 设置或查询标题（同时作为面板读屏 `label`） |
| `set_description(std::string description)` / `description() const` | `void` / `std::string_view` | 设置或查询说明文本；空字符串抛 `std::invalid_argument` |
| `set_cancel_text(std::string text)` / `cancel_text() const` | `void` / `std::string_view` | 设置或查询取消按钮文案（默认 `"取消"`）；设为空字符串时隐藏并移除取消按钮 |
| `set_confirm_text(std::string text)` / `confirm_text() const` | `void` / `std::string_view` | 设置或查询确认按钮文案（默认 `"确定"`）；空字符串抛 `std::invalid_argument` |
| `set_confirm_tone(theme::ButtonTone tone)` / `confirm_tone() const` | `void` / `theme::ButtonTone` | 设置或查询确认按钮色调（默认 `ButtonTone::primary`；破坏性操作推荐 `ButtonTone::danger`） |

#### 状态与事件回调

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `open()` / `close()` / `is_open() const` | `void` / `void` / `bool` | 打开、关闭与查询打开态（淡出期间 `is_open()` 为 `false`）；点击确认或取消按钮会自动调用 `close()` |
| `dismissible()`（`static constexpr noexcept`） | `bool` | 恒返回 `false`，不可配置 |
| `set_on_confirm(std::function<void()> callback)` | `void` | 点击确认按钮时触发（淡出期间忽略重复点击），随后自动 `close()`；内部自保活并拷贝回调，允许回调内释放外部引用 |
| `set_on_cancel(std::function<void()> callback)` | `void` | 点击取消按钮时触发（确认或程序化 `close()` 不会触发），随后自动 `close()`；支持回调内释放外部引用 |
| `set_on_close(std::function<void()> callback)` | `void` | 转发自内部 `Dialog::set_on_close`，淡出完成且面板卸载后触发 |

#### 描述溢出与面板宽度覆盖

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_description_max_lines(int lines)` / `clear_description_max_lines()` / `description_max_lines() const` | `void` / `void` / `int` | 覆盖、清除或查询描述最大行数（默认 `4`；`0` 表示不限；负值规范化为 `0`） |
| `set_description_overflow(text::TextOverflow)` / `clear_description_overflow()` / `description_overflow() const` | `void` / `void` / `text::TextOverflow` | 覆盖、清除或查询描述溢出策略（默认 `text::TextOverflow::clip`；可选 `ellipsis`） |
| `set_panel_width(float width)` / `clear_panel_width()` / `has_panel_width_override() const noexcept` / `panel_width() const` | `void` / `void` / `bool` / `float` | 覆盖、清除或查询面板目标宽度；非有限或 `<= 0` 抛 `std::invalid_argument` 并保留原值；`panel_width()` 返回已合并 `panel_max_width` 后的目标宽度（实际布局仍受视口两侧各 `16.0F` px 边距限制） |
| `set_panel_max_width(float width)` / `clear_panel_max_width()` / `panel_max_width() const noexcept` | `void` / `void` / `std::optional<float>` | 设置或清除可选最大宽度上限（默认 `std::nullopt`）；非有限或 `<= 0` 抛 `std::invalid_argument`；只收紧、不放大目标宽度 |

#### 主题与样式

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::DialogRecipeRule rule)` | `void` | 沿用 `DialogRecipeRule` 做实例级配方覆盖，与独立宽度/描述 setter 自动合并透传 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 同步覆盖内部 `Dialog` 与取消/确认按钮的主题快照 |
| `resolved_style() const` | `theme::ResolvedDialogStyle` | 返回合并所有覆盖后的当前已解析 `Dialog` 样式 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 在取消按钮与确认按钮之间循环聚焦，焦点不会逸出面板 |
| `Enter` / `Space` | 激活当前聚焦的取消或确认按钮，执行对应回调并启动淡出关闭；淡出期间再次点击或按键均被忽略 |
| `Escape` | 被模态层吞掉，**不会**关闭对话框 |
| 点击遮罩（面板外部） | 被模态层吞掉，**不会**关闭对话框 |
| 焦点恢复与减弱动效 | 关闭卸载后焦点恢复至打开前控件；`on_theme_motion_changed()` 与 `on_theme_context_removed()` 即使在对话框处于关闭态（按钮未挂树）时也会同步更新两个动作按钮的 `reduced_motion` 状态 |

---

## 无障碍语义

| 节点 | `role` | 说明 |
| --- | --- | --- |
| 内部面板（`DialogPanel`） | `semantics::Role::alert_dialog` | `role_name()` 输出 `"alertdialog"`；`label` 取当前 `title()` |
| 说明文本（`DescriptionSlot`） | 沿用 `primitives::Text` 语义 | 保持常规文本语义与文本内容暴露 |
| 取消 / 确认按钮 | `semantics::Role::button` | 由内部 [`Button`](button.md) 暴露，`label` 为按钮文案，支持 `Action::activate \| Action::focus` |

---

## 配方与布局

`AlertDialog` 不定义独立配方结构体，所有外观字段全部来自 `DialogRecipe` / `DialogRecipeRule`（基础默认值见 [`Dialog` 主题与配方](dialog.md#主题配方与实例级定制)）。其中与 `AlertDialog` 排版布局直接相关的字段及覆盖规则如下：

| `DialogRecipe` / `DialogRecipeRule` 字段 | 默认值与布局行为 |
| --- | --- |
| `description` | 默认 `ColorToken::muted_foreground`、`typography_role_label`（14 px）、`TypographyRole::label`；支持样式上下文覆写 |
| `description_max_lines` | 默认 `4` 行（`0` 不限，负值规范化为 `0`），按面板可用内宽自动折行；该行数限制仅作用于 `AlertDialog` 描述区 |
| `description_overflow` | `theme::DialogDescriptionOverflow::{clip, ellipsis}`（默认 `clip`）。选用 `ellipsis` 时，测量阶段会先从可用高度扣除标题高度、动作行高度、上下 `padding_y` 与区段 `gap`，按行数与剩余高度中更紧的限制省略；剩余高度不足一整行时裁剪首行，剩余高度为 `0` 时隐藏描述 |
| `metrics.panel_width` / `metrics_panel_width` | 默认 `360.0F` 逻辑 px。规则中非有限或 `<= 0` 的宽度会被忽略并沿用原值，基础配方无效宽度回退到 `360.0F`；实际布局另受视口左右各 `16.0F` px 边距约束 |
| 覆盖优先级 | 实例专属 setter（`set_panel_width` / `set_description_max_lines` / `set_description_overflow`）优先于 `set_override(DialogRecipeRule)`，再回退到当前主题配方；对应的 `clear_*` 恢复继承；`set_panel_max_width` 只收紧最终目标宽度，不会放大 |

### 实例级配方覆盖示例

```cpp
alert->set_override(theme::DialogRecipeRule {
    .panel_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_md),
    .metrics_padding_x = theme::ThemeScalar::literal(20.0F),
    .metrics_padding_y = theme::ThemeScalar::literal(20.0F),
    .description_max_lines = 5,
    .description_overflow = theme::DialogDescriptionOverflow::ellipsis,
});
```

---

## 最佳实践与常见陷阱

- **确认按钮文案应具象化**：相比泛泛的 `"确定"`，尽量写明动作本身（如 `"删除文件"`、`"覆盖配置"`、`"放弃草稿"`），配合 `ButtonTone::danger` 降低误操作风险。
- **不要把 `AlertDialog` 当普通表单弹窗**：它刻意禁止外部关闭且不开放自定义 `content` 槽位；若需要输入框或自定义槽位，请直接使用 [`Dialog`](dialog.md)。
- **将 `AlertDialog` 锚点加入当前页面树**：与 `Dialog` 相同，需挂载到场景树才能由 `on_process` 驱动淡入淡出和主题更新。
- **避免用空字符串测试隐藏描述或确认按钮**：`set_description("")` 与 `set_confirm_text("")` 会直接抛出 `std::invalid_argument`；只有 `set_cancel_text("")` 允许留空以隐藏取消按钮。

---

## 相关组件

- [`Dialog`](dialog.md) —— 通用可关闭模态对话框，支持自定义 `header` / `content` / `footer` 槽位
- [`Sheet`](sheet.md) —— 从视口边缘停靠的模态抽屉
- [`Alert`](alert.md) —— 嵌入页面流中的状态提示条
- [`Button`](button.md) —— 承载确认与取消动作的底层按钮控件

---

## 已知边界

- 描述区不带独立滚动条：即使将 `description_max_lines` 设为 `0`（不限行数），面板总高度仍受当前视口高度约束。
- 不支持在描述区下方插入自定义额外控件（例如“不再提示”复选框）；此类场景请用 [`Dialog`](dialog.md) 自行组合 `set_dismissible(false)` 与 `set_alert_semantics(true)`。
