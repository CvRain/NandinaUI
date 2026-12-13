#include "theme_test_support.hpp"
//
// Theme / ProgressBar tests.
//

#include <nandina/render/render_device.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/progress_bar.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <memory>
#include <string>

using namespace nandina;

namespace
{
    class RecordingDevice final: public render::IRenderDevice {
    public:
        foundation::NanRect last_rect;
        int rounded_rects = 0;
        int rect_outlines = 0;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {}
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
            ++rect_outlines;
        }
        void draw_rounded_rect(
            const foundation::NanRect& rect,
            float,
            const foundation::NanColor&
        ) override {
            last_rect = rect;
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
            std::string_view,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}
    };

    auto draw_fill(scene::NanSceneTree& tree) -> foundation::NanRect {
        RecordingDevice device;
        tree.draw(device);
        REQUIRE(device.rounded_rects == 2);
        return device.last_rect;
    }
} // namespace

TEST_CASE("progress bar resolves track and fill tokens from the recipe", "[progress-bar][theme]") {
    auto design = theme::default_design_system();
    design.tokens.radius.full = 9999.0F;

    const auto style = theme::resolve_progress_bar(
        design,
        theme::ColorAppearance::light,
        theme::ProgressBarVisualState::normal
    );

    REQUIRE(
        style.track.fill.oklch().light == Catch::Approx(design.light.surface_variant.oklch().light)
    );
    REQUIRE(style.fill.fill.oklch().light == Catch::Approx(design.light.primary.oklch().light));
    REQUIRE(style.track.radius == Catch::Approx(9999.0F));
    REQUIRE(style.fill.radius == Catch::Approx(9999.0F));
    REQUIRE(style.metrics.height == Catch::Approx(8.0F));
    REQUIRE(style.metrics.preferred_width == Catch::Approx(240.0F));
}

TEST_CASE(
    "progress bar resolves light and dark surfaces from the same snapshot",
    "[progress-bar][theme]"
) {
    const auto design = theme::default_design_system();
    const auto light = theme::resolve_progress_bar(
        design,
        theme::ColorAppearance::light,
        theme::ProgressBarVisualState::normal
    );
    const auto dark = theme::resolve_progress_bar(
        design,
        theme::ColorAppearance::dark,
        theme::ProgressBarVisualState::normal
    );

    REQUIRE(
        light.track.fill.oklch().light == Catch::Approx(design.light.surface_variant.oklch().light)
    );
    REQUIRE(
        dark.track.fill.oklch().light == Catch::Approx(design.dark.surface_variant.oklch().light)
    );
    REQUIRE(dark.track.fill.oklch().light < light.track.fill.oklch().light);
}

TEST_CASE("progress bar disabled state scales track and fill alpha", "[progress-bar][theme]") {
    const auto design = theme::default_design_system();
    const auto normal = theme::resolve_progress_bar(
        design,
        theme::ColorAppearance::light,
        theme::ProgressBarVisualState::normal
    );
    const auto disabled = theme::resolve_progress_bar(
        design,
        theme::ColorAppearance::light,
        theme::ProgressBarVisualState::disabled
    );

    const float expected = design.tokens.opacity.disabled;
    REQUIRE(disabled.track.fill.alpha() == Catch::Approx(normal.track.fill.alpha() * expected));
    REQUIRE(disabled.fill.fill.alpha() == Catch::Approx(normal.fill.fill.alpha() * expected));
}

TEST_CASE(
    "progress bar override patches fields and survives a system apply",
    "[progress-bar][override]"
) {
    reactive::Graph graph;
    theme_test::Manager themes;
    auto bar = widget::ProgressBar::create(0.5F);
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(bar);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    const float fill_light = bar->resolved_style().fill.fill.oklch().light;

    bar->set_override(
        theme::ProgressBarRecipeRule {
            .fill_fill = theme::ThemeColor::token(theme::ColorToken::error),
            .metrics_height = theme::ThemeScalar::literal(12.0F),
        }
    );
    const auto overridden = bar->resolved_style();
    REQUIRE(
        overridden.fill.fill.oklch().light
        == Catch::Approx(themes.design_system().light.error.oklch().light)
    );
    REQUIRE(overridden.metrics.height == Catch::Approx(12.0F));

    // 系统 apply 后 override 不冻结，仍跟随新快照重解析。
    auto design = theme::default_design_system();
    design.light.error = theme::nan_color(0.60F, 0.20F, 20.0F);
    themes.apply(std::make_shared<const theme::DesignSystem>(std::move(design)));
    REQUIRE(bar->resolved_style().fill.fill.oklch().light == Catch::Approx(0.60F));
    REQUIRE(bar->resolved_style().fill.fill.oklch().light != Catch::Approx(fill_light));
}

