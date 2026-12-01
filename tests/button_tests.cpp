#include "theme_test_support.hpp"
//
// Theme / primitives / Button tests.
//

#include <nandina/render/render_device.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/text/font_family.hpp>
#include <nandina/theme/nan_style.hpp>
#include <nandina/theme/style_document.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/primitives/pressable.hpp>
#include <nandina/widget/text_field.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    using namespace nandina;

    class RecordingDevice final: public render::IRenderDevice {
    public:
        struct RectCall {
            foundation::NanRect rect;
            float alpha = 0.0F;
            bool outline = false;
            bool rounded = false;
            /// 圆角半径（方框路径为 0）。聚焦环是否贴合控件形状靠它判断。
            float radius = 0.0F;
        };
        struct TextCall {
            std::string text;
            foundation::NanPoint position;
            float font_size = 0.0F;
            float alpha = 0.0F;
        };
        struct RippleCall {
            foundation::NanPoint center;
            float circle_radius = 0.0F;
            foundation::NanRect clip_rect;
            float clip_radius = 0.0F;
            float alpha = 0.0F;
        };

        std::vector<RectCall> rects;
        std::vector<TextCall> texts;
        std::vector<RippleCall> ripples;
        std::vector<std::string> operations;
        /// 降级路径的观测量：设备只能矩形裁剪时，painter 自己 set_clip + 画圆。
        std::vector<foundation::NanRect> clips;
        /// 设为 false 模拟「只能矩形裁剪」的后端（如 SDL 2D 设备）。
        bool rounded_clip_supported = true;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect& rect) override {
            clips.push_back(rect);
            operations.emplace_back("clip");
        }
        void clear_clip() override {
            operations.emplace_back("clip-clear");
        }

        [[nodiscard]] auto supports_rounded_clip() const -> bool override {
            return rounded_clip_supported;
        }

        void
        draw_rect(const foundation::NanRect& rect, const foundation::NanColor& color) override {
            rects.push_back(
                {.rect = rect, .alpha = color.alpha(), .outline = false, .rounded = false}
            );
            operations.emplace_back("fill");
        }

        void draw_rect_outline(
            const foundation::NanRect& rect,
            float,
            const foundation::NanColor& color
        ) override {
            rects.push_back(
                {.rect = rect, .alpha = color.alpha(), .outline = true, .rounded = false}
            );
            operations.emplace_back("outline");
        }

        void draw_rounded_rect_outline(
            const foundation::NanRect& rect,
            float radius,
            float,
            const foundation::NanColor& color
        ) override {
            rects.push_back(
                {.rect = rect,
                 .alpha = color.alpha(),
                 .outline = true,
                 .rounded = true,
                 .radius = radius}
            );
            // op 名保持 "outline"：既有的顺序断言（"焦点环在状态层之上"）关心的是**次序**，
            // 不是形状。形状用 `rounded` / `radius` 字段断言，见 [focus] 用例。
            operations.emplace_back("outline");
        }

        void draw_rounded_rect(
            const foundation::NanRect& rect,
            float radius,
            const foundation::NanColor& color
        ) override {
            rects.push_back(
                {.rect = rect,
                 .alpha = color.alpha(),
                 .outline = false,
                 .rounded = true,
                 .radius = radius}
            );
            operations.emplace_back("fill");
        }

        void draw_line(
            const foundation::NanPoint&,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}
        int circles = 0;

        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
            ++circles;
            operations.emplace_back("circle");
        }

        void draw_circle_clipped_rounded_rect(
            const foundation::NanPoint& center,
            float circle_radius,
            const foundation::NanRect& clip_rect,
            float clip_radius,
            const foundation::NanColor& color
        ) override {
            ripples.push_back({center, circle_radius, clip_rect, clip_radius, color.alpha()});
            operations.emplace_back("ripple");
        }

        void draw_text(
            std::string_view text,
            const foundation::NanPoint& position,
            float font_size,
            const foundation::NanColor& color
        ) override {
            texts.push_back(
                {.text = std::string(text),
                 .position = position,
                 .font_size = font_size,
                 .alpha = color.alpha()}
            );
            operations.emplace_back("text");
        }
    };

    class TestPressable final: public widget::primitives::Pressable {
    public:
        explicit TestPressable(foundation::NanSize size): Pressable(size) {}
        int state_changes = 0;

    protected:
        void on_pressable_state_changed() override {
            ++state_changes;
        }
    };

} // namespace

TEST_CASE("button resolver keeps tone and treatment orthogonal", "[theme][button]") {
    const auto system = theme::default_design_system();
    constexpr auto appearance = theme::ColorAppearance::light;

    const auto filled = theme::resolve_button(
        system,
        appearance,
        theme::ButtonTone::primary,
        theme::ButtonTreatment::filled,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::normal
    );
    REQUIRE(filled.container.fill.alpha() == Catch::Approx(1.0F));
    REQUIRE(filled.container.border_width == Catch::Approx(0.0F));

    const auto outlined = theme::resolve_button(
        system,
        appearance,
        theme::ButtonTone::primary,
        theme::ButtonTreatment::outlined,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::normal
    );
    REQUIRE(outlined.container.fill.alpha() == Catch::Approx(0.0F));
    REQUIRE(outlined.container.border_width == Catch::Approx(system.tokens.border.thin));

    const auto danger = theme::button_accent(system.light, theme::ButtonTone::danger);
    REQUIRE(danger.first.alpha() == Catch::Approx(1.0F));
    REQUIRE(danger.second.alpha() == Catch::Approx(1.0F));
}

TEST_CASE("button recipe resolves and overrides ripple feedback", "[theme][button][ripple]") {
    const auto system = theme::default_design_system();
    auto resolved = theme::resolve_button(
        system,
        theme::ColorAppearance::light,
        theme::ButtonTone::primary,
        theme::ButtonTreatment::filled,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::normal
    );
    REQUIRE(resolved.ripple.color.alpha() == Catch::Approx(0.20F));
    REQUIRE(resolved.ripple.duration == Catch::Approx(system.tokens.motion.medium_duration));

    theme::ButtonRecipeRule rule;
    rule.ripple_color = theme::ThemeColor::literal(theme::nan_color(0.60F, 0.10F, 120.0F, 0.35F));
    rule.ripple_duration = theme::ThemeScalar::literal(0.75F);
    theme::apply_rule(
        system,
        theme::ColorAppearance::light,
        resolved,
        rule,
        theme::ButtonTone::primary
    );
    REQUIRE(resolved.ripple.color.alpha() == Catch::Approx(0.35F));
    REQUIRE(resolved.ripple.duration == Catch::Approx(0.75F));
}

