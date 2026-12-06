#include "theme_test_support.hpp"
//
// Theme DesignSystem / shared-fragment tests.
//

#include <nandina/foundation/geometry.hpp>
#include <nandina/foundation/motion/animated_property.hpp>
#include <nandina/reactive/scope.hpp>
#include <nandina/render/render_device.hpp>
#include <nandina/scene/animation_host.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/design_system.hpp>
#include <nandina/theme/theme.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/theme/theme_presentation.hpp>
#include <nandina/theme/typography_scale.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/layout.hpp>
#include <nandina/widget/slider.hpp>
#include <nandina/widget/text_field.hpp>

#include <array>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    using namespace nandina;

    void
    require_same_color(const foundation::NanColor& actual, const foundation::NanColor& expected) {
        const auto actual_oklch = actual.oklch();
        const auto expected_oklch = expected.oklch();
        REQUIRE(actual_oklch.light == Catch::Approx(expected_oklch.light));
        REQUIRE(actual_oklch.chroma == Catch::Approx(expected_oklch.chroma));
        REQUIRE(actual_oklch.hue == Catch::Approx(expected_oklch.hue));
        REQUIRE(actual_oklch.alpha == Catch::Approx(expected_oklch.alpha));
    }

    // 预先定义的整份色板比较助手；当前测试未调用（保留给后续用例），
    // 显式标注以保持本文件编译无警告。
    [[maybe_unused]] void require_same_scheme(
        const theme::NanColorScheme& actual,
        const theme::NanColorScheme& expected
    ) {
        require_same_color(actual.background, expected.background);
        require_same_color(actual.foreground, expected.foreground);
        require_same_color(actual.card, expected.card);
        require_same_color(actual.card_foreground, expected.card_foreground);
        require_same_color(actual.popover, expected.popover);
        require_same_color(actual.popover_foreground, expected.popover_foreground);
        require_same_color(actual.primary, expected.primary);
        require_same_color(actual.primary_foreground, expected.primary_foreground);
        require_same_color(actual.secondary, expected.secondary);
        require_same_color(actual.secondary_foreground, expected.secondary_foreground);
        require_same_color(actual.muted, expected.muted);
        require_same_color(actual.muted_foreground, expected.muted_foreground);
        require_same_color(actual.accent, expected.accent);
        require_same_color(actual.accent_foreground, expected.accent_foreground);
        require_same_color(actual.destructive, expected.destructive);
        require_same_color(actual.destructive_foreground, expected.destructive_foreground);
        require_same_color(actual.border, expected.border);
        require_same_color(actual.input, expected.input);
        require_same_color(actual.ring, expected.ring);
        require_same_color(actual.tertiary, expected.tertiary);
        require_same_color(actual.tertiary_foreground, expected.tertiary_foreground);
        require_same_color(actual.surface, expected.surface);
        require_same_color(actual.surface_foreground, expected.surface_foreground);
        require_same_color(actual.surface_variant, expected.surface_variant);
        require_same_color(actual.surface_variant_foreground, expected.surface_variant_foreground);
        require_same_color(actual.success, expected.success);
        require_same_color(actual.success_foreground, expected.success_foreground);
        require_same_color(actual.warning, expected.warning);
        require_same_color(actual.warning_foreground, expected.warning_foreground);
        require_same_color(actual.error, expected.error);
        require_same_color(actual.error_foreground, expected.error_foreground);
        require_same_color(actual.info, expected.info);
        require_same_color(actual.info_foreground, expected.info_foreground);
        require_same_color(actual.ring, expected.ring);
        require_same_color(actual.selection, expected.selection);
    }

    /** revision 观察探针：统计视觉维度与动效维度的内部通知次数。 */
    class RevisionProbe final: public theme::ThemeObserver {
    public:
        std::uint64_t changes = 0;
        std::uint64_t visual_changes = 0;
        std::uint64_t motion_changes = 0;
        theme::ThemeInvalidation last_invalidation {};
        theme::ColorAppearance last_appearance = theme::ColorAppearance::light;
        bool last_reduced_motion = false;

        void on_theme_revision_changed(const theme::ThemeManager& manager) override {
            ++changes;
            ++visual_changes;
            last_appearance = manager.appearance();
            last_reduced_motion = manager.reduced_motion();
        }
        void on_theme_invalidated(
            const theme::ThemeManager& manager,
            const theme::ThemeInvalidation invalidation
        ) override {
            last_invalidation = invalidation;
            if (invalidation.visual()) {
                on_theme_revision_changed(manager);
            }
            else if (invalidation.motion) {
                ++changes;
                last_appearance = manager.appearance();
                last_reduced_motion = manager.reduced_motion();
            }
            if (invalidation.motion) {
                ++motion_changes;
            }
        }
        void on_theme_manager_destroyed(const theme::ThemeManager& /*manager*/) noexcept override {}
    };

    /** 最小绘制录制设备：记录 rect / outline 调用。 */
    class RecordingDevice final: public render::IRenderDevice {
    public:
        struct RectCall {
            foundation::NanRect rect;
            bool outline = false;
        };

        std::vector<RectCall> rects;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect& r, const foundation::NanColor&) override {
            rects.push_back({.rect = r, .outline = false});
        }
        void draw_rect_outline(
            const foundation::NanRect& r,
            float,
            const foundation::NanColor&
        ) override {
            rects.push_back({.rect = r, .outline = true});
        }
        void draw_rounded_rect(
            const foundation::NanRect& r,
            float,
            const foundation::NanColor&
        ) override {
            rects.push_back({.rect = r, .outline = false});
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
} // namespace

TEST_CASE(
    "design system resolves fragment tokens against the active palette",
    "[theme][design-system]"
) {
    const auto system = theme::default_design_system();
    const auto box = theme::resolve(
        system,
        theme::ColorAppearance::light,
        system.components.button.base.container
    );
    // base 容器：background 透明 + radius_md（treatment 规则在此之上覆盖）
    REQUIRE(box.fill.oklch().light == Catch::Approx(system.light.background.oklch().light));
    REQUIRE(box.fill.alpha() == Catch::Approx(0.0F));
    REQUIRE(box.radius == Catch::Approx(system.tokens.radius.md));

    const auto focus =
        theme::resolve(system, theme::ColorAppearance::light, system.components.button.base.focus);
    REQUIRE(focus.width == Catch::Approx(system.tokens.border.focus_ring));
}

TEST_CASE(
    "resolve_button produces recipe-driven values for filled medium normal",
    "[theme][design-system]"
) {
    const auto system = theme::default_design_system();
    constexpr auto appearance = theme::ColorAppearance::light;
    const auto resolved = theme::resolve_button(
        system,
        appearance,
        theme::ButtonTone::primary,
        theme::ButtonTreatment::filled,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::normal
    );
    // filled：accent 实心 + 反色文本
    REQUIRE(
        resolved.container.fill.oklch().light == Catch::Approx(system.light.primary.oklch().light)
    );
    REQUIRE(resolved.container.border_width == Catch::Approx(0.0F));
    REQUIRE(
        resolved.label.color.oklch().light
        == Catch::Approx(system.light.primary_foreground.oklch().light)
    );
    // medium（base）：36 高 / spacing.lg 内边距 / label 角色字号
    REQUIRE(resolved.metrics.height == Catch::Approx(36.0F));
    REQUIRE(resolved.metrics.padding_x == Catch::Approx(system.tokens.spacing.lg));
    REQUIRE(
        resolved.label.font_size
        == Catch::Approx(
            theme_test::role_px(system.tokens.typography.scale, theme::TypographyRole::label)
        )
    );
    // 焦点环始终开启（与遗留语义一致）
    REQUIRE(resolved.focus.width == Catch::Approx(system.tokens.border.focus_ring));
}

