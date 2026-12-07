# 浮层长列表滚动与高度的共享模型（契约 v2）

> 状态：**已完成并验收**（2026-12-07，2B-0…2B-5 及 playground 实测修复）。本文档保留为
> 2B 的契约与实现边界记录；批 2A（配方/度量小修）已提交 `38a4072`。
>
> 2026-12-06 维护者已拍板：无拖拽滚动条、wheel + 键盘漫游自动 reveal +
> PageUp/PageDown/Home/End、不做行虚拟化；`CommandPalette` 删除截断语义；先按锚点
> 上下可用空间决定 flip，再压到该侧可用高度，最后套可选上限。
>
> **v2 修订**：逐源码对照后补入 7 处架构边界（left/right 停靠、Popover 缓存失效、
> 子节点裁剪与命中坐标、CommandPalette 非 Popover 拓扑、父列表滚动时子菜单、
> wheel 传播/悬停、PageUp/Down 与 RovingFocus 冲突），并新增 Select 无选中态契约提案
> （§5.3，需锁定后才能开始 2B-5）。

## 1. 现状与问题

四个浮层列表各自重复“把全部行排出来”的布局，目前只在根节点上接受
`constraints.constrain(...)`，**没有任何内部滚动**：

- `SelectPopup`（`nandina/widget/select.cpp`）：`on_measure()` 用
  `options_.size() * min_height` 算总高；portal 路径用
  `measure_layout(Loose())` 测量，长列表直接超出屏幕。
- `MenuSurface`（`nandina/widget/dropdown_menu.cpp`）：条目高度逐行累加，返回的尺寸会被
  约束夹小，但 `on_layout()` 仍把所有行排到视口外；点击命中按未夹取的局部坐标计算。
- `ComboboxListSurface`（`nandina/widget/combobox.cpp`）与
  `CommandPaletteResultSurface`（`nandina/widget/command_palette.cpp`）是同一模式。
- `Popover`（`nandina/widget/popover.cpp`）的 surface 在 portal/overlay 路径按
  loose 尺寸定位；`internal::position_anchored_overlay` 只做翻转/夹取 x/y，
  不会给内容一个“可用高度”。
- `Popover::sync_portal()` 以 `(anchor, viewport, placement, alignment)` 作为缓存键；
  列表过滤结果变化、`set_max_list_height()` 变化时，高度变了但缓存键没变，会跳过重定位。

由此产生的边界问题必须一起解决，否则单加滚动仍会命中错行：

1. 面板高度没有上界 → 需要“可用高度 + 可选上限”。
2. 行高不等（separator、分组标题、shortcut 行）→ reveal 必须接受**任意行区间**，
   不能假设统一行高。
3. 鼠标命中坐标必须加 `scroll_offset`，且裁剪区外的行不能命中。
4. 子节点在 `on_draw()` 里 push 的 clip 在子节点绘制前就弹栈，裁不到子行；
   必须走控件自身的 child clip 机制。
5. 浮层在 overlay 层，wheel 不会自然冒泡到页面 ScrollView；必须明确消费策略。
6. RovingFocus 自己把 PageUp/PageDown 映射为首/尾，必须在其之前拦截。
7. 父列表滚动后，已打开的子菜单会悬空指向旧行。

## 2. 共享内部模型（无公共 API）

新增 internal 头 `nandina/widget/internal/popup_scroll.hpp`（分类 `internal`），
约 60–80 行纯数学，不依赖 scene/render：

```cpp
namespace nandina::widget::internal
{
    /// 浮层列表的滚动状态：只负责 offset 的夹取与 reveal，不负责行布局。
    class PopupScrollState {
    public:
        /// content_height / viewport_height 均为逻辑像素；非有限或负数按 0 处理。
        void set_metrics(float content_height, float viewport_height) noexcept;

        [[nodiscard]] auto offset() const noexcept -> float;
        [[nodiscard]] auto content_height() const noexcept -> float;
        [[nodiscard]] auto viewport_height() const noexcept -> float;

        /// 把 offset 加到 [0, max_offset] 内。调用方永远消费视口内 wheel（见 §4.1）。
        void scroll_by(float delta) noexcept;

        /// 让 [item_top, item_bottom) 落在视口内（优先贴边）。
        /// 单行高于视口时按 item_top 对齐，避免在行内抖动。
        auto reveal(float item_top, float item_bottom) noexcept -> bool;

        /// 打开/过滤变化时：重置 offset 到 0（调用方随后对目标行 reveal）。
        void reset() noexcept;
        [[nodiscard]] auto can_scroll_up() const noexcept -> bool;
        [[nodiscard]] auto can_scroll_down() const noexcept -> bool;

    private:
        float content_height_ = 0.0F;
        float viewport_height_ = 0.0F;
        float offset_ = 0.0F;
    };
}
```