TEST_CASE("NanStyle rules bridge into the design system and resolve", "[theme][style]") {
    auto style = std::make_shared<theme::NanStyle>();
    theme::ButtonStyleRule rule;
    rule.selector.treatment = theme::ButtonTreatment::ghost;
    rule.background = theme::ThemeColor::token(theme::ColorToken::primary);
    rule.radius = theme::ThemeScalar::literal(13.0F);
    rule.padding_x = theme::ThemeScalar::token(theme::ScalarToken::spacing_xl);
    style->add_button_rule(std::move(rule));

    theme_test::Manager manager;
    manager.set_style(style);

    auto first = theme::default_theme();
    first.palette.primary = theme::nan_color(0.42F, 0.1F, 120.0F);
    first.tokens.spacing.xl = 31.0F;
    manager.set_theme(first);
    const auto first_result = theme::resolve_button(
        manager.design_system(),
        manager.appearance(),
        theme::ButtonTone::primary,
        theme::ButtonTreatment::ghost,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::normal
    );

    auto second = first;
    second.palette.primary = theme::nan_color(0.78F, 0.1F, 120.0F);
    second.tokens.spacing.xl = 37.0F;
    manager.set_theme(second);
    const auto second_result = theme::resolve_button(
        manager.design_system(),
        manager.appearance(),
        theme::ButtonTone::primary,
        theme::ButtonTreatment::ghost,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::normal
    );

    REQUIRE(first_result.container.fill.oklch().light == Catch::Approx(0.42F));
    REQUIRE(second_result.container.fill.oklch().light == Catch::Approx(0.78F));
    REQUIRE(first_result.metrics.padding_x == Catch::Approx(31.0F));
    REQUIRE(second_result.metrics.padding_x == Catch::Approx(37.0F));
    REQUIRE(first_result.container.radius == Catch::Approx(13.0F));
    REQUIRE(second_result.container.radius == Catch::Approx(13.0F));
}

TEST_CASE("ThemeManager switches attached widget trees by revision", "[theme][manager]") {
    theme_test::Manager manager;
    auto light = theme::default_theme();
    light.palette.primary = theme::nan_color(0.72F, 0.12F, 120.0F);
    auto dark = theme::default_theme();
    dark.palette.primary = theme::nan_color(0.38F, 0.12F, 120.0F);
    REQUIRE(manager.register_theme("light", light));
    REQUIRE(manager.register_theme("dark", dark));

    auto style = std::make_shared<theme::NanStyle>();
    theme::ButtonStyleRule rule;
    rule.selector.treatment = theme::ButtonTreatment::ghost;
    rule.background = theme::ThemeColor::token(theme::ColorToken::primary);
    style->add_button_rule(std::move(rule));
    manager.set_style(style);
    REQUIRE(manager.activate("light"));

    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);
    auto button = std::make_shared<widget::Button>("Switch");
    button->set_treatment(theme::ButtonTreatment::ghost);
    tree.set_root(button);

    const auto before = manager.revision();
    (void)tree.layout_root(foundation::NanSize(320.0F, 120.0F));
    REQUIRE_FALSE(button->layout_dirty());
    REQUIRE(button->resolved_style().container.fill.oklch().light == Catch::Approx(0.72F));
    REQUIRE(manager.activate("dark"));
    REQUIRE(manager.revision() == before + 1);
    REQUIRE(button->layout_dirty());
    REQUIRE(button->theme_ref().palette.primary.oklch().light == Catch::Approx(0.38F));
    REQUIRE(button->resolved_style().container.fill.oklch().light == Catch::Approx(0.38F));
}

TEST_CASE("ThemeManager resolves family variants from appearance preference", "[theme][manager]") {
    theme_test::Manager manager;
    auto light = theme::default_theme();
    light.palette.primary = theme::nan_color(0.82F, 0.08F, 250.0F);
    auto dark = theme::default_theme();
    dark.palette.primary = theme::nan_color(0.42F, 0.08F, 250.0F);

    REQUIRE(manager.register_theme("ocean-light", light));
    REQUIRE(manager.register_theme("ocean-dark", dark));
    REQUIRE(manager.register_family("ocean", "ocean-light", "ocean-dark"));
    REQUIRE(manager.activate_family("ocean"));
    REQUIRE(manager.active_family() == "ocean");
    REQUIRE(manager.active_name() == "ocean-light");

    const auto light_revision = manager.revision();
    manager.set_system_appearance(theme::ColorAppearance::dark);
    REQUIRE(manager.active_name() == "ocean-dark");
    REQUIRE(manager.revision() == light_revision + 1);

    const auto dark_revision = manager.revision();
    manager.set_preference(theme::ThemePreference::dark);
    REQUIRE(manager.revision() == dark_revision);
    manager.set_system_appearance(theme::ColorAppearance::light);
    REQUIRE(manager.active_name() == "ocean-dark");
    REQUIRE(manager.revision() == dark_revision);

    manager.set_preference(theme::ThemePreference::light);
    REQUIRE(manager.active_name() == "ocean-light");
    REQUIRE(manager.theme().palette.primary.oklch().light == Catch::Approx(0.82F));
}

TEST_CASE("reference color scales expose stable shade indices", "[theme][palette]") {
    theme::NanColorScale scale;
    scale.at(theme::ColorShade::shade_50) = theme::nan_color(0.95F, 0.02F, 240.0F);
    scale.at(theme::ColorShade::shade_500) = theme::nan_color(0.62F, 0.12F, 240.0F);
    scale.at(theme::ColorShade::shade_950) = theme::nan_color(0.18F, 0.04F, 240.0F);

    REQUIRE(scale.at(theme::ColorShade::shade_50).oklch().light == Catch::Approx(0.95F));
    REQUIRE(scale.at(theme::ColorShade::shade_500).oklch().light == Catch::Approx(0.62F));
    REQUIRE(scale.at(theme::ColorShade::shade_950).oklch().light == Catch::Approx(0.18F));
}

