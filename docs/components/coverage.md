# 组件文档覆盖率

> 本文件是**进度看板**，不是组件文档。目的是让"哪些组件还没有使用文档"一眼可见。
> 写完一个组件文档后，把对应行的 `—` 改成 `🟡`（提纲）或 `✅`（完整正文）并补上链接。
> `🟡` 表示**提纲已建但正文未写**：框架、符号表与默认值已按代码核对，叙述性正文仍待人工补齐。
> 用它而不是 `✅`，是为了避免本看板出现过的那种"✅ 但正文还是 `<!-- TODO -->`"的假完成。

## 现状

- 公开组件：**46**（有 `ComponentTraits`、可供应用直接使用）
- 已建文档：**46 / 46**（`✅` 完整正文 **9** 个 + `🟡` 符号与默认值已核对提纲 **37** 个，`—` 待建 **0** 个；其中 `PointerArea` 与 `GestureArea` 共用一篇，实际组件文档文件 **45** 篇；`Surface` 作为布局原语另有提纲，不计入组件数）
- 下一步：按下方顺序为 37 篇 `🟡` 提纲手写叙述性正文（清理残留 `<!-- TODO -->` 占位符），并按模板核对清单逐篇升级为 `✅`。

> 计数口径：`公开组件` 只统计 `nandina/widget/builtin_component_traits.hpp` 中有 `ComponentTraits`
> 特化的类型，它与 `showcase/component_catalog.hpp` 的编译期目录一一对应（该目录带
> `static_assert`，两边数量或顺序不一致会直接编译失败）。`RadioGroup` 是 `RadioButton` 的容器，
> 没有独立 `ComponentTraits`，因此与 `RadioButton` 同行记录、不单独计数。布局原语
> （`Column`、`Row`、`Flex`、`Grid`、`ScrollView` 等）是声明式容器而非组件，同样不计入。

## 分工约定

本项目约 70% 代码由 AI 编写。为了让成果可靠、可验证、可实际使用，分工是：

| 产出 | 负责人 |
| --- | --- |
| 框架代码、内部测试 | AI |
| **示例程序、使用文档、说明文字** | **人工手写** |
| 基于本框架编写的应用 | 人工手写 |

因此：AI 可以提供**模板、提纲、占位符、符号名与默认值的核对**，但**不代写叙述性正文**。
模板见 [`_template.md`](_template.md)。

## 文档分层

| 目录 | 面向 | 性质 |
| --- | --- | --- |
| `docs/getting_started/` | 初次使用者 | 循序渐进的学习路径 |
| `docs/guide/` | 使用者 | 按主题深入的实践指南 |
| `docs/components/` | 使用者 | 组件使用手册（本看板覆盖的范围） |
| `docs/references/` | 使用者 | 面向人类读者的概念与机制参考手册 |
| `docs/engineering/` | 框架维护者 | **工程文档**：架构契约、路线图、验收记录、构建约束 |

> `docs/engineering/` 是给框架维护者与 AI 协作使用的工程文档；面向使用者的说明应放在 `docs/references/`、`docs/guide/` 或 `docs/components/`。

## 覆盖情况

