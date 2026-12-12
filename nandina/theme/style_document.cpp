//
// theme/style_document — styles.toml data compiled into the runtime theme objects.
//

#include "style_document.hpp"

#include "../foundation/named_color.hpp"
#include "detail/style_import.hpp"

#include <toml++/toml.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <sstream>
#include <stdexcept>

namespace nandina::theme
{
    namespace
    {
        [[nodiscard]] auto number(const toml::node& node, std::string_view field) -> float {
            if (const auto value = node.value<double>()) {
                return static_cast<float>(*value);
            }
            if (const auto value = node.value<std::int64_t>()) {
                return static_cast<float>(*value);
            }
            throw std::runtime_error(std::string(field) + " must be a number");
        }

        [[nodiscard]] auto color(const toml::node& node, std::string_view field) -> NanColor {
            const auto* values = node.as_array();
            if (values == nullptr || (values->size() != 3 && values->size() != 4)) {
                throw std::runtime_error(
                    std::string(field) + " must be [light, chroma, hue] or include alpha"
                );
            }
            return nan_color(
                number(*values->get(0), field),
                number(*values->get(1), field),
                number(*values->get(2), field),
                values->size() == 4 ? number(*values->get(3), field) : 1.0F
            );
        }

        /// 颜色字面量：命名颜色字符串或 [light, chroma, hue(, alpha)] 数组。
        /// 引用形式（`$palette.*` / `$palettes.*`）由各自调用点单独处理，不在这里回退。
        [[nodiscard]] auto literal_color(const toml::node& node, std::string_view field)
            -> NanColor {
            if (const auto name = node.value<std::string_view>()) {
                if (name->starts_with("$")) {
                    throw std::runtime_error(
                        std::string(field) + ": references are not accepted as a color literal"
                    );
                }
                if (const auto named = foundation::nan_named_color(*name)) {
                    return *named;
                }
                throw std::runtime_error(
                    std::string(field) + ": unknown named color \"" + std::string(*name) + "\""
                );
            }
            return color(node, field);
        }

        constexpr std::array<std::pair<std::string_view, ColorShade>, NanColorScale::stop_count>
            color_shades {{
                {"50", ColorShade::shade_50},
                {"100", ColorShade::shade_100},
                {"200", ColorShade::shade_200},
                {"300", ColorShade::shade_300},
                {"400", ColorShade::shade_400},
                {"500", ColorShade::shade_500},
                {"600", ColorShade::shade_600},
                {"700", ColorShade::shade_700},
                {"800", ColorShade::shade_800},
                {"900", ColorShade::shade_900},
                {"950", ColorShade::shade_950},
            }};

        [[nodiscard]] auto parse_color_scale(const toml::table& table, std::string_view field)
            -> NanColorScale {
            NanColorScale scale;
            for (const auto& [name, shade]: color_shades) {
                const auto* node = table.get(name);
                if (node == nullptr) {
                    throw std::runtime_error(
                        std::string(field) + "." + std::string(name) + " is required"
                    );
                }
                scale.at(shade) =
                    literal_color(*node, std::string(field) + "." + std::string(name));
            }
            return scale;
        }

        void parse_reference_scale(
            const toml::table& table,
            std::string_view name,
            NanColorScale& scale,
            std::string_view field
        ) {
            if (const auto* values = table[name].as_table()) {
                scale = parse_color_scale(*values, std::string(field) + "." + std::string(name));
            }
        }

        [[nodiscard]] auto parse_reference_palette(const toml::table& table, std::string_view field)
            -> NanReferencePalette {
            NanReferencePalette palette;
            parse_reference_scale(table, "primary", palette.primary, field);
            parse_reference_scale(table, "secondary", palette.secondary, field);
            parse_reference_scale(table, "tertiary", palette.tertiary, field);
            parse_reference_scale(table, "neutral", palette.neutral, field);
            parse_reference_scale(table, "success", palette.success, field);
            parse_reference_scale(table, "warning", palette.warning, field);
            parse_reference_scale(table, "error", palette.error, field);
            return palette;
        }

        [[nodiscard]] auto
        reference_scale(const NanReferencePalette& palette, std::string_view name)
            -> const NanColorScale* {
            if (name == "primary")
                return &palette.primary;
            if (name == "secondary")
                return &palette.secondary;
            if (name == "tertiary")
                return &palette.tertiary;
            if (name == "neutral")
                return &palette.neutral;
            if (name == "success")
                return &palette.success;
            if (name == "warning")
                return &palette.warning;
            if (name == "error")
                return &palette.error;
            return nullptr;
        }

        [[nodiscard]] auto color_shade(std::string_view name) -> std::optional<ColorShade> {
            for (const auto& [candidate, shade]: color_shades) {
                if (candidate == name)
                    return shade;
            }
            return std::nullopt;
        }

