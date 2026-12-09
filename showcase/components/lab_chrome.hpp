/// showcase/components/lab_chrome.hpp — Stage 2 现代前端文档风格组件实验室原语。
///
/// 布局哲学：
///   1. 纯语义 token（ColorToken / TypographyRole / spacing 4px 网格），不写硬编码颜色；
///   2. 水平居中弹性阅读列（max_width = 1040px），在 1200×800 与全屏宽屏下均保持对称留白；
///   3. 宽敞的预览舞台（lab_stage）+ 清晰的非嵌套分节（lab_section）+ 设计哲学说明条（lab_philosophy_note），
///      让用户的视线聚焦在当前交互演示上，而不是堆满整个屏幕的密集表格。
#pragma once

#include <nandina/theme/tokens.hpp>
#include <nandina/theme/typography_scale.hpp>
#include <nandina/widget/authoring.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/card.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/surface.hpp>

#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace nandina::showcase
{
    inline constexpr float kLabContentMaxWidth = 1040.0F;
    inline constexpr float kLabHeaderMaxHeight = 84.0F;

    struct LabChrome {
        float xs = 4.0F;
        float sm = 8.0F;
        float md = 12.0F;
        float lg = 16.0F;
        float xl = 24.0F;
        float content_max = kLabContentMaxWidth;
    };

    [[nodiscard]] inline auto make_lab_chrome(const widget::BuildContext& ui) -> LabChrome {
        const auto& spacing = ui.theme().tokens.spacing;
        return LabChrome {
            .xs = spacing.xs,
            .sm = spacing.sm,
            .md = spacing.md,
            .lg = spacing.lg,
            .xl = spacing.xl,
            .content_max = kLabContentMaxWidth,
        };
    }

    /// 紧凑但舒展的页头（<= 84px）：首行「中文标题 + English + 胶囊标签」，次行单行用途说明 + 分隔线。
    [[nodiscard]] inline auto lab_page_header(
        const widget::BuildContext& ui,
        const LabChrome& chrome,
        const std::string_view title_zh,
        const std::string_view title_en,
        const std::string_view summary,
        const std::span<const std::string_view> tags = {}
    ) -> std::shared_ptr<scene::NanControl> {
        auto title_row = ui.row()
                             .gap(chrome.sm)
                             .cross_alignment(widget::LayoutAlignment::center)
                             .width(widget::authoring::fill);
        title_row.children(
            ui.make<widget::Label>(std::string(title_zh))
                .typography_role(theme::TypographyRole::title)
                .color_token(theme::ColorToken::foreground),
            ui.make<widget::Label>(std::string(title_en))
                .typography_role(theme::TypographyRole::label)
                .color_token(theme::ColorToken::muted_foreground)
        );
        for (const auto tag: tags) {
            title_row.children(ui.make<widget::Badge>(std::string(tag)));
        }

        auto header = ui.column().gap(chrome.xs).width(widget::authoring::fill);
        header.children(
            std::move(title_row),
            ui.make<widget::Label>(std::string(summary))
                .typography_role(theme::TypographyRole::label)
                .color_token(theme::ColorToken::muted_foreground)
                .text_wrap(text::TextWrap::no_wrap)
                .text_overflow(text::TextOverflow::ellipsis)
                .width(widget::authoring::fill),
            ui.make<widget::Divider>().width(widget::authoring::fill)
        );
        auto built = header.build();
        built->set_name("lab_page_header");
        return built;
    }

    /// 小型元数据/控件标签（caption + muted_foreground）。
    [[nodiscard]] inline auto
    lab_kicker(const widget::BuildContext& ui, const std::string_view text)
        -> widget::authoring::NodeBuilder<widget::Label> {
        return ui.make<widget::Label>(std::string(text))
            .typography_role(theme::TypographyRole::caption)
            .color_token(theme::ColorToken::muted_foreground)
            .text_wrap(text::TextWrap::no_wrap)
            .text_overflow(text::TextOverflow::ellipsis);
    }

    /// 居中舒展的组件演示舞台：浅色柔和底面 + 大留白内边距，让视线第一时间聚焦在组件本体。
    template<typename Content>
    [[nodiscard]] auto lab_stage(
        const widget::BuildContext& ui,
        const LabChrome& chrome,
        Content&& content,
        const float min_height = 168.0F
    ) -> widget::authoring::NodeBuilder<widget::Surface> {
        auto centered = ui.column()
                            .gap(chrome.md)
                            .cross_alignment(widget::LayoutAlignment::center)
                            .width(widget::authoring::fill)
                            .children(std::forward<Content>(content));
        return ui.surface()
            .width(widget::authoring::fill)
            .min_height(min_height)
            .configure([chrome](widget::Surface& box) {
                box.set_padding(foundation::NanInsets::symmetric(chrome.xl, chrome.xl));
                box.set_box_style(
                    theme::BoxStyle {
                        .fill = theme::ThemeColor::token(theme::ColorToken::muted),
                        .border = theme::ThemeColor::token(theme::ColorToken::border),
                        .border_width = theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                        .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_lg),
                    }
                );
            })
            .child(ui.center(centered.build()).width(widget::authoring::fill));
    }

    /// 现代文档式无框分节：直接排版标题与导语，把卡片边框留给真正需要隔离的舞台与控制台。
    template<typename Content>
    [[nodiscard]] auto lab_section(
        const widget::BuildContext& ui,
        const LabChrome& chrome,
        const std::string_view title,
        const std::string_view description,
        Content&& content
    ) -> widget::authoring::NodeBuilder<widget::Column> {
        auto section = ui.column().gap(chrome.md).width(widget::authoring::fill);
        auto head = ui.column().gap(chrome.xs).width(widget::authoring::fill);
        head.children(ui.make<widget::Label>(std::string(title))
                          .typography_role(theme::TypographyRole::subtitle)
                          .color_token(theme::ColorToken::foreground)
                          .width(widget::authoring::fill));
        if (!description.empty()) {
            head.children(ui.make<widget::Label>(std::string(description))
                              .typography_role(theme::TypographyRole::label)
                              .color_token(theme::ColorToken::muted_foreground)
                              .text_wrap(text::TextWrap::wrap)
                              .text_overflow(text::TextOverflow::clip)
                              .width(widget::authoring::fill));
        }
        section.children(std::move(head), std::forward<Content>(content));
        return section;
    }

    /// 框架设计哲学说明条：用克制的次级表面解释“为何 NandinaUI 如此设计”。
    [[nodiscard]] inline auto lab_philosophy_note(
        const widget::BuildContext& ui,
        const LabChrome& chrome,
        const std::string_view headline,
        const std::string_view body
    ) -> widget::authoring::NodeBuilder<widget::Surface> {
        auto col = ui.column()
                       .gap(chrome.xs)
                       .width(widget::authoring::fill)
                       .children(
                           ui.make<widget::Label>("设计哲学 · " + std::string(headline))
                               .typography_role(theme::TypographyRole::label)
                               .color_token(theme::ColorToken::foreground)
                               .width(widget::authoring::fill),
                           ui.make<widget::Label>(std::string(body))
                               .typography_role(theme::TypographyRole::caption)
                               .color_token(theme::ColorToken::muted_foreground)
                               .text_wrap(text::TextWrap::wrap)
                               .text_overflow(text::TextOverflow::clip)
                               .width(widget::authoring::fill)
                       );
        return ui.surface()
            .width(widget::authoring::fill)
            .configure([chrome](widget::Surface& box) {
                box.set_padding(foundation::NanInsets::symmetric(chrome.lg, chrome.md));
                box.set_box_style(
                    theme::BoxStyle {
                        .fill = theme::ThemeColor::token(theme::ColorToken::surface),
                        .border = theme::ThemeColor::token(theme::ColorToken::border),
                        .border_width = theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                        .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_md),
                    }
                );
            })
            .child(col.build());
    }

    /// 实验室卡片：用于交互控制台或成组对照面。
    template<typename Content>
    [[nodiscard]] auto lab_card(
        const widget::BuildContext& ui,
        const LabChrome& chrome,
        const std::string_view title,
        const std::string_view subtitle,
        Content&& content
    ) -> widget::authoring::NodeBuilder<widget::Card> {
        auto body = ui.column().gap(chrome.md).width(widget::authoring::fill);
        if (!title.empty()) {
            auto head = ui.column().gap(chrome.xs).width(widget::authoring::fill);
            head.children(ui.make<widget::Label>(std::string(title))
                              .typography_role(theme::TypographyRole::subtitle)
                              .color_token(theme::ColorToken::foreground)
                              .width(widget::authoring::fill));
            if (!subtitle.empty()) {
                head.children(ui.make<widget::Label>(std::string(subtitle))
                                  .typography_role(theme::TypographyRole::caption)
                                  .color_token(theme::ColorToken::muted_foreground)
                                  .text_wrap(text::TextWrap::wrap)
                                  .text_overflow(text::TextOverflow::clip)
                                  .width(widget::authoring::fill));
            }
            body.children(std::move(head));
        }
        body.children(std::forward<Content>(content));
        return ui.make<widget::Card>().width(widget::authoring::fill).child(body.build());
    }

    /// 2 列等宽卡片网格行，保留充裕列间距（lg = 16px）。
    template<typename... Cards>
    [[nodiscard]] auto
    lab_grid_row(const widget::BuildContext& ui, const LabChrome& chrome, Cards&&... cards)
        -> widget::authoring::NodeBuilder<widget::Row> {
        auto row = ui.row()
                       .gap(chrome.lg)
                       .cross_alignment(widget::LayoutAlignment::stretch)
                       .width(widget::authoring::fill);
        (row.children(ui.expanded(std::forward<Cards>(cards))), ...);
        return row;
    }

    /// 紧凑交互状态读数条（全语义 token 表面），返回容器与可更新文本节点。
    struct LabStatusStrip {
        std::shared_ptr<widget::Surface> surface;
        std::shared_ptr<widget::Label> label;
    };

    [[nodiscard]] inline auto lab_status_strip(
        const widget::BuildContext& ui,
        const LabChrome& chrome,
        const std::string_view initial_text,
        const std::string_view label_name = {}
    ) -> LabStatusStrip {
        auto label = ui.make<widget::Label>(std::string(initial_text))
                         .typography_role(theme::TypographyRole::caption)
                         .color_token(theme::ColorToken::muted_foreground)
                         .text_wrap(text::TextWrap::no_wrap)
                         .text_overflow(text::TextOverflow::ellipsis)
                         .width(widget::authoring::fill)
                         .build();
        if (!label_name.empty()) {
            label->set_name(std::string(label_name));
        }
        auto surface =
            ui.surface()
                .width(widget::authoring::fill)
                .configure([chrome](widget::Surface& box) {
                    box.set_padding(foundation::NanInsets::symmetric(chrome.md, chrome.sm));
                    box.set_box_style(
                        theme::BoxStyle {
                            .fill = theme::ThemeColor::token(theme::ColorToken::surface),
                            .border = theme::ThemeColor::token(theme::ColorToken::border),
                            .border_width =
                                theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                            .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_sm),
                        }
                    );
                })
                .child(label)
                .build();
        return LabStatusStrip {
            .surface = std::move(surface),
            .label = std::move(label),
        };
    }

    /// 零间距条件面板容器：托管多个 IfRegion 切换分支，非激活分支零高度且不产生多余缝隙。
    template<typename... Panels>
    [[nodiscard]] auto lab_panel_host(const widget::BuildContext& ui, Panels&&... panels)
        -> widget::authoring::NodeBuilder<widget::Column> {
        auto host = ui.column().gap(0.0F).width(widget::authoring::fill);
        (host.children(std::forward<Panels>(panels)), ...);
        return host;
    }

    /// 标准 Stage 2 居中弹性页面外壳：
    /// ScrollView + 充裕边距 + 水平居中 max_width(1040px) 阅读列，
    /// 在 1200×800 与全屏宽屏下都能自然伸展并保持平衡呼吸感。
    template<typename... Sections>
    [[nodiscard]] auto
    lab_page_shell(const widget::BuildContext& ui, const LabChrome& chrome, Sections&&... sections)
        -> widget::View {
        auto content =
            ui.column().gap(chrome.xl).width(widget::authoring::fill).max_width(chrome.content_max);
        (content.children(std::forward<Sections>(sections)), ...);

        auto centered = ui.column()
                            .gap(0.0F)
                            .cross_alignment(widget::LayoutAlignment::center)
                            .width(widget::authoring::fill)
                            .children(std::move(content));

        return ui.scroll_view(widget::ScrollAxis::vertical)
            .width(widget::authoring::fill)
            .height(widget::authoring::fill)
            .child(ui.padding(foundation::NanInsets::symmetric(chrome.xl + chrome.sm, chrome.xl))
                       .width(widget::authoring::fill)
                       .child(centered.build()))
            .build();
    }

} // namespace nandina::showcase
