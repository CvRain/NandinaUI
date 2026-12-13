#include "theme_test_support.hpp"
//
// Theme / Switch tests.
//

#include <nandina/render/render_device.hpp>
#include <nandina/scene/animation_host.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/build_context.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/switch.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace nandina;

namespace
{
    class RecordingDevice final: public render::IRenderDevice {
    public:
        struct RectCall {
            foundation::NanRect rect;
            bool outline = false;
        };

        std::vector<RectCall> rects;
        foundation::NanColor track_fill;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect& r, const foundation::NanColor&) override {
            rects.push_back({.rect = r, .outline = false});
        }
        void draw_rect_outline(
            const foundation::NanRect& r,
            float,
            const foundation::NanColor&
        ) override {
            rects.push_back({.rect = r, .outline = true});
        }
        void draw_rounded_rect(
            const foundation::NanRect& r,
            float,
            const foundation::NanColor& color
        ) override {
            if (rects.empty()) {
                track_fill = color;
            }
            rects.push_back({.rect = r, .outline = false});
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
            std::string_view,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}
    };

    struct SwitchFrame {
        float thumb_left;
        foundation::NanRect track;
        float thumb_size;
        foundation::NanColor track_fill;
    };

    auto draw_switch(scene::NanSceneTree& tree) -> SwitchFrame {
        RecordingDevice device;
        tree.draw(device);
        REQUIRE(device.rects.size() >= 2);
        return {
            device.rects[1].rect.get_left(),
            device.rects[0].rect,
            device.rects[1].rect.get_width(),
            device.track_fill
        };
    }
} // namespace

TEST_CASE("switch style resolves semantic theme tokens", "[switch][theme]") {
    auto design = theme::default_design_system();
    design.light.primary = theme::nan_color(0.62F, 0.16F, 250.0F);
    design.tokens.spacing.sm = 11.0F;

    const auto checked = theme::resolve_switch(
        design,
        theme::ColorAppearance::light,
        /*checked=*/true,
        theme::SwitchVisualState::normal
    );
    const auto unchecked = theme::resolve_switch(
        design,
        theme::ColorAppearance::light,
        /*checked=*/false,
        theme::SwitchVisualState::normal
    );

    // 勾选：primary 轨道 + background 拇指（亮色下近白）。
    REQUIRE(checked.track.fill.oklch().light == Catch::Approx(0.62F));
    REQUIRE(
        checked.thumb.fill.oklch().light == Catch::Approx(design.light.background.oklch().light)
    );
    // 未勾选：input 轨道 + background 拇指。
    REQUIRE(unchecked.track.fill.oklch().light == Catch::Approx(design.light.input.oklch().light));
    REQUIRE(
        unchecked.thumb.fill.oklch().light == Catch::Approx(design.light.background.oklch().light)
    );
    REQUIRE(unchecked.metrics.gap == Catch::Approx(11.0F));
    // pill 全圆角轨道。
    REQUIRE(checked.track.radius == Catch::Approx(design.tokens.radius.full));
}

TEST_CASE("switch activation toggles value and semantic state", "[switch][semantics]") {
    auto switch_control = std::make_shared<widget::Switch>("Enable sync");
    bool observed = false;
    auto subscription =
        switch_control->checked_changed().subscribe([&](const bool value) { observed = value; });
    scene::NanSceneTree tree;
    tree.set_root(switch_control);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* before = tree.semantics_tree().find(switch_control->semantics_id());
    REQUIRE(before != nullptr);
    REQUIRE(before->properties.role == semantics::Role::switch_control);
    REQUIRE(before->properties.state.checked == false);
    REQUIRE(tree.perform_semantics_action(
        switch_control->semantics_id(),
        {.action = semantics::Action::activate}
    ));

    REQUIRE(switch_control->checked());
    REQUIRE(observed);
    REQUIRE(tree.update_semantics());
    const auto* after = tree.semantics_tree().find(switch_control->semantics_id());
    REQUIRE(after != nullptr);
    REQUIRE(after->properties.state.checked == true);
}

