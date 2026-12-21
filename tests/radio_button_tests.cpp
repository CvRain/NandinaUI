#include "theme_test_support.hpp"
//
// Theme / RadioButton tests.
//

#include <nandina/render/render_device.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/layout.hpp>
#include <nandina/widget/radio_button.hpp>
#include <nandina/widget/radio_group.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>
#include <string>

using namespace nandina;

namespace
{
    class RecordingDevice final: public render::IRenderDevice {
    public:
        int circles = 0;
        int rounded_rect_outlines = 0;
        int text_calls = 0;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {}
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void draw_rounded_rect_outline(
            const foundation::NanRect&,
            float,
            float,
            const foundation::NanColor&
        ) override {
            ++rounded_rect_outlines;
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
            ++circles;
        }
        void draw_text(
            std::string_view,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {
            ++text_calls;
        }
    };
} // namespace

TEST_CASE("radio button resolves indicator and dot tokens", "[radio][theme]") {
    auto design = theme::default_design_system();
    design.tokens.radius.full = 9999.0F;
    design.tokens.spacing.sm = 9.0F;

    const auto unchecked = theme::resolve_radio_button(
        design,
        theme::ColorAppearance::light,
        /*checked=*/false,
        theme::RadioButtonVisualState::normal
    );
    const auto checked = theme::resolve_radio_button(
        design,
        theme::ColorAppearance::light,
        /*checked=*/true,
        theme::RadioButtonVisualState::normal
    );

    // 未选中：透明填充 + input 边框；选中：primary 边框（规则覆盖）。
    REQUIRE(unchecked.indicator.fill.alpha() == Catch::Approx(0.0F));
    REQUIRE(
        unchecked.indicator.border.oklch().light == Catch::Approx(design.light.input.oklch().light)
    );
    REQUIRE(
        checked.indicator.border.oklch().light == Catch::Approx(design.light.primary.oklch().light)
    );
    // 圆形指示器 + primary 内点。
    REQUIRE(unchecked.indicator.radius == Catch::Approx(9999.0F));
    REQUIRE(unchecked.dot.oklch().light == Catch::Approx(design.light.primary.oklch().light));
    REQUIRE(unchecked.metrics.box_size == Catch::Approx(16.0F));
    REQUIRE(unchecked.metrics.gap == Catch::Approx(9.0F));
}

TEST_CASE("radio button resolves light and dark surfaces", "[radio][theme]") {
    const auto design = theme::default_design_system();
    const auto light = theme::resolve_radio_button(
        design,
        theme::ColorAppearance::light,
        false,
        theme::RadioButtonVisualState::normal
    );
    const auto dark = theme::resolve_radio_button(
        design,
        theme::ColorAppearance::dark,
        false,
        theme::RadioButtonVisualState::normal
    );

    REQUIRE(
        light.label.color.oklch().light
        == Catch::Approx(design.light.surface_foreground.oklch().light)
    );
    REQUIRE(
        dark.label.color.oklch().light
        == Catch::Approx(design.dark.surface_foreground.oklch().light)
    );
    // 文本在暗色下翻转为浅色（on_surface 从暗变亮）。
    REQUIRE(dark.label.color.oklch().light > light.label.color.oklch().light);
}

TEST_CASE("radio button disabled state scales colors", "[radio][theme]") {
    const auto design = theme::default_design_system();
    const auto normal = theme::resolve_radio_button(
        design,
        theme::ColorAppearance::light,
        true,
        theme::RadioButtonVisualState::normal
    );
    const auto disabled = theme::resolve_radio_button(
        design,
        theme::ColorAppearance::light,
        true,
        theme::RadioButtonVisualState::disabled
    );

    const float expected = design.tokens.opacity.disabled;
    REQUIRE(
        disabled.indicator.border.alpha()
        == Catch::Approx(normal.indicator.border.alpha() * expected)
    );
    REQUIRE(disabled.dot.alpha() == Catch::Approx(normal.dot.alpha() * expected));
}

TEST_CASE("radio button override survives a system apply", "[radio][override]") {
    reactive::Graph graph;
    theme_test::Manager themes;
    auto radio = widget::RadioButton::create("Option");
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(radio);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 48.0F)) >= 1);

    radio->set_override(
        theme::RadioButtonRecipeRule {
            .dot_color = theme::ThemeColor::token(theme::ColorToken::error),
        }
    );
    REQUIRE(
        radio->resolved_style().dot.oklch().light
        == Catch::Approx(themes.design_system().light.error.oklch().light)
    );

    auto design = theme::default_design_system();
    design.light.error = theme::nan_color(0.60F, 0.20F, 20.0F);
    themes.apply(std::make_shared<const theme::DesignSystem>(std::move(design)));
    REQUIRE(radio->resolved_style().dot.oklch().light == Catch::Approx(0.60F));
}