        [[nodiscard]] auto palette_reference(
            std::string_view value,
            const std::map<std::string, NanReferencePalette, std::less<>>& palettes,
            std::string_view field
        ) -> std::optional<NanColor> {
            constexpr std::string_view prefix = "$palettes.";
            if (!value.starts_with(prefix))
                return std::nullopt;
            const auto original = value;
            value.remove_prefix(prefix.size());
            const auto first = value.find('.');
            const auto second = first == std::string_view::npos ? std::string_view::npos
                                                                : value.find('.', first + 1);
            if (first == std::string_view::npos || second == std::string_view::npos) {
                throw std::runtime_error(
                    std::string(field) + ": palette reference \"" + std::string(original)
                    + "\" must include palette, scale, and shade"
                );
            }
            const auto found = palettes.find(value.substr(0, first));
            if (found == palettes.end()) {
                throw std::runtime_error(
                    std::string(field) + ": palette reference uses an unknown palette \""
                    + std::string(value.substr(0, first)) + "\""
                );
            }
            const auto* scale =
                reference_scale(found->second, value.substr(first + 1, second - first - 1));
            const auto shade = color_shade(value.substr(second + 1));
            if (scale == nullptr || !shade) {
                throw std::runtime_error(
                    std::string(field) + ": palette reference uses an unknown scale or shade"
                );
            }
            return scale->at(*shade);
        }

        void assign_color(
            const toml::table& table,
            std::string_view key,
            NanColor& target,
            const std::map<std::string, NanReferencePalette, std::less<>>& palettes,
            std::string_view path
        ) {
            const auto* node = table.get(key);
            if (node == nullptr) {
                return;
            }
            const std::string field = std::string(path) + "." + std::string(key);
            if (const auto reference = node->value<std::string_view>()) {
                // Reference forms keep their own semantics; a failed match never falls back
                // to a named-color literal.
                if (reference->starts_with("$")) {
                    const auto resolved = palette_reference(*reference, palettes, field);
                    if (!resolved) {
                        throw std::runtime_error(
                            field + ": unknown color reference \"" + std::string(*reference) + "\""
                        );
                    }
                    target = *resolved;
                    return;
                }
            }
            target = literal_color(*node, field);
        }

        void assign_scalar(const toml::table& table, std::string_view key, float& target) {
            if (const auto* node = table.get(key)) {
                target = number(*node, key);
            }
        }

        /**
         * 解析 `[themes.<name>.palette]`。
         *
         * 只接受 shadcn 规范角色名（`foreground` / `card` / `muted` / `accent` …）；
         * 旧兼容别名（`on_*` / `outline*` / `focus_ring`）已在 1.0 收口批移除。
         */
        /// 1.0 收口批移除的旧调色板别名 → 规范名；出现在 styles.toml 时直接报迁移错误。
        [[nodiscard]] auto removed_palette_alias(std::string_view key)
            -> std::optional<std::string_view> {
            if (key == "on_background")
                return "foreground";
            if (key == "on_primary")
                return "primary_foreground";
            if (key == "on_secondary")
                return "secondary_foreground";
            if (key == "on_tertiary")
                return "tertiary_foreground";
            if (key == "on_surface")
                return "surface_foreground";
            if (key == "on_surface_variant")
                return "surface_variant_foreground";
            if (key == "on_muted")
                return "muted_foreground";
            if (key == "outline")
                return "border";
            if (key == "outline_variant")
                return "surface_variant";
            if (key == "on_success")
                return "success_foreground";
            if (key == "on_warning")
                return "warning_foreground";
            if (key == "on_error")
                return "error_foreground";
            if (key == "on_info")
                return "info_foreground";
            if (key == "focus_ring")
                return "ring";
            return std::nullopt;
        }

        void parse_palette(
            const toml::table& table,
            NanColorScheme& palette,
            const std::map<std::string, NanReferencePalette, std::less<>>& palettes,
            std::string_view path
        ) {
            for (const auto& [key, node]: table) {
                (void)node;
                if (const auto replacement = removed_palette_alias(key)) {
                    throw std::runtime_error(
                        std::string(path) + "." + std::string(key)
                        + " is a removed palette alias; use `" + std::string(*replacement)
                        + "` instead"
                    );
                }
            }
            std::vector<SemanticColorOverride> overrides;
            const auto assign = [&](ColorToken role) {
                const auto key = color_token_name(role);
                if (!table.contains(key)) {
                    return;
                }
                auto value = semantic_color(palette, role);
                assign_color(table, key, value, palettes, path);
                overrides.push_back({role, std::move(value)});
            };

            // Every resolved override shares the C++ validation and commit path.
            assign(ColorToken::background);
            assign(ColorToken::foreground);
            assign(ColorToken::card);
            assign(ColorToken::card_foreground);
            assign(ColorToken::popover);
            assign(ColorToken::popover_foreground);
            assign(ColorToken::primary);
            assign(ColorToken::primary_foreground);
            assign(ColorToken::secondary);
            assign(ColorToken::secondary_foreground);
            assign(ColorToken::muted);
            assign(ColorToken::muted_foreground);
            assign(ColorToken::accent);
            assign(ColorToken::accent_foreground);
            assign(ColorToken::destructive);
            assign(ColorToken::destructive_foreground);
            assign(ColorToken::border);
            assign(ColorToken::input);
            assign(ColorToken::ring);
            assign(ColorToken::surface);
            assign(ColorToken::surface_foreground);
            assign(ColorToken::surface_variant);
            assign(ColorToken::surface_variant_foreground);
            assign(ColorToken::tertiary);
            assign(ColorToken::tertiary_foreground);
            assign(ColorToken::success);
            assign(ColorToken::success_foreground);
            assign(ColorToken::warning);
            assign(ColorToken::warning_foreground);
            assign(ColorToken::error);
            assign(ColorToken::error_foreground);
            assign(ColorToken::info);
            assign(ColorToken::info_foreground);
            assign(ColorToken::selection);

            if (const auto result = apply_semantic_colors(palette, overrides); !result) {
                throw std::runtime_error(
                    std::string(path) + "." + std::string(color_token_name(result.error().role))
                    + ": " + std::string(describe(result.error()))
                );
            }
        }

