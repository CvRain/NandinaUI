/// showcase/pages/v2/navigation_page.cpp — Stage 2 导航与折叠组件实验室。
///
/// 覆盖 5 个公开组件：Breadcrumb / Pagination / Tabs / Collapsible / Accordion。
/// 切换方式：左侧纵向分类导览栏 + 右侧宽敞可滚动工作区。

#include "lab_pages.hpp"

#include "../../components/lab_chrome.hpp"

#include <nandina/widget/accordion.hpp>
#include <nandina/widget/breadcrumb.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/collapsible.hpp>
#include <nandina/widget/pagination.hpp>
#include <nandina/widget/switch.hpp>
#include <nandina/widget/tabs.hpp>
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
        inline constexpr float kRailWidth = 172.0F;

        /// 视图 0：Breadcrumb 路径回退 + Pagination 实时分页。
        auto
        build_trail_and_pagination_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& depth_sig = ui.signal_value(4);
            auto& sep_sig = ui.signal_value(std::string("/"));
            auto& page_sig = ui.signal_value(5);
            auto& sibling_sig = ui.signal_value(1);
            auto& disabled_sig = ui.signal_value(false);

            auto status = lab_status_strip(
                ui,
                chrome,
                "点击面包屑上级链接回退层级，或操作下方分页器（支持方向键漫游）。",
                "nav-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            static constexpr std::array<std::string_view, 4> kPath {
                "NandinaUI",
                "组件实验室",
                "导航与折叠",
                "路径与分页",
            };

            auto breadcrumb =
                ui.make<widget::Breadcrumb>()
                    .configure([](widget::Breadcrumb& b) { b.set_name("nav-breadcrumb"); })
                    .build();

            std::weak_ptr<widget::Breadcrumb> weak_bc = breadcrumb;
            auto rebuild_bc = [&depth_sig, &sep_sig, weak_bc, weak_status]() {
                if (auto bc = weak_bc.lock()) {
                    bc->clear();
                    bc->set_separator(sep_sig.get());
                    const int d = depth_sig.get();
                    for (int i = 0; i < d && i < static_cast<int>(kPath.size()); ++i) {
                        const bool is_last = (i == d - 1);
                        if (is_last) {
                            bc->add_item(std::string(kPath[i]));
                        }
                        else {
                            bc->add_item(
                                std::string(kPath[i]),
                                [&depth_sig,
                                 weak_status,
                                 target = i + 1,
                                 label = std::string(kPath[i])]() {
                                    depth_sig.set(target);
                                    if (auto lbl = weak_status.lock()) {
                                        lbl->set_text("Breadcrumb 导航回退至：" + label);
                                    }
                                }
                            );
                        }
                    }
                }
            };
            rebuild_bc();
            ui.bind(
                breadcrumb,
                [rebuild_bc](widget::Breadcrumb&, int) { rebuild_bc(); },
                depth_sig
            );
            ui.bind(
                breadcrumb,
                [](widget::Breadcrumb& bc, const std::string& sep) { bc.set_separator(sep); },
                sep_sig
            );

            auto sep_group = widget::ToggleGroup::create();
            sep_group->set_mode(widget::ToggleGroupMode::single);
            sep_group->set_allow_empty(false);
            auto sep_row = ui.row().gap(chrome.xs);
            for (const std::string_view sep: {"/", ">", "·"}) {
                sep_row.children(ui.make<widget::Toggle>(std::string(sep), sep_group)
                                     .treatment(theme::ButtonTreatment::outlined)
                                     .on_change([&sep_sig, s = std::string(sep)](const bool on) {
                                         if (on) {
                                             sep_sig.set(s);
                                         }
                                     }));
            }
            sep_group->select(0);

            auto bc_controls = ui.row()
                                   .gap(chrome.md)
                                   .cross_alignment(widget::LayoutAlignment::center)
                                   .children(
                                       lab_kicker(ui, "分隔符："),
                                       std::move(sep_row),
                                       ui.make<widget::Button>("重置完整路径")
                                           .tone(theme::ButtonTone::neutral)
                                           .treatment(theme::ButtonTreatment::ghost)
                                           .configure([](widget::Button& b) {
                                               b.set_button_size(theme::ButtonSize::small);
                                           })
                                           .on_click([&depth_sig]() { depth_sig.set(4); })
                                   );

            auto bc_stage = ui.column()
                                .gap(chrome.md)
                                .cross_alignment(widget::LayoutAlignment::center)
                                .children(std::move(breadcrumb), std::move(bc_controls));

            // Pagination
            auto pagination =
                ui.make<widget::Pagination>()
                    .configure([&page_sig, weak_status](widget::Pagination& p) {
                        p.set_name("nav-pagination");
                        p.set_page_count(18);
                        p.set_current_page(5);
                        p.set_sibling_count(1);
                        p.set_on_page_change([&page_sig, weak_status](const int page) {
                            page_sig.set(page);
                            if (auto lbl = weak_status.lock()) {
                                lbl->set_text(
                                    "Pagination 切换至第 " + std::to_string(page) + " / 18 页"
                                );
                            }
                        });
                    })
                    .build();
            ui.bind(pagination, &widget::Pagination::set_sibling_count, sibling_sig);
            ui.bind(pagination, &widget::Pagination::set_disabled, disabled_sig);

            auto sib_group = widget::ToggleGroup::create();
            sib_group->set_mode(widget::ToggleGroupMode::single);
            sib_group->set_allow_empty(false);
            auto sib_row = ui.row().gap(chrome.xs);
            for (int s = 0; s <= 2; ++s) {
                sib_row.children(ui.make<widget::Toggle>("邻页 " + std::to_string(s), sib_group)
                                     .treatment(theme::ButtonTreatment::outlined)
                                     .on_change([&sibling_sig, s](const bool on) {
                                         if (on) {
                                             sibling_sig.set(s);
                                         }
                                     }));
            }
            sib_group->select(1);

            auto page_stage =
                ui.column()
                    .gap(chrome.md)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .children(
                        std::move(pagination),
                        ui.wrap()
                            .gap(chrome.md)
                            .configure([gap = chrome.sm](widget::Wrap& w) { w.set_run_gap(gap); })
                            .children(
                                std::move(sib_row),
                                ui.make<widget::Switch>("禁用分页", false)
                                    .on_change([&disabled_sig](const bool on) {
                                        disabled_sig.set(on);
                                    })
                            )
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "面包屑路径（Breadcrumb）",
                        "上级条目作为内部可聚焦链接暴露 Role::link，末项为纯文本当前位置。",
                        lab_stage(ui, chrome, std::move(bc_stage), 132.0F)
                    ),
                    lab_section(
                        ui,
                        chrome,
                        "分页器（Pagination）",
                        "自绘槽位由单一 RovingFocus 驱动方向键漫游，自动跳过省略号与越界边界按钮。",
                        lab_stage(ui, chrome, std::move(page_stage), 140.0F)
                    ),
                    status.surface
                )
                .build();
        }

        /// 视图 1：Tabs 标签栏与减弱动效指示条。
        auto build_tabs_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& selected_sig = ui.signal_value(0);
            auto& disabled_sig = ui.signal_value(false);

            auto tabs =
                ui.make<widget::Tabs>(
                      std::vector<std::string> {"概览", "属性表", "无障碍语义", "性能预算"}
                )
                    .width(widget::authoring::fill)
                    .configure([&selected_sig](widget::Tabs& t) {
                        t.set_name("nav-demo-tabs");
                        t.set_selected_index(0);
                        t.set_on_change([&selected_sig](const int idx) { selected_sig.set(idx); });
                    })
                    .build();
            ui.bind(tabs, &widget::Tabs::set_disabled, disabled_sig);

            static constexpr std::array<std::string_view, 4> kTabBodies {
                "Tabs 容器暴露 Role::tab_list，每个标签同步对应独立子语义节点 Role::tab。",
                "支持左右方向键与 Home/End 漫游、Enter/Space 激活以及平滑滑动的底部指示条。",
                "支持 Semantics Action::increment / decrement / set_value 供辅助技术驱动切换。",
                "开启左下角“减弱动效”后，底部指示条瞬时跳转，不启动补间帧循环。",
            };
            auto& body_text = ui.computed([&selected_sig]() {
                const int idx = selected_sig.get();
                return std::string(
                    (idx >= 0 && idx < static_cast<int>(kTabBodies.size())) ? kTabBodies[idx] : ""
                );
            });
            auto body_label = ui.make<widget::Label>(body_text.get())
                                  .typography_role(theme::TypographyRole::body)
                                  .color_token(theme::ColorToken::foreground)
                                  .text_wrap(theme::TextWrap::wrap)
                                  .width(widget::authoring::fill)
                                  .build();
            ui.bind(body_label, &widget::Label::set_text, body_text);

            auto col =
                ui.column()
                    .gap(chrome.lg)
                    .width(widget::authoring::fill)
                    .children(
                        std::move(tabs),
                        lab_card(ui, chrome, "", "", std::move(body_label)),
                        ui.make<widget::Switch>("禁用标签栏", false)
                            .on_change([&disabled_sig](const bool on) { disabled_sig.set(on); })
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(lab_section(
                    ui,
                    chrome,
                    "标签栏（Tabs）",
                    "单选水平标签栏，统一集成键盘漫游、滑动指示条与 Role::tab 子语义节点。",
                    lab_stage(ui, chrome, std::move(col), 200.0F)
                ))
                .build();
        }

        /// 视图 2：Collapsible 独立折叠面板。
        auto build_collapsible_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto status = lab_status_strip(
                ui,
                chrome,
                "点击触发按钮展开或收起内容；收起后子节点留在槽位中保留状态。"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto make_note = [&](const std::string_view text) {
                return ui.surface()
                    .width(widget::authoring::fill)
                    .configure([chrome](widget::Surface& box) {
                        box.set_padding(foundation::NanInsets::all(chrome.md));
                        box.set_box_style(
                            theme::BoxStyle {
                                .fill = theme::ThemeColor::token(theme::ColorToken::card),
                                .border = theme::ThemeColor::token(theme::ColorToken::border),
                                .border_width =
                                    theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                                .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_sm),
                            }
                        );
                    })
                    .child(ui.make<widget::Label>(std::string(text))
                               .typography_role(theme::TypographyRole::body)
                               .color_token(theme::ColorToken::foreground)
                               .text_wrap(theme::TextWrap::wrap)
                               .width(widget::authoring::fill))
                    .build();
            };

            auto col =
                ui.column()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .children(
                        ui.make<widget::Collapsible>("构建配置详情（默认展开）")
                            .width(widget::authoring::fill)
                            .configure([&, weak_status](widget::Collapsible& c) {
                                c.set_name("nav-collapsible-open");
                                c.set_gap(chrome.sm);
                                c.set_open(true);
                                c.set_child(make_note(
                                    "Meson + C++26 原生构建，无 Node/Electron 运行时；支持 ASan / "
                                    "no-RTTI / no-SQLite / 纯工具链多配置验证。"
                                ));
                                c.set_on_change([weak_status](const bool open) {
                                    if (auto lbl = weak_status.lock()) {
                                        lbl->set_text(
                                            open ? "Collapsible(构建配置详情) → 已展开"
                                                 : "Collapsible(构建配置详情) → 已收起"
                                        );
                                    }
                                });
                            }),
                        ui.make<widget::Collapsible>("渲染管线说明（默认收起）")
                            .width(widget::authoring::fill)
                            .configure([&, weak_status](widget::Collapsible& c) {
                                c.set_gap(chrome.sm);
                                c.set_open(false);
                                c.set_child(make_note(
                                    "SDL3 GPU SDF 与软件 CPU 渲染共享同一场景树，并通过 1:1 "
                                    "离屏目标避免窗口缩放拉伸抖动。"
                                ));
                                c.set_on_change([weak_status](const bool open) {
                                    if (auto lbl = weak_status.lock()) {
                                        lbl->set_text(
                                            open ? "Collapsible(渲染管线说明) → 已展开"
                                                 : "Collapsible(渲染管线说明) → 已收起"
                                        );
                                    }
                                });
                            }),
                        ui.make<widget::Collapsible>("已锁定区块（禁用态）")
                            .disabled(true)
                            .width(widget::authoring::fill)
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "折叠面板（Collapsible）",
                        "复用 Button 触发器并保留内容宿主，适合按需显露高级设置与技术细节。",
                        std::move(col)
                    ),
                    status.surface
                )
                .build();
        }

        /// 视图 3：Accordion 分组手风琴（single / multiple 切换）。
        auto build_accordion_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& multi_sig = ui.signal_value(false);
            auto status = lab_status_strip(
                ui,
                chrome,
                "切换单开 / 多开模式；触发器支持 ↑/↓/Home/End 键盘漫游。",
                "nav-accordion-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto make_body = [&](const std::string_view text) {
                return ui.padding(foundation::NanInsets::symmetric(chrome.sm, chrome.sm))
                    .width(widget::authoring::fill)
                    .child(ui.make<widget::Label>(std::string(text))
                               .typography_role(theme::TypographyRole::body)
                               .color_token(theme::ColorToken::muted_foreground)
                               .text_wrap(theme::TextWrap::wrap)
                               .width(widget::authoring::fill))
                    .build();
            };

            auto accordion = widget::Accordion::create(ui.theme());
            accordion->set_name("nav-accordion");
            accordion->set_width(scene::fill);
            accordion->set_gap(chrome.sm);
            accordion->set_mode(widget::AccordionMode::single);
            accordion->set_sections({
                widget::AccordionSection {
                    .id = "reactive",
                    .title = "1. 为什么采用细粒度 Signal 而非虚拟 DOM？",
                    .content = make_body(
                        "保留模式场景树直接更新受影响的单个属性并标脏局部区域，消除整树 diff 与临时对象抖动。"
                    ),
                },
                widget::AccordionSection {
                    .id = "tokens",
                    .title = "2. 主题族如何做到零硬编码切换？",
                    .content = make_body(
                        "组件配方全部引用 ColorToken 与 ScalarToken；ThemeManager 发布新修订后自动重算对比度与样式。"
                    ),
                },
                widget::AccordionSection {
                    .id = "a11y",
                    .title = "3. 键盘漫游与无障碍语义如何保持一致？",
                    .content = make_body(
                        "RovingFocus 与 semantics::Properties 由组件自身声明，所有公开动作均通过 on_semantics_action 验证。"
                    ),
                },
                widget::AccordionSection {
                    .id = "locked",
                    .title = "4. 禁用分节示例（不可展开）",
                    .content = make_body("此分节已被禁用。"),
                    .disabled = true,
                },
            });
            (void)accordion->set_open("reactive", true);

            ui.bind(
                accordion,
                [](widget::Accordion& a, const bool multi) {
                    a.set_mode(
                        multi ? widget::AccordionMode::multiple : widget::AccordionMode::single
                    );
                },
                multi_sig
            );

            std::weak_ptr<widget::Accordion> weak_acc = accordion;
            accordion->set_on_open_changed([weak_acc, weak_status]() {
                if (auto acc = weak_acc.lock()) {
                    if (auto lbl = weak_status.lock()) {
                        const auto ids = acc->open_ids();
                        if (ids.empty()) {
                            lbl->set_text("Accordion 当前展开：无");
                            return;
                        }
                        std::string joined;
                        for (std::size_t i = 0; i < ids.size(); ++i) {
                            if (i > 0) {
                                joined += ", ";
                            }
                            joined += ids[i];
                        }
                        lbl->set_text("Accordion 当前展开：[" + joined + "]");
                    }
                }
            });

            auto controls =
                ui.row()
                    .gap(chrome.md)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .children(
                        ui.make<widget::Switch>(
                              "允许多项同时展开（AccordionMode::multiple）",
                              false
                        )
                            .configure([](widget::Switch& s) { s.set_name("nav-accordion-mode"); })
                            .on_change([&multi_sig](const bool on) { multi_sig.set(on); }),
                        ui.make<widget::Button>("全部收起")
                            .tone(theme::ButtonTone::neutral)
                            .treatment(theme::ButtonTreatment::ghost)
                            .configure([](widget::Button& b) {
                                b.set_button_size(theme::ButtonSize::small);
                            })
                            .on_click([weak_acc]() {
                                if (auto acc = weak_acc.lock()) {
                                    acc->clear_open();
                                }
                            })
                    );

            return ui.column()
                .gap(chrome.lg)
                .width(widget::authoring::fill)
                .children(
                    std::move(controls),
                    lab_card(ui, chrome, "", "", std::move(accordion)),
                    status.surface
                )
                .build();
        }
    } // namespace

    auto NavigationPage::build(app::PageContext& context) -> widget::View {
        const auto& ui = context.ui();
        const auto chrome = make_lab_chrome(ui);
        constexpr std::array<std::string_view, 5> kTags {
            "Breadcrumb",
            "Pagination",
            "Tabs",
            "Collapsible",
            "Accordion",
        };

        auto& active_view = ui.signal_value(0);
        constexpr std::array<std::string_view, 4> kCategories {
            "01  面包屑与分页",
            "02  标签栏 Tabs",
            "03  折叠面板",
            "04  手风琴组",
        };

        auto rail = ui.column().gap(chrome.xs).width(kRailWidth);
        rail.children(ui.padding(foundation::NanInsets {0.0F, 0.0F, chrome.xs, chrome.xs})
                          .child(lab_kicker(ui, "导航与展开")));
        for (int i = 0; i < static_cast<int>(kCategories.size()); ++i) {
            auto btn =
                ui.make<widget::Button>(std::string(kCategories[i]))
                    .width(widget::authoring::fill)
                    .height(34.0F)
                    .tone(theme::ButtonTone::primary)
                    .treatment(
                        i == 0 ? theme::ButtonTreatment::filled : theme::ButtonTreatment::ghost
                    )
                    .label_align(theme::TextAlign::start)
                    .configure([i](widget::Button& b) {
                        b.set_name("nav-cat-" + std::to_string(i));
                        b.set_button_size(theme::ButtonSize::small);
                    })
                    .on_click([&active_view, i]() { active_view.set(i); })
                    .build();

            auto& is_active = ui.computed([&active_view, i]() { return active_view.get() == i; });
            ui.bind(
                btn,
                [](widget::Button& b, const bool active) {
                    b.set_treatment(
                        active ? theme::ButtonTreatment::filled : theme::ButtonTreatment::ghost
                    );
                },
                is_active
            );
            rail.children(std::move(btn));
        }

        auto& is_v0 = ui.computed([&active_view]() { return active_view.get() == 0; });
        auto& is_v1 = ui.computed([&active_view]() { return active_view.get() == 1; });
        auto& is_v2 = ui.computed([&active_view]() { return active_view.get() == 2; });
        auto& is_v3 = ui.computed([&active_view]() { return active_view.get() == 3; });

        auto workspace = lab_panel_host(
            ui,
            ui.when(
                  is_v0,
                  [chrome](widget::BuildContext b) {
                      return build_trail_and_pagination_panel(b, chrome);
                  }
            ).width(widget::authoring::fill),
            ui.when(is_v1, [chrome](widget::BuildContext b) { return build_tabs_panel(b, chrome); })
                .width(widget::authoring::fill),
            ui.when(
                  is_v2,
                  [chrome](widget::BuildContext b) { return build_collapsible_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(is_v3, [chrome](widget::BuildContext b) {
                  return build_accordion_panel(b, chrome);
              }).width(widget::authoring::fill)
        );

        auto split = ui.row()
                         .gap(chrome.xl)
                         .cross_alignment(widget::LayoutAlignment::start)
                         .width(widget::authoring::fill)
                         .children(std::move(rail), ui.expanded(std::move(workspace)));

        return lab_page_shell(
            ui,
            chrome,
            lab_page_header(
                ui,
                chrome,
                "导航与折叠",
                "Navigation",
                "层级定位、页码漫游、标签切换以及保留状态的折叠与手风琴分组。",
                kTags
            ),
            std::move(split)
        );
    }
} // namespace nandina::showcase
