# 添加过渡动画并尊重减弱动效偏好

在 NandinaUI 中添加流畅过渡不需要手写 `on_process(dt)` 插值循环：直接用声明式 `.behavior(...)` / `.spring(...)` 或动画组 `.group(...)` 驱动表现层属性，既不会触发高成本重排，也能自动尊重系统与用户的减弱动效偏好（`reduced_motion`）。

## 你会学到

- 用 `.behavior(path, motion::tween(...))` 和 `.spring(path, motion::spring()...)` 给属性加上丝滑过渡。
- 用 `authoring::parallel` / `sequential` / `stagger` + `.group(...)` 编排可重复播放的入场动画组。
- 选对零重排的动效路径（`visual::opacity`、`visual::translate`、`visual::scale`、`visual::container.*`）。
- 切换与响应 `MotionPreference` / `reduced_motion()`。

## 开始之前

- 建议先阅读：[用信号驱动界面更新](../getting_started/6_signal_system.md)、[主题、字体与资源入门](../getting_started/8_theme_and_resources.md)
- 涉及组件：[`Button`](../components/button.md)、[`Spinner`](../components/spinner.md)、[`Card`](../components/card.md)、[`Collapsible`](../components/collapsible.md)
- 原理延伸：[主题、设计系统与样式覆盖](../references/theme_and_styling.md)、[窗口与应用生命周期](../references/application_and_window.md)

---

## 第一步：用 `.behavior` 与 `.spring` 声明属性过渡

在构建链上直接挂载补间策略，之后通过 `widget::property::write(...)` 写入目标值即可自动播放动画（注意：`.spring(...)` 仅适用于浮点标量路径，如 `opacity`、`container.radius`）：

```cpp
#include <nandina/foundation/motion/easing.hpp>
#include <nandina/foundation/motion/spec.hpp>
#include <nandina/widget/visual_property.hpp>

auto box = ui.surface(ui.make<widget::Label>("点击按钮观察过渡"))
    .width(scene::fill)
    .height(84.0F)
    .behavior(
        widget::visual::opacity,
        motion::tween(0.24F).easing(motion::ease_out)
    )
    .spring(
        widget::visual::container.radius,
        motion::spring().stiffness(280.0F).damping(22.0F)
    )
    .build();

auto box_weak = std::weak_ptr<widget::Surface>(box);

// 在按钮回调中写入目标值，自动触发缓动与弹簧：
auto trigger = ui.make<widget::Button>("切换形态")
    .on_click([&expanded, box_weak] {
        const bool next = !expanded.peek();
        expanded.set(next);
        if (const auto node = box_weak.lock()) {
            widget::property::write(*node, widget::visual::opacity, next ? 0.65F : 1.0F);
            widget::property::write(*node, widget::visual::container.radius, next ? 24.0F : 8.0F);
        }
    });
```

---

## 第二步：用 `parallel` / `sequential` / `stagger` 编排动画组

需要卡片入场或强调反馈时，用 `authoring::parallel(...)`（或 `sequential` / `stagger(interval, ...)`）组合关键帧或目标步骤，再调用构建器的 `.group(...)` 得到轻量句柄 `NanAnimation`。它内部只持 `std::weak_ptr`，可以放心按值捕获进按钮回调随时 `.play()`：

```cpp
#include <nandina/widget/animation_authoring.hpp>

auto card_builder = ui.make<widget::Card>()
    .width(scene::fill)
    .child(ui.make<widget::Label>("入场动画卡片"));

auto entrance_anim = card_builder.group(widget::authoring::parallel(
    widget::authoring::keyframes(
        widget::visual::opacity,
        {
            {.time = 0.0F, .value = 0.2F},
            {.time = 0.30F, .value = 1.0F},
        }
    ),
    widget::authoring::keyframes(
        widget::visual::translate,
        {
            {.time = 0.0F, .value = foundation::NanPoint{0.0F, 18.0F}},
            {.time = 0.30F, .value = foundation::NanPoint{0.0F, 0.0F}},
        }
    ),
    widget::authoring::keyframes(
        widget::visual::scale,
        {
            {.time = 0.0F, .value = foundation::NanPoint{0.96F, 0.96F}},
            {.time = 0.30F, .value = foundation::NanPoint{1.0F, 1.0F}},
        }
    )
));

auto card = card_builder.build();

// 任意时机重放（若节点已离树，play() 安全返回 false）：
auto replay_btn = ui.make<widget::Button>("重放入场动画")
    .on_click([entrance_anim] { (void)entrance_anim.play(); });
```