| 组件 | 文档 | 优先级 |
| --- | --- | --- |
| `Button` | 🟡 [button.md](button.md)（模板与符号已建，仍含 `TODO` 占位，正文待补） | 高 |
| `TextField` | 🟡 [text_field.md](text_field.md)（接口/输入会话/语义/配方已核对，正文待写） | 高 |
| `TextArea` | 🟡 [text_area.md](text_area.md)（模板与符号已建，仍含 `TODO` 占位，正文待补） | 高 |
| `Select` | 🟡 [select.md](select.md)（接口/浮层/键盘/配方已核对，正文待写） | 高 |
| `Card` | 🟡 [card.md](card.md)（接口/内容边距已核对，正文待写） | 高 |
| `Collapsible` | 🟡 [collapsible.md](collapsible.md)（P4.2c API/状态/语义已核对，正文待写） | 中 |
| `Accordion` | 🟡 [accordion.md](accordion.md)（批 7 API/状态/焦点已核对，正文待写） | 中 |
| `AspectRatio` | 🟡 [aspect_ratio.md](aspect_ratio.md)（批 9 固定宽高比测量/内接布局接口已核对，正文待写） | 中 |
| `Resizable` | 🟡 [resizable.md](resizable.md)（批 9 双栏比例分割/拖拽/键盘/语义接口已核对，正文待写） | 中 |
| `Table` | 🟡 [table.md](table.md)（P4.2b API/轨道/语义已核对，正文待写） | 中 |
| `DataTable` | 🟡 [data_table.md](data_table.md)（3b③ + 作者体验批接口/事件/路径已核对，正文待写） | 中 |
| `ListView` | 🟡 [list_view.md](list_view.md)（批 5 行模型/虚拟化/选择/键盘已核对，正文待写） | 中 |
| `TreeView` | 🟡 [tree_view.md](tree_view.md)（批 6 树模型/展开态/虚拟化/键盘已核对，正文待写） | 中 |
| `Badge` | 🟡 [badge.md](badge.md)（接口/语义/配方已核对，正文待写） | 高 |
| `Switch` | 🟡 [switch.md](switch.md)（接口/Pressable 交互/语义/配方已核对，正文待写） | 高 |
| `Checkbox` | 🟡 [checkbox.md](checkbox.md)（接口/Pressable 交互/语义/配方已核对，正文待写） | 高 |
| `Label` | 🟡 [label.md](label.md)（能力表与对齐规则已核对，正文待写） | 高 |
| `Spinner` | ✅ [spinner.md](spinner.md) | 中 |
| `Skeleton` | ✅ [skeleton.md](skeleton.md) | 中 |
| `EmptyState` | ✅ [empty_state.md](empty_state.md) | 中 |
| `Alert` | 🟡 [alert.md](alert.md)（模板与符号已建，仍含 `TODO` 占位，正文待补） | 中 |
| `Slider` | ✅ [slider.md](slider.md) | 中 |
| `Dialog` | ✅ [dialog.md](dialog.md) | 中 |
| `Sheet` | 🟡 [sheet.md](sheet.md)（批 8 四边停靠/槽位/模态接口已核对，正文待写） | 中 |
| `Popover` | ✅ [popover.md](popover.md) | 高 |
| `DropdownMenu` | ✅ [dropdown_menu.md](dropdown_menu.md) | 高 |
| `ContextMenu` | 🟡 [context_menu.md](context_menu.md)（接口/右键与键盘触发/配方已核对，正文待写） | 高 |
| `CommandPalette` | 🟡 [command_palette.md](command_palette.md)（框架与符号表已核对，正文待写） | 高 |
| `HoverCard` | 🟡 [hover_card.md](hover_card.md)（框架与符号表已核对，正文待写） | 高 |
| `AlertDialog` | 🟡 [alert_dialog.md](alert_dialog.md)（框架与符号表已核对，正文待写） | 高 |
| `Combobox` | 🟡 [combobox.md](combobox.md)（接口/筛选/键盘/语义/配方已核对，正文待写） | 高 |
| `Tabs` | 🟡 [tabs.md](tabs.md)（接口/漫游键盘/语义/配方已核对，正文待写） | 中 |
| `Breadcrumb` | 🟡 [breadcrumb.md](breadcrumb.md)（模板与符号已建，仍含 `TODO` 占位，正文待补） | 中 |
| `Pagination` | 🟡 [pagination.md](pagination.md)（模板与符号已建，仍含 `TODO` 占位，正文待补） | 中 |
| `Tooltip` | 🟡 [tooltip.md](tooltip.md)（接口/悬停延时/浮层定位/配方已核对，正文待写） | 中 |
| `ProgressBar` | 🟡 [progress_bar.md](progress_bar.md)（接口/夹取/语义/配方已核对，正文待写） | 中 |
| `Divider` | 🟡 [divider.md](divider.md)（接口/线型/语义/配方已核对，正文待写） | 中 |
| `Chip` | 🟡 [chip.md](chip.md)（接口/移除交互/语义/配方已核对，正文待写） | 中 |
| `Avatar` | 🟡 [avatar.md](avatar.md)（接口/首字符提取/语义/配方已核对，正文待写） | 中 |
| `Image` | 🟡 [image.md](image.md)（接口/cover 锚点已核对，正文待写） | 中 |
| `RadioButton` | 🟡 [radio_button.md](radio_button.md)（`RadioButton`/`RadioGroup` 接口/漫游/配方已核对，正文待写） | 中 |
| `Toggle` | 🟡 [toggle.md](toggle.md)（模板与符号已建，仍含 `TODO` 占位，正文待补） | 高 |
| `ToggleGroup` | 🟡 [toggle_group.md](toggle_group.md)（模板与符号已建，仍含 `TODO` 占位，正文待补） | 高 |
| `ButtonGroup` | 🟡 [button_group.md](button_group.md)（模板与符号已建，仍含 `TODO` 占位，正文待补） | 高 |
| `PointerArea` | ✅ [pointer_and_gesture_areas.md](pointer_and_gesture_areas.md) | 中 |
| `GestureArea` | ✅ [pointer_and_gesture_areas.md](pointer_and_gesture_areas.md) | 中 |

> 交叉主题文档（不属于单个组件）：[selection_and_navigation.md](selection_and_navigation.md)
> —— 选择与导航类组件的键盘模型。

## 建议顺序

1. **高优先级正文 + `Tabs`**（最高频，尚需补齐手写正文）：`Button`、`TextField`、`TextArea`、`Select`、
   `Card`、`Badge`、`Switch`、`Checkbox`、`ContextMenu`、`Combobox`、`Label`、`Toggle`、`ToggleGroup`、
   `ButtonGroup`，以及表格中标为中优先级、但使用频率同样很高的 `Tabs`；
2. 中优先级按实际被示例程序用到的顺序补；
3. 每补一个组件文档，确认文档内不再残留 `<!-- TODO -->` 占位后，同步更新本文件的 ✅ 与 `README.md` 索引表。

## 待办

- [x] 确认 `docs/components/README.md` 的索引表与本看板一致（2026-10-11 逐行核对：20 个已文档化
      的组件在索引表中均有链接；`Dialog` 补上表内链接，`PointerArea` / `GestureArea` 共用一篇并在
      表下引用；`AlertDialog` 已从索引的"计划补充"移入已落地清单）
- [x] 16 篇高/中优先级组件提纲建库并同步两处索引（2026-12-03 复核：46 / 46 均有文档，
      `README` 主表全部为链接）
- [x] 2026-12-14 逐文件复核 `<!-- TODO -->` 占位符：将 `Button`、`TextArea`、`Alert`、`Breadcrumb`、
      `Pagination`、`Toggle`、`ToggleGroup`、`ButtonGroup` 8 篇残留模板占位的文档从 `✅` 校正回 `🟡`，
      当前真实进度为 **9 ✅ + 37 🟡**
- [ ] 决定是否新增面向"深入使用"的独立文档区（用于放不属于开发手册的内容）