TEST_CASE(
    "component recipes consume semantic typography role tokens",
    "[theme][typography][recipe]"
) {
    auto custom = theme::default_theme();
    auto& scale = custom.tokens.typography.scale;
    scale.roles[theme::typography_role_index(theme::TypographyRole::label)] =
        theme::TypographyRoleStyle {
            .size = theme::TextSize::xl,
            .leading = theme::Leading::tight,
            .font_weight = 500,
    };
    const auto system = theme::design_system_from_theme(custom);

    // The default Button recipe must reference the role token, not the legacy label_sm value.
    const auto& font_size = system.components.button.base.label.font_size.value();
    const auto* token = std::get_if<theme::ScalarToken>(&font_size);
    REQUIRE(token != nullptr);
    REQUIRE(*token == theme::ScalarToken::typography_role_label);

    // Overriding the label role to xl (20 px) changes the component's resolved font size.
    const auto resolved = theme::resolve_button(
        system,
        theme::ColorAppearance::light,
        theme::ButtonTone::primary,
        theme::ButtonTreatment::filled,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::normal
    );
    REQUIRE(resolved.label.font_size == Catch::Approx(20.0F));
}

TEST_CASE(
    "design system button rules overlay the base resolution by selector",
    "[theme][design-system]"
) {
    auto system = theme::default_design_system();
    theme::ButtonRecipeRule rule;
    rule.selector.state = theme::ButtonVisualState::hovered;
    rule.container_radius = theme::ThemeScalar::literal(99.0F);
    rule.label_color = theme::ThemeColor::token(theme::ColorToken::error);
    system.components.button.rules.push_back(rule);

    const auto hovered = theme::resolve_button(
        system,
        theme::ColorAppearance::light,
        theme::ButtonTone::primary,
        theme::ButtonTreatment::filled,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::hovered
    );
    REQUIRE(hovered.container.radius == Catch::Approx(99.0F));
    REQUIRE(hovered.label.color.oklch().light == Catch::Approx(system.light.error.oklch().light));

    const auto normal = theme::resolve_button(
        system,
        theme::ColorAppearance::light,
        theme::ButtonTone::primary,
        theme::ButtonTreatment::filled,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::normal
    );
    REQUIRE(normal.container.radius != Catch::Approx(99.0F));
}

TEST_CASE("button state layer is recipe data and can be overridden", "[theme][design-system]") {
    const auto system = theme::default_design_system();
    constexpr auto appearance = theme::ColorAppearance::light;

    // filled 保留 accent 基础填充，并把 on_accent + hover alpha 解析为独立叠加色。
    const auto hovered = theme::resolve_button(
        system,
        appearance,
        theme::ButtonTone::primary,
        theme::ButtonTreatment::filled,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::hovered
    );
    const auto accent = system.light.primary;
    const auto on_accent = system.light.primary_foreground;
    REQUIRE(hovered.container.fill.oklch().light == Catch::Approx(accent.oklch().light));
    REQUIRE(hovered.state_layer.hover.oklch().light == Catch::Approx(on_accent.oklch().light));
    REQUIRE(
        hovered.state_layer.hover.alpha() == Catch::Approx(system.tokens.opacity.hover_overlay)
    );
    REQUIRE(
        theme::button_state_layer_color(hovered, theme::ButtonVisualState::hovered).alpha()
        == Catch::Approx(system.tokens.opacity.hover_overlay)
    );
    // normal / disabled 不选择状态层，基础填充始终保持 treatment 的 accent 实心。
    const auto normal = theme::resolve_button(
        system,
        appearance,
        theme::ButtonTone::primary,
        theme::ButtonTreatment::filled,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::normal
    );
    REQUIRE(normal.container.fill.oklch().light == Catch::Approx(accent.oklch().light));
    REQUIRE(
        theme::button_state_layer_color(normal, theme::ButtonVisualState::normal).alpha()
        == Catch::Approx(0.0F)
    );

    // 品牌主题可覆盖某个 treatment 的 hover 状态层，无需改解析器。
    auto branded = theme::default_design_system();
    theme::ButtonRecipeRule override_rule;
    override_rule.selector.treatment = theme::ButtonTreatment::filled;
    override_rule.state_layer_hover = theme::ThemeColor::token(theme::ColorToken::error);
    branded.components.button.rules.push_back(override_rule);
    const auto branded_hovered = theme::resolve_button(
        branded,
        appearance,
        theme::ButtonTone::primary,
        theme::ButtonTreatment::filled,
        theme::ButtonSize::medium,
        theme::ButtonVisualState::hovered
    );
    REQUIRE(
        branded_hovered.container.fill.oklch().light
        == Catch::Approx(branded.light.primary.oklch().light)
    );
    REQUIRE(
        branded_hovered.state_layer.hover.oklch().light
        == Catch::Approx(branded.light.error.oklch().light)
    );
}

TEST_CASE(
    "resolve_checkbox and resolve_slider produce composed fragments",
    "[theme][design-system]"
) {
    const auto system = theme::default_design_system();
    constexpr auto appearance = theme::ColorAppearance::light;

    const auto checkbox = theme::resolve_checkbox(
        system,
        appearance,
        /*checked=*/true,
        theme::CheckboxVisualState::normal
    );
    REQUIRE(
        checkbox.indicator.fill.oklch().light == Catch::Approx(system.light.primary.oklch().light)
    );
    REQUIRE(checkbox.metrics.box_size == Catch::Approx(16.0F));
    REQUIRE(checkbox.metrics.gap == Catch::Approx(system.tokens.spacing.sm));

    const auto slider = theme::resolve_slider(system, appearance, theme::SliderVisualState::normal);
    REQUIRE(
        slider.active_track.box.fill.oklch().light
        == Catch::Approx(system.light.primary.oklch().light)
    );
    REQUIRE(slider.active_track.thickness == Catch::Approx(4.0F));
    REQUIRE(slider.metrics.min_height == Catch::Approx(32.0F));
}

TEST_CASE("ThemeManager apply publishes exactly one revision", "[theme][manager][atomic]") {
    // probe 先于 manager 构造，保证 manager 析构时观察者仍存活。
    RevisionProbe probe;
    theme_test::Manager manager;
    manager.add_observer(probe);
    const auto before = manager.revision();

    auto system = theme::default_design_system();
    system.light.primary = theme::nan_color(0.51F, 0.10F, 200.0F);
    manager.apply(std::make_shared<const theme::DesignSystem>(std::move(system)));

    REQUIRE(manager.revision() == before + 1);
    REQUIRE(probe.changes == 1);
    REQUIRE(manager.design_system().light.primary.oklch().light == Catch::Approx(0.51F));
    REQUIRE(manager.theme().palette.primary.oklch().light == Catch::Approx(0.51F));
}

TEST_CASE("motion preference resolves system and explicit reduced motion", "[theme][motion]") {
    theme_test::Manager manager;
    RevisionProbe probe;
    manager.add_observer(probe);

    REQUIRE(manager.motion_preference() == theme::MotionPreference::system);
    REQUIRE_FALSE(manager.reduced_motion());

    manager.set_system_reduced_motion(true);
    REQUIRE(manager.reduced_motion());
    REQUIRE(probe.changes == 1);

    manager.set_motion_preference(theme::MotionPreference::full);
    REQUIRE_FALSE(manager.reduced_motion());
    REQUIRE(probe.changes == 2);

    manager.set_system_reduced_motion(false);
    REQUIRE_FALSE(manager.reduced_motion());
    REQUIRE(probe.changes == 2);

    manager.set_motion_preference(theme::MotionPreference::reduced);
    REQUIRE(manager.reduced_motion());
    REQUIRE(probe.changes == 3);

    manager.set_motion_preference(theme::MotionPreference::system);
    REQUIRE_FALSE(manager.reduced_motion());
    REQUIRE(probe.changes == 4);
    REQUIRE(probe.visual_changes == 0);
    REQUIRE(probe.motion_changes == 4);
    REQUIRE(probe.last_invalidation == theme::ThemeInvalidation {.motion = true});

    manager.remove_observer(probe);
}

TEST_CASE(
    "system preference snapshot updates appearance and motion atomically",
    "[theme][manager][atomic][platform]"
) {
    theme_test::Manager manager;
    RevisionProbe probe;
    manager.add_observer(probe);
    const theme::SystemPreferences default_preferences {
        .appearance = theme::ColorAppearance::light,
        .reduced_motion = false,
    };

    REQUIRE(manager.system_preferences() == default_preferences);
    REQUIRE(manager.appearance() == theme::ColorAppearance::light);
    REQUIRE_FALSE(manager.reduced_motion());

    manager.set_system_preferences({
        .appearance = theme::ColorAppearance::dark,
        .reduced_motion = true,
    });

    REQUIRE(manager.appearance() == theme::ColorAppearance::dark);
    REQUIRE(manager.reduced_motion());
    REQUIRE(probe.changes == 1);
    REQUIRE(probe.visual_changes == 1);
    REQUIRE(probe.motion_changes == 1);
    REQUIRE(
        probe.last_invalidation
        == theme::ThemeInvalidation {.appearance = true, .content = true, .motion = true}
    );
    REQUIRE(probe.last_appearance == theme::ColorAppearance::dark);
    REQUIRE(probe.last_reduced_motion);

    manager.set_system_preferences(manager.system_preferences());
    REQUIRE(probe.changes == 1);

    manager.remove_observer(probe);
}

