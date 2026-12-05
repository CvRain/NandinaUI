#ifndef NANDINA_EXPERIMENT_WIDGET_INTERNAL_ANCHORED_POSITIONER_HPP
#define NANDINA_EXPERIMENT_WIDGET_INTERNAL_ANCHORED_POSITIONER_HPP

#include "../../foundation/geometry.hpp"
#include "../overlay_placement.hpp"

namespace nandina::widget::internal
{
    struct AnchoredPositionOptions {
        OverlayPlacement placement = OverlayPlacement::bottom;
        OverlayAlignment alignment = OverlayAlignment::center;
        float gap = 0.0F;
        foundation::NanPoint offset = foundation::NanPoint::zero();
        float viewport_padding = 0.0F;
        bool flip = true;
        bool shift = true;
    };

    struct AnchoredPosition {
        foundation::NanRect rect;
        OverlayPlacement placement = OverlayPlacement::bottom;
        bool flipped = false;
        bool shifted = false;
    };

    [[nodiscard]] auto position_anchored_overlay(
        foundation::NanRect anchor,
        foundation::NanSize overlay_size,
        foundation::NanRect viewport,
        const AnchoredPositionOptions& options = {}
    ) -> AnchoredPosition;
} // namespace nandina::widget::internal

#endif
