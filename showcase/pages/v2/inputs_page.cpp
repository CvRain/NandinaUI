/// showcase/pages/v2/inputs_page.cpp — Stage 2 表单输入组件实验室。
///
/// 切换方式：左侧纵向分类导览栏 + 右侧宽敞可滚动工作区（与顶部 Tabs 形成视觉差异）。
/// 特色演示：
///   - 文本输入：实时切换 read_only / invalid / disabled，体验共享 EditableText 内核；
///   - 选择与筛选：真实 OverlayHost 浮层 Select + 可筛选/自由文本 Combobox；
///   - 勾选与开关：父子联动 Checkbox 半选态（indeterminate）活体演示 + RadioGroup + Switch；
///   - 滑块与组合：实时数值反馈 Slider 与表单组合。

#include "lab_pages.hpp"

#include "../../components/lab_chrome.hpp"

#include <nandina/widget/button.hpp>
#include <nandina/widget/checkbox.hpp>
#include <nandina/widget/combobox.hpp>
#include <nandina/widget/menu_item.hpp>
#include <nandina/widget/radio_button.hpp>
#include <nandina/widget/radio_group.hpp>
#include <nandina/widget/select.hpp>
#include <nandina/widget/slider.hpp>
#include <nandina/widget/switch.hpp>
#include <nandina/widget/text_area.hpp>
#include <nandina/widget/text_field.hpp>

