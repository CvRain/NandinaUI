#include "theme_test_support.hpp"
//
// Theme / Spinner tests.
//

#include <nandina/render/render_device.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/spinner.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>

using namespace nandina;

namespace
{
    class RecordingDevice final: public render::IRenderDevice {
    public:
        int rounded_rects = 0;
        int lines = 0;
        int circles = 0;
        foundation::NanColor last_line_color;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {}
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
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
            ++rounded_rects;
        }
        void draw_line(
            const foundation::NanPoint&,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor& color
        ) override {
            ++lines;
            last_line_color = color;
        }
        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
            ++circles;
        }
        void draw_text(
            std::string_view,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}
    };
} // namespace

TEST_CASE("spinner resolves its indicator token and metrics from the recipe", "[spinner][theme]") {
    const auto design = theme::default_design_system();
    const auto style = theme::resolve_spinner(
        design,
        theme::ColorAppearance::light,
        theme::SpinnerVisualState::normal
    );

    REQUIRE(style.indicator.oklch().light == Catch::Approx(design.light.primary.oklch().light));
    REQUIRE(style.metrics.diameter == Catch::Approx(16.0F));
    REQUIRE(style.metrics.thickness == Catch::Approx(2.0F));
    REQUIRE(style.metrics.arc_radians == Catch::Approx(4.712389F));
    REQUIRE(style.metrics.rotation_speed == Catch::Approx(4.0F));
}

TEST_CASE("spinner disabled state scales indicator alpha", "[spinner][theme]") {
    const auto design = theme::default_design_system();
    const auto normal = theme::resolve_spinner(
        design,
        theme::ColorAppearance::light,
        theme::SpinnerVisualState::normal
    );
    const auto disabled = theme::resolve_spinner(
        design,
        theme::ColorAppearance::light,
        theme::SpinnerVisualState::disabled
    );

    REQUIRE(
        disabled.indicator.alpha()
        == Catch::Approx(normal.indicator.alpha() * design.tokens.opacity.disabled)
    );
}

TEST_CASE("spinner measures a diameter square", "[spinner][layout]") {
    auto spinner = widget::Spinner::create();
    REQUIRE(spinner->resolved_style().metrics.diameter == Catch::Approx(16.0F));

    const auto loose = spinner->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(loose.get_width() == Catch::Approx(16.0F));
    REQUIRE(loose.get_height() == Catch::Approx(16.0F));

    const auto narrow = spinner->measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 8.0F,
            .max_height = 8.0F,
        }
    );
    REQUIRE(narrow.get_width() == Catch::Approx(8.0F));
    REQUIRE(narrow.get_height() == Catch::Approx(8.0F));
}

TEST_CASE("spinner advances rotation until disabled", "[spinner][animation]") {
    auto spinner = widget::Spinner::create();
    REQUIRE(spinner->rotation() == Catch::Approx(0.0F));

    spinner->on_process(0.5F);
    // 0.5 s * 4 rad/s.
    REQUIRE(spinner->rotation() == Catch::Approx(2.0F));
    spinner->on_process(0.25F);
    REQUIRE(spinner->rotation() == Catch::Approx(3.0F));

    spinner->set_disabled(true);
    REQUIRE(spinner->visual_state() == theme::SpinnerVisualState::disabled);
    spinner->on_process(1.0F);
    REQUIRE(spinner->rotation() == Catch::Approx(3.0F));
}

TEST_CASE("spinner exposes progress_bar semantics with its label", "[spinner][semantics]") {
    auto spinner = widget::Spinner::create();
    spinner->set_label("Loading");
    scene::NanSceneTree tree;
    tree.set_root(spinner);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* node = tree.semantics_tree().find(spinner->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.role == semantics::Role::progress_bar);
    REQUIRE(node->properties.label == "Loading");
    REQUIRE_FALSE(node->properties.state.disabled);

    spinner->set_disabled(true);
    REQUIRE(tree.update_semantics());
    const auto* disabled_node = tree.semantics_tree().find(spinner->semantics_id());
    REQUIRE(disabled_node != nullptr);
    REQUIRE(disabled_node->properties.state.disabled);
}

TEST_CASE("spinner override patches fields and survives a system apply", "[spinner][override]") {
    reactive::Graph graph;
    theme_test::Manager themes;
    auto spinner = widget::Spinner::create();
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(spinner);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    const float indicator_light = spinner->resolved_style().indicator.oklch().light;

    spinner->set_override(
        theme::SpinnerRecipeRule {
            .indicator = theme::ThemeColor::token(theme::ColorToken::error),
            .metrics_diameter = theme::ThemeScalar::literal(24.0F),
        }
    );
    const auto overridden = spinner->resolved_style();
    REQUIRE(
        overridden.indicator.oklch().light
        == Catch::Approx(themes.design_system().light.error.oklch().light)
    );
    REQUIRE(overridden.metrics.diameter == Catch::Approx(24.0F));

    // 系统 apply 后 override 不冻结，仍跟随新快照重解析。
    auto design = theme::default_design_system();
    design.light.error = theme::nan_color(0.60F, 0.20F, 20.0F);
    themes.apply(std::make_shared<const theme::DesignSystem>(std::move(design)));
    REQUIRE(spinner->resolved_style().indicator.oklch().light == Catch::Approx(0.60F));
    REQUIRE(spinner->resolved_style().indicator.oklch().light != Catch::Approx(indicator_light));
}