TEST_CASE("explicit preferences mask platform snapshot revisions", "[theme][manager][platform]") {
    theme_test::Manager manager;
    manager.set_preference(theme::ThemePreference::light);
    manager.set_motion_preference(theme::MotionPreference::full);
    RevisionProbe probe;
    manager.add_observer(probe);
    const theme::SystemPreferences platform_preferences {
        .appearance = theme::ColorAppearance::dark,
        .reduced_motion = true,
    };

    manager.set_system_preferences(platform_preferences);

    REQUIRE(manager.system_preferences() == platform_preferences);
    REQUIRE(manager.appearance() == theme::ColorAppearance::light);
    REQUIRE_FALSE(manager.reduced_motion());
    REQUIRE(probe.changes == 0);

    manager.set_preference(theme::ThemePreference::system);
    REQUIRE(manager.appearance() == theme::ColorAppearance::dark);
    REQUIRE(probe.changes == 1);
    REQUIRE(probe.visual_changes == 1);
    REQUIRE(probe.motion_changes == 0);

    manager.set_motion_preference(theme::MotionPreference::system);
    REQUIRE(manager.reduced_motion());
    REQUIRE(probe.changes == 2);
    REQUIRE(probe.visual_changes == 1);
    REQUIRE(probe.motion_changes == 1);

    manager.remove_observer(probe);
}

TEST_CASE(
    "equivalent explicit appearance does not publish a revision",
    "[theme][manager][appearance]"
) {
    theme_test::Manager manager;
    RevisionProbe probe;
    manager.add_observer(probe);

    manager.set_preference(theme::ThemePreference::light);

    REQUIRE(manager.preference() == theme::ThemePreference::light);
    REQUIRE(manager.appearance() == theme::ColorAppearance::light);
    REQUIRE(probe.changes == 0);

    manager.remove_observer(probe);
}

TEST_CASE("default design system defines reusable motion durations", "[theme][motion]") {
    const auto system = theme::default_design_system();

    REQUIRE(system.tokens.motion.short_duration == Catch::Approx(0.12F));
    REQUIRE(system.tokens.motion.medium_duration == Catch::Approx(0.20F));
    REQUIRE(system.tokens.motion.long_duration == Catch::Approx(0.32F));
}

TEST_CASE(
    "one DesignSystem carries light and dark palettes switched by preference",
    "[theme][manager][appearance]"
) {
    theme_test::Manager manager;
    auto system = theme::default_design_system();
    system.light.primary = theme::nan_color(0.82F, 0.08F, 250.0F);
    system.dark.primary = theme::nan_color(0.38F, 0.08F, 250.0F);
    manager.apply(std::make_shared<const theme::DesignSystem>(std::move(system)));

    REQUIRE(manager.theme().palette.primary.oklch().light == Catch::Approx(0.82F));
    manager.set_preference(theme::ThemePreference::dark);
    REQUIRE(manager.theme().palette.primary.oklch().light == Catch::Approx(0.38F));
    manager.set_preference(theme::ThemePreference::light);
    REQUIRE(manager.theme().palette.primary.oklch().light == Catch::Approx(0.82F));
}

TEST_CASE("default light/dark palettes keep on_* contrast and flip neutrals", "[theme][palette]") {
    const auto light = theme::default_light_palette();
    const auto dark = theme::default_dark_palette();

    // 每对 on_*/底色需拉开明度（|ΔL| ≥ 0.25），防止可读性退化。
    const auto check_pairs = [](const theme::NanColorScheme& scheme) {
        const auto diff = [](const foundation::NanColor& a, const foundation::NanColor& b) {
            return std::abs(a.oklch().light - b.oklch().light);
        };
        REQUIRE(diff(scheme.background, scheme.foreground) >= 0.25F);
        REQUIRE(diff(scheme.surface, scheme.surface_foreground) >= 0.25F);
        REQUIRE(diff(scheme.surface_variant, scheme.surface_variant_foreground) >= 0.25F);
        REQUIRE(diff(scheme.primary, scheme.primary_foreground) >= 0.25F);
        REQUIRE(diff(scheme.secondary, scheme.secondary_foreground) >= 0.25F);
        REQUIRE(diff(scheme.tertiary, scheme.tertiary_foreground) >= 0.25F);
        REQUIRE(diff(scheme.success, scheme.success_foreground) >= 0.25F);
        REQUIRE(diff(scheme.warning, scheme.warning_foreground) >= 0.25F);
        REQUIRE(diff(scheme.error, scheme.error_foreground) >= 0.25F);
    };
    check_pairs(light);
    check_pairs(dark);

    // 中性色两模式显著翻转：亮=浅底深字，暗=深底浅字。
    REQUIRE(light.background.oklch().light > dark.background.oklch().light + 0.5F);
    REQUIRE(light.surface_foreground.oklch().light < dark.surface_foreground.oklch().light - 0.5F);
    // 品牌色两模式不同档：亮色用较深的档位（配浅字），暗色提亮（shadcn blue 约定）。
    REQUIRE(dark.primary.oklch().light > light.primary.oklch().light);
}

TEST_CASE(
    "default reference palette provides seven ordered eleven-stop scales",
    "[theme][palette][reference]"
) {
    const auto reference = theme::default_reference_palette();
    const std::array<const theme::NanColorScale*, 7> scales {
        &reference.primary,
        &reference.secondary,
        &reference.tertiary,
        &reference.neutral,
        &reference.success,
        &reference.warning,
        &reference.error,
    };

    // 每条色阶必须是**单调**的（相邻档明度不等、方向一致），但方向不强制：
    // 历史上 error 色阶是降序书写的（shade_50 最深），语义映射已按此适配。
    for (const auto* scale: scales) {
        STATIC_REQUIRE(theme::NanColorScale::stop_count == 11);
        const bool descending = scale->stops[0].oklch().light > scale->stops[1].oklch().light;
        for (std::size_t index = 1; index < scale->stops.size(); ++index) {
            CAPTURE(index);
            const auto previous = scale->stops[index - 1].oklch().light;
            const auto current = scale->stops[index].oklch().light;
            REQUIRE(previous != Catch::Approx(current));
            if (descending) {
                REQUIRE(previous > current);
            }
            else {
                REQUIRE(previous < current);
            }
        }
    }
}

TEST_CASE(
    "semantic palette generator maps reference tones by appearance",
    "[theme][palette][generator]"
) {
    const auto reference = theme::default_reference_palette();
    const auto light = theme::make_color_scheme(reference, theme::ColorAppearance::light);
    const auto dark = theme::make_color_scheme(reference, theme::ColorAppearance::dark);

    require_same_color(light.background, reference.neutral.at(theme::ColorShade::shade_50));
    require_same_color(light.surface, reference.neutral.at(theme::ColorShade::shade_100));
    require_same_color(light.surface_variant, reference.neutral.at(theme::ColorShade::shade_200));
    require_same_color(light.border, reference.neutral.at(theme::ColorShade::shade_500));
    require_same_color(
        light.surface_variant_foreground,
        reference.neutral.at(theme::ColorShade::shade_700)
    );

    require_same_color(dark.background, reference.neutral.at(theme::ColorShade::shade_950));
    require_same_color(dark.surface, reference.neutral.at(theme::ColorShade::shade_900));
    require_same_color(dark.surface_variant, reference.neutral.at(theme::ColorShade::shade_800));
    require_same_color(dark.border, reference.neutral.at(theme::ColorShade::shade_600));
    require_same_color(
        dark.surface_variant_foreground,
        reference.neutral.at(theme::ColorShade::shade_400)
    );

    require_same_color(light.primary, reference.primary.at(theme::ColorShade::shade_500));
    require_same_color(dark.primary, reference.primary.at(theme::ColorShade::shade_500));
    require_same_color(
        light.primary_foreground,
        reference.primary.at(theme::ColorShade::shade_950)
    );
    require_same_color(light.success, reference.success.at(theme::ColorShade::shade_500));
    require_same_color(light.warning, reference.warning.at(theme::ColorShade::shade_500));
    require_same_color(light.error, reference.error.at(theme::ColorShade::shade_500));
    require_same_color(light.ring, light.primary);
    require_same_color(light.selection, light.primary.with_alpha(0.32F));
}

