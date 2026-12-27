# 源码 SDK 的公共表面：头文件分类与门禁

> **状态：政策、三档分类（230 = 178 public + 22 experimental + 30 internal）与 `public ↛ experimental/internal` 符号泄露硬门禁已于阶段 1 批 1/批 3 全部落地（2026-12-07；2026-12-20 新增 1 个 internal 头 `text/detail/windows_font_backend.hpp`；2026-12-27 新增 1 个 internal 头 `widget/internal/scrollbar_overlay.hpp`）。** 本文回答两件事：哪些头文件算**对外契约**、
> 用什么机制保证这件事不被静默破坏。它不改变 [构建系统与 Modules 范围](build_system_scope.md)
> 里"CMake package 暂缓"的结论，也不改变 D7（已归档于 git 历史）
> 的图片解码归属。

## 1. 两个必须分开的概念

| 概念 | 说明 | 谁使用 |
| --- | --- | --- |
| **构建闭包**（collection） | 编译框架与工具所需的全部源文件；当前由 `tools/sdk_bundle.py` 用 `git ls-files --recurse-submodules` 收集 | 构建、SDK 打包 |
| **公共表面**（surface） | 允许下游直接包含、并按等级承诺稳定性的头文件清单 | 应用开发者、文档、未来的安装式 SDK |

**"SDK 里带着这个文件"不等于"它是公共 API"。** 源码 SDK 要从源码构建框架和工具，内部头也可能是
构建所必需的；不能用一张"公共头白名单"去过滤掉其余文件，那会把构建闭包一起删掉。两者关联，
但不是一个过滤器。

## 2. 三档分类

2026-12-27 批 A 桌面文本编辑补全与原生覆盖式滚动条（非破坏性源码增量；新增 1 个 `internal` 头文件 `widget/internal/scrollbar_overlay.hpp`，总计 230 = 178 public / 22 experimental / 30 internal）：

- public `widget/primitives/editable_text.hpp`、`widget/text_field.hpp`、`widget/text_area.hpp`、`widget/authoring.hpp`：
  - `EditableText` 补齐按词/行选区与编辑原语（`word_range_at()`、`line_range_at()`、`select_word_at()`、`select_line_at()`、`move_caret_word()`、`move_caret_to_document_edge()`、`erase_word_before_caret()`、`erase_word_after_caret()`），支持 `Ctrl+Left/Right`（含 `Shift` 扩展）、`Ctrl+Backspace/Delete`、`Ctrl+Home/End`（含 `Shift`），并在密码掩码模式禁止 `copy`/`cut` 且将整段密码视为单一不透明词块。
  - `TextField` / `TextArea` 补齐双击选词、三击选行、拖拽自动滚动，以及内置惰性右键 / `Menu` / `Shift+F10` 编辑菜单（`set_context_menu_enabled()` / `context_menu_enabled()` / `is_context_menu_open()`，构建器 `.context_menu_enabled(bool)`）。
- public `scene/node.hpp`、`scene/control.hpp`、`theme/visual_state.hpp`、`theme/design_system.hpp`、`widget/{scroll_view,list_view,data_table,tree_view,text_area,authoring}.hpp` 与 internal `widget/internal/scrollbar_overlay.hpp`：
  - `NanNode` 新增 `virtual void on_draw_overlay(render::DrawContext&)` 覆盖层绘制钩子（在子裁剪弹出后、仍处于节点世界变换与透明度内执行）；`scene::ScrollbarVisibility { automatic, always, hidden }`；`theme::ScrollbarVisualState { normal, hovered, pressed }`；`DesignSystem::components.scrollbar` 补齐 `ScrollbarMetrics` / `ScrollbarRecipe` / `ScrollbarRecipeRule` / `ResolvedScrollbarStyle` / `default_scrollbar_recipe()` / `resolve_scrollbar()` / `apply_rule()`。
  - `ScrollView`、`ListView`、`DataTable`（限定在 sticky 表头下方的 body 视口）、`TreeView`、`TextArea` 统一接入覆盖式滚动条（`set_scrollbar_visibility()` / `scrollbar_visibility()`、捕获阶段滑块拖拽与轨道翻页点击、悬停/按压视觉反馈、构建器 `.scrollbar_visibility(...)`）；`ScrollView` 同步补齐 `PageUp`/`PageDown`/`Home`/`End`/方向键冒泡滚动。

2026-12-27 P0 稳定性与发布打包收口（非破坏性源码增量，无新增头文件，维持 229 = 178 public / 22 experimental / 29 internal）：

- public `render/render_device.hpp`、`render/texture_cache.hpp`、experimental `text/glyph_atlas.hpp`：`IRenderDevice` 新增非虚 `lifetime_token()` 与 `invalidate_resources()`；`SdlRenderDevice::~SdlRenderDevice()` 在析构时先失效令牌再释放残留 `SDL_Texture*`；`CachedTexture` 与 `GlyphAtlasTexture` 析构前检查设备存活令牌，彻底消除控件或纹理句柄晚于 `NanWindow::close()` 析构导致的 UAF。
- public `widget/primitives/text.hpp`：`primitives::Text` 新增 `clear_font_context() noexcept` 并在 `on_exit_tree()` 自动解绑窗口级 `FontContext*` 与非显式管线；`Select`/`Tabs`/`Breadcrumb`/`Pagination` 在 `on_exit_tree()` 同步清理缓存的 `FontContext*` / 默认管线。
- public `app/ui_dispatcher.hpp`：`UiDispatcher` 新增多窗口安全的 `WakeCallbackId`、`add_wake_callback()` 与 `remove_wake_callback()`（保留 `set_wake_callback()` 兼容）；`NanWindow::open()`/`close()` 改按令牌注册注销，并修复 `FrameMode::on_demand` 下定时休眠被输入提前唤醒时的双重 `process()` 与 `frame_dt = 0.0F` 问题。
- internal `app/detail/linux_clipboard.hpp`：`read_command_output()` / `write_command_input()` 新增默认 500 ms 超时与 16 MiB 字节上限（`poll` + 非阻塞管道 + 超时 `SIGKILL` 回收），消除 Wayland 剪贴板在 UI 线程无限阻塞的风险。
- 构建与打包：`tools/sdk_bundle.py` 排除 `docs/`、`tests/`、`showcase/`、`probe/`、`stories/` 与测试专用 `subprojects/Catch2`；`meson.build` 将 `showcase/meson.build` 目标变量更名为 `showcase_exe` 并补齐 `windows-runtime-dlls` 的目录覆盖依赖。

2026-12-27 文本输入会话更新（无新增头文件）

- public `scene/node.hpp` 新增受保护方法 `NanNode::notify_text_input_config_changed()`。
  自定义编辑节点可在只读状态、输入用途或多行设置变化后通知场景树。焦点保持不变，
  新配置通过现有会话协议生效，平台服务接口不变。

2026-12-21 `RadioGroup` 互斥修复、资源包可重定位与默认按需重绘/低功耗 GPU（非破坏性增量，无新增头文件，维持 229 = 178 public / 22 experimental / 29 internal）：

- public `widget/radio_button.hpp`、`widget/radio_group.hpp`：`RadioButton::set_checked()` 与 `set_group()` / `RadioGroup::register_radio()` 严格维护组内单选互斥不变量，修复 `.checked(true)` 初始化后首次点选第二项出现双选的问题。
- 构建与资源运行时：`tools/nanres_build_helper.py` 在 `resource-location.json` 写入相对 `"package_root": "."`（不再硬编码构建机绝对路径）；`NanApplication` 按元数据目录解析相对 `package_root`，并在旧版/失效绝对路径不存在时自动回落挂载同目录 `resources.db`。
- public `app/window_config.hpp`、`app/platform_window.hpp`、`app/nan_window.hpp`、`app/ui_dispatcher.hpp`：新增 `FrameMode::{on_demand, continuous}`（默认 `on_demand`）、`GpuPowerPreference::{low_power, high_performance}`（默认 `low_power`，SDL3 启用 `SDL_PROP_GPU_DEVICE_CREATE_PREFERLOWPOWER_BOOLEAN`）、`WindowConfig::{frame_mode, gpu_power}`、`NanWindow::{wait_if_idle, is_idle}`、`UiDispatcher::set_wake_callback()` 与 `IPlatformWindow::{wait_events, wake_event_loop, consume_redraw_request}`（均带安全默认空实现）。
- public `scene/scene_tree.hpp`、`scene/node.hpp`、`render/texture_cache.hpp`、`widget/roving_focus.hpp`、`widget/primitives/editable_text.hpp`：新增场景树按需帧调度接口（`mark_paint_dirty`/`needs_paint`/`begin_frame_schedule`/`request_next_frame`/`request_wakeup_after_ms`/`needs_continuous_frame`/`next_wakeup_ms`）、`TextureCache::has_pending_uploads()`、`RovingFocus::remaining_typeahead_ms()` 与 `EditableText::ms_until_next_caret_blink()`，覆盖全部持续动效、稀疏定时、物理步进与跨线程异步唤醒。

2026-12-20 Windows 系统默认字体发现与子模块清零（公开 API 零变更；新增 1 个 `internal` 头文件，总计 229 = 178 public / 22 experimental / 29 internal）：

- internal `text/detail/windows_font_backend.hpp`：提供 `IWindowsFontBackend`、`query_windows_font_env_hint()` 与
  `register_windows_system_default_fonts_with_backend()`，在 `_WIN32` 上动态加载 `dwrite.dll` 并通过
  `SPI_GETNONCLIENTMETRICS` 发现 Windows 默认 UI 与等宽字体，同时允许非 Windows 平台用假后端做确定性单测；
  头文件不暴露 `<windows.h>`/`<dwrite.h>`。详见 [排版尺度与单位 §9](typography_scale.md)。
- 移除未被引用的 `subprojects/caskaydia-cove` Git 子模块与 `.gitmodules`（仓库现为 0 子模块）；内置 250 KB
  兜底字体 `nandina/assets/default_font/default-ui.ttf` 与 `licenses/fonts/caskaydia-cove` 保持不变。

2026-12-13 L2 动效组合、组内弹簧/关键帧与 Popover 过渡（PR #38，非破坏性源码 API 增量，头文件维持 228 = 178 public / 22 experimental / 28 internal）：

- public `scene/animation_{clip,group,host}.hpp`、`scene/property_endpoint.hpp`、`scene/node_presentation.hpp`
  支持浮点 Spring clip 与同树跨节点组合。参与者离树、属性冲突或减少动效时完成整组。
- public `widget/animation_authoring.hpp` 支持 `to(visual::opacity, target, motion::spring(...))`
  和 `keyframes(path, frames)`。关键帧适用于 opacity、translate、scale，声明时校验，播放时从首帧开始。
  详见 [L2 组合调度](node_presentation.md)。
- public `widget/popover.hpp` 和 `widget/authoring.hpp` 新增 `Popover::set_transition_duration(float)`、
  `transition_duration()` 与构建器 `.transition_duration(seconds)`。默认零秒保持同步，减少动效时立即完成。

2026-12-13 physics2d 刚体动力学、空间查询与关节生命周期（PR #35，experimental `physics2d/physics_world2d.hpp`，非破坏性源码 API 增量，头文件维持 228 = 178 public / 22 experimental / 28 internal）：

- `PhysicsBodyDef` 末尾追加 `linear_damping = 0`、`angular_damping = 0`、`gravity_scale = 1`。
  `PhysicsBody2D` 新增 `mass()`、`angular_velocity()` / `set_angular_velocity()`、`gravity_scale()` / `set_gravity_scale()`、
  `set_linear_damping()`、`set_angular_damping()`。阻尼非负，重力倍率可负。质量用 kg，密度沿用 kg/m²，角速度用 rad/s。
- `apply_force`、`apply_linear_impulse` 的作用点为世界像素坐标，向量方向与场景轴一致，单位分别为 kg·px/s²、kg·px/s。
  两者的 `_to_center` 版本作用于质心。`apply_torque`、`apply_angular_impulse` 分别用 kg·px²/s²、kg·px²/s。
  线性量除以 `pixels_per_meter`，力矩、角冲量和马达最大力矩除以其平方。默认 `wake = true`。冲量立即改变速度，持续施力需每个固定步重新施加。
- `PhysicsWorld2D::query_aabb` 按当前姿态下的几何包围盒查询，`query_point` 按实际形状判定，均返回形状共享句柄。
  `raycast_closest` 返回可选的 `PhysicsRaycastHit`，`raycast_all` 按 `fraction` 升序返回全部命中。线段忽略起点重叠，
  命中含 `shape`、世界像素 `point`、单位法线 `normal`、线段比例 `fraction`。四项查询包含传感器，`PhysicsQueryFilter`
  默认 `category = 1`、`mask` 全开，查询与形状的类别均须命中对方掩码。非正宽高、非有限坐标和零长度射线抛 `std::invalid_argument`。
- `create_distance_joint` 接受两刚体、两个世界像素锚点和 `PhysicsDistanceJointDef`（默认静长取锚距，须大于零。可设弹簧频率、阻尼比，单独指定最短或最长距离即可限长）。
  `create_revolute_joint` / `create_weld_joint` 接受两刚体、一个世界像素锚点和对应的 `PhysicsRevoluteJointDef` / `PhysicsWeldJointDef`。
  创建时的相对角为零位，转轴限位范围为 [−0.99π, 0.99π] 弧度，马达速度用 rad/s，焊接可分别配置线性和角向频率及阻尼比。默认不碰撞。
  世界持有 `PhysicsJoint2D`，提供 `joint_count()` 和 `destroy_joint()`。句柄可查 `valid()`、`type()`（`PhysicsJointType::{distance,revolute,weld}`）、
  `body_a()`、`body_b()` 和 `collide_connected()`。步进中销毁延迟到本次 `step` 结束，销毁任一刚体或世界会使关联句柄失效并清空两端指针。
  新接口拒绝非有限数值和非法范围（`std::invalid_argument`），访问已失效的物理状态抛 `std::logic_error`。Box2D 类型仍限于实现文件。

2026-12-13 `AlertDialog` 描述行数、溢出策略与面板宽度覆盖（PR #34，源码兼容增量，无新增头文件，维持 228 = 178 public / 22 experimental / 28 internal）：

- `theme/visual_state.hpp`、`theme/design_system.hpp` 扩展共享 `DialogRecipe`、`DialogRecipeRule` 和
  `ResolvedDialogStyle`。描述默认 4 行、`DialogDescriptionOverflow::clip`，行数 0 表示不限。