        /// 1.0 收口批移除的旧排版字号 token → 规范语义 role 名。
        [[nodiscard]] auto removed_typography_label_token(std::string_view key)
            -> std::optional<std::string_view> {
            if (key == "label_sm")
                return "label";
            if (key == "label_md")
                return "body";
            if (key == "label_lg")
                return "subtitle";
            return std::nullopt;
        }

        void parse_tokens(const toml::table& table, NanTokens& tokens, std::string_view path) {
            if (const auto* values = table["spacing"].as_table()) {
                assign_scalar(*values, "xs", tokens.spacing.xs);
                assign_scalar(*values, "sm", tokens.spacing.sm);
                assign_scalar(*values, "md", tokens.spacing.md);
                assign_scalar(*values, "lg", tokens.spacing.lg);
                assign_scalar(*values, "xl", tokens.spacing.xl);
            }
            if (const auto* values = table["radius"].as_table()) {
                assign_scalar(*values, "sm", tokens.radius.sm);
                assign_scalar(*values, "md", tokens.radius.md);
                assign_scalar(*values, "lg", tokens.radius.lg);
                assign_scalar(*values, "full", tokens.radius.full);
            }
            if (const auto* values = table["border"].as_table()) {
                assign_scalar(*values, "thin", tokens.border.thin);
                assign_scalar(*values, "medium", tokens.border.medium);
                assign_scalar(*values, "focus_ring", tokens.border.focus_ring);
            }
            if (const auto* values = table["opacity"].as_table()) {
                assign_scalar(*values, "disabled", tokens.opacity.disabled);
                assign_scalar(*values, "hover_overlay", tokens.opacity.hover_overlay);
                assign_scalar(*values, "pressed_overlay", tokens.opacity.pressed_overlay);
            }
            if (const auto* values = table["typography"].as_table()) {
                for (const auto& [key, node]: *values) {
                    (void)node;
                    if (const auto role = removed_typography_label_token(key.str())) {
                        throw std::runtime_error(
                            std::string(path) + ".typography." + std::string(key.str())
                            + " is a removed typography token; override `roles."
                            + std::string(*role) + "` under the theme instead"
                        );
                    }
                }
            }
        }

        [[nodiscard]] auto role_from_name(std::string_view name) -> std::optional<TypographyRole> {
            for (std::size_t index = 0; index < typography_role_count; ++index) {
                const auto role = static_cast<TypographyRole>(index);
                if (typography_role_name(role) == name) {
                    return role;
                }
            }
            return std::nullopt;
        }

        [[nodiscard]] auto text_size_from_name(std::string_view name) -> std::optional<TextSize> {
            for (std::size_t index = 0; index < text_size_count; ++index) {
                const auto size = static_cast<TextSize>(index);
                if (text_size_name(size) == name) {
                    return size;
                }
            }
            return std::nullopt;
        }

        [[nodiscard]] auto leading_from_name(std::string_view name) -> std::optional<Leading> {
            for (std::size_t index = 0; index < leading_count; ++index) {
                const auto leading = static_cast<Leading>(index);
                if (leading_name(leading) == name) {
                    return leading;
                }
            }
            return std::nullopt;
        }

        [[nodiscard]] auto slant_from_name(std::string_view name) -> std::optional<FontSlant> {
            if (name == "normal") {
                return FontSlant::normal;
            }
            if (name == "italic") {
                return FontSlant::italic;
            }
            if (name == "oblique") {
                return FontSlant::oblique;
            }
            return std::nullopt;
        }

        /// Per-theme semantic role table override:
        /// `[themes.<name>.roles.<role>]` with optional size/leading/weight/slant fields.
        void parse_role_overrides(
            const toml::table& table,
            NanTypeScale& scale,
            const std::string_view path
        ) {
            for (const auto& [name, node]: table) {
                const std::string role_path = std::string(path) + "." + std::string(name.str());
                const auto* role_table = node.as_table();
                if (role_table == nullptr) {
                    throw std::runtime_error(role_path + " must be a table");
                }
                const auto role = role_from_name(name.str());
                if (!role) {
                    throw std::runtime_error(role_path + ": unknown typography role");
                }
                auto& style = scale.roles[typography_role_index(*role)];
                if (const auto value = (*role_table)["size"]) {
                    const auto text = value.value<std::string_view>();
                    if (!text) {
                        throw std::runtime_error(role_path + ".size must be a string");
                    }
                    const auto size = text_size_from_name(*text);
                    if (!size) {
                        throw std::runtime_error(
                            role_path + ".size: unknown TextSize \"" + std::string(*text) + "\""
                        );
                    }
                    style.size = *size;
                }
                if (const auto value = (*role_table)["leading"]) {
                    const auto text = value.value<std::string_view>();
                    if (!text) {
                        throw std::runtime_error(role_path + ".leading must be a string");
                    }
                    const auto leading = leading_from_name(*text);
                    if (!leading) {
                        throw std::runtime_error(
                            role_path + ".leading: unknown Leading \"" + std::string(*text) + "\""
                        );
                    }
                    style.leading = *leading;
                }
                if (const auto value = (*role_table)["weight"]) {
                    const auto weight = value.value<std::int64_t>();
                    if (!weight || *weight < 1 || *weight > 1000) {
                        throw std::runtime_error(
                            role_path + ".weight must be an integer in [1, 1000]"
                        );
                    }
                    style.font_weight = static_cast<int>(*weight);
                }
                if (const auto value = (*role_table)["slant"]) {
                    const auto text = value.value<std::string_view>();
                    if (!text) {
                        throw std::runtime_error(role_path + ".slant must be a string");
                    }
                    const auto slant = slant_from_name(*text);
                    if (!slant) {
                        throw std::runtime_error(
                            role_path + ".slant must be normal, italic, or oblique"
                        );
                    }
                    style.slant = *slant;
                }
            }
        }

