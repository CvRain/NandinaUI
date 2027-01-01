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
        // 统一 2D 扁平纸卡美学（零柔阴影，全控件共享利落 1px 描边与清晰的表面明度阶梯）：
        // - 亮色采用四阶暖纸层次：柔和暖纸画布 #F6F0E4 → 暖象牙侧栏 #FCF8EF → 纯净暖白纸卡 #FFFDF9
        //   → 纯白浮层 #FFFFFF；品牌主色改用深烘焦糖琥珀 #B25008 配暖白字 #FFFDF9（WCAG 5.1:1 /
        //   APCA -79，较旧橙底黑字感知可读性翻倍，且对背景达 4.58:1 保证 link 文本 AA 可读）；
        //   次级贴片 #E6DCC7 摆脱牛皮纸发脏感，hover/选中高亮 #EED9AA 收敛为温润淡黄油色；
        // - 暗色采用微暖 espresso 炭黑递增阶梯：#171512 → #1F1C18 → #26221D → #2E2923（muted 高于
        //   card 避免卡片内进度条/滑轨/骨架隐身）→ secondary #38322A → accent #493E2D；品牌主色收为
        //   醇润黄油金 #F0AE42，与日光黄 warning #F5D25E 明确分离，半透明暖象牙细边收敛至 17%。
        {
            auto reference = default_reference_palette();
            reference.neutral = nan_color_scale({
                .shade_50 = 0xFFFDF9, // 亮色纯净暖白纸卡
                .shade_100 = 0xF6F0E4, // 亮色柔和暖纸画布
                .shade_200 = 0xE6DCC7, // 亮色轻盈燕麦次级贴片（secondary）
                .shade_300 = 0xD6C8B0, // 亮色利落暖砂细边
                .shade_400 = 0xAEA596, // 暗色次文本
                .shade_500 = 0x8C8275, // 中暖石
                .shade_600 = 0x70675C, // 深暖石
                .shade_700 = 0x5E5448, // 亮色次文本
                .shade_800 = 0x38322A, // 暗色暖炭次级胶囊
                .shade_900 = 0x26221D, // 暗色暖炭扁平卡片
                .shade_950 = 0x171512, // 暗色清澈暖炭画布（微暖 espresso，不发泥）
            });
            reference.primary = nan_color_scale({
                .shade_50 = 0xFFFDF9, // 亮色焦糖主色上的暖白前景
                .shade_100 = 0xFEF3C7,
                .shade_200 = 0xFDE29B,
                .shade_300 = 0xF0AE42, // 暗色醇润黄油金（告别荧光黄过曝与 warning 撞色）
                .shade_400 = 0xE59624,
                .shade_500 = 0xCE7210,
                .shade_600 = 0xB25008, // 亮色焦糖暖琥珀（配暖白字 5.11:1，对画布 4.58:1）
                .shade_700 = 0x944107,
                .shade_800 = 0x763306,
                .shade_900 = 0x522305,
                .shade_950 = 0x1B140A, // 暗色深烘焙墨前景
            });
            reference.tertiary = nan_color_scale({
                .shade_50 = 0xFAF7FF,
                .shade_100 = 0xEDE9FE,
                .shade_200 = 0xDDD6FE,
                .shade_300 = 0xBEA8FA,
                .shade_400 = 0x9F83F0,
                .shade_500 = 0x8364DB,
                .shade_600 = 0x6D4EC2,
                .shade_700 = 0x573CA3,
                .shade_800 = 0x432D80,
                .shade_900 = 0x2F1F5C,
                .shade_950 = 0x1C1236,
            });

            const auto butter_light = SemanticColorSpec {
                .background = NanColor::from_hex(0xF6F0E4),
                .foreground = NanColor::from_hex(0x241E18),
                .card = NanColor::from_hex(0xFFFDF9),
                .card_foreground = NanColor::from_hex(0x241E18),
                .popover = NanColor::from_hex(0xFFFFFF),
                .popover_foreground = NanColor::from_hex(0x241E18),
                .primary = NanColor::from_hex(0xB25008),
                .primary_foreground = NanColor::from_hex(0xFFFDF9),
                .secondary = NanColor::from_hex(0xE6DCC7),
                .secondary_foreground = NanColor::from_hex(0x241E18),
                .muted = NanColor::from_hex(0xEFE8D9),
                .muted_foreground = NanColor::from_hex(0x5E5448),
                .accent = NanColor::from_hex(0xEED9AA),
                .accent_foreground = NanColor::from_hex(0x281D0D),
                .destructive = NanColor::from_hex(0xC2352B),
                .destructive_foreground = NanColor::from_hex(0xFFFDF9),
                .border = NanColor::from_hex(0xD6C8B0),
                .input = NanColor::from_hex(0xC7B698),
                .ring = NanColor::from_hex(0xB25008),
                // 四阶 2D 扁平纸面：background(#F6F0E4) < surface(#FCF8EF) < card(#FFFDF9) < popover(#FFFFFF)。
                .surface = NanColor::from_hex(0xFCF8EF),
                .surface_foreground = NanColor::from_hex(0x241E18),
                .surface_variant = NanColor::from_hex(0xEFE8D9),
                .surface_variant_foreground = NanColor::from_hex(0x5E5448),
                .tertiary = NanColor::from_hex(0x6D4EC2),
                .tertiary_foreground = NanColor::from_hex(0xFFFDF9),
                .success = NanColor::from_hex(0x1D784C),
                .success_foreground = NanColor::from_hex(0xFFFDF9),
                .warning = NanColor::from_hex(0xC68108),
                .warning_foreground = NanColor::from_hex(0x1E1406),
                .error = NanColor::from_hex(0xC2352B),
                .error_foreground = NanColor::from_hex(0xFFFDF9),
                .info = NanColor::from_hex(0x2762B8),
                .info_foreground = NanColor::from_hex(0xFFFDF9),
                .selection = NanColor::from_hex(0xD98B1C, 0.24F),
            };

            const auto butter_dark = SemanticColorSpec {
                .background = NanColor::from_hex(0x171512),
                .foreground = NanColor::from_hex(0xF4EFE6),
                .card = NanColor::from_hex(0x26221D),
                .card_foreground = NanColor::from_hex(0xF4EFE6),
                .popover = NanColor::from_hex(0x2E2923),
                .popover_foreground = NanColor::from_hex(0xF4EFE6),
                .primary = NanColor::from_hex(0xF0AE42),
                .primary_foreground = NanColor::from_hex(0x1B140A),
                .secondary = NanColor::from_hex(0x38322A),
                .secondary_foreground = NanColor::from_hex(0xF4EFE6),
                // muted 与 popover 同档且高于 card，确保卡片内的进度条/滑轨/骨架/表头清晰可见。
                .muted = NanColor::from_hex(0x2E2923),
                .muted_foreground = NanColor::from_hex(0xAEA596),
                .accent = NanColor::from_hex(0x493E2D),
                .accent_foreground = NanColor::from_hex(0xFFF7E8),
                .destructive = NanColor::from_hex(0xEE6A60),
                .destructive_foreground = NanColor::from_hex(0x1E0D0C),
                // 克制半透明暖象牙细边：在各暖炭层级上均匀清晰，避免线框过亮杂乱。
                .border = NanColor::from_hex(0xF4EAD6, 0.17F),
                .input = NanColor::from_hex(0xF4EAD6, 0.24F),
                .ring = NanColor::from_hex(0xF0AE42),
                .surface = NanColor::from_hex(0x1F1C18),
                .surface_foreground = NanColor::from_hex(0xF4EFE6),
                .surface_variant = NanColor::from_hex(0x2E2923),
                .surface_variant_foreground = NanColor::from_hex(0xAEA596),
                .tertiary = NanColor::from_hex(0xBEA8FA),
                .tertiary_foreground = NanColor::from_hex(0x1C1236),
                .success = NanColor::from_hex(0x4CC992),
                .success_foreground = NanColor::from_hex(0x0C2117),
                // 偏黄明亮日光金，与主品牌黄油金 #F0AE42 保持明显色相与明度区分。
                .warning = NanColor::from_hex(0xF5D25E),
                .warning_foreground = NanColor::from_hex(0x1B140A),
                .error = NanColor::from_hex(0xEE6A60),
                .error_foreground = NanColor::from_hex(0x1E0D0C),
                .info = NanColor::from_hex(0x6EB0F7),
                .info_foreground = NanColor::from_hex(0x0D1B30),
                .selection = NanColor::from_hex(0xF0AE42, 0.24F),
            };

            NanTokens tokens {};
            // 2D 扁平纸卡圆角（6/10/14）：克制温润而不臃肿。
            tokens.radius.sm = 6.0F;
            tokens.radius.md = 10.0F;
            tokens.radius.lg = 14.0F;
            // 像素对齐的利落纸边（1.0/2.0）：在 1x 桌面屏上杜绝 1.5px 亚像素发虚与厚重框线。
            tokens.border.thin = 1.0F;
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
                            .light_on_brand = ColorShade::shade_50,
                            .dark_on_brand = ColorShade::shade_950,
                        },
                    .tokens = tokens,
                    .light_palette = butter_light,
                    .dark_palette = butter_dark,
                    // 纯 2D 扁平纸卡：零阴影，与 Surface / Toggle / Button 保持完全一致的平面语言。
                    .card_rules = {},
                    .button_rules =
                        {
                            // outlined 按钮采用纸卡底 + 统一 1px 细边，利落清爽。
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
                                    ThemeScalar::literal(0.16F)
                                ),
                                .container_border =
                                    ThemeColor::with_alpha(accent_ref, ThemeScalar::literal(0.32F)),
                                .container_border_width =
                                    ThemeScalar::token(ScalarToken::border_thin),
                                .label_color = ThemeColor::token(ColorToken::foreground),
                            },
                        },
                    .badge_rules =
                        {
                            // 实心徽章沿用纸卡 1px 细边，描边变体保留各自的语义色。
                            BadgeRecipeRule {
                                .container_border = ThemeColor::token(ColorToken::border),
                                .container_border_width =
                                    ThemeScalar::token(ScalarToken::border_thin),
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

    namespace
    {
        [[nodiscard]] auto builtin_family_display_name(const std::string_view name) -> std::string {
            if (name == "butter") {
                return "Butter";
            }
            if (name == "fluent") {
                return "Fluent";
            }
            if (name == "material") {
                return "Material";
            }
            return std::string(name);
        }
    } // namespace

    void register_default_theme_families(ThemeManager& manager) {
        for (const auto& family: default_theme_families()) {
            const auto group = ThemeFamilyId::parse("nandina:" + family.name).value();
            const auto exists =
                std::ranges::any_of(manager.catalog().families(), [&group](const auto& entry) {
                    return entry.id == group;
                });
            if (!exists) {
                auto result =
                    manager.register_family({group, builtin_family_display_name(family.name)});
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
