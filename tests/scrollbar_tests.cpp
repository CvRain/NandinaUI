//
// Scrollbar recipe, overlay controller, and scrollable widget integration tests.
//

#include <nandina/reactive/graph.hpp>
#include <nandina/reactive/scope.hpp>
#include <nandina/render/draw_context.hpp>
#include <nandina/render/render_device.hpp>
#include <nandina/scene/input_event.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/design_system.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/authoring.hpp>
#include <nandina/widget/build_context.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/data_table.hpp>
#include <nandina/widget/internal/scrollbar_overlay.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/layout.hpp>
#include <nandina/widget/list_view.hpp>
#include <nandina/widget/scroll_view.hpp>
#include <nandina/widget/text_area.hpp>
#include <nandina/widget/tree_model.hpp>
#include <nandina/widget/tree_view.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace nandina;

namespace
{
    class RecordingDevice final: public render::IRenderDevice {
    public:
        struct RoundedRectCall {
            foundation::NanRect rect {};
            float radius = 0.0F;
            foundation::NanColor color {};
        };

        std::vector<RoundedRectCall> rounded_rects;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {}
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void draw_rounded_rect(
            const foundation::NanRect& rect,
            const float radius,
            const foundation::NanColor& color
        ) override {
            rounded_rects.push_back({.rect = rect, .radius = radius, .color = color});
        }
        void draw_rounded_rect_outline(
            const foundation::NanRect&,
            float,
            float,
            const foundation::NanColor&
        ) override {}
        void draw_line(
            const foundation::NanPoint&,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}
        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
        }
        void draw_text(
            std::string_view,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}
    };

    class SimpleRowModel final: public widget::TypedRowModelBase<SimpleRowModel> {
    public:
        std::vector<std::string> rows;

        explicit SimpleRowModel(const std::size_t count) {
            rows.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                rows.push_back("Row " + std::to_string(i));
            }
        }

        [[nodiscard]] auto row_count() const noexcept -> std::size_t override {
            return rows.size();
        }
        [[nodiscard]] auto row_id(const std::size_t row) const -> widget::RowId override {
            return widget::RowId {.value = row + 1};
        }
    };

    class SimpleTreeModel final: public widget::TypedTreeModelBase<SimpleTreeModel> {
    public:
        std::vector<std::string> items;

        explicit SimpleTreeModel(const std::size_t count) {
            items.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                items.push_back("Node " + std::to_string(i));
            }
        }

        [[nodiscard]] auto row_count() const noexcept -> std::size_t override {
            return items.size();
        }
        [[nodiscard]] auto row_id(const std::size_t row) const -> widget::RowId override {
            return widget::RowId {.value = row + 1};
        }
        [[nodiscard]] auto parent(widget::RowId) const -> std::optional<widget::RowId> override {
            return std::nullopt;
        }
        [[nodiscard]] auto child_count(widget::RowId) const -> std::size_t override {
            return 0;
        }
        [[nodiscard]] auto child(widget::RowId, std::size_t) const -> widget::RowId override {
            return {};
        }
    };

    class SimpleLabelDelegate final: public widget::IItemDelegate {
    public:
        auto create_item(const widget::BuildContext& ui, const widget::ItemBinding& binding)
            -> std::shared_ptr<scene::NanControl> override {
            auto label = widget::Label::create(
                ui.graph(),
                "Item " + std::to_string(binding.model_row),
                ui.theme()
            );
            return label;
        }
        void update_item(scene::NanControl&, const widget::ItemBinding&) override {}
    };

    void click_left(scene::NanSceneTree& tree, const float x, const float y) {
        tree.dispatch_mouse_button(
            scene::MouseButtonEvent(
                scene::MouseButtonEvent::Button::left,
                scene::MouseButtonEvent::Action::press,
                foundation::NanPoint(x, y)
            )
        );
        tree.dispatch_mouse_button(
            scene::MouseButtonEvent(
                scene::MouseButtonEvent::Button::left,
                scene::MouseButtonEvent::Action::release,
                foundation::NanPoint(x, y)
            )
        );
    }

    void drag_left(
        scene::NanSceneTree& tree,
        const foundation::NanPoint from,
        const foundation::NanPoint to
    ) {
        tree.dispatch_mouse_button(
            scene::MouseButtonEvent(
                scene::MouseButtonEvent::Button::left,
                scene::MouseButtonEvent::Action::press,
                from
            )
        );
        tree.dispatch_mouse_move(scene::MouseMoveEvent(to, to - from));
        tree.dispatch_mouse_button(
            scene::MouseButtonEvent(
                scene::MouseButtonEvent::Button::left,
                scene::MouseButtonEvent::Action::release,
                to
            )
        );
    }
} // namespace