        [[nodiscard]] auto color_token(std::string_view value) -> std::optional<ColorToken> {
            constexpr std::string_view prefix = "$palette.";
            if (!value.starts_with(prefix)) {
                return std::nullopt;
            }
            const std::string_view role_name = value.substr(prefix.size());
            constexpr std::array<ColorToken, 34> all_tokens {{
                ColorToken::background,
                ColorToken::foreground,
                ColorToken::card,
                ColorToken::card_foreground,
                ColorToken::popover,
                ColorToken::popover_foreground,
                ColorToken::primary,
                ColorToken::primary_foreground,
                ColorToken::secondary,
                ColorToken::secondary_foreground,
                ColorToken::muted,
                ColorToken::muted_foreground,
                ColorToken::accent,
                ColorToken::accent_foreground,
                ColorToken::destructive,
                ColorToken::destructive_foreground,
                ColorToken::border,
                ColorToken::input,
                ColorToken::ring,
                ColorToken::surface,
                ColorToken::surface_foreground,
                ColorToken::surface_variant,
                ColorToken::surface_variant_foreground,
                ColorToken::tertiary,
                ColorToken::tertiary_foreground,
                ColorToken::success,
                ColorToken::success_foreground,
                ColorToken::warning,
                ColorToken::warning_foreground,
                ColorToken::error,
                ColorToken::error_foreground,
                ColorToken::info,
                ColorToken::info_foreground,
                ColorToken::selection,
            }};
            for (const ColorToken token: all_tokens) {
                if (color_token_name(token) == role_name) {
                    return token;
                }
            }
            return std::nullopt;
        }

        [[nodiscard]] auto scalar_token(std::string_view value) -> std::optional<ScalarToken> {
            if (value == "$tokens.spacing.xs")
                return ScalarToken::spacing_xs;
            if (value == "$tokens.spacing.sm")
                return ScalarToken::spacing_sm;
            if (value == "$tokens.spacing.md")
                return ScalarToken::spacing_md;
            if (value == "$tokens.spacing.lg")
                return ScalarToken::spacing_lg;
            if (value == "$tokens.spacing.xl")
                return ScalarToken::spacing_xl;
            if (value == "$tokens.radius.sm")
                return ScalarToken::radius_sm;
            if (value == "$tokens.radius.md")
                return ScalarToken::radius_md;
            if (value == "$tokens.radius.lg")
                return ScalarToken::radius_lg;
            if (value == "$tokens.radius.full")
                return ScalarToken::radius_full;
            if (value == "$tokens.border.thin")
                return ScalarToken::border_thin;
            if (value == "$tokens.border.medium")
                return ScalarToken::border_medium;
            if (value == "$tokens.border.focus_ring")
                return ScalarToken::border_focus_ring;
            if (value == "$tokens.opacity.disabled")
                return ScalarToken::opacity_disabled;
            if (value == "$tokens.opacity.hover_overlay")
                return ScalarToken::opacity_hover_overlay;
            if (value == "$tokens.opacity.pressed_overlay")
                return ScalarToken::opacity_pressed_overlay;
            if (value == "$tokens.typography.role.display")
                return ScalarToken::typography_role_display;
            if (value == "$tokens.typography.role.heading")
                return ScalarToken::typography_role_heading;
            if (value == "$tokens.typography.role.title")
                return ScalarToken::typography_role_title;
            if (value == "$tokens.typography.role.subtitle")
                return ScalarToken::typography_role_subtitle;
            if (value == "$tokens.typography.role.body")
                return ScalarToken::typography_role_body;
            if (value == "$tokens.typography.role.label")
                return ScalarToken::typography_role_label;
            if (value == "$tokens.typography.role.caption")
                return ScalarToken::typography_role_caption;
            if (value == "$tokens.motion.short_duration")
                return ScalarToken::motion_short_duration;
            if (value == "$tokens.motion.medium_duration")
                return ScalarToken::motion_medium_duration;
            if (value == "$tokens.motion.long_duration")
                return ScalarToken::motion_long_duration;
            return std::nullopt;
        }

