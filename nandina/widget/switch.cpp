//
// widget/switch - semantic boolean toggle control (track + thumb).
//

#include "switch.hpp"

#include "internal/text_style_bridge.hpp"

#include "../foundation/motion/behavior.hpp"
#include "../render/draw_context.hpp"
#include "../theme/theme_manager.hpp"
#include "primitives/box_painter.hpp"
#include "primitives/focus_ring_painter.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nandina::widget
{
    Switch::Switch(std::string label, const bool checked, theme::NanTheme theme):
        text_(std::move(label)),
        checked_(checked),
        thumb_position_(*this, checked ? 1.0F : 0.0F, scene::DirtyFlags::paint) {
        system_ = theme::design_system_shared_from_theme(theme);
        theme_view_ = theme;
        apply_metrics();
    }

    auto Switch::create(std::string label, const bool checked, theme::NanTheme theme)
        -> std::shared_ptr<Switch> {
        return std::make_shared<Switch>(std::move(label), checked, theme);
    }

    void Switch::set_label(std::string label) {
        text_.set_text(std::move(label));
        apply_metrics();
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto Switch::label() const -> std::string_view {
        return text_.text();
    }

    void Switch::set_checked(const bool checked) {
        if (checked_ == checked) {
            return;
        }
        const float target = checked ? 1.0F : 0.0F;
        // 进出树回调仍能访问树。同帧反向也可能已经在目标位置。
        const bool animate = is_tree_ready() && *thumb_position_.value() != target;
        const float raw_duration =
            animate ? resolved_style(visual_state(), checked).thumb_transition_duration : 0.0F;
        const float duration =
            std::isfinite(raw_duration) && raw_duration > 0.0F ? raw_duration : 0.0F;
        thumb_position_.set_behavior(motion::Behavior<float> {duration});
        thumb_position_.set(target);
        checked_ = checked;
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }

    auto Switch::checked() const -> bool {
        return checked_;
    }

    void Switch::toggle() {
        if (disabled()) {
            return;
        }
        const auto self = weak_from_this().lock();
        const bool next = !checked_;
        set_checked(next);
        if (const auto callback = on_change_) {
            (*callback)(next);
        }
        checked_changed_.emit(checked_);
    }

    void Switch::set_on_change(std::function<void(bool)> callback) {
        on_change_ =
            callback ? std::make_shared<std::function<void(bool)>>(std::move(callback)) : nullptr;
    }

    auto Switch::checked_changed() const -> const reactive::Event<bool>& {
        return checked_changed_;
    }

    void Switch::set_theme(theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        system_explicit_ = true;
        theme_view_ = theme;
        apply_metrics();
        mark_layout_dirty();
    }

    auto Switch::theme_ref() const -> const theme::NanTheme& {
        return theme_view_;
    }

    void Switch::set_override(theme::SwitchRecipeRule rule) {
        override_ = std::move(rule);
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::layout);
    }

    auto Switch::visual_state() const -> theme::SwitchVisualState {
        if (disabled()) {
            return theme::SwitchVisualState::disabled;
        }
        if (pressed()) {
            return theme::SwitchVisualState::pressed;
        }
        if (hovered()) {
            return theme::SwitchVisualState::hovered;
        }
        if (focused()) {
            return theme::SwitchVisualState::focused;
        }
        return theme::SwitchVisualState::normal;
    }

    auto Switch::resolved_style() const -> theme::ResolvedSwitchStyle {
        return resolved_style(visual_state(), checked_);
    }

    auto Switch::resolved_style(const theme::SwitchVisualState state, const bool checked) const
        -> theme::ResolvedSwitchStyle {
        auto style = theme::resolve_switch(*system_, appearance_, checked, state);
        if (override_) {
            theme::apply_rule(*system_, appearance_, style, *override_);
        }
        return style;
    }

    void Switch::set_text_pipeline(text::TextPipeline pipeline) {
        text_.set_text_pipeline(std::move(pipeline));
        apply_metrics();
        mark_layout_dirty();
    }

    auto Switch::text_pipeline() const -> text::TextPipeline {
        return text_.text_pipeline();
    }

    void Switch::apply_default_text_pipeline(const text::TextPipeline& pipeline) {
        text_.apply_default_text_pipeline(pipeline);
        apply_metrics();
        mark_layout_dirty();
    }

    void Switch::apply_font_context(text::FontContext& context) {
        text_.apply_font_context(context);
        apply_metrics();
        mark_layout_dirty();
    }

    void Switch::on_style_context_changed(const theme::ResolvedStyleContext&) {
        apply_metrics();
        mark_layout_dirty();
    }

    void Switch::on_theme_changed(const theme::ThemeManager& manager) {
        appearance_ = manager.appearance();
        if (!system_explicit_) {
            system_ = manager.design_system_shared();
            theme_view_ = theme::NanTheme {system_->tokens, system_->palette(appearance_)};
        }
        apply_metrics();
        mark_layout_dirty();
    }

    void Switch::on_draw(render::DrawContext& context) {
        auto style = resolved_style();
        const auto world = render::world_bounds_from_local(context.world_transform(), local_rect());
        const auto thumb_edge = [&](const theme::ResolvedSwitchMetrics& metrics, bool checked) {
            const float size = context.logical_to_screen(metrics.thumb_size);
            const float inset = (context.logical_to_screen(metrics.track_height) - size) * 0.5F;
            return checked
                ? world.get_left() + context.logical_to_screen(metrics.track_width) - inset - size
                : world.get_left() + inset;
        };
        float thumb_left = thumb_edge(style.metrics, checked_);
        const float position = *thumb_position_.value();
        if (position != *thumb_position_.target()) {
            // checked 规则可以改变行程。两端分别计算左缘，反向时只改变目标。
            const auto other = resolved_style(visual_state(), !checked_);
            const auto& off = checked_ ? other : style;
            const auto& on = checked_ ? style : other;
            thumb_left =
                std::lerp(thumb_edge(off.metrics, false), thumb_edge(on.metrics, true), position);
            style.track.fill = off.track.fill.mix(on.track.fill, position);
            style.metrics.track_width =
                std::lerp(off.metrics.track_width, on.metrics.track_width, position);
            style.metrics.track_height =
                std::lerp(off.metrics.track_height, on.metrics.track_height, position);
            style.metrics.thumb_size =
                std::lerp(off.metrics.thumb_size, on.metrics.thumb_size, position);
        }
        const float opacity = context.opacity();
        const float track_width = context.logical_to_screen(style.metrics.track_width);
        const float track_height = context.logical_to_screen(style.metrics.track_height);
        const float thumb_size = context.logical_to_screen(style.metrics.thumb_size);
        const float track_top = world.get_top() + (world.get_height() - track_height) * 0.5F;
        const auto track =
            foundation::NanRect::from_xywh(world.get_left(), track_top, track_width, track_height);

        primitives::BoxPainter::paint(context, track, style.track, opacity);

        // 拇指：贴轨道内壁，未勾选靠左、勾选靠右。
        const float padding = (track_height - thumb_size) * 0.5F;
        const auto thumb =
            foundation::NanRect::from_xywh(thumb_left, track_top + padding, thumb_size, thumb_size);
        primitives::BoxPainter::paint(context, thumb, style.thumb, opacity);

        apply_text_style();
        const float text_height = context.logical_to_screen(text_.measured_text_height());
        const auto text_position = foundation::NanPoint(
            track.get_right() + context.logical_to_screen(style.metrics.gap),
            world.get_top() + (world.get_height() - text_height) * 0.5F
        );
        text_.draw_at(context, text_position);

        if (focused() && !disabled() && primitives::focus_hint_visible(*this)) {
            // 焦点环按 focused 状态独立解析：hovered / pressed / dragging 只决定控件的
            // 指针反馈，不能把键盘焦点提示吃掉。
            const auto focused_style = resolved_style(theme::SwitchVisualState::focused, checked_);
            primitives::FocusRingPainter::paint(
                context,
                track,
                focused_style.focus,
                opacity,
                style.track.radius
            );
        }
    }

    auto Switch::on_measure(foundation::NanLayoutConstraints constraints) -> foundation::NanSize {
        const auto style = resolved_style();
        apply_text_style();
        const float text_width = std::isfinite(constraints.max_width)
            ? std::max(0.0F, constraints.max_width - style.metrics.track_width - style.metrics.gap)
            : constraints.max_width;
        const auto text_size = text_.measure_layout(
            foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = text_width,
                .min_height = 0.0F,
                .max_height = constraints.max_height,
            }
        );
        return constraints.constrain(
            foundation::NanSize(
                style.metrics.track_width + style.metrics.gap + text_size.get_width(),
                std::max(style.metrics.min_height, text_size.get_height())
            )
        );
    }

    void Switch::on_click() {
        toggle();
    }

    void Switch::on_pressable_state_changed() {
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }

    auto Switch::semantics_properties() const -> semantics::Properties {
        return {
            .role = semantics::Role::switch_control,
            .label = std::string(label()),
            .state =
                {
                    .focusable = !disabled(),
                    .focused = focused(),
                    .disabled = disabled(),
                    .checked = checked_,
                },
            .actions = disabled() ? semantics::Action::none
                                  : semantics::Action::activate | semantics::Action::focus,
        };
    }

    auto Switch::on_semantics_action(const semantics::ActionRequest& request) -> bool {
        if (request.action != semantics::Action::activate || disabled()) {
            return false;
        }
        activate();
        return true;
    }

    void Switch::apply_metrics() {
        apply_text_style();
        const auto style = resolved_style();
        (void)text_.measure_layout(foundation::NanLayoutConstraints::loose());
        set_size(
            foundation::NanSize(
                style.metrics.track_width + style.metrics.gap + text_.width(),
                std::max(style.metrics.min_height, text_.height())
            )
        );
    }

    void Switch::apply_text_style() {
        const auto style = resolved_style();
        const auto& context = resolved_style_context();
        text::TextStyle text_style {
            .color = context.text_color_from_context ? context.text_color : style.label.color,
            .font_size = context.font_size_from_context ? context.font_size : style.label.font_size,
            .font = context.font_from_context ? context.font : text_.font(),
            .overflow = theme::TextOverflow::clip,
            .max_lines = 1,
        };
        internal::apply_type_metrics(text_style, style.label, context.font_from_context);
        if (!text_.style().approx_equals(text_style)) {
            text_.set_style(text_style);
        }
    }
} // namespace nandina::widget
