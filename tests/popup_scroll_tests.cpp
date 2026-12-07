//
// Shared popup scroll/placement math tests (no window, no widgets).
//

#include <nandina/widget/internal/popup_scroll.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>

using namespace nandina;

namespace
{
    using widget::OverlayPlacement;
    using widget::internal::PopupScrollState;
    using widget::internal::resolve_popup_placement;

    [[nodiscard]] auto rect(const float x, const float y, const float w, const float h)
        -> foundation::NanRect {
        return foundation::NanRect::from_xywh(x, y, w, h);
    }
} // namespace

TEST_CASE("popup scroll state clamps offsets and normalizes metrics", "[popup-scroll]") {
    PopupScrollState scroll;
    scroll.set_metrics(100.0F, 40.0F);
    REQUIRE(scroll.maximum_offset() == Catch::Approx(60.0F));
    REQUIRE(scroll.offset() == Catch::Approx(0.0F));
    REQUIRE_FALSE(scroll.can_scroll_up());
    REQUIRE(scroll.can_scroll_down());

    scroll.scroll_by(15.0F);
    REQUIRE(scroll.offset() == Catch::Approx(15.0F));
    scroll.scroll_by(1000.0F);
    REQUIRE(scroll.offset() == Catch::Approx(60.0F));
    REQUIRE(scroll.can_scroll_up());
    REQUIRE_FALSE(scroll.can_scroll_down());
    scroll.scroll_by(-1000.0F);
    REQUIRE(scroll.offset() == Catch::Approx(0.0F));

    scroll.reset();
    scroll.set_metrics(std::numeric_limits<float>::quiet_NaN(), -5.0F);
    REQUIRE(scroll.content_height() == Catch::Approx(0.0F));
    REQUIRE(scroll.viewport_height() == Catch::Approx(0.0F));
    REQUIRE(scroll.offset() == Catch::Approx(0.0F));

    // Content shorter than the viewport never scrolls.
    scroll.set_metrics(20.0F, 40.0F);
    REQUIRE(scroll.maximum_offset() == Catch::Approx(0.0F));
    scroll.scroll_by(10.0F);
    REQUIRE(scroll.offset() == Catch::Approx(0.0F));
}

TEST_CASE("popup scroll reveal handles variable rows and oversize rows", "[popup-scroll]") {
    PopupScrollState scroll;
    scroll.set_metrics(200.0F, 60.0F);

    // Row below the viewport: use its bottom edge.
    REQUIRE(scroll.reveal(80.0F, 110.0F));
    REQUIRE(scroll.offset() == Catch::Approx(50.0F));
    // Row above the viewport: use its top edge.
    REQUIRE(scroll.reveal(10.0F, 30.0F));
    REQUIRE(scroll.offset() == Catch::Approx(10.0F));
    // Row already visible: no movement.
    REQUIRE_FALSE(scroll.reveal(20.0F, 40.0F));
    // Oversized row: align its top edge rather than oscillating.
    REQUIRE(scroll.reveal(120.0F, 260.0F));
    REQUIRE(scroll.offset() == Catch::Approx(120.0F));
    REQUIRE_FALSE(scroll.reveal(120.0F, 260.0F));
    // Reveal first focusable including its leading group header (top = 0).
    REQUIRE(scroll.reveal(0.0F, 30.0F));
    REQUIRE(scroll.offset() == Catch::Approx(0.0F));
}

