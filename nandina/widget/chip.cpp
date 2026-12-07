//
// widget/chip - removable pill tag with optional dismiss action.
//

#include "chip.hpp"

#include "internal/text_style_bridge.hpp"

#include "../foundation/input.hpp"

#include "../render/draw_context.hpp"
#include "../scene/input_event.hpp"
#include "../scene/scene_tree.hpp"
#include "../theme/theme_manager.hpp"
#include "primitives/box_painter.hpp"
#include "primitives/focus_ring_painter.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nandina::widget
{
    namespace
    {} // namespace

    Chip::Chip(std::string text, const bool removable, theme::NanTheme theme):
        text_string_(std::move(text)),
        removable_(removable) {
        system_ = theme::design_system_shared_from_theme(theme);
        theme_view_ = theme;
        text_.set_text(text_string_);
        apply_text_style();
    }

    auto Chip::create(std::string text, const bool removable, theme::NanTheme theme)
        -> std::shared_ptr<Chip> {
        return std::make_shared<Chip>(std::move(text), removable, theme);
    }

    void Chip::set_text(std::string text) {
        text_string_ = std::move(text);
        text_.set_text(text_string_);
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto Chip::text() const -> std::string_view {
        return text_string_;
    }

    void Chip::set_removable(const bool removable) {
        if (removable_ == removable) {
            return;
        }
        removable_ = removable;
        if (!removable_) {
            focused_ = false;
            hovered_ = false;
            pressed_ = false;
            if (is_inside_tree()) {
                if (get_tree()->focused_node() == this) {
                    get_tree()->set_focus(nullptr);
                }
                get_tree()->release_pointer_capture(this);
            }
        }
        mark_dirty(
            scene::DirtyFlags::paint | scene::DirtyFlags::layout | scene::DirtyFlags::semantics
        );
    }

    auto Chip::removable() const -> bool {
        return removable_;
    }

    void Chip::set_disabled(const bool disabled) {
        if (disabled_ == disabled) {
            return;
        }
        disabled_ = disabled;
        if (disabled_) {
            focused_ = false;
            hovered_ = false;
            pressed_ = false;
            if (is_inside_tree()) {
                if (get_tree()->focused_node() == this) {
                    get_tree()->set_focus(nullptr);
                }
                get_tree()->release_pointer_capture(this);
            }
        }
        mark_dirty(
            scene::DirtyFlags::paint | scene::DirtyFlags::layout | scene::DirtyFlags::semantics
        );
    }

    auto Chip::disabled() const -> bool {
        return disabled_;
    }

    auto Chip::visual_state() const -> theme::ChipVisualState {
        auto state = theme::ChipVisualState::normal;
        if (disabled_) {
            state = state | theme::ChipVisualState::disabled;
        }
        else {
            if (hovered_) {
                state = state | theme::ChipVisualState::hovered;
            }
            if (pressed_) {
                state = state | theme::ChipVisualState::pressed;
            }
            if (focused_) {
                state = state | theme::ChipVisualState::focused;
            }
        }
        return state;
    }

    void Chip::set_on_remove(std::function<void()> callback) {
        on_remove_ = std::move(callback);
    }

    auto Chip::removed() const -> const reactive::Event<>& {
        return removed_;
    }

    void Chip::set_theme(theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        system_explicit_ = true;
        theme_view_ = theme;
        apply_text_style();
        mark_layout_dirty();
    }

    auto Chip::theme_ref() const -> const theme::NanTheme& {
        return theme_view_;
    }

    void Chip::set_override(theme::ChipRecipeRule rule) {
        override_ = std::move(rule);
        apply_text_style();
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::layout);
    }

    auto Chip::resolved_style() const -> theme::ResolvedChipStyle {
        auto style = theme::resolve_chip(*system_, appearance_, visual_state());
        if (override_) {
            theme::apply_rule(*system_, appearance_, style, *override_);
        }
        return style;
    }

    void Chip::set_text_pipeline(text::TextPipeline pipeline) {
        text_.set_text_pipeline(std::move(pipeline));
        mark_layout_dirty();
    }

    void Chip::apply_default_text_pipeline(const text::TextPipeline& pipeline) {
        text_.apply_default_text_pipeline(pipeline);
        mark_layout_dirty();
    }

    void Chip::apply_font_context(text::FontPipelineCache& context) {
        text_.apply_font_context(context);
        mark_layout_dirty();
    }

    void Chip::on_style_context_changed(const theme::ResolvedStyleContext&) {
        apply_text_style();
        mark_layout_dirty();
    }

    void Chip::on_theme_changed(const theme::ThemeManager& manager) {
        appearance_ = manager.appearance();
        if (!system_explicit_) {
            system_ = manager.design_system_shared();
            theme_view_ = theme::NanTheme {system_->tokens, system_->palette(appearance_)};
        }
        apply_text_style();
        mark_layout_dirty();
    }

    auto Chip::on_input(scene::InputEvent& event) -> bool {
        if (event.type() == scene::EventType::focus_enter) {
            focused_ = removable_ && !disabled_;
            mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
            return false;
        }
        if (event.type() == scene::EventType::focus_leave) {
            focused_ = false;
            pressed_ = false;
            if (is_inside_tree()) {
                get_tree()->release_pointer_capture(this);
            }
            mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
            return false;
        }
        if (disabled_ || !removable_) {
            return false;
        }
        if (event.type() == scene::EventType::mouse_enter
            || event.type() == scene::EventType::mouse_move)
        {
            auto& mouse = static_cast<scene::MouseEvent&>(event);
            const bool inside = contains_point(to_local(mouse.screen_pos()));
            const bool next_pressed = inside && pressed_;
            if (hovered_ != inside || pressed_ != next_pressed) {
                hovered_ = inside;
                pressed_ = next_pressed;
                if (!pressed_ && is_inside_tree()) {
                    get_tree()->release_pointer_capture(this);
                }
                mark_paint_dirty();
            }
            return false;
        }
        if (event.type() == scene::EventType::mouse_leave) {
            if (hovered_ || pressed_) {
                hovered_ = false;
                pressed_ = false;
                if (is_inside_tree()) {
                    get_tree()->release_pointer_capture(this);
                }
                mark_paint_dirty();
            }
            return false;
        }
        if (event.type() == scene::EventType::key) {
            auto& key = static_cast<scene::KeyEvent&>(event);
            if (!key.is_pressed()) {
                return false;
            }
            if (key.logical_key() == foundation::LogicalKey::enter
                || key.logical_key() == foundation::LogicalKey::space
                || key.logical_key() == foundation::LogicalKey::backspace
                || key.logical_key() == foundation::LogicalKey::delete_key)
            {
                remove();
                event.accept();
                return true;
            }
            return false;
        }
        if (event.type() == scene::EventType::mouse_button) {
            auto& mouse = static_cast<scene::MouseButtonEvent&>(event);
            if (mouse.button() != scene::MouseButtonEvent::Button::left) {
                return false;
            }
            const auto local = to_local(mouse.screen_pos());
            if (!mouse.is_pressed()) {
                const bool inside = contains_point(local);
                const bool was_pressed = pressed_;
                if (pressed_ || hovered_ != inside) {
                    pressed_ = false;
                    hovered_ = inside;
                    mark_paint_dirty();
                }
                if (was_pressed && is_inside_tree()) {
                    get_tree()->release_pointer_capture(this);
                }
                return false;
            }
            if (!contains_point(local)) {
                return false;
            }
            const auto self = weak_from_this().lock();
            hovered_ = true;
            if (remove_rect().contains_point(local)) {
                pressed_ = false;
                if (is_inside_tree()) {
                    get_tree()->release_pointer_capture(this);
                }
                remove();
                mark_paint_dirty();
                event.accept();
                return true;
            }
            pressed_ = true;
            if (is_inside_tree()) {
                get_tree()->set_pointer_capture(this);
            }
            mark_paint_dirty();
            event.accept();
            return true;
        }
        return false;
    }

    void Chip::on_exit_tree() {
        focused_ = false;
        hovered_ = false;
        pressed_ = false;
        if (is_inside_tree()) {
            get_tree()->release_pointer_capture(this);
        }
        scene::NanControl::on_exit_tree();
    }

    auto Chip::is_focusable() const -> bool {
        return removable_ && !disabled_;
    }

    void Chip::on_draw(render::DrawContext& context) {
        const auto style = resolved_style();
        const auto world = render::world_bounds_from_local(context.world_transform(), local_rect());
        primitives::BoxPainter::paint(context, world, style.container, context.opacity());
        if (focused_ && !disabled_ && style.focus.width > 0.0F
            && primitives::focus_hint_visible(*this))
        {
            primitives::FocusRingPainter::paint(
                context,
                world,
                style.focus,
                context.opacity(),
                style.container.radius
            );
        }

        apply_text_style();
        (void)text_.measure_layout(foundation::NanLayoutConstraints::loose());
        const float text_height = context.logical_to_screen(text_.measured_text_height());
        const auto text_position = foundation::NanPoint(
            world.get_left() + context.logical_to_screen(style.metrics.padding_x),
            world.get_top() + (world.get_height() - text_height) * 0.5F
        );
        text_.draw_at(context, text_position);

        if (removable_) {
            const auto rect =
                render::world_bounds_from_local(context.world_transform(), remove_rect());
            const float arm = rect.get_height() * 0.18F;
            const auto color =
                style.remove_color.with_alpha(style.remove_color.alpha() * context.opacity());
            context.device().draw_line(
                foundation::NanPoint(rect.get_left() + arm, rect.get_top() + arm),
                foundation::NanPoint(rect.get_right() - arm, rect.get_bottom() - arm),
                context.logical_to_screen(1.5F),
                color
            );
            context.device().draw_line(
                foundation::NanPoint(rect.get_right() - arm, rect.get_top() + arm),
                foundation::NanPoint(rect.get_left() + arm, rect.get_bottom() - arm),
                context.logical_to_screen(1.5F),
                color
            );
        }
    }

    auto Chip::on_measure(const foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        const auto style = resolved_style();
        apply_text_style();
        (void)text_.measure_layout(foundation::NanLayoutConstraints::loose());
        float width = style.metrics.padding_x * 2.0F + text_.measured_text_width();
        if (removable_) {
            width += style.metrics.gap + style.metrics.height * 0.4F;
        }
        return constraints.constrain(
            foundation::NanSize(width, std::max(style.metrics.min_height, style.metrics.height))
        );
    }

    auto Chip::semantics_properties() const -> semantics::Properties {
        const bool interactive = removable_ && !disabled_;
        return {
            .role = removable_ ? semantics::Role::button : semantics::Role::generic,
            .label = text_string_,
            .state = {.focusable = interactive, .focused = focused_, .disabled = disabled_},
            .actions = interactive ? (semantics::Action::focus | semantics::Action::activate)
                                   : semantics::Action::none,
        };
    }

    auto Chip::on_semantics_action(const semantics::ActionRequest& request) -> bool {
        if (disabled_ || !removable_ || request.action != semantics::Action::activate) {
            return false;
        }
        remove();
        return true;
    }

    void Chip::apply_text_style() {
        const auto style = resolved_style();
        const auto& context = resolved_style_context();
        text::TextStyle text_style {
            .color = context.text_color_from_context ? context.text_color : style.label.color,
            .font_size = context.font_size_from_context ? context.font_size : style.label.font_size,
            .font = context.font_from_context ? context.font : text_.font(),
            .overflow = text::TextOverflow::clip,
            .max_lines = 1,
        };
        internal::apply_type_metrics(text_style, style.label, context.font_from_context);
        if (!text_.style().approx_equals(text_style)) {
            text_.set_style(text_style);
        }
    }

    void Chip::remove() {
        if (disabled_ || !removable_) {
            return;
        }
        const auto self = weak_from_this().lock();
        if (auto callback = on_remove_) {
            callback();
        }
        removed_.emit();
    }

    auto Chip::remove_rect() const -> foundation::NanRect {
        const auto style = resolved_style();
        const float size = style.metrics.height * 0.4F;
        const float right = width() - style.metrics.padding_x;
        return foundation::NanRect::from_xywh(right - size, (height() - size) * 0.5F, size, size);
    }
} // namespace nandina::widget
