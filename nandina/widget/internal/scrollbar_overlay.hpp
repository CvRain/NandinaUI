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
        /// Capture-phase pointer handling for thumb drag, track page-jump, and hover feedback.
        /// Returns true when the scrollbar consumed the event.
        auto handle_capture_input(
            scene::NanControl& host,
            scene::InputEvent& event,
            const ScrollbarViewportSpec& spec,
            const theme::DesignSystem& system,
            theme::ColorAppearance appearance,
            const std::function<void(foundation::NanPoint)>& set_scroll_offset
        ) -> bool;

        /// Paint visible vertical/horizontal scrollbars in the host's local space.
        void paint(
            render::DrawContext& ctx,
            const ScrollbarViewportSpec& spec,
            const theme::DesignSystem& system,
            theme::ColorAppearance appearance
        ) const;

        /// Reset transient hover/drag state (call on exit tree / disabled).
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

    private:
        enum class DragAxis : std::uint8_t {
            none,
            vertical,
            horizontal,
        };

        [[nodiscard]] auto bar_state(bool hovered, bool pressed) const noexcept
            -> theme::ScrollbarVisualState;

        DragAxis drag_axis_ = DragAxis::none;
        float drag_grab_offset_ = 0.0F;
        bool vertical_hovered_ = false;
        bool horizontal_hovered_ = false;
    };
} // namespace nandina::widget::internal

#endif // NANDINA_EXPERIMENT_WIDGET_INTERNAL_SCROLLBAR_OVERLAY_HPP
