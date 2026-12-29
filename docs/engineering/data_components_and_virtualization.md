# 数据组件：选择模型与虚拟化依据（P4.2 阶段 5 第一批）

> 状态：**2026-11-03 初稿已实施；2026-11-04 维护者复核完成（7 项修复 + 测试缺口补齐），并统一提交推送于 `6890544`。**
> **2026-11-14：§9 升级为 v3 定稿；2026-11-15 v3.1 勘误定稿（维护者评审）：数据视图采用非模板
> 组件 + `IRowModel` 行模型 + `DataTableColumn` 列定义 + `IItemDelegate` + 显式选择模型；
> v3.1 只修正接口矛盾（命名冲突/事件可见性/ItemBinding/typed 签名/哈希/动态列/`apply` 语义），
> 不改变总体架构。**§9 的批 1A（TrackSolver + 静态 Table 接入）已完成并提交；批 1B
> （UniformRowWindow 提取）已完成并提交（2026-11-16，`refactor(data): extract uniform row window`）；
> 批 2A（数据视图协议）已完成并提交（2026-11-16，`feat(data): add data-view protocol layer`）；
> 批 2B（全量 DataTable/delegate/ItemHost/排序）已完成并提交（2026-11-16，
> `feat(data): implement full DataTable (2B)`）；批 3a（DataTable 自持 viewport + 窗口物化）
> 已完成并提交（2026-11-17，`feat(data): add virtualized DataTable viewport (3a)`）；批 3b①
> （指针/键盘选择、`GridNavigation` 映射、表头可聚焦语义）已完成并提交（2026-11-17，
> `feat(data): add DataTable grid input and header semantics (3b①)`）；批 3b②（作者
> HeaderDelegate + 主题重解析）已完成并提交（2026-11-17，
> `feat(data): add author header delegate and theme refresh (3b②)`）。
> 批 3b③（DataTable 公共导出、公共哈希与下游消费）已完成并提交（2026-11-18，
> `feat(data): export experimental DataTable surface (3b③)`）。
> 批 4（`BuildContext::for_each()` 改 `ForEach` 直接实现）已完成并提交（2026-11-19，`68b54df`）。
> 批 5（新虚拟化 `ListView` + notebook 迁移 + 旧 `ListView` 退役）已完成并提交（2026-11-19，`f280b4f`）。
> 批 6（`VirtualListView` 退役 + TreeView v1）已完成（2026-11-19，实现 + 验证）。
> ** §8 静态 Table 与 §3/§4 基础契约不变。**
> 本文件是阶段 5 数据组件的契约入口：已完成批次见 §1–§8，后续数据视图见 §9（v3.1）。
> 静态 `Table`、`DataTable`、`Accordion` 等阶段 5 组件清单仍按
> [组件开发路线图](component_roadmap.md#阶段-5信息组织与数据展示) 分批推进，不在本批。

## 1. 问题与目标

阶段 4 菜单族把「选项模型 + 键盘漫游 + typeahead」收敛成了 `MenuItem` /
`MenuSelection` / `RovingFocus`，但数据展示与菜单的形态不同：

- 菜单条目是**对象**（含 kind/disabled/checked），数据行是**记录**，稳定身份是行键；
- 数据列表可能成千上万行，不能把全部行控件挂进场景树；
- 行需要点击 / shift 范围 / ctrl 多选与键盘漫游，但选中状态不应散落在各组件里。

本批交付两块依据与一个合成组件：

1. **`widget::SelectionModel`**：以稳定 Key 为身份的选中状态（单选/多选、范围、
   锚点、数据替换保留），纯逻辑、不依赖窗口，可脱离场景树单测；
2. **`widget::VirtualListView`**：统一行高的虚拟化数据列表，只物化视口内可见行，
   滚动窗口移动时按 key 复用行控件，直接消费 `SelectionModel` 与 `RovingFocus`；
3. 一套针对虚拟化窗口、滚动、点击/键盘选择、绑定与数据替换的回归测试。

## 2. 与既有设施的分工

> **历史说明（批 6，2026-11-19）**：`VirtualListView` 已退役；下表保留 P4.2a 的分工记录，
> 现行 1D 虚拟化列表见 §9.11 的 `ListView`（`IRowModel` + `IItemDelegate` + `ItemHost`）。

| 设施 | 本批的关系 |
| --- | --- |
| `ForEach` | 键控对账内核。`VirtualListView` 内部持有一个 `ForEach` 窗口区域，只把**可见窗口**交给 `region->set_items()`；全量数据保留在列表自己的 `source_items_` 中 |
| `ListView` | **批 5 起为非模板虚拟化数据视图**（`IRowModel` + `IItemDelegate` + `SelectionModel<RowId>`）；旧的“ForEach 全量 typed 包装”模板已退役。`VirtualListView` 复用 `declarative.hpp` 的 `ListDataModelSource` 绑定概念 |
| `ScrollView` | `VirtualListView` 自己是滚动视口（垂直单列），不套 ScrollView：父布局给的盒子就是视口，偏移驱动窗口重算 |
| `RovingFocus` | 键盘漫游：方向键/Home/End/PageUp/PageDown/typeahead 全部复用；`VirtualListView` 只落地 Intent |
| `MenuSelection` | 菜单专用（checkbox/radio kind、disabled 规则、`MenuItem::checked` 唯一事实来源）。`SelectionModel` 面向数据行：身份是键、承担范围选择与 retain |
| `SelectionModel` | 本批新增，纯逻辑；任何阶段 5 数据组件（Table 行选择等）都可直接消费 |

## 3. SelectionModel 规则

`template<std::equality_comparable Key> class SelectionModel`（[selection_model.hpp](../../nandina/widget/selection_model.hpp)）。

- **身份即键**：`selected()` 返回首次选中顺序的 `std::vector<Key>`；范围选择按
  `ordered` 参数中的行序展开。
- **模式**：`single` 任何 select/范围都只保留一个成员；`multiple` 成员独立累加，
  范围选择**替换**为跨度内全部成员（普通点击 = 独占选中的语义由此获得）。
- **幂等与事件**：状态无变化的操作返回 false 且不触发 `changed()`；`changed()` 无载荷，
  订阅方重新读取 `selected()` / `contains()`。幂等重复的范围选择是个例外：选中集合不变、
  不触发事件，但锚点仍更新为本次落点（to）。
- **范围与锚点**：`select_range(ordered, from, to)` 含两端。任一端点不存在时保留原状态。
  `ListView` 按模型行序选择，`TreeView` 按展开后的可见行序选择。反向选择仍按行序返回，
  锚点跟随本次落点 `to`。模型应提供唯一的键。若输入有重复键，取各端点首次出现的位置，
  在跨度内保留每个键的首次出现，按去重后的序列判断是否发送 `changed()`。
- **引用与寿命**：调用者可把 `selected()` 返回的序列或其中的成员直接传给
  `select_range`，也可将成员传给 `toggle`。模型在修改存储前确定落点和被移除的身份。
  修改后如需继续访问成员，请重新查询。取消选中锚点会清空它，移除其他成员时锚点不变。
- **数据替换**：`retain(universe)` 裁剪已消失的键并清空失效锚点，触发一次事件。
- **模式切换**：multiple → single 只保留第一个成员，触发一次事件；锚点若指向被裁剪的
  成员则重指保留的首成员（保持「锚点 = 已选中成员」不变量）。
- **键类型**：`Key` 需满足 `std::equality_comparable` 且**可哈希**（`std::hash<Key>` 可用）：
  范围去重与内部索引使用 `unordered_set`/`unordered_map`。

## 4. VirtualListView 规则

> **已退役（批 6，2026-11-19）**：本节保留 P4.2a 的历史契约；现行 1D 虚拟化列表见
> §9.11 的 `ListView`。

`template<typename Item, std::equality_comparable Key, typename NodeT = scene::NanControl>
class VirtualListView`（原 `nandina/widget/virtual_list_view.hpp`，批 6 已删除）。

### 4.1 虚拟化

- **统一行高**：`set_row_height()`（有限且 > 0）。行控件按 `(row_width × row_height)`
  tight 摆放，行内自然高度不改变行高。**变高行不在本批**：窗口计算与滚动全按等高。
- **窗口物化**：`set_source(items)`（或 `set_model(Source&)` 绑定 tracked 源）只把
  可见窗口 `[first, last]` 交给窗口区域 `set_items`；滚出视口的行销毁、滚回的按 key
  重建（键控对账复用仍在窗口内重叠的行控件）。
- **视口语义**：本列表**是**滚动视口。**视口大小由外部布局决定，列表自身不限制高度**：
  `on_measure` 向父级报告内容高度（行数 × 行高），最终视口 = 父级给列表的盒子
  （显式 `set_height`、`Expanded`、或父级 tight 约束，如 `Expanded` 组合测试所示）。
  Column/Flex 等默认按子级自然高度布局，**不会**替列表决定视口：放在未限高 Column
  里的列表会量到内容高并全量物化。父级给无界高度时整个列表可见，此时物化全部行是
  正确语义（而非错误）。
- **窗口一致性**：窗口变化若发生在遍历期（process/animation/layout/post_layout/paint
  等 `defers_tree_mutation` 相位），物化推迟到 `post_layout`，由第二次布局落位；
  相位空闲（idle）时立即对账。注意单位测试直接派发输入时树处于 idle，走立即路径；
  真实窗口在 input 相位派发输入（见 [nan_window.cpp](../../nandina/app/nan_window.cpp)
  的帧顺序），会走延迟路径。滚动偏移立即更新已有行的位置，新窗口行在下一布局出现。
- **同窗口数据替换**：窗口区间不变但数据代次变化时仍必须推送 `set_items`
  （`source_generation_`/`synced_generation_` 对账）：同数量同 key 换内容走
  `update_` 刷新，同数量换 key 销毁旧行重建新行。
- **遍历期收缩窗口**：窗口在布局/post_layout 相位收缩（如 Expanded 组合下二次布局
  改变视口）会触发 `set_items` 移除行；`ForEach::set_items` 的清理循环用
  `remove_and_delete`（而非 `remove_child`）以避开遍历期抛 `logic_error`。
- **首布局前滚动**：`scroll_to_index`/`select`/`select_range` 在 `height() <= 0`
  （尚未布局）时挂起目标索引（`pending_scroll_index_`），`on_layout` 拿到高度后落位，
  避免按零高度视口把偏移跳到行底、布局后目标行反而滚出视口。

### 4.2 选择与键盘

- **点击**：左键按下选中。ctrl（多选模式）= 切换；shift = 以锚点为起点的范围；
  普通点击 = 独占选中（两种模式都清掉其它行）。点击同时把焦点交给列表。
- **键盘**：列表容器可聚焦；方向键/Home/End/PageUp/PageDown 走 `RovingFocus`
  （single 模式选中跟随活动行，multiple 模式只移动活动行）；方向键按住自动重复，
  `Space`/`Enter` 只在**初次按下**触发（切换选中 / 激活），repeat 不重复提交
  （与 DropdownMenu / Pagination 约定一致）；typeahead 经 `set_label_function()` 接入，
  缓冲在**数据替换**（`set_source`）与**失焦**（FocusLeaveEvent）时清空，避免残留
  过期前缀命中旧标签。标签回调返回 `std::string`（按值拷贝），列表快照进自身缓存
  供 typeahead 匹配——回调写 `return item.label;` 是安全形态，不会产生指向临时
  字符串的悬垂 view（ASan stack-use-after-return，见 §6 红测 10）。
- **程序化**：`select(key)` / `select_range(from, to)` **无条件**滚动到目标行
  （与点击/键盘落点一致；重复同跨度、无选中变化也滚动）。首布局前滚动挂起、
  布局后落位（见 §4.1）。`selection_changed()` / `activated()` 事件与 `set_on_*`
  便捷入口并存。

### 4.3 生命周期

- `set_model` 绑定在退出树或控件销毁时解绑；**退出树后绑定不自动恢复**（与
  `ForEach::bind` 一致）：重新入树需再次 `set_model`。行 effect scope 由窗口区域按行管理。
- 数据替换时选中经 `retain` 裁剪，活动索引由 `RovingFocus::sync` 夹回合法位置。
- **共享所有权**：列表必须以 `shared_ptr` 持有（`create()` 构造）——布局期延迟物化
  用 `shared_from_this()` 挂 post_layout 动作，栈上实例首布局触发 `bad_weak_ptr`
  （与 ScrollView 相同的约定）。
- **键类型**：`Key` 必须可哈希（`std::hash<Key>` 可用）：VirtualListView 内部
  `unordered_map` 按键对账，SelectionModel 的 `unordered_set` 用于范围去重（见 §3）。

## 5. 已知边界（本批不做）

- 变高行、水平滚动、行内交互控件（行默认只展示，点击/键盘选择由列表统一处理）；
- 滚动窗口的节点池回收（当前销毁重建，键控对账只复用窗口内重叠行）；
- 无障碍语义、行级焦点（焦点留在列表容器上）、`ScrollView` 组合形态；
- `Flex::add` 对自身做 loose relayout，因此虚拟列表**不能直接继承 ForEach/Flex**
  （会把自尺寸列表撑到内容高并全量物化）；窗口区域作为子控件吸收这份 relayout。
- 阶段 5 组件（静态 Table、DataTable、Accordion 等）与 DataTable 的排序/选择/虚拟化
  成熟条件，仍按 [组件开发路线图](component_roadmap.md#阶段-5信息组织与数据展示) 分批。

## 6. 验证（2026-11-04，Linux）

- `selection-model`：16 用例 / 82 断言；`virtual-list`：28 用例 / 146 断言。
  覆盖窗口物化、滚动窗口移动与行复用、wheel（双向与上下边界夹取）、点击
  （独占/shift/ctrl、底边命中、release 与右键不选择）、键盘（single 跟随 /
  multiple 切换、PageUp/PageDown 边跳、Enter/Space 只在初次按下、方向键重复）、
  typeahead（跨标签前缀/回落、数据替换与失焦清缓冲）、程序化滚动选择（含重复
  跨度仍滚动、首布局前挂起）、数据替换（同窗口刷新/换键、裁剪选中与活动项）、
  重复键拒绝、绑定源、脱离树构建、Expanded 组合视口、空数据惰性、退出树重入
  绑定不恢复。
- P4.2a 已于 `6890544` 提交；归档验证为主套件 115/115，ASan 0 失败 + 1 预期跳过、no-RTTI 94/94、no-SQLite 89 + 1 跳过、纯工具与发布门禁各 8/8。
- 红测证据（修复前失败、修复后通过；均为新测试先行红测）：
  1. 初版继承 ForEach：`Flex::add` 的 loose relayout 把列表撑到内容高并全量物化，
     布局期 `remove_child` 抛 traversal 异常。改为包含窗口区域设计后
     "materializes only the visible window" 通过。
  2. 重写后丢失空窗口守卫：`window_last_` 哨兵使行摆放循环越界（vector out-of-range）。
     补守卫后通过。
  3. Space 原为激活；改为切换选中后 "keyboard: selection follows in single, toggles
     in multiple" 的 `is_selected(97)` 断言先红后绿。
  4. 同窗口数据替换：窗口区间相同而 `sync_or_schedule` 早退，`update_` 不生效、换键
     不重建。加 `source_generation_` 代次对账后 "same-window source replacement
     refreshes reused rows / swaps row keys" 由红转绿。
  5. 首布局前 `select(500)`：零高度视口把偏移跳到行底、布局后目标行滚出视口。加
     `pending_scroll_index_` 挂起后 "pre-layout programmatic select" 由红转绿。
  6. 底边点击：`hit_row` 按未物化下一行命中。夹回 `window_last_` 后 "click on the
     bottom edge" 由红转绿。
  7. 重复跨度 `select_range` 不再滚动（与 `select` 不一致）：改为无条件滚动后
     "select_range scrolls even when the span is already selected" 由红转绿。
  8. typeahead 缓冲残留：`set_source` / 失焦未清空，旧前缀命中旧标签。加
     `focus_.reset_typeahead()` 后 "set_source / focus leave resets the typeahead
     buffer" 由红转绿。
  9. 遍历期收缩窗口：Expanded 组合下二次布局把窗口 1000→10，`ForEach::set_items`
     清理循环的 `remove_child` 抛 `logic_error`，析构期 entry scope 空指针 SIGSEGV。
     `ForEach` 改用 `remove_and_delete` 后 "inside Expanded virtualizes" 由红（SIGSEGV）
     转绿。
  10. typeahead 标签悬垂：`set_label_function` 收 `std::function<std::string_view>`，
     自然写法 `return item.label;` 把临时字符串转成 view——ASan 在既有 typeahead
     测试抓到 stack-use-after-return（roving_focus starts_with_ci）。回调改为按值
     返回 `std::string` 并快照进列表缓存后，buildDir-asan 下 28 用例全绿。
- 本批已于 `6890544` 统一提交推送；阶段 5 后续组件可接续推进。Windows/真实 IME 等平台验收不属本批。

## 7. 后续

- P4.2a 已提交（`6890544`）。静态 `Table` 不承担行选择；交互数据视图见 §9（v3.1 定稿）：
  非模板 `DataTable` + `IRowModel`/`DataTableColumn`/`IItemDelegate`/`TableSelectionModel`；
  新虚拟化 `ListView` 已于批 5 交付，旧 `ListView` 退役、`ForEach` 保留（见 §9.11）。
- `VirtualListView` 已于批 6 退役（`virtual_list_view.hpp` 与 `virtual-list` 测试移除）；
  其作者 DSL/视觉验收不再推进，现行列表见 §9.11 `ListView`。


## 8. P4.2b 静态 Table：布局契约

> 2026-11-04 实现；2026-11-05 维护者与最终复核完成，代码批次收口。**2026-11-13 Showcase
> 视觉验收完成**：新增 `showcase/pages/table_page.cpp` 覆盖宽/窄列轨道、空表与自然行高四组
> 场景；双平台 CPU+SDF 共 8 条 golden 由维护者批准，页面测试 `[table][showcase]` 断言四表
> 语义计数（table/column_header/cell）与 1200×800、640×800 下的布局收敛与有界滚动根。

本子批交付非交互静态表格。行选择属于后续 DataTable 的
职责：静态 Table 只协调有限数量的控件、共享列轨道和行高，不另存选中状态。数据源绑定、
SelectionModel、RovingFocus、虚拟化与排序留给后续交互数据表；本批不关闭整个 P4.2。

### 8.1 API 与归属

- `widget::Table` 是 NanControl，`ui.make<Table>(columns)` / `Table::create(columns)`
  创建（默认两列）。`TableColumn` 含可选逻辑宽度 `width` 与正数权重 `flex`。
- `set_columns`、`set_header(Cells)`、`clear_header()`、`add_row(Cells)`、
  `set_rows(vector<Cells>)`、`clear_rows()`；Cells 是普通 NanControl shared_ptr 的向量。
  每行必须与列数相同；单元格必须非空、未挂载、在本次操作中唯一且无父级循环。
  有内容时不能改变列数，须先清空表头和正文。非法操作不替换原内容。
- `set_column_gap` / `set_row_gap` 默认零；列宽与 gap 有限非负、flex 有限正数。
  gap 与轨道数的乘积/总和须在 float 内有限（`set_row_gap(FLT_MAX)` 后再加行、或
  带大行距的表加表头/行会抛 `invalid_argument`，失败不改变现有内容）。
  只标布局脏，不在 setter / on_ready 中按 loose 约束抢先布局。
- Table 为布局/语义协调器，不新增配方、颜色或绘制路径；字体与颜色由内容节点的
  StyleContext / Label token 处理，背景、边框和内边距用现有 Surface / Padding 组合。
  ComponentTraits 仅导出普通构造，不要求 Graph 或平台服务。

### 8.2 测量与排列

- 有限宽度：固定列保留逻辑宽度，减掉固定列和列间距后的剩余空间按 flex 权重分给
  非固定列（不足时为零）。固定列超出表格盒子时保持列宽，表格矩形裁剪负责限制外溢。
- 无界宽度：非固定列取表头与所有正文在该列的自然宽度最大值；固定列仍按指定宽度测量。
  有限与无界两种路径均全量测量，不宣称虚拟化。
- 确定共享列宽后，以相同的紧宽度、无界高度测量各单元格；每行自然高度取该行最大值。
  行高不因父级紧高度平均分摊；长文字自然长高。所有单元格安排为整列宽/整行高，
  内容可用自身盒内对齐。排列使用实际指派宽度重新计算列轨道，保证 resize 后表头与正文对齐。
- 单元格与表格默认矩形 clip；表格不滚动。需要滚动时使用既有 ScrollView。
  重复相同视口布局应收敛，子内容变更沿现有场景布局失效链重新测量。
- 自然列宽总和、内容行高与行间距总和必须可表示为有限 float；用 double 累计，
  测量与排列在发布 geometry 前统一检查，超限抛 `invalid_argument`，不将 inf 传播给父布局。
  此检查发生在测量/排列阶段；内容与间距 setter 的即时参数校验仍按 §8.1 执行。

### 8.3 语义与边界

- 添加平台无关 `Role::table / row / column_header / cell`，形成为
  Table → row → column_header 或 cell → 内容节点的语义树；内容按钮等保留自身 action。
  Table / row / cell 本身不可聚焦、不抢键盘、不添加选择/激活动作。
- 行和单元格包装属于 widget 内部实现；semantics 只新增角色值与 role_name，
  scene/render/theme 不认识 Table。行槽位变更使用已有延迟树变更通道。
- 不含排序、选择、数据模型、虚拟化、合并单元格、粘性表头、列拖拽、按内容自适应后再
  限宽的轨道算法。Showcase 页面与使用手册正文由维护者手写，初稿只提供 API 核对表。

### 8.4 验证记录（2026-11-05，Linux）

- `table`：18 用例 / 136 断言。覆盖固定/加权列、有限宽度换行与自然行高、无界自然宽度、
  overflow 裁剪、轨道/单元格验证、失败事务性、锚点拒绝、表头替换、遍历期延迟替换、
  Table/row/header/cell 语义树与单元格 action、收敛、滚动组合、行距溢出校验、
  Builder 槽位入口与 callback 作用域。
- 红测一：自然宽度测试确认测量得到 20/80 列宽后，`on_layout` 按有限宽度重算成 50/50，
  自然宽内容被撑宽且行高变化；保留 `intrinsic_width_` 的 measure/arrange 模式后通过。
- 红测二（本次复核补充）：`set_row_gap(FLT_MAX)` 之前不校验间距总和，三行把测量高度
  推成 inf；新用例在 `require_row_gap_total` 缺失时 6 处断言失败，补齐
  `set_row_gap` / `add_row` / `set_rows` / `set_header` 的有限和校验后通过。
- 红测三（最终复核）：间距独立校验合法，但自然列宽、内容行高或“内容＋间距”之和
  仍可能溢出。新增用例在修复前 4 处断言失败（exit 42），统一以 double 累计并在
  转成 float 前经 `layout_extent` 校验后，18 用例 / 136 断言通过。
- 最终矩阵（先 compile 后 test；Linux，2026-11-05）：

  | 配置 | 结果 |
  | --- | --- |
  | `buildDir` 全量 | 116/116，0 失败、0 跳过；本次 `sdf-device` 与 `sdf-state-probe` 均通过 |
  | `buildDir-asan` unit | 93 通过 + 1 个预期 `window-lifecycle` 跳过；`LSAN_OPTIONS=detect_leaks=0` |
  | `buildDir-no-rtti` unit | 95/95 |
  | `buildDir-nosqlite` unit | 90 通过 + 1 个配置预期跳过 |
  | `buildDir-tools` | 8/8 |
  | `release_check --ci` | 8/8，0 跳过；clang-format 23.1.1（`buildDir/fmt-venv`） |

- 维护者复核时 `sdf-state-probe` 曾报 `SDL_CreateGPUDevice(vulkan): unsupported`；
  最终复核环境中原测试通过，未修改探针、测试断言或跳过策略。
- 本轮不声明 Windows 验证；Showcase 页面、正式视觉验收和组件使用文档正文仍由维护者手写。

## 9. P4.2d 数据视图契约：DataTable 与 ListView（v3.1 定稿）

> 状态：**2026-11-14 v3 定稿；2026-11-15 v3.1 勘误定稿（维护者评审）；批 1A（TrackSolver +
> 静态 Table 接入）已完成并提交；批 1B（UniformRowWindow 提取）已完成并提交（2026-11-16，
> `refactor(data): extract uniform row window`）；批 2A（数据视图协议）已完成并提交（2026-11-16，
> `feat(data): add data-view protocol layer`）；批 2B（全量 DataTable/delegate/ItemHost/排序）已完成并提交
> （2026-11-16，`feat(data): implement full DataTable (2B)`）；批 3a（DataTable 自持 viewport +
> 窗口物化）已完成并提交（2026-11-17，`feat(data): add virtualized DataTable viewport (3a)`）；批 3b①
> （指针/键盘选择、`GridNavigation` 映射、表头可聚焦语义）已完成并提交（2026-11-17，
> `feat(data): add DataTable grid input and header semantics (3b①)`）；批 3b②（作者
> HeaderDelegate + 主题重解析）已完成并提交（2026-11-17，
> `feat(data): add author header delegate and theme refresh (3b②)`）。
> 批 3b③（DataTable 公共导出、公共哈希与下游消费）已完成并提交（2026-11-18，
> `feat(data): export experimental DataTable surface (3b③)`）。
> 批 4（`BuildContext::for_each()` 改 `ForEach` 直接实现）已完成并提交（2026-11-19，`68b54df`）。
> 批 5（新虚拟化 `ListView` + notebook 迁移 + 旧 `ListView` 退役）已完成并提交（2026-11-19，`f280b4f`）。
> 批 6（`VirtualListView` 退役 + TreeView v1）已完成（2026-11-19，实现 + 验证）。**
> 数据视图采用**非模板组件 + 行模型 + 列定义 + delegate + 显式选择模型**；v3.1 只修正接口矛盾，
> 不改变总体架构。§3/§4/§8 已交付契约不变；旧 `ListView` 只作 `ForEach` 薄包装的状态随 §9.11 回收。
>
> 决策依据（参考实现阅读）：GTK4 `GtkColumnView`（模型 + 列 factory + `GtkSelectionModel` +
> `GtkSorter`）、Qt `QAbstractItemModel`/`QStyledItemDelegate`/`QItemSelectionModel`、
> TanStack headless table、shadcn data-table 默认样式；本仓库 `playground/reference/` 保留了
> GTK/Slint/Godot/shadcn 源码副本。关键结论：**数据/列/渲染/选择/排序五个事实来源分离**；
> 视觉不双写；内部共享用组合而不是继承树。

### 9.1 设计原则

1. **非模板组件**：`ui.make<DataTable>(columns)` / `ui.make<ListView>()`；数据经 `IRowModel` 注入，
   行对象类型不进入公共类模板。作者按模型类型写 typed delegate（§9.5），框架负责转换与校验。
2. **列事实唯一**：行模型只负责行；列只由 `DataTableColumn`（含现有 `TableColumn` 轨道）定义。
3. **稳定身份**：`RowId`/`ColumnId`/`CellId` 是排序、选择、增量更新的唯一身份；**行索引不是默认身份**。
4. **不拷贝数据**：本地排序只重排显示索引；外部排序由应用重查后 `notify_reset()`。
5. **视觉归属二选一**：本批选择「delegate 承担全部单元格视觉，DataTable 不新增绘制路径」——因此
   **不新增 `DataTableRecipe`**。若将来要 DataTable 自绘表头/分隔/选中底，必须同时引入配方并撤回
   「无绘制路径」声明，不能两者兼称（§9.10）。
6. **组合优先**：内部提取 `UniformRowWindow`/`TrackSolver`/`ItemHost`/滚动命中工具，由
   DataTable/ListView 组合；不建 `UnitViewBase` 继承树。
7. **TreeView**：批 6 已按独立契约交付 v1（§10）；沿用行模型/delegate/选择扩展点。

### 9.2 稳定身份与哈希

```cpp
namespace nandina::widget {
struct RowId {
    std::uint64_t value = 0;
    friend bool operator==(const RowId&, const RowId&) = default;
};
struct ColumnId {
    std::string value;
    friend bool operator==(const ColumnId&, const ColumnId&) = default;
};
struct CellId {
    RowId row;
    ColumnId column;
    friend bool operator==(const CellId&, const CellId&) = default;
};
} // namespace nandina::widget
```

- 三个身份显式声明默认相等运算符：`CellId::operator== = default` 依赖成员的显式相等（不能依赖
  隐式聚合比较在未来的可读性变化）。
- **公共边界**：身份头位于 `widget/data_identity.hpp`，登记为 experimental；
  `std::hash<RowId>`、`std::hash<ColumnId>`、`std::hash<CellId>` 已提供，可直接用于
  `unordered_map`/`unordered_set`。公共承诺只有“相等身份得到相等哈希、可用于容器”；哈希数值不承诺
  跨进程、标准库版本、框架版本或序列化持久化稳定，身份本身仍只能序列化 `value`/字段。
- 内部 `namespace nandina::widget::internal` 的 `RowIdHash`/`ColumnIdHash`/`CellIdHash` 保留为
  公共 `std::hash` 的兼容别名，生产容器默认使用公共特化，避免内部与作者容器出现两套语义。

- 模型负责 `row_id(row)` 在插入/排序/过滤后保持稳定且唯一；**不提供「行索引即身份」的默认实现**。
  ↑ 这是**稳定身份要求**，不提供兜底；简单模型可用自增计数或主键。
- `ColumnId` 用字符串：跨列插删、持久化、排序状态都按 id 而不是索引。
- 选择、当前单元、锚点、SortSpec 全部按 id 存储。

### 9.3 数据层：`IRowModel` 与 `TypedRowModelBase`

```cpp
struct RowRange { std::size_t first = 0; std::size_t last_exclusive = 0; };

// 类型令牌：无 RTTI 构建下也可用的静态地址令牌（与 framework 既有 type-token 模式一致）。
// 必须先于使用它的类声明。
template<typename T>
struct ModelTypeToken { static inline const int value = 0; };
template<typename T>
[[nodiscard]] auto model_type_token_of() noexcept -> const void* {
    return &ModelTypeToken<T>::value;
}

class IRowModel {
public:
    virtual ~IRowModel() = default;
    [[nodiscard]] virtual auto row_count() const noexcept -> std::size_t = 0;
    [[nodiscard]] virtual auto row_id(std::size_t row) const -> RowId = 0;
    // 视图/typed delegate 配对校验用；直接实现 IRowModel 时作者自己返回令牌
    [[nodiscard]] virtual auto model_type_token() const noexcept -> const void* = 0;
    // 变更事件：视图订阅（Event::subscribe 返回 move-only Subscription）
    [[nodiscard]] virtual auto reset_event() const noexcept -> const reactive::Event<>& = 0;
    [[nodiscard]] virtual auto data_changed_event() const noexcept
        -> const reactive::Event<RowRange>& = 0;
};

class RowModelBase: public IRowModel {
public:
    RowModelBase() = default;
    ~RowModelBase() override = default;
    // 禁止拷贝/移动：reactive::Event 的拷贝会共享订阅状态，两个模型副本会互相触发事件；
    // 模型统一通过 shared_ptr<IRowModel> 持有，不需要拷贝/移动身份。
    RowModelBase(const RowModelBase&) = delete;
    auto operator=(const RowModelBase&) -> RowModelBase& = delete;
    RowModelBase(RowModelBase&&) = delete;
    auto operator=(RowModelBase&&) -> RowModelBase& = delete;

    // public overrides：事件查询对视图可见
    [[nodiscard]] auto reset_event() const noexcept -> const reactive::Event<>& override {
        return reset_event_;
    }
    [[nodiscard]] auto data_changed_event() const noexcept
        -> const reactive::Event<RowRange>& override {
        return data_changed_event_;
    }

protected:
    void notify_reset();                              // 行集合/行数/顺序变化
    void notify_data_changed(RowRange range);         // 行内容变化（与列无关）

private:
    reactive::Event<> reset_event_;
    reactive::Event<RowRange> data_changed_event_;
};

// 非模板 RowModelBase 无法自动知道最终派生类型；作者通常继承这个：
template<typename Derived>
class TypedRowModelBase: public RowModelBase {
public:
    [[nodiscard]] auto model_type_token() const noexcept -> const void* override {
        return model_type_token_of<Derived>();
    }
};
```

**通知契约（同步事件）**：

- 只能在 **UI 线程**发出；事件同步回调，不承诺 `RowModelBase` 自身具有「帧」概念。
- `notify_data_changed({first,last_exclusive})` 要求 `first <= last_exclusive <= row_count()`；
  非法范围抛 `std::invalid_argument` 且**不发事件**；空范围（`first == last_exclusive`）是合法 no-op、
  不发事件。`data_changed` 不得改变行数、行顺序或 `RowId`；这些结构变化必须用 `notify_reset()`。
- detached/idle 状态下，视图收到事件后**立即更新内部账本**（行列数、显示序索引、当前/滚动夹取）。
- 遍历期（input/process/animation/layout/post_layout/paint 等 `defers_tree_mutation` 相位）只记录
  **pending reset / range**，在安全相位合并应用（同窗口内多次通知合并成一次；树变更仍走延迟通道）。
  **批 2A 不实现该合并**：合并依赖场景树相位与视图 pending 状态，2B/3 与真实消费者一起做；2A 只
  验证同步触发、空范围/非法范围语义与 `data_changed` 的结构不变量。
- **批 2B 模型绑定状态机（DataTable 真实消费者）**：idle 相位立即应用 reset/data_changed；遍历相位
  记录 pending（`reset` 优先于 range；多次 range 合并），在安全相位统一应用。退出树只断订阅、
  不丢模型；重入树自动重连并执行一次完整 reset 对账（脱树期间的变化因此不会漏）。
- **批 2A 令牌验证范围**：同一模型令牌稳定、`TypedRowModelBase<ModelT>` 返回
  `model_type_token_of<ModelT>()`、不同模型令牌不同；真正的「令牌不匹配抛错」在 2B 的
  value/comparator/delegate 调用点验证。
- 视图在退出树/析构时释放订阅；模型不得在通知回调中改视图树。
- 退出树只断开订阅，不丢弃 `shared_ptr<IRowModel>`；重新入树时自动重连并按
  `reset` 语义完整对账，使脱树期间的模型变化不会漏掉。替换模型或析构则永久断开旧订阅。
- 第一批只实现 `reset` + `data_changed`；插入/删除/移动通知随虚拟化的窗口复用一起加（接口不破坏）。
- 所有权 `std::shared_ptr<IRowModel>`；DataTable/ListView 都只消费 `IRowModel`（ListView 等价于一列）。
- 取数不走模型虚函数，而走列/条目取值器（§9.4/§9.5）。

### 9.4 列定义：`DataTableColumn`（二维结构唯一来源）

现有静态 Table 的 `TableColumn`（[table.hpp:16](../../nandina/widget/table.hpp)）**保持不变**，
作为纯轨道定义（`std::optional<float> width; float flex`）。新类型包含它，避免同名冲突：

```cpp
enum class SortDirection: std::uint8_t { ascending, descending };
enum class SortStrategy: std::uint8_t { none, local, external };
struct SortSpec { ColumnId column; SortDirection direction; };

// 列取值器：框架内部擦除存储。token 与 text 必须同时有值或同时为空。
struct ColumnValue {
    const void* model_token = nullptr;   // = model_type_token_of<ModelT>()
    std::function<std::string(const IRowModel&, std::size_t model_row)> text;
};

// 本地排序比较器也必须携带独立令牌；token 与 compare 同样必须成对出现。
// 不能借用 value/delegate 的令牌，因为隐藏排序列可以只有 comparator。
struct ColumnComparator {
    const void* model_token = nullptr;
    std::function<std::weak_ordering(const IRowModel&, std::size_t lhs_row,
                                     std::size_t rhs_row)> compare;
};

struct DataTableColumn {
    ColumnId id;
    std::string title;
    TableColumn track;                        // 固定/权重轨道，复用静态 Table 定义
    bool visible = true;                      // false：可排序、不参与布局/命中/选择/导航 universe
    SortStrategy sort = SortStrategy::none;
    ColumnComparator comparator;              // local 使用；external/none 为空
    std::shared_ptr<IItemDelegate> delegate;  // 空 = 表级默认 delegate（列级覆盖）
    std::shared_ptr<IHeaderDelegate> header_delegate; // 空 = 默认 TextHeaderDelegate
    ColumnValue value;                        // 默认 delegate 的文本来源（构造糖填充）
};
```

类型化构造糖（框架负责擦除与令牌，作者不写 `static_cast`；文本按值返回避免悬垂 view）：

```cpp
template<typename ModelT>
auto text_column(ColumnId id, std::string title,
                 std::function<std::string(const ModelT&, std::size_t model_row)> value,
                 TableColumn track = {}, bool visible = true) -> DataTableColumn;

template<typename ModelT>
void set_local_sort(DataTableColumn& column,
                    std::function<std::weak_ordering(const ModelT&, std::size_t lhs_row,
                                                     std::size_t rhs_row)> compare);

// 自定义列不绑定具体模型：内容完全由 delegate 提供，类型由 delegate 的 token 表达。
auto custom_column(ColumnId id, std::string title, TableColumn track,
                   std::shared_ptr<IItemDelegate> delegate,
                   bool visible = true) -> DataTableColumn;
```

- **列配置配对校验**：`ColumnValue` 的 token 与 callback、`ColumnComparator` 的 token 与
  comparator 必须同时有值或同时为空；`none`/`external` 不得携带 comparator（或 token）；
  `local` 必须有非空 comparator 与 token。违反者 `set_columns()` 事务性拒绝。
- **`set_model()` / `set_columns()` 校验顺序**：columns 可先于 model 设置，此时只校验结构、轨道与
  排序配置；已有 model 时，`set_columns()` 在提交前校验全部 value/comparator/delegate token。
  `set_model()` 在替换旧模型前校验现有 columns，失败时旧 model、columns、排序状态与控件不变。
- **令牌校验协议**：`DataTable::set_model` / `set_columns` 时校验每个非空
  `ColumnValue::model_token`、`ColumnComparator::model_token` 与
  `delegate->accepted_model_type_token()` 是否等于模型令牌；`nullptr` 表示
  “通用/不绑定具体模型”（通用 delegate 或缺少该能力）。不一致在**所有构建模式**
  （含 release、no-RTTI）抛 `std::invalid_argument`，绝不进入未定义行为。擦除后的取值器只在
  令牌校验通过后由框架调用。
- **`set_columns()` 规则**（事务性）：
  1. 空列表、空 `ColumnId::value` 或重复 `ColumnId` → `std::invalid_argument`，原状态不变；
  2. 允许在数据存在时改列；**被移除的 `ColumnId`** 从排序状态、选择集合、current、anchor 中裁剪；
  3. **隐藏列**仍可按 `ColumnId` 程序化排序（「隐藏排序键列」实现依据），但不进入布局、命中、
     选择和导航 universe；把列变为隐藏时裁剪该列上的选择/current/anchor；
  4. 所有候选列的 `TableColumn` 轨道在提交前统一经 `TrackSolver::validate_tracks()` 校验，
     包括当前隐藏列，避免非法宽/权重潜伏到后续可见时再失败。
- **排序配置不静默降级**：`SortStrategy::local` 必须有非空 comparator；
  `none`/`external` 必须不携带 comparator，否则 `set_columns()` 事务性拒绝。
  `set_local_sort<ModelT>()` 同时写入 `sort=local`、比较函数和模型令牌。
- 列宽：`track` 的 fixed/flex 沿用 §8.2 的有限宽度分配；无界宽度下 flex 列用可配置 flex basis
  （默认 160 DIP）合成测量宽，文档声明「非内容自适应」——内容自适应需要全量物化，与虚拟化冲突。
- 行高：统一 `row_height`（有限 > 0，默认 32）；变高行后续。

### 9.5 渲染层：`IItemDelegate` / `ItemBinding` / typed delegate

```cpp
struct ModelIndex {                 // 显示序坐标（不是身份）
    std::size_t row = 0;
    std::size_t column = 0;
    friend bool operator==(const ModelIndex&, const ModelIndex&) = default;
};
struct ItemState {
    bool selected = false;
    bool current = false;      // 当前单元（键盘/程序化）
    bool hovered = false;
    bool enabled = true;
    std::uint64_t theme_revision = 0;
};

struct ItemBinding {                 // 同步借用，delegate 不得保存引用/指针
    const IRowModel& model;
    std::size_t model_row = 0;       // 模型行坐标
    ModelIndex display_index;        // 显示序坐标（排序/过滤后；两者可能不同）
    RowId row;                       // 稳定身份 = model.row_id(model_row)
    const ColumnId* column = nullptr; // DataTable 借用列 id；ListView 为 nullptr
    ItemState state;
};

class IItemDelegate {
public:
    virtual ~IItemDelegate() = default;
    // 绑定的模型类型令牌：nullptr = 通用 delegate（接受任意 IRowModel），
    // TypedItemDelegate<ModelT> 覆写为 model_type_token_of<ModelT>()。
    [[nodiscard]] virtual auto accepted_model_type_token() const noexcept -> const void* {
        return nullptr;
    }
    // create 才拿 item-scoped BuildContext（with_scope），用于建控件/effect/subscription
    virtual auto create_item(const widget::BuildContext& ui, const ItemBinding& binding)
        -> std::shared_ptr<scene::NanControl> = 0;
    // update 会被反复调用：只更新控件，不得安装 effect/subscription（避免每次更新重复订阅）
    virtual void update_item(scene::NanControl& control, const ItemBinding& binding) = 0;
};

template<typename ModelT>
    requires std::derived_from<ModelT, IRowModel>
class TypedItemDelegate: public IItemDelegate {
public:
    // 令牌校验通过后，框架只在这里做一次 static_cast
    [[nodiscard]] auto accepted_model_type_token() const noexcept -> const void* final {
        return model_type_token_of<ModelT>();
    }

    auto create_item(const widget::BuildContext& ui, const ItemBinding& binding)
        -> std::shared_ptr<scene::NanControl> final {
        return create_typed(ui, checked_model(binding.model), binding);
    }
    void update_item(scene::NanControl& control, const ItemBinding& binding) final {
        update_typed(control, checked_model(binding.model), binding);
    }

protected:
    virtual auto create_typed(const widget::BuildContext&, const ModelT&, const ItemBinding&)
        -> std::shared_ptr<scene::NanControl> = 0;
    virtual void update_typed(scene::NanControl&, const ModelT&, const ItemBinding&) = 0;

private:
    [[nodiscard]] static auto checked_model(const IRowModel& model) -> const ModelT& {
        if (model.model_type_token() != model_type_token_of<ModelT>()) {
            throw std::invalid_argument("Item delegate model type does not match");
        }
        return static_cast<const ModelT&>(model);
    }
};
```

- **约定**：`IItemDelegate` 名称面向 list/table；表格列通过 `DataTableColumn::delegate` 持有同一接口。
- **生命周期**：create → bind/update → 复用（滚动/数据替换）→ 销毁；由内部 ItemHost 做 keyed 复用
  （与 `ForEach` 同族），2B 即以 `CellId` 为 key。create 失败不得留下半挂载节点或 scope；update
  失败保持索引与所有权一致（delegate 已执行的控件写入不承诺回滚）；退出树清理 item scope，重入树
  按完整 reset 重建。2B 同时交付默认 `TextItemDelegate`（默认文本来源为列取值器，单行省略号），
  保证全量 DataTable 有默认可渲染路径；批 3b② 已交付框架语义 wrapper + 作者
  `IHeaderDelegate`/默认 `TextHeaderDelegate`，作者只替换视觉、不接管语义/焦点/排序。
- **自定义绘制**：`create_item` 返回任意 `NanControl`（组合或自绘 `on_draw` 的轻量节点）；文本请走
  文本管线/组合控件。
- **默认 delegate**：`TextItemDelegate`（单元格）+ `TextHeaderDelegate`（表头），只用语义 token /
  typography role；默认文本**单行、省略号、`max_lines=1`**（匹配统一行高）。作者可整体替换或按列覆盖。
- **类型转换责任在框架**：作者不写 `static_cast`；`TypedItemDelegate<ModelT>` / 列构造糖 / typed
  取值器封装转换与令牌校验（无 RTTI 构建同样生效，release 也检查）。通用 delegate（默认 delegate、
  不读具体模型的展示 delegate）返回 `accepted_model_type_token() == nullptr`，可配任意模型。
- `BuildContext` 与 `ItemBinding` 都是同步借用；`ItemBinding::column` 也只在当次调用
  期间有效。delegate 不得把它们或其引用/指针保存到控件之后使用。

表头 delegate 的公开绑定形状与单元格不同：没有模型行，视觉仍由框架的
`column_header` wrapper 持有语义、焦点与排序事实：

```cpp
struct HeaderState {
    std::optional<SortDirection> sort_direction; // 本列是否为当前排序列及方向
    bool focused = false;                        // 表头持有焦点且本列是焦点列
    std::uint64_t theme_revision = 0;             // 当前主题快照 revision
};

struct HeaderBinding {
    const DataTableColumn& column; // 同步借用；只在 create/update 期间有效
    const theme::NanTheme& theme;  // 同步借用；主题 revision 变化时重新解析
    HeaderState state;
};

class IHeaderDelegate {
public:
    virtual ~IHeaderDelegate() = default;
    virtual auto create_header(const BuildContext&, const HeaderBinding&)
        -> std::shared_ptr<scene::NanControl> = 0;
    virtual void update_header(scene::NanControl&, const HeaderBinding&) = 0;
};
```

`header_delegate` 只替换视觉根节点，不能替换 semantics wrapper、接管焦点或自行排序；
`update_header()` 每次主题 revision 变化都必须重新解析 token。默认
`TextHeaderDelegate` 使用 Label 与排序三角图元。

### 9.6 选择层：`TableSelectionModel`

复用现有选择模式枚举（[selection_model.hpp:30](../../nandina/widget/selection_model.hpp) 的
`widget::SelectionMode`），不再声明第二个；二维行为另用 `SelectionBehavior`：

```cpp
enum class SelectionBehavior: std::uint8_t { cells, rows, columns };
enum class SelectionOp: std::uint8_t { replace, toggle, extend };

class ITableSelectionModel {
public:
    virtual ~ITableSelectionModel() = default;
    [[nodiscard]] virtual auto behavior() const noexcept -> SelectionBehavior = 0;
    [[nodiscard]] virtual auto mode() const noexcept -> SelectionMode = 0;
    [[nodiscard]] virtual auto current() const -> std::optional<CellId> = 0;
    [[nodiscard]] virtual auto anchor() const -> std::optional<CellId> = 0;
    [[nodiscard]] virtual auto is_selected(const CellId&) const -> bool = 0;
    [[nodiscard]] virtual auto selected() const -> const std::vector<CellId>& = 0;
    [[nodiscard]] virtual auto changed() const -> const reactive::Event<>& = 0;
    // 清空选中集合和 anchor，保留 current（键盘游标）。
    virtual void clear_selection() = 0;
    // 只移动当前单元，不改选中集合或 anchor；空值清除 current。
    virtual void set_current(std::optional<CellId> current) = 0;
    // reset/列变更后裁剪 selected/current/anchor；keep 只在调用期间借用。
    virtual void retain(const std::function<bool(const CellId&)>& keep) = 0;
    // extent 由视图按显示序展开（矩形/整行/整列）；调用者保证身份已验证
    virtual void apply(SelectionOp op, CellId target, std::span<const CellId> extent) = 0;
};

class TableSelectionModel final: public ITableSelectionModel {
public:
    explicit TableSelectionModel(
        SelectionMode mode = SelectionMode::single,
        SelectionBehavior behavior = SelectionBehavior::cells);
    ...
};
```

`apply()` 语义（定稿）：

- 构造接受 `SelectionMode::{single, multiple}` 和 `SelectionBehavior::{cells, rows, columns}`，
  非法枚举值抛 `std::invalid_argument`。行为决定选择单位，current 和 anchor 始终是单元格。
- 身份存在性由 **DataTable 程序化入口**负责校验；`apply()` 只处理已验证身份。
- `extent` 为空 → 视为 `{target}`；**非空 extent 不含 target → `std::invalid_argument`**（调用违约）。
- extent 在存储前**去重并保留首次出现顺序**；`selected()` 保持该顺序。
- `replace`：清空 → 选中 extent；current=target；anchor=target。
- `toggle`：target 已选则移除整个单位，否则按 extent 顺序补入目标单位中未选的格子；current=target；anchor=target（Ctrl 单击）。
- `extend`：选中集合替换为 extent（含两端）；current=target；**anchor 保持不变**（无 anchor 时取 target）。
- `SelectionMode::single`：只保留 extent 中与 target 同单位的格子，anchor 跟随 target；单选的 toggle 对已选 target 做取消选中
  （selected 清空，current 与 anchor 仍落在 target）。
- `clear_selection()` 清空 selected + anchor，保留 current；需要清除键盘游标时显式调
  `set_current(std::nullopt)`，避免“取消选中”意外丢失导航位置。
- `changed()` 在**选择集合、current、anchor 任一可观察状态变化**时触发，且**每次操作至多一次**；
  状态完全相同的幂等操作不发事件。
- **非拷贝/移动**：`TableSelectionModel` 与 `RowModelBase` 一样禁止拷贝/移动（`Event` 拷贝会共享
  订阅状态）；`STATIC_REQUIRE` 锁住。
- **实现形态**：`selected()` 保持有序 `std::vector<CellId>`（首次出现顺序）；私有 membership
  `std::unordered_set<CellId>` 使用公共 `std::hash<CellId>`，提供 `is_selected()` O(1) 与
  extent 去重 O(n)。
  `set_current()` 只改 current、不复制/重建选择集合；只有选择集合实际变化时才重建索引并发事件。
- 内部 `CellIdHash` 只保留为公共 `std::hash<CellId>` 的兼容别名，不是第二套算法。
- **非法枚举防御**：非法 `SelectionOp`（非 replace/toggle/extend）抛 `std::invalid_argument` 且
  不改状态、不发事件。
- anchor 是 shift 起点，**可以指向未选中单元**；`retain()` 只裁剪 selected/current/anchor，不强制
  anchor ∈ selected。
- `retain(keep)` 先计算完整新状态再提交：`keep` 抛异常时 selected/current/anchor 全部保持不变
  （强异常保证）。
- `set_current()` 只服务键盘/程序化导航；`retain()` 只遍历已存储的选中/current/anchor，
  不要求视图物化或构造整张表的 `CellId` universe。两者都按实际变化幂等发事件。
- `DataTable` 构造、`create` 和 `ui.make<DataTable>` 的末参默认为 `SelectionBehavior::cells`。
  `rows` 按可见列顺序展开整行，单行开销 O(可见列数)；`columns` 按显示行顺序展开整列，
  单列开销 O(显示行数)，包含视口外的行。Shift 范围按显示行优先展开，覆盖另一轴的全部可选格。
- 程序化空 extent、单选或 toggle 只展开目标单位；多选 replace/extend 按输入中单位首次出现顺序
  逐个补全。`selection_behavior()` 返回当前行为，`selected_rows()` 和 `selected_columns()`
  按 `selected()` 首次出现顺序返回去重身份。
- 结构变更裁掉失效身份，再为仍有格子存活的单位补齐新格，一次提交；纯排序保持原序，不发选择事件。
  回归覆盖见 `data-view-protocol`、`data-table-3b` 和 `data-public-api`。
- 结构变更期间选择事件的订阅者若抛异常，DataTable 仍先完成导航形状、可见窗口与表头同步，
  再把异常抛回触发方（如 `notify_reset()` 的调用者）；选择已提交，视图不与之失步，后续交互照常刷新。
- **DataTable 程序化入口**：默认构造为 `SelectionMode::multiple`（内部构造可传 mode）；对外只暴露
  const 选择投影，写入口为 `apply_selection()`/`set_current_cell()`/`clear_selection()`。前者在调用
  `TableSelectionModel::apply()` 前校验 target 与完整 extent 的行身份及可见列；未知身份返回 false，
  不改变 selected/current/anchor。

### 9.7 键盘导航：`GridNavigation`

```cpp
enum class GridDirection: std::uint8_t { up, down, left, right };
class GridNavigation {
public:
    void set_shape(std::size_t rows, std::size_t columns) noexcept;  // 显示态；0 行/0 列 → 无 current
    void set_page_rows(std::size_t rows) noexcept;                   // 视口可见行数
    void set_current(ModelIndex index) noexcept;   // 非空网格夹取；空网格清空 current
    void clear_current() noexcept;                 // 显式清除键盘游标
    [[nodiscard]] auto current() const noexcept -> std::optional<ModelIndex>;
    auto move(GridDirection) -> bool;        // 空网格恒 false；上下保持列，左右保持行
    auto home() -> bool; auto end() -> bool; // 行首/行尾；空网格恒 false
    auto page_up() -> bool; auto page_down() -> bool;  // 保持列；空网格恒 false
    [[nodiscard]] auto scroll_to_index() const -> std::optional<std::size_t>; // 空网格 nullopt
};
```

- **空网格**：行数或可见列数任一为 0 时不存在合法坐标，不产生虚假 `(0,0)`：`current()` /
  `scroll_to_index()` 返回 `std::nullopt`，所有移动/Home/End/Page 返回 false；`set_shape` 从非空
  变空时清空 current。
- **播种规则**：空网格变非空**不会**自动播种 `(0,0)`，current 保持 `std::nullopt`；视图完成身份
  映射后显式 `set_current()`（或 `clear_current()` 显式清除）。
- **移动规则**：无 current 时 `move/home/end/page_up/page_down` 全部返回 false；方向键不环绕；
  Home/End 是**当前行**首尾（有 current 即返回 true，即使已在端点）；PageUp/PageDown 保持列，
  `page_rows == 0` 或无位移时返回 false。
- `scroll_to_index()` 等价于 `current()->row`，无 current 时 `std::nullopt`。
- **非法枚举防御**：`move()` 收到非四个枚举值的 `GridDirection` 返回 false（不移动、不报成功）。
- **同步归属**：GridNavigation 只持有显示序 `ModelIndex`；`TableSelectionModel` 只持有身份
  `CellId`。视图负责双向映射：移动时把 current 写入选择模型；reset/排序后按身份重算显示坐标
  （身份消失则夹取）。两者都不持有对方的副本作为事实来源。
- **批 2B 表头边界**：`ItemBinding` 无法自然表达「没有模型行的表头」，因此 2B 使用 DataTable 内部
  HeaderHost（普通 Label + 排序指示图元组合），**不给表头伪造 `model_row`**。表头指针点击进入 2B，
  触发 `SortRequestReason::user_header_click`；`TextHeaderDelegate`/作者表头 delegate、键盘排序、
  表头可聚焦语义与键盘排序在 3b① 已实现（独立可聚焦单元，不与网格导航混用）；
  作者 HeaderDelegate 与主题重解析在 3b② 已实现。

### 9.8 排序：本地 / 外部 / 不可排

```cpp
enum class SortRequestReason: std::uint8_t { user_header_click, programmatic };
struct SortRequest {
    std::optional<SortSpec> sort; // nullopt = 清除外部排序
    SortRequestReason reason;     // 区分表头点击与程序化操作
};
```

- **状态**：DataTable 持有 `std::optional<SortSpec>`（按 ColumnId），并维护**显示序索引表**
  （显示行 → 模型行）。排序只重排显示序，不改模型、不拷贝行数据。
- **本地**（`local`）：列提供比较器，`std::stable_sort` + 方向；相等项保持模型顺序；选择身份不变。
- **外部**（`external`）：DataTable 不重排；**`reactive::Event<SortRequest>` 是事实来源**，同时提供
  `set_on_sort_requested()` 便捷入口（按现有 callback scope 生命周期守护）；应用重新查询后
  `notify_reset()`；DataTable 保留排序状态用于表头指示，显示顺序以模型为准。
- **排序 API 与事务**：`auto set_sort(std::optional<SortSpec>,
  SortRequestReason = SortRequestReason::programmatic) -> bool;`。`SortSpec` 默认相等、方向默认
  `ascending`，reason 默认 `programmatic`。相同状态幂等（不重复发事件）；external 先提交状态、
  再同步发 `sort_requested`；local 在临时显示索引上 `stable_sort`，比较器抛异常时保留旧状态与旧
  显示序；删列或列变为 `none` 时清排序；隐藏但仍 sortable 的列保留排序。
- **不可排**（`none`）：表头不响应点击；程序化 `set_sort` 返回 false。
- 自定义业务排序（创建时间/修改时间/id/业务规则/自然排序/本地化）由 local 比较器闭包覆盖,
  比较器签名 `std::weak_ordering(const ModelT&, std::size_t lhs_row, std::size_t rhs_row)`；非显示字段
  用 `visible=false` 的列承载；多列排序不在本批（SortSpec 预留可扩展）。
- 表头点击循环：`none → ascending → descending → none`（仅 sortable 且 visible 列）；
  外部排序的第三步发出 `SortRequest{.sort = std::nullopt}`，使应用能清除数据源排序。
  `sort_changed()` 无载荷；排序后视图优先保持 current（否则首个选中）单元可见，
  否则夹取 scroll offset。当存在 local sort 时，任何非空 `data_changed` 都重新应用
  `stable_sort`（通知不携列信息，不能安全假定排序键未变）。

### 9.9 视图与内部共享工具（组合，不建基类）

| 工具 | 职责 | 落地批次 |
| --- | --- | --- |
| `internal::TrackSolver`（`track_solver.hpp/.cpp`） | 纯轨道数学：固定/权重分配、无界 intrinsic、gap、有限性校验；**不测量节点** | **1A（已完成 2026-11-15）** |
| `internal::UniformRowWindow` | 统一行高窗口：内容高度、offset 夹取、半开可见区间 `[first,end)`、滚动显现数学、行命中；只依赖数值与索引 | **1B（已完成 2026-11-16，`refactor(data): extract uniform row window`）** |
| `internal::ItemHost`（`item_host.hpp/.cpp`） | delegate 控件 host：以 `CellId` 为 key 的 create/update/销毁/keyed 复用、每项 scope；失败原子性、退出树清 scope、重入树完整 reset；**不拥有滚动状态**，只接收当前窗口内的项目；3b③ 后仍保持 internal，DataTable 仅前置声明为 `.cpp` 实现细节；ListView/TreeView 复用同一 host | **2B（已完成 2026-11-16）；3a 起只物化窗口内项目** |
| 滚动/列命中 | 行命中并入 `UniformRowWindow`；**3a**：DataTable 自持纵向 viewport（窗口物化、offset 夹取、滚轮、滚动到行、表头固定）；ListView/TreeView 在批 5/6 以同一工具自持 viewport；**指针/键盘列命中与选择留 3b** | **3a（已完成 2026-11-17）** |

- `TrackSolver` 无状态，实现为内部纯函数（`validate_tracks` + `solve_tracks`），不建类/成员；
  `Table` 的 `columns_` 仍是唯一事实来源，每次验证/求解做轻量 `TrackSpec` 转换，不缓存第二份。
- `UniformRowWindow` 仍是 widget 内部实现。**2026-12-05 v1.0 收口批已移除公开头暴露**：
  `DataTable`/`ListView`/`TreeView` 不再在公开签名或值成员中出现 `internal::RowWindow` /
  `UniformRowWindow`，窗口数学与私有窗口状态移入各自 `.cpp`；`uniform_row_window.hpp`
  退回 internal。窗口高度/offset/行命中语义不变。
- `content_height()` 保留旧 VirtualListView 的 float 累积语义；极大行数可能得到 `+inf`。后续
  DataTable 必须在自己的参数/布局层按 §9.3 的有限性规则拒绝总高度，不能依赖本工具抛异常。
- 输入：`std::span<const TrackSpec>`、`std::optional<float> available_width`、`std::span<const float>
  intrinsic_widths`（仅无界使用）、`gap`；输出 widths + total_width。
- `UniformRowWindow` 只依赖数值与索引：pending-scroll 挂起、数据代次对账、
  `post_layout` 调度、节点物化与定位、wheel 输入等仍由 DataTable/ListView/TreeView 持有；
  `scroll_to_index` 的纯数学返回新 offset，首布局前挂起由视图决定；
  视口底边（`local_y == viewport_height`）命中最后一个已物化行的语义不变。
  有效有限输入的可观察行为与提取前一致；额外将 NaN offset 防御性归零，避免
  其进入浮点到整型转换或节点几何。
- 遍历相位 `set_source()` 可先替换数据、再在 post-layout 对账物化窗口；这个间隙中
  `position_window()` 只遍历旧窗口与当前数据的索引交集，防止数据收缩时用旧窗口越界读取新 key。
- 约束：有界宽度下 intrinsic 不使用；无界时 intrinsic 数量必须等于轨道数；非有限 intrinsic 与旧
  实现一致，在总宽检查处报 `Table content extent must fit finite layout coordinates`；负 intrinsic
  照旧夹取为 0；`solve_tracks()` 自身执行验证，不依赖调用者先验证；`Table::set_columns()` 仍先
  验证候选值保证失败不修改状态；固定列不测 intrinsic，flex 列保持「列外层、行内层」测量顺序；
  保留现有 Table 对外异常类型与消息；`layout_extent()` 继续留在 `table.cpp` 处理行高与坐标。
- 输入：复用场景树 capture/bubble（[scene_tree.cpp:1335](../../nandina/scene/scene_tree.cpp)）——
  delegate 内控件先消费事件；DataTable 只在冒泡到手时做命中→选择→回调。回调建议：
  `on_cell_clicked/on_cell_double_clicked/on_cell_activated/on_row_activated/on_header_clicked`。
- **3a 视口归属（2026-11-17）**：DataTable 自建纵向 viewport，**不使用 ScrollView 包整表**：
  `HeaderHost` 固定在顶部不滚动；`ItemHost` 只覆盖 header 以下的 body 区域
  （`ControlOverflow::clip`），单元格按 `display_row × row_height − offset` 定位；DataTable
  持有 `offset_`、可见窗口、pending 窗口同步与滚动目标，`ItemHost` 不拥有滚动状态。
  `UniformRowWindow` 仍只是纯数学工具。3a 不引入 `VerticalScrollHost`/`UniformViewport`
  这类通用类；等批 5 新 `ListView` 成为第二个真实消费者后再评估是否提取。
  视口高度取父级最终分配高度，3a 不新增 `set_viewport_height()`；**真实布局 pass 内**
  无界父级下仍按内容高度测量（作者应通过固定高度或 `fill` 提供视口）。预排阶段的例外见
  §9.9.2。

#### 9.9.1 pending reset / window sync 硬化（2026-11-21）

- 遍历期收到 `reset` 后，旧 `display_order_`/`ordered_rows_`/`visible_rows_` 只作为待对账快照：
  DataTable、ListView、TreeView 不据此刷新主题/选择视觉、命中指针或处理键盘导航；DataTable 的
  `cell_at_display()` 与 positioning 额外校验 `model_row < model()->row_count()`，防止异常模型
  收缩越界。
- `position_window()` 仍更新 host 几何，但在 pending reset 期间不把旧行映射到新模型；TreeView
  也不对旧可见节点重复 arrange。
- `schedule_window_sync()` 先置 pending 再区分“树内 post_layout”与“detached 立即执行”；
  `apply_window_sync()` 仅在 `pending_window_sync_` 仍存在时消费。这样同一个 reset 的
  `rebuild_all()` 已清掉窗口动作后，旧回调不会二次物化并重复挂载。
- 回归：`data-table-3a` 22 用例/404 断言、`list-view` 20/106、`tree-view` 25/160；三者均覆盖
  detached `layout_to()` 首次物化与 §9.9.2 的预排保护。红先：移除 DataTable row-index 防御得到
  `vector::_M_range_check`；移除 DataTable/ListView/TreeView 的 pending-window 消费守卫均得到
  `NanNode::insert_child: child already has a parent`；TreeView 移除 refresh/position 守卫分别命中
  旧 `model_row` / 旧节点重复 layout。

#### 9.9.2 预排阶段的虚拟化视口保护（2026-11-23）

`ListView` / `DataTable` / `TreeView` 的 `on_measure()` 在同时满足以下三条时返回
`constraints.constrain(NanSize(width, constraints.min_height))`，不按全量行数/全表撑开：

1. `size_spec().height` 是 `FillLength` 或 `PercentLength`（父级决定高度，自身没有自然内容高）；
2. `constraints.max_height` 无界（`loose()`）；
3. 处于**预排**：`get_tree() == nullptr || !get_tree()->layout_pass_active()`。离树
   `Padding`/`Surface`/`Column` 的 `relayout()` 与树内 `on_ready()` 的 loose relayout 都算预排。

边界与不变量：

- **真实布局 pass 内的无界父容器不受影响**：`ScrollView` 的内容测量、`Stack` 的 loose 子测量
  仍按内容高度测量（保持既有组合语义；虚拟化视图不应嵌进 `ScrollView`，见 §2/§9.9）；
  若不区分会把视口在布局期塌陷为 0 行。
- `ContentLength`（默认高度）路径不变；离树显式 `layout_to(rect)` 仍按 rect 物化可见窗口。
- `min_height` 在预排返回值中被保留（`min_height = 120` → 视口 120 px）。
- 根因：数据页在离树包装容器中先 `relayout()`，`on_layout()` 在 `get_tree() == nullptr`
  且视口高度 = 全量内容高时同步物化全部行；预排返回 `min_height` 后首帧真实布局前不再物化。

回归（红先均已验证）：`[list-view][virtualization][off-tree]`（含 `set_root()` 后、
`layout_root()` 前不得物化、`min_height`、`ContentLength`、离树 `layout_to`）、
`[data-table][3a][virtualization][off-tree]`、`[tree-view][virtualization][off-tree]`，
以及真实布局 pass 保留语义的 `[*-view][virtualization][pre-layout]`（`ScrollView` 直接子项与
`Column` 嵌套）。红先：把条件退化为“只按无界判断”时 `pre-layout` 用例塌陷为 0 行；
退化为 `get_tree() == nullptr` 时 `set_root()` 前的 `measured_size` 断言（12 px）变为内容高。

### 9.10 默认视觉归属（本批：delegate-only，不新增配方）

**决定**：所有单元格视觉（背景、hover、选中、当前环、行分隔线）由默认/作者 delegate 依据
`ItemState` 表达；DataTable 只做布局、滚动、命中、状态跟踪与子控件托管，**不新增绘制路径**，
因此**不新增 `DataTableRecipe`**。作者用 `Surface`/`Card` 组合外框（与静态 Table 一致）。

默认 `TextItemDelegate`/`TextHeaderDelegate` 映射（shadcn 基准，只用语义 token）：

| 部位 | shadcn | 默认实现 |
| --- | --- | --- |
| 单元格文本 | `text-sm` + `p-2` | `TypographyRole::label` + `spacing_sm` 内边距；单行省略号 |
| 表头 | `text-muted-foreground font-medium h-10 border-b` | `muted_foreground` + `label` 角色 + 500 字重 + `spacing_sm`；底边 `border`/`border_thin` |
| 行分隔 | `border-b` | 每格底边 `border`/`border_thin`（连续成行线） |
| 行 hover | `bg-muted/50` | `muted` + `opacity_hover_overlay` |
| 行选中 | `bg-muted` | `muted` 填充 |
| 单元格选中 | — | `ColorToken::selection` 填充（主题可覆盖） |
| 当前单元 | focus ring | 键盘模态下 `ring` token；复用 P3.2a 输入模态策略 |
| 排序指示 | 图标箭头 | 默认 header delegate 用**线段/三角图元绘制**（参考 Select/Menu 箭头），不用 `▲/▼` 文本 |
| 空表 | "No results." | DataTable 组合默认 `EmptyState` 子控件（组件组合，不是自绘）；作者可替换 |

- 主题可覆盖路径：语义 token / 替换 delegate / 按列覆盖 delegate；若将来需要更细粒度控制，再引入
  `DataTableRecipe`（非破坏性增补，同时更新本节声明）。
- 不硬编码颜色；默认 delegate 解析 token 时跟随 `theme_revision`。

### 9.11 ListView 与 VirtualListView 迁移

| 设施 | 去向 |
| --- | --- |
| `ForEach` | **保留**：声明式全量键控区域（不是数据视图） |
| 旧 `ListView`（`ForEach` 薄包装） | **已退役（批 5，2026-11-19）**；`BuildContext::for_each()` 已在批 4 改为直接使用 `ForEach`；`ListDataModelSource` 概念移到 `declarative.hpp` |
| 新 `ListView`（[list_view.hpp](../../nandina/widget/list_view.hpp) / [list_view.cpp](../../nandina/widget/list_view.cpp)） | **已交付（批 5）**：非模板 `ListView`，基于 `IRowModel` + `IItemDelegate` + `UniformRowWindow`/`ItemHost` 的 **1D 虚拟化数据视图**；行选择用 `SelectionModel<RowId>`；统一行高；自持纵向视口；不再新增非虚拟化版本（该职责归 `ForEach`） |
| `VirtualListView` | **已退役（批 6，2026-11-19）**；`virtual_list_view.hpp` 与 `virtual-list` 测试移除，由本节的 `ListView` 取代 |

- 新 `ListView` 与 DataTable 共享 `IRowModel`、`IItemDelegate`、`UniformRowWindow`/`ItemHost`/
  滚动命中工具，但**不要求**共用选择模型类（1D 用 `SelectionModel<RowId>`）。
- 同帧滚动与输入：`DataTable`、`ListView` 和 `TreeView` 的滚动偏移立即生效，行节点可以
  延迟到 `post_layout` 更新。其间的点击命中、首次方向键定位与翻页步长按新偏移对应的可见行
  计算，包含首尾部分可见的行。节点的布局和复用仍沿用已物化区间，输入阶段不增删节点。
- 默认行高：新 `ListView` **36 DIP**，DataTable **32 DIP**。列表行通常承载按钮/双行内容，
  数据表面向紧凑单元格；两者都可用 `set_row_height()` 覆盖。
- notebook 的 NoteList/GroupList 在迁移批改为新 ListView（delegate 产出 Button）；数据层测试不变。
- TreeView 已在批 6 按独立契约交付 v1（`ITreeModel : IRowModel`、视图持有展开、统一行高
  虚拟化），见 §10。

### 9.12 非目标

列拖拽/重排/合并、单元格内编辑、变高行、水平滚动、粘性列、多列排序、分组/树形、分页组件
（只提供外部排序请求事件）、选中视觉配方、ListView 与 DataTable 共用同一选择模型类
（只共享身份与 delegate 词汇）；TreeView v1 的非目标见 §10.3。

### 9.13 实施批次与验收

| 批 | 内容 | 闸门 |
| --- | --- | --- |
| **1A ✅ 已完成（2026-11-15，`refactor(table): extract shared track solver`）** | `internal::track_solver.hpp/.cpp` 纯函数 + 静态 Table 接入（删除原 validate_tracks 与列宽分配代码） + 直接单测 | 主套件 134/134、ASan 109+1 skip、no-RTTI 111/111；CPU table golden 与 HEAD 逐字节一致（A/B）；`release_check --ci` 8/8 |
| **1B ✅ 已完成（2026-11-16，`refactor(data): extract uniform row window`）** | 从 VirtualListView 提取 `UniformRowWindow`（内容高度/offset 夹取/半开可见区间/滚动显现/行命中）；pending 调度与 ForEach 复用留在 VirtualListView | `uniform-row-window` 9 用例/116 断言；`virtual-list` 29 用例/154 断言。红先：半开末端、底边命中、NaN/illegal window 防御，以及遍历期数据收缩在修复前触发旧窗口索引 SIGABRT；主套件 135/135、ASan 110+1 skip、no-RTTI 112/112、no-SQLite 107+1 skip、纯工具 8/8 |
| **2A ✅ 已完成（2026-11-16，`feat(data): add data-view protocol layer`）** | `internal::data_identity.hpp`（显式相等身份）、`internal::row_model.hpp`（`RowRange`/`IRowModel`/`RowModelBase`/`TypedRowModelBase`/类型令牌；通知不合并）、`internal::table_selection_model.hpp/.cpp`（仅 cells、extent 去重、retain 强异常保证）、`internal::grid_navigation.hpp/.cpp`（空网格 optional/不播种/不环绕/翻页）；四个头暂登记 `internal`，批 3 导出时转 experimental；2A 不承诺 `std::hash` 公共 API，令牌不匹配抛错留 2B | `data-view-protocol` 25 用例/163 断言；主套件 136/136、ASan 111+1 skip、no-RTTI 113/113、no-SQLite 108+1 skip、纯工具 8/8、`release_check --ci` 8/8；红先：空范围误发事件、非法范围不抛、extent 不去重、retain 非原子、空网格自动播种、单选取消清 anchor、非法 SelectionOp/GridDirection、membership 索引不重建均先红后绿 |
| **2B ✅ 已完成（2026-11-16，`feat(data): implement full DataTable (2B)`）** | 文件边界：`internal/data_table_column.hpp`、`internal/item_delegate.hpp`、`internal/item_host.hpp/.cpp`、`internal/data_table.hpp/.cpp`；含 `DataTableColumn`、`IItemDelegate`/`ItemBinding`/`TypedItemDelegate`/默认 `TextItemDelegate`、以 `CellId` 为 key 的 `ItemHost`、内部 HeaderHost（Label + 排序图元、指针点击）、全量物化、模型绑定/通知状态机、本地/外部排序；公共头标 `internal` 不导出 | `data-table-2b` 29 用例/166 断言；主套件 137/137、ASan 112 OK +1 skip、no-RTTI 114/114、no-SQLite 109 OK +1 skip、纯工具 8/8、`release_check --ci` 8/8；红先：idle 不即时应用、local sort 先提交后比较、data_changed 不重排、表头 reason 退化、hidden 列不裁剪选择、非法轨道不拒绝、display_index.column 固定 0、delegate 变化错误复用、ItemHost create 半挂载、退出期 pending 未清均先红后绿 |
| **3a ✅ 已完成（2026-11-17，`feat(data): add virtualized DataTable viewport (3a)`）** | DataTable 自持纵向 viewport（表头固定、body 只物化可见窗口、滚轮/offset 夹取/滚动到行/遍历期 pending 窗口同步）；不改公共 API，不做指针/键盘选择、HeaderDelegate 与主题重解析 | `data-table-3a` 18 用例/384 断言；主套件 135 OK +3 skip、ASan 113 OK +1 skip、no-RTTI 114 OK +1 skip、no-SQLite 110 OK +1 skip、纯工具 8/8、`release_check --ci` 8/8；红先：全量物化、忽略 offset、跳过夹取、滚动到行 no-op、表头随行滚动、滚轮 no-op、reset 保留旧窗口、无可见列 offset 未归零、零 body 暴露全内容高度、同帧 scroll/reset 读旧窗口、pending scroll 未被显式 offset 取消均先红后绿；复核补强：同帧 reset 顺序、零 body 视口、pending scroll 取消、窗口外 create 计数、header/row-height 变更立即夹取 |
| **3b① 输入 + 导航 + 表头语义 ✅ 已完成（2026-11-17，`feat(data): add DataTable grid input and header semantics (3b①)`）** | 指针点击 / ctrl 切换 / shift 矩形选择；键盘方向 / Home / End / PageUp / PageDown 映射 `GridNavigation`，单选跟随 / 多选仅移动 current，shift extent，首个方向键播种；表头独立可聚焦单元（指针/键盘焦点、Enter/Space 排序）；DataTable/表头/列头的 table/row/column_header 语义 | `data-table-3b` 14 用例/98 断言；主套件 136 OK +3 skip、ASan 114 OK +1 skip、no-RTTI 115 OK +1 skip、no-SQLite 111 OK +1 skip、纯工具 8/8、`release_check --ci` 8/8；红先：指针 no-op、shift 退化为 replace、键盘 no-op、表头 Enter no-op、列头语义退化、方向播种边界、表头焦点/child 顺序跨列重排、零宽列误命中均先红后绿 |
| **3b② 作者 HeaderDelegate + 主题重解析 ✅ 已完成（2026-11-17，`feat(data): add author header delegate and theme refresh (3b②)`）** | 内部 `IHeaderDelegate`/`HeaderBinding`（借用 column+theme；`sort_direction`/`focused`/`theme_revision`）；框架 `HeaderCellHost` 保留 `column_header`/aria-sort 语义；HeaderHost 按 delegate 身份 keyed 化（变化重建、主题只 update、create 失败保留旧视觉）；默认 `TextHeaderDelegate`（Label + 排序三角，作者可替换）；`DataTable::on_theme_changed` 重解析表头与可见单元格 revision；退出/重入树释放并重建 header scopes | `data-table-3b2` 7 用例/61 断言；主套件 137 OK +3 skip、ASan 115 OK +1 skip、no-RTTI 116 OK +1 skip、no-SQLite 112 OK +1 skip、纯工具 8/8、`release_check --ci` 8/8；红先：忽略 delegate 身份（不重建）、主题不 update、单元格 revision 不刷新、create 失败半挂载、focused 状态丢失均先红后绿；复核补强：header scope 重入、无排序时焦点线、默认视觉 ring/foreground token 重解析 |
| **3b③ 公共导出 ✅ 已完成（2026-11-18，`feat(data): export experimental DataTable surface (3b③)`）** | 八个数据视图头转 experimental（`data_identity`、`row_model`、`data_table_column`、`item_delegate`、`header_delegate`、`table_selection_model`、`grid_navigation`、`data_table`）；`item_host` 保持 internal 并通过前置声明隔离；公共 `std::hash<RowId/ColumnId/CellId>`；移除测试专用 `header_host()` 公共入口；新增 `data-public-api` 2 用例/12 断言与 SDK `data-api=1` 下游探针 | `header-surface` 213 头分类通过（197 experimental + 16 internal）；主套件 138 OK +3 skip、ASan 116 OK +1 skip、no-RTTI 117 OK +1 skip、no-SQLite 113 OK +1 skip、纯工具 8/8、`release_check --ci` 8/8；打包 SDK 消费通过 |
| **4 ✅ 已完成并提交（2026-11-19，`68b54df`）** | `BuildContext::for_each()` 改 `ForEach` 直接实现（`ListView<Item,Key,Node>` → `ForEach<Item,Key,Node>`、`set_model` → `bind`）；`build_context.hpp` 直接包含 `declarative.hpp`；`authoring_tests` 新增返回类型 `STATIC_REQUIRE` 锁定 `shared_ptr<ForEach<...>>`；`ListView`/`list_view.hpp` 本批保留（notebook 仍直接使用，退役留批 5） | `authoring` 全量 39 用例/201 断言、`[authoring][region]` 过滤 1 用例/16 断言；维护者复核矩阵：unit 117 OK + 1 skip（共 118）、完整套件 138 OK + 3 skip（共 141）、ASan 116 OK + 1 skip、no-RTTI 117 OK + 1 skip、no-SQLite 113 OK + 1 skip、纯工具 8/8、`release_check --ci` 8/8；红先：移除 `view->bind(source)` 后 `[authoring][region]` 在 `REQUIRE(retained != nullptr)` 失败；退回 `ListView` 时返回类型静态断言编译失败 |
| **5 ✅ 已完成并提交（2026-11-19，`f280b4f`）** | 新非模板 `widget/list_view.hpp/.cpp`（`IRowModel` + `IItemDelegate` + `UniformRowWindow`/`ItemHost` + `SelectionModel<RowId>`；统一行高、自持纵向视口、窗口物化、指针/键盘选择、Enter 激活、主题 revision）；`ListDataModelSource` 移到 `declarative.hpp`；`authoring.hpp` 不再包含 `list_view.hpp`；notebook 的 NoteList/GroupList 改 `VectorRowModel` + lambda delegate；旧模板 `ListView` 退役并在 `sdk_surface.md` 记录破坏性变更 | `list-view` 15 用例/68 断言；`data-public-api` 3 用例/16 断言（含新 ListView）；`authoring` 38 用例/197 断言；主套件 118 OK + 1 skip（共 119）；完整套件 139 OK + 3 skip（共 142；skip 为 `sdf-device`/`sdf-state-probe`/`window-lifecycle`，环境相关；含 SDK `list-api=1` 下游探针）；ASan 117 OK + 1 skip、no-RTTI 119 OK、no-SQLite 114 OK + 1 skip、纯工具 8/8、`release_check --ci` 8/8；红先：全量物化、禁用指针选择、跳过 `data_changed` delegate 更新均先红后绿；`MALLOC_PERTURB_=102` 下 ListView 套件仍全绿；notebook 构建 + `notebook-data` 通过 |
| **6 ✅ 已完成（2026-11-19）** | `VirtualListView` 退役（删除 `virtual_list_view.hpp` 与 `virtual-list` 测试；`sdk_surface.md` 记录破坏性变更）；TreeView v1（`ITreeModel` + 视图持有展开 + `UniformRowWindow`/`ItemHost` + `SelectionModel<RowId>`；`ItemState` 增量 depth/has_children/expanded；框架绘制展开器，见 §10） | `tree-view` 21 用例/136 断言；`data-public-api` 4 用例/22 断言（含 TreeView）；`list-view` 15/68、`uniform-row-window` 9/116；操作员桌面环境主套件 119/119、完整套件 142/142；当前无显示环境复核为 unit 118 OK +1 skip、完整套件 139 OK +3 skip（GPU/window 门控）；红先：始终展开子树、展开后不重建窗口、程序化选择不展开祖先、expand 回调异常前未提交可见账本、隐藏 current 仍可 Enter/Space、同帧 reset 后新 delegate 读取旧 model_row、selection 回调异常后刷新抑制未恢复均先红后绿 |

**公共 API 闸门**：DataTable 作者协议与组件已是 experimental，九个数据视图头均位于正式
`widget/` 路径；`sdk_surface.md` 记录本次无 shim 的 include 迁移。公共 API 只承诺 `std::hash`
的容器语义，不承诺哈希数值跨进程/版本稳定。`item_host.hpp` 仍为 internal，不能出现在作者签名中。

**施工纪律（1A 起）**：每批先红先测试再实现；工作树保持未提交供维护者复核；本契约只随已证实的
实现进度更新状态，不把计划写成已实现。

### 9.14 验证预案

- 单测：TrackSolver 轨道数学；identity/hash；模型通知合并；令牌校验（含 release/no-RTTI）；
  delegate 生命周期/复用；矩形选择（replace/toggle/extend、单选/多选、跨排序身份稳定）；
  GridNavigation（上下左右/Home/End/PageUp/Down 保持列）；本地排序稳定性、外部排序请求事件；
  虚拟化窗口物化与滚动边界、表头键盘排序语义。
- 矩阵：主套件 + ASan/UBSan + no-RTTI + no-SQLite + 纯工具 + `release_check --ci`（每批）。
- 视觉：默认 delegate 的 token 解析与主题切换单测；Showcase 页面正文与双平台 golden 由维护者
  手写/审批（组件先在 showcase 验收）。
- 性能：虚拟化窗口物化计数断言（不依赖墙钟）；页面加载成本按 P4.8b 口径可选报告。

### 9.15 已定项（v3.1，原 §9.15 开放项关闭）

1. **`TableSelectionModel::apply(SelectionOp, CellId target, std::span<const CellId> extent)`**：
   矩形展开由视图负责；非空 extent 不含 target 抛 `invalid_argument`；身份有效性由 DataTable
   程序化入口校验（§9.6）。
2. **默认文本 delegate**：单行、省略号、`max_lines=1`，适配统一行高。
3. **ListView 第一版**：统一行高。
4. **外部排序**：`reactive::Event<SortRequest>` 为事实来源，同时提供 `set_on_sort_requested()`
   便捷入口（按 callback scope 生命周期守护）。

## 10. TreeView 契约（批 6，v1）

> 状态：2026-11-19 定稿（维护者决策）。`ITreeModel : IRowModel`；展开状态由视图持有；首版
> 统一行高 + 虚拟化 + 展开/折叠 + 选择 + 缩进，不做懒加载；复用 `IItemDelegate`，
> `ItemState` 增量 `depth`/`has_children`/`expanded`，框架绘制展开器。

### 10.1 树模型：`ITreeModel`

`IRowModel::row_count()/row_id()` 以**先序**枚举全部节点（含折叠子树）；`ITreeModel` 补充
结构查询：

- `parent(RowId) -> std::optional<RowId>`：根返回 `nullopt`；模型必须无环。
- `child_count(RowId)` / `child(RowId, index)`：子节点按模型顺序排列。
- `has_children(RowId)`：默认 `child_count > 0`（首批不做懒加载，模型可覆盖）。
- `depth(RowId)`：默认沿 `parent` 行走；模型可覆盖为 O(1)。**v1 的视图按递归层数计算深度
  （用于缩进与 `ItemState.depth`），不读取模型覆盖的 `depth()`**；该接口保留给作者侧查询与
  后续可选优化。

通知沿用 `IRowModel`：结构/行数变化用 `notify_reset()`；内容变化用
`notify_data_changed(RowRange)`（行号是模型的先序行号，不改变结构）。
`TypedTreeModelBase<Derived>` 提供事件存储与无 RTTI 类型令牌。

### 10.2 视图：`TreeView`

- **可见行**：根节点 + 已展开子树，按模型先序展开；折叠子树不物化。`row_count()` 是可见行数，
  `node_count()` 是模型全部节点数。
- **展开归属**：视图持有 `unordered_set<RowId>`；`expand/collapse/toggle_expanded/expand_all/
  collapse_all` 与无载荷 `expansion_changed()`；遍历期展开变化延迟到 `post_layout` 重建窗口。
- **程序化选择**：`select(RowId)` 未知身份返回 false；合法身份展开全部祖先使目标可见并滚动到该行。
- **指针**：行内容点击选择（ctrl 切换 / shift 沿可见行序扩展）；展开器 gutter 点击只切换展开。
- **键盘**：Up/Down/Home/End/PageUp/PageDown 移动；Right 展开或进入首子；Left 折叠或回到父；
  Space 切换选择；Enter 激活（仅初次按下）。
- **布局**：行内容从 `depth × indent_width + expander_gutter` 开始；框架在 gutter 绘制展开三角；
  `ItemState.depth/has_children/expanded` 供作者 delegate 使用（DataTable/ListView 恒为 0/false）。
- **虚拟化**：`UniformRowWindow` + `ItemHost`（`CellId{RowId, 空 ColumnId}`）只物化可见窗口；
  `ItemBinding::column == nullptr`。
- **主题**：`on_theme_changed` 重解析展开器颜色并刷新可见行 `theme_revision`；退出树释放 item
  scope，重入树完整 reset 重建。

### 10.3 非目标（v1）

懒加载子节点、变高行、水平滚动、多列树、拖放、树形无障碍 role（暂用 `Role::list`）、typeahead、
粘性/多选层次语义。后续按需增补，不改变现有接口语义。

### 10.4 验证

`tree-view` 21 用例/136 断言：折叠子树不物化、展开/折叠窗口、叶子拒绝、程序化 select 展开祖先、
指针选择与展开器点击、键盘导航、隐藏 current 不响应 Enter/Space、data_changed 与 delegate
替换复用/重建、遍历期 reset 后安全换 delegate、reset 保留/裁剪展开与选择、selection 回调
异常后的刷新状态恢复、`ItemState` 三个字段与主题 revision 刷新、宽根列表虚拟化、脱离树构建、
行高/缩进校验、typed model 令牌事务性拒绝、模型不可拷贝/移动、折叠后 shift 锚点回退。
红先：始终展开子树、展开后不重建窗口、程序化选择不展开祖先均先红后绿；本轮另验证
expand 回调抛出时可见账本提交顺序（2 断言红）、隐藏 current 的 Enter/Space 防护（2 断言红）、
同帧 reset 后 materialize 新 delegate（旧 `model_row` 越界并多创建 2 个旧窗口项）、
selection retain 回调抛出后刷新抑制标志恢复（1 断言红）。

## 11. 数据视图作者体验收口（2026-11-21）

针对 `playground/` 四组件数据工作台集成检查点暴露的高频摩擦，收口如下（不扩充二维行选/悬停等新契约）：

- **公开头路径收口**：将 9 个已标 `experimental` 的数据视图头（`data_identity.hpp`、
  `row_model.hpp`、`tree_model.hpp`、`item_delegate.hpp`、`header_delegate.hpp`、
  `data_table_column.hpp`、`table_selection_model.hpp`、`grid_navigation.hpp`、
  `data_table.hpp`）及对应实现从 `nandina/widget/internal/` 迁至 `nandina/widget/`，
  不保留 `internal/` 转发别名；`item_host` / `track_solver` / `uniform_row_window` 保持在 `internal/`。
- **默认文本单元格视觉**：`TextItemDelegate` 的实现迁入 `widget/item_delegate.cpp`，返回私有
  `TextItemCell : public Label`（保留 `cell_node()` 到 `Label*` 兼容与单节点开销），消费
  `ItemState::selected` / `current` 绘制主题语义选中背景（`ColorToken::accent` +
  `accent_foreground`）与当前格边框（`ColorToken::ring`），并在 `on_theme_changed` 重解析颜色。
- **`DataTable` 顶层事件对称性**：新增 `selection_changed()` / `set_on_selection_changed()`
  （转发 `selection_.changed()`）与 `sort_changed()` / `set_on_sort_changed()`（在 `set_sort`
  发生实际状态变化以及 `set_columns` 移除已排序列时发出）。两条事件路径都在完整外层操作期间
  以 `weak_from_this().lock()` 保活；程序化选择、指针/键盘输入、列/模型重建与 retain 回调可在
  同步通知中释放最后一个外部 owner 而不产生 use-after-free。
- **`ComponentTraits` 与目录同步**：在 `builtin_component_traits.hpp` 登记 `DataTable`、
  `ListView`、`TreeView`（支持通过 `controls.hpp` + `ui.make<...>()` 构造，参数与 `::create()`
  保持一致并直接透传 `BuildContext`），`showcase/component_catalog.hpp` 同步收录（公开组件数 43）。
- **验证**：`data-table-3b2` 9 用例/117 断言；其中 owner-release 覆盖直接选择、列 retain、
  模型 reset、`set_sort` 与 `set_columns` 清排序。删除 selection 外层保活时 ASan 在
  `Event<>::emit()` 报告 heap-use-after-free；恢复后 ASan 用例全绿。`data-public-api`
  4 用例/22 断言；header 独立包含与 `ui.make` 消费路径通过。