- `reveal` 使用布局期缓存的内容坐标 `[top,bottom)`（见 §4.2），因此非等高行、
  分组标题、separator 都可用；无需行虚拟化，也不引入 `ListView` 的模型层。
- `can_scroll_up/down` 为后续画细线滚动提示预留，v1 不画滚动条。
- 视口高度由各 surface 的 `height()`/约束得到；content 高度是全部行的累计高度。
- **打开时不能写死** `reset()` + reveal 第 0 行：Select 已选第 40 项要直接滚到第 40
  项；Combobox 按 Up 打开时高亮末项要直接滚到底部；首个可聚焦项前面若有分组标题，
  传入的 reveal 上边界要从 0（标题顶）开始，不能只从首项 top 开始。

## 3. 高度、停靠侧与 flip 顺序

统一由 internal 纯函数计算（与 x/y 定位分开），输入：
`anchor`、`viewport`、`viewport_padding`、`gap`、首选 `placement`、`desired_height`
（内容高度）、`max_list_height`（默认 320，0 不限）。

```text
if max_list_height > 0: desired_height = min(desired_height, max_list_height)

竖直停靠（bottom / top）:
  below_available = max(kMinVisibleExtent, viewport.bottom - anchor.bottom - gap - padding)
  above_available = max(kMinVisibleExtent, anchor.top - viewport.top - gap - padding)
  if preferred_available >= desired_height:      side = preferred
  else if other_available > preferred_available: side = other
  else:                                          side = preferred
  available_height = 该侧可用高度

水平停靠（right / left，DropdownMenu 子菜单固定 right）:
  不做竖直翻转；available_height = max(kMinVisibleExtent, viewport.height - 2 * padding)
  宽度仍按 x 轴可用空间夹取；子菜单只滚动内容高度

surface_height = min(desired_height, available_height)
```

关键点：

- **先决定 flip、再夹高度**：不能先用首选侧剩余空间压扁面板，否则锚点靠近窗口底部时
  即使上方有充足空间也会被压成一条缝。
- **正下限保护**：`below/above_available` 贴边时可能 ≤ 0；必须夹到一个正的
  `kMinVisibleExtent`（例如 1 px 或一个最小行高），否则传给
  `position_anchored_overlay()` 会因 `overlay_size` 非正而抛异常。
- **避免二次翻转**：既然 §3 已经算出最终 `side`，调用
  `position_anchored_overlay()` 时必须传入该 `placement`，并在
  `AnchoredPositionOptions` 里设置 `flip = false`（仍保留 `shift` 做轴内夹取），
  否则 positioner 可能再次翻转，和刚算出的高度打架。
- `max_list_height`：所有菜单型组件统一 `set_max_list_height(float)`，默认 `320.0F`，
  `0` 表示不限；负数/非有限抛 `std::invalid_argument`。不引入新配方 token。
- `available_height < 最小可见行高` 时仍返回该侧（可能只显示半行）并允许滚动；
  不因空间过小拒绝打开。

### 3.1 Popover 缓存失效

`Popover::sync_portal()` 现在的短路条件只比较 anchor/viewport/placement/alignment。
以下变化必须让下一次 `sync_portal()` 重新测量/定位（新增内部失效标记）：
- 内容高度变化（Combobox 过滤、DropdownMenu `set_items`、滚动上限 `set_max_list_height`）；
- 面板内边距/内容切换（`set_content` 已走重建，但过滤走的是就地 `set_items`）。

建议：`Popover` 增加 `note_content_metrics_changed()`（internal 或 package-private 入口，
由菜单型组件调用），置 `content_metrics_dirty_`；`sync_portal()` 命中该标记时跳过短路，
重新执行 `position_surface()`。需要重建 FocusScope 的场景继续用既有
`refresh_portal()`；纯高度变化用轻量失效即可。

## 4. 交互与绘制契约

### 4.1 裁剪、命中与 wheel