#include <array>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nandina::showcase
{
    namespace
    {
        inline constexpr float kCategoryRailWidth = 172.0F;

        auto format_two_decimals(const float value) -> std::string {
            char buffer[32] {};
            std::snprintf(buffer, sizeof(buffer), "%.2f", static_cast<double>(value));
            return std::string(buffer);
        }

        auto make_combobox_items() -> std::vector<widget::MenuItem> {
            return {
                widget::MenuItem {.id = "apple", .label = "苹果 Apple"},
                widget::MenuItem {.id = "banana", .label = "香蕉 Banana"},
                widget::MenuItem {.id = "cherry", .label = "樱桃 Cherry"},
                widget::MenuItem {
                    .id = "durian",
                    .label = "榴莲 Durian（缺货禁用）",
                    .disabled = true
                },
                widget::MenuItem {.id = "elderberry", .label = "接骨木果 Elderberry"},
                widget::MenuItem {.id = "fig", .label = "无花果 Fig"},
            };
        }

        /// 视图 0：TextField 实时状态台 + TextArea 多行编辑区。
        auto build_text_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& read_only_sig = ui.signal_value(false);
            auto& invalid_sig = ui.signal_value(false);
            auto& disabled_sig = ui.signal_value(false);

            auto status = lab_status_strip(
                ui,
                chrome,
                "在上方输入文字或按 Enter 提交；下方开关可实时切换只读 / 校验错误 / 禁用态。",
                "inputs-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto hero_field =
                ui.make<widget::TextField>("NandinaUI", "输入项目名称…")
                    .width(320.0F)
                    .configure([weak_status](widget::TextField& f) {
                        f.set_name("inputs-hero-text-field");
                        f.set_on_change([weak_status](const std::string_view v) {
                            if (auto lbl = weak_status.lock()) {
                                lbl->set_text(
                                    "TextField 实时输入：" + std::string(v) + "（"
                                    + std::to_string(v.size()) + " bytes）"
                                );
                            }
                        });
                        f.set_on_submit([weak_status](const std::string_view v) {
                            if (auto lbl = weak_status.lock()) {
                                lbl->set_text("TextField 已按 Enter 提交：" + std::string(v));
                            }
                        });
                    })
                    .build();

            ui.bind(hero_field, &widget::TextField::set_read_only, read_only_sig);
            ui.bind(hero_field, &widget::TextField::set_invalid, invalid_sig);
            ui.bind(hero_field, &widget::TextField::set_disabled, disabled_sig);

            auto field_controls =
                ui.row()
                    .gap(chrome.lg)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .children(
                        ui.make<widget::Switch>("只读", false)
                            .configure([](widget::Switch& s) { s.set_name("inputs-ro-switch"); })
                            .on_change([&read_only_sig](const bool v) { read_only_sig.set(v); }),
                        ui.make<widget::Switch>("校验错误", false)
                            .configure([](widget::Switch& s) {
                                s.set_name("inputs-invalid-switch");
                            })
                            .on_change([&invalid_sig](const bool v) { invalid_sig.set(v); }),
                        ui.make<widget::Switch>("禁用", false)
                            .on_change([&disabled_sig](const bool v) { disabled_sig.set(v); })
                    );

            auto field_stage_col = ui.column()
                                       .gap(chrome.lg)
                                       .cross_alignment(widget::LayoutAlignment::center)
                                       .children(std::move(hero_field), std::move(field_controls));

            auto area_pair = lab_grid_row(
                ui,
                chrome,
                ui.column()
                    .gap(chrome.xs)
                    .width(widget::authoring::fill)
                    .children(
                        lab_kicker(ui, "可编辑多行输入（Enter 插入换行，超长自动滚屏）"),
                        ui.make<widget::TextArea>(
                              "NandinaUI 的 TextArea 与 TextField 共享同一个 EditableText 内核：\n"
                              "支持 IME 组合、选区、剪贴板与撤销重做。",
                              "输入多行备注…"
                        )
                            .width(widget::authoring::fill)
                            .configure([weak_status](widget::TextArea& area) {
                                area.set_name("inputs-text-area");
                                area.set_rows(4);
                                area.set_on_change([weak_status](const std::string_view v) {
                                    if (auto lbl = weak_status.lock()) {
                                        lbl->set_text(
                                            "TextArea 当前长度：" + std::to_string(v.size())
                                            + " bytes"
                                        );
                                    }
                                });
                            })
                    ),
                ui.column()
                    .gap(chrome.xs)
                    .width(widget::authoring::fill)
                    .children(
                        lab_kicker(ui, "只读多行对照（可选中复制，拒绝修改）"),
                        ui.make<widget::TextArea>(
                              "只读文本区域用于日志片段或配置预览。\n"
                              "指针聚焦时依然保留清晰编辑提示环。",
                              ""
                        )
                            .read_only(true)
                            .width(widget::authoring::fill)
                            .configure([](widget::TextArea& area) { area.set_rows(4); })
                    )
            );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "单行文本输入（TextField）",
                        "点击舞台中的输入框直接输入或切换下方状态开关，观察边框、聚焦环与禁用态变化。",
                        lab_stage(ui, chrome, std::move(field_stage_col), 184.0F)
                    ),
                    status.surface,
                    lab_section(
                        ui,
                        chrome,
                        "多行文本输入（TextArea）",
                        "固定可见行数驱动自然高度，内容超出后自动进入垂直滚动。",
                        std::move(area_pair)
                    ),
                    lab_philosophy_note(
                        ui,
                        chrome,
                        "统一编辑内核与桌面焦点提示策略",
                        "TextField、TextArea 与 Combobox 共享 primitives::EditableText，行为与快捷键"
                        "完全一致；按 D1 焦点契约，可编辑字段即便通过鼠标点击聚焦也会保留清晰编辑提示。"
                    )
                )
                .build();
        }

        /// 视图 1：Select 与 Combobox。
        auto build_pickers_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& allow_custom_sig = ui.signal_value(false);
            auto status = lab_status_strip(
                ui,
                chrome,
                "点击展开下拉列表；打开后可用 ↑/↓ 预览，Enter 确认，Esc 回退。"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            const std::vector<std::string> backends {
                "GPU SDF 渲染管线（默认）",
                "CPU 软件光栅化（确定性基准）",
                "无头离屏测试后端",
            };

            auto select_col =
                ui.column()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .children(
                        ui.column()
                            .gap(chrome.xs)
                            .width(widget::authoring::fill)
                            .children(
                                lab_kicker(ui, "已选状态"),
                                ui.make<widget::Select>(backends)
                                    .width(widget::authoring::fill)
                                    .configure([weak_status, backends](widget::Select& s) {
                                        s.set_name("inputs-select");
                                        s.set_selected_index(0);
                                        s.set_on_change([weak_status, backends](const int idx) {
                                            if (auto lbl = weak_status.lock(); lbl && idx >= 0
                                                && idx < static_cast<int>(backends.size()))
                                            {
                                                lbl->set_text("Select 已提交：" + backends[idx]);
                                            }
                                        });
                                    })
                            ),
                        lab_grid_row(
                            ui,
                            chrome,
                            ui.column()
                                .gap(chrome.xs)
                                .width(widget::authoring::fill)
                                .children(
                                    lab_kicker(ui, "占位态（无选中）"),
                                    ui.make<widget::Select>(
                                          std::vector<std::string> {"Light 亮色", "Dark 暗色"}
                                    )
                                        .width(widget::authoring::fill)
                                        .configure([](widget::Select& s) {
                                            s.set_placeholder("请选择默认外观…");
                                            s.clear_selection();
                                        })
                                ),
                            ui.column()
                                .gap(chrome.xs)
                                .width(widget::authoring::fill)
                                .children(
                                    lab_kicker(ui, "禁用态"),
                                    ui.make<widget::Select>(std::vector<std::string> {"锁定通道"})
                                        .disabled(true)
                                        .width(widget::authoring::fill)
                                )
                        )
                    );

            auto combobox =
                ui.make<widget::Combobox>(make_combobox_items(), "", "输入关键字实时过滤…")
                    .width(widget::authoring::fill)
                    .configure([weak_status](widget::Combobox& box) {
                        box.set_name("inputs-combobox");
                        (void)box.set_selected_id("elderberry");
                        box.set_on_change(
                            [weak_status](const std::string_view text, const std::string_view id) {
                                if (auto lbl = weak_status.lock()) {
                                    lbl->set_text(
                                        "Combobox：" + std::string(text)
                                        + (id.empty() ? "（自定义/未匹配）"
                                                      : " [" + std::string(id) + "]")
                                    );
                                }
                            }
                        );
                    })
                    .build();
            ui.bind(combobox, &widget::Combobox::set_allow_custom_value, allow_custom_sig);

            auto combo_col = ui.column()
                                 .gap(chrome.md)
                                 .width(widget::authoring::fill)
                                 .children(
                                     std::move(combobox),
                                     ui.make<widget::Switch>(
                                           "允许提交未匹配的自定义文本（allow_custom_value）",
                                           false
                                     )
                                         .on_change([&allow_custom_sig](const bool v) {
                                             allow_custom_sig.set(v);
                                         })
                                 );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "单选下拉（Select）",
                        "弹出列表托管在 OverlayHost 浮层中，支持打开态预览与 Esc 静默回退。",
                        lab_card(ui, chrome, "", "", std::move(select_col))
                    ),
                    lab_section(
                        ui,
                        chrome,
                        "可筛选输入下拉（Combobox）",
                        "组合 TextField 与 Popover，焦点始终留在输入框内，支持实时子串过滤与禁用条目跳过。",
                        lab_card(ui, chrome, "", "", std::move(combo_col))
                    ),
                    status.surface
                )
                .build();
        }

        /// 视图 2：Checkbox 父子半选联动 + RadioGroup + Switch。
        auto build_boolean_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto status = lab_status_strip(
                ui,
                chrome,
                "勾选下方子项，观察父级 Checkbox 自动在未选 / 半选 / 全选间切换。"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto master_cb = ui.make<widget::Checkbox>("全选构建与验收目标", false)
                                 .indeterminate(true)
                                 .configure([](widget::Checkbox& cb) {
                                     cb.set_name("inputs-checkbox-indeterminate");
                                 })
                                 .build();
            auto child_cpu = ui.make<widget::Checkbox>("CPU 软件渲染基准", true).build();
            auto child_sdf = ui.make<widget::Checkbox>("GPU SDF 着色管线", true).build();
            auto child_win = ui.make<widget::Checkbox>("Windows 真机回归（待选）", false).build();

            std::weak_ptr<widget::Checkbox> weak_master = master_cb;
            std::weak_ptr<widget::Checkbox> weak_cpu = child_cpu;
            std::weak_ptr<widget::Checkbox> weak_sdf = child_sdf;
            std::weak_ptr<widget::Checkbox> weak_win = child_win;

            auto sync_master = [weak_master, weak_cpu, weak_sdf, weak_win, weak_status]() {
                auto m = weak_master.lock();
                auto c1 = weak_cpu.lock();
                auto c2 = weak_sdf.lock();
                auto c3 = weak_win.lock();
                if (!m || !c1 || !c2 || !c3) {
                    return;
                }
                const int count =
                    (c1->checked() ? 1 : 0) + (c2->checked() ? 1 : 0) + (c3->checked() ? 1 : 0);
                if (count == 0) {
                    m->set_checked(false);
                }
                else if (count == 3) {
                    m->set_checked(true);
                }
                else {
                    m->set_indeterminate(true);
                }
                if (auto lbl = weak_status.lock()) {
                    lbl->set_text(
                        "已选构建目标：" + std::to_string(count) + " / 3"
                        + (count == 1 || count == 2 ? "（父级处于 indeterminate 半选态）" : "")
                    );
                }
            };

            master_cb->set_on_change(
                [weak_cpu, weak_sdf, weak_win, weak_status](const bool checked) {
                    if (auto c1 = weak_cpu.lock()) {
                        c1->set_checked(checked);
                    }
                    if (auto c2 = weak_sdf.lock()) {
                        c2->set_checked(checked);
                    }
                    if (auto c3 = weak_win.lock()) {
                        c3->set_checked(checked);
                    }
                    if (auto lbl = weak_status.lock()) {
                        lbl->set_text(checked ? "已全选全部 3 个目标" : "已清空全部目标");
                    }
                }
            );
            child_cpu->set_on_change([sync_master](bool) { sync_master(); });
            child_sdf->set_on_change([sync_master](bool) { sync_master(); });
            child_win->set_on_change([sync_master](bool) { sync_master(); });

            auto tree_demo =
                ui.column()
                    .gap(chrome.sm)
                    .cross_alignment(widget::LayoutAlignment::start)
                    .children(
                        master_cb,
                        ui.padding(foundation::NanInsets {0.0F, 0.0F, 0.0F, chrome.xl})
                            .child(
                                ui.column().gap(chrome.xs).children(child_cpu, child_sdf, child_win)
                            ),
                        ui.make<widget::Divider>().width(widget::authoring::fill),
                        ui.row().gap(chrome.lg).children(
                            ui.make<widget::Checkbox>("禁用已选", true).disabled(true),
                            ui.make<widget::Checkbox>("禁用半选", false)
                                .indeterminate(true)
                                .disabled(true)
                        )
                    );

            auto radio_group = widget::RadioGroup::create();
            auto radio_col = ui.column()
                                 .gap(chrome.sm)
                                 .width(widget::authoring::fill)
                                 .children(
                                     ui.make<widget::RadioButton>("跟随系统外观", radio_group)
                                         .checked(true)
                                         .on_change([weak_status](const bool on) {
                                             if (on) {
                                                 if (auto lbl = weak_status.lock()) {
                                                     lbl->set_text("RadioGroup：跟随系统外观");
                                                 }
                                             }
                                         }),
                                     ui.make<widget::RadioButton>("固定亮色主题", radio_group)
                                         .on_change([weak_status](const bool on) {
                                             if (on) {
                                                 if (auto lbl = weak_status.lock()) {
                                                     lbl->set_text("RadioGroup：固定亮色主题");
                                                 }
                                             }
                                         }),
                                     ui.make<widget::RadioButton>("高对比模式（禁用）", radio_group)
                                         .disabled(true)
                                 );

            auto switch_col =
                ui.column()
                    .gap(chrome.sm)
                    .width(widget::authoring::fill)
                    .children(
                        ui.make<widget::Switch>("自动保存草稿", true)
                            .configure([](widget::Switch& sw) {
                                sw.set_name("inputs-switch-autosave");
                            })
                            .on_change([weak_status](const bool on) {
                                if (auto lbl = weak_status.lock()) {
                                    lbl->set_text(
                                        on ? "Switch：自动保存已开启" : "Switch：自动保存已关闭"
                                    );
                                }
                            }),
                        ui.make<widget::Switch>("焦点环始终可见", false)
                            .on_change([weak_status](const bool on) {
                                if (auto lbl = weak_status.lock()) {
                                    lbl->set_text(
                                        on ? "Switch：焦点环始终可见"
                                           : "Switch：仅键盘导航显示焦点环"
                                    );
                                }
                            }),
                        ui.make<widget::Switch>("硬件加速（禁用）", true).disabled(true)
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "复选框与父子半选态（Checkbox）",
                        "半选态（indeterminate）作为独立值状态存在，可与 hover / focused 并存且写入语义 mixed=true。",
                        lab_stage(ui, chrome, std::move(tree_demo), 196.0F)
                    ),
                    status.surface,
                    lab_grid_row(
                        ui,
                        chrome,
                        lab_card(
                            ui,
                            chrome,
                            "单选组（RadioButton）",
                            "组内方向键自动跳过 disabled 成员。",
                            std::move(radio_col)
                        ),
                        lab_card(
                            ui,
                            chrome,
                            "即时开关（Switch）",
                            "适用于立即生效的系统偏好设置。",
                            std::move(switch_col)
                        )
                    )
                )
                .build();
        }

        /// 视图 3：Slider 连续数值控制。
        auto build_slider_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& opacity_sig = ui.signal_value(0.75F);
            auto& scale_sig = ui.signal_value(1.25F);

            auto& readout_text = ui.computed([&opacity_sig, &scale_sig]() {
                return "当前参数：不透明度 " + format_two_decimals(opacity_sig.get())
                    + "  ·  字体缩放 " + format_two_decimals(scale_sig.get()) + "×";
            });
            auto readout = ui.make<widget::Label>(readout_text.get())
                               .typography_role(theme::TypographyRole::label)
                               .color_token(theme::ColorToken::foreground)
                               .build();
            ui.bind(readout, &widget::Label::set_text, readout_text);

            auto sliders =
                ui.column()
                    .gap(chrome.lg)
                    .width(widget::authoring::fill)
                    .children(
                        std::move(readout),
                        ui.column()
                            .gap(chrome.xs)
                            .width(widget::authoring::fill)
                            .children(
                                lab_kicker(ui, "不透明度（0.00 – 1.00，step = 0.05）"),
                                ui.make<widget::Slider>("不透明度", 0.75F, 0.0F, 1.0F, 0.05F)
                                    .width(widget::authoring::fill)
                                    .configure([&opacity_sig](widget::Slider& s) {
                                        s.set_name("inputs-slider-opacity");
                                        s.set_show_value_label(true);
                                        s.set_on_change([&opacity_sig](const float v) {
                                            opacity_sig.set(v);
                                        });
                                    })
                            ),
                        ui.column()
                            .gap(chrome.xs)
                            .width(widget::authoring::fill)
                            .children(
                                lab_kicker(ui, "字体缩放（0.50 – 2.00，step = 0.25）"),
                                ui.make<widget::Slider>("字体缩放", 1.25F, 0.5F, 2.0F, 0.25F)
                                    .width(widget::authoring::fill)
                                    .configure([&scale_sig](widget::Slider& s) {
                                        s.set_show_value_label(true);
                                        s.set_on_change([&scale_sig](const float v) {
                                            scale_sig.set(v);
                                        });
                                    })
                            ),
                        ui.column()
                            .gap(chrome.xs)
                            .width(widget::authoring::fill)
                            .children(
                                lab_kicker(ui, "锁定阈值（disabled）"),
                                ui.make<widget::Slider>("锁定阈值", 0.40F, 0.0F, 1.0F, 0.05F)
                                    .disabled(true)
                                    .width(widget::authoring::fill)
                                    .configure([](widget::Slider& s) {
                                        s.set_show_value_label(true);
                                    })
                            )
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(lab_section(
                    ui,
                    chrome,
                    "连续数值滑块（Slider）",
                    "支持指针拖拽、点击轨道定位以及方向键 / Home / End 精细调节。",
                    lab_stage(ui, chrome, std::move(sliders), 240.0F)
                ))
                .build();
        }
    } // namespace

    auto InputsPage::build(app::PageContext& context) -> widget::View {
        const auto& ui = context.ui();
        const auto chrome = make_lab_chrome(ui);
        constexpr std::array<std::string_view, 8> kTags {
            "TextField",
            "TextArea",
            "Select",
            "Combobox",
            "Checkbox",
            "Radio",
            "Switch",
            "Slider",
        };

        auto& active_view = ui.signal_value(0);
        constexpr std::array<std::string_view, 4> kCategories {
            "01  文本输入",
            "02  选择与筛选",
            "03  勾选与开关",
            "04  滑块与数值",
        };

        auto rail = ui.column().gap(chrome.xs).width(kCategoryRailWidth);
        rail.children(ui.padding(foundation::NanInsets {0.0F, 0.0F, chrome.xs, chrome.xs})
                          .child(lab_kicker(ui, "组件分组")));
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
                        b.set_name("inputs-cat-" + std::to_string(i));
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
            ui.when(is_v0, [chrome](widget::BuildContext b) { return build_text_panel(b, chrome); })
                .width(widget::authoring::fill),
            ui.when(
                  is_v1,
                  [chrome](widget::BuildContext b) { return build_pickers_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(
                  is_v2,
                  [chrome](widget::BuildContext b) { return build_boolean_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(is_v3, [chrome](widget::BuildContext b) {
                  return build_slider_panel(b, chrome);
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
                "表单输入",
                "Inputs",
                "按输入形态分组体验编辑内核、浮层筛选、三态复选与连续数值控制。",
                kTags
            ),
            std::move(split)
        );
    }
} // namespace nandina::showcase
