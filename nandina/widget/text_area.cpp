//
// widget/text_area — semantic multi-line text input shell.
//

#include "text_area.hpp"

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
        /// 鼠标滚轮一格滚动的逻辑像素数；与 ScrollView 的默认 wheel_step 对齐。
        constexpr float wheel_step = 40.0F;
    } // namespace

    TextArea::TextArea(std::string value, theme::NanTheme theme): edit_(std::move(value)) {
        edit_.set_text_input_multiline(true);
        system_ = theme::design_system_shared_from_theme(theme);
        theme_view_ = theme;
        edit_.set_on_input_purpose_changed([this] {
            mark_layout_dirty();
            mark_semantics_dirty();
            notify_text_input_config_changed();
        });
        edit_.set_on_change([this](std::string_view value) {
            wheel_caret_.reset();
            mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
            if (on_change_) {
                on_change_(value);
            }
            value_changed_.emit(value);
        });
        apply_theme();
        (void)measure_layout(foundation::NanLayoutConstraints::loose());
    }

    auto TextArea::create(std::string value, theme::NanTheme theme) -> std::shared_ptr<TextArea> {
        return std::make_shared<TextArea>(std::move(value), theme);
    }

    void TextArea::set_value(std::string value) {
        wheel_caret_.reset();
        edit_.set_value(std::move(value));
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto TextArea::value() const -> std::string_view {
        return edit_.value();
    }

    void TextArea::set_placeholder(std::string placeholder) {
        placeholder_.set_text(std::move(placeholder));
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto TextArea::placeholder() const -> std::string_view {
        return placeholder_.text();
    }

    void TextArea::set_read_only(const bool value) {
        if (read_only_ == value) {
            return;
        }
        read_only_ = value;
        edit_.set_read_only(value);
        // read_only 选择器会改变容器填充，需要按新快照重解析。
        apply_theme();
        mark_layout_dirty();
        mark_semantics_dirty();
        notify_text_input_config_changed();
    }

    auto TextArea::read_only() const -> bool {
        return read_only_;
    }

    void TextArea::set_disabled(const bool value) {
        disabled_ = value;
        dragging_ = false;
        if (disabled_ && is_inside_tree() && get_tree()->focused_node() == this) {
            get_tree()->set_focus(nullptr);
        }
        apply_theme();
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto TextArea::disabled() const -> bool {
        return disabled_;
    }

    void TextArea::set_rows(const int rows) {
        rows_explicit_ = true;
        rows_ = std::max(1, rows);
        mark_layout_dirty();
    }

    auto TextArea::rows() const -> int {
        return rows_;
    }

    void TextArea::set_on_change(std::function<void(std::string_view)> callback) {
        on_change_ = std::move(callback);
    }

    auto TextArea::value_changed() const -> const reactive::Event<std::string_view>& {
        return value_changed_;
    }

    void TextArea::set_theme(theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        system_explicit_ = true;
        theme_view_ = theme;
        apply_theme();
        mark_layout_dirty();
    }

    auto TextArea::theme_ref() const -> const theme::NanTheme& {
        return theme_view_;
    }

    void TextArea::set_override(theme::TextAreaRecipeRule rule) {
        override_ = std::move(rule);
        apply_theme();
        mark_layout_dirty();
    }

    auto TextArea::visual_state() const -> theme::TextAreaVisualState {
        auto state = theme::TextAreaVisualState::normal;
        if (focused_)
            state = state | theme::TextAreaVisualState::focused;
        if (disabled_)
            state = state | theme::TextAreaVisualState::disabled;
        return state;
    }

    auto TextArea::resolved_style() const -> theme::ResolvedTextAreaStyle {
        auto style = theme::resolve_text_area(*system_, appearance_, visual_state(), read_only_);
        if (override_) {
            theme::apply_rule(*system_, appearance_, style, *override_);
        }
        return style;
    }

    auto TextArea::editable_text() -> primitives::EditableText& {
        return edit_;
    }

    auto TextArea::editable_text() const -> const primitives::EditableText& {
        return edit_;
    }

    auto TextArea::scroll_offset() const -> foundation::NanPoint {
        return foundation::NanPoint(0.0F, scroll_y_);
    }

    void TextArea::set_text_pipeline(text::TextPipeline pipeline) {
        edit_.set_text_pipeline(pipeline);
        placeholder_.set_text_pipeline(pipeline);
        mark_layout_dirty();
        (void)measure_layout(last_layout_constraints());
    }

    auto TextArea::text_pipeline() const -> text::TextPipeline {
        return edit_.text_pipeline();
    }

    void TextArea::apply_default_text_pipeline(const text::TextPipeline& pipeline) {
        edit_.apply_default_text_pipeline(pipeline);
        placeholder_.apply_default_text_pipeline(pipeline);
        mark_layout_dirty();
    }

    void TextArea::apply_font_context(text::FontContext& context) {
        edit_.apply_font_context(context);
        placeholder_.apply_font_context(context);
        mark_layout_dirty();
    }

    void TextArea::on_style_context_changed(const theme::ResolvedStyleContext& /*context*/) {
        apply_theme();
        mark_layout_dirty();
    }

    void TextArea::on_theme_changed(const theme::ThemeManager& manager) {
        appearance_ = manager.appearance();
        if (!system_explicit_) {
            system_ = manager.design_system_shared();
            theme_view_ = theme::NanTheme {system_->tokens, system_->palette(appearance_)};
        }
        (void)edit_.set_reduced_motion(manager.reduced_motion());
        apply_theme();
        mark_layout_dirty();
    }

    void TextArea::on_theme_motion_changed(const theme::ThemeManager& manager) {
        if (edit_.set_reduced_motion(manager.reduced_motion())) {
            mark_paint_dirty();
        }
    }

    void TextArea::on_theme_context_removed() {
        if (edit_.set_reduced_motion(false)) {
            mark_paint_dirty();
        }
    }

    void TextArea::set_font(theme::FontRequest request) {
        font_explicit_ = true;
        edit_.text_node().set_font(request);
        placeholder_.set_font(std::move(request));
        mark_layout_dirty();
    }

    void TextArea::set_font_family(resource::ResourceKey family) {
        font_explicit_ = true;
        edit_.text_node().set_font_family(family);
        placeholder_.set_font_family(std::move(family));
        mark_layout_dirty();
    }

    void TextArea::set_font_weight(const int weight) {
        font_explicit_ = true;
        edit_.text_node().set_font_weight(weight);
        placeholder_.set_font_weight(weight);
        mark_layout_dirty();
    }

    void TextArea::set_font_slant(const theme::FontSlant slant) {
        font_explicit_ = true;
        edit_.text_node().set_font_slant(slant);
        placeholder_.set_font_slant(slant);
        mark_layout_dirty();
    }

    auto TextArea::is_focusable() const -> bool {
        return !disabled_;
    }

    auto TextArea::text_input_target() -> scene::ITextInputTarget* {
        return disabled_ ? nullptr : &edit_;
    }

    void TextArea::set_input_purpose(const scene::TextInputPurpose purpose) {
        edit_.set_text_input_purpose(purpose);
    }

    auto TextArea::input_purpose() const -> scene::TextInputPurpose {
        return edit_.text_input_purpose();
    }

    void TextArea::set_caret_style(const CaretStyle style) {
        edit_.set_caret_style(style);
        mark_paint_dirty();
    }

    auto TextArea::caret_style() const -> CaretStyle {
        return edit_.caret_style();
    }

    void TextArea::set_caret_shape(const CaretShape shape) {
        auto style = edit_.caret_style();
        style.shape = shape;
        edit_.set_caret_style(style);
        mark_paint_dirty();
    }

    auto TextArea::caret_shape() const -> CaretShape {
        return edit_.caret_style().shape;
    }

    void TextArea::set_caret_blink(const bool enabled) {
        auto style = edit_.caret_style();
        style.blink = enabled;
        edit_.set_caret_style(style);
        mark_paint_dirty();
    }

    auto TextArea::caret_blink() const -> bool {
        return edit_.caret_style().blink;
    }

    void TextArea::set_caret_blink_interval(const float seconds) {
        auto style = edit_.caret_style();
        style.blink_interval = seconds;
        edit_.set_caret_style(style);
        mark_paint_dirty();
    }

    auto TextArea::caret_blink_interval() const -> float {
        return edit_.caret_style().blink_interval;
    }

    void TextArea::on_process(const float dt) {
        if (edit_.advance_caret_blink(dt)) {
            mark_paint_dirty();
        }
        if (const auto ms = edit_.ms_until_next_caret_blink()) {
            request_wakeup_after_ms(*ms);
        }
    }

    auto TextArea::text_input_caret_rect() -> foundation::NanRect {
        update_scroll(viewport_height());
        const auto caret = edit_.text_input_caret_area();
        return foundation::NanRect::from_xywh(
            padding_x_ + caret.get_left(),
            padding_y_ - scroll_y_ + caret.get_top(),
            caret.get_width(),
            caret.get_height()
        );
    }

    auto TextArea::focus_hint_requirement() const -> scene::FocusHintRequirement {
        return scene::FocusHintRequirement::always_required;
    }

    auto TextArea::on_input(scene::InputEvent& event) -> bool {
        auto* clipboard = is_inside_tree() ? get_tree()->clipboard() : nullptr;
        if (event.type() == scene::EventType::focus_enter) {
            focused_ = !disabled_;
            apply_theme();
            mark_paint_dirty();
            mark_semantics_dirty();
            return edit_.handle_input(event, clipboard);
        }
        if (event.type() == scene::EventType::focus_leave) {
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
        if (event.type() == scene::EventType::mouse_wheel) {
            auto& wheel = static_cast<scene::MouseWheelEvent&>(event);
            const float before = scroll_y_;
            scroll_y_ = std::clamp(
                scroll_y_ - wheel.delta().get_y() * wheel_step,
                0.0F,
                maximum_scroll_y()
            );
            // 与 ScrollView 同款：到边界不消费，让父级滚动容器接手。
            if (scroll_y_ != before) {
                const auto caret = edit_.caret_geometry();
                wheel_caret_.emplace(caret.x, caret.top);
                mark_paint_dirty();
                event.accept();
                return true;
            }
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
                // 多行输入：Enter 插入换行，不提交、不激活。
                if (!read_only_) {
                    edit_.insert_text("\n");
                    mark_paint_dirty();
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

    void TextArea::on_draw(render::DrawContext& ctx) {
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

        update_scroll(viewport_height());
        const float padding_x = ctx.logical_to_screen(padding_x_);
        const float padding_y = ctx.logical_to_screen(padding_y_);
        // 让最后一个字形在 content box 右缘得以完整显示：在内容框宽度基础上放出一个
        // 字形悬垂余量（advance 之外的墨迹 1~2px），否则近满时末字形的右侧墨迹被裁。
        // 裁剪左/上缘向下取整到像素边界，避免小数坐标下四舍五入裁掉每行行首（offset 0）的光标。
        const float overhang =
            ctx.logical_to_screen(text::glyph_overhang_allowance(edit_.style().font_size));
        const float content_left = world.get_left() + padding_x;
        const float content_top = world.get_top() + padding_y;
        const float content_width = std::max(0.0F, world.get_width() - padding_x * 2.0F + overhang);
        const float content_height = std::max(0.0F, world.get_height() - padding_y * 2.0F);
        const float clip_left = std::floor(content_left);
        const float clip_top = std::floor(content_top);
        float clip_right = std::max(clip_left, content_left + content_width);
        if (edit_.caret_style().shape != CaretShape::bar) {
            // 软换行行尾的宽光标没有水平滚动可用：把内容裁剪右缘扩到光标实际宽度，
            // 否则 outline / block 的右半会被内容框裁掉（TextField 走 update_scroll）。
            const auto caret = edit_.caret_geometry();
            clip_right =
                std::max(clip_right, content_left + ctx.logical_to_screen(caret.x + caret.width));
            clip_right = std::min(clip_right, world.get_right());
        }
        const float clip_bottom = std::max(clip_top, content_top + content_height);
        const auto viewport =
            foundation::NanRect::from_ltrb(clip_left, clip_top, clip_right, clip_bottom);
        auto clip = ctx.clip().push(viewport);
        const auto edit_origin =
            foundation::NanPoint(content_left, content_top - ctx.logical_to_screen(scroll_y_));
        if (edit_.value().empty() && !edit_.composition().has_value()
            && !placeholder_.text().empty())
        {
            placeholder_.draw_at(ctx, foundation::NanPoint(content_left, content_top));
            // 空值聚焦时在 placeholder 之上补画插入符；只画光标、不重复走文本 renderer。
            edit_.draw_caret_at(ctx, edit_origin);
            return;
        }
        edit_.draw_at(ctx, edit_origin);
    }

    auto TextArea::on_measure(foundation::NanLayoutConstraints constraints) -> foundation::NanSize {
        const auto content = content_constraints(constraints);
        const auto edit_size = edit_.measure_layout(
            foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = content.max_width,
                .min_height = 0.0F,
                .max_height = std::numeric_limits<float>::infinity(),
            }
        );
        const auto placeholder_size = placeholder_.measure_layout(content);
        const float natural_width =
            std::max(edit_size.get_width(), placeholder_size.get_width()) + padding_x_ * 2.0F;
        // 默认高度 = 可见行数 × 行高 + 垂直内边距；内容更高时由垂直滚动承载。
        const float natural_height =
            line_height_ * static_cast<float>(std::max(1, rows_)) + padding_y_ * 2.0F;
        const auto measured =
            constraints.constrain(foundation::NanSize(natural_width, natural_height));
        set_size(measured);
        return measured;
    }

    void TextArea::on_layout() {
        const float available_width = std::max(0.0F, width() - padding_x_ * 2.0F);
        const auto content = foundation::NanLayoutConstraints {
            .min_width = 0.0F,
            .max_width = available_width,
            .min_height = 0.0F,
            .max_height = std::numeric_limits<float>::infinity(),
        };
        // 换行依赖最终宽度：布局后用真实 viewport 宽度重排，滚动几何才与绘制一致。
        (void)edit_.measure_layout(content);
        (void)placeholder_.measure_layout(content);
        update_scroll(viewport_height());
    }

    auto TextArea::semantics_properties() const -> semantics::Properties {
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
                },
            .actions = actions,
        };
    }

    auto TextArea::on_semantics_action(const semantics::ActionRequest& request) -> bool {
        if (request.action != semantics::Action::set_value || disabled_ || read_only_) {
            return false;
        }
        set_value(request.value);
        return true;
    }

    void TextArea::apply_theme() {
        const auto style = resolved_style();
        padding_x_ = style.metrics.padding_x;
        padding_y_ = style.metrics.padding_y;
        line_height_ = std::max(0.0F, style.metrics.line_height);
        if (!rows_explicit_) {
            rows_ = std::max(1, static_cast<int>(std::lround(style.metrics.rows)));
        }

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
            .wrap = text::TextWrap::wrap,
            .overflow = text::TextOverflow::clip,
            // 0 = 不设行数上限：多行布局必须覆盖全部内容，滚动由外壳负责。
            .max_lines = 0,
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

    auto TextArea::content_constraints(foundation::NanLayoutConstraints constraints) const
        -> foundation::NanLayoutConstraints {
        return {
            .min_width = 0.0F,
            .max_width = std::isfinite(constraints.max_width)
                ? std::max(0.0F, constraints.max_width - padding_x_ * 2.0F)
                : constraints.max_width,
            .min_height = 0.0F,
            .max_height = std::isfinite(constraints.max_height)
                ? std::max(0.0F, constraints.max_height - padding_y_ * 2.0F)
                : constraints.max_height,
        };
    }

    auto TextArea::content_height() const -> float {
        return edit_.text_node().layout_result().size.get_height();
    }

    auto TextArea::viewport_height() const -> float {
        return std::max(0.0F, height() - padding_y_ * 2.0F);
    }

    auto TextArea::maximum_scroll_y() const -> float {
        return std::max(0.0F, content_height() - viewport_height());
    }

    void TextArea::place_caret(const foundation::NanPoint screen_point, const bool extend) {
        const auto local = to_local(screen_point);
        // 与 TextField 同款：映射到局部坐标、补偿滚动偏移，再交给布局做命中测试。
        const auto stop = edit_.caret_at(
            foundation::NanPoint(local.get_x() - padding_x_, local.get_y() - padding_y_ + scroll_y_)
        );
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

    void TextArea::update_scroll(const float viewport) {
        const auto geometry = edit_.caret_geometry();
        if (geometry.height <= 0.0F) {
            scroll_y_ = 0.0F;
            return;
        }
        // 滚轮允许把光标滚出视口。重绘或输入法查询位置时保留偏移，移动光标后恢复跟随。
        if (wheel_caret_ == foundation::NanPoint(geometry.x, geometry.top)) {
            scroll_y_ = std::min(scroll_y_, maximum_scroll_y());
            return;
        }
        wheel_caret_.reset();
        // 垂直轴版的 TextField::update_scroll：先把插入符拉进视口，再夹到内容范围。
        if (geometry.top < scroll_y_) {
            scroll_y_ = geometry.top;
        }
        if (geometry.top + geometry.height > scroll_y_ + viewport) {
            scroll_y_ = geometry.top + geometry.height - viewport;
        }
        scroll_y_ = std::clamp(scroll_y_, 0.0F, maximum_scroll_y());
    }

} // namespace nandina::widget
