# 组件参考

- 文档覆盖率与编写进度见 [覆盖率看板](coverage.md)；
- 新增组件文档请复制 [组件文档模板](_template.md)。

键盘交互模型（选择与导航类组件）见 [选择与导航的键盘模型](selection_and_navigation.md)。

这里记录 NandinaUI 面向应用开发者公开的组件。项目仍处于 alpha 阶段；“可用”表示已有实现、主题与测试覆盖，不等同于已经冻结全部 API。

动效规则：需要表达“放大/强调”时使用 `visual::scale`；不要动画 `font_size`。后者会在每帧
触发布局和文本整形，只应在排版本身确实变化时设置。

## 当前组件

### 内容与展示

| 组件 | 用途 | 状态 |
| --- | --- | --- |
| [`Label`](label.md) | 展示文本、响应式文本绑定与盒内两轴对齐 | 可用（新增对齐入口 experimental；文档提纲） |
| [`Image`](image.md) | 从资源系统加载和展示图片 | 可用（cover 锚点 experimental；文档提纲） |
| [`Avatar`](avatar.md) | 展示头像占位与名称语义 | 可用（文档提纲） |
| [`Badge`](badge.md) | 展示轻量状态或分类 | 可用（文档提纲） |
| [`Chip`](chip.md) | 展示可移除标签 | 可用（文档提纲） |
| [`Divider`](divider.md) | 分隔内容区域 | 可用（文档提纲） |
| [`ProgressBar`](progress_bar.md) | 展示确定性进度 | 可用（文档提纲） |
| [`Spinner`](spinner.md) | 未知时长的等待指示 | 可用 |
| [`Skeleton`](skeleton.md) | 内容加载前占据最终版式的占位块 | 可用 |
| [`EmptyState`](empty_state.md) | 列表或集合暂空时的占位与引导 | 可用 |
| [`Card`](card.md) | 带主题外观的单子内容容器 | 可用（content insets experimental；文档提纲） |
| [`Collapsible`](collapsible.md) | 保留内容状态的折叠区域 | 实验性（P4.2c 初稿，视觉验收待完成） |
| [`Accordion`](accordion.md) | 协调多个 Collapsible 区段的 single/multiple 展开状态 | 实验性（批 7 v1；Up/Down/Home/End 漫游） |
| [`AspectRatio`](aspect_ratio.md) | 在父约束与紧槽位内按固定宽高比测量并布局单个子控件 | 实验性（批 9 v1；`ui.aspect_ratio` / `ui.make<AspectRatio>`） |
| [`Resizable`](resizable.md) | 通过可拖拽、双击重置与键盘可调分隔条分配双栏容器空间 | 实验性（批 9 v1；`ui.resizable` / `ui.make<Resizable>`） |
| [`Table`](table.md) | 静态内容表格，共享列宽并按行自然增长 | 实验性（P4.2b 代码复核与 2026-11-13 视觉验收完成；无选择/排序/虚拟化） |
| [`DataTable`](data_table.md) | 行模型驱动的虚拟化数据表格，含选择、排序、delegate 与固定表头 | 实验性（公开头已迁至 `widget/`；默认文本选中视觉与 `selection_changed`/`sort_changed` 已接入） |
| [`ListView`](list_view.md) | 行模型驱动的一维虚拟化数据列表 | 实验性（批 5 交付；`ui.make<ListView>()` 可用；文档提纲） |
| [`TreeView`](tree_view.md) | 树模型驱动的虚拟化层级数据视图 | 实验性（批 6 交付；`ui.make<TreeView>()` 可用；文档提纲） |

### 输入与选择

| 组件 | 用途 | 状态 |
| --- | --- | --- |
| [`Button`](button.md) | 执行语义操作 | 可用 |
| [`Checkbox`](checkbox.md) | 独立布尔选择 | 可用（文档提纲） |
| [`Switch`](switch.md) | 即时启用或关闭设置 | 可用（文档提纲） |
| [`Toggle`](toggle.md) | 按钮外观的两态开关（工具栏开/关） | 可用 |
| [`ToggleGroup`](toggle_group.md) | 协调一组 Toggle 的单选/多选与键盘漫游 | 可用 |
| [`ButtonGroup`](button_group.md) | 把相关按钮按统一间距排成一行/一列 | 可用 |
| [`RadioButton` / `RadioGroup`](radio_button.md) | 单选项组 | 可用（文档提纲） |
| [`Slider`](slider.md) | 在数值范围内选择 | 可用 |
| [`TextField`](text_field.md) | 单行文本输入 | 可用（文档提纲） |
| [`TextArea`](text_area.md) | 多行纯文本输入 | 可用 |
| [`Select`](select.md) | 从字符串选项中单选 | 可用，已接入统一浮层（文档提纲） |
| [`Combobox`](combobox.md) | 可输入筛选的下拉选择（自由文本可选） | 可用，基于 Popover（文档提纲） |
| [`Tabs`](tabs.md) | 水平标签选择 | 可用，等待内容槽位（文档提纲） |
| [`Breadcrumb`](breadcrumb.md) | 用链接路径标出当前页在层级中的位置 | 可用 |
| [`Pagination`](pagination.md) | 上一页/下一页与带省略号的页码导航 | 可用 |

### 浮层与反馈