TEST_CASE("progress bar clamps value into the unit interval", "[progress-bar][value]") {
    auto bar = widget::ProgressBar::create(0.25F);
    REQUIRE(bar->value() == Catch::Approx(0.25F));

    bar->set_value(1.5F);
    REQUIRE(bar->value() == Catch::Approx(1.0F));
    bar->set_value(-0.5F);
    REQUIRE(bar->value() == Catch::Approx(0.0F));
    bar->set_value(std::numeric_limits<float>::quiet_NaN());
    REQUIRE(bar->value() == Catch::Approx(0.0F));
}

TEST_CASE(
    "progress bar measures preferred width under loose and tight constraints",
    "[progress-bar][layout]"
) {
    auto bar = widget::ProgressBar::create(0.5F);

    // loose 测量：高度 = 配方厚度 8、宽度 = 配方首选 240。
    const auto loose = bar->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(loose.get_width() == Catch::Approx(240.0F));
    REQUIRE(loose.get_height() == Catch::Approx(8.0F));

    // 窄约束：宽度收缩到约束上限，厚度保持 8。
    const auto narrow = bar->measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 24.0F,
            .max_height = 48.0F,
        }
    );
    REQUIRE(narrow.get_width() == Catch::Approx(24.0F));
    REQUIRE(narrow.get_height() == Catch::Approx(8.0F));

    // 作为 root 时被窗口 tight 约束拉伸（宽度跟随窗口，厚度不再固定）。
    scene::NanSceneTree tree;
    tree.set_root(bar);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    REQUIRE(bar->width() == Catch::Approx(280.0F));
    REQUIRE(bar->height() == Catch::Approx(48.0F));
}

TEST_CASE(
    "progress bar exposes progress_bar semantics with percentage value",
    "[progress-bar][semantics]"
) {
    auto bar = widget::ProgressBar::create(0.42F);
    bar->set_label("Upload");
    scene::NanSceneTree tree;
    tree.set_root(bar);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* node = tree.semantics_tree().find(bar->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.role == semantics::Role::progress_bar);
    REQUIRE(node->properties.label == "Upload");
    REQUIRE(node->properties.value == "42%");

    bar->set_disabled(true);
    REQUIRE(tree.update_semantics());
    const auto* disabled_node = tree.semantics_tree().find(bar->semantics_id());
    REQUIRE(disabled_node != nullptr);
    REQUIRE(disabled_node->properties.state.disabled);
}