        [[nodiscard]] auto theme_color(const toml::node& node, std::string_view field)
            -> ThemeColor {
            if (const auto reference = node.value<std::string_view>()) {
                // `$palette.*` keeps its semantic-token meaning; other `$...` forms stay
                // unsupported here rather than being reinterpreted as color names.
                if (reference->starts_with("$palette.")) {
                    if (const auto token = color_token(*reference)) {
                        return ThemeColor::token(*token);
                    }
                    if (const auto replacement = removed_palette_alias(
                            reference->substr(std::string_view("$palette.").size())
                        ))
                    {
                        throw std::runtime_error(
                            std::string(field) + ": \"" + std::string(*reference)
                            + "\" is a removed palette alias; use \"$palette."
                            + std::string(*replacement) + "\" instead"
                        );
                    }
                    throw std::runtime_error(
                        std::string(field) + ": unknown semantic color token \""
                        + std::string(*reference) + "\""
                    );
                }
                if (reference->starts_with("$")) {
                    throw std::runtime_error(
                        std::string(field) + ": unknown color reference \""
                        + std::string(*reference) + "\""
                    );
                }
                if (const auto named = foundation::nan_named_color(*reference)) {
                    return ThemeColor::literal(*named);
                }
                throw std::runtime_error(
                    std::string(field) + ": unknown color token or named color \""
                    + std::string(*reference) + "\""
                );
            }
            return ThemeColor::literal(literal_color(node, field));
        }

        [[nodiscard]] auto theme_scalar(const toml::node& node, std::string_view field)
            -> ThemeScalar {
            if (const auto reference = node.value<std::string_view>()) {
                if (const auto token = scalar_token(*reference)) {
                    return ThemeScalar::token(*token);
                }
                constexpr std::string_view typo_prefix = "$tokens.typography.";
                if (reference->starts_with(typo_prefix)) {
                    if (const auto role =
                            removed_typography_label_token(reference->substr(typo_prefix.size())))
                    {
                        throw std::runtime_error(
                            std::string(field) + ": \"" + std::string(*reference)
                            + "\" is a removed scalar token; use \"$tokens.typography.role."
                            + std::string(*role) + "\" instead"
                        );
                    }
                }
                throw std::runtime_error(std::string(field) + " has an unknown scalar token");
            }
            return ThemeScalar::literal(number(node, field));
        }

        template<typename Enum>
        [[nodiscard]] auto required_enum(
            const toml::table& table,
            std::string_view key,
            const std::map<std::string_view, Enum>& values
        ) -> std::optional<Enum> {
            const auto* node = table.get(key);
            if (node == nullptr)
                return std::nullopt;
            const auto value = node->value<std::string_view>();
            if (!value || !values.contains(*value)) {
                throw std::runtime_error(std::string(key) + " has an unknown value");
            }
            return values.at(*value);
        }

        [[nodiscard]] auto parse_button_rule(const toml::table& table, std::string_view path)
            -> ButtonStyleRule {
            ButtonStyleRule rule;
            rule.selector.tone = required_enum(
                table,
                "tone",
                std::map<std::string_view, ButtonTone> {
                    {"primary", ButtonTone::primary},
                    {"secondary", ButtonTone::secondary},
                    {"neutral", ButtonTone::neutral},
                    {"danger", ButtonTone::danger},
                }
            );
            rule.selector.treatment = required_enum(
                table,
                "treatment",
                std::map<std::string_view, ButtonTreatment> {
                    {"filled", ButtonTreatment::filled},
                    {"tonal", ButtonTreatment::tonal},
                    {"outlined", ButtonTreatment::outlined},
                    {"ghost", ButtonTreatment::ghost},
                    {"link", ButtonTreatment::link},
                }
            );
            rule.selector.size = required_enum(
                table,
                "size",
                std::map<std::string_view, ButtonSize> {
                    {"small", ButtonSize::small},
                    {"medium", ButtonSize::medium},
                    {"large", ButtonSize::large},
                }
            );
            rule.selector.state = required_enum(
                table,
                "state",
                std::map<std::string_view, ButtonVisualState> {
                    {"normal", ButtonVisualState::normal},
                    {"hovered", ButtonVisualState::hovered},
                    {"pressed", ButtonVisualState::pressed},
                    {"focused", ButtonVisualState::focused},
                    {"disabled", ButtonVisualState::disabled},
                }
            );

            if (const auto* value = table.get("background"))
                rule.background = theme_color(*value, std::string(path) + ".background");
            if (const auto* value = table.get("foreground"))
                rule.foreground = theme_color(*value, std::string(path) + ".foreground");
            if (const auto* value = table.get("border_color"))
                rule.border_color = theme_color(*value, std::string(path) + ".border_color");
            if (const auto* value = table.get("focus_ring_color"))
                rule.focus_ring_color =
                    theme_color(*value, std::string(path) + ".focus_ring_color");
            if (const auto* value = table.get("border_width"))
                rule.border_width = theme_scalar(*value, "border_width");
            if (const auto* value = table.get("radius"))
                rule.radius = theme_scalar(*value, "radius");
            if (const auto* value = table.get("focus_ring_width"))
                rule.focus_ring_width = theme_scalar(*value, "focus_ring_width");
            if (const auto* value = table.get("height"))
                rule.height = theme_scalar(*value, "height");
            if (const auto* value = table.get("padding_x"))
                rule.padding_x = theme_scalar(*value, "padding_x");
            if (const auto* value = table.get("font_size"))
                rule.font_size = theme_scalar(*value, "font_size");
            return rule;
        }