TEST_CASE("TextField rules compose focused and invalid states", "[theme][text-field]") {
    theme_test::Manager manager;
    auto style = std::make_shared<theme::NanStyle>();
    theme::TextFieldStyleRule focused;
    focused.state = theme::TextFieldVisualState::focused;
    focused.height = theme::ThemeScalar::literal(46.0F);
    style->add_text_field_rule(std::move(focused));
    theme::TextFieldStyleRule invalid;
    invalid.state = theme::TextFieldVisualState::invalid;
    invalid.border_color = theme::ThemeColor::token(theme::ColorToken::error);
    style->add_text_field_rule(std::move(invalid));
    manager.set_style(style);

    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);
    auto field = std::make_shared<widget::TextField>("value");
    tree.set_root(field);
    tree.set_focus(field.get());
    field->set_invalid(true);

    REQUIRE(
        theme::has_text_field_state(field->visual_state(), theme::TextFieldVisualState::focused)
    );
    REQUIRE(
        theme::has_text_field_state(field->visual_state(), theme::TextFieldVisualState::invalid)
    );
    REQUIRE(field->resolved_style().metrics.height == Catch::Approx(46.0F));
    REQUIRE(
        field->resolved_style().container.border.oklch().light
        == Catch::Approx(manager.theme().palette.error.oklch().light)
    );
    REQUIRE(field->resolved_style().focus.width > 0.0F);
}

TEST_CASE("SceneTree releases a destroyed ThemeManager", "[theme][manager][lifetime]") {
    scene::NanSceneTree tree;
    auto button = std::make_shared<widget::Button>("Lifetime");
    tree.set_root(button);
    {
        theme_test::Manager manager;
        tree.set_theme_manager(manager);
        REQUIRE(tree.theme_manager() == &manager);
    }
    REQUIRE(tree.theme_manager() == nullptr);
}

TEST_CASE("styles.toml compiles into the same theme runtime objects", "[theme][toml]") {
    constexpr std::string_view source = R"toml(
active_theme = "dark"

[themes.dark.palette]
primary = [0.31, 0.12, 250.0, 1.0]

[themes.dark.tokens.spacing]
xl = 33.0

[[styles.button]]
treatment = "ghost"
background = "$palette.primary"
radius = 12.0
padding_x = "$tokens.spacing.xl"

[[styles.text_field]]
state = "focused"
border_color = "$palette.primary"
height = 44.0

[[fonts.family]]
name = "families/application-ui"
default = true
fallbacks = ["families/fallback-ui"]
faces = [{ resource = "fonts/application-ui/medium", weight = 500, slant = "normal" }]

[[fonts.family]]
name = "families/fallback-ui"
faces = [{ resource = "fonts/fallback-ui/regular", weight = 400 }]
)toml";

    auto document = theme::parse_style_document(source);
    REQUIRE(document.has_value());
    REQUIRE(document->themes.size() == 1);
    REQUIRE(document->font_families.size() == 2);
    REQUIRE(document->style->button_rules().size() == 1);
    REQUIRE(document->style->text_field_rules().size() == 1);

    theme_test::Manager manager;
    text::FontFamilyRegistry fonts;
    const auto applied = document->apply(manager);
    REQUIRE(applied.has_value());
    const auto fonts_applied = text::apply_font_declarations(fonts, document->font_families);
    REQUIRE(fonts_applied.has_value());
    REQUIRE(manager.active_name() == "dark");
    CHECK(theme::default_design_system_shared() != nullptr);
    CHECK(
        theme::default_design_system_shared().get() == theme::default_design_system_shared().get()
    );

    const auto resolved = theme::resolve_button(
        manager.design_system(),
        manager.appearance(),
        theme::ButtonTone::primary,
        theme::ButtonTreatment::ghost,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::normal
    );
    REQUIRE(resolved.container.fill.oklch().light == Catch::Approx(0.31F));
    REQUIRE(resolved.metrics.padding_x == Catch::Approx(33.0F));
    REQUIRE(resolved.container.radius == Catch::Approx(12.0F));

    const auto field_style = theme::resolve_text_field(
        manager.design_system(),
        manager.appearance(),
        theme::TextFieldVisualState::focused
    );
    REQUIRE(field_style.container.border.oklch().light == Catch::Approx(0.31F));
    REQUIRE(field_style.metrics.height == Catch::Approx(44.0F));

    const auto invalid = theme::parse_style_document(R"toml(
[[styles.button]]
background = "$palette.missing"
)toml");
    REQUIRE_FALSE(invalid.has_value());
}

TEST_CASE(
    "styles.toml recipes can reference semantic typography role tokens",
    "[theme][toml][typography]"
) {
    constexpr std::string_view source = R"toml(
[[styles.button]]
font_size = "$tokens.typography.role.subtitle"
)toml";
    const auto document = theme::parse_style_document(source);
    REQUIRE(document.has_value());
    REQUIRE(document->style->button_rules().size() == 1);
    const auto& rule = document->style->button_rules().front();
    REQUIRE(rule.font_size.has_value());
    const auto* token = std::get_if<theme::ScalarToken>(&rule.font_size->value());
    REQUIRE(token != nullptr);
    REQUIRE(*token == theme::ScalarToken::typography_role_subtitle);
    REQUIRE(
        theme::resolve_theme_scalar(theme::default_theme(), *rule.font_size) == Catch::Approx(18.0F)
    );
}

TEST_CASE(
    "styles.toml can override the semantic role table per theme",
    "[theme][toml][typography][roles]"
) {
    constexpr std::string_view source = R"toml(
active_theme = "dark"

[themes.dark.palette]
primary = [0.31, 0.12, 250.0, 1.0]

[themes.dark.roles.label]
size = "xl"
leading = "loose"
weight = 700
slant = "italic"
)toml";
    const auto document = theme::parse_style_document(source);
    REQUIRE(document.has_value());

    theme_test::Manager manager;
    const auto applied = document->apply(manager);
    REQUIRE(applied.has_value());
    const auto role = manager.theme()
                          .tokens.typography.scale
                          .roles[theme::typography_role_index(theme::TypographyRole::label)];
    REQUIRE(role.size == theme::TextSize::xl);
    REQUIRE(role.leading == theme::Leading::loose);
    REQUIRE(role.font_weight == 700);
    REQUIRE(role.slant == theme::FontSlant::italic);

    const auto resolved = theme::resolve_button(
        manager.design_system(),
        manager.appearance(),
        theme::ButtonTone::primary,
        theme::ButtonTreatment::filled,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::normal
    );
    REQUIRE(resolved.label.font_size == Catch::Approx(20.0F));

    const auto invalid_role = theme::parse_style_document(R"toml(
[themes.dark.roles.unknown]
size = "base"
)toml");
    REQUIRE_FALSE(invalid_role.has_value());

    const auto invalid_size = theme::parse_style_document(R"toml(
[themes.dark.roles.body]
size = "gigantic"
)toml");
    REQUIRE_FALSE(invalid_size.has_value());
}