TEST_CASE("progress bar paints track plus a partial fill", "[progress-bar][paint]") {
    auto empty = widget::ProgressBar::create(0.0F);
    scene::NanSceneTree tree;
    tree.set_root(empty);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    RecordingDevice dev;
    tree.draw(dev);
    // 0%：只画轨道。
    REQUIRE(dev.rounded_rects == 1);

    auto half = widget::ProgressBar::create(0.5F);
    scene::NanSceneTree tree2;
    tree2.set_root(half);
    REQUIRE(tree2.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    RecordingDevice dev2;
    tree2.draw(dev2);
    // 50%：轨道 + 填充。
    REQUIRE(dev2.rounded_rects == 2);
}

TEST_CASE("progress bar paints track and fill borders from recipe rules", "[progress-bar][paint]") {
    auto bar = widget::ProgressBar::create(0.5F);
    scene::NanSceneTree tree;
    tree.set_root(bar);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    RecordingDevice default_dev;
    tree.draw(default_dev);
    REQUIRE(default_dev.rect_outlines == 0); // 默认边框宽为 0，不应有描边

    bar->set_override(
        theme::ProgressBarRecipeRule {
            .track_border = theme::ThemeColor::token(theme::ColorToken::border),
            .track_border_width = theme::ThemeScalar::literal(2.0F),
            .fill_border = theme::ThemeColor::token(theme::ColorToken::border),
            .fill_border_width = theme::ThemeScalar::literal(1.5F),
            .metrics_min_height = theme::ThemeScalar::literal(16.0F),
        }
    );
    REQUIRE(bar->resolved_style().track.border_width == Catch::Approx(2.0F));
    REQUIRE(bar->resolved_style().fill.border_width == Catch::Approx(1.5F));
    const auto measured = bar->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(measured.get_height() == Catch::Approx(16.0F));

    RecordingDevice border_dev;
    tree.draw(border_dev);
    REQUIRE(border_dev.rect_outlines == 2); // track + fill 两个边框都真正落到绘制

    bar->set_value(0.0F);
    RecordingDevice zero_dev;
    tree.draw(zero_dev);
    REQUIRE(zero_dev.rect_outlines == 1); // 0 进度只画轨道边框，不画退化的填充边框
}

TEST_CASE(
    "BuildContext progress bar binds a progress signal one-way",
    "[progress-bar][authoring]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto& progress = ui.signal<float>(0.25F);
    auto bar = ui.make<widget::ProgressBar>(progress).build();

    REQUIRE(bar->value() == Catch::Approx(0.25F));
    progress.set(0.75F);
    REQUIRE(bar->value() == Catch::Approx(0.75F));
}

TEST_CASE(
    "indeterminate progress follows the recipe over a round trip",
    "[progress-bar][animation][theme]"
) {
    auto bar = widget::ProgressBar::create(0.8F);
    CHECK_FALSE(bar->indeterminate());
    CHECK(bar->resolved_style().indeterminate_segment_fraction == Catch::Approx(0.3F));
    CHECK(bar->resolved_style().indeterminate_period == Catch::Approx(1.6F));

    bar->set_override({
        .indeterminate_segment_fraction = theme::ThemeScalar::literal(0.25F),
        .indeterminate_period = theme::ThemeScalar::literal(2.0F),
    });
    bar->set_indeterminate(true);
    scene::NanSceneTree tree;
    tree.set_root(bar);
    const foundation::NanSize viewport(200.0F, 8.0F);
    REQUIRE(tree.layout_root(viewport) >= 1);
    const auto initial = draw_fill(tree);
    CHECK(initial.get_left() == Catch::Approx(0.0F));
    CHECK(initial.get_width() == Catch::Approx(50.0F));
    tree.process(0.5F);
    CHECK(draw_fill(tree).get_left() == Catch::Approx(75.0F));
    bar->set_indeterminate(true);
    tree.process(0.5F);
    CHECK(draw_fill(tree).get_right() == Catch::Approx(200.0F));
    tree.process(0.25F);
    CHECK(draw_fill(tree).get_left() == Catch::Approx(112.5F));
    tree.process(4.75F);
    CHECK(draw_fill(tree) == initial);
    CHECK_FALSE(bar->layout_dirty());
    CHECK(tree.layout_root(viewport) == 0);
}

TEST_CASE(
    "indeterminate builder preserves bound progress without reporting a percentage",
    "[progress-bar][authoring][semantics]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto& progress = ui.signal<float>(0.25F);
    auto bar = ui.make<widget::ProgressBar>(progress).indeterminate(true).build();
    REQUIRE(bar->indeterminate());
    bar->set_label("Upload");
    scene::NanSceneTree tree;
    tree.set_root(bar);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 8.0F)) >= 1);
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(bar->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.label == "Upload");
    CHECK(node->properties.value.empty());
    bar->clear_dirty(scene::DirtyFlags::paint);
    progress.set(0.75F);
    CHECK(bar->value() == Catch::Approx(0.75F));
    CHECK_FALSE(bar->is_dirty(scene::DirtyFlags::paint));
    CHECK_FALSE(tree.update_semantics());
    CHECK(draw_fill(tree).get_width() == Catch::Approx(60.0F));

    bar->set_indeterminate(false);
    REQUIRE(tree.update_semantics());
    const auto* restored = tree.semantics_tree().find(bar->semantics_id());
    REQUIRE(restored != nullptr);
    CHECK(restored->properties.value == "75%");
    CHECK(draw_fill(tree).get_width() == Catch::Approx(150.0F));
}

