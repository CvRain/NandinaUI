/// showcase/pages/v2/foundations_page.cpp — Stage 2 令牌与排版基础实验室。
///
/// 覆盖公开组件：Label / Divider（外加全套语义 ColorToken、TypographyRole 与 ScalarToken 视觉验收）。
/// 切换方式：顶部 Tabs（语义色板 | 排版阶梯与截断 | 间距圆角与边框）。

#include "lab_pages.hpp"

#include "../../components/lab_chrome.hpp"

#include <nandina/theme/tokens.hpp>
#include <nandina/theme/typography_scale.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/slider.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/tabs.hpp>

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
        struct SwatchSpec {
            std::string_view token_name;
            std::string_view usage;
            theme::ColorToken fill;
            theme::ColorToken ink;
        };

        auto make_swatch_card(
            const widget::BuildContext& ui,
            const LabChrome& chrome,
            const SwatchSpec& spec
        ) -> std::shared_ptr<widget::Surface> {
            auto chip =
                ui.surface()
                    .width(widget::authoring::fill)
                    .height(48.0F)
                    .configure([spec](widget::Surface& box) {
                        box.set_padding(foundation::NanInsets::symmetric(12.0F, 8.0F));
                        box.set_box_style(
                            theme::BoxStyle {
                                .fill = theme::ThemeColor::token(spec.fill),
                                .border = theme::ThemeColor::token(theme::ColorToken::border),
                                .border_width =
                                    theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                                .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_sm),
                            }
                        );
                    })
                    .child(ui.center(ui.make<widget::Label>("Aa 中文")
                                         .typography_role(theme::TypographyRole::label)
                                         .color_token(spec.ink)
                                         .build()));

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
                            .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_md),
                        }
                    );
                })
                .child(ui.column()
                           .gap(chrome.xs)
                           .width(widget::authoring::fill)
                           .children(
                               std::move(chip),
                               ui.make<widget::Label>(std::string(spec.token_name))
                                   .typography_role(theme::TypographyRole::label)
                                   .color_token(theme::ColorToken::foreground),
                               ui.make<widget::Label>(std::string(spec.usage))
                                   .typography_role(theme::TypographyRole::caption)
                                   .color_token(theme::ColorToken::muted_foreground)
                                   .text_wrap(text::TextWrap::no_wrap)
                                   .text_overflow(text::TextOverflow::ellipsis)
                                   .width(widget::authoring::fill)
                           )
                           .build())
                .build();
        }

        /// Tab 0：语义色板角色（全部经 ThemeColor::token 绑定，亮暗与主题族切换实时重绘）。
        auto build_color_tokens_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            constexpr std::array<SwatchSpec, 6> kSurfaceSwatches {{
                {"background",
                 "应用根画布背景",
                 theme::ColorToken::background,
                 theme::ColorToken::foreground},
                {"surface",
                 "侧栏与次级容器底面",
                 theme::ColorToken::surface,
                 theme::ColorToken::surface_foreground},
                {"card",
                 "独立卡片与浮起面板",
                 theme::ColorToken::card,
                 theme::ColorToken::card_foreground},
                {"muted",
                 "中性一阶：舞台与柔和区块",
                 theme::ColorToken::muted,
                 theme::ColorToken::muted_foreground},
                {"secondary",
                 "中性二阶：次级胶囊与标签",
                 theme::ColorToken::secondary,
                 theme::ColorToken::secondary_foreground},
                {"accent",
                 "中性三阶：悬停与选中高亮",
                 theme::ColorToken::accent,
                 theme::ColorToken::accent_foreground},
            }};

            constexpr std::array<SwatchSpec, 6> kSemanticSwatches {{
                {"primary",
                 "主操作与选中焦点",
                 theme::ColorToken::primary,
                 theme::ColorToken::primary_foreground},
                {"destructive",
                 "危险/删除操作与错误",
                 theme::ColorToken::destructive,
                 theme::ColorToken::destructive_foreground},
                {"success",
                 "成功与完成态语义",
                 theme::ColorToken::success,
                 theme::ColorToken::success_foreground},
                {"warning",
                 "警告与注意提示",
                 theme::ColorToken::warning,
                 theme::ColorToken::warning_foreground},
                {"info",
                 "中性信息提示",
                 theme::ColorToken::info,
                 theme::ColorToken::info_foreground},
                {"selection",
                 "文本与表格行选区底色",
                 theme::ColorToken::selection,
                 theme::ColorToken::foreground},
            }};

            auto surface_grid = ui.column()
                                    .gap(chrome.md)
                                    .width(widget::authoring::fill)
                                    .children(
                                        lab_grid_row(
                                            ui,
                                            chrome,
                                            make_swatch_card(ui, chrome, kSurfaceSwatches[0]),
                                            make_swatch_card(ui, chrome, kSurfaceSwatches[1]),
                                            make_swatch_card(ui, chrome, kSurfaceSwatches[2])
                                        ),
                                        lab_grid_row(
                                            ui,
                                            chrome,
                                            make_swatch_card(ui, chrome, kSurfaceSwatches[3]),
                                            make_swatch_card(ui, chrome, kSurfaceSwatches[4]),
                                            make_swatch_card(ui, chrome, kSurfaceSwatches[5])
                                        )
                                    );

            auto semantic_grid = ui.column()
                                     .gap(chrome.md)
                                     .width(widget::authoring::fill)
                                     .children(
                                         lab_grid_row(
                                             ui,
                                             chrome,
                                             make_swatch_card(ui, chrome, kSemanticSwatches[0]),
                                             make_swatch_card(ui, chrome, kSemanticSwatches[1]),
                                             make_swatch_card(ui, chrome, kSemanticSwatches[2])
                                         ),
                                         lab_grid_row(
                                             ui,
                                             chrome,
                                             make_swatch_card(ui, chrome, kSemanticSwatches[3]),
                                             make_swatch_card(ui, chrome, kSemanticSwatches[4]),
                                             make_swatch_card(ui, chrome, kSemanticSwatches[5])
                                         )
                                     );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "表面层次与三阶中性色（Surface & Neutral Tiers）",
                        "muted < secondary < accent 在 OKLCH 空间保持明确明度梯度，避免徽章与选中行发灰发糊。",
                        std::move(surface_grid)
                    ),
                    lab_section(
                        ui,
                        chrome,
                        "品牌与语义状态色（Brand & Feedback）",
                        "所有色块均成对配对前景 token，并受 ThemeContrastPolicy 对比度门禁校验。",
                        std::move(semantic_grid)
                    ),
                    lab_philosophy_note(
                        ui,
                        chrome,
                        "零硬编码颜色与正交外观切换",
                        "左侧控制坞切换任意主题族或亮暗模式时，页面上所有色卡无需重建节点，由 "
                        "ThemeInvalidation{appearance} 统一重新解析语义 token 并触发重绘。"
                    )
                )
                .build();
        }

        /// Tab 1：TypographyRole 阶梯、Divider 分隔线与 TextWrap / TextOverflow 实时交互。
        auto build_typography_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            struct RoleSpecimen {
                std::string_view name;
                std::string_view note;
                theme::TypographyRole role;
                std::string_view sample;
            };

            constexpr std::array<RoleSpecimen, 7> kRoles {{
                {"display", "主视觉大标题", theme::TypographyRole::display, "NandinaUI 设计系统"},
                {"heading", "章节主标题", theme::TypographyRole::heading, "Native C++26 渲染引擎"},
                {"title", "页面标题", theme::TypographyRole::title, "保留模式与细粒度信号"},
                {"subtitle",
                 "卡片与小节标题",
                 theme::TypographyRole::subtitle,
                 "HarfBuzz + FreeType + FriBidi 排版管线"},
                {"body",
                 "正文阅读段落",
                 theme::TypographyRole::body,
                 "正文默认采用 CJK 友好的 1.5 行高比例，在 1200×800 与高分屏下保持稳定可读性。"},
                {"label",
                 "控件标签与元数据",
                 theme::TypographyRole::label,
                 "按钮标签 · 表单标题 · 导航项 Label"},
                {"caption",
                 "辅助说明与注脚",
                 theme::TypographyRole::caption,
                 "Caption 辅助说明 · Token 读数 · 状态提示文字"},
            }};

            auto specimen_col = ui.column().gap(chrome.md).width(widget::authoring::fill);
            for (std::size_t i = 0; i < kRoles.size(); ++i) {
                if (i > 0) {
                    specimen_col.children(
                        ui.make<widget::Divider>().width(widget::authoring::fill)
                    );
                }
                const auto& r = kRoles[i];
                specimen_col.children(
                    ui.row()
                        .gap(chrome.lg)
                        .cross_alignment(widget::LayoutAlignment::center)
                        .width(widget::authoring::fill)
                        .children(
                            ui.column().gap(2.0F).width(148.0F).children(
                                ui.make<widget::Badge>(std::string(r.name)),
                                lab_kicker(ui, r.note)
                            ),
                            ui.expanded(ui.make<widget::Label>(std::string(r.sample))
                                            .typography_role(r.role)
                                            .color_token(theme::ColorToken::foreground)
                                            .text_wrap(text::TextWrap::wrap)
                                            .text_overflow(text::TextOverflow::clip)
                                            .width(widget::authoring::fill))
                        )
                );
            }

            // TextWrap + TextOverflow 宽度实时实验
            auto& box_width = ui.signal_value(320.0F);
            constexpr std::string_view kSampleParagraph =
                "NandinaUI 1.0 将 TextWrap（折行策略）与 TextOverflow（截断/省略）正交拆分："
                "多行折行配合 max_lines=2 与 ellipsis 时会在末行精准省略，而单行保持单行省略。";

            auto make_overflow_box = [&](const std::string_view title,
                                         const text::TextWrap wrap,
                                         const text::TextOverflow overflow,
                                         const int max_lines) {
                auto label =
                    ui.make<widget::Label>(std::string(kSampleParagraph))
                        .typography_role(theme::TypographyRole::body)
                        .color_token(theme::ColorToken::foreground)
                        .text_wrap(wrap)
                        .text_overflow(overflow)
                        .configure([max_lines](widget::Label& l) { l.set_max_lines(max_lines); })
                        .width(widget::authoring::fill)
                        .build();
                auto box =
                    ui.surface()
                        .width(320.0F)
                        .configure([chrome](widget::Surface& s) {
                            s.set_padding(foundation::NanInsets::all(chrome.md));
                            s.set_box_style(
                                theme::BoxStyle {
                                    .fill = theme::ThemeColor::token(theme::ColorToken::card),
                                    .border = theme::ThemeColor::token(theme::ColorToken::border),
                                    .border_width =
                                        theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                                    .radius =
                                        theme::ThemeScalar::token(theme::ScalarToken::radius_md),
                                }
                            );
                        })
                        .child(ui.column()
                                   .gap(chrome.xs)
                                   .width(widget::authoring::fill)
                                   .children(lab_kicker(ui, title), std::move(label))
                                   .build())
                        .build();
                ui.bind(box, [](widget::Surface& s, const float w) { s.set_width(w); }, box_width);
                return box;
            };

            auto width_readout = ui.make<widget::Label>("样本容器宽度：320 px")
                                     .typography_role(theme::TypographyRole::caption)
                                     .color_token(theme::ColorToken::muted_foreground)
                                     .build();
            ui.bind(
                width_readout,
                [](widget::Label& l, const float w) {
                    l.set_text(
                        "样本容器宽度：" + std::to_string(static_cast<int>(std::round(w))) + " px"
                    );
                },
                box_width
            );

            auto width_slider = ui.make<widget::Slider>("样本宽度", 320.0F, 180.0F, 520.0F, 10.0F)
                                    .width(260.0F)
                                    .configure([](widget::Slider& s) {
                                        s.set_name("foundations-wrap-width-slider");
                                    })
                                    .on_change([&box_width](const float v) { box_width.set(v); });

            auto wrap_stage = lab_stage(
                ui,
                chrome,
                ui.column()
                    .gap(chrome.md)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .width(widget::authoring::fill)
                    .children(
                        ui.row()
                            .gap(chrome.md)
                            .cross_alignment(widget::LayoutAlignment::center)
                            .children(std::move(width_readout), std::move(width_slider)),
                        ui.wrap()
                            .gap(chrome.md)
                            .width(widget::authoring::fill)
                            .configure([gap = chrome.md](widget::Wrap& w) { w.set_run_gap(gap); })
                            .children(
                                make_overflow_box(
                                    "no_wrap + ellipsis（单行省略）",
                                    text::TextWrap::no_wrap,
                                    text::TextOverflow::ellipsis,
                                    1
                                ),
                                make_overflow_box(
                                    "wrap + ellipsis + max_lines=2（多行末行省略）",
                                    text::TextWrap::wrap,
                                    text::TextOverflow::ellipsis,
                                    2
                                ),
                                make_overflow_box(
                                    "wrap + clip + max_lines=0（自然完整折行）",
                                    text::TextWrap::wrap,
                                    text::TextOverflow::clip,
                                    0
                                )
                            )
                    )
                    .build(),
                200.0F
            );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "七级语义排版阶梯（TypographyRole + Divider）",
                        "组件与页面只引用语义角色，根字号与缩放比例由 ThemeManager 统一控制。",
                        lab_card(ui, chrome, "", "", std::move(specimen_col))
                    ),
                    lab_section(
                        ui,
                        chrome,
                        "TextWrap × TextOverflow 正交实验",
                        "拖动宽度滑块，实时观察单行省略、双行末行省略与自然折行三种策略。",
                        std::move(wrap_stage)
                    )
                )
                .build();
        }

        /// Tab 2：4px 间距网格、圆角与边框标量令牌。
        auto build_scale_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            struct SpacingRow {
                std::string_view name;
                float px;
            };
            const auto& sp = ui.theme().tokens.spacing;
            const std::array<SpacingRow, 5> spacings {{
                {"spacing.xs", sp.xs},
                {"spacing.sm", sp.sm},
                {"spacing.md", sp.md},
                {"spacing.lg", sp.lg},
                {"spacing.xl", sp.xl},
            }};

            auto spacing_col = ui.column().gap(chrome.sm).width(widget::authoring::fill);
            for (const auto& s: spacings) {
                auto bar =
                    ui.surface()
                        .width(s.px * 8.0F)
                        .height(14.0F)
                        .configure([](widget::Surface& box) {
                            box.set_box_style(
                                theme::BoxStyle {
                                    .fill = theme::ThemeColor::token(theme::ColorToken::primary),
                                    .border = theme::ThemeColor::token(theme::ColorToken::primary),
                                    .border_width = theme::ThemeScalar::literal(0.0F),
                                    .radius =
                                        theme::ThemeScalar::token(theme::ScalarToken::radius_sm),
                                }
                            );
                        });
                spacing_col.children(ui.row()
                                         .gap(chrome.md)
                                         .cross_alignment(widget::LayoutAlignment::center)
                                         .width(widget::authoring::fill)
                                         .children(
                                             ui.make<widget::Label>(std::string(s.name))
                                                 .typography_role(theme::TypographyRole::label)
                                                 .color_token(theme::ColorToken::foreground)
                                                 .width(104.0F),
                                             lab_kicker(
                                                 ui,
                                                 std::to_string(static_cast<int>(std::round(s.px)))
                                                     + "px"
                                             )
                                                 .width(44.0F),
                                             std::move(bar)
                                         ));
            }

            struct RadiusSpec {
                std::string_view name;
                theme::ScalarToken token;
            };
            constexpr std::array<RadiusSpec, 4> radii {{
                {"radius_sm", theme::ScalarToken::radius_sm},
                {"radius_md", theme::ScalarToken::radius_md},
                {"radius_lg", theme::ScalarToken::radius_lg},
                {"radius_full", theme::ScalarToken::radius_full},
            }};
            auto radius_row =
                ui.wrap()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .configure([gap = chrome.md](widget::Wrap& w) { w.set_run_gap(gap); });
            for (const auto& r: radii) {
                radius_row.children(
                    ui.surface()
                        .width(120.0F)
                        .height(64.0F)
                        .configure([tok = r.token](widget::Surface& box) {
                            box.set_box_style(
                                theme::BoxStyle {
                                    .fill = theme::ThemeColor::token(theme::ColorToken::surface),
                                    .border = theme::ThemeColor::token(theme::ColorToken::border),
                                    .border_width = theme::ThemeScalar::token(
                                        theme::ScalarToken::border_medium
                                    ),
                                    .radius = theme::ThemeScalar::token(tok),
                                }
                            );
                        })
                        .child(ui.center(ui.make<widget::Label>(std::string(r.name))
                                             .typography_role(theme::TypographyRole::caption)
                                             .color_token(theme::ColorToken::foreground)
                                             .build()))
                );
            }

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "4px 间距网格（Spacing Tokens）",
                        "横向条长度按 8× 比例可视化展示各间距阶梯。",
                        lab_card(ui, chrome, "", "", std::move(spacing_col))
                    ),
                    lab_section(
                        ui,
                        chrome,
                        "圆角与边框标量（Radius & Border Tokens）",
                        "圆角随不同主题族（如 Default / Butter / Fluent / Material）自动响应变化。",
                        lab_stage(ui, chrome, std::move(radius_row), 120.0F)
                    )
                )
                .build();
        }
    } // namespace

    auto FoundationsPage::build(app::PageContext& context) -> widget::View {
        auto ui = context.ui();
        const auto chrome = make_lab_chrome(ui);
        auto& active_tab = ui.signal_value(0);

        constexpr std::array<std::string_view, 3> kTags {
            "ColorToken",
            "TypographyRole",
            "Divider",
        };

        auto header = lab_page_header(
            ui,
            chrome,
            "令牌与排版",
            "Foundations",
            "语义色板角色、七级排版阶梯、TextWrap/TextOverflow 正交契约与 4px 间距圆角标量。",
            kTags
        );

        auto tabs = ui.make<widget::Tabs>(
                          active_tab,
                          std::vector<std::string> {
                              "语义色板 ColorTokens",
                              "排版阶梯 Typography",
                              "间距与圆角 Scale",
                          }
        )
                        .configure([](widget::Tabs& t) { t.set_name("foundations-tabs"); })
                        .width(widget::authoring::fill);

        auto& is_colors = ui.computed([&active_tab]() { return active_tab.get() == 0; });
        auto& is_type = ui.computed([&active_tab]() { return active_tab.get() == 1; });
        auto& is_scale = ui.computed([&active_tab]() { return active_tab.get() == 2; });

        auto panels = lab_panel_host(
            ui,
            ui.when(
                is_colors,
                [chrome](widget::BuildContext b) { return build_color_tokens_panel(b, chrome); }
            ),
            ui.when(
                is_type,
                [chrome](widget::BuildContext b) { return build_typography_panel(b, chrome); }
            ),
            ui.when(is_scale, [chrome](widget::BuildContext b) {
                return build_scale_panel(b, chrome);
            })
        );

        return lab_page_shell(ui, chrome, std::move(header), std::move(tabs), std::move(panels));
    }
} // namespace nandina::showcase
