// Theme contrast diagnostics: explicit profiles, shared compositor, scenario-scoped reports.
#include <nandina/foundation/composition.hpp>
#include <nandina/foundation/contrast.hpp>
#include <nandina/reactive/scope.hpp>
#include <nandina/theme/builtin_themes.hpp>
#include <nandina/theme/contrast_diagnostics.hpp>
#include <nandina/theme/design_system.hpp>
#include <nandina/theme/style_document.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/theme/theme_presentation.hpp>
#include <nandina/theme/theme_scheme.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace foundation = nandina::foundation;
namespace theme = nandina::theme;

namespace
{
    auto content_of(const theme::DesignSystem& system, theme::ColorAppearance appearance)
        -> theme::ThemeSchemeContent {
        return theme::ThemeSchemeContent::from(system, appearance);
    }

    auto literal(const foundation::NanColor& value) -> theme::ThemeColor {
        return theme::ThemeColor::literal(value);
    }

    auto rgb(const float red, const float green, const float blue, const float alpha = 1.0F)
        -> foundation::NanColor {
        return foundation::NanColor::from_rgb(red, green, blue, alpha);
    }
} // namespace

TEST_CASE(
    "default contrast profile passes default light and dark palettes",
    "[theme][contrast][diagnostics]"
) {
    const auto profile = theme::default_contrast_profile();
    CHECK(profile.rules.size() == 15);
    for (const auto appearance: {theme::ColorAppearance::light, theme::ColorAppearance::dark}) {
        const auto content = content_of(theme::default_design_system(), appearance);
        const auto diagnostics = theme::evaluate_contrast(content, appearance, profile);
        REQUIRE(diagnostics.size() == profile.rules.size());
        CHECK_FALSE(theme::has_required_contrast_failure(diagnostics));
        CHECK_FALSE(theme::has_insufficient_contrast_context(diagnostics));
        for (const auto& diagnostic: diagnostics) {
            CAPTURE(diagnostic.rule);
            CHECK(diagnostic.status == theme::ContrastStatus::passed);
            CHECK(diagnostic.measured_ratio.has_value());
            CHECK(diagnostic.effective_background.has_value());
            CHECK(diagnostic.effective_foreground.has_value());
        }
    }
}

TEST_CASE(
    "default contrast profile passes built-in families at their declared floors",
    "[theme][contrast][diagnostics]"
) {
    const auto profile = theme::default_contrast_profile();
    for (const auto& family: theme::default_theme_families()) {
        CAPTURE(family.name);
        const auto system = theme::build_family_design_system(family);
        for (const auto appearance: {theme::ColorAppearance::light, theme::ColorAppearance::dark}) {
            const auto content = content_of(system, appearance);
            const auto diagnostics = theme::evaluate_contrast(content, appearance, profile);
            CHECK_FALSE(theme::has_required_contrast_failure(diagnostics));
            CHECK_FALSE(theme::has_insufficient_contrast_context(diagnostics));
        }
    }
}

TEST_CASE(
    "failing required rules block while advisory rules only report",
    "[theme][contrast][diagnostics]"
) {
    const auto content = content_of(theme::default_design_system(), theme::ColorAppearance::light);
    theme::ContrastProfile profile {
        .rules = {
            {.name = "faded text",
             .foreground = literal(rgb(0.95F, 0.95F, 0.95F)),
             .background = {literal(rgb(1.0F, 1.0F, 1.0F))},
             .required_ratio = foundation::nan_contrast_aa_text,
             .required = true},
            {.name = "advisory hint",
             .foreground = literal(rgb(0.9F, 0.9F, 0.9F)),
             .background = {literal(rgb(1.0F, 1.0F, 1.0F))},
             .required_ratio = foundation::nan_contrast_aa_text,
             .required = false},
        },
    };
    const auto diagnostics =
        theme::evaluate_contrast(content, theme::ColorAppearance::light, profile);
    REQUIRE(diagnostics.size() == 2);
    CHECK(diagnostics[0].status == theme::ContrastStatus::failed);
    CHECK(diagnostics[0].required);
    CHECK(diagnostics[0].measured_ratio.value() < diagnostics[0].required_ratio);
    CHECK(diagnostics[0].message.find("below") != std::string::npos);
    CHECK(diagnostics[1].status == theme::ContrastStatus::failed);
    CHECK_FALSE(diagnostics[1].required);
    CHECK(theme::has_required_contrast_failure(diagnostics));
    // The blocking set only contains the required rule.
    CHECK(theme::has_required_contrast_failure({&diagnostics[0], 1}));
    CHECK_FALSE(theme::has_required_contrast_failure({&diagnostics[1], 1}));
    CHECK_FALSE(theme::has_insufficient_contrast_context(diagnostics));
}

TEST_CASE(
    "insufficient context is not reported as a measured failure",
    "[theme][contrast][diagnostics]"
) {
    const auto content = content_of(theme::default_design_system(), theme::ColorAppearance::light);
    theme::ContrastProfile profile {
        .rules = {
            {.name = "text over unknown host",
             .foreground = literal(rgb(1, 1, 1)),
             .background = {literal(rgb(0, 0, 0, 0.5F))},
             .required_ratio = foundation::nan_contrast_aa_text,
             .required = true},
        },
    };
    const auto diagnostics =
        theme::evaluate_contrast(content, theme::ColorAppearance::light, profile);
    REQUIRE(diagnostics.size() == 1);
    CHECK(diagnostics[0].status == theme::ContrastStatus::insufficient_context);
    CHECK_FALSE(diagnostics[0].measured_ratio.has_value());
    CHECK_FALSE(diagnostics[0].effective_background.has_value());
    CHECK_FALSE(diagnostics[0].message.empty());
    CHECK_FALSE(theme::has_required_contrast_failure(diagnostics));
    CHECK(theme::has_insufficient_contrast_context(diagnostics));

    // A rule without a usable threshold is also context-insufficient, not a pass.
    theme::ContrastProfile invalid {
        .rules = {
            {.name = "broken threshold",
             .foreground = literal(rgb(0, 0, 0)),
             .background = {literal(rgb(1, 1, 1))},
             .required_ratio = 0.0F},
        },
    };
    const auto invalid_diagnostics =
        theme::evaluate_contrast(content, theme::ColorAppearance::light, invalid);
    REQUIRE(invalid_diagnostics.size() == 1);
    CHECK(invalid_diagnostics[0].status == theme::ContrastStatus::insufficient_context);
}

