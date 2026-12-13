#include "theme_test_support.hpp"
//
// Theme / Tabs tests.
//

#include <nandina/render/render_device.hpp>
#include <nandina/scene/animation_host.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/tabs.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace nandina;

namespace
{
    class RecordingDevice final: public render::IRenderDevice {
    public:
        int rounded_rects = 0;
        float indicator_x = 0.0F;
        float indicator_width = 0.0F;
        int text_calls = 0;
        int outlines = 0;
        float outline_width = 0.0F;
        std::vector<foundation::NanColor> text_colors;
        std::vector<float> text_x;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {}
        void draw_rect_outline(
            const foundation::NanRect& rect,
            float,
            const foundation::NanColor&
        ) override {
            outline_width = rect.get_width();
            ++outlines;
        }
        void draw_rounded_rect(
            const foundation::NanRect& rect,
            float,
            const foundation::NanColor&
        ) override {
            indicator_x = rect.get_left();
            indicator_width = rect.get_width();
            ++rounded_rects;
        }
        void draw_rounded_rect_outline(
            const foundation::NanRect&,
            float,
            float,
            const foundation::NanColor&
        ) override {
            ++outlines;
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
            const foundation::NanPoint& position,
            float,
            const foundation::NanColor& color
        ) override {
            text_x.push_back(position.get_x());
            text_colors.push_back(color);
            ++text_calls;
        }
    };

    class FocusParent final: public scene::NanControl {
    public:
        std::function<void()> on_leave;

        auto on_input(scene::InputEvent& event) -> bool override {
            if (event.type() == scene::EventType::focus_leave) {
                on_leave();
            }
            return false;
        }
    };

    void click_tab(scene::NanSceneTree& tree, const float x) {
        using Mouse = scene::MouseButtonEvent;
        const foundation::NanPoint point(x, 4.0F);
        tree.dispatch_mouse_button(Mouse(Mouse::Button::left, Mouse::Action::press, point));
        tree.dispatch_mouse_button(Mouse(Mouse::Button::left, Mouse::Action::release, point));
    }
} // namespace

TEST_CASE("tabs resolves label and indicator tokens", "[tabs][theme]") {
    auto design = theme::default_design_system();
    design.tokens.spacing.lg = 20.0F;

    const auto style =
        theme::resolve_tabs(design, theme::ColorAppearance::light, theme::TabsVisualState::normal);

    REQUIRE(
        style.label.color.oklch().light
        == Catch::Approx(design.light.muted_foreground.oklch().light)
    );
    REQUIRE(
        style.label_selected.color.oklch().light
        == Catch::Approx(design.light.foreground.oklch().light)
    );
    REQUIRE(style.indicator.oklch().light == Catch::Approx(design.light.primary.oklch().light));
    REQUIRE(style.indicator_thickness == Catch::Approx(2.0F));
    REQUIRE(style.metrics.gap == Catch::Approx(20.0F));
    REQUIRE(style.metrics.min_height == Catch::Approx(36.0F));
}

TEST_CASE("tabs disabled state scales label and indicator alpha", "[tabs][theme]") {
    const auto design = theme::default_design_system();
    const auto normal =
        theme::resolve_tabs(design, theme::ColorAppearance::light, theme::TabsVisualState::normal);
    const auto disabled = theme::resolve_tabs(
        design,
        theme::ColorAppearance::light,
        theme::TabsVisualState::disabled
    );

    const float expected = design.tokens.opacity.disabled;
    REQUIRE(disabled.label.color.alpha() == Catch::Approx(normal.label.color.alpha() * expected));
    REQUIRE(
        disabled.label_selected.color.alpha()
        == Catch::Approx(normal.label_selected.color.alpha() * expected)
    );
    REQUIRE(disabled.indicator.alpha() == Catch::Approx(normal.indicator.alpha() * expected));
}

TEST_CASE("tabs override survives a system apply", "[tabs][override]") {
    reactive::Graph graph;
    theme_test::Manager themes;
    auto tabs = widget::Tabs::create({"A", "B"});
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    tabs->set_override(
        theme::TabsRecipeRule {
            .label_selected_color = theme::ThemeColor::token(theme::ColorToken::error),
        }
    );
    REQUIRE(
        tabs->resolved_style().label_selected.color.oklch().light
        == Catch::Approx(themes.design_system().light.error.oklch().light)
    );

    auto design = theme::default_design_system();
    design.light.error = theme::nan_color(0.60F, 0.20F, 20.0F);
    themes.apply(std::make_shared<const theme::DesignSystem>(std::move(design)));
    REQUIRE(tabs->resolved_style().label_selected.color.oklch().light == Catch::Approx(0.60F));
}

TEST_CASE("tabs selects by index and clamps out-of-range", "[tabs][value]") {
    auto tabs = widget::Tabs::create({"A", "B", "C"});
    REQUIRE(tabs->selected_index() == 0);
    REQUIRE(tabs->selected_label() == "A");

    tabs->select(2);
    REQUIRE(tabs->selected_index() == 2);
    REQUIRE(tabs->selected_label() == "C");

    tabs->set_selected_index(99);
    REQUIRE(tabs->selected_index() == 2);
    tabs->set_selected_index(-1);
    REQUIRE(tabs->selected_index() == 0);
}