TEST_CASE("resolve_scrollbar resolves state rules and overrides", "[scrollbar][theme]") {
    const auto& system = *theme::default_design_system_shared();
    const auto normal = theme::resolve_scrollbar(
        system,
        theme::ColorAppearance::light,
        theme::ScrollbarVisualState::normal
    );
    const auto hovered = theme::resolve_scrollbar(
        system,
        theme::ColorAppearance::light,
        theme::ScrollbarVisualState::hovered
    );
    const auto pressed = theme::resolve_scrollbar(
        system,
        theme::ColorAppearance::light,
        theme::ScrollbarVisualState::pressed
    );

    REQUIRE(normal.track_fill.alpha() == Catch::Approx(0.0F));
    REQUIRE(normal.thumb_fill.alpha() > 0.0F);
    REQUIRE(hovered.track_fill.alpha() > 0.0F);
    REQUIRE(hovered.thumb_fill.alpha() > normal.thumb_fill.alpha());
    REQUIRE(pressed.thumb_fill.alpha() > hovered.thumb_fill.alpha());
    REQUIRE(normal.metrics.thickness == Catch::Approx(6.0F));
    REQUIRE(normal.metrics.inset == Catch::Approx(3.0F));
    REQUIRE(hovered.metrics.thickness == Catch::Approx(8.0F));
    REQUIRE(hovered.metrics.inset == Catch::Approx(2.0F));
    REQUIRE(normal.metrics.min_thumb_length == Catch::Approx(28.0F));
    REQUIRE(normal.behavior.idle_opacity == Catch::Approx(0.0F));
    REQUIRE(normal.behavior.hover_delay == Catch::Approx(0.12F));
    REQUIRE(normal.behavior.hide_delay == Catch::Approx(0.80F));
    REQUIRE(normal.behavior.fade_duration == Catch::Approx(0.18F));
    REQUIRE(normal.behavior.smooth_scroll);
    REQUIRE(normal.behavior.smooth_stiffness == Catch::Approx(14.0F));

    auto custom = theme::default_design_system();
    custom.components.scrollbar.rules.push_back(
        theme::ScrollbarRecipeRule {
            .metrics_thickness = theme::ThemeScalar::literal(12.0F),
            .metrics_inset = theme::ThemeScalar::literal(4.0F),
            .idle_opacity = theme::ThemeScalar::literal(0.18F),
            .hover_delay = theme::ThemeScalar::literal(0.25F),
            .smooth_scroll = false,
        }
    );
    const auto overridden = theme::resolve_scrollbar(
        custom,
        theme::ColorAppearance::dark,
        theme::ScrollbarVisualState::normal
    );
    REQUIRE(overridden.metrics.thickness == Catch::Approx(12.0F));
    REQUIRE(overridden.metrics.inset == Catch::Approx(4.0F));
    REQUIRE(overridden.behavior.idle_opacity == Catch::Approx(0.18F));
    REQUIRE(overridden.behavior.hover_delay == Catch::Approx(0.25F));
    REQUIRE_FALSE(overridden.behavior.smooth_scroll);
}