TEST_CASE(
    "styles.toml resolves reference palettes and appearance-aware families",
    "[theme][toml]"
) {
    constexpr std::string_view source = R"toml(
active_family = "ocean"
appearance = "dark"

[palettes.ocean.primary]
"50" = [0.98, 0.01, 250.0]
"100" = [0.93, 0.02, 250.0]
"200" = [0.87, 0.04, 250.0]
"300" = [0.80, 0.06, 250.0]
"400" = [0.72, 0.09, 250.0]
"500" = [0.64, 0.12, 250.0]
"600" = [0.56, 0.12, 250.0]
"700" = [0.48, 0.11, 250.0]
"800" = [0.39, 0.09, 250.0]
"900" = [0.30, 0.07, 250.0]
"950" = [0.21, 0.05, 250.0]

[themes.ocean-light.palette]
primary = "$palettes.ocean.primary.500"

[themes.ocean-dark.palette]
primary = "$palettes.ocean.primary.300"

[theme_families.ocean]
light = "ocean-light"
dark = "ocean-dark"
)toml";

    const auto document = theme::parse_style_document(source);
    REQUIRE(document.has_value());
    REQUIRE(document->reference_palettes.size() == 1);
    REQUIRE(document->theme_families.size() == 1);

    theme_test::Manager manager;
    REQUIRE(document->apply(manager).has_value());
    REQUIRE(manager.active_family() == "ocean");
    REQUIRE(manager.preference() == theme::ThemePreference::dark);
    REQUIRE(manager.active_name() == "ocean-dark");
    REQUIRE(manager.theme().palette.primary.oklch().light == Catch::Approx(0.80F));

    const auto missing_stop = theme::parse_style_document(R"toml(
[palettes.incomplete.primary]
"50" = [0.9, 0.1, 250.0]
)toml");
    REQUIRE_FALSE(missing_stop.has_value());
}

TEST_CASE("styles.toml palette accepts the shadcn semantic role names", "[theme][toml]") {
    // 新增的语义角色必须能从 TOML 写入，否则样式文档作者无法表达 muted / card / accent，
    // 组件配方引用的角色就永远只能是默认值。
    const auto document = theme::parse_style_document(R"toml(
[themes.custom.palette]
background = [0.99, 0.00, 0.0]
foreground = [0.18, 0.01, 280.0]
card = [0.95, 0.01, 280.0]
muted = [0.90, 0.01, 280.0]
muted_foreground = [0.42, 0.02, 280.0]
accent = [0.88, 0.03, 280.0]
accent_foreground = [0.20, 0.01, 280.0]
destructive = [0.55, 0.22, 27.0]
popover = [1.00, 0.00, 0.0]
input = [0.86, 0.01, 280.0]
ring = [0.60, 0.10, 265.0]
)toml");
    REQUIRE(document.has_value());

    const auto found = document->themes.find("custom");
    REQUIRE(found != document->themes.end());
    const auto& palette = found->second.palette;
    REQUIRE(palette.foreground.oklch().light == Catch::Approx(0.18F));
    REQUIRE(palette.card.oklch().light == Catch::Approx(0.95F));
    REQUIRE(palette.muted.oklch().light == Catch::Approx(0.90F));
    REQUIRE(palette.muted_foreground.oklch().light == Catch::Approx(0.42F));
    REQUIRE(palette.accent.oklch().light == Catch::Approx(0.88F));
    REQUIRE(palette.accent_foreground.oklch().light == Catch::Approx(0.20F));
    REQUIRE(palette.destructive.oklch().light == Catch::Approx(0.55F));
    REQUIRE(palette.popover.oklch().light == Catch::Approx(1.0F));
    REQUIRE(palette.input.oklch().light == Catch::Approx(0.86F));
    REQUIRE(palette.ring.oklch().light == Catch::Approx(0.60F));
}

TEST_CASE("styles.toml keeps semantic aliases synchronized", "[theme][toml]") {
    const auto canonical = theme::parse_style_document(R"toml(
[themes.custom.palette]
foreground = [0.18, 0.00, 0.0]
primary_foreground = [0.91, 0.00, 0.0]
ring = [0.61, 0.00, 0.0]
)toml");
    REQUIRE(canonical.has_value());
    const auto& canonical_palette = canonical->themes.at("custom").palette;
    REQUIRE(canonical_palette.on_background == canonical_palette.foreground);
    REQUIRE(canonical_palette.on_primary == canonical_palette.primary_foreground);
    REQUIRE(canonical_palette.focus_ring == canonical_palette.ring);

    const auto aliases = theme::parse_style_document(R"toml(
[themes.custom.palette]
on_background = [0.22, 0.00, 0.0]
on_primary = [0.88, 0.00, 0.0]
focus_ring = [0.57, 0.00, 0.0]
)toml");
    REQUIRE(aliases.has_value());
    const auto& alias_palette = aliases->themes.at("custom").palette;
    REQUIRE(alias_palette.foreground == alias_palette.on_background);
    REQUIRE(alias_palette.primary_foreground == alias_palette.on_primary);
    REQUIRE(alias_palette.ring == alias_palette.focus_ring);
}

TEST_CASE(
    "Button instance theme and StyleContext keep their cascade priority",
    "[theme][cascade]"
) {
    theme_test::Manager manager;
    auto application_theme = theme::default_theme();
    application_theme.palette.primary = theme::nan_color(0.35F, 0.1F, 40.0F);
    manager.set_theme(application_theme);

    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);
    auto button = std::make_shared<widget::Button>("Fixed");
    auto instance_theme = theme::default_theme();
    instance_theme.palette.primary = theme::nan_color(0.81F, 0.1F, 40.0F);
    button->set_theme(instance_theme);

    theme::StyleContext context;
    context.font_size = theme::StyleValue<float>::explicit_value(29.0F);
    context.text_color = theme::StyleValue<foundation::NanColor>::explicit_value(
        theme::nan_color(0.66F, 0.08F, 180.0F, 0.4F)
    );
    button->set_style_context(context);
    tree.set_root(button);

    REQUIRE(button->theme_ref().palette.primary.oklch().light == Catch::Approx(0.81F));
    REQUIRE(button->resolved_style().container.fill.oklch().light == Catch::Approx(0.81F));
    REQUIRE(button->text_node().font_size() == Catch::Approx(29.0F));
    REQUIRE(button->text_node().color().oklch().light == Catch::Approx(0.66F));
    REQUIRE(button->text_node().color().alpha() == Catch::Approx(0.4F));

    auto replacement = application_theme;
    replacement.palette.primary = theme::nan_color(0.22F, 0.1F, 40.0F);
    manager.set_theme(replacement);
    REQUIRE(button->theme_ref().palette.primary.oklch().light == Catch::Approx(0.81F));
}

