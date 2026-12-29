//
// widget/internal/scrollbar_overlay — shared overlay scrollbar geometry, drag controller,
// and painter.
//

#include "scrollbar_overlay.hpp"

#include "../../render/draw_context.hpp"
#include "../../scene/scene_tree.hpp"
#include "../primitives/box_painter.hpp"

#include <algorithm>
#include <cmath>

namespace nandina::widget::internal
{
    namespace
    {
        [[nodiscard]] auto
        contains_point(const foundation::NanRect& rect, const foundation::NanPoint point) noexcept
            -> bool {
            return rect.is_valid() && point.get_x() >= rect.get_left()
                && point.get_x() <= rect.get_right() && point.get_y() >= rect.get_top()
                && point.get_y() <= rect.get_bottom();
        }

        /// Combine normal and hovered metrics so hit-testing always covers the interactive
        /// (expanded) track region and avoids oscillation when the bar widens on hover.
        [[nodiscard]] auto interactive_metrics(
            const theme::ResolvedScrollbarStyle& normal,
            const theme::ResolvedScrollbarStyle& hovered
        ) noexcept -> theme::ResolvedScrollbarMetrics {
            return {
                .thickness = std::max(normal.metrics.thickness, hovered.metrics.thickness),
                .inset = std::min(normal.metrics.inset, hovered.metrics.inset),
                .min_thumb_length =
                    std::max(normal.metrics.min_thumb_length, hovered.metrics.min_thumb_length),
                .radius = std::max(normal.metrics.radius, hovered.metrics.radius),
            };
        }

        /// Extend the track hit rect flush to the outer viewport edge (Fitts's Law).
        [[nodiscard]] auto vertical_hit_rect(
            const foundation::NanRect& track,
            const foundation::NanRect& viewport
        ) noexcept -> foundation::NanRect {
            if (!track.is_valid()) {
                return track;
            }
            return foundation::NanRect::from_ltrb(
                track.get_left(),
                track.get_top(),
                std::max(track.get_right(), viewport.get_right()),
                track.get_bottom()
            );
        }

        [[nodiscard]] auto horizontal_hit_rect(
            const foundation::NanRect& track,
            const foundation::NanRect& viewport
        ) noexcept -> foundation::NanRect {
            if (!track.is_valid()) {
                return track;
            }
            return foundation::NanRect::from_ltrb(
                track.get_left(),
                track.get_top(),
                track.get_right(),
                std::max(track.get_bottom(), viewport.get_bottom())
            );
        }

        [[nodiscard]] auto
        clamped_idle_opacity(const theme::ResolvedScrollbarBehavior& behavior) noexcept -> float {
            if (!std::isfinite(behavior.idle_opacity)) {
                return 0.0F;
            }
            return std::clamp(behavior.idle_opacity, 0.0F, 1.0F);
        }

        constexpr float kSmoothSnapEpsilon = 0.25F;
        constexpr float kOpacityEpsilon = 1e-4F;
    } // namespace