        [[nodiscard]] auto parse_text_field_rule(const toml::table& table, std::string_view path)
            -> TextFieldStyleRule {
            TextFieldStyleRule rule;
            rule.state = required_enum(
                table,
                "state",
                std::map<std::string_view, TextFieldVisualState> {
                    {"normal", TextFieldVisualState::normal},
                    {"hovered", TextFieldVisualState::hovered},
                    {"focused", TextFieldVisualState::focused},
                    {"disabled", TextFieldVisualState::disabled},
                    {"invalid", TextFieldVisualState::invalid},
                    {"read_only", TextFieldVisualState::read_only},
                }
            );
            if (const auto* value = table.get("background"))
                rule.background = theme_color(*value, std::string(path) + ".background");
            if (const auto* value = table.get("foreground"))
                rule.foreground = theme_color(*value, std::string(path) + ".foreground");
            if (const auto* value = table.get("placeholder"))
                rule.placeholder = theme_color(*value, std::string(path) + ".placeholder");
            if (const auto* value = table.get("border_color"))
                rule.border_color = theme_color(*value, std::string(path) + ".border_color");
            if (const auto* value = table.get("focus_ring_color"))
                rule.focus_ring_color =
                    theme_color(*value, std::string(path) + ".focus_ring_color");
            if (const auto* value = table.get("selection"))
                rule.selection = theme_color(*value, std::string(path) + ".selection");
            if (const auto* value = table.get("border_width"))
                rule.border_width = theme_scalar(*value, "border_width");
            if (const auto* value = table.get("radius"))
                rule.radius = theme_scalar(*value, "radius");
            if (const auto* value = table.get("focus_ring_width"))
                rule.focus_ring_width = theme_scalar(*value, "focus_ring_width");
            if (const auto* value = table.get("height"))
                rule.height = theme_scalar(*value, "height");
            if (const auto* value = table.get("padding_x"))
                rule.padding_x = theme_scalar(*value, "padding_x");
            if (const auto* value = table.get("font_size"))
                rule.font_size = theme_scalar(*value, "font_size");
            return rule;
        }

        [[nodiscard]] auto parse_font_family(const toml::table& table) -> FontFamilyDeclaration {
            const auto name = table["name"].value<std::string>();
            if (!name)
                throw std::runtime_error("font family requires name");
            FontFamilyDeclaration declaration {.family = resource::ResourceKey(*name)};
            declaration.is_default = table["default"].value_or(false);
            if (const auto* fallbacks = table["fallbacks"].as_array()) {
                for (const auto& node: *fallbacks) {
                    const auto fallback = node.value<std::string>();
                    if (!fallback)
                        throw std::runtime_error("font fallback must be a string");
                    declaration.fallbacks.emplace_back(*fallback);
                }
            }
            const auto* faces = table["faces"].as_array();
            if (faces == nullptr || faces->empty()) {
                throw std::runtime_error("font family requires at least one face");
            }
            for (const auto& node: *faces) {
                const auto* face = node.as_table();
                if (face == nullptr)
                    throw std::runtime_error("font face must be a table");
                const auto resource = (*face)["resource"].value<std::string>();
                if (!resource)
                    throw std::runtime_error("font face requires resource");
                theme::FontSlant slant = theme::FontSlant::normal;
                if (const auto value = (*face)["slant"].value<std::string_view>()) {
                    if (*value == "italic")
                        slant = theme::FontSlant::italic;
                    else if (*value == "oblique")
                        slant = theme::FontSlant::oblique;
                    else if (*value != "normal")
                        throw std::runtime_error("unknown font slant");
                }
                declaration.faces.push_back({
                    .resource = resource::ResourceKey(*resource),
                    .face_index = static_cast<std::uint32_t>((*face)["face_index"].value_or(0)),
                    .weight = static_cast<int>((*face)["weight"].value_or(400)),
                    .slant = slant,
                });
            }
            return declaration;
        }
    } // namespace

    auto StyleDocument::apply(ThemeManager& manager) const -> std::expected<void, std::string> {
        return detail::StyleImport::apply(*this, manager);
    }

