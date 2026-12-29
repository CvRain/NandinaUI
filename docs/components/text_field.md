# TextField

`TextField` 是单行文本输入控件，适用于表单字段、搜索框、用户名/密码与单行配置项。它内置水平自动滚动、UTF-8 字素级光标与选区、剪贴板快捷键、100 步撤销/重做历史、平台输入法（IME）inline 预编辑、可配置输入光标（竖线/空心框/实心块与闪烁）以及完整的无障碍语义。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/text_field_dark.png">
  <img alt="TextField 组件外观预览（聚焦态、占位符、密码掩码、校验错误、只读态与禁用态）" src="images/text_field_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/text_field.hpp>`（光标类型在 `<nandina/widget/primitives/editable_text.hpp>`） |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::TextField>(value, placeholder)` / `ui.make<widget::TextField>(signal, placeholder)` |
| 直接工厂 | `widget::TextField::create(value = {}, placeholder = {}, theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::text_field` |
| 主题配方 | `theme::TextFieldRecipe` / `theme::TextFieldRecipeRule` / `theme::ResolvedTextFieldStyle` |

---

## 何时使用

| 场景 | 建议 |
| --- | --- |
| 单行文本、邮箱、数字、密码输入、关键字搜索 | **本组件**（`TextField`） |
| 需要多行文本编辑、回车换行与纵向滚动 | 改用 [`TextArea`](text_area.md) |
| 输入筛选并从候选列表中选择一项（可兼顾自由输入） | 改用 [`Combobox`](combobox.md) |
| 仅从固定候选项中单选，不需要自由键入 | 改用 [`Select`](select.md) |
| 仅展示静态或响应式只读文本（无需选区/复制框外观） | 改用 [`Label`](label.md) |

---

## 快速开始

### 声明式写法（推荐）

传入 `reactive::Signal<std::string>` 可一键建立双向绑定；未绑定信号时也可直接传入初始值与占位符：

```cpp
#include <nandina/widget/text_field.hpp>

auto& username = ui.signal<std::string>("");

auto input = ui.make<widget::TextField>(username, "请输入用户名")
                 .width(widget::authoring::fill)
                 .on_submit([](std::string_view value) {
                     // 用户按下 Enter 提交
                 })
                 .build();
```

### 直接构造写法

```cpp
auto field = widget::TextField::create("", "搜索组件…");
field->set_on_change([](std::string_view value) {
    // 用户编辑导致文本变化
});
field->set_on_submit([](std::string_view value) {
    // 按下 Enter
});
```

---

## 常见用法

### 密码输入与表单校验

通过 `.input_purpose(scene::TextInputPurpose::password)` 开启字素级圆点掩码（`•`，`U+2022`）并保护无障碍 `value` 不泄露明文；配合 `.invalid(bool)` 展示错误边框与红色焦点环：

```cpp
auto& password = ui.signal<std::string>("");
auto& invalid = ui.computed<bool>([&password] {
    const auto& value = password.get();
    return !value.empty() && value.size() < 8;
});

auto password_field = ui.make<widget::TextField>(password, "至少 8 位密码")
                          .input_purpose(scene::TextInputPurpose::password)
                          .width(widget::authoring::fill)
                          .build();

ui.bind(password_field, &widget::TextField::set_invalid, invalid);
```

### 只读展示 vs 禁用态

- **只读（`read_only`）** 适合序列号或只读详情。允许聚焦和拖拽选区，非密码用途还可用 `Ctrl+C` 复制。默认底色为 `muted`。
- **禁用（`disabled`）**：不可聚焦、不可选中、忽略全部键鼠输入并降低不透明度。

```cpp
auto token_field = ui.make<widget::TextField>("nan_live_9f8a2c41", "API Token")
                       .read_only(true)
                       .width(widget::authoring::fill);

auto locked_field = ui.make<widget::TextField>("系统保留字段", "")
                        .disabled(true);
```

### 自定义终端风格闪烁光标

```cpp
auto terminal_input = ui.make<widget::TextField>("", "输入命令…")
                          .caret_shape(widget::CaretShape::block)
                          .caret_blink(true)
                          .caret_blink_interval(0.5F)
                          .build();
```

### 响应式事件监听（`value_changed()`）

除 `.on_change(...)` 单回调外，还可通过 `value_changed()` 连接多个订阅者：

```cpp
auto search = ui.make<widget::TextField>("", "过滤列表…").build();
ui.connect(search->value_changed(), [](std::string_view query) {
    // 多处联动过滤
});
```

