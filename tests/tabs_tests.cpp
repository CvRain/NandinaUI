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

#include <memory>
#include <string>
#include <vector>

using namespace nandina;

namespace
{
    class RecordingDevice final: public render::IRenderDevice {
    public:
        int rounded_rects = 0;
        int text_calls = 0;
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
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {
            ++text_calls;
        }
    };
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