TEST_CASE("pressable tracks hover press and emits click", "[widget][primitive][pressable]") {
    TestPressable pressable {foundation::NanSize(100.0F, 40.0F)};
    int clicks = 0;
    pressable.set_on_click([&] { ++clicks; });

    scene::MouseEnterEvent enter {foundation::NanPoint(2.0F, 2.0F)};
    REQUIRE_FALSE(pressable.on_input(enter));
    REQUIRE(pressable.hovered());

    scene::MouseButtonEvent down {
        scene::MouseButtonEvent::Button::left,
        scene::MouseButtonEvent::Action::press,
        foundation::NanPoint(2.0F, 2.0F)
    };
    REQUIRE(pressable.on_input(down));
    REQUIRE(pressable.pressed());

    scene::MouseButtonEvent up {
        scene::MouseButtonEvent::Button::left,
        scene::MouseButtonEvent::Action::release,
        foundation::NanPoint(2.0F, 2.0F)
    };
    REQUIRE(pressable.on_input(up));
    REQUIRE_FALSE(pressable.pressed());
    REQUIRE(clicks == 1);
    REQUIRE(pressable.state_changes >= 2);
}

TEST_CASE("button draws background and text and reacts to press state", "[widget][button]") {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto button = std::make_shared<widget::Button>("Open");
    button->set_position(foundation::NanPoint(10.0F, 20.0F));
    int clicks = 0;
    button->set_on_click([&] { ++clicks; });
    tree.set_root(button);

    tree.draw(dev);
    REQUIRE(dev.rects.size() == 1);
    REQUIRE(dev.rects[0].rounded);
    REQUIRE(dev.texts.size() == 1);
    REQUIRE(dev.texts[0].text == "Open");

    tree.dispatch_mouse_move(
        scene::MouseMoveEvent {foundation::NanPoint(20.0F, 30.0F), foundation::NanPoint::zero()}
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(20.0F, 30.0F)
        }
    );
    REQUIRE(button->pressed());
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            foundation::NanPoint(20.0F, 30.0F)
        }
    );
    REQUIRE(clicks == 1);
}

TEST_CASE(
    "button paints state feedback as an overlay between base and content",
    "[widget][button][state-layer]"
) {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto button = std::make_shared<widget::Button>("Overlay");
    tree.set_root(button);

    tree.dispatch_mouse_move(
        scene::MouseMoveEvent {foundation::NanPoint(20.0F, 20.0F), foundation::NanPoint::zero()}
    );
    REQUIRE(button->hovered());
    tree.draw(dev);

    const auto style = button->resolved_style();
    REQUIRE(dev.rects.size() == 2);
    REQUIRE(dev.rects[0].alpha == Catch::Approx(style.container.fill.alpha()));
    REQUIRE(dev.rects[1].alpha == Catch::Approx(style.state_layer.hover.alpha()));
    REQUIRE(dev.operations == std::vector<std::string> {"fill", "fill", "text"});
}

TEST_CASE(
    "button ripple expands from the pointer and stays below content",
    "[widget][button][ripple]"
) {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto button = std::make_shared<widget::Button>("Ripple");
    button->set_position(foundation::NanPoint(10.0F, 20.0F));
    tree.set_root(button);

    tree.dispatch_mouse_move(
        scene::MouseMoveEvent {foundation::NanPoint(24.0F, 32.0F), foundation::NanPoint::zero()}
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(24.0F, 32.0F)
        }
    );
    REQUIRE(button->ripple_active());
    REQUIRE(button->ripple_progress() == Catch::Approx(0.0F));

    const auto style = button->resolved_style();
    tree.process(style.ripple.duration * 0.5F);
    REQUIRE(button->ripple_progress() == Catch::Approx(0.5F));
    tree.draw(dev);

    REQUIRE(dev.ripples.size() == 1);
    REQUIRE(dev.ripples[0].center.get_x() == Catch::Approx(24.0F));
    REQUIRE(dev.ripples[0].center.get_y() == Catch::Approx(32.0F));
    REQUIRE(dev.ripples[0].clip_rect.get_left() == Catch::Approx(10.0F));
    REQUIRE(dev.ripples[0].clip_rect.get_top() == Catch::Approx(20.0F));
    const float far_x = std::max(
        std::abs(dev.ripples[0].center.get_x() - dev.ripples[0].clip_rect.get_left()),
        std::abs(dev.ripples[0].clip_rect.get_right() - dev.ripples[0].center.get_x())
    );
    const float far_y = std::max(
        std::abs(dev.ripples[0].center.get_y() - dev.ripples[0].clip_rect.get_top()),
        std::abs(dev.ripples[0].clip_rect.get_bottom() - dev.ripples[0].center.get_y())
    );
    REQUIRE(dev.ripples[0].circle_radius == Catch::Approx(std::hypot(far_x, far_y) * 0.875F));
    REQUIRE(dev.ripples[0].alpha == Catch::Approx(style.ripple.color.alpha() * 0.5F));
    REQUIRE(dev.ripples[0].clip_radius == Catch::Approx(style.container.radius));
    // Pointer focus hides the hint for ordinary buttons (D1 phase 1), so this frame has
    // no focus-ring outline; the keyboard-context ring is covered by the focus-hint case.
    REQUIRE(dev.operations == std::vector<std::string> {"fill", "fill", "ripple", "text"});

    tree.process(style.ripple.duration);
    REQUIRE_FALSE(button->ripple_active());
    REQUIRE(button->ripple_progress() == Catch::Approx(1.0F));
}

