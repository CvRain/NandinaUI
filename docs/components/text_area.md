# TextArea

`TextArea` 是多行纯文本输入控件，适用于备注、简介、长表单正文、提交说明或代码片段编辑。它与 [`TextField`](text_field.md) 共享底层 `primitives::EditableText`（UTF-8 字素级光标与选区、剪贴板快捷键、100 步撤销/重做、平台 IME 预编辑与可配置输入光标），在此基础上提供按宽度自动软换行、`Enter` 硬换行、行数驱动的默认高度以及纵向滚轮滚动。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/text_area_dark.png">
  <img alt="TextArea 组件外观预览" src="images/text_area_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/text_area.hpp>`（光标类型在 `<nandina/widget/primitives/editable_text.hpp>`） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::TextArea>(value, placeholder)` / `ui.make<widget::TextArea>(signal, placeholder)` |
| 直接工厂 | `widget::TextArea::create(value = {}, theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::text_field` |
| 主题配方 | `theme::TextAreaRecipe` / `theme::TextAreaRecipeRule` / `theme::ResolvedTextAreaStyle` |

---

## 何时使用

当用户需要输入或编辑可能跨多行的纯文本，并期望 `Enter` 插入换行而非提交表单时使用 `TextArea`：

| 场景 | 建议 |
| --- | --- |
| 评论、备注、多行描述、日志/脚本片段编辑 | **本组件**（`TextArea`） |
| 用户名、搜索框、密码、回车即提交的单行输入 | 改用 [`TextField`](text_field.md) |
| 输入筛选并从候选项列表中选择一项 | 改用 [`Combobox`](combobox.md) |
| 仅展示静态或响应式多行只读文案（无需选区/复制编辑框外观） | 改用 [`Label`](label.md) |

---

## 快速开始

### 声明式写法（推荐）

传入 `reactive::Signal<std::string>` 可一键建立双向绑定；通过 `.configure(...)` 可调整可见行数（`set_rows`）：

```cpp
#include <nandina/widget/text_area.hpp>

auto& bio = ui.signal<std::string>("");

auto editor = ui.make<widget::TextArea>(bio, "写一段自我介绍…")
                  .width(widget::authoring::fill)
                  .configure([](widget::TextArea& area) {
                      area.set_rows(5);
                  })
                  .build();
```

### 直接构造写法

注意直接构造与 `TextArea::create(...)` 只接受初始文本与主题，占位文本通过 `set_placeholder(...)` 设置：

```cpp
auto area = widget::TextArea::create("第一行\n第二行");
area->set_placeholder("输入详细说明…");
area->set_rows(4);
area->set_on_change([](std::string_view value) {
    // 响应用户编辑导致的内容变化
});
```

---

## 常见用法

### 配合字数统计与响应式绑定

```cpp
auto& notes = ui.signal<std::string>("");
auto& counter = ui.computed<std::string>([&notes] {
    return "当前字节数：" + std::to_string(notes.get().size());
});

auto form_field = ui.column(
    ui.make<widget::Label>("发布说明"),
    ui.make<widget::TextArea>(notes, "描述本次变更要点（支持 Enter 换行）…")
        .width(widget::authoring::fill)
        .configure([](widget::TextArea& area) {
            area.set_rows(6);
        }),
    ui.make<widget::Label>(counter)
        .color_token(theme::ColorToken::muted_foreground)
).gap(6.0F);
```

### 只读文本块（允许选区与复制）vs 禁用态

`read_only` 允许用户聚焦、滚动查看和拖拽选区。非密码用途还可用 `Ctrl+C` 复制，适合展示多行日志或配置片段。`disabled` 会禁止聚焦并忽略键鼠与滚轮输入。

```cpp
auto cert_preview = ui.make<widget::TextArea>(pem_text, "SSH 公钥")
                        .read_only(true)
                        .width(widget::authoring::fill)
                        .configure([](widget::TextArea& area) {
                            area.set_rows(4);
                        });

auto locked_notes = ui.make<widget::TextArea>("归档内容不可编辑", "")
                        .disabled(true)
                        .width(widget::authoring::fill);
```

### 宽光标、闪烁配置与多行密码掩码