- `widget/alert_dialog.hpp` 与 `widget/authoring.hpp` 新增描述行数、溢出、面板目标宽度和宽度上限的实例设置与 builder 简写。
  清除实例覆盖后恢复配方值。参见 [AlertDialog 配方与布局](../components/alert_dialog.md#配方与布局)。

2026-12-13 Foundation 边界修复（PR #33，公开签名、默认值和头文件总数不变，非法动效输入的校验收紧）：

- `utf8` 在有效码点内部按所在码点定位，畸形字节各占一个边界。`parse_json` 将数字溢出和原始 NUL 作为解析错误返回，保留转义的 `\u0000`。
- `NanRect` 仅在双方有正面积且重叠时返回交集，退化矩形可绕锚点缩放。`NanPoint` 归一化避免平方溢出或下溢。`NanTransform2D` 求逆保留倒数可表示的微小缩放，零缩放轴仍返回零。
- `NanColor` 将舍入到 360° 的色相归零，扩大极端 OKLab 分量转 sRGB 时的中间计算范围，色度超出浮点范围时保留色相并饱和到最大有限值。
- 算术 `Tween` 插值避免端点相减溢出。`Spring` 位置和目标、`Keyframes` 时间必须有限，误用抛出 `std::invalid_argument`。属性重设目标与结束语义见[节点表现契约](node_presentation.md)。

2026-12-13 单选组前缀导航、子菜单轨迹保护与列表交互态（PR #32，非破坏性源码增量，无新增头文件，头文件分类维持 228 = 178 public / 22 experimental / 28 internal）：

- public `widget/radio_group.hpp` 与 `widget/radio_button.hpp`：`RadioGroup` 继承 `std::enable_shared_from_this<RadioGroup>`（保证回调释放宿主安全），在 `sync_focus()` 接入成员 `label()`，新增 `handle_text(RadioButton*, const scene::TextInputEvent&)`、`handle_text(std::string_view)`、`advance_time(float)` 与 `typeahead_buffer()`；`RadioButton` 在 `on_input` 转发文本输入、焦点移出整组时清空缓冲，并覆写 `on_process(float)` 由持焦点成员推进组内 typeahead 缓冲超时。
- public `widget/dropdown_menu.hpp`：子菜单已打开时新增安全三角（safe-polygon）轨迹保护与 `on_process(dt)` 驱动的 280 ms 宽限计时，斜向经过相邻项时暂缓切换/关闭，离开安全三角、反向移离、超时或点击条目立即落地；无公开签名变更。
- public `widget/list_view.hpp`：新增 `set_disabled(bool)` / `disabled()`（默认 `false`，自动接入 `NodeBuilder::disabled(bool)` 简写），追踪指针移动/离开并按受影响行向 delegate 传入 `ItemState::hovered` / `enabled`（不引发节点重建，离开/滚动脱离/模型重置/禁用时清理），禁用态拒绝指针/键盘/滚轮/语义激活交互、清理 hover/focus 并在根 `list` 与行 `list_item` 同步 `state.disabled = true` 及清空 `actions`；内置 `TextItemDelegate` 消费 `hovered`（`muted`）与 `enabled`（`muted_foreground` + `opacity_disabled`），默认非悬停启用态渲染零改动。

2026-12-13 资源运行时行为修复（PR #31，非破坏性，公开签名、默认值和头文件总数不变）：

- `DirectoryBackend` 区分重复 ID、重复 key 和别名冲突，`SQLiteBackend` 对全零记录 ID 返回
  `malformed_backend`。管理器移动后原对象的 `domain()` 返回空弱令牌。
- `TextureCache` 在后台解析前拒绝已换域的请求，跨帧上传时复用已加载的纹理，解码失败不消耗上传名额。
  详见[资源运行时契约 §8.16](resource_build_and_deployment.md#816-p22d-实施记录2026-10-24)。

2026-12-13 样式文档解析与应用修复（PR #28，C++ 签名及默认值不变，维持 228 = 178 public / 22 experimental / 28 internal）：

- public `theme/style_document.hpp` 对应的解析入口收紧 TOML 输入校验。曾被忽略或隐式转换的未知键、
  错误类型、越界字面量及未声明色阶引用会报错，旧配置需按诊断路径修正。
  `StyleDocument::apply` 提交独立规则快照，后续编辑仅在再次成功应用时生效。
  详见 [文件字段校验与规则快照](design_tokens.md#文件字段校验与规则快照2026-12-13)。

2026-12-13 文本测量与排版修复（PR #27，非破坏性，公开签名与默认值不变，头文件维持 228 = 178 public / 22 experimental / 28 internal）：

- `Text` / `Label` 与两个内置排版后端统一整行高度边界、硬换行和受约束尺寸，修正小数行高的缓存误命中及省略后超宽。详见[文本布局协议](text_pipeline.md)。
- HarfBuzz 仅对符合条件的 `wrap + clip` 签发宽度区间。字形图集修复当前行扩宽、局部上传和纹理重建重试，见[文本整形成本](text_shaping_cost.md) §11、§15。

2026-12-13 排列容器布局修复（PR #26，非破坏性，公开签名与默认值不变，仍为 228 个头文件，178 public / 22 experimental / 28 internal）：

- public `scene/control.hpp`、`widget/{layout,grid,scroll_view}.hpp` 的实现对齐非有限上界、
  Flex 分配与子项限制、Wrap 换行、Grid 等宽列与行内对齐、单子项占位及滚动视口约束。
  受影响的几何行为见[布局收敛与文本测量](layout_convergence_and_text_measurement.md) §12。

2026-12-13 Badge 语义变体（PR #25，原调用和指定类型的函数指针兼容，头文件分类维持 228 = 178 public / 22 experimental / 28 internal）：

- public `theme/visual_state.hpp`、`theme/design_system.hpp` 新增 `BadgeTone`、`BadgeTreatment`。
  `BadgeRecipeRule` 末尾追加可选选择器 `tone`、`treatment`，保留原位置聚合初始化。
  `resolve_badge` 保留两参数签名和默认外观，新增接受 `tone`、`treatment`（默认 `filled`）的重载。
  原类型的函数指针可直接赋值。用 `auto` 取重载函数地址时需显式指定签名。
- public `widget/badge.hpp`、`widget/authoring.hpp` 增量提供 `set_tone()` / `tone()`、
  `set_treatment()` / `treatment()` 与对应的 NodeBuilder 简写。规则与颜色映射见[设计令牌](design_tokens.md#badge-语义变体)。

2026-12-13 输入用途、复选框多行标签与头像多词缩写（PR #24，源码兼容的公开 API 增量，无新增头文件，维持 228 = 178 public / 22 experimental / 28 internal）：

- `TextArea::set_input_purpose(scene::TextInputPurpose)` / `input_purpose()` 读写内嵌编辑器的用途，默认 `text`。
  `NodeBuilder::input_purpose(...)` 适用于 `TextArea` 和 `TextField`。密码用途按字素簇掩码显示和已提交的语义值。
- `Checkbox::set_label_max_lines(int)` / `label_max_lines()` 与 `.label_max_lines(int)` 默认单行（1），
  0 不限行，负数按 0 处理。默认单行保留配方最小高度，多行模式按指示块与文本较高者测量，指示块对齐首行。
  多行标签按最终可用宽度折行。宽度为零时只测量和绘制指示块，语义标签保持完整。
- `AvatarInitials::{first, words}`、`Avatar::set_initials_mode(...)` / `initials_mode()` 与 `.initials_mode(...)`
  默认保留首码点，可选前两个词各取首字素簇。无障碍标签始终为完整名称。

2026-12-13 响应式重入与异常恢复（PR #23，非破坏性修复，公开签名与默认值不变，头文件维持 228 = 178 public / 22 experimental / 28 internal）：

- `reactive/` 的 effect 与 computed 支持回调内释放，作用域计数排除已释放节点。初始化时失去作用域、求值中释放或递归读取未完成的 computed 抛出 `std::logic_error`。batch 退出传播刷新异常，求值与刷新失败后可重新调度。
- Event 复用已注册的处理器，最后一个事件所有者销毁时停止分发并使订阅失效。Property 保持单次通知的值，目标在 Apply 中销毁时停止通知。详见[响应式内部模型](reactive_model.md)。

2026-12-12 1.0 前开发者体验收口（无新增头文件，头文件分类维持 228 = 178 public / 22 experimental / 28 internal）：

- public `widget/{button,checkbox,switch,toggle,badge,chip,radio_button,slider}.hpp` 与 `widget/builtin_component_traits.hpp`：
  为文本承载与表单组件统一补充空文本/空列表默认值，使 `T::create()` 与 `ui.make<T>()`（含 `TextField`/`TextArea`/`Avatar`/`Dialog`/`Alert`/`Tabs`/`Select` 与对应 `Signal` 重载）均支持无参构建；保留 `Collapsible`（非空触发文案）与 `AlertDialog`（非空描述）的无障碍不变量。
- public `app/application_config.hpp`、`app/nan_application.hpp`：`NanApplicationConfig::default_font_policy` 与 `NanApplication{}` 无参构造默认策略统一为 `DefaultFontPolicy::system`，最小窗口应用开箱即可加载桌面默认字体；确定性单测、`page_probe` 与 golden 基线显式指定 `DefaultFontPolicy::legacy_builtin`。
- public `app/nan_window.hpp`：移除公开的无参 `NanWindow::use_router()`（收口为私有 `create_router()`，内部 `NanApplication::run_page()` 改为走 `use_routes()`），窗口公开挂载面清晰收敛为 `set_content()` / `use_routes(Routes)` / `set_shell()`。
- public `widget/layout.hpp`：在 `Column`/`Row`/`Flex`/`Wrap`/`Stack` 补充 `.add()`（类型化、链式返回容器自身）与底层 `NanNode::add_child()`（通用场景树原语、返回子节点，同样触发布局脏标记）的分工说明与布局一致性回归测试。

2026-12-12 Tabs 单标签禁用与整标签命中（PR #22，非破坏性 API 增量，头文件维持 228 = 178 public / 22 experimental / 28 internal）：

- public `widget/tabs.hpp` 新增 `Tabs::set_tab_disabled(std::size_t, bool)` 与 `tab_disabled(std::size_t) const`，
  public `widget/authoring.hpp` 新增 `NodeBuilder::tab_disabled(index, bool)`。默认各项可用，`set_labels()` 清空单项禁用。
- 禁用保留选中值，程序化赋值和绑定可静默同步。用户激活拒绝禁用项，漫游跳过禁用项，全禁用时释放焦点。
  静默切换会停止旧指示条动画。单项文字与整栏禁用均在实例颜色覆盖前应用 `opacity_disabled`。
  标签命中区与语义边界覆盖两端内边距并平分相邻间距，跟随聚焦和禁用配方的度量变化，默认测量与绘制位置不变。

2026-12-12 Alert 关闭按钮与描述配方、Tooltip 四向定位与折行（PR #21，非破坏性增量，头文件仍为 228 = 178 public / 22 experimental / 28 internal）：

- public `theme/visual_state.hpp`、`theme/design_system.hpp`、`widget/alert.hpp`、`widget/authoring.hpp` 增量扩展。Alert 配方、规则和解析结果追加 `dismiss_focus_ring_color`、`description_max_lines`、`description_overflow`，默认 ring、4 行、裁剪。组件将 `theme::AlertDescriptionOverflow` 映射为 `text::TextOverflow`，保持模块依赖向下。新增 `set_dismiss_label()` / `dismiss_label()` 与构建器 `.dismiss_label()`，默认 `"Dismiss"`。
- public `widget/tooltip.hpp` 在 `Tooltip::Placement` 末尾增加 `left` / `right`，保留原类型和旧枚举值。新增 `set_bubble_max_width(float) -> Tooltip&` / `bubble_max_width() const -> float` 与构建器 `.bubble_max_width(float)`，限制含水平内边距的气泡外宽，默认 `0` 不限宽。新增 `set_max_lines(int)` / `max_lines()`，复用 `.max_lines(int)`，默认单行，气泡限宽时 `0` 表示不限行数。
- **非破坏性增量**。Tooltip 继承的 `NanControl::set_max_width` 与通用构建器 `.max_width(...)` 的 `float`、`scene::PercentLength` 重载均只约束触发区域布局，仍通过 `size_spec().max_width` 读取。气泡上限独立配置。

2026-12-12 无障碍集合元数据（PR #20，集合 API 为非破坏性增量，直接注册行为收紧，无新增头文件，维持 228 = 178 public / 22 experimental / 28 internal）：

- public `semantics/semantics.hpp` 新增可按值比较的 `semantics::CollectionInfo`，在
  `Properties` 末尾追加 `collection`。三个 `std::uint32_t` 字段 `level`、`pos_in_set`、
  `set_size` 默认均为 0（不适用或未知）。层级和位置从 1 开始。
  `CollectionInfo::from_index(index, count, level = 0)` 接收从 0 开始的下标、总数和可选的
  从 1 开始的层级。超出 `uint32_t` 范围的字段单独置 0，其他字段保留。
  `merge_descendants` 保留当前节点自己的集合信息。源码集成方应重新编译。
- `ListView` 按完整模型计数，`TreeView` 按同父兄弟计数并报告层级，`Tabs` 按标签顺序，
  `RadioButton` 按组内注册顺序。菜单按面板独立计数，`Combobox` 和 `CommandPalette`
  按过滤结果计数。禁用项参与计数，标题和分隔线跳过。语义角色、状态与动作保持原样。
- `RadioGroup::register_radio()` 只接受 `group()` 指向本组的按钮。原先直接注册独立按钮
  或跨组注册的调用需改用 `RadioButton::set_group()` 指定所属组。

2026-12-12 ProgressBar 不定长模式与 Switch 滑块过渡（PR #19，非破坏性源码增量，头文件维持 228 = 178 public / 22 experimental / 28 internal）：

- public `widget/progress_bar.hpp` 新增 `set_indeterminate(bool)` / `indeterminate()`，默认关闭，复用 `NodeBuilder::indeterminate(bool)`。不定长时保留数值、语义值为空，减弱动效时显示居中静态段。
- public `widget/switch.hpp` 保持原有状态和事件接口。挂载完成后切换时滑块与轨道几何、轨道填色同步过渡，减弱动效与进出树初始化立即到位。程序设置仍静默，`checked_changed` 发送 `on_change` 返回时的实际值。
- public `scene/node.hpp` 新增受保护查询 `NanNode::is_tree_ready() const noexcept`，自身与全部祖先已完成 `on_ready()` 且尚未开始离树时为真。
- public `theme/design_system.hpp` 在 ProgressBar 配方、规则与解析样式中增加 `indeterminate_segment_fraction`（默认 0.3）和 `indeterminate_period`（默认 1.6 秒），Switch 对应增加 `thumb_transition_duration`（默认 `motion_short_duration`，0.12 秒）。

2026-12-12 `Slider` 值格式化与滚轮调值（PR #18，非破坏性，头文件维持 228 = 178 public / 22 experimental / 28 internal）：

- public `widget/slider.hpp` 新增 `set_value_formatter(std::function<std::string(float)>)`、`set_value_suffix(std::string)`。
  默认保留 6 位有效数字的通用格式和空后缀。值标签、`value_label_text()` 与语义值共享文本，语义写入仍接收原始数字。
  格式化器和变更回调保留各自的捕获状态，重入时以最后一次文本更新为准。
- `set_wheel_enabled(bool)` / `wheel_enabled()` 默认关闭。启用后累积分数刻度，按步长索引调值，一次事件最多通知一次。禁用或沿滚动方向无法再调时向父级冒泡。
- public `widget/authoring.hpp` 增加 `.show_value_label(bool)`、`.value_formatter(...)`、`.value_suffix(...)`、`.wheel_enabled(bool)`。

2026-12-12 路由注册表与窗口路由入口收口（无新增头文件，头文件分类维持 228 = 178 public / 22 experimental / 28 internal）：

- public `app/nan_router.hpp`：移除对左值存在重载歧义的 `Routes::push_back()`，替换为可链式/增量调用的
  `Routes::add<PageT>(RouteOptions = {})`、`Routes::add(RouteEntry)` 与子表合并 `Routes::add(const Routes& / Routes&&)`（均返回 `Routes&`）；初始化列表构造 `Routes{ route<PageT>(...), ... }` 保持不变。旧 `push_back()` 不保留兼容别名。
- public `app/nan_window.hpp`：`NanWindow::use_router(Routes)` 更名为 `NanWindow::use_routes(Routes)`（返回 `NanRouter&`，消除单复数宾语歧义），旧 `use_router(Routes)` 不保留兼容别名。

2026-12-12 `DataTable` 整行/整列选择与订阅者异常同步修复（PR #17，`0ac3ab7`；无新增头文件）：

- public `widget/table_selection_model.hpp`、`widget/data_table.hpp`、`widget/builtin_component_traits.hpp`：
  `DataTable` 构造/`create()`/`ComponentTraits::make` 在 `SelectionMode` 后支持可选 `SelectionBehavior`（默认仍为 `cells`，新增 `rows`/`columns`），新增 `selection_behavior()`/`selected_rows()`/`selected_columns()` 投影；`sync_derived()` 修复选择订阅者抛异常导致渲染失步。

2026-12-12 样式与字体导入、IME 预编辑与探针修复（PR #16，`91ccfd7`）：

- `theme/detail/style_import.hpp` 归入 internal。应用层在主题校验通过后注册字体，
  让主题观察者能在回调中解析本次声明。独立调用 `StyleDocument::apply()` 仍只应用主题。
- 公开签名保持原样。头文件分类为 178 public、22 experimental、28 internal。

2026-12-10 输入框光标外观与空值插入符（本批，待审查）：
- public `widget/primitives/editable_text.hpp` 增量 `widget::CaretShape { bar, outline, block }`、
  `widget::CaretStyle { shape, blink, blink_interval }`、`EditableText::set_caret_style()` /
  `caret_style()` / `advance_caret_blink()`（返回 `bool` 表示可见性是否翻转）/ `caret_blink_visible()` /
  `set_reduced_motion()` / `draw_caret_at()`，以及 `TextCaretGeometry::width`（插入点右侧一个字素单元的
  宽度，供空心/实心方块使用）；覆写 `on_theme_changed()` / `on_theme_motion_changed()` /
  `on_theme_context_removed()` 响应减少动效。
  不新增头文件，header surface 保持 **227 = 178 public + 22 experimental + 27 internal**。
- public `widget/text_field.hpp` / `widget/text_area.hpp` 增量 `set_caret_style()` / `caret_style()`、
  `set_caret_shape()` / `caret_shape()`、`set_caret_blink()` / `caret_blink()`、
  `set_caret_blink_interval()` / `caret_blink_interval()`，并覆写 `on_process(dt)` /
  `on_theme_motion_changed()` / `on_theme_context_removed()` 驱动闪烁相位并尊重 `reduced_motion`。
- `widget/authoring.hpp`（NodeBuilder）增量 `.caret_style(...)` / `.caret_shape(...)` /
  `.caret_blink(...)` / `.caret_blink_interval(...)` 简写（按目标 setter 能力约束）。
- 行为契约：空值聚焦时即使显示 placeholder 也在内容起点绘制插入符（未聚焦不绘制）；`CaretShape::bar`
  竖线中心右移半个线宽占 `[x, x + thickness]`，配合内容裁剪左缘向下取整，确保空值、首字前（offset 0）与
  多行行首在整数和小数坐标下均不被裁剪；`TextField` 的 `outline`/`block` 行尾按实际宽度滚动，
  `TextArea` 软换行行尾把内容裁剪右缘扩到光标实际宽度；默认仍为 `CaretShape::bar` + 不闪烁，既有页面 golden 不变。

2026-12-10 Linux 系统默认 UI 字体发现（提交本批）：
- public `app/application_config.hpp` 增量 `DefaultFontPolicy { legacy_builtin, system }` 与
  `NanApplicationConfig::default_font_policy`；聚合构造默认 `legacy_builtin`（确定性、零系统查询），
  `for_process()` 默认 `system`。`NanApplication()` 无参构造仍为 `legacy_builtin`；`page_probe`
  与确定性测试显式固定 legacy，已有 26 条 Linux 页面 golden 不受宿主字体影响。
- experimental `text/system_fonts.hpp` 新增 `SystemFontHint` / `RegisteredSystemFonts` /
  `register_system_default_fonts()`；`text/font_family.hpp` 新增 `families/system-ui` /
  `families/system-mono` 键、`SystemFontPlan` 与事务性 `apply_system_font_plan()`。
- internal `app/detail/desktop_font_preferences.hpp` 分层读取 GNOME/GTK、KDE 与纯 WM 字体偏好；
  internal `text/detail/fontconfig_api.hpp` 以 `dlopen` 接入 Fontconfig、解析 GNOME/GTK/Qt 字体串、
  `FC_FILE`/`FC_INDEX` 与受控 fallback。不新增编译/链接依赖，Fontconfig 头缺失时内部最小 ABI
  兜底可独立编译，缺库/无字体时回退既有内嵌 + 目录 CJK 路径。
- header surface **227 = 178 public + 22 experimental + 27 internal**；无新增 public/experimental
  头，公开头不包含 Fontconfig / 字体引擎内部类型。契约与新行为见
  [排版尺度与单位](typography_scale.md) §9。

2026-12-08 v1.0 收口批 3B-2（提交本批）：`Tabs` / `ListView` / `TreeView` 子项语义收口与延迟 `add_child` 保序修复
（无新增头文件，无公共签名破坏性变更；header surface 保持 **225 = 178 public + 22 experimental + 25 internal**）：
- `Tabs`：根容器角色由 `Role::tab` 升级为 `Role::tab_list`（保留 `label`/`value`/`focus|increment|decrement|set_value`），为每个标签挂载非指针拦截的子 `Role::tab` 语义节点（独立边界、`selected`/`focused`/`disabled`、owner-release 安全 `Action::activate`）。
- `ItemHost`（internal）：新增可选 `ItemSemantics` 行包装槽 `SemanticSlot`（`contains_point()==false` 不拦截指针命中、维持显示序 child 顺序、不改变 `node_for()` / `row_node()` 返回值，`DataTable` 保持零额外节点）。
- `ListView` / `TreeView`：根容器补齐 `Action::focus` 与 `focus_enter`/`focus_leave` 语义刷新；可见行分别包装为 `Role::list_item`（`selected`/`focused`/`Action::activate`）与 `Role::tree_item`（`selected`/`focused`、分支行 `expanded` 与 `Action::increment`/`decrement` 展开收起），全部回调 owner-release 安全。至此 `semantics::Role` 全部 33 个枚举值均已接线，无未消费角色。
- `NanNode::add_child()` 修复延迟变更期间捕获过期 `children_.size()` 导致多次 `add_child()` 逆序插入的问题（改为 `insert_child(npos, ...)`）。

2026-12-07 v1.0 收口批 3：D6 文本/锚点契约冻结、核心语义角色冻结与 H1+ 字体解耦 / 1.0 `public` 升格
（破坏性 API 冻结，新增公开 opaque `text/font_context.hpp`、internal 桥接头 `app/detail/application_font_access.hpp` 与 `text/font_context_access.hpp`，2 个 SDF 渲染后端头降为 internal，核心公开闭集升格为 `public`；header surface **225 = 178 public + 22 experimental + 25 internal**）：
- **3A-1 / 3A-2（D6 文本换行/截断拆分与 `anchor_to` 重命名）**：
  - `text/text_layout.hpp`：将 `TextOverflow` 拆分为正交枚举 `TextWrap { no_wrap, wrap }` 与 `TextOverflow { clip, ellipsis }`（移除未使用的 `TextOverflow::scale`）；`TextStyle` 默认 `wrap = TextWrap::no_wrap`、`overflow = TextOverflow::ellipsis`、`max_lines = 0`（`0` 表示不限行数，`no_wrap` 下忽略 `max_lines` 恒为单行）；仓库内旧 `.overflow = TextOverflow::wrap` 调用点统一迁移为 `.wrap = TextWrap::wrap, .overflow = TextOverflow::clip`（`TextArea` 同步迁至 `max_lines = 0`）。
  - `DeterministicTextLayoutBackend` 与 `HarfBuzzTextLayoutBackend` 完整支持 `wrap + ellipsis`：有限 `max_height` 下计算 `effective_max_lines = min(max_lines_or_inf, max(1, floor(max_height / line_height)))`（高度小于单行高仍保底 1 行并省略），`wrap + clip` 不按 `max_height` 截断；超宽不可断行与极窄宽度安全省略/回退；`Text::find_metrics_cache()` 对 `wrap + ellipsis` 纳入 `max_height` 失效判定。
  - `primitives::Text` 新增 `set_wrap`/`clear_wrap`/`has_wrap_override`/`wrap`，`Button` 新增 `set_text_wrap`/`text_wrap`，`NodeBuilder` 新增 `.text_wrap(TextWrap)` 并扩展 `.text_overflow(TextOverflow)` 同时支持 `Text`/`Label` 与 `Button`。
  - `widget/authoring.hpp`：`NodeBuilder::anchors(AnchorSpec)` / `.anchors(Source&)` 重命名为 `.anchor_to(...)`（不保留旧别名）；只读门面 `.anchor.*` / `.parent.anchor.*` 与 `NanControl::set_anchors()` 不变。
- **3B-1（核心 `semantics::Role` 冻结）**：
  - `semantics/semantics.hpp` 末尾追加 11 个枚举值并保持既有数值不变：`menu`、`menu_item`、`menu_item_checkbox`、`menu_item_radio`、`tree`、`tree_item`、`tab_list`、`toggle`、`navigation`、`link`、`alert`；`semantics::role_name()` 对应返回连字符名（`"menu"` / `"menu-item"` / `"menu-item-checkbox"` / `"menu-item-radio"` / `"tree"` / `"tree-item"` / `"tab-list"` / `"toggle"` / `"navigation"` / `"link"` / `"alert"`）。
  - 接入已有语义节点的组件：`DropdownMenu` 表面改 `menu`、条目改 `menu_item` / `menu_item_checkbox` / `menu_item_radio`；`Toggle` 改 `toggle`；`Breadcrumb` / `Pagination` 改 `navigation`；`BreadcrumbLink` 改 `link`；`Alert` 改 `alert`（仅语义角色，非 ARIA live-region 自动播报）；`TreeView` 根改 `tree`（逐行 `tree_item`、`ListView` 行包装节点与 `Tabs` 子 `tab` 节点按计划留给 3B-2）。
- **3C（H1+ 字体解耦、1.0 `header_surface.toml` 升格与门禁强化）**：
  - `NanApplication` 移除 `#include "../text/font_{family,loader}.hpp"` 与公开 `font_loader()`/`font_families()`，新增后端无关公开接口 `register_font_family(const theme::FontFamilyDeclaration&)` 与 `register_font_families(std::span<const theme::FontFamilyDeclaration>)`；内部服务经 `app/detail/application_font_access.hpp`（`internal`）供 `NanWindow`、probe 与白盒测试访问。
  - `NanWindow` 移除 `#include "../text/font_pipeline.hpp"`（内部 `FontRuntime` pimpl）；`PageContext` 与 `NanRouter` 移除 `text::FontLoader*`/`text::FontFamilyRegistry*` 构造参数与访问器（`PageContext::has_resource_services()` 改为 `resources_ != nullptr`）；`ShellContext` 移除无用前向声明。
  - 公开 `text/font_context.hpp` 只暴露不透明 `FontContext`（由 internal `text/font_context_access.hpp` 创建/取缓存），scene/widget 公开 `apply_font_context()` / `NanSceneTree::set_font_context()` 不再出现 `FontPipelineCache`/`FontPipeline`；`FontFamilyRegistry::apply_declarations()` 将一批声明先完整校验再原子提交，`register_font_family` / `register_font_families` 失败时不留下半注册族。
  - `tools/header_surface.toml` 升格 **178** 个核心闭集头为 `public`（含 `app/platform_window.hpp`、`app/system_preferences.hpp`、`widget/overlay_placement.hpp`、opaque `text/font_context.hpp` 与数据视图公开契约），**22** 个底层字体引擎/SQLite 打包工具/物理扩展/painter 辅助头保留 `experimental`，**25** 个内部头为 `internal`（含 `app/detail/application_font_access.hpp`、`text/font_context_access.hpp` 及降格的 `render/backends/sdf_{primitive_geometry,rounded_spirv}.hpp`）。
  - `tools/check_headers.py` 强化为硬门禁：`public` 头不得 `#include` `experimental` 或 `internal` 头，并扫描剥离注释/字面量后的 `public` 头代码体，禁止泄露 `FontLoader` / `FontFamilyRegistry` / `FreeTypeFontFace` / `FontPipeline` / `FontPipelineCache` / `GlyphAtlas` / `GlyphRunRenderer` / `HarfBuzzTextLayoutBackend` / `SQLiteBackend` / `PhysicsWorld2D`；scene/widget 公开头只暴露 backend-neutral 的 opaque `FontContext`，同时输出三档计数。

2026-12-07 v1.0 收口批 2C：Checkbox 半选三态、Chip 禁用/交互态与 ContextMenu 构建器补全
（experimental 增量，随 2026-12-07 批 2C 提交；无新增头文件，header surface 保持 222 = 201 experimental + 21 internal）：
- `semantics::State` 增量 `bool mixed = false`（Checkbox indeterminate 时 `checked=false`、
  `mixed=true`，消费方优先读 `mixed`）。
- `Checkbox`：新增 `set_indeterminate(bool)` / `indeterminate()`；`checked` 与 `indeterminate`
  满足 `!(checked && indeterminate)`，`set_checked()` 总是清 indeterminate，
  `set_indeterminate(true)` 清 checked；`toggle()` / 点击 / `Action::activate` 按平台惯例
  indeterminate → checked、checked → unchecked、unchecked → checked，并只发一次
  `on_change`/`checked_changed`；indeterminate 用与选中相同的指示块 + 居中横杠绘制。
  `CheckboxRecipeRule` 新增可选 `indeterminate` 值选择器，与 `checked`、交互 `state`
  各自严格匹配；默认配方新增 `indeterminate=true` 的 `primary` 指示块规则。
- `Chip`：新增 `set_disabled(bool)` / `disabled()`、`visual_state()`；`ChipVisualState`
  为位掩码（hovered/pressed/focused/disabled + `has_chip_state()`），`ChipRecipeRule`
  新增 `state` 选择器；默认规则为 hovered（accent/ring/accent_foreground）与 pressed
  （叠 opacity_pressed_overlay），disabled 统一 alpha 衰减。disabled 或 `removable=false`
  时不可聚焦、拒绝移除并释放焦点；非 removable Chip 不进入 hover/pressed；不加 on_click。
- `ContextMenu`：新增 `set_placement` / `set_alignment` / `set_gap` / `set_disabled` /
  `disabled()`（disabled 拒绝打开并关闭已打开菜单）；`ComponentTraits` 保持通用
  `NodeBuilder`，新增通用链式助手 `.on_select` / `.on_submenu` / `.on_close` /
  `.selection_mode` / `.checked(id,bool)` / `.max_list_height` / `.placement` /
  `.alignment` / `.gap` / `.disabled`，以及 `Checkbox` `.indeterminate`、`Chip`
  `.removable` / `.on_remove`。
- 无新增 TOML 选择器；遗留 `[[styles.*]]` 仅覆盖 Button/TextField，Checkbox/Chip 仍走
  DesignSystem 规则与实例 `set_override`。

2026-12-06 v1.0 收口批 2B：弹层长列表滚动、菜单/命令面板可用性与 Select 无选中态契约
（experimental 行为/签名增量，已提交 `dda37b9`；新增 internal 头 `widget/internal/popup_scroll.hpp`，
header surface 222 = 201 experimental + 21 internal）：
- 新增 internal `widget/internal/popup_scroll.hpp`：`PopupScrollState`（变高区段 reveal、
  offset 夹取、can_scroll_up/down）与 `resolve_popup_placement`（先按锚点上下可用空间决定
  flip，再夹到该侧高度；left/right 不做竖直翻转）。不进入公共表面。
- `Popover` 新增私有 scrollable-content 配置与内容尺寸失效入口（仅供菜单族 friend 使用，
  不改变通用 Popover 行为）：面板高度按锚点/视口预算夹取，最大高度上限可选。
- `Select`：新增 `set_placeholder` / `placeholder`、`has_selection` / `clear_selection`、
  `set_max_list_height` / `max_list_height`；`selected_index()` 无选中返回 `-1`，
  `set_selected_index(-1)` 清空，`selected_label()` 无选中返回空；构造仍默认选首项。
  `SelectVisualState` 改为位掩码（`focused` / `disabled` / `hovered` / `pressed` +
  `has_select_state()`）；`SelectRecipe` 新增 `placeholder` 文本样式与 `option_hover_fill`，
  `SelectRecipeRule` 新增 `placeholder_color` / `option_hover_fill`。打开无选中态预览首项，
  Esc/关闭恢复无选中；关闭态无选中时 Down/`Action::increment` 选首项、Up/`Action::decrement`
  选末项；`Action::set_value` 只接受合法下标，空串/负数/越界返回 false。popup 支持 wheel /
  键盘漫游 reveal / `set_max_list_height`，portal 与无 OverlayHost 树内回退共用裁剪、偏移与命中。
- `SelectRecipe` 的默认状态规则新增 hovered（`accent` 底 + `ring` 边框）与 pressed
  （`opacity_pressed_overlay` 叠色）。
- `DropdownMenu` / `ContextMenu` / `Combobox`：新增 `set_max_list_height` / `max_list_height`
  （默认 320，0 不限）；列表在视口内滚动、行裁剪与命中按内容坐标 + offset；父菜单滚动关闭
  打开的子菜单；`Combobox` 过滤变化会失效 Popover 高度缓存。
- `CommandPalette`（破坏性）：删除 `set_max_visible_results` / `max_visible_results` /
  `hidden_result_count`；结果全量可达并在面板内滚动；新增 `set_max_list_height` /
  `max_list_height`；Shell 高度预算扣除 top offset / panel padding / query / gap。
- 契约与实现边界见 [浮层长列表滚动草案](popup_list_scrolling.md)；组件文档与 Select 无选中态
  约束同步。

2026-12-06 v1.0 收口批 2A：表单/展示组件配方与度量一致性修正（experimental 字段/行为增量，已提交 `3699f18`；
头文件总数仍为 221 = 201 experimental + 20 internal）：
- `theme/visual_state.hpp`：`TextFieldVisualState` 增加 `read_only` 位（位掩码正交位，
  只读字段仍可聚焦/选区/复制）；默认 TextField 配方新增 `read_only` 规则（`container_fill = muted`，
  放在规则末尾，hover/focused 不覆盖只读底，`invalid` 边框与焦点环独立生效），
  `TextField::set_read_only()` 重新解析；默认只标脏重绘，若 read_only 规则改变了高度/内边距/
  字号则同时标脏布局。`TextFieldRecipeRule.state` 可直接使用该位，遗留
  `[[styles.text_field]]` 文件的 `state` 字段也新增 `"read_only"` 取值。
- `theme/design_system.hpp`：`CheckboxRecipeRule` 增加可选 `check_color`；`BadgeRecipeRule`
  增加可选 `metrics_min_height`，`Badge::on_measure()` 取 `max(height, min_height, 文本高)`。
- `ProgressBar::on_draw()` 的 track/fill 改用完整 box 绘制，配方中的
  `track_border`/`fill_border` 与边框宽度现在真正生效（默认边框宽为 0，默认外观不变）。
- `Divider` 双线/双虚线模式的交叉轴测量改为 `3 * thickness`，与两侧 ±thickness 的绘制
  偏移一致（单线仍为 `thickness`）。
契约与后续滚动 API 计划见 [浮层长列表滚动草案](popup_list_scrolling.md)、
[开发路线](../engineering/development_roadmap.md#阶段-110-api-冻结前的三批收口-已完成-2026-12-08)。

2026-12-05 v1.0 收口批 1：密码语义掩码、内部类型公开暴露清理与历史别名清理（experimental 行为/签名变更，
头文件总数 221 = 201 experimental + 20 internal）：
- `nandina/widget/primitives/editable_text.hpp`（experimental）：新增
  `masked_value()`（密码 purpose 下已提交值的 U+2022 字形掩码，非密码返回原值，不含组合文本）
  与 `set_on_input_purpose_changed()`（purpose 切换通知 facade 刷新派生语义）。`TextField` /
  `TextArea` 的无障碍 `value` 改用掩码值：`TextInputPurpose::password` 不再通过
  `semantics::Properties::value` 泄露明文（组合文本也不进入语义值）；`value()`、剪贴板等
  编辑/程序化 API 仍返回原文。
- 浮层定位枚举：`OverlayPlacement` / `OverlayAlignment` 从 `widget/internal/anchored_positioner.hpp`
  升格为公开头 `nandina/widget/overlay_placement.hpp`（experimental），
  `Popover` / `HoverCard` / `DropdownMenu` / `Tooltip` 的公开签名不再出现 `internal::` 类型。
- 行窗口数学：`internal::RowWindow` / `UniformRowWindow` 不再出现在
  `DataTable` / `ListView` / `TreeView` 的公开头（`window_math()` 与私有窗口状态移入实现文件），
  仍为内部实现细节。
- 历史别名清理（破坏性）：`NanColorScheme` 的 14 个兼容别名（`on_*`/`outline*`/`focus_ring`）
  及对应 `ColorToken` 名、`styles.toml` 的别名 token 全部移除，调用方改用规范角色
  （`foreground` / `primary_foreground` / `border` / `ring` 等）；`ThemeManager` 移除旧
  `set_style(NanStyle)` / `style()` 写读入口（遗留 `[[styles.button]]` 文件规则仍经
  `StyleDocument::apply` 内部合并）；`ScalarToken::typography_label_sm/md/lg` 及对应
  `$tokens.typography.label_*` / `[themes.<name>.tokens.typography] label_*` 文件 token 移除，
  解析时给出迁移到 `typography_role_*` / `roles.{label,body,subtitle}` 的明确报错，排版尺寸
  统一使用 `typography_role_*`。`styles.toml` 规则中的 `$palette.*` 支持全部 **34** 个规范
  语义角色；旧 `$palette.on_*` / `$palette.outline*` / `$palette.focus_ring` 引用与
  palette 键同样报迁移提示。密码 purpose 在挂载态切换时同时标脏语义与布局/重绘，视觉字形
  与无障碍 `value` 同步刷新。
契约见 [开发路线](../engineering/development_roadmap.md#阶段-110-api-冻结前的三批收口-已完成-2026-12-08)。

2026-12-04 主仓移除 `examples/`（构建侧变化，非 SDK API）：原 `examples/notebook/` 与
Meson `examples` 选项从主仓移除，完整示例与综合应用迁移至独立仓库 `NandinaExample` 重写；
主仓保留核心库、资源工具、`showcase/` 参考应用、`tests/fixtures/sdk_app` 下游消费契约与文档。
头文件总数不变（220 = 202 experimental + 18 internal）。

2026-12-04 组件桌面交互收口：焦点环独立解析、Tooltip 键盘可达性、展开语义收敛与表单体验补齐
（experimental 行为增量，头文件总数不变，仍为 220 = 202 experimental + 18 internal）：
- `nandina/widget/switch.hpp`、`checkbox.hpp`、`radio_button.hpp`、`slider.hpp`、`toggle.hpp`
  （experimental，行为修正）：焦点环改为按 `focused() && !disabled() && focus_hint_visible()`
  独立解析 focused 规则，不再被互斥的 `visual_state()`（hovered/pressed/dragging）吃掉；
  静态（未聚焦）渲染不变，Linux CPU golden 0 像素差异。无公开签名变化。
- `nandina/widget/tooltip.hpp`（experimental，行为增量）：经 `on_input_capture()` 观察触发子树焦点
  （兼容 `TextField`/`TextArea`/`Combobox` 等子控件，同步修正 `EditableText` 不再吞掉 `focus_enter`/`focus_leave`），
  键盘/程序化焦点进入时立即显示（不受 hover `delay()` 限制；鼠标点击产生的指针焦点不抢先弹出，移出时正常收起），
  Escape 在触发控件持有焦点时关闭并消费事件；悬停与键盘焦点是组合条件，替换活动触发控件时重置交互态。
- `nandina/widget/popover.cpp`、`dropdown_menu.cpp`、`context_menu.cpp`、`combobox.cpp`
  （experimental，语义破坏性收敛）：展开态统一使用 `semantics::State::expanded`，
  不再以 `state.checked` 承载展开/收起；依赖旧 `checked` 映射的读屏或测试需迁移。
  `value` 的 `expanded`/`collapsed` 文本与 Combobox 当前文本值保持不变。
- `nandina/widget/radio_group.hpp`（experimental）：新增
  `RadioGroup::handle_key(RadioButton*, const scene::KeyEvent&)`，把方向键 /
  Home / End / PageUp / PageDown 交给共享 `RovingFocus`；`RadioButton::on_input` 转发真实
  按键，`move_focus()` 保持源码兼容。成员 typeahead 仍未提供。
- `nandina/widget/authoring.hpp`（experimental）：`NodeBuilder` 新增
  `.placeholder(std::string)` / `.read_only(bool)` / `.invalid(bool)` 简写（按 setter 能力约束）。
契约见 [选择与导航的键盘模型](../components/selection_and_navigation.md)、
[Tooltip](../components/tooltip.md)、[Popover](../components/popover.md) 与
[DropdownMenu](../components/dropdown_menu.md)。

2026-12-01 P4.8a `NanRouter` 页面与 `defer_section` 结构化计时诊断（experimental 增量，
头文件总数不变，仍为 220 = 202 experimental + 18 internal）：
- `nandina/app/nan_router.hpp`（experimental）：新增 `PageTimingKind::{page_navigation,deferred_section}`、
  `PageTimingEvent`、`parse_page_timing_env()`、`format_page_timing()`，以及
  `NanRouter::set_page_timing_sink()` / `has_page_timing_sink()` /
  `set_page_timing_logging()` / `page_timing_logging()`（构造默认读取 `NANDINA_PAGE_TIMING`）；
  未启用时无时钟采样与格式化开销，观察者异常在 Router 内部隔离。
- `nandina/app/nan_page.hpp`（experimental）：新增 `PageContext::DeferredSectionSubmit`（三参数提交回调；`PageContext` 构造器第 15 个默认参数的类型随之更新），`PageContext::defer_section()` 增加默认空串的第三参数
  `std::string label = {}`（为空时回退注册时刻 `placeholder->name()`），既有双参数 `defer_section` 与未显式传第 15 参数的 `PageContext` 调用点完全源码兼容。
  契约见 [页面加载响应性 §8](page_load_responsiveness.md#8-p48a-结构化路由与延迟节计时诊断2026-12-01)。

2026-12-01 P4.3 D2 动效生命周期闭环、`Spinner` 减弱动效接入与对比度豁免哨兵补强（experimental 增量，
头文件总数不变，仍为 220 = 202 experimental + 18 internal）：
- `nandina/widget/button.hpp`、`nandina/widget/spinner.hpp`、`nandina/widget/alert_dialog.hpp`
  （experimental）：`Button` 补齐 `on_theme_context_removed()` 重置减弱动效抑制（避免解除/销毁
  `ThemeManager` 或迁入无宿主场景树后 ripple 永久静默），`AlertDialog` 在关闭态向尚未入树的内部动作按钮转发
  `on_theme_motion_changed()` / `on_theme_context_removed()`；`Spinner` 新增
  `on_theme_motion_changed()` / `on_theme_context_removed()`，在 `reduced_motion()` 下冻结连续旋转并停止每帧
  `DirtyFlags::paint` 请求。
- `nandina/theme/contrast_diagnostics.hpp`、`nandina/theme/theme_manager.hpp`、`nandina/scene/node.hpp`
  （experimental）：`evaluate_contrast()` 将默认构造的无效 `ThemeSchemeId{}` 归一为 `std::nullopt`，
  `is_contrast_diagnostic_exempt()` 拒绝空规则名与无效 `ThemeSchemeId{}` 哨兵，
  `describe(ContrastDiagnostic)` 将无效哨兵格式化为 `anonymous`；`ThemeManager` 在共享内容同外观
  换方案 ID 的 revision 发布时同样回调 `ThemeObserver::on_theme_invalidated()`（全 false 载荷，
  场景树仍不重解析组件样式）。契约见 [主题设计 §21](theme_authoring_and_state.md#21-p43-d2-收口注册对比度策略与视觉动效窄广播2026-11-29-首版2026-11-30-复核完成并随本批提交)。

2026-11-29 P4.3 D2 注册对比度策略与视觉/动效窄广播（experimental，2026-11-30 复核完成并随本批提交；
头文件总数不变，仍为 220 = 202 experimental + 18 internal）：
- `nandina/theme/contrast_diagnostics.hpp`（experimental）：新增
  `ThemeContrastMode::{off,shadow,enforce,strict}`、`ContrastExemption { optional<ThemeSchemeId>
  scheme, string rule }`、`ThemeContrastPolicy { mode, profile, exemptions, CompositeConfig }`；
  `has_required_contrast_failure` / `has_insufficient_contrast_context` 增加带显式例外的重载，
  新增 `is_contrast_diagnostic_exempt()`。例外只参与门槛判定，不修改诊断比值或状态。
- `nandina/theme/theme_manager.hpp`（experimental）：新增 `ThemeInvalidation {appearance,
  content, motion}`、`ThemeObserver::on_theme_invalidated()` 默认转发视觉维度，以及
  `set_contrast_policy()` / `contrast_policy()` / `shadow_contrast_diagnostics()`（返回借用
  视图，下一次成功写入后失效）。注册、替换、匿名快照选择与 `StyleDocument::apply` 在提交前
  按策略评估；拒绝保持目录、选择、快照、revision 与上次成功诊断不变。
- `nandina/theme/theme_scheme.hpp`（experimental）：`ThemeCatalogErrorKind` /
  `ThemeSelectionErrorKind` 新增 `contrast_failed`、`insufficient_contrast_context`；
  `ThemeCatalogError` 与 `ThemeSelectionError` 新增格式化 `detail` 字段。错误结构为聚合初始化
  增量，仓库调用点已同步。
- `nandina/scene/node.hpp`、`scene_tree.hpp`、`widget/button.hpp`（experimental 增量）：
  新增 `NanNode::on_theme_motion_changed()` 与 `NanSceneTree::on_theme_invalidated()`；纯动效
  变化不调用组件样式重解析，活动动画与 Button ripple 按减弱动效归约。源码兼容，但自定义
  `ThemeObserver` 若需观察纯动效必须覆写新入口。

2026-11-27 D6 `Text` / `Label` 派生样式、逐字段显式覆盖与分层清除契约（experimental 增量与内部受保护钩子收敛，头文件总数不变，
仍为 220 = 202 experimental + 18 internal）：
- `nandina/widget/primitives/text.hpp`（experimental）：新增派生样式基线入口 `apply_derived_style(text::TextStyle)` / `clear_derived_style()` / `has_derived_style()`（不置位显式覆盖标志），拆分字体三子字段覆盖状态（`family` / `weight` / `slant` 正交），新增 `has_*_override()` 查询、`clear_color()` / `clear_font_size()` / `clear_line_height()` / `clear_font()` / `clear_font_weight()` / `clear_font_slant()` / `clear_overflow()` / `clear_max_lines()` / `clear_align()` / `clear_vertical_align()` / `clear_style_overrides()`，修复 `clear_font_family()` 误锁死继承字体的行为，并在字体管线解析失败时提供强异常安全回滚；原无外部调用方的受保护分片助手 `apply_component_color/font_size/font_weight/font_slant` 与 `font_request_is_explicit` 由单一虚调和钩子 `resolve_component_style_fallbacks()` + `reconcile_style()` 替代。
- `nandina/widget/label.hpp`（experimental）：继承全部 `Text` 逐字段查询/清除接口，新增组件语义令牌清除入口 `clear_color_token()` / `clear_text_size()` / `clear_leading()` / `clear_typography_role()`，统一 `set_text_size()` 离树与入树均立即重算默认行高（`0`，`clear_text_size()` 恢复 `body` `1.5`），并使 `property(visual::font_size_t{}).set(...)` 同步触发 `Label` 行高回退调和。14 条 Linux CPU+SDF 页面 golden 0 像素差异。契约见 [作者 DSL 与内容测量 §21](authoring_dsl_and_content_measurement.md#21-p41-文本派生样式逐字段显式覆盖与分层清除契约2026-11-27)。

2026-11-27 模块单向依赖清债、Box2D 公开头隔离与默认快照共享（experimental 收口，头文件总数不变，
仍为 220 = 202 experimental + 18 internal）：
- `nandina/theme/font_request.hpp`、`nandina/theme/style_document.hpp`、`nandina/text/font_family.hpp`（experimental）：
  新增纯值声明 `theme::FontFaceDeclaration` 与 `theme::FontFamilyDeclaration`（无字体引擎句柄），`StyleDocument::apply(ThemeManager&)` 移除 `text::FontFamilyRegistry*` 参数，解除 `theme → text` 向上依赖；新增 `text::apply_font_declarations(FontFamilyRegistry&, std::span<const theme::FontFamilyDeclaration>)` 由 `NanApplication::apply_styles` 组合调用。
- `nandina/physics2d/physics_world2d.hpp`（experimental）：移除 `#include <box2d/box2d.h>`，Box2D 句柄经编译期大小/平凡拷贝静态断言封装在 `physics_world2d.cpp` 内；`physics2d` 归位于 `scene` 之上的扩展层（`physics2d → { foundation, scene }`）。
- `nandina/theme/design_system.hpp`（experimental）：新增 `default_design_system_shared() -> const std::shared_ptr<const DesignSystem>&`，消除 `DialogPanel`、`SheetPanel`、`ThemeManager` 构造及 `ThemeSchemeContent` 模板路径对整张 `DesignSystem` 的按值拷贝。
- `tools/check_headers.py`：新增全仓 `nandina/**/*.*pp` 的 11 模块单向 DAG 门禁（`ALLOWED_MODULE_DEPS`）与 `public`/`experimental` 头第三方 `<...>` 泄漏门禁（仅豁免有意暴露的 `nandina/foundation/json.hpp -> <nlohmann/json.hpp>`）。契约见 [模块依赖规则](module_dependency.md)。

2026-11-26 `NanControl` `max_width` / `max_height` 优先于父级紧约束（experimental 行为收口，头文件总数不变，
仍为 220 = 202 experimental + 18 internal）：
- `nandina/scene/control.hpp`、`nandina/scene/control.cpp`、`nandina/scene/scene_tree.cpp`、`nandina/widget/layout.cpp` 及单子项/分栏容器：
  子项有限 `max_width` / `max_height` 封顶父级紧 `min` 约束（同一控件自身 `min` 仍优先于自身 `max`），
  `NanControl::measure_layout_with_basis()` 提升为公开布局协议入口以保证线性容器二次/排列测量始终以父容器内尺寸为百分比基准，
  measure 与 arrange 同步收敛；裸页 1200×800 下声明 `.max_width(960)` 的 showcase 页面内容列收口到 960 px，
  Linux 10 条受影响页面 golden（5 页 × CPU/SDF）已于 2026-11-26 经维护者实机核验后重采批准（`anchors`/`home` 0 变化，Windows 14 条基线待 Windows 重采）。契约见 [布局收敛 §11](layout_convergence_and_text_measurement.md)。

2026-11-25 `AnchorCanvas` 排列容器组合与非循环内容自适应（experimental 增量，头文件总数不变，
仍为 220 = 202 experimental + 18 internal）：
- `nandina/scene/control.hpp`（experimental）：新增 `ChildAxisAssignment { none, pass_through, assigned }`、
  虚查询 `NanControl::child_axis_assignment(const NanControl&, bool horizontal)`（默认 `none`）与
  `NanControl::ProvisionalRelayoutScope` / `provisional_relayout_active()`，
  供 `AnchorCanvas` 在不反向依赖 `widget` 的前提下区分父容器延迟分配轴、内部预排与真实无界/内容轴；
  `AnchorCanvas`、`Column`、`Row`、`Flex`、`Stack`、`Padding`、`Card`、`Expanded`、`FlexItem`、
  `PointerArea`、`IfRegion`、`FocusScope`、`Resizable`、`AspectRatio`、`ScrollView` 实现对应覆写（源兼容增量）。
- `nandina/scene/anchor_canvas.hpp`（experimental）：解开排列容器 `Expanded`/`fill`/`percent` 嵌套限制，
  支持无远端/中心父锚线与百分比依赖的 `content` 轴按 `max(0, child_far_edge)` 自适应测量，
  `set_child_anchors()` 同步按当前轴模式预校验；28 条已批准页面 golden 0 变动。契约见 [Anchors §5.1/§5.3](anchors.md)。

2026-11-24 默认主题对比度微调与 `butter` 黏土卡片主题重塑（experimental 增量，默认视觉变更；
头文件总数不变，仍为 220 = 202 experimental + 18 internal）：
- `nandina/theme/theme.cpp`（默认亮/暗语义色板）：把原同值的 `muted`/`secondary`/`accent`
  拆为三档递进中性层（亮色 `0.946 / 0.916 / 0.882`、暗色 `0.248 / 0.296 / 0.342`），并强化
  `border`（亮色 `0.872`、暗色白 14%）与 `ring`（`0.54 / 0.60`），解决白底与选中行内 Badge
  / 选中高亮偏轻融色的问题；`primary` 保持无色相中性默认。Linux 14 条页面 golden（7 页 × CPU/SDF）
  已于 2026-11-25 经逐页归因与实拍审阅后重采批准（0 布局/字形核心漂移）；Windows 14 条基线保持未动，
  待 Windows 真机同步重采。
- `nandina/theme/builtin_themes.hpp`（experimental）：`ThemeFamilyDefinition` 新增可选
  `light_palette` / `dark_palette`（`std::optional<SemanticColorSpec>`）与 `button_rules` /
  `badge_rules` / `dialog_rules`（源兼容增量）。`butter` 族重塑为清爽阳光暖奶油/可可黏土卡片风格
  （圆角 `8/12/20`、轻柔边 `1.25/2.25`、含蓄深可可卡片柔影 `offset_y=3 / spread=8`、实心卡片底
  outlined 按钮、粉彩高可读 tonal 按钮、贴片边 Badge 与暖可可 Dialog 遮罩），亮暗双外观均满足
  WCAG AA 正文 ≥ 4.5:1 与信号色 ≥ 3:1。
- 对比度诊断门禁测试扩展到 `default` 与全部内置主题族（`default_contrast_profile()` + 表面/徽章/
  选中/边框可见度下限）。契约见 [设计令牌与主题系统](design_tokens.md)。

2026-11-23 Linux 桌面设置与跨平台系统偏好桥接（experimental 增量，新增 2 个 internal 平台头；
头文件总数 220 = 202 experimental + 18 internal）：
`nandina/app/system_preferences.hpp`（experimental）扩展 `SystemPreferencesSnapshot`（新增
`appearance`、`reduced_motion` 与默认 `operator==`）及纯函数 `text_scale_from_factor(double)`
（`[0.5, 3.0]`）/ `text_scale_from_dpi(double)`（按 96 DPI 换算）。`NanApplication` 将三项 OS
偏好桥接到 `ThemeManager::set_system_preferences()` 与 `set_text_scaling()`；`NanWindow` 在
关闭及打开失败时自动解除平台自带来源，避免悬空指针。新增两个 `internal` 平台实现头：
`nandina/app/detail/linux_system_preferences.hpp`（XDG Desktop Portal / `gsettings` / KDE /
GTK 读取、150 ms 超时与 `stat()` 稳态门控）与 `nandina/app/detail/sdl_system_preferences.hpp`
（SDL3 `SDL_GetSystemTheme()` + `SDL_EVENT_SYSTEM_THEME_CHANGED` 与平台子源组合）。不新增硬编译
依赖，默认字体与 28 条页面 golden 不变。契约见 [排版尺度与单位](typography_scale.md) §8。

2026-11-23 切页阻塞与窗口实时缩放批（experimental，新增 theme API 与相等性；头文件总数不变，
仍为 218 = 202 experimental + 16 internal）：
`nandina/theme/design_system.hpp`（experimental）新增
`design_system_shared_from_theme(const NanTheme&) -> std::shared_ptr<const DesignSystem>`：
与 `design_system_from_theme()` 值等价，但对相同的 `NanTheme` 复用同一份不可变共享快照
（8 槽互斥有界缓存，`-0.0`/`+0.0` 视为同一主题；含 NaN 的非法主题不入缓存）。**不承诺指针身份
稳定**：第 9 个不同主题会轮转淘汰，指针只用于"同一快照"的观测，不应被下游当作身份。
同时为公共值类型补齐默认 `operator==`（源兼容增量）：`NanTheme`、`NanColorScheme`、
`NanTokens` 及 `NanSpacingTokens`/`NanRadiusTokens`/`NanBorderTokens`/`NanOpacityTokens`/
`NanTypographyTokens`/`NanMotionTokens`、`NanTypeScale`、`TypographyRoleStyle`、
`ResolvedStyleContext`。控件构造路径（33 类控件/67 处）改用共享快照，语义不变。
另：`NanNode::remove_and_delete()` 的既有"立即销毁"语义补入边界——被外部 `shared_ptr`
保留的节点不再重置 `resolved_style_context()`，重新挂到新父节点时由 `insert_child()` 重解析
（`nandina/scene/node.hpp` 注释；`remove_child()` 仍重置）。契约见
[`text_shaping_cost.md` §14](text_shaping_cost.md#14-切页阻塞与窗口实时缩放顺滑度优化2026-11-23)
与 [`data_components_and_virtualization.md` §9.9.2](data_components_and_virtualization.md#992-预排阶段的虚拟化视口保护2026-11-23)。

2026-11-13 P4.6 Step 3 OS 无障碍文字缩放来源（experimental，新增 app API）：
新增 `nandina/app/system_preferences.hpp`：`SystemPreferencesSnapshot`、
`ISystemPreferencesSource`（`snapshot()` / 自节流 `poll_changes()`）与纯函数
`text_scale_from_percent()`（Windows 100–225 百分比 → 因子，越界视为无来源）。
`IPlatformWindow` 新增默认空实现 `system_preferences_source()`；`NanApplication` 新增
`attach_system_preferences()` / `detach_system_preferences()` / `sync_system_preferences()` /
`poll_system_preferences()` / `set_text_scale_override(scale, max_text_px)` /
`text_scale_override()` / `effective_text_scale()`。仲裁顺序 override > OS > 1.0，只有有效
值/cap 变化时发布一次 theme revision；`NanWindow::open()` 在首帧前接入并同步，`tick()` 在
输入阶段前节流轮询。Windows SDL 平台新增内部注册表来源
（`HKCU\Software\Microsoft\Accessibility\TextScaleFactor`，约 500 ms 节流）；Linux 首版没有
OS 来源，宿主可注入自己的实现。持久化归应用，框架不写配置。显式 `.font_size(px)` 仍 fixed。
契约见 [排版尺度与单位](typography_scale.md) §8。

2026-11-12 P4.6 Step 2b 收口：默认组件配方消费 role leading/weight/slant（experimental，
默认视觉变更）：默认 Button/TextField/TextArea/Alert/EmptyState/Dialog/Tabs/Tooltip/菜单与
选择器族等配方的文本槽位带上语义 `role`，解析时把 role 的 leading/weight/slant 经
`TypeStyle::role` → `ResolvedTypeStyle` → 统一文本桥送入控件；Button/TextField/Alert 等
手工构造 `text::TextStyle` 的组件改用 `widget::internal::apply_type_metrics()`。显式样式上
下文字体、组件级显式 weight/slant 保持优先；Slider 数值标签按豁免保留字面字号。视觉变化
限于组件标签字重/行高，双平台各 8 条页面 golden 已于 2026-11-12 重新采集并由维护者批准
（label/typography 页 0 像素差异）。契约见 [排版尺度与单位](typography_scale.md) §5/§7/§10。

2026-11-11 P4.6 Step 2b role 表主题化与 Label 默认 body（experimental，默认行为变更）：
`theme::NanTypeScale` 新增 `roles`（7 个 `TypographyRoleStyle`，C++ 主题可覆盖）；新增
`typography_role_style(const NanTypeScale&, TypographyRole)` 重载，越界 role 回退 body。
`Label` 未显式设置 role 时默认 `body`：base 16 px + normal 1.5 leading；显式 `set_font_size`/`set_text_size`/继承字号保留后端默认行高（除非显式 leading 或 role），`set_font_size`/`set_text_size` 会重新解析 leading。新增 showcase Typography 展示页（`content_and_display/typography`）与 page_probe
页面；中文版双平台 8 条 golden 已于 2026-11-11 批准。2026-11-12：`ScalarToken` 新增语义
role 尺寸值 `typography_role_display…caption`，默认组件配方改用 role 尺寸 token
（视觉不变；C++ 覆盖 `NanTypeScale::roles` 会改变组件字号），styles.toml 支持
`$tokens.typography.role.*`，并可通过 `[themes.<name>.roles.<role>]` 覆盖 role 表
（size/leading/weight/slant）；role 的 leading/weight/斜体已可经 `TypeStyle::role` 进入
`ResolvedTypeStyle`，由统一文本桥消费（显式样式上下文字体优先；默认组件配方仍只消费尺寸）。
契约见 [排版尺度与单位](typography_scale.md) §5。

2026-11-12 P4.6 Step 3 用户文字缩放与 cap（experimental，新增主题字段）：
`theme::NanTypeScale` 新增 `text_scale`（默认 1.0，rem 语义的用户文字缩放因子；非有限/非正
回退 1.0）与 `max_text_px`（默认 0 关闭；正有限值在缩放后对 token/role 字号取 min）。
`text_size_px()` 统一解析 `root_base × ratio × text_scale` 再 cap；显式 `.font_size(px)` /
`set_font_size()` 保持 fixed，不缩放、不受 cap 影响。新增
`ThemeManager::set_text_scaling(scale, max_px)` 运行时宿主入口：重建带缩放 token 的
`DesignSystem` 快照、发布一次 theme revision、跨外观/方案切换保持；OS 无障碍来源、系统变化
通知与持久化仍待接入。契约见 [排版尺度与单位](typography_scale.md) §8。

2026-11-11 P4.8b 页面渐进式分节挂载（experimental，新增作者 API）：`app::PageContext` 新增
`DeferredSectionBuilder` / `supports_deferred_sections()` / `defer_section(widget::View
placeholder, builder)`；页面把已入树的占位控件注册为延迟节，Router 在首帧之后每帧最多构建
一节并在原兄弟位置替换占位，换页/销毁丢弃未执行节，builder 异常走错误处理器；无 dispatcher
的宿主同步执行。契约见 [页面与路由](page_and_router.md) §4.1、[页面加载响应性](page_load_responsiveness.md)。

2026-11-10 P4.7 合成字重/斜体回退（experimental）：新增 `nandina/text/font_synthesis.hpp`
（`FontSynthesis { bold, oblique, bold_em }`、`synthetic_font_style()`、`synthetic_bold_em` /
`synthetic_oblique_shear`；500/600/700+ 分级强度，缺 face 时生效）。`FreeTypeFontFace` 的
`rasterize*()`、`GlyphAtlas`、`HarfBuzzTextLayoutBackend` 与 `FontPipeline` 增加带默认值的
`FontSynthesis`/`FontRequest` 参数（旧调用保持源码兼容）；`page_probe` 新增
`NANDINA_PROBE_WIDTH/HEIGHT` 仅供人工视觉验收，golden 仍固定 1200×800。契约见
[合成字重/斜体回退](font_synthesis.md)。

2026-11-10 P4.6 Step 2a 语义排版 role（experimental，新增作者 API）：`theme::TypographyRole`
（display/heading/title/subtitle/body/label/caption）与 `theme::typography_role_style()` /
`typography_role_name()`；`Label` 新增 `set_typography_role()` / `typography_role()` 与 builder
`.typography_role()`。role 只携带 TextSize/Leading/weight/slant 默认值，颜色仍由组件颜色 token
决定；显式字号/行高/字重优先于 role，role 的 px/leading 经主题 `NanTypeScale` 解析。role 表暂为
固定 canonical 表，Step 2b 再主题化并让组件消费；现有页面视觉不变。另新增受保护的
`Text::apply_component_font_weight/slant()` 与 `font_request_is_explicit()` 供组件角色实现使用。
契约见 [排版尺度与单位](typography_scale.md) §5。

2026-11-10 P4.6 Step 1 排版尺度（experimental，新增作者 API）：新增
`nandina/theme/typography_scale.hpp`：`TextSize`（xs…9xl，13 档 Tailwind 兼容；C++ 标识符不能含 `-`，因此代码拼写为 `xl_2 … xl_9`）、
`Leading`（none…loose，6 档）、`NanTypeScale`（`root_base` + ratios + leading，主题可覆盖）
及纯函数 `text_size_px()` / `leading_factor()` / 名称查询。`NanTypographyTokens` 新增
`scale`；`text::TextStyle` 新增 `line_height`（0 = 后端默认，>0 = 字号乘数）；
`Label` 新增 `set_text_size()` / `set_leading()` / `set_line_height()` 与对应 builder 方法，
`primitives::Text` 新增 `set_line_height()` / `line_height()`。既有 `.font_size(px)` 保持不变
（绝对逻辑 px）；OS 内容缩放仍始终跟随，不引入 pt 或物理像素字号。契约见
[排版尺度与单位](typography_scale.md)。

2026-11-10 TextField 悬停状态（experimental，行为增强）：`theme::TextFieldVisualState` 新增
`hovered` 位，`widget::TextField::hovered()` 提供只读查询；`TextField` 在 `on_input` 处理
`mouse_enter` / `mouse_leave`（paint-only，禁用时始终为 false）。默认配方新增 hovered 规则
（`accent` 底 + `ring` 边框，focused 规则复位为页面底 + `input` 边框），`NanStyle` 的 TextField
规则 `state` 名称新增 `"hovered"`。迁移无需改动；主题作者可覆盖/移除该规则。测试标签
`[widget][text-field][hover]`、`[theme][text-field][hover]`。

2026-11-09 P4.5a 高 DPI 内容缩放（experimental，行为语义迁移）：`WindowConfig::width/height`
改为逻辑（DIP）单位；`high_dpi=false` 表示固定 1×（测试/探针/golden 用）。平台 seam 的坐标
空间定形：`IPlatformWindow::screen_size()` 返回逻辑窗口尺寸、`drawable_size()` 仍为物理
framebuffer、`display_scale()` 为物理/逻辑比、`poll_input()` 的指针坐标折回逻辑空间；
`SdlTextInputService::set_window_scale()` 由平台层维护，场景 `TextInputArea` 仍为逻辑坐标。
`app/window_metrics.hpp` 新增 `content_scale_from_display()`、`window_size_from_logical_size()`、
`logical_size_from_window_size()`。注入平台或迁移 `WindowConfig` 调用方后须重新编译；契约见
[高 DPI 与多显示器](high_dpi_and_multi_display.md)。

2026-11-05 P4.3 D3 子批（破坏性字段迁移，复核完成并随 `f08fd7d` 提交）：
`RouteOptions::type` 改为 `nav_group`，默认从 `"default"` 改为空串；`NavSection::type`
改为 `group`，不保留旧字段或别名。显式 `.nav_group = "default"` 仍创建普通有标题组；
省略/空串全局合并为一个无标题组，组间分隔线保留。所有组按精确值比较与首次出现顺序排列，
`PageKey` 路由身份、address 显示与 typed navigation 沿用既有规则。迁移调用方后须重新编译；
正式契约见 [Page / Router](page_and_router.md)，验证见 D3（已归档于 git 历史）。

2026-11-08 P4.3 D2 Shell 多方案框架准备（experimental，已随 `732f06a` 提交）：
`ThemeCatalogErrorKind` 破坏性改为区分 scheme/family 的 operation-specific 值，
`ThemeCatalogError {kind, optional<ThemeSchemeId> scheme, optional<ThemeFamilyId> family}`
替代原 `{kind, ThemeSchemeId id}`；`BuildContext` 新增作用域绑定的
`on_theme_selection_change()` 与 `on_theme_catalog_change()`。迁移调用方后须重新编译；
错误消费应使用新的主体字段与 `describe()`，不要从 family 操作伪造 scheme ID。

2026-11-08 P4.3 D2 第 4d 步 TOML 命名颜色字面量（experimental，已随 `a228f41` 提交）：
`style_document` 的颜色字面量字段新增命名字符串写法（`primary = "SteelBlue"`、参考色阶
档位与 Button/TextField 规则颜色字段），经 `foundation::nan_named_color` 解析；
`$palette.*`/`$palettes.*` 引用语义不变、失败不回退成色名；配方颜色错误保留规则种类与
0 起始下标，palette 统一校验错误也保留完整输入路径（含别名拼写）；失败不修改活动状态。

2026-11-08 P4.3 D2 第 4c 步命名颜色字面量（experimental，已随 `e05f572` 提交）：新增
`foundation/named_color.hpp`：`NanNamedColor`（CSS Color 4 2026-11-03 CRD §6.1 的 148 个
命名颜色）+ `nan_named_color(NanNamedColor)` / `nan_named_color(std::string_view)` /
`nan_named_color_name()`；字符串入口 ASCII 大小写不敏感并拒绝空白/NUL/非 ASCII/未知名称，
私有 `constexpr` 表在 `.cpp`，别名保留独立身份，枚举序号不承诺持久化稳定；
枚举入口要求已声明成员。复核补齐实际枚举成员与表的对应、名称/身份唯一性与有界查询回归。

2026-11-07 P4.3 D2 第 4b 步作者颜色入口（experimental，已随 `8ac49f4` 提交）：`theme.hpp` 新增
`ReferenceColorFamily`、`reference_scale()`、`reference_color()`、`reference_family_name()`、
`color_shade_name()`（primitive palette 类型化访问）；`theme_scheme.hpp` 新增
`SemanticColorOverride`、`ThemeColorError`、`semantic_color()`、
`set_semantic_color()`、`apply_semantic_colors()`、`ThemeSchemeContent::from_reference()` /
`from_semantic_colors()` 与可选 `reference` 来源记录；显式 `NanColor` 覆盖与文件导入同一提交语义，
不新增原始色语义 token。文件 palette 覆盖复用 `apply_semantic_colors` 并拒绝非有限值；
规范名优先规则保持不变。C++ 批量重复角色最后一项生效；查询要求已声明的枚举值。
（2026-12-05 更新：`canonical_color_token()` 与旧 `on_*` / `outline*` / `focus_ring` 别名已随 v1.0 收口批 1 移除。）

2026-11-09 P4.3 D2 第 4a 步（experimental，CPU 侧已随 `aa3f4ed` 提交，后端读回复核完成）：
新增 `foundation/composition.hpp`：唯一 CPU 合成器（显式 `CompositeSpace::encoded_srgb`
策略、`nan_composite_over`/`nan_composite_background_stack`/`nan_composite_over_stack`
与 `CompositionError`）；新增 `theme/contrast_diagnostics.{hpp,cpp}`：显式
`ContrastRule`/`ContrastProfile`/`evaluate_contrast`/`ContrastDiagnostic`（三态状态、
角色路径、实测比值、所需阈值、解析后 OKLCH 与转换后 sRGB）与 `default_contrast_profile()`。
`ContrastRule::tone` 为 tone 引用（含变换操作数）提供显式上下文；缺少时报告上下文不足。
诊断 `foreground` 为可选 sample，未解析时为空；背景在首个不透明终点停止，变换路径保留
操作及操作数。`ContrastDiagnostic::config/tone` 记录计算上下文；报告注明现行通道裁剪与
浮点、无 u8 量化策略。软件 renderer、Linux/Hyprland+RADV 与 Windows 11/D3D12 离屏及默认
swapchain GPU renderer 的生产绘制路径已按 §6.8 读回，并与共享编码 sRGB 合成器及错误空间
负向对照核对（8 位 sRGB 目标；读回不可用或 HDR 目标打印 SKIP）；Linux 默认 swapchain、
其他驱动读回仍未完成（注册门槛随后由 2026-11-29 P4.3 D2 收口批次接通）。`color_token_name()` 供角色路径诊断。

2026-11-07 P4.3 D2 第 4 步（experimental，已随 `d0d6383` 提交）：新增
`theme/theme_observation.{hpp,cpp}`：`ThemeSelectionPresentation`（选择投影）、
`ThemeCatalogPresentation`（目录投影，`ThemeCatalogState {version, schemes, families}`）、
`ThemeChangeHub`（`ThemeChange {before, after}` 明确变化事件，仅生效身份/外观/有效快照变化）；
`BuildContext::theme_selection()/theme_catalog()/theme_changes()/on_theme_change()`；
`ReactiveScope::keep(Subscription)`。作者入口：`derive_content`/`derive_scheme`/
`validate_scheme`/`ThemeSchemeError`、`ThemeSchemeCatalog::contains_family()`；
`ThemeManager` 增加仅选择/目录变化的 staged-only 发布（不递增 revision、不广播组件）。
`ThemeObserver::prepare_theme_presentation` 改名为 `prepare_theme_publication`，同时参与有效与
staged-only 发布；自定义 observer 须迁移 override 并重新编译。`ThemeScheme` 的相等比较按
元数据与不可变内容指针，等价替换不推进 version。新状态投影的 readonly 是借用句柄，须在
其 scope 与 Graph 存活期间读取；保存 ThemeChange 的值可延长端点快照寿命。

2026-11-06 P4.3 D2 第 3 步（experimental，已复验并随 `40d0721` 提交）：新增
`ThemeSchemeId`/`ThemeFamilyId`（`namespace:name` 规范文本、typed parse 带偏移错误、255 字节
上限）、`ThemeSchemeContent`/`ThemeSchemeCatalog`（register/replace/remove_scheme、family、
staged 失败原子提交）、`ThemeSelection`（fixed/appearance + `UnregisteredThemeSource` 匿名
来源）。`ThemeManager` 移除 legacy 写入口（register_theme/activate/register_family/
activate_family/register_theme_family/set_theme/apply），只保留目录、select/selection、
active_scheme_id 与偏好/系统外观入口；`StyleDocument::apply` 把文件主题/家族编译为
`styles:x<hex>` 规范 ID。破坏性迁移：仓库内调用点与测试经 theme_test 兼容层迁移，需重新编译。

2026-11-05 P4.3 D2 首批窄投影（experimental，已随 `de6e246` 提交）：
新增 `theme/theme_presentation.hpp/.cpp`：`ThemePresentationState { ColorAppearance appearance;
std::uint64_t revision; }` 与作用域绑定的只读 `ThemePresentation`（`get()`/`readonly()`/`subscribe()`），
`BuildContext::theme_state()` 返回本页唯一实例；`ReactiveScope::own<T>()` 提供作用域拥有的
非响应式服务（同类唯一、随作用域先于信号销毁）。只提供读取与订阅，写入仍经 ThemeManager；
首批不含选择状态、方案身份、目录或作者颜色入口。

2026-11-06 D2 首批复核补修（已随 `de6e246` 提交）：`ThemeObserver` 增加默认空的
`prepare_theme_presentation` 阶段与 `ThemeObserverUpdate` 临时提交/通知任务；现有观察者
仍实现原有内部广播，投影在其后统一写入，再提交 effects、最后调用外部订阅。
通知期间所有主题写入口先抛 `logic_error`，单个通知异常不阻断后续必要投递，结束后重抛首个
异常；原先依赖重入写主题的调用方须改为在通知返回后提交请求。manager 与投影的内部布局
已调整，库与调用方须一起重编译。`readonly()` 仍为借用视图，不能在页面作用域销毁后读取。

2026-11-05 P4.2c（experimental，已随 `f08fd7d` 提交）：新增 `widget/collapsible.hpp`，
导出 Collapsible（Button trigger + retained 内容）；`ui.make<Collapsible>(text)` / Signal<bool>
重载、`.child()` / `.open()` / `.on_change()` / `.gap()`。`set_open` 静默，用户 toggle 才发事件，
trigger typed override 和 container/label visual part 沿用 Button；不新增配方。
`semantics::State` 新增可选 expanded，合并语义迁移至同一规则；Collapsible/Accordion 触发器、Select、Popover、DropdownMenu、ContextMenu、Combobox 等展开容器均设置该值（不再以 checked 承载展开态），其余非折叠控件该值为空。
契约与边界见 [折叠内容组件](disclosure_components.md)。

2026-11-05 P4.2b（experimental，代码复核完成、视觉验收待完成）：新增 `widget/table.hpp`，
导出 `Table` / `TableColumn` 与类型受限的 `.header_cells()` / `.row_cells()` Builder
入口。Table 使用 NanControl 场景布局，cell/row/header 语义包装属于 widget，平台无关语义
只新增 table/row/column_header/cell role；无排序、选择或数据模型，不新增主题配方，单元格
内容沿用现有 StyleContext。使用前置条件、事务性与测量契约见
[数据组件 §8](data_components_and_virtualization.md#8-p42b-静态-table布局契约)。

2026-11-04 P4.2 阶段 5 第一批（experimental，维护者复核完成）：新增
`widget/selection_model.hpp`（`SelectionMode` 枚举 + `SelectionModel<Key>` 模板：身份即键，
single/multiple、范围选择与锚点、`retain()` 数据替换保留、`changed()` 无载荷事件，纯逻辑
不依赖窗口）与 `widget/virtual_list_view.hpp`（`VirtualListView<Item, Key, NodeT>` 模板：
统一行高窗口物化、自身为垂直滚动视口、点击/键盘选择、`activated()` 事件；内部持有一个
`ForEach` 窗口区域，不继承 ForEach/Flex）。`VirtualListView` 与 `ListView` 同样不属于
`ComponentTraits` 组件清单（声明式数据列表原语），入口是直接构造 + `set_source` /
`set_model`。变高行、水平滚动、行内交互控件、无障碍语义与节点池回收不在本批；
规则与边界见 [数据组件：选择模型与虚拟化依据](data_components_and_virtualization.md)。
以上为 P4.2a 历史形态：旧模板 `ListView` 与 `VirtualListView` 已分别在批 5/批 6 退役；
当前 `widget/list_view.hpp` 是非模板虚拟化 `ListView`（`IRowModel` + `IItemDelegate` +
`SelectionModel<RowId>`），入口为 `ListView::create(...)` + `set_model` / `set_delegate`。

2026-11-03 P4.1b 视觉表面作者入口（experimental，代码已提交 `d1f2d28`，Showcase 正式视觉验收待完成）：新增
`widget/surface.hpp`，Surface 复用 Padding/BoxPainter/BoxPresentation，使用 `ui.surface()` /
`authoring::surface()` 工厂；不新增 ComponentTraits 或组件配方。`set_box_style()` / `.box_style()`
设置 token 盒子，`set_padding()` / `.padding()` 设置有限非负边距，既有 container visual path
用于实例/动画覆盖；默认零内边距，圆角不提供子内容 mask。
Card 新增 `set_content_insets()` / `content_insets()` / `clear_content_insets()`，四侧显式覆盖
与默认配方 padding 分开，`.content_insets()` 连接同一有效布局几何；默认 Card 行为不变。
Image 新增 `set_cover_anchor(PercentLength, PercentLength)` / `cover_anchor()`，默认 50/50，
范围 [0,100]，在 source_rect 可裁剪余量内定位，paint-only 且不改变缓存。builder
`.image_scale()` / `.cover_anchor()` 按 setter 能力约束。新增 inset_validation.hpp 为 internal。
依赖方向不变，圆角子树裁剪和任意节点变换均未扩展；正式边界见 D6 §18。

2026-11-03 P4.1 文本作者/绑定子批（experimental，行为调整）：`Property<T>::bind()` 现在
单源替代，`set()`（含同值）解除旧绑定；新增 `unbind()` / `is_bound()`、ReactiveScope 绑定
重载，ReadProperty 可查询 is_bound。Property 显式禁用复制/移动，守卫绑定的目标地址与令牌；
scope 清理、目标销毁或 source 求值期间重入替代均使旧 callback 失效。
`Label::bind_text(source)` 改为立即生效，新增页面 scope 重载与 `unbind_text()` /
`text_is_bound()`；`ui.make<Label>(source)` 和 `ui.bind(label, &Label::set_text, source)`
统一使用 managed 文本绑定，退出树解绑且不复活。普通直接写入后需要继续跟随源的旧调用必须
显式重新 bind；其他组件/泛型 setter 的绑定语义不在本次调整范围。
NodeBuilder 新增 `.text()` / `.bind_text()` / `.unbind_text()`、`.font()` / `.font_family()` /
`.font_weight()` / `.font_slant()` / `.text_overflow()` / `.max_lines()`，均按 setter 能力约束。
Text/Label 新增只读 `line_count()` / `overflowed()`；布局后端与字体服务未注入时，字体请求
变化也会失效并传给自定义 backend。逐字段样式 reset、完整 D6 和文本节点变换边界仍保留。
详见 [D6 §17](authoring_dsl_and_content_measurement.md#17-p41-文本作者入口与绑定替代契约2026-11-03第二个实施子批)。

2026-11-03 P4.1a 文本盒内对齐（experimental，增量）：新增 `text::TextVerticalAlign`
（top/center/bottom）、`TextStyle::vertical_align`（默认 top）、`Text::set_vertical_align()` /
`vertical_align()`，Label 继承共享实现；`NodeBuilder::text_align()` / `text_vertical_align()`
按 setter 能力约束开放，不用于复合组件内部文本。`TextStyle::approx_equals()` 比较新字段，
metrics cache 排除颜色与两轴对齐；纯绘制 `set_style` 不再标 layout 或重新整形，显式覆盖规则
保持现状。自定义 ITextLayoutBackend 须忽略颜色/对齐字段对排版结果的影响。
`Text::draw_in()` 明确使用已映射的 screen-space 盒子（修正文档误记的逻辑坐标），布局结果
保持逻辑尺寸；`draw_at()` 不应用两轴对齐，viewport scale 只应用一次。D6 其余作者能力/绑定/
测量设计仍在后续 P4.1，见 [P4.1a 契约](authoring_dsl_and_content_measurement.md#16-p41a-文本盒内对齐契约2026-11-03首个实施子批)。

2026-11-03 P3.3b2b 部分交付（experimental）：公开 scene/widget 签名未变。
SDL 服务现在把 begin 请求的 text/password/email/number 与 multiline 映射到
`SDL_StartTextInputWithProperties`；SDL host 默认声明 `SDL_IME_IMPLEMENTED_UI=composition`，
显式环境/宿主 hint 仍优先，候选列表由平台绘制。内部 SDL 服务新增可注入的启动函数用于验证
真实调用属性，仍归 internal，不构成作者 API。用途是会话开始时的快照/平台提示，不过滤提交
文本；活动会话中更改用途未增加动态刷新协议。Linux 实机结果与剩余边界见 D1 §5.5。

2026-11-02 P3.3b2a caret 输入区域（experimental，已实施）：`NanNode` 新增
`text_input_caret_rect()`（焦点节点局部逻辑矩形，允许刷新编辑区滚动），默认转发编辑目标，
`TextField`/`TextArea` 覆写以计入内边距/垂直居中/滚动。`ITextInputTarget` 的 caret 仍是
编辑目标局部坐标。`NanSceneTree::update_text_input_area(world_to_window = identity,
window = empty)` 新增可选宿主映射/窗口客户区边界，返回 `TextInputRequestResult`（原为 void）；
普通无参调用仍兼容，保存旧成员函数指针签名的调用方需调整。`NanWindow` 在布局后每帧传
viewport transform 与窗口逻辑尺寸，SDL 报告 composition + input_area 并调用
`SDL_SetTextInputArea`。软键盘/可见性反馈/遮挡仍 unsupported；实机验收见 P3.3b2b。

2026-11-02 P3.3b1 预编辑与密码用途显示（experimental，已实施）：`EditableText` 新增
`caret_at()`（布局局部点 → 提交值 caret，自动处理 composition/密码视觉映射）；
`TextInputPurpose::password` 现在把视觉文本按 grapheme 折叠为 `U+2022`，而 `value()`、剪贴板
与提交路径保持原始文本。`TextField`/`TextArea` 的指针命中改经该入口。caret 区域由 P3.3b2a 补齐；真实 IME 与
软键盘/遮挡平台验收仍归 P3.3b2b。

2026-11-01 P3.3a 文本输入会话协议（experimental，已实施）：新增
`scene/text_input_service.hpp`（`TextInputPurpose`/能力位/`TextInputSession`/
`ITextInputTarget`/`ITextInputService`/`ITextInputSessionSink`/`TextInputPlatformEvent`）。
`NanNode` 新增 `text_input_target()`；`NanSceneTree` 新增 `set_text_input_service()`、
`active_text_input_session()`、`text_input_session_active()`、`apply_text_input_event()` 与
`update_text_input_area()`；`FrameEvent` 新增 `scene::TextEditingEvent`（IME 组合更新）；
`IPlatformWindow` 新增带默认 nullptr 的 `text_input_service()`，自定义平台可继续不为文本
会话提供实现（committed text 走既有 `TextInputEvent` 路径）。P3.3a 当时只覆盖 SDL 桌面的
composition；P3.3b2a 增补 input_area。软键盘/遮挡仍未支持，真实 IME 验收见 P3.3b2b。

2026-10-31 P3.2a 焦点提示策略（experimental，已实施）：新增 `scene/focus_hint.hpp`
（`InputModality` / `FocusRequestReason` / `FocusRequestContext` / `FocusHintRequirement`）；
`NanNode` 新增虚查询 `focus_hint_requirement()`；`NanSceneTree` 新增 `input_modality()` /
`record_input_modality()`、`window_active()` / `set_window_active()`、
`focus_hint_always_visible()` / `set_focus_hint_always_visible()`、`should_show_focus_hint()`、
`focus_hint_context_visible()` 与 `set_focus(node, FocusRequestContext)`。
`FrameInput` 新增 `std::optional<bool> window_active`（平台窗口活动状态，宿主转交 scene）。
自定义宿主/平台应把 window focus 事件映射到该字段；焦点提示绘制应只消费 scene 的统一查询，
不要各自维护设备状态。证据与剩余边界见 [D1 第一阶段记录](focus_and_input.md#第一阶段实施记录2026-10-31p32a-核心批次)。

2026-10-31 P3.1c 有序输入帧（experimental，破坏性，已实施）：`app::FrameInput`
由按类型分数组改为 `std::vector<FrameEvent> events`，`FrameEvent` 是鼠标移动/按钮/滚轮、
键与提交文本的 `std::variant`。自定义平台按捕获顺序追加事件；宿主按同一顺序派发。
帧级 `pointer` / `modifiers` 保留为当前状态，不替代事件字段。逐事件 viewport 映射与
坐标/修饰键快照不变；`MouseEnter`/`MouseLeave` 仍由场景命中测试产生。证据见
D8 P3.1c（已归档于 git 历史）。

2026-10-29 P3.1b 键身份（experimental，破坏性，已实施）：新增
`foundation/input.hpp` 的 `LogicalKey` / `PhysicalKey`。`scene::KeyEvent` 改用类型化
逻辑键构造，增加物理键参数与查询；删除 int 构造、`keycode()` 和
`widget/key_codes.hpp`。自定义平台必须分别提供可用的两种身份与 press/release/repeat；
无法映射时使用 unknown，不伪造键。`is_pressed()` 仅初次按下，可重复导航/编辑使用
`is_press_or_repeat()`；单次激活/开合/提交不消费 repeat。完整行为见
D8 P3.1b（已归档于 git 历史）。

2026-10-29 P3.1a 输入快照（行为修复，无签名变更）：`FrameInput` 中的事件坐标与
修饰键是捕获时快照，独立 `pointer` / `modifiers` 是帧级当前状态。自定义平台仍按现有
接口填充事件；宿主将按钮/滚轮自己的坐标映射到逻辑空间，不再用帧末指针覆盖。
SDL 键事件消费原生 mod，鼠标事件消费队列修饰键状态。键身份、键生命周期和跨类型
保序未改变；实施证据见 D8（已归档于 git 历史）。

2026-10-22 P2.1a 构建表面变更：资源运行时通过 `resource_runtime_dep` 链接，协议核心可单独使用
`resource_core_dep`；扫描/manifest/packager 属于可选 `resource_build_dep`，不再由 `nandina_dep`
传递提供 scanner 实现。直接调用构建 API 的消费者须开启 `resource_tools` 并显式链接
`resource_build_dep`。`resource_package_format.hpp` 为 experimental 共享格式协议；旧
`SQLiteBackend::application_id/schema_version` 保留为同一常量的转发，包格式不变。
`NanApplicationConfig::resource_package` 默认值与外部 nanres 接入将在 P2.1b 单独迁移。

2026-10-23 P2.2a 后端协议变更（experimental）：`IResourceBackend::find()` / `open_stream()`
改返回带 `PublishGeneration` 与 `ResourceConsistency` 的 `ResourceSnapshot` /
`ResourceStreamSnapshot`，负结果也属于某个代次；新增 `generation_exhausted` 错误码。
`ResourceManager` 八个公开入口在 P2.2a 保持裸句柄返回，只在内部解包；作用域结果
（`ResolvedResource`/`ResolvedStream`、域令牌、歧义/过期错误）按 P2.2b 迁移。自定义后端
须返回一致的结果与代次；`non_snapshot` 结果不得仅凭作用域键进入共享内容缓存。

2026-10-23 P2.2b 作用域结果（experimental，破坏性）：`ResourceManager` 八入口改为返回
`ResolvedResource` / `ResolvedStream`，携带 `ResourceDomainToken`、`ResourceMountId`、
发布代次、一致性类别、记录 ID 与句柄；旧 `ResourceLookup`/`ResourceStreamLookup` 裸句柄别名
删除，消费者改用 `.resource` / `.stream`。新增 `resolve(const ResolvedResource&)` /
`resolve(const ResolvedStream&)`，只按原作用域重解析，过期返回 `expired_scope`；裸 ID 多重
挂载命中返回 `ambiguous_resource_id`，消息列出冲突挂载。缓存身份迁移（字体/图片/流）在
P2.2c，本批只做编译级消费者迁移。

2026-10-23 P2.2c 缓存身份（experimental，破坏性）：新增 `ResourceScopeIdentity`、
`scope_identity(...)` 与 `ResourceManager::domain()`。`text::FontFaceKey` 改为
`(ResourceScopeIdentity, face_index)`；`FontLoader::invalidate(ResourceId)` 改名为
`invalidate_wide(ResourceId)`，新增 `invalidate(const ResolvedResource&)`；直接
`ResourceHandle` 加载绕过共享 face 缓存，`non_snapshot` 来源不进入共享缓存。
`render::TextureCache` 新增 `load_resolved(const ResolvedResource&, options)`；资源异步加载在
后台解析后才形成作用域缓存键，`non_snapshot` 内容可上传但不索引、不保留。文本 key 的
`load_memory` 仍只用于调用方显式提供的非资源内存。

2026-10-24 P2.2d 缓存回收（experimental，增量）：`text::FontLoaderLimits{max_entries}` 为
FontLoader 提供有界 LRU，`cached_entries()` 返回当前关联数；访问时清扫 expired 域与已释放的
weak face，淘汰不销毁调用方持有的 face。`render::TextureCache` 新增 `sweep_expired()` 与
`invalidate(const ResolvedResource&)`；`begin_frame()`/`trim()` 执行 expired 域清扫，既有
`max_retained_entries`/`max_retained_bytes` 继续负责容量淘汰。资源异步加载改为解析/解码
两阶段，缓存命中不再解码或上传；pending 仍按域 + 逻辑 key + options 合并。

2026-10-24 P2.3a 资源身份（experimental，构建侧）：`resources.toml` 的 `[[resources]]` 新增
相对 `path`，与 `key` 一起构成显式 key→路径映射；显式映射优先于路径派生 key。资源构建核心
新增 `derive_resource_key(prefix, relative)` 与 `derive_resource_id(package_id, key)`；
后者使用版本前缀 + NUL + big-endian u32 长度 + package_id + key，SHA-256 截断 128 bit。
同 key 的旧 lock 保留原 ID，新 key 使用派生 ID；同一 `(package_id, key)` 的派生 ID 跨构建、
跨平台稳定（固定向量锁定），不同 key 即使内容相同也各得独立 ID。扫描新增
`ResourceScanOptions::mapped_paths`：显式映射拥有的文件不再派生 key、不报扫描诊断；
`resource_path_identity(...)` 统一路径身份比较（Windows 上按 ASCII 折叠大小写）。
`--rewrite-lock`、构建目录迁移与碰撞注入在 P2.3b。

2026-10-24 P2.3b lock 迁移（构建侧）：`nanres scan/validate/pack` 新增 `--lock <path>`；
构建 helper 将 lock 写到 `<output>.lock.toml`，普通构建不再写源码树。旧随机 ID 的 lock 会被
检测并失败，只有 `nanres scan --rewrite-lock` 显式迁移；两个标志仅在 manifest 模式生效，
原始扫描覆盖下返回用法错误。加载 lock 遇到同 ID 不同 key 或同 key 不同 ID 会列出冲突；lock
的包 ID 与 policy 不一致时先报包不匹配。相同策略/资产的独立重建得到逐字节相同的 lock，
无变化不重写 lock 或 `resource-location.json`。

2026-10-25 P2.3c 作者常量头（experimental，构建侧）：新增 `nanres keys --header <path>`，
从 `resources.toml` 与扫描结果生成只含逻辑 key 的 `inline constexpr std::string_view`
常量头；规范 key 与 `[aliases]` 都会生成，不含内部 ID、摘要、源路径或安装位置。命名空间为
`nandina::resource_keys::pkg_<package-id>`（`.`/`-`/`_` 分别转义为大写
`DOT`/`DASH`/`UNDERSCORE`），符号为 `RESOURCE_` 加大写 key。两个 key 折叠成同一符号时命令失败并列出双方，不静默改名；
内容未变化时不重写文件。`keys` 只接受 `--header`，`--root` 等扫描覆盖和其它命令的
`--header` 均返回用法错误。该头是可选构建输入，不影响只用运行时 key 的应用。

2026-10-25 P2.4 示例应用（构建侧，非 SDK API）：`examples/lab` 随普通 UI 构建默认参与，
一个可执行文件包含登录/注册、笔记、Focus 计时器、图片预览与确认弹窗。它要求 `build_ui=true`、
SDL3 和资源工具链；资源包与生成常量头由 Meson 在链接/编译前生成。示例不是 SDK 安装内容；
lab 本身不承诺密码掩码，notebook 在 P3.3b1 后已通过 `TextInputPurpose::password` 显示掩码，
但示例仍不承诺真实认证或跨会话持久化。

2026-10-28 示例应用演进（同样是构建侧变化，非 SDK API）：`examples/lab` 已退役，由
`examples/notebook` 接替（个人笔记软件，数据层先行）。notebook 要求 `build_ui=true`、资源工具链
和 `resource_sqlite=enabled`（应用数据库与迁移包都走 SQLite），因此在关闭 SQLite 或关闭工具的
配置里用 `-Dexamples=false` 跳过；`notebook-data` 数据层测试随 `examples` 一起构建，Windows 上
可正常运行。P2.4 的 `examples/lab` 验收记录保留为历史。

| 等级 | 含义 | 稳定性承诺 | 谁可以包含 |
| --- | --- | --- | --- |
| `public` | 推荐使用的接口 | alpha 内也尽量不破坏；破坏时给迁移说明 | 应用代码、示例、下游宿主 |
| `experimental` | 允许外部使用，但接口仍会调整 | 明确标注可能变更；变更需要迁移说明 | 愿意跟进的宿主/适配器作者 |
| `internal` | 为构建与内部实现携带，不是契约 | 无 | 仅框架自身（含 probe、开发工具） |

规则：

1. **internal 头不得出现在 public/experimental 头或公开签名里**；需要暴露类型时要么前移类型，
   要么把它提升为 experimental 并说明。
2. **public/experimental 头必须能在 SDK 消费环境里独立包含**（只带自己需要的依赖）。
   仓库已有先例：`foundation/motion/spec.hpp` 承担独立包含测试，文本头退出时也保留了
   canonical 独立包含测试 —— 这条机制复用即可，不需要新造。
3. **新增框架头文件必须有分类**，没有分类直接失败（见 §4）。

## 3. 当前决策（2026-10-17）

| 头文件 | 等级 | 理由 |
| --- | --- | --- |
| `app/platform_window.hpp` | **experimental public** | 自定义宿主、平台适配器和窗口测试替身有真实外部用途；它已经是应用注入平台实现的接口。D8 会调整输入模型，所以允许变更但明确标注 |
| `render/recording_device.hpp` | **internal** | 目前服务后端取证：字符串记录格式、成本与行为都不是对外契约。外部使用者仍可用公开的 `IRenderDevice` + `NanWindow::set_render_device_wrapper()` 自己实现装饰器。确有下游诊断需求时再提升为 experimental |

把 `platform_window.hpp` 藏成 internal 并不符合实际用途（它本来就是给宿主实现方用的），
而把 `recording_device.hpp` 提升为 public 会让一个取证格式变成长期负担。两者的正确等级不同，
不能"统一处理"。

## 4. 门禁体系（**2026-10-18 落地，2026-11-27 扩充模块 DAG 与第三方头隔离**）

| 门禁 | 检查什么 | 失败表现 |
| --- | --- | --- |
| 分类完整 | `nandina/**/*.hpp` 每个都在清单里恰好一条 | 新头未分类 / 陈旧条目 / 非法等级 → 失败（不是警告） |
| 表面不越界 | public/experimental 头不 `#include` internal 头（含相对路径、`-I../nandina` 模块根与 `<nandina/...>` 规范化解析），且不引入未豁免的第三方/目录外头（仅豁免 `foundation/json.hpp -> <nlohmann/json.hpp>`） | 内部头或第三方头泄漏 → 失败 |
| 模块单向 DAG | 全仓 `nandina/**/*.{hpp,cpp}` 跨模块 `#include` 必须满足 `ALLOWED_MODULE_DEPS` 严格单向无环图 | 向上或环形模块依赖 → 失败 |
| 独立可包含 | 每个 public/experimental 头用一个只包含它的 TU 做 `-fsyntax-only` | 缺依赖/隐式前置 → 失败 |

落点：清单 `tools/header_surface.toml`（当前 213 条，含 `level`、可选 `reason`、可选 `requires`；
首次落地时为 188 条），
脚本 `tools/check_headers.py`，注册为 `header-surface`（`integration`，实测约 16 s，8 路并行）。
用法：

```bash
tools/check_headers.py --source . --write                 # 新头补默认等级，陈旧条目清理
tools/check_headers.py --source . --build-dir buildDir    # 三条门禁全跑（CI 走这条）
tools/check_headers.py --source . --skip-compile          # 无构建目录时只跑前两条
```

实现要点：

- **编译器跟随构建配置**：独立头检查在构建目录执行 Meson 记录的 host C++ 编译命令，
  保留启动器和固定参数。单独提供编译数据库、缺少 Meson 编译器元数据时沿用 `c++`。
- **编译 flag 不手写第二份**：从 `compile_commands.json` 汇总 `-I`/`-isystem`/`-D`/`-std=`，
  所以 spdlog/SDL3 等 include 路径自动正确。
- **可选功能用 `requires` 表达**：例如 `physics2d/physics_world2d.hpp` 标 `requires = "physics2d"`，
  该选项关闭时跳过独立可包含检查并打印跳过原因，而不是硬编码依赖的 include 路径。
- **故障注入已验证**：新增未分类头 → 失败；`button.hpp` 包含 `internal/focus_scope.hpp` → 失败并指出
  两端；破坏 `geometry.hpp` → 独立可包含失败（并级联到包含它的头）。
- **"internal 头不出现在公开签名里"仍靠评审**：脚本只能检查 include 方向，看不到类型出现在签名中；
  这一条写在这里，避免被误认为已自动化。

### 4.1 首次运行发现的真实违规与处理

`popover.hpp` / `hover_card.hpp` / `dropdown_menu.hpp` 曾在公开签名里使用
`OverlayPlacement` / `OverlayAlignment`，而定义它们的是
`nandina/widget/internal/anchored_positioner.hpp`。**2026-12-05 v1.0 收口批已闭环**：两个枚举
升格到公开头 `nandina/widget/overlay_placement.hpp`（experimental），`anchored_positioner.hpp`
退回 internal，公开头只保留内部定位选项的前置声明，不再内联包含 internal 头。

**清单描述支持范围，`sdk_bundle.py` 描述构建闭包。** 将来提供安装式 SDK 时，由这份清单生成
公共 include 树，而不是再维护第二份"安装头列表"。

### 4.2 DataTable 公共导出（3b③ + 2026-11-21 路径收口）

3b③ 将下列八个数据视图头从 `internal` 提升为 `experimental`，2026-11-21 数据视图作者体验批
将其与批 6 的 `tree_model.hpp` 一并从 `nandina/widget/internal/` 迁至正式 `nandina/widget/`
路径（不保留 `internal/` 转发别名）：

| 头文件 | 公共内容 |
| --- | --- |
| `widget/data_identity.hpp` | `RowId`/`ColumnId`/`CellId`/`ModelIndex` 与三个 `std::hash` 特化 |
| `widget/row_model.hpp` | `RowRange`、`IRowModel`、`RowModelBase`、`TypedRowModelBase`、类型令牌 |
| `widget/data_table_column.hpp` | `DataTableColumn`、排序策略/状态、typed 列构造糖 |
| `widget/item_delegate.hpp` | `IItemDelegate`、`ItemBinding`、`TypedItemDelegate`、带选中/当前格视觉的 `TextItemDelegate` |
| `widget/header_delegate.hpp` | `IHeaderDelegate`、`HeaderBinding`、默认表头 delegate |
| `widget/table_selection_model.hpp` | 二维单元格选择协议与实现 |
| `widget/grid_navigation.hpp` | 二维键盘导航数学 |
| `widget/data_table.hpp` | 虚拟化 `DataTable` 组件（含 `selection_changed()`、`sort_changed()`） |
| `widget/tree_model.hpp` | `ITreeModel`、`TypedTreeModelBase`（批 6 新增） |

`item_host.hpp` 继续为 `internal`：它是 delegate 控件组合工具，不进入公共参数或返回值。
`data_table.hpp` 只把它前置声明为私有成员类型，并在 `.cpp` 中持有完整定义和 out-of-line 析构；
测试专用的表头宿主访问器已从公共类移除，测试改由 `header_node(id)->parent()` 观察框架 wrapper。

公共哈希承诺是容器语义，不是数值稳定性：相等身份必须得到相等哈希，并可直接用于
`unordered_map`/`unordered_set`；不得把哈希值序列化、跨进程比较或当作身份。身份持久化仍使用
`RowId::value`、`ColumnId::value` 与 `CellId` 字段。内部 hasher 只保留为公共 `std::hash` 的薄包装。

验收使用三层证据：`header-surface` 检查分类、包含方向和九个头独立可编译；`data-public-api`
由作者路径定义 typed model/item/header delegate 并通过 `ui.make<DataTable/ListView/TreeView>()`
创建组件；`sdk-vendored-consumer` 在打包后的下游 SDK 中运行 `data-api=1`/`list-api=1`/`tree-api=1`
消费探针。

### 4.3 TreeView（批 6）

批 6 新增 `widget/tree_model.hpp` 与 `widget/tree_view.hpp`（均已在 `widget/` 下按 experimental
导出）。`ItemState` 增量 `depth`/`has_children`/`expanded`（DataTable/ListView 恒为 0/false）。
2026-11-21 作者体验批已为 `DataTable`、`ListView`、`TreeView` 补齐 `ComponentTraits`（通过
`ui.make<...>()` 构造，`controls.hpp` 与 `showcase/component_catalog.hpp` 同步收录）。契约见
[数据组件](data_components_and_virtualization.md) §10。公共消费由 `data-public-api` 的
TreeView 用例与 SDK consumer 的 `tree-api=1` 探针覆盖。

### 4.4 Accordion（批 7）

批 7 新增 `widget/accordion.hpp`（experimental）：`Accordion`、`AccordionMode`、
`AccordionSection`。组合 `Collapsible`（触发器 Button + 内容宿主），无新配方；
`ui.make<Accordion>()` 入口，`set_sections` 事务性替换并保留同 id 的 open 状态。契约见
[折叠内容组件](disclosure_components.md) §7。打包 SDK consumer 通过静态/共享 SDL3
两种链接运行 `accordion-api=1` 探针。

### 4.5 布局工厂子项简写与单子项 `child()` 查询（2026-11-21）

在既有 experimental 头 `widget/authoring.hpp`、`widget/build_context.hpp` 与 `widget/layout.hpp`
上做纯增量扩展（头文件计数维持 215 = 199 experimental + 16 internal）：

- `BuildContext` 与 `widget::authoring` 新增 `wrap(axis = LayoutAxis::horizontal)`，以及多子项
  （`row`/`column`/`stack`/`anchor_canvas`/`wrap`/`flex`/`grid(columns, ...)`）和单子项
  （`center`/`padding(insets, ...)`/`surface`/`expanded`/`flex_item`/`scroll_view`）的构造期子项
  简写重载（契约见 [D6 §7、§19](authoring_dsl_and_content_measurement.md#7-布局工厂的子项简写2026-11-21-已实施)）。
- `Padding`（含子类 `Surface`）、`Center`、`Expanded`、`FlexItem` 新增只读
  `child() const -> scene::NanControl*`，与 `ScrollView::child()` 的查询语义对齐。

### 4.6 Sheet（批 8，v1）

批 8 新增 `widget/sheet.hpp`（experimental；头文件总数 216 = 200 experimental + 16 internal）：
`Sheet`、`SheetSide { top, right, bottom, left }`。复用 `OverlayHost` / `DismissLayer` /
`FocusScope` 与 `DialogRecipe` / `DialogRecipeRule`（无新配方，贴边默认直角 `radius = 0`），
内部面板 `internal::SheetPanel` 封装在 `widget/sheet.cpp` 中，不暴露到公共签名。提供
`ComponentTraits<Sheet>`（`ui.make<Sheet>(...)`）并收录于 `showcase/component_catalog.hpp`
（公开组件数 44）。契约见 [Dialog 与 Sheet 契约](dialog_migration.md#sheet贴边模态抽屉v1)；
打包 SDK consumer 静态/共享 SDL3 均运行 `sheet-api=1` 探针。

### 4.7 AspectRatio 与 Resizable（批 9，v1）

批 9 新增 `widget/aspect_ratio.hpp` 与 `widget/resizable.hpp`（均为 experimental；头文件总数
218 = 202 experimental + 16 internal）：

- `AspectRatio`：单子项固定宽高比布局容器，在 `on_layout()` 中吸收父级紧槽位并按 `LayoutAlignment`
  将子控件布局于最大内接 `ratio()` 矩形；提供 `ui.aspect_ratio(...)` / `authoring::aspect_ratio(...)`
  与 `ComponentTraits<AspectRatio>`。
- `Resizable`：双栏比例驱动可调分割容器（`first_child` / `second_child`，内部分隔条 `Handle` 封装于
  `widget/resizable.cpp`，不暴露 `internal/` 头；不新增主题配方，直接复用语义色），支持拖拽、双击重置、
  键盘方向键/Home/End 与 `Role::slider` 无障碍动作；提供 `ui.resizable(...)` / `authoring::resizable(...)`
  与 `ComponentTraits<Resizable>`（含 `Signal<float>` 双向绑定）；收录入 `showcase/component_catalog.hpp`
  （公开组件数 46）。契约见 [D6 §20](authoring_dsl_and_content_measurement.md#20-批-9aspectratio-与-resizable-容器2026-11-23)；
  打包 SDK consumer 静态/共享 SDL3 均运行 `aspect-ratio-api=1` 与 `resizable-api=1` 探针。

## 5. 破坏性变更的记录方式

图片批同时有两处**破坏性 API 变更**，都要登记：

| 变更 | 位置 | 迁移说明 |
| --- | --- | --- |
| 删除 `make_image_decoder()` | `IPlatformWindow`（experimental public） | 改为应用服务注入 `IImageDecoder`（2026-10-20 已删除，含两后端 override） |
| 删除 `make_raylib_image_decoder()` | `render/image_decoder.hpp`（experimental public） | 默认实现改为 `render::make_cpu_image_decoder()`（stb，后端无关） |
| `supports_image_loading()` → `supports_direct_image_loading()` | `IRenderDevice`（experimental public） | 语义收窄为"设备自己解码直载"，默认 false |
| 新增 `supports_rgba_texture_upload()` | `IRenderDevice` | SDL/raylib 均为 true；`Image` 用三项能力选择服务路径 |
| 新增 `NanApplication::image_decoder()` / `set_image_decoder()` | `app`（experimental public） | 默认注入 CPU 解码器，应用可替换；无热切换（窗口打开时快照） |
| 删除 `make_raylib_device()` 与 `raylib_device.hpp` | `render/backends`（experimental） | 使用 SDL3，或实现并注入自己的 `IPlatformWindow` / `IRenderDevice` |
| 删除 `WindowBackend::raylib` | `app/window_config.hpp`（experimental） | 改为 `automatic` / `sdl3`；`sdl3` 保留原数值 2。环境变量中的 raylib/未知值明确报错，不能静默选择另一路径 |
| 默认 SDL3 静态链接 | Meson / SDK | `sdl3_linkage=shared` 可恢复共享模式；关闭 SDL3 时无内置窗口后端，`showcase=false`，应用在 `open()` 前注入平台 |
| `NanApplicationConfig::resource_package` 默认值 | `app`（experimental public） | 默认从 `"resources.db"` 改为**空**：启动不再自动发现/打开包；需要自动开包时显式设置。迁移：依赖旧默认值的应用显式写 `"resources.db"`，或改用注入 |
| 新增 `NanApplication::mount_resource_backend()` | `app`（experimental public） | 在窗口/字体/图片首次消费前注入自定义后端；后端由应用保活 |
| `resource_tools=false` / `external_nanres` | Meson 构建表面 | 关闭本地工具时 `nandina_resource_toolchain` 仅在提供外部工具时存在；外部工具须通过 `nanres schema`（值 1）与 `--version` 握手，否则配置期失败 |
| 新增 `nanres schema` / `nanres --version` | `nanres` CLI（构建期工具） | 供外部工具握手与诊断；不属于应用运行时 API |
| `supports_image_loading()` 收窄 + 新增 RGBA 上传查询 | `IRenderDevice`（设备实现方接口） | 原先判断"能不能显示图片"的调用方，改为分别查询解码服务、设备直载、设备 RGBA 上传三项，见 D7（已归档于 git 历史）。 |
| `BuildContext::for_each()` 返回类型（批 4） | `widget/build_context.hpp`（experimental public） | 改为直接构造 `ForEach<Item, Key, Node>`；`.build()` 返回 `std::shared_ptr<ForEach<...>>`（原 `ListView<...>`）。参数、约束、key/create/update 回调与行为不变；`auto` 调用无需迁移，显式声明 `ListView`/`NodeBuilder<ListView<...>>` 的下游代码需改为 `ForEach`。旧 `ListView` 保留至批 5 退役 |
| `widget/list_view.hpp` 模板 `ListView<Item, Key, NodeT>` 退役（批 5） | `widget/list_view.hpp`（experimental public） | 改为非模板 `ListView`（`IRowModel` + `IItemDelegate` + `SelectionModel<RowId>`；统一行高、自持纵向视口）。`BuildContext::for_each()` 保持批 4 的 `ForEach` 实现；`ListDataModelSource` 概念移到 `declarative.hpp`；`authoring.hpp` 不再传递包含 `list_view.hpp`，下游需显式包含。`VirtualListView` 已在批 6 退役 |
| `widget/virtual_list_view.hpp` 与模板 `VirtualListView<Item, Key, NodeT>` 移除（批 6） | `widget/virtual_list_view.hpp`（experimental public） | 改用非模板 `ListView`（`IRowModel` + `IItemDelegate` + `SelectionModel<RowId>`；统一行高、自持纵向视口）。原有虚拟化/选择行为由 `list-view` 与 `uniform-row-window` 测试覆盖；`set_source`/typeahead 等模板入口不再提供 |
| 9 个数据视图 experimental 头从 `widget/internal/` 迁至 `widget/`（2026-11-21） | `widget/{data_identity,row_model,tree_model,item_delegate,header_delegate,data_table_column,table_selection_model,grid_navigation,data_table}.hpp`（experimental public） | 将 `#include <nandina/widget/internal/...>` 改为 `#include <nandina/widget/...>`；命名空间与符号不变，不保留 `internal/` 转发别名 |

项目处于 alpha、源码集成、不承诺旧入口长期兼容，因此：

- **不保留**一个仍可 override、但框架已不再调用的虚函数 —— 那是最难发现的静默失效；
- 迁移说明只表达一件事：原来由自定义平台 override 提供的解码器，改为应用服务注入；
- 库内实现、测试替身、下游样例一次改完，要求重新编译。

退役后清单为 182 个头文件，其中 10 个 internal（清单随后续批次增长，当前为 222 个头文件：
**201 experimental + 21 internal**。九个数据视图头均已位于正式 `widget/` 路径；`item_host`、
`anchored_positioner` 与 `uniform_row_window` 均保持 internal；浮层定位枚举已提升到公开头
`widget/overlay_placement.hpp`）。生成模板归 NandinaCLI；
框架维护 [`sdk_app` 消费 fixture](../../tests/fixtures/sdk_app/README.md)，不维护第二份模板。

## 6. 不要越界声明的事

- 门禁已实现，但它**不检查签名**：internal 类型出现在公开签名里仍要靠评审（见 §4）；
- 不要把"文件在 SDK 里"当成"支持范围已定义"；
- 不要用本清单代替构建闭包校验（SDK 仍必须包含构建所需的 internal 头）；
- 提升等级是**决策**，不是 `--write` 的副作用：`--write` 只补默认值（`detail/`、`internal/` 归
  internal，其余 experimental），理由与例外必须人来写。

2026-11-06 第 3 步复核补修（已随 `40d0721` 提交）：文件导入采用同一 manager 提交的暂存目录/选择/
style，member ID 增加 `/families/x<family-hex>`，各文件家族成员独立；家族切换不重归属。
旧初稿的非家族 styles ID 拼写继续用于独立主题。过长别名 expected 诊断，槽位冲突显式
appearance_mismatch。manager 的目录/选择/active ID 是借用视图，任何成功写入后需重新查询；
读取跨写入的内容应持有复制值或 shared content。文件字体注册沿用主题提交后的独立流程。