    auto compute_scrollbar_geometry(
        const ScrollbarViewportSpec& spec,
        const theme::ResolvedScrollbarMetrics& metrics
    ) -> ScrollbarGeometry {
        ScrollbarGeometry result {};
        if (spec.visibility == scene::ScrollbarVisibility::hidden || !spec.viewport.is_valid()) {
            return result;
        }

        const float thickness = std::max(2.0F, metrics.thickness);
        const float inset = std::max(0.0F, metrics.inset);
        const float min_thumb = std::max(thickness, metrics.min_thumb_length);

        const float vp_w = spec.viewport.get_width();
        const float vp_h = spec.viewport.get_height();
        const float max_scroll_y = std::max(0.0F, spec.content_size.get_height() - vp_h);
        const float max_scroll_x = std::max(0.0F, spec.content_size.get_width() - vp_w);

        const bool v_scrollable = spec.vertical_enabled && max_scroll_y > 0.5F;
        const bool h_scrollable = spec.horizontal_enabled && max_scroll_x > 0.5F;
        const bool v_visible = spec.vertical_enabled
            && (spec.visibility == scene::ScrollbarVisibility::always || v_scrollable);
        const bool h_visible = spec.horizontal_enabled
            && (spec.visibility == scene::ScrollbarVisibility::always || h_scrollable);

        const float corner_clearance = (v_visible && h_visible) ? (thickness + inset) : 0.0F;

        if (v_visible) {
            const float track_length = vp_h - inset * 2.0F - corner_clearance;
            if (track_length > 2.0F && vp_w >= thickness + inset * 2.0F) {
                const float track_x = spec.viewport.get_right() - inset - thickness;
                const float track_y = spec.viewport.get_top() + inset;
                result.vertical.track =
                    foundation::NanRect::from_xywh(track_x, track_y, thickness, track_length);
                result.vertical.visible = true;
                result.vertical.scrollable = v_scrollable;
                result.vertical.max_scroll = max_scroll_y;
                if (v_scrollable && spec.content_size.get_height() > 0.0F) {
                    const float ratio =
                        std::clamp(vp_h / spec.content_size.get_height(), 0.0F, 1.0F);
                    const float thumb_h = std::clamp(
                        track_length * ratio,
                        std::min(min_thumb, track_length),
                        track_length
                    );
                    const float travel = std::max(0.0F, track_length - thumb_h);
                    const float fraction = max_scroll_y > 0.0F
                        ? std::clamp(spec.scroll_offset.get_y() / max_scroll_y, 0.0F, 1.0F)
                        : 0.0F;
                    result.vertical.thumb = foundation::NanRect::from_xywh(
                        track_x,
                        track_y + travel * fraction,
                        thickness,
                        thumb_h
                    );
                }
            }
        }

        if (h_visible) {
            const float track_length = vp_w - inset * 2.0F - corner_clearance;
            if (track_length > 2.0F && vp_h >= thickness + inset * 2.0F) {
                const float track_x = spec.viewport.get_left() + inset;
                const float track_y = spec.viewport.get_bottom() - inset - thickness;
                result.horizontal.track =
                    foundation::NanRect::from_xywh(track_x, track_y, track_length, thickness);
                result.horizontal.visible = true;
                result.horizontal.scrollable = h_scrollable;
                result.horizontal.max_scroll = max_scroll_x;
                if (h_scrollable && spec.content_size.get_width() > 0.0F) {
                    const float ratio =
                        std::clamp(vp_w / spec.content_size.get_width(), 0.0F, 1.0F);
                    const float thumb_w = std::clamp(
                        track_length * ratio,
                        std::min(min_thumb, track_length),
                        track_length
                    );
                    const float travel = std::max(0.0F, track_length - thumb_w);
                    const float fraction = max_scroll_x > 0.0F
                        ? std::clamp(spec.scroll_offset.get_x() / max_scroll_x, 0.0F, 1.0F)
                        : 0.0F;
                    result.horizontal.thumb = foundation::NanRect::from_xywh(
                        track_x + travel * fraction,
                        track_y,
                        thumb_w,
                        thickness
                    );
                }
            }
        }

        return result;
    }

    auto
    ScrollbarOverlayController::bar_state(const bool hovered, const bool pressed) const noexcept
        -> theme::ScrollbarVisualState {
        if (pressed) {
            return theme::ScrollbarVisualState::pressed;
        }
        if (hovered) {
            return theme::ScrollbarVisualState::hovered;
        }
        return theme::ScrollbarVisualState::normal;
    }

    void ScrollbarOverlayController::ensure_initialized(
        const theme::ResolvedScrollbarBehavior& behavior
    ) noexcept {
        if (!reveal_initialized_) {
            opacity_ = clamped_idle_opacity(behavior);
            reveal_initialized_ = true;
        }
    }

