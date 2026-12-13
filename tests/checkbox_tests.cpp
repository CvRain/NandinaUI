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
#include <nandina/widget/layout.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nandina;

namespace
{
    /// Record the focus ring, indicator strokes and label lines.
    class OutlineRecordingDevice final: public render::IRenderDevice {
    public:
        int outlines = 0;
        int lines = 0;
        float stroke_y = 0;
        float clip_right = 0;
        float label_clip_right = 0;
        std::vector<float> label_y;
        std::string label;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect& clip) override {
            clip_right = clip.get_right();
        }
        void clear_clip() override {
            clip_right = 0;
        }
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {}
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
            ++outlines;
        }
        void
        draw_rounded_rect(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void draw_line(
            const foundation::NanPoint& start,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {
            stroke_y = start.get_y();
            ++lines;
        }
        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
        }
        void draw_text(
            std::string_view text,
            const foundation::NanPoint& position,
            float,
            const foundation::NanColor&
        ) override {
            label_clip_right = clip_right;
            label_y.push_back(position.get_y());
            label += text;
        }
    };
} // namespace

TEST_CASE(
    "checkbox label wraps within the remaining width and respects its limit",
    "[checkbox][label][layout]"
) {
    auto checkbox = widget::Checkbox::create("abcdefghijklmnopqrstuvwx");
    const auto metrics = checkbox->resolved_style().metrics;
    const foundation::NanLayoutConstraints narrow {
        .max_width = metrics.box_size + metrics.gap + 40
    };
    CHECK(checkbox->label_max_lines() == 1);
    CHECK(checkbox->measure_layout(narrow).get_height() == Catch::Approx(metrics.min_height));

    checkbox->set_label_max_lines(0);
    const auto full = checkbox->measure_layout(narrow);
    const auto single = checkbox->measure_layout(foundation::NanLayoutConstraints::loose());
    CHECK(full.get_width() <= narrow.max_width);
    CHECK(full.get_height() > 2 * single.get_height());
    checkbox->set_label_max_lines(2);
    const auto limited = checkbox->measure_layout(narrow);
    CHECK(limited.get_height() == Catch::Approx(2 * single.get_height()));

    checkbox->set_label_max_lines(-1);
    CHECK(checkbox->label_max_lines() == 0);
    CHECK(checkbox->measure_layout(narrow).get_height() == Catch::Approx(full.get_height()));
    checkbox->set_label("");
    checkbox->set_override({.metrics_box_size = theme::ThemeScalar::literal(48)});
    CHECK(checkbox->measure_layout(narrow).get_height() == Catch::Approx(48));
}

TEST_CASE(
    "checkbox aligns its indicator to the first label line",
    "[checkbox][label][paint][authoring]"
) {
    auto checkbox = widget::authoring::make<widget::Checkbox>("abcdefghijklmnopqrstuvwx")
                        .label_max_lines(2)
                        .indeterminate(true)
                        .build();
    CHECK(checkbox->label_max_lines() == 2);
    scene::NanSceneTree tree;
    tree.set_root(checkbox);
    const foundation::NanSize viewport(70, 140);
    REQUIRE(tree.layout_root(viewport) >= 1);
    OutlineRecordingDevice limited;
    tree.draw(limited);
    REQUIRE(limited.label_y.size() == 2);
    const float line_height = limited.label_y[1] - limited.label_y[0];
    CHECK(limited.stroke_y == Catch::Approx(limited.label_y.front() + line_height * 0.5F));
    CHECK(limited.label.size() < checkbox->label().size());
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(checkbox->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.label == checkbox->label());

    checkbox->set_label_max_lines(0);
    REQUIRE(tree.layout_root(viewport) >= 1);
    OutlineRecordingDevice full;
    tree.draw(full);
    CHECK(full.label_y.size() > 2);
    CHECK(full.label == checkbox->label());

    checkbox->set_label_max_lines(1);
    REQUIRE(tree.layout_root(viewport) >= 1);
    OutlineRecordingDevice single;
    tree.draw(single);
    REQUIRE(single.label_y.size() == 1);
    CHECK(single.stroke_y == Catch::Approx(checkbox->height() * 0.5F));
}

TEST_CASE(
    "checkbox reflows wrapped labels when state changes metrics",
    "[checkbox][label][layout][theme]"
) {
    auto design = std::make_shared<theme::DesignSystem>(theme::default_design_system());
    auto& rules = design->components.checkbox.rules;
    rules.push_back({.checked = true, .metrics_box_size = theme::ThemeScalar::literal(40)});
    rules.push_back({.indeterminate = true, .metrics_gap = theme::ThemeScalar::literal(32)});
    rules.push_back({
        .state = theme::CheckboxVisualState::disabled,
        .label_font_size = theme::ThemeScalar::literal(24),
    });
    theme_test::Manager themes;
    themes.apply(design);
    auto checkbox = widget::Checkbox::create("abcdefghijklmnopqrstuvwx");
    checkbox->set_label_max_lines(0);
    checkbox->set_width(70);
    auto center = widget::Center::create();
    center->set_child(checkbox);
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(center);
    const foundation::NanSize viewport(300, 400);
    const auto layout_and_draw = [&] {
        CHECK(tree.layout_root(viewport) >= 1);
        OutlineRecordingDevice device;
        tree.draw(device);
        CHECK(device.label == checkbox->label());
        return device.label_y.size();
    };
    const auto initial_lines = layout_and_draw();
    const auto initial_height = checkbox->height();

    SECTION("checked box size") {
        checkbox->toggle();
        CHECK(layout_and_draw() > initial_lines);
        CHECK(checkbox->height() > initial_height);
        checkbox->set_checked(false);
    }
    SECTION("mixed gap") {
        checkbox->set_indeterminate(true);
        CHECK(layout_and_draw() > initial_lines);
        CHECK(checkbox->height() > initial_height);
        checkbox->set_indeterminate(false);
    }
    SECTION("disabled font size") {
        checkbox->set_disabled(true);
        CHECK(layout_and_draw() > initial_lines);
        CHECK(checkbox->height() > initial_height);
        checkbox->set_disabled(false);
    }
    SECTION("hover changes only paint") {
        scene::MouseEnterEvent enter {foundation::NanPoint(1, 1)};
        (void)checkbox->on_input(enter);
        REQUIRE(checkbox->hovered());
        CHECK(checkbox->is_dirty(scene::DirtyFlags::paint));
        CHECK(tree.layout_root(viewport) == 0);
        return;
    }
    CHECK(layout_and_draw() == initial_lines);
    CHECK(checkbox->height() == Catch::Approx(initial_height));
}

