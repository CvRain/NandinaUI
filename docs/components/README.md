# 组件参考

- 文档覆盖率与状态总览见 [覆盖率看板](coverage.md)；
- 布局容器与尺寸约束完整参考见 [布局容器与尺寸原语](layout_containers.md) 与 [`Surface`](surface.md)；
- 选择与导航类组件的共享键盘交互模型见 [选择与导航的键盘模型](selection_and_navigation.md)；
- 新增或重构组件文档请参照 [组件文档模板](_template.md)。

这里记录 NandinaUI 1.0 面向应用开发者公开的全部 **46 个内置组件** 以及**布局与表面原语**。全部组件头均已升格并冻结为 `public`（见 [SDK 表面](../engineering/sdk_surface.md)）；每篇文档均按统一标准编写，包含元数据速查、选型对照、场景示例、构建器与完整实例函数参考、键盘/指针/焦点契约、无障碍语义与主题配方说明。

> 动效规则：需要表达“放大/强调”时请使用 `visual::scale`，不要逐帧动画 `font_size`。修改字号会在每帧触发布局测量与文本整形，只应在排版确实变化时设置。

---

## 内容与展示

| 组件 | 用途 | 文档 |
| --- | --- | --- |
| [`Label`](label.md) | 展示文本、排版尺度/语义角色、响应式绑定与盒内两轴对齐 | 完整参考 |
| [`Image`](image.md) | 从资源系统同步/异步加载与展示图片，支持 `cover` 锚点裁剪与预取 | 完整参考 |
| [`Avatar`](avatar.md) | 展示圆形头像占位、多词首字提取与名称无障碍语义 | 完整参考 |
| [`Badge`](badge.md) | 展示轻量状态或分类标签（6 档语义色 × `filled`/`outlined`） | 完整参考 |
| [`Chip`](chip.md) | 展示静态或可移除筛选标签，支持键盘/指针移除交互 | 完整参考 |
| [`Divider`](divider.md) | 水平或垂直分隔内容区域（实线/虚线/双线） | 完整参考 |
| [`ProgressBar`](progress_bar.md) | 展示确定性百分比或不定长循环进度 | 完整参考 |
| [`Spinner`](spinner.md) | 未知时长的旋转等待指示，响应 `reduced_motion` | 完整参考 |
| [`Skeleton`](skeleton.md) | 内容加载前占据最终版式的静态骨架占位块 | 完整参考 |
| [`EmptyState`](empty_state.md) | 列表或集合暂空时的图文占位与行动引导 | 完整参考 |
| [`Card`](card.md) | 带主题表面、软阴影与可覆盖四侧边距的单子内容容器 | 完整参考 |
| [`Collapsible`](collapsible.md) | 保留内容状态的折叠/展开区域，支持焦点恢复与 `Signal` 绑定 | 完整参考 |
| [`Accordion`](accordion.md) | 协调多个 `Collapsible` 区段的单开/多开与方向键漫游 | 完整参考 |
| [`AspectRatio`](aspect_ratio.md) | 在父约束与紧槽位内按固定宽高比测量并内接布局单个子控件 | 完整参考 |
| [`Resizable`](resizable.md) | 通过可拖拽、双击重置与键盘可调分隔条分配双栏容器空间 | 完整参考 |
| [`Table`](table.md) | 静态全量内容表格，共享列轨道并按行自然增长 | 完整参考 |
| [`DataTable`](data_table.md) | 行模型驱动的虚拟化二维数据表格，含排序、单元格/行/列选择与自定义委托 | 完整参考 |
| [`ListView`](list_view.md) | 行模型驱动的一维虚拟化数据列表 | 完整参考 |
| [`TreeView`](tree_view.md) | 树模型驱动的虚拟化层级数据视图（视图持有展开态） | 完整参考 |

---

## 输入与选择

| 组件 | 用途 | 文档 |
| --- | --- | --- |
| [`Button`](button.md) | 触发语义操作（色调 × 视觉权重 × 尺寸档位与点击波纹） | 完整参考 |
| [`Checkbox`](checkbox.md) | 独立布尔选择与半选（`indeterminate`）三态 | 完整参考 |
| [`Switch`](switch.md) | 即时生效的二态开关，带滑块过渡与 `reduced_motion` 适配 | 完整参考 |
| [`Toggle`](toggle.md) | 按钮外观的两态开关（工具栏开/关状态） | 完整参考 |
| [`ToggleGroup`](toggle_group.md) | 协调一组 `Toggle` 的单选/多选与键盘漫游 | 完整参考 |
| [`ButtonGroup`](button_group.md) | 把相关按钮按统一间距排成一行或一列 | 完整参考 |
| [`RadioButton` / `RadioGroup`](radio_button.md) | 互斥单选项组，支持方向键漫游与前缀快速导航 | 完整参考 |
| [`Slider`](slider.md) | 在连续或离散数值范围内调节，支持格式化标签与可选滚轮 | 完整参考 |
| [`TextField`](text_field.md) | 单行文本输入，支持密码掩码、IME 预编辑、100 步撤销与自定义光标 | 完整参考 |
| [`TextArea`](text_area.md) | 多行纯文本输入，支持软换行、纵向滚动与密码用途掩码 | 完整参考 |
| [`Select`](select.md) | 从字符串选项中单选，接入统一浮层定位、预览确认与长列表滚动 | 完整参考 |
| [`Combobox`](combobox.md) | 可输入筛选的下拉组合框（支持严格匹配或自由文本输入） | 完整参考 |
| [`Tabs`](tabs.md) | 水平标签栏切换，支持单项禁用、平滑下划线与键盘漫游 | 完整参考 |
| [`Breadcrumb`](breadcrumb.md) | 用链接路径标出当前页在层级结构中的位置 | 完整参考 |
| [`Pagination`](pagination.md) | 上一页/下一页与带省略号的页码导航条 | 完整参考 |

