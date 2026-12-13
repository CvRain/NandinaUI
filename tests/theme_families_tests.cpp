#include "theme_test_support.hpp"
//
// Built-in theme family tests.
//

#include <nandina/foundation/contrast.hpp>
#include <nandina/theme/builtin_themes.hpp>
#include <nandina/theme/theme_manager.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace nandina;

TEST_CASE("default theme families include butter fluent and material", "[theme][families]") {
    const auto families = theme::default_theme_families();
    REQUIRE(families.size() == 3);
    REQUIRE(families[0].name == "butter");
    REQUIRE(families[1].name == "fluent");
    REQUIRE(families[2].name == "material");
}

TEST_CASE("butter family compiles to a 2D flat warm paper design system", "[theme][families]") {
    const auto families = theme::default_theme_families();
    const auto design = theme::build_family_design_system(families[0]);

    // 2D 扁平纸卡风格 tokens：克制圆角 6/10/14、利落 1px 像素对齐描边。
    REQUIRE(design.tokens.radius.sm == Catch::Approx(6.0F));
    REQUIRE(design.tokens.radius.md == Catch::Approx(10.0F));
    REQUIRE(design.tokens.radius.lg == Catch::Approx(14.0F));
    REQUIRE(design.tokens.border.thin == Catch::Approx(1.0F));
    REQUIRE(design.tokens.border.medium == Catch::Approx(2.0F));

    // 扁平纸面层次：亮色下 popover >= card > surface > background；暗色下 muted/popover > card > surface > background。
    REQUIRE(design.light.card.oklch().light > design.light.background.oklch().light + 0.02F);
    REQUIRE(design.light.surface.oklch().light > design.light.background.oklch().light);
    REQUIRE(design.light.popover.oklch().light >= design.light.card.oklch().light);
    REQUIRE(design.dark.card.oklch().light > design.dark.background.oklch().light + 0.03F);
    REQUIRE(design.dark.muted.oklch().light > design.dark.card.oklch().light);
    REQUIRE(design.dark.border.alpha() < 1.0F);

    // 亮暗中性翻转：暗底更暗、暗文字更亮。
    REQUIRE(design.dark.background.oklch().light < design.light.background.oklch().light);
    REQUIRE(design.dark.foreground.oklch().light > design.light.foreground.oklch().light);

    // 品牌高光：亮色焦糖暖琥珀 + 暖白字（且对画布 ≥ 4.5:1 保证 link 可读）、暗色醇润黄油金 + 深炭字，并与 warning 区分。
    REQUIRE(design.dark.primary.oklch().light > design.light.primary.oklch().light);
    REQUIRE(design.light.primary_foreground.oklch().light > design.light.primary.oklch().light);
    REQUIRE(design.dark.primary_foreground.oklch().light < design.dark.primary.oklch().light);
    REQUIRE(
        foundation::nan_contrast_ratio(design.light.primary, design.light.background)
        >= foundation::nan_contrast_aa_text
    );
    REQUIRE(design.dark.primary != design.dark.warning);

    // 2D 扁平组件配方：outlined 按钮带纸卡底 + 统一 1px 细边，tonal 用柔和暖底配正文色，Badge 带细边，Dialog 用暖炭遮罩。
    const auto outlined = theme::resolve_button(
        design,
        theme::ColorAppearance::light,
        theme::ButtonTone::primary,
        theme::ButtonTreatment::outlined,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::normal
    );
    REQUIRE(outlined.container.fill == design.light.card);
    REQUIRE(outlined.container.border_width == Catch::Approx(1.0F));

    const auto tonal = theme::resolve_button(
        design,
        theme::ColorAppearance::light,
        theme::ButtonTone::primary,
        theme::ButtonTreatment::tonal,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::normal
    );
    REQUIRE(tonal.container.border_width == Catch::Approx(1.0F));
    REQUIRE(
        foundation::nan_contrast_ratio(tonal.label.color, tonal.container.fill)
        >= foundation::nan_contrast_aa_text
    );

    const auto badge = theme::resolve_badge(design, theme::ColorAppearance::light);
    REQUIRE(badge.container.border_width == Catch::Approx(1.0F));
    REQUIRE(badge.container.border.alpha() > 0.0F);

    const auto dialog = theme::resolve_dialog(design, theme::ColorAppearance::light);
    REQUIRE(dialog.panel.fill == design.light.popover);
    REQUIRE(dialog.scrim.alpha() > 0.3F);
}

TEST_CASE(
    "every built-in family keeps AA text contrast in both appearances",
    "[theme][families][contrast]"
) {
    for (const auto& family: theme::default_theme_families()) {
        CAPTURE(family.name);
        const auto design = theme::build_family_design_system(family);

        const auto require_aa = [](const theme::NanColorScheme& scheme) {
            REQUIRE(
                foundation::nan_contrast_ratio(scheme.primary, scheme.primary_foreground)
                >= foundation::nan_contrast_aa_text
            );
            REQUIRE(
                foundation::nan_contrast_ratio(scheme.surface, scheme.surface_foreground)
                >= foundation::nan_contrast_aa_text
            );
            REQUIRE(
                foundation::nan_contrast_ratio(scheme.background, scheme.foreground)
                >= foundation::nan_contrast_aa_text
            );
        };
        require_aa(design.light);
        require_aa(design.dark);
    }
}

