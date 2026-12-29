//
// widget/internal/scrollbar_overlay — shared overlay scrollbar geometry, drag controller,
// and painter for ScrollView, ListView, DataTable, TreeView, and TextArea.
//

#ifndef NANDINA_EXPERIMENT_WIDGET_INTERNAL_SCROLLBAR_OVERLAY_HPP
#define NANDINA_EXPERIMENT_WIDGET_INTERNAL_SCROLLBAR_OVERLAY_HPP

#include "../../foundation/geometry.hpp"
#include "../../scene/control.hpp"
#include "../../scene/input_event.hpp"
#include "../../theme/design_system.hpp"

#include <cstdint>
#include <functional>

namespace nandina::render
{
    class DrawContext;
}

namespace nandina::widget::internal
{
    struct ScrollbarViewportSpec {
        /// Local-space rect inside the host control where scrollbars live
        /// (e.g. DataTable body area below header).
        foundation::NanRect viewport {};
        foundation::NanSize content_size {};
        foundation::NanPoint scroll_offset {};
        bool vertical_enabled = false;
        bool horizontal_enabled = false;
        scene::ScrollbarVisibility visibility = scene::ScrollbarVisibility::automatic;
    };

    struct ScrollbarBarGeometry {
        foundation::NanRect track {};
        foundation::NanRect thumb {};
        bool visible = false;
        bool scrollable = false;
        float max_scroll = 0.0F;
    };

    struct ScrollbarGeometry {
        ScrollbarBarGeometry vertical {};
        ScrollbarBarGeometry horizontal {};
    };

    [[nodiscard]] auto compute_scrollbar_geometry(
        const ScrollbarViewportSpec& spec,
        const theme::ResolvedScrollbarMetrics& metrics
    ) -> ScrollbarGeometry;

    class ScrollbarOverlayController {
    public:
        /// Capture-phase pointer handling for thumb drag, track page-jump, viewport hover
        /// auto-hide, and hover-intent debounced track highlighting.
        /// Returns true when the scrollbar consumed the event.
        auto handle_capture_input(
            scene::NanControl& host,
            scene::InputEvent& event,
            const ScrollbarViewportSpec& spec,
            const theme::DesignSystem& system,
            theme::ColorAppearance appearance,
            const std::function<void(foundation::NanPoint)>& set_scroll_offset
        ) -> bool;

        /// Apply a wheel delta according to the resolved scroll behavior (stepped or smooth
        /// damped inertia). Returns true when the target offset moved (event should be accepted).
        auto apply_wheel_delta(
            scene::NanControl& host,
            foundation::NanPoint current_offset,
            foundation::NanPoint max_offset,
            foundation::NanPoint delta,
            scene::ScrollBehavior behavior_override,
            const theme::DesignSystem& system,
            theme::ColorAppearance appearance,
            const std::function<void(foundation::NanPoint)>& apply_offset
        ) -> bool;

        /// Reveal the overlay scrollbar transiently after an external/keyboard scroll.
        void notify_scrolled(
            scene::NanControl& host,
            const theme::DesignSystem& system,
            theme::ColorAppearance appearance
        );

        /// Advance smooth scrolling, hover-intent debounce, and auto-hide fade timers.
        void tick(
            scene::NanControl& host,
            float dt,
            const ScrollbarViewportSpec& spec,
            const theme::DesignSystem& system,
            theme::ColorAppearance appearance,
            const std::function<void(foundation::NanPoint)>& apply_offset
        );

        /// Paint visible vertical/horizontal scrollbars in the host's local space.
        void paint(
            render::DrawContext& ctx,
            const ScrollbarViewportSpec& spec,
            const theme::DesignSystem& system,
            theme::ColorAppearance appearance
        ) const;

        /// Synchronize system reduced-motion preference (degrades smooth scroll & fade).
        void set_reduced_motion(bool reduced, scene::NanControl* host = nullptr);

        /// Cancel any in-flight smooth scroll animation (call on manual drag / programmatic jump).
        void cancel_smooth_scroll() noexcept;

        /// Reset transient hover/drag/fade/smooth state (call on exit tree / disabled / hidden).
        void reset(scene::NanControl* host = nullptr);

        [[nodiscard]] auto is_dragging() const noexcept -> bool {
            return drag_axis_ != DragAxis::none;
        }
        [[nodiscard]] auto vertical_hovered() const noexcept -> bool {
            return vertical_hovered_;
        }
        [[nodiscard]] auto horizontal_hovered() const noexcept -> bool {
            return horizontal_hovered_;
        }
        [[nodiscard]] auto is_smooth_scrolling() const noexcept -> bool {
            return smooth_active_;
        }
        [[nodiscard]] auto smooth_target() const noexcept -> foundation::NanPoint {
            return smooth_target_;
        }
        [[nodiscard]] auto effective_opacity(
            scene::ScrollbarVisibility visibility,
            const theme::ResolvedScrollbarBehavior& behavior
        ) const noexcept -> float;

    private:
        enum class DragAxis : std::uint8_t {
            none,
            vertical,
            horizontal,
        };

        [[nodiscard]] auto bar_state(bool hovered, bool pressed) const noexcept
            -> theme::ScrollbarVisualState;
        void ensure_initialized(const theme::ResolvedScrollbarBehavior& behavior) noexcept;

        DragAxis drag_axis_ = DragAxis::none;
        float drag_grab_offset_ = 0.0F;
        bool viewport_hovered_ = false;
        bool vertical_hovered_ = false;
        bool horizontal_hovered_ = false;
        DragAxis pending_hover_axis_ = DragAxis::none;
        float hover_intent_elapsed_ = 0.0F;

        bool reveal_initialized_ = false;
        float opacity_ = 0.0F;
        float hide_countdown_ = 0.0F;

        bool smooth_active_ = false;
        foundation::NanPoint smooth_target_ {};
        bool reduced_motion_ = false;
    };
} // namespace nandina::widget::internal

#endif // NANDINA_EXPERIMENT_WIDGET_INTERNAL_SCROLLBAR_OVERLAY_HPP