TEST_CASE("radio group enforces mutual exclusion", "[radio][group]") {
    auto group = widget::RadioGroup::create();
    auto a = widget::RadioButton::create("A", group);
    auto b = widget::RadioButton::create("B", group);
    auto c = widget::RadioButton::create("C", group);

    int last = -1;
    auto subscription =
        group->selection_changed().subscribe([&](const int index) { last = index; });

    b->select();
    REQUIRE(b->checked());
    REQUIRE_FALSE(a->checked());
    REQUIRE_FALSE(c->checked());
    REQUIRE(group->selected() == b.get());
    REQUIRE(group->selected_index() == 1);
    REQUIRE(last == 1);

    c->select();
    REQUIRE(c->checked());
    REQUIRE_FALSE(b->checked());
    REQUIRE(group->selected_index() == 2);

    // 重复选择同一项是 no-op。
    c->select();
    REQUIRE(group->selected_index() == 2);
    REQUIRE(c->checked());
}

TEST_CASE("radio group arrow keys move focus and selection", "[radio][keyboard]") {
    auto group = widget::RadioGroup::create();
    auto a = widget::RadioButton::create("A", group);
    auto b = widget::RadioButton::create("B", group);
    auto c = widget::RadioButton::create("C", group);
    auto column = widget::Column::create();
    column->add(a).add(b).add(c);

    scene::NanSceneTree tree;
    tree.set_root(column);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 160.0F)) >= 1);
    tree.set_focus(b.get());
    REQUIRE(tree.focused_node() == b.get());

    // 右箭头：选中下一个并移动焦点。
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    REQUIRE(tree.flush_post_layout_actions());
    REQUIRE(c->checked());
    REQUIRE(tree.focused_node() == c.get());

    // 末尾循环到首项。
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    REQUIRE(tree.flush_post_layout_actions());
    REQUIRE(a->checked());
    REQUIRE(tree.focused_node() == a.get());

    // 左箭头回到末尾。
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::left, scene::KeyEvent::Action::press)
    );
    REQUIRE(tree.flush_post_layout_actions());
    REQUIRE(c->checked());
    REQUIRE(tree.focused_node() == c.get());
}

TEST_CASE(
    "radio membership updates mounted peers in registration order",
    "[radio][semantics][collection]"
) {
    auto group = widget::RadioGroup::create();
    auto first = widget::RadioButton::create("First", group);
    first->set_disabled(true);
    auto radio = widget::RadioButton::create("Second");
    scene::NanSceneTree tree;
    tree.set_root(radio);
    const auto check = [&](semantics::CollectionInfo expected) {
        REQUIRE(tree.update_semantics());
        const auto* node = tree.semantics_tree().find(radio->semantics_id());
        REQUIRE(node != nullptr);
        CHECK(node->properties.collection == expected);
    };
    check({});
    radio->set_group(group);
    check({0, 2, 2});
    auto third = widget::RadioButton::create("Third", group);
    check({0, 2, 3});
    first.reset();
    check({0, 1, 2});
    radio->set_group(nullptr);
    check({});
    CHECK(third->resolved_semantics_properties().collection == semantics::CollectionInfo {0, 1, 1});
}