TEST_CASE(
    "layered scenarios compose intermediate backgrounds before measuring",
    "[theme][contrast][diagnostics]"
) {
    const auto content = content_of(theme::default_design_system(), theme::ColorAppearance::light);
    theme::ContrastProfile profile {
        .rules = {
            {.name = "text over 50% scrim on dark panel",
             .foreground = literal(rgb(1, 1, 1)),
             .background = {literal(rgb(0, 0, 0, 0.5F)), literal(rgb(0.2F, 0.2F, 0.2F))},
             .required_ratio = foundation::nan_contrast_aa_text},
        },
    };
    const auto diagnostics =
        theme::evaluate_contrast(content, theme::ColorAppearance::light, profile);
    REQUIRE(diagnostics.size() == 1);
    CHECK(diagnostics[0].status == theme::ContrastStatus::passed);
    REQUIRE(diagnostics[0].measured_ratio.has_value());
    // Hand-computed: scrim over rgb(0.2) becomes rgb(0.1); white against it is ~17.49:1.
    CHECK(diagnostics[0].measured_ratio.value() == Catch::Approx(17.49F).margin(0.05F));
    REQUIRE(diagnostics[0].effective_background.has_value());
    CHECK(diagnostics[0].effective_background->to<foundation::NanRgb>().red == Catch::Approx(0.1F));
    CHECK(diagnostics[0].background_roles == std::vector<std::string> {"literal", "literal"});
    CHECK(diagnostics[0].foreground_role == "literal");
}

TEST_CASE(
    "diagnostics keep scheme identity, appearance and both color representations",
    "[theme][contrast][diagnostics]"
) {
    const auto content = content_of(theme::default_design_system(), theme::ColorAppearance::dark);
    const auto id = *theme::ThemeSchemeId::parse("org.test:diagnostic");
    theme::ContrastProfile profile {
        .rules = {
            {.name = "card text",
             .state = "normal",
             .foreground = theme::ThemeColor::token(theme::ColorToken::card_foreground),
             .background = {theme::ThemeColor::token(theme::ColorToken::card)},
             .required_ratio = foundation::nan_contrast_aa_text},
        },
    };
    const auto diagnostics =
        theme::evaluate_contrast(content, theme::ColorAppearance::dark, profile, id);
    REQUIRE(diagnostics.size() == 1);
    const auto& diagnostic = diagnostics[0];
    CHECK(diagnostic.scheme.has_value());
    CHECK(*diagnostic.scheme == id);
    CHECK(diagnostic.appearance == theme::ColorAppearance::dark);
    CHECK(diagnostic.state == "normal");
    CHECK(diagnostic.foreground_role == "card_foreground");
    CHECK(diagnostic.background_roles == std::vector<std::string> {"card"});
    REQUIRE(diagnostic.foreground.has_value());
    CHECK(std::isfinite(diagnostic.foreground->resolved.oklch().light));
    CHECK(std::isfinite(diagnostic.foreground->converted.red));
    const auto described = theme::describe(diagnostic);
    CHECK(described.find("card text") != std::string::npos);
    CHECK(described.find("org.test:diagnostic") != std::string::npos);
    CHECK(described.find("card_foreground") != std::string::npos);

    // Anonymous sources report without a fake registered identity.
    const auto anonymous = theme::evaluate_contrast(content, theme::ColorAppearance::dark, profile);
    CHECK_FALSE(anonymous[0].scheme.has_value());
    CHECK(theme::describe(anonymous[0]).find("anonymous") != std::string::npos);
}

TEST_CASE("tone references require explicit scenario context", "[theme][contrast][diagnostics]") {
    const auto content = content_of(theme::default_design_system(), theme::ColorAppearance::light);
    theme::ContrastProfile profile {
        .rules = {
            {.name = "unknown tone",
             .foreground = theme::ThemeColor::on_accent(),
             .background = {theme::ThemeColor::accent()}},
            {.name = "unknown transformed tone",
             .foreground = theme::ThemeColor::with_alpha(
                 theme::on_accent_ref,
                 theme::ThemeScalar::literal(0.5F)
             ),
             .background = {literal(rgb(0, 0, 0))}},
        },
    };
    const auto diagnostics =
        theme::evaluate_contrast(content, theme::ColorAppearance::light, profile);
    REQUIRE(diagnostics.size() == 2);
    for (const auto& diagnostic: diagnostics) {
        CHECK(diagnostic.status == theme::ContrastStatus::insufficient_context);
        CHECK_FALSE(diagnostic.measured_ratio.has_value());
        CHECK(diagnostic.message.find("tone") != std::string::npos);
        CHECK_FALSE(diagnostic.foreground.has_value());
    }
}

TEST_CASE("diagnostic role paths preserve transform operands", "[theme][contrast][diagnostics]") {
    const auto content = content_of(theme::default_design_system(), theme::ColorAppearance::light);
    theme::ContrastProfile profile {
        .rules = {
            {.name = "transformed text",
             .foreground = theme::ThemeColor::with_alpha(
                 theme::ColorToken::foreground,
                 theme::ThemeScalar::literal(0.5F)
             ),
             .background = {theme::ThemeColor::mix(
                 theme::ColorToken::card,
                 theme::ColorToken::background,
                 theme::ThemeScalar::literal(0.25F)
             )}}
        },
    };
    const auto diagnostics =
        theme::evaluate_contrast(content, theme::ColorAppearance::light, profile);
    REQUIRE(diagnostics.size() == 1);
    CHECK(diagnostics[0].foreground_role == "with_alpha(foreground)");
    CHECK(diagnostics[0].background_roles == std::vector<std::string> {"mix(card, background)"});
}