---

## 浮层与反馈

| 组件 | 用途 | 文档 |
| --- | --- | --- |
| [`Dialog`](dialog.md) | 模态内容对话框、视口遮罩、输入阻断与焦点陷阱/恢复 | 完整参考 |
| [`Sheet`](sheet.md) | 从视口四边停靠的模态抽屉面板（覆盖侧边/顶底 Drawer 场景） | 完整参考 |
| [`Popover`](popover.md) | 锚定在触发控件旁的非模态浮层容器，可承载任意控件并支持淡入淡出 | 完整参考 |
| [`DropdownMenu`](dropdown_menu.md) | 锚定操作菜单：动作/勾选/单选/子菜单（含安全三角宽限）与键盘漫游 | 完整参考 |
| [`ContextMenu`](context_menu.md) | 右键或菜单键在指针/锚点处打开的上下文菜单 | 完整参考 |
| [`CommandPalette`](command_palette.md) | 键盘优先的全局命令面板：输入即筛选、回车执行 | 完整参考 |
| [`HoverCard`](hover_card.md) | 悬停延时展开的可交互预览卡片 | 完整参考 |
| [`AlertDialog`](alert_dialog.md) | 不可点击外部取消的模态危险/重要确认框 | 完整参考 |
| [`Tooltip`](tooltip.md) | 悬停或键盘聚焦后显示的简短浮动提示气泡 | 完整参考 |
| [`Alert`](alert.md) | 页内语义消息条，支持 4 档色调与可选关闭按钮 | 完整参考 |

---

## 交互扩展

| 组件 | 用途 | 文档 |
| --- | --- | --- |
| [`PointerArea`](pointer_and_gesture_areas.md) | 为任意单个子控件无侵入观察原始指针输入 | 完整参考 |
| [`GestureArea`](pointer_and_gesture_areas.md) | 为任意单个子控件识别点击、双击、长按与拖拽手势 | 完整参考 |

---

## 布局与滚动

布局容器与表面原语不是带 `ComponentTraits` 的独立业务组件，但它们是组装所有界面的基础骨架。完整用法、工厂简写与约束规则已整理至以下两篇专题参考：

- **[`布局容器与尺寸原语`](layout_containers.md)**：系统覆盖 `Column`、`Row`、`Flex`、`FlexItem`、`Expanded`、`Wrap`、`Stack`、`Grid`、`Padding`、`Center`、`ScrollView` 与 `AnchorCanvas`，以及 `fill` / `content` / `percent(...)` 尺寸原语、主轴 `fill` vs `ui.expanded(...)` 分界和 `.add()` vs `add_child()` 规则；
- **[`Surface`](surface.md)**：公开的单子项布局/绘制原语（继承 `Padding`），通过 `ui.surface()` / `ui.surface(child)` 创建，支持主题 `BoxStyle` 与 `visual::container.*` 动效属性。

> 另见数据与面板容器：[`Card`](card.md)、[`AspectRatio`](aspect_ratio.md)、[`Resizable`](resizable.md)、[`ListView`](list_view.md)、[`DataTable`](data_table.md) 与 [`TreeView`](tree_view.md)。

---

## 文档结构约定

全部组件文档遵循 [`_template.md`](_template.md) 统一结构：

1. **一句话定位 + 元数据速查卡**（头文件、命名空间、API 级别、继承链、构造入口、语义角色、主题配方）；
2. **何时使用与反向选型对照**；
3. **快速开始与常见业务场景示例**；
4. **外观变体、状态与内部结构/槽位**；
5. **完整 API 参考**（构造与 `ComponentTraits` 重载、`NodeBuilder` 链式方法、分组实例函数及辅助类型）；
6. **交互行为（键盘/指针/焦点）与无障碍语义**；
7. **主题配方字段、实例级覆盖、最佳实践与已知边界**。

---

## 预览配图与交互演示工具

每篇组件与布局参考文档顶部的亮/暗色预览图均由同仓可选工具 [`probe/doc_snapshots/`](../../probe/doc_snapshots/meson.build) 按真实源码离屏渲染（2× 像素密度）生成，并支持打开交互窗口逐个体验：

```bash
# 按需启用并编译（默认关闭，不影响常规构建）
meson setup --reconfigure buildDir -Ddoc_snapshots=true
meson compile -C buildDir nandina_doc_snapshots

# 交互模式逐个浏览并切换亮/暗外观
./buildDir/probe/doc_snapshots/nandina_doc_snapshots

# 一键重拍全部 47 个场景（94 张亮/暗色 PNG）到 docs/components/images/
python3 tools/capture_doc_snapshots.py --build-dir buildDir
```