TEST_CASE("direct registration respects radio ownership", "[radio][semantics][collection]") {
    auto radio = widget::RadioButton::create("Second");
    auto other = widget::RadioGroup::create();
    scene::NanSceneTree tree;
    tree.set_root(radio);
    const auto check = [&](semantics::CollectionInfo expected) {
        (void)tree.update_semantics();
        const auto* node = tree.semantics_tree().find(radio->semantics_id());
        REQUIRE(node != nullptr);
        CHECK(node->properties.collection == expected);
    };

    SECTION("a standalone radio stays standalone after the group is destroyed") {
        other->register_radio(radio.get());
        check({});
        other.reset();
        CHECK(radio->group() == nullptr);
        check({});
    }

    SECTION("a foreign group cannot overwrite or clear the owner's numbering") {
        auto owner = widget::RadioGroup::create();
        auto first = widget::RadioButton::create("First", owner);
        radio->set_group(owner);
        radio->select();
        check({0, 2, 2});
        other->register_radio(radio.get());
        check({0, 2, 2});
        other->unregister_radio(radio.get());
        CHECK(radio->group() == owner);
        CHECK(owner->selected_index() == 1);
        check({0, 2, 2});
    }
}

TEST_CASE("radio button exposes radio semantics with checked state", "[radio][semantics]") {
    auto radio = widget::RadioButton::create("System");
    scene::NanSceneTree tree;
    tree.set_root(radio);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* before = tree.semantics_tree().find(radio->semantics_id());
    REQUIRE(before != nullptr);
    REQUIRE(before->properties.role == semantics::Role::radio);
    REQUIRE(before->properties.label == "System");
    REQUIRE(before->properties.state.checked == false);

    REQUIRE(tree.perform_semantics_action(
        radio->semantics_id(),
        {.action = semantics::Action::activate}
    ));
    REQUIRE(radio->checked());
    REQUIRE(tree.update_semantics());
    const auto* after = tree.semantics_tree().find(radio->semantics_id());
    REQUIRE(after != nullptr);
    REQUIRE(after->properties.state.checked == true);
}

TEST_CASE("radio button paints a dot only when checked", "[radio][paint]") {
    auto unchecked = widget::RadioButton::create("Off");
    scene::NanSceneTree tree;
    tree.set_root(unchecked);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 48.0F)) >= 1);
    RecordingDevice dev;
    tree.draw(dev);
    REQUIRE(dev.rounded_rect_outlines == 1);
    REQUIRE(dev.circles == 0);
    REQUIRE(dev.text_calls == 1);

    auto checked = widget::RadioButton::create("On");
    checked->select();
    scene::NanSceneTree tree2;
    tree2.set_root(checked);
    REQUIRE(tree2.layout_root(foundation::NanSize(240.0F, 48.0F)) >= 1);
    RecordingDevice dev2;
    tree2.draw(dev2);
    REQUIRE(dev2.rounded_rect_outlines == 1);
    REQUIRE(dev2.circles == 1);
}

TEST_CASE("BuildContext radio button constructs a grouped radio", "[radio][authoring]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto group = widget::RadioGroup::create();
    auto radio = ui.make<widget::RadioButton>("Light", group).build();

    REQUIRE(radio->group() == group);
    REQUIRE(radio->label() == "Light");
    REQUIRE_FALSE(radio->checked());

    radio->select();
    REQUIRE(radio->checked());
    REQUIRE(group->selected() == radio.get());
}

