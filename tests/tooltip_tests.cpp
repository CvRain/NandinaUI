#include "theme_test_support.hpp"
//
// Theme / Tooltip tests.
//

#include <nandina/render/render_device.hpp>
#include <nandina/scene/overlay_host.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/scroll_view.hpp>
#include <nandina/widget/tooltip.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace nandina;

namespace
{
    class RecordingDevice final: public render::IRenderDevice {
    public:
        struct TextCall {
            std::string text;
            float size = 0.0F;
            foundation::NanPoint position;
            foundation::NanRect clip;
        };

        int rounded_rects = 0;
        foundation::NanRect last_fill;
        int text_calls = 0;
        std::vector<TextCall> texts;

        void begin_frame() override {}
        void end_frame() override {}
        foundation::NanRect current_clip;
        void set_clip(const foundation::NanRect& rect) override {
            current_clip = rect;
        }
        void clear_clip() override {
            current_clip = foundation::NanRect::empty();
        }
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {}
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void draw_rounded_rect(
            const foundation::NanRect& rect,
            float,
            const foundation::NanColor&
        ) override {
            last_fill = rect;
            ++rounded_rects;
        }
        void draw_line(
            const foundation::NanPoint&,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}
        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
        }
        void draw_text(
            std::string_view text,
            const foundation::NanPoint& position,
            float size,
            const foundation::NanColor&
        ) override {
            ++text_calls;
            texts.push_back(
                {.text = std::string(text),
                 .size = size,
                 .position = position,
                 .clip = current_clip}
            );
        }
    };
} // namespace

TEST_CASE("tooltip resolves bubble tokens from the recipe", "[tooltip][theme]") {
    auto design = theme::default_design_system();
    design.tokens.spacing.sm = 9.0F;

    const auto style = theme::resolve_tooltip(design, theme::ColorAppearance::light);

    REQUIRE(
        style.container.fill.oklch().light == Catch::Approx(design.light.popover.oklch().light)
    );
    REQUIRE(
        style.label.color.oklch().light
        == Catch::Approx(design.light.popover_foreground.oklch().light)
    );
    REQUIRE(style.metrics.padding_x == Catch::Approx(9.0F));
    REQUIRE(style.metrics.min_height == Catch::Approx(24.0F));
}

TEST_CASE("tooltip override survives a system apply", "[tooltip][override]") {
    reactive::Graph graph;
    theme_test::Manager themes;
    auto tooltip = widget::Tooltip::create("Hint");
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(tooltip);
    REQUIRE(tree.layout_root(foundation::NanSize(120.0F, 40.0F)) >= 1);

    tooltip->set_override(
        theme::TooltipRecipeRule {
            .container_fill = theme::ThemeColor::token(theme::ColorToken::error),
        }
    );
    REQUIRE(
        tooltip->resolved_style().container.fill.oklch().light
        == Catch::Approx(themes.design_system().light.error.oklch().light)
    );

    auto design = theme::default_design_system();
    design.light.error = theme::nan_color(0.60F, 0.20F, 20.0F);
    themes.apply(std::make_shared<const theme::DesignSystem>(std::move(design)));
    REQUIRE(tooltip->resolved_style().container.fill.oklch().light == Catch::Approx(0.60F));
}

TEST_CASE("tooltip shows after hover delay and hides on leave", "[tooltip][interaction]") {
    auto tooltip = widget::Tooltip::create("Hint");
    tooltip->set_delay(0.3F);

    scene::MouseEnterEvent enter(foundation::NanPoint {});
    tooltip->on_input(enter);
    REQUIRE_FALSE(tooltip->visible());

    tooltip->on_process(0.2F);
    REQUIRE_FALSE(tooltip->visible());

    tooltip->on_process(0.2F);
    REQUIRE(tooltip->visible());

    scene::MouseLeaveEvent leave(foundation::NanPoint {});
    tooltip->on_input(leave);
    REQUIRE_FALSE(tooltip->visible());
}

