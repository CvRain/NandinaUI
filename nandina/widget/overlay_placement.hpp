//
// widget/overlay_placement — public placement/alignment vocabulary for anchored overlays.
//

#ifndef NANDINA_EXPERIMENT_WIDGET_OVERLAY_PLACEMENT_HPP
#define NANDINA_EXPERIMENT_WIDGET_OVERLAY_PLACEMENT_HPP

namespace nandina::widget
{
    /// 浮层相对锚点的首选停靠方向；空间不足时定位器会翻转/夹取。
    enum class OverlayPlacement {
        top,
        right,
        bottom,
        left,
    };

    /// 浮层沿停靠方向垂直轴的起点对齐方式。
    enum class OverlayAlignment {
        start,
        center,
        end,
    };

} // namespace nandina::widget

#endif // NANDINA_EXPERIMENT_WIDGET_OVERLAY_PLACEMENT_HPP
