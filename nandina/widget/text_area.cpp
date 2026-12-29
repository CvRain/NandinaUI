//
// widget/text_area — semantic multi-line text input shell.
//

#include "text_area.hpp"

#include "dropdown_menu.hpp"
#include "internal/scrollbar_overlay.hpp"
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
        constexpr auto kMultiClickInterval = std::chrono::milliseconds(400);
        constexpr float kMultiClickDistance = 6.0F;
        constexpr float kAutoScrollMinSpeed = 120.0F;
        constexpr float kAutoScrollMaxSpeed = 720.0F;
        constexpr float kAutoScrollGain = 6.0F;
    } // namespace

    TextArea::TextArea(std::string value, theme::NanTheme theme):
        edit_(std::move(value)),
        scrollbar_(std::make_unique<internal::ScrollbarOverlayController>()) {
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

    TextArea::~TextArea() = default;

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
        if (disabled_) {
            if (scrollbar_) {
                scrollbar_->reset(this);
            }
            if (is_inside_tree() && get_tree()->focused_node() == this) {
                get_tree()->set_focus(nullptr);
            }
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
        if (scrollbar_) {
            scrollbar_->set_reduced_motion(manager.reduced_motion(), this);
        }
        apply_theme();
        mark_layout_dirty();
    }

    void TextArea::on_theme_motion_changed(const theme::ThemeManager& manager) {
        if (scrollbar_) {
            scrollbar_->set_reduced_motion(manager.reduced_motion(), this);
        }
        if (edit_.set_reduced_motion(manager.reduced_motion())) {
            mark_paint_dirty();
        }
    }

    void TextArea::on_theme_context_removed() {
        if (scrollbar_) {
            scrollbar_->set_reduced_motion(false, this);
        }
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

    void TextArea::set_context_menu_enabled(const bool enabled) {
        context_menu_enabled_ = enabled;
        if (!enabled && context_menu_) {
            context_menu_->close();
        }
    }

    auto TextArea::context_menu_enabled() const noexcept -> bool {
        return context_menu_enabled_;
    }

    auto TextArea::is_context_menu_open() const noexcept -> bool {
        return context_menu_ != nullptr && context_menu_->is_open();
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
        if (dragging_ && std::isfinite(dt) && dt > 0.0F) {
            const float top_edge = padding_y_;
            const float bottom_edge = padding_y_ + viewport_height();
            const auto local = to_local(last_drag_screen_pos_);
            float delta = 0.0F;
            if (local.get_y() < top_edge) {
                const float speed = std::clamp(
                    (top_edge - local.get_y()) * kAutoScrollGain,
                    kAutoScrollMinSpeed,
                    kAutoScrollMaxSpeed
                );
                delta = -speed * dt;
            }
            else if (local.get_y() > bottom_edge) {
                const float speed = std::clamp(
                    (local.get_y() - bottom_edge) * kAutoScrollGain,
                    kAutoScrollMinSpeed,
                    kAutoScrollMaxSpeed
                );
                delta = speed * dt;
            }
            if (delta != 0.0F) {
                const float next_scroll = std::clamp(scroll_y_ + delta, 0.0F, maximum_scroll_y());
                if (next_scroll != scroll_y_) {
                    if (scrollbar_) {
                        scrollbar_->cancel_smooth_scroll();
                    }
                    scroll_y_ = next_scroll;
                    wheel_caret_.reset();
                    extend_drag_selection(last_drag_screen_pos_);
                    mark_paint_dirty();
                    request_next_frame();
                }
            }
        }
        if (scrollbar_ && system_) {
            scrollbar_->tick(
                *this,
                dt,
                scrollbar_spec(),
                *system_,
                appearance_,
                [this](const foundation::NanPoint next) {
                    const float clamped = std::clamp(next.get_y(), 0.0F, maximum_scroll_y());
                    if (clamped != scroll_y_) {
                        scroll_y_ = clamped;
                        const auto caret = edit_.caret_geometry();
                        wheel_caret_.emplace(caret.x, caret.top);
                        mark_paint_dirty();
                    }
                }
            );
        }
    }

    void TextArea::on_exit_tree() {
        dragging_ = false;
        drag_mode_ = DragSelectionMode::character;
        click_count_ = 0;
        if (context_menu_) {
            context_menu_->close();
        }
        if (scrollbar_) {
            scrollbar_->reset(this);
        }
        edit_.text_node().clear_font_context();
        placeholder_.clear_font_context();
        scene::NanControl::on_exit_tree();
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

    void TextArea::set_scrollbar_visibility(const scene::ScrollbarVisibility visibility) {
        if (scrollbar_visibility_ == visibility) {
            return;
        }
        scrollbar_visibility_ = visibility;
        if (visibility == scene::ScrollbarVisibility::hidden && scrollbar_) {
            scrollbar_->reset(this);
        }
        mark_paint_dirty();
    }

    auto TextArea::scrollbar_visibility() const noexcept -> scene::ScrollbarVisibility {
        return scrollbar_visibility_;
    }

    void TextArea::set_scroll_behavior(const scene::ScrollBehavior behavior) {
        if (scroll_behavior_ == behavior) {
            return;
        }
        scroll_behavior_ = behavior;
        if (behavior == scene::ScrollBehavior::stepped && scrollbar_) {
            scrollbar_->cancel_smooth_scroll();
        }
    }

    auto TextArea::scroll_behavior() const noexcept -> scene::ScrollBehavior {
        return scroll_behavior_;
    }

    auto TextArea::scrollbar_spec() const -> internal::ScrollbarViewportSpec {
        const float vp_w = std::max(0.0F, width());
        const float vp_h = viewport_height();
        return {
            .viewport = foundation::NanRect::from_xywh(0.0F, padding_y_, vp_w, vp_h),
            .content_size = foundation::NanSize(vp_w, content_height()),
            .scroll_offset = foundation::NanPoint(0.0F, scroll_y_),
            .vertical_enabled = true,
            .horizontal_enabled = false,
            .visibility = scrollbar_visibility_,
        };
    }

    auto TextArea::on_input_capture(scene::InputEvent& event) -> bool {
        if (disabled_ || !scrollbar_ || !system_) {
            return false;
        }
        return scrollbar_->handle_capture_input(
            *this,
            event,
            scrollbar_spec(),
            *system_,
            appearance_,
            [this](const foundation::NanPoint next) {
                const float clamped = std::clamp(next.get_y(), 0.0F, maximum_scroll_y());
                if (clamped != scroll_y_) {
                    scroll_y_ = clamped;
                    const auto caret = edit_.caret_geometry();
                    wheel_caret_.emplace(caret.x, caret.top);
                    mark_paint_dirty();
                }
            }
        );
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
            drag_mode_ = DragSelectionMode::character;
            click_count_ = 0;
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
            const float dy = -wheel.delta().get_y() * wheel_step;
            if (scrollbar_ && system_) {
                const bool consumed = scrollbar_->apply_wheel_delta(
                    *this,
                    foundation::NanPoint(0.0F, scroll_y_),
                    foundation::NanPoint(0.0F, maximum_scroll_y()),
                    foundation::NanPoint(0.0F, dy),
                    scroll_behavior_,
                    *system_,
                    appearance_,
                    [this](const foundation::NanPoint next) {
                        const float clamped = std::clamp(next.get_y(), 0.0F, maximum_scroll_y());
                        if (clamped != scroll_y_) {
                            scroll_y_ = clamped;
                            const auto caret = edit_.caret_geometry();
                            wheel_caret_.emplace(caret.x, caret.top);
                            mark_paint_dirty();
                        }
                    }
                );
                if (consumed) {
                    const auto caret = edit_.caret_geometry();
                    wheel_caret_.emplace(caret.x, caret.top);
                    event.accept();
                    return true;
                }
                return false;
            }
            const float before = scroll_y_;
            scroll_y_ = std::clamp(scroll_y_ + dy, 0.0F, maximum_scroll_y());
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
            if (mouse.button() == scene::MouseButtonEvent::Button::right && mouse.is_pressed()) {
                if (context_menu_enabled_) {
                    if (is_inside_tree()) {
                        get_tree()->set_focus(
                            this,
                            scene::FocusRequestContext {
                                .reason = scene::FocusRequestReason::pointer,
                                .modality = scene::InputModality::pointer,
                            }
                        );
                    }
                    open_context_menu(mouse.screen_pos());
                    event.accept();
                    return true;
                }
                return false;
            }
            if (mouse.button() == scene::MouseButtonEvent::Button::left && mouse.is_pressed()) {
                if (context_menu_ && context_menu_->is_open()) {
                    context_menu_->close();
                }
                const auto now = std::chrono::steady_clock::now();
                const float dx = mouse.screen_pos().get_x() - last_click_pos_.get_x();
                const float dy = mouse.screen_pos().get_y() - last_click_pos_.get_y();
                const bool within_multi_click = click_count_ > 0 && !mouse.modifiers().shift
                    && (now - last_click_time_) <= kMultiClickInterval
                    && (dx * dx + dy * dy) <= kMultiClickDistance * kMultiClickDistance;
                click_count_ = within_multi_click ? (click_count_ % 3) + 1 : 1;
                last_click_time_ = now;
                last_click_pos_ = mouse.screen_pos();
                last_drag_screen_pos_ = mouse.screen_pos();

                if (click_count_ == 2) {
                    const auto local = to_local(mouse.screen_pos());
                    const auto stop = edit_.caret_at(
                        foundation::NanPoint(
                            local.get_x() - padding_x_,
                            local.get_y() - padding_y_ + scroll_y_
                        )
                    );
                    drag_origin_range_ = edit_.word_range_at(stop.source_offset);
                    edit_.select_word_at(stop.source_offset);
                    drag_mode_ = DragSelectionMode::word;
                }
                else if (click_count_ == 3) {
                    const auto local = to_local(mouse.screen_pos());
                    const auto stop = edit_.caret_at(
                        foundation::NanPoint(
                            local.get_x() - padding_x_,
                            local.get_y() - padding_y_ + scroll_y_
                        )
                    );
                    drag_origin_range_ = edit_.line_range_at(stop.source_offset);
                    edit_.select_line_at(stop.source_offset);
                    drag_mode_ = DragSelectionMode::line;
                }
                else {
                    place_caret(mouse.screen_pos(), mouse.modifiers().shift);
                    drag_mode_ = DragSelectionMode::character;
                }
                dragging_ = true;
                if (is_inside_tree()) {
                    get_tree()->set_pointer_capture(this);
                }
                mark_paint_dirty();
                event.accept();
                return true;
            }
            if (mouse.button() == scene::MouseButtonEvent::Button::left) {
                dragging_ = false;
                drag_mode_ = DragSelectionMode::character;
                if (is_inside_tree()) {
                    get_tree()->release_pointer_capture(this);
                }
                event.accept();
                return true;
            }
        }
        if (event.type() == scene::EventType::mouse_move && dragging_) {
            last_drag_screen_pos_ = static_cast<scene::MouseMoveEvent&>(event).screen_pos();
            extend_drag_selection(last_drag_screen_pos_);
            mark_paint_dirty();
            event.accept();
            return true;
        }
        if (event.type() == scene::EventType::key) {
            const auto& key = static_cast<scene::KeyEvent&>(event);
            if (key.is_pressed() && context_menu_enabled_
                && (key.logical_key() == foundation::LogicalKey::menu
                    || (key.logical_key() == foundation::LogicalKey::f10 && key.modifiers().shift)))
            {
                const auto bounds = global_bounds();
                const auto caret = edit_.caret_geometry();
                const float x = std::clamp(
                    bounds.get_left() + padding_x_ + caret.x,
                    bounds.get_left(),
                    bounds.get_right()
                );
                const float y = std::clamp(
                    bounds.get_top() + padding_y_ - scroll_y_ + caret.top + caret.height,
                    bounds.get_top(),
                    bounds.get_bottom()
                );
                open_context_menu(foundation::NanPoint(x, y));
                event.accept();
                return true;
            }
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

    void TextArea::on_draw_overlay(render::DrawContext& ctx) {
        if (!scrollbar_ || !system_) {
            return;
        }
        scrollbar_->paint(ctx, scrollbar_spec(), *system_, appearance_);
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
        if (context_menu_) {
            context_menu_->layout_to(foundation::NanRect::empty());
        }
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
            .wrap = theme::TextWrap::wrap,
            .overflow = theme::TextOverflow::clip,
            // 0 = 不设行数上限：多行布局必须覆盖全部内容，滚动由外壳负责。
            .max_lines = 0,
        };
        text::TextStyle placeholder_style {
            .color = context.text_color_from_context ? context.text_color : style.placeholder.color,
            .font_size = font_size,
            .font = font,
            .overflow = theme::TextOverflow::ellipsis,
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

    void TextArea::extend_drag_selection(const foundation::NanPoint screen_point) {
        if (drag_mode_ == DragSelectionMode::character) {
            place_caret(screen_point, true);
            return;
        }
        const auto local = to_local(screen_point);
        const auto stop = edit_.caret_at(
            foundation::NanPoint(local.get_x() - padding_x_, local.get_y() - padding_y_ + scroll_y_)
        );
        const auto [hit_begin, hit_end] = drag_mode_ == DragSelectionMode::word
            ? edit_.word_range_at(stop.source_offset)
            : edit_.line_range_at(stop.source_offset);
        const auto [origin_begin, origin_end] = drag_origin_range_;
        if (hit_begin < origin_begin) {
            edit_.set_selection(
                primitives::TextSelection {
                    .anchor = origin_end,
                    .anchor_affinity = text::TextAffinity::downstream,
                    .focus = hit_begin,
                    .focus_affinity = text::TextAffinity::downstream,
                }
            );
        }
        else {
            edit_.set_selection(
                primitives::TextSelection {
                    .anchor = origin_begin,
                    .anchor_affinity = text::TextAffinity::downstream,
                    .focus = std::max(origin_end, hit_end),
                    .focus_affinity = text::TextAffinity::downstream,
                }
            );
        }
    }

    void TextArea::open_context_menu(const foundation::NanPoint screen_point) {
        if (!context_menu_enabled_ || disabled_ || !is_inside_tree()) {
            return;
        }
        if (!context_menu_) {
            context_menu_ = DropdownMenu::create(nullptr, {}, theme_view_);
            context_menu_->set_gap(2.0F);
            context_menu_->set_on_select([weak = std::weak_ptr<TextArea>(
                                              std::static_pointer_cast<TextArea>(shared_from_this())
                                          )](const std::string_view id) {
                if (const auto self = weak.lock()) {
                    self->execute_context_menu_command(id);
                }
            });
            add_child(context_menu_);
            context_menu_->layout_to(foundation::NanRect::empty());
        }
        const bool masked = edit_.text_input_purpose() == scene::TextInputPurpose::password;
        const bool has_clipboard = get_tree()->clipboard() != nullptr;
        context_menu_->set_items({
            MenuItem {
                .id = "undo",
                .label = "Undo",
                .shortcut = "Ctrl+Z",
                .disabled = read_only_ || !edit_.can_undo(),
            },
            MenuItem {
                .id = "redo",
                .label = "Redo",
                .shortcut = "Ctrl+Y",
                .disabled = read_only_ || !edit_.can_redo(),
            },
            MenuItem {.kind = MenuItemKind::separator},
            MenuItem {
                .id = "cut",
                .label = "Cut",
                .shortcut = "Ctrl+X",
                .disabled = masked || read_only_ || !edit_.has_selection() || !has_clipboard,
            },
            MenuItem {
                .id = "copy",
                .label = "Copy",
                .shortcut = "Ctrl+C",
                .disabled = masked || !edit_.has_selection() || !has_clipboard,
            },
            MenuItem {
                .id = "paste",
                .label = "Paste",
                .shortcut = "Ctrl+V",
                .disabled = read_only_ || !has_clipboard,
            },
            MenuItem {.kind = MenuItemKind::separator},
            MenuItem {
                .id = "select_all",
                .label = "Select All",
                .shortcut = "Ctrl+A",
                .disabled = edit_.value().empty(),
            },
        });
        context_menu_->set_external_anchor_rect(
            std::static_pointer_cast<scene::NanControl>(shared_from_this()),
            foundation::NanRect::from_xywh(screen_point.get_x(), screen_point.get_y(), 1.0F, 1.0F)
        );
        context_menu_->open();
    }

    void TextArea::execute_context_menu_command(const std::string_view command_id) {
        if (disabled_) {
            return;
        }
        auto* clipboard = is_inside_tree() ? get_tree()->clipboard() : nullptr;
        std::optional<scene::EditCommand> command;
        if (command_id == "undo") {
            command = scene::EditCommand::undo;
        }
        else if (command_id == "redo") {
            command = scene::EditCommand::redo;
        }
        else if (command_id == "cut") {
            command = scene::EditCommand::cut;
        }
        else if (command_id == "copy") {
            command = scene::EditCommand::copy;
        }
        else if (command_id == "paste") {
            command = scene::EditCommand::paste;
        }
        else if (command_id == "select_all") {
            command = scene::EditCommand::select_all;
        }
        if (command && edit_.execute_edit_command(*command, clipboard)) {
            mark_paint_dirty();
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
        if (scrollbar_) {
            scrollbar_->cancel_smooth_scroll();
        }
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
