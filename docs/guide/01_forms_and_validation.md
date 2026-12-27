# 构建响应式表单与实时校验

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与避坑提要；示例代码与正文由维护者补充后协作完善。

<!-- 导语：入门指南介绍了单个按钮与信号绑定；实际桌面应用中的注册、配置与编辑界面需要把多种输入控件、实时校验、脏状态与回车提交串成一个连贯闭环。 -->

## 你会学到

- 用 `reactive::Signal` 与 `reactive::Computed` 组织表单草稿与派生校验态，避免手写同步状态。
- 合理搭配 `TextField`、`TextArea`、`Select`、`Combobox`、`Checkbox`、`Switch` 与 `RadioButton` / `RadioGroup`。
- 区分 `invalid`、`read_only`、`disabled` 与 `scene::TextInputPurpose::password` 等输入状态与安全掩码语义。
- 实现「回车提交 + 首个非法字段自动聚焦（`request_focus()`）」的完整键盘操作闭环。

## 开始之前

- 建议先阅读：[用信号驱动界面更新](../getting_started/6_signal_system.md)、[使用布局系统组织界面](../getting_started/5_layout_system.md)
- 涉及组件：[`TextField`](../components/text_field.md)、[`TextArea`](../components/text_area.md)、[`Select`](../components/select.md)、[`Combobox`](../components/combobox.md)、[`Checkbox`](../components/checkbox.md)、[`Switch`](../components/switch.md)、[`RadioButton`](../components/radio_button.md)、[`Button`](../components/button.md)、[`Alert`](../components/alert.md)
- 相关原理：[响应式状态](../references/reactive_state.md)、[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)

## 第一步：设计表单草稿信号与派生校验规则

- 为每个可编辑字段建立 `ui.signal<T>(...)`（或封装为结构体持有 `Signal` 引用），避免把控件实例本身当作状态源。
- 用 `ui.computed(...)` 派生单字段错误文案与整体 `can_submit`，并用 `touched` / `submitted` 标记控制首次显示错误的时机。
- 批量重置或回填表单时使用 `reactive::batch(ui.graph(), ...)`，避免多次中途触发校验 `Effect`。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 定义表单字段 Signal（如 username / email / password / role / agree）
// 以及基于 ui.computed(...) 的字段校验与 can_submit 派生状态。
```

## 第二步：组合各类输入控件并完成双向绑定

- 单行文本与密码：用 `TextField` 配合 `set_on_change` / `set_invalid` / `set_read_only`，密码字段通过 `set_input_purpose(scene::TextInputPurpose::password)` 启用视觉与无障碍掩码。
- 多行说明与选项类控件：用 `TextArea` 承接长文本，按选项数量与是否需要筛选在 `RadioGroup` / `Select` / `Combobox` 之间选型，布尔开关在 `Checkbox`（需提交确认）与 `Switch`（即时生效）间区分。
- 用 `ui.effect(...)` 把派生校验态同步到控件的 `set_invalid(...)` 与下方错误提示 `Label`（或 `ui.when(...)` 条件提示）。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 组装表单字段行（Label + 输入控件 + 错误提示），
// 演示 TextField / Select / Checkbox 与 Signal 的双向同步。
```

## 第三步：处理回车提交、错误聚焦与提交期锁定

- 通过 `ui.ref<widget::TextField>()` 保存字段引用；在 `TextField::set_on_submit` 与主提交按钮点击中复用同一 `submit()` 处理函数。
- 校验失败时按表单视觉顺序找到首个非法字段，调用 `field->request_focus()`（或经 `NanSceneTree::set_focus(...)`）将键盘焦点移回该控件。
- 异步提交进行中时禁用提交按钮并锁定关键字段，失败时用 [`Alert`](../components/alert.md) 展示服务端错误；异步任务写法参见 [异步任务、后台线程与加载反馈](06_async_and_loading_states.md)。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示 submit() 复用、首个非法字段 request_focus() 与提交按钮状态联动。
```

## 完整示例

<!-- TODO: 补充一份可直接编译运行的精简表单页面示例，或链接至 NandinaExample 对应工程。 -->

## 什么时候不要这样做

- **把校验结果存成另一份手动维护的 `Signal<bool>`**：在多个 `on_change` 里手写同步极易漏分支，应改为 `reactive::Computed` 从源字段自动派生。
- **在提交时才从各个控件调用 `value()` 拼装表单**：控件树一旦因 `ui.when(...)` 切换分支卸载，控件内部状态会丢失；状态应归属于页面作用域的 `Signal` 或 `NanStore`。
- **用 `disabled(true)` 代替 `read_only(true)`**：禁用态会移出键盘焦点链且无法选中复制文本；仅禁止编辑但允许复制和读屏的字段应使用 `TextField::set_read_only(true)`。
- **刚打开空表单就满屏标红 `set_invalid(true)`**：缺少 `touched` / `submitted` 门控会造成强烈视觉噪声，应等待失焦、输入后或首次点击提交再呈现错误态。

## 常见问题

- **Q：如何在 `on_change` 回调里修改 `Signal`，同时防止 `Effect` 回写 `set_value` 触发死循环或光标跳到末尾？**
  A：<!-- TODO: 说明 `TextField::set_value` 在值未变时的幂等行为，以及避免在用户输入路径上无条件重写同一文本的要点。 -->
- **Q：`Select` 打开下拉后按方向键浏览选项时，会立刻触发表单的 `on_change` 吗？**
  A：<!-- TODO: 说明 1.0 `Select` 的预览高亮与确认提交（`Enter`/`Space`/点击）分离机制，`Escape` 会静默回退到打开前基线。 -->
- **Q：回调里捕获控件 `shared_ptr` 导致页面切换后内存无法释放怎么办？**
  A：<!-- TODO: 说明在控件回调中用 `scene::NodeRef<T>` 或 `std::weak_ptr` 引用控件，避免强引用环。 -->

## 延伸阅读

- 相关专题：[异步任务、后台线程与加载反馈](06_async_and_loading_states.md)、[组织浮层、弹窗与菜单交互](03_overlays_and_menus.md)
- 组件参考：[`TextField`](../components/text_field.md)、[`TextArea`](../components/text_area.md)、[`Select`](../components/select.md)、[`Combobox`](../components/combobox.md)、[`Checkbox`](../components/checkbox.md)、[`RadioButton`](../components/radio_button.md)
- 原理参考：[响应式状态](../references/reactive_state.md)、[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)
