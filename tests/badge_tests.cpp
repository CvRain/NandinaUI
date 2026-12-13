#include "theme_test_support.hpp"
//
// Theme / Badge tests.
//

#include <nandina/foundation/contrast.hpp>
#include <nandina/render/render_device.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/build_context.hpp>
#include <nandina/widget/controls.hpp>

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
        int text_calls = 0;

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

TEST_CASE("badge style resolves pill tokens from the recipe", "[badge][theme]") {
    auto design = theme::default_design_system();
    design.tokens.spacing.sm = 9.0F;

    const auto style = theme::resolve_badge(design, theme::ColorAppearance::light);

    REQUIRE(
        style.container.fill.oklch().light == Catch::Approx(design.light.secondary.oklch().light)
    );
    REQUIRE(
        style.label.color.oklch().light
        == Catch::Approx(design.light.secondary_foreground.oklch().light)
    );
    REQUIRE(
        style.label.font_size
        == Catch::Approx(
            theme_test::role_px(design.tokens.typography.scale, theme::TypographyRole::label)
        )
    );
    REQUIRE(style.metrics.height == Catch::Approx(22.0F));
    REQUIRE(style.metrics.padding_x == Catch::Approx(9.0F));
    // pill 全圆角容器。
    REQUIRE(style.container.radius == Catch::Approx(design.tokens.radius.full));
}

TEST_CASE("badge resolves light and dark surfaces from the same snapshot", "[badge][theme]") {
    const auto design = theme::default_design_system();
    const auto light = theme::resolve_badge(design, theme::ColorAppearance::light);
    const auto dark = theme::resolve_badge(design, theme::ColorAppearance::dark);

    REQUIRE(
        light.container.fill.oklch().light == Catch::Approx(design.light.secondary.oklch().light)
    );
    REQUIRE(
        dark.container.fill.oklch().light == Catch::Approx(design.dark.secondary.oklch().light)
    );
    REQUIRE(dark.container.fill.oklch().light < light.container.fill.oklch().light);
}

TEST_CASE("badge preserves positional rules and the two-argument resolver", "[badge][compat]") {
    using Resolver =
        theme::ResolvedBadgeStyle (*)(const theme::DesignSystem&, theme::ColorAppearance);
    Resolver resolve = &theme::resolve_badge;
    auto design = theme::default_design_system();
    design.components.badge.rules.push_back(
        theme::BadgeRecipeRule {theme::ThemeColor::token(theme::ColorToken::primary)}
    );
    const auto style = resolve(design, theme::ColorAppearance::dark);
    CHECK(style.container.fill == design.dark.primary);
    CHECK(style.label.color == design.dark.secondary_foreground);
    CHECK(style.container.border_width == 0.0F);
}

TEST_CASE("badge variants resolve semantic colors in both appearances", "[badge][tone][theme]") {
    using theme::BadgeTone;
    using theme::BadgeTreatment;
    auto design = theme::default_design_system();
    // 打散默认同色的角色，防止错误的 token 引用被内置配色掩盖。
    for (auto* palette: {&design.light, &design.dark}) {
        palette->info = theme::nan_color(0.54F, 0.16F, 240.0F);
        palette->info_foreground = theme::nan_color(0.96F, 0.02F, 240.0F);
        palette->destructive = theme::nan_color(0.48F, 0.19F, 15.0F);
        palette->destructive_foreground = theme::nan_color(0.94F, 0.03F, 15.0F);
    }
    design.dark.info = theme::nan_color(0.78F, 0.13F, 240.0F);
    for (auto appearance: {theme::ColorAppearance::light, theme::ColorAppearance::dark}) {
        const auto& p = design.palette(appearance);
        const auto check =
            [&](BadgeTone tone, foundation::NanColor fill, foundation::NanColor label) {
                CAPTURE(appearance, tone);
                const auto filled = theme::resolve_badge(design, appearance, tone);
                CHECK(filled.container.fill == fill);
                CHECK(filled.label.color == label);
                CHECK(filled.container.border_width == 0.0F);
                const bool neutral = tone == BadgeTone::neutral;
                CHECK(filled.container.border == (neutral ? p.secondary.with_alpha(0.0F) : fill));

                const auto outlined =
                    theme::resolve_badge(design, appearance, tone, BadgeTreatment::outlined);
                CHECK(outlined.container.fill == p.secondary);
                CHECK(outlined.label.color == p.secondary_foreground);
                auto border = neutral ? p.border : fill;
                const bool adjust = appearance == theme::ColorAppearance::light
                    ? tone == BadgeTone::success || tone == BadgeTone::warning
                    : tone == BadgeTone::danger;
                if (adjust) {
                    auto expected = border.oklch();
                    expected.light = foundation::nan_lerp(
                        expected.light,
                        p.secondary_foreground.oklch().light,
                        0.5F
                    );
                    border = foundation::NanColor::from(expected);
                }
                CHECK(outlined.container.border == border);
                CHECK(outlined.container.border_width == design.tokens.border.thin);
            };
        check(BadgeTone::neutral, p.secondary, p.secondary_foreground);
        check(BadgeTone::primary, p.primary, p.primary_foreground);
        check(BadgeTone::danger, p.error, p.error_foreground);
        check(BadgeTone::success, p.success, p.success_foreground);
        check(BadgeTone::warning, p.warning, p.warning_foreground);
        check(BadgeTone::info, p.info, p.info_foreground);
    }
}