    auto detail::StyleImport::apply(
        const StyleDocument& document,
        ThemeManager& manager,
        const std::function<std::expected<void, std::string>()>& register_fonts
    ) -> std::expected<void, std::string> {
        manager.require_idle();
        if (!document.style) {
            return std::unexpected("styles document has null style rules");
        }
        // Compile file aliases before touching the live manager. IDs stay stable across
        // repeated imports; a family gets its own member identity when themes are shared.
        const auto encoded = [](std::string_view name) {
            std::string text = "x";
            constexpr char hex[] = "0123456789abcdef";
            for (unsigned char value: name) {
                text += hex[value >> 4];
                text += hex[value & 15];
            }
            return text;
        };
        const auto scheme_key = [&](std::string_view name,
                                    ColorAppearance appearance,
                                    const std::optional<std::string_view> family =
                                        std::nullopt) -> std::expected<ThemeSchemeId, std::string> {
            std::string text = "styles:" + encoded(name);
            if (family) {
                text += "/families/" + encoded(*family);
            }
            text += appearance == ColorAppearance::light ? "/light" : "/dark";
            auto result = ThemeSchemeId::parse(text);
            if (!result) {
                return std::unexpected(
                    "styles theme alias cannot form an ID: " + std::string(name) + ": "
                    + describe(result.error())
                );
            }
            return std::move(*result);
        };
        const auto family_key =
            [&](std::string_view name) -> std::expected<ThemeFamilyId, std::string> {
            auto result = ThemeFamilyId::parse("styles:" + encoded(name));
            if (!result) {
                return std::unexpected(
                    "styles family alias cannot form an ID: " + std::string(name) + ": "
                    + describe(result.error())
                );
            }
            return std::move(*result);
        };
        auto staged = manager.catalog();
        std::vector<ThemeSchemeId> upserted_ids;
        const auto upsert =
            [&staged, &upserted_ids](ThemeScheme scheme) -> std::expected<void, std::string> {
            const auto id = scheme.id;
            auto result = staged.find(scheme.id) ? staged.replace_scheme(std::move(scheme))
                                                 : staged.register_scheme(std::move(scheme));
            if (!result) {
                return std::unexpected(describe(result.error()));
            }
            if (std::ranges::find(upserted_ids, id) == upserted_ids.end()) {
                upserted_ids.push_back(id);
            }
            return {};
        };
        for (const auto& [name, value]: document.themes) {
            const auto system = design_system_from_theme(value);
            for (auto appearance: {ColorAppearance::light, ColorAppearance::dark}) {
                auto id = scheme_key(name, appearance);
                if (!id) {
                    return std::unexpected(id.error());
                }
                auto result = upsert(
                    {*id,
                     name,
                     appearance,
                     {},
                     std::make_shared<const ThemeSchemeContent>(
                         ThemeSchemeContent::from(system, appearance)
                     )}
                );
                if (!result) {
                    return result;
                }
            }
        }
        const auto resolve =
            [&](std::string_view name,
                ColorAppearance appearance) -> std::expected<ThemeScheme, std::string> {
            ThemeSchemeId id;
            if (document.themes.contains(name)) {
                auto parsed = scheme_key(name, appearance);
                if (!parsed) {
                    return std::unexpected(parsed.error());
                }
                id = std::move(*parsed);
            }
            else if (name == "default") {
                id = *ThemeSchemeId::parse(
                    appearance == ColorAppearance::light ? "nandina:default/light"
                                                         : "nandina:default/dark"
                );
            }
            else {
                return std::unexpected(
                    "styles family references an unknown theme: " + std::string(name)
                );
            }
            const auto* scheme = staged.find(id);
            if (!scheme) {
                return std::unexpected(
                    "styles document references a missing scheme: " + std::string(id.text())
                );
            }
            return *scheme;
        };
        for (const auto& [name, pair]: document.theme_families) {
            auto id = family_key(name);
            if (!id) {
                return std::unexpected(id.error());
            }
            const auto exists = std::ranges::any_of(staged.families(), [&](const auto& entry) {
                return entry.id == *id;
            });
            if (!exists) {
                auto result = staged.register_family({*id, name});
                if (!result) {
                    return std::unexpected(describe(result.error()));
                }
            }
            for (auto appearance: {ColorAppearance::light, ColorAppearance::dark}) {
                const auto& alias =
                    appearance == ColorAppearance::light ? pair.light_theme : pair.dark_theme;
                auto member = resolve(alias, appearance);
                auto member_id = scheme_key(alias, appearance, name);
                if (!member) {
                    return std::unexpected(member.error());
                }
                if (!member_id) {
                    return std::unexpected(member_id.error());
                }
                member->id = std::move(*member_id);
                member->family = *id;
                if (auto result = upsert(std::move(*member)); !result) {
                    return result;
                }
            }
        }
        ThemeSelection selected;
        const auto& active_family = document.active_family;
        if (!active_family.empty()) {
            const auto family = document.theme_families.find(active_family);
            if (family == document.theme_families.end()) {
                return std::unexpected(
                    "styles document selects an unknown theme family: " + active_family
                );
            }
            auto light =
                scheme_key(family->second.light_theme, ColorAppearance::light, active_family);
            auto dark = scheme_key(family->second.dark_theme, ColorAppearance::dark, active_family);
            if (!light || !dark) {
                return std::unexpected(!light ? light.error() : dark.error());
            }
            selected = AppearanceThemeSelection {*light, *dark, document.preference};
        }
        else {
            const auto& active_theme = document.active_theme;
            auto scheme = resolve(active_theme, ColorAppearance::light);
            if (!scheme) {
                return std::unexpected("styles document selects an unknown theme: " + active_theme);
            }
            selected = FixedThemeSelection {scheme->id};
        }
        if (auto result =
                staged.select(std::move(selected), manager.system_preferences().appearance);
            !result)
        {
            return std::unexpected(describe(result.error()));
        }
        std::vector<ContrastDiagnostic> shadow_diagnostics;
        for (const auto& id: upserted_ids) {
            const auto* entry = staged.find(id);
            if (entry == nullptr || !entry->content) {
                continue;
            }
            auto check =
                manager.evaluate_scheme_contrast(*entry->content, entry->appearance, entry->id);
            if (!check) {
                return std::unexpected(describe(check.error()));
            }
            shadow_diagnostics.insert(
                shadow_diagnostics.end(),
                std::make_move_iterator(check->begin()),
                std::make_move_iterator(check->end())
            );
        }
        if (register_fonts) {
            if (auto result = register_fonts(); !result) {
                return result;
            }
        }
        if (!upserted_ids.empty()) {
            manager.shadow_contrast_diagnostics_ = std::move(shadow_diagnostics);
        }
        manager.commit_catalog(std::move(staged), false, std::nullopt, document.style);
        return {};
    }

