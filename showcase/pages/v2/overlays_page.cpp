/// showcase/pages/v2/overlays_page.cpp — Stage 2 弹层与菜单组件实验室。
///
/// 覆盖 5 个公开组件：Tooltip / Popover / HoverCard / DropdownMenu / ContextMenu。
/// 切换方式：顶部 Tabs（提示与浮层 / 下拉菜单 / 右键菜单）+ 页内自然滚动。

#include "lab_pages.hpp"

#include "../../components/lab_chrome.hpp"

#include <nandina/widget/avatar.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/context_menu.hpp>
#include <nandina/widget/dropdown_menu.hpp>
#include <nandina/widget/hover_card.hpp>
#include <nandina/widget/menu_item.hpp>
#include <nandina/widget/popover.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/switch.hpp>
#include <nandina/widget/tabs.hpp>
#include <nandina/widget/toggle.hpp>
#include <nandina/widget/toggle_group.hpp>
#include <nandina/widget/tooltip.hpp>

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
        auto make_action_menu_items() -> std::vector<widget::MenuItem> {
            return {
                widget::MenuItem {
                    .id = "group_file",
                    .label = "文件操作",
                    .kind = widget::MenuItemKind::label
                },
                widget::MenuItem {.id = "new_doc", .label = "新建文档", .shortcut = "Ctrl+N"},
                widget::MenuItem {.id = "duplicate", .label = "复制当前项", .shortcut = "Ctrl+D"},
                widget::MenuItem {
                    .id = "export",
                    .label = "导出为",
                    .kind = widget::MenuItemKind::submenu,
                    .children =
                        {
                            widget::MenuItem {.id = "export_png", .label = "PNG 像素快照"},
                            widget::MenuItem {.id = "export_json", .label = "JSON 语义树"},
                            widget::MenuItem {.id = "export_toml", .label = "TOML 主题样式"},
                        },
                },
                widget::MenuItem {.id = "sep_1", .kind = widget::MenuItemKind::separator},
                widget::MenuItem {.id = "archive", .label = "归档（只读禁用）", .disabled = true},
                widget::MenuItem {.id = "delete", .label = "删除项目", .shortcut = "Del"},
            };
        }

        auto make_check_menu_items() -> std::vector<widget::MenuItem> {
            return {
                widget::MenuItem {
                    .id = "group_view",
                    .label = "视图选项",
                    .kind = widget::MenuItemKind::label
                },
                widget::MenuItem {
                    .id = "rulers",
                    .label = "显示标尺参考线",
                    .kind = widget::MenuItemKind::checkbox,
                    .checked = true,
                },
                widget::MenuItem {
                    .id = "snap",
                    .label = "4px 网格吸附",
                    .kind = widget::MenuItemKind::checkbox,
                    .checked = true,
                },
                widget::MenuItem {
                    .id = "bounds",
                    .label = "叠加布局包围盒",
                    .kind = widget::MenuItemKind::checkbox,
                    .checked = false,
                },
            };
        }

        /// Tab 0：Tooltip / Popover / HoverCard 三种锚定浮层对照。
        auto build_anchored_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& placement_idx = ui.signal_value(0);
            auto status = lab_status_strip(
                ui,
                chrome,
                "悬停 Tooltip / HoverCard，或点击 Popover 体验窗口级 OverlayHost 锚定。",
                "overlays-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            // 1. Tooltip
            auto tooltip_trigger = ui.make<widget::Button>("悬停查看 Tooltip")
                                       .tone(theme::ButtonTone::neutral)
                                       .treatment(theme::ButtonTreatment::outlined)
                                       .build();
            auto tooltip = ui.make<widget::Tooltip>(
                                 "轻量只读提示：自动避开窗口边缘且不抢占焦点",
                                 std::move(tooltip_trigger)
            )
                               .configure([](widget::Tooltip& t) {
                                   t.set_name("overlays-tooltip");
                                   t.set_delay(0.15F);
                               })
                               .build();

            // 2. Popover（含可交互表单与程序化关闭）
            auto popover_trigger = ui.make<widget::Button>("打开 Popover 面板")
                                       .tone(theme::ButtonTone::primary)
                                       .treatment(theme::ButtonTreatment::filled)
                                       .build();
            auto popover_close_btn = ui.make<widget::Button>("完成")
                                         .tone(theme::ButtonTone::primary)
                                         .treatment(theme::ButtonTreatment::filled)
                                         .configure([](widget::Button& b) {
                                             b.set_button_size(theme::ButtonSize::small);
                                         })
                                         .build();
            auto popover_body =
                ui.padding(
                      foundation::NanInsets::all(chrome.xs),
                      ui.column()
                          .gap(chrome.md)
                          .width(272.0F)
                          .children(
                              ui.column().gap(chrome.xs).children(
                                  ui.make<widget::Label>("快速视图设置")
                                      .typography_role(theme::TypographyRole::subtitle)
                                      .color_token(theme::ColorToken::foreground),
                                  ui.make<widget::Label>(
                                        "Popover 托管于窗口浮层，外部点击或按 Esc 关闭并自动恢复焦点。"
                                  )
                                      .typography_role(theme::TypographyRole::caption)
                                      .color_token(theme::ColorToken::muted_foreground)
                                      .text_wrap(text::TextWrap::wrap)
                                      .width(widget::authoring::fill)
                              ),
                              ui.column().gap(chrome.sm).children(
                                  ui.make<widget::Switch>("启用像素对齐", true),
                                  ui.make<widget::Switch>("显示语义角色", false)
                              ),
                              popover_close_btn
                          )
                          .build()
                )
                    .build();

            auto popover =
                ui.make<widget::Popover>(std::move(popover_trigger), std::move(popover_body))
                    .configure([weak_status](widget::Popover& p) {
                        p.set_name("overlays-popover");
                        p.set_placement(widget::OverlayPlacement::bottom);
                        p.set_on_open([weak_status]() {
                            if (auto lbl = weak_status.lock()) {
                                lbl->set_text(
                                    "Popover 已打开（Tab 可在浮层内循环，Esc 关闭恢复焦点）。"
                                );
                            }
                        });
                        p.set_on_close([weak_status]() {
                            if (auto lbl = weak_status.lock()) {
                                lbl->set_text("Popover 已关闭。");
                            }
                        });
                    })
                    .build();

            std::weak_ptr<widget::Popover> weak_popover = popover;
            popover_close_btn->set_on_click([weak_popover]() {
                if (auto p = weak_popover.lock()) {
                    p->close();
                }
            });

            static constexpr std::array<widget::OverlayPlacement, 4> kPlacements {
                widget::OverlayPlacement::bottom,
                widget::OverlayPlacement::top,
                widget::OverlayPlacement::right,
                widget::OverlayPlacement::left,
            };
            ui.bind(
                popover,
                [](widget::Popover& p, const int idx) {
                    if (idx >= 0 && idx < static_cast<int>(kPlacements.size())) {
                        p.set_placement(kPlacements[idx]);
                    }
                },
                placement_idx
            );

            // 3. HoverCard（指针可移入卡片交互而不关闭）
            auto hover_trigger = ui.make<widget::Button>("悬停预览 HoverCard")
                                     .tone(theme::ButtonTone::neutral)
                                     .treatment(theme::ButtonTreatment::outlined)
                                     .build();
            auto hover_content =
                ui.padding(
                      foundation::NanInsets::all(chrome.xs),
                      ui.column()
                          .gap(chrome.md)
                          .width(312.0F)
                          .children(
                              ui.row()
                                  .gap(chrome.md)
                                  .cross_alignment(widget::LayoutAlignment::center)
                                  .children(
                                      ui.make<widget::Avatar>("Nandina"),
                                      ui.column().gap(chrome.xs).children(
                                          ui.make<widget::Label>("NandinaUI v1.0")
                                              .typography_role(theme::TypographyRole::subtitle)
                                              .color_token(theme::ColorToken::foreground),
                                          ui.make<widget::Badge>("C++26 Native")
                                      )
                                  ),
                              ui.make<widget::Label>(
                                    "与 Tooltip 不同，指针可顺畅移入 HoverCard 内部浏览详情并点击操作，不会在离开触发器时立即收起。"
                              )
                                  .typography_role(theme::TypographyRole::caption)
                                  .color_token(theme::ColorToken::muted_foreground)
                                  .text_wrap(text::TextWrap::wrap)
                                  .width(widget::authoring::fill),
                              ui.make<widget::Divider>(),
                              ui.row()
                                  .gap(chrome.sm)
                                  .cross_alignment(widget::LayoutAlignment::center)
                                  .children(
                                      ui.make<widget::Button>("卡片内可点击操作")
                                          .tone(theme::ButtonTone::primary)
                                          .treatment(theme::ButtonTreatment::outlined)
                                          .configure([](widget::Button& b) {
                                              b.set_button_size(theme::ButtonSize::small);
                                          })
                                          .on_click([weak_status]() {
                                              if (auto lbl = weak_status.lock()) {
                                                  lbl->set_text("HoverCard 内部交互按钮已触发。");
                                              }
                                          }),
                                      ui.make<widget::Label>("移出后延迟 220ms 收起")
                                          .typography_role(theme::TypographyRole::caption)
                                          .color_token(theme::ColorToken::muted_foreground)
                                  )
                          )
                          .build()
                )
                    .build();

            auto hover_card =
                ui.make<widget::HoverCard>(std::move(hover_trigger), std::move(hover_content))
                    .configure([](widget::HoverCard& hc) {
                        hc.set_name("overlays-hover-card");
                        hc.set_open_delay(0.18F);
                        hc.set_close_delay(0.22F);
                    })
                    .build();

            auto place_group = widget::ToggleGroup::create();
            place_group->set_mode(widget::ToggleGroupMode::single);
            place_group->set_allow_empty(false);
            constexpr std::array<std::string_view, 4>
                kPlaceLabels {"下方 Bottom", "上方 Top", "右侧 Right", "左侧 Left"};
            auto place_row = ui.row().gap(chrome.xs);
            for (int i = 0; i < static_cast<int>(kPlaceLabels.size()); ++i) {
                place_row.children(
                    ui.make<widget::Toggle>(std::string(kPlaceLabels[i]), place_group)
                        .treatment(theme::ButtonTreatment::outlined)
                        .on_change([&placement_idx, i](const bool on) {
                            if (on) {
                                placement_idx.set(i);
                            }
                        })
                );
            }
            place_group->select(0);

            auto stage_col =
                ui.column()
                    .gap(chrome.xl)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .children(
                        ui.wrap()
                            .gap(chrome.lg)
                            .configure([gap = chrome.md](widget::Wrap& w) { w.set_run_gap(gap); })
                            .children(
                                std::move(tooltip),
                                std::move(popover),
                                std::move(hover_card)
                            ),
                        ui.row()
                            .gap(chrome.sm)
                            .cross_alignment(widget::LayoutAlignment::center)
                            .children(lab_kicker(ui, "Popover 停靠方向："), std::move(place_row))
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "三种非模态锚定浮层（Tooltip / Popover / HoverCard）",
                        "按交互强度递增：只读提示（Tooltip）→ 可移入预览卡（HoverCard）→ 带焦点圈定的浮层面板（Popover）。",
                        lab_stage(ui, chrome, std::move(stage_col), 210.0F)
                    ),
                    status.surface,
                    lab_philosophy_note(
                        ui,
                        chrome,
                        "OverlayHost 窗口级 Portal 与防裁切定位",
                        "所有浮层内容均由窗口级 OverlayHost 承载，不会受 ScrollView / Card 裁剪限制；"
                        "靠近窗口边界时由统一锚定算法自动翻转（flip）与平移（shift）。"
                    )
                )
                .build();
        }

        /// Tab 1：DropdownMenu 动作/子菜单与多选勾选菜单。
        auto build_dropdown_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto status = lab_status_strip(
                ui,
                chrome,
                "点击展开下拉菜单；支持方向键漫游、→ 展开子菜单与多选连续勾选。",
                "overlays-dropdown-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto action_trigger = ui.make<widget::Button>("文件与导出菜单 ▾")
                                      .tone(theme::ButtonTone::primary)
                                      .treatment(theme::ButtonTreatment::filled)
                                      .build();
            auto action_menu =
                ui.make<widget::DropdownMenu>(std::move(action_trigger), make_action_menu_items())
                    .configure([weak_status](widget::DropdownMenu& m) {
                        m.set_name("overlays-dropdown-action");
                        m.set_on_select([weak_status](const std::string_view id) {
                            if (auto lbl = weak_status.lock()) {
                                lbl->set_text("DropdownMenu 触发动作：" + std::string(id));
                            }
                        });
                    })
                    .build();

            auto check_trigger = ui.make<widget::Button>("视图勾选菜单（多选） ▾")
                                     .tone(theme::ButtonTone::neutral)
                                     .treatment(theme::ButtonTreatment::outlined)
                                     .build();
            auto check_menu =
                ui.make<widget::DropdownMenu>(std::move(check_trigger), make_check_menu_items())
                    .configure([](widget::DropdownMenu& m) {
                        m.set_name("overlays-dropdown-check");
                        m.set_selection_mode(widget::MenuSelectionMode::multiple);
                    })
                    .build();
            std::weak_ptr<widget::DropdownMenu> weak_check = check_menu;
            check_menu->set_on_select([weak_check, weak_status](const std::string_view id) {
                if (auto m = weak_check.lock()) {
                    if (auto lbl = weak_status.lock()) {
                        const auto ids = m->checked_ids();
                        std::string joined;
                        for (std::size_t i = 0; i < ids.size(); ++i) {
                            if (i > 0) {
                                joined += ", ";
                            }
                            joined += ids[i];
                        }
                        lbl->set_text(
                            "勾选切换：" + std::string(id) + " · 当前已勾选：[" + joined + "]"
                        );
                    }
                }
            });

            auto stage_row = ui.row()
                                 .gap(chrome.lg)
                                 .cross_alignment(widget::LayoutAlignment::center)
                                 .children(std::move(action_menu), std::move(check_menu));

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "下拉菜单（DropdownMenu）",
                        "基于共享 MenuItem 模型：动作项激活后关闭整棵菜单，勾选/单选项原地切换并保持面板打开。",
                        lab_stage(ui, chrome, std::move(stage_row), 180.0F)
                    ),
                    status.surface
                )
                .build();
        }

        /// Tab 2：ContextMenu 右键菜单与禁用态。
        auto build_context_menu_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& disabled_sig = ui.signal_value(false);
            auto status = lab_status_strip(
                ui,
                chrome,
                "在下方目标画布点击鼠标右键（或按 Shift+F10 / Menu 键）唤出菜单。",
                "overlays-context-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto canvas_target =
                ui.surface()
                    .width(widget::authoring::fill)
                    .height(196.0F)
                    .configure([chrome](widget::Surface& box) {
                        box.set_padding(foundation::NanInsets::all(chrome.xl));
                        box.set_box_style(
                            theme::BoxStyle {
                                .fill = theme::ThemeColor::token(theme::ColorToken::card),
                                .border = theme::ThemeColor::token(theme::ColorToken::border),
                                .border_width =
                                    theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                                .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_lg),
                            }
                        );
                    })
                    .child(ui.center(
                        ui.column()
                            .gap(chrome.xs)
                            .cross_alignment(widget::LayoutAlignment::center)
                            .children(
                                ui.make<widget::Label>("右键目标画布区域")
                                    .typography_role(theme::TypographyRole::subtitle)
                                    .color_token(theme::ColorToken::foreground),
                                ui.make<widget::Label>(
                                      "在此区域内点击鼠标右键，或使用下方按钮在中心位置打开"
                                )
                                    .typography_role(theme::TypographyRole::caption)
                                    .color_token(theme::ColorToken::muted_foreground)
                            )
                            .build()
                    ))
                    .build();

            auto ctx_menu = ui.make<widget::ContextMenu>(canvas_target, make_action_menu_items())
                                .width(widget::authoring::fill)
                                .on_select([weak_status](const std::string_view id) {
                                    if (auto lbl = weak_status.lock()) {
                                        lbl->set_text("ContextMenu 触发：" + std::string(id));
                                    }
                                })
                                .configure([](widget::ContextMenu& cm) {
                                    cm.set_name("overlays-context-menu");
                                })
                                .build();
            ui.bind(ctx_menu, &widget::ContextMenu::set_disabled, disabled_sig);

            std::weak_ptr<widget::ContextMenu> weak_cm = ctx_menu;
            std::weak_ptr<widget::Surface> weak_target = canvas_target;
            auto controls =
                ui.row()
                    .gap(chrome.lg)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .children(
                        ui.make<widget::Button>("在画布中心程序化打开")
                            .tone(theme::ButtonTone::neutral)
                            .treatment(theme::ButtonTreatment::outlined)
                            .configure([](widget::Button& b) {
                                b.set_button_size(theme::ButtonSize::small);
                            })
                            .on_click([weak_cm, weak_target]() {
                                if (auto cm = weak_cm.lock()) {
                                    if (auto target = weak_target.lock()) {
                                        const auto rect = target->global_bounds();
                                        cm->open_at(
                                            foundation::NanPoint(
                                                rect.get_left() + rect.get_width() * 0.5F,
                                                rect.get_top() + rect.get_height() * 0.5F
                                            )
                                        );
                                    }
                                }
                            }),
                        ui.make<widget::Switch>("禁用右键菜单（disabled）", false)
                            .configure([](widget::Switch& s) {
                                s.set_name("overlays-ctx-disabled");
                            })
                            .on_change([&disabled_sig](const bool on) { disabled_sig.set(on); })
                    );

            return ui.column()
                .gap(chrome.lg)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "上下文右键菜单（ContextMenu）",
                        "完全组合复用 DropdownMenu（递归子菜单、滚动上限、键盘导航与 disabled 透传）。",
                        std::move(ctx_menu)
                    ),
                    std::move(controls),
                    status.surface
                )
                .build();
        }
    } // namespace

    auto OverlaysPage::build(app::PageContext& context) -> widget::View {
        const auto& ui = context.ui();
        const auto chrome = make_lab_chrome(ui);
        constexpr std::array<std::string_view, 5> kTags {
            "Tooltip",
            "Popover",
            "HoverCard",
            "DropdownMenu",
            "ContextMenu",
        };

        auto& active_tab = ui.signal_value(0);
        auto tabs = ui.make<widget::Tabs>(std::vector<std::string> {
                                              "提示与浮层",
                                              "下拉菜单 DropdownMenu",
                                              "右键菜单 ContextMenu",
                                          })
                        .width(widget::authoring::fill)
                        .configure([&active_tab](widget::Tabs& t) {
                            t.set_name("overlays-tabs");
                            t.set_selected_index(0);
                            t.set_on_change([&active_tab](const int idx) { active_tab.set(idx); });
                        });

        auto& is_t0 = ui.computed([&active_tab]() { return active_tab.get() == 0; });
        auto& is_t1 = ui.computed([&active_tab]() { return active_tab.get() == 1; });
        auto& is_t2 = ui.computed([&active_tab]() { return active_tab.get() == 2; });

        auto panels = lab_panel_host(
            ui,
            ui.when(
                  is_t0,
                  [chrome](widget::BuildContext b) { return build_anchored_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(
                  is_t1,
                  [chrome](widget::BuildContext b) { return build_dropdown_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(is_t2, [chrome](widget::BuildContext b) {
                  return build_context_menu_panel(b, chrome);
              }).width(widget::authoring::fill)
        );

        return lab_page_shell(
            ui,
            chrome,
            lab_page_header(
                ui,
                chrome,
                "弹层与菜单",
                "Overlays",
                "锚定提示、悬停预览、非模态浮层以及共享 MenuItem 模型的下拉/右键菜单。",
                kTags
            ),
            std::move(tabs),
            std::move(panels)
        );
    }
} // namespace nandina::showcase
