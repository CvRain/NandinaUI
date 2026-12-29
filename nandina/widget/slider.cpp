//
// widget/slider - semantic continuous numeric input control.
//

#include "slider.hpp"

#include "../foundation/input.hpp"
#include "../foundation/nan_logger.hpp"
#include "../render/draw_context.hpp"
#include "../scene/input_event.hpp"
#include "../scene/scene_tree.hpp"
#include "../theme/theme_manager.hpp"
#include "primitives/box_painter.hpp"
#include "primitives/focus_ring_painter.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace nandina::widget
{
    namespace
    {

        [[nodiscard]] auto numeric_text(const float value) -> std::string {
            char buffer[32] {};
            const auto [end, error] = std::to_chars(
                std::begin(buffer),
                std::end(buffer),
                value,
                std::chars_format::general,
                6
            );
            return error == std::errc {} ? std::string(buffer, end) : std::string {};
        }
    } // namespace

    Slider::Slider(
        std::string label,
        const float value,
        const float minimum,
        const float maximum,
        const float step,
        theme::NanTheme theme
    ):
        label_(std::move(label)),
        minimum_(minimum),
        maximum_(maximum),
        step_(step) {
        system_ = theme::design_system_shared_from_theme(theme);
        theme_view_ = theme;
        if (!(minimum_ < maximum_)) {
            throw std::invalid_argument("Slider minimum must be less than maximum");
        }
        if (!(step_ > 0.0F) || !std::isfinite(step_)) {
            throw std::invalid_argument("Slider step must be finite and positive");
        }
        value_ = normalized(value);
        value_text_.set_text(numeric_text(value_));
        const auto style = resolved_style();
        set_size(foundation::NanSize(style.metrics.preferred_width, style.metrics.min_height));
    }

    auto Slider::create(
        std::string label,
        const float value,
        const float minimum,
        const float maximum,
        const float step,
        theme::NanTheme theme
    ) -> std::shared_ptr<Slider> {
        return std::make_shared<Slider>(std::move(label), value, minimum, maximum, step, theme);
    }

    void Slider::set_label(std::string label) {
        label_ = std::move(label);
        mark_semantics_dirty();
    }

    auto Slider::label() const -> std::string_view {
        return label_;
    }

    void Slider::set_value(const float value) {
        const float next = normalized(value);
        if (value_ == next) {
            return;
        }
        value_ = next;
        update_value_text();
    }

    auto Slider::value() const -> float {
        return value_;
    }

    void Slider::set_range(const float minimum, const float maximum) {
        if (!(minimum < maximum)) {
            throw std::invalid_argument("Slider minimum must be less than maximum");
        }
        minimum_ = minimum;
        maximum_ = maximum;
        wheel_remainder_ = 0.0;
        value_ = normalized(value_);
        update_value_text();
    }

    auto Slider::minimum() const -> float {
        return minimum_;
    }

    auto Slider::maximum() const -> float {
        return maximum_;
    }

    void Slider::set_step(const float step) {
        if (!(step > 0.0F) || !std::isfinite(step)) {
            throw std::invalid_argument("Slider step must be finite and positive");
        }
        step_ = step;
        wheel_remainder_ = 0.0;
        value_ = normalized(value_);
        update_value_text();
    }

    auto Slider::step() const -> float {
        return step_;
    }

    void Slider::set_wheel_enabled(const bool on) {
        wheel_enabled_ = on;
        if (!on) {
            wheel_remainder_ = 0.0;
        }
    }

    auto Slider::wheel_enabled() const -> bool {
        return wheel_enabled_;
    }

    void Slider::on_exit_tree() {
        wheel_remainder_ = 0.0;
        scene::NanControl::on_exit_tree();
    }

    void Slider::set_disabled(const bool disabled) {
        if (disabled_ == disabled) {
            return;
        }
        disabled_ = disabled;
        if (disabled_) {
            wheel_remainder_ = 0.0;
            hovered_ = false;
            dragging_ = false;
            focused_ = false;
            if (is_inside_tree()) {
                get_tree()->release_pointer_capture(this);
                if (get_tree()->focused_node() == this) {
                    get_tree()->set_focus(nullptr);
                }
            }
        }
        update_visual_state();
    }

    auto Slider::disabled() const -> bool {
        return disabled_;
    }

    void Slider::set_on_change(std::function<void(float)> callback) {
        on_change_ = callback ? std::make_shared<decltype(callback)>(std::move(callback)) : nullptr;
    }

    auto Slider::value_changed() const -> const reactive::Event<float>& {
        return value_changed_;
    }

    void Slider::set_show_value_label(const bool show) {
        if (show_value_label_ == show) {
            return;
        }
        show_value_label_ = show;
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::layout);
    }

    auto Slider::show_value_label() const -> bool {
        return show_value_label_;
    }

    void Slider::set_value_formatter(std::function<std::string(float)> formatter) {
        value_formatter_ =
            formatter ? std::make_shared<decltype(formatter)>(std::move(formatter)) : nullptr;
        formatter_warned_ = false;
        update_value_text();
    }

    void Slider::set_value_suffix(std::string suffix) {
        if (value_suffix_ == suffix) {
            return;
        }
        value_suffix_ = std::move(suffix);
        update_value_text();
    }

    void Slider::update_value_text() {
        const auto revision = ++text_revision_;
        const auto self = value_formatter_ ? weak_from_this().lock() : nullptr;
        std::string text;
        if (const auto formatter = value_formatter_) {
            try {
                text = (*formatter)(value_);
            }
            catch (...) {
                if (formatter == value_formatter_ && !formatter_warned_) {
                    formatter_warned_ = true;
                    log::get("widget.slider")
                        .warn("Slider: value formatter threw, using numeric text");
                }
                text = numeric_text(value_);
            }
            // 回调可能修改值或替换格式化器，内层已经写入了最新文本。
            if (revision != text_revision_) {
                return;
            }
        }
        else {
            text = numeric_text(value_);
        }
        text += value_suffix_;

        // 离树的 Text 在 set_text 时同步更新度量，不会替 Slider 向父级传播布局失效。
        const auto before = value_text_.size();
        const bool was_empty = value_text_.text().empty();
        value_text_.set_text(std::move(text));
        if (show_value_label_
            && (before != value_text_.size() || was_empty != value_text_.text().empty()))
        {
            mark_layout_dirty();
        }
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }

    auto Slider::value_label_text() const -> std::string_view {
        return value_text_.text();
    }

    void Slider::set_text_pipeline(text::TextPipeline pipeline) {
        value_text_.set_text_pipeline(std::move(pipeline));
        if (show_value_label_) {
            mark_layout_dirty();
        }
    }

    auto Slider::text_pipeline() const -> text::TextPipeline {
        return value_text_.text_pipeline();
    }

    void Slider::apply_default_text_pipeline(const text::TextPipeline& pipeline) {
        value_text_.apply_default_text_pipeline(pipeline);
        if (show_value_label_) {
            mark_layout_dirty();
        }
    }

    void Slider::apply_font_context(text::FontContext& context) {
        value_text_.apply_font_context(context);
        if (show_value_label_) {
            mark_layout_dirty();
        }
    }

    void Slider::on_style_context_changed(const theme::ResolvedStyleContext&) {
        apply_value_label_style();
        if (show_value_label_) {
            mark_layout_dirty();
        }
    }

    void Slider::apply_value_label_style() {
        const auto& context = resolved_style_context();
        const text::TextStyle style {
            .color = context.text_color_from_context
                ? context.text_color
                : system_->palette(appearance_).surface_variant_foreground,
            .font_size = 12.0F,
            .font = context.font_from_context ? context.font : value_text_.font(),
            .overflow = theme::TextOverflow::clip,
            .max_lines = 1,
        };
        const auto& current = value_text_.style();
        if (current.color.approx_equals(style.color)
            && std::abs(current.font_size - style.font_size) <= foundation::nan_epsilon
            && current.font == style.font)
        {
            return;
        }
        value_text_.set_style(style);
    }

    void Slider::set_theme(theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        system_explicit_ = true;
        theme_view_ = theme;
        mark_layout_dirty();
    }

    auto Slider::theme_ref() const -> const theme::NanTheme& {
        return theme_view_;
    }

    void Slider::set_override(theme::SliderRecipeRule rule) {
        override_ = std::move(rule);
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::layout);
    }

    auto Slider::visual_state() const -> theme::SliderVisualState {
        if (disabled_) {
            return theme::SliderVisualState::disabled;
        }
        if (dragging_) {
            return theme::SliderVisualState::dragging;
        }
        if (hovered_) {
            return theme::SliderVisualState::hovered;
        }
        if (focused_) {
            return theme::SliderVisualState::focused;
        }
        return theme::SliderVisualState::normal;
    }

    auto Slider::resolved_style() const -> theme::ResolvedSliderStyle {
        return resolved_style(visual_state());
    }

    auto Slider::resolved_style(const theme::SliderVisualState state) const
        -> theme::ResolvedSliderStyle {
        auto style = theme::resolve_slider(*system_, appearance_, state);
        if (override_) {
            theme::apply_rule(*system_, appearance_, style, *override_);
        }
        return style;
    }

    void Slider::on_theme_changed(const theme::ThemeManager& manager) {
        appearance_ = manager.appearance();
        if (!system_explicit_) {
            system_ = manager.design_system_shared();
            theme_view_ = theme::NanTheme {system_->tokens, system_->palette(appearance_)};
        }
        mark_layout_dirty();
    }

    auto Slider::is_focusable() const -> bool {
        return !disabled_;
    }

    auto Slider::on_input(scene::InputEvent& event) -> bool {
        if (event.type() == scene::EventType::focus_enter) {
            focused_ = !disabled_;
            update_visual_state();
            return false;
        }
        if (event.type() == scene::EventType::focus_leave) {
            focused_ = false;
            dragging_ = false;
            if (is_inside_tree()) {
                get_tree()->release_pointer_capture(this);
            }
            update_visual_state();
            return false;
        }
        if (disabled_) {
            return false;
        }

        switch (event.type()) {
            case scene::EventType::mouse_enter:
                hovered_ = true;
                update_visual_state();
                return false;
            case scene::EventType::mouse_leave:
                wheel_remainder_ = 0.0;
                hovered_ = false;
                update_visual_state();
                return false;
            case scene::EventType::mouse_button: {
                auto& mouse = static_cast<scene::MouseButtonEvent&>(event);
                if (mouse.button() != scene::MouseButtonEvent::Button::left) {
                    return false;
                }
                update_from_pointer(mouse.screen_pos());
                dragging_ = mouse.is_pressed();
                if (dragging_) {
                    get_tree()->set_pointer_capture(this);
                }
                else {
                    get_tree()->release_pointer_capture(this);
                }
                update_visual_state();
                event.accept();
                return true;
            }
            case scene::EventType::mouse_move:
                if (dragging_) {
                    update_from_pointer(static_cast<scene::MouseMoveEvent&>(event).screen_pos());
                    event.accept();
                    return true;
                }
                return false;
            case scene::EventType::key: {
                const auto& key = static_cast<scene::KeyEvent&>(event);
                if (!key.is_press_or_repeat()) {
                    return false;
                }
                if (key.logical_key() == foundation::LogicalKey::left
                    || key.logical_key() == foundation::LogicalKey::down)
                {
                    set_user_value(value_ - step_);
                }
                else if (
                    key.logical_key() == foundation::LogicalKey::right
                    || key.logical_key() == foundation::LogicalKey::up
                )
                {
                    set_user_value(value_ + step_);
                }
                else if (key.logical_key() == foundation::LogicalKey::home) {
                    set_user_value(minimum_);
                }
                else if (key.logical_key() == foundation::LogicalKey::end) {
                    set_user_value(maximum_);
                }
                else {
                    return false;
                }
                event.accept();
                return true;
            }
            case scene::EventType::mouse_wheel: {
                const auto& wheel = static_cast<const scene::MouseWheelEvent&>(event);
                if (!wheel_enabled_ || !adjust_from_wheel(wheel.delta())) {
                    return false;
                }
                event.accept();
                return true;
            }
            case scene::EventType::text_input:
            case scene::EventType::focus_enter:
            case scene::EventType::focus_leave:
                return false;
        }
        return false;
    }

    void Slider::on_draw(render::DrawContext& context) {
        const auto style = resolved_style();
        const auto world = render::world_bounds_from_local(context.world_transform(), local_rect());
        float track_inset = 0.0F;
        if (show_value_label_ && !value_text_.text().empty()) {
            apply_value_label_style();
            (void)value_text_.measure_layout(foundation::NanLayoutConstraints::loose());
            const float label_height =
                context.logical_to_screen(value_text_.measured_text_height());
            auto clip = context.clip().push(world);
            value_text_.draw_in(
                context,
                foundation::NanRect::from_xywh(
                    world.get_left(),
                    world.get_top(),
                    std::min(
                        world.get_width(),
                        context.logical_to_screen(value_text_.measured_text_width())
                    ),
                    label_height
                )
            );
            track_inset = label_height + context.logical_to_screen(4.0F);
        }
        const float center_y =
            world.get_top() + track_inset + std::max(0.0F, world.get_height() - track_inset) * 0.5F;
        // 拇指半径是 style.thumb.radius（**像素半径**，配方字段 thumb_radius），不是
        // BoxStyle 的圆角半径。仍夹紧到控件半高/半宽兜底：主题可能把它填成
        // radius_full(9999)，不夹紧就会画出覆盖整窗的圆盘，把先绘制的外壳整块盖住。
        const float max_thumb_radius = std::min(world.get_width(), world.get_height()) * 0.5F;
        const float thumb_radius =
            std::min(context.logical_to_screen(style.thumb.radius), max_thumb_radius);
        const float track_height = context.logical_to_screen(style.inactive_track.thickness);
        const float left = world.get_left() + thumb_radius;
        const float right = world.get_right() - thumb_radius;
        const float thumb_x = left + (right - left) * fraction();
        const float opacity = context.opacity();
        const auto inactive = foundation::NanRect::from_xywh(
            left,
            center_y - track_height * 0.5F,
            std::max(0.0F, right - left),
            track_height
        );
        const auto active = foundation::NanRect::from_xywh(
            left,
            center_y - track_height * 0.5F,
            std::max(0.0F, thumb_x - left),
            track_height
        );
        primitives::BoxPainter::paint_fill(context, inactive, style.inactive_track.box, opacity);
        primitives::BoxPainter::paint_fill(context, active, style.active_track.box, opacity);
        const auto thumb_fill = style.thumb.box.fill;
        context.device().draw_circle(
            foundation::NanPoint(thumb_x, center_y),
            thumb_radius,
            thumb_fill.with_alpha(thumb_fill.alpha() * opacity)
        );
        // shadcn 风格拇指 = 背景填充 + primary 描边环。环用「半边长 == 半径」的正方形
        // 圆角描边表达：该正方形在圆角半径等于半边长时就是一个圆。描边落在半径内侧，
        // 因此不会越出上面已夹紧的拇指范围；单次设备调用，不新增图元。
        const float thumb_border_width = context.logical_to_screen(style.thumb.box.border_width);
        const auto thumb_border = style.thumb.box.border;
        if (thumb_border_width > 0.0F && thumb_border.alpha() > 0.0F) {
            context.device().draw_rounded_rect_outline(
                foundation::NanRect::from_xywh(
                    thumb_x - thumb_radius,
                    center_y - thumb_radius,
                    thumb_radius * 2.0F,
                    thumb_radius * 2.0F
                ),
                thumb_radius,
                thumb_border_width,
                thumb_border.with_alpha(thumb_border.alpha() * opacity)
            );
        }
        if (focused_ && !disabled_ && primitives::focus_hint_visible(*this)) {
            // 焦点环按 focused 状态独立解析：hovered / dragging 只决定指针反馈，
            // 不能把键盘焦点提示吃掉。
            const auto focused_style = resolved_style(theme::SliderVisualState::focused);
            primitives::FocusRingPainter::paint(
                context,
                world,
                focused_style.focus,
                opacity,
                style.inactive_track.box.radius
            );
        }
    }

    auto Slider::on_measure(foundation::NanLayoutConstraints constraints) -> foundation::NanSize {
        const auto style = resolved_style();
        float width = style.metrics.preferred_width;
        float extra_height = 0.0F;
        if (show_value_label_ && !value_text_.text().empty()) {
            apply_value_label_style();
            (void)value_text_.measure_layout(foundation::NanLayoutConstraints::loose());
            width = std::max(width, value_text_.measured_text_width());
            extra_height = value_text_.measured_text_height() + 4.0F;
        }
        if (std::isfinite(constraints.max_width)) {
            width = constraints.max_width;
        }
        return constraints.constrain(
            foundation::NanSize(width, style.metrics.min_height + extra_height)
        );
    }

    auto Slider::semantics_properties() const -> semantics::Properties {
        auto actions = semantics::Action::none;
        if (!disabled_) {
            actions = semantics::Action::focus | semantics::Action::set_value
                | semantics::Action::increment | semantics::Action::decrement;
        }
        return {
            .role = semantics::Role::slider,
            .label = label_,
            .value = std::string(value_label_text()),
            .hint = numeric_text(minimum_) + " to " + numeric_text(maximum_),
            .state =
                {
                    .focusable = !disabled_,
                    .focused = focused_,
                    .disabled = disabled_,
                },
            .actions = actions,
        };
    }

    auto Slider::on_semantics_action(const semantics::ActionRequest& request) -> bool {
        if (disabled_) {
            return false;
        }
        if (request.action == semantics::Action::increment) {
            set_user_value(value_ + step_);
            return true;
        }
        if (request.action == semantics::Action::decrement) {
            set_user_value(value_ - step_);
            return true;
        }
        if (request.action != semantics::Action::set_value) {
            return false;
        }
        float requested = 0.0F;
        const char* begin = request.value.data();
        const char* end = begin + request.value.size();
        const auto [parsed, error] = std::from_chars(begin, end, requested);
        if (error != std::errc {} || parsed != end || !std::isfinite(requested)) {
            return false;
        }
        set_user_value(requested);
        return true;
    }

    auto Slider::step_index(const float value) const -> double {
        // 保持原有 float 半步舍入规则，跨越极大区间时用 double 计算。
        const float index = (value - minimum_) / step_;
        if (std::isfinite(index)) {
            return std::round(index);
        }
        return std::round((static_cast<double>(value) - minimum_) / step_);
    }

    auto Slider::normalized(const float value) const -> float {
        const float finite = std::isfinite(value) ? value : minimum_;
        const float clamped = std::clamp(finite, minimum_, maximum_);
        const double offset = step_index(clamped) * step_;
        // 普通区间保留原先乘积的 float 舍入，跨零的大区间允许偏移量超过 float 上限。
        if (offset > std::numeric_limits<float>::max()) {
            return static_cast<float>(std::clamp<double>(minimum_ + offset, minimum_, maximum_));
        }
        return std::clamp(minimum_ + static_cast<float>(offset), minimum_, maximum_);
    }

    auto Slider::fraction() const -> float {
        return (value_ - minimum_) / (maximum_ - minimum_);
    }

    auto Slider::set_user_value(const float value) -> bool {
        const auto self = weak_from_this().lock();
        const float before = value_;
        set_value(value);
        const float next = value_;
        if (before == next) {
            return false;
        }
        if (const auto callback = on_change_) {
            (*callback)(next);
        }
        value_changed_.emit(value_);
        return true;
    }

    auto Slider::adjust_from_wheel(const foundation::NanPoint delta) -> bool {
        if (!std::isfinite(delta.get_x()) || !std::isfinite(delta.get_y())) {
            return false;
        }
        // 斜向滚动只取主轴，避免同一刻度计算两次。
        const float amount =
            std::abs(delta.get_x()) > std::abs(delta.get_y()) ? delta.get_x() : delta.get_y();
        if (amount == 0.0F) {
            return false;
        }
        if (amount * wheel_remainder_ < 0.0F) {
            wheel_remainder_ = 0.0;
        }
        double total = wheel_remainder_ + amount;
        // delta 来自 float。只在整刻度附近消除输入舍入误差，保留微小的起始余量。
        const double nearest = std::round(total);
        if (nearest != 0 && std::abs(total - nearest) <= std::numeric_limits<float>::epsilon()) {
            total = nearest;
        }
        const double ticks = std::trunc(total);
        // 末步可能被 maximum 截短。先移动步长索引，再夹紧，整批只通知一次。
        const double offset = ticks == 0 ? std::copysign(1.0, amount) : ticks;
        const double target = minimum_ + (step_index(value_) + offset) * step_;
        const float next = static_cast<float>(std::clamp<double>(target, minimum_, maximum_));
        if (normalized(next) == value_) {
            wheel_remainder_ = 0.0;
            return false;
        }
        wheel_remainder_ = total - ticks;
        return ticks == 0 || set_user_value(next);
    }

    void Slider::update_from_pointer(const foundation::NanPoint screen_position) {
        const auto style = resolved_style();
        const auto local = to_local(screen_position);
        // 与 on_draw 同一套夹紧规则：拇指半径不能超过控件半高/半宽，
        // 否则可拖动范围会算成 0，点击直接跳到最小值。
        const float max_thumb_radius = std::min(size().get_width(), size().get_height()) * 0.5F;
        const float thumb_radius = std::min(style.thumb.radius, max_thumb_radius);
        const float width = std::max(0.0F, size().get_width() - thumb_radius * 2.0F);
        const float current = width <= foundation::nan_epsilon ? minimum_
                                                               : minimum_
                + std::clamp((local.get_x() - thumb_radius) / width, 0.0F, 1.0F)
                    * (maximum_ - minimum_);
        set_user_value(current);
    }

    void Slider::update_visual_state() {
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }
} // namespace nandina::widget