TEST_CASE(
    "threshold decisions and reports preserve adjacent float values",
    "[theme][contrast][diagnostics]"
) {
    const auto content = content_of(theme::default_design_system(), theme::ColorAppearance::light);
    const auto threshold = std::nextafter(1.0F, 2.0F);
    theme::ContrastProfile profile {
        .rules = {
            {.name = "adjacent threshold",
             .foreground = literal(rgb(0, 0, 0)),
             .background = {literal(rgb(0, 0, 0))},
             .required_ratio = threshold}
        },
    };
    auto diagnostics = theme::evaluate_contrast(content, theme::ColorAppearance::light, profile);
    REQUIRE(diagnostics.size() == 1);
    REQUIRE(diagnostics[0].measured_ratio.has_value());
    CHECK(*diagnostics[0].measured_ratio == 1.0F);
    CHECK(diagnostics[0].status == theme::ContrastStatus::failed);
    const auto report = theme::describe(diagnostics[0]);
    const auto required = report.find("required=");
    REQUIRE(required != std::string::npos);
    CHECK(std::stof(report.substr(required + 9)) > *diagnostics[0].measured_ratio);
    CHECK(std::stof(report.substr(required + 9)) == threshold);
    const auto below = diagnostics[0].message.find("below ");
    REQUIRE(below != std::string::npos);
    CHECK(std::stof(diagnostics[0].message.substr(below + 6)) > *diagnostics[0].measured_ratio);
    CHECK(std::stof(diagnostics[0].message.substr(below + 6)) == threshold);
    profile.rules[0].required_ratio = 1.0F;
    diagnostics = theme::evaluate_contrast(content, theme::ColorAppearance::light, profile);
    CHECK(diagnostics[0].status == theme::ContrastStatus::passed);
}

TEST_CASE(
    "diagnostic sampling stops at the first opaque background",
    "[theme][contrast][diagnostics]"
) {
    const auto content = content_of(theme::default_design_system(), theme::ColorAppearance::light);
    theme::ContrastProfile profile {
        .rules = {
            {.name = "occluded layer",
             .foreground = literal(rgb(0, 0, 0)),
             .background = {
                 literal(rgb(0, 0, 0, 0.5F)),
                 literal(rgb(1, 1, 1)),
                 literal(rgb(std::numeric_limits<float>::quiet_NaN(), 0, 0))
             }}
        },
    };
    const auto diagnostics =
        theme::evaluate_contrast(content, theme::ColorAppearance::light, profile);
    REQUIRE(diagnostics.size() == 1);
    CHECK(diagnostics[0].status == theme::ContrastStatus::passed);
    CHECK(diagnostics[0].background.size() == 2);
    CHECK(diagnostics[0].background_roles.size() == 2);
}

TEST_CASE("diagnostic reports identify the CPU color policy", "[theme][contrast][diagnostics]") {
    const auto content = content_of(theme::default_design_system(), theme::ColorAppearance::light);
    const auto diagnostics = theme::evaluate_contrast(
        content,
        theme::ColorAppearance::light,
        theme::default_contrast_profile()
    );
    REQUIRE_FALSE(diagnostics.empty());
    const auto report = theme::describe(diagnostics[0]);
    CHECK(report.find("composition=encoded_srgb") != std::string::npos);
    CHECK(report.find("gamut=linear_rgb_clip") != std::string::npos);
    CHECK(report.find("quantization=float_no_u8") != std::string::npos);
}

TEST_CASE("explicit tones resolve the declared palette pair", "[theme][contrast][diagnostics]") {
    for (const auto appearance: {theme::ColorAppearance::light, theme::ColorAppearance::dark}) {
        const auto content = content_of(theme::default_design_system(), appearance);
        const auto& palette = content.palette;
        struct Expected {
            theme::ButtonTone tone;
            foundation::NanColor foreground;
            foundation::NanColor background;
        };
        const std::array cases {
            Expected {theme::ButtonTone::primary, palette.primary_foreground, palette.primary},
            Expected {
                theme::ButtonTone::secondary,
                palette.secondary_foreground,
                palette.secondary
            },
            Expected {
                theme::ButtonTone::neutral,
                palette.surface_variant_foreground,
                palette.surface_variant
            },
            Expected {theme::ButtonTone::danger, palette.error_foreground, palette.error},
        };
        for (const auto& expected: cases) {
            theme::ContrastProfile profile {
                .rules = {
                    {.name = "tone text",
                     .foreground = theme::ThemeColor::on_accent(),
                     .background = {theme::ThemeColor::accent()},
                     .required_ratio = 1.0F,
                     .tone = expected.tone}
                },
            };
            const auto diagnostics = theme::evaluate_contrast(content, appearance, profile);
            REQUIRE(diagnostics.size() == 1);
            const auto& diagnostic = diagnostics[0];
            CHECK(diagnostic.status == theme::ContrastStatus::passed);
            REQUIRE(diagnostic.foreground.has_value());
            CHECK(diagnostic.foreground->resolved == expected.foreground);
            REQUIRE(diagnostic.background.size() == 1);
            CHECK(diagnostic.background[0].resolved == expected.background);
            CHECK(diagnostic.foreground_role == "tone.on_accent");
            CHECK(diagnostic.background_roles == std::vector<std::string> {"tone.accent"});
            CHECK(diagnostic.tone == expected.tone);
            CHECK(theme::describe(diagnostic).find("tone=") != std::string::npos);
        }
    }
}