TEST_CASE("tooltip exposes tooltip semantics", "[tooltip][semantics]") {
    auto tooltip = widget::Tooltip::create("Saves your preferences");
    scene::NanSceneTree tree;
    tree.set_root(tooltip);
    REQUIRE(tree.layout_root(foundation::NanSize(120.0F, 40.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* node = tree.semantics_tree().find(tooltip->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.role == semantics::Role::tooltip);
    REQUIRE(node->properties.label == "Saves your preferences");
}

TEST_CASE("tooltip paints bubble only when visible", "[tooltip][paint]") {
    auto trigger = widget::Button::create("Save");
    auto tooltip = widget::Tooltip::create("Saves preferences", trigger);
    scene::NanSceneTree tree;
    tree.set_root(tooltip);
    REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);

    RecordingDevice hidden_dev;
    tree.draw(hidden_dev);
    // 未悬停：仅按钮自身（1 填充 + 1 文本）。
    REQUIRE(hidden_dev.rounded_rects == 1);
    REQUIRE(hidden_dev.text_calls == 1);

    tooltip->show();
    RecordingDevice visible_dev;
    tree.draw(visible_dev);
    // 悬停：按钮 + 气泡（各 +1）。
    REQUIRE(visible_dev.rounded_rects == 2);
    REQUIRE(visible_dev.text_calls == 2);
}

TEST_CASE("BuildContext tooltip wraps a trigger control", "[tooltip][authoring]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto trigger = ui.make<widget::Button>("Save").build();
    auto tooltip = ui.make<widget::Tooltip>("Saves preferences", trigger).build();

    REQUIRE(tooltip->text() == "Saves preferences");
    REQUIRE_FALSE(tooltip->visible());
}

TEST_CASE("mounted tooltip presents its bubble through the overlay host", "[tooltip][overlay]") {
    auto host = scene::OverlayHost::create();
    auto trigger = widget::Button::create("Save");
    auto tooltip = widget::Tooltip::create("Saves preferences", trigger);
    host->set_content(tooltip);
    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 120.0F)) >= 1);

    tooltip->show();
    REQUIRE(host->overlay_count() == 1);
    tooltip->hide();
    REQUIRE(host->overlay_count() == 0);
}

namespace
{
    /// The single presented portal bubble, or null when none is mounted.
    auto overlay_bubble(scene::OverlayHost& host) -> scene::NanControl* {
        auto* layer = host.layer_at(1);
        auto* surface = layer != nullptr ? layer->layout_root() : nullptr;
        if (surface == nullptr || surface->child_count() == 0) {
            return nullptr;
        }
        auto* child = surface->get_child(0);
        return child != nullptr ? child->as_control() : nullptr;
    }
} // namespace

TEST_CASE("tooltip bubble escapes a clipping container", "[tooltip][overlay][clip]") {
    auto host = scene::OverlayHost::create();
    auto trigger = widget::Button::create("Save");
    auto tooltip = widget::Tooltip::create("Saves preferences", trigger);
    auto clip = std::make_shared<scene::NanControl>(foundation::NanSize(48.0F, 24.0F));
    clip->set_overflow(scene::ControlOverflow::clip);
    clip->add_child(tooltip);
    host->set_content(clip);

    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 120.0F)) >= 1);

    tooltip->show();
    auto* bubble = overlay_bubble(*host);
    REQUIRE(bubble != nullptr);
    // Hosting above the content layer means no content clip can reach the bubble.
    REQUIRE_FALSE(clip->is_ancestor_of(*bubble));
    REQUIRE(host->layer_at(1)->is_ancestor_of(*bubble));
}

TEST_CASE(
    "tooltip bubble stays inside the viewport near an edge",
    "[tooltip][overlay][placement]"
) {
    auto host = scene::OverlayHost::create();
    auto trigger = widget::Button::create("Save");
    auto tooltip = widget::Tooltip::create("Saves preferences", trigger);
    tooltip->set_placement(widget::Tooltip::Placement::top);
    host->set_content(tooltip);

    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 120.0F)) >= 1);

    // The trigger fills the viewport, so a `top` bubble must flip and shift back in.
    tooltip->show();
    auto* bubble = overlay_bubble(*host);
    REQUIRE(bubble != nullptr);
    const auto bounds = bubble->global_bounds();
    REQUIRE(bounds.get_left() >= 0.0F);
    REQUIRE(bounds.get_top() >= 0.0F);
    REQUIRE(bounds.get_right() <= 240.0F);
    REQUIRE(bounds.get_bottom() <= 120.0F);
}

TEST_CASE("tooltip bubble does not take pointer hits", "[tooltip][overlay][input]") {
    auto host = scene::OverlayHost::create();
    auto trigger = widget::Button::create("Save");
    auto tooltip = widget::Tooltip::create("Saves preferences", trigger);
    host->set_content(tooltip);

    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 120.0F)) >= 1);

    tooltip->show();
    auto* bubble = overlay_bubble(*host);
    REQUIRE(bubble != nullptr);
    const auto center = bubble->global_bounds().get_center();
    REQUIRE(bubble->global_bounds().contains_point(center));
    // Presentational only: the point falls through to the trigger underneath.
    auto* hit = tree.hit_test(center);
    REQUIRE(hit != bubble);
    REQUIRE(hit != nullptr);
}

