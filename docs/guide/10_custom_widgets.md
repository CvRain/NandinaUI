# 编写可复用的自定义组件

内置 46 个组件覆盖了绝大多数桌面界面，但遇到领域专属控件（如评分刻度条、波形图、连连看折线层、取色盘）时，你需要自己封装组件。本篇讲清**先组合、必要时再继承 `NanControl`**的实践路径，以及接入主题、DSL 与无障碍的最小代码骨架。

## 你会学到

- 判断何时写一个组合函数就够了，何时需要继承 `scene::NanControl`。
- 实现 `on_measure`、`on_draw` 与无 RTTI `on_input` 的最小契约。
- 接入 `ThemeManager` 共享设计系统快照（`design_system_shared()`）与 `reduced_motion`。
- 特化 `ComponentTraits<T>` 让自定义控件支持 `ui.make<MyWidget>(signal, ...)` 声明式写法，并补齐无障碍语义。

## 开始之前

- 建议先阅读：[使用布局系统组织界面](../getting_started/5_layout_system.md)、[用信号驱动界面更新](../getting_started/6_signal_system.md)
- 涉及组件：[`布局容器`](../components/layout_containers.md)、[`Surface`](../components/surface.md)、[`PointerArea` 与 `GestureArea`](../components/pointer_and_gesture_areas.md)
- 原理延伸：[布局与尺寸模型](../references/layout_and_constraints.md)、[主题、设计系统与样式覆盖](../references/theme_and_styling.md)、[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)

---

## 第一步：先问一句——需要继承 `NanControl` 吗？

| 场景 | 推荐做法 |
| --- | --- |
| 复用业务卡片、带标签的输入框、工具栏组合 | **普通 C++ 函数**：接收 `const widget::BuildContext& ui` 返回 builder 或 `shared_ptr`（90% 场景够用，自动继承主题与无障碍） |
| 自定义矢量绘图（`draw_line` / `draw_arc` / `draw_rounded_rect`）、特殊命中判定、逐帧 `on_process(dt)` | **继承 `scene::NanControl`** |

---

## 第二步：实现 `NanControl` 的最小契约（测量、自绘、输入与主题）

下面以一个可点击、支持方向键和主题换肤的分段评分控件 `StepGauge` 为例（核心片段可直接复制改写）：

