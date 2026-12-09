/// showcase/pages/v2/dialogs_page.cpp — Stage 2 对话框与面板组件实验室。
///
/// 覆盖 4 个公开组件：Dialog / AlertDialog / Sheet / CommandPalette。
/// 切换方式：胶囊分段 ToggleGroup（模态对话框 / 贴边抽屉 Sheet / 命令面板）+ 页内自然滚动。

#include "lab_pages.hpp"

#include "../../components/lab_chrome.hpp"

#include <nandina/widget/alert_dialog.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/command_palette.hpp>
#include <nandina/widget/dialog.hpp>
#include <nandina/widget/menu_item.hpp>
#include <nandina/widget/sheet.hpp>
#include <nandina/widget/slider.hpp>
#include <nandina/widget/switch.hpp>
#include <nandina/widget/text_field.hpp>
#include <nandina/widget/toggle.hpp>
#include <nandina/widget/toggle_group.hpp>

#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nandina::showcase
{
    namespace
    {
        auto make_palette_commands() -> std::vector<widget::MenuItem> {
            return {
                widget::MenuItem {
                    .id = "grp_nav",
                    .label = "导航跳转",
                    .kind = widget::MenuItemKind::label
                },
                widget::MenuItem {
                    .id = "goto_actions",
                    .label = "打开 动作与切换（Actions）",
                    .shortcut = "G A"
                },
                widget::MenuItem {
                    .id = "goto_inputs",
                    .label = "打开 表单输入（Inputs）",
                    .shortcut = "G I"
                },
                widget::MenuItem {
                    .id = "goto_data",
                    .label = "打开 数据视图（Data Views）",
                    .shortcut = "G D"
                },
                widget::MenuItem {.id = "sep_cmd", .kind = widget::MenuItemKind::separator},
                widget::MenuItem {
                    .id = "grp_tools",
                    .label = "实验室开关",
                    .kind = widget::MenuItemKind::label
                },
                widget::MenuItem {
                    .id = "toggle_grid",
                    .label = "显示 4px 对齐网格",
                    .kind = widget::MenuItemKind::checkbox,
                    .checked = true,
                },
                widget::MenuItem {
                    .id = "toggle_fps",
                    .label = "显示帧耗时统计",
                    .kind = widget::MenuItemKind::checkbox,
                    .checked = false,
                },
                widget::MenuItem {
                    .id = "export_disabled",
                    .label = "发布正式版（权限不足）",
                    .disabled = true
                },
            };
        }

        /// 视图 0：Dialog（可关闭模态）与 AlertDialog（强确认断言模态）。
        auto build_modal_dialogs_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto status = lab_status_strip(
                ui,
                chrome,
                "点击上方按钮呼出真实模态浮层；关闭后焦点自动归还触发按钮。",
                "dialogs-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            // 1. 普通 Dialog
            auto name_input = ui.make<widget::TextField>("NandinaUI-v1", "输入配置名称…")
                                  .width(widget::authoring::fill)
                                  .build();
            auto dialog_content =
                ui.column()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .children(
                        ui.make<widget::Label>(
                              "普通 Dialog 支持遮罩点击、Esc 关闭、Tab 焦点圈定以及关闭后焦点恢复。"
                        )
                            .typography_role(theme::TypographyRole::body)
                            .color_token(theme::ColorToken::muted_foreground)
                            .text_wrap(text::TextWrap::wrap)
                            .width(widget::authoring::fill),
                        ui.column()
                            .gap(chrome.xs)
                            .width(widget::authoring::fill)
                            .children(lab_kicker(ui, "快照配置名称"), name_input),
                        ui.make<widget::Switch>("保存前运行对比度检查", true)
                    )
                    .build();

            auto cancel_btn = ui.make<widget::Button>("取消")
                                  .tone(theme::ButtonTone::neutral)
                                  .treatment(theme::ButtonTreatment::outlined)
                                  .build();
            auto save_btn = ui.make<widget::Button>("保存配置")
                                .tone(theme::ButtonTone::primary)
                                .treatment(theme::ButtonTreatment::filled)
                                .build();
            auto dialog_footer = ui.row().gap(chrome.sm).children(cancel_btn, save_btn).build();

            auto dialog = ui.make<widget::Dialog>("编辑工作区配置", std::move(dialog_content))
                              .configure([dialog_footer, weak_status](widget::Dialog& d) {
                                  d.set_name("dialogs-standard");
                                  d.set_footer(dialog_footer);
                                  d.set_on_close([weak_status]() {
                                      if (auto lbl = weak_status.lock()) {
                                          lbl->set_text("Dialog 已关闭，焦点已归还至触发按钮。");
                                      }
                                  });
                              })
                              .build();

            std::weak_ptr<widget::Dialog> weak_dialog = dialog;
            std::weak_ptr<widget::TextField> weak_input = name_input;
            cancel_btn->set_on_click([weak_dialog]() {
                if (auto d = weak_dialog.lock()) {
                    d->close();
                }
            });
            save_btn->set_on_click([weak_dialog, weak_input, weak_status]() {
                if (auto lbl = weak_status.lock()) {
                    std::string val = "默认";
                    if (auto inp = weak_input.lock()) {
                        val = std::string(inp->value());
                    }
                    lbl->set_text("Dialog 已保存配置：" + val);
                }
                if (auto d = weak_dialog.lock()) {
                    d->close();
                }
            });

            // 2. AlertDialog（强制二选一，不可外部/Esc 关闭）
            auto alert_dialog =
                ui.make<widget::AlertDialog>(
                      "清空本地缓存基线？",
                      "此操作会移除尚未提交的临时候选截图，且无法撤销。AlertDialog 固定禁用 Esc "
                      "与遮罩关闭，要求用户显式做出决定。"
                )
                    .configure([weak_status](widget::AlertDialog& ad) {
                        ad.set_name("dialogs-alert");
                        ad.set_cancel_text("保留文件");
                        ad.set_confirm_text("确认清空");
                        ad.set_confirm_tone(theme::ButtonTone::danger);
                        ad.set_on_confirm([weak_status]() {
                            if (auto lbl = weak_status.lock()) {
                                lbl->set_text("AlertDialog 结果：用户点击了“确认清空”。");
                            }
                        });
                        ad.set_on_cancel([weak_status]() {
                            if (auto lbl = weak_status.lock()) {
                                lbl->set_text("AlertDialog 结果：用户点击了“保留文件”。");
                            }
                        });
                    })
                    .build();
            std::weak_ptr<widget::AlertDialog> weak_alert = alert_dialog;

            auto standard_card = lab_card(
                ui,
                chrome,
                "标准对话框（Dialog）",
                "提供 header / content / footer 三个命名槽位；支持遮罩点击与 Escape 快速关闭。",
                ui.column()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .children(
                        ui.make<widget::Button>("打开配置对话框")
                            .tone(theme::ButtonTone::primary)
                            .treatment(theme::ButtonTreatment::filled)
                            .configure([](widget::Button& b) {
                                b.set_name("dialogs-open-standard");
                            })
                            .on_click([weak_dialog]() {
                                if (auto d = weak_dialog.lock()) {
                                    d->open();
                                }
                            }),
                        dialog
                    )
            );

            auto alert_card = lab_card(
                ui,
                chrome,
                "强确认断言框（AlertDialog）",
                "语义暴露 role=alertdialog，结构上强制提供说明与确认动作，屏蔽外部点击与 Esc。",
                ui.column()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .children(
                        ui.make<widget::Button>("触发破坏性确认")
                            .tone(theme::ButtonTone::danger)
                            .treatment(theme::ButtonTreatment::filled)
                            .configure([](widget::Button& b) { b.set_name("dialogs-open-alert"); })
                            .on_click([weak_alert]() {
                                if (auto ad = weak_alert.lock()) {
                                    ad->open();
                                }
                            }),
                        alert_dialog
                    )
            );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_grid_row(ui, chrome, std::move(standard_card), std::move(alert_card)),
                    status.surface,
                    lab_philosophy_note(
                        ui,
                        chrome,
                        "FocusScope 焦点圈定与闭环归还",
                        "所有模态组件（Dialog / AlertDialog / Sheet / CommandPalette）共用同一套 "
                        "DismissLayer + FocusScope：打开时将 Tab 限制在面板内部，关闭时自动把焦点"
                        "（含键盘焦点环模态）归还给触发按钮。"
                    )
                )
                .build();
        }

        /// 视图 1：Sheet 四边停靠抽屉。
        auto build_sheet_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& side_idx = ui.signal_value(0);
            auto& extent_sig = ui.signal_value(360.0F);
            auto status = lab_status_strip(
                ui,
                chrome,
                "选择停靠方向与主轴厚度后展开 Sheet，按 Esc 或遮罩关闭。",
                "dialogs-sheet-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto close_btn = ui.make<widget::Button>("关闭抽屉")
                                 .tone(theme::ButtonTone::primary)
                                 .treatment(theme::ButtonTreatment::filled)
                                 .build();
            auto sheet_body =
                ui.column()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .children(
                        ui.make<widget::Label>(
                              "Sheet 复用 DialogRecipe，左右停靠铺满视口高度、上下停靠铺满视口宽度，"
                              "footer 始终固定在底部。"
                        )
                            .typography_role(theme::TypographyRole::body)
                            .color_token(theme::ColorToken::muted_foreground)
                            .text_wrap(text::TextWrap::wrap)
                            .width(widget::authoring::fill),
                        ui.make<widget::TextField>("inspector-panel", "抽屉内输入焦点测试…")
                            .width(widget::authoring::fill),
                        ui.make<widget::Switch>("锁定抽屉边界", true)
                    )
                    .build();

            auto sheet = ui.make<widget::Sheet>("检视器抽屉", std::move(sheet_body))
                             .configure([close_btn, weak_status](widget::Sheet& s) {
                                 s.set_name("dialogs-sheet");
                                 s.set_description("贴边模态抽屉，适合侧边详情编辑与筛选面板。");
                                 s.set_extent(360.0F);
                                 s.set_footer(close_btn);
                                 s.set_on_close([weak_status]() {
                                     if (auto lbl = weak_status.lock()) {
                                         lbl->set_text("Sheet 抽屉已关闭。");
                                     }
                                 });
                             })
                             .build();

            std::weak_ptr<widget::Sheet> weak_sheet = sheet;
            close_btn->set_on_click([weak_sheet]() {
                if (auto s = weak_sheet.lock()) {
                    s->close();
                }
            });

            static constexpr std::array<widget::SheetSide, 4> kSides {
                widget::SheetSide::right,
                widget::SheetSide::left,
                widget::SheetSide::top,
                widget::SheetSide::bottom,
            };
            ui.bind(
                sheet,
                [](widget::Sheet& s, const int idx) {
                    if (idx >= 0 && idx < static_cast<int>(kSides.size())) {
                        s.set_side(kSides[idx]);
                    }
                },
                side_idx
            );
            ui.bind(sheet, &widget::Sheet::set_extent, extent_sig);

            auto side_group = widget::ToggleGroup::create();
            side_group->set_mode(widget::ToggleGroupMode::single);
            side_group->set_allow_empty(false);
            constexpr std::array<std::string_view, 4> kSideLabels {
                "右侧 Right",
                "左侧 Left",
                "顶部 Top",
                "底部 Bottom",
            };
            auto side_row = ui.row().gap(chrome.xs);
            for (int i = 0; i < static_cast<int>(kSideLabels.size()); ++i) {
                side_row.children(ui.make<widget::Toggle>(std::string(kSideLabels[i]), side_group)
                                      .treatment(theme::ButtonTreatment::outlined)
                                      .on_change([&side_idx, i](const bool on) {
                                          if (on) {
                                              side_idx.set(i);
                                          }
                                      }));
            }
            side_group->select(0);

            auto stage_col =
                ui.column()
                    .gap(chrome.lg)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .width(widget::authoring::fill)
                    .children(
                        std::move(side_row),
                        ui.column().gap(chrome.xs).width(360.0F).children(
                            lab_kicker(ui, "主轴厚度（260px – 480px）"),
                            ui.make<widget::Slider>("抽屉厚度", 360.0F, 260.0F, 480.0F, 20.0F)
                                .width(widget::authoring::fill)
                                .configure([&extent_sig](widget::Slider& s) {
                                    s.set_show_value_label(true);
                                    s.set_on_change([&extent_sig](const float v) {
                                        extent_sig.set(std::round(v));
                                    });
                                })
                        ),
                        ui.make<widget::Button>("展开贴边抽屉（Sheet）")
                            .tone(theme::ButtonTone::primary)
                            .treatment(theme::ButtonTreatment::filled)
                            .configure([](widget::Button& b) { b.set_name("dialogs-open-sheet"); })
                            .on_click([weak_sheet, weak_status]() {
                                if (auto s = weak_sheet.lock()) {
                                    s->open();
                                    if (auto lbl = weak_status.lock()) {
                                        lbl->set_text("Sheet 抽屉已展开。");
                                    }
                                }
                            }),
                        sheet
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "贴边模态抽屉（Sheet）",
                        "支持四向停靠（right / left / top / bottom）与显式主轴厚度，适合详情与筛选工作流。",
                        lab_stage(ui, chrome, std::move(stage_col), 220.0F)
                    ),
                    status.surface
                )
                .build();
        }

        /// 视图 2：CommandPalette 命令启动器。
        auto build_command_palette_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto status = lab_status_strip(
                ui,
                chrome,
                "点击打开命令面板；直接输入关键字过滤，↑/↓ 切换高亮，Enter 执行。",
                "dialogs-palette-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto palette =
                ui.make<widget::CommandPalette>(
                      make_palette_commands(),
                      "输入命令关键词（例如：网格 / Actions / 帧耗时）…"
                )
                    .configure([weak_status](widget::CommandPalette& cp) {
                        cp.set_name("dialogs-command-palette");
                        cp.set_selection_mode(widget::MenuSelectionMode::multiple);
                        cp.set_on_select([weak_status](const std::string_view id) {
                            if (auto lbl = weak_status.lock()) {
                                lbl->set_text("CommandPalette 执行命令：" + std::string(id));
                            }
                        });
                    })
                    .build();
            std::weak_ptr<widget::CommandPalette> weak_palette = palette;

            auto stage_col =
                ui.column()
                    .gap(chrome.md)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .children(
                        ui.make<widget::Button>("打开命令面板（Ctrl+K 样式）")
                            .tone(theme::ButtonTone::primary)
                            .treatment(theme::ButtonTreatment::filled)
                            .configure([](widget::Button& b) {
                                b.set_name("dialogs-open-palette");
                            })
                            .on_click([weak_palette]() {
                                if (auto cp = weak_palette.lock()) {
                                    cp->open();
                                }
                            }),
                        lab_kicker(
                            ui,
                            "焦点始终留在查询框内，过滤后保留有效分组标题，空分组自动隐藏。"
                        ),
                        palette
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "命令面板（CommandPalette）",
                        "共享菜单族 MenuItem 模型与模态浮层设施，兼顾快速检索、分组结构与勾选命令。",
                        lab_stage(ui, chrome, std::move(stage_col), 184.0F)
                    ),
                    status.surface
                )
                .build();
        }
    } // namespace

    auto DialogsPage::build(app::PageContext& context) -> widget::View {
        const auto& ui = context.ui();
        const auto chrome = make_lab_chrome(ui);
        constexpr std::array<std::string_view, 4> kTags {
            "Dialog",
            "AlertDialog",
            "Sheet",
            "CommandPalette",
        };

        auto& active_mode = ui.signal_value(0);
        auto mode_group = widget::ToggleGroup::create();
        mode_group->set_mode(widget::ToggleGroupMode::single);
        mode_group->set_allow_empty(false);
        constexpr std::array<std::string_view, 3> kModes {
            "模态对话框",
            "贴边抽屉 Sheet",
            "命令面板 CommandPalette",
        };
        auto mode_bar = ui.row().gap(chrome.xs);
        for (int i = 0; i < static_cast<int>(kModes.size()); ++i) {
            mode_bar.children(ui.make<widget::Toggle>(std::string(kModes[i]), mode_group)
                                  .treatment(theme::ButtonTreatment::outlined)
                                  .configure([i](widget::Toggle& t) {
                                      t.set_name("dialogs-mode-" + std::to_string(i));
                                  })
                                  .on_change([&active_mode, i](const bool on) {
                                      if (on) {
                                          active_mode.set(i);
                                      }
                                  }));
        }
        mode_group->select(0);

        auto& is_m0 = ui.computed([&active_mode]() { return active_mode.get() == 0; });
        auto& is_m1 = ui.computed([&active_mode]() { return active_mode.get() == 1; });
        auto& is_m2 = ui.computed([&active_mode]() { return active_mode.get() == 2; });

        auto panels = lab_panel_host(
            ui,
            ui.when(
                  is_m0,
                  [chrome](widget::BuildContext b) { return build_modal_dialogs_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(
                  is_m1,
                  [chrome](widget::BuildContext b) { return build_sheet_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(is_m2, [chrome](widget::BuildContext b) {
                  return build_command_palette_panel(b, chrome);
              }).width(widget::authoring::fill)
        );

        return lab_page_shell(
            ui,
            chrome,
            lab_page_header(
                ui,
                chrome,
                "对话框与面板",
                "Dialogs & Sheets",
                "居中模态、强确认断言框、四向贴边抽屉与键盘优先的命令启动器。",
                kTags
            ),
            std::move(mode_bar),
            std::move(panels)
        );
    }
} // namespace nandina::showcase