---

## 外观、变体与状态

`TextField` 没有独立的 tone/treatment 枚举；外观由**可组合位掩码状态 `theme::TextFieldVisualState`** 与**输入用途 `scene::TextInputPurpose`** 控制：

### 视觉状态位掩码（`theme::TextFieldVisualState`）

支持按位或（`|`）组合与 `theme::has_text_field_state(value, state)` 判断：

| 状态位 | 说明 | 默认配方效果 |
| --- | --- | --- |
| `normal` | 常规可编辑态 | `background` 底、`input` 细边框、`radius_md` 圆角 |
| `hovered` | 指针悬停（禁用时恒不置位） | `accent` 弱化底、`ring` 边框 |
| `focused` | 持有键盘焦点 | 恢复 `background` 底与 `input` 边框，开启 `border_focus_ring` 焦点环 |
| `invalid` | 校验失败（`set_invalid(true)`） | 边框与焦点环切换为 `error` 语义色 |
| `read_only` | 只读态（`set_read_only(true)`） | 规则排在最后：始终使用 `muted` 弱化底，同时保留 `invalid` 边框与 `focused` 焦点环 |
| `disabled` | 禁用态（`set_disabled(true)`） | 解析末尾将容器与文本颜色 alpha 乘以 `ScalarToken::opacity_disabled` |

### 输入用途（`scene::TextInputPurpose`）

| 枚举值 | 默认 | 说明 |
| --- | --- | --- |
| `TextInputPurpose::text` | 是 | 普通单行文本 |
| `TextInputPurpose::password` | 否 | 视觉与无障碍 `value` 按字素掩码为 `•`（`U+2022`），向平台输入法提示密码用途 |
| `TextInputPurpose::email` | 否 | 向平台输入法提示邮箱输入用途 |
| `TextInputPurpose::number` | 否 | 向平台输入法提示数字输入用途（不做字符过滤） |

---

## 输入光标

默认外观为 **1 逻辑像素静态竖线（不闪烁）**，可通过 `CaretStyle` / `CaretShape` 配置外观与闪烁节奏：

- **形状（`widget::CaretShape`）**：
  - `CaretShape::bar`（默认）：1 逻辑像素竖线；
  - `CaretShape::outline`：空心方框，宽度取插入点后一个字素单元（行尾或空字段退化为半个字号）；
  - `CaretShape::block`：实心方框（终端式光标，覆盖当前字素单元）。
- **闪烁（`CaretStyle::blink` / `blink_interval`）**：默认关闭；开启后以单相位秒数（默认 `0.53F`）在可见/隐藏间切换，由 `TextField::on_process(dt)` 驱动并在低功耗唤醒机制下精准预约下次翻转。聚焦、移动光标、编辑或提交都会立即重置为可见相位；当系统或主题开启 `reduced_motion` 时，自动冻结在可见态且不再触发周期重绘。
- **空值聚焦行为**：即使输入框为空且正在显示 placeholder，聚焦后仍会在内容起点绘制插入符，未聚焦时不绘制。
- **像素对齐与防裁切**：内容裁剪左缘向下取整到整数像素，`bar` 中心线右移半个线宽；`outline`/`block` 在行尾会按当前光标实际宽度推进水平滚动（`update_scroll`），避免光标被内容框边缘裁切。

```cpp
// 链式写法
auto field = ui.make<widget::TextField>("", "请输入名称")
                 .caret_shape(widget::CaretShape::outline)
                 .caret_blink(true)
                 .caret_blink_interval(0.4F)
                 .build();

// 等价实例 API
field->set_caret_style(widget::CaretStyle {
    .shape = widget::CaretShape::block,
    .blink = true,
    .blink_interval = 0.53F,
});
```

---

## 结构与内部原语

`TextField` 是**无子槽位的叶子控件**，内部以值成员持有：

- `primitives::EditableText`（可通过 `editable_text()` 访问）：承载文本缓冲区、UTF-8 字素导航、选区、100 步撤销/重做栈、IME 组合态与光标闪烁；
- `primitives::Text`（可通过 `placeholder_text()` 访问）：渲染单行省略占位文本。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式静态构造 | `ui.make<widget::TextField>(std::string value = {}, std::string placeholder = {})` | 创建 `NodeBuilder<TextField>`，自动注入 `ui.theme()` 与回调守卫 |
| 声明式双向绑定 | `ui.make<widget::TextField>(reactive::Signal<std::string>& value, std::string placeholder = {})` | 初始同步 `value.get()`，并双向连接 `set_value` 与 `value_changed()` |
| 静态工厂 | `TextField::create(std::string value = {}, std::string placeholder = {}, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<TextField>` |
| 构造函数 | `explicit TextField(std::string value = {}, std::string placeholder = {}, theme::NanTheme theme = theme::default_theme())` | 直接构造 |