TEST_CASE(
    "palette variant policy can lift dark brand tones without changing light",
    "[theme][palette][policy]"
) {
    const auto reference = theme::default_reference_palette();
    const auto policy = theme::PaletteVariantPolicy::material_dark_tone();
    const auto light = theme::make_color_scheme(reference, theme::ColorAppearance::light, policy);
    const auto dark = theme::make_color_scheme(reference, theme::ColorAppearance::dark, policy);

    require_same_color(light.primary, reference.primary.at(theme::ColorShade::shade_500));
    // secondary 是中性次操作色，取策略指定的中性档而不是品牌辅色档。
    require_same_color(light.secondary, reference.neutral.at(policy.light_secondary));
    require_same_color(light.tertiary, reference.tertiary.at(theme::ColorShade::shade_500));
    require_same_color(dark.primary, reference.primary.at(theme::ColorShade::shade_400));
    require_same_color(dark.secondary, reference.neutral.at(policy.dark_secondary));
    require_same_color(dark.tertiary, reference.tertiary.at(theme::ColorShade::shade_400));
    require_same_color(dark.ring, dark.primary);
}

TEST_CASE("default palettes come from direct semantic specs", "[theme][palette]") {
    const auto light = theme::default_light_palette();
    const auto dark = theme::default_dark_palette();

    // 默认色板走「直接声明语义值」那条作者路径，不再由参考色阶派生的别名组装。

    // shadcn 对齐默认值：中性底 + 蓝色品牌，且品牌色在两模式下不同档。
    REQUIRE(light.background.oklch().light == Catch::Approx(1.0F));
    REQUIRE(dark.background.oklch().light == Catch::Approx(0.141F));
    // shadcn 经典中性默认：primary 是近黑中性色（chroma == 0），不带品牌色相。
    REQUIRE(light.primary.oklch().chroma == Catch::Approx(0.0F));
    REQUIRE(light.primary.oklch().light < 0.3F);
    REQUIRE(dark.primary.oklch().chroma == Catch::Approx(0.0F));
    REQUIRE(dark.primary.oklch().light > light.primary.oklch().light);
    // 亮色下卡片比页面低 2.5% 明度（靠 border 收边）；暗色下卡片必须比背景更亮。
    REQUIRE(light.card.oklch().light < light.background.oklch().light);
    REQUIRE(light.background.oklch().light - light.card.oklch().light >= 0.02F);
    REQUIRE(dark.card.oklch().light > dark.background.oklch().light + 0.02F);
    // 暗色边框是半透明白（shadcn 约定），不是固定灰。
    REQUIRE(dark.border.alpha() < 1.0F);
    REQUIRE(light.border.alpha() == Catch::Approx(1.0F));
}

TEST_CASE("attached widget follows an atomic DesignSystem apply", "[theme][manager][widget]") {
    theme_test::Manager manager;
    auto system = theme::default_design_system();
    system.light.primary = theme::nan_color(0.61F, 0.12F, 200.0F);
    manager.apply(std::make_shared<const theme::DesignSystem>(std::move(system)));

    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);
    auto button = std::make_shared<widget::Button>("Apply");
    tree.set_root(button);

    REQUIRE(button->theme_ref().palette.primary.oklch().light == Catch::Approx(0.61F));
    REQUIRE(button->resolved_style().container.fill.oklch().light == Catch::Approx(0.61F));
}

TEST_CASE(
    "legacy named themes and families still route through the design system",
    "[theme][manager][compat]"
) {
    theme_test::Manager manager;
    auto light = theme::default_theme();
    light.palette.primary = theme::nan_color(0.72F, 0.12F, 120.0F);
    auto dark = theme::default_theme();
    dark.palette.primary = theme::nan_color(0.38F, 0.12F, 120.0F);
    REQUIRE(manager.register_theme("brand-light", light));
    REQUIRE(manager.register_theme("brand-dark", dark));
    REQUIRE(manager.register_family("brand", "brand-light", "brand-dark"));
    REQUIRE(manager.activate_family("brand"));

    REQUIRE(manager.active_name() == "brand-light");
    REQUIRE(manager.theme().palette.primary.oklch().light == Catch::Approx(0.72F));
    REQUIRE(
        manager.design_system().palette(theme::ColorAppearance::light).primary.oklch().light
        == Catch::Approx(0.72F)
    );

    manager.set_system_appearance(theme::ColorAppearance::dark);
    REQUIRE(manager.active_name() == "brand-dark");
    REQUIRE(manager.theme().palette.primary.oklch().light == Catch::Approx(0.38F));
    REQUIRE(
        manager.design_system().palette(theme::ColorAppearance::dark).primary.oklch().light
        == Catch::Approx(0.38F)
    );
}

TEST_CASE("Button set_override patches fields and survives a system apply", "[theme][override]") {
    theme_test::Manager manager;
    auto system = theme::default_design_system();
    system.light.primary = theme::nan_color(0.60F, 0.10F, 200.0F);
    manager.apply(std::make_shared<const theme::DesignSystem>(std::move(system)));

    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);
    auto button = std::make_shared<widget::Button>("Override");
    theme::ButtonRecipeRule rule;
    rule.container_radius = theme::ThemeScalar::literal(99.0F);
    rule.label_color = theme::ThemeColor::token(theme::ColorToken::error);
    button->set_override(std::move(rule));
    tree.set_root(button);

    // 覆盖字段生效，未覆盖字段跟随当前系统。
    REQUIRE(button->resolved_style().container.radius == Catch::Approx(99.0F));
    REQUIRE(
        button->resolved_style().label.color.oklch().light
        == Catch::Approx(manager.theme().palette.error.oklch().light)
    );
    REQUIRE(button->resolved_style().container.fill.oklch().light == Catch::Approx(0.60F));

    // 系统切换：覆盖保留且跟随新快照重解析，未覆盖字段跟随新系统（不冻结）。
    auto next = theme::default_design_system();
    next.light.primary = theme::nan_color(0.30F, 0.10F, 200.0F);
    next.light.error = theme::nan_color(0.44F, 0.10F, 20.0F);
    manager.apply(std::make_shared<const theme::DesignSystem>(std::move(next)));

    REQUIRE(button->resolved_style().container.radius == Catch::Approx(99.0F));
    REQUIRE(button->resolved_style().label.color.oklch().light == Catch::Approx(0.44F));
    REQUIRE(button->resolved_style().container.fill.oklch().light == Catch::Approx(0.30F));
}

TEST_CASE("Slider set_override patches thumb radius", "[theme][override]") {
    auto slider = std::make_shared<widget::Slider>("Scale", 0.5F, 0.0F, 1.0F, 0.05F);
    theme::SliderRecipeRule rule;
    rule.thumb_radius = theme::ThemeScalar::literal(12.0F);
    slider->set_override(std::move(rule));
    REQUIRE(slider->resolved_style().thumb.radius == Catch::Approx(12.0F));
}

TEST_CASE("detached widget resolves against its fallback design system", "[theme][override]") {
    auto button = std::make_shared<widget::Button>("Detached");
    const auto fallback = theme::default_theme();
    REQUIRE(
        button->theme_ref().palette.primary.oklch().light
        == Catch::Approx(fallback.palette.primary.oklch().light)
    );
    const auto style = button->resolved_style();
    REQUIRE(
        style.container.fill.oklch().light == Catch::Approx(fallback.palette.primary.oklch().light)
    );
    REQUIRE(style.metrics.height == Catch::Approx(36.0F)); // medium 尺寸（shadcn h-9）
}

