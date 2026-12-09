/// showcase/pages/v2/layout_page.cpp — Stage 2 布局与容器组件实验室。
///
/// 覆盖 3 个目录组件（Card / AspectRatio / Resizable）与核心布局原语
/// （AnchorCanvas .anchor_to / Row / Column / Expanded / Wrap / Surface）。
/// 切换方式：左侧纵向分类导览栏 + 右侧宽敞工作区。

#include "lab_pages.hpp"

#include "../../components/lab_chrome.hpp"

#include <nandina/scene/anchor_canvas.hpp>
#include <nandina/widget/aspect_ratio.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/card.hpp>
#include <nandina/widget/resizable.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/toggle.hpp>
#include <nandina/widget/toggle_group.hpp>

#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace nandina::showcase
{
    namespace
    {
        inline constexpr float kRailWidth = 172.0F;

        /// 视图 0：Resizable 拖拽分栏（水平/垂直切换 + 双击复位 + 键盘滑块语义）。
        auto build_resizable_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& vertical_sig = ui.signal_value(false);
            auto status = lab_status_strip(
                ui,
                chrome,
                "拖拽中间分割条实时调节比例，双击分割条复原为 38%；支持 Tab 聚焦后用方向键微调。",
                "layout-resizable-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto first_detail = ui.make<widget::Label>("min = 120px")
                                    .typography_role(theme::TypographyRole::caption)
                                    .color_token(theme::ColorToken::muted_foreground)
                                    .build();
            auto second_detail = ui.make<widget::Label>("min = 160px · 随窗口等比伸缩")
                                     .typography_role(theme::TypographyRole::caption)
                                     .color_token(theme::ColorToken::muted_foreground)
                                     .build();
            auto make_pane_with_detail = [&](const std::string_view title,
                                             std::shared_ptr<widget::Label> detail,
                                             const theme::ColorToken fill_token) {
                return ui.surface()
                    .width(widget::authoring::fill)
                    .height(widget::authoring::fill)
                    .configure([chrome, fill_token](widget::Surface& box) {
                        box.set_padding(foundation::NanInsets::all(chrome.lg));
                        box.set_box_style(
                            theme::BoxStyle {
                                .fill = theme::ThemeColor::token(fill_token),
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
                                             ui.make<widget::Label>(std::string(title))
                                                 .typography_role(theme::TypographyRole::subtitle)
                                                 .color_token(theme::ColorToken::foreground)
                                                 .text_overflow(text::TextOverflow::clip),
                                             std::move(detail)
                                         )
                                         .build()))
                    .build();
            };

            auto resizable = widget::Resizable::create(widget::LayoutAxis::horizontal, ui.theme());
            resizable->set_name("layout-resizable");
            resizable->set_width(scene::fill);
            resizable->set_height(264.0F);
            resizable->set_default_ratio(0.38F);
            resizable->set_ratio(0.38F);
            resizable->set_min_panes_extent(120.0F, 160.0F);
            resizable->set_label("主工作区分栏");
            resizable->set_first_child(
                make_pane_with_detail("导航 / 检视面板", first_detail, theme::ColorToken::surface)
            );
            resizable->set_second_child(
                make_pane_with_detail("主画布工作区", second_detail, theme::ColorToken::card)
            );
            resizable->set_on_ratio_changed([weak_status](const float ratio) {
                if (auto lbl = weak_status.lock()) {
                    const int pct = static_cast<int>(std::round(ratio * 100.0F));
                    lbl->set_text(
                        "Resizable 当前比例：" + std::to_string(pct) + "% / "
                        + std::to_string(100 - pct) + "%"
                    );
                }
            });

            std::weak_ptr<widget::Label> weak_first_detail = first_detail;
            std::weak_ptr<widget::Label> weak_second_detail = second_detail;
            ui.bind(
                resizable,
                [weak_first_detail, weak_second_detail](widget::Resizable& r, const bool vert) {
                    r.set_axis(
                        vert ? widget::LayoutAxis::vertical : widget::LayoutAxis::horizontal
                    );
                    // 垂直分栏下同步扩大容器高度并收敛最小面板高度，确保拖拽区间充足
                    // （min_first + min_second = 176px << 340px）。
                    r.set_height(vert ? 340.0F : 264.0F);
                    r.set_min_panes_extent(vert ? 80.0F : 120.0F, vert ? 96.0F : 160.0F);
                    if (auto lbl = weak_first_detail.lock()) {
                        lbl->set_text(vert ? "min = 80px" : "min = 120px");
                    }
                    if (auto lbl = weak_second_detail.lock()) {
                        lbl->set_text(
                            vert ? "min = 96px · 随窗口等比伸缩" : "min = 160px · 随窗口等比伸缩"
                        );
                    }
                },
                vertical_sig
            );

            auto axis_group = widget::ToggleGroup::create();
            axis_group->set_mode(widget::ToggleGroupMode::single);
            axis_group->set_allow_empty(false);
            // 显式按序构造，避免多参 .children(a, b) 参数求值序反转 ToggleGroup 注册索引。
            auto horiz_toggle = ui.make<widget::Toggle>("水平分栏（Horizontal）", axis_group)
                                    .treatment(theme::ButtonTreatment::outlined)
                                    .on_change([&vertical_sig](const bool on) {
                                        if (on) {
                                            vertical_sig.set(false);
                                        }
                                    })
                                    .build();
            auto vert_toggle =
                ui.make<widget::Toggle>("垂直分栏（Vertical）", axis_group)
                    .treatment(theme::ButtonTreatment::outlined)
                    .configure([](widget::Toggle& t) { t.set_name("layout-resizable-vert"); })
                    .on_change([&vertical_sig](const bool on) {
                        if (on) {
                            vertical_sig.set(true);
                        }
                    })
                    .build();
            auto axis_row =
                ui.row().gap(chrome.xs).children(std::move(horiz_toggle), std::move(vert_toggle));
            axis_group->select(0);

            std::weak_ptr<widget::Resizable> weak_res = resizable;
            auto controls =
                ui.row()
                    .gap(chrome.md)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .children(
                        std::move(axis_row),
                        ui.make<widget::Button>("重置比例（38%）")
                            .tone(theme::ButtonTone::neutral)
                            .treatment(theme::ButtonTreatment::ghost)
                            .configure([](widget::Button& b) {
                                b.set_button_size(theme::ButtonSize::small);
                            })
                            .on_click([weak_res, weak_status]() {
                                if (auto r = weak_res.lock()) {
                                    r->reset_ratio();
                                    if (auto lbl = weak_status.lock()) {
                                        lbl->set_text("Resizable 已复原默认比例：38% / 62%");
                                    }
                                }
                            })
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "可拖拽双栏容器（Resizable）",
                        "比例驱动（ratio ∈ [0, 1]），窗口缩放时保持分栏比例，且手柄原生暴露 Role::slider。",
                        ui.column()
                            .gap(chrome.md)
                            .width(widget::authoring::fill)
                            .children(std::move(controls), resizable)
                    ),
                    status.surface,
                    lab_philosophy_note(
                        ui,
                        chrome,
                        "输入阶段延迟重排与同帧鼠标事件合并",
                        "拖拽分割条时，NanWindow 合并同帧相邻 MouseMoveEvent，Resizable 在 input 阶段"
                        "延后子节点重排到布局阶段统一收敛，拖动复杂布局依然保持流畅帧率。"
                    )
                )
                .build();
        }

        /// 视图 1：AspectRatio 比例内接容器。
        auto build_aspect_ratio_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& ratio_idx = ui.signal_value(0);
            auto& align_idx = ui.signal_value(1);

            struct RatioSpec {
                std::string_view label;
                float value;
            };
            static constexpr std::array kRatios {
                RatioSpec {.label = "16 : 9", .value = 16.0F / 9.0F},
                RatioSpec {.label = "4 : 3", .value = 4.0F / 3.0F},
                RatioSpec {.label = "1 : 1", .value = 1.0F},
                RatioSpec {.label = "21 : 9", .value = 21.0F / 9.0F},
            };
            static constexpr std::array kAligns {
                widget::LayoutAlignment::start,
                widget::LayoutAlignment::center,
                widget::LayoutAlignment::end,
            };

            auto& box_caption = ui.computed([&ratio_idx]() {
                const int idx = ratio_idx.get();
                return "固定比例 "
                    + std::string(
                           (idx >= 0 && idx < static_cast<int>(kRatios.size())) ? kRatios[idx].label
                                                                                : "16 : 9"
                    );
            });
            auto inner_label = ui.make<widget::Label>(box_caption.get())
                                   .typography_role(theme::TypographyRole::subtitle)
                                   .color_token(theme::ColorToken::primary_foreground)
                                   .build();
            ui.bind(inner_label, &widget::Label::set_text, box_caption);

            auto inner_box =
                ui.surface()
                    .width(widget::authoring::fill)
                    .height(widget::authoring::fill)
                    .configure([](widget::Surface& box) {
                        box.set_padding(foundation::NanInsets::all(12.0F));
                        box.set_box_style(
                            theme::BoxStyle {
                                .fill = theme::ThemeColor::token(theme::ColorToken::primary),
                                .border = theme::ThemeColor::token(theme::ColorToken::border),
                                .border_width = theme::ThemeScalar::literal(0.0F),
                                .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_md),
                            }
                        );
                    })
                    .child(ui.center(inner_label))
                    .build();

            auto aspect =
                widget::AspectRatio::create(16.0F / 9.0F, widget::LayoutAlignment::center);
            aspect->set_name("layout-aspect-ratio");
            aspect->set_width(scene::fill);
            aspect->set_height(216.0F);
            aspect->set_child(std::move(inner_box));

            ui.bind(
                aspect,
                [](widget::AspectRatio& ar, const int idx) {
                    if (idx >= 0 && idx < static_cast<int>(kRatios.size())) {
                        ar.set_ratio(kRatios[idx].value);
                    }
                },
                ratio_idx
            );
            ui.bind(
                aspect,
                [](widget::AspectRatio& ar, const int idx) {
                    if (idx >= 0 && idx < static_cast<int>(kAligns.size())) {
                        ar.set_alignment(kAligns[idx]);
                    }
                },
                align_idx
            );

            auto ratio_group = widget::ToggleGroup::create();
            ratio_group->set_mode(widget::ToggleGroupMode::single);
            ratio_group->set_allow_empty(false);
            auto ratio_row = ui.row().gap(chrome.xs);
            for (int i = 0; i < static_cast<int>(kRatios.size()); ++i) {
                ratio_row.children(
                    ui.make<widget::Toggle>(std::string(kRatios[i].label), ratio_group)
                        .treatment(theme::ButtonTreatment::outlined)
                        .on_change([&ratio_idx, i](const bool on) {
                            if (on) {
                                ratio_idx.set(i);
                            }
                        })
                );
            }
            ratio_group->select(0);

            auto align_group = widget::ToggleGroup::create();
            align_group->set_mode(widget::ToggleGroupMode::single);
            align_group->set_allow_empty(false);
            constexpr std::array<std::string_view, 3> kAlignLabels {"Start", "Center", "End"};
            auto align_row = ui.row().gap(chrome.xs);
            for (int i = 0; i < static_cast<int>(kAlignLabels.size()); ++i) {
                align_row.children(
                    ui.make<widget::Toggle>(std::string(kAlignLabels[i]), align_group)
                        .treatment(theme::ButtonTreatment::outlined)
                        .on_change([&align_idx, i](const bool on) {
                            if (on) {
                                align_idx.set(i);
                            }
                        })
                );
            }
            align_group->select(1);

            auto stage_col =
                ui.column()
                    .gap(chrome.lg)
                    .width(widget::authoring::fill)
                    .children(
                        aspect,
                        ui.wrap()
                            .gap(chrome.lg)
                            .width(widget::authoring::fill)
                            .configure([gap = chrome.sm](widget::Wrap& w) { w.set_run_gap(gap); })
                            .children(std::move(ratio_row), std::move(align_row))
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(lab_section(
                    ui,
                    chrome,
                    "固定宽高比容器（AspectRatio）",
                    "即使父容器分配了严格槽位（如 Expanded / Resizable），仍在内部求取最大内接矩形。",
                    lab_stage(ui, chrome, std::move(stage_col), 240.0F)
                ))
                .build();
        }

        /// 视图 2：AnchorCanvas（1.0 .anchor_to 声明式锚定）。
        auto build_anchor_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto canvas = std::make_shared<scene::AnchorCanvas>();
            canvas->set_name("layout-anchor-canvas");
            canvas->set_width(scene::fill);
            canvas->set_height(220.0F);

            scene::NodeRef<widget::Badge> tl_ref;
            scene::NodeRef<widget::Badge> tr_ref;
            scene::NodeRef<widget::Surface> center_ref;
            scene::NodeRef<widget::Surface> bottom_ref;

            auto top_left = ui.make<widget::Badge>("top + left (16px)")
                                .bind(tl_ref)
                                .anchor_to({
                                    .left = tl_ref.parent.anchor.left + 16.0F,
                                    .top = tl_ref.parent.anchor.top + 16.0F,
                                })
                                .build();
            auto top_right = ui.make<widget::Badge>("top + right (16px)")
                                 .bind(tr_ref)
                                 .anchor_to({
                                     .right = tr_ref.parent.anchor.right - 16.0F,
                                     .top = tr_ref.parent.anchor.top + 16.0F,
                                 })
                                 .build();
            auto center_card =
                ui.surface()
                    .bind(center_ref)
                    .configure([chrome](widget::Surface& box) {
                        box.set_padding(foundation::NanInsets::symmetric(chrome.lg, chrome.md));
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
                    .child(ui.make<widget::Label>(
                                 "AnchorCanvas · 居中锚点（horizontal/vertical_center）"
                    )
                               .typography_role(theme::TypographyRole::label)
                               .color_token(theme::ColorToken::foreground))
                    .anchor_to({
                        .horizontal_center = center_ref.parent.anchor.horizontal_center,
                        .vertical_center = center_ref.parent.anchor.vertical_center,
                    })
                    .build();
            auto bottom_bar =
                ui.surface()
                    .bind(bottom_ref)
                    .configure([chrome](widget::Surface& box) {
                        box.set_padding(foundation::NanInsets::symmetric(chrome.md, chrome.xs));
                        box.set_box_style(
                            theme::BoxStyle {
                                .fill = theme::ThemeColor::token(theme::ColorToken::accent),
                                .border = theme::ThemeColor::token(theme::ColorToken::border),
                                .border_width =
                                    theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                                .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_sm),
                            }
                        );
                    })
                    .child(
                        ui.make<widget::Label>("底部双侧拉伸：left(+16) + right(-16) + bottom(-16)")
                            .typography_role(theme::TypographyRole::caption)
                            .color_token(theme::ColorToken::accent_foreground)
                    )
                    .anchor_to({
                        .left = bottom_ref.parent.anchor.left + 16.0F,
                        .right = bottom_ref.parent.anchor.right - 16.0F,
                        .bottom = bottom_ref.parent.anchor.bottom - 16.0F,
                    })
                    .build();

            canvas->add_child(std::move(top_left));
            canvas->add_child(std::move(top_right));
            canvas->add_child(std::move(center_card));
            canvas->add_child(std::move(bottom_bar));

            auto framed =
                ui.surface()
                    .width(widget::authoring::fill)
                    .configure([](widget::Surface& box) {
                        box.set_padding(foundation::NanInsets::all(0.0F));
                        box.set_box_style(
                            theme::BoxStyle {
                                .fill = theme::ThemeColor::token(theme::ColorToken::muted),
                                .border = theme::ThemeColor::token(theme::ColorToken::border),
                                .border_width =
                                    theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                                .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_lg),
                            }
                        );
                    })
                    .child(std::move(canvas));

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(lab_section(
                    ui,
                    chrome,
                    "锚点画布（AnchorCanvas + .anchor_to）",
                    "适用于 HUD、浮动工具角标与精确相对定位；可自由嵌套在排列容器内随宽度自适应。",
                    std::move(framed)
                ))
                .build();
        }

        /// 视图 3：Card / Expanded 比例与 Wrap 流式布局。
        auto build_containers_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto flex_row = ui.row()
                                .gap(chrome.md)
                                .width(widget::authoring::fill)
                                .children(
                                    ui.expanded(
                                        1,
                                        lab_card(
                                            ui,
                                            chrome,
                                            "Flex = 1",
                                            "占 1/4 剩余空间。",
                                            ui.make<widget::Badge>("25%")
                                        )
                                    ),
                                    ui.expanded(
                                        2,
                                        lab_card(
                                            ui,
                                            chrome,
                                            "Flex = 2",
                                            "占 2/4 剩余空间。",
                                            ui.make<widget::Badge>("50%")
                                        )
                                    ),
                                    ui.expanded(
                                        1,
                                        lab_card(
                                            ui,
                                            chrome,
                                            "Flex = 1",
                                            "占 1/4 剩余空间。",
                                            ui.make<widget::Badge>("25%")
                                        )
                                    )
                                );

            auto wrap_tags =
                ui.wrap()
                    .gap(chrome.sm)
                    .width(widget::authoring::fill)
                    .configure([gap = chrome.sm](widget::Wrap& w) { w.set_run_gap(gap); });
            for (const std::string_view item:
                 {"Column",
                  "Row",
                  "Expanded",
                  "Flex",
                  "Wrap",
                  "Padding",
                  "Surface",
                  "Card",
                  "ScrollView"})
            {
                wrap_tags.children(ui.make<widget::Badge>(std::string(item)));
            }

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "卡片与弹性比例（Card & Expanded）",
                        "Card 由主题卡片配方驱动（切换 Butter 主题可观察柔和粘土卡片阴影与圆角）。",
                        std::move(flex_row)
                    ),
                    lab_section(
                        ui,
                        chrome,
                        "自动折行流式容器（Wrap）",
                        "随窗口宽度自动折行排布子项，支持独立主轴间距（gap）与行间距（run_gap）。",
                        lab_stage(ui, chrome, std::move(wrap_tags), 96.0F)
                    )
                )
                .build();
        }
    } // namespace

    auto LayoutPage::build(app::PageContext& context) -> widget::View {
        const auto& ui = context.ui();
        const auto chrome = make_lab_chrome(ui);
        constexpr std::array<std::string_view, 3> kTags {
            "Resizable",
            "AspectRatio",
            "Card",
        };

        auto& active_view = ui.signal_value(0);
        constexpr std::array<std::string_view, 4> kCategories {
            "01  拖拽分栏",
            "02  比例容器",
            "03  锚点画布",
            "04  卡片与弹性流",
        };

        auto rail = ui.column().gap(chrome.xs).width(kRailWidth);
        rail.children(ui.padding(foundation::NanInsets {0.0F, 0.0F, chrome.xs, chrome.xs})
                          .child(lab_kicker(ui, "布局容器")));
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
                        b.set_name("layout-cat-" + std::to_string(i));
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
                  [chrome](widget::BuildContext b) { return build_resizable_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(
                  is_v1,
                  [chrome](widget::BuildContext b) { return build_aspect_ratio_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(
                  is_v2,
                  [chrome](widget::BuildContext b) { return build_anchor_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(is_v3, [chrome](widget::BuildContext b) {
                  return build_containers_panel(b, chrome);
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
                "布局与容器",
                "Layout & Composition",
                "拖拽分栏、固定比例内接、声明式锚定与弹性卡片组合。",
                kTags
            ),
            std::move(split)
        );
    }
} // namespace nandina::showcase