### 构建器链式方法（`NodeBuilder<TextField>`）

> 通用布局约束（`.width(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）与 `.configure(...)` 同样适用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.placeholder(value)` | `std::string` | 调用 `set_placeholder(value)` |
| `.input_purpose(purpose)` | `scene::TextInputPurpose` | 调用 `set_input_purpose(purpose)` |
| `.read_only(value)` | `bool` | 调用 `set_read_only(value)` |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |
| `.invalid(value)` | `bool` | 调用 `set_invalid(value)` |
| `.caret_style(style)` | `widget::CaretStyle` | 调用 `set_caret_style(style)` |
| `.caret_shape(shape)` | `widget::CaretShape` | 调用 `set_caret_shape(shape)` |
| `.caret_blink(enabled)` | `bool` | 调用 `set_caret_blink(enabled)` |
| `.caret_blink_interval(seconds)` | `float` | 调用 `set_caret_blink_interval(seconds)` |
| `.on_change(handler)` | `std::function<void(std::string_view)>` | 安装作用域守卫的变更回调（`set_on_change`） |
| `.on_submit(handler)` | `std::function<void(std::string_view)>` | 安装作用域守卫的回车提交回调（`set_on_submit`） |
| `.font(request)` / `.font_family(...)` / `.font_weight(...)` / `.font_slant(...)` | 同对应 setter | 同步覆盖输入文本与占位符字体 |
| `.autofocus()` | 无 | 调用 `request_focus()` |

### 实例方法参考

#### 文本值与占位符

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_value(std::string value)` | `void` | **静默**设置文本值：清空撤销栈与当前 IME 组合态，**不会**触发 `on_change` 与 `value_changed()` |
| `value() const` | `std::string_view` | 返回当前已提交的原始文本（即使在 `password` 模式下也返回原文） |
| `set_placeholder(std::string placeholder)` | `void` | 设置单行省略占位文本，同时作为无障碍 `label` |
| `placeholder() const` | `std::string_view` | 查询当前占位文本 |
| `set_input_purpose(scene::TextInputPurpose purpose)` | `void` | 设置输入法用途提示；切入/切出 `password` 会即时刷新显示掩码与语义值 |

#### 状态控制

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_read_only(bool value)` / `read_only() const` | `void` / `bool` | 只读态（默认 `false`）允许聚焦和选区，非密码用途还可复制。默认配方下仅触发重绘 |
| `set_context_menu_enabled(bool)` / `context_menu_enabled() const` | `void` / `bool` | 开关内置编辑菜单，默认开启。可用 `is_context_menu_open()` 查询菜单是否已打开 |
| `set_disabled(bool value)` / `disabled() const` | `void` / `bool` | 禁用态（默认 `false`）；设为 `true` 时取消拖拽与悬停，并主动释放场景树焦点 |
| `set_invalid(bool value)` / `invalid() const` | `void` / `bool` | 校验错误态（默认 `false`），切换错误边框与错误焦点环并更新语义 |
| `hovered() const` | `bool` | 查询指针是否悬停（禁用时恒为 `false`） |

#### 光标配置

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_caret_style(CaretStyle style)` / `caret_style() const` | `void` / `CaretStyle` | 一次性设置或查询光标形状、闪烁开关与单相位周期 |
| `set_caret_shape(CaretShape shape)` / `caret_shape() const` | `void` / `CaretShape` | 设置或查询光标形状（`bar` / `outline` / `block`） |
| `set_caret_blink(bool enabled)` / `caret_blink() const` | `void` / `bool` | 开关光标闪烁（默认 `false`） |
| `set_caret_blink_interval(float seconds)` / `caret_blink_interval() const` | `void` / `float` | 单相位秒数（默认 `0.53F`；非有限值或 `<= 0` 回退 `0.53F`，`< 0.02F` 夹取到 `0.02F`） |

#### 事件与响应式通知

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_change(std::function<void(std::string_view)>)` | `void` | 用户编辑（键入、删除、剪切、粘贴、撤销/重做、IME 提交）导致文本变化时同步触发 |
| `value_changed() const` | `const reactive::Event<std::string_view>&` | 同一次用户变更发出的多播响应式事件（在 `on_change` 之后触发） |
| `set_on_submit(std::function<void(std::string_view)>)` | `void` | 聚焦状态下按下 `Enter`（非 repeat）时以当前 `value()` 触发 |