TEST_CASE("replacing the trigger keeps a single portal", "[tooltip][overlay][lifetime]") {
    auto host = scene::OverlayHost::create();
    auto trigger = widget::Button::create("Save");
    auto tooltip = widget::Tooltip::create("Saves preferences", trigger);
    host->set_content(tooltip);

    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 120.0F)) >= 1);

    tooltip->show();
    REQUIRE(host->overlay_count() == 1);

    auto replacement = widget::Button::create("Discard");
    tooltip->set_trigger(replacement);
    REQUIRE(host->overlay_count() == 1);

    tooltip->set_text("Discards changes");
    REQUIRE(host->overlay_count() == 1);
}

TEST_CASE("unmounting the tooltip releases its portal", "[tooltip][overlay][lifetime]") {
    auto host = scene::OverlayHost::create();
    auto trigger = widget::Button::create("Save");
    auto tooltip = widget::Tooltip::create("Saves preferences", trigger);
    auto holder = std::make_shared<scene::NanControl>(foundation::NanSize(80.0F, 32.0F));
    holder->add_child(tooltip);
    host->set_content(holder);

    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 120.0F)) >= 1);

    tooltip->show();
    REQUIRE(host->overlay_count() == 1);

    // The bubble lives in the overlay layer, so unmounting must close it explicitly.
    (void)holder->remove_child(*tooltip);
    REQUIRE(host->overlay_count() == 0);
}

TEST_CASE(
    "BuildContext tooltip portals through the window overlay service",
    "[tooltip][overlay][authoring]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    auto host = scene::OverlayHost::create();
    host->set_content(std::make_shared<scene::NanControl>(foundation::NanSize(120.0F, 40.0F)));
    // Lay the portal out in its own tree so the injected service, not the ancestor
    // lookup, is what makes this tooltip present a bubble.
    scene::NanSceneTree host_tree;
    host_tree.set_root(host);
    REQUIRE(host_tree.layout_root(foundation::NanSize(120.0F, 40.0F)) >= 1);

    widget::BuildContext ui {graph, scope, themes, nullptr, host.get()};

    auto trigger = ui.make<widget::Button>("Save").build();
    auto tooltip = ui.make<widget::Tooltip>("Saves preferences", trigger).build();

    // A plain control root: the ancestor fallback finds no OverlayHost, so only the
    // injected BuildContext service can present the bubble.
    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(120.0F, 40.0F));
    root->add_child(tooltip);
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(root);
    REQUIRE(tree.layout_root(foundation::NanSize(120.0F, 40.0F)) >= 1);

    tooltip->show();
    REQUIRE(host->overlay_count() == 1);
    tooltip->hide();
    REQUIRE(host->overlay_count() == 0);
}

TEST_CASE("tooltip tolerates an expired injected overlay service", "[tooltip][overlay][lifetime]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    auto host = scene::OverlayHost::create();
    widget::BuildContext ui {graph, scope, themes, nullptr, host.get()};
    auto trigger = ui.make<widget::Button>("Save").build();
    auto tooltip = ui.make<widget::Tooltip>("Saves preferences", trigger).build();
    host.reset();

    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(120.0F, 40.0F));
    root->add_child(tooltip);
    scene::NanSceneTree tree;
    tree.set_root(root);
    REQUIRE(tree.layout_root(foundation::NanSize(120.0F, 40.0F)) >= 1);

    tooltip->show();
    REQUIRE(tooltip->visible());
}

TEST_CASE("tooltip bubble follows a moving trigger", "[tooltip][overlay][placement]") {
    auto host = scene::OverlayHost::create();
    auto trigger = widget::Button::create("Save");
    auto tooltip = widget::Tooltip::create("Saves preferences", trigger);
    host->set_content(tooltip);

    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 120.0F)) >= 1);

    tooltip->show();
    auto* bubble = overlay_bubble(*host);
    REQUIRE(bubble != nullptr);
    const auto before = bubble->global_bounds();

    // A trigger that moves (scroll / re-layout) must drag the bubble with it even
    // though the bubble is not re-shaped every frame.
    trigger->set_position(foundation::NanPoint(0.0F, 48.0F));
    tooltip->on_process(0.016F);

    const auto after = bubble->global_bounds();
    REQUIRE_FALSE(before == after);
    REQUIRE(after.get_top() > before.get_top());
}

TEST_CASE("portal tooltip bubble renders the resolved label style", "[tooltip][overlay][paint]") {
    auto host = scene::OverlayHost::create();
    auto trigger = widget::Button::create("Save");
    auto tooltip = widget::Tooltip::create("Saves preferences", trigger);
    // A distinctive size so a bubble that forgot the resolved TextStyle is caught.
    tooltip->set_override(
        theme::TooltipRecipeRule {
            .label_font_size = theme::ThemeScalar::literal(13.0F),
        }
    );
    host->set_content(tooltip);

    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 120.0F)) >= 1);

    tooltip->show();
    RecordingDevice device;
    tree.draw(device);

    // Content paints first; the portal bubble is the last text draw.
    REQUIRE(device.text_calls == 2);
    REQUIRE(device.texts.back().text == "Saves preferences");
    REQUIRE(device.texts.back().size == Catch::Approx(13.0F));
}