| 组件 | 用途 | 状态 |
| --- | --- | --- |
| [`Dialog`](dialog.md) | 模态内容、遮罩与焦点限制 | 可用，已接入统一浮层 |
| [`Sheet`](sheet.md) | 从视口四边停靠的模态抽屉面板（覆盖侧边/顶底 Drawer 场景） | 实验性（批 8 v1；已接入统一浮层与 `DialogRecipe`） |
| [`Popover`](popover.md) | 锚定在触发控件旁的非模态浮层容器（内容为任意控件） | 可用，已接入统一浮层 |
| [`DropdownMenu`](dropdown_menu.md) | 锚定菜单：动作 / 勾选 / 单选条目，键盘漫游与 typeahead | 可用，基于 Popover |
| [`ContextMenu`](context_menu.md) | 右键 / 菜单键在指针处打开的上下文菜单 | 可用，包装 DropdownMenu（文档提纲） |
| [`CommandPalette`](command_palette.md) | 键盘优先的命令面板：输入即筛选、回车执行 | 可用，基于统一浮层与 MenuItem 模型 |
| [`HoverCard`](hover_card.md) | 悬停展开的卡片，内容可交互 | 可用，自带浮层托管（同 Tooltip） |
| [`AlertDialog`](alert_dialog.md) | 必须做出选择的模态确认框 | 可用，组合 Dialog 并固定 `dismissible=false` |
| [`Tooltip`](tooltip.md) | 悬停后显示简短提示 | 可用，已接入统一浮层定位（文档提纲） |
| [`Alert`](alert.md) | 内联消息条，传达状态或反馈 | 可用 |

### 交互扩展

| 组件 | 用途 | 状态 |
| --- | --- | --- |
| [`PointerArea`](pointer_and_gesture_areas.md) | 为任意单个子控件观察原始指针输入 | 实验性 |
| [`GestureArea`](pointer_and_gesture_areas.md) | 为任意单个子控件识别点击、双击、长按和拖拽 | 实验性 |

参见 [PointerArea 与 GestureArea](pointer_and_gesture_areas.md)。

### 布局与滚动

当前提供 `Column`、`Row`、`Flex`、`FlexItem`、`Wrap`、`Stack`、`Padding`、`Center`、`Expanded`、`AspectRatio`、`Resizable`、`Grid`、`ScrollView` 与 `ListView`。除数据视图 `ListView` 外的上述布局容器支持构造期子项简写（如 `ui.row(a, b)`、`ui.column(a, b)`、`ui.wrap(a, b)`、`ui.grid(2, a, b)`、`ui.center(child)`、`ui.padding(insets, child)`、`ui.expanded(child)`、`ui.aspect_ratio(ratio, child)`、`ui.resizable(first, second)`、`ui.scroll_view(child)`），与分步 `.children(...)` / `.child(...)` 等价；单子项容器提供只读 `child()` 查询（`Resizable` 提供 `first_child()` / `second_child()`）。注意：`width(fill)` / `height(fill)` 表示占满父容器对应轴的 100% 约束上限；在 `Row` / `Column` 主轴上分配剩余空间应使用 `ui.expanded(child)`。新增 experimental 的 [`Surface`](surface.md) 是单子项布局/绘制原语，通过 `ui.surface()` / `ui.surface(child)` 创建。

## 近期落地组件

46 个公开组件均已有文档（`✅` 完整正文 17 个、`🟡` 符号与默认值已核对提纲 29 个、`—` 0 个），
正文补齐顺序与分工见 [覆盖率看板](coverage.md)；本节保留已并入主表的阶段性组件记录。

浮层组件族已全部落地：基座 `Popover`、统一 MenuItem model、`DropdownMenu`、`ContextMenu`、
`Combobox`、`CommandPalette`、`HoverCard` 与 `AlertDialog`
（见 [菜单族条目模型](../engineering/menu_model.md)）。

已落地的阶段 5 组件：[`AspectRatio`](aspect_ratio.md) 与 [`Resizable`](resizable.md)（批 9 v1，固定宽高比单子项容器与双栏可调分割容器）、
[`Sheet`](sheet.md)（批 8 v1，四边停靠模态抽屉，统一覆盖桌面 Sheet/Drawer 场景）、
[`Accordion`](accordion.md)（批 7 v1，组合 `Collapsible`、single/multiple、Up/Down/Home/End 漫游）、
新虚拟化 [`ListView`](list_view.md)（批 5，`IRowModel` + `IItemDelegate` + `SelectionModel<RowId>`）、
[`TreeView`](tree_view.md)（批 6 v1，`ITreeModel` + 视图持有展开 + 统一行高虚拟化）与 [`DataTable`](data_table.md)
（公开头已迁至 `widget/`）；旧模板 `VirtualListView` 已退役。阶段 5 规划组件已全部落地。

计划顺序与依赖关系见 [组件开发路线图](../engineering/component_roadmap.md)。

## 组件文档模板

新增组件文档时建议保持以下顺序：

1. 组件解决的问题，以及不适合使用它的场景；
2. 最小可运行示例；
3. 常用构建器写法；
4. 状态、事件和响应式绑定；
5. 键盘、焦点与无障碍行为；
6. 主题变体与实例级微调；
7. 完整公开 API 和仍处于实验阶段的能力。