    auto parse_style_document(const std::string_view source, const std::string_view source_name)
        -> std::expected<StyleDocument, std::string> {
        try {
            const auto root = toml::parse(source, source_name);
            StyleDocument document;
            document.active_theme = root["active_theme"].value_or(std::string("default"));
            document.active_family = root["active_family"].value_or(std::string {});
            if (const auto appearance = root["appearance"].value<std::string_view>()) {
                if (*appearance == "system")
                    document.preference = ThemePreference::system;
                else if (*appearance == "light")
                    document.preference = ThemePreference::light;
                else if (*appearance == "dark")
                    document.preference = ThemePreference::dark;
                else
                    throw std::runtime_error("appearance must be system, light, or dark");
            }
            if (const auto* palettes = root["palettes"].as_table()) {
                for (const auto& [name, node]: *palettes) {
                    const auto* table = node.as_table();
                    if (table == nullptr)
                        throw std::runtime_error("reference palette must be a table");
                    document.reference_palettes.emplace(
                        std::string(name.str()),
                        parse_reference_palette(*table, "palettes." + std::string(name.str()))
                    );
                }
            }
            if (const auto* themes = root["themes"].as_table()) {
                for (const auto& [name, node]: *themes) {
                    const auto* table = node.as_table();
                    if (table == nullptr)
                        throw std::runtime_error("theme must be a table");
                    auto value = default_theme();
                    if (const auto* palette = (*table)["palette"].as_table()) {
                        parse_palette(
                            *palette,
                            value.palette,
                            document.reference_palettes,
                            "themes." + std::string(name.str()) + ".palette"
                        );
                    }
                    if (const auto* tokens = (*table)["tokens"].as_table()) {
                        parse_tokens(
                            *tokens,
                            value.tokens,
                            "themes." + std::string(name.str()) + ".tokens"
                        );
                    }
                    if (const auto* roles = (*table)["roles"].as_table()) {
                        parse_role_overrides(
                            *roles,
                            value.tokens.typography.scale,
                            "themes." + std::string(name.str()) + ".roles"
                        );
                    }
                    document.themes.emplace(std::string(name.str()), std::move(value));
                }
            }
            if (const auto* families = root["theme_families"].as_table()) {
                for (const auto& [name, node]: *families) {
                    const auto* table = node.as_table();
                    if (table == nullptr)
                        throw std::runtime_error("theme family must be a table");
                    const auto light = (*table)["light"].value<std::string>();
                    const auto dark = (*table)["dark"].value<std::string>();
                    if (!light || !dark)
                        throw std::runtime_error("theme family requires light and dark variants");
                    document.theme_families.emplace(
                        std::string(name.str()),
                        StyleThemePair {.light_theme = *light, .dark_theme = *dark}
                    );
                }
            }
            if (const auto* rules = root["styles"]["button"].as_array()) {
                for (const auto& node: *rules) {
                    const auto* table = node.as_table();
                    if (table == nullptr)
                        throw std::runtime_error("button rule must be a table");
                    document.style->add_button_rule(parse_button_rule(
                        *table,
                        "styles.button[" + std::to_string(document.style->button_rules().size())
                            + "]"
                    ));
                }
            }
            if (const auto* rules = root["styles"]["text_field"].as_array()) {
                for (const auto& node: *rules) {
                    const auto* table = node.as_table();
                    if (table == nullptr) {
                        throw std::runtime_error("text_field rule must be a table");
                    }
                    document.style->add_text_field_rule(parse_text_field_rule(
                        *table,
                        "styles.text_field["
                            + std::to_string(document.style->text_field_rules().size()) + "]"
                    ));
                }
            }
            if (const auto* families = root["fonts"]["family"].as_array()) {
                for (const auto& node: *families) {
                    const auto* table = node.as_table();
                    if (table == nullptr)
                        throw std::runtime_error("font family must be a table");
                    document.font_families.push_back(parse_font_family(*table));
                }
            }
            return document;
        }
        catch (const toml::parse_error& error) {
            std::ostringstream message;
            message << error;
            return std::unexpected(message.str());
        }
        catch (const std::exception& error) {
            return std::unexpected(std::string(source_name) + ": " + error.what());
        }
    }

    auto load_style_document(const std::filesystem::path& path)
        -> std::expected<StyleDocument, std::string> {
        try {
            const auto root = toml::parse_file(path.string());
            std::ostringstream source;
            source << root;
            return parse_style_document(source.str(), path.string());
        }
        catch (const toml::parse_error& error) {
            std::ostringstream message;
            message << error;
            return std::unexpected(message.str());
        }
    }

} // namespace nandina::theme