namespace
{
    /// Mounts a tooltip so it keeps the trigger's natural size at `position`,
    /// instead of stretching to the whole content layer.
    struct PositionedTooltipHarness {
        std::shared_ptr<scene::OverlayHost> host = scene::OverlayHost::create();
        std::shared_ptr<widget::Button> trigger = widget::Button::create("Save");
        std::shared_ptr<widget::Tooltip> tooltip =
            widget::Tooltip::create("Saves preferences", trigger);
        std::shared_ptr<scene::NanControl> content;
        scene::NanSceneTree tree;
        foundation::NanSize viewport;

        explicit PositionedTooltipHarness(
            foundation::NanPoint position,
            foundation::NanSize viewport_size = foundation::NanSize(240.0F, 240.0F)
        ):
            content(std::make_shared<scene::NanControl>(viewport_size)),
            viewport(viewport_size) {
            tooltip->set_position(position);
            content->add_child(tooltip);
            // A second child stops NanControl::on_layout from stretching the only
            // child to the whole container, which would hide placement behaviour.
            content->add_child(
                std::make_shared<scene::NanControl>(foundation::NanSize(1.0F, 1.0F))
            );
            host->set_content(content);
            tree.set_root(host);
            (void)tree.layout_root(viewport);
        }
    };
} // namespace

TEST_CASE("tooltip inside a clipped scrolling viewport still portals", "[tooltip][overlay][clip]") {
    auto host = scene::OverlayHost::create();
    auto trigger = widget::Button::create("Save");
    auto tooltip = widget::Tooltip::create("Saves preferences", trigger);
    auto scroll = widget::ScrollView::create(widget::ScrollAxis::vertical);
    scroll->set_child(tooltip);
    host->set_content(scroll);

    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 120.0F)) >= 1);

    tooltip->show();
    auto* bubble = overlay_bubble(*host);
    REQUIRE(bubble != nullptr);
    // ScrollView clips its own child, but the bubble is hosted above the content.
    REQUIRE_FALSE(scroll->is_ancestor_of(*bubble));
    REQUIRE(host->layer_at(1)->is_ancestor_of(*bubble));
}

TEST_CASE("tooltip places its bubble above or below the trigger", "[tooltip][overlay][placement]") {
    PositionedTooltipHarness harness {foundation::NanPoint(0.0F, 100.0F)};
    const auto trigger_bounds = harness.trigger->global_bounds();
    REQUIRE(trigger_bounds.is_valid());
    // Room above and below so neither placement has to flip.
    REQUIRE(trigger_bounds.get_top() > 0.0F);
    REQUIRE(trigger_bounds.get_bottom() < harness.viewport.get_height());

    harness.tooltip->set_placement(widget::Tooltip::Placement::bottom);
    harness.tooltip->show();
    auto* bubble = overlay_bubble(*harness.host);
    REQUIRE(bubble != nullptr);
    REQUIRE(bubble->global_bounds().get_top() >= trigger_bounds.get_bottom());

    // Switching placement while visible re-anchors without leaking a portal.
    harness.tooltip->set_placement(widget::Tooltip::Placement::top);
    REQUIRE(harness.host->overlay_count() == 1);
    REQUIRE(bubble->global_bounds().get_bottom() <= trigger_bounds.get_top());
}

TEST_CASE("tooltip leaves the rest of the page interactive", "[tooltip][overlay][input]") {
    auto host = scene::OverlayHost::create();
    auto trigger = widget::Button::create("Save");
    auto tooltip = widget::Tooltip::create("Saves preferences", trigger);
    tooltip->set_position(foundation::NanPoint(0.0F, 0.0F));
    auto other = widget::Button::create("Other");
    other->set_position(foundation::NanPoint(0.0F, 80.0F));
    auto content = std::make_shared<scene::NanControl>(foundation::NanSize(240.0F, 120.0F));
    content->add_child(tooltip);
    content->add_child(other);
    host->set_content(content);

    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 120.0F)) >= 1);

    tooltip->show();
    REQUIRE(host->overlay_count() == 1);
    // Only a tooltip is presented: the overlay layer stays pass-through and the
    // control below still receives the hit.
    REQUIRE(host->layer_at(1)->input_mode() == scene::LayerInputMode::pass);
    auto* hit = tree.hit_test(other->global_bounds().get_center());
    REQUIRE(hit != nullptr);
    REQUIRE_FALSE(host->layer_at(1)->is_ancestor_of(*hit));
}

