# Dialog

`Dialog` 用于展示需要用户立即处理、并暂时阻断页面其余操作的模态内容——例如确认操作、重要表单录入或上下文配置。它提供铺满视口的半透明遮罩、居中模态面板、下层输入阻断，以及打开期间的焦点限制与关闭后的焦点恢复；在窗口环境中自动托管到窗口级 `OverlayHost`，因此不会被 `ScrollView`、`Card` 等裁剪容器截断。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/dialog_dark.png">
  <img alt="Dialog 组件外观预览（模态遮罩、居中面板、正文与底部操作按钮）" src="images/dialog_light.png" width="720">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/dialog.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Dialog>(title = {}, content = nullptr)` |
| 直接工厂 | `widget::Dialog::create(theme = theme::default_theme())` |
| 语义角色 | 面板暴露 `semantics::Role::dialog`（启用 `set_alert_semantics(true)` 时为 `semantics::Role::alert_dialog`） |
| 主题配方 | `theme::DialogRecipe` / `theme::DialogRecipeRule` / `theme::ResolvedDialogStyle` |

---

## 何时使用

当任务需要用户明确完成或取消后才能回到主界面时使用 `Dialog`。如果只是非阻断提示、边缘侧栏或控件旁浮层，应选用更轻量的组件：

| 场景 | 建议 |
| --- | --- |
| 居中展示表单、设置弹窗或可按 `Escape` / 点击遮罩关闭的模态确认 | **本组件**（`Dialog`） |
| 不可逆或高风险操作，必须由用户点击明确按钮表态（禁止 `Escape` / 点击外部关闭） | 改用 [`AlertDialog`](alert_dialog.md) |
| 从视口左/右/顶/底边缘滑出的详情检查器、编辑面板或抽屉导航 | 改用 [`Sheet`](sheet.md) |
| 仅提示一段状态信息、无需打断当前操作流 | 改用页内 [`Alert`](alert.md) 或 [`Label`](label.md) |
| 需要持续显示在页面布局中的分组卡片 | 改用 [`Card`](card.md) |
| 锚定在某个触发控件旁的非模态浮层或简短提示 | 改用 [`Popover`](popover.md) 或 [`Tooltip`](tooltip.md) |
| 键盘优先的全局命令搜索与执行面板 | 改用 [`CommandPalette`](command_palette.md) |

---

## 快速开始

### 声明式写法（推荐）

通过 `BuildContext`（`ui`）构造会自动注入当前主题与窗口级 `OverlayHost`，无需应用手动创建浮层宿主。`Dialog` 节点本身只是挂载在页面树里的锚点，打开时面板被托管到窗口浮层，关闭时回到锚点状态：

```cpp
#include <nandina/widget/button.hpp>
#include <nandina/widget/dialog.hpp>
#include <nandina/widget/label.hpp>

auto dialog = ui.make<widget::Dialog>(
                    "放弃未保存的更改？",
                    ui.make<widget::Label>("离开当前页面将丢失本次编辑内容。").build()
                )
                  .build();

const std::weak_ptr<widget::Dialog> weak_dialog = dialog;
dialog->set_footer(
    ui.row(
          ui.make<widget::Button>("继续编辑")
              .treatment(theme::ButtonTreatment::outlined)
              .on_click([weak_dialog] {
                  if (auto current = weak_dialog.lock()) {
                      current->close();
                  }
              }),
          ui.make<widget::Button>("放弃更改")
              .tone(theme::ButtonTone::danger)
              .on_click([weak_dialog] {
                  // 执行放弃逻辑
                  if (auto current = weak_dialog.lock()) {
                      current->close();
                  }
              })
    )
        .gap(8.0F)
        .build()
);

auto trigger = ui.make<widget::Button>("离开页面")
                   .on_click([dialog] { dialog->open(); });