TEST_CASE("popup placement flips to the side with more space", "[popup-scroll][placement]") {
    const auto viewport = rect(0.0F, 0.0F, 1000.0F, 800.0F);

    // Preferred bottom lacks space; above has plenty: open upward, full desired height.
    const auto near_bottom = resolve_popup_placement(
        rect(100.0F, 700.0F, 120.0F, 30.0F),
        viewport,
        OverlayPlacement::bottom,
        8.0F,
        8.0F,
        400.0F,
        0.0F
    );
    REQUIRE(near_bottom.placement == OverlayPlacement::top);
    REQUIRE(near_bottom.surface_height == Catch::Approx(400.0F));

    // Preferred side fits: stay there.
    const auto near_top = resolve_popup_placement(
        rect(100.0F, 10.0F, 120.0F, 30.0F),
        viewport,
        OverlayPlacement::bottom,
        8.0F,
        8.0F,
        400.0F,
        0.0F
    );
    REQUIRE(near_top.placement == OverlayPlacement::bottom);
    REQUIRE(near_top.surface_height == Catch::Approx(400.0F));

    // Neither side fits: choose the larger side and clamp the height.
    const auto both_tight = resolve_popup_placement(
        rect(100.0F, 390.0F, 120.0F, 20.0F),
        viewport,
        OverlayPlacement::top,
        8.0F,
        8.0F,
        500.0F,
        0.0F
    );
    REQUIRE(both_tight.placement == OverlayPlacement::top);
    REQUIRE(both_tight.surface_height < 500.0F);

    // max_list_height caps even when the preferred side has more room.
    const auto capped = resolve_popup_placement(
        rect(100.0F, 100.0F, 120.0F, 30.0F),
        viewport,
        OverlayPlacement::bottom,
        8.0F,
        8.0F,
        600.0F,
        320.0F
    );
    REQUIRE(capped.surface_height == Catch::Approx(320.0F));
}

TEST_CASE(
    "popup placement keeps horizontal placement and positive extent",
    "[popup-scroll][placement]"
) {
    const auto viewport = rect(0.0F, 0.0F, 1000.0F, 800.0F);
    const auto right = resolve_popup_placement(
        rect(900.0F, 100.0F, 80.0F, 30.0F),
        viewport,
        OverlayPlacement::right,
        8.0F,
        8.0F,
        500.0F,
        0.0F
    );
    REQUIRE(right.placement == OverlayPlacement::right);
    REQUIRE(right.surface_height == Catch::Approx(500.0F));

    const auto right_tall = resolve_popup_placement(
        rect(900.0F, 100.0F, 80.0F, 30.0F),
        viewport,
        OverlayPlacement::right,
        8.0F,
        8.0F,
        2000.0F,
        0.0F
    );
    REQUIRE(right_tall.placement == OverlayPlacement::right);
    REQUIRE(right_tall.surface_height == Catch::Approx(784.0F));

    // A huge anchor spans the viewport: both vertical sides are non-positive, but the
    // returned extent must stay positive for the anchored positioner.
    const auto spanning = resolve_popup_placement(
        rect(100.0F, -100.0F, 120.0F, 1000.0F),
        viewport,
        OverlayPlacement::bottom,
        8.0F,
        8.0F,
        400.0F,
        0.0F
    );
    REQUIRE(spanning.surface_height == Catch::Approx(widget::internal::kMinimumPopupExtent));
    REQUIRE(spanning.surface_height > 0.0F);

    // Off-screen anchor above viewport must never yield a surface taller than the viewport.
    const auto offscreen = resolve_popup_placement(
        rect(100.0F, -200.0F, 120.0F, 30.0F),
        viewport,
        OverlayPlacement::bottom,
        8.0F,
        8.0F,
        2000.0F,
        0.0F
    );
    REQUIRE(offscreen.surface_height <= viewport.get_height() - 16.0F);

    // Non-finite anchor or viewport edges fall back safely to the minimum positive extent.
    const float inf = std::numeric_limits<float>::infinity();
    const auto non_finite = resolve_popup_placement(
        foundation::NanRect::from_ltrb(-inf, 0.0F, 100.0F, 30.0F),
        viewport,
        OverlayPlacement::bottom,
        8.0F,
        8.0F,
        200.0F,
        320.0F
    );
    REQUIRE(non_finite.surface_height == Catch::Approx(widget::internal::kMinimumPopupExtent));
}
