# 组织浮层、弹窗与菜单交互

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与避坑提要；示例代码与正文由维护者补充后协作完善。

<!-- 导语：桌面应用高频使用弹窗、抽屉、右键菜单与命令面板。选错浮层类型会打断用户心流，而忽略焦点归还、嵌套层级与回调生命周期则容易引发遮挡或悬垂引用。 -->

## 你会学到

- 在 NandinaUI 9 个浮层组件之间做出清晰选型，区分模态阻断与轻量非模态交互。
- 借助窗口默认安装的 `scene::OverlayHost` 安全呈现弹窗与抽屉，并正确处理弹窗内再开下拉菜单的 `OverlayLevel::nested_popup` 叠层。
- 组合 `DropdownMenu`、`ContextMenu` 与 `CommandPalette` 构建桌面级右键与快捷键命令入口。
- 在 `set_on_close`、`set_on_confirm` 与菜单项激活回调中保持对象所有权与焦点恢复安全。

## 开始之前

- 建议先阅读：[添加一个按钮](../getting_started/3_button_interaction.md)、[更完整的窗口](../getting_started/4_more_complete_window.md)
- 涉及组件：[`Dialog`](../components/dialog.md)、[`AlertDialog`](../components/alert_dialog.md)、[`Sheet`](../components/sheet.md)、[`Popover`](../components/popover.md)、[`DropdownMenu`](../components/dropdown_menu.md)、[`ContextMenu`](../components/context_menu.md)、[`CommandPalette`](../components/command_palette.md)、[`HoverCard`](../components/hover_card.md)、[`Tooltip`](../components/tooltip.md)
- 相关原理：[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)、[窗口与应用生命周期](../references/application_and_window.md)

## 第一步：按交互语义选择正确的浮层组件

- **模态阻断家族**（焦点陷阱 + 遮罩阻断下层输入）：普通表单/复杂编辑用 `Dialog`，不可逆危险确认用 `AlertDialog`，贴边详情/筛选抽屉用 `Sheet`（支持 `SheetSide` 四个方向）。
- **锚定弹出家族**（轻dismiss、贴近触发源）：纯文字短提示用 `Tooltip`，只读富内容预览用 `HoverCard`，内含轻量交互控件的浮板用 `Popover`，命令列表用 `DropdownMenu`，区域右键或键盘唤起用 `ContextMenu`。
- **全局命令入口**：跨页面快速检索与执行指令用 `CommandPalette`（支持快捷键唤起与实时过滤）。

<!-- TODO: 补充 9 组件选型决策表与场景对比 -->

```cpp
// TODO: 展示从 PageContext / BuildContext 确认 overlay_host() 可用，
// 并按场景创建 Dialog / AlertDialog / Sheet / Popover 的最小骨架。
```

## 第二步：实现模态编辑弹窗与内嵌下拉联动

- `NanWindow` 默认将 `scene::OverlayHost` 作为场景树根节点，浮层组件经 `ui.overlay_host()` 自动挂载到浮层层，无需手动把弹窗塞进页面布局树。
- 在 `Dialog` 或 `Sheet` 内部放入 `Select`、`Combobox` 或 `DropdownMenu` 时，框架会通过 `OverlayHost::hosts_node(...)` / `overlay_containing(...)` 自动将内层弹出提升到 `OverlayLevel::nested_popup` 并绑定父浮层关系，外层关闭时内层随之关闭。
- 为 `AlertDialog` 绑定 `set_on_confirm` 与 `set_on_close`，确保确认后先落状态或触发关闭，且焦点能回到触发按钮。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示 Dialog / Sheet 内嵌 Select 或 DropdownMenu，
// 以及 AlertDialog 的确认删除流程。
```

## 第三步：接入右键 `ContextMenu` 与全局 `CommandPalette`

- 用 `ContextMenu` 包裹目标区域（或响应右键/菜单键调用 `open_at(...)` / `open_from_keyboard()`），按当前选中对象动态更新菜单项。
- 在应用常驻外壳（`set_shell`）挂载 `CommandPalette`，将其条目与 `Routes::nav_entries()` 或业务命令列表绑定，实现类似 `Ctrl+K` 的全局跳转与动作面板。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示 ContextMenu 的区域挂载与 CommandPalette 的命令注册、open() 唤起。
```

## 完整示例

<!-- TODO: 补充一个串联按钮触发 Dialog、侧滑 Sheet、右键 ContextMenu 与 CommandPalette 的精简示例。 -->

## 什么时候不要这样做

- **把表单、按钮或可点击链接塞进 `Tooltip` / `HoverCard`**：`Tooltip` 仅用于短文本说明，`HoverCard` 面向轻量预览，两者都不承担完整键盘焦点管理；需要交互控件请改用 `Popover`。
- **拿 `Dialog` 当删除二次确认框，或者把长表单塞进 `AlertDialog`**：危险确认应使用语义与按钮角色更明确的 `AlertDialog`，而长表单或带滚动详情请改用 `Dialog` 或 `Sheet`。
- **用 `Stack` 手动铺一层半透明遮罩冒充弹窗**：手写 `Stack` 遮罩无法获得 `OverlayHost` 的跨层级裁剪免疫、输入阻断、`Escape` 逐层关闭与焦点陷阱/归还；务必通过内置浮层组件（或 `OverlayHost::present`）。
- **在浮层回调中直接按裸指针/强引用自我销毁而不经 `weak_ptr` / `NodeRef`**：虽然 1.0 内置组件在 `on_close` / 激活路径已做宿主保活，但用户侧在回调里引用外部页面状态或触发 `Navigation::navigate` 时，仍需避免访问已卸载页面对象。

## 常见问题

- **Q：为什么脱离 `NanWindow` 单测或自建 `BuildContext` 时打开 `Dialog` 会抛 `overlay_host` 不可用？**
  A：<!-- TODO: 说明 `NanWindow` 自动注入 `OverlayHost` 的机制，以及自定义宿主时如何创建并传入 `scene::OverlayHost::create()`。 -->
- **Q：关闭外层 `Dialog` 或 `Popover` 时，里面还开着的 `DropdownMenu` 会残留吗？**
  A：<!-- TODO: 解释 `OverlayOptions::parent` 与 `OverlayCloseReason::parent` 的级联关闭顺序（先子后父）。 -->
- **Q：如何区分用户点击遮罩/`Escape` 关闭弹窗，还是点击“确认”关闭？**
  A：<!-- TODO: 说明在确认回调里记录结果状态，或在 `set_on_close` 中检查提交标志的推荐写法。 -->

## 延伸阅读

- 相关专题：[构建响应式表单与实时校验](01_forms_and_validation.md)、[组织多页面应用与状态分层](05_app_architecture_and_routing.md)
- 组件参考：[`Dialog`](../components/dialog.md)、[`AlertDialog`](../components/alert_dialog.md)、[`Sheet`](../components/sheet.md)、[`Popover`](../components/popover.md)、[`DropdownMenu`](../components/dropdown_menu.md)、[`ContextMenu`](../components/context_menu.md)、[`CommandPalette`](../components/command_palette.md)
- 原理参考：[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)