- **子节点裁剪**：MenuSurface / ComboboxListSurface / CommandPaletteResultSurface 的
  行都是子 `NanControl`。在 `on_draw()` 里 push 的 `ctx.clip()` 会在子节点绘制前弹栈，
  根本裁不到子行；三者必须使用 `set_overflow(scene::ControlOverflow::clip)`
  （需要内缩 padding 时覆写 `_push_child_clip()` 返回内缩后的矩形）。只有无子节点的
  `SelectPopup` 才在 `on_draw()` 里手动 `ctx.clip()`（并可同时处理树内回退路径）。
- **内容坐标缓存**：layout 时缓存每行的内容坐标 `[top,bottom)`（或累计 offset 数组），
  `reveal()` 与命中共用；子节点只 `set_position(y - scroll_offset)` 平移。
- **命中**：先把指针约束到视口矩形；`viewport_rect.contains_point(local)` 为真后，
  用 `local.y - viewport_top + scroll_offset` 找行。**不要**在子节点坐标已经减过
  `scroll_offset` 之后再额外加 offset（会双重抵消）。
- **Select 树内回退**：无 OverlayHost 时 Select 直接绘制 popup，没有 portal 层；
  裁剪、offset、wheel 和命中必须与 portal 路径共用同一套数学（单元测试大量走回退）。
- **wheel 传播**：portal 模式下事件冒泡走 MenuSurface → PopoverSurface → FocusScope →
  DismissLayer → OverlayHost，不会到达底层内容区 ScrollView。因此约定：**指针在列表
  视口内时始终消费 wheel**（即使已到顶/到底），确定性更高，也不会在非 portal 路径
  意外带动背景滚动；视口外不消费。
- **滚动后的 hover**：wheel 改变行位置后，用当前 `screen_pos()` 重新计算 hover
  行（或直接清空 hover，等下一次 mouse_move 再恢复）；不能保留旧坐标的 hover 行。

### 4.2 键盘

- **PageUp/PageDown 必须在 `RovingFocus::handle_key()` 之前拦截**：RovingFocus 目前把
  page_up/page_down 固定映射为首/尾项。各弹层 surface 自行按内容区间计算整页跳转
  （跳过分隔符/标题、不环绕），调用 `set_active_index()` + `reset_typeahead()` +
  `reveal()`；RovingFocus 原单测保持不变。
- Up/Down/Home/End/typeahead 仍走 RovingFocus，移动 active 后立即对该行 reveal；
  滚动发生在同一帧内，避免“高亮在视口外仍可激活”。
- PageUp/PageDown 步长 `max(1 行高, viewport_height - 行高)`，同步 active 索引
  （移动焦点，不是只滚内容）。
- 打开时按组件语义选择初始 active（Select 已选项、Combobox Up 打开时的末项、
  DropdownMenu 首/末项），然后 reveal 该行；不是统一 reveal 第 0 行。

### 4.3 绘制

- 用控件 child clip 裁剪视口内容；面板自身背景/边框仍由面板绘制（滚动只裁剪行内容）。
- 不画独立滚动条；不做行虚拟化。
- 行位置变化标 `paint | semantics`（若语义 bounds 需要更新）；视口/内容高度变化或
  flip 时标 `layout`。

### 4.4 父列表滚动与子菜单

现有 DropdownMenu 的 `submenu_` 未入树、锚在父行上；父列表滚动后子菜单会悬空指错行
甚至指向视口外。约定：**父列表滚动时立即关闭当前打开的子菜单**（最简，符合
GTK/Qt/浏览器惯例），并清理 `submenu_parent_id_`。

### 4.5 hover 与 active 的耦合口径（按组件写实）

- `DropdownMenu` / `Combobox` / `CommandPalette`：保留现有“hover 行同步
  `active_index`”的行为（已有 hover + Enter 激活回归）；滚动或鼠标移动后重算 hover
  时，同步更新 active 并让 hover 行进入视口。
- `Select`：选项 hover **只改变悬停高亮**，不调用 `preview_selected_index()`、
  不触发 `selection_changed`；active/预览仍只由打开时的已提交项、键盘漫游和点击决定。
  hover 高亮色走 `SelectRecipe::option_hover_fill`，与选中高亮分离。

## 5. 公共 API 变更（experimental，随 2B 落地）

### 5.1 菜单族通用

- `Select` / `DropdownMenu` / `ContextMenu` / `Combobox` / `CommandPalette`：
  统一 `set_max_list_height(float)` / `max_list_height()`，默认 `320.0F`，`0` 不限；
  负数/非有限抛 `std::invalid_argument`。
