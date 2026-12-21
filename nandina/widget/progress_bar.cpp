//
// widget/progress_bar - determinate or indeterminate progress bar (pure display, no interaction).
//

#include "progress_bar.hpp"

#include "../render/draw_context.hpp"
#include "../theme/theme_manager.hpp"
#include "primitives/box_painter.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nandina::widget
{
    namespace
    {
        [[nodiscard]] auto percent_text(const float fraction) -> std::string {
            const int percent =
                std::clamp(static_cast<int>(std::lround(fraction * 100.0F)), 0, 100);
            return std::to_string(percent) + "%";
        }
    } // namespace

    ProgressBar::ProgressBar(const float value, theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        theme_view_ = theme;
        set_value(value);
        const auto style = resolved_style();
        set_size(foundation::NanSize(style.metrics.preferred_width, style.metrics.height));
    }

    auto ProgressBar::create(const float value, theme::NanTheme theme)
        -> std::shared_ptr<ProgressBar> {
        return std::make_shared<ProgressBar>(value, theme);
    }

    void ProgressBar::set_label(std::string label) {
        label_ = std::move(label);
        mark_semantics_dirty();
    }

    auto ProgressBar::label() const -> std::string_view {
        return label_;
    }

    void ProgressBar::set_value(const float value) {
        const float clamped = std::isfinite(value) ? std::clamp(value, 0.0F, 1.0F) : 0.0F;
        if (std::abs(value_ - clamped) <= foundation::nan_epsilon) {
            return;
        }
        value_ = clamped;
        if (!indeterminate_) {
            mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
        }
    }

    auto ProgressBar::value() const -> float {
        return value_;
    }

    void ProgressBar::set_indeterminate(const bool on) {
        if (indeterminate_ == on) {
            return;
        }
        indeterminate_ = on;
        phase_ = 0.0;
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }

    auto ProgressBar::indeterminate() const -> bool {
        return indeterminate_;
    }

    void ProgressBar::set_disabled(const bool disabled) {
        if (disabled_ == disabled) {
            return;
        }
        disabled_ = disabled;
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }

    auto ProgressBar::disabled() const -> bool {
        return disabled_;
    }

    void ProgressBar::set_theme(theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        system_explicit_ = true;
        theme_view_ = theme;
        mark_layout_dirty();
    }

    auto ProgressBar::theme_ref() const -> const theme::NanTheme& {
        return theme_view_;
    }

    void ProgressBar::set_override(theme::ProgressBarRecipeRule rule) {
        override_ = std::move(rule);
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::layout);
    }

    auto ProgressBar::visual_state() const -> theme::ProgressBarVisualState {
        return disabled_ ? theme::ProgressBarVisualState::disabled
                         : theme::ProgressBarVisualState::normal;
    }

    auto ProgressBar::resolved_style() const -> theme::ResolvedProgressBarStyle {
        auto style = theme::resolve_progress_bar(*system_, appearance_, visual_state());
        if (override_) {
            theme::apply_rule(*system_, appearance_, style, *override_);
        }
        return style;
    }

    void ProgressBar::on_theme_changed(const theme::ThemeManager& manager) {
        appearance_ = manager.appearance();
        reduced_motion_ = manager.reduced_motion();
        if (!system_explicit_) {
            system_ = manager.design_system_shared();
            theme_view_ = theme::NanTheme {system_->tokens, system_->palette(appearance_)};
        }
        mark_layout_dirty();
    }

    void ProgressBar::on_theme_motion_changed(const theme::ThemeManager& manager) {
        if (reduced_motion_ != manager.reduced_motion()) {
            reduced_motion_ = manager.reduced_motion();
            if (indeterminate_) {
                mark_dirty(scene::DirtyFlags::paint);
            }
        }
    }

    void ProgressBar::on_theme_context_removed() {
        if (reduced_motion_ && indeterminate_) {
            mark_dirty(scene::DirtyFlags::paint);
        }
        reduced_motion_ = false;
    }

    void ProgressBar::on_process(const float dt) {
        if (!indeterminate_ || disabled_ || reduced_motion_) {
            return;
        }
        if (!is_inside_tree() || !is_visible_in_tree()) {
            return;
        }
        const auto style = resolved_style();
        const float period = style.indeterminate_period;
        const float fraction = style.indeterminate_segment_fraction;
        if (!(fraction > 0.0F && fraction < 1.0F)) {
            return;
        }
        if (!std::isfinite(period) || period <= 0.0F) {
            return;
        }
        if (!std::isfinite(dt) || dt < 0.0F) {
            return;
        }
        if (dt > 0.0F) {
            phase_ = std::fmod(phase_ + static_cast<double>(dt) / period, 1.0);
            mark_dirty(scene::DirtyFlags::paint);
        }
        request_next_frame();
    }

    void ProgressBar::on_draw(render::DrawContext& context) {
        const auto style = resolved_style();
        const auto world = render::world_bounds_from_local(context.world_transform(), local_rect());
        const float opacity = context.opacity();
        // track/fill 都走 fill + border：配方规则里的 track_border/fill_border 与
        // border_width 必须真正落到绘制上（默认边框宽为 0，因此默认外观不变）。
        primitives::BoxPainter::paint(context, world, style.track, opacity);

        float fill_width = value_ * world.get_width();
        float left = world.get_left();
        if (indeterminate_) {
            const float fraction = std::isfinite(style.indeterminate_segment_fraction)
                ? std::clamp(style.indeterminate_segment_fraction, 0.0F, 1.0F)
                : 0.0F;
            fill_width = fraction * world.get_width();
            const float position =
                reduced_motion_ ? 0.5F : 1.0F - std::abs(2.0F * static_cast<float>(phase_) - 1.0F);
            left += position * (world.get_width() - fill_width);
        }
        if (fill_width > 0.0F) {
            const auto fill_rect = foundation::NanRect::from_xywh(
                left,
                world.get_top(),
                fill_width,
                world.get_height()
            );
            primitives::BoxPainter::paint(context, fill_rect, style.fill, opacity);
        }
    }

    auto ProgressBar::on_measure(const foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        const auto style = resolved_style();
        const float width = std::isfinite(constraints.max_width) ? constraints.max_width
                                                                 : style.metrics.preferred_width;
        return constraints.constrain(
            foundation::NanSize(width, std::max(style.metrics.height, style.metrics.min_height))
        );
    }

    auto ProgressBar::semantics_properties() const -> semantics::Properties {
        return {
            .role = semantics::Role::progress_bar,
            .label = label_,
            .value = indeterminate_ ? std::string {} : percent_text(value_),
            .state = {.disabled = disabled_},
        };
    }
} // namespace nandina::widget