TEST_CASE("tooltip shows on keyboard focus and Escape dismisses it", "[tooltip][keyboard]") {
    auto trigger = widget::Button::create("Save");
    auto tooltip = widget::Tooltip::create("Saves preferences", trigger);
    // Hover delay must not gate the keyboard path: focus shows immediately.
    tooltip->set_delay(10.0F);

    scene::NanSceneTree tree;
    tree.set_root(tooltip);
    REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);

    tree.set_focus(trigger.get());
    REQUIRE(tree.focused_node() == trigger.get());
    REQUIRE(tooltip->visible());

    // Escape dismisses the tooltip without moving focus.
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::escape, scene::KeyEvent::Action::press)
    );
    REQUIRE_FALSE(tooltip->visible());
    REQUIRE(tree.focused_node() == trigger.get());

    // While focus stays on the trigger, the dismissed tooltip must not pop back up.
    tooltip->on_process(1.0F);
    REQUIRE_FALSE(tooltip->visible());

    // Leaving and re-entering focus re-arms the tooltip.
    tree.set_focus(nullptr);
    tree.set_focus(trigger.get());
    REQUIRE(tooltip->visible());

    // Hover and keyboard focus combine: dropping hover keeps the focused tooltip visible.
    scene::MouseEnterEvent enter {foundation::NanPoint(1.0F, 1.0F)};
    (void)tooltip->on_input(enter);
    scene::MouseLeaveEvent leave {foundation::NanPoint(1.0F, 1.0F)};
    (void)tooltip->on_input(leave);
    REQUIRE(tooltip->visible());

    tree.set_focus(nullptr);
    REQUIRE_FALSE(tooltip->visible());
}

TEST_CASE(
    "tooltip works with TextField triggers, ignores pointer-click focus, and preserves hover delay",
    "[tooltip][keyboard][pointer]"
) {
    // 1. TextField trigger: EditableText must not swallow focus_enter/focus_leave from Tooltip.
    auto field = widget::TextField::create("", "Search");
    auto field_tip = widget::Tooltip::create("Type to filter", field);
    field_tip->set_delay(5.0F);
    scene::NanSceneTree field_tree;
    field_tree.set_root(field_tip);
    REQUIRE(field_tree.layout_root(foundation::NanSize(200.0F, 48.0F)) >= 1);

    field_tree.set_focus(field.get());
    CHECK(field_tip->visible());
    field_tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::escape, scene::KeyEvent::Action::press)
    );
    CHECK_FALSE(field_tip->visible());
    CHECK(field_tree.focused_node() == field.get());

    // After Escape dismissal, hovering the focused trigger must still respect delay().
    scene::MouseEnterEvent enter {foundation::NanPoint(10.0F, 10.0F)};
    (void)field_tip->on_input(enter);
    field_tip->on_process(0.1F);
    CHECK_FALSE(field_tip->visible());

    // Replacing an active trigger clears stale focus/visibility state.
    field_tree.set_focus(nullptr);
    field_tree.set_focus(field.get());
    REQUIRE(field_tip->visible());
    auto replacement = widget::Button::create("Next");
    field_tip->set_trigger(replacement);
    CHECK_FALSE(field_tip->visible());

    // 2. Clicking a Button trigger uses pointer modality: must not flash tooltip open on click,
    //    and once shown via hover, mouse_leave must still hide it even though the button stays
    //    focused.
    auto button = widget::Button::create("Save");
    auto btn_tip = widget::Tooltip::create("Saves preferences", button);
    btn_tip->set_delay(0.5F);
    scene::NanSceneTree btn_tree;
    btn_tree.set_root(btn_tip);
    REQUIRE(btn_tree.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);

    const auto center = button->global_bounds().get_center();
    btn_tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            center,
        }
    );
    REQUIRE(btn_tree.focused_node() == button.get());
    CHECK_FALSE(btn_tip->visible());

    btn_tree.dispatch_mouse_move(scene::MouseMoveEvent {center, foundation::NanPoint::zero()});
    btn_tip->on_process(0.6F);
    CHECK(btn_tip->visible());

    // Moving the pointer outside the trigger must hide the pointer-hovered tooltip.
    btn_tree.dispatch_mouse_move(
        scene::MouseMoveEvent {foundation::NanPoint(300.0F, 300.0F), foundation::NanPoint::zero()}
    );
    CHECK_FALSE(btn_tip->visible());
}