TEST_CASE("switch supports keyboard activation and disabled state", "[switch][input]") {
    auto switch_control = std::make_shared<widget::Switch>("Keyboard option");
    scene::NanSceneTree tree;
    tree.set_root(switch_control);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 48.0F)) >= 1);
    tree.set_focus(switch_control.get());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    );
    REQUIRE(switch_control->checked());

    switch_control->set_disabled(true);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    );
    REQUIRE(switch_control->checked());
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(switch_control->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.state.disabled);
    REQUIRE(node->properties.actions == semantics::Action::none);
}

TEST_CASE("BuildContext switch synchronizes a boolean signal", "[switch][authoring]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto& enabled = ui.signal<bool>(false);
    auto switch_control = ui.make<widget::Switch>(enabled, "Enable sync").build();
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(switch_control);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    REQUIRE(tree.perform_semantics_action(
        switch_control->semantics_id(),
        {.action = semantics::Action::activate}
    ));
    REQUIRE(enabled.peek());

    enabled.set(false);
    REQUIRE_FALSE(switch_control->checked());
}

TEST_CASE("switch builder forwards checked and change modifiers", "[switch][authoring]") {
    int changes = 0;
    bool observed = true;
    auto switch_control = widget::authoring::make<widget::Switch>("Builder option")
                              .checked(true)
                              .on_change([&](const bool value) {
                                  ++changes;
                                  observed = value;
                              })
                              .build();

    REQUIRE(switch_control->checked());
    switch_control->toggle();
    REQUIRE_FALSE(switch_control->checked());
    REQUIRE(changes == 1);
    REQUIRE_FALSE(observed);
}

TEST_CASE("switch draws track and thumb with checked-dependent position", "[switch][painter]") {
    const float track_height = 20.0F;
    const float track_width = 36.0F;
    const float thumb_size = 16.0F;
    const float thumb_padding = (track_height - thumb_size) * 0.5F;

    const auto draw = [&](const bool checked) {
        RecordingDevice dev;
        scene::NanSceneTree tree;
        auto switch_control = std::make_shared<widget::Switch>("Toggle", checked);
        tree.set_root(switch_control);
        REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);
        tree.draw(dev);
        return dev;
    };

    // 未勾选：拇指贴轨道左内壁。
    const auto unchecked_dev = draw(false);
    const auto track_top = (48.0F - track_height) * 0.5F;
    const auto track = foundation::NanRect::from_xywh(0.0F, track_top, track_width, track_height);
    const auto thumb_left_unchecked = foundation::NanRect::from_xywh(
        thumb_padding,
        track_top + thumb_padding,
        thumb_size,
        thumb_size
    );
    bool track_found = false;
    bool thumb_left_found = false;
    for (const auto& call: unchecked_dev.rects) {
        if (!call.outline && call.rect == track) {
            track_found = true;
        }
        if (!call.outline && call.rect == thumb_left_unchecked) {
            thumb_left_found = true;
        }
    }
    REQUIRE(track_found);
    REQUIRE(thumb_left_found);

    // 勾选：拇指贴轨道右内壁。
    const auto checked_dev = draw(true);
    const auto thumb_left_checked = foundation::NanRect::from_xywh(
        track_width - thumb_padding - thumb_size,
        track_top + thumb_padding,
        thumb_size,
        thumb_size
    );
    bool thumb_right_found = false;
    for (const auto& call: checked_dev.rects) {
        if (!call.outline && call.rect == thumb_left_checked) {
            thumb_right_found = true;
        }
    }
    REQUIRE(thumb_right_found);
}

TEST_CASE("switch keeps its focus ring while pointer-hovered", "[switch][paint][focus]") {
    auto control = std::make_shared<widget::Switch>("Wi-Fi");
    scene::NanSceneTree tree;
    tree.set_root(control);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 48.0F)) >= 1);
    tree.set_focus_hint_always_visible(true);
    tree.set_focus(control.get());
    REQUIRE(control->focused());

    const auto outline_count = [](const RecordingDevice& device) {
        int count = 0;
        for (const auto& call: device.rects) {
            count += call.outline ? 1 : 0;
        }
        return count;
    };

    RecordingDevice focused_only;
    tree.draw(focused_only);
    REQUIRE(outline_count(focused_only) == 1);

    // Keyboard focus plus pointer hover is one interaction: the ring must not disappear
    // just because `visual_state()` resolves to `hovered`.
    scene::MouseEnterEvent enter {foundation::NanPoint(1.0F, 1.0F)};
    (void)control->on_input(enter);
    REQUIRE(control->hovered());

    RecordingDevice hovered_focused;
    tree.draw(hovered_focused);
    REQUIRE(outline_count(hovered_focused) == 1);
}

