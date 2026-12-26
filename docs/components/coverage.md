# 组件文档覆盖率

> 本文件是**进度看板**，用于追踪全部公开组件及布局原语文档的完成度。
> 每篇标注为 `✅` 的文档均已按 [`_template.md`](_template.md) 统一标准完成编写，并逐项对照源码、主题配方与 `tools/header_surface.toml` 完成核对，零 `TODO` 占位符。

## 现状

- 公开组件：**46**（与 `nandina/widget/builtin_component_traits.hpp` 及 `showcase/component_catalog.hpp` 一一对应）
- 已完成文档：**46 / 46**（`✅` 完整参考 **46** 个，`🟡` 提纲 **0** 个，`—` 待建 **0** 个；其中 `PointerArea` 与 `GestureArea` 共用一篇，组件文档文件共 **45** 篇）
- 布局与表面原语参考：**2 / 2**（`✅` [`Surface`](surface.md) + `✅` [`布局容器与尺寸原语`](layout_containers.md)）
- 交叉主题文档：[`selection_and_navigation.md`](selection_and_navigation.md)（选择与导航类组件的共享键盘模型）

> 计数口径：`公开组件` 只统计 `nandina/widget/builtin_component_traits.hpp` 中有 `ComponentTraits` 特化的类型，它与 `showcase/component_catalog.hpp` 的编译期目录一一对应（带 `static_assert` 校验）。`RadioGroup` 是 `RadioButton` 的协调器，与 `RadioButton` 同篇记录、不单独计数；布局原语（`Column`、`Row`、`Flex`、`Wrap`、`Stack`、`Grid`、`Padding`、`Center`、`Expanded`、`ScrollView`、`AnchorCanvas` 与 `Surface`）单独记录在下方“布局与表面原语”表中。

## 文档分层与维护分工

| 目录 | 面向读者 | 性质 | 维护方式 |
| --- | --- | --- | --- |
| `docs/getting_started/` | 初次使用者 | 循序渐进的入门教程 | 维护者手写 |
| `docs/guide/` | 应用开发者 | 按场景深入的实践指南 | 维护者手写 |
| `docs/references/` | 应用开发者 | 核心概念与机制参考手册 | 维护者手写 |
| `docs/components/` | 应用开发者 | 组件与布局原语 API 与使用参考（本看板范围） | 对照源码统一标准编写，随使用反馈持续迭代 |
| `docs/engineering/` | 框架维护者 | 架构契约、开发路线图、验收记录与构建门禁 | 人机协作维护 |

## 公开组件覆盖情况（46 / 46 ✅）