TEST_CASE(
    "compute_scrollbar_geometry handles visibility, clamping, and corner clearance",
    "[scrollbar]"
) {
    const theme::ResolvedScrollbarMetrics metrics {
        .thickness = 8.0F,
        .inset = 2.0F,
        .min_thumb_length = 28.0F,
        .radius = 4.0F,
    };

    SECTION("automatic hides when content fits") {
        const auto geom = widget::internal::compute_scrollbar_geometry(
            {
                .viewport = foundation::NanRect::from_xywh(0.0F, 0.0F, 200.0F, 150.0F),
                .content_size = foundation::NanSize(200.0F, 150.0F),
                .scroll_offset = foundation::NanPoint(0.0F, 0.0F),
                .vertical_enabled = true,
                .horizontal_enabled = false,
                .visibility = scene::ScrollbarVisibility::automatic,
            },
            metrics
        );
        REQUIRE_FALSE(geom.vertical.visible);
        REQUIRE_FALSE(geom.horizontal.visible);
    }

    SECTION("always shows track without thumb when non-scrollable") {
        const auto geom = widget::internal::compute_scrollbar_geometry(
            {
                .viewport = foundation::NanRect::from_xywh(0.0F, 0.0F, 200.0F, 150.0F),
                .content_size = foundation::NanSize(200.0F, 100.0F),
                .scroll_offset = foundation::NanPoint(0.0F, 0.0F),
                .vertical_enabled = true,
                .horizontal_enabled = false,
                .visibility = scene::ScrollbarVisibility::always,
            },
            metrics
        );
        REQUIRE(geom.vertical.visible);
        REQUIRE_FALSE(geom.vertical.scrollable);
        REQUIRE(geom.vertical.track.is_valid());
        REQUIRE_FALSE(geom.vertical.thumb.is_valid());
    }

    SECTION("hidden suppresses bars even when scrollable") {
        const auto geom = widget::internal::compute_scrollbar_geometry(
            {
                .viewport = foundation::NanRect::from_xywh(0.0F, 0.0F, 200.0F, 100.0F),
                .content_size = foundation::NanSize(200.0F, 600.0F),
                .scroll_offset = foundation::NanPoint(0.0F, 50.0F),
                .vertical_enabled = true,
                .horizontal_enabled = false,
                .visibility = scene::ScrollbarVisibility::hidden,
            },
            metrics
        );
        REQUIRE_FALSE(geom.vertical.visible);
    }

    SECTION("min_thumb_length and dual-axis corner clearance apply") {
        const auto geom = widget::internal::compute_scrollbar_geometry(
            {
                .viewport = foundation::NanRect::from_xywh(0.0F, 0.0F, 200.0F, 200.0F),
                .content_size = foundation::NanSize(4000.0F, 4000.0F),
                .scroll_offset = foundation::NanPoint(0.0F, 0.0F),
                .vertical_enabled = true,
                .horizontal_enabled = true,
                .visibility = scene::ScrollbarVisibility::automatic,
            },
            metrics
        );
        REQUIRE(geom.vertical.visible);
        REQUIRE(geom.horizontal.visible);
        REQUIRE(geom.vertical.thumb.get_height() == Catch::Approx(28.0F));
        REQUIRE(geom.horizontal.thumb.get_width() == Catch::Approx(28.0F));
        // Tracks do not overlap at bottom-right corner.
        REQUIRE(geom.vertical.track.get_bottom() < geom.horizontal.track.get_top());
        REQUIRE(geom.horizontal.track.get_right() < geom.vertical.track.get_left());
    }
}