TEST_CASE(
    "only visible enabled indeterminate progress requests frame paint",
    "[progress-bar][animation][lifecycle]"
) {
    auto bar = widget::ProgressBar::create();
    auto parent = widget::Column::create();
    parent->add(bar);
    scene::NanSceneTree tree;
    tree.set_root(parent);
    const auto requests_paint = [&] {
        bar->clear_dirty(scene::DirtyFlags::paint);
        tree.process(0.2F);
        return bar->is_dirty(scene::DirtyFlags::paint);
    };
    CHECK_FALSE(requests_paint());
    bar->set_indeterminate(true);
    CHECK(requests_paint());
    bar->set_disabled(true);
    CHECK_FALSE(requests_paint());
    bar->set_disabled(false);
    bar->set_visible(false);
    CHECK_FALSE(requests_paint());
    bar->set_visible(true);
    parent->set_visible(false);
    CHECK_FALSE(requests_paint());
    parent->set_visible(true);
    CHECK(requests_paint());
    bar->set_indeterminate(false);
    CHECK_FALSE(requests_paint());
    bar->set_indeterminate(true);
    tree.set_root(nullptr);
    bar->clear_dirty(scene::DirtyFlags::paint);
    bar->on_process(0.2F);
    CHECK_FALSE(bar->is_dirty(scene::DirtyFlags::paint));
}

TEST_CASE(
    "reduced motion centers indeterminate progress and preserves its phase",
    "[progress-bar][reduced-motion]"
) {
    theme_test::Manager themes;
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    auto bar = widget::ProgressBar::create();
    bar->set_indeterminate(true);
    tree.set_root(bar);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 8.0F)) >= 1);
    tree.process(0.2F);
    CHECK(draw_fill(tree).get_left() == Catch::Approx(35.0F));
    bar->clear_dirty(scene::DirtyFlags::paint);
    themes.set_motion_preference(theme::MotionPreference::reduced);
    CHECK(bar->is_dirty(scene::DirtyFlags::paint));
    CHECK_FALSE(bar->layout_dirty());
    CHECK(draw_fill(tree).get_left() == Catch::Approx(70.0F));
    bar->clear_dirty(scene::DirtyFlags::paint);
    tree.process(0.4F);
    CHECK_FALSE(bar->is_dirty(scene::DirtyFlags::paint));
    themes.set_motion_preference(theme::MotionPreference::full);
    CHECK(draw_fill(tree).get_left() == Catch::Approx(35.0F));
    tree.process(0.2F);
    CHECK(draw_fill(tree).get_left() == Catch::Approx(70.0F));

    themes.set_motion_preference(theme::MotionPreference::reduced);
    auto second = widget::ProgressBar::create();
    second->set_indeterminate(true);
    tree.set_root(second);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 8.0F)) >= 1);
    tree.process(0.4F);
    CHECK(draw_fill(tree).get_left() == Catch::Approx(70.0F));
    tree.clear_theme_manager();
    tree.process(0.2F);
    CHECK(draw_fill(tree).get_left() == Catch::Approx(35.0F));
}

TEST_CASE(
    "stationary indeterminate recipes avoid frame paint",
    "[progress-bar][animation][override]"
) {
    auto bar = widget::ProgressBar::create();
    bar->set_indeterminate(true);
    scene::NanSceneTree tree;
    tree.set_root(bar);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 8.0F)) >= 1);
    bar->set_override({.indeterminate_period = theme::ThemeScalar::literal(0.0F)});
    bar->clear_dirty(scene::DirtyFlags::paint);
    tree.process(0.2F);
    CHECK_FALSE(bar->is_dirty(scene::DirtyFlags::paint));
    CHECK(draw_fill(tree).get_left() == Catch::Approx(0.0F));
    bar->set_override({.indeterminate_segment_fraction = theme::ThemeScalar::literal(1.5F)});
    bar->clear_dirty(scene::DirtyFlags::paint);
    tree.process(0.2F);
    CHECK_FALSE(bar->is_dirty(scene::DirtyFlags::paint));
    CHECK(draw_fill(tree).get_width() == Catch::Approx(200.0F));

    bar->set_override(
        {.indeterminate_segment_fraction =
             theme::ThemeScalar::literal(std::numeric_limits<float>::quiet_NaN())}
    );
    bar->clear_dirty(scene::DirtyFlags::paint);
    tree.process(std::numeric_limits<float>::quiet_NaN());
    tree.process(-0.2F);
    CHECK_FALSE(bar->is_dirty(scene::DirtyFlags::paint));
    RecordingDevice nan_device;
    tree.draw(nan_device);
    CHECK(nan_device.rounded_rects == 1);
}