TEST_CASE("spinner re-resolves its indicator on a theme switch", "[spinner][theme]") {
    reactive::Graph graph;
    theme_test::Manager themes;
    auto spinner = widget::Spinner::create();
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(spinner);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    REQUIRE(
        spinner->resolved_style().indicator.oklch().light
        == Catch::Approx(themes.design_system().light.primary.oklch().light)
    );

    auto design = theme::default_design_system();
    design.light.primary = theme::nan_color(0.42F, 0.12F, 150.0F);
    themes.apply(std::make_shared<const theme::DesignSystem>(std::move(design)));
    REQUIRE(spinner->resolved_style().indicator.oklch().light == Catch::Approx(0.42F));
}

TEST_CASE("spinner paints an arc through the scene tree", "[spinner][paint]") {
    auto spinner = widget::Spinner::create();
    scene::NanSceneTree tree;
    tree.set_root(spinner);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    RecordingDevice dev;
    tree.draw(dev);
    // 默认弧长 4.712 rad < 2π：走分段弧线路径，不画整环。
    REQUIRE(dev.lines >= 2);
    REQUIRE(dev.rounded_rects == 0);
    REQUIRE(dev.last_line_color.alpha() == Catch::Approx(1.0F));
}

TEST_CASE("BuildContext spinner carries an optional label", "[spinner][authoring]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};

    auto spinner = ui.make<widget::Spinner>("Busy").build();
    REQUIRE(spinner->label() == "Busy");

    auto unlabeled = ui.make<widget::Spinner>().build();
    REQUIRE(unlabeled->label().empty());
}

TEST_CASE("spinner is buildable through BuildContext", "[spinner][authoring]") {
    // ComponentTraits 是模板：不实例化就不会被编译。这里真实走一遍 ui.make<>，
    // 否则"Builder 支持"只是纸面存在（本会话新增的三个组件都只被 create() 覆盖过）。
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};

    auto spinner = ui.make<widget::Spinner>("加载中").build();
    REQUIRE(spinner != nullptr);
    REQUIRE(spinner->label() == "加载中");

    // 不带标签的默认路径也要可用。
    auto bare = ui.make<widget::Spinner>().build();
    REQUIRE(bare != nullptr);
    REQUIRE(bare->label().empty());
}

TEST_CASE(
    "spinner freezes rotation under reduced motion without dirtying layout or paint and resumes on full motion or detach",
    "[spinner][reduced-motion]"
) {
    theme_test::Manager themes;
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    auto spinner = widget::Spinner::create();
    tree.set_root(spinner);
    REQUIRE(tree.layout_root(foundation::NanSize(120.0F, 60.0F)) >= 1);
    REQUIRE_FALSE(spinner->layout_dirty());

    spinner->clear_dirty(scene::DirtyFlags::paint);
    tree.process(0.25F);
    REQUIRE(spinner->rotation() == Catch::Approx(1.0F));
    CHECK(spinner->is_dirty(scene::DirtyFlags::paint));

    // Motion-only toggle pauses rotation without marking layout or per-frame paint dirty.
    themes.set_motion_preference(theme::MotionPreference::reduced);
    CHECK_FALSE(spinner->layout_dirty());
    spinner->clear_dirty(scene::DirtyFlags::paint);
    tree.process(0.5F);
    CHECK(spinner->rotation() == Catch::Approx(1.0F));
    CHECK_FALSE(spinner->is_dirty(scene::DirtyFlags::paint));

    // Re-enabling motion resumes from the paused angle and marks paint dirty again.
    themes.set_motion_preference(theme::MotionPreference::full);
    CHECK_FALSE(spinner->layout_dirty());
    tree.process(0.25F);
    CHECK(spinner->rotation() == Catch::Approx(2.0F));
    CHECK(spinner->is_dirty(scene::DirtyFlags::paint));

    // Detach path 1: entering a reduced-motion tree starts frozen; clear_theme_manager() resumes.
    themes.set_motion_preference(theme::MotionPreference::reduced);
    auto second = widget::Spinner::create();
    tree.set_root(second);
    tree.process(0.5F);
    CHECK(second->rotation() == Catch::Approx(0.0F));

    tree.clear_theme_manager();
    tree.process(0.25F);
    CHECK(second->rotation() == Catch::Approx(1.0F));

    // Detach path 2: destroying the attached ThemeManager resets reduced-motion suppression.
    auto third = widget::Spinner::create();
    {
        theme_test::Manager scoped_themes;
        scoped_themes.set_motion_preference(theme::MotionPreference::reduced);
        tree.set_theme_manager(scoped_themes);
        tree.set_root(third);
        tree.process(0.5F);
        CHECK(third->rotation() == Catch::Approx(0.0F));
    }
    tree.process(0.25F);
    CHECK(third->rotation() == Catch::Approx(1.0F));

    // Detach path 3: moving the Spinner into an unmanaged NanSceneTree resets suppression.
    tree.set_theme_manager(themes);
    auto fourth = widget::Spinner::create();
    tree.set_root(fourth);
    tree.process(0.5F);
    CHECK(fourth->rotation() == Catch::Approx(0.0F));

    scene::NanSceneTree unmanaged_tree;
    tree.set_root(nullptr);
    unmanaged_tree.set_root(fourth);
    unmanaged_tree.process(0.25F);
    CHECK(fourth->rotation() == Catch::Approx(1.0F));
}
