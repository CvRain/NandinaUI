//
// widget/internal/popup_scroll - shared popup list scroll math and placement budget.
//
// Pure numeric helpers used by menu-like popup lists (DropdownMenu/ContextMenu/
// Combobox/CommandPalette/Select). They intentionally depend on neither the scene
// tree nor any widget: callers own row layout, clipping and input handling.
//

#ifndef NANDINA_EXPERIMENT_WIDGET_INTERNAL_POPUP_SCROLL_HPP
#define NANDINA_EXPERIMENT_WIDGET_INTERNAL_POPUP_SCROLL_HPP

#include "../../foundation/geometry.hpp"
#include "../overlay_placement.hpp"

#include <algorithm>
#include <cmath>

namespace nandina::widget::internal
{
    /// Minimum positive extent for a popup surface. The anchored positioner rejects
    /// non-positive surfaces; both the chosen side and the final height use this floor.
    inline constexpr float kMinimumPopupExtent = 1.0F;

    /**
     * Scroll state for a non-virtualized popup list.
     *
     * The caller keeps the actual row geometry (variable row heights are fine) and
     * maps content coordinates to local coordinates with `-offset()`. `reveal()` takes
     * an arbitrary row `[top, bottom)` so separators, group labels and wrapped rows do
     * not need a uniform-height assumption.
     */
    class PopupScrollState {
    public:
        /// content_height / viewport_height are logical pixels; non-finite or
        /// negative inputs are normalized to 0. The current offset is re-clamped.
        void set_metrics(const float content_height, const float viewport_height) noexcept {
            content_height_ = finite_non_negative(content_height);
            viewport_height_ = finite_non_negative(viewport_height);
            offset_ = std::clamp(offset_, 0.0F, maximum_offset());
        }

        [[nodiscard]] auto offset() const noexcept -> float {
            return offset_;
        }
        [[nodiscard]] auto content_height() const noexcept -> float {
            return content_height_;
        }
        [[nodiscard]] auto viewport_height() const noexcept -> float {
            return viewport_height_;
        }
        [[nodiscard]] auto maximum_offset() const noexcept -> float {
            return std::max(0.0F, content_height_ - viewport_height_);
        }

        /// Clamp the offset after adding `delta`. Callers consume wheel events inside
        /// the viewport even when the increment is clamped to 0.
        void scroll_by(const float delta) noexcept {
            if (!std::isfinite(delta)) {
                return;
            }
            offset_ = std::clamp(offset_ + delta, 0.0F, maximum_offset());
        }

        /**
         * Scroll just enough to make `[item_top, item_bottom)` visible.
         *
         * If the item is taller than the viewport it is aligned by its top edge to
         * avoid oscillating between its two ends. Returns true when the offset moved.
         */
        auto reveal(const float item_top, const float item_bottom) noexcept -> bool {
            if (viewport_height_ <= 0.0F || !std::isfinite(item_top) || !std::isfinite(item_bottom)
                || item_bottom <= item_top)
            {
                return false;
            }
            const float old = offset_;
            if (item_bottom - item_top >= viewport_height_) {
                offset_ = std::clamp(item_top, 0.0F, maximum_offset());
            }
            else if (item_top < offset_) {
                offset_ = std::clamp(item_top, 0.0F, maximum_offset());
            }
            else if (item_bottom > offset_ + viewport_height_) {
                offset_ = std::clamp(item_bottom - viewport_height_, 0.0F, maximum_offset());
            }
            return offset_ != old;
        }

        /// Reset to the top (opening a popup / replacing filtered rows).
        void reset() noexcept {
            offset_ = 0.0F;
        }

        [[nodiscard]] auto can_scroll_up() const noexcept -> bool {
            return offset_ > 0.0F;
        }
        [[nodiscard]] auto can_scroll_down() const noexcept -> bool {
            return offset_ < maximum_offset();
        }