    auto ScrollbarOverlayController::effective_opacity(
        const scene::ScrollbarVisibility visibility,
        const theme::ResolvedScrollbarBehavior& behavior
    ) const noexcept -> float {
        if (visibility == scene::ScrollbarVisibility::hidden) {
            return 0.0F;
        }
        if (visibility == scene::ScrollbarVisibility::always) {
            return 1.0F;
        }
        if (!reveal_initialized_) {
            return clamped_idle_opacity(behavior);
        }
        return std::clamp(opacity_, 0.0F, 1.0F);
    }

    void
    ScrollbarOverlayController::set_reduced_motion(const bool reduced, scene::NanControl* host) {
        if (reduced_motion_ == reduced) {
            return;
        }
        reduced_motion_ = reduced;
        if (reduced_motion_ && host != nullptr
            && (smooth_active_ || hide_countdown_ > 0.0F || reveal_initialized_))
        {
            host->request_next_frame();
        }
    }

    void ScrollbarOverlayController::cancel_smooth_scroll() noexcept {
        smooth_active_ = false;
    }

    void ScrollbarOverlayController::reset(scene::NanControl* host) {
        const bool was_dragging = drag_axis_ != DragAxis::none;
        const bool was_visible =
            vertical_hovered_ || horizontal_hovered_ || viewport_hovered_ || opacity_ > 0.0F;
        drag_axis_ = DragAxis::none;
        drag_grab_offset_ = 0.0F;
        viewport_hovered_ = false;
        vertical_hovered_ = false;
        horizontal_hovered_ = false;
        pending_hover_axis_ = DragAxis::none;
        hover_intent_elapsed_ = 0.0F;
        reveal_initialized_ = false;
        opacity_ = 0.0F;
        hide_countdown_ = 0.0F;
        smooth_active_ = false;
        smooth_target_ = foundation::NanPoint::zero();
        if (host != nullptr) {
            if (was_dragging && host->is_inside_tree()) {
                host->get_tree()->release_pointer_capture(host);
            }
            if (was_dragging || was_visible) {
                host->mark_paint_dirty();
            }
        }
    }

    void ScrollbarOverlayController::notify_scrolled(
        scene::NanControl& host,
        const theme::DesignSystem& system,
        const theme::ColorAppearance appearance
    ) {
        const auto normal_style =
            theme::resolve_scrollbar(system, appearance, theme::ScrollbarVisualState::normal);
        const auto& behavior = normal_style.behavior;
        ensure_initialized(behavior);
        hide_countdown_ = std::max(0.0F, behavior.hide_delay);
        if (reduced_motion_ || behavior.fade_duration <= 0.0F) {
            if (std::abs(opacity_ - 1.0F) > kOpacityEpsilon) {
                opacity_ = 1.0F;
                host.mark_paint_dirty();
            }
        }
        else if (std::abs(opacity_ - 1.0F) > kOpacityEpsilon) {
            host.mark_paint_dirty();
        }
        if (host.is_inside_tree()) {
            host.request_next_frame();
        }
    }

    auto ScrollbarOverlayController::apply_wheel_delta(
        scene::NanControl& host,
        const foundation::NanPoint current_offset,
        const foundation::NanPoint max_offset,
        const foundation::NanPoint delta,
        const scene::ScrollBehavior behavior_override,
        const theme::DesignSystem& system,
        const theme::ColorAppearance appearance,
        const std::function<void(foundation::NanPoint)>& apply_offset
    ) -> bool {
        const auto normal_style =
            theme::resolve_scrollbar(system, appearance, theme::ScrollbarVisualState::normal);
        const auto& behavior = normal_style.behavior;

        const foundation::NanPoint base = smooth_active_ ? smooth_target_ : current_offset;
        const foundation::NanPoint next_target(
            std::clamp(base.get_x() + delta.get_x(), 0.0F, std::max(0.0F, max_offset.get_x())),
            std::clamp(base.get_y() + delta.get_y(), 0.0F, std::max(0.0F, max_offset.get_y()))
        );
        if (std::abs(next_target.get_x() - base.get_x()) <= kOpacityEpsilon
            && std::abs(next_target.get_y() - base.get_y()) <= kOpacityEpsilon)
        {
            return false;
        }

        notify_scrolled(host, system, appearance);

        const bool wants_smooth = behavior_override == scene::ScrollBehavior::smooth
            || (behavior_override == scene::ScrollBehavior::automatic && behavior.smooth_scroll);
        const bool use_smooth = wants_smooth && !reduced_motion_ && host.is_inside_tree()
            && std::isfinite(behavior.smooth_stiffness) && behavior.smooth_stiffness > 0.0F;
        if (!use_smooth) {
            smooth_active_ = false;
            apply_offset(next_target);
            return true;
        }

        smooth_target_ = next_target;
        smooth_active_ = true;
        host.request_next_frame();
        return true;
    }