TEST_CASE(
    "ScrollView thumb drag, track jump, visibility, overlay draw, and keyboard scroll",
    "[scrollbar][scroll-view]"
) {
    scene::NanSceneTree tree;
    auto scroll = widget::ScrollView::create(widget::ScrollAxis::vertical);
    auto col = widget::Column::create();
    int clicks = 0;
    auto btn = widget::Button::create("Full Row");
    btn->set_width(200.0F).set_height(600.0F);
    btn->set_on_click([&clicks] { ++clicks; });
    col->add(btn);
    scroll->set_child(col);
    tree.set_root(scroll);
    tree.layout_root(foundation::NanSize(200.0F, 150.0F));

    REQUIRE(scroll->maximum_scroll_offset().get_y() == Catch::Approx(450.0F));

    // Idle automatic scrollbar hides cleanly (idle_opacity == 0) until interaction.
    const auto has_thumb_draw = [](const RecordingDevice& dev) {
        return std::ranges::any_of(dev.rounded_rects, [](const auto& call) {
            return call.rect.get_left() >= 188.0F && call.rect.get_width() <= 10.0F
                && call.rect.get_height() >= 28.0F && call.color.alpha() > 0.0F;
        });
    };
    RecordingDevice device;
    tree.draw(device);
    REQUIRE_FALSE(has_thumb_draw(device));

    // Entering the viewport fades in the slim thumb.
    tree.dispatch_mouse_move(
        scene::MouseMoveEvent(foundation::NanPoint(50.0F, 50.0F), foundation::NanPoint::zero())
    );
    tree.process(0.10F);
    tree.process(0.10F);
    device.rounded_rects.clear();
    tree.draw(device);
    REQUIRE(has_thumb_draw(device));

    // Dragging scrollbar thumb scrolls content WITHOUT clicking the Button underneath.
    drag_left(tree, foundation::NanPoint(194.0F, 15.0F), foundation::NanPoint(194.0F, 95.0F));
    REQUIRE(clicks == 0);
    REQUIRE(scroll->scroll_offset().get_y() > 200.0F);

    // Track click above thumb jumps back up.
    const float before_jump = scroll->scroll_offset().get_y();
    click_left(tree, 194.0F, 5.0F);
    REQUIRE(clicks == 0);
    REQUIRE(scroll->scroll_offset().get_y() < before_jump);

    // Hidden scrollbar does not intercept clicks: click reaches Button underneath.
    scroll->set_scrollbar_visibility(scene::ScrollbarVisibility::hidden);
    REQUIRE(scroll->scrollbar_visibility() == scene::ScrollbarVisibility::hidden);
    click_left(tree, 194.0F, 15.0F);
    REQUIRE(clicks == 1);

    // Keyboard scrolling (bubbled from focused child button that does not consume arrows/PageDown).
    tree.set_focus(btn.get());
    scroll->set_scroll_offset(foundation::NanPoint(0.0F, 0.0F));
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::page_down, scene::KeyEvent::Action::press)
    );
    REQUIRE(scroll->scroll_offset().get_y() > 100.0F);
    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press));
    REQUIRE(scroll->scroll_offset().get_y() == Catch::Approx(450.0F));
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::home, scene::KeyEvent::Action::press)
    );
    REQUIRE(scroll->scroll_offset().get_y() == Catch::Approx(0.0F));
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(scroll->scroll_offset().get_y() == Catch::Approx(scroll->wheel_step()));
}