TEST_CASE("focused button draws a normalized focus ring", "[theme][painter]") {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto button = std::make_shared<widget::Button>("Focus");
    button->layout_to(foundation::NanRect::from_xywh(10.0F, 10.0F, 120.0F, 40.0F));
    tree.set_root(button);
    tree.set_focus(button.get());
    tree.draw(dev);

    // 唯一 outline 调用即焦点环：控件边界向外扩 (focus.width + 默认 gap 1)。
    const auto ring =
        foundation::NanRect::from_xywh(10.0F, 10.0F, 120.0F, 40.0F).expanded(2.0F + 1.0F);
    bool found = false;
    for (const auto& call: dev.rects) {
        if (call.outline && call.rect == ring) {
            found = true;
        }
    }
    REQUIRE(found);

    // 取消聚焦后不再绘制焦点环。
    tree.set_focus(nullptr);
    dev.rects.clear();
    tree.draw(dev);
    for (const auto& call: dev.rects) {
        REQUIRE_FALSE(call.outline);
    }
}

TEST_CASE("text field draws rounded fill and outline through BoxPainter", "[theme][painter]") {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto field = std::make_shared<widget::TextField>("value");
    tree.set_root(field);
    tree.draw(dev);

    bool fill = false;
    bool outline = false;
    for (const auto& call: dev.rects) {
        if (call.outline) {
            outline = true;
        }
        else {
            fill = true;
        }
    }
    REQUIRE(fill);
    REQUIRE(outline);
}

TEST_CASE(
    "default TextField recipe distinguishes read-only with a muted fill",
    "[theme][text-field][read-only]"
) {
    const auto system = theme::default_design_system();
    constexpr auto appearance = theme::ColorAppearance::light;
    const auto normal =
        theme::resolve_text_field(system, appearance, theme::TextFieldVisualState::normal);
    const auto read_only =
        theme::resolve_text_field(system, appearance, theme::TextFieldVisualState::read_only);

    REQUIRE(read_only.container.fill == system.light.muted);
    REQUIRE(read_only.container.fill != normal.container.fill);

    // hover / focused 不能把只读底改回可编辑外观；焦点环由 focused 规则独立开启。
    const auto hovered_read_only = theme::resolve_text_field(
        system,
        appearance,
        theme::TextFieldVisualState::read_only | theme::TextFieldVisualState::hovered
    );
    REQUIRE(hovered_read_only.container.fill == system.light.muted);
    const auto focused_read_only = theme::resolve_text_field(
        system,
        appearance,
        theme::TextFieldVisualState::read_only | theme::TextFieldVisualState::focused
    );
    REQUIRE(focused_read_only.container.fill == system.light.muted);
    REQUIRE(focused_read_only.focus.width > 0.0F);

    // invalid 的边框仍然保留（read_only 规则只覆盖填充）；disabled 仍按禁用透明衰减。
    const auto invalid_read_only = theme::resolve_text_field(
        system,
        appearance,
        theme::TextFieldVisualState::read_only | theme::TextFieldVisualState::invalid
    );
    REQUIRE(invalid_read_only.container.border == system.light.error);

    const auto disabled_read_only = theme::resolve_text_field(
        system,
        appearance,
        theme::TextFieldVisualState::read_only | theme::TextFieldVisualState::disabled
    );
    REQUIRE(disabled_read_only.focus.width == Catch::Approx(0.0F));
    REQUIRE(disabled_read_only.value.color.alpha() < normal.value.color.alpha());
}

TEST_CASE(
    "default TextField recipe gives hovered state a visible fill",
    "[theme][text-field][hover]"
) {
    const auto system = theme::default_design_system();
    constexpr auto appearance = theme::ColorAppearance::light;
    const auto normal =
        theme::resolve_text_field(system, appearance, theme::TextFieldVisualState::normal);
    const auto hovered =
        theme::resolve_text_field(system, appearance, theme::TextFieldVisualState::hovered);
    REQUIRE(hovered.container.fill != normal.container.fill);
    REQUIRE(hovered.container.border != normal.container.border);

    // 焦点优先：focused + hovered 不应保留 hover 底色与悬停边框（否则聚焦中的输入框仍是灰底暗边）。
    const auto focused =
        theme::resolve_text_field(system, appearance, theme::TextFieldVisualState::focused);
    const auto focused_hovered = theme::resolve_text_field(
        system,
        appearance,
        theme::TextFieldVisualState::focused | theme::TextFieldVisualState::hovered
    );
    REQUIRE(focused_hovered.container.fill == focused.container.fill);
    REQUIRE(focused_hovered.container.border == focused.container.border);

    // 暗色外观同样要有 hover 反馈。
    const auto dark_normal = theme::resolve_text_field(
        system,
        theme::ColorAppearance::dark,
        theme::TextFieldVisualState::normal
    );
    const auto dark_hovered = theme::resolve_text_field(
        system,
        theme::ColorAppearance::dark,
        theme::TextFieldVisualState::hovered
    );
    REQUIRE(dark_hovered.container.fill != dark_normal.container.fill);
}

TEST_CASE(
    "disabled state scales slider and checkbox colors by disabled opacity",
    "[theme][design-system]"
) {
    const auto system = theme::default_design_system();
    constexpr auto appearance = theme::ColorAppearance::light;
    const auto slider =
        theme::resolve_slider(system, appearance, theme::SliderVisualState::disabled);
    REQUIRE(slider.active_track.box.fill.alpha() == Catch::Approx(system.tokens.opacity.disabled));

    const auto checkbox = theme::resolve_checkbox(
        system,
        appearance,
        /*checked=*/true,
        theme::CheckboxVisualState::disabled
    );
    REQUIRE(checkbox.indicator.fill.alpha() == Catch::Approx(system.tokens.opacity.disabled));
}

TEST_CASE("Tailwind type scale maps every step to logical pixels", "[theme][typography]") {
    const theme::NanTypeScale defaults;
    constexpr std::array<float, theme::text_size_count> expected_px {
        12.0F,
        14.0F,
        16.0F,
        18.0F,
        20.0F,
        24.0F,
        30.0F,
        36.0F,
        48.0F,
        60.0F,
        72.0F,
        96.0F,
        128.0F,
    };
    constexpr std::array<std::string_view, theme::text_size_count> expected_names {
        "xs",
        "sm",
        "base",
        "lg",
        "xl",
        "2xl",
        "3xl",
        "4xl",
        "5xl",
        "6xl",
        "7xl",
        "8xl",
        "9xl",
    };
    constexpr std::array<float, theme::leading_count> expected_leading {
        1.0F,
        1.25F,
        1.375F,
        1.5F,
        1.625F,
        2.0F,
    };
    constexpr std::array<std::string_view, theme::leading_count> expected_leading_names {
        "none",
        "tight",
        "snug",
        "normal",
        "relaxed",
        "loose",
    };

    for (std::size_t index = 0; index < theme::text_size_count; ++index) {
        const auto step = static_cast<theme::TextSize>(index);
        REQUIRE(theme::text_size_name(step) == expected_names[index]);
        REQUIRE(theme::text_size_ratio(step) == Catch::Approx(expected_px[index] / 16.0F));
        REQUIRE(theme::text_size_px(defaults, step) == Catch::Approx(expected_px[index]));
    }
    for (std::size_t index = 0; index < theme::leading_count; ++index) {
        const auto leading = static_cast<theme::Leading>(index);
        REQUIRE(theme::leading_name(leading) == expected_leading_names[index]);
        REQUIRE(theme::leading_multiplier(leading) == Catch::Approx(expected_leading[index]));
        REQUIRE(theme::leading_factor(defaults, leading) == Catch::Approx(expected_leading[index]));
    }

    // The default design system carries the canonical scale, so theme-aware widgets can resolve
    // TextSize/Leading without a separate configuration step.
    const auto system = theme::default_design_system();
    REQUIRE(system.tokens.typography.scale.root_base == Catch::Approx(theme::canonical_root_base));
    REQUIRE(
        theme::text_size_px(system.tokens.typography.scale, theme::TextSize::xl_4)
        == Catch::Approx(36.0F)
    );
}