TEST_CASE(
    "background tone context is required only before the opaque endpoint",
    "[theme][contrast][diagnostics]"
) {
    const auto content = content_of(theme::default_design_system(), theme::ColorAppearance::light);
    theme::ContrastProfile profile {
        .rules = {
            {.name = "missing background tone",
             .foreground = literal(rgb(0, 0, 0)),
             .background = {theme::ThemeColor::accent()}},
            {.name = "missing mix rhs tone",
             .foreground = literal(rgb(0, 0, 0)),
             .background = {theme::ThemeColor::mix(
                 theme::ColorToken::background,
                 theme::accent_ref,
                 theme::ThemeScalar::literal(0.5F)
             )}},
            {.name = "hidden tone",
             .foreground = literal(rgb(0, 0, 0)),
             .background = {literal(rgb(1, 1, 1)), theme::ThemeColor::accent()}},
        },
    };
    const auto diagnostics =
        theme::evaluate_contrast(content, theme::ColorAppearance::light, profile);
    REQUIRE(diagnostics.size() == 3);
    for (const auto index: {0, 1}) {
        CHECK(diagnostics[index].status == theme::ContrastStatus::insufficient_context);
        CHECK_FALSE(diagnostics[index].measured_ratio.has_value());
        CHECK(diagnostics[index].background.empty());
        CHECK(diagnostics[index].message.find("tone") != std::string::npos);
    }
    CHECK(
        diagnostics[1].background_roles == std::vector<std::string> {"mix(background, tone.accent)"}
    );
    CHECK(diagnostics[2].status == theme::ContrastStatus::passed);
    CHECK(diagnostics[2].background_roles == std::vector<std::string> {"literal"});
}

TEST_CASE(
    "unsupported composition and invalid thresholds remain unmeasured",
    "[theme][contrast][diagnostics]"
) {
    const auto content = content_of(theme::default_design_system(), theme::ColorAppearance::light);
    theme::ContrastProfile profile {
        .rules = {
            {.name = "invalid input",
             .foreground = literal(rgb(0, 0, 0)),
             .background = {literal(rgb(1, 1, 1))}}
        },
    };
    const foundation::CompositeConfig unknown {
        .space = static_cast<foundation::CompositeSpace>(17)
    };
    const auto unsupported = theme::evaluate_contrast(
        content,
        theme::ColorAppearance::light,
        profile,
        std::nullopt,
        unknown
    );
    REQUIRE(unsupported.size() == 1);
    CHECK(unsupported[0].config.space == unknown.space);
    CHECK(unsupported[0].status == theme::ContrastStatus::insufficient_context);
    CHECK_FALSE(unsupported[0].measured_ratio.has_value());
    CHECK(theme::describe(unsupported[0]).find("composition=unsupported") != std::string::npos);
    for (const auto threshold:
         {0.0F,
          -1.0F,
          std::numeric_limits<float>::quiet_NaN(),
          std::numeric_limits<float>::infinity()})
    {
        profile.rules[0].required_ratio = threshold;
        const auto diagnostics =
            theme::evaluate_contrast(content, theme::ColorAppearance::light, profile);
        REQUIRE(diagnostics.size() == 1);
        CHECK(diagnostics[0].status == theme::ContrastStatus::insufficient_context);
        CHECK_FALSE(diagnostics[0].measured_ratio.has_value());
        CHECK_FALSE(theme::has_required_contrast_failure(diagnostics));
    }
}

TEST_CASE(
    "diagnostics preserve normalized OKLCH separately from clipped sRGB",
    "[theme][contrast][diagnostics]"
) {
    const auto content = content_of(theme::default_design_system(), theme::ColorAppearance::light);
    const auto vivid = foundation::NanColor::from_oklch(0.7F, 0.5F, 40.0F, 0.5F);
    theme::ContrastProfile profile {
        .rules = {
            {.name = "out of gamut",
             .foreground = literal(vivid),
             .background = {literal(rgb(1, 1, 1))}}
        },
    };
    const auto diagnostics =
        theme::evaluate_contrast(content, theme::ColorAppearance::light, profile);
    REQUIRE(diagnostics.size() == 1);
    const auto& diagnostic = diagnostics[0];
    REQUIRE(diagnostic.foreground.has_value());
    CHECK(diagnostic.foreground->resolved == vivid);
    CHECK(diagnostic.foreground->converted.red >= 0.0F);
    CHECK(diagnostic.foreground->converted.red <= 1.0F);
    CHECK(diagnostic.foreground->converted.green >= 0.0F);
    CHECK(diagnostic.foreground->converted.green <= 1.0F);
    CHECK(diagnostic.foreground->converted.blue >= 0.0F);
    CHECK(diagnostic.foreground->converted.blue <= 1.0F);
    CHECK(diagnostic.foreground->converted.alpha == 0.5F);
    CHECK_FALSE(foundation::NanColor::from(diagnostic.foreground->converted) == vivid);
    CHECK(diagnostic.measured_ratio.has_value());
}

