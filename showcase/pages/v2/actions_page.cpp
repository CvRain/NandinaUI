/// showcase/pages/v2/actions_page.cpp — Stage 2 动作与切换组件实验室。
///
/// 切换方式：顶部 Tabs（按组件聚焦）+ 页内自然滚动。
/// 设计哲学：通过 Signal + bind 驱动的实时属性台展示 NandinaUI 零 VDOM 的细粒度更新，
/// 以及 Tone（语义）× Treatment（权重）× Size（尺度）的正交设计系统。

#include "lab_pages.hpp"

#include "../../components/lab_chrome.hpp"

#include <nandina/widget/button.hpp>
#include <nandina/widget/button_group.hpp>
#include <nandina/widget/chip.hpp>
#include <nandina/widget/select.hpp>
#include <nandina/widget/slider.hpp>
#include <nandina/widget/switch.hpp>
#include <nandina/widget/tabs.hpp>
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
        struct ToneItem {
            std::string_view label;
            theme::ButtonTone value;
        };

        struct TreatmentItem {
            std::string_view label;
            theme::ButtonTreatment value;
        };

        struct SizeItem {
            std::string_view short_label;
            std::string_view label;
            theme::ButtonSize value;
        };

        constexpr std::array kTones {
            ToneItem {.label = "Primary · 主操作", .value = theme::ButtonTone::primary},
            ToneItem {.label = "Secondary · 次级", .value = theme::ButtonTone::secondary},
            ToneItem {.label = "Neutral · 中性", .value = theme::ButtonTone::neutral},
            ToneItem {.label = "Danger · 危险操作", .value = theme::ButtonTone::danger},
        };

        constexpr std::array kTreatments {
            TreatmentItem {.label = "Filled · 实心强调", .value = theme::ButtonTreatment::filled},
            TreatmentItem {.label = "Tonal · 柔和填充", .value = theme::ButtonTreatment::tonal},
            TreatmentItem {
                .label = "Outlined · 描边轮廓",
                .value = theme::ButtonTreatment::outlined
            },
            TreatmentItem {.label = "Ghost · 轻量幽灵", .value = theme::ButtonTreatment::ghost},
            TreatmentItem {.label = "Link · 文本链接", .value = theme::ButtonTreatment::link},
        };

        constexpr std::array kSizes {
            SizeItem {.short_label = "Small", .label = "Small", .value = theme::ButtonSize::small},
            SizeItem {
                .short_label = "Medium",
                .label = "Medium",
                .value = theme::ButtonSize::medium
            },
            SizeItem {.short_label = "Large", .label = "Large", .value = theme::ButtonSize::large},
        };

        /// Tab 0：Button 实时属性台 + 视觉权重与语义色画廊。
        auto build_button_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& tone_idx = ui.signal_value(0);
            auto& treatment_idx = ui.signal_value(0);
            auto& size_idx = ui.signal_value(1);
            auto& disabled_sig = ui.signal_value(false);
            auto& clicks_sig = ui.signal_value(0);

            auto hero_button =
                ui.make<widget::Button>("提交变更")
                    .tone(kTones[0].value)
                    .treatment(kTreatments[0].value)
                    .configure([](widget::Button& btn) {
                        btn.set_name("actions-hero-button");
                        btn.set_button_size(theme::ButtonSize::medium);
                    })
                    .on_click([&clicks_sig]() { clicks_sig.set(clicks_sig.get() + 1); })
                    .build();

            ui.bind(
                hero_button,
                [](widget::Button& btn, const int idx) {
                    if (idx >= 0 && idx < static_cast<int>(kTones.size())) {
                        btn.set_tone(kTones[idx].value);
                    }
                },
                tone_idx
            );
            ui.bind(
                hero_button,
                [](widget::Button& btn, const int idx) {
                    if (idx >= 0 && idx < static_cast<int>(kTreatments.size())) {
                        btn.set_treatment(kTreatments[idx].value);
                    }
                },
                treatment_idx
            );
            ui.bind(
                hero_button,
                [](widget::Button& btn, const int idx) {
                    if (idx >= 0 && idx < static_cast<int>(kSizes.size())) {
                        btn.set_button_size(kSizes[idx].value);
                    }
                },
                size_idx
            );
            ui.bind(hero_button, &widget::Button::set_disabled, disabled_sig);

            auto& signature_text =
                ui.computed([&tone_idx, &treatment_idx, &size_idx, &disabled_sig, &clicks_sig]() {
                    static constexpr std::array<std::string_view, 4> kToneNames {
                        "primary",
                        "secondary",
                        "neutral",
                        "danger",
                    };
                    static constexpr std::array<std::string_view, 5> kTreatmentNames {
                        "filled",
                        "tonal",
                        "outlined",
                        "ghost",
                        "link",
                    };
                    static constexpr std::array<std::string_view, 3> kSizeNames {
                        "small",
                        "medium",
                        "large",
                    };
                    const int t = tone_idx.get();
                    const int tr = treatment_idx.get();
                    const int sz = size_idx.get();
                    std::string text = "tone=";
                    text +=
                        (t >= 0 && t < static_cast<int>(kToneNames.size())) ? kToneNames[t] : "?";
                    text += " · treatment=";
                    text += (tr >= 0 && tr < static_cast<int>(kTreatmentNames.size()))
                        ? kTreatmentNames[tr]
                        : "?";
                    text += " · size=";
                    text += (sz >= 0 && sz < static_cast<int>(kSizeNames.size())) ? kSizeNames[sz]
                                                                                  : "?";
                    if (disabled_sig.get()) {
                        text += " · disabled";
                    }
                    text += " · 点击 " + std::to_string(clicks_sig.get()) + " 次";
                    return text;
                });

            auto signature_label =
                ui.make<widget::Label>(signature_text.get())
                    .typography_role(theme::TypographyRole::caption)
                    .color_token(theme::ColorToken::muted_foreground)
                    .configure([](widget::Label& lbl) { lbl.set_name("actions-hero-signature"); })
                    .build();
            ui.bind(signature_label, &widget::Label::set_text, signature_text);

            auto stage_inner = ui.column()
                                   .gap(chrome.lg)
                                   .cross_alignment(widget::LayoutAlignment::center)
                                   .children(std::move(hero_button), std::move(signature_label));
            auto stage = lab_stage(ui, chrome, std::move(stage_inner), 236.0F);

            // 右侧属性控制台
            std::vector<std::string> tone_options;
            tone_options.reserve(kTones.size());
            for (const auto& t: kTones) {
                tone_options.emplace_back(t.label);
            }
            std::vector<std::string> treatment_options;
            treatment_options.reserve(kTreatments.size());
            for (const auto& tr: kTreatments) {
                treatment_options.emplace_back(tr.label);
            }

            auto size_group = widget::ToggleGroup::create();
            size_group->set_mode(widget::ToggleGroupMode::single);
            size_group->set_allow_empty(false);
            auto size_row = ui.row().gap(chrome.xs).width(widget::authoring::fill);
            for (std::size_t i = 0; i < kSizes.size(); ++i) {
                size_row.children(ui.expanded(
                    ui.make<widget::Toggle>(std::string(kSizes[i].short_label), size_group)
                        .treatment(theme::ButtonTreatment::outlined)
                        .width(widget::authoring::fill)
                        .on_change([&size_idx, idx = static_cast<int>(i)](const bool on) {
                            if (on) {
                                size_idx.set(idx);
                            }
                        })
                ));
            }
            size_group->select(1);

            auto controls =
                ui.column()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .children(
                        ui.column()
                            .gap(chrome.xs)
                            .width(widget::authoring::fill)
                            .children(
                                lab_kicker(ui, "语义色（ButtonTone）"),
                                ui.make<widget::Select>(tone_options)
                                    .width(widget::authoring::fill)
                                    .configure([&tone_idx](widget::Select& sel) {
                                        sel.set_name("actions-tone-select");
                                        sel.set_selected_index(0);
                                        sel.set_on_change([&tone_idx](const int idx) {
                                            tone_idx.set(idx);
                                        });
                                    })
                            ),
                        ui.column()
                            .gap(chrome.xs)
                            .width(widget::authoring::fill)
                            .children(
                                lab_kicker(ui, "视觉权重（ButtonTreatment）"),
                                ui.make<widget::Select>(treatment_options)
                                    .width(widget::authoring::fill)
                                    .configure([&treatment_idx](widget::Select& sel) {
                                        sel.set_name("actions-treatment-select");
                                        sel.set_selected_index(0);
                                        sel.set_on_change([&treatment_idx](const int idx) {
                                            treatment_idx.set(idx);
                                        });
                                    })
                            ),
                        ui.column()
                            .gap(chrome.xs)
                            .width(widget::authoring::fill)
                            .children(
                                lab_kicker(ui, "尺寸档位（ButtonSize）"),
                                std::move(size_row)
                            ),
                        ui.make<widget::Switch>("禁用按钮（disabled）", false)
                            .configure([](widget::Switch& sw) {
                                sw.set_name("actions-disabled-switch");
                            })
                            .on_change([&disabled_sig](const bool on) { disabled_sig.set(on); })
                    );

            auto controls_card = lab_card(
                ui,
                chrome,
                "实时属性台",
                "单属性响应式绑定，原地重算配方。",
                std::move(controls)
            );

            auto playground = ui.row()
                                  .gap(chrome.lg)
                                  .cross_alignment(widget::LayoutAlignment::stretch)
                                  .width(widget::authoring::fill)
                                  .children(
                                      ui.expanded(3, std::move(stage)),
                                      ui.expanded(2, std::move(controls_card))
                                  );

            // 下方自然滚动：视觉权重速览与语义色速览
            auto treatments_strip =
                ui.wrap()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .configure([gap = chrome.md](widget::Wrap& w) { w.set_run_gap(gap); });
            for (const auto& tr: kTreatments) {
                treatments_strip.children(ui.make<widget::Button>(std::string(tr.label))
                                              .tone(theme::ButtonTone::primary)
                                              .treatment(tr.value));
            }

            auto tones_strip =
                ui.wrap()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .configure([gap = chrome.md](widget::Wrap& w) { w.set_run_gap(gap); });
            for (const auto& t: kTones) {
                tones_strip.children(ui.make<widget::Button>(std::string(t.label))
                                         .tone(t.value)
                                         .treatment(theme::ButtonTreatment::filled));
            }
            tones_strip.children(ui.make<widget::Button>("Disabled · 禁用态")
                                     .tone(theme::ButtonTone::primary)
                                     .treatment(theme::ButtonTreatment::filled)
                                     .disabled(true));

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    std::move(playground),
                    lab_philosophy_note(
                        ui,
                        chrome,
                        "正交语义与细粒度响应式",
                        "NandinaUI 将按钮的“意图（Tone）”与“视觉权重（Treatment）”解耦，并由"
                        " Signal 精准驱动单个属性更新——既不需要重建子树，切换左侧 Default / "
                        "Butter / Fluent / Material 主题族时也能保持语义一致。"
                    ),
                    lab_section(
                        ui,
                        chrome,
                        "五种视觉权重（Treatment）",
                        "按页面信息层级从高到低依次选用 Filled、Tonal、Outlined、Ghost 与 Link。",
                        lab_stage(ui, chrome, std::move(treatments_strip), 96.0F)
                    ),
                    lab_section(
                        ui,
                        chrome,
                        "四种语义色与禁用态（Tone & Disabled）",
                        "语义角色统一映射到主题调色板，禁用态通过透明度令牌衰减且拒绝激活与聚焦。",
                        lab_stage(ui, chrome, std::move(tones_strip), 96.0F)
                    )
                )
                .build();
        }

        /// Tab 1：ButtonGroup 实时方向/间距演示。
        auto build_button_group_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& vertical_sig = ui.signal_value(false);
            auto& gap_sig = ui.signal_value(8.0F);
            auto status = lab_status_strip(ui, chrome, "点击按钮组中任意操作验证触发反馈。");
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto group =
                ui.make<widget::ButtonGroup>(widget::LayoutAxis::horizontal)
                    .configure([&ui, weak_status](widget::ButtonGroup& bg) {
                        bg.set_name("actions-live-button-group");
                        bg.add_button(ui.make<widget::Button>("新建项目")
                                          .tone(theme::ButtonTone::primary)
                                          .treatment(theme::ButtonTreatment::filled)
                                          .on_click([weak_status]() {
                                              if (auto lbl = weak_status.lock()) {
                                                  lbl->set_text("ButtonGroup 触发：新建项目");
                                              }
                                          })
                                          .build());
                        bg.add_button(ui.make<widget::Button>("导出配置")
                                          .tone(theme::ButtonTone::neutral)
                                          .treatment(theme::ButtonTreatment::outlined)
                                          .on_click([weak_status]() {
                                              if (auto lbl = weak_status.lock()) {
                                                  lbl->set_text("ButtonGroup 触发：导出配置");
                                              }
                                          })
                                          .build());
                        bg.add_button(ui.make<widget::Button>("归档")
                                          .tone(theme::ButtonTone::neutral)
                                          .treatment(theme::ButtonTreatment::ghost)
                                          .on_click([weak_status]() {
                                              if (auto lbl = weak_status.lock()) {
                                                  lbl->set_text("ButtonGroup 触发：归档");
                                              }
                                          })
                                          .build());
                    })
                    .build();

            ui.bind(
                group,
                [](widget::ButtonGroup& bg, const bool vertical) {
                    bg.set_orientation(
                        vertical ? widget::LayoutAxis::vertical : widget::LayoutAxis::horizontal
                    );
                },
                vertical_sig
            );
            ui.bind(
                group,
                [](widget::ButtonGroup& bg, const float gap) { bg.set_gap(gap); },
                gap_sig
            );

            auto controls =
                ui.column()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .children(
                        ui.make<widget::Switch>("垂直排列（LayoutAxis::vertical）", false)
                            .on_change([&vertical_sig](const bool v) { vertical_sig.set(v); }),
                        ui.column()
                            .gap(chrome.xs)
                            .width(widget::authoring::fill)
                            .children(
                                lab_kicker(ui, "成员间距（4px – 24px）"),
                                ui.make<widget::Slider>("间距", 8.0F, 4.0F, 24.0F, 4.0F)
                                    .width(widget::authoring::fill)
                                    .configure([&gap_sig](widget::Slider& s) {
                                        s.set_show_value_label(true);
                                        s.set_on_change([&gap_sig](const float v) {
                                            gap_sig.set(std::round(v));
                                        });
                                    })
                            )
                    );

            auto playground = ui.row()
                                  .gap(chrome.lg)
                                  .cross_alignment(widget::LayoutAlignment::stretch)
                                  .width(widget::authoring::fill)
                                  .children(
                                      ui.expanded(3, lab_stage(ui, chrome, group, 200.0F)),
                                      ui.expanded(
                                          2,
                                          lab_card(
                                              ui,
                                              chrome,
                                              "分组参数",
                                              "复用布局系统 LayoutAxis 与主题间距节奏。",
                                              std::move(controls)
                                          )
                                      )
                                  );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    std::move(playground),
                    status.surface,
                    lab_philosophy_note(
                        ui,
                        chrome,
                        "为何不做强行拼接的“共边按钮”",
                        "ButtonGroup 故意保持清晰间距而非伪造共享边框：每个子按钮独立解析配方与"
                        "焦点环，避免相邻 1px 双边框接缝与 hover 状态层重叠。"
                    )
                )
                .build();
        }

        /// Tab 2：Toggle 与 ToggleGroup 工具栏演示。
        auto build_toggle_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto status = lab_status_strip(
                ui,
                chrome,
                "切换对齐方式或文本格式；方向键在组内移动焦点，Enter/Space 切换值。"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto align_group = widget::ToggleGroup::create();
            align_group->set_mode(widget::ToggleGroupMode::single);
            align_group->set_allow_empty(false);
            static constexpr std::array<std::string_view, 3> kAlign {"左对齐", "居中", "右对齐"};
            auto align_row = ui.row().gap(chrome.xs);
            for (const auto label: kAlign) {
                align_row.children(
                    ui.make<widget::Toggle>(std::string(label), align_group)
                        .treatment(theme::ButtonTreatment::outlined)
                        .on_change([weak_status, text = std::string(label)](const bool on) {
                            if (on) {
                                if (auto lbl = weak_status.lock()) {
                                    lbl->set_text("对齐模式（single / 必选）：" + text);
                                }
                            }
                        })
                );
            }
            align_group->select(0);

            auto format_group = widget::ToggleGroup::create();
            format_group->set_mode(widget::ToggleGroupMode::multiple);
            static constexpr std::array<std::string_view, 3> kFormat {"加粗", "斜体", "下划线"};
            auto format_row = ui.row().gap(chrome.xs);
            for (const auto label: kFormat) {
                format_row.children(
                    ui.make<widget::Toggle>(std::string(label), format_group)
                        .treatment(theme::ButtonTreatment::outlined)
                        .on_change([weak_status, text = std::string(label)](const bool on) {
                            if (auto lbl = weak_status.lock()) {
                                lbl->set_text(
                                    "格式工具栏（multiple）：" + text + (on ? " 已开启" : " 已关闭")
                                );
                            }
                        })
                );
            }
            format_group->select(0);
            format_group->select(2);

            auto toolbar_stage =
                ui.row()
                    .gap(chrome.lg)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .children(
                        std::move(align_row),
                        ui.make<widget::Divider>().height(24.0F).configure([](widget::Divider& d) {
                            d.set_orientation(widget::Divider::Orientation::vertical);
                        }),
                        std::move(format_row)
                    );

            auto standalone =
                ui.wrap()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .configure([gap = chrome.md](widget::Wrap& w) { w.set_run_gap(gap); })
                    .children(
                        ui.make<widget::Toggle>("静音").treatment(theme::ButtonTreatment::ghost),
                        ui.make<widget::Toggle>("网格吸附")
                            .treatment(theme::ButtonTreatment::ghost)
                            .checked(true),
                        ui.make<widget::Toggle>("标尺参考线")
                            .treatment(theme::ButtonTreatment::outlined)
                            .checked(true),
                        ui.make<widget::Toggle>("已锁定")
                            .treatment(theme::ButtonTreatment::outlined)
                            .checked(true)
                            .disabled(true)
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "编辑器工具栏组合（ToggleGroup）",
                        "左侧为单选必选组（allow_empty=false），右侧为多选组；方向键漫游仅移焦点不改值。",
                        lab_stage(ui, chrome, std::move(toolbar_stage), 140.0F)
                    ),
                    status.surface,
                    lab_section(
                        ui,
                        chrome,
                        "独立开关状态（Toggle）",
                        "按钮造型、开关语义；适用于工具栏中的即时状态切换。",
                        lab_stage(ui, chrome, std::move(standalone), 96.0F)
                    )
                )
                .build();
        }

        /// Tab 3：Chip 筛选标签工作区。
        auto build_chip_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto status = lab_status_strip(
                ui,
                chrome,
                "点击可移除标签的 ×，或 Tab 聚焦后按 Delete / Backspace 移除。",
                "actions-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto chip_wrap =
                ui.wrap()
                    .gap(chrome.sm)
                    .width(widget::authoring::fill)
                    .configure([gap = chrome.sm](widget::Wrap& w) { w.set_run_gap(gap); })
                    .build();
            chip_wrap->set_name("actions-chip-wrap");

            chip_wrap->add_child(ui.make<widget::Chip>("稳定版 · 静态", false).build());
            std::vector<std::shared_ptr<widget::Chip>> removable;
            std::weak_ptr<widget::Wrap> weak_wrap = chip_wrap;
            for (const std::string_view tag: {"C++26", "Meson", "SDL3", "HarfBuzz", "Wayland"}) {
                auto chip = ui.make<widget::Chip>(std::string(tag), true).build();
                chip->set_name("actions-chip-" + std::string(tag));
                std::weak_ptr<widget::Chip> weak_chip = chip;
                chip->set_on_remove([weak_wrap, weak_chip, weak_status, name = std::string(tag)]() {
                    if (auto wrap = weak_wrap.lock()) {
                        if (auto target = weak_chip.lock();
                            target && target->parent() == wrap.get())
                        {
                            (void)wrap->remove_child(*target);
                        }
                    }
                    if (auto lbl = weak_status.lock()) {
                        lbl->set_text("已移除标签：" + name + "（点击“恢复全部标签”重新挂载）");
                    }
                });
                chip_wrap->add_child(chip);
                removable.push_back(std::move(chip));
            }
            chip_wrap->add_child(
                ui.make<widget::Chip>("系统锁定 · 禁用", true).disabled(true).build()
            );

            auto reset_btn = ui.make<widget::Button>("恢复全部标签")
                                 .tone(theme::ButtonTone::neutral)
                                 .treatment(theme::ButtonTreatment::outlined)
                                 .configure([](widget::Button& btn) {
                                     btn.set_name("actions-chip-reset");
                                     btn.set_button_size(theme::ButtonSize::small);
                                 })
                                 .on_click([weak_wrap, weak_status, removable]() {
                                     if (auto wrap = weak_wrap.lock()) {
                                         for (const auto& chip: removable) {
                                             if (chip && chip->parent() == nullptr) {
                                                 wrap->add_child(chip);
                                             }
                                         }
                                     }
                                     if (auto lbl = weak_status.lock()) {
                                         lbl->set_text("已恢复全部可移除标签。");
                                     }
                                 });

            auto stage_col = ui.column()
                                 .gap(chrome.lg)
                                 .cross_alignment(widget::LayoutAlignment::start)
                                 .width(widget::authoring::fill)
                                 .children(chip_wrap, std::move(reset_btn));

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "筛选条件标签（Chip）",
                        "区分纯展示静态标签、可移除交互标签（支持 hover/pressed/focus 与键盘删除）与禁用态。",
                        lab_stage(ui, chrome, std::move(stage_col), 160.0F)
                    ),
                    status.surface
                )
                .build();
        }
    } // namespace

    auto ActionsPage::build(app::PageContext& context) -> widget::View {
        const auto& ui = context.ui();
        const auto chrome = make_lab_chrome(ui);
        constexpr std::array<std::string_view, 5> kTags {
            "Button",
            "ButtonGroup",
            "Toggle",
            "ToggleGroup",
            "Chip",
        };

        auto& active_tab = ui.signal_value(0);
        auto tabs = ui.make<widget::Tabs>(std::vector<std::string> {
                                              "Button 实验室",
                                              "ButtonGroup 分组",
                                              "Toggle 与开关组",
                                              "Chip 标签",
                                          })
                        .width(widget::authoring::fill)
                        .configure([&active_tab](widget::Tabs& t) {
                            t.set_name("actions-tabs");
                            t.set_selected_index(0);
                            t.set_on_change([&active_tab](const int idx) { active_tab.set(idx); });
                        });

        auto& is_tab_0 = ui.computed([&active_tab]() { return active_tab.get() == 0; });
        auto& is_tab_1 = ui.computed([&active_tab]() { return active_tab.get() == 1; });
        auto& is_tab_2 = ui.computed([&active_tab]() { return active_tab.get() == 2; });
        auto& is_tab_3 = ui.computed([&active_tab]() { return active_tab.get() == 3; });

        auto panels = lab_panel_host(
            ui,
            ui.when(
                  is_tab_0,
                  [chrome](widget::BuildContext b) { return build_button_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(
                  is_tab_1,
                  [chrome](widget::BuildContext b) { return build_button_group_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(
                  is_tab_2,
                  [chrome](widget::BuildContext b) { return build_toggle_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(is_tab_3, [chrome](widget::BuildContext b) {
                  return build_chip_panel(b, chrome);
              }).width(widget::authoring::fill)
        );

        return lab_page_shell(
            ui,
            chrome,
            lab_page_header(
                ui,
                chrome,
                "动作与切换",
                "Actions",
                "触发操作、组织工具栏与表达两态开关——聚焦交互手感与正交语义系统。",
                kTags
            ),
            std::move(tabs),
            std::move(panels)
        );
    }
} // namespace nandina::showcase