TEST_CASE(
    "ListView, DataTable, TreeView, and TextArea wire overlay scrollbar dragging",
    "[scrollbar]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme::ThemeManager themes;
    const widget::BuildContext ui(graph, scope, themes);

    SECTION("ListView scrollbar drag scrolls without selecting row") {
        scene::NanSceneTree tree;
        tree.set_theme_manager(themes);
        auto list = widget::ListView::create(ui, widget::SelectionMode::single, 30.0F);
        list->set_model(std::make_shared<SimpleRowModel>(30));
        list->set_delegate(std::make_shared<SimpleLabelDelegate>());
        tree.set_root(list);
        tree.layout_root(foundation::NanSize(200.0F, 150.0F));
        tree.layout_root(foundation::NanSize(200.0F, 150.0F));

        drag_left(tree, foundation::NanPoint(194.0F, 12.0F), foundation::NanPoint(194.0F, 100.0F));
        REQUIRE(list->scroll_offset() > 300.0F);
        REQUIRE(list->selection().selected().empty());
    }

    SECTION("DataTable scrollbar lives strictly below sticky header") {
        scene::NanSceneTree tree;
        tree.set_theme_manager(themes);
        auto table = widget::DataTable::create(
            ui,
            {widget::DataTableColumn {
                .id = widget::ColumnId {.value = "name"},
                .title = "Name",
                .track = widget::TableColumn {},
                .delegate = std::make_shared<SimpleLabelDelegate>(),
            }},
            widget::SelectionMode::single
        );
        table->set_row_height(30.0F);
        table->set_model(std::make_shared<SimpleRowModel>(30));
        tree.set_root(table);
        tree.layout_root(foundation::NanSize(200.0F, 180.0F));
        tree.layout_root(foundation::NanSize(200.0F, 180.0F));

        // Clicking inside header area (y=10 < header_height 30) does not drag scrollbar.
        drag_left(tree, foundation::NanPoint(194.0F, 10.0F), foundation::NanPoint(194.0F, 120.0F));
        REQUIRE(table->scroll_offset() == Catch::Approx(0.0F));

        // Dragging inside body area (y=40 >= 30) scrolls without selecting any cell.
        drag_left(tree, foundation::NanPoint(194.0F, 40.0F), foundation::NanPoint(194.0F, 140.0F));
        REQUIRE(table->scroll_offset() > 300.0F);
        REQUIRE(table->selection().selected().empty());
    }

    SECTION("TreeView scrollbar drag scrolls without selecting node") {
        scene::NanSceneTree tree;
        tree.set_theme_manager(themes);
        auto tv = widget::TreeView::create(ui, widget::SelectionMode::single, 30.0F);
        tv->set_model(std::make_shared<SimpleTreeModel>(30));
        tv->set_delegate(std::make_shared<SimpleLabelDelegate>());
        tree.set_root(tv);
        tree.layout_root(foundation::NanSize(200.0F, 150.0F));
        tree.layout_root(foundation::NanSize(200.0F, 150.0F));

        drag_left(tree, foundation::NanPoint(194.0F, 12.0F), foundation::NanPoint(194.0F, 100.0F));
        REQUIRE(tv->scroll_offset() > 300.0F);
        REQUIRE(tv->selection().selected().empty());
    }

    SECTION("TextArea scrollbar drag scrolls and persists across relayout") {
        scene::NanSceneTree tree;
        tree.set_theme_manager(themes);
        std::string lines;
        for (int i = 0; i < 20; ++i) {
            if (i > 0) {
                lines += '\n';
            }
            lines += "Line " + std::to_string(i);
        }
        auto area = widget::TextArea::create(lines);
        area->editable_text().set_caret(0);
        area->set_rows(3);
        tree.set_root(area);
        tree.layout_root(foundation::NanSize(240.0F, 100.0F));

        REQUIRE(area->scroll_offset().get_y() == Catch::Approx(0.0F));
        drag_left(tree, foundation::NanPoint(234.0F, 18.0F), foundation::NanPoint(234.0F, 70.0F));
        const float dragged_y = area->scroll_offset().get_y();
        REQUIRE(dragged_y > 30.0F);
        REQUIRE_FALSE(area->editable_text().has_selection());

        // Subsequent relayout keeps thumb-scrolled position (wheel_caret_ guard).
        tree.layout_root(foundation::NanSize(240.0F, 100.0F));
        REQUIRE(area->scroll_offset().get_y() == Catch::Approx(dragged_y));
    }

    SECTION("authoring shorthand configures scrollbar visibility and scroll behavior") {
        auto built = widget::authoring::scroll_view()
                         .scrollbar_visibility(scene::ScrollbarVisibility::always)
                         .scroll_behavior(scene::ScrollBehavior::stepped)
                         .build();
        REQUIRE(built->scrollbar_visibility() == scene::ScrollbarVisibility::always);
        REQUIRE(built->scroll_behavior() == scene::ScrollBehavior::stepped);
    }
}

