/// showcase/pages/v2/theme_motion_page.cpp — Stage 2 主题与动效系统实验室。
///
/// 设计契约（零 1.0 API 变更）：
///   - 首屏展示 4 个内置主题族（Default / Butter / Fluent / Material）的 Token & Palette 实例预览卡
///     （通过既有 set_theme(NanTheme) 呈现色板与圆角令牌，并明确标注完整主题族配方请点击“应用到全局”）；
///   - 提供全局 ThemeManager 亮/暗外观切换与主题族应用入口；
///   - 提供 Reduced Motion 减弱动效边界实验（进入子视图后可实时开关并观察 Spinner 冻结）。
/// 切换方式：左侧纵向分类导览栏 + 右侧工作区。

#include "lab_pages.hpp"

#include "../../components/lab_chrome.hpp"

#include <nandina/theme/appearance.hpp>
#include <nandina/theme/builtin_themes.hpp>
#include <nandina/theme/design_system.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/progress_bar.hpp>
#include <nandina/widget/spinner.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/switch.hpp>
#include <nandina/widget/toggle.hpp>
#include <nandina/widget/toggle_group.hpp>

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nandina::showcase
{
    namespace
    {
        inline constexpr float kRailWidth = 180.0F;

        struct FamilyPreviewSpec {
            std::string_view id_key;
            std::string_view title;
            std::string_view subtitle;
            std::string_view light_scheme;
            std::string_view dark_scheme;
            theme::NanTheme preview_theme;
        };

        [[nodiscard]] auto build_family_specs(const theme::ColorAppearance appearance)
            -> std::vector<FamilyPreviewSpec> {
            std::vector<FamilyPreviewSpec> result;

            const auto& default_ds = theme::default_design_system();
            result.push_back(
                FamilyPreviewSpec {
                    .id_key = "default",
                    .title = "Default · 默认",
                    .subtitle = "高对比中性基线与清晰语义层次",
                    .light_scheme = "nandina:default/light",
                    .dark_scheme = "nandina:default/dark",
                    .preview_theme =
                        theme::NanTheme {default_ds.tokens, default_ds.palette(appearance)},
                }
            );

            for (const auto& def: theme::default_theme_families()) {
                const auto ds = theme::build_family_design_system(def);
                std::string_view title = def.name;
                std::string_view subtitle = "内置主题族";
                std::string_view light_id = "nandina:default/light";
                std::string_view dark_id = "nandina:default/dark";
                if (def.name == "butter") {
                    title = "Butter · 暖色纸卡";
                    subtitle = "2D 扁平暖纸画布与暗色暖炭金配色";
                    light_id = "nandina:butter/light";
                    dark_id = "nandina:butter/dark";
                }
                else if (def.name == "fluent") {
                    title = "Fluent · 现代桌面";
                    subtitle = "紧凑圆角与清晰桌面控件层次";
                    light_id = "nandina:fluent/light";
                    dark_id = "nandina:fluent/dark";
                }
                else if (def.name == "material") {
                    title = "Material · 材质系统";
                    subtitle = "鲜明色彩角色与胶囊轮廓比例";
                    light_id = "nandina:material/light";
                    dark_id = "nandina:material/dark";
                }
                result.push_back(
                    FamilyPreviewSpec {
                        .id_key = def.name == "butter"
                            ? "butter"
                            : (def.name == "fluent" ? "fluent" : "material"),
                        .title = title,
                        .subtitle = subtitle,
                        .light_scheme = light_id,
                        .dark_scheme = dark_id,
                        .preview_theme = theme::NanTheme {ds.tokens, ds.palette(appearance)},
                    }
                );
            }
            return result;
        }

        void apply_global_family(
            theme::ThemeManager& manager,
            const std::string_view light_id_str,
            const std::string_view dark_id_str
        ) {
            const auto light_id = theme::ThemeSchemeId::parse(light_id_str);
            const auto dark_id = theme::ThemeSchemeId::parse(dark_id_str);
            if (!light_id || !dark_id) {
                return;
            }
            auto pref = theme::ThemePreference::system;
            if (const auto* pair =
                    std::get_if<theme::AppearanceThemeSelection>(&manager.selection());
                pair != nullptr)
            {
                pref = pair->preference;
            }
            (void)manager.select(theme::AppearanceThemeSelection {*light_id, *dark_id, pref});
        }

        auto make_preview_swatch(
            const widget::BuildContext& ui,
            const theme::NanTheme& preview_theme,
            const foundation::NanColor fill_color
        ) -> std::shared_ptr<widget::Surface> {
            return ui.surface()
                .width(24.0F)
                .height(24.0F)
                .configure([preview_theme, fill_color](widget::Surface& box) {
                    box.set_box_style(
                        theme::BoxStyle {
                            .fill = theme::ThemeColor::literal(fill_color),
                            .border = theme::ThemeColor::literal(preview_theme.palette.border),
                            .border_width =
                                theme::ThemeScalar::literal(preview_theme.tokens.border.thin),
                            .radius = theme::ThemeScalar::literal(preview_theme.tokens.radius.sm),
                        }
                    );
                })
                .build();
        }

        auto make_family_preview_card(
            const widget::BuildContext& ui,
            const LabChrome& chrome,
            theme::ThemeManager* manager,
            const FamilyPreviewSpec& spec,
            const std::weak_ptr<widget::Label>& weak_status
        ) -> std::shared_ptr<widget::Surface> {
            const auto& t = spec.preview_theme;

            auto primary_btn = ui.make<widget::Button>("主操作")
                                   .tone(theme::ButtonTone::primary)
                                   .treatment(theme::ButtonTreatment::filled)
                                   .configure([t](widget::Button& b) {
                                       b.set_theme(t);
                                       b.set_button_size(theme::ButtonSize::small);
                                   })
                                   .build();
            auto outlined_btn = ui.make<widget::Button>("次级")
                                    .tone(theme::ButtonTone::neutral)
                                    .treatment(theme::ButtonTreatment::outlined)
                                    .configure([t](widget::Button& b) {
                                        b.set_theme(t);
                                        b.set_button_size(theme::ButtonSize::small);
                                    })
                                    .build();
            auto sample_badge = ui.make<widget::Badge>("Token Preview")
                                    .configure([t](widget::Badge& b) { b.set_theme(t); })
                                    .build();

            auto swatches = ui.row()
                                .gap(chrome.xs)
                                .cross_alignment(widget::LayoutAlignment::center)
                                .children(
                                    make_preview_swatch(ui, t, t.palette.background),
                                    make_preview_swatch(ui, t, t.palette.surface),
                                    make_preview_swatch(ui, t, t.palette.card),
                                    make_preview_swatch(ui, t, t.palette.primary),
                                    make_preview_swatch(ui, t, t.palette.accent),
                                    make_preview_swatch(ui, t, t.palette.destructive)
                                );

            auto sample_well =
                ui.surface()
                    .width(widget::authoring::fill)
                    .configure([chrome, t](widget::Surface& box) {
                        box.set_padding(foundation::NanInsets::all(chrome.md));
                        box.set_box_style(
                            theme::BoxStyle {
                                .fill = theme::ThemeColor::literal(t.palette.background),
                                .border = theme::ThemeColor::literal(t.palette.border),
                                .border_width = theme::ThemeScalar::literal(t.tokens.border.thin),
                                .radius = theme::ThemeScalar::literal(t.tokens.radius.md),
                            }
                        );
                    })
                    .child(ui.column()
                               .gap(chrome.sm)
                               .width(widget::authoring::fill)
                               .children(
                                   std::move(swatches),
                                   ui.wrap()
                                       .gap(chrome.xs)
                                       .cross_alignment(widget::LayoutAlignment::center)
                                       .configure([gap = chrome.xs](widget::Wrap& w) {
                                           w.set_run_gap(gap);
                                       })
                                       .children(
                                           std::move(primary_btn),
                                           std::move(outlined_btn),
                                           std::move(sample_badge)
                                       )
                               )
                               .build());

            auto apply_btn = ui.make<widget::Button>("应用到全局")
                                 .tone(theme::ButtonTone::neutral)
                                 .treatment(theme::ButtonTreatment::outlined)
                                 .configure([key = std::string(spec.id_key)](widget::Button& b) {
                                     b.set_name("theme-apply-" + key);
                                     b.set_button_size(theme::ButtonSize::small);
                                 })
                                 .on_click([manager,
                                            light_id = std::string(spec.light_scheme),
                                            dark_id = std::string(spec.dark_scheme),
                                            title = std::string(spec.title),
                                            weak_status]() {
                                     if (manager != nullptr) {
                                         apply_global_family(*manager, light_id, dark_id);
                                         if (auto lbl = weak_status.lock()) {
                                             lbl->set_text("已切换全局主题族至：" + title);
                                         }
                                     }
                                 });

            return ui.surface()
                .width(widget::authoring::fill)
                .configure([chrome](widget::Surface& box) {
                    box.set_padding(foundation::NanInsets::all(chrome.lg));
                    box.set_box_style(
                        theme::BoxStyle {
                            .fill = theme::ThemeColor::token(theme::ColorToken::card),
                            .border = theme::ThemeColor::token(theme::ColorToken::border),
                            .border_width =
                                theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                            .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_md),
                        }
                    );
                })
                .child(ui.column()
                           .gap(chrome.sm)
                           .width(widget::authoring::fill)
                           .children(
                               ui.row()
                                   .gap(chrome.sm)
                                   .cross_alignment(widget::LayoutAlignment::center)
                                   .width(widget::authoring::fill)
                                   .children(
                                       ui.expanded(ui.column().gap(2.0F).children(
                                           ui.make<widget::Label>(std::string(spec.title))
                                               .typography_role(theme::TypographyRole::subtitle)
                                               .color_token(theme::ColorToken::foreground),
                                           ui.make<widget::Label>(std::string(spec.subtitle))
                                               .typography_role(theme::TypographyRole::caption)
                                               .color_token(theme::ColorToken::muted_foreground)
                                               .text_wrap(theme::TextWrap::no_wrap)
                                               .text_overflow(theme::TextOverflow::ellipsis)
                                               .width(widget::authoring::fill)
                                       )),
                                       std::move(apply_btn)
                                   ),
                               std::move(sample_well)
                           )
                           .build())
                .build();
        }

        /// 视图 0：4 套内置主题族 Token/Palette 实例预览卡（确定性首屏，零 API 变更）。
        auto build_families_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto* manager = &ui.theme_manager();
            auto status = lab_status_strip(
                ui,
                chrome,
                "卡片内通过 set_theme(NanTheme) 展示色板/圆角令牌预览；点击“应用到全局”查看完整主题族配方规则。",
                "theme-families-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            const auto specs = build_family_specs(theme::ColorAppearance::light);
            auto grid = ui.column().gap(chrome.md).width(widget::authoring::fill);
            for (std::size_t i = 0; i < specs.size(); i += 2) {
                if (i + 1 < specs.size()) {
                    grid.children(lab_grid_row(
                        ui,
                        chrome,
                        make_family_preview_card(ui, chrome, manager, specs[i], weak_status),
                        make_family_preview_card(ui, chrome, manager, specs[i + 1], weak_status)
                    ));
                }
                else {
                    grid.children(lab_grid_row(
                        ui,
                        chrome,
                        make_family_preview_card(ui, chrome, manager, specs[i], weak_status),
                        ui.column().width(widget::authoring::fill).build()
                    ));
                }
            }

            return ui.column()
                .gap(chrome.lg)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "内置主题族 Token & Palette 预览（4 Families）",
                        "同屏并排对照四套主题族的亮色语义色板与基础圆角；不改动任何 1.0 公开 API。",
                        std::move(grid)
                    ),
                    std::move(status.surface)
                )
                .build();
        }

        /// 视图 1：全局亮暗外观与对比度门禁说明。
        auto build_appearance_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto* manager = &ui.theme_manager();
            auto& theme_state = ui.theme_state();
            auto status = lab_status_strip(
                ui,
                chrome,
                "切换亮色 / 暗色外观即时通过 ThemeInvalidation{appearance} 重绘整棵场景树。",
                "theme-appearance-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto active_readout = ui.make<widget::Label>("当前外观：Light")
                                      .typography_role(theme::TypographyRole::subtitle)
                                      .color_token(theme::ColorToken::foreground)
                                      .build();
            auto& appearance_text = ui.computed([&theme_state]() -> std::string {
                return theme_state.get().appearance == theme::ColorAppearance::dark
                    ? "当前全局外观：Dark（暗色）"
                    : "当前全局外观：Light（亮色）";
            });
            ui.bind(active_readout, &widget::Label::set_text, appearance_text);

            auto set_pref =
                [manager,
                 weak_status](const theme::ThemePreference pref, const std::string_view label) {
                    if (manager == nullptr) {
                        return;
                    }
                    if (const auto* pair =
                            std::get_if<theme::AppearanceThemeSelection>(&manager->selection());
                        pair != nullptr)
                    {
                        auto next = *pair;
                        next.preference = pref;
                        (void)manager->select(std::move(next));
                        if (auto lbl = weak_status.lock()) {
                            lbl->set_text("已切换全局外观偏好为：" + std::string(label));
                        }
                    }
                };

            auto btn_row =
                ui.wrap()
                    .gap(chrome.sm)
                    .configure([gap = chrome.sm](widget::Wrap& w) { w.set_run_gap(gap); })
                    .children(
                        ui.make<widget::Button>("亮色 Light")
                            .tone(theme::ButtonTone::neutral)
                            .treatment(theme::ButtonTreatment::outlined)
                            .configure([](widget::Button& b) { b.set_name("theme-pref-light"); })
                            .on_click([set_pref]() {
                                set_pref(theme::ThemePreference::light, "Light");
                            }),
                        ui.make<widget::Button>("暗色 Dark")
                            .tone(theme::ButtonTone::primary)
                            .treatment(theme::ButtonTreatment::filled)
                            .configure([](widget::Button& b) { b.set_name("theme-pref-dark"); })
                            .on_click([set_pref]() {
                                set_pref(theme::ThemePreference::dark, "Dark");
                            }),
                        ui.make<widget::Button>("跟随系统 System")
                            .tone(theme::ButtonTone::neutral)
                            .treatment(theme::ButtonTreatment::ghost)
                            .configure([](widget::Button& b) { b.set_name("theme-pref-system"); })
                            .on_click([set_pref]() {
                                set_pref(theme::ThemePreference::system, "System");
                            })
                    );

            auto stage = lab_stage(
                ui,
                chrome,
                ui.column()
                    .gap(chrome.md)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .children(std::move(active_readout), std::move(btn_row))
                    .build(),
                156.0F
            );

            return ui.column()
                .gap(chrome.lg)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "亮暗外观与系统偏好桥接（Light / Dark / System）",
                        "Linux 经 XDG Desktop Portal / SDL3 实时同步系统暗色与减弱动效设置。",
                        std::move(stage)
                    ),
                    std::move(status.surface)
                )
                .build();
        }

        /// 视图 2：Reduced Motion 减弱动效边界（冻结 Spinner / 取消水波纹 / 零每帧唤醒）。
        auto build_motion_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto* manager = &ui.theme_manager();
            const bool initial_reduced = manager->system_preferences().reduced_motion;

            auto status = lab_status_strip(
                ui,
                chrome,
                initial_reduced
                    ? "当前已开启减弱动效：Spinner 冻结、Button 水波纹取消、动效轨道立即收敛。"
                    : "当前正常动效：点击下方开关开启 Reduced Motion 观察 Spinner 立即冻结。",
                "theme-motion-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto& theme_state = ui.theme_state();
            auto& reduced_now = ui.computed([&theme_state, manager]() {
                (void)theme_state.get().revision;
                return theme_state.valid() && manager->system_preferences().reduced_motion;
            });
            auto motion_switch =
                ui.make<widget::Switch>("启用减弱动效（Reduced Motion）", reduced_now.get())
                    .configure([](widget::Switch& s) { s.set_name("theme-reduced-motion-switch"); })
                    .on_change([manager, weak_status](const bool reduced) {
                        auto prefs = manager->system_preferences();
                        prefs.reduced_motion = reduced;
                        manager->set_system_preferences(prefs);
                        if (auto lbl = weak_status.lock()) {
                            lbl->set_text(
                                reduced
                                    ? "Reduced Motion = true：Spinner 立即停止逐帧重绘，过渡动效直接终态收敛。"
                                    : "Reduced Motion = false：恢复正常旋转与微动效。"
                            );
                        }
                    })
                    .build();
            ui.bind(motion_switch, &widget::Switch::set_checked, reduced_now);

            auto demo_row =
                ui.row()
                    .gap(chrome.xl)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .children(
                        ui.column()
                            .gap(chrome.xs)
                            .cross_alignment(widget::LayoutAlignment::center)
                            .children(
                                ui.make<widget::Spinner>().configure([](widget::Spinner& s) {
                                    s.set_name("theme-motion-spinner");
                                    s.set_label("加载中");
                                }),
                                lab_kicker(ui, "Spinner（减弱动效下冻结）")
                            ),
                        ui.column()
                            .gap(chrome.xs)
                            .cross_alignment(widget::LayoutAlignment::center)
                            .children(
                                ui.make<widget::Button>("点击测试按压水波纹")
                                    .tone(theme::ButtonTone::primary)
                                    .treatment(theme::ButtonTreatment::filled),
                                lab_kicker(ui, "Button（减弱动效下无水波纹）")
                            )
                    );

            auto stage = lab_stage(
                ui,
                chrome,
                ui.column()
                    .gap(chrome.lg)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .children(std::move(motion_switch), std::move(demo_row))
                    .build(),
                180.0F
            );

            return ui.column()
                .gap(chrome.lg)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "减弱动效与正交失效通知（ThemeInvalidation::motion）",
                        "切换 reduced_motion 仅派发 on_theme_motion_changed()，不触发整树样式重解析。",
                        std::move(stage)
                    ),
                    std::move(status.surface)
                )
                .build();
        }
    } // namespace

    auto ThemeMotionPage::build(app::PageContext& context) -> widget::View {
        auto ui = context.ui();
        const auto chrome = make_lab_chrome(ui);
        auto& active_cat = ui.signal_value(0);

        constexpr std::array<std::string_view, 3> kTags {
            "ThemeManager",
            "4 Families",
            "Reduced Motion",
        };

        auto header = lab_page_header(
            ui,
            chrome,
            "主题与动效",
            "Theme & Motion",
            "内置主题族 Token/Palette 实例预览、全局亮暗外观切换以及 Reduced Motion 动效边界。",
            kTags
        );

        constexpr std::array<std::string_view, 3> kCats {
            "01  内置主题族预览",
            "02  亮暗与系统偏好",
            "03  减弱动效边界",
        };

        auto rail =
            ui.column().gap(chrome.xs).width(kRailWidth).children(lab_kicker(ui, "主题与动效"));
        for (int i = 0; i < static_cast<int>(kCats.size()); ++i) {
            auto btn =
                ui.make<widget::Button>(std::string(kCats[i]))
                    .width(widget::authoring::fill)
                    .tone(theme::ButtonTone::primary)
                    .treatment(
                        i == 0 ? theme::ButtonTreatment::filled : theme::ButtonTreatment::ghost
                    )
                    .label_align(theme::TextAlign::start)
                    .configure([i](widget::Button& b) {
                        b.set_name("theme-cat-" + std::to_string(i));
                        b.set_button_size(theme::ButtonSize::small);
                    })
                    .on_click([&active_cat, i]() { active_cat.set(i); })
                    .build();
            ui.bind(
                btn,
                [i](widget::Button& b, const int current) {
                    b.set_treatment(
                        current == i ? theme::ButtonTreatment::filled
                                     : theme::ButtonTreatment::ghost
                    );
                },
                active_cat
            );
            rail.children(std::move(btn));
        }

        auto& is_fam = ui.computed([&active_cat]() { return active_cat.get() == 0; });
        auto& is_app = ui.computed([&active_cat]() { return active_cat.get() == 1; });
        auto& is_mot = ui.computed([&active_cat]() { return active_cat.get() == 2; });

        auto workspace = lab_panel_host(
            ui,
            ui.when(
                is_fam,
                [chrome](widget::BuildContext b) { return build_families_panel(b, chrome); }
            ),
            ui.when(
                is_app,
                [chrome](widget::BuildContext b) { return build_appearance_panel(b, chrome); }
            ),
            ui.when(is_mot, [chrome](widget::BuildContext b) {
                return build_motion_panel(b, chrome);
            })
        );

        auto split = ui.row()
                         .gap(chrome.xl)
                         .cross_alignment(widget::LayoutAlignment::start)
                         .width(widget::authoring::fill)
                         .children(std::move(rail), ui.expanded(std::move(workspace)));

        return lab_page_shell(ui, chrome, std::move(header), std::move(split));
    }
} // namespace nandina::showcase