    void ScrollbarOverlayController::tick(
        scene::NanControl& host,
        const float raw_dt,
        const ScrollbarViewportSpec& spec,
        const theme::DesignSystem& system,
        const theme::ColorAppearance appearance,
        const std::function<void(foundation::NanPoint)>& apply_offset
    ) {
        const float dt = std::isfinite(raw_dt) ? std::clamp(raw_dt, 0.0F, 0.1F) : 0.0F;
        const auto normal_style =
            theme::resolve_scrollbar(system, appearance, theme::ScrollbarVisualState::normal);
        const auto& behavior = normal_style.behavior;

        // 1. Advance smooth inertial wheel scrolling (frame-rate-independent exponential damping).
        if (smooth_active_) {
            const float max_x = spec.horizontal_enabled
                ? std::max(0.0F, spec.content_size.get_width() - spec.viewport.get_width())
                : 0.0F;
            const float max_y = spec.vertical_enabled
                ? std::max(0.0F, spec.content_size.get_height() - spec.viewport.get_height())
                : 0.0F;
            smooth_target_ = foundation::NanPoint(
                std::clamp(smooth_target_.get_x(), 0.0F, max_x),
                std::clamp(smooth_target_.get_y(), 0.0F, max_y)
            );
            const float stiffness =
                std::isfinite(behavior.smooth_stiffness) ? behavior.smooth_stiffness : 0.0F;
            if (reduced_motion_ || stiffness <= 0.0F) {
                smooth_active_ = false;
                apply_offset(smooth_target_);
            }
            else if (dt > 0.0F) {
                const float alpha = 1.0F - std::exp(-stiffness * dt);
                const auto cur = spec.scroll_offset;
                foundation::NanPoint next(
                    cur.get_x() + (smooth_target_.get_x() - cur.get_x()) * alpha,
                    cur.get_y() + (smooth_target_.get_y() - cur.get_y()) * alpha
                );
                if (std::abs(smooth_target_.get_x() - next.get_x()) < kSmoothSnapEpsilon
                    && std::abs(smooth_target_.get_y() - next.get_y()) < kSmoothSnapEpsilon)
                {
                    next = smooth_target_;
                    smooth_active_ = false;
                }
                apply_offset(next);
            }
            if (smooth_active_) {
                hide_countdown_ = std::max(hide_countdown_, std::max(0.0F, behavior.hide_delay));
            }
        }

        if (spec.visibility == scene::ScrollbarVisibility::hidden) {
            if (smooth_active_ && host.is_inside_tree()) {
                host.request_next_frame();
            }
            return;
        }

        // 2. Advance hover-intent debounce timer so quick pointer sweeps never flash the track.
        if (pending_hover_axis_ != DragAxis::none) {
            const float delay =
                std::isfinite(behavior.hover_delay) ? std::max(0.0F, behavior.hover_delay) : 0.0F;
            hover_intent_elapsed_ += dt;
            if (hover_intent_elapsed_ >= delay) {
                const bool next_v = pending_hover_axis_ == DragAxis::vertical;
                const bool next_h = pending_hover_axis_ == DragAxis::horizontal;
                pending_hover_axis_ = DragAxis::none;
                hover_intent_elapsed_ = 0.0F;
                if (next_v != vertical_hovered_ || next_h != horizontal_hovered_) {
                    vertical_hovered_ = next_v;
                    horizontal_hovered_ = next_h;
                    host.mark_paint_dirty();
                }
            }
        }

        // 3. Advance auto-hide hold countdown and fade opacity for automatic visibility.
        bool keep_animating = smooth_active_ || pending_hover_axis_ != DragAxis::none;
        if (spec.visibility == scene::ScrollbarVisibility::automatic) {
            ensure_initialized(behavior);
            const bool active_interaction =
                viewport_hovered_ || drag_axis_ != DragAxis::none || smooth_active_;
            if (!active_interaction && hide_countdown_ > 0.0F) {
                hide_countdown_ = std::max(0.0F, hide_countdown_ - dt);
            }
            const bool should_show = active_interaction || hide_countdown_ > 0.0F;
            const float target = should_show ? 1.0F : clamped_idle_opacity(behavior);
            const float fade = std::isfinite(behavior.fade_duration)
                ? std::max(0.0F, behavior.fade_duration)
                : 0.0F;
            const float before_opacity = opacity_;
            if (reduced_motion_ || fade <= 0.0F) {
                opacity_ = target;
            }
            else if (std::abs(opacity_ - target) > kOpacityEpsilon && dt > 0.0F) {
                const float step = dt / fade;
                if (opacity_ < target) {
                    opacity_ = std::min(target, opacity_ + step);
                }
                else {
                    opacity_ = std::max(target, opacity_ - step);
                }
            }
            if (std::abs(opacity_ - before_opacity) > kOpacityEpsilon) {
                host.mark_paint_dirty();
            }
            if ((!active_interaction && hide_countdown_ > 0.0F)
                || std::abs(opacity_ - target) > kOpacityEpsilon)
            {
                keep_animating = true;
            }
        }

        if (keep_animating && host.is_inside_tree()) {
            host.request_next_frame();
        }
    }