---

## 第三步：接入并尊重 `reduced_motion` 减弱动效偏好

NandinaUI 默认自动跟随操作系统的减弱动效设置；你也随时可以在设置页让用户手动覆写：

```cpp
auto& themes = ui.theme_manager();
auto& theme_state = ui.theme_state();
auto& reduced_now = ui.computed([&theme_state] { return theme_state.reduced_motion(); });

auto motion_switch = ui.make<widget::Switch>("启用减弱动效")
    .checked(reduced_now)
    .on_change([&themes](bool reduced) {
        themes.set_motion_preference(
            reduced ? theme::MotionPreference::reduced : theme::MotionPreference::full
        );
    });
// 恢复跟随操作系统设置：themes.set_motion_preference(theme::MotionPreference::system);
```

开启 `reduced_motion` 后：
- 所有在途 `AnimationHost` 轨道会立刻收敛到终态；
- `Button` 取消水波纹、`Spinner` 冻结旋转且不再每帧唤醒窗口。

如果你在自定义 `NanControl` 中手写了 `on_process(dt)` 动效，请覆写 `on_theme_motion_changed(const theme::ThemeManager& manager)`，在 `manager.reduced_motion()` 为真时立刻收敛到终态并停止调用 `request_next_frame()`。

---

## 完整可运行示例

包含 `.behavior` 缓动、`.spring` 弹簧、`.group` 并行入场动画组以及 `MotionPreference` 实时切换的完整工程：

- 源码：[`guides/07_motion_and_reduced_motion/main.cpp`](https://github.com/CvRain/NandinaExample/tree/main/guides/07_motion_and_reduced_motion)
- 本地编译运行：

```bash
meson compile -C buildDir guide_07_motion_and_reduced_motion
./buildDir/guides/07_motion_and_reduced_motion/guide_07_motion_and_reduced_motion
```

---

## 什么时候不要这样做

- **逐帧动画 `font_size` 或频繁触发布局尺寸变化**：逐帧改字号会不断触发 HarfBuzz 文本整形与字形光栅化；缩放视觉效果一律改用 `visual::scale`。
- **对 `NanPoint` / `NanColor` 调用 `.spring(...)`**：1.0 的 `SpringSpec` 仅支持浮点标量路径（编译期受 `Springable` 约束），位移和颜色过渡请改用 `.behavior(..., motion::tween(...))`。
- **在自定义 `on_process(dt)` 中无视 `reduced_motion` 持续调用 `request_next_frame()`**：既违背无障碍偏好，又会阻止 `FrameMode::on_demand` 进入空闲休眠，显著增加待机耗电。
- **把补间动画用在高频鼠标拖拽跟手上**：拖拽（如分隔条、滑块）应直接映射指针坐标，只在松手吸附或展开收起时使用过渡动画。

## 常见问题

- **Q：开启 `MotionPreference::reduced` 时，播到一半的动画会卡在半路吗？**
  A：不会。`AnimationHost` 会把所有活跃轨道立即推到终态并清理，界面不会停在半透明或错位的中间帧。
- **Q：动画播放完毕后，窗口还会持续刷新耗电吗？**
  A：不会。默认 `FrameMode::on_demand` 下，一旦活跃动画轨道归零且无脏绘，主循环会自动回到事件阻塞等待。

## 延伸阅读

- 综合案例：[案例 2 · 连连看小游戏](case_link_game.md)、[案例 3 · 桌面应用设置中心](case_settings_center.md)
- 相关专题：[08 · 定制品牌主题、明暗切换与 `styles.toml`](08_theming_and_branding.md)、[10 · 编写可复用的自定义组件](10_custom_widgets.md)
- 原理参考：[主题、设计系统与样式覆盖](../references/theme_and_styling.md)、[窗口与应用生命周期](../references/application_and_window.md)