```cpp
auto block_editor = ui.make<widget::TextArea>("", "输入多行命令…")
                        .width(widget::authoring::fill)
                        .caret_shape(widget::CaretShape::block)
                        .caret_blink(true)
                        .caret_blink_interval(0.5F)
                        .build();

auto secret_area = ui.make<widget::TextArea>("", "输入多行密钥…")
                       .input_purpose(scene::TextInputPurpose::password)
                       .width(widget::authoring::fill)
                       .build();
```

---

## 外观、变体与状态

`TextArea` 无独立语义变体枚举，外观由**位掩码状态 `theme::TextAreaVisualState`** 与**正交只读选择器 `TextAreaRecipeRule::read_only`** 共同决定：

### 视觉状态位掩码（`theme::TextAreaVisualState`）

支持按位或（`|`）组合与 `theme::has_text_area_state(value, state)` 判断：

| 状态位 | 说明 | 默认配方效果 |
| --- | --- | --- |
| `normal` | 默认常规态（`0`） | `background` 底、`input` 细边框、`radius_md` 圆角 |
| `focused` | 持有键盘焦点（`1 << 0`） | 开启 `ScalarToken::border_focus_ring`（`2.0F`）焦点环 |
| `disabled` | 禁用态（`1 << 1`） | 解析末尾将 `container.fill` / `container.border` / `value.color` / `placeholder.color` alpha 乘 `ScalarToken::opacity_disabled`（`0.45F`） |

### 只读态与输入用途

- **只读态（`read_only`）**：不在 `TextAreaVisualState` 枚举中，而是通过 `TextAreaRecipeRule::read_only` 布尔选择器独立匹配（默认 `read_only = true` 规则排在 `focused` 规则之前，将容器底色切至 `ColorToken::muted`，且聚焦时仍保留焦点环）。
- **输入用途（`scene::TextInputPurpose`）** 支持 `text`（默认）、`password`、`email`、`number`。会话启动时同时传递用途与多行提示（`multiline = true`）。`email`、`number` 不限制可输入字符。
- **密码用途** 每个字素簇显示为一个 `•`（`U+2022`）。无障碍值仅包含已提交文本的掩码。`value()` 与 `editable_text().selected_text()` 可读取原文。复制和剪切不会改变选区或系统剪贴板，可编辑时仍可粘贴。

---

## 输入光标

空值聚焦时即使显示 placeholder 也会在内容起点绘制插入符；光标形状与闪烁配置和 `TextField` 共用 `widget::CaretShape` / `widget::CaretStyle`（`bar` 竖线默认、`outline` 空心方框、`block` 实心方框；闪烁默认关闭，单相位默认 `0.53F` 秒，由 `TextArea::on_process(dt)` 驱动并在低功耗唤醒机制下预约下次翻转）。当系统或主题启用 `reduced_motion` 时，闪烁自动冻结为常亮且不产生周期重绘。