```

### 直接构造写法

脱离 `BuildContext`（如自定义复合控件内部或单元测试）时使用 `Dialog::create(...)`：

```cpp
auto dialog = widget::Dialog::create();
dialog->set_title("重命名文件");
dialog->set_content(widget::Label::create("请输入新的文件名称。"));
dialog->open();
```

---

## 常见用法

### 带表单输入的模态对话框

在 `content` 槽位组合输入控件，在 `footer` 槽位放置操作按钮；打开时焦点自动进入面板内首个可聚焦控件（如输入框），用户可直接键入内容：

```cpp
auto& name = ui.signal<std::string>("");
auto dialog = ui.make<widget::Dialog>("新建工作区").build();
const std::weak_ptr<widget::Dialog> weak_dialog = dialog;

dialog->set_content(
    ui.column(
          ui.make<widget::Label>("工作区名称"),
          ui.make<widget::TextField>(name, "例如：核心组件库")
              .width(widget::authoring::fill)
    )
        .gap(8.0F)
        .build()
);

dialog->set_footer(
    ui.row(
          ui.make<widget::Button>("取消")
              .treatment(theme::ButtonTreatment::outlined)
              .on_click([weak_dialog] {
                  if (auto current = weak_dialog.lock()) {
                      current->close();
                  }
              }),
          ui.make<widget::Button>("创建")
              .tone(theme::ButtonTone::primary)
              .on_click([weak_dialog, &name] {
                  // 提交 name.peek()
                  if (auto current = weak_dialog.lock()) {
                      current->close();
                  }
              })
    )
        .gap(8.0F)
        .build()
);
```

### 自定义头部槽位

默认情况下 `set_title(...)` 使用内置单行标题文本；若需要在头部放置徽标、图标或状态指示，调用 `set_header(...)` 替换整个头部区域（与 `set_title(...)` 互斥，后设置者生效）：

```cpp
auto dialog = ui.make<widget::Dialog>().build();
dialog->set_header(
    ui.row(
          ui.make<widget::Label>("同步冲突")
              .typography_role(theme::TypographyRole::subtitle),
          ui.make<widget::Badge>("2 项待处理")
              .tone(theme::BadgeTone::warning)
    )
        .gap(8.0F)
        .build()
);
```

### 强制模态与关闭后清理

需要等待异步步骤或必须点击按钮才能关闭时，将 `set_dismissible(false)` 设为禁用外部关闭；同时在 `set_on_close(...)` 中执行卸载后的状态重置（`on_close` 在淡出动画结束、面板卸载并恢复焦点后触发，允许在回调内安全释放最后一个 `shared_ptr<Dialog>`）：

```cpp
auto dialog = ui.make<widget::Dialog>("正在迁移数据")
                  .configure([](widget::Dialog& d) {
                      d.set_dismissible(false);
                  })
                  .on_close([] {
                      // 面板已完全卸载，可安全刷新外部状态或销毁句柄
                  })
                  .build();
```

### 面板内嵌套下拉与浮层

面板内部包含 [`Select`](select.md)、[`Combobox`](combobox.md)、[`DropdownMenu`](dropdown_menu.md) 或 [`Tooltip`](tooltip.md) 时，子浮层会自动抬升到模态遮罩之上并正常响应指针与键盘交互，无需额外配置。

---

## 结构与槽位

`Dialog` 内部由 `DismissLayer`（遮罩与外部关闭）→ `FocusScope`（焦点限制与恢复）→ `DialogPanel`（居中面板）三层构成。面板按从上到下的顺序划分三个固定语义槽位，缺省均为空且不占高度与间距：

```text
DialogPanel (padding_x / padding_y)
 ├─ header   ← set_title() 文本便捷入口 或 set_header() 自定义控件（二选一）
 ├─ [gap]
 ├─ content  ← set_content() 主体内容
 ├─ [gap]
 └─ footer   ← set_footer() 底部操作区