TEST_CASE(
    "radio group skips disabled members during roving and rejects disabled or foreign select",
    "[radio][disabled][keyboard]"
) {
    auto group = widget::RadioGroup::create();
    auto a = widget::RadioButton::create("A", group);
    auto b = widget::RadioButton::create("B", group);
    auto c = widget::RadioButton::create("C", group);
    auto foreign = widget::RadioButton::create("Foreign");
    b->set_disabled(true);

    auto column = widget::Column::create();
    column->add(a).add(b).add(c);

    std::vector<int> group_events;
    auto sub =
        group->selection_changed().subscribe([&](const int idx) { group_events.push_back(idx); });

    scene::NanSceneTree tree;
    tree.set_root(column);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 160.0F)) >= 1);

    // 1. Group-level select() rejects disabled and unregistered radios without notifying.
    a->select();
    REQUIRE(group->selected() == a.get());
    REQUIRE(group_events == std::vector<int> {0});

    group->select(b.get());
    CHECK(group->selected() == a.get());
    CHECK(a->checked());
    CHECK_FALSE(b->checked());
    CHECK(group_events == std::vector<int> {0});

    group->select(foreign.get());
    CHECK(group->selected() == a.get());
    CHECK_FALSE(foreign->checked());
    CHECK(group_events == std::vector<int> {0});

    // 2. Arrow keys from A skip disabled B and land on C (and Left from C skips B back to A).
    tree.set_focus(a.get());
    REQUIRE(tree.focused_node() == a.get());

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    REQUIRE(tree.flush_post_layout_actions());
    CHECK(c->checked());
    CHECK_FALSE(b->checked());
    CHECK_FALSE(a->checked());
    CHECK(group->selected() == c.get());
    CHECK(tree.focused_node() == c.get());
    CHECK(group_events == std::vector<int> {0, 2});

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::left, scene::KeyEvent::Action::press)
    );
    REQUIRE(tree.flush_post_layout_actions());
    CHECK(a->checked());
    CHECK_FALSE(b->checked());
    CHECK(group->selected() == a.get());
    CHECK(tree.focused_node() == a.get());
    CHECK(group_events == std::vector<int> {0, 2, 0});

    // 3. Only one enabled member (A): arrow keys never select disabled B or C.
    c->set_disabled(true);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    (void)tree.flush_post_layout_actions();
    CHECK(a->checked());
    CHECK_FALSE(b->checked());
    CHECK_FALSE(c->checked());
    CHECK(group->selected() == a.get());
    CHECK(tree.focused_node() == a.get());
    CHECK(group_events == std::vector<int> {0, 2, 0});

    // 4. Disabled RadioButton ignores arrow keys directly via on_input().
    scene::KeyEvent right_key(foundation::LogicalKey::right, scene::KeyEvent::Action::press);
    CHECK_FALSE(b->on_input(right_key));
    CHECK_FALSE(right_key.is_accepted());

    // 5. All members disabled: move_focus returns false and keeps selection untouched.
    a->set_disabled(true);
    CHECK_FALSE(group->move_focus(a.get(), 1));
    CHECK_FALSE(group->move_focus(b.get(), -1));
    CHECK(group->selected() == a.get());
    CHECK(group_events == std::vector<int> {0, 2, 0});

    // 6. select(nullptr) is a no-op; re-enabling C while selected A stays disabled still lets C
    //    safely handle roving without touching disabled members.
    group->select(nullptr);
    CHECK(group->selected() == a.get());
    c->set_disabled(false);
    tree.set_focus(c.get());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    REQUIRE(tree.flush_post_layout_actions());
    CHECK(group->selected() == c.get());
    CHECK(c->checked());
    CHECK_FALSE(a->checked());
    CHECK(tree.focused_node() == c.get());
    CHECK(group_events == std::vector<int> {0, 2, 0, 2});
}