TEST_CASE(
    "fluent family compiles to a flat blue design system with flipped on-brand",
    "[theme][families]"
) {
    const auto families = theme::default_theme_families();
    const auto design = theme::build_family_design_system(families[1]);

    // Fluent 锐角：圆角 4/8/12。
    REQUIRE(design.tokens.radius.sm == Catch::Approx(4.0F));
    REQUIRE(design.tokens.radius.md == Catch::Approx(8.0F));
    REQUIRE(design.tokens.radius.lg == Catch::Approx(12.0F));

    // 蓝色 accent 亮暗翻转：暗色品牌更亮。
    REQUIRE(design.dark.primary.oklch().light > design.light.primary.oklch().light);
    // on-primary 随外观翻转：亮色 accent 配浅字，暗色 accent 配深字。
    REQUIRE(design.light.primary_foreground.oklch().light > design.light.primary.oklch().light);
    REQUIRE(design.dark.primary_foreground.oklch().light < design.dark.primary.oklch().light);
}

TEST_CASE("material family compiles to a rounded purple design system", "[theme][families]") {
    const auto families = theme::default_theme_families();
    const auto design = theme::build_family_design_system(families[2]);

    // Material 圆角：圆角 8/12/16。
    REQUIRE(design.tokens.radius.sm == Catch::Approx(8.0F));
    REQUIRE(design.tokens.radius.md == Catch::Approx(12.0F));
    REQUIRE(design.tokens.radius.lg == Catch::Approx(16.0F));

    REQUIRE(design.dark.primary.oklch().light > design.light.primary.oklch().light);
    REQUIRE(design.light.primary_foreground.oklch().light > design.light.primary.oklch().light);
    REQUIRE(design.dark.primary_foreground.oklch().light < design.dark.primary.oklch().light);

    // 精确对齐 M3 baseline 语义色（skill 文档 color-system.md）。
    REQUIRE(design.light.primary == foundation::NanColor::from_hex(0x6750A4));
    REQUIRE(design.dark.primary == foundation::NanColor::from_hex(0xD0BCFF));
    REQUIRE(design.dark.primary_foreground == foundation::NanColor::from_hex(0x381E72));
    REQUIRE(design.light.border == foundation::NanColor::from_hex(0x79747E));
    REQUIRE(design.dark.border == foundation::NanColor::from_hex(0x938F99));
    REQUIRE(design.light.surface_variant_foreground == foundation::NanColor::from_hex(0x49454F));
    REQUIRE(design.light.surface_variant == foundation::NanColor::from_hex(0xE7E0EC));
}

TEST_CASE(
    "all built-in theme families stay 2D flat without card drop shadows",
    "[theme][families][card]"
) {
    const auto families = theme::default_theme_families();
    const auto butter = theme::build_family_design_system(families[0]);
    const auto fluent = theme::build_family_design_system(families[1]);
    const auto material = theme::build_family_design_system(families[2]);
    const auto default_system = theme::default_design_system();

    for (const auto* system: {&default_system, &butter, &fluent, &material}) {
        const auto light_card = theme::resolve_card(*system, theme::ColorAppearance::light);
        const auto dark_card = theme::resolve_card(*system, theme::ColorAppearance::dark);
        REQUIRE(light_card.shadow.spread == Catch::Approx(0.0F));
        REQUIRE(light_card.shadow.color.alpha() == Catch::Approx(0.0F));
        REQUIRE(dark_card.shadow.spread == Catch::Approx(0.0F));
        REQUIRE(dark_card.shadow.color.alpha() == Catch::Approx(0.0F));
    }
}

TEST_CASE(
    "register_theme_family activates a full snapshot and flips appearance",
    "[theme][families]"
) {
    theme_test::Manager themes;
    theme::register_default_theme_families(themes);
    REQUIRE(themes.contains_family("butter"));

    REQUIRE(themes.activate_family("butter"));
    REQUIRE(themes.active_family() == "butter");

    const float light_primary = themes.design_system().light.primary.oklch().light;

    themes.set_preference(theme::ThemePreference::dark);
    REQUIRE(themes.appearance() == theme::ColorAppearance::dark);
    REQUIRE(themes.active_family() == "butter"); // 族不变，仅翻转外观
    REQUIRE(themes.design_system().dark.primary.oklch().light > light_primary);
}

TEST_CASE("legacy named families coexist with full-snapshot families", "[theme][families]") {
    theme_test::Manager themes;
    auto light_theme = theme::default_theme();
    auto dark_theme = theme::default_theme();
    dark_theme.palette = theme::default_dark_palette();
    REQUIRE(themes.register_theme("legacy-light", light_theme));
    REQUIRE(themes.register_theme("legacy-dark", dark_theme));
    REQUIRE(themes.register_family("legacy", "legacy-light", "legacy-dark"));

    theme::register_default_theme_families(themes);
    REQUIRE(themes.activate_family("butter"));
    REQUIRE(themes.active_family() == "butter");

    REQUIRE(themes.activate_family("legacy"));
    REQUIRE(themes.active_family() == "legacy");
    themes.set_preference(theme::ThemePreference::dark);
    REQUIRE(themes.appearance() == theme::ColorAppearance::dark);
}