```

| 槽位接口 | 约束与行为说明 |
| --- | --- |
| `set_title(std::string)` | `header` 槽位的文本便捷入口（单行裁剪、`TypographyRole::subtitle`）；若此前设置了自定义 `header`，旧自定义节点会被移除销毁 |
| `set_header(std::shared_ptr<NanControl>)` | 用任意游离控件取代头部（与 `set_title()` 互斥，后设置者生效；之后仍可再次调用 `set_title()` 切回标题文本） |
| `set_content(std::shared_ptr<NanControl>)` | 替换面板主体槽位 |
| `set_footer(std::shared_ptr<NanControl>)` | 替换面板底部操作区槽位 |

**节点所有权与校验规则**：传入 `set_header` / `set_content` / `set_footer` 的控件必须非空（否则抛 `std::invalid_argument`）且尚未挂载到任何父节点（`parent() == nullptr`，否则抛 `std::logic_error`）。替换已有槽位时，旧内容会通过 `remove_and_delete` 立即移除销毁。

### 无窗口上下文（树内模态回退）

在脱离窗口的单元测试或离屏渲染场景中没有可用的 `OverlayHost`。此时 `Dialog` 在首次 `open()` 时自动固定为树内模态模式：面板直接挂载为 `Dialog` 的子节点，依赖 `z_index_hint() == 1` 压过同级兄弟，并以父容器范围作为遮罩区域。其输入阻断、焦点循环与回调契约与浮层托管模式保持一致，应用层构造代码无需修改。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式入口 | `ui.make<widget::Dialog>(std::string title = {}, std::shared_ptr<scene::NanControl> content = nullptr)` | 自动注入 `ui.theme()` 与 `ui.overlay_host()`；非空 `title` 调用 `set_title`，非空 `content` 调用 `set_content` |
| 静态工厂 | `Dialog::create(theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Dialog>` |
| 构造函数 | `explicit Dialog(theme::NanTheme theme = theme::default_theme())` | 直接构造，初始处于关闭且不可见状态 |

### 构建器链式方法（`NodeBuilder<Dialog>`）

> `Dialog` 在构建器中可直接链式调用 `.on_close(handler)`（自动按 `BuildContext` 作用域守卫）以及通用 `NanControl` 方法。`set_title`、`set_header`、`set_content`、`set_footer`、`set_dismissible`、`set_override` 等未提供独立简写，请在 `.configure([](widget::Dialog& d) { ... })` 中或通过构建后的 `shared_ptr<Dialog>` 调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.on_close(handler)` | `std::function<void()>` | 安装作用域守卫的关闭回调（`set_on_close`） |

### 实例方法参考

#### 内容与槽位

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_title(std::string title)` | `void` | 设置内置头部标题文本，同时更新 `DialogPanel` 的无障碍 `label` |
| `title() const` | `std::string_view` | 读取当前标题文本（未设置过标题时为空） |
| `set_header(std::shared_ptr<scene::NanControl> header)` | `Dialog&` | 设置自定义头部控件（非空、游离），支持链式调用 |
| `set_content(std::shared_ptr<scene::NanControl> content)` | `Dialog&` | 设置主体内容控件（非空、游离），支持链式调用 |
| `set_footer(std::shared_ptr<scene::NanControl> footer)` | `Dialog&` | 设置底部操作区控件（非空、游离），支持链式调用 |

#### 打开、关闭与模态策略

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `open()` | `void` | 打开对话框并启动淡入动画（`motion.long_duration`，`ease_out`）；已打开或淡入中重复调用为幂等 no-op；淡出中途再次 `open()` 会取消关闭并重新聚焦面板内部 |
| `close()` | `void` | 启动淡出动画（`motion.long_duration`，`ease_in`），动画完成后卸载面板、恢复打开前焦点并触发 `on_close`；未打开或已在淡出中重复调用为 no-op |
| `is_open() const` | `bool` | 仅在 `opening` / `opened` 阶段返回 `true`；淡出期间（`closing`）立即返回 `false`，此时面板仍在绘制直至淡出结束 |
| `set_dismissible(bool dismissible)` / `dismissible() const` | `void` / `bool` | 控制是否允许点击遮罩或按 `Escape` 关闭（默认 `true`）；设为 `false` 时两类输入仍会被模态层吞掉但不会关闭 |
| `set_on_close(std::function<void()> callback)` | `void` | 淡出完成、面板卸载且焦点恢复后触发一次；内部自保活并拷贝回调，允许在回调内释放最后一个外部引用 |
| `set_alert_semantics(bool enabled)` | `void` | 为内部面板切换 `Role::alert_dialog`（默认 `false` 即 `Role::dialog`），供 [`AlertDialog`](alert_dialog.md) 等断言式场景使用，不影响外观与关闭策略 |

#### 主题、样式与文本管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::DialogRecipeRule rule)` | `void` | 实例级配方覆盖规则（整体替换）；随全局主题或亮暗模式切换自动重解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖；调用后该实例不再跟随全局 `ThemeManager` 切换 |
| `resolved_style() const` | `theme::ResolvedDialogStyle` | 返回当前主题与实例覆盖叠加后的已解析样式 |
| `set_text_pipeline(text::TextPipeline)` | `void` | 显式设置内部标题文本管线 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 由场景树或测试宿主注入默认文本管线与字体上下文 |
| `z_index_hint() const` | `int` | 树内回退打开期间返回 `1`，其余情况返回 `0` |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| 下层页面输入 | 打开期间模态浮层（`OverlayLevel::modal`，`block_below = true`）阻断其下全部指针、滚轮与键盘输入，下层按钮、`Select`、`Tooltip` 均不响应 |
| 点击遮罩（面板外部左键按下） | `dismissible() == true` 时调用 `close()`；`false` 时吞掉事件且不关闭 |
| `Escape` | 首次按下时，`dismissible() == true` 调用 `close()`；`false` 时吞掉事件且不关闭 |
| `Tab` / `Shift+Tab` | 由 `FocusScope` 限制在面板内部可聚焦控件之间循环，不会逸出到下层页面 |
| 打开与关闭焦点迁移 | 打开前记录原焦点节点，挂载后自动聚焦面板内首个可聚焦控件（若面板内无可聚焦子控件，则由 `FocusScope` 自身兜底以保证 `Escape` 与 `Tab` 可达）；淡出卸载后恢复至打开前控件。若 `Dialog` 离树（`on_exit_tree()`），会清除恢复目标并立即卸载浮层，重新挂载后仅恢复新一次打开前的焦点 |

---

## 无障碍语义

| 节点 | `role` | `label` 与说明 |
| --- | --- | --- |
| 内部面板（`DialogPanel`） | `semantics::Role::dialog`（`set_alert_semantics(true)` 时为 `semantics::Role::alert_dialog`） | `label` 取当前 `title()`；无论浮层托管还是树内回退，均由面板本身报告边界与语义 |
| 槽位内的子控件 | 保留各自原有角色 | 按钮、输入框、标签等保持自身语义与动作，不会被合并吞没 |
| 页面中的 `Dialog` 锚点节点 | 无独立对话框角色 | 浮层托管时不可见且零尺寸，不向辅助技术报告误导性的零边界 `dialog` |

> 若使用 `set_header(...)` 替代了 `set_title(...)`，请同时调用一次 `set_title(...)` 或先设置语义标题再覆盖内容（注意：`set_header` 会替换可见标题节点但不会清空此前设置的标题文本，因此先 `set_title("...")` 再 `set_header(...)` 可为辅助技术保留面板 `label`）。

---

## 主题、配方与实例级定制

默认配方由 `default_dialog_recipe()` 定义，解析顺序为：`DesignSystem::components.dialog.base` → `DesignSystem::components.dialog.rules` → 实例 `set_override(DialogRecipeRule)`。遮罩消费 `style.scrim`，面板消费 `style.panel`，标题消费 `style.title`。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `scrim` | `#000000` @ 50% alpha（固定字面量） | 全屏遮罩色；刻意不绑定 `foreground`，避免暗色模式下变成亮色遮罩 |
| `panel.fill` / `border` | `ColorToken::popover` / `ColorToken::border` | 面板底色与描边色 |
| `panel.border_width` / `radius` | `ScalarToken::border_thin`（1 px）/ `ScalarToken::radius_lg`（10 px） | 面板边框线宽与圆角 |
| `title.color` / `font_size` / `role` | `ColorToken::foreground` / `typography_role_subtitle`（18 px）/ `TypographyRole::subtitle` | 标题排版 |
| `description.color` / `font_size` / `role` | `ColorToken::muted_foreground` / `typography_role_label`（14 px）/ `TypographyRole::label` | 说明排版（供 `AlertDialog`、`Sheet` 等共享配方消费） |
| `metrics.panel_width` | `360.0F` 逻辑 px | 目标面板宽度；实际宽度同时受视口左右各 `16.0F` px 边距限制（非有限或 `<= 0` 回退为 `360.0F`） |
| `metrics.padding_x` / `padding_y` | `ScalarToken::spacing_lg`（16 px） | 面板内边距 |
| `metrics.gap` | `ScalarToken::spacing_md`（12 px） | `header` / `content` / `footer` 之间的纵向间距 |
| `metrics.min_height` | `120.0F` 逻辑 px | 面板最小高度 |
| `description_max_lines` / `description_overflow` | `4` / `DialogDescriptionOverflow::clip` | 描述行数与溢出策略默认字段 |

### 实例级配方覆盖示例

```cpp
auto dialog = ui.make<widget::Dialog>("导出配置").build();
dialog->set_override(theme::DialogRecipeRule {
    .panel_radius = theme::ThemeScalar::literal(6.0F),
    .metrics_panel_width = theme::ThemeScalar::literal(460.0F),
    .metrics_gap = theme::ThemeScalar::token(theme::ScalarToken::spacing_lg),
});
```

---

## 最佳实践与常见陷阱

- **把 `Dialog` 锚点挂载到当前页面场景树中**：浮层托管虽把面板提升至 `OverlayHost`，但 `Dialog` 仍依赖场景树参与 `on_process` 淡入淡出推进、主题传播与离树自动清理。未加入场景树的 `Dialog` 不会驱动淡出结束回调。
- **在槽位按钮回调中用 `std::weak_ptr<Dialog>` 捕获自身**：`Dialog` 经内部面板持有 `footer` 按钮及其回调；若按钮回调强捕获 `shared_ptr<Dialog>` 会形成循环引用导致无法析构。
- **传入槽位的节点必须处于游离态**：不要把已添加到页面树中的节点直接传给 `set_content(...)` / `set_footer(...)`，否则会抛出 `std::logic_error`。
- **注意 `is_open()` 在淡出期间即为 `false`**：如果需要判断对话框是否彻底卸载完成，请监听 `set_on_close(...)` 而非仅轮询 `is_open()`。

---

## 相关组件

- [`AlertDialog`](alert_dialog.md) —— 组合 `Dialog` 的断言式确认框，固定不可外部关闭并提供必填描述与取消/确认动作
- [`Sheet`](sheet.md) —— 复用 `DialogRecipe` 的视口四边停靠模态抽屉，适合详情检查器与长表单
- [`Popover`](popover.md) —— 锚定在触发控件旁的非模态浮层容器
- [`CommandPalette`](command_palette.md) —— 面向全局快捷键搜索的模态命令面板
- [`Alert`](alert.md) —— 嵌入页面流中的非阻断状态提示条

---

## 已知边界

- `Dialog` 主体本身不内置纵向滚动条；当 `content` 高度可能超出视口时，请在 `content` 槽位内显式包裹 `ScrollView`。
- 承载模式（浮层托管 `overlay` 或树内回退 `tree`）在首次 `open()` 时确定并固定。
- 暂不支持拖拽标题栏移动对话框位置或手动拉伸面板尺寸。