    private:
        [[nodiscard]] static auto finite_non_negative(const float value) noexcept -> float {
            return std::isfinite(value) ? std::max(0.0F, value) : 0.0F;
        }

        float content_height_ = 0.0F;
        float viewport_height_ = 0.0F;
        float offset_ = 0.0F;
    };

    /// Result of choosing the vertical dock side and the resulting surface height.
    struct PopupPlacementBudget {
        OverlayPlacement placement = OverlayPlacement::bottom;
        float surface_height = kMinimumPopupExtent;
    };

    /**
     * Choose the dock side / final height for an anchored popup before positioning.
     *
     * `preferred` is the authored side. Vertical placements (top/bottom) first fit the
     * desired height on the preferred side; if it does not fit they choose the side
     * with more space. Shrinking the preferred side before flipping is deliberately
     * avoided (an anchor near the bottom would otherwise collapse a tall menu).
     * Left/right placements never flip vertically; their height budget is the viewport
     * height minus padding, and the anchored positioner keeps its own horizontal flip.
     *
     * `max_height <= 0` means unlimited. The caller must pass `placement` to the
     * positioner with `flip = (placement is left/right)`.
     */
    [[nodiscard]] inline auto resolve_popup_placement(
        const foundation::NanRect anchor,
        const foundation::NanRect viewport,
        const OverlayPlacement preferred,
        const float gap,
        const float viewport_padding,
        const float desired_height,
        const float max_height
    ) noexcept -> PopupPlacementBudget {
        const auto rect_finite = [](const foundation::NanRect& r) noexcept {
            return r.is_valid() && std::isfinite(r.get_left()) && std::isfinite(r.get_top())
                && std::isfinite(r.get_right()) && std::isfinite(r.get_bottom());
        };
        if (!rect_finite(anchor) || !rect_finite(viewport)) {
            return {.placement = preferred, .surface_height = kMinimumPopupExtent};
        }

        const float padding = std::isfinite(viewport_padding)
            ? std::clamp(
                  std::max(0.0F, viewport_padding),
                  0.0F,
                  std::min(viewport.get_width(), viewport.get_height()) * 0.5F
              )
            : 0.0F;
        const float resolved_gap = std::isfinite(gap) ? std::max(0.0F, gap) : 0.0F;

        float desired = std::isfinite(desired_height) ? std::max(0.0F, desired_height) : 0.0F;
        if (std::isfinite(max_height) && max_height > 0.0F) {
            desired = std::min(desired, max_height);
        }

        const float max_viewport_height = std::max(0.0F, viewport.get_height() - 2.0F * padding);
        if (preferred == OverlayPlacement::left || preferred == OverlayPlacement::right) {
            const float available = std::max(kMinimumPopupExtent, max_viewport_height);
            return {
                .placement = preferred,
                .surface_height = std::max(kMinimumPopupExtent, std::min(desired, available)),
            };
        }

        const auto below = std::clamp(
            viewport.get_bottom() - anchor.get_bottom() - resolved_gap - padding,
            0.0F,
            max_viewport_height
        );
        const auto above = std::clamp(
            anchor.get_top() - viewport.get_top() - resolved_gap - padding,
            0.0F,
            max_viewport_height
        );

        const bool prefer_top = preferred == OverlayPlacement::top;
        const auto preferred_available = prefer_top ? above : below;
        const auto other_available = prefer_top ? below : above;
        const auto other = prefer_top ? OverlayPlacement::bottom : OverlayPlacement::top;

        auto chosen = preferred;
        float available = preferred_available;
        if (preferred_available < desired && other_available > preferred_available) {
            chosen = other;
            available = other_available;
        }

        return {
            .placement = chosen,
            .surface_height =
                std::max(kMinimumPopupExtent, std::min(desired, std::max(available, 0.0F))),
        };
    }
} // namespace nandina::widget::internal

#endif // NANDINA_EXPERIMENT_WIDGET_INTERNAL_POPUP_SCROLL_HPP