    auto ScrollbarOverlayController::handle_capture_input(
        scene::NanControl& host,
        scene::InputEvent& event,
        const ScrollbarViewportSpec& spec,
        const theme::DesignSystem& system,
        const theme::ColorAppearance appearance,
        const std::function<void(foundation::NanPoint)>& set_scroll_offset
    ) -> bool {
        if (spec.visibility == scene::ScrollbarVisibility::hidden) {
            if (drag_axis_ != DragAxis::none || vertical_hovered_ || horizontal_hovered_
                || pending_hover_axis_ != DragAxis::none)
            {
                reset(&host);
            }
            return false;
        }

        const auto normal_style =
            theme::resolve_scrollbar(system, appearance, theme::ScrollbarVisualState::normal);
        const auto hovered_style =
            theme::resolve_scrollbar(system, appearance, theme::ScrollbarVisualState::hovered);
        const auto& behavior = normal_style.behavior;

        if (event.type() == scene::EventType::mouse_enter) {
            ensure_initialized(behavior);
            if (!viewport_hovered_) {
                viewport_hovered_ = true;
                if (spec.visibility == scene::ScrollbarVisibility::automatic) {
                    if (reduced_motion_ || behavior.fade_duration <= 0.0F) {
                        opacity_ = 1.0F;
                    }
                    else if (host.is_inside_tree()) {
                        host.request_next_frame();
                    }
                    host.mark_paint_dirty();
                }
            }
            return false;
        }

        if (event.type() == scene::EventType::mouse_leave) {
            const bool had_visual_change = viewport_hovered_ || vertical_hovered_
                || horizontal_hovered_ || pending_hover_axis_ != DragAxis::none;
            viewport_hovered_ = false;
            pending_hover_axis_ = DragAxis::none;
            hover_intent_elapsed_ = 0.0F;
            if (drag_axis_ == DragAxis::none) {
                vertical_hovered_ = false;
                horizontal_hovered_ = false;
            }
            if (spec.visibility == scene::ScrollbarVisibility::automatic
                && drag_axis_ == DragAxis::none)
            {
                ensure_initialized(behavior);
                const float idle = clamped_idle_opacity(behavior);
                if (hide_countdown_ <= 0.0F && (reduced_motion_ || behavior.fade_duration <= 0.0F))
                {
                    opacity_ = idle;
                }
                else if (
                    host.is_inside_tree()
                    && (hide_countdown_ > 0.0F || std::abs(opacity_ - idle) > kOpacityEpsilon)
                )
                {
                    host.request_next_frame();
                }
            }
            if (had_visual_change) {
                host.mark_paint_dirty();
            }
            return false;
        }

        const auto hit_metrics = interactive_metrics(normal_style, hovered_style);
        const auto geom = compute_scrollbar_geometry(spec, hit_metrics);
        const auto v_hit = vertical_hit_rect(geom.vertical.track, spec.viewport);
        const auto h_hit = horizontal_hit_rect(geom.horizontal.track, spec.viewport);

        if (event.type() == scene::EventType::mouse_move) {
            const auto& move = static_cast<const scene::MouseMoveEvent&>(event);
            const auto local = host.to_local(move.screen_pos());

            if (drag_axis_ == DragAxis::vertical) {
                cancel_smooth_scroll();
                if (geom.vertical.scrollable && geom.vertical.thumb.is_valid()) {
                    const float travel =
                        geom.vertical.track.get_height() - geom.vertical.thumb.get_height();
                    if (travel > 0.0F) {
                        const float thumb_top = local.get_y() - drag_grab_offset_;
                        const float fraction = std::clamp(
                            (thumb_top - geom.vertical.track.get_top()) / travel,
                            0.0F,
                            1.0F
                        );
                        set_scroll_offset(
                            foundation::NanPoint(
                                spec.scroll_offset.get_x(),
                                fraction * geom.vertical.max_scroll
                            )
                        );
                    }
                }
                event.accept();
                return true;
            }
            if (drag_axis_ == DragAxis::horizontal) {
                cancel_smooth_scroll();
                if (geom.horizontal.scrollable && geom.horizontal.thumb.is_valid()) {
                    const float travel =
                        geom.horizontal.track.get_width() - geom.horizontal.thumb.get_width();
                    if (travel > 0.0F) {
                        const float thumb_left = local.get_x() - drag_grab_offset_;
                        const float fraction = std::clamp(
                            (thumb_left - geom.horizontal.track.get_left()) / travel,
                            0.0F,
                            1.0F
                        );
                        set_scroll_offset(
                            foundation::NanPoint(
                                fraction * geom.horizontal.max_scroll,
                                spec.scroll_offset.get_y()
                            )
                        );
                    }
                }
                event.accept();
                return true;
            }

            // Ensure viewport hover is recognized even when synthetic mouse_move events are
            // dispatched without a preceding mouse_enter.
            if (!viewport_hovered_ && contains_point(spec.viewport, local)) {
                ensure_initialized(behavior);
                viewport_hovered_ = true;
                if (spec.visibility == scene::ScrollbarVisibility::automatic) {
                    if (reduced_motion_ || behavior.fade_duration <= 0.0F) {
                        opacity_ = 1.0F;
                    }
                    else if (host.is_inside_tree()) {
                        host.request_next_frame();
                    }
                    host.mark_paint_dirty();
                }
            }

            const DragAxis hit_axis = geom.vertical.visible && contains_point(v_hit, local)
                ? DragAxis::vertical
                : (geom.horizontal.visible && contains_point(h_hit, local) ? DragAxis::horizontal
                                                                           : DragAxis::none);
            const DragAxis confirmed_axis = vertical_hovered_
                ? DragAxis::vertical
                : (horizontal_hovered_ ? DragAxis::horizontal : DragAxis::none);

            if (hit_axis == DragAxis::none) {
                pending_hover_axis_ = DragAxis::none;
                hover_intent_elapsed_ = 0.0F;
                if (vertical_hovered_ || horizontal_hovered_) {
                    vertical_hovered_ = false;
                    horizontal_hovered_ = false;
                    host.mark_paint_dirty();
                }
            }
            else if (hit_axis == confirmed_axis) {
                pending_hover_axis_ = DragAxis::none;
                hover_intent_elapsed_ = 0.0F;
            }
            else {
                // Moving from one axis directly to the other clears the previous hover state.
                if (vertical_hovered_ || horizontal_hovered_) {
                    vertical_hovered_ = false;
                    horizontal_hovered_ = false;
                    host.mark_paint_dirty();
                }
                const float delay = std::isfinite(behavior.hover_delay)
                    ? std::max(0.0F, behavior.hover_delay)
                    : 0.0F;
                if (delay <= 0.0F || !host.is_inside_tree()) {
                    pending_hover_axis_ = DragAxis::none;
                    hover_intent_elapsed_ = 0.0F;
                    vertical_hovered_ = hit_axis == DragAxis::vertical;
                    horizontal_hovered_ = hit_axis == DragAxis::horizontal;
                    host.mark_paint_dirty();
                }
                else if (pending_hover_axis_ != hit_axis) {
                    pending_hover_axis_ = hit_axis;
                    hover_intent_elapsed_ = 0.0F;
                    host.request_next_frame();
                }
            }
            return false;
        }

        if (event.type() == scene::EventType::mouse_button) {
            const auto& mouse = static_cast<const scene::MouseButtonEvent&>(event);
            if (mouse.button() != scene::MouseButtonEvent::Button::left) {
                return false;
            }
            if (!mouse.is_pressed()) {
                if (drag_axis_ != DragAxis::none) {
                    drag_axis_ = DragAxis::none;
                    drag_grab_offset_ = 0.0F;
                    if (host.is_inside_tree()) {
                        host.get_tree()->release_pointer_capture(&host);
                    }
                    if (!viewport_hovered_) {
                        vertical_hovered_ = false;
                        horizontal_hovered_ = false;
                        hide_countdown_ = std::max(0.0F, behavior.hide_delay);
                        if (host.is_inside_tree()) {
                            host.request_next_frame();
                        }
                    }
                    host.mark_paint_dirty();
                    event.accept();
                    return true;
                }
                return false;
            }

            const auto local = host.to_local(mouse.screen_pos());
            if (geom.vertical.scrollable && contains_point(v_hit, local)) {
                cancel_smooth_scroll();
                ensure_initialized(behavior);
                opacity_ = 1.0F;
                pending_hover_axis_ = DragAxis::none;
                hover_intent_elapsed_ = 0.0F;
                if (contains_point(vertical_hit_rect(geom.vertical.thumb, spec.viewport), local)) {
                    drag_axis_ = DragAxis::vertical;
                    drag_grab_offset_ = local.get_y() - geom.vertical.thumb.get_top();
                }
                else {
                    // Track click: jump by one viewport page toward the clicked position.
                    const float page = std::max(1.0F, spec.viewport.get_height() * 0.9F);
                    const float direction =
                        local.get_y() < geom.vertical.thumb.get_top() ? -1.0F : 1.0F;
                    const float next_y = std::clamp(
                        spec.scroll_offset.get_y() + direction * page,
                        0.0F,
                        geom.vertical.max_scroll
                    );
                    set_scroll_offset(foundation::NanPoint(spec.scroll_offset.get_x(), next_y));
                    drag_axis_ = DragAxis::vertical;
                    drag_grab_offset_ = geom.vertical.thumb.get_height() * 0.5F;
                }
                vertical_hovered_ = true;
                if (host.is_inside_tree()) {
                    host.get_tree()->set_pointer_capture(&host);
                }
                host.mark_paint_dirty();
                event.accept();
                return true;
            }
            if (geom.horizontal.scrollable && contains_point(h_hit, local)) {
                cancel_smooth_scroll();
                ensure_initialized(behavior);
                opacity_ = 1.0F;
                pending_hover_axis_ = DragAxis::none;
                hover_intent_elapsed_ = 0.0F;
                if (contains_point(
                        horizontal_hit_rect(geom.horizontal.thumb, spec.viewport),
                        local
                    ))
                {
                    drag_axis_ = DragAxis::horizontal;
                    drag_grab_offset_ = local.get_x() - geom.horizontal.thumb.get_left();
                }
                else {
                    const float page = std::max(1.0F, spec.viewport.get_width() * 0.9F);
                    const float direction =
                        local.get_x() < geom.horizontal.thumb.get_left() ? -1.0F : 1.0F;
                    const float next_x = std::clamp(
                        spec.scroll_offset.get_x() + direction * page,
                        0.0F,
                        geom.horizontal.max_scroll
                    );
                    set_scroll_offset(foundation::NanPoint(next_x, spec.scroll_offset.get_y()));
                    drag_axis_ = DragAxis::horizontal;
                    drag_grab_offset_ = geom.horizontal.thumb.get_width() * 0.5F;
                }
                horizontal_hovered_ = true;
                if (host.is_inside_tree()) {
                    host.get_tree()->set_pointer_capture(&host);
                }
                host.mark_paint_dirty();
                event.accept();
                return true;
            }
        }

        return false;
    }