TEST_CASE("checkbox wraps at its final aspect ratio width", "[checkbox][label][layout]") {
    auto checkbox = widget::Checkbox::create("abcdefghijklmnopqrstuvwx");
    checkbox->set_label_max_lines(0);
    checkbox->set_min_height(140);
    checkbox->set_aspect_ratio(0.5F);
    auto center = widget::Center::create();
    center->set_child(checkbox);
    scene::NanSceneTree tree;
    tree.set_root(center);
    REQUIRE(tree.layout_root(foundation::NanSize {300, 140}) >= 1);
    REQUIRE(checkbox->width() == Catch::Approx(70));
    OutlineRecordingDevice fitted;
    tree.draw(fitted);
    checkbox->set_width(70);
    REQUIRE(tree.layout_root(foundation::NanSize {300, 140}) >= 1);
    OutlineRecordingDevice fixed;
    tree.draw(fixed);
    REQUIRE(fixed.label_y.size() > 1);
    CHECK(fitted.label_y == fixed.label_y);
    CHECK(fitted.label == checkbox->label());
}

TEST_CASE(
    "checkbox omits a wrapped label with no available width",
    "[checkbox][label][layout][semantics]"
) {
    auto checkbox = widget::Checkbox::create("abcdefghijklmnopqrstuvwx");
    checkbox->set_label_max_lines(0);
    checkbox->set_indeterminate(true);
    const auto metrics = checkbox->resolved_style().metrics;
    const float reserved = metrics.box_size + metrics.gap;
    for (const float width: {0.0F, metrics.box_size, reserved}) {
        const auto measured = checkbox->measure_layout({.max_width = width});
        CHECK(measured.get_height() == Catch::Approx(metrics.box_size));
    }

    scene::NanSceneTree tree;
    tree.set_root(checkbox);
    REQUIRE(tree.layout_root(foundation::NanSize {70, 140}) >= 1);
    REQUIRE(tree.layout_root(foundation::NanSize {reserved, 140}) >= 1);
    OutlineRecordingDevice narrow;
    tree.draw(narrow);
    CHECK(narrow.label_y.empty());
    CHECK(narrow.stroke_y == Catch::Approx(70));
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(checkbox->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.label == checkbox->label());

    REQUIRE(tree.layout_root(foundation::NanSize {70, 140}) >= 1);
    OutlineRecordingDevice restored;
    tree.draw(restored);
    CHECK(restored.label_y.size() > 1);
    CHECK(restored.label == checkbox->label());
}

TEST_CASE("checkbox single line keeps its natural text clip", "[checkbox][label][paint]") {
    auto checkbox = widget::Checkbox::create("abcdefghijklmnopqrstuvwx");
    const auto natural = checkbox->measure_layout(foundation::NanLayoutConstraints::loose());
    checkbox->set_width(70);
    auto center = widget::Center::create();
    center->set_child(checkbox);
    scene::NanSceneTree tree;
    tree.set_root(center);
    REQUIRE(tree.layout_root(foundation::NanSize {300, 140}) >= 1);
    OutlineRecordingDevice single;
    tree.draw(single);
    REQUIRE(single.label_y.size() == 1);
    REQUIRE(checkbox->width() == Catch::Approx(70));
    CHECK(single.label_clip_right > checkbox->position().get_x() + checkbox->width());
    CHECK(single.label_clip_right >= checkbox->position().get_x() + natural.get_width());
}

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

TEST_CASE(
    "multiline checkbox arranged at its natural measured width does not spuriously wrap",
    "[checkbox][layout][multiline]"
) {
    for (const char* label: {"Accept ok", "Enable dark theme"}) {
        auto column = widget::Column::create();
        auto checkbox = widget::Checkbox::create(label);
        checkbox->set_label_max_lines(0);
        column->add(checkbox);

        scene::NanSceneTree tree;
        tree.set_root(column);
        REQUIRE(tree.layout_root(foundation::NanSize(300.0F, 200.0F)) >= 1);

        const auto style = checkbox->resolved_style();
        const float single_line_height =
            std::max(style.metrics.box_size, style.label.font_size * style.label.line_height);
        CHECK(checkbox->height() == Catch::Approx(single_line_height));

        OutlineRecordingDevice device;
        tree.draw(device);
        REQUIRE(device.label_y.size() == 1);
        CHECK(device.label == label);
    }
}