TEST_CASE("badge rules match both selectors and cascade by field", "[badge][tone][rules]") {
    using theme::BadgeTone;
    using theme::BadgeTreatment;
    auto design = theme::default_design_system();
    auto& rules = design.components.badge.rules;
    rules.push_back({.metrics_height = theme::ThemeScalar::literal(25.0F)});
    rules.push_back({
        .metrics_height = theme::ThemeScalar::literal(30.0F),
        .tone = BadgeTone::danger,
    });
    rules.push_back({
        .container_radius = theme::ThemeScalar::literal(6.0F),
        .metrics_height = theme::ThemeScalar::literal(35.0F),
        .tone = BadgeTone::danger,
        .treatment = BadgeTreatment::outlined,
    });
    const auto style = [&](BadgeTone tone, BadgeTreatment treatment) {
        return theme::resolve_badge(design, theme::ColorAppearance::light, tone, treatment);
    };
    CHECK(style(BadgeTone::success, BadgeTreatment::outlined).metrics.height == 25.0F);
    CHECK(style(BadgeTone::danger, BadgeTreatment::filled).metrics.height == 30.0F);
    const auto both = style(BadgeTone::danger, BadgeTreatment::outlined);
    CHECK(both.metrics.height == 35.0F);
    CHECK(both.container.radius == 6.0F);
    CHECK(both.container.border == design.light.error);
    rules.push_back({
        .container_border = theme::ThemeColor::token(theme::ColorToken::warning),
        .tone = BadgeTone::success,
        .treatment = BadgeTreatment::outlined,
    });
    CHECK(
        style(BadgeTone::success, BadgeTreatment::outlined).container.border == design.light.warning
    );
}

TEST_CASE(
    "badge variant changes respect theme metrics and re-resolve overrides",
    "[badge][tone][switch]"
) {
    auto design = theme::default_design_system();
    design.components.badge.rules.push_back({
        .metrics_min_height = theme::ThemeScalar::literal(42.0F),
        .tone = theme::BadgeTone::success,
        .treatment = theme::BadgeTreatment::outlined,
    });
    theme_test::Manager themes;
    themes.apply(std::make_shared<const theme::DesignSystem>(design));
    auto badge = widget::Badge::create("Done");
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(badge);
    CHECK(badge->tone() == theme::BadgeTone::neutral);
    CHECK(badge->treatment() == theme::BadgeTreatment::filled);
    badge->set_override({.label_color = theme::ThemeColor::token(theme::ColorToken::foreground)});
    const auto bounds = foundation::NanSize(280.0F, 48.0F);
    REQUIRE(tree.layout_root(bounds) >= 1);
    badge->clear_dirty(scene::DirtyFlags::paint);
    badge->set_tone(theme::BadgeTone::success);
    CHECK(badge->is_dirty(scene::DirtyFlags::paint));
    CHECK_FALSE(badge->layout_dirty());
    badge->clear_dirty(scene::DirtyFlags::paint);
    badge->set_tone(theme::BadgeTone::success);
    CHECK_FALSE(badge->is_dirty(scene::DirtyFlags::paint));
    CHECK(badge->resolved_style().container.fill == design.light.success);
    badge->set_treatment(theme::BadgeTreatment::outlined);
    CHECK(badge->layout_dirty());
    CHECK(badge->measure_layout(foundation::NanLayoutConstraints::loose()).get_height() == 42.0F);
    CHECK(badge->resolved_style().container.border.oklch().hue == design.light.success.oklch().hue);
    themes.set_preference(theme::ThemePreference::dark);
    const auto dark = badge->resolved_style();
    CHECK(dark.container.border == design.dark.success);
    CHECK(dark.container.fill == design.dark.secondary);
    CHECK(dark.label.color == design.dark.foreground);
    badge->set_tone(theme::BadgeTone::neutral);
    CHECK(badge->measure_layout(foundation::NanLayoutConstraints::loose()).get_height() == 22.0F);
}

