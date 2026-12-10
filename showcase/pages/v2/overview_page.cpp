/// showcase/pages/v2/overview_page.cpp — Stage 2 v1.0 组件实验室总览页。
///
/// 定位：官方组件实验室首页，呈现 NandinaUI 三大架构支柱、46 个公开组件到 12 个实验室页的
/// 单一注册表目录与分组筛选跳转入口（纯语义 token，100% 确定性首屏）。

#include "lab_pages.hpp"

#include "../../component_catalog.hpp"
#include "../../components/lab_chrome.hpp"
#include "../../page_registry.hpp"

#include <nandina/widget/badge.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/toggle.hpp>
#include <nandina/widget/toggle_group.hpp>

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nandina::showcase
{
    namespace
    {
        [[nodiscard]] auto catalog_name(const ComponentId id) -> std::string_view {
            for (const auto& info: kComponentCatalog) {
                if (info.id == id) {
                    return info.name;
                }
            }
            return "Component";
        }

        [[nodiscard]] auto page_component_preview(const PageDescriptor& desc) -> std::string {
            if (desc.components.empty()) {
                if (desc.id == PageId::theme_motion) {
                    return "ThemeManager · 4 Built-in Families · Light/Dark · Reduced Motion";
                }
                return "Design System · Architecture Overview";
            }
            std::string preview;
            const std::size_t limit = std::min<std::size_t>(desc.components.size(), 5);
            for (std::size_t i = 0; i < limit; ++i) {
                if (i > 0) {
                    preview += " · ";
                }
                preview += catalog_name(desc.components[i]);
            }
            if (desc.components.size() > limit) {
                preview += " · +" + std::to_string(desc.components.size() - limit);
            }
            return preview;
        }

        [[nodiscard]] auto page_badge_text(const PageDescriptor& desc) -> std::string {
            if (desc.components.empty()) {
                return std::string(desc.nav_group);
            }
            return std::to_string(desc.components.size()) + " 组件";
        }

        auto make_pillar_card(
            const widget::BuildContext& ui,
            const LabChrome& chrome,
            const std::string_view kicker,
            const std::string_view title,
            const std::string_view body
        ) -> std::shared_ptr<widget::Surface> {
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
                           .gap(chrome.xs)
                           .width(widget::authoring::fill)
                           .children(
                               lab_kicker(ui, kicker),
                               ui.make<widget::Label>(std::string(title))
                                   .typography_role(theme::TypographyRole::subtitle)
                                   .color_token(theme::ColorToken::foreground)
                                   .width(widget::authoring::fill),
                               ui.make<widget::Label>(std::string(body))
                                   .typography_role(theme::TypographyRole::caption)
                                   .color_token(theme::ColorToken::muted_foreground)
                                   .text_wrap(text::TextWrap::wrap)
                                   .text_overflow(text::TextOverflow::clip)
                                   .width(widget::authoring::fill)
                           )
                           .build())
                .build();
        }

        auto make_directory_card(
            const widget::BuildContext& ui,
            const LabChrome& chrome,
            const app::Navigation& navigation,
            const PageDescriptor& desc
        ) -> std::shared_ptr<widget::Surface> {
            const auto target_key =
                desc.page_key_fn != nullptr ? desc.page_key_fn() : app::PageKey {};
            auto header_row =
                ui.row()
                    .gap(chrome.sm)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .width(widget::authoring::fill)
                    .children(
                        ui.expanded(ui.row()
                                        .gap(chrome.sm)
                                        .cross_alignment(widget::LayoutAlignment::center)
                                        .children(
                                            ui.make<widget::Label>(std::string(desc.title))
                                                .typography_role(theme::TypographyRole::subtitle)
                                                .color_token(theme::ColorToken::foreground),
                                            ui.make<widget::Label>(std::string(desc.english_title))
                                                .typography_role(theme::TypographyRole::caption)
                                                .color_token(theme::ColorToken::muted_foreground)
                                        )),
                        ui.make<widget::Badge>(page_badge_text(desc))
                    );

            auto open_btn = ui.make<widget::Button>("进入实验室 →")
                                .tone(theme::ButtonTone::neutral)
                                .treatment(theme::ButtonTreatment::ghost)
                                .configure([key = std::string(desc.key)](widget::Button& b) {
                                    b.set_name("overview-jump-" + key);
                                    b.set_button_size(theme::ButtonSize::small);
                                })
                                .on_click([navigation, target_key]() {
                                    if (target_key.valid()) {
                                        (void)navigation.navigate_to(target_key);
                                    }
                                })
                                .build();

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
                               std::move(header_row),
                               ui.make<widget::Label>(page_component_preview(desc))
                                   .typography_role(theme::TypographyRole::caption)
                                   .color_token(theme::ColorToken::muted_foreground)
                                   .text_wrap(text::TextWrap::wrap)
                                   .text_overflow(text::TextOverflow::clip)
                                   .width(widget::authoring::fill),
                               ui.row()
                                   .gap(chrome.sm)
                                   .cross_alignment(widget::LayoutAlignment::center)
                                   .width(widget::authoring::fill)
                                   .children(
                                       ui.expanded(lab_kicker(ui, desc.route_address)),
                                       std::move(open_btn)
                                   )
                           )
                           .build())
                .build();
        }

        auto build_directory_grid(
            const widget::BuildContext& ui,
            const LabChrome& chrome,
            const app::Navigation& navigation,
            const std::vector<const PageDescriptor*>& entries
        ) -> std::shared_ptr<scene::NanControl> {
            auto grid = ui.column().gap(chrome.md).width(widget::authoring::fill);
            for (std::size_t i = 0; i < entries.size(); i += 2) {
                if (i + 1 < entries.size()) {
                    grid.children(lab_grid_row(
                        ui,
                        chrome,
                        make_directory_card(ui, chrome, navigation, *entries[i]),
                        make_directory_card(ui, chrome, navigation, *entries[i + 1])
                    ));
                }
                else {
                    grid.children(lab_grid_row(
                        ui,
                        chrome,
                        make_directory_card(ui, chrome, navigation, *entries[i]),
                        ui.column().width(widget::authoring::fill).build()
                    ));
                }
            }
            return grid.build();
        }
    } // namespace

    auto OverviewPage::build(app::PageContext& context) -> widget::View {
        auto ui = context.ui();
        const auto chrome = make_lab_chrome(ui);
        const auto& navigation = context.navigation();
        auto& filter_idx = ui.signal_value(0);

        constexpr std::array<std::string_view, 3> kTags {
            "C++26 Native",
            "46 Components",
            "13 Labs",
        };

        auto header = lab_page_header(
            ui,
            chrome,
            "总览",
            "Overview",
            "NandinaUI v1.0 官方组件视觉验收与交互实验室：单一注册表映射全部 46 个公开组件。",
            kTags
        );

        // 顶部架构支柱舞台
        auto jump_actions =
            ui.make<widget::Button>("探索动作与输入 →")
                .tone(theme::ButtonTone::primary)
                .treatment(theme::ButtonTreatment::filled)
                .configure([](widget::Button& b) { b.set_name("overview-cta-actions"); })
                .on_click([navigation]() {
                    if (const auto* desc = find_page_by_id(PageId::actions);
                        desc != nullptr && desc->page_key_fn != nullptr)
                    {
                        (void)navigation.navigate_to(desc->page_key_fn());
                    }
                });
        auto jump_foundations =
            ui.make<widget::Button>("查看令牌与排版")
                .tone(theme::ButtonTone::neutral)
                .treatment(theme::ButtonTreatment::outlined)
                .configure([](widget::Button& b) { b.set_name("overview-cta-foundations"); })
                .on_click([navigation]() {
                    if (const auto* desc = find_page_by_id(PageId::foundations);
                        desc != nullptr && desc->page_key_fn != nullptr)
                    {
                        (void)navigation.navigate_to(desc->page_key_fn());
                    }
                });
        auto jump_themes =
            ui.make<widget::Button>("主题与动效系统")
                .tone(theme::ButtonTone::neutral)
                .treatment(theme::ButtonTreatment::ghost)
                .configure([](widget::Button& b) { b.set_name("overview-cta-theme"); })
                .on_click([navigation]() {
                    if (const auto* desc = find_page_by_id(PageId::theme_motion);
                        desc != nullptr && desc->page_key_fn != nullptr)
                    {
                        (void)navigation.navigate_to(desc->page_key_fn());
                    }
                });

        auto pillars = lab_grid_row(
            ui,
            chrome,
            make_pillar_card(
                ui,
                chrome,
                "01 · SCENE & LAYOUT",
                "保留模式场景树",
                "NanControl 单趟收敛测量与排布，窗口级 OverlayHost 统一托管浮层与焦点圈定。"
            ),
            make_pillar_card(
                ui,
                chrome,
                "02 · REACTIVE GRAPH",
                "细粒度信号驱动",
                "Signal / computed / bind / IfRegion 精确更新受影响节点，避免整树重建与状态丢失。"
            ),
            make_pillar_card(
                ui,
                chrome,
                "03 · DESIGN SYSTEM",
                "语义化设计令牌",
                "OKLCH 感知色板、TypographyRole 阶梯、4 套内置主题族与正交亮暗/减弱动效失效通知。"
            )
        );

        auto hero_stage = lab_stage(
            ui,
            chrome,
            ui.column()
                .gap(chrome.lg)
                .width(widget::authoring::fill)
                .children(
                    std::move(pillars),
                    ui.wrap()
                        .gap(chrome.sm)
                        .configure([gap = chrome.sm](widget::Wrap& w) { w.set_run_gap(gap); })
                        .children(
                            std::move(jump_actions),
                            std::move(jump_foundations),
                            std::move(jump_themes)
                        )
                )
                .build(),
            172.0F
        );

        // 按分组收集除 overview 之外的 12 个实验室页面
        std::vector<const PageDescriptor*> all_labs;
        std::vector<const PageDescriptor*> core_widgets;
        std::vector<const PageDescriptor*> overlays_and_layout;
        std::vector<const PageDescriptor*> foundations_and_system;
        for (const auto& desc: v2_pages()) {
            if (desc.id == PageId::overview) {
                continue;
            }
            all_labs.push_back(&desc);
            if (desc.nav_group == "组件") {
                core_widgets.push_back(&desc);
            }
            else if (desc.nav_group == "浮层" || desc.nav_group == "布局") {
                overlays_and_layout.push_back(&desc);
            }
            else {
                foundations_and_system.push_back(&desc);
            }
        }

        // 胶囊分段筛选条
        auto filter_group = widget::ToggleGroup::create();
        filter_group->set_mode(widget::ToggleGroupMode::single);
        filter_group->set_allow_empty(false);
        auto make_filter_toggle = [&](const std::string_view label, const int idx) {
            return ui.make<widget::Toggle>(std::string(label), filter_group)
                .treatment(theme::ButtonTreatment::outlined)
                .configure([idx](widget::Toggle& t) {
                    t.set_name("overview-filter-" + std::to_string(idx));
                })
                .on_change([&filter_idx, idx](const bool on) {
                    if (on) {
                        filter_idx.set(idx);
                    }
                })
                .build();
        };
        auto f0 = make_filter_toggle("全部实验室 (12)", 0);
        auto f1 = make_filter_toggle("核心组件 (6)", 1);
        auto f2 = make_filter_toggle("浮层与布局 (3)", 2);
        auto f3 = make_filter_toggle("基础与系统 (3)", 3);
        auto filter_bar = ui.wrap()
                              .gap(chrome.xs)
                              .width(widget::authoring::fill)
                              .configure([gap = chrome.xs](widget::Wrap& w) { w.set_run_gap(gap); })
                              .children(std::move(f0), std::move(f1), std::move(f2), std::move(f3));
        filter_group->select(0);

        auto& is_all = ui.computed([&filter_idx]() { return filter_idx.get() == 0; });
        auto& is_core = ui.computed([&filter_idx]() { return filter_idx.get() == 1; });
        auto& is_overlay = ui.computed([&filter_idx]() { return filter_idx.get() == 2; });
        auto& is_sys = ui.computed([&filter_idx]() { return filter_idx.get() == 3; });

        auto directory_panels = lab_panel_host(
            ui,
            ui.when(
                is_all,
                [chrome, navigation, all_labs](widget::BuildContext b) {
                    return build_directory_grid(b, chrome, navigation, all_labs);
                }
            ),
            ui.when(
                is_core,
                [chrome, navigation, core_widgets](widget::BuildContext b) {
                    return build_directory_grid(b, chrome, navigation, core_widgets);
                }
            ),
            ui.when(
                is_overlay,
                [chrome, navigation, overlays_and_layout](widget::BuildContext b) {
                    return build_directory_grid(b, chrome, navigation, overlays_and_layout);
                }
            ),
            ui.when(is_sys, [chrome, navigation, foundations_and_system](widget::BuildContext b) {
                return build_directory_grid(b, chrome, navigation, foundations_and_system);
            })
        );

        auto directory_section = lab_section(
            ui,
            chrome,
            "实验室目录（12 个专题 · 46/46 公开组件）",
            "每张卡片对应一个独立验收专题，支持按分类筛选并直接跳转。",
            ui.column()
                .gap(chrome.md)
                .width(widget::authoring::fill)
                .children(std::move(filter_bar), std::move(directory_panels))
        );

        auto philosophy = lab_philosophy_note(
            ui,
            chrome,
            "单一页面注册表与零偏航验收门禁",
            "showcase/pages.toml 与 C++ page_registry 共享同一份 13 页清单，LabShell 导航、"
            "page_probe 离线拍图与 CI golden 校验从同一真相源生成，确保 46 个公开组件持续受回归保护。"
        );

        return lab_page_shell(
            ui,
            chrome,
            std::move(header),
            std::move(hero_stage),
            std::move(directory_section),
            std::move(philosophy)
        );
    }
} // namespace nandina::showcase
