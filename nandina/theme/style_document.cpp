//
// theme/style_document — styles.toml data compiled into the runtime theme objects.
//

#include "style_document.hpp"

#include "../foundation/named_color.hpp"
#include "detail/style_import.hpp"

#include <toml++/toml.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace nandina::theme
{
    namespace
    {
        void check_keys(
            const toml::table& table,
            const std::string& path,
            std::initializer_list<std::string_view> keys
        ) {
            for (const auto& [key, value]: table) {
                if (!std::ranges::contains(keys, key.str())) {
                    const auto prefix = path.empty() ? path : path + ".";
                    throw std::runtime_error(prefix + std::string(key.str()) + ": unknown key");
                }
            }
        }

        [[nodiscard]] auto require_table(const toml::node& node, const std::string& path)
            -> const toml::table& {
            if (const auto* table = node.as_table())
                return *table;
            throw std::runtime_error(path + " must be a table");
        }

        [[nodiscard]] auto
        optional_table(const toml::table& table, std::string_view key, const std::string& path)
            -> const toml::table* {
            if (const auto* node = table.get(key))
                return &require_table(*node, path);
            return nullptr;
        }

        [[nodiscard]] auto
        optional_array(const toml::table& table, std::string_view key, const std::string& path)
            -> const toml::array* {
            const auto* node = table.get(key);
            if (!node)
                return nullptr;
            if (const auto* array = node->as_array())
                return array;
            throw std::runtime_error(path + " must be an array");
        }

        [[nodiscard]] auto
        required_string(const toml::table& table, std::string_view key, const std::string& path)
            -> std::string {
            if (auto value = table[key].value<std::string>())
                return std::move(*value);
            throw std::runtime_error(path + " requires a string");
        }

        enum class NumberKind { color_component, metric, font_size, opacity };

        [[nodiscard]] auto number(
            const toml::node& node,
            std::string_view field,
            NumberKind kind = NumberKind::color_component
        ) -> float {
            double value;
            if (const auto* integer = node.as_integer())
                value = static_cast<double>(integer->get());
            else if (const auto* real = node.as_floating_point())
                value = real->get();
            else
                throw std::runtime_error(std::string(field) + " must be a number");

            if (!std::isfinite(value))
                throw std::runtime_error(std::string(field) + ": non-finite number");
            if (std::abs(value) > std::numeric_limits<float>::max())
                throw std::runtime_error(std::string(field) + ": number outside float range");
            if (kind != NumberKind::color_component && value < 0.0)
                throw std::runtime_error(std::string(field) + " must be non-negative");
            if (kind == NumberKind::opacity && value > 1.0)
                throw std::runtime_error(std::string(field) + " must be in [0, 1]");
            const auto result = static_cast<float>(value);
            if (kind == NumberKind::font_size && result == 0.0F)
                throw std::runtime_error(std::string(field) + " must be positive");
            return result;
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

        [[nodiscard]] auto color_shade(std::string_view name) -> std::optional<ColorShade> {
            for (const auto& [candidate, shade]: color_shades) {
                if (candidate == name)
                    return shade;
            }
            return std::nullopt;
        }

        [[nodiscard]] auto parse_color_scale(const toml::table& table, std::string_view field)
            -> NanColorScale {
            NanColorScale scale;
            for (const auto& [key, value]: table) {
                if (!color_shade(key.str()))
                    throw std::runtime_error(
                        std::string(field) + "." + std::string(key.str()) + ": unknown shade"
                    );
            }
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

        [[nodiscard]] auto
        parse_reference_palette(const toml::table& table, const std::string& field)
            -> NanReferencePalette {
            NanReferencePalette palette;
            for (const auto& [key, node]: table) {
                const auto path = field + "." + std::string(key.str());
                NanColorScale* scale;
                if (key == "primary")
                    scale = &palette.primary;
                else if (key == "secondary")
                    scale = &palette.secondary;
                else if (key == "tertiary")
                    scale = &palette.tertiary;
                else if (key == "neutral")
                    scale = &palette.neutral;
                else if (key == "success")
                    scale = &palette.success;
                else if (key == "warning")
                    scale = &palette.warning;
                else if (key == "error")
                    scale = &palette.error;
                else
                    throw std::runtime_error(path + ": unknown scale");
                *scale = parse_color_scale(require_table(node, path), path);
            }
            return palette;
        }

        [[nodiscard]] auto
        palette_reference(std::string_view value, const toml::table& root, std::string_view field)
            -> std::optional<NanColor> {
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
            const auto palette = root["palettes"][value.substr(0, first)];
            if (!palette) {
                throw std::runtime_error(
                    std::string(field) + ": palette reference uses an unknown palette \""
                    + std::string(value.substr(0, first)) + "\""
                );
            }
            // Only a declared stop is a valid reference. Missing scales in NanReferencePalette
            // are default initialized and cannot distinguish absence from a real color.
            const auto scale = value.substr(first + 1, second - first - 1);
            const auto shade = value.substr(second + 1);
            const auto stop = palette[scale][shade];
            if (!stop || !color_shade(shade)) {
                throw std::runtime_error(
                    std::string(field)
                    + ": palette reference uses an unknown scale or shade: " + std::string(original)
                );
            }
            return literal_color(
                *stop.node(),
                std::string(field) + " via " + std::string(original.substr(1))
            );
        }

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

        [[nodiscard]] auto color_token(std::string_view role_name) -> std::optional<ColorToken>;

        void parse_palette(
            const toml::table& table,
            NanColorScheme& palette,
            const toml::table& root,
            std::string_view path
        ) {
            std::vector<SemanticColorOverride> overrides;
            for (const auto& [key, node]: table) {
                const auto field = std::string(path) + "." + std::string(key.str());
                if (const auto replacement = removed_palette_alias(key)) {
                    throw std::runtime_error(
                        field + " is a removed palette alias; use `" + std::string(*replacement)
                        + "` instead"
                    );
                }
                const auto role = color_token(key.str());
                if (!role)
                    throw std::runtime_error(field + ": unknown palette role");
                if (const auto text = node.value<std::string_view>();
                    text && text->starts_with("$"))
                {
                    const auto resolved = palette_reference(*text, root, field);
                    if (!resolved)
                        throw std::runtime_error(
                            field + ": unknown color reference " + std::string(*text)
                        );
                    overrides.push_back({*role, *resolved});
                }
                else {
                    overrides.push_back({*role, literal_color(node, field)});
                }
            }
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

        void parse_tokens(const toml::table& table, NanTokens& tokens, const std::string& path) {
            check_keys(table, path, {"spacing", "radius", "border", "opacity", "typography"});
            using Field = std::pair<std::string_view, float*>;
            const auto group = [&](const std::string& name, std::initializer_list<Field> fields) {
                const auto prefix = path + "." + name;
                const auto* values = optional_table(table, name, prefix);
                if (!values)
                    return;
                for (const auto& [key, node]: *values) {
                    const auto field = prefix + "." + std::string(key.str());
                    const auto it = std::ranges::find(fields, key.str(), &Field::first);
                    if (it == fields.end())
                        throw std::runtime_error(field + ": unknown token");
                    const auto kind = name == "opacity" ? NumberKind::opacity : NumberKind::metric;
                    *it->second = number(node, field, kind);
                }
            };
            group(
                "spacing",
                {{"xs", &tokens.spacing.xs},
                 {"sm", &tokens.spacing.sm},
                 {"md", &tokens.spacing.md},
                 {"lg", &tokens.spacing.lg},
                 {"xl", &tokens.spacing.xl}}
            );
            group(
                "radius",
                {{"sm", &tokens.radius.sm},
                 {"md", &tokens.radius.md},
                 {"lg", &tokens.radius.lg},
                 {"full", &tokens.radius.full}}
            );
            group(
                "border",
                {{"thin", &tokens.border.thin},
                 {"medium", &tokens.border.medium},
                 {"focus_ring", &tokens.border.focus_ring}}
            );
            group(
                "opacity",
                {{"disabled", &tokens.opacity.disabled},
                 {"hover_overlay", &tokens.opacity.hover_overlay},
                 {"pressed_overlay", &tokens.opacity.pressed_overlay}}
            );
            if (const auto* values = optional_table(table, "typography", path + ".typography")) {
                for (const auto& [key, node]: *values) {
                    const auto field = path + ".typography." + std::string(key.str());
                    if (const auto role = removed_typography_label_token(key.str())) {
                        throw std::runtime_error(
                            field + " is a removed typography token; override `roles."
                            + std::string(*role) + "` under the theme instead"
                        );
                    }
                    throw std::runtime_error(field + ": unknown typography token");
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

        [[nodiscard]] auto font_weight(const toml::node& node, const std::string& field) -> int {
            const auto weight = node.value_exact<std::int64_t>();
            if (!weight || *weight < 1 || *weight > 1000)
                throw std::runtime_error(field + " must be an integer in [1, 1000]");
            return static_cast<int>(*weight);
        }

        [[nodiscard]] auto font_slant(const toml::node& node, const std::string& field)
            -> FontSlant {
            const auto slant = slant_from_name(node.value_or(std::string_view {}));
            if (!slant)
                throw std::runtime_error(field + " must be normal, italic, or oblique");
            return *slant;
        }

        /// Per-theme semantic role table override.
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
                check_keys(*role_table, role_path, {"size", "leading", "weight", "slant"});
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
                if (const auto* value = role_table->get("weight"))
                    style.font_weight = font_weight(*value, role_path + ".weight");
                if (const auto* value = role_table->get("slant"))
                    style.slant = font_slant(*value, role_path + ".slant");
            }
        }

        [[nodiscard]] auto color_token(std::string_view role_name) -> std::optional<ColorToken> {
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
                    const auto role = reference->substr(std::string_view("$palette.").size());
                    if (const auto token = color_token(role))
                        return ThemeColor::token(*token);
                    if (const auto replacement = removed_palette_alias(role)) {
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

        [[nodiscard]] auto theme_scalar(
            const toml::node& node,
            const std::string& field,
            NumberKind kind = NumberKind::metric
        ) -> ThemeScalar {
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
                throw std::runtime_error(
                    field + ": unknown scalar token " + std::string(*reference)
                );
            }
            return ThemeScalar::literal(number(node, field, kind));
        }

        template<typename Enum>
        [[nodiscard]] auto required_enum(
            const toml::table& table,
            std::string_view key,
            const std::string& path,
            const std::map<std::string_view, Enum>& values
        ) -> std::optional<Enum> {
            const auto* node = table.get(key);
            if (node == nullptr)
                return std::nullopt;
            const auto value = node->value<std::string_view>();
            if (!value)
                throw std::runtime_error(path + "." + std::string(key) + " must be a string");
            if (!values.contains(*value)) {
                throw std::runtime_error(
                    path + "." + std::string(key) + " has an unknown value: " + std::string(*value)
                );
            }
            return values.at(*value);
        }

        template<typename Rule>
        void parse_rule_fields(
            const toml::table& table,
            const std::string& path,
            Rule& rule,
            std::initializer_list<std::string_view> handled
        ) {
            for (const auto& [key, node]: table) {
                const auto field = path + "." + std::string(key.str());
                if (key == "background")
                    rule.background = theme_color(node, field);
                else if (key == "foreground")
                    rule.foreground = theme_color(node, field);
                else if (key == "border_color")
                    rule.border_color = theme_color(node, field);
                else if (key == "focus_ring_color")
                    rule.focus_ring_color = theme_color(node, field);
                else if (key == "border_width")
                    rule.border_width = theme_scalar(node, field);
                else if (key == "radius")
                    rule.radius = theme_scalar(node, field);
                else if (key == "focus_ring_width")
                    rule.focus_ring_width = theme_scalar(node, field);
                else if (key == "height")
                    rule.height = theme_scalar(node, field);
                else if (key == "padding_x")
                    rule.padding_x = theme_scalar(node, field);
                else if (key == "font_size")
                    rule.font_size = theme_scalar(node, field, NumberKind::font_size);
                else if (!std::ranges::contains(handled, key.str()))
                    throw std::runtime_error(field + ": unknown rule field");
            }
        }

        [[nodiscard]] auto parse_button_rule(const toml::table& table, const std::string& path)
            -> ButtonStyleRule {
            ButtonStyleRule rule;
            rule.selector.tone = required_enum(
                table,
                "tone",
                path,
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
                path,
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
                path,
                std::map<std::string_view, ButtonSize> {
                    {"small", ButtonSize::small},
                    {"medium", ButtonSize::medium},
                    {"large", ButtonSize::large},
                }
            );
            rule.selector.state = required_enum(
                table,
                "state",
                path,
                std::map<std::string_view, ButtonVisualState> {
                    {"normal", ButtonVisualState::normal},
                    {"hovered", ButtonVisualState::hovered},
                    {"pressed", ButtonVisualState::pressed},
                    {"focused", ButtonVisualState::focused},
                    {"disabled", ButtonVisualState::disabled},
                }
            );

            parse_rule_fields(table, path, rule, {"tone", "treatment", "size", "state"});
            return rule;
        }

        [[nodiscard]] auto parse_text_field_rule(const toml::table& table, const std::string& path)
            -> TextFieldStyleRule {
            TextFieldStyleRule rule;
            rule.state = required_enum(
                table,
                "state",
                path,
                std::map<std::string_view, TextFieldVisualState> {
                    {"normal", TextFieldVisualState::normal},
                    {"hovered", TextFieldVisualState::hovered},
                    {"focused", TextFieldVisualState::focused},
                    {"disabled", TextFieldVisualState::disabled},
                    {"invalid", TextFieldVisualState::invalid},
                    {"read_only", TextFieldVisualState::read_only},
                }
            );
            if (const auto* value = table.get("placeholder"))
                rule.placeholder = theme_color(*value, path + ".placeholder");
            if (const auto* value = table.get("selection"))
                rule.selection = theme_color(*value, path + ".selection");
            parse_rule_fields(table, path, rule, {"state", "placeholder", "selection"});
            return rule;
        }

        [[nodiscard]] auto
        resource_key(const toml::node_view<const toml::node> node, const std::string& path)
            -> resource::ResourceKey {
            const auto text = node.value<std::string_view>();
            if (!text)
                throw std::runtime_error(path + " requires a resource key string");
            auto key = resource::ResourceKey::parse(*text);
            if (!key)
                throw std::runtime_error(path + ": invalid resource key");
            return std::move(*key);
        }

        [[nodiscard]] auto parse_font_family(const toml::table& table, const std::string& path)
            -> FontFamilyDeclaration {
            check_keys(table, path, {"name", "default", "fallbacks", "faces"});
            FontFamilyDeclaration declaration {
                .family = resource_key(table["name"], path + ".name")
            };
            if (const auto* node = table.get("default")) {
                const auto value = node->value_exact<bool>();
                if (!value)
                    throw std::runtime_error(path + ".default must be a boolean");
                declaration.is_default = *value;
            }
            if (const auto* fallbacks = optional_array(table, "fallbacks", path + ".fallbacks")) {
                for (std::size_t i = 0; i < fallbacks->size(); ++i) {
                    declaration.fallbacks.push_back(resource_key(
                        toml::node_view {(*fallbacks)[i]},
                        path + ".fallbacks[" + std::to_string(i) + "]"
                    ));
                }
            }
            const auto* faces = optional_array(table, "faces", path + ".faces");
            if (!faces || faces->empty())
                throw std::runtime_error(path + ".faces requires at least one face");
            for (const auto& node: *faces) {
                const auto prefix =
                    path + ".faces[" + std::to_string(declaration.faces.size()) + "]";
                const auto& face = require_table(node, prefix);
                check_keys(face, prefix, {"resource", "face_index", "weight", "slant"});
                FontFaceDeclaration entry {
                    .resource = resource_key(face["resource"], prefix + ".resource")
                };
                if (const auto* index = face.get("face_index")) {
                    const auto value = index->value_exact<std::int64_t>();
                    if (!value || !std::in_range<std::uint32_t>(*value))
                        throw std::runtime_error(prefix + ".face_index must be a uint32 integer");
                    entry.face_index = static_cast<std::uint32_t>(*value);
                }
                if (const auto* weight = face.get("weight"))
                    entry.weight = font_weight(*weight, prefix + ".weight");
                if (const auto* slant = face.get("slant"))
                    entry.slant = font_slant(*slant, prefix + ".slant");
                declaration.faces.push_back(std::move(entry));
            }
            return declaration;
        }

        template<typename Parse>
        void parse_array(
            const toml::table& table,
            std::string_view key,
            const std::string& path,
            Parse parse
        ) {
            if (const auto* values = optional_array(table, key, path)) {
                std::size_t index = 0;
                for (const auto& node: *values) {
                    const auto item = path + "[" + std::to_string(index++) + "]";
                    parse(require_table(node, item), item);
                }
            }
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
                    "themes." + std::string(name)
                    + ": cannot form a scheme ID: " + describe(result.error())
                );
            }
            return std::move(*result);
        };
        const auto family_key =
            [&](std::string_view name) -> std::expected<ThemeFamilyId, std::string> {
            auto result = ThemeFamilyId::parse("styles:" + encoded(name));
            if (!result) {
                return std::unexpected(
                    "theme_families." + std::string(name)
                    + ": cannot form a family ID: " + describe(result.error())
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
                return std::unexpected("unknown theme: " + std::string(name));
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
                if (!member || !member_id) {
                    const auto slot = appearance == ColorAppearance::light ? "light" : "dark";
                    const auto& reason = !member ? member.error() : member_id.error();
                    return std::unexpected("theme_families." + name + "." + slot + ": " + reason);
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
                return std::unexpected("active_family: unknown theme family: " + active_family);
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
                return std::unexpected("active_theme: " + scheme.error());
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
        // The caller can edit the document after apply, including before a failed reimport.
        auto style = std::make_shared<const NanStyle>(*document.style);
        if (register_fonts) {
            if (auto result = register_fonts(); !result) {
                return result;
            }
        }
        if (!upserted_ids.empty()) {
            manager.shadow_contrast_diagnostics_ = std::move(shadow_diagnostics);
        }
        manager.commit_catalog(std::move(staged), false, std::nullopt, std::move(style));
        return {};
    }

    auto parse_style_document(const std::string_view source, const std::string_view source_name)
        -> std::expected<StyleDocument, std::string> {
        try {
            const auto root = toml::parse(source, source_name);
            StyleDocument document;
            check_keys(
                root,
                "",
                {"active_theme",
                 "active_family",
                 "appearance",
                 "palettes",
                 "themes",
                 "theme_families",
                 "styles",
                 "fonts"}
            );
            if (root.contains("active_theme"))
                document.active_theme = required_string(root, "active_theme", "active_theme");
            if (root.contains("active_family"))
                document.active_family = required_string(root, "active_family", "active_family");
            if (root.contains("appearance")) {
                const auto appearance = required_string(root, "appearance", "appearance");
                if (appearance == "light")
                    document.preference = ThemePreference::light;
                else if (appearance == "dark")
                    document.preference = ThemePreference::dark;
                else if (appearance != "system")
                    throw std::runtime_error("appearance must be system, light, or dark");
            }
            if (const auto* themes = optional_table(root, "themes", "themes")) {
                for (const auto& [name, node]: *themes) {
                    const auto path = "themes." + std::string(name.str());
                    const auto& table = require_table(node, path);
                    check_keys(table, path, {"palette", "tokens", "roles"});
                    auto value = default_theme();
                    if (const auto* palette = optional_table(table, "palette", path + ".palette"))
                        parse_palette(*palette, value.palette, root, path + ".palette");
                    if (const auto* tokens = optional_table(table, "tokens", path + ".tokens"))
                        parse_tokens(*tokens, value.tokens, path + ".tokens");
                    if (const auto* roles = optional_table(table, "roles", path + ".roles"))
                        parse_role_overrides(
                            *roles,
                            value.tokens.typography.scale,
                            path + ".roles"
                        );
                    document.themes.emplace(std::string(name.str()), std::move(value));
                }
            }
            if (const auto* palettes = optional_table(root, "palettes", "palettes")) {
                for (const auto& [name, node]: *palettes) {
                    const auto path = "palettes." + std::string(name.str());
                    document.reference_palettes.emplace(
                        std::string(name.str()),
                        parse_reference_palette(require_table(node, path), path)
                    );
                }
            }
            if (const auto* families = optional_table(root, "theme_families", "theme_families")) {
                for (const auto& [name, node]: *families) {
                    const auto path = "theme_families." + std::string(name.str());
                    const auto& table = require_table(node, path);
                    check_keys(table, path, {"light", "dark"});
                    document.theme_families.emplace(
                        std::string(name.str()),
                        StyleThemePair {
                            .light_theme = required_string(table, "light", path + ".light"),
                            .dark_theme = required_string(table, "dark", path + ".dark")
                        }
                    );
                }
            }
            if (const auto* styles = optional_table(root, "styles", "styles")) {
                check_keys(*styles, "styles", {"button", "text_field"});
                parse_array(
                    *styles,
                    "button",
                    "styles.button",
                    [&](const auto& rule, const auto& path) {
                        document.style->add_button_rule(parse_button_rule(rule, path));
                    }
                );
                parse_array(
                    *styles,
                    "text_field",
                    "styles.text_field",
                    [&](const auto& rule, const auto& path) {
                        document.style->add_text_field_rule(parse_text_field_rule(rule, path));
                    }
                );
            }
            if (const auto* fonts = optional_table(root, "fonts", "fonts")) {
                check_keys(*fonts, "fonts", {"family"});
                parse_array(
                    *fonts,
                    "family",
                    "fonts.family",
                    [&](const auto& family, const auto& path) {
                        document.font_families.push_back(parse_font_family(family, path));
                    }
                );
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