TEST_CASE("badge restores its own theme when the tree theme goes away", "[badge][tone][detach]") {
    auto fallback = theme::default_theme();
    fallback.palette.success = theme::nan_color(0.47F, 0.11F, 145.0F);
    fallback.tokens.spacing.sm = 11.0F;
    auto badge = widget::Badge::create("Done", fallback);
    badge->set_tone(theme::BadgeTone::success);
    badge->set_override({.label_color = theme::ThemeColor::token(theme::ColorToken::foreground)});

    auto design = theme::default_design_system();
    design.components.badge.rules.push_back({
        .metrics_min_height = theme::ThemeScalar::literal(65.0F),
        .tone = theme::BadgeTone::success,
    });
    theme_test::Manager themes;
    themes.apply(std::make_shared<const theme::DesignSystem>(design));
    themes.set_preference(theme::ThemePreference::dark);
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(badge);
    REQUIRE(badge->resolved_style().metrics.min_height == 65.0F);
    REQUIRE(badge->resolved_style().label.color == design.dark.foreground);

    SECTION("reparent into a tree without a manager") {
        tree.set_root(nullptr);
        scene::NanSceneTree plain;
        plain.set_root(badge);
        const auto style = badge->resolved_style();
        CHECK(style.metrics.min_height == 20.0F);
        CHECK(style.metrics.padding_x == fallback.tokens.spacing.sm);
        CHECK(style.container.fill == fallback.palette.success);
        CHECK(style.label.color == fallback.palette.foreground);
        CHECK(badge->theme_ref() == fallback);
        CHECK(
            badge->measure_layout(foundation::NanLayoutConstraints::loose()).get_height() == 22.0F
        );
    }
    SECTION("remove the manager in place") {
        REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 80.0F)) >= 1);
        tree.clear_theme_manager();
        CHECK(badge->layout_dirty());
        CHECK(badge->theme_ref() == fallback);
        CHECK(badge->resolved_style().metrics.min_height == 20.0F);
    }
    SECTION("explicit theme wins after detaching") {
        auto explicit_theme = theme::default_theme();
        explicit_theme.palette.success = design.dark.warning;
        badge->set_theme(explicit_theme);
        tree.set_root(nullptr);
        CHECK(badge->theme_ref() == explicit_theme);
        CHECK(badge->resolved_style().container.fill == explicit_theme.palette.success);
    }
}

TEST_CASE("badge override invalidates layout only for metrics", "[badge][override][dirty]") {
    auto badge = widget::Badge::create("Done");
    scene::NanSceneTree tree;
    tree.set_root(badge);
    const foundation::NanSize bounds(280.0F, 80.0F);
    REQUIRE(tree.layout_root(bounds) >= 1);
    badge->clear_dirty(scene::DirtyFlags::paint);
    badge->set_override({.label_color = theme::ThemeColor::token(theme::ColorToken::primary)});
    CHECK(badge->is_dirty(scene::DirtyFlags::paint));
    CHECK_FALSE(badge->layout_dirty());
    CHECK(tree.layout_root(bounds) == 0);

    badge->set_override({.metrics_min_height = theme::ThemeScalar::literal(48.0F)});
    CHECK(badge->layout_dirty());
    CHECK(tree.layout_root(bounds) >= 1);
    badge->set_override({});
    CHECK(badge->layout_dirty());
    CHECK(badge->measure_layout(foundation::NanLayoutConstraints::loose()).get_height() == 22.0F);
}

TEST_CASE("badge and button builders forward their own variants", "[badge][tone][authoring]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    const auto badge = ui.make<widget::Badge>("Review")
                           .tone(theme::BadgeTone::warning)
                           .treatment(theme::BadgeTreatment::outlined)
                           .build();
    CHECK(badge->tone() == theme::BadgeTone::warning);
    CHECK(badge->treatment() == theme::BadgeTreatment::outlined);
    CHECK(
        badge->resolved_style().container.border.oklch().hue
        == themes.theme().palette.warning.oklch().hue
    );
    const auto button = ui.make<widget::Button>("Review")
                            .tone(theme::ButtonTone::danger)
                            .treatment(theme::ButtonTreatment::ghost)
                            .build();
    CHECK(button->tone() == theme::ButtonTone::danger);
    CHECK(button->treatment() == theme::ButtonTreatment::ghost);
}

