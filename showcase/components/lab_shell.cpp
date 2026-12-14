/// showcase/components/lab_shell.cpp — Stage 2 现代文档风格外壳。
///
/// 设计语言：
///   - 左侧 236px 固定舒适导航栏（ghost 未选中 + filled 选中，去重边框杂讯），中段 ScrollView 永不裁切；
///   - 底部常驻设计系统控制坞：实时切换已注册主题族（Default / Butter / Fluent / Material）、
///     亮/暗外观与减弱动效（Reduced Motion），让框架的正交设计系统在任意页面都可实时体验；
///   - 右侧纯语义 background 视口承载居中弹性页面内容，大屏全屏自动留出对称呼吸感。

#include "lab_shell.hpp"

#include <nandina/app/nan_router.hpp>
#include <nandina/foundation/motion/spec.hpp>
#include <nandina/foundation/nan_logger.hpp>
#include <nandina/theme/appearance.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/select.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/switch.hpp>
#include <nandina/widget/visual_property.hpp>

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
        inline constexpr float kRailWidth = 236.0F;
        inline constexpr float kNavItemHeight = 32.0F;

        struct FamilyOption {
            std::string_view label;
            std::string_view light_id;
            std::string_view dark_id;
        };

        constexpr std::array kKnownFamilies {
            FamilyOption {
                .label = "Nandina Default",
                .light_id = "nandina:default/light",
                .dark_id = "nandina:default/dark",
            },
            FamilyOption {
                .label = "Nandina Butter",
                .light_id = "nandina:butter/light",
                .dark_id = "nandina:butter/dark",
            },
            FamilyOption {
                .label = "Microsoft Fluent design",
                .light_id = "nandina:fluent/light",
                .dark_id = "nandina:fluent/dark",
            },
            FamilyOption {
                .label = "Google Material design",
                .light_id = "nandina:material/light",
                .dark_id = "nandina:material/dark",
            },
        };

        [[nodiscard]] auto nav_label(const app::RouteEntry& entry) -> std::string {
            if (!entry.options.title.empty()) {
                return entry.options.title;
            }
            if (!entry.options.address.empty()) {
                return entry.options.address;
            }
            return "untitled";
        }

        [[nodiscard]] auto find_active_family_index(
            const theme::ThemeSelection& selection,
            const std::vector<FamilyOption>& families
        ) -> int {
            auto match_scheme = [&families](const theme::ThemeSchemeId& id) -> int {
                for (std::size_t i = 0; i < families.size(); ++i) {
                    const auto light = theme::ThemeSchemeId::parse(families[i].light_id);
                    const auto dark = theme::ThemeSchemeId::parse(families[i].dark_id);
                    if ((light && *light == id) || (dark && *dark == id)) {
                        return static_cast<int>(i);
                    }
                }
                return -1;
            };
            if (const auto* pair = std::get_if<theme::AppearanceThemeSelection>(&selection);
                pair != nullptr)
            {
                if (const int idx = match_scheme(pair->light); idx >= 0) {
                    return idx;
                }
                return match_scheme(pair->dark);
            }
            if (const auto* fixed = std::get_if<theme::FixedThemeSelection>(&selection);
                fixed != nullptr)
            {
                if (const auto* id = std::get_if<theme::ThemeSchemeId>(&fixed->source);
                    id != nullptr)
                {
                    return match_scheme(*id);
                }
            }
            return -1;
        }
    } // namespace

    LabShell::LabShell(const app::ShellContext& context): context_(context) {}

    auto LabShell::build_shell() const -> widget::View {
        const auto ui = context_.ui();
        const auto& spacing = ui.theme().tokens.spacing;
        auto& themes = ui.theme_manager();
        auto& current = context_.current_page();
        const auto& navigation = context_.navigation();
        const float micro_motion = themes.design_system().tokens.motion.short_duration;

        // 1. 顶部品牌标识
        auto brand = ui.column()
                         .gap(spacing.xs)
                         .width(widget::authoring::fill)
                         .children(
                             ui.make<widget::Label>("NandinaUI")
                                 .typography_role(theme::TypographyRole::title)
                                 .color_token(theme::ColorToken::foreground),
                             ui.make<widget::Label>("v1.0 Component Lab")
                                 .typography_role(theme::TypographyRole::caption)
                                 .color_token(theme::ColorToken::muted_foreground)
                         );

        // 2. 可滚动分组导航区（ghost 未选中 + filled 选中，干净克制无多余边框）
        auto nav_column = ui.column().gap(spacing.md).width(widget::authoring::fill);
        for (const auto& section: context_.routes().nav_sections()) {
            auto group_col = ui.column().gap(spacing.xs).width(widget::authoring::fill);
            if (!section.group.empty()) {
                group_col.children(
                    ui.padding(foundation::NanInsets {spacing.xs, 0.0F, spacing.sm, spacing.xs})
                        .width(widget::authoring::fill)
                        .child(ui.make<widget::Label>(std::string(section.group))
                                   .typography_role(theme::TypographyRole::caption)
                                   .color_token(theme::ColorToken::muted_foreground))
                );
            }
            for (const auto* entry: section.entries) {
                const auto page_key = entry->page_key;
                auto button =
                    ui.make<widget::Button>(nav_label(*entry))
                        .width(widget::authoring::fill)
                        .height(kNavItemHeight)
                        .tone(theme::ButtonTone::primary)
                        .treatment(theme::ButtonTreatment::ghost)
                        .label_align(theme::TextAlign::start)
                        .configure([](widget::Button& btn) {
                            btn.set_button_size(theme::ButtonSize::small);
                        })
                        .behavior(widget::visual::container.radius, motion::tween(micro_motion))
                        .on_click([navigation, page_key]() {
                            if (const auto entered = navigation.navigate_to(page_key); !entered) {
                                log::error(
                                    "showcase lab shell: cannot enter route: {}",
                                    describe(entered.error())
                                );
                            }
                        })
                        .build();

                auto& is_current =
                    ui.computed([&current, page_key]() { return current.get() == page_key; });
                ui.bind(
                    button,
                    [](widget::Button& node, const bool active) {
                        node.set_treatment(
                            active ? theme::ButtonTreatment::filled : theme::ButtonTreatment::ghost
                        );
                    },
                    is_current
                );
                group_col.children(std::move(button));
            }
            nav_column.children(std::move(group_col));
        }

        // 3. 底部设计系统控制坞（主题族 + 亮/暗模式 + 减弱动效）
        auto dock = ui.column().gap(spacing.sm).width(widget::authoring::fill);
        dock.children(ui.make<widget::Label>("设计系统实时体验")
                          .typography_role(theme::TypographyRole::caption)
                          .color_token(theme::ColorToken::muted_foreground));

        std::vector<FamilyOption> available_families;
        std::vector<std::string> family_labels;
        for (const auto& family: kKnownFamilies) {
            const auto light_id = theme::ThemeSchemeId::parse(family.light_id);
            const auto dark_id = theme::ThemeSchemeId::parse(family.dark_id);
            if (light_id && dark_id && themes.catalog().find(*light_id) != nullptr
                && themes.catalog().find(*dark_id) != nullptr)
            {
                available_families.push_back(family);
                family_labels.emplace_back(family.label);
            }
        }

        theme::ThemeManager* manager = &themes;
        auto& theme_state = ui.theme_state();
        if (available_families.size() > 1) {
            auto& theme_selection = ui.theme_selection();
            auto& active_family_index = ui.computed([&theme_selection, available_families]() {
                return find_active_family_index(theme_selection.get(), available_families);
            });
            const int initial_index = active_family_index.get();
            auto family_select =
                ui.make<widget::Select>(family_labels)
                    .width(widget::authoring::fill)
                    .configure([manager, available_families, initial_index](widget::Select& sel) {
                        sel.set_name("lab-shell-theme-family");
                        sel.set_selected_index(initial_index);
                        sel.set_on_change([manager, available_families](const int idx) {
                            if (idx < 0 || idx >= static_cast<int>(available_families.size())) {
                                return;
                            }
                            const auto& chosen = available_families[idx];
                            const auto light_id = theme::ThemeSchemeId::parse(chosen.light_id);
                            const auto dark_id = theme::ThemeSchemeId::parse(chosen.dark_id);
                            if (!light_id || !dark_id) {
                                return;
                            }
                            auto pref = theme::ThemePreference::system;
                            if (const auto* pair = std::get_if<theme::AppearanceThemeSelection>(
                                    &manager->selection()
                                );
                                pair != nullptr)
                            {
                                pref = pair->preference;
                            }
                            const auto& _ = manager->select(
                                theme::AppearanceThemeSelection {
                                    .light = *light_id,
                                    .dark = *dark_id,
                                    .preference = pref,
                                }
                            );
                        });
                    })
                    .build();
            ui.bind(family_select, &widget::Select::set_selected_index, active_family_index);
            dock.children(std::move(family_select));
        }

        auto& dark_now = ui.computed([&theme_state]() {
            return theme_state.get().appearance == theme::ColorAppearance::dark;
        });
        auto dark_switch_builder = ui.make<widget::Switch>("暗色模式", dark_now.get());
        auto dark_switch = dark_switch_builder.build();
        dark_switch->set_name("lab-shell-dark-mode");
        dark_switch_builder.on_change(
            [manager, weak = std::weak_ptr<widget::Switch>(dark_switch)](const bool dark) {
                if (const auto* pair =
                        std::get_if<theme::AppearanceThemeSelection>(&manager->selection());
                    pair != nullptr)
                {
                    auto next = *pair;
                    next.preference =
                        dark ? theme::ThemePreference::dark : theme::ThemePreference::light;
                    const auto& _ = manager->select(std::move(next));
                }
                else if (const auto control = weak.lock()) {
                    control->set_checked(manager->appearance() == theme::ColorAppearance::dark);
                }
            }
        );
        ui.bind(dark_switch, &widget::Switch::set_checked, dark_now);

        auto& reduced_now = ui.computed([&theme_state, manager]() {
            (void)theme_state.get().revision;
            return theme_state.valid() && manager->system_preferences().reduced_motion;
        });
        auto motion_switch =
            ui.make<widget::Switch>("减弱动效", reduced_now.get())
                .configure([](widget::Switch& sw) { sw.set_name("lab-shell-reduced-motion"); })
                .on_change([manager](const bool reduced) {
                    auto prefs = manager->system_preferences();
                    prefs.reduced_motion = reduced;
                    manager->set_system_preferences(prefs);
                })
                .build();
        ui.bind(motion_switch, &widget::Switch::set_checked, reduced_now);

        dock.children(dark_switch, std::move(motion_switch));

        // 左侧导航栏整体容器
        auto rail_inner = ui.column()
                              .gap(spacing.md)
                              .cross_alignment(widget::LayoutAlignment::stretch)
                              .width(widget::authoring::fill)
                              .height(widget::authoring::fill)
                              .children(
                                  std::move(brand),
                                  ui.make<widget::Divider>().width(widget::authoring::fill),
                                  ui.expanded().child(ui.scroll_view(widget::ScrollAxis::vertical)
                                                          .width(widget::authoring::fill)
                                                          .height(widget::authoring::fill)
                                                          .child(nav_column.build())),
                                  ui.make<widget::Divider>().width(widget::authoring::fill),
                                  std::move(dock)
                              );

        auto rail = ui.surface()
                        .width(kRailWidth)
                        .height(widget::authoring::fill)
                        .configure([spacing](widget::Surface& box) {
                            box.set_padding(foundation::NanInsets::all(spacing.lg));
                            box.set_box_style(
                                theme::BoxStyle {
                                    .fill = theme::ThemeColor::token(theme::ColorToken::surface),
                                    .border = theme::ThemeColor::token(theme::ColorToken::border),
                                    .border_width = theme::ThemeScalar::literal(0.0F),
                                    .radius = theme::ThemeScalar::literal(0.0F),
                                }
                            );
                        })
                        .child(rail_inner.build());

        auto divider = ui.make<widget::Divider>()
                           .height(widget::authoring::fill)
                           .configure([](widget::Divider& d) {
                               d.set_orientation(widget::Divider::Orientation::vertical);
                           });

        auto viewport =
            ui.surface()
                .width(widget::authoring::fill)
                .height(widget::authoring::fill)
                .configure([](widget::Surface& box) {
                    box.set_padding(foundation::NanInsets::all(0.0F));
                    box.set_box_style(
                        theme::BoxStyle {
                            .fill = theme::ThemeColor::token(theme::ColorToken::background),
                            .border = theme::ThemeColor::token(theme::ColorToken::border),
                            .border_width = theme::ThemeScalar::literal(0.0F),
                            .radius = theme::ThemeScalar::literal(0.0F),
                        }
                    );
                })
                .child(context_.outlet());

        return ui.row()
            .gap(0.0F)
            .cross_alignment(widget::LayoutAlignment::stretch)
            .width(widget::authoring::fill)
            .height(widget::authoring::fill)
            .children(std::move(rail), std::move(divider), ui.expanded(std::move(viewport)))
            .build();
    }
} // namespace nandina::showcase
