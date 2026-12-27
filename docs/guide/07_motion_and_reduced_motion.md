# 添加过渡动画并尊重减弱动效偏好

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与避坑提要；示例代码与正文由维护者补充后协作完善。

<!-- 导语：恰当的微交互过渡能让状态变化更直观，但滥用会拖慢布局、消耗电量，也会对前庭敏感用户造成不适。本篇讲清 NandinaUI 1.0 的声明式动效路径与减弱动效（`reduced_motion`）契约。 -->

## 你会学到

- 使用声明式 `.behavior(path, motion::tween(...))` 与 `.spring(path, motion::spring()...)` 为属性变化自动补间。
- 使用 `authoring::parallel` / `sequential` / `stagger` 与 `.group(...)` 编排多属性入场/退场动画组（`NanAnimation`）。
- 识别推荐的低开销动效属性路径（`visual::opacity`、`visual::translate`、`visual::scale`、`visual::container.*`），避开逐帧触发重排/文本重整形的高成本属性。
- 理解 `MotionPreference`、`ThemeManager::reduced_motion()` 与 `NanNode::on_theme_motion_changed(...)`，让自定义动效与内置组件一致地响应减弱动效偏好。

## 开始之前

- 建议先阅读：[用信号驱动界面更新](../getting_started/6_signal_system.md)、[主题、字体与资源入门](../getting_started/8_theme_and_resources.md)
- 涉及组件：[`Button`](../components/button.md)、[`Spinner`](../components/spinner.md)、[`Card`](../components/card.md)、[`Collapsible`](../components/collapsible.md)
- 相关原理：[主题与样式](../references/theme_and_styling.md)、[窗口与应用生命周期](../references/application_and_window.md)

## 第一步：用 `.behavior` 与 `.spring` 添加声明式属性过渡

- 在声明式构建链上直接配置补间：固定时长缓动用 `.behavior(path, motion::tween(0.22F).easing(motion::ease_out))`，物理回弹用 `.spring(path, motion::spring().stiffness(280.0F).damping(24.0F))`（注意：弹簧仅支持浮点标量路径，由 `property::Springable` 编译期约束）。
- 之后只需通过 `widget::property::write(node, path, target)` 或响应状态更新写入目标值，框架会自动交给场景树的 `scene::AnimationHost` 驱动，无需手写 `on_frame(dt)`。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示在 Card / Surface / Button 上配置
// .behavior(visual::opacity, motion::tween(0.2F).easing(motion::ease_out))
// .spring(visual::container.radius, motion::spring(280.0F, 24.0F))
// 并由按钮或 Signal 切换目标值。
```

## 第二步：用 `parallel` / `sequential` / `stagger` 编排动画组

- 使用 `widget::authoring::to(path, target, spec)` 与 `keyframes(path, frames)` 描述单步动画，再用 `parallel(...)`、`sequential(...)` 或 `stagger(interval, ...)` 组合为 `NanAnimationSpec`（同一动画组内不可重复同一属性路径）。
- 在构建器上调用 `.group(spec)` 生成 `NanAnimation` 句柄：它内部只持有 `std::weak_ptr<Node>`，可安全按值捕获进按钮或事件回调，调用 `anim.play()` 在节点仍在树内时重放，节点已卸载时安全返回 `false`。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示 authoring::parallel(
//   authoring::to(visual::opacity, 1.0F, motion::tween(0.25F)),
//   authoring::to(visual::translate, foundation::NanPoint{0.0F, 0.0F}, motion::tween(0.25F))
// ) 搭配 builder.group(...) 与 anim.play()。
```

## 第三步：遵守性能边界与 `reduced_motion` 减弱动效契约

- **首选呈现层属性**：`visual::opacity`、`visual::translate`、`visual::scale` 与盒模型外观（`visual::container.fill` / `border_color` / `border_width` / `radius`）仅影响绘制或变换，不触发整树重排与文本重新整形。
- **接入减弱动效偏好**：应用可在设置页调用 `theme_manager.set_motion_preference(theme::MotionPreference::system | full | reduced)`；当系统或用户开启减弱动效时，`ThemeManager` 会通过 `ThemeInvalidation{.motion = true}` 通知场景树，立即结束在途 `AnimationHost` 轨道、取消 `Button` 涟漪并冻结 `Spinner` 旋转（避免无谓唤醒 `FrameMode::on_demand`）。
- 若你在自定义 `NanControl` 中手写了 `on_process(dt)` 动画，务必覆写 `on_theme_motion_changed(const theme::ThemeManager& manager)` 并在 `manager.reduced_motion()` 为真时立刻收敛到终态、停止逐帧调度。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示设置页切换 MotionPreference（system / full / reduced），
// 以及自定义节点读取 theme_manager.reduced_motion() 与覆写 on_theme_motion_changed。
```

## 完整示例

<!-- TODO: 补充一个对比 tween / spring / 动画组，并带“减弱动效”切换开关的可运行示例。 -->

## 什么时候不要这样做

- **逐帧动画 `visual::label.font_size` 或频繁改动引发重排的布局尺寸**：逐帧改变字号会不断触发 HarfBuzz 文本整形与字形图集光栅化，直接拉高帧时间；放大/缩小视觉效果应改用 `visual::scale`。
- **对 `NanPoint` / `NanColor` 等非浮点标量路径调用 `.spring(...)`**：1.0 的 `SpringSpec` 仅支持浮点路径（如 `visual::opacity`、`visual::container.radius`、`visual::container.border_width`），编译期会被 `Springable` 约束拒绝；二维位移或颜色过渡请使用 `.behavior(..., motion::tween(...))`。
- **忽略 `reduced_motion` 而在 `on_process(dt)` 中无条件循环重绘**：这不仅违背无障碍偏好，还会阻止 `FrameMode::on_demand` 进入空闲事件休眠，造成笔记本持续耗电。
- **把 `NanAnimation` 用来替代高频拖拽跟手交互**：拖拽跟手（如 `Resizable` 或自定义滑块）应直接映射指针位置，仅在松手吸附或展开收起时使用过渡动画。

## 常见问题

- **Q：在 `Button` 等组件上绑定 `visual::opacity` / `visual::translate` / `visual::scale` 时，为什么无需担心组件隐藏了基类 `visual_part`？**
  A：<!-- TODO: 说明声明式 `.behavior` / `widget::property::write` 内部已对 `scene::visual::node_t` 做统一转发。 -->
- **Q：开启 `MotionPreference::reduced` 后，正在播放中的动画会停在半路吗？**
  A：<!-- TODO: 说明 `AnimationHost` 会立即收敛到终态并清理在途轨道，保证界面状态完整而非卡在中间帧。 -->
- **Q：动画播放结束后，窗口会自动恢复低功耗休眠吗？**
  A：<!-- TODO: 说明 `FrameMode::on_demand` 在 `AnimationHost` 无活跃轨道且无脏绘时自动回到事件阻塞等待。 -->

## 延伸阅读

- 相关专题：[定制品牌主题、明暗切换与 `styles.toml`](08_theming_and_branding.md)、[组织浮层、弹窗与菜单交互](03_overlays_and_menus.md)
- 组件参考：[`Button`](../components/button.md)、[`Spinner`](../components/spinner.md)、[`Collapsible`](../components/collapsible.md)
- 原理参考：[主题与样式](../references/theme_and_styling.md)、[窗口与应用生命周期](../references/application_and_window.md)