```cpp
#include <nandina/render/draw_context.hpp>
#include <nandina/scene/control.hpp>
#include <nandina/scene/input_event.hpp>
#include <nandina/semantics/semantics.hpp>
#include <nandina/theme/theme_manager.hpp>

class StepGauge final : public nandina::scene::NanControl {
public:
    explicit StepGauge(int max_steps = 5, int value = 3)
        : max_steps_(std::max(1, max_steps)),
          value_(std::clamp(value, 0, std::max(1, max_steps))),
          system_(nandina::theme::default_design_system_shared()) {}

    [[nodiscard]] auto is_focusable() const -> bool override { return true; }

    // 1. 接入 ThemeManager：保存不可变共享指针，切勿按值拷贝 DesignSystem；
    //    若控件包含动画，顺手覆写 on_theme_motion_changed() 尊重减弱动效
    void on_theme_changed(const nandina::theme::ThemeManager& manager) override {
        system_ = manager.design_system_shared();
        appearance_ = manager.appearance();
        reduced_motion_ = manager.reduced_motion();
        mark_paint_dirty();
    }
    void on_theme_motion_changed(const nandina::theme::ThemeManager& manager) override {
        reduced_motion_ = manager.reduced_motion();
    }
    void on_theme_context_removed() override {
        system_ = nandina::theme::default_design_system_shared();
        appearance_ = nandina::theme::ColorAppearance::light;
        reduced_motion_ = false;
        mark_paint_dirty();
    }

    // 2. 测量：用 constraints.constrain(...) 夹取理想尺寸（NanSize 构造为 explicit）
    auto on_measure(nandina::foundation::NanLayoutConstraints constraints)
        -> nandina::foundation::NanSize override {
        const float w = static_cast<float>(max_steps_) * 28.0F
            + static_cast<float>(max_steps_ - 1) * 8.0F + 16.0F;
        return constraints.constrain(nandina::foundation::NanSize{w, 36.0F});
    }

    // 3. 绘制：用 ctx.world_transform() 转世界坐标，并乘上 ctx.opacity()
    void on_draw(nandina::render::DrawContext& ctx) override {
        const auto& palette = system_->palette(appearance_);
        const float alpha = ctx.opacity();
        const auto local = local_rect();
        const auto origin = ctx.world_transform().transform_point(local.get_top_left());

        if (focused_) {
            ctx.device().draw_rounded_rect_outline(
                nandina::foundation::NanRect::from_xywh(
                    origin.get_x(), origin.get_y(), local.get_width(), local.get_height()
                ),
                8.0F, 2.0F, palette.ring.with_alpha(palette.ring.alpha() * alpha)
            );
        }

        const float cell_w = (local.get_width() - 16.0F - 8.0F * (max_steps_ - 1)) / max_steps_;
        const float bar_y = origin.get_y() + (local.get_height() - 18.0F) * 0.5F;
        for (int i = 0; i < max_steps_; ++i) {
            const float x = origin.get_x() + 8.0F + static_cast<float>(i) * (cell_w + 8.0F);
            const auto fill = (i < value_) ? palette.primary : palette.muted;
            ctx.device().draw_rounded_rect(
                nandina::foundation::NanRect::from_xywh(x, bar_y, std::max(4.0F, cell_w), 18.0F),
                5.0F, fill.with_alpha(fill.alpha() * alpha)
            );
        }
    }

    // 4. 无 RTTI 输入分发：按 event.type() 判定后 static_cast
    auto on_input(nandina::scene::InputEvent& event) -> bool override {
        if (event.type() == nandina::scene::EventType::focus_enter
            || event.type() == nandina::scene::EventType::focus_leave)
        {
            focused_ = (event.type() == nandina::scene::EventType::focus_enter);
            mark_paint_dirty();
            mark_semantics_dirty();
            return false;
        }
        if (event.type() == nandina::scene::EventType::mouse_button) {
            const auto& mouse = static_cast<const nandina::scene::MouseButtonEvent&>(event);
            if (mouse.button() == nandina::scene::MouseButtonEvent::Button::left
                && mouse.is_pressed())
            {
                request_focus();
                const auto local = to_local(mouse.screen_pos());
                const float ratio = std::clamp(local.get_x() / std::max(1.0F, size().get_width()), 0.0F, 1.0F);
                commit_user_value(std::clamp(static_cast<int>(std::ceil(ratio * max_steps_)), 1, max_steps_));
                return true;
            }
        }
        if (event.type() == nandina::scene::EventType::key) {
            const auto& key = static_cast<const nandina::scene::KeyEvent&>(event);
            if (!key.is_press_or_repeat()) {
                return false;
            }
            if (key.logical_key() == nandina::foundation::LogicalKey::right) {
                commit_user_value(value_ + 1);
                return true;
            }
            if (key.logical_key() == nandina::foundation::LogicalKey::left) {
                commit_user_value(value_ - 1);
                return true;
            }
        }
        return false;
    }

    // ... set_value / commit_user_value（含 shared_from_this() 保活）
};
```

---

## 第三步：特化 `ComponentTraits<T>` 与补齐无障碍语义

### 接入 `ui.make<StepGauge>(score_signal, 5)`

在 `nandina::widget` 命名空间特化 `ComponentTraits<T>`，就能像内置控件一样享受 `NodeBuilder` 链式尺寸、锚点、动画和双向信号绑定：