TEST_CASE(
    "Scrollbar auto-hide fades out when idle and honors custom idle_opacity",
    "[scrollbar][auto-hide]"
) {
    scene::NanSceneTree tree;
    theme::ThemeManager themes;
    tree.set_theme_manager(themes);

    auto scroll = widget::ScrollView::create(widget::ScrollAxis::vertical);
    auto content = std::make_shared<scene::NanControl>(foundation::NanSize(200.0F, 600.0F));
    scroll->set_child(content);
    tree.set_root(scroll);
    tree.layout_root(foundation::NanSize(200.0F, 150.0F));

    const auto max_thumb_alpha = [&](RecordingDevice& dev) {
        dev.rounded_rects.clear();
        tree.draw(dev);
        float best = 0.0F;
        for (const auto& call: dev.rounded_rects) {
            if (call.rect.get_left() >= 188.0F && call.rect.get_height() >= 28.0F) {
                best = std::max(best, call.color.alpha());
            }
        }
        return best;
    };

    RecordingDevice device;
    // Starts completely hidden when idle.
    REQUIRE(max_thumb_alpha(device) == Catch::Approx(0.0F));

    // Wheel scroll reveals the scrollbar, then holds for hide_delay and fades out.
    tree.dispatch_mouse_wheel(
        scene::MouseWheelEvent(
            foundation::NanPoint(50.0F, 50.0F),
            foundation::NanPoint(0.0F, -1.0F)
        )
    );
    for (int i = 0; i < 4; ++i) {
        tree.process(0.05F);
    }
    REQUIRE(max_thumb_alpha(device) > 0.25F);

    // Advance past smooth convergence + hide_delay (0.8s) + fade_duration (0.18s).
    for (int i = 0; i < 30; ++i) {
        tree.process(0.08F);
    }
    REQUIRE(max_thumb_alpha(device) == Catch::Approx(0.0F));

    // Always mode ignores idle auto-hide.
    scroll->set_scrollbar_visibility(scene::ScrollbarVisibility::always);
    REQUIRE(max_thumb_alpha(device) > 0.25F);
}

TEST_CASE(
    "Scrollbar hover-intent debounce ignores quick sweeps and expands on sustained hover",
    "[scrollbar][hover-intent]"
) {
    scene::NanSceneTree tree;
    auto scroll = widget::ScrollView::create(widget::ScrollAxis::vertical);
    auto content = std::make_shared<scene::NanControl>(foundation::NanSize(200.0F, 600.0F));
    scroll->set_child(content);
    scroll->set_scrollbar_visibility(scene::ScrollbarVisibility::always);
    tree.set_root(scroll);
    tree.layout_root(foundation::NanSize(200.0F, 150.0F));

    const auto max_bar_width = [&]() {
        RecordingDevice dev;
        tree.draw(dev);
        float widest = 0.0F;
        for (const auto& call: dev.rounded_rects) {
            if (call.rect.get_left() >= 188.0F) {
                widest = std::max(widest, call.rect.get_width());
            }
        }
        return widest;
    };

    // Baseline normal state is slim (6px).
    REQUIRE(max_bar_width() == Catch::Approx(6.0F));

    // Quick sweep across track (50ms < 120ms hover_delay) must NOT highlight/expand.
    tree.dispatch_mouse_move(
        scene::MouseMoveEvent(foundation::NanPoint(195.0F, 50.0F), foundation::NanPoint(1.0F, 0.0F))
    );
    tree.process(0.05F);
    REQUIRE(max_bar_width() == Catch::Approx(6.0F));

    // Moving away cancels the pending hover timer.
    tree.dispatch_mouse_move(
        scene::MouseMoveEvent(
            foundation::NanPoint(100.0F, 50.0F),
            foundation::NanPoint(-95.0F, 0.0F)
        )
    );
    tree.process(0.10F);
    tree.process(0.10F);
    REQUIRE(max_bar_width() == Catch::Approx(6.0F));

    // Sustained hover (>= 120ms) expands to 8px and highlights.
    tree.dispatch_mouse_move(
        scene::MouseMoveEvent(
            foundation::NanPoint(195.0F, 50.0F),
            foundation::NanPoint(95.0F, 0.0F)
        )
    );
    tree.process(0.07F);
    REQUIRE(max_bar_width() == Catch::Approx(6.0F));
    tree.process(0.07F);
    REQUIRE(max_bar_width() == Catch::Approx(8.0F));
}

