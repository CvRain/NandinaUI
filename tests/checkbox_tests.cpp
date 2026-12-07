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
#include <nandina/widget/authoring.hpp>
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
        int lines = 0;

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
        ) override {
            ++lines;
        }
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

TEST_CASE(
    "checkbox indeterminate is a value state that never coexists with checked",
    "[checkbox][indeterminate][semantics]"
) {
    auto checkbox = std::make_shared<widget::Checkbox>("Mixed option");
    int callback_changes = 0;
    int event_changes = 0;
    auto subscription =
        checkbox->checked_changed().subscribe([&event_changes](const bool) { ++event_changes; });
    checkbox->set_on_change([&callback_changes](const bool) { ++callback_changes; });
    scene::NanSceneTree tree;
    tree.set_root(checkbox);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    checkbox->set_indeterminate(true);
    REQUIRE(checkbox->indeterminate());
    REQUIRE_FALSE(checkbox->checked());
    REQUIRE(callback_changes == 0); // programmatic mixed write is silent
    REQUIRE(event_changes == 0);
    REQUIRE(tree.update_semantics());
    const auto* mixed = tree.semantics_tree().find(checkbox->semantics_id());
    REQUIRE(mixed != nullptr);
    REQUIRE(mixed->properties.state.checked == false);
    REQUIRE(mixed->properties.state.mixed);

    // Clicking mixed results in checked=true and exactly one change event.
    checkbox->toggle();
    REQUIRE(checkbox->checked());
    REQUIRE_FALSE(checkbox->indeterminate());
    REQUIRE(callback_changes == 1);
    REQUIRE(event_changes == 1);
    REQUIRE(tree.update_semantics());
    const auto* after = tree.semantics_tree().find(checkbox->semantics_id());
    REQUIRE(after != nullptr);
    REQUIRE(after->properties.state.checked == true);
    REQUIRE_FALSE(after->properties.state.mixed);

    // Programmatic boolean write always clears the mixed state, even when the
    // boolean value itself does not change.
    checkbox->set_indeterminate(true);
    checkbox->set_checked(false);
    REQUIRE_FALSE(checkbox->indeterminate());
    REQUIRE_FALSE(checkbox->checked());
    REQUIRE(callback_changes == 1);
    REQUIRE(event_changes == 1);

    // Explicit mixed write clears checked; false leaves it unchecked.
    checkbox->set_checked(true);
    checkbox->set_indeterminate(true);
    REQUIRE_FALSE(checkbox->checked());
    checkbox->set_indeterminate(false);
    REQUIRE_FALSE(checkbox->checked());
    REQUIRE_FALSE(checkbox->indeterminate());

    checkbox->set_disabled(true);
    checkbox->set_checked(false);
    checkbox->set_indeterminate(true);
    checkbox->toggle();
    REQUIRE(checkbox->indeterminate());
    REQUIRE_FALSE(checkbox->checked());
}

TEST_CASE(
    "checkbox indeterminate paints a horizontal dash instead of a check",
    "[checkbox][paint]"
) {
    auto checkbox = std::make_shared<widget::Checkbox>("Mixed option");
    scene::NanSceneTree tree;
    tree.set_root(checkbox);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    OutlineRecordingDevice unchecked;
    tree.draw(unchecked);
    REQUIRE(unchecked.lines == 0);

    checkbox->set_checked(true);
    OutlineRecordingDevice checked;
    tree.draw(checked);
    REQUIRE(checked.lines == 2);

    checkbox->set_indeterminate(true);
    OutlineRecordingDevice mixed;
    tree.draw(mixed);
    REQUIRE(mixed.lines == 1);
}

TEST_CASE(
    "checkbox indeterminate recipe selector matches strictly and has a default fill",
    "[checkbox][indeterminate][theme]"
) {
    auto design = theme::default_design_system();
    const auto mixed = theme::resolve_checkbox(
        design,
        theme::ColorAppearance::light,
        /*checked=*/false,
        theme::CheckboxVisualState::normal,
        /*indeterminate=*/true
    );
    REQUIRE(mixed.indicator.fill == design.light.primary);

    design.components.checkbox.rules.push_back(
        theme::CheckboxRecipeRule {
            .indeterminate = true,
            .indicator_fill = theme::ThemeColor::token(theme::ColorToken::error),
        }
    );
    const auto overridden = theme::resolve_checkbox(
        design,
        theme::ColorAppearance::light,
        false,
        theme::CheckboxVisualState::normal,
        true
    );
    REQUIRE(overridden.indicator.fill == design.light.error);
    const auto normal = theme::resolve_checkbox(
        design,
        theme::ColorAppearance::light,
        false,
        theme::CheckboxVisualState::normal,
        false
    );
    REQUIRE(normal.indicator.fill != design.light.error);
}

TEST_CASE("checkbox authoring exposes indeterminate", "[checkbox][authoring][indeterminate]") {
    auto checkbox = widget::authoring::make<widget::Checkbox>("Mixed").indeterminate(true).build();
    REQUIRE(checkbox->indeterminate());
    REQUIRE_FALSE(checkbox->checked());
    checkbox->set_checked(true);
    REQUIRE(checkbox->checked());
    REQUIRE_FALSE(checkbox->indeterminate());

    // set_indeterminate(false) on an already-checked box preserves checked == true.
    checkbox->set_indeterminate(false);
    CHECK(checkbox->checked());
    CHECK_FALSE(checkbox->indeterminate());
}

TEST_CASE(
    "checkbox indeterminate merges semantics mixed, activates via semantics, and survives owner-release",
    "[checkbox][indeterminate][semantics][regression]"
) {
    auto wrapper = std::make_shared<scene::NanControl>(foundation::NanSize(200.0F, 60.0F));
    wrapper->set_semantics_composition(semantics::Composition::merge_descendants);
    auto checkbox = widget::Checkbox::create("Select all");
    checkbox->set_indeterminate(true);
    wrapper->add_child(checkbox);

    scene::NanSceneTree tree;
    tree.set_root(wrapper);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 60.0F)) >= 1);
    (void)tree.update_semantics();

    const auto* merged = tree.semantics_tree().find(wrapper->semantics_id());
    REQUIRE(merged != nullptr);
    CHECK(merged->properties.state.mixed);

    // Semantics Action::activate transitions indeterminate -> checked and emits once.
    wrapper->set_semantics_composition(semantics::Composition::expose);
    (void)tree.update_semantics();
    int changes = 0;
    bool last_value = false;
    checkbox->set_on_change([&](const bool value) {
        ++changes;
        last_value = value;
    });
    REQUIRE(tree.perform_semantics_action(checkbox->semantics_id(), {semantics::Action::activate}));
    CHECK(checkbox->checked());
    CHECK_FALSE(checkbox->indeterminate());
    CHECK(changes == 1);
    CHECK(last_value);

    // Owner-release inside on_change remains ASan-clean and delivers the same `next` value.
    checkbox->set_indeterminate(true);
    bool event_seen = false;
    auto sub = checkbox->checked_changed().subscribe([&](const bool value) { event_seen = value; });
    auto tag = std::make_shared<std::string>("checkbox-safe");
    std::string observed;
    checkbox->set_on_change([&, tag](const bool value) {
        CHECK(value);
        (void)wrapper->remove_child(*checkbox);
        checkbox.reset();
        observed = *tag;
    });
    checkbox->toggle();
    CHECK(checkbox == nullptr);
    CHECK(observed == "checkbox-safe");
    CHECK(event_seen);
}