- `ContextMenu` 委托给内部 DropdownMenu；构建器补全（`.on_select`/`.on_submenu`/
  `.on_close` 等）放 2C，不阻塞滚动。

### 5.2 CommandPalette

- **删除** `set_max_visible_results()` / `max_visible_results()` / `hidden_result_count()`；
  结果全量可达并滚动，改用像素级 `set_max_list_height()`。
- 它不是锚定 Popover：`CommandPaletteShell`（`top_offset_`）+ `CommandPalettePanel`
  （TextField + gap + ResultSurface）。高度预算必须显式扣除：
  `top_offset + bottom_margin + panel_padding * 2 + query_height + gap`；
  `CommandPaletteResultSurface::on_input()` 目前只处理 `mouse_button`，需要补
  `mouse_wheel`（以及按需 `mouse_move` 的 hover）。

### 5.3 Select：placeholder 与无选中态契约（需锁定）

当前 `Select::selected_index_` 是非空 `int`，`set_options()` 会强制夹到
`[0, size-1]`，没有“无选中”表示。2B-5 前建议锁定以下契约：

- 内部选择改为 `std::optional<std::size_t>`（或等价的 `int = -1` 哨兵，但对外保持
  `int selected_index()` 的兼容形态）。
- 新增 `set_placeholder(std::string)` / `placeholder()`；无选中时触发字段显示
  placeholder（样式来自 `SelectRecipe::placeholder`，默认 `muted_foreground`），
  无障碍 `label = placeholder`、`value` 为空。
- 新增 `clear_selection()`（静默，不触发 `selection_changed`，关闭/取消打开态预览）；
  `has_selection()` 查询。
- `selected_index()` 在无选中时返回 `-1`（文档明确）；`set_selected_index(int)`
  接受 `-1` 表示清空，其他值钳制到 `[0,size-1]`；`selected_label()` 无选中返回空。
- **构造默认保留首项选中**（现有行为不变，避免破坏所有测试/示例）；需要 placeholder
  的作者构造后调用 `clear_selection()`。
- `set_options()`：无选中保持无选中；有选中则钳制；选项清空强制无选中。
- 打开无选中态时：弹出列表不高亮任何已提交项，预览高亮第一项；Esc/点击外部恢复
  无选中；Enter/点击条目提交并只发一次事件。
- `SelectVisualState` 改为位掩码：`normal = 0`、`focused = 1<<0`、`disabled = 1<<1`、
  `hovered = 1<<2`、`pressed = 1<<3`；补 `operator|` / `has_select_state()`，
  `resolve_select()` 从相等比较改为位匹配；默认规则补 hover/pressed 触发态。
- `SelectRecipe` 增加 `placeholder` 文本样式与 `option_hover_fill`；
  `SelectRecipeRule` 增加 `placeholder_color` / `option_hover_fill` 字段（四处同步）。
- 选项 hover 高亮与键盘预览分离：hover 只改高亮，不触发 `selection_changed`；
  `open_committed_index_` 仍保存打开前已提交值（`nullopt` 表示无选中）。
- disabled 时 placeholder 仍需可见但不可交互；`semantics::State.disabled` 照旧。

以上契约需维护者确认（尤其 `selected_index() == -1` 的兼容形态与构造函数默认值），
确认后写入 `docs/components/select.md` 与 `sdk_surface.md` 再实现。

## 6. 逐组件接入顺序

1. **2B-0**：`internal::PopupScrollState` + 高度/停靠侧纯函数 + 单测（无 UI）。
2. **2B-1 DropdownMenu**：`MenuSurface` 支持 offset/裁剪/命中/reveal/wheel；
   Popover surface 接受高度上界并支持 `note_content_metrics_changed()`；
   子菜单随父滚动关闭；键盘/typeahead 回归。
3. **2B-2 ContextMenu**：透传上限；验证指针位置翻转、left/right 子菜单不翻转；
   构建器补全放 2C。
4. **2B-3 Combobox**：filtered list surface 复用模型；`refresh_filter()` 后
   `reset` + 首个匹配 reveal + Popover 失效；不改变现有 Popover 组合。
5. **2B-4 CommandPalette**：删除截断 API；结果 surface 滚动；Shell 高度预算扣减；
   根 `activate` 仍只对可见高亮条目生效。
6. **2B-5 Select**：先锁定 §5.3 契约，再实现 placeholder、hover/pressed 触发态、
   选项 hover 高亮、popup 滚动、上限、命中/预览语义；树内回退路径同步。