TEST_CASE(
    "radio group move_focus survives subscriber removing target during selection_changed",
    "[radio][disabled][lifecycle]"
) {
    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(240.0F, 120.0F));
    auto group = widget::RadioGroup::create();
    auto a = widget::RadioButton::create("A", group);
    auto b = widget::RadioButton::create("B", group);
    root->add_child(a);
    root->add_child(b);

    scene::NanSceneTree tree;
    tree.set_root(root);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 120.0F)) >= 1);

    a->select();
    tree.set_focus(a.get());

    auto sub = group->selection_changed().subscribe([&](const int idx) {
        if (idx == 1 && b != nullptr) {
            root->remove_child(*b);
            b.reset();
        }
    });

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    (void)tree.flush_post_layout_actions();
    CHECK(b == nullptr);
    CHECK(group->selected() == nullptr);
}

TEST_CASE("radio button keeps its focus ring while pointer-hovered", "[radio][paint][focus]") {
    auto radio = widget::RadioButton::create("Keyboard option");
    scene::NanSceneTree tree;
    tree.set_root(radio);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 48.0F)) >= 1);
    tree.set_focus_hint_always_visible(true);
    tree.set_focus(radio.get());
    REQUIRE(radio->focused());

    RecordingDevice focused_only;
    tree.draw(focused_only);
    // Indicator border + focus ring.
    REQUIRE(focused_only.rounded_rect_outlines == 2);

    scene::MouseEnterEvent enter {foundation::NanPoint(1.0F, 1.0F)};
    (void)radio->on_input(enter);
    REQUIRE(radio->hovered());

    RecordingDevice hovered_focused;
    tree.draw(hovered_focused);
    REQUIRE(hovered_focused.rounded_rect_outlines == 2);
}

TEST_CASE("radio group Home and End jump between enabled members", "[radio][keyboard]") {
    auto group = widget::RadioGroup::create();
    auto first = widget::RadioButton::create("First", group);
    auto second = widget::RadioButton::create("Second", group);
    auto third = widget::RadioButton::create("Third", group);
    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(200.0F, 160.0F));
    root->add_child(first);
    root->add_child(second);
    root->add_child(third);

    scene::NanSceneTree tree;
    tree.set_root(root);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 160.0F)) >= 1);
    tree.set_focus(second.get());
    REQUIRE(tree.focused_node() == second.get());

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::home, scene::KeyEvent::Action::press)
    );
    REQUIRE(tree.flush_post_layout_actions());
    REQUIRE(first->checked());
    REQUIRE(tree.focused_node() == first.get());

    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press));
    REQUIRE(tree.flush_post_layout_actions());
    REQUIRE(tree.focused_node() == third.get());
    REQUIRE(third->checked());

    // Disabled members stay out of the edge jumps.
    third->set_disabled(true);
    tree.set_focus(first.get());
    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press));
    REQUIRE(tree.flush_post_layout_actions());
    REQUIRE(tree.focused_node() == second.get());
    REQUIRE(second->checked());
}

