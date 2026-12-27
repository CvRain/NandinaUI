# 10 · 编写可复用的自定义组件

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与结构提要；示例程序与正文由维护者补充后协作完善。

<!-- TODO: 导语：说明当内置 47 个组件无法满足特定视觉或领域交互（如仪表盘、棋盘画布、颜色拾取器）时，如何用正确的抽象层次封装可复用组件并无缝融入主题、DSL 与无障碍体系。 -->

## 你会学到

- 判断何时用纯组合函数封装，何时需要继承 `scene::NanControl` 编写底层控件
- 实现 `on_measure` / `on_layout` / `on_draw` / `on_input` 最小布局与绘制契约
- 让自定义控件响应 `ThemeManager` 亮暗切换、`DesignSystem` 语义色与 `reduced_motion` 偏好
- 通过特化 `widget::ComponentTraits<T>` 或 `BuildContext` 构造函数接入 `ui.make<T>()` 声明式 DSL
- 覆写 `semantics_properties()` 与 `on_semantics_action()` 补齐键盘焦点与无障碍支持

## 开始之前

- 建议先阅读：[使用布局系统组织界面](../getting_started/5_layout_system.md)、[用信号驱动界面更新](../getting_started/6_signal_system.md)
- 涉及组件：[`布局容器`](../components/layout_containers.md)、[`Surface`](../components/surface.md)、[`PointerArea` 与 `GestureArea`](../components/pointer_and_gesture_areas.md)
- 原理参考：[布局与尺寸模型](../references/layout_and_constraints.md)、[主题与样式](../references/theme_and_styling.md)、[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)

## 第一步：选型边界——组合函数 vs 继承 `NanControl`

- **优先组合函数（推荐 90% 业务场景）**：接收 `const widget::BuildContext& ui`（与状态/回调参数），返回 `widget::View` 或 `authoring::NodeBuilder<T>`，直接组合内置容器与控件；自动继承主题、焦点与无障碍。
- **继承 `scene::NanControl`（自定义绘制/特殊几何/高频帧更新）**：需要直接调用 `IRenderDevice` 图元（`draw_line`、`draw_arc`、`draw_rounded_rect` 等）、自定义命中判定（`contains_point`）或自定义测量规则时再下沉。

<!-- TODO: 补充一个小型对比清单或简单“组合函数”与“NanControl 子类”选择决策表。 -->

## 第二步：实现 `NanControl` 最小契约（测量、布局、绘制、输入）

- 布局与测量：
  - `on_measure(foundation::NanLayoutConstraints constraints)`：根据内容计算理想尺寸并夹取到约束区间；内容变化影响尺寸时调用 `mark_layout_dirty()`
  - `on_layout()`：根据当前 `size()` / `local_rect()` 放置内部子节点；纯视觉变化（悬停色、进度、透明）只调 `mark_paint_dirty()`
  - 若作为自定义容器，按需覆写 `child_axis_assignment(const NanControl&, bool)` 配合 `AnchorCanvas` 等嵌套布局
- 自绘与坐标变换：
  - `on_draw(render::DrawContext& ctx)`：通过 `ctx.world_transform()` 把 `local_rect()` 变换到世界坐标，乘上 `ctx.opacity()` 后调用 `ctx.device().draw_*`；需要裁剪子区域时使用 `ctx.clip()` RAII 守卫
- 输入与逐帧更新：
  - `on_input(scene::InputEvent& event)`：消费事件返回 `true`，否则返回 `false` 冒泡；需先于子节点拦截时覆写 `on_input_capture()`
  - 动画或计时器覆写 `on_process(float dt)`，并仅在活跃期调用 `request_next_frame()` 或 `request_wakeup_after_ms()`

<!-- TODO: 补充一个带自绘圆环/刻度或开关指示器的最小 NanControl 子类代码骨架。 -->

## 第三步：接入主题系统与减弱动效偏好

