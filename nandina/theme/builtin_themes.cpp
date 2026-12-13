//
// theme/builtin_themes - framework built-in theme families.
//

#include "builtin_themes.hpp"

#include "theme_manager.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace nandina::theme
{
    auto default_theme_families() -> std::vector<ThemeFamilyDefinition> {
        std::vector<ThemeFamilyDefinition> families;

        // ─── butter：2D 扁平暖纸卡（Flat Warm Paper / Warm Charcoal & Butter Gold）───
        // 统一 2D 扁平纸卡美学（零柔阴影，杜绝卡片带阴影而其他控件扁平的割裂感）：
        // - 亮色采用三阶暖纸层次：浅奶油画布 #F6EFE0 → 暖象牙侧栏 #FCF8EE → 纯净暖白纸卡 #FFFDF8，
        //   搭配克制的 1.5px 暖牛皮纸细边 #CFC0A4 与利落圆角（6/10/14），全控件视觉语言统一；
        // - 暗色抛弃高彩度泥褐底，改为极低彩度的清澈暖炭黑 #181715 / #1F1D1A / #262420，
        //   配高明度通透黄油金 #FFD166 与干净珊瑚红 #FF6B6B，彻底消除暗色暖橙/红发脏感。
        {
            auto reference = default_reference_palette();
            reference.neutral = nan_color_scale({
                .shade_50 = 0xFFFDF8, // 亮色纯净暖白纸卡
                .shade_100 = 0xF6EFE0, // 亮色浅奶油纸面画布
                .shade_200 = 0xDFD2B8, // 亮色牛皮纸次级贴片（secondary）
                .shade_300 = 0xCFC0A4, // 亮色清晰纸卡细边
                .shade_400 = 0xADA597, // 暗色次文本
                .shade_500 = 0x8F877B, // 中暖石
                .shade_600 = 0x736B60, // 深暖石
                .shade_700 = 0x5A5146, // 亮色次文本
                .shade_800 = 0x33302A, // 暗色暖炭次级胶囊
                .shade_900 = 0x262420, // 暗色暖炭扁平卡片
                .shade_950 = 0x181715, // 暗色清澈暖炭画布（低彩度不发泥）
            });
            reference.primary = nan_color_scale({
                .shade_50 = 0xFFFBEB,
                .shade_100 = 0xFEF3C7,
                .shade_200 = 0xFDE68A,
                .shade_300 = 0xFFD166, // 暗色清透黄油金（高 L，零发脏）
                .shade_400 = 0xF5B335,
                .shade_500 = 0xEA8C1E,
                .shade_600 = 0xD96B14, // 亮色暖琥珀橙（配深墨字 5.3:1，对卡片 3.4:1）
                .shade_700 = 0xB45309,
                .shade_800 = 0x8C3D07,
                .shade_900 = 0x5C2705,
                .shade_950 = 0x1B130B, // 深墨前景（亮/暗同源）
            });
            reference.tertiary = nan_color_scale({
                .shade_50 = 0xFAF5FF,
                .shade_100 = 0xEDE9FE,
                .shade_200 = 0xDDD6FE,
                .shade_300 = 0xC4B5FD,
                .shade_400 = 0xA78BFA,
                .shade_500 = 0x8B5CF6,
                .shade_600 = 0x7454D9,
                .shade_700 = 0x5B3EB5,
                .shade_800 = 0x452D8C,
                .shade_900 = 0x2F1E63,
                .shade_950 = 0x1D123D,
            });

            const auto butter_light = SemanticColorSpec {
                .background = NanColor::from_hex(0xF6EFE0),
                .foreground = NanColor::from_hex(0x221D18),
                .card = NanColor::from_hex(0xFFFDF8),
                .card_foreground = NanColor::from_hex(0x221D18),
                .popover = NanColor::from_hex(0xFFFDF8),
                .popover_foreground = NanColor::from_hex(0x221D18),
                .primary = NanColor::from_hex(0xD96B14),
                .primary_foreground = NanColor::from_hex(0x1B130B),
                .secondary = NanColor::from_hex(0xDFD2B8),
                .secondary_foreground = NanColor::from_hex(0x221D18),
                .muted = NanColor::from_hex(0xEFE6D4),
                .muted_foreground = NanColor::from_hex(0x5A5146),
                .accent = NanColor::from_hex(0xF4CC7A),
                .accent_foreground = NanColor::from_hex(0x22190E),
                .destructive = NanColor::from_hex(0xC83232),
                .destructive_foreground = NanColor::from_hex(0xFFFFFF),
                .border = NanColor::from_hex(0xCFC0A4),
                .input = NanColor::from_hex(0xC0AE8E),
                .ring = NanColor::from_hex(0xD96B14),
                // 三阶 2D 扁平纸面：background(#F6EFE0) < surface(#FCF8EE) < card(#FFFDF8)。
                .surface = NanColor::from_hex(0xFCF8EE),
                .surface_foreground = NanColor::from_hex(0x221D18),
                .surface_variant = NanColor::from_hex(0xEFE6D4),
                .surface_variant_foreground = NanColor::from_hex(0x5A5146),
                .tertiary = NanColor::from_hex(0x7454D9),
                .tertiary_foreground = NanColor::from_hex(0xFFFFFF),
                .success = NanColor::from_hex(0x117A54),
                .success_foreground = NanColor::from_hex(0xFFFFFF),
                .warning = NanColor::from_hex(0xE8A317),
                .warning_foreground = NanColor::from_hex(0x1C150B),
                .error = NanColor::from_hex(0xC83232),
                .error_foreground = NanColor::from_hex(0xFFFFFF),
                .info = NanColor::from_hex(0x2563EB),
                .info_foreground = NanColor::from_hex(0xFFFFFF),
                .selection = NanColor::from_hex(0xE8A317, 0.28F),
            };

            const auto butter_dark = SemanticColorSpec {
                .background = NanColor::from_hex(0x181715),
                .foreground = NanColor::from_hex(0xF5F0E6),
                .card = NanColor::from_hex(0x262420),
                .card_foreground = NanColor::from_hex(0xF5F0E6),
                .popover = NanColor::from_hex(0x2E2B26),
                .popover_foreground = NanColor::from_hex(0xF5F0E6),
                .primary = NanColor::from_hex(0xFFD166),
                .primary_foreground = NanColor::from_hex(0x1A1610),
                .secondary = NanColor::from_hex(0x33302A),
                .secondary_foreground = NanColor::from_hex(0xF5F0E6),
                .muted = NanColor::from_hex(0x22201C),
                .muted_foreground = NanColor::from_hex(0xADA597),
                .accent = NanColor::from_hex(0x443D30),
                .accent_foreground = NanColor::from_hex(0xFFF8EB),
                .destructive = NanColor::from_hex(0xFF6B6B),
                .destructive_foreground = NanColor::from_hex(0x1F1010),
                // 清爽半透明暖象牙细边：在任意暖炭底面上统一清晰，不泛浊褐色。
                .border = NanColor::from_hex(0xF5ECD8, 0.22F),
                .input = NanColor::from_hex(0xF5ECD8, 0.28F),
                .ring = NanColor::from_hex(0xFFD166),
                .surface = NanColor::from_hex(0x1F1D1A),
                .surface_foreground = NanColor::from_hex(0xF5F0E6),
                .surface_variant = NanColor::from_hex(0x22201C),
                .surface_variant_foreground = NanColor::from_hex(0xADA597),
                .tertiary = NanColor::from_hex(0xC4B5FD),
                .tertiary_foreground = NanColor::from_hex(0x1E1338),
                .success = NanColor::from_hex(0x4CE0A8),
                .success_foreground = NanColor::from_hex(0x0D221A),
                .warning = NanColor::from_hex(0xFFD166),
                .warning_foreground = NanColor::from_hex(0x1A1610),
                .error = NanColor::from_hex(0xFF6B6B),
                .error_foreground = NanColor::from_hex(0x1F1010),
                .info = NanColor::from_hex(0x73B3FF),
                .info_foreground = NanColor::from_hex(0x0E1D33),
                .selection = NanColor::from_hex(0xFFD166, 0.24F),
            };

            NanTokens tokens {};
            // 2D 扁平纸卡圆角（6/10/14）：克制温润而不臃肿。
            tokens.radius.sm = 6.0F;
            tokens.radius.md = 10.0F;
            tokens.radius.lg = 14.0F;
            // 清晰纸感描边（1.5/2.0）：全控件以统一描边 + 表面明度差建立 2D 层次。
            tokens.border.thin = 1.5F;
            tokens.border.medium = 2.0F;

            const auto accent_ref = ColorOperand {ToneAccentRef {.on_accent = false}};
            families.push_back(
                ThemeFamilyDefinition {
                    .name = "butter",
                    .reference = std::move(reference),
                    .policy =
                        {
                            .light_brand = ColorShade::shade_600,
                            .dark_brand = ColorShade::shade_300,
                            .light_on_brand = ColorShade::shade_950,
                            .dark_on_brand = ColorShade::shade_950,
                        },
                    .tokens = tokens,
                    .light_palette = butter_light,
                    .dark_palette = butter_dark,
                    // 纯 2D 扁平纸卡：零阴影，与 Surface / Toggle / Button 保持完全一致的平面语言。
                    .card_rules = {},
                    .button_rules =
                        {
                            // outlined 按钮采用纸卡底 + 统一细边，利落清爽。
                            ButtonRecipeRule {
                                .selector = {.treatment = ButtonTreatment::outlined},
                                .container_fill = ThemeColor::token(ColorToken::card),
                                .container_border = ThemeColor::token(ColorToken::border),
                                .container_border_width =
                                    ThemeScalar::token(ScalarToken::border_thin),
                                .label_color = ThemeColor::token(ColorToken::foreground),
                            },
                            // tonal 按钮采用柔和暖色底 + 高可读正文色，扁平无阴影。
                            ButtonRecipeRule {
                                .selector = {.treatment = ButtonTreatment::tonal},
                                .container_fill = ThemeColor::mix(
                                    ColorOperand {ColorToken::card},
                                    accent_ref,
                                    ThemeScalar::literal(0.18F)
                                ),
                                .container_border =
                                    ThemeColor::with_alpha(accent_ref, ThemeScalar::literal(0.32F)),
                                .container_border_width = ThemeScalar::literal(1.0F),
                                .label_color = ThemeColor::token(ColorToken::foreground),
                            },
                        },
                    .badge_rules =
                        {
                            // 实心徽章沿用纸卡细边，描边变体保留各自的语义色。
                            BadgeRecipeRule {
                                .container_border = ThemeColor::token(ColorToken::border),
                                .container_border_width = ThemeScalar::literal(1.0F),
                                .treatment = BadgeTreatment::filled,
                            },
                        },
                    .dialog_rules = {
                        // 暖炭遮罩 + 清晰扁平纸卡边框。
                        DialogRecipeRule {
                            .scrim = ThemeColor::literal(NanColor::from_hex(0x141210, 0.44F)),
                            .panel_fill = ThemeColor::token(ColorToken::popover),
                            .panel_border = ThemeColor::token(ColorToken::border),
                            .panel_border_width = ThemeScalar::token(ScalarToken::border_thin),
                        },
                    },
                }
            );
        }

        // ─── fluent：Fluent 2 / Windows（冷灰中性 + 蓝色 accent，扁平锐角、8px 网格）───
        // 蓝 accent 在亮色下较深（白字）、暗色下较浅（深字），故 on_brand 随外观翻转。
        {
            auto reference = default_reference_palette();
            reference.neutral = nan_color_scale({
                .shade_50 = 0xF3F3F3, // 亮背景（近白冷灰）
                .shade_100 = 0xFFFFFF, // 亮表面（纯白）
                .shade_200 = 0xEBEBEB, // 表面变体
                .shade_300 = 0xE0E0E0, // outline 变体
                .shade_400 = 0xC8C8C8, // 暗 on_surface_variant
                .shade_500 = 0xA0A0A0, // outline（亮）
                .shade_600 = 0x808080, // outline（暗）
                .shade_700 = 0x616161, // on_surface_variant（亮，fluentui gray）
                .shade_800 = 0x424242, // 表面变体（暗，fluentui gray）
                .shade_900 = 0x2B2B2B, // 暗表面
                .shade_950 = 0x202020, // 暗背景 / 文字
            });
            reference.primary = nan_color_scale({
                .shade_50 = 0xFFFFFF, // on-primary（亮）
                .shade_100 = 0xE0F1FF,
                .shade_200 = 0xC2E5FF,
                .shade_300 = 0x4CC2FF, // 暗品牌（Fluent 亮蓝）
                .shade_400 = 0x2B88D8,
                .shade_500 = 0x0067C0, // 亮品牌（Fluent 蓝）
                .shade_600 = 0x005AA3,
                .shade_700 = 0x004A86,
                .shade_800 = 0x003A6A,
                .shade_900 = 0x002A4F,
                .shade_950 = 0x0A1F33, // on-primary（暗）
            });

            NanTokens tokens {};
            tokens.radius.sm = 4.0F;
            tokens.radius.md = 8.0F;
            tokens.radius.lg = 12.0F;

            families.push_back(
                ThemeFamilyDefinition {
                    .name = "fluent",
                    .reference = std::move(reference),
                    .policy =
                        {
                            .light_brand = ColorShade::shade_500,
                            .dark_brand = ColorShade::shade_300,
                            .light_on_brand = ColorShade::shade_50,
                            .dark_on_brand = ColorShade::shade_950,
                        },
                    .tokens = tokens,
                    .badge_rules = {
                        // 两套外观的 error_foreground 都是深色，略提亮红底以满足正文对比度。
                        BadgeRecipeRule {
                            .container_fill = ThemeColor::mix(
                                ColorToken::error,
                                ColorToken::warning,
                                ThemeScalar::literal(0.12F)
                            ),
                            .tone = BadgeTone::danger,
                            .treatment = BadgeTreatment::filled,
                        },
                        // 浅色 secondary 接近白色表面，仅加深新增的描边变体底色。
                        BadgeRecipeRule {
                            .container_fill = ThemeColor::mix(
                                ColorToken::secondary,
                                ColorToken::secondary_foreground,
                                ThemeScalar::literal(0.05F)
                            ),
                            .treatment = BadgeTreatment::outlined,
                        },
                    },
                }
            );
        }

        // ─── material：Material 3（灰紫中性 + 紫主色 + 粉辅色，圆角、4px 密度）───
        {
            auto reference = default_reference_palette();
            reference.neutral = nan_color_scale({
                .shade_50 = 0xFEF7FF, // 亮背景（M3 surface）
                .shade_100 = 0xFFFFFF, // 亮表面（surface-container-lowest）
                .shade_200 = 0xE7E0EC, // 表面变体（M3 surface-variant）
                .shade_300 = 0xCAC4D0, // outline 变体（M3 outline-variant）
                .shade_400 = 0xCAC4D0, // 暗 on_surface_variant（M3 对称翻转）
                .shade_500 = 0x79747E, // outline（亮，M3）
                .shade_600 = 0x938F99, // outline（暗，M3 更亮）
                .shade_700 = 0x49454F, // on_surface_variant（亮）
                .shade_800 = 0x49454F, // 表面变体 / outline 变体（暗）
                .shade_900 = 0x211F26, // 暗表面（surface-container）
                .shade_950 = 0x141218, // 暗背景（M3 surface）
            });
            reference.primary = nan_color_scale({
                .shade_50 = 0xFFFFFF, // on-primary（亮，tone 100）
                .shade_100 = 0xF6EDFF, // tone 95
                .shade_200 = 0xEADDFF, // tone 90（primary-container）
                .shade_300 = 0xD0BCFF, // 暗品牌（tone 80）
                .shade_400 = 0xB69DF8, // tone 70
                .shade_500 = 0x6750A4, // 亮品牌（tone 40）
                .shade_600 = 0x54408C, // tone ~34
                .shade_700 = 0x453275, // tone ~28
                .shade_800 = 0x38245F, // tone ~23
                .shade_900 = 0x21005D, // tone 10（on-primary-container）
                .shade_950 = 0x381E72, // on-primary（暗，tone 20）
            });
            reference.tertiary = nan_color_scale({
                .shade_50 = 0xFFF8F9,
                .shade_100 = 0xFFE1E6,
                .shade_200 = 0xFFC4D0,
                .shade_300 = 0xEFB8C8, // 暗辅色（M3 粉）
                .shade_400 = 0xE89BB0,
                .shade_500 = 0x7D5260, // 亮辅色（M3 紫红）
                .shade_600 = 0x66434F,
                .shade_700 = 0x53363F,
                .shade_800 = 0x402A31,
                .shade_900 = 0x2E1E24,
                .shade_950 = 0x1D1216,
            });

            NanTokens tokens {};
            tokens.radius.sm = 8.0F;
            tokens.radius.md = 12.0F;
            tokens.radius.lg = 16.0F;

            families.push_back(
                ThemeFamilyDefinition {
                    .name = "material",
                    .reference = std::move(reference),
                    .policy =
                        {
                            .light_brand = ColorShade::shade_500,
                            .dark_brand = ColorShade::shade_300,
                            .light_on_brand = ColorShade::shade_50,
                            .dark_on_brand = ColorShade::shade_950,
                        },
                    .tokens = tokens,
                }
            );
        }

        return families;
    }

    auto build_family_design_system(const ThemeFamilyDefinition& family) -> DesignSystem {
        auto system = default_design_system();
        system.tokens = family.tokens;
        system.light = family.light_palette.has_value()
            ? NanColorScheme {*family.light_palette}
            : make_color_scheme(family.reference, ColorAppearance::light, family.policy);
        system.dark = family.dark_palette.has_value()
            ? NanColorScheme {*family.dark_palette}
            : make_color_scheme(family.reference, ColorAppearance::dark, family.policy);
        for (const auto& rule: family.card_rules) {
            system.components.card.rules.push_back(rule);
        }
        for (const auto& rule: family.button_rules) {
            system.components.button.rules.push_back(rule);
        }
        for (const auto& rule: family.badge_rules) {
            system.components.badge.rules.push_back(rule);
        }
        for (const auto& rule: family.dialog_rules) {
            system.components.dialog.rules.push_back(rule);
        }
        return system;
    }

    void register_default_theme_families(ThemeManager& manager) {
        for (const auto& family: default_theme_families()) {
            const auto group = ThemeFamilyId::parse("nandina:" + family.name).value();
            const auto exists =
                std::ranges::any_of(manager.catalog().families(), [&group](const auto& entry) {
                    return entry.id == group;
                });
            if (!exists) {
                auto result = manager.register_family({group, family.name});
                if (!result) {
                    throw std::logic_error(describe(result.error()));
                }
            }
            const auto system = build_family_design_system(family);
            for (auto appearance: {ColorAppearance::light, ColorAppearance::dark}) {
                const auto suffix = appearance == ColorAppearance::light ? "/light" : "/dark";
                const auto id = ThemeSchemeId::parse("nandina:" + family.name + suffix).value();
                if (manager.catalog().find(id)) {
                    continue;
                }
                auto result = manager.register_scheme(
                    {id,
                     family.name + suffix,
                     appearance,
                     group,
                     std::make_shared<const ThemeSchemeContent>(
                         ThemeSchemeContent::from(system, appearance)
                     )}
                );
                if (!result) {
                    throw std::logic_error(describe(result.error()));
                }
            }
        }
    }
} // namespace nandina::theme
