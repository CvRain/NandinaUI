#include "theme_test_support.hpp"
//
// Checkbox interaction, semantics, theme, and authoring tests.
//

#include <nandina/reactive/scope.hpp>
#include <nandina/render/render_device.hpp>
#include <nandina/scene/input_event.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/design_system.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/build_context.hpp>
#include <nandina/widget/checkbox.hpp>
#include <nandina/widget/controls.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace nandina;

namespace
{
    /// Minimal recorder: the only primitive these tests care about is the focus ring,
    /// which `FocusRingPainter` emits as a rounded-rect outline (falling back to
    /// `draw_rect_outline` for recording devices).
    class OutlineRecordingDevice final: public render::IRenderDevice {
    public:
        int outlines = 0;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {}
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
            ++outlines;
        }
        void
        draw_rounded_rect(const foundation::NanRect&, float, const foundation::NanColor&) override {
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
} // namespace

TEST_CASE("checkbox style resolves semantic theme tokens", "[checkbox][theme]") {
    auto design = theme::default_design_system();
    design.light.primary = theme::nan_color(0.62F, 0.16F, 250.0F);
    design.tokens.spacing.sm = 11.0F;

    const auto checked = theme::resolve_checkbox(
        design,
        theme::ColorAppearance::light,
        /*checked=*/true,
        theme::CheckboxVisualState::normal
    );
    const auto unchecked = theme::resolve_checkbox(
        design,
        theme::ColorAppearance::light,
        /*checked=*/false,
        theme::CheckboxVisualState::normal
    );

    REQUIRE(checked.indicator.fill.oklch().light == Catch::Approx(0.62F));
    REQUIRE(checked.metrics.gap == Catch::Approx(11.0F));
    REQUIRE(unchecked.indicator.fill.alpha() == Catch::Approx(0.0F));
    REQUIRE(unchecked.indicator.border.alpha() == Catch::Approx(1.0F));
}

TEST_CASE("checkbox recipe rule can override the check mark color", "[checkbox][theme][override]") {
    theme_test::Manager themes;
    auto checkbox = std::make_shared<widget::Checkbox>("Enable notifications", true);
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(checkbox);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    checkbox->set_override(
        theme::CheckboxRecipeRule {
            .check_color = theme::ThemeColor::token(theme::ColorToken::error),
        }
    );
    const auto overridden = checkbox->resolved_style();
    REQUIRE(overridden.check == themes.design_system().light.error);
}

TEST_CASE("checkbox activation toggles value and semantic state", "[checkbox][semantics]") {
    auto checkbox = std::make_shared<widget::Checkbox>("Enable notifications");
    bool observed = false;
    auto subscription =
        checkbox->checked_changed().subscribe([&](const bool value) { observed = value; });
    scene::NanSceneTree tree;
    tree.set_root(checkbox);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* before = tree.semantics_tree().find(checkbox->semantics_id());
    REQUIRE(before != nullptr);
    REQUIRE(before->properties.role == semantics::Role::checkbox);
    REQUIRE(before->properties.state.checked == false);
    REQUIRE(tree.perform_semantics_action(
        checkbox->semantics_id(),
        {.action = semantics::Action::activate}
    ));

    REQUIRE(checkbox->checked());
    REQUIRE(observed);
    REQUIRE(tree.update_semantics());
    const auto* after = tree.semantics_tree().find(checkbox->semantics_id());
    REQUIRE(after != nullptr);
    REQUIRE(after->properties.state.checked == true);
}

TEST_CASE("checkbox supports keyboard activation and disabled state", "[checkbox][input]") {
    auto checkbox = std::make_shared<widget::Checkbox>("Keyboard option");
    scene::NanSceneTree tree;
    tree.set_root(checkbox);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 48.0F)) >= 1);
    tree.set_focus(checkbox.get());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    );
    REQUIRE(checkbox->checked());

    checkbox->set_disabled(true);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    );
    REQUIRE(checkbox->checked());
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(checkbox->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.state.disabled);
    REQUIRE(node->properties.actions == semantics::Action::none);
}

TEST_CASE("BuildContext checkbox synchronizes a boolean signal", "[checkbox][authoring]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto& enabled = ui.signal<bool>(false);
    auto checkbox = ui.make<widget::Checkbox>(enabled, "Enable sync").build();
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(checkbox);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    REQUIRE(tree.perform_semantics_action(
        checkbox->semantics_id(),
        {.action = semantics::Action::activate}
    ));
    REQUIRE(enabled.peek());

    enabled.set(false);
    REQUIRE_FALSE(checkbox->checked());
}

TEST_CASE("checkbox builder forwards checked and change modifiers", "[checkbox][authoring]") {
    int changes = 0;
    bool observed = true;
    auto checkbox = widget::authoring::make<widget::Checkbox>("Builder option")
                        .checked(true)
                        .on_change([&](const bool value) {
                            ++changes;
                            observed = value;
                        })
                        .build();

    REQUIRE(checkbox->checked());
    checkbox->toggle();
    REQUIRE_FALSE(checkbox->checked());
    REQUIRE(changes == 1);
    REQUIRE_FALSE(observed);
}

TEST_CASE("checkbox keeps its focus ring while pointer-hovered", "[checkbox][paint][focus]") {
    auto checkbox = std::make_shared<widget::Checkbox>("Enable notifications");
    scene::NanSceneTree tree;
    tree.set_root(checkbox);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    tree.set_focus_hint_always_visible(true);
    tree.set_focus(checkbox.get());
    REQUIRE(checkbox->focused());

    OutlineRecordingDevice focused_only;
    tree.draw(focused_only);
    // Indicator border + focus ring.
    REQUIRE(focused_only.outlines == 2);

    scene::MouseEnterEvent enter {foundation::NanPoint(1.0F, 1.0F)};
    (void)checkbox->on_input(enter);
    REQUIRE(checkbox->hovered());

    OutlineRecordingDevice hovered_focused;
    tree.draw(hovered_focused);
    REQUIRE(hovered_focused.outlines == 2);
}