```cpp
namespace nandina::widget {
    template<>
    struct ComponentTraits<StepGauge> {
        [[nodiscard]] static auto make(const BuildContext&, int max_steps = 5, int value = 3)
            -> authoring::NodeBuilder<StepGauge> {
            return authoring::make<StepGauge>(max_steps, value);
        }

        [[nodiscard]] static auto
        make(const BuildContext& ui, reactive::Signal<int>& value, int max_steps = 5)
            -> authoring::NodeBuilder<StepGauge> {
            auto builder = authoring::make<StepGauge>(max_steps, value.get());
            const auto node = builder.build();
            ui.bind(node, &StepGauge::set_value, value);
            ui.connect(node->value_changed(), [&value](int next) {
                if (value.peek() != next) {
                    value.set(next);
                }
            });
            return builder;
        }
    };
} // namespace nandina::widget
```

### 声明与执行一一对应的无障碍语义

凡是在 `semantics_properties()` 里声明的 `Action`，都必须在 `on_semantics_action()` 里有实际处理分支：

```cpp
[[nodiscard]] auto semantics_properties() const -> semantics::Properties override {
    semantics::Properties props;
    props.role = semantics::Role::slider;
    props.label = "满意度评分";
    props.value = std::to_string(value_) + " / " + std::to_string(max_steps_);
    props.state.focusable = true;
    props.state.focused = focused_;
    props.actions = semantics::Action::focus | semantics::Action::increment
        | semantics::Action::decrement | semantics::Action::set_value;
    return props;
}

auto on_semantics_action(const semantics::ActionRequest& request) -> bool override {
    if (request.action == semantics::Action::focus) {
        request_focus();
        return true;
    }
    if (request.action == semantics::Action::increment) {
        commit_user_value(value_ + 1);
        return true;
    }
    if (request.action == semantics::Action::decrement) {
        commit_user_value(value_ - 1);
        return true;
    }
    if (request.action == semantics::Action::set_value) {
        int parsed = 0;
        if (std::from_chars(request.value.data(), request.value.data() + request.value.size(), parsed).ec
            == std::errc{})
        {
            commit_user_value(parsed);
            return true;
        }
    }
    return false;
}
```

---

## 完整可运行示例

包含完整 `StepGauge` 控件、暗色模式实时联动、`ComponentTraits<StepGauge>` 双向信号绑定与完整键盘/无障碍动作的程序：

- 源码：[`guides/10_custom_widgets/main.cpp`](https://github.com/CvRain/NandinaExample/tree/main/guides/10_custom_widgets)
- 本地编译运行：

```bash
meson compile -C buildDir guide_10_custom_widgets
./buildDir/guides/10_custom_widgets/guide_10_custom_widgets
```

---

## 什么时候不要这样做

- **仅仅为了改圆角、描边或背景色去继承内置控件**：优先用 `set_override(...)` 或 `styles.toml`（见 [08 · 定制品牌主题](08_theming_and_branding.md)）。
- **在 `on_draw()` 里改布局尺寸、增删子节点或实时解码图片**：`on_draw()` 必须保持纯只读轻量绘制；修改尺寸走 `on_measure`/`on_layout`，图片解码交给 `TextureCache`。
- **声明了 `Action::activate` 却不覆写 `on_semantics_action()`**：会导致辅助技术触发激活无响应。

## 常见问题

- **Q：纯绘制覆盖层（例如游戏连线层）如何做到“看得见但鼠标点得穿”？**
  A：覆写 `contains_point(foundation::NanPoint) const -> bool` 恒返回 `false`，指针命中测试就会直接穿透到下层控件（实战见 [案例 2 · 连连看小游戏](case_link_game.md)）。
- **Q：为什么回调触发前要 `auto keep_alive = shared_from_this();`？**
  A：如果用户回调里销毁了控件本身或切换了页面，栈上的 `keep_alive` 会把控件保活到当前事件分发结束，彻底防止释放后使用（UAF）。

## 延伸阅读

- 综合案例：[案例 2 · 连连看小游戏](case_link_game.md)
- 相关专题：[07 · 添加过渡动画并尊重减弱动效偏好](07_motion_and_reduced_motion.md)
- 原理参考：[布局与尺寸模型](../references/layout_and_constraints.md)、[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)