TEST_CASE("tabs indicator animation advances via the animation host", "[tabs][animation]") {
    // 不同长度的标签使指示条 x 与宽度都发生变化，从而同时注册两条轨道。
    auto tabs = widget::Tabs::create({"A", "BB", "CCC"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    tabs->select(1); // 触发下划线切换动画（注册到 AnimationHost）
    REQUIRE(tabs->selected_index() == 1);
    REQUIRE(tree.animation_host().active_count() == 2); // indicator_x + indicator_width

    {
        auto phase = tree.enter_phase(scene::FramePhase::animation);
        tree.advance_animations(0.5F); // 越过 medium_duration，动画结束
    }
    REQUIRE(tree.animation_host().active_count() == 0);
    REQUIRE(tabs->selected_index() == 1);
}

TEST_CASE("tabs indicator animation ignores focus hint visibility", "[tabs][animation][hint]") {
    auto tabs = widget::Tabs::create({"A", "BB", "CCC"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    tree.set_window_active(true);
    tree.set_focus(tabs.get());
    tree.record_input_modality(scene::InputModality::pointer);
    REQUIRE_FALSE(tree.should_show_focus_hint());

    // Selection feedback belongs to the component, not to hint visibility: a pointer-driven
    // selection must still animate the indicator through the animation host.
    tabs->select(1);
    REQUIRE(tree.animation_host().active_count() == 2);
}

TEST_CASE("tabs arrow keys navigate with wrap-around", "[tabs][keyboard]") {
    auto tabs = widget::Tabs::create({"A", "B", "C"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    tree.set_focus(tabs.get());

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    ); // right
    REQUIRE(tabs->selected_index() == 1);

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    ); // right (wrap)
    REQUIRE(tabs->selected_index() == 2);

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    ); // right (wrap)
    REQUIRE(tabs->selected_index() == 0);

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::left, scene::KeyEvent::Action::press)
    ); // left
    REQUIRE(tabs->selected_index() == 2);
}

TEST_CASE("tabs renumbers the set when labels change", "[tabs][semantics][collection]") {
    auto tabs = widget::Tabs::create({"One", "Two"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.update_semantics());
    const auto& roots = tree.semantics_tree().roots;
    REQUIRE(roots.size() == 1);
    REQUIRE(roots.front().children.size() == 2);
    CHECK(roots.front().children[1].properties.collection == semantics::CollectionInfo {0, 2, 2});

    tabs->set_labels({"Only"});
    REQUIRE(tree.update_semantics());
    REQUIRE(roots.front().children.size() == 1);
    CHECK(roots.front().children[0].properties.collection == semantics::CollectionInfo {0, 1, 1});
}

TEST_CASE("tabs exposes tab_list root and per-tab child semantics", "[tabs][semantics]") {
    auto tabs = widget::Tabs::create({"General", "Appearance"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* node = tree.semantics_tree().find(tabs->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.role == semantics::Role::tab_list);
    REQUIRE(node->properties.label == "General");
    REQUIRE_FALSE(node->properties.state.selected.has_value());
    REQUIRE(node->children.size() == 2);
    CHECK(node->children[0].properties.role == semantics::Role::tab);
    CHECK(node->children[0].properties.label == "General");
    CHECK(node->children[0].properties.state.selected == true);
    CHECK(semantics::supports(node->children[0].properties.actions, semantics::Action::activate));
    CHECK(node->children[1].properties.role == semantics::Role::tab);
    CHECK(node->children[1].properties.label == "Appearance");
    CHECK(node->children[1].properties.state.selected == false);
    CHECK(node->children[0].bounds.get_width() > 0.0F);
    CHECK(node->children[1].bounds.get_left() > node->children[0].bounds.get_left());

    // Pointer hit-testing must continue targeting Tabs directly (child semantic nodes pass through).
    const auto hit_point = foundation::NanPoint(
        node->children[1].bounds.get_left() + 2.0F,
        node->children[1].bounds.get_top() + 4.0F
    );
    CHECK(tree.hit_test(hit_point) == tabs.get());

    // Activating a child Role::tab node selects that tab and updates both root and child states.
    const auto second_tab_id = node->children[1].id;
    REQUIRE(tree.perform_semantics_action(second_tab_id, {semantics::Action::activate}));
    CHECK(tabs->selected_index() == 1);
    REQUIRE(tree.update_semantics());
    const auto* updated = tree.semantics_tree().find(tabs->semantics_id());
    REQUIRE(updated != nullptr);
    REQUIRE(updated->properties.label == "Appearance");
    REQUIRE(updated->children.size() == 2);
    CHECK(updated->children[0].properties.state.selected == false);
    CHECK(updated->children[1].properties.state.selected == true);

    // Focus reflects on the selected tab child only while Tabs is focused.
    tree.set_focus(tabs.get());
    REQUIRE(tree.update_semantics());
    updated = tree.semantics_tree().find(tabs->semantics_id());
    REQUIRE(updated != nullptr);
    CHECK_FALSE(updated->children[0].properties.state.focused);
    CHECK(updated->children[1].properties.state.focused);

    // Disabling Tabs disables all child Role::tab nodes and blocks activation.
    const auto first_tab_id = updated->children[0].id;
    tabs->set_disabled(true);
    REQUIRE(tree.update_semantics());
    updated = tree.semantics_tree().find(tabs->semantics_id());
    REQUIRE(updated != nullptr);
    CHECK(updated->children[0].properties.state.disabled);
    CHECK(updated->children[0].properties.actions == semantics::Action::none);
    CHECK_FALSE(tree.perform_semantics_action(first_tab_id, {semantics::Action::activate}));
    tabs->set_disabled(false);
    REQUIRE(tree.update_semantics());

    // Owner-release safety when on_change removes/destroys Tabs during child tab activation.
    auto tag = std::make_shared<std::string>("tabs-safe");
    std::string observed;
    tabs->set_on_change([&, tag](const int index) {
        if (index == 0) {
            tree.set_root(nullptr);
            tabs.reset();
            observed = *tag;
        }
    });
    CHECK(tree.perform_semantics_action(first_tab_id, {semantics::Action::activate}));
    CHECK(tabs == nullptr);
    CHECK(observed == "tabs-safe");
}

TEST_CASE(
    "tabs executes semantics increment, decrement, set_value and clears actions when empty",
    "[tabs][semantics][action]"
) {
    auto tabs = widget::Tabs::create({"One", "Two", "Three"});
    std::vector<int> changes;
    tabs->set_on_change([&](const int idx) { changes.push_back(idx); });

    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* node = tree.semantics_tree().find(tabs->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(semantics::supports(node->properties.actions, semantics::Action::focus));
    CHECK(semantics::supports(node->properties.actions, semantics::Action::increment));
    CHECK(semantics::supports(node->properties.actions, semantics::Action::decrement));
    CHECK(semantics::supports(node->properties.actions, semantics::Action::set_value));

    CHECK(tree.perform_semantics_action(tabs->semantics_id(), {semantics::Action::increment}));
    CHECK(tabs->selected_index() == 1);

    CHECK(tree.perform_semantics_action(tabs->semantics_id(), {semantics::Action::set_value, "2"}));
    CHECK(tabs->selected_index() == 2);

    CHECK(tree.perform_semantics_action(tabs->semantics_id(), {semantics::Action::decrement}));
    CHECK(tabs->selected_index() == 1);

    CHECK_FALSE(
        tree.perform_semantics_action(tabs->semantics_id(), {semantics::Action::set_value, "bad"})
    );
    CHECK(changes == std::vector<int> {1, 2, 1});

    tabs->set_disabled(true);
    CHECK_FALSE(
        tree.perform_semantics_action(tabs->semantics_id(), {semantics::Action::increment})
    );
    tabs->set_disabled(false);

    tree.set_focus(tabs.get());
    REQUIRE(tree.focused_node() == tabs.get());
    tabs->set_labels({});
    CHECK(tree.focused_node() == nullptr);
    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(tabs->semantics_id());
    REQUIRE(node != nullptr);
    CHECK_FALSE(node->properties.state.focusable);
    CHECK_FALSE(node->properties.state.focused);
    CHECK(node->properties.actions == semantics::Action::none);
}

TEST_CASE("tabs paints labels plus one indicator", "[tabs][paint]") {
    auto tabs = widget::Tabs::create({"A", "B", "C"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    RecordingDevice dev;
    tree.draw(dev);
    REQUIRE(dev.text_calls == 3);
    REQUIRE(dev.rounded_rects == 1); // 选中下划线
}

TEST_CASE("tabs draws container, pill, and indicator when configured", "[tabs][paint]") {
    auto tabs = widget::Tabs::create({"A", "B"});
    tabs->set_override(
        theme::TabsRecipeRule {
            .container_fill = theme::ThemeColor::token(theme::ColorToken::surface_variant),
            .container_radius = theme::ThemeScalar::literal(8.0F),
            .selected_background_fill = theme::ThemeColor::token(theme::ColorToken::surface),
            .selected_background_radius = theme::ThemeScalar::literal(6.0F),
            .metrics_padding_x = theme::ThemeScalar::literal(4.0F),
        }
    );
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    RecordingDevice dev;
    tree.draw(dev);
    REQUIRE(dev.text_calls == 2);
    REQUIRE(dev.rounded_rects == 3); // 容器 + 选中 pill + 下划线
}

TEST_CASE("tabs hint follows modality on the active item", "[tabs][focus][hint]") {
    auto tabs = widget::Tabs::create({"A", "B", "C"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    tree.set_window_active(true);
    tree.set_focus(tabs.get());
    REQUIRE(tree.focused_node() == tabs.get());
    REQUIRE(tree.should_show_focus_hint());
    REQUIRE(tabs->visual_state() == theme::TabsVisualState::focused);
    REQUIRE(tabs->resolved_style().focus.width > 0.0F);
    REQUIRE(tabs->resolved_style().focus.color.alpha() > 0.0F);
    // No interaction history: accepted default is a visible hint.
    RecordingDevice visible;
    tree.draw(visible);
    REQUIRE(visible.outlines == 1);

    tree.record_input_modality(scene::InputModality::pointer);
    RecordingDevice hidden;
    tree.draw(hidden);
    REQUIRE(hidden.outlines == 0);

    // Pointer-focusing the same node must not leave a stale ring.
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(20.0F, 20.0F)
        )
    );
    RecordingDevice still_hidden;
    tree.draw(still_hidden);
    REQUIRE(still_hidden.outlines == 0);

    tree.record_input_modality(scene::InputModality::keyboard);
    RecordingDevice again;
    tree.draw(again);
    REQUIRE(again.outlines == 1);
}

TEST_CASE("tabs default recipe keeps container and pill transparent", "[tabs][theme]") {
    const auto design = theme::default_design_system();
    const auto style =
        theme::resolve_tabs(design, theme::ColorAppearance::light, theme::TabsVisualState::normal);
    REQUIRE(style.container.fill.alpha() == Catch::Approx(0.0F));
    REQUIRE(style.selected_background.fill.alpha() == Catch::Approx(0.0F));
    REQUIRE(style.indicator.alpha() > 0.0F); // 默认下划线风格
}

TEST_CASE("BuildContext tabs synchronizes a selected-index signal", "[tabs][authoring]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto& selected = ui.signal<int>(0);
    auto tabs = ui.make<widget::Tabs>(selected, std::vector<std::string> {"A", "B", "C"}).build();

    REQUIRE(tabs->selected_index() == 0);
    tabs->select(2);
    REQUIRE(selected.peek() == 2);

    selected.set(1);
    REQUIRE(tabs->selected_index() == 1);
}

TEST_CASE("tabs home and end jump to the edges", "[tabs][keyboard]") {
    auto tabs = widget::Tabs::create({"A", "B", "C"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    tree.set_focus(tabs.get());

    // Home / End 由共享漫游设施提供。
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press)
    ); // end
    REQUIRE(tabs->selected_index() == 2);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::home, scene::KeyEvent::Action::press)
    ); // home
    REQUIRE(tabs->selected_index() == 0);
}

TEST_CASE("tabs typeahead jumps to a label", "[tabs][keyboard]") {
    auto tabs = widget::Tabs::create({"General", "Appearance", "Advanced"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(420.0F, 48.0F)) >= 1);
    tree.set_focus(tabs.get());

    // 当前在 General(0)，按 a 跳到下一个 a 开头的标签。
    tree.dispatch_text_input(scene::TextInputEvent("a"));
    REQUIRE(tabs->selected_index() == 1);

    // 前缀累积：a + d 命中 Advanced。
    tree.dispatch_text_input(scene::TextInputEvent("d"));
    REQUIRE(tabs->selected_index() == 2);
}

TEST_CASE("tabs rebuilt labels inherit text pipeline", "[tabs][text][pipeline]") {
    class SpyRenderer final: public text::ITextLayoutRenderer {
    public:
        int draws = 0;
        void draw(
            const text::TextLayoutResult&,
            render::DrawContext&,
            foundation::NanPoint,
            foundation::NanColor
        ) override {
            ++draws;
        }
    };

    SpyRenderer default_renderer;
    scene::NanSceneTree tree;
    tree.set_default_text_pipeline({
        .backend = &text::deterministic_text_layout_backend(),
        .renderer = &default_renderer,
    });

    auto tabs = widget::Tabs::create({"One", "Two"});
    tree.set_root(tabs);
    tabs->set_labels({"Alpha", "Beta", "Gamma"});
    REQUIRE(tree.layout_root(foundation::NanSize(420.0F, 48.0F)) >= 1);

    RecordingDevice device;
    tree.draw(device);
    CHECK(device.text_calls == 0);
    CHECK(default_renderer.draws == 3);

    SpyRenderer explicit_renderer;
    tabs->set_text_pipeline({
        .backend = &text::deterministic_text_layout_backend(),
        .renderer = &explicit_renderer,
    });
    tabs->set_labels({"First", "Second"});
    REQUIRE(tree.layout_root(foundation::NanSize(420.0F, 48.0F)) >= 1);

    default_renderer.draws = 0;
    device.text_calls = 0;
    tree.draw(device);
    CHECK(device.text_calls == 0);
    CHECK(default_renderer.draws == 0);
    CHECK(explicit_renderer.draws == 2);
}

TEST_CASE("tabs partitions padding and gaps at shared semantic edges", "[tabs][hit]") {
    auto tabs = widget::Tabs::create({"A", "BBB"});
    tabs->set_override(
        theme::TabsRecipeRule {
            .metrics_gap = theme::ThemeScalar::literal(20.0F),
            .metrics_padding_x = theme::ThemeScalar::literal(6.0F),
        }
    );
    const auto natural = tabs->measure_layout(foundation::NanLayoutConstraints::loose());
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    RecordingDevice dev;
    tree.draw(dev);
    REQUIRE(dev.text_x.size() == 2);
    CHECK(dev.text_x.front() == Catch::Approx(6.0F));
    const float midpoint = dev.text_x.back() - 10.0F;
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(tabs->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->children.size() == 2);
    const auto first = node->children[0].bounds;
    const auto second = node->children[1].bounds;
    CHECK(first.get_left() == 0.0F);
    CHECK(first.get_right() == Catch::Approx(midpoint));
    CHECK(second.get_left() == first.get_right());
    CHECK(second.get_right() == Catch::Approx(natural.get_width()));
    CHECK(second.get_height() == tabs->height());

    click_tab(tree, second.get_left());
    CHECK(tabs->selected_index() == 1);
    click_tab(tree, second.get_left() - 0.25F);
    CHECK(tabs->selected_index() == 0);
    click_tab(tree, second.get_right() - 1.0F);
    CHECK(tabs->selected_index() == 1);
    click_tab(tree, 1.0F);
    CHECK(tabs->selected_index() == 0);
    click_tab(tree, second.get_right() + 1.0F);
    CHECK(tabs->selected_index() == 0);
}

TEST_CASE("tabs rejects disabled user targets but permits silent sync", "[tabs][disabled][value]") {
    auto tabs = widget::Tabs::create({"One", "Two"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(tabs->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->children.size() == 2);
    const float second_x = node->children[1].bounds.get_left() + 1.0F;
    std::vector<int> changes;
    std::vector<int> events;
    tabs->set_on_change([&](int i) { changes.push_back(i); });
    auto sub = tabs->selection_changed().subscribe([&](int i) { events.push_back(i); });

    tabs->set_tab_disabled(1, true);
    click_tab(tree, second_x);
    CHECK(tabs->selected_index() == 0);
    tabs->select(1);
    tabs->select(99);
    CHECK(tabs->selected_index() == 0);
    tabs->set_selected_index(1);
    CHECK(tabs->selected_index() == 1);
    CHECK(changes.empty());
    CHECK(events.empty());
    CHECK(tree.animation_host().active_count() == 0);

    tabs->set_selected_index(0);
    tabs->set_tab_disabled(1, false);
    click_tab(tree, second_x);
    CHECK(changes == std::vector<int> {1});
    CHECK(events == changes);
}

TEST_CASE(
    "tabs builder forwards flags and replacement clears them",
    "[tabs][disabled][authoring]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto& selected = ui.signal<int>(0);
    auto tabs = ui.make<widget::Tabs>(selected, std::vector<std::string> {"A", "B"})
                    .tab_disabled(1, true)
                    .tab_disabled(0, true)
                    .tab_disabled(0, false)
                    .build();
    CHECK_FALSE(tabs->tab_disabled(0));
    CHECK(tabs->tab_disabled(1));
    tabs->set_tab_disabled(2, true);
    CHECK_FALSE(tabs->tab_disabled(2));
    tabs->select(1);
    CHECK(selected.peek() == 0);
    selected.set(1);
    CHECK(tabs->selected_index() == 1);
    tabs->set_disabled(true);
    CHECK_FALSE(tabs->tab_disabled(0));
    tabs->set_disabled(false);
    CHECK(tabs->tab_disabled(1));
    tabs->set_labels({"New A", "New B"});
    CHECK_FALSE(tabs->tab_disabled(1));
    CHECK(tabs->is_focusable());
    CHECK(tabs->selected_label() == "New B");
}

TEST_CASE("tabs roving skips disabled edges and matches", "[tabs][disabled][keyboard]") {
    auto tabs = widget::Tabs::create({"First", "Beta", "Apple", "Apricot", "Last"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(400.0F, 48.0F)) >= 1);
    tree.set_focus(tabs.get());
    std::vector<int> changes;
    tabs->set_on_change([&](int i) { changes.push_back(i); });
    tabs->set_tab_disabled(0, true);
    tabs->set_tab_disabled(2, true);
    tabs->set_tab_disabled(4, true);
    CHECK(tabs->selected_index() == 0);
    CHECK(tree.focused_node() == tabs.get());
    tree.dispatch_text_input(scene::TextInputEvent("f"));
    CHECK(changes.empty());

    using Key = foundation::LogicalKey;
    const auto press = [&](Key key) {
        tree.dispatch_key(scene::KeyEvent(key, scene::KeyEvent::Action::press));
    };
    press(Key::home);
    CHECK(tabs->selected_index() == 1);
    tree.dispatch_text_input(scene::TextInputEvent("a"));
    CHECK(tabs->selected_index() == 3);
    press(Key::right);
    press(Key::end);
    press(Key::left);
    press(Key::page_down);
    press(Key::page_up);
    CHECK(changes == std::vector<int> {1, 3, 1, 3, 1, 3, 1});
    tabs->set_tab_disabled(2, false);
    press(Key::right);
    CHECK(tabs->selected_index() == 2);
}

TEST_CASE(
    "tabs exposes disabled children and skips them in actions",
    "[tabs][disabled][semantics]"
) {
    using semantics::Action;
    auto tabs = widget::Tabs::create({"A", "B", "C"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    tree.set_focus(tabs.get());
    REQUIRE(tree.update_semantics());
    const auto id = tabs->semantics_id();
    std::vector<int> changes;
    tabs->set_on_change([&](int i) { changes.push_back(i); });
    tabs->set_tab_disabled(1, true);
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(id);
    REQUIRE(node != nullptr);
    REQUIRE(node->children.size() == 3);
    const auto middle = node->children[1].id;
    CHECK_FALSE(node->children[0].properties.state.disabled);
    CHECK(node->children[1].properties.state.disabled);
    CHECK(node->children[1].properties.actions == Action::none);
    CHECK_FALSE(tree.perform_semantics_action(middle, {Action::activate}));
    CHECK_FALSE(tree.perform_semantics_action(id, {Action::set_value, "1"}));
    CHECK(changes.empty());
    CHECK(tabs->selected_index() == 0);
    CHECK(tree.perform_semantics_action(id, {Action::increment}));
    CHECK(tabs->selected_index() == 2);
    CHECK(tree.perform_semantics_action(id, {Action::increment}));
    CHECK(tabs->selected_index() == 2);
    CHECK(tree.perform_semantics_action(id, {Action::decrement}));
    CHECK(changes == std::vector<int> {2, 0});
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::left, scene::KeyEvent::Action::press)
    );
    CHECK(tabs->selected_index() == 2);
    tabs->set_tab_disabled(1, false);
    CHECK(tree.perform_semantics_action(middle, {Action::activate}));
    CHECK(tabs->selected_index() == 1);
}

TEST_CASE(
    "tabs retains a disabled selection and releases focus when all disabled",
    "[tabs][disabled][focus]"
) {
    auto tabs = widget::Tabs::create({"A", "B"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    tree.set_window_active(true);
    tree.set_focus(tabs.get());
    std::vector<int> changes;
    tabs->set_on_change([&](int i) { changes.push_back(i); });
    tabs->set_tab_disabled(0, true);
    REQUIRE(tree.update_semantics());
    const auto id = tabs->semantics_id();
    const auto* node = tree.semantics_tree().find(id);
    REQUIRE(node != nullptr);
    REQUIRE(node->children.size() == 2);
    CHECK(node->properties.state.focused);
    CHECK(node->children[0].properties.state.selected == true);
    CHECK_FALSE(node->children[0].properties.state.focused);
    RecordingDevice dev;
    tree.draw(dev);
    CHECK(dev.outline_width >= tabs->width());

    tabs->set_tab_disabled(1, true);
    CHECK_FALSE(tabs->is_focusable());
    CHECK(tree.focused_node() == nullptr);
    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(id);
    REQUIRE(node != nullptr);
    CHECK(node->properties.state.disabled);
    CHECK_FALSE(node->properties.state.focusable);
    CHECK_FALSE(node->properties.state.focused);
    CHECK(node->properties.actions == semantics::Action::none);
    CHECK_FALSE(tree.perform_semantics_action(id, {semantics::Action::increment}));
    scene::KeyEvent right(foundation::LogicalKey::right, scene::KeyEvent::Action::press);
    CHECK_FALSE(tabs->on_input(right));
    CHECK(tabs->selected_index() == 0);
    CHECK(changes.empty());

    tabs->set_tab_disabled(1, false);
    CHECK(tree.focused_node() == nullptr);
    REQUIRE(tree.perform_semantics_action(id, {semantics::Action::focus}));
    tree.dispatch_key(right);
    CHECK(changes == std::vector<int> {1});
}

TEST_CASE("tabs applies disabled opacity once without moving labels", "[tabs][disabled][theme]") {
    auto custom = theme::default_theme();
    custom.tokens.opacity.disabled = 0.3F;
    auto tabs = widget::Tabs::create({"A", "B", "C"}, custom);
    const auto size = tabs->measure_layout(foundation::NanLayoutConstraints::loose());
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    RecordingDevice before;
    tree.draw(before);
    REQUIRE(before.text_colors.size() == 3);
    tabs->set_tab_disabled(0, true);
    tabs->set_tab_disabled(1, true);
    CHECK(tabs->measure_layout(foundation::NanLayoutConstraints::loose()) == size);
    RecordingDevice partial;
    tree.draw(partial);
    CHECK(partial.text_x == before.text_x);
    REQUIRE(partial.text_colors.size() == 3);
    CHECK(partial.text_colors[0].alpha() == Catch::Approx(before.text_colors[0].alpha() * 0.3F));
    CHECK(partial.text_colors[1].alpha() == Catch::Approx(before.text_colors[1].alpha() * 0.3F));
    CHECK(partial.text_colors[2].alpha() == before.text_colors[2].alpha());

    tabs->set_disabled(true);
    RecordingDevice whole;
    tree.draw(whole);
    REQUIRE(whole.text_colors.size() == 3);
    CHECK(whole.text_colors[0].alpha() == partial.text_colors[0].alpha());
    CHECK(whole.text_colors[1].alpha() == partial.text_colors[1].alpha());
    CHECK(whole.text_colors[2].alpha() == Catch::Approx(before.text_colors[2].alpha() * 0.3F));
}

TEST_CASE("tabs keeps cell edges aligned when selected typography changes", "[tabs][hit][layout]") {
    auto tabs = widget::Tabs::create({"Short", "Longer"});
    tabs->set_override(
        theme::TabsRecipeRule {
            .label_selected_font_size = theme::ThemeScalar::literal(24.0F),
        }
    );
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    const foundation::NanSize viewport(280.0F, 48.0F);
    REQUIRE(tree.layout_root(viewport) >= 1);
    tabs->set_selected_index(1);
    (void)tree.layout_root(viewport);
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(tabs->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->children.size() == 2);
    const float edge = node->children[1].bounds.get_left();
    RecordingDevice dev;
    tree.draw(dev);
    REQUIRE(dev.text_x.size() == 2);
    CHECK(edge == Catch::Approx(dev.text_x[1] - tabs->resolved_style().metrics.gap * 0.5F));
    click_tab(tree, edge - 1.0F);
    CHECK(tabs->selected_index() == 0);
}

TEST_CASE("tabs survives owner release on focus leave", "[tabs][focus][lifetime]") {
    scene::NanSceneTree tree;
    auto parent = std::make_shared<FocusParent>();
    auto tabs = widget::Tabs::create({"A", "B"});
    parent->add_child(tabs);
    tree.set_root(parent);
    tabs->set_selected_index(1);
    tree.set_focus(tabs.get());
    REQUIRE(tree.focused_node() == tabs.get());
    const std::weak_ptr<widget::Tabs> owner = tabs;
    parent->on_leave = [&] {
        tree.set_root(nullptr);
        tabs.reset();
        parent.reset();
    };

    SECTION("clear labels") {
        tabs->set_labels({});
    }
    SECTION("disable bar") {
        tabs->set_disabled(true);
    }
    SECTION("disable last tab") {
        tabs->set_tab_disabled(0, true);
        tabs->set_tab_disabled(1, true);
    }
    CHECK(tree.focused_node() == nullptr);
    CHECK(tabs == nullptr);
    CHECK(parent == nullptr);
    CHECK(owner.expired());
}

TEST_CASE("tabs commits empty labels before focus leave", "[tabs][focus][reentry]") {
    scene::NanSceneTree tree;
    auto parent = std::make_shared<FocusParent>();
    auto tabs = widget::Tabs::create({"A", "B"});
    parent->add_child(tabs);
    tree.set_root(parent);
    tabs->set_selected_index(1);
    tree.set_focus(tabs.get());
    parent->on_leave = [&] {
        CHECK(tabs->label_count() == 0);
        CHECK(tabs->selected_index() == 0);
        REQUIRE(tabs->child_count() == 0);
        tabs->set_override({.metrics_gap = theme::ThemeScalar::literal(32.0F)});
    };
    tabs->set_labels({});
    CHECK(tabs->resolved_style().metrics.gap == 32.0F);
}

TEST_CASE("tabs silent selection interrupts indicator motion", "[tabs][disabled][animation]") {
    auto tabs = widget::Tabs::create({"A", "BB", "CCC"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    tabs->set_tab_disabled(2, true);
    std::vector<int> changes;
    tabs->set_on_change([&](int index) { changes.push_back(index); });
    tabs->select(1);
    REQUIRE(tree.animation_host().active_count() == 2);
    tabs->set_selected_index(2);
    CHECK(tabs->selected_index() == 2);
    CHECK(tree.animation_host().active_count() == 0);
    CHECK(changes == std::vector<int> {1});
    {
        auto phase = tree.enter_phase(scene::FramePhase::animation);
        tree.advance_animations(0.1F);
    }
    RecordingDevice dev;
    tree.draw(dev);
    REQUIRE(dev.text_x.size() == 3);
    CHECK(dev.indicator_x == Catch::Approx(dev.text_x[2]));
    const auto size = tabs->measure_layout(foundation::NanLayoutConstraints::loose());
    CHECK(dev.indicator_width == Catch::Approx(size.get_width() - dev.text_x[2]));
}

TEST_CASE("tabs assigns translated semantic edge to the right tab", "[tabs][hit][translation]") {
    auto tabs = widget::Tabs::create({"A", "B"});
    scene::NanSceneTree tree;
    auto parent = std::make_shared<scene::NanControl>();
    parent->add_child(tabs);
    tree.set_root(parent);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    SECTION("translated bar") {
        tabs->set_position(foundation::NanPoint(100.16F, 0.0F));
    }
    SECTION("nested translations") {
        parent->set_position(foundation::NanPoint(100.16F, 0.0F));
        tabs->set_position(foundation::NanPoint(0.01F, 0.0F));
    }
    tabs->set_tab_disabled(0, true);
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(tabs->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->children.size() == 2);
    const float edge = node->children[1].bounds.get_left();
    click_tab(tree, std::nextafter(edge, 0.0F));
    CHECK(tabs->selected_index() == 0);
    click_tab(tree, edge);
    CHECK(tabs->selected_index() == 1);
}

TEST_CASE("tabs applies instance colors after disabled opacity", "[tabs][disabled][override]") {
    auto tabs = widget::Tabs::create({"A", "B", "C"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    tabs->set_tab_disabled(0, true);
    tabs->set_tab_disabled(1, true);
    tabs->set_override({
        .label_color = theme::ThemeColor::token(theme::ColorToken::error),
        .label_selected_color = theme::ThemeColor::token(theme::ColorToken::primary),
    });
    RecordingDevice partial;
    tree.draw(partial);
    REQUIRE(partial.text_colors.size() == 3);
    const auto style = tabs->resolved_style();
    CHECK(partial.text_colors[0].approx_equals(style.label_selected.color));
    CHECK(partial.text_colors[1].approx_equals(style.label.color));
    tabs->set_disabled(true);
    RecordingDevice whole;
    tree.draw(whole);
    REQUIRE(whole.text_colors.size() == 3);
    CHECK(whole.text_colors[0].approx_equals(partial.text_colors[0]));
    CHECK(whole.text_colors[1].approx_equals(partial.text_colors[1]));
    CHECK(whole.text_colors[2].approx_equals(style.label.color));
}

TEST_CASE("tabs keeps state recipe geometry in sync", "[tabs][layout][state]") {
    auto design = theme::default_design_system();
    design.components.tabs.rules.push_back({
        .state = theme::TabsVisualState::focused,
        .metrics_gap = theme::ThemeScalar::literal(56.0F),
    });
    SECTION("disabled padding") {
        design.components.tabs.rules.push_back({
            .state = theme::TabsVisualState::disabled,
            .metrics_padding_x = theme::ThemeScalar::literal(8.0F),
        });
    }
    SECTION("disabled font size") {
        design.components.tabs.rules.push_back({
            .state = theme::TabsVisualState::disabled,
            .label_font_size = theme::ThemeScalar::literal(24.0F),
        });
    }
    theme_test::Manager themes;
    themes.apply(std::make_shared<const theme::DesignSystem>(std::move(design)));
    auto tabs = widget::Tabs::create({"A", "B", "C"});
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(tabs);
    const foundation::NanSize viewport(280.0F, 48.0F);
    REQUIRE(tree.layout_root(viewport) >= 1);

    const auto check_edge = [&] {
        (void)tree.layout_root(viewport);
        REQUIRE(tree.update_semantics());
        const auto* node = tree.semantics_tree().find(tabs->semantics_id());
        REQUIRE(node != nullptr);
        REQUIRE(node->children.size() == 3);
        const float edge = node->children[1].bounds.get_left();
        RecordingDevice dev;
        tree.draw(dev);
        REQUIRE(dev.text_x.size() == 3);
        CHECK(edge == Catch::Approx(dev.text_x[1] - tabs->resolved_style().metrics.gap * 0.5F));
        return edge;
    };
    tree.set_focus(tabs.get());
    tabs->set_tab_disabled(0, true);
    REQUIRE(tabs->resolved_style().metrics.gap == 56.0F);
    const float edge = check_edge();
    click_tab(tree, edge + 1.0F);
    CHECK(tabs->selected_index() == 1);
    tabs->set_tab_disabled(1, true);
    tabs->set_tab_disabled(2, true);
    CHECK(tree.focused_node() == nullptr);
    check_edge();
    tabs->set_disabled(true);
    check_edge();
    tabs->set_disabled(false);
    check_edge();
}

TEST_CASE("tabs color-only state changes skip layout", "[tabs][layout][color]") {
    auto tabs = widget::Tabs::create({"A", "B"});
    scene::NanSceneTree tree;
    tree.set_root(tabs);
    const foundation::NanSize viewport(280.0F, 48.0F);
    REQUIRE(tree.layout_root(viewport) >= 1);
    tree.set_focus(tabs.get());
    CHECK_FALSE(tabs->layout_dirty());
    CHECK(tree.layout_root(viewport) == 0);
    tabs->set_disabled(true);
    CHECK_FALSE(tabs->layout_dirty());
    CHECK(tree.layout_root(viewport) == 0);

    // Disabled tabs still report collection pos_in_set/set_size cleanly.
    tabs->set_disabled(false);
    tabs->set_tab_disabled(1, true);
    REQUIRE(tree.update_semantics());
    const auto* root = tree.semantics_tree().find(tabs->semantics_id());
    REQUIRE(root != nullptr);
    REQUIRE(root->children.size() == 2);
    CHECK(root->children[0].properties.collection == semantics::CollectionInfo {0, 1, 2});
    CHECK(root->children[1].properties.collection == semantics::CollectionInfo {0, 2, 2});
    CHECK(root->children[1].properties.state.disabled);
}