由于软换行行尾没有水平滚动可用，绘制 `outline` / `block` 宽光标时会把内容裁剪右缘按光标实际宽度扩展（不超过控件右边界），避免光标右半被裁切。更多光标细节见 [TextField 的输入光标一节](text_field.md#输入光标)。

---

## 结构与槽位

`TextArea` 是**无子槽位的叶子控件**，内部以值成员持有：

- `primitives::EditableText`（可通过 `editable_text()` 访问）：管理多行文本缓冲区（`TextWrap::wrap`、`max_lines = 0`）、字素导航、选区、100 步撤销/重做栈、IME 组合态与光标闪烁；
- `primitives::Text`：渲染单行省略占位文本（`TextOverflow::ellipsis`、`max_lines = 1`）。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式静态构造 | `ui.make<widget::TextArea>(std::string value = {}, std::string placeholder = {})` | 创建 `NodeBuilder<TextArea>`，自动注入 `ui.theme()`、设置 `placeholder` 并开启作用域回调守卫 |
| 声明式双向绑定 | `ui.make<widget::TextArea>(reactive::Signal<std::string>& value, std::string placeholder = {})` | 初始同步 `value.get()`，并双向绑定 `set_value` 与 `value_changed()` |
| 静态工厂 | `TextArea::create(std::string value = {}, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<TextArea>`（占位文本需另调 `set_placeholder()`） |
| 构造函数 | `explicit TextArea(std::string value = {}, theme::NanTheme theme = theme::default_theme())` | 直接构造并开启多行 IME 提示 |

### 构建器链式方法（`NodeBuilder<TextArea>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）与 `.configure([](widget::TextArea& a) { ... })` 同样适用。
> 注意：`set_rows(int)`、`set_value(std::string)`、`set_override(...)`、`set_theme(...)` 无独立链式简写，请使用 `.configure(...)` 调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.placeholder(value)` | `std::string` | 调用 `set_placeholder(value)` |
| `.input_purpose(purpose)` | `scene::TextInputPurpose` | 调用 `set_input_purpose(purpose)` |
| `.read_only(value)` | `bool` | 调用 `set_read_only(value)` |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.caret_style(style)` | `widget::CaretStyle` | 调用 `set_caret_style(style)` |
| `.caret_shape(shape)` | `widget::CaretShape` | 调用 `set_caret_shape(shape)` |
| `.caret_blink(enabled)` | `bool` | 调用 `set_caret_blink(enabled)` |
| `.caret_blink_interval(seconds)` | `float` | 调用 `set_caret_blink_interval(seconds)` |
| `.font(request)` / `.font_family(...)` / `.font_weight(...)` / `.font_slant(...)` | 同对应 setter | 同步覆盖输入文本与占位文本字体属性 |
| `.on_change(handler)` | `std::function<void(std::string_view)>` | 安装作用域守卫的变更回调（`set_on_change`） |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### 实例方法参考

#### 文本值、占位符与行数

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_value(std::string value)` | `void` | **静默**设置文本值：清空滚轮光标锚定、撤销栈与未提交 IME 组合态，**不触发** `on_change` 与 `value_changed()` |
| `value() const` | `std::string_view` | 返回当前已提交的原始文本（即使在 `password` 模式下也返回原文） |
| `set_placeholder(std::string placeholder)` / `placeholder() const` | `void` / `std::string_view` | 设置或查询单行省略占位文本（亦作为无障碍 `label`） |
| `set_rows(int rows)` / `rows() const` | `void` / `int` | 设置或查询默认可见行数（最小夹取为 `1`；默认取配方 `metrics.rows = 3`）；显式调用后锁定不再随主题配方行数变更 |
| `set_input_purpose(scene::TextInputPurpose)` / `input_purpose() const` | `void` / `scene::TextInputPurpose` | 设置或查询输入法用途（默认 `text`）；切换 `password` 即时刷新掩码与语义 |
| `scroll_offset() const` | `foundation::NanPoint` | 查询当前逻辑像素滚动偏移（`x` 恒为 `0.0F`，`y` 为纵向滚动量） |
| `set_scrollbar_visibility(scene::ScrollbarVisibility)` / `scrollbar_visibility() const` | `void` / `scene::ScrollbarVisibility` | 纵向覆盖式滚动条默认 `automatic`，内容溢出时显示。可设为 `always` 或 `hidden` |

#### 状态与光标配置

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_read_only(bool value)` / `read_only() const` | `void` / `bool` | 只读态（默认 `false`）允许聚焦、滚动和选区，非密码用途还可复制。禁止编辑与 `Enter` 换行 |
| `set_context_menu_enabled(bool)` / `context_menu_enabled() const` | `void` / `bool` | 开关内置编辑菜单，默认开启。可用 `is_context_menu_open()` 查询菜单是否已打开 |
| `set_disabled(bool value)` / `disabled() const` | `void` / `bool` | 禁用态（默认 `false`）；设为 `true` 时取消拖拽并在持有场景树焦点时释放焦点 |
| `set_caret_style(CaretStyle)` / `caret_style() const` | `void` / `CaretStyle` | 设置或查询光标形状、闪烁开关与单相位周期 |
| `set_caret_shape(CaretShape)` / `caret_shape() const` | `void` / `CaretShape` | 设置或查询光标形状（`bar` / `outline` / `block`） |
| `set_caret_blink(bool)` / `caret_blink() const` | `void` / `bool` | 开关光标闪烁（默认 `false`） |
| `set_caret_blink_interval(float)` / `caret_blink_interval() const` | `void` / `float` | 单相位秒数（默认 `0.53F`；非有限或 `<= 0` 回退 `0.53F`，`< 0.02F` 夹取到 `0.02F`） |

#### 事件与响应式绑定

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_change(std::function<void(std::string_view)>)` | `void` | 用户编辑（键入、`Enter` 换行、删除、剪切、粘贴、撤销/重做、IME 提交）导致文本变化时同步触发 |
| `value_changed() const` | `const reactive::Event<std::string_view>&` | 同一次用户变更发出的多播响应式事件（在 `on_change` 之后触发） |

#### 字体、主题与管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_font(...)` / `set_font_family(...)` / `set_font_weight(...)` / `set_font_slant(...)` | `void` | 同步覆盖输入文本与占位文本字体属性并锁定不随上下文隐式覆盖 |
| `set_override(theme::TextAreaRecipeRule rule)` | `void` | 实例级类型化配方覆盖，主题切换时保留并重解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题覆盖（不再跟随全局切换） |
| `visual_state() const` / `resolved_style() const` | `TextAreaVisualState` / `ResolvedTextAreaStyle` | 查询当前组合位掩码状态与已解析样式 |
| `editable_text()` | `primitives::EditableText&`（含 `const` 重载） | 访问内部可编辑文本原语（高级用法：可编程控制选区与光标位置） |
| `set_text_pipeline(...)` / `text_pipeline() const` | `void` / `text::TextPipeline` | 显式设置或查询文本管线 |
| `text_input_target()` / `text_input_caret_rect()` | `ITextInputTarget*` / `NanRect` | 平台 IME 输入会话协议接口（禁用时 `text_input_target()` 返回 `nullptr`） |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 未禁用时可获焦点，包括只读态。`focus_hint_requirement()` 为 `always_required`（指针点击聚焦也显示焦点环） |
| `Enter` | 聚焦状态下按下（非 repeat）且 `!read_only()` 时插入换行符 `"\n"` 并消费事件（**不**触发提交，无 `on_submit`） |
| `Left` / `Right` / `Up` / `Down` / `Home` / `End` | 按视觉行移动光标（支持按键 repeat）；配合 `Shift` 扩展选区 |
| `Ctrl+Left` / `Ctrl+Right` | 按词移动，密码用途将整个值视作一个词。按住 `Shift` 可扩展选区 |
| `Ctrl+Home` / `Ctrl+End` | 跳到整篇已提交文本的开头或末尾。配合 `Shift` 可跨行扩展选区 |
| `Backspace` / `Delete` | 非只读时按字素簇删除或删除当前选区（支持 repeat） |
| `Ctrl+Backspace` / `Ctrl+Delete` | 可编辑时优先删除选区，否则向前或向后按词删除。密码用途会删到对应端点 |
| `Ctrl+A` / `Ctrl+C` | 全选 / 复制选区。只读时也可用，密码用途禁止复制 |
| `Ctrl+X` / `Ctrl+V` | 可编辑时剪切 / 粘贴。密码用途只允许粘贴 |
| `Ctrl+Z` / `Ctrl+Shift+Z` / `Ctrl+Y` | 可编辑时撤销 / 重做 / 重做（100 步历史） |
| 文本输入与 IME 组合 | 非只读时插入文本与内联预编辑；失焦自动清空未提交组合态 |
| 鼠标左键点击 / 拖拽 / `Shift+Click` | 定位光标、捕获指针并拖拽扩展选区；`Shift+Click` 从锚点扩展选区 |
| 双击 / 三击 | 选中词 / 以换行符分隔的逻辑行。软换行不会拆分逻辑行 |
| 右键 / 菜单键 / `Shift+F10` | 打开内置编辑菜单。密码用途中复制与剪切项禁用 |
| 鼠标滚轮 | 按 `40.0F` 逻辑 px/刻度纵向滚动，允许把光标暂滚出视口（移动光标或编辑后自动恢复跟随光标滚动）；滚动至顶/底边界时不再消费事件，交由外层滚动容器接管 |
| 禁用态（`disabled == true`） | 不可聚焦，`text_input_target()` 返回 `nullptr`，忽略全部键鼠、滚轮与编辑输入 |

---

## 无障碍语义

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::text_field` |
| `label` | 当前 `placeholder()` |
| `value` | `edit_.masked_value()`：仅包含已提交文本；`password` 用途下每个字素簇对应一个 `•`（`U+2022`）；IME 未提交预编辑内容不进入语义值 |
| `hint` | 空 |
| `state` | `focusable = !disabled()`、`focused`、`disabled`、`read_only` |
| `actions` | 禁用时为 `Action::none`；非禁用时包含 `Action::focus`，且非只读时附加 `Action::set_value` |
| 语义动作执行 | `on_semantics_action(Action::set_value)` 在非禁用且非只读时调用 `set_value(request.value)` 静默更新内容 |

---

## 主题、配方与实例级定制

配方类型：`theme::TextAreaRecipe`（含 `theme::TextAreaMetrics`）/ `theme::TextAreaRecipeRule` / `theme::ResolvedTextAreaStyle`（由 `default_text_area_recipe()` 定义基准值）。默认规则先匹配 `read_only = true`（将容器底切为 `ColorToken::muted`），再匹配 `state = focused`（开启 `border_focus_ring`）。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `container.fill` | `ColorToken::background`（`read_only` 规则切为 `ColorToken::muted`） | 容器背景填充 |
| `container.border` / `border_width` | `ColorToken::input` / `ScalarToken::border_thin`（`1.0F`） | 容器边框色与线宽 |
| `container.radius` | `ScalarToken::radius_md`（`8.0F`） | 容器圆角半径（逻辑 px） |
| `value.color` / `font_size` / `role` | `ColorToken::foreground` / `typography_role_label`（`14.0F`） / `TypographyRole::body` | 输入正文样式 |
| `placeholder.color` / `font_size` / `role` | `ColorToken::muted_foreground` / `typography_role_label`（`14.0F`） / `TypographyRole::body` | 占位文本样式 |
| `selection` | `ColorToken::selection` | 选区高亮填充色 |
| `focus.color` / `width` | `ColorToken::ring` / `literal(0.0F)`（`focused` 规则为 `border_focus_ring = 2.0F`） | 焦点环颜色与线宽 |
| `metrics.rows` | `literal(3.0F)` | 默认可见行数（未显式调用 `set_rows()` 时生效） |
| `metrics.line_height` | `literal(20.0F)` | 计算默认高度用的每行逻辑高度（实际换行行高由文本布局后端决定） |
| `metrics.padding_x` / `metrics.padding_y` | `ScalarToken::spacing_md`（`12.0F`） / `ScalarToken::spacing_sm`（`8.0F`） | 水平与垂直内边距（逻辑 px） |

### 实例级配方覆盖示例

```cpp
auto code_box = ui.make<widget::TextArea>("", "粘贴 JSON 配置…")
                    .width(widget::authoring::fill)
                    .configure([](widget::TextArea& area) {
                        area.set_rows(8);
                        area.set_override(theme::TextAreaRecipeRule {
                            .container_radius = theme::ThemeScalar::token(
                                theme::ScalarToken::radius_sm
                            ),
                            .metrics_padding_x = theme::ThemeScalar::literal(14.0F),
                            .metrics_padding_y = theme::ThemeScalar::literal(10.0F),
                        });
                    })
                    .build();
```

---

## 最佳实践与常见陷阱

- **表单布局中务必约束宽度**：在无界宽度下，`TextArea` 的自然宽度按当前未换行文本与占位符较宽者计算；只有给定有限宽度（如 `.width(widget::authoring::fill)` 或固定像素宽度）时，软换行才会按预期发生。
- **`set_rows()` 与配方 `metrics.rows` 的优先级**：一旦调用 `set_rows(n)`，`rows_explicit_` 即置位，后续主题切换或 `set_override({.metrics_rows = ...})` 不会覆盖显式指定的行数；若希望随主题变化，请通过配方规则调整而非调用 `set_rows()`。
- **区分 `TextArea` 与 `TextField` 的状态能力**：`TextArea` 没有 `invalid` 校验态、悬停变色规则和 `on_submit` 回调；若需要表单校验红框，可通过 `set_override(theme::TextAreaRecipeRule{.container_border = ..., .focus_ring_color = ...})` 按校验信号切换，或在表单外围提供错误提示文本。
- **不要把 `TextArea::create(...)` 的第二个参数当成占位符**：`TextArea::create(value, theme)` 第二个参数是 `theme::NanTheme`；声明式入口 `ui.make<widget::TextArea>(value, placeholder)` 才接收 `placeholder`。

---

## 相关组件

- [`TextField`](text_field.md) —— 单行文本输入、密码框、校验态与回车提交
- [`Combobox`](combobox.md) —— 带输入筛选与候选列表的下拉组合框
- [`Label`](label.md) —— 静态或响应式多行只读文本展示

---

## 已知边界

- `semantics::Role` 当前没有独立的多行文本枚举值，无障碍角色沿用 `semantics::Role::text_field`。
- 当前不支持 `invalid` 内置视觉状态位与 `hovered` 悬停变色状态位，也没有按内容自动增高（auto-grow）模式。