TEST_CASE("type scale honors theme overrides and sanitizes invalid values", "[theme][typography]") {
    theme::NanTypeScale custom;
    custom.root_base = 20.0F;
    custom.ratios[theme::text_size_index(theme::TextSize::xs)] = 0.5F;
    custom.leading[theme::leading_index(theme::Leading::normal)] = 1.6F;

    REQUIRE(theme::text_size_px(custom, theme::TextSize::xs) == Catch::Approx(10.0F));
    REQUIRE(theme::text_size_px(custom, theme::TextSize::base) == Catch::Approx(20.0F));
    REQUIRE(theme::leading_factor(custom, theme::Leading::normal) == Catch::Approx(1.6F));

    theme::NanTypeScale invalid;
    invalid.root_base = 0.0F;
    invalid.ratios[theme::text_size_index(theme::TextSize::sm)] = -1.0F;
    invalid.leading[theme::leading_index(theme::Leading::tight)] =
        std::numeric_limits<float>::quiet_NaN();

    // Invalid theme values fall back to the canonical scale instead of producing NaN geometry.
    REQUIRE(theme::text_size_px(invalid, theme::TextSize::sm) == Catch::Approx(14.0F));
    REQUIRE(theme::leading_factor(invalid, theme::Leading::tight) == Catch::Approx(1.25F));
}

TEST_CASE(
    "type scale applies user text scaling and an optional maximum size",
    "[theme][typography][scaling]"
) {
    theme::NanTypeScale scale;
    scale.text_scale = 1.25F;
    REQUIRE(theme::text_size_px(scale, theme::TextSize::base) == Catch::Approx(20.0F));
    REQUIRE(theme::text_size_px(scale, theme::TextSize::xs) == Catch::Approx(15.0F));
    REQUIRE(theme::text_size_px(scale, theme::TextSize::xl_4) == Catch::Approx(45.0F));

    // Cap applies after scaling to scale/role-derived sizes only.
    scale.max_text_px = 28.0F;
    REQUIRE(theme::text_size_px(scale, theme::TextSize::base) == Catch::Approx(20.0F));
    REQUIRE(theme::text_size_px(scale, theme::TextSize::xl_4) == Catch::Approx(28.0F));

    // Invalid factor/cap fall back to "unscaled, uncapped".
    scale.text_scale = std::numeric_limits<float>::quiet_NaN();
    scale.max_text_px = -1.0F;
    REQUIRE(theme::text_size_px(scale, theme::TextSize::base) == Catch::Approx(16.0F));
    scale.text_scale = 1.5F;
    scale.max_text_px = 0.0F;
    REQUIRE(theme::text_size_px(scale, theme::TextSize::xl_4) == Catch::Approx(54.0F));
}

TEST_CASE("typography roles map to semantic type metrics", "[theme][typography]") {
    constexpr std::array<std::string_view, theme::typography_role_count> expected_names {
        "display",
        "heading",
        "title",
        "subtitle",
        "body",
        "label",
        "caption",
    };
    constexpr std::array<theme::TextSize, theme::typography_role_count> expected_size {
        theme::TextSize::xl_4,
        theme::TextSize::xl_2,
        theme::TextSize::xl,
        theme::TextSize::lg,
        theme::TextSize::base,
        theme::TextSize::sm,
        theme::TextSize::xs,
    };
    constexpr std::array<theme::Leading, theme::typography_role_count> expected_leading {
        theme::Leading::tight,
        theme::Leading::snug,
        theme::Leading::snug,
        theme::Leading::normal,
        theme::Leading::normal,
        theme::Leading::tight,
        theme::Leading::snug,
    };
    constexpr std::array<int, theme::typography_role_count> expected_weight {
        600,
        600,
        600,
        500,
        400,
        500,
        400,
    };

    for (std::size_t index = 0; index < theme::typography_role_count; ++index) {
        const auto role = static_cast<theme::TypographyRole>(index);
        const auto style = theme::typography_role_style(role);
        REQUIRE(theme::typography_role_name(role) == expected_names[index]);
        REQUIRE(style.size == expected_size[index]);
        REQUIRE(style.leading == expected_leading[index]);
        REQUIRE(style.font_weight == expected_weight[index]);
        REQUIRE(style.slant == theme::FontSlant::normal);
    }

    // Role metrics resolve through the active scale: default root base 16.
    const theme::NanTypeScale scale;
    const auto display = theme::typography_role_style(theme::TypographyRole::display);
    REQUIRE(theme::text_size_px(scale, display.size) == Catch::Approx(36.0F));
    REQUIRE(theme::leading_factor(scale, display.leading) == Catch::Approx(1.25F));
    const auto body = theme::typography_role_style(theme::TypographyRole::body);
    REQUIRE(theme::text_size_px(scale, body.size) == Catch::Approx(16.0F));
    REQUIRE(theme::leading_factor(scale, body.leading) == Catch::Approx(1.5F));
}

TEST_CASE("typography roles are theme-overridable through the type scale", "[theme][typography]") {
    theme::NanTypeScale scale;
    const auto heading = theme::typography_role_index(theme::TypographyRole::heading);
    scale.roles[heading] = theme::TypographyRoleStyle {
        .size = theme::TextSize::xl_5,
        .leading = theme::Leading::loose,
        .font_weight = 700,
    };

    const auto style = theme::typography_role_style(scale, theme::TypographyRole::heading);
    REQUIRE(style.size == theme::TextSize::xl_5);
    REQUIRE(style.leading == theme::Leading::loose);
    REQUIRE(style.font_weight == 700);
    REQUIRE(theme::text_size_px(scale, style.size) == Catch::Approx(48.0F));
    REQUIRE(theme::leading_factor(scale, style.leading) == Catch::Approx(2.0F));

    // The canonical table stays untouched, and out-of-range role ordinals fall back to body.
    REQUIRE(
        theme::typography_role_style(theme::TypographyRole::heading).size == theme::TextSize::xl_2
    );
    const auto invalid = static_cast<theme::TypographyRole>(99);
    REQUIRE(theme::typography_role_name(invalid) == "body");
    REQUIRE(theme::typography_role_style(invalid).size == theme::TextSize::base);
    REQUIRE(theme::typography_role_style(scale, invalid).size == theme::TextSize::base);
}

TEST_CASE("TypeStyle role supplies leading weight and slant", "[theme][typography][role-metrics]") {
    auto system = theme::default_design_system();
    auto type = system.components.button.base.label;
    // The resolver behaviour is tested in isolation here; the default recipes intentionally
    // carry semantic roles (covered by "default component recipes carry semantic role metrics").
    type.role.reset();
    REQUIRE_FALSE(type.role.has_value());

    const auto plain = theme::resolve(system, theme::ColorAppearance::light, type);
    REQUIRE(plain.line_height == Catch::Approx(0.0F));
    REQUIRE(plain.font_weight == 400);
    REQUIRE(plain.font_slant == theme::FontSlant::normal);

    type.role = theme::TypographyRole::label;
    const auto styled = theme::resolve(system, theme::ColorAppearance::light, type);
    REQUIRE(styled.font_size == Catch::Approx(14.0F)); // explicit TypeStyle font_size wins
    REQUIRE(styled.line_height == Catch::Approx(1.25F));
    REQUIRE(styled.font_weight == 500);
    REQUIRE(styled.font_slant == theme::FontSlant::normal);

    // The role's leading/weight/slant resolve through the theme-overridable role table.
    const auto label = theme::typography_role_index(theme::TypographyRole::label);
    system.tokens.typography.scale.roles[label] = theme::TypographyRoleStyle {
        .size = theme::TextSize::xl,
        .leading = theme::Leading::loose,
        .font_weight = 700,
        .slant = theme::FontSlant::italic,
    };
    const auto overridden = theme::resolve(system, theme::ColorAppearance::light, type);
    REQUIRE(overridden.line_height == Catch::Approx(2.0F));
    REQUIRE(overridden.font_weight == 700);
    REQUIRE(overridden.font_slant == theme::FontSlant::italic);
    // The recipe's role-size scalar token follows the role table; an explicit px/token override
    // would remain independent, but the default recipe intentionally uses the role token.
    REQUIRE(overridden.font_size == Catch::Approx(20.0F));
}