TEST_CASE(
    "tooltip centers left and right bubbles at the recipe gap",
    "[tooltip][overlay][placement]"
) {
    PositionedTooltipHarness h {
        foundation::NanPoint(200.0F, 90.0F),
        foundation::NanSize(520.0F, 240.0F)
    };
    const auto anchor = h.trigger->global_bounds();
    const float gap = h.tooltip->resolved_style().metrics.gap;
    h.tooltip->set_placement(widget::Tooltip::Placement::left);
    h.tooltip->show();
    (void)h.tree.layout_root(h.viewport);
    auto* bubble = overlay_bubble(*h.host);
    REQUIRE(bubble != nullptr);
    const auto left = bubble->global_bounds();
    CHECK(left.get_right() == Catch::Approx(anchor.get_left() - gap));
    CHECK(left.get_center().get_y() == Catch::Approx(anchor.get_center().get_y()));

    h.tooltip->set_placement(widget::Tooltip::Placement::right);
    const auto right = bubble->global_bounds();
    CHECK(right.get_left() == Catch::Approx(anchor.get_right() + gap));
    CHECK(right.get_center().get_y() == Catch::Approx(anchor.get_center().get_y()));
}

TEST_CASE(
    "tooltip flips horizontal bubbles and shifts the wrapped height",
    "[tooltip][overlay][placement][wrap]"
) {
    PositionedTooltipHarness h {
        foundation::NanPoint(0.0F, 0.0F),
        foundation::NanSize(320.0F, 160.0F)
    };
    h.tooltip->set_text("abcdefghijklmnop");
    h.tooltip->set_bubble_max_width(50.0F);
    h.tooltip->set_max_lines(0);
    h.tooltip->set_placement(widget::Tooltip::Placement::left);
    h.tooltip->show();
    (void)h.tree.layout_root(h.viewport);
    auto* bubble = overlay_bubble(*h.host);
    REQUIRE(bubble != nullptr);
    const auto gap = h.tooltip->resolved_style().metrics.gap;
    CHECK(
        bubble->global_bounds().get_left()
        == Catch::Approx(h.trigger->global_bounds().get_right() + gap)
    );
    CHECK(bubble->global_bounds().get_top() == Catch::Approx(0.0F));

    h.tooltip->set_position(
        foundation::NanPoint {
            h.viewport.get_width() - h.trigger->width(),
            h.viewport.get_height() - h.trigger->height()
        }
    );
    h.tooltip->set_placement(widget::Tooltip::Placement::right);
    CHECK(
        bubble->global_bounds().get_right()
        == Catch::Approx(h.trigger->global_bounds().get_left() - gap)
    );
    CHECK(bubble->global_bounds().get_bottom() == Catch::Approx(h.viewport.get_height()));
}

TEST_CASE(
    "tooltip remeasures visible text and ellipsizes the final line",
    "[tooltip][overlay][wrap][paint]"
) {
    PositionedTooltipHarness h {
        foundation::NanPoint(100.0F, 128.0F),
        foundation::NanSize(320.0F, 240.0F)
    };
    h.tooltip->set_text_pipeline(text::TextPipeline {});
    h.tooltip->set_text("abcdefghijkl");
    const auto style = h.tooltip->resolved_style();
    // The deterministic backend advances 0.56 em per grapheme. Leave room for four.
    const float advance = style.label.font_size * 0.56F;
    const float line_height = style.label.font_size * style.label.line_height;
    const float padding = 2 * style.metrics.padding_x;
    const auto check_bubble = [&](int lines, int columns, float height, std::string_view last) {
        (void)h.tree.layout_root(h.viewport);
        auto* bubble = overlay_bubble(*h.host);
        REQUIRE(bubble != nullptr);
        const auto bounds = bubble->global_bounds();
        CHECK(bounds.get_width() == Catch::Approx(columns * advance + padding));
        CHECK(bounds.get_height() == Catch::Approx(height));
        CHECK(
            bounds.get_bottom()
            == Catch::Approx(h.trigger->global_bounds().get_top() - style.metrics.gap)
        );
        RecordingDevice device;
        h.tree.draw(device);
        CHECK(device.text_calls == lines + 1); // trigger + bubble
        REQUIRE_FALSE(device.texts.empty());
        CHECK(device.texts.back().text == last);
    };
    CHECK(h.tooltip->bubble_max_width() == 0.0F);
    CHECK(h.tooltip->max_lines() == 1);
    h.tooltip->show();
    check_bubble(1, 12, style.metrics.min_height, "abcdefghijkl");
    h.tooltip->set_bubble_max_width(padding + 4.5F * advance);
    check_bubble(1, 4, style.metrics.min_height, "a...");
    h.tooltip->set_max_lines(0);
    check_bubble(3, 4, 3 * line_height, "ijkl");
    h.tooltip->set_max_lines(2);
    check_bubble(2, 4, 2 * line_height, "e...");
    h.tooltip->set_bubble_max_width(0);
    check_bubble(1, 12, style.metrics.min_height, "abcdefghijkl");
}