TEST_CASE(
    "ThemeManager contrast policy gates registration, replacement, anonymous selection, and file imports",
    "[theme][contrast][gate]"
) {
    const auto parse_id = [](const std::string_view value) {
        const auto parsed = theme::ThemeSchemeId::parse(value);
        REQUIRE(parsed.has_value());
        return *parsed;
    };

    auto low_contrast_light = std::make_shared<theme::ThemeSchemeContent>(
        content_of(theme::default_design_system(), theme::ColorAppearance::light)
    );
    REQUIRE(
        theme::set_semantic_color(
            low_contrast_light->palette,
            theme::ColorToken::foreground,
            rgb(0.92F, 0.92F, 0.92F)
        )
    );

    const auto good_light = std::make_shared<const theme::ThemeSchemeContent>(
        content_of(theme::default_design_system(), theme::ColorAppearance::light)
    );
    const auto good_dark = std::make_shared<const theme::ThemeSchemeContent>(
        content_of(theme::default_design_system(), theme::ColorAppearance::dark)
    );

    SECTION(
        "default shadow mode records non-passing diagnostics without blocking and clears on clean commit"
    ) {
        theme::ThemeManager manager;
        CHECK(manager.contrast_policy().mode == theme::ThemeContrastMode::shadow);
        CHECK(manager.shadow_contrast_diagnostics().empty());

        const auto shadow_id = parse_id("org.test:shadow-bad");
        REQUIRE(manager.register_scheme({
            .id = shadow_id,
            .display_name = "Shadow Bad",
            .appearance = theme::ColorAppearance::light,
            .content = low_contrast_light,
        }));
        REQUIRE_FALSE(manager.shadow_contrast_diagnostics().empty());
        CHECK(manager.shadow_contrast_diagnostics()[0].scheme == shadow_id);
        CHECK(manager.shadow_contrast_diagnostics()[0].rule == "foreground/background");
        CHECK(manager.shadow_contrast_diagnostics()[0].status == theme::ContrastStatus::failed);

        // A later blocked write leaves the last committed shadow report untouched.
        manager.set_contrast_policy({.mode = theme::ThemeContrastMode::enforce});
        REQUIRE_FALSE(manager.register_scheme({
            .id = parse_id("org.test:blocked-after-shadow"),
            .display_name = "Blocked",
            .appearance = theme::ColorAppearance::light,
            .content = low_contrast_light,
        }));
        REQUIRE(manager.shadow_contrast_diagnostics().size() == 1);
        CHECK(manager.shadow_contrast_diagnostics()[0].scheme == shadow_id);
        manager.set_contrast_policy({.mode = theme::ThemeContrastMode::shadow});

        // Shadow-mode file imports commit and keep diagnostics for every non-passing imported scheme.
        constexpr std::string_view shadow_toml = R"toml(
active_theme = "imported-shadow"
[themes."imported-shadow".palette]
background = "White"
foreground = "Ivory"
)toml";
        const auto shadow_doc = theme::parse_style_document(shadow_toml);
        REQUIRE(shadow_doc);
        REQUIRE(shadow_doc->apply(manager));
        REQUIRE_FALSE(manager.shadow_contrast_diagnostics().empty());
        CHECK(manager.shadow_contrast_diagnostics()[0].rule == "foreground/background");
        CHECK(manager.shadow_contrast_diagnostics()[0].status == theme::ContrastStatus::failed);
        CHECK(manager.shadow_contrast_diagnostics()[0].scheme.has_value());

        // Registering a clean scheme clears previous shadow diagnostics.
        REQUIRE(manager.register_scheme({
            .id = parse_id("org.test:shadow-clean"),
            .display_name = "Shadow Clean",
            .appearance = theme::ColorAppearance::light,
            .content = good_light,
        }));
        CHECK(manager.shadow_contrast_diagnostics().empty());

        // Anonymous snapshot in shadow mode also records diagnostics without a fake scheme ID.
        REQUIRE(manager.select(
            theme::FixedThemeSelection {
                theme::UnregisteredThemeSource {low_contrast_light, theme::ColorAppearance::light}
            }
        ));
        REQUIRE_FALSE(manager.shadow_contrast_diagnostics().empty());
        CHECK_FALSE(manager.shadow_contrast_diagnostics()[0].scheme.has_value());

        // Turning contrast policy off skips evaluation on subsequent commits.
        manager.set_contrast_policy({.mode = theme::ThemeContrastMode::off});
        REQUIRE(manager.register_scheme({
            .id = parse_id("org.test:off-bad"),
            .display_name = "Off Bad",
            .appearance = theme::ColorAppearance::light,
            .content = low_contrast_light,
        }));
        CHECK(manager.shadow_contrast_diagnostics().empty());
    }

    SECTION(
        "enforce mode passes built-ins and atomically blocks required failures across all entry points"
    ) {
        theme::ThemeManager manager;
        manager.set_contrast_policy({.mode = theme::ThemeContrastMode::strict});
        // Built-in theme families (butter, fluent, material) must pass strict mode cleanly.
        REQUIRE_NOTHROW(theme::register_default_theme_families(manager));
        CHECK(manager.shadow_contrast_diagnostics().empty());

        manager.set_contrast_policy({.mode = theme::ThemeContrastMode::enforce});
        const auto valid_id = parse_id("org.test:valid");
        REQUIRE(manager.register_scheme({
            .id = valid_id,
            .display_name = "Valid",
            .appearance = theme::ColorAppearance::dark,
            .content = good_dark,
        }));
        REQUIRE(manager.select(theme::FixedThemeSelection {valid_id}));

        const auto version_before = manager.catalog().version();
        const auto selection_before = manager.selection();
        const auto snapshot_before = manager.design_system_shared();
        const auto revision_before = manager.revision();

        // 1. register_scheme rejected before mutation.
        const auto bad_id = parse_id("org.test:bad");
        const auto reg = manager.register_scheme({
            .id = bad_id,
            .display_name = "Bad",
            .appearance = theme::ColorAppearance::light,
            .content = low_contrast_light,
        });
        REQUIRE_FALSE(reg);
        CHECK(reg.error().kind == theme::ThemeCatalogErrorKind::contrast_failed);
        CHECK(reg.error().scheme == bad_id);
        CHECK(theme::describe(reg.error()).find("foreground/background") != std::string::npos);
        CHECK(theme::describe(reg.error()).find("org.test:bad") != std::string::npos);
        CHECK(manager.catalog().find(bad_id) == nullptr);
        CHECK(manager.catalog().version() == version_before);
        CHECK(manager.selection() == selection_before);
        CHECK(manager.design_system_shared() == snapshot_before);
        CHECK(manager.revision() == revision_before);
        CHECK(manager.shadow_contrast_diagnostics().empty());

        // 2. replace_scheme rejected before mutation.
        auto low_contrast_dark = std::make_shared<theme::ThemeSchemeContent>(*good_dark);
        REQUIRE(
            theme::set_semantic_color(
                low_contrast_dark->palette,
                theme::ColorToken::card_foreground,
                low_contrast_dark->palette.card
            )
        );
        const auto rep = manager.replace_scheme({
            .id = valid_id,
            .display_name = "Valid Broken",
            .appearance = theme::ColorAppearance::dark,
            .content = low_contrast_dark,
        });
        REQUIRE_FALSE(rep);
        CHECK(rep.error().kind == theme::ThemeCatalogErrorKind::contrast_failed);
        CHECK(rep.error().scheme == valid_id);
        CHECK(theme::describe(rep.error()).find("card_foreground/card") != std::string::npos);
        CHECK(manager.catalog().find(valid_id)->content == good_dark);
        CHECK(manager.catalog().version() == version_before);
        CHECK(manager.design_system_shared() == snapshot_before);
        CHECK(manager.revision() == revision_before);

        // 3. Direct anonymous UnregisteredThemeSource cannot bypass the contrast gate.
        const auto sel = manager.select(
            theme::FixedThemeSelection {
                theme::UnregisteredThemeSource {low_contrast_light, theme::ColorAppearance::light}
            }
        );
        REQUIRE_FALSE(sel);
        CHECK(sel.error().kind == theme::ThemeSelectionErrorKind::contrast_failed);
        CHECK_FALSE(sel.error().id.valid());
        CHECK(theme::describe(sel.error()).find("anonymous") != std::string::npos);
        CHECK(theme::describe(sel.error()).find("foreground/background") != std::string::npos);
        CHECK(manager.selection() == selection_before);
        CHECK(manager.design_system_shared() == snapshot_before);
        CHECK(manager.revision() == revision_before);

        // 4. StyleDocument::apply rejected atomically when an imported theme fails required contrast.
        constexpr std::string_view bad_toml = R"toml(
active_theme = "broken"
[themes.broken.palette]
background = "White"
foreground = "Ivory"
)toml";
        const auto parsed_doc = theme::parse_style_document(bad_toml);
        REQUIRE(parsed_doc);
        const auto applied = parsed_doc->apply(manager);
        REQUIRE_FALSE(applied);
        CHECK(applied.error().find("foreground/background") != std::string::npos);
        CHECK(manager.catalog().version() == version_before);
        CHECK(manager.selection() == selection_before);
        CHECK(manager.design_system_shared() == snapshot_before);
        CHECK(manager.revision() == revision_before);
        CHECK(manager.shadow_contrast_diagnostics().empty());
    }

    SECTION(
        "replacing an identical shadow-accepted scheme after switching to enforce still rejects"
    ) {
        theme::ThemeManager manager;
        const theme::ThemeScheme bad_scheme {
            .id = parse_id("org.test:shadow-then-enforce"),
            .display_name = "Legacy Shadow",
            .appearance = theme::ColorAppearance::light,
            .content = low_contrast_light,
        };
        REQUIRE(manager.register_scheme(bad_scheme));
        REQUIRE_FALSE(manager.shadow_contrast_diagnostics().empty());

        manager.set_contrast_policy({.mode = theme::ThemeContrastMode::enforce});
        const auto rechecked = manager.replace_scheme(bad_scheme);
        REQUIRE_FALSE(rechecked);
        CHECK(rechecked.error().kind == theme::ThemeCatalogErrorKind::contrast_failed);
    }

    SECTION(
        "strict mode distinguishes insufficient context from measured failures, while advisory rules do not block"
    ) {
        theme::ThemeManager manager;
        theme::ContrastProfile custom_profile {
            .rules = {
                {.name = "advisory/low",
                 .foreground = literal(rgb(0.92F, 0.92F, 0.92F)),
                 .background = {literal(rgb(1.0F, 1.0F, 1.0F))},
                 .required_ratio = foundation::nan_contrast_aa_text,
                 .required = false},
                {.name = "unknown-root",
                 .foreground = literal(rgb(1.0F, 1.0F, 1.0F)),
                 .background = {literal(rgb(0.0F, 0.0F, 0.0F, 0.4F))},
                 .required_ratio = foundation::nan_contrast_aa_text,
                 .required = true},
            },
        };

        // In enforce mode, neither advisory failure nor insufficient context blocks commit,
        // and both are preserved in shadow_contrast_diagnostics().
        manager.set_contrast_policy({
            .mode = theme::ThemeContrastMode::enforce,
            .profile = custom_profile,
        });
        REQUIRE(manager.register_scheme({
            .id = parse_id("org.test:enforce-advisory"),
            .display_name = "Advisory",
            .appearance = theme::ColorAppearance::light,
            .content = good_light,
        }));
        REQUIRE(manager.shadow_contrast_diagnostics().size() == 2);

        // In strict mode, insufficient context blocks with insufficient_contrast_context (never contrast_failed).
        manager.set_contrast_policy({
            .mode = theme::ThemeContrastMode::strict,
            .profile = custom_profile,
        });
        const auto strict_reg = manager.register_scheme({
            .id = parse_id("org.test:strict-unknown"),
            .display_name = "Strict Unknown",
            .appearance = theme::ColorAppearance::light,
            .content = good_light,
        });
        REQUIRE_FALSE(strict_reg);
        CHECK(
            strict_reg.error().kind == theme::ThemeCatalogErrorKind::insufficient_contrast_context
        );
        CHECK(theme::describe(strict_reg.error()).find("unknown-root") != std::string::npos);

        const auto strict_anon = manager.select(
            theme::FixedThemeSelection {
                theme::UnregisteredThemeSource {good_light, theme::ColorAppearance::light}
            }
        );
        REQUIRE_FALSE(strict_anon);
        CHECK(
            strict_anon.error().kind
            == theme::ThemeSelectionErrorKind::insufficient_contrast_context
        );
    }

    SECTION(
        "explicit ContrastExemption unblocks only matching rule/scheme without doctoring diagnostic ratios"
    ) {
        theme::ThemeManager manager;
        const auto exempt_id = parse_id("org.test:exempt-scheme");
        const auto other_id = parse_id("org.test:non-exempt-scheme");
        manager.set_contrast_policy({
            .mode = theme::ThemeContrastMode::enforce,
            .profile = theme::default_contrast_profile(),
            .exemptions = {{.scheme = exempt_id, .rule = "foreground/background"}},
        });

        auto single_rule_bad = std::make_shared<theme::ThemeSchemeContent>(*good_light);
        // Only foreground/background fails; card/popover/muted/etc. stay at default_light_palette().
        single_rule_bad->palette.foreground = rgb(0.92F, 0.92F, 0.92F);
        single_rule_bad->palette.on_background = single_rule_bad->palette.foreground;

        // Exempted scheme succeeds, AND its measured failure remains visible in shadow diagnostics!
        REQUIRE(manager.register_scheme({
            .id = exempt_id,
            .display_name = "Exempt",
            .appearance = theme::ColorAppearance::light,
            .content = single_rule_bad,
        }));
        REQUIRE(manager.shadow_contrast_diagnostics().size() == 1);
        CHECK(manager.shadow_contrast_diagnostics()[0].rule == "foreground/background");
        CHECK(manager.shadow_contrast_diagnostics()[0].status == theme::ContrastStatus::failed);
        CHECK(manager.shadow_contrast_diagnostics()[0].measured_ratio.value() < 2.0F);

        // Another scheme ID and an anonymous snapshot do NOT inherit the scheme-scoped exemption.
        const auto other_reg = manager.register_scheme({
            .id = other_id,
            .display_name = "Non Exempt",
            .appearance = theme::ColorAppearance::light,
            .content = single_rule_bad,
        });
        REQUIRE_FALSE(other_reg);
        CHECK(other_reg.error().kind == theme::ThemeCatalogErrorKind::contrast_failed);

        const auto anon_sel = manager.select(
            theme::FixedThemeSelection {
                theme::UnregisteredThemeSource {single_rule_bad, theme::ColorAppearance::light}
            }
        );
        REQUIRE_FALSE(anon_sel);
        CHECK(anon_sel.error().kind == theme::ThemeSelectionErrorKind::contrast_failed);
    }

    SECTION("set_contrast_policy rejects reentrant calls during theme publication") {
        nandina::reactive::Graph graph;
        nandina::reactive::ReactiveScope scope(graph);
        theme::ThemeManager manager;
        auto& presentation = scope.own<theme::ThemePresentation>(manager, graph);
        auto sub = presentation.subscribe([&](theme::ThemePresentationState) {
            CHECK_THROWS_AS(
                manager.set_contrast_policy({.mode = theme::ThemeContrastMode::enforce}),
                std::logic_error
            );
        });
        manager.set_motion_preference(theme::MotionPreference::reduced);
        CHECK(manager.contrast_policy().mode == theme::ThemeContrastMode::shadow);
    }
}