TEST_CASE(
    "default component recipes carry semantic role metrics",
    "[theme][typography][recipe][role-metrics]"
) {
    const auto system = theme::default_design_system();
    const auto appearance = theme::ColorAppearance::light;

    const auto& button_label = system.components.button.base.label;
    REQUIRE(button_label.role == theme::TypographyRole::label);
    const auto resolved_button = theme::resolve(system, appearance, button_label);
    REQUIRE(resolved_button.font_size == Catch::Approx(14.0F));
    REQUIRE(resolved_button.line_height == Catch::Approx(1.25F));
    REQUIRE(resolved_button.font_weight == 500);

    REQUIRE(system.components.text_field.base.value.role == theme::TypographyRole::label);
    REQUIRE(system.components.text_field.base.placeholder.role == theme::TypographyRole::label);
    REQUIRE(system.components.text_area.base.value.role == theme::TypographyRole::body);
    REQUIRE(system.components.alert.base.title.role == theme::TypographyRole::subtitle);
    REQUIRE(system.components.alert.base.description.role == theme::TypographyRole::label);
    REQUIRE(system.components.empty_state.base.title.role == theme::TypographyRole::subtitle);
    REQUIRE(system.components.empty_state.base.description.role == theme::TypographyRole::label);
    REQUIRE(system.components.dialog.base.title.role == theme::TypographyRole::subtitle);
    REQUIRE(system.components.dialog.base.description.role == theme::TypographyRole::label);
    REQUIRE(system.components.dropdown_menu.base.item_label.role == theme::TypographyRole::label);
    REQUIRE(system.components.command_palette.base.query.role == theme::TypographyRole::body);
    REQUIRE(system.components.breadcrumb.base.link.role == theme::TypographyRole::label);
    REQUIRE(system.components.pagination.base.label.role == theme::TypographyRole::label);
    REQUIRE(system.components.tabs.base.label.role == theme::TypographyRole::label);
    REQUIRE(system.components.tooltip.base.label.role == theme::TypographyRole::label);
    REQUIRE(system.components.select.base.value.role == theme::TypographyRole::label);
    REQUIRE(system.components.combobox.base.value.role == theme::TypographyRole::label);
    REQUIRE(system.components.chip.base.label.role == theme::TypographyRole::label);
    REQUIRE(system.components.badge.base.label.role == theme::TypographyRole::label);
    REQUIRE(system.components.avatar.base.label.role == theme::TypographyRole::label);
    REQUIRE(system.components.switch_component.base.label.role == theme::TypographyRole::label);
    REQUIRE(system.components.checkbox.base.label.role == theme::TypographyRole::label);
    REQUIRE(system.components.radio_button.base.label.role == theme::TypographyRole::label);
    REQUIRE(system.components.toggle.base.label.role == theme::TypographyRole::label);

    // Overriding the role table changes both size and metrics for the default recipes: the
    // recipes consume the semantic role instead of hard-coded metric values.
    auto tuned = system;
    tuned.tokens.typography.scale
        .roles[theme::typography_role_index(theme::TypographyRole::label)] =
        theme::TypographyRoleStyle {
            .size = theme::TextSize::xl,
            .leading = theme::Leading::loose,
            .font_weight = 700,
            .slant = theme::FontSlant::italic,
    };
    const auto tuned_button = theme::resolve(tuned, appearance, tuned.components.button.base.label);
    REQUIRE(tuned_button.font_size == Catch::Approx(20.0F));
    REQUIRE(tuned_button.line_height == Catch::Approx(2.0F));
    REQUIRE(tuned_button.font_weight == 700);
    REQUIRE(tuned_button.font_slant == theme::FontSlant::italic);
}

TEST_CASE(
    "design_system_shared_from_theme reuses immutable snapshots for identical themes",
    "[theme][design-system][cache]"
) {
    const auto base_theme = theme::default_theme();
    const auto first = theme::design_system_shared_from_theme(base_theme);
    const auto second = theme::design_system_shared_from_theme(base_theme);
    REQUIRE(first != nullptr);
    CHECK(first.get() == second.get());

    auto custom_theme = base_theme;
    custom_theme.tokens.radius.md = 14.0F;
    const auto custom_first = theme::design_system_shared_from_theme(custom_theme);
    const auto custom_second = theme::design_system_shared_from_theme(custom_theme);
    REQUIRE(custom_first != nullptr);
    CHECK(custom_first.get() == custom_second.get());
    CHECK(custom_first.get() != first.get());
    CHECK(custom_first->tokens.radius.md == Catch::Approx(14.0F));
    CHECK(first->tokens.radius.md == Catch::Approx(base_theme.tokens.radius.md));
}

TEST_CASE(
    "design_system_shared_from_theme keys on theme value and matches design_system_from_theme",
    "[theme][design-system][cache]"
) {
    const auto base = theme::default_theme();
    const auto first = theme::design_system_shared_from_theme(base);
    REQUIRE(first != nullptr);

    // 值相等但地址不同的主题必须命中同一快照：缓存键是主题值，不是对象地址。
    auto equal_copy = base;
    CHECK(theme::design_system_shared_from_theme(equal_copy).get() == first.get());

    // 只有 palette 不同的主题必须区分：键不能漏掉调色板维度。
    auto palette_theme = base;
    palette_theme.palette.primary = foundation::NanColor::from_hex(0x123456);
    const auto palette_snapshot = theme::design_system_shared_from_theme(palette_theme);
    REQUIRE(palette_snapshot != nullptr);
    CHECK(palette_snapshot.get() != first.get());
    CHECK(palette_snapshot->light.primary == palette_theme.palette.primary);
    CHECK(palette_snapshot->dark.primary == palette_theme.palette.primary);

    // 与 design_system_from_theme() 值等价（头文件契约“等价”）。
    const auto expected = theme::design_system_from_theme(base);
    CHECK(first->tokens == expected.tokens);
    CHECK(first->light == expected.light);
    CHECK(first->dark == expected.dark);

    // 含 NaN 的非法主题不写入缓存：连续查询不得挤掉有效快照（否则缓存退化为每次重建）。
    auto unique_theme = base;
    unique_theme.tokens.motion.short_duration = 0.0111F;
    const auto unique_snapshot = theme::design_system_shared_from_theme(unique_theme);
    REQUIRE(unique_snapshot != nullptr);

    auto nan_theme = base;
    nan_theme.tokens.spacing.md = std::numeric_limits<float>::quiet_NaN();
    for (int attempt = 0; attempt < 12; ++attempt) {
        CHECK(theme::design_system_shared_from_theme(nan_theme) != nullptr);
    }
    CHECK(theme::design_system_shared_from_theme(unique_theme).get() == unique_snapshot.get());
}

TEST_CASE(
    "default_design_system returns independent copies of its static baseline",
    "[theme][design-system][cache]"
) {
    auto first = theme::default_design_system();
    const auto radius = first.tokens.radius.md;
    const auto background = first.light.background;
    first.tokens.radius.md = radius + 7.0F;
    first.light.background = foundation::NanColor::from_hex(0x000000, 0.0F);

    const auto second = theme::default_design_system();
    CHECK(second.tokens.radius.md == Catch::Approx(radius));
    CHECK(second.light.background == background);
}