TEST_CASE(
    "button cancels ripple for reduced motion and disabled state",
    "[widget][button][ripple]"
) {
    theme_test::Manager manager;
    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);
    auto button = std::make_shared<widget::Button>("Motion");
    tree.set_root(button);

    const auto press = [&tree] {
        tree.dispatch_mouse_move(
            scene::MouseMoveEvent {foundation::NanPoint(12.0F, 12.0F), foundation::NanPoint::zero()}
        );
        tree.dispatch_mouse_button(
            scene::MouseButtonEvent {
                scene::MouseButtonEvent::Button::left,
                scene::MouseButtonEvent::Action::press,
                foundation::NanPoint(12.0F, 12.0F)
            }
        );
    };

    press();
    REQUIRE(button->ripple_active());
    manager.set_motion_preference(theme::MotionPreference::reduced);
    REQUIRE_FALSE(button->ripple_active());

    press();
    REQUIRE_FALSE(button->ripple_active());
    manager.set_motion_preference(theme::MotionPreference::full);
    scene::MouseButtonEvent release {
        scene::MouseButtonEvent::Button::left,
        scene::MouseButtonEvent::Action::release,
        foundation::NanPoint(12.0F, 12.0F)
    };
    tree.dispatch_mouse_button(release);
    press();
    REQUIRE(button->ripple_active());
    button->set_disabled(true);
    REQUIRE_FALSE(button->ripple_active());
}

TEST_CASE(
    "button resets reduced-motion suppression when theme context is removed or exited",
    "[widget][button][reduced-motion]"
) {
    auto manager = std::make_unique<theme::ThemeManager>();
    manager->set_motion_preference(theme::MotionPreference::reduced);

    scene::NanSceneTree tree;
    tree.set_theme_manager(*manager);
    auto button = std::make_shared<widget::Button>("Motion");
    tree.set_root(button);
    (void)tree.layout_root(foundation::NanSize(200.0F, 80.0F));

    const auto click = [](scene::NanSceneTree& target) {
        target.dispatch_mouse_move(
            scene::MouseMoveEvent {foundation::NanPoint(12.0F, 12.0F), foundation::NanPoint::zero()}
        );
        target.dispatch_mouse_button(
            scene::MouseButtonEvent {
                scene::MouseButtonEvent::Button::left,
                scene::MouseButtonEvent::Action::press,
                foundation::NanPoint(12.0F, 12.0F)
            }
        );
        const bool active = static_cast<widget::Button*>(target.root())->ripple_active();
        target.dispatch_mouse_button(
            scene::MouseButtonEvent {
                scene::MouseButtonEvent::Button::left,
                scene::MouseButtonEvent::Action::release,
                foundation::NanPoint(12.0F, 12.0F)
            }
        );
        return active;
    };

    REQUIRE_FALSE(click(tree));

    SECTION("clearing theme manager restores default full motion") {
        tree.clear_theme_manager();
        CHECK(click(tree));
    }

    SECTION("destroying theme manager restores default full motion") {
        manager.reset();
        CHECK(click(tree));
    }

    SECTION("moving button into an unmanaged scene tree restores default full motion") {
        tree.set_root(nullptr);
        scene::NanSceneTree unmanaged;
        unmanaged.set_root(button);
        (void)unmanaged.layout_root(foundation::NanSize(200.0F, 80.0F));
        CHECK(click(unmanaged));
    }
}

TEST_CASE(
    "button keeps outline and focus ring above the state overlay",
    "[widget][button][state-layer]"
) {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto button = std::make_shared<widget::Button>("Outlined");
    button->set_treatment(theme::ButtonTreatment::outlined);
    tree.set_root(button);
    tree.set_focus(button.get());
    tree.dispatch_mouse_move(
        scene::MouseMoveEvent {foundation::NanPoint(20.0F, 20.0F), foundation::NanPoint::zero()}
    );

    tree.draw(dev);

    // 透明 base 不提交；状态层 → 控件描边 → 文本 → 焦点环。
    REQUIRE(dev.operations == std::vector<std::string> {"fill", "outline", "text", "outline"});
    REQUIRE(
        dev.rects[0].alpha == Catch::Approx(button->resolved_style().state_layer.hover.alpha())
    );
    REQUIRE(dev.rects[1].outline);
    REQUIRE(dev.rects[2].outline);
}

TEST_CASE("button forwards text state through its text primitive", "[widget][button][text]") {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto button = std::make_shared<widget::Button>("A very long button label");
    button->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 72.0F, button->height()));
    tree.set_root(button);

    tree.draw(dev);

    REQUIRE(
        button->text_node().font_size() == Catch::Approx(button->resolved_style().label.font_size)
    );
    REQUIRE(button->text_node().layout_result().overflowed);
    REQUIRE(dev.texts.size() == 1);
    REQUIRE(dev.texts[0].text.ends_with("..."));
}

TEST_CASE("button font size supports logical and percentage values", "[widget][button][text]") {
    // 逻辑字号：显式值优先于主题与继承上下文。
    widget::Button logical("Logical");
    logical.set_font_size(20.0F);
    (void)logical.measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 400.0F,
            .max_height = 80.0F,
        }
    );
    REQUIRE(logical.text_node().font_size() == Catch::Approx(20.0F));
    REQUIRE(logical.font_size() == Catch::Approx(20.0F));

    // 百分比字号：相对按钮自身最终高度解析，因此跟随窗口一起缩放。
    widget::Button proportional("Proportional");
    proportional.set_width(scene::percent(50.0F)).set_height(scene::percent(50.0F));
    proportional.set_font_size(scene::percent(45.0F));
    const auto size = proportional.measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 400.0F,
            .max_height = 200.0F,
        }
    );
    proportional.layout_to(
        foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), size)
    );
    REQUIRE(size.get_height() == Catch::Approx(100.0F));
    REQUIRE(proportional.text_node().font_size() == Catch::Approx(45.0F));

    // 显式值覆盖百分比；清除后回退主题配方。
    proportional.set_font_size(30.0F);
    (void)proportional.measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 400.0F,
            .max_height = 200.0F,
        }
    );
    REQUIRE(proportional.text_node().font_size() == Catch::Approx(30.0F));

    proportional.clear_font_size();
    (void)proportional.measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 400.0F,
            .max_height = 200.0F,
        }
    );
    REQUIRE(
        proportional.text_node().font_size()
        == Catch::Approx(proportional.resolved_style().label.font_size)
    );
}

