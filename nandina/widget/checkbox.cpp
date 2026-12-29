//
// widget/checkbox - semantic boolean selection control.
//

#include "checkbox.hpp"

#include "internal/text_style_bridge.hpp"

#include "../render/draw_context.hpp"
#include "../theme/theme_manager.hpp"
#include "primitives/box_painter.hpp"
#include "primitives/focus_ring_painter.hpp"

#include <algorithm>
#include <utility>

namespace nandina::widget
{
    namespace
    {
        [[nodiscard]] auto label_width(float width, const theme::ResolvedControlMetrics& metrics)
            -> float {
            return std::max(0.0F, width - metrics.box_size - metrics.gap);
        }
    } // namespace

    Checkbox::Checkbox(std::string label, const bool checked, theme::NanTheme theme):
        text_(std::move(label)),
        checked_(checked) {
        system_ = theme::design_system_shared_from_theme(theme);
        theme_view_ = theme;
        apply_metrics();
    }

    auto Checkbox::create(std::string label, const bool checked, theme::NanTheme theme)
        -> std::shared_ptr<Checkbox> {
        return std::make_shared<Checkbox>(std::move(label), checked, theme);
    }

    void Checkbox::set_label(std::string label) {
        text_.set_text(std::move(label));
        apply_metrics();
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto Checkbox::label() const -> std::string_view {
        return text_.text();
    }

    void Checkbox::set_label_max_lines(const int lines) {
        const int limit = std::max(0, lines);
        if (label_max_lines_ == limit) {
            return;
        }
        label_max_lines_ = limit;
        apply_metrics();
        mark_layout_dirty();
    }

    auto Checkbox::label_max_lines() const -> int {
        return label_max_lines_;
    }

    void Checkbox::set_checked(const bool checked) {
        if (checked_ == checked && !indeterminate_) {
            return;
        }
        // An explicit boolean write is always a two-state write: it clears the
        // mixed value so checked/indeterminate can never both be true.
        checked_ = checked;
        indeterminate_ = false;
        invalidate_state();
    }

    auto Checkbox::checked() const -> bool {
        return checked_;
    }

    void Checkbox::set_indeterminate(const bool indeterminate) {
        if (indeterminate_ == indeterminate && (!indeterminate || !checked_)) {
            return;
        }
        indeterminate_ = indeterminate;
        if (indeterminate) {
            checked_ = false;
        }
        invalidate_state();
    }

    auto Checkbox::indeterminate() const -> bool {
        return indeterminate_;
    }

    void Checkbox::toggle() {
        if (disabled()) {
            return;
        }
        // Platform/ARIA convention: mixed -> checked, checked -> unchecked,
        // unchecked -> checked. Keep the node alive and copy the callback so an
        // owner-release callback cannot invalidate the event emission below.
        const auto self = weak_from_this().lock();
        const bool next = indeterminate_ ? true : !checked_;
        set_checked(next);
        if (auto callback = on_change_) {
            callback(next);
        }
        checked_changed_.emit(next);
    }

    void Checkbox::set_on_change(std::function<void(bool)> callback) {
        on_change_ = std::move(callback);
    }

    auto Checkbox::checked_changed() const -> const reactive::Event<bool>& {
        return checked_changed_;
    }

    void Checkbox::set_theme(theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        system_explicit_ = true;
        theme_view_ = theme;
        apply_metrics();
        mark_layout_dirty();
    }

    auto Checkbox::theme_ref() const -> const theme::NanTheme& {
        return theme_view_;
    }

    void Checkbox::set_override(theme::CheckboxRecipeRule rule) {
        override_ = std::move(rule);
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::layout);
    }

    auto Checkbox::visual_state() const -> theme::CheckboxVisualState {
        if (disabled()) {
            return theme::CheckboxVisualState::disabled;
        }
        if (pressed()) {
            return theme::CheckboxVisualState::pressed;
        }
        if (hovered()) {
            return theme::CheckboxVisualState::hovered;
        }
        if (focused()) {
            return theme::CheckboxVisualState::focused;
        }
        return theme::CheckboxVisualState::normal;
    }

    auto Checkbox::resolved_style() const -> theme::ResolvedCheckboxStyle {
        return resolved_style(visual_state());
    }

    auto Checkbox::resolved_style(const theme::CheckboxVisualState state) const
        -> theme::ResolvedCheckboxStyle {
        auto style =
            theme::resolve_checkbox(*system_, appearance_, checked_, state, indeterminate_);
        if (override_) {
            theme::apply_rule(*system_, appearance_, style, *override_);
        }
        return style;
    }