TEST_CASE(
    "motion-only updates notify motion consumers and presentation revision without re-resolving widget styles",
    "[theme][motion][narrow-broadcast]"
) {
    struct ThemeChangeCounterNode final: scene::NanControl {
        int theme_changes = 0;
        int motion_changes = 0;
        motion::AnimatedProperty<float> animated {0.0F};

        void on_theme_changed(const theme::ThemeManager&) override {
            ++theme_changes;
        }
        void on_theme_motion_changed(const theme::ThemeManager&) override {
            ++motion_changes;
        }
    };

    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager manager;
    auto& presentation = scope.own<theme::ThemePresentation>(manager, graph);

    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);

    auto root = std::make_shared<widget::Column>();
    auto label = widget::Label::create(graph, "Static Typography");
    auto button = std::make_shared<widget::Button>("Ripple Action");
    auto field = std::make_shared<widget::TextField>("Input");
    auto counter = std::make_shared<ThemeChangeCounterNode>();
    counter->animated.set_behavior(motion::Behavior<float>(1.0F, motion::Easing::linear));
    root->add_child(label);
    root->add_child(button);
    root->add_child(field);
    root->add_child(counter);
    tree.set_root(root);

    (void)tree.layout_root(foundation::NanSize(400.0F, 300.0F));
    REQUIRE_FALSE(label->layout_dirty());
    REQUIRE_FALSE(button->layout_dirty());
    REQUIRE_FALSE(field->layout_dirty());
    REQUIRE(counter->theme_changes == 1);

    // Start an in-flight animation track and an active button ripple.
    tree.animation_host().set_target(*counter, counter->animated, 24.0F, scene::DirtyFlags::paint);
    tree.advance_animations(0.25F);
    REQUIRE(tree.animation_host().active_count() == 1);
    REQUIRE(counter->animated.value() == Catch::Approx(6.0F));

    const auto button_center = foundation::NanPoint(
        button->position().get_x() + 12.0F,
        button->position().get_y() + 12.0F
    );
    tree.dispatch_mouse_move(scene::MouseMoveEvent {button_center, foundation::NanPoint::zero()});
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            button_center
        }
    );
    REQUIRE(button->ripple_active());
    (void)tree.layout_root(foundation::NanSize(400.0F, 300.0F));
    REQUIRE_FALSE(label->layout_dirty());
    REQUIRE_FALSE(button->layout_dirty());
    REQUIRE_FALSE(field->layout_dirty());

    const auto revision_before = presentation.revision();
    manager.set_motion_preference(theme::MotionPreference::reduced);

    // Presentation revision advances, active tracks finish immediately, and Button clears ripple,
    // while unrelated widgets never run on_theme_changed() or dirty layout!
    CHECK(presentation.revision() == revision_before + 1);
    CHECK(tree.animation_host().active_count() == 0);
    CHECK(counter->animated.value() == Catch::Approx(24.0F));
    CHECK_FALSE(button->ripple_active());
    CHECK(counter->theme_changes == 1);
    CHECK(counter->motion_changes == 1);
    CHECK_FALSE(label->layout_dirty());
    CHECK_FALSE(button->layout_dirty());
    CHECK_FALSE(field->layout_dirty());

    // Re-enabling full motion also avoids widget style re-resolution while re-arming Button ripple.
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            button_center
        }
    );
    (void)tree.layout_root(foundation::NanSize(400.0F, 300.0F));
    manager.set_motion_preference(theme::MotionPreference::full);
    CHECK(presentation.revision() == revision_before + 2);
    CHECK(counter->theme_changes == 1);
    CHECK(counter->motion_changes == 2);
    CHECK_FALSE(label->layout_dirty());
    CHECK_FALSE(button->layout_dirty());
    CHECK_FALSE(field->layout_dirty());

    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            button_center
        }
    );
    CHECK(button->ripple_active());

    // Actual visual appearance change still runs on_theme_changed() across the widget tree.
    manager.set_preference(theme::ThemePreference::dark);
    CHECK(counter->theme_changes == 2);
}

TEST_CASE(
    "combined visual and motion invalidation dispatches both scene channels once",
    "[theme][motion][narrow-broadcast]"
) {
    struct ThemeChangeCounterNode final: scene::NanControl {
        int theme_changes = 0;
        int motion_changes = 0;
        motion::AnimatedProperty<float> animated {0.0F};

        void on_theme_changed(const theme::ThemeManager&) override {
            ++theme_changes;
        }
        void on_theme_motion_changed(const theme::ThemeManager&) override {
            ++motion_changes;
        }
    };

    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager manager;
    auto& presentation = scope.own<theme::ThemePresentation>(manager, graph);

    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);
    auto root = std::make_shared<widget::Column>();
    auto counter = std::make_shared<ThemeChangeCounterNode>();
    counter->animated.set_behavior(motion::Behavior<float>(1.0F, motion::Easing::linear));
    root->add_child(counter);
    tree.set_root(root);

    REQUIRE(counter->theme_changes == 1);
    REQUIRE(counter->motion_changes == 0);
    tree.animation_host().set_target(*counter, counter->animated, 12.0F, scene::DirtyFlags::paint);
    REQUIRE(tree.animation_host().active_count() == 1);

    const auto revision_before = presentation.revision();
    manager.set_system_preferences(
        theme::SystemPreferences {
            .appearance = theme::ColorAppearance::dark,
            .reduced_motion = true,
        }
    );

    CHECK(presentation.revision() == revision_before + 1);
    CHECK(counter->theme_changes == 2);
    CHECK(counter->motion_changes == 1);
    CHECK(tree.animation_host().active_count() == 0);
    CHECK(counter->animated.value() == Catch::Approx(12.0F));
}

TEST_CASE(
    "attaching an already reduced-motion manager completes in-flight animation tracks",
    "[theme][motion][narrow-broadcast]"
) {
    struct ThemeChangeCounterNode final: scene::NanControl {
        int theme_changes = 0;
        motion::AnimatedProperty<float> animated {0.0F};

        void on_theme_changed(const theme::ThemeManager&) override {
            ++theme_changes;
        }
    };

    scene::NanSceneTree tree;
    auto root = std::make_shared<widget::Column>();
    auto counter = std::make_shared<ThemeChangeCounterNode>();
    counter->animated.set_behavior(motion::Behavior<float>(1.0F, motion::Easing::linear));
    root->add_child(counter);
    tree.set_root(root);

    // Without a manager the host is not reduced, so the track keeps advancing.
    tree.animation_host().set_target(*counter, counter->animated, 18.0F, scene::DirtyFlags::paint);
    REQUIRE(tree.animation_host().active_count() == 1);
    tree.advance_animations(0.25F);
    REQUIRE(counter->animated.value() == Catch::Approx(4.5F));

    // Attaching a manager that already reduces motion must finish and drop in-flight tracks
    // immediately instead of waiting for the next advance() to notice the policy.
    theme::ThemeManager manager;
    manager.set_motion_preference(theme::MotionPreference::reduced);
    tree.set_theme_manager(manager);

    CHECK(tree.animation_host().active_count() == 0);
    CHECK(counter->animated.value() == Catch::Approx(18.0F));
    CHECK(counter->theme_changes == 1);
}

TEST_CASE(
    "identity-only scheme switch notifies invalidated observers without re-resolving scene widgets",
    "[theme][motion][narrow-broadcast]"
) {
    struct InvalidationRecorder final: theme::ThemeObserver {
        int invalidations = 0;
        int legacy_revisions = 0;
        theme::ThemeInvalidation last {};

        void on_theme_revision_changed(const theme::ThemeManager&) override {
            ++legacy_revisions;
        }
        void on_theme_invalidated(
            const theme::ThemeManager& manager,
            const theme::ThemeInvalidation invalidation
        ) override {
            ++invalidations;
            last = invalidation;
            ThemeObserver::on_theme_invalidated(manager, invalidation);
        }
        void on_theme_manager_destroyed(const theme::ThemeManager&) noexcept override {}
    };

    struct ThemeChangeCounterNode final: scene::NanControl {
        int theme_changes = 0;
        int motion_changes = 0;

        void on_theme_changed(const theme::ThemeManager&) override {
            ++theme_changes;
        }
        void on_theme_motion_changed(const theme::ThemeManager&) override {
            ++motion_changes;
        }
    };

    const auto shared_content =
        std::make_shared<const theme::ThemeSchemeContent>(theme::ThemeSchemeContent::from(
            theme::default_design_system(),
            theme::ColorAppearance::dark
        ));
    const auto first_id = theme::ThemeSchemeId::parse("org.test:shared-a").value();
    const auto second_id = theme::ThemeSchemeId::parse("org.test:shared-b").value();

    theme::ThemeManager manager;
    REQUIRE(manager.register_scheme({
        .id = first_id,
        .display_name = "Shared A",
        .appearance = theme::ColorAppearance::dark,
        .content = shared_content,
    }));
    REQUIRE(manager.register_scheme({
        .id = second_id,
        .display_name = "Shared B",
        .appearance = theme::ColorAppearance::dark,
        .content = shared_content,
    }));
    REQUIRE(manager.select(theme::FixedThemeSelection {first_id}));

    InvalidationRecorder recorder;
    manager.add_observer(recorder);

    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);
    auto counter = std::make_shared<ThemeChangeCounterNode>();
    tree.set_root(counter);
    REQUIRE(counter->theme_changes == 1);
    REQUIRE(counter->motion_changes == 0);

    const auto revision_before = manager.revision();
    REQUIRE(manager.select(theme::FixedThemeSelection {second_id}));

    CHECK(manager.revision() == revision_before + 1);
    CHECK(recorder.invalidations == 1);
    CHECK(recorder.legacy_revisions == 0);
    CHECK(recorder.last == theme::ThemeInvalidation {});
    CHECK(counter->theme_changes == 1);
    CHECK(counter->motion_changes == 0);

    manager.remove_observer(recorder);
}