TEST_CASE("button visual instances outrank inherited text context", "[widget][button][style]") {
    widget::Button button("Instance");
    theme::StyleContext context;
    context.font_size = theme::StyleValue<float>::explicit_value(31.0F);
    context.text_color = theme::StyleValue<foundation::NanColor>::explicit_value(
        foundation::NanColor::from_oklch(0.35F, 0.08F, 240.0F)
    );
    button.set_style_context(context);

    const auto instance_color = foundation::NanColor::from_oklch(0.78F, 0.12F, 30.0F);
    widget::property::write(button, widget::visual::label.color, instance_color);
    widget::property::write(button, widget::visual::label.font_size, 19.0F);
    (void)button.measure_layout(foundation::NanLayoutConstraints::loose());

    REQUIRE(button.text_node().color().approx_equals(instance_color));
    REQUIRE(button.text_node().font_size() == Catch::Approx(19.0F));

    button.clear_font_size();
    (void)button.measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(button.text_node().font_size() == Catch::Approx(31.0F));

    button.set_font_size(18.0F);
    (void)button.measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(button.text_node().font_size() == Catch::Approx(18.0F));
}

TEST_CASE("button applies font-only StyleContext changes", "[widget][button][style]") {
    widget::Button button("Font");
    auto context = theme::StyleContext {};
    auto first = theme::FontRequest {};
    first.family = resource::ResourceKey::parse("families/first");
    context.font = theme::StyleValue<theme::FontRequest>::explicit_value(first);
    button.set_style_context(context);
    REQUIRE(button.text_node().font() == first);

    auto second = first;
    second.family = resource::ResourceKey::parse("families/second");
    context.font = theme::StyleValue<theme::FontRequest>::explicit_value(second);
    button.set_style_context(context);
    REQUIRE(button.text_node().font() == second);
}

TEST_CASE("button overrides refresh detached metrics immediately", "[widget][button][style]") {
    widget::Button button("Metrics");
    const float before = button.width();
    theme::ButtonRecipeRule rule;
    rule.metrics_padding_x = theme::ThemeScalar::literal(48.0F);
    button.set_override(std::move(rule));

    REQUIRE(button.resolved_style().metrics.padding_x == Catch::Approx(48.0F));
    REQUIRE(button.width() > before);
}

TEST_CASE(
    "a focused button draws a rounded focus ring that follows its radius",
    "[widget][button][focus]"
) {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto button = std::make_shared<widget::Button>("Open");
    tree.set_root(button);
    (void)tree.layout_root(foundation::NanSize(200.0F, 60.0F));

    tree.set_focus(button.get());
    tree.draw(dev);

    // 聚焦环是描边，不是填充：找出这一帧画出的那条描边，检验它跟着控件的圆角走。
    const auto ring = std::ranges::find_if(dev.rects, [](const RecordingDevice::RectCall& call) {
        return call.outline;
    });
    REQUIRE(ring != dev.rects.end());
    REQUIRE(ring->rounded);

    // 半径 = 容器圆角 + 环外扩量。环画在控件外侧（width + 默认 1.0 gap），
    // 半径必须同步外扩才是同心的 —— 少了这一步就会退回方框。
    const auto style = button->resolved_style();
    const float expected = style.container.radius + style.focus.width + 1.0F;
    REQUIRE(ring->radius == Catch::Approx(expected));

    // 环确实在控件外一圈。
    REQUIRE(ring->rect.get_width() > button->width());
}

TEST_CASE("focus hint policy gates the button focus ring", "[widget][button][focus][hint]") {
    auto ring_count = [](RecordingDevice& dev) {
        return std::ranges::count_if(dev.rects, [](const RecordingDevice::RectCall& call) {
            return call.outline;
        });
    };

    {
        RecordingDevice dev;
        scene::NanSceneTree tree;
        auto button = std::make_shared<widget::Button>("Ring");
        tree.set_root(button);
        (void)tree.layout_root(foundation::NanSize(200.0F, 60.0F));
        tree.set_focus(button.get());
        tree.draw(dev);
        // Programmatic/unknown history defaults to a visible hint.
        REQUIRE(ring_count(dev) == 1);
    }
    {
        RecordingDevice dev;
        scene::NanSceneTree tree;
        auto button = std::make_shared<widget::Button>("Ring");
        tree.set_root(button);
        (void)tree.layout_root(foundation::NanSize(200.0F, 60.0F));
        tree.set_focus(button.get());
        tree.record_input_modality(scene::InputModality::pointer);
        tree.draw(dev);
        REQUIRE(ring_count(dev) == 0);
        REQUIRE(tree.should_show_focus_hint() == false);

        tree.record_input_modality(scene::InputModality::keyboard);
        RecordingDevice keyboard;
        tree.draw(keyboard);
        REQUIRE(ring_count(keyboard) == 1);
    }
    {
        RecordingDevice dev;
        scene::NanSceneTree tree;
        auto button = std::make_shared<widget::Button>("Ring");
        tree.set_root(button);
        (void)tree.layout_root(foundation::NanSize(200.0F, 60.0F));
        tree.set_focus(button.get());
        tree.set_focus_hint_always_visible(true);
        tree.set_window_active(false);
        tree.draw(dev);
        // The always-visible preference never bypasses the inactive-window gate.
        REQUIRE(ring_count(dev) == 0);
    }
    {
        RecordingDevice dev;
        scene::NanSceneTree tree;
        auto field = std::make_shared<widget::TextField>("Text", "focus");
        tree.set_root(field);
        (void)tree.layout_root(foundation::NanSize(240.0F, 60.0F));
        tree.set_focus(field.get());
        tree.record_input_modality(scene::InputModality::pointer);
        tree.draw(dev);
        // Editable targets keep the hint for pointer focus.
        REQUIRE(ring_count(dev) >= 1);
        REQUIRE(tree.should_show_focus_hint());
    }
}

TEST_CASE("button interaction state invalidates layout paint and semantics", "[widget][button]") {
    scene::NanSceneTree tree;
    auto button = std::make_shared<widget::Button>("State");
    tree.set_root(button);
    (void)tree.layout_root(foundation::NanSize(240.0F, 80.0F));
    button->clear_dirty(
        scene::DirtyFlags::paint | scene::DirtyFlags::layout | scene::DirtyFlags::semantics
    );

    tree.dispatch_mouse_move(
        scene::MouseMoveEvent {foundation::NanPoint(4.0F, 4.0F), foundation::NanPoint::zero()}
    );

    REQUIRE(button->is_dirty(scene::DirtyFlags::paint));
    REQUIRE(button->is_dirty(scene::DirtyFlags::layout));
    REQUIRE(button->is_dirty(scene::DirtyFlags::semantics));
}