TEST_CASE(
    "scheme-unqualified exemptions apply to anonymous snapshots and strict context gaps",
    "[theme][contrast][gate]"
) {
    const auto parse_id = [](const std::string_view value) {
        const auto parsed = theme::ThemeSchemeId::parse(value);
        REQUIRE(parsed.has_value());
        return *parsed;
    };
    const auto good_light = std::make_shared<const theme::ThemeSchemeContent>(
        content_of(theme::default_design_system(), theme::ColorAppearance::light)
    );

    // One measured failure and one rule whose background never reaches an opaque root.
    theme::ContrastProfile profile {
        .rules = {
            {.name = "unknown-root",
             .foreground = literal(rgb(1.0F, 1.0F, 1.0F)),
             .background = {literal(rgb(0.0F, 0.0F, 0.0F, 0.4F))},
             .required_ratio = foundation::nan_contrast_aa_text,
             .required = true},
            {.name = "faded-text",
             .foreground = literal(rgb(0.92F, 0.92F, 0.92F)),
             .background = {literal(rgb(1.0F, 1.0F, 1.0F))},
             .required_ratio = foundation::nan_contrast_aa_text,
             .required = true},
        },
    };

    theme::ThemeManager manager;
    manager.set_contrast_policy({
        .mode = theme::ThemeContrastMode::strict,
        .profile = profile,
    });

    // Both rules block while no exemption exists.
    const auto unexempted = manager.register_scheme({
        .id = parse_id("org.test:strict-both"),
        .display_name = "Strict Both",
        .appearance = theme::ColorAppearance::light,
        .content = good_light,
    });
    REQUIRE_FALSE(unexempted);
    CHECK(unexempted.error().kind == theme::ThemeCatalogErrorKind::contrast_failed);

    // Exempting only the measured failure still leaves the context gap blocking.
    manager.set_contrast_policy({
        .mode = theme::ThemeContrastMode::strict,
        .profile = profile,
        .exemptions = {{.scheme = std::nullopt, .rule = "faded-text"}},
    });
    const auto context_blocked = manager.register_scheme({
        .id = parse_id("org.test:strict-context"),
        .display_name = "Strict Context",
        .appearance = theme::ColorAppearance::light,
        .content = good_light,
    });
    REQUIRE_FALSE(context_blocked);
    CHECK(
        context_blocked.error().kind == theme::ThemeCatalogErrorKind::insufficient_contrast_context
    );

    // A scheme-unqualified exemption covers the anonymous snapshot path too, and the
    // non-passing diagnostics stay visible instead of being rewritten to passing.
    manager.set_contrast_policy({
        .mode = theme::ThemeContrastMode::strict,
        .profile = profile,
        .exemptions = {
            {.scheme = std::nullopt, .rule = "faded-text"},
            {.scheme = std::nullopt, .rule = "unknown-root"},
        },
    });
    REQUIRE(manager.select(
        theme::FixedThemeSelection {
            theme::UnregisteredThemeSource {good_light, theme::ColorAppearance::light}
        }
    ));
    const auto diagnostics = manager.shadow_contrast_diagnostics();
    REQUIRE(diagnostics.size() == 2);
    CHECK_FALSE(diagnostics[0].scheme.has_value());
    CHECK_FALSE(diagnostics[1].scheme.has_value());
    CHECK(diagnostics[0].rule == "unknown-root");
    CHECK(diagnostics[0].status == theme::ContrastStatus::insufficient_context);
    CHECK(diagnostics[1].rule == "faded-text");
    CHECK(diagnostics[1].status == theme::ContrastStatus::failed);
    REQUIRE(diagnostics[1].measured_ratio.has_value());
    CHECK(diagnostics[1].measured_ratio.value() < diagnostics[1].required_ratio);
}