    void Checkbox::set_text_pipeline(text::TextPipeline pipeline) {
        text_.set_text_pipeline(std::move(pipeline));
        apply_metrics();
        mark_layout_dirty();
    }

    auto Checkbox::text_pipeline() const -> text::TextPipeline {
        return text_.text_pipeline();
    }

    void Checkbox::apply_default_text_pipeline(const text::TextPipeline& pipeline) {
        text_.apply_default_text_pipeline(pipeline);
        apply_metrics();
        mark_layout_dirty();
    }

    void Checkbox::apply_font_context(text::FontContext& context) {
        text_.apply_font_context(context);
        apply_metrics();
        mark_layout_dirty();
    }

    void Checkbox::on_style_context_changed(const theme::ResolvedStyleContext&) {
        apply_metrics();
        mark_layout_dirty();
    }

    void Checkbox::on_theme_changed(const theme::ThemeManager& manager) {
        appearance_ = manager.appearance();
        if (!system_explicit_) {
            system_ = manager.design_system_shared();
            theme_view_ = theme::NanTheme {system_->tokens, system_->palette(appearance_)};
        }
        apply_metrics();
        mark_layout_dirty();
    }

    void Checkbox::on_draw(render::DrawContext& context) {
        const auto style = resolved_style();
        const auto world = render::world_bounds_from_local(context.world_transform(), local_rect());
        const float box_size = context.logical_to_screen(style.metrics.box_size);
        const bool show_label = label_max_lines_ == 1 || label_width(width(), style.metrics) > 0;
        if (show_label) {
            apply_text_style(style);
        }
        const float text_height =
            show_label ? context.logical_to_screen(text_.measured_text_height()) : 0.0F;
        const float text_top =
            world.get_top() + std::max(0.0F, world.get_height() - text_height) * 0.5F;
        float box_top = world.get_top() + (world.get_height() - box_size) * 0.5F;
        const auto& lines = text_.layout_result().lines;
        if (show_label && lines.size() > 1) {
            // Center on the first line without lifting a tall indicator above the control.
            const float first_height = context.logical_to_screen(lines.front().size.get_height());
            box_top = std::max(world.get_top(), text_top + (first_height - box_size) * 0.5F);
        }
        const auto box =
            foundation::NanRect::from_xywh(world.get_left(), box_top, box_size, box_size);
        const float opacity = context.opacity();

        primitives::BoxPainter::paint(context, box, style.indicator, opacity);
        if (checked_ || indeterminate_) {
            const auto check = style.check.with_alpha(style.check.alpha() * opacity);
            if (checked_) {
                context.device().draw_line(
                    foundation::NanPoint(
                        box.get_left() + box_size * 0.22F,
                        box.get_top() + box_size * 0.52F
                    ),
                    foundation::NanPoint(
                        box.get_left() + box_size * 0.43F,
                        box.get_top() + box_size * 0.72F
                    ),
                    context.logical_to_screen(2.0F),
                    check
                );
                context.device().draw_line(
                    foundation::NanPoint(
                        box.get_left() + box_size * 0.43F,
                        box.get_top() + box_size * 0.72F
                    ),
                    foundation::NanPoint(
                        box.get_left() + box_size * 0.80F,
                        box.get_top() + box_size * 0.30F
                    ),
                    context.logical_to_screen(2.0F),
                    check
                );
            }
            else {
                // Indeterminate: centered horizontal dash, same check color.
                const float left = box.get_left() + box_size * 0.25F;
                const float right = box.get_left() + box_size * 0.75F;
                const float center_y = box.get_top() + box_size * 0.5F;
                context.device().draw_line(
                    foundation::NanPoint(left, center_y),
                    foundation::NanPoint(right, center_y),
                    context.logical_to_screen(2.0F),
                    check
                );
            }
        }

        const float text_left = box.get_right() + context.logical_to_screen(style.metrics.gap);
        if (label_max_lines_ == 1) {
            text_.draw_at(
                context,
                foundation::NanPoint(
                    text_left,
                    world.get_top() + (world.get_height() - text_height) * 0.5F
                )
            );
        }
        else if (show_label) {
            text_.draw_in(
                context,
                foundation::NanRect::from_xywh(
                    text_left,
                    text_top,
                    std::max(0.0F, world.get_right() - text_left),
                    std::min(text_height, world.get_height())
                )
            );
        }

        if (focused() && !disabled() && primitives::focus_hint_visible(*this)) {
            // 焦点环按 focused 状态独立解析：hovered / pressed / dragging 只决定控件的
            // 指针反馈，不能把键盘焦点提示吃掉。
            const auto focused_style = resolved_style(theme::CheckboxVisualState::focused);
            primitives::FocusRingPainter::paint(
                context,
                world,
                focused_style.focus,
                opacity,
                style.indicator.radius
            );
        }
    }

