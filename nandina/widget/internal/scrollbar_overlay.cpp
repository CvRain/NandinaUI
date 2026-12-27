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

    void ScrollbarOverlayController::reset(scene::NanControl* host) {
        const bool was_dragging = drag_axis_ != DragAxis::none;
        const bool was_hovered = vertical_hovered_ || horizontal_hovered_;
        drag_axis_ = DragAxis::none;
        drag_grab_offset_ = 0.0F;
        vertical_hovered_ = false;
        horizontal_hovered_ = false;
        if (host != nullptr) {
            if (was_dragging && host->is_inside_tree()) {
                host->get_tree()->release_pointer_capture(host);
            }
            if (was_dragging || was_hovered) {
                host->mark_paint_dirty();
            }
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
            if (drag_axis_ != DragAxis::none || vertical_hovered_ || horizontal_hovered_) {
                reset(&host);
            }
            return false;
        }

        if (event.type() == scene::EventType::mouse_leave) {
            if (vertical_hovered_ || horizontal_hovered_) {
                vertical_hovered_ = false;
                horizontal_hovered_ = false;
                host.mark_paint_dirty();
            }
            return false;
        }

        const auto base_style =
            theme::resolve_scrollbar(system, appearance, theme::ScrollbarVisualState::normal);
        const auto geom = compute_scrollbar_geometry(spec, base_style.metrics);

        if (event.type() == scene::EventType::mouse_move) {
            const auto& move = static_cast<const scene::MouseMoveEvent&>(event);
            const auto local = host.to_local(move.screen_pos());

            if (drag_axis_ == DragAxis::vertical) {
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

            const bool next_v = geom.vertical.visible && contains_point(geom.vertical.track, local);
            const bool next_h =
                !next_v && geom.horizontal.visible && contains_point(geom.horizontal.track, local);
            if (next_v != vertical_hovered_ || next_h != horizontal_hovered_) {
                vertical_hovered_ = next_v;
                horizontal_hovered_ = next_h;
                host.mark_paint_dirty();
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
                    host.mark_paint_dirty();
                    event.accept();
                    return true;
                }
                return false;
            }

            const auto local = host.to_local(mouse.screen_pos());
            if (geom.vertical.scrollable && contains_point(geom.vertical.track, local)) {
                if (contains_point(geom.vertical.thumb, local)) {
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
            if (geom.horizontal.scrollable && contains_point(geom.horizontal.track, local)) {
                if (contains_point(geom.horizontal.thumb, local)) {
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
        const auto geom = compute_scrollbar_geometry(spec, normal_style.metrics);
        const auto paint_bar =
            [&](const ScrollbarBarGeometry& bar, const bool hovered, const bool pressed) {
                if (!bar.visible) {
                    return;
                }
                const auto style =
                    theme::resolve_scrollbar(system, appearance, bar_state(hovered, pressed));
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
                        ctx.opacity()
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
                        ctx.opacity()
                    );
                }
            };

        paint_bar(geom.vertical, vertical_hovered_, drag_axis_ == DragAxis::vertical);
        paint_bar(geom.horizontal, horizontal_hovered_, drag_axis_ == DragAxis::horizontal);
    }
} // namespace nandina::widget::internal