TEST_CASE(
    "rejected anonymous selection and file import preserve the last shadow report",
    "[theme][contrast][gate]"
) {
    const auto parse_id = [](const std::string_view value) {
        const auto parsed = theme::ThemeSchemeId::parse(value);
        REQUIRE(parsed.has_value());
        return *parsed;
    };
    auto low_contrast_light = std::make_shared<theme::ThemeSchemeContent>(
        content_of(theme::default_design_system(), theme::ColorAppearance::light)
    );
    REQUIRE(
        theme::set_semantic_color(
            low_contrast_light->palette,
            theme::ColorToken::foreground,
            rgb(0.92F, 0.92F, 0.92F)
        )
    );

    theme::ThemeManager manager;
    const auto shadow_id = parse_id("org.test:shadow-report");
    REQUIRE(manager.register_scheme({
        .id = shadow_id,
        .display_name = "Shadow Report",
        .appearance = theme::ColorAppearance::light,
        .content = low_contrast_light,
    }));
    REQUIRE(manager.shadow_contrast_diagnostics().size() == 1);

    manager.set_contrast_policy({.mode = theme::ThemeContrastMode::enforce});

    // A rejected anonymous snapshot keeps the previous successful report untouched.
    const auto anonymous = manager.select(
        theme::FixedThemeSelection {
            theme::UnregisteredThemeSource {low_contrast_light, theme::ColorAppearance::light}
        }
    );
    REQUIRE_FALSE(anonymous);
    CHECK(anonymous.error().kind == theme::ThemeSelectionErrorKind::contrast_failed);
    REQUIRE(manager.shadow_contrast_diagnostics().size() == 1);
    CHECK(manager.shadow_contrast_diagnostics()[0].scheme == shadow_id);

    // A rejected file import keeps it too.
    constexpr std::string_view bad_toml = R"toml(
active_theme = "broken"
[themes.broken.palette]
background = "White"
foreground = "Ivory"
)toml";
    const auto document = theme::parse_style_document(bad_toml);
    REQUIRE(document);
    const auto applied = document->apply(manager);
    REQUIRE_FALSE(applied);
    CHECK(applied.error().find("foreground/background") != std::string::npos);
    REQUIRE(manager.shadow_contrast_diagnostics().size() == 1);
    CHECK(manager.shadow_contrast_diagnostics()[0].scheme == shadow_id);
}