TEST_CASE("text rejects invalid font sizes through both public paths", "[widget][text]") {
    widget::primitives::Text text("Invalid");
    REQUIRE_THROWS_AS(text.set_font_size(0.0F), std::invalid_argument);
    REQUIRE_THROWS_AS(
        widget::property::write(text, widget::visual::label.font_size, -1.0F),
        std::invalid_argument
    );
}

TEST_CASE("button text overflow controls its internal text primitive", "[widget][button][text]") {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto button = std::make_shared<widget::Button>("A very long button label");
    button->set_text_overflow(text::TextOverflow::clip);
    button->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 72.0F, button->height()));
    tree.set_root(button);

    tree.draw(dev);

    REQUIRE(button->text_overflow() == text::TextOverflow::clip);
    REQUIRE(button->text_node().overflow() == text::TextOverflow::clip);
    REQUIRE(button->text_node().layout_result().overflowed);
    REQUIRE(dev.texts.size() == 1);
    REQUIRE_FALSE(dev.texts[0].text.ends_with("..."));
}

TEST_CASE("semantic actions activate and focus buttons", "[widget][button][semantics]") {
    scene::NanSceneTree tree;
    auto button = std::make_shared<widget::Button>("Save");
    int activations = 0;
    button->set_on_click([&] { ++activations; });
    tree.set_root(button);

    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(button->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.role == semantics::Role::button);
    REQUIRE(node->properties.label == "Save");
    REQUIRE(semantics::supports(node->properties.actions, semantics::Action::activate));
    REQUIRE(semantics::supports(node->properties.actions, semantics::Action::focus));

    REQUIRE(tree.perform_semantics_action(
        button->semantics_id(),
        {.action = semantics::Action::activate}
    ));
    REQUIRE(activations == 1);
    REQUIRE(
        tree.perform_semantics_action(button->semantics_id(), {.action = semantics::Action::focus})
    );
    REQUIRE(tree.focused_node() == button.get());

    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(button->semantics_id());
    REQUIRE(node->properties.state.focused);

    button->set_disabled(true);
    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(button->semantics_id());
    REQUIRE(node->properties.state.disabled);
    REQUIRE(node->properties.actions == semantics::Action::none);
    REQUIRE_FALSE(tree.perform_semantics_action(
        button->semantics_id(),
        {.action = semantics::Action::activate}
    ));
}

TEST_CASE(
    "text field semantics expose value and editable state",
    "[widget][text-field][semantics]"
) {
    scene::NanSceneTree tree;
    auto field = std::make_shared<widget::TextField>("draft", "Task title");
    tree.set_root(field);

    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(field->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.role == semantics::Role::text_field);
    REQUIRE(node->properties.label == "Task title");
    REQUIRE(node->properties.value == "draft");
    REQUIRE(semantics::supports(node->properties.actions, semantics::Action::set_value));

    REQUIRE(tree.perform_semantics_action(
        field->semantics_id(),
        {.action = semantics::Action::set_value, .value = "review"}
    ));
    REQUIRE(field->value() == "review");

    field->set_invalid(true);
    field->set_read_only(true);
    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(field->semantics_id());
    REQUIRE(node->properties.value == "review");
    REQUIRE(node->properties.state.invalid);
    REQUIRE(node->properties.state.read_only);
    REQUIRE_FALSE(semantics::supports(node->properties.actions, semantics::Action::set_value));
}

TEST_CASE("button label alignment comes from its recipe", "[widget][button][align]") {
    const auto theme = theme::default_theme();

    // 默认配方的对齐是 center —— 也就是"加入对齐之前" Button::on_draw 里那套硬编码居中
    // 的等价物。它现在由配方表达，因此可被主题与实例覆盖改写。
    {
        auto button = std::make_shared<widget::Button>("Open", theme);
        REQUIRE(button->resolved_style().label.align == theme::TextAlign::center);
    }

    const auto draw_x = [&theme](const std::optional<theme::TextAlign> override_align) -> float {
        RecordingDevice dev;
        scene::NanSceneTree tree;
        auto root = std::make_shared<scene::NanControl>(foundation::NanSize(240.0F, 40.0F));
        auto button = std::make_shared<widget::Button>("Open", theme);
        if (override_align) {
            button->set_override(theme::ButtonRecipeRule {.label_align = *override_align});
        }
        root->add_child(button);
        tree.set_root(root);
        (void)tree.layout_root(foundation::NanSize(240.0F, 40.0F));
        tree.draw(dev);
        REQUIRE(dev.texts.size() == 1);
        return dev.texts[0].position.get_x();
    };

    // 按钮被拉伸到比标签宽得多：这时对齐才有可分辨的余地。
    const float centered = draw_x(std::nullopt);
    const float left = draw_x(theme::TextAlign::start);
    const float right = draw_x(theme::TextAlign::end);

    REQUIRE(left < centered);
    REQUIRE(centered < right);
    // 对齐是在**内容区**（按钮减内边距）里做的，所以三种取值都落在按钮内部。
    REQUIRE(left > 0.0F);
    REQUIRE(right < 240.0F);
    // 居中时左右留白相等。
    REQUIRE(centered - left == Catch::Approx(right - centered).margin(0.5F));
}

TEST_CASE(
    "button ripple clips itself when the device cannot clip to a rounded outline",
    "[widget][button][ripple]"
) {
    // 接口默认的 draw_circle_clipped_rounded_rect 只画**未裁剪**的圆。设备如实报告
    // supports_rounded_clip() == false 时，painter 必须自己用矩形裁剪保证水波纹不溢出，
    // 否则圆角容器上会看到波纹漏到外面（见 platform_backend_contract.md §3）。
    RecordingDevice dev;
    dev.rounded_clip_supported = false;
    scene::NanSceneTree tree;
    auto button = std::make_shared<widget::Button>("Ripple");
    button->set_position(foundation::NanPoint(10.0F, 20.0F));
    tree.set_root(button);

    tree.dispatch_mouse_move(
        scene::MouseMoveEvent {foundation::NanPoint(24.0F, 32.0F), foundation::NanPoint::zero()}
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(24.0F, 32.0F)
        }
    );
    tree.process(button->resolved_style().ripple.duration * 0.5F);
    tree.draw(dev);

    REQUIRE(dev.ripples.empty()); // 没有走圆角裁剪入口
    REQUIRE(dev.circles == 1); // 画了圆
    REQUIRE(dev.clips.size() == 1); // 并且自己套了矩形裁剪
    REQUIRE(dev.clips[0].get_left() == Catch::Approx(10.0F));
    REQUIRE(dev.clips[0].get_top() == Catch::Approx(20.0F));
}