- 保存 `std::shared_ptr<const theme::DesignSystem>`（通过 `ThemeManager::design_system_shared()` 获取），避免在控件内按值拷贝整份 `DesignSystem`
- 覆写三个主题生命周期钩子：
  - `on_theme_changed(const theme::ThemeManager& manager)`：入树与外观/内容变更时刷新共享快照与初始 `reduced_motion()`，调用 `mark_paint_dirty()`（字号变化则 `mark_layout_dirty()`）
  - `on_theme_motion_changed(const theme::ThemeManager& manager)`：运行时 `reduced_motion()` 切换时立刻收敛/冻结自绘动画
  - `on_theme_context_removed()`：离树或脱离主题上下文时重置状态
- 优先消费语义色（如 `palette.primary`、`palette.surface`、`palette.border`、`palette.ring`），避免硬编码亮/暗固定色值

<!-- TODO: 补充 on_theme_changed / on_theme_motion_changed 钩子实现示例。 -->

## 第四步：接入 `ui.make<T>()` 与无障碍语义

- 两种接入 `BuildContext::make<T>()` 的方式：
  1. 为控件提供接收 `BuildContext` 的构造函数：`ui.make<MyWidget>(args...)` 自动为其分配独立 `ReactiveScope`，析构时先清订阅再删节点
  2. 在 `nandina::widget` 命名空间特化 `ComponentTraits<MyWidget>::make(const BuildContext& ui, ...)`，返回 `authoring::NodeBuilder<MyWidget>`，可自动注入 `ui.theme()`、`ui.resource_manager()` 或双向绑定 `Signal`
- 焦点与语义补齐：
  - 可交互控件覆写 `is_focusable()` 返回 `true`，绘制清晰焦点环（遵循 `focus_hint_requirement()`）
  - 覆写 `semantics_properties()` 填充 `semantics::Role`、标签、`semantics::State` 与声明的 `semantics::Action` 位掩码
  - 覆写 `on_semantics_action(const semantics::ActionRequest&)`：确保**声明的每个 `Action` 都能实际执行**，状态变更后调 `mark_semantics_dirty()`，回调中做好保活（owner-release 安全）

<!-- TODO: 补充 ComponentTraits<MyWidget> 特化与 semantics_properties / on_semantics_action 代码片段。 -->

## 完整示例

<!-- TODO: 提供一个完整可编译的小型自定义组件示例（如带键盘/语义支持与主题感知的环形评分条或色块选择器），并链接至 NandinaExample 对应工程。 -->

## 什么时候不要这样做

- **为了改颜色、圆角或边距去继承内置控件或重写 `NanControl`**：优先使用 `styles.toml`、组件配方规则或实例级覆写（见 [08 · 定制品牌主题](08_theming_and_branding.md)）。
- **在 `on_draw()` 里做布局计算、修改子节点结构或频繁分配字体/纹理**：绘制阶段应保持只读轻量，布局放到 `on_measure`/`on_layout`，资源加载交给 `TextureCache` 或 `on_ready`。
- **只在 `semantics_properties()` 里声明 `Action::activate` 却不覆写 `on_semantics_action()`**：会导致辅助技术触发激活无响应，务必保证声明与处理一一对应。

## 常见问题

- **Q：自定义组件内部用 `ui.signal` / `ui.effect` 绑定自身时，如何避免析构顺序出错？**
  A：<!-- TODO: 说明 `ui.make<T>()` 的 `make_scoped_component` 会先 `scope->clear()` 再 `delete node`，以及 `ui.bind()` 内部持有 `std::weak_ptr`。 -->
- **Q：自定义纯绘制覆盖层如何做到“看得见但点得穿”？**
  A：<!-- TODO: 说明覆写 `contains_point()` 返回 `false` 即可让指针命中测试透传到下层节点。 -->

## 延伸阅读

- 相关专题：[07 · 添加过渡动画并尊重减弱动效偏好](07_motion_and_reduced_motion.md)、[案例 2 · 连连看小游戏](case_link_game.md)
- 组件参考：[`Surface`](../components/surface.md)、[`PointerArea` 与 `GestureArea`](../components/pointer_and_gesture_areas.md)
- 原理参考：[布局与尺寸模型](../references/layout_and_constraints.md)、[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)