TEST_CASE(
    "switch retargets its thumb and track from the current frame",
    "[switch][animation][theme]"
) {
    auto control = widget::Switch::create("Sync");
    CHECK(control->resolved_style().thumb_transition_duration == Catch::Approx(0.12F));
    auto design = theme::default_design_system();
    design.tokens.motion.short_duration = 0.2F;
    theme_test::Manager themes;
    themes.apply(std::make_shared<const theme::DesignSystem>(std::move(design)));
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(control);
    const foundation::NanSize viewport(160.0F, 48.0F);
    REQUIRE(tree.layout_root(viewport) >= 1);
    REQUIRE(control->resolved_style().thumb_transition_duration == Catch::Approx(0.2F));
    const auto off = draw_switch(tree);
    control->set_checked(true);
    const auto on_color = control->resolved_style().track.fill;
    CHECK(control->checked());
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(2.0F));
    control->clear_dirty(scene::DirtyFlags::paint);
    tree.advance_animations(0.05F);
    CHECK(control->is_dirty(scene::DirtyFlags::paint));
    CHECK_FALSE(control->layout_dirty());
    CHECK(tree.layout_root(viewport) == 0);
    // ease_in_out(0.25) = 0.125；滑块左边缘从 2 到 18。
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(4.0F));
    control->set_checked(true);
    tree.advance_animations(0.05F);
    const auto middle = draw_switch(tree);
    CHECK(middle.thumb_left == Catch::Approx(10.0F));
    CHECK(middle.track_fill == off.track_fill.mix(on_color, 0.5F));

    control->set_checked(false);
    const auto reversed = draw_switch(tree);
    CHECK(reversed.thumb_left == Catch::Approx(middle.thumb_left));
    CHECK(reversed.track_fill == middle.track_fill);
    tree.advance_animations(0.1F);
    const auto returning = draw_switch(tree);
    CHECK(returning.thumb_left == Catch::Approx(6.0F));
    CHECK(returning.track_fill == off.track_fill.mix(on_color, 0.25F));
    tree.advance_animations(0.1F);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(2.0F));
    CHECK(tree.animation_host().active_count() == 0);
}

TEST_CASE(
    "switch settles on construction and removal without replay",
    "[switch][animation][lifecycle]"
) {
    auto control = widget::authoring::make<widget::Switch>("Sync").checked(true).build();
    scene::NanSceneTree tree;
    tree.set_root(control);
    const foundation::NanSize viewport(160.0F, 48.0F);
    REQUIRE(tree.layout_root(viewport) >= 1);
    CHECK(tree.animation_host().active_count() == 0);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(18.0F));
    control->set_checked(false);
    tree.advance_animations(0.06F);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(10.0F));
    tree.set_root(nullptr);
    CHECK(tree.animation_host().active_count() == 0);
    tree.set_root(control);
    (void)tree.layout_root(viewport);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(2.0F));
    CHECK(tree.animation_host().active_count() == 0);

    control->set_checked(true);
    control->set_checked(false);
    CHECK(tree.animation_host().active_count() == 0);
    control->set_override({.thumb_transition_duration = theme::ThemeScalar::literal(0.0F)});
    control->set_checked(true);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(18.0F));
    CHECK(tree.animation_host().active_count() == 0);
}