#### 字体、主题与管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_font(...)` / `set_font_family(...)` / `set_font_weight(...)` / `set_font_slant(...)` | `void` | 同步覆盖输入值与占位文本的字体属性 |
| `set_override(theme::TextFieldRecipeRule rule)` | `void` | 实例级类型化配方覆盖，主题切换时保留并重解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题覆盖（不再跟随全局切换） |
| `visual_state() const` / `resolved_style() const` | `TextFieldVisualState` / `ResolvedTextFieldStyle` | 查询当前组合位掩码状态与已解析样式 |
| `editable_text()` / `placeholder_text()` | `primitives::EditableText&` / `primitives::Text&` | 访问内部原语（高级用法：可编程控制选区/光标偏移等） |
| `set_text_pipeline(...)` / `text_pipeline() const` | `void` / `text::TextPipeline` | 显式设置或查询文本管线 |
| `text_input_target()` / `text_input_caret_rect()` | `ITextInputTarget*` / `NanRect` | 平台 IME 输入会话协议接口（禁用时 `text_input_target()` 返回 `nullptr`） |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | `!disabled()` 时可获焦点；`focus_hint_requirement()` 为 `always_required`（即使指针点击聚焦也显示焦点环） |
| `Enter` | 非 repeat 按下时触发 `on_submit(value())` 并消费事件，不插入换行符 |
| `Left` / `Right` / `Up` / `Down` / `Home` / `End` | 移动光标（支持按键 repeat）；配合 `Shift` 扩展选区 |
| `Ctrl+Left` / `Ctrl+Right` | 按词移动，密码框将整个值视作一个词。按住 `Shift` 可扩展选区 |
| `Ctrl+Home` / `Ctrl+End` | 到达已提交文本的起点或终点。按住 `Shift` 可选到相应端点 |
| `Backspace` / `Delete` | 非只读时按字素簇删除或删除当前选区（支持 repeat） |
| `Ctrl+Backspace` / `Ctrl+Delete` | 可编辑时优先删除选区，否则向前或向后按词删除。密码框会删到对应端点 |
| `Ctrl+A` / `Ctrl+C` | 全选 / 复制选区。只读时也可用，密码框禁止复制 |
| `Ctrl+X` / `Ctrl+V` | 可编辑时剪切 / 粘贴。密码框只允许粘贴 |
| `Ctrl+Z` / `Ctrl+Shift+Z` / `Ctrl+Y` | 非只读时撤销 / 重做（历史上限 100 步） |
| 文本输入与 IME 组合 | 非只读时写入文本并内联绘制预编辑串与下划线；组合期间抑制占位符；失焦自动清除未提交组合态 |
| 鼠标左键点击 / 拖拽 / `Shift+Click` | 定位光标、捕获指针并拖拽扩展选区；`Shift+Click` 从当前锚点扩展选区；水平超宽时自动滚动保持光标可见 |
| 双击 / 三击 | 选中词 / 逻辑行。密码框双击选中整个值 |
| 右键 / 菜单键 / `Shift+F10` | 打开内置编辑菜单。密码框中复制与剪切项禁用 |
| 鼠标悬停 / 移出 | 更新 `hovered` 状态（paint-only）；禁用时忽略 |
| 禁用态（`disabled == true`） | 不可聚焦，`text_input_target()` 返回 `nullptr`，忽略所有键鼠与编辑输入 |

---

