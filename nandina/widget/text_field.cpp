//
// widget/text_field — semantic single-line text input shell.
//

#include "text_field.hpp"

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
#include <limits>
#include <utility>

namespace nandina::widget
{
    namespace
    {
        constexpr float caret_width = 1.0F;
    } // namespace

    TextField::TextField(std::string value, std::string placeholder, theme::NanTheme theme):
        edit_(std::move(value)),
        placeholder_(std::move(placeholder)) {
        system_ = theme::design_system_shared_from_theme(theme);
        theme_view_ = theme;
        edit_.set_on_input_purpose_changed([this] {
            mark_layout_dirty();
            mark_semantics_dirty();
            notify_text_input_config_changed();
        });
        edit_.set_on_change([this](std::string_view value) {
            mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
            if (on_change_) {
                on_change_(value);
            }
            value_changed_.emit(value);
        });
        apply_theme();
        (void)measure_layout(foundation::NanLayoutConstraints::loose());
    }

    auto TextField::create(std::string value, std::string placeholder, theme::NanTheme theme)
        -> std::shared_ptr<TextField> {
        return std::make_shared<TextField>(std::move(value), std::move(placeholder), theme);
    }

    void TextField::set_value(std::string value) {
        edit_.set_value(std::move(value));
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto TextField::value() const -> std::string_view {
        return edit_.value();
    }

    void TextField::set_placeholder(std::string placeholder) {
        placeholder_.set_text(std::move(placeholder));
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto TextField::placeholder() const -> std::string_view {
        return placeholder_.text();
    }

    void TextField::set_theme(theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        system_explicit_ = true;
        theme_view_ = theme;
        apply_theme();
        mark_layout_dirty();
    }

    auto TextField::theme_ref() const -> const theme::NanTheme& {
        return theme_view_;
    }

    void TextField::set_override(theme::TextFieldRecipeRule rule) {
        override_ = std::move(rule);
        apply_theme();
        mark_layout_dirty();
    }

    void TextField::set_on_change(std::function<void(std::string_view)> callback) {
        on_change_ = std::move(callback);
    }

    void TextField::set_on_submit(std::function<void(std::string_view)> callback) {
        on_submit_ = std::move(callback);
    }

    auto TextField::value_changed() const -> const reactive::Event<std::string_view>& {
        return value_changed_;
    }

    void TextField::set_read_only(const bool value) {
        if (read_only_ == value) {
            return;
        }
        const float prev_height = height_;
        const float prev_padding_x = padding_x_;
        const float prev_font_size = edit_.style().font_size;
        read_only_ = value;
        edit_.set_read_only(value);
        apply_theme();
        // 默认配方只改填充，保持 paint-only；若主题或规则改了高度/内边距/字号则必须重排。
        if (height_ != prev_height || padding_x_ != prev_padding_x
            || edit_.style().font_size != prev_font_size)
        {
            mark_layout_dirty();
        }
        else {
            mark_paint_dirty();
        }
        mark_semantics_dirty();
        notify_text_input_config_changed();
    }
    auto TextField::read_only() const -> bool {
        return read_only_;
    }

    void TextField::set_disabled(const bool value) {
        disabled_ = value;
        dragging_ = false;
        if (disabled_) {
            hovered_ = false;
        }
        if (disabled_ && is_inside_tree() && get_tree()->focused_node() == this) {
            get_tree()->set_focus(nullptr);
        }
        apply_theme();
        mark_layout_dirty();
        mark_semantics_dirty();
    }
    auto TextField::disabled() const -> bool {
        return disabled_;
    }

    auto TextField::hovered() const -> bool {
        return hovered_;
    }

    void TextField::set_invalid(const bool value) {
        invalid_ = value;
        apply_theme();
        mark_semantics_dirty();
    }
    auto TextField::invalid() const -> bool {
        return invalid_;
    }

    auto TextField::visual_state() const -> theme::TextFieldVisualState {
        auto state = theme::TextFieldVisualState::normal;
        if (hovered_ && !disabled_)
            state = state | theme::TextFieldVisualState::hovered;
        if (focused_)
            state = state | theme::TextFieldVisualState::focused;
        if (disabled_)
            state = state | theme::TextFieldVisualState::disabled;
        if (invalid_)
            state = state | theme::TextFieldVisualState::invalid;
        if (read_only_)
            state = state | theme::TextFieldVisualState::read_only;
        return state;
    }

    auto TextField::resolved_style() const -> theme::ResolvedTextFieldStyle {
        auto style = theme::resolve_text_field(*system_, appearance_, visual_state());
        if (override_) {
            theme::apply_rule(*system_, appearance_, style, *override_);
        }
        return style;
    }

    auto TextField::editable_text() -> primitives::EditableText& {
        return edit_;
    }

    auto TextField::editable_text() const -> const primitives::EditableText& {
        return edit_;
    }

    auto TextField::placeholder_text() -> primitives::Text& {
        return placeholder_;
    }

    auto TextField::placeholder_text() const -> const primitives::Text& {
        return placeholder_;
    }

    void TextField::set_text_pipeline(text::TextPipeline pipeline) {
        edit_.set_text_pipeline(pipeline);
        placeholder_.set_text_pipeline(pipeline);
        mark_layout_dirty();
        (void)measure_layout(last_layout_constraints());
    }

    auto TextField::text_pipeline() const -> text::TextPipeline {
        return edit_.text_pipeline();
    }

    void TextField::apply_default_text_pipeline(const text::TextPipeline& pipeline) {
        edit_.apply_default_text_pipeline(pipeline);
        placeholder_.apply_default_text_pipeline(pipeline);
        mark_layout_dirty();
    }

    void TextField::apply_font_context(text::FontContext& context) {
        edit_.apply_font_context(context);
        placeholder_.apply_font_context(context);
        mark_layout_dirty();
    }

    void TextField::on_style_context_changed(const theme::ResolvedStyleContext& /*context*/) {
        apply_theme();
        mark_layout_dirty();
    }

    void TextField::on_theme_changed(const theme::ThemeManager& manager) {
        appearance_ = manager.appearance();
        if (!system_explicit_) {
            system_ = manager.design_system_shared();
            theme_view_ = theme::NanTheme {system_->tokens, system_->palette(appearance_)};
        }
        (void)edit_.set_reduced_motion(manager.reduced_motion());
        apply_theme();
        mark_layout_dirty();
    }

    void TextField::on_theme_motion_changed(const theme::ThemeManager& manager) {
        if (edit_.set_reduced_motion(manager.reduced_motion())) {
            mark_paint_dirty();
        }
    }

    void TextField::on_theme_context_removed() {
        if (edit_.set_reduced_motion(false)) {
            mark_paint_dirty();
        }
    }

    void TextField::set_font(theme::FontRequest request) {
        font_explicit_ = true;
        edit_.text_node().set_font(request);
        placeholder_.set_font(std::move(request));
        mark_layout_dirty();
    }

    void TextField::set_font_family(resource::ResourceKey family) {
        font_explicit_ = true;
        edit_.text_node().set_font_family(family);
        placeholder_.set_font_family(std::move(family));
        mark_layout_dirty();
    }

    void TextField::set_font_weight(const int weight) {
        font_explicit_ = true;
        edit_.text_node().set_font_weight(weight);
        placeholder_.set_font_weight(weight);
        mark_layout_dirty();
    }

    void TextField::set_font_slant(const theme::FontSlant slant) {
        font_explicit_ = true;
        edit_.text_node().set_font_slant(slant);
        placeholder_.set_font_slant(slant);
        mark_layout_dirty();
    }

    auto TextField::is_focusable() const -> bool {
        return !disabled_;
    }

    auto TextField::text_input_target() -> scene::ITextInputTarget* {
        return disabled_ ? nullptr : &edit_;
    }

    auto TextField::text_input_caret_rect() -> foundation::NanRect {
        update_scroll(std::max(0.0F, width() - padding_x_ * 2.0F));
        const auto caret = edit_.text_input_caret_area();
        const auto origin = line_origin(
            local_rect(),
            edit_.text_node().layout_result(),
            padding_x_ - scroll_x_,
            1.0F
        );
        return foundation::NanRect::from_xywh(
            origin.get_x() + caret.get_left(),
            origin.get_y() + caret.get_top(),
            caret.get_width(),
            caret.get_height()
        );
    }

    void TextField::set_input_purpose(const scene::TextInputPurpose purpose) {
        edit_.set_text_input_purpose(purpose);
    }

    void TextField::set_caret_style(const CaretStyle style) {
        edit_.set_caret_style(style);
        mark_paint_dirty();
    }

    auto TextField::caret_style() const -> CaretStyle {
        return edit_.caret_style();
    }

    void TextField::set_caret_shape(const CaretShape shape) {
        auto style = edit_.caret_style();
        style.shape = shape;
        edit_.set_caret_style(style);
        mark_paint_dirty();
    }

    auto TextField::caret_shape() const -> CaretShape {
        return edit_.caret_style().shape;
    }

    void TextField::set_caret_blink(const bool enabled) {
        auto style = edit_.caret_style();
        style.blink = enabled;
        edit_.set_caret_style(style);
        mark_paint_dirty();
    }

    auto TextField::caret_blink() const -> bool {
        return edit_.caret_style().blink;
    }

    void TextField::set_caret_blink_interval(const float seconds) {
        auto style = edit_.caret_style();
        style.blink_interval = seconds;
        edit_.set_caret_style(style);
        mark_paint_dirty();
    }

    auto TextField::caret_blink_interval() const -> float {
        return edit_.caret_style().blink_interval;
    }

    void TextField::on_process(const float dt) {
        if (edit_.advance_caret_blink(dt)) {
            mark_paint_dirty();
        }
        if (const auto ms = edit_.ms_until_next_caret_blink()) {
            request_wakeup_after_ms(*ms);
        }
    }

    auto TextField::focus_hint_requirement() const -> scene::FocusHintRequirement {
        return scene::FocusHintRequirement::always_required;
    }

    auto TextField::on_input(scene::InputEvent& event) -> bool {
        auto* clipboard = is_inside_tree() ? get_tree()->clipboard() : nullptr;
        // Hover 只影响容器底色（paint-only）：默认配方 hovered 规则给 accent 底，
        // 让「可编辑字段」在指针悬停时有可见反馈，同时不改变焦点环与编辑行为。
        if (event.type() == scene::EventType::mouse_enter) {
            if (!hovered_) {
                hovered_ = !disabled_;
                mark_paint_dirty();
            }
            return false;
        }
        if (event.type() == scene::EventType::mouse_leave) {
            if (hovered_) {
                hovered_ = false;
                mark_paint_dirty();
            }
            return false;
        }
        if (event.type() == scene::EventType::focus_enter) {
            focused_ = !disabled_;
            apply_theme();
            mark_paint_dirty();
            mark_semantics_dirty();
            return edit_.handle_input(event, clipboard);
        }
        else if (event.type() == scene::EventType::focus_leave) {
            focused_ = false;
            dragging_ = false;
            edit_.clear_composition();
            apply_theme();
            mark_paint_dirty();
            mark_semantics_dirty();
            return edit_.handle_input(event, clipboard);
        }
        if (disabled_) {
            return false;
        }
        if (event.type() == scene::EventType::mouse_button) {
            auto& mouse = static_cast<scene::MouseButtonEvent&>(event);
            if (mouse.button() == scene::MouseButtonEvent::Button::left && mouse.is_pressed()) {
                place_caret(mouse.screen_pos(), mouse.modifiers().shift);
                dragging_ = true;
                get_tree()->set_pointer_capture(this);
                mark_paint_dirty();
                event.accept();
                return true;
            }
            if (mouse.button() == scene::MouseButtonEvent::Button::left) {
                dragging_ = false;
                get_tree()->release_pointer_capture(this);
                event.accept();
                return true;
            }
        }
        if (event.type() == scene::EventType::mouse_move && dragging_) {
            place_caret(static_cast<scene::MouseMoveEvent&>(event).screen_pos(), true);
            mark_paint_dirty();
            event.accept();
            return true;
        }
        if (event.type() == scene::EventType::key) {
            const auto& key = static_cast<scene::KeyEvent&>(event);
            if (key.is_pressed() && (key.logical_key() == foundation::LogicalKey::enter)) {
                if (on_submit_) {
                    on_submit_(value());
                }
                event.accept();
                return true;
            }
        }
        const bool handled = edit_.handle_input(event, clipboard);
        if (handled) {
            mark_paint_dirty();
        }
        return handled;
    }

    void TextField::on_draw(render::DrawContext& ctx) {
        const auto world = render::world_bounds_from_local(ctx.world_transform(), local_rect());
        const auto style = resolved_style();
        primitives::BoxPainter::paint(ctx, world, style.container, ctx.opacity());
        if (focused_ && style.focus.width > 0.0F && style.focus.color.alpha() > 0.0F
            && primitives::focus_hint_visible(*this))
        {
            primitives::FocusRingPainter::paint(
                ctx,
                world,
                style.focus,
                ctx.opacity(),
                style.container.radius,
                /*gap=*/0.0F
            );
        }

        const float logical_viewport_width =
            std::max(0.0F, local_rect().get_width() - padding_x_ * 2.0F);
        update_scroll(logical_viewport_width);
        const float padding = ctx.logical_to_screen(padding_x_);
        // 让最后一个字形在 content box 右缘得以完整显示：在内容框宽度基础上放出一个
        // 字形悬垂余量（advance 之外的墨迹 1~2px），否则近满时末字形的右侧墨迹被裁。
        // 裁剪左缘向下取整到像素边界：当控件处于小数坐标（如居中对齐或分数缩放）时，
        // `SDL_SetRenderClipRect` 的四舍五入不会把 offset 0 处的光标左缘裁掉。
        const float overhang =
            ctx.logical_to_screen(text::glyph_overhang_allowance(edit_.style().font_size));
        const float content_left = world.get_left() + padding;
        const float content_width = std::max(0.0F, world.get_width() - padding * 2.0F + overhang);
        const float clip_left = std::floor(content_left);
        const float clip_right = std::max(clip_left, content_left + content_width);
        const auto viewport = foundation::NanRect::from_ltrb(
            clip_left,
            world.get_top(),
            clip_right,
            world.get_bottom()
        );
        auto clip = ctx.clip().push(viewport);
        const auto edit_origin = line_origin(
            world,
            edit_.text_node().layout_result(),
            content_left - ctx.logical_to_screen(scroll_x_),
            ctx.logical_to_screen(1.0F)
        );
        if (edit_.value().empty() && !edit_.composition().has_value()
            && !placeholder_.text().empty())
        {
            placeholder_.draw_at(
                ctx,
                line_origin(
                    world,
                    placeholder_.layout_result(),
                    content_left,
                    ctx.logical_to_screen(1.0F)
                )
            );
            // 空值聚焦时在 placeholder 之上补画插入符，给出“已点中”的可见反馈；
            // 只画光标、不重复走文本 renderer（保持既有 pipeline 绘制次数契约）。
            edit_.draw_caret_at(ctx, edit_origin);
            return;
        }
        edit_.draw_at(ctx, edit_origin);
    }

    auto TextField::on_measure(foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        const auto content = content_constraints(constraints);
        const auto edit_size = edit_.measure_layout(
            foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = std::numeric_limits<float>::infinity(),
                .min_height = 0.0F,
                .max_height = height_,
            }
        );
        const auto placeholder_size = placeholder_.measure_layout(content);
        const float natural_width =
            std::max(edit_size.get_width(), placeholder_size.get_width()) + padding_x_ * 2.0F;
        const auto measured = constraints.constrain(foundation::NanSize(natural_width, height_));
        set_size(measured);
        return measured;
    }

    auto TextField::semantics_properties() const -> semantics::Properties {
        auto actions = disabled_ ? semantics::Action::none : semantics::Action::focus;
        if (!disabled_ && !read_only_) {
            actions |= semantics::Action::set_value;
        }
        return {
            .role = semantics::Role::text_field,
            .label = std::string(placeholder()),
            .value = edit_.masked_value(),
            .state =
                {
                    .focusable = !disabled_,
                    .focused = focused_,
                    .disabled = disabled_,
                    .read_only = read_only_,
                    .invalid = invalid_,
                },
            .actions = actions,
        };
    }

    auto TextField::on_semantics_action(const semantics::ActionRequest& request) -> bool {
        if (request.action != semantics::Action::set_value || disabled_ || read_only_) {
            return false;
        }
        set_value(request.value);
        return true;
    }

    void TextField::apply_theme() {
        const auto style = resolved_style();
        padding_x_ = style.metrics.padding_x;
        height_ = style.metrics.height;

        const auto& context = resolved_style_context();
        const auto font =
            context.font_from_context && !font_explicit_ ? context.font : edit_.style().font;
        const auto font_size =
            context.font_size_from_context ? context.font_size : style.value.font_size;
        const auto text_color =
            context.text_color_from_context ? context.text_color : style.value.color;
        text::TextStyle value_style {
            .color = text_color,
            .font_size = font_size,
            .font = font,
            .overflow = text::TextOverflow::clip,
            .max_lines = 1,
        };
        text::TextStyle placeholder_style {
            .color = context.text_color_from_context ? context.text_color : style.placeholder.color,
            .font_size = font_size,
            .font = font,
            .overflow = text::TextOverflow::ellipsis,
            .max_lines = 1,
        };
        internal::apply_type_metrics(
            value_style,
            style.value,
            context.font_from_context || font_explicit_
        );
        internal::apply_type_metrics(
            placeholder_style,
            style.placeholder,
            context.font_from_context || font_explicit_
        );
        edit_.set_style(value_style);
        edit_.set_selection_color(style.selection);
        placeholder_.set_style(placeholder_style);
    }

    auto TextField::content_constraints(foundation::NanLayoutConstraints constraints) const
        -> foundation::NanLayoutConstraints {
        return {
            .min_width = 0.0F,
            .max_width = std::isfinite(constraints.max_width)
                ? std::max(0.0F, constraints.max_width - padding_x_ * 2.0F)
                : constraints.max_width,
            .min_height = 0.0F,
            .max_height = height_,
        };
    }

    void TextField::place_caret(const foundation::NanPoint screen_point, const bool extend) {
        const auto local = to_local(screen_point);
        const auto stop =
            edit_.caret_at(foundation::NanPoint(local.get_x() - padding_x_ + scroll_x_, 0.0F));
        if (extend) {
            auto selection = edit_.selection();
            selection.focus = stop.source_offset;
            selection.focus_affinity = stop.affinity;
            edit_.set_selection(selection);
        }
        else {
            edit_.set_caret(stop.source_offset, stop.affinity);
        }
    }

    void TextField::update_scroll(const float viewport_width) {
        const auto& layout = edit_.text_node().layout_result();
        if (layout.lines.empty()) {
            scroll_x_ = 0.0F;
            return;
        }
        // Scroll follows the same visual caret as paint, including preedit, masking,
        // and wide caret shapes (outline/block).
        const auto caret = edit_.caret_geometry();
        const float visual_caret_width = edit_.caret_style().shape == CaretShape::bar
            ? caret_width
            : std::max(caret_width, caret.width);
        if (caret.x < scroll_x_) {
            scroll_x_ = caret.x;
        }
        if (caret.x + visual_caret_width > scroll_x_ + viewport_width) {
            scroll_x_ = caret.x + visual_caret_width - viewport_width;
        }
        const float content_extent =
            std::max(layout.lines.front().size.get_width(), caret.x + visual_caret_width);
        const float max_scroll = std::max(0.0F, content_extent - viewport_width);
        scroll_x_ = std::clamp(scroll_x_, 0.0F, max_scroll);
    }

    auto TextField::line_origin(
        const foundation::NanRect world,
        const text::TextLayoutResult& layout,
        const float x,
        const float scale
    ) const -> foundation::NanPoint {
        const float line_height = scale
            * (layout.lines.empty() ? layout.font_size : layout.lines.front().size.get_height());
        return foundation::NanPoint(
            x,
            world.get_top() + std::max(0.0F, (world.get_height() - line_height) * 0.5F)
        );
    }

} // namespace nandina::widget