TEST_CASE(
    "switch click notifies immediately while the thumb is moving",
    "[switch][animation][input]"
) {
    auto control = widget::Switch::create("Sync");
    control->set_override({.thumb_transition_duration = theme::ThemeScalar::literal(0.4F)});
    std::vector<bool> changes;
    std::vector<bool> events;
    control->set_on_change([&](bool next) { changes.push_back(next); });
    auto subscription =
        control->checked_changed().subscribe([&](bool next) { events.push_back(next); });
    scene::NanSceneTree tree;
    tree.set_root(control);
    REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);
    const foundation::NanPoint point(12.0F, 24.0F);
    tree.dispatch_mouse_move(scene::MouseMoveEvent {point, foundation::NanPoint::zero()});
    using Mouse = scene::MouseButtonEvent;
    tree.dispatch_mouse_button(Mouse {Mouse::Button::left, Mouse::Action::press, point});
    tree.dispatch_mouse_button(Mouse {Mouse::Button::left, Mouse::Action::release, point});
    REQUIRE(control->checked());
    CHECK(changes == std::vector<bool> {true});
    CHECK(events == std::vector<bool> {true});
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(2.0F));
    tree.advance_animations(0.2F);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(10.0F));
    control->set_checked(false);
    tree.advance_animations(0.4F);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(2.0F));
    CHECK(changes.size() == 1);
    CHECK(events.size() == 1);
}

TEST_CASE(
    "switch completes active and new transitions under reduced motion",
    "[switch][reduced-motion]"
) {
    theme_test::Manager themes;
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    auto control = widget::Switch::create("Sync");
    tree.set_root(control);
    REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);
    control->set_checked(true);
    tree.advance_animations(0.06F);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(10.0F));
    themes.set_motion_preference(theme::MotionPreference::reduced);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(18.0F));
    CHECK(tree.animation_host().active_count() == 0);
    control->toggle();
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(2.0F));
    CHECK(tree.animation_host().active_count() == 0);
    control->clear_dirty(scene::DirtyFlags::paint);
    tree.advance_animations(0.06F);
    CHECK_FALSE(control->is_dirty(scene::DirtyFlags::paint));
    CHECK_FALSE(control->layout_dirty());
    tree.clear_theme_manager();
    control->set_checked(true);
    tree.advance_animations(0.06F);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(10.0F));
}

TEST_CASE("switch toggle preserves the event through owner release", "[switch][owner-release]") {
    auto control = widget::Switch::create("Sync");
    std::weak_ptr<widget::Switch> weak = control;
    bool observed = false;
    auto subscription = control->checked_changed().subscribe([&](bool next) { observed = next; });
    control->set_on_change([&](bool) {
        control->set_on_change({});
        control.reset();
        CHECK_FALSE(weak.expired());
    });
    control->toggle();
    CHECK(observed);
    CHECK(weak.expired());
}

TEST_CASE(
    "switch binding publishes the state left by on_change",
    "[switch][authoring][reentrant]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto& enabled = ui.signal<bool>(false);
    auto control = ui.make<widget::Switch>(enabled, "Sync").build();
    scene::NanSceneTree tree;
    tree.set_root(control);
    std::vector<bool> events;
    auto subscription =
        control->checked_changed().subscribe([&](bool value) { events.push_back(value); });
    control->set_on_change([&](bool next) {
        CHECK(next);
        control->set_checked(false);
    });

    control->toggle();
    CHECK(events == std::vector<bool> {false});
    CHECK_FALSE(enabled.peek());
    CHECK_FALSE(control->checked());
    CHECK(tree.animation_host().active_count() == 0);
}

TEST_CASE("switch exit writes settle before changing trees", "[switch][animation][lifecycle]") {
    struct ResetSwitch final: widget::Switch {
        ResetSwitch(): Switch("Sync", true) {}
        void on_exit_tree() override {
            set_checked(false);
            Switch::on_exit_tree();
        }
    };
    auto control = std::make_shared<ResetSwitch>();
    scene::NanSceneTree first;
    scene::NanSceneTree second;
    first.set_root(control);
    first.set_root(nullptr);
    CHECK_FALSE(control->checked());
    CHECK(first.animation_host().active_count() == 0);

    second.set_root(control);
    REQUIRE(second.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);
    CHECK(second.animation_host().active_count() == 0);
    CHECK(draw_switch(second).thumb_left == Catch::Approx(2.0F));
    second.advance_animations(1.0F);
    CHECK(draw_switch(second).thumb_left == Catch::Approx(2.0F));
}