| 组件 | 文档 | 分类 | 状态 |
| --- | --- | --- | --- |
| `Label` | [label.md](label.md) | 内容与展示 | ✅ |
| `Image` | [image.md](image.md) | 内容与展示 | ✅ |
| `Avatar` | [avatar.md](avatar.md) | 内容与展示 | ✅ |
| `Badge` | [badge.md](badge.md) | 内容与展示 | ✅ |
| `Chip` | [chip.md](chip.md) | 内容与展示 | ✅ |
| `Divider` | [divider.md](divider.md) | 内容与展示 | ✅ |
| `ProgressBar` | [progress_bar.md](progress_bar.md) | 内容与展示 / 反馈 | ✅ |
| `Spinner` | [spinner.md](spinner.md) | 内容与展示 / 反馈 | ✅ |
| `Skeleton` | [skeleton.md](skeleton.md) | 内容与展示 / 反馈 | ✅ |
| `EmptyState` | [empty_state.md](empty_state.md) | 内容与展示 / 反馈 | ✅ |
| `Card` | [card.md](card.md) | 内容与容器 | ✅ |
| `Collapsible` | [collapsible.md](collapsible.md) | 折叠与展开 | ✅ |
| `Accordion` | [accordion.md](accordion.md) | 折叠与展开 | ✅ |
| `AspectRatio` | [aspect_ratio.md](aspect_ratio.md) | 布局组件 | ✅ |
| `Resizable` | [resizable.md](resizable.md) | 布局组件 | ✅ |
| `Table` | [table.md](table.md) | 表格与数据视图 | ✅ |
| `DataTable` | [data_table.md](data_table.md) | 表格与数据视图 | ✅ |
| `ListView` | [list_view.md](list_view.md) | 表格与数据视图 | ✅ |
| `TreeView` | [tree_view.md](tree_view.md) | 表格与数据视图 | ✅ |
| `Button` | [button.md](button.md) | 输入与操作 | ✅ |
| `Checkbox` | [checkbox.md](checkbox.md) | 输入与选择 | ✅ |
| `Switch` | [switch.md](switch.md) | 输入与选择 | ✅ |
| `Toggle` | [toggle.md](toggle.md) | 输入与选择 | ✅ |
| `ToggleGroup` | [toggle_group.md](toggle_group.md) | 输入与选择 | ✅ |
| `ButtonGroup` | [button_group.md](button_group.md) | 输入与操作 | ✅ |
| `RadioButton` / `RadioGroup` | [radio_button.md](radio_button.md) | 输入与选择 | ✅ |
| `Slider` | [slider.md](slider.md) | 输入与选择 | ✅ |
| `TextField` | [text_field.md](text_field.md) | 文本输入 | ✅ |
| `TextArea` | [text_area.md](text_area.md) | 文本输入 | ✅ |
| `Select` | [select.md](select.md) | 输入与选择 | ✅ |
| `Combobox` | [combobox.md](combobox.md) | 输入与选择 | ✅ |
| `Tabs` | [tabs.md](tabs.md) | 导航与切换 | ✅ |
| `Breadcrumb` | [breadcrumb.md](breadcrumb.md) | 导航与切换 | ✅ |
| `Pagination` | [pagination.md](pagination.md) | 导航与切换 | ✅ |
| `Dialog` | [dialog.md](dialog.md) | 浮层与弹窗 | ✅ |
| `Sheet` | [sheet.md](sheet.md) | 浮层与弹窗 | ✅ |
| `Popover` | [popover.md](popover.md) | 浮层与菜单 | ✅ |
| `DropdownMenu` | [dropdown_menu.md](dropdown_menu.md) | 浮层与菜单 | ✅ |
| `ContextMenu` | [context_menu.md](context_menu.md) | 浮层与菜单 | ✅ |
| `CommandPalette` | [command_palette.md](command_palette.md) | 浮层与菜单 | ✅ |
| `HoverCard` | [hover_card.md](hover_card.md) | 浮层与菜单 | ✅ |
| `AlertDialog` | [alert_dialog.md](alert_dialog.md) | 浮层与弹窗 | ✅ |
| `Tooltip` | [tooltip.md](tooltip.md) | 浮层与反馈 | ✅ |
| `Alert` | [alert.md](alert.md) | 反馈 | ✅ |
| `PointerArea` | [pointer_and_gesture_areas.md](pointer_and_gesture_areas.md) | 交互扩展 | ✅ |
| `GestureArea` | [pointer_and_gesture_areas.md](pointer_and_gesture_areas.md) | 交互扩展 | ✅ |

## 布局与表面原语参考（2 / 2 ✅）

| 文档 | 覆盖范围 | 状态 |
| --- | --- | --- |
| [layout_containers.md](layout_containers.md) | `Column`、`Row`、`Flex`、`FlexItem`、`Expanded`、`Wrap`、`Stack`、`Grid`、`Padding`、`Center`、`ScrollView`、`AnchorCanvas` 及 `fill`/`content`/`percent` 尺寸约束 | ✅ |
| [surface.md](surface.md) | `Surface`（单子项布局与主题表面原语） | ✅ |

## 里程碑记录

- [x] 2026-10-11：核对 `README.md` 与 `coverage.md` 索引一致性
- [x] 2026-12-03：46 / 46 公开组件全部建立提纲文档
- [x] 2026-12-14：逐文件清理假完成状态，校正看板为 `9 ✅ + 37 🟡`
- [x] 2026-12-26：按新版统一标准（融合 QML / GTK / shadcn / Angular 文档结构）完成全部 **46 个公开组件 + `Surface` + 新建 `layout_containers.md`** 的源码核对编写与升级，全量零 `TODO`，链接与锚点校验通过