    auto Checkbox::on_measure(foundation::NanLayoutConstraints constraints) -> foundation::NanSize {
        const auto style = resolved_style();
        measured_box_size_ = style.metrics.box_size;
        measured_gap_ = style.metrics.gap;
        measured_font_size_ = style.label.font_size;
        const auto text_size = measure_label(style, constraints.max_width, constraints.max_height);
        const auto measured = constraints.constrain(
            foundation::NanSize(
                style.metrics.box_size + style.metrics.gap + text_size.get_width(),
                std::max(
                    label_max_lines_ == 1 ? style.metrics.min_height : style.metrics.box_size,
                    text_size.get_height()
                )
            )
        );
        measured_width_ = measured.get_width();
        measured_height_ = measured.get_height();
        return measured;
    }

    auto
    Checkbox::measure_label(const theme::ResolvedCheckboxStyle& style, float width, float height)
        -> foundation::NanSize {
        const float available = label_width(width, style.metrics);
        if (label_max_lines_ != 1 && available == 0.0F) {
            return foundation::NanSize();
        }
        apply_text_style(style);
        return text_.measure_layout({.max_width = available, .max_height = height});
    }

    void Checkbox::on_layout() {
        // Aspect ratio and parent arrangement can narrow or clip the measured label.
        // Skip re-measuring when arranged at the exact measured width (and non-tighter height)
        // so subtracting box_size + gap back out cannot lose 1 ULP and spuriously wrap.
        if (label_max_lines_ != 1
            && (std::abs(width() - measured_width_) > 1e-3F || height() + 1e-3F < measured_height_))
        {
            (void)measure_label(resolved_style(), width(), height());
        }
        NanControl::on_layout();
    }

    void Checkbox::on_click() {
        toggle();
    }

    void Checkbox::on_pressable_state_changed() {
        invalidate_state();
    }

    void Checkbox::invalidate_state() {
        const auto style = resolved_style();
        const bool font_changed = !resolved_style_context().font_size_from_context
            && style.label.font_size != measured_font_size_;
        if (style.metrics.box_size != measured_box_size_ || style.metrics.gap != measured_gap_
            || font_changed)
        {
            mark_layout_dirty();
        }
        else {
            mark_paint_dirty();
        }
        mark_semantics_dirty();
    }

    auto Checkbox::semantics_properties() const -> semantics::Properties {
        return {
            .role = semantics::Role::checkbox,
            .label = std::string(label()),
            .state =
                {
                    .focusable = !disabled(),
                    .focused = focused(),
                    .disabled = disabled(),
                    .checked = indeterminate_ ? false : checked_,
                    .mixed = indeterminate_,
                },
            .actions = disabled() ? semantics::Action::none
                                  : semantics::Action::activate | semantics::Action::focus,
        };
    }

    auto Checkbox::on_semantics_action(const semantics::ActionRequest& request) -> bool {
        if (request.action != semantics::Action::activate || disabled()) {
            return false;
        }
        activate();
        return true;
    }

    void Checkbox::apply_metrics() {
        set_size(Checkbox::on_measure(foundation::NanLayoutConstraints::loose()));
    }

    void Checkbox::apply_text_style(const theme::ResolvedCheckboxStyle& style) {
        const auto& context = resolved_style_context();
        text::TextStyle text_style {
            .color = context.text_color_from_context ? context.text_color : style.label.color,
            .font_size = context.font_size_from_context ? context.font_size : style.label.font_size,
            .font = context.font_from_context ? context.font : text_.font(),
            .wrap = label_max_lines_ == 1 ? theme::TextWrap::no_wrap : theme::TextWrap::wrap,
            .overflow = theme::TextOverflow::clip,
            .max_lines = label_max_lines_,
        };
        internal::apply_type_metrics(text_style, style.label, context.font_from_context);
        if (!text_.style().approx_equals(text_style)) {
            text_.set_style(text_style);
        }
    }
} // namespace nandina::widget