TEST_CASE("switch entry writes settle before the first frame", "[switch][animation][lifecycle]") {
    struct InitialSwitch final: widget::Switch {
        InitialSwitch(): Switch("Sync") {}
        void on_enter_tree() override {
            Switch::on_enter_tree();
            set_checked(true);
        }
    };
    auto control = std::make_shared<InitialSwitch>();
    scene::NanSceneTree tree;
    tree.set_root(control);
    CHECK(tree.animation_host().active_count() == 0);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(18.0F));
    control->set_checked(false);
    tree.advance_animations(0.06F);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(10.0F));
}

TEST_CASE(
    "switch initializes through parent ready on every mount",
    "[switch][animation][lifecycle]"
) {
    struct Panel final: scene::NanControl {
        std::shared_ptr<widget::Switch> control = widget::Switch::create("Sync");
        Panel() {
            add_child(control);
        }
        void on_ready() override {
            control->set_checked(true);
        }
    };
    auto panel = std::make_shared<Panel>();
    scene::NanSceneTree tree;
    for (int mount = 0; mount < 2; ++mount) {
        tree.set_root(panel);
        CHECK(panel->control->checked());
        CHECK(tree.animation_host().active_count() == 0);
        CHECK(draw_switch(tree).thumb_left == Catch::Approx(18.0F));
        panel->control->set_checked(false);
        tree.advance_animations(0.06F);
        CHECK(draw_switch(tree).thumb_left == Catch::Approx(10.0F));
        tree.set_root(nullptr);
    }
}

TEST_CASE(
    "switch reverses continuously across checked track widths",
    "[switch][animation][theme]"
) {
    auto design = theme::default_design_system();
    theme::SwitchRecipeRule on {
        .checked = true,
        .metrics_track_width = theme::ThemeScalar::literal(52.0F),
    };
    SECTION("track width alone") {}
    SECTION("track height and thumb size also change") {
        on.metrics_track_height = theme::ThemeScalar::literal(24.0F);
        on.metrics_thumb_size = theme::ThemeScalar::literal(12.0F);
    }
    design.components.switch_component.rules.push_back(on);
    theme_test::Manager themes;
    themes.apply(std::make_shared<const theme::DesignSystem>(std::move(design)));
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    auto control = widget::Switch::create("Sync");
    tree.set_root(control);
    REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);
    control->set_checked(true);
    tree.advance_animations(0.06F);
    // 关态左缘 2，两种开态的左缘均为 34（52 - 2 - 16 或 52 - 6 - 12）。
    const auto middle = draw_switch(tree);
    CHECK(middle.thumb_left == Catch::Approx(18.0F));
    CHECK(middle.track.get_width() == Catch::Approx(44.0F));
    control->set_checked(false);
    const auto reversed = draw_switch(tree);
    CHECK(reversed.thumb_left == Catch::Approx(middle.thumb_left));
    CHECK(reversed.track == middle.track);
    CHECK(reversed.thumb_size == Catch::Approx(middle.thumb_size));
    tree.advance_animations(0.06F);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(10.0F));
    tree.advance_animations(0.06F);
    CHECK(draw_switch(tree).thumb_left == Catch::Approx(2.0F));
}

TEST_CASE(
    "switch sanitizes invalid transition durations and preserves mutable on_change state",
    "[switch][animation][callback]"
) {
    scene::NanSceneTree tree;
    auto control = widget::Switch::create("Safe");
    tree.set_root(control);
    REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 48.0F)) >= 1);

    for (const float invalid:
         {-0.1F, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()})
    {
        control->set_override({.thumb_transition_duration = theme::ThemeScalar::literal(invalid)});
        const bool next = !control->checked();
        REQUIRE_NOTHROW(control->set_checked(next));
        CHECK(control->checked() == next);
    }

    int last_count = 0;
    control->set_on_change([calls = 0, &last_count](bool) mutable {
        ++calls;
        last_count = calls;
    });
    control->toggle();
    control->toggle();
    CHECK(last_count == 2);
}