TEST_CASE(
    "radio group typeahead jumps by label prefix, skips disabled members and expires on tick",
    "[radio][keyboard][typeahead]"
) {
    auto group = widget::RadioGroup::create();
    auto apple = widget::RadioButton::create("Apple", group);
    auto apricot = widget::RadioButton::create("Apricot", group);
    auto avocado = widget::RadioButton::create("Avocado", group);
    auto banana = widget::RadioButton::create("Banana", group);
    auto column = widget::Column::create();
    column->add(apple).add(apricot).add(avocado).add(banana);

    apricot->set_disabled(true);

    scene::NanSceneTree tree;
    tree.set_root(column);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 200.0F)) >= 1);
    apple->select();
    tree.set_focus(apple.get());
    REQUIRE(tree.focused_node() == apple.get());

    // TextInputEvent on focused member skips disabled "Apricot" and lands on "Avocado".
    tree.dispatch_text_input(scene::TextInputEvent("a"));
    REQUIRE(tree.flush_post_layout_actions());
    CHECK(tree.focused_node() == avocado.get());
    CHECK(avocado->checked());
    CHECK_FALSE(apricot->checked());
    CHECK(group->selected() == avocado.get());
    CHECK(group->typeahead_buffer() == "a");

    // Non-matching input leaves focus and selection unchanged.
    tree.dispatch_text_input(scene::TextInputEvent("z"));
    CHECK_FALSE(tree.flush_post_layout_actions());
    CHECK(tree.focused_node() == avocado.get());
    CHECK(group->selected() == avocado.get());

    // Buffer expires via focused member on_process(dt).
    for (int frame = 0; frame < 8; ++frame) {
        tree.process(0.1F);
    }
    CHECK(group->typeahead_buffer().empty());

    // Multi-character prefix matching: re-enable Apricot and type "a" then "v" -> Avocado.
    apricot->set_disabled(false);
    tree.dispatch_text_input(scene::TextInputEvent("b"));
    REQUIRE(tree.flush_post_layout_actions());
    CHECK(tree.focused_node() == banana.get());
    CHECK(group->selected() == banana.get());

    group->advance_time(0.6F);
    CHECK(group->typeahead_buffer().empty());

    CHECK(group->handle_text("a"));
    REQUIRE(tree.flush_post_layout_actions());
    CHECK(tree.focused_node() == apple.get());
    CHECK(group->selected() == apple.get());

    CHECK(group->handle_text("v"));
    REQUIRE(tree.flush_post_layout_actions());
    CHECK(tree.focused_node() == avocado.get());
    CHECK(group->selected() == avocado.get());
}

TEST_CASE(
    "radio group typeahead handles empty group, disabled sender and owner release safely",
    "[radio][keyboard][typeahead][lifecycle]"
) {
    // Empty group is a safe no-op.
    auto empty_group = widget::RadioGroup::create();
    CHECK_FALSE(empty_group->handle_text("a"));
    empty_group->advance_time(1.0F);
    CHECK(empty_group->typeahead_buffer().empty());

    // Disabled sender ignores text input and all-disabled group refuses typeahead.
    {
        auto all_disabled_group = widget::RadioGroup::create();
        auto d1 = widget::RadioButton::create("Delta", all_disabled_group);
        auto d2 = widget::RadioButton::create("Echo", all_disabled_group);
        d1->set_disabled(true);
        d2->set_disabled(true);
        scene::TextInputEvent text_event("e");
        CHECK_FALSE(d1->on_input(text_event));
        CHECK_FALSE(text_event.is_accepted());
        CHECK_FALSE(all_disabled_group->handle_text("e"));
        CHECK(all_disabled_group->selected() == nullptr);
    }

    // Owner-release safety: subscriber drops both target radio and external group reference.
    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(240.0F, 120.0F));
    auto group = widget::RadioGroup::create();
    auto alpha = widget::RadioButton::create("Alpha", group);
    auto beta = widget::RadioButton::create("Beta", group);
    root->add_child(alpha);
    root->add_child(beta);

    scene::NanSceneTree tree;
    tree.set_root(root);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 120.0F)) >= 1);

    alpha->select();
    tree.set_focus(alpha.get());

    int observed_index = -1;
    auto sub = group->selection_changed().subscribe([&](const int idx) {
        observed_index = idx;
        if (idx == 1) {
            alpha->set_group(nullptr);
            beta->set_group(nullptr);
            root->remove_child(*beta);
            beta.reset();
            group.reset();
        }
    });

    tree.dispatch_text_input(scene::TextInputEvent("b"));
    (void)tree.flush_post_layout_actions();
    CHECK(observed_index == 1);
    CHECK(beta == nullptr);
    CHECK(group == nullptr);
}