## 无障碍语义

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::text_field` |
| `label` | 当前 `placeholder()` |
| `value` | `edit_.masked_value()`：普通模式返回已提交文本；`TextInputPurpose::password` 下按字形掩码为 `•`（`U+2022`），绝不泄露明文，且不包含未提交的 IME 组合文本 |
| `hint` | 空 |
| `state` | `focusable = !disabled()`、`focused`、`disabled`、`read_only`、`invalid` |
| `actions` | 禁用时为 `Action::none`；非禁用时包含 `Action::focus`，且非只读时附加 `Action::set_value` |
| 语义动作执行 | `on_semantics_action(Action::set_value)` 在非禁用且非只读时通过 `set_value(request.value)` 静默更新文本 |

> 无障碍建议：表单中若将占位符留空，读屏器将缺少字段名称。请始终为每个 `TextField` 提供简洁明确的 `placeholder`（并在视觉布局旁配对可见的 [`Label`](label.md)）。

---

## 主题、配方与实例级定制

配方类型：`theme::TextFieldRecipe` / `theme::TextFieldRecipeRule` / `theme::ResolvedTextFieldStyle`（由 `default_text_field_recipe()` 定义基准值）。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `container.fill` | `ColorToken::background` | 容器背景（`hovered` 切 `accent`、`focused` 复位 `background`、`read_only` 切 `muted`） |
| `container.border` / `border_width` | `ColorToken::input` / `ScalarToken::border_thin` | 边框色与线宽（`hovered` 切 `ring`、`invalid` 切 `error`） |
| `container.radius` | `ScalarToken::radius_md`（默认 8 px） | 容器圆角半径 |
| `value.color` / `font_size` / `role` | `ColorToken::foreground` / `typography_role_label`（14 px） / `TypographyRole::label` | 输入文本样式 |
| `placeholder.color` / `font_size` / `role` | `ColorToken::muted_foreground` / `typography_role_label`（14 px） / `TypographyRole::label` | 占位文本样式 |
| `selection` | `ColorToken::selection` | 文本选区高亮色 |
| `focus.color` / `width` | `ColorToken::ring` / `0.0F`（`focused` 规则开启 `border_focus_ring`，`invalid` 改色为 `error`） | 焦点环样式 |
| `metrics.height` | `36.0F` | 默认高度（逻辑 px） |
| `metrics.padding_x` | `ScalarToken::spacing_md`（默认 12 px） | 左右内容内边距 |
| `metrics.min_height` | `32.0F` | 最小高度 |

### 实例级配方覆盖示例

```cpp
auto search = ui.make<widget::TextField>("", "搜索…")
                  .configure([](widget::TextField& field) {
                      field.set_override(theme::TextFieldRecipeRule {
                          .container_radius = theme::ThemeScalar::token(
                              theme::ScalarToken::radius_full
                          ),
                          .metrics_height = theme::ThemeScalar::literal(40.0F),
                          .metrics_padding_x = theme::ThemeScalar::literal(16.0F),
                      });
                  })
                  .build();
```

---

## 最佳实践与常见陷阱

- **`set_value()` 是静默的，不会触发 `on_change`**：这是刻意设计，用于避免双向绑定循环更新。如果在外部程序化赋值后需要同步衍生业务校验，请基于绑定的 `Signal<std::string>` 使用 `Computed`，而不是指望 `set_value()` 触发 `on_change`。
- **`set_input_purpose(number)` 不会阻止输入字母**：`TextInputPurpose` 只向平台输入法传递提示并控制 `password` 视觉/语义掩码；数字或邮箱格式校验应由应用层通过 `invalid` 状态与校验逻辑完成。
- **宽容器内请显式指定宽度**：`TextField` 在无界宽度下的自然宽度仅等于当前文本与占位符较宽者加左右内边距；在表单中通常应配合 `.width(widget::authoring::fill)` 或固定宽度使用，避免输入变长时抖动布局。
- **密码框的原文边界**　`value()` 与 `editable_text().selected_text()` 可读取原文，请勿写入日志。复制和剪切命令会保留选区及系统剪贴板原有内容。
- **编程定位**　`editable_text().set_caret()` 和 `set_selection()` 接受已提交文本的 UTF-8 字节偏移。将光标移到末尾时传入 `value().size()`。一个字素簇显示为一个圆点，圆点串长度不能用来定位原文。

---

## 相关组件

- [`TextArea`](text_area.md) —— 多行纯文本输入与纵向滚动编辑
- [`Combobox`](combobox.md) —— 带输入框筛选与下拉候选项的组合控件
- [`Select`](select.md) —— 从固定字符串选项中单选
- [`Label`](label.md) —— 静态或响应式表单标题与提示文本

---

## 已知边界

- 当前无内置前后缀图标/清除按钮槽位；如需带搜索图标或一键清空按钮的复合输入框，可通过 [`Surface`](surface.md) + `Row` 组合实现。
- `set_input_purpose()` 仅作会话提示与密码掩码，不内置正则/字符级输入过滤。
- 密码模式下无障碍 `value` 只反映已提交值（按字素掩码），活动中的 IME 未提交组合文本不进入无障碍语义值。