TEST_CASE(
    "contrast exemptions reject empty rules and invalid scheme sentinels, and describe handles empty scheme IDs",
    "[theme][contrast][gate]"
) {
    const auto content = content_of(theme::default_design_system(), theme::ColorAppearance::light);
    theme::ContrastProfile unnamed_profile {
        .rules = {
            {.name = "",
             .foreground = literal(rgb(0.95F, 0.95F, 0.95F)),
             .background = {literal(rgb(1.0F, 1.0F, 1.0F))},
             .required_ratio = foundation::nan_contrast_aa_text,
             .required = true},
        },
    };

    // An engaged default-constructed ThemeSchemeId{} is an invalid sentinel, not a registered ID:
    // evaluate_contrast() normalizes it to std::nullopt.
    const auto diagnostics = theme::evaluate_contrast(
        content,
        theme::ColorAppearance::light,
        unnamed_profile,
        theme::ThemeSchemeId {}
    );
    REQUIRE(diagnostics.size() == 1);
    CHECK_FALSE(diagnostics[0].scheme.has_value());
    CHECK(theme::describe(diagnostics[0]).find(", anonymous") != std::string::npos);

    // Default-constructed ContrastExemption{} (empty rule) and invalid scheme sentinels never exempt.
    const std::array<theme::ContrastExemption, 2> invalid_exemptions {{
        theme::ContrastExemption {},
        theme::ContrastExemption {.scheme = theme::ThemeSchemeId {}, .rule = ""},
    }};
    CHECK_FALSE(theme::is_contrast_diagnostic_exempt(diagnostics[0], invalid_exemptions));
    CHECK(theme::has_required_contrast_failure(diagnostics, invalid_exemptions));

    // Even a directly constructed ContrastDiagnostic carrying an engaged invalid ThemeSchemeId{}
    // formats as anonymous and never matches an invalid scheme sentinel exemption.
    const theme::ContrastDiagnostic raw_invalid {
        .rule = "foreground/background",
        .scheme = theme::ThemeSchemeId {},
        .appearance = theme::ColorAppearance::light,
        .status = theme::ContrastStatus::failed,
        .required = true,
        .required_ratio = foundation::nan_contrast_aa_text,
        .measured_ratio = 1.1F,
    };
    CHECK(theme::describe(raw_invalid).find(", anonymous") != std::string::npos);
    const std::array<theme::ContrastExemption, 1> bad_scheme_exemption {{
        theme::ContrastExemption {
            .scheme = theme::ThemeSchemeId {},
            .rule = "foreground/background",
        },
    }};
    CHECK_FALSE(theme::is_contrast_diagnostic_exempt(raw_invalid, bad_scheme_exemption));
    const std::array<theme::ContrastDiagnostic, 1> raw_invalid_span {{raw_invalid}};
    CHECK(theme::has_required_contrast_failure(raw_invalid_span, bad_scheme_exemption));
}