每个子步都独立可测；2B-1 合并前不合并后续组件，避免同时改多个浮层生命周期。

## 7. 测试计划

**纯数学单测（2B-0）**

- offset 夹取：内容短于视口、恰好相等、长于视口；负 delta/超界 delta。
- reveal：行完全在上方/下方/部分可见；非等高行；视口底边恰好等于行底；
  单行高于视口按 top 对齐；首项前有分组标题时 reveal 上边界从 0 开始。
- 高度/停靠侧：首选侧装不下、另一侧更大 → 选另一侧；两侧都装得下首选；
  below/above ≤ 0 时正下限保护；left/right 不做竖直翻转、可用高度为
  `viewport.height - 2 * padding`；`max_list_height` 320/0/非法值。

**组件测试（2B-1…5）**

- 长列表（≥ 50 项，含 separator/分组标题）：打开后面板高度 ≤ 可用高度且 ≤ 320；
  内容超出时 offset=0、末项需滚动可达。
- wheel：在列表视口内滚动 → offset 变化且事件始终被消费；到顶/到底后仍然消费；
  视口外不消费。
- 键盘：Down 到最后一项、PageUp/PageDown/End、Home、typeahead 跳转后高亮行都在
  视口内；PageUp/Down 不受 RovingFocus 首/尾映射影响。
- 指针：滚动后点击视口内某行命中正确 id；点击视口外（被裁剪）区域不命中；
  滚动后 hover 行按新坐标重算（不保留旧 hover）。
- flip：锚点靠近窗口底部、下方空间 < 内容高度但上方充足 → 面板向上展开，
  高度按上方空间计算而不是被下方 40 px 压扁；上下都不足时选较大一侧；
  传入 positioner 的 placement 与计算侧一致且 `flip=false`。
- left/right（DropdownMenu 子菜单）：不翻转、可用高度为视口高 - 2*padding。
- 上限：`set_max_list_height(120)` → 面板实际高度 ≤ 120；`0` 恢复只受可用空间限制；
  `set_max_list_height` 与 Combobox 过滤后 Popover 位置/高度同步更新（缓存失效）。
- CommandPalette：删除截断 API 后编译失败点清零；长列表全量可达；
  Shell 预算扣除 query/gap/padding/top_offset；mouse_wheel 可滚。
- Select（契约锁定后）：placeholder 显示、无选中 ↔ 提交、打开已选第 40 项直接滚到
  第 40 项、Esc 恢复无选中、hover 不触发选择、树内回退滚动/命中、disabled placeholder。

**回归/视觉**

- 菜单关闭态的既有页面 golden 应 0 差异（page probe 不打开浮层）；本批不新增页面
  golden，浮层视觉验收留到阶段 2 的 showcase 重写与人工审批。
- `release_check --ci`、主套件、ASan/no-RTTI/no-SQLite/tools 全套通过；SDF/CPU
  双路径在新视觉变化时人工审批。

## 8. 风险与边界

- `Popover` 是 Tooltip/HoverCard 等共用组件；高度上界与失效标记只以**可选配置**接入，
  默认行为（不限、按内容）不变，避免影响非菜单浮层。
- 菜单生命周期（portal open/close、焦点作用域、子菜单链）比列表布局更脆弱；
  每个子步先跑既有菜单测试再改。
- `set_overflow(clip)` 的裁剪矩形是整控件矩形；若行内容需要内缩 padding，必须覆写
  `_push_child_clip()`，不能只在 `on_draw()` 里临时 push。
- 仍不做：行虚拟化、子菜单 hover 延时/safe-polygon、打开/关闭动画、
  `MenuItem::icon` 渲染、菜单专用 `semantics::Role`（批 3 范围）。
- `max_list_height` 默认 320 px 是产品取舍；如后续主题需要按密度调整，再评估是否
  升格为配方度量（本草案不新增 token）。

## 9. 已拍板决定（v1 的 §9 已关闭）

- 命名：全族统一 `set_max_list_height(float)`（含 Select），默认 `320.0F`，0 不限，
  非法值抛 `std::invalid_argument`。
- wheel：在列表视口内**始终消费**；视口外不消费。
- PageUp/PageDown：`max(1 行高, viewport - 行高)` 步长，同步 active 索引，
  必须在 RovingFocus 之前拦截。
- Select 使用同名 setter；无选中态契约见 §5.3，需在 2B-5 前确认。