TEST_CASE(
    "Smooth scroll accumulates wheel momentum, snaps cleanly, cancels on drag, and honors reduced_motion",
    "[scrollbar][smooth-scroll]"
) {
    scene::NanSceneTree tree;
    theme::ThemeManager themes;
    tree.set_theme_manager(themes);

    auto scroll = widget::ScrollView::create(widget::ScrollAxis::vertical);
    auto content = std::make_shared<scene::NanControl>(foundation::NanSize(200.0F, 1200.0F));
    scroll->set_child(content).set_wheel_step(40.0F);
    tree.set_root(scroll);
    tree.layout_root(foundation::NanSize(200.0F, 200.0F));

    // Default automatic resolves to smooth: 2 rapid wheel notches accumulate to 80px target.
    const foundation::NanPoint inside(80.0F, 80.0F);
    tree.dispatch_mouse_wheel(scene::MouseWheelEvent(inside, foundation::NanPoint(0.0F, -1.0F)));
    tree.dispatch_mouse_wheel(scene::MouseWheelEvent(inside, foundation::NanPoint(0.0F, -1.0F)));
    REQUIRE(scroll->scroll_offset().get_y() == Catch::Approx(0.0F));

    // First frame advances smoothly part-way (not jumping all 80px in one frame).
    tree.process(0.016F);
    const float first_step = scroll->scroll_offset().get_y();
    REQUIRE(first_step > 5.0F);
    REQUIRE(first_step < 40.0F);

    // Subsequent frames converge smoothly to exact 80px target.
    for (int i = 0; i < 40; ++i) {
        tree.process(0.032F);
    }
    REQUIRE(scroll->scroll_offset().get_y() == Catch::Approx(80.0F));

    // Programmatic set_scroll_offset immediately cancels any in-flight smooth animation.
    tree.dispatch_mouse_wheel(scene::MouseWheelEvent(inside, foundation::NanPoint(0.0F, -2.0F)));
    tree.process(0.016F);
    scroll->set_scroll_offset(foundation::NanPoint(0.0F, 20.0F));
    tree.process(0.05F);
    REQUIRE(scroll->scroll_offset().get_y() == Catch::Approx(20.0F));

    // System reduced_motion automatically degrades smooth scrolling to immediate stepped.
    themes.set_system_reduced_motion(true);
    tree.dispatch_mouse_wheel(scene::MouseWheelEvent(inside, foundation::NanPoint(0.0F, -1.0F)));
    REQUIRE(scroll->scroll_offset().get_y() == Catch::Approx(60.0F));

    // Explicit stepped works even when reduced_motion is false.
    themes.set_system_reduced_motion(false);
    scroll->set_scroll_behavior(scene::ScrollBehavior::stepped);
    tree.dispatch_mouse_wheel(scene::MouseWheelEvent(inside, foundation::NanPoint(0.0F, -1.0F)));
    REQUIRE(scroll->scroll_offset().get_y() == Catch::Approx(100.0F));
}