TEST_CASE(
    "radio group clears typeahead buffer when focus leaves the group",
    "[radio][keyboard][typeahead][focus]"
) {
    auto group = widget::RadioGroup::create();
    auto apple = widget::RadioButton::create("Apple", group);
    auto avocado = widget::RadioButton::create("Avocado", group);
    auto banana = widget::RadioButton::create("Banana", group);
    auto outside = widget::RadioButton::create("Outside");

    auto column = widget::Column::create();
    column->add(apple).add(avocado).add(banana).add(outside);

    scene::NanSceneTree tree;
    tree.set_root(column);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 240.0F)) >= 1);

    apple->select();
    tree.set_focus(apple.get());
    REQUIRE(tree.focused_node() == apple.get());

    // Intra-group focus transition preserves buffer for multi-character prefix matching.
    tree.dispatch_text_input(scene::TextInputEvent("a"));
    REQUIRE(tree.flush_post_layout_actions());
    CHECK(tree.focused_node() == avocado.get());
    CHECK(group->typeahead_buffer() == "a");

    // Moving focus outside the radio group resets the typeahead buffer immediately.
    tree.set_focus(outside.get());
    CHECK(tree.focused_node() == outside.get());
    CHECK(group->typeahead_buffer().empty());

    // Returning focus starts a fresh prefix instead of appending to stale text.
    tree.set_focus(apple.get());
    tree.dispatch_text_input(scene::TextInputEvent("b"));
    REQUIRE(tree.flush_post_layout_actions());
    CHECK(tree.focused_node() == banana.get());
    CHECK(group->typeahead_buffer() == "b");
}

TEST_CASE(
    "radio set_checked and set_group synchronize mutual exclusion with RadioGroup",
    "[radio][group][checked]"
) {
    SECTION(
        "initializing first radio with set_checked(true) then selecting second unchecks first"
    ) {
        auto group = widget::RadioGroup::create();
        auto a = widget::RadioButton::create("A", group);
        auto b = widget::RadioButton::create("B", group);

        int selection_events = 0;
        int change_events = 0;
        auto sub = group->selection_changed().subscribe([&](int) { ++selection_events; });
        a->set_on_change([&](bool) { ++change_events; });

        // Programmatic initialization stays silent but must register as the group's selected item.
        a->set_checked(true);
        CHECK(a->checked());
        CHECK_FALSE(b->checked());
        CHECK(group->selected() == a.get());
        CHECK(group->selected_index() == 0);
        CHECK(selection_events == 0);
        CHECK(change_events == 0);

        // User selecting the second radio must uncheck the first (never double-checked).
        b->select();
        CHECK_FALSE(a->checked());
        CHECK(b->checked());
        CHECK(group->selected() == b.get());
        CHECK(group->selected_index() == 1);
        CHECK(selection_events == 1);

        // Programmatic set_checked(true) on another member also enforces mutual exclusion silently.
        a->set_checked(true);
        CHECK(a->checked());
        CHECK_FALSE(b->checked());
        CHECK(group->selected() == a.get());
        CHECK(selection_events == 1);

        // Programmatic set_checked(false) clears group selection.
        a->set_checked(false);
        CHECK_FALSE(a->checked());
        CHECK(group->selected() == nullptr);
        CHECK(group->selected_index() == -1);
    }

    SECTION("joining a group with a pre-checked radio adopts or enforces mutual exclusion") {
        auto group = widget::RadioGroup::create();
        auto a = widget::RadioButton::create("A");
        auto b = widget::RadioButton::create("B");
        a->set_checked(true);
        b->set_checked(true);

        // Empty group adopts the pre-checked member.
        a->set_group(group);
        CHECK(a->checked());
        CHECK(group->selected() == a.get());

        // Group already has a selected member: incoming pre-checked radio is unchecked to keep
        // single-selection invariant intact.
        b->set_group(group);
        CHECK(a->checked());
        CHECK_FALSE(b->checked());
        CHECK(group->selected() == a.get());

        // Selecting b now cleanly transfers selection from a to b.
        b->select();
        CHECK_FALSE(a->checked());
        CHECK(b->checked());
        CHECK(group->selected() == b.get());
    }
}