TEST_CASE(
    "tooltip paints wrapped local bubbles without flipping",
    "[tooltip][wrap][paint][placement]"
) {
    auto trigger = std::make_shared<scene::NanControl>(foundation::NanSize(80.0F, 36.0F));
    auto tip = widget::Tooltip::create("abcdefghijkl", trigger);
    tip->set_text_pipeline(text::TextPipeline {});
    tip->set_bubble_max_width(50.0F);
    tip->set_max_lines(2);
    const auto style = tip->resolved_style();
    scene::NanSceneTree tree;
    tree.set_root(tip);
    (void)tree.layout_root(foundation::NanSize(80.0F, 36.0F));
    tip->set_placement(widget::Tooltip::Placement::left);
    tip->show();
    RecordingDevice left;
    tree.draw(left);
    REQUIRE(left.text_calls == 2);
    CHECK(left.texts.back().text == "e...");
    CHECK(
        left.last_fill.get_height()
        == Catch::Approx(2 * style.label.font_size * style.label.line_height)
    );
    CHECK(left.last_fill.get_right() == Catch::Approx(-style.metrics.gap));
    CHECK(left.last_fill.get_center().get_y() == Catch::Approx(18.0F));
    tip->set_placement(widget::Tooltip::Placement::right);
    RecordingDevice right;
    tree.draw(right);
    CHECK(right.last_fill.get_left() == Catch::Approx(80.0F + style.metrics.gap));
}

TEST_CASE(
    "tooltip builder forwards bubble limits independently of the trigger",
    "[tooltip][authoring][wrap]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto trigger = std::make_shared<scene::NanControl>(foundation::NanSize(120.0F, 40.0F));
    auto tip = ui.make<widget::Tooltip>("Hint", trigger)
                   .placement(widget::Tooltip::Placement::right)
                   .bubble_max_width(60.0F)
                   .max_lines(3)
                   .build();
    CHECK(tip->placement() == widget::Tooltip::Placement::right);
    CHECK(tip->bubble_max_width() == 60.0F);
    CHECK(tip->max_lines() == 3);
    CHECK(tip->measure_layout({}).get_width() == Catch::Approx(120.0F));
    tip->set_max_width(scene::percent(50.0F));
    CHECK(tip->bubble_max_width() == 60.0F);
    CHECK(tip->measure_layout({.max_width = 180.0F}).get_width() == Catch::Approx(90.0F));
}

TEST_CASE("tooltip keeps trigger and bubble width limits independent", "[tooltip][layout]") {
    auto trigger = std::make_shared<scene::NanControl>(foundation::NanSize(120.0F, 40.0F));
    auto tip = widget::Tooltip::create("Hint", trigger);
    tip->set_max_width(80.0F);
    CHECK(tip->bubble_max_width() == 0.0F);
    CHECK(tip->measure_layout({}).get_width() == Catch::Approx(80.0F));

    tip->set_bubble_max_width(60.0F);
    CHECK(tip->bubble_max_width() == 60.0F);
    CHECK(tip->measure_layout({}).get_width() == Catch::Approx(80.0F));

    scene::NanControl& control = *tip;
    control.set_max_width(90.0F);
    CHECK(tip->bubble_max_width() == 60.0F);
    CHECK(tip->measure_layout({}).get_width() == Catch::Approx(90.0F));
}

TEST_CASE(
    "tooltip builder limits trigger layout independently of the bubble",
    "[tooltip][authoring][layout]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto trigger = std::make_shared<scene::NanControl>(foundation::NanSize(120.0F, 40.0F));
    auto tip =
        ui.make<widget::Tooltip>("Hint", trigger).bubble_max_width(60.0F).max_width(80.0F).build();

    scene::NanSceneTree tree;
    tree.set_root(tip);
    (void)tree.layout_root(foundation::NanSize(200.0F, 40.0F));
    CHECK(trigger->width() == Catch::Approx(80.0F));
    CHECK(tip->bubble_max_width() == 60.0F);
}

TEST_CASE("tooltip rejects invalid bubble limits", "[tooltip][boundary]") {
    auto tip = widget::Tooltip::create("Hint");
    CHECK_THROWS_AS(tip->set_bubble_max_width(-1.0F), std::invalid_argument);
    CHECK_THROWS_AS(
        tip->set_bubble_max_width(std::numeric_limits<float>::infinity()),
        std::invalid_argument
    );
    CHECK_THROWS_AS(
        tip->set_bubble_max_width(std::numeric_limits<float>::quiet_NaN()),
        std::invalid_argument
    );
    CHECK_THROWS_AS(tip->set_max_lines(-1), std::invalid_argument);
}