TEST_CASE("badge override patches fields and survives a system apply", "[badge][override]") {
    reactive::Graph graph;
    theme_test::Manager themes;
    auto badge = widget::Badge::create("Beta");
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(badge);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    const float fill_light = badge->resolved_style().container.fill.oklch().light;

    badge->set_override(
        theme::BadgeRecipeRule {
            .container_fill = theme::ThemeColor::token(theme::ColorToken::primary),
            .label_color = theme::ThemeColor::token(theme::ColorToken::primary_foreground),
        }
    );
    const auto overridden = badge->resolved_style();
    REQUIRE(
        overridden.container.fill.oklch().light
        == Catch::Approx(themes.design_system().light.primary.oklch().light)
    );
    REQUIRE(
        overridden.label.color.oklch().light
        == Catch::Approx(themes.design_system().light.primary_foreground.oklch().light)
    );

    // 系统 apply 后 override 不冻结，仍跟随新快照重解析。
    auto design = theme::default_design_system();
    design.light.primary = theme::nan_color(0.50F, 0.20F, 30.0F);
    themes.apply(std::make_shared<const theme::DesignSystem>(std::move(design)));
    REQUIRE(badge->resolved_style().container.fill.oklch().light == Catch::Approx(0.50F));
    REQUIRE(badge->resolved_style().container.fill.oklch().light != Catch::Approx(fill_light));
}

TEST_CASE("badge measures text plus padding under tight constraints", "[badge][layout]") {
    auto badge = widget::Badge::create("New");
    scene::NanSceneTree tree;
    tree.set_root(badge);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    const float full_width = badge->width();
    REQUIRE(full_width > 0.0F);

    // 窄约束下文字裁剪，控件不超过约束。
    REQUIRE(tree.layout_root(foundation::NanSize(24.0F, 48.0F)) >= 1);
    REQUIRE(badge->width() <= 24.0F);

    // 固有高度：loose 测量 = 配方度量高度 22（layout_root 会按 tight 约束拉伸 root）。
    const auto loose_size = badge->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(loose_size.get_height() == Catch::Approx(22.0F));
}

TEST_CASE("badge override consumes metrics_min_height in measure", "[badge][layout]") {
    auto badge = widget::Badge::create("New");
    const auto before = badge->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(before.get_height() == Catch::Approx(22.0F));

    badge->set_override(
        theme::BadgeRecipeRule {
            .metrics_min_height = theme::ThemeScalar::literal(48.0F),
        }
    );
    // detached 同步尺寸与 on_measure() 必须一致，且紧约束仍能夹住 min_height。
    REQUIRE(badge->height() == Catch::Approx(48.0F));
    const auto after = badge->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(after.get_height() == Catch::Approx(48.0F));
    const auto clamped = badge->measure_layout(
        foundation::NanLayoutConstraints {
            .min_width = 0.0F,
            .max_width = 200.0F,
            .min_height = 0.0F,
            .max_height = 30.0F,
        }
    );
    REQUIRE(clamped.get_height() == Catch::Approx(30.0F));
}

TEST_CASE("badge exposes static text semantics", "[badge][semantics]") {
    auto badge = widget::Badge::create("Beta");
    scene::NanSceneTree tree;
    tree.set_root(badge);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* node = tree.semantics_tree().find(badge->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.role == semantics::Role::static_text);
    REQUIRE(node->properties.label == "Beta");

    badge->set_text("RC1");
    REQUIRE(tree.update_semantics());
    const auto* updated = tree.semantics_tree().find(badge->semantics_id());
    REQUIRE(updated != nullptr);
    REQUIRE(updated->properties.label == "RC1");
}

TEST_CASE("badge paints a rounded pill container plus text", "[badge][paint]") {
    auto badge = widget::Badge::create("New");
    scene::NanSceneTree tree;
    tree.set_root(badge);
    REQUIRE(tree.layout_root(foundation::NanSize(280.0F, 48.0F)) >= 1);

    RecordingDevice dev;
    tree.draw(dev);
    REQUIRE(dev.rounded_rects == 1);
    REQUIRE(dev.text_calls == 1);
}

TEST_CASE(
    "badge outlined recipe composites translucent fill over surface and respects base",
    "[badge][theme][contrast]"
) {
    auto design = theme::default_design_system();
    // Transparent outlined fill composites over light surface when checking outline contrast.
    design.components.badge.rules.push_back(
        theme::BadgeRecipeRule {
            .container_fill = theme::ThemeColor::transparent(theme::ColorToken::surface),
            .treatment = theme::BadgeTreatment::outlined,
        }
    );
    const auto style = theme::resolve_badge(
        design,
        theme::ColorAppearance::light,
        theme::BadgeTone::warning,
        theme::BadgeTreatment::outlined
    );
    const auto& surface = design.light.surface;
    CHECK(
        foundation::nan_contrast_ratio(style.container.border, surface)
        >= foundation::nan_contrast_aa_large_text
    );
}
