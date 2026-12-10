/// showcase/pages/v2/interaction_page.cpp — Stage 2 交互与焦点系统实验室。
///
/// 覆盖公开组件：PointerArea / GestureArea，以及真实键盘焦点、Tab 顺序、禁用屏蔽与语义树抽样。
/// 切换方式：胶囊分段切换条（指针与手势 | 键盘焦点顺序 | 语义树抽样）。

#include "lab_pages.hpp"

#include "../../components/lab_chrome.hpp"

#include <nandina/scene/scene_tree.hpp>
#include <nandina/semantics/semantics.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/checkbox.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/gesture_area.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/pointer_area.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/switch.hpp>
#include <nandina/widget/text_field.hpp>
#include <nandina/widget/toggle.hpp>
#include <nandina/widget/toggle_group.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nandina::showcase
{
    namespace
    {
        auto count_semantics_nodes(const std::vector<semantics::Node>& nodes) -> std::size_t {
            std::size_t total = 0;
            for (const auto& node: nodes) {
                ++total;
                total += count_semantics_nodes(node.children);
            }
            return total;
        }

        /// 视图 0：PointerArea 与 GestureArea 真实指针/手势交互实验。
        auto build_pointer_gesture_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& pointer_state = ui.signal_value(std::string("等待指针进入"));
            auto& pointer_downs = ui.signal_value(0);
            auto& gesture_state = ui.signal_value(std::string("等待单击 / 双击 / 长按 / 拖拽"));
            auto& gesture_clicks = ui.signal_value(0);
            auto& gesture_drags = ui.signal_value(0);

            auto status = lab_status_strip(
                ui,
                chrome,
                "在左侧区域移动/按下鼠标测试 PointerArea；在右侧区域单击、双击、长按或拖拽测试 GestureArea。",
                "interaction-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            // 1. PointerArea 传感区
            auto ptr_readout = ui.make<widget::Label>(pointer_state.get())
                                   .typography_role(theme::TypographyRole::label)
                                   .color_token(theme::ColorToken::foreground)
                                   .build();
            ui.bind(ptr_readout, &widget::Label::set_text, pointer_state);

            auto ptr_count_lbl = ui.make<widget::Label>("按下次数：0")
                                     .typography_role(theme::TypographyRole::caption)
                                     .color_token(theme::ColorToken::muted_foreground)
                                     .build();
            ui.bind(
                ptr_count_lbl,
                [](widget::Label& l, const int n) { l.set_text("按下次数：" + std::to_string(n)); },
                pointer_downs
            );

            auto pointer_pad =
                ui.surface()
                    .width(widget::authoring::fill)
                    .min_height(164.0F)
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
                    .child(ui.center(ui.column()
                                         .gap(chrome.xs)
                                         .cross_alignment(widget::LayoutAlignment::center)
                                         .children(
                                             ui.make<widget::Badge>("PointerArea"),
                                             std::move(ptr_readout),
                                             std::move(ptr_count_lbl)
                                         )
                                         .build()))
                    .build();

            auto pointer_area = widget::PointerArea::create();
            pointer_area->set_name("interaction-pointer-area");
            pointer_area->set_width(scene::fill);
            pointer_area->set_child(std::move(pointer_pad));
            pointer_area->set_on_pointer_enter([&pointer_state,
                                                weak_status](const scene::MouseEnterEvent&) {
                pointer_state.set("指针已进入（Hover）");
                if (auto lbl = weak_status.lock()) {
                    lbl->set_text("PointerArea: pointer_enter");
                }
            });
            pointer_area->set_on_pointer_leave([&pointer_state](const scene::MouseLeaveEvent&) {
                pointer_state.set("指针已离开");
            });
            pointer_area->set_on_pointer_down(
                [&pointer_state, &pointer_downs, weak_status](const scene::MouseButtonEvent& ev) {
                    const int next = pointer_downs.get() + 1;
                    pointer_downs.set(next);
                    const auto pos = ev.screen_pos();
                    const std::string text = "按下 @ ("
                        + std::to_string(static_cast<int>(std::round(pos.get_x()))) + ", "
                        + std::to_string(static_cast<int>(std::round(pos.get_y()))) + ")";
                    pointer_state.set(text);
                    if (auto lbl = weak_status.lock()) {
                        lbl->set_text("PointerArea: pointer_down #" + std::to_string(next));
                    }
                }
            );
            pointer_area->set_on_pointer_up([&pointer_state](const scene::MouseButtonEvent&) {
                pointer_state.set("已抬起（pointer_up）");
            });

            // 2. GestureArea 手势识别区
            auto gest_readout = ui.make<widget::Label>(gesture_state.get())
                                    .typography_role(theme::TypographyRole::label)
                                    .color_token(theme::ColorToken::foreground)
                                    .build();
            ui.bind(gest_readout, &widget::Label::set_text, gesture_state);

            auto gest_stats_lbl = ui.make<widget::Label>("单击 0 · 拖拽 0")
                                      .typography_role(theme::TypographyRole::caption)
                                      .color_token(theme::ColorToken::muted_foreground)
                                      .build();
            auto& gest_summary = ui.computed([&gesture_clicks, &gesture_drags]() {
                return "单击 " + std::to_string(gesture_clicks.get()) + " · 拖拽 "
                    + std::to_string(gesture_drags.get());
            });
            ui.bind(gest_stats_lbl, &widget::Label::set_text, gest_summary);

            auto gesture_pad =
                ui.surface()
                    .width(widget::authoring::fill)
                    .min_height(164.0F)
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
                    .child(ui.center(ui.column()
                                         .gap(chrome.xs)
                                         .cross_alignment(widget::LayoutAlignment::center)
                                         .children(
                                             ui.make<widget::Badge>("GestureArea"),
                                             std::move(gest_readout),
                                             std::move(gest_stats_lbl)
                                         )
                                         .build()))
                    .build();

            auto gesture_area = widget::GestureArea::create();
            gesture_area->set_name("interaction-gesture-area");
            gesture_area->set_width(scene::fill);
            gesture_area->set_child(std::move(gesture_pad));
            gesture_area->set_on_click(
                [&gesture_state, &gesture_clicks, weak_status](const scene::MouseButtonEvent&) {
                    gesture_clicks.set(gesture_clicks.get() + 1);
                    gesture_state.set("识别：单击（click）");
                    if (auto lbl = weak_status.lock()) {
                        lbl->set_text("GestureArea: click");
                    }
                }
            );
            gesture_area->set_on_double_click([&gesture_state,
                                               weak_status](const scene::MouseButtonEvent&) {
                gesture_state.set("识别：双击（double_click）");
                if (auto lbl = weak_status.lock()) {
                    lbl->set_text("GestureArea: double_click");
                }
            });
            gesture_area->set_on_long_press([&gesture_state,
                                             weak_status](const scene::MouseButtonEvent&) {
                gesture_state.set("识别：长按（long_press）");
                if (auto lbl = weak_status.lock()) {
                    lbl->set_text("GestureArea: long_press");
                }
            });
            gesture_area->set_on_drag_start(
                [&gesture_state, &gesture_drags, weak_status](const scene::MouseButtonEvent&) {
                    gesture_drags.set(gesture_drags.get() + 1);
                    gesture_state.set("识别：拖拽进行中…");
                    if (auto lbl = weak_status.lock()) {
                        lbl->set_text("GestureArea: drag_start");
                    }
                }
            );
            gesture_area->set_on_drag_end([&gesture_state,
                                           weak_status](const scene::MouseButtonEvent&) {
                gesture_state.set("识别：拖拽结束（drag_end）");
                if (auto lbl = weak_status.lock()) {
                    lbl->set_text("GestureArea: drag_end");
                }
            });

            auto stage = lab_stage(
                ui,
                chrome,
                lab_grid_row(ui, chrome, std::move(pointer_area), std::move(gesture_area)),
                192.0F
            );

            return ui.column()
                .gap(chrome.lg)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "原始指针区与手势识别区（PointerArea / GestureArea）",
                        "两个装饰器均透传子控件布局约束，不破坏外层 Flex / Expanded 测量。",
                        std::move(stage)
                    ),
                    std::move(status.surface),
                    lab_philosophy_note(
                        ui,
                        chrome,
                        "分层输入捕获而非强制重写控件",
                        "PointerArea 在 capture 阶段监听原始 enter/leave/down/move/up；"
                        "GestureArea 在其之上叠加确定性计时状态机（不读墙钟，由 on_process(dt) 驱动），"
                        "使单击、双击、长按与拖拽均可单元测试与确定性回放。"
                    )
                )
                .build();
        }

        /// 视图 1：键盘 Tab 顺序、焦点环可见性与禁用节点自动跳过。
        auto build_focus_order_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& disable_middle = ui.signal_value(true);
            auto status = lab_status_strip(
                ui,
                chrome,
                "按 Tab / Shift+Tab 依次穿越下方 4 个控件，观察焦点环显隐与禁用项自动跳过。",
                "interaction-focus-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto step1_btn =
                ui.make<widget::Button>("① 起始操作按钮")
                    .tone(theme::ButtonTone::primary)
                    .treatment(theme::ButtonTreatment::outlined)
                    .configure([](widget::Button& b) { b.set_name("interaction-focus-1"); })
                    .on_click([weak_status]() {
                        if (auto lbl = weak_status.lock()) {
                            lbl->set_text("焦点链 ①：Button 已激活。");
                        }
                    })
                    .build();

            auto step2_field =
                ui.make<widget::TextField>(std::string(""), std::string("可聚焦输入框"))
                    .width(200.0F)
                    .configure([](widget::TextField& f) { f.set_name("interaction-focus-2"); })
                    .build();

            auto step3_check =
                ui.make<widget::Checkbox>("③ 可禁用复选框（禁用时 Tab 自动跳过）", true)
                    .configure([](widget::Checkbox& c) { c.set_name("interaction-focus-3"); })
                    .build();
            ui.bind(step3_check, &widget::Checkbox::set_disabled, disable_middle);

            auto step4_toggle =
                ui.make<widget::Toggle>("④ 终点切换项")
                    .treatment(theme::ButtonTreatment::outlined)
                    .configure([](widget::Toggle& t) { t.set_name("interaction-focus-4"); })
                    .build();

            std::weak_ptr<widget::Button> weak_step1 = step1_btn;
            auto focus_first_btn =
                ui.make<widget::Button>("程序化聚焦 ①")
                    .tone(theme::ButtonTone::neutral)
                    .treatment(theme::ButtonTreatment::ghost)
                    .configure([](widget::Button& b) {
                        b.set_name("interaction-focus-trigger");
                        b.set_button_size(theme::ButtonSize::small);
                    })
                    .on_click([weak_step1, weak_status]() {
                        if (auto btn = weak_step1.lock()) {
                            if (auto* tree = btn->get_tree(); tree != nullptr) {
                                tree->set_focus(btn.get());
                                if (auto lbl = weak_status.lock()) {
                                    lbl->set_text("已通过 NanSceneTree::set_focus() 聚焦至 ①。");
                                }
                            }
                        }
                    });

            auto controls_row =
                ui.wrap()
                    .gap(chrome.md)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .configure([gap = chrome.sm](widget::Wrap& w) { w.set_run_gap(gap); })
                    .children(
                        ui.make<widget::Switch>("禁用 ③ 复选框（测试 Tab 跳过）", true)
                            .configure([](widget::Switch& s) {
                                s.set_name("interaction-focus-disable-switch");
                            })
                            .on_change([&disable_middle](const bool on) {
                                disable_middle.set(on);
                            }),
                        std::move(focus_first_btn)
                    );

            auto chain_row =
                ui.wrap()
                    .gap(chrome.md)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .configure([gap = chrome.md](widget::Wrap& w) { w.set_run_gap(gap); })
                    .children(
                        std::move(step1_btn),
                        std::move(step2_field),
                        std::move(step3_check),
                        std::move(step4_toggle)
                    );

            auto stage = lab_stage(
                ui,
                chrome,
                ui.column()
                    .gap(chrome.lg)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .children(std::move(chain_row), std::move(controls_row))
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
                        "真实键盘焦点顺序与禁用隔离",
                        "不伪造假聚焦视觉态：仅在真实键盘 Tab 导航或显式聚焦时呈现主题 focus ring。",
                        std::move(stage)
                    ),
                    std::move(status.surface)
                )
                .build();
        }

        /// 视图 2：v1.0 冻结的语义角色表与实时语义树抽样器。
        auto build_semantics_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto status = lab_status_strip(
                ui,
                chrome,
                "点击下方按钮实时遍历当前窗口 NanSceneTree::semantics_tree() 并输出节点计数与焦点信息。",
                "interaction-semantics-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto sample_btn = ui.make<widget::Button>("采样当前场景语义树")
                                  .tone(theme::ButtonTone::primary)
                                  .treatment(theme::ButtonTreatment::filled)
                                  .configure([](widget::Button& b) {
                                      b.set_name("interaction-semantics-sample");
                                  })
                                  .build();
            std::weak_ptr<widget::Button> weak_btn = sample_btn;
            sample_btn->set_on_click([weak_btn, weak_status]() {
                if (auto btn = weak_btn.lock()) {
                    if (auto* tree = btn->get_tree(); tree != nullptr) {
                        (void)tree->update_semantics();
                        const auto& sem = tree->semantics_tree();
                        const auto count = count_semantics_nodes(sem.roots);
                        std::string msg = "语义树修订 #" + std::to_string(sem.revision)
                            + " · 节点总数 " + std::to_string(count);
                        if (auto* focused = tree->focused_node(); focused != nullptr) {
                            if (const auto* node = sem.find(focused->semantics_id());
                                node != nullptr)
                            {
                                msg += " · 当前焦点 role="
                                    + std::string(semantics::role_name(node->properties.role));
                                if (!node->properties.label.empty()) {
                                    msg += " (\"" + node->properties.label + "\")";
                                }
                            }
                        }
                        if (auto lbl = weak_status.lock()) {
                            lbl->set_text(std::move(msg));
                        }
                    }
                }
            });

            struct RoleRow {
                std::string_view widget_name;
                semantics::Role role;
                std::string_view contract;
            };
            constexpr std::array<RoleRow, 8> kRoleRows {{
                {"Button / Chip(removable)", semantics::Role::button, "focus | activate"},
                {"Toggle / ToggleGroup", semantics::Role::toggle, "state.checked + activate"},
                {"Checkbox (tri-state)", semantics::Role::checkbox, "checked + mixed + activate"},
                {"Breadcrumb / Pagination",
                 semantics::Role::navigation,
                 "导航容器 + Link / increment / decrement"},
                {"Tabs / Tab", semantics::Role::tab_list, "tab_list 容器 + 子 tab 节点"},
                {"DropdownMenu / ContextMenu",
                 semantics::Role::menu,
                 "menu + menu-item / checkbox / radio"},
                {"TreeView / Resizable",
                 semantics::Role::tree,
                 "tree 根语义；Resizable 手柄暴露 slider"},
                {"Alert / Dialog / Sheet",
                 semantics::Role::dialog,
                 "模态焦点圈定 FocusScope + 关闭恢复焦点"},
            }};

            auto table_col = ui.column().gap(chrome.sm).width(widget::authoring::fill);
            for (std::size_t i = 0; i < kRoleRows.size(); ++i) {
                if (i > 0) {
                    table_col.children(ui.make<widget::Divider>().width(widget::authoring::fill));
                }
                const auto& row = kRoleRows[i];
                table_col.children(
                    ui.row()
                        .gap(chrome.md)
                        .cross_alignment(widget::LayoutAlignment::center)
                        .width(widget::authoring::fill)
                        .children(
                            ui.make<widget::Label>(std::string(row.widget_name))
                                .typography_role(theme::TypographyRole::label)
                                .color_token(theme::ColorToken::foreground)
                                .width(220.0F),
                            ui.make<widget::Badge>(std::string(semantics::role_name(row.role))),
                            ui.expanded(ui.make<widget::Label>(std::string(row.contract))
                                            .typography_role(theme::TypographyRole::caption)
                                            .color_token(theme::ColorToken::muted_foreground)
                                            .text_wrap(text::TextWrap::wrap)
                                            .text_overflow(text::TextOverflow::clip)
                                            .width(widget::authoring::fill))
                        )
                );
            }

            return ui.column()
                .gap(chrome.lg)
                .width(widget::authoring::fill)
                .children(lab_section(
                    ui,
                    chrome,
                    "语义角色映射与实时采样（semantics::Role）",
                    "v1.0 已冻结 33 项 Role 枚举与 on_semantics_action() 全链路 owner-release 安全。",
                    ui.column()
                        .gap(chrome.md)
                        .width(widget::authoring::fill)
                        .children(
                            lab_stage(ui, chrome, std::move(sample_btn), 96.0F),
                            std::move(status.surface),
                            lab_card(ui, chrome, "", "", std::move(table_col))
                        )
                ))
                .build();
        }
    } // namespace

    auto InteractionPage::build(app::PageContext& context) -> widget::View {
        auto ui = context.ui();
        const auto chrome = make_lab_chrome(ui);
        auto& active_mode = ui.signal_value(0);

        constexpr std::array<std::string_view, 3> kTags {
            "PointerArea",
            "GestureArea",
            "Semantics",
        };

        auto header = lab_page_header(
            ui,
            chrome,
            "交互与焦点",
            "Interaction & Focus",
            "原始指针捕获、确定性手势识别、真实 Tab 焦点顺序与可访问性语义树实时抽样。",
            kTags
        );

        auto mode_group = widget::ToggleGroup::create();
        mode_group->set_mode(widget::ToggleGroupMode::single);
        mode_group->set_allow_empty(false);
        auto make_mode = [&](const std::string_view label, const int idx) {
            return ui.make<widget::Toggle>(std::string(label), mode_group)
                .treatment(theme::ButtonTreatment::outlined)
                .configure([idx](widget::Toggle& t) {
                    t.set_name("interaction-mode-" + std::to_string(idx));
                })
                .on_change([&active_mode, idx](const bool on) {
                    if (on) {
                        active_mode.set(idx);
                    }
                })
                .build();
        };
        auto m0 = make_mode("指针与手势 Pointer / Gesture", 0);
        auto m1 = make_mode("键盘焦点顺序 Focus Order", 1);
        auto m2 = make_mode("语义树抽样 Semantics", 2);
        auto switcher = ui.wrap()
                            .gap(chrome.xs)
                            .width(widget::authoring::fill)
                            .configure([gap = chrome.xs](widget::Wrap& w) { w.set_run_gap(gap); })
                            .children(std::move(m0), std::move(m1), std::move(m2));
        mode_group->select(0);

        auto& is_ptr = ui.computed([&active_mode]() { return active_mode.get() == 0; });
        auto& is_focus = ui.computed([&active_mode]() { return active_mode.get() == 1; });
        auto& is_sem = ui.computed([&active_mode]() { return active_mode.get() == 2; });

        auto panels = lab_panel_host(
            ui,
            ui.when(
                is_ptr,
                [chrome](widget::BuildContext b) { return build_pointer_gesture_panel(b, chrome); }
            ),
            ui.when(
                is_focus,
                [chrome](widget::BuildContext b) { return build_focus_order_panel(b, chrome); }
            ),
            ui.when(is_sem, [chrome](widget::BuildContext b) {
                return build_semantics_panel(b, chrome);
            })
        );

        return lab_page_shell(
            ui,
            chrome,
            std::move(header),
            std::move(switcher),
            std::move(panels)
        );
    }
} // namespace nandina::showcase