TEST_CASE(
    "tooltip reflows against a narrower viewport before positioning",
    "[tooltip][overlay][wrap][resize]"
) {
    PositionedTooltipHarness h {foundation::NanPoint(0.0F, 120.0F)};
    h.tooltip->set_text_pipeline(text::TextPipeline {});
    h.tooltip->set_text("abcdefghijklmnopqrst");
    h.tooltip->set_bubble_max_width(200.0F);
    h.tooltip->set_max_lines(0);
    h.tooltip->show();
    const auto style = h.tooltip->resolved_style();
    auto* bubble = overlay_bubble(*h.host);
    REQUIRE(bubble != nullptr);
    CHECK(bubble->height() == Catch::Approx(style.metrics.min_height));
    // 112 px including padding fits 12 of the 20 graphemes.
    h.tree.process(0.016F);
    (void)h.tree.layout_root(foundation::NanSize(112.0F, 240.0F));
    const auto bounds = bubble->global_bounds();
    CHECK(
        bounds.get_height() == Catch::Approx(2 * style.label.font_size * style.label.line_height)
    );
    CHECK(bounds.get_left() == Catch::Approx(0.0F));
    CHECK(bounds.get_right() <= 112.0F);
    CHECK(
        bounds.get_bottom()
        == Catch::Approx(h.trigger->global_bounds().get_top() - style.metrics.gap)
    );
    RecordingDevice device;
    h.tree.draw(device);
    REQUIRE(device.text_calls == 3);
    CHECK(device.texts.back().text == "mnopqrst");

    h.tree.process(0.016F);
    (void)h.tree.layout_root(h.viewport);
    CHECK(bubble->height() == Catch::Approx(style.metrics.min_height));
    CHECK(
        bubble->global_bounds().get_bottom()
        == Catch::Approx(h.trigger->global_bounds().get_top() - style.metrics.gap)
    );
}

TEST_CASE("tooltip clips narrow text to the padded bubble", "[tooltip][wrap][clip]") {
    PositionedTooltipHarness h {foundation::NanPoint(0.0F, 120.0F)};
    h.tooltip->set_text_pipeline(text::TextPipeline {});
    h.tooltip->set_text("abcd");
    h.tooltip->set_max_lines(0);
    h.tooltip->set_bubble_max_width(4.0F);
    h.tooltip->show();
    (void)h.tree.layout_root(h.viewport);
    RecordingDevice empty;
    h.tree.draw(empty);
    CHECK(empty.last_fill.get_width() == Catch::Approx(4.0F));
    CHECK(
        empty.last_fill.get_height()
        == Catch::Approx(h.tooltip->resolved_style().metrics.min_height)
    );
    CHECK(empty.text_calls == 1); // Only the trigger.

    const float padding = h.tooltip->resolved_style().metrics.padding_x;
    h.tooltip->set_bubble_max_width(2 * padding + 2.0F); // Less than one glyph.
    (void)h.tree.layout_root(h.viewport);
    RecordingDevice narrow;
    h.tree.draw(narrow);
    REQUIRE(narrow.texts.size() > 1);
    for (std::size_t i = 1; i < narrow.texts.size(); ++i) {
        const auto& clip = narrow.texts[i].clip;
        CHECK(clip.get_left() == Catch::Approx(narrow.last_fill.get_left() + padding));
        CHECK(clip.get_right() == Catch::Approx(narrow.last_fill.get_right() - padding));
    }
}

TEST_CASE("limited single-line tooltip follows theme font height", "[tooltip][theme][paint]") {
    theme_test::Manager themes;
    PositionedTooltipHarness h {foundation::NanPoint(0.0F, 120.0F)};
    h.tree.set_theme_manager(themes);
    h.tooltip->set_text_pipeline(text::TextPipeline {});
    h.tooltip->set_text("abcd");
    h.tooltip->set_bubble_max_width(120.0F);
    h.tooltip->show();
    const auto check = [&](float expected_height) {
        (void)h.tree.layout_root(h.viewport);
        RecordingDevice device;
        h.tree.draw(device);
        REQUIRE(device.text_calls == 2);
        const auto& text = device.texts.back();
        CHECK(device.last_fill.get_height() == Catch::Approx(expected_height));
        CHECK(text.position.get_y() >= device.last_fill.get_top());
        CHECK(
            text.position.get_y() + text.size * h.tooltip->resolved_style().label.line_height
            <= device.last_fill.get_bottom()
        );
    };
    const auto style = h.tooltip->resolved_style();
    check(style.metrics.min_height);
    auto design = theme::default_design_system();
    design.components.tooltip.base.label.font_size = theme::ThemeScalar::literal(32.0F);
    themes.apply(std::make_shared<const theme::DesignSystem>(design));
    check(32.0F * style.label.line_height);
    h.tooltip->set_override({.label_font_size = theme::ThemeScalar::literal(24.0F)});
    check(24.0F * style.label.line_height);
}