    void ScrollbarOverlayController::paint(
        render::DrawContext& ctx,
        const ScrollbarViewportSpec& spec,
        const theme::DesignSystem& system,
        const theme::ColorAppearance appearance
    ) const {
        if (spec.visibility == scene::ScrollbarVisibility::hidden) {
            return;
        }
        const auto normal_style =
            theme::resolve_scrollbar(system, appearance, theme::ScrollbarVisualState::normal);
        const float opacity_multiplier = effective_opacity(spec.visibility, normal_style.behavior);
        if (opacity_multiplier <= kOpacityEpsilon) {
            return;
        }
        const float draw_opacity = ctx.opacity() * opacity_multiplier;
        const auto paint_axis =
            [&](const bool is_vertical, const bool hovered, const bool pressed) {
                const auto style =
                    theme::resolve_scrollbar(system, appearance, bar_state(hovered, pressed));
                const auto geom = compute_scrollbar_geometry(spec, style.metrics);
                const auto& bar = is_vertical ? geom.vertical : geom.horizontal;
                if (!bar.visible) {
                    return;
                }
                if (style.track_fill.alpha() > 0.0F && bar.track.is_valid()) {
                    const auto world_track =
                        render::world_bounds_from_local(ctx.world_transform(), bar.track);
                    primitives::BoxPainter::paint_fill(
                        ctx,
                        world_track,
                        theme::ResolvedBoxStyle {
                            .fill = style.track_fill,
                            .radius = style.metrics.radius,
                        },
                        draw_opacity
                    );
                }
                if (bar.scrollable && bar.thumb.is_valid() && style.thumb_fill.alpha() > 0.0F) {
                    const auto world_thumb =
                        render::world_bounds_from_local(ctx.world_transform(), bar.thumb);
                    primitives::BoxPainter::paint_fill(
                        ctx,
                        world_thumb,
                        theme::ResolvedBoxStyle {
                            .fill = style.thumb_fill,
                            .radius = style.metrics.radius,
                        },
                        draw_opacity
                    );
                }
            };

        paint_axis(true, vertical_hovered_, drag_axis_ == DragAxis::vertical);
        paint_axis(false, horizontal_hovered_, drag_axis_ == DragAxis::horizontal);
    }
} // namespace nandina::widget::internal
