/// showcase/components/lab_chrome.hpp — Stage 2 "文档 + 组件实验室" 统一页面模板。
///
/// 约束（Stage 2 S2-A 蓝图）：
///   1. 纯语义 token（ColorToken / TypographyRole / spacing 4px 网格），不写硬编码颜色；
///   2. 内容列最大宽度 960px；
///   3. 紧凑页头总高 <= 84px（标题 + 单行说明 + 轻量标签），把首屏 1200x800 留给 2-3 列对比矩阵。
#pragma once

#include <nandina/theme/tokens.hpp>
#include <nandina/theme/typography_scale.hpp>
#include <nandina/widget/authoring.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/card.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/label.hpp>

#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace nandina::showcase
{
    inline constexpr float kLabContentMaxWidth = 960.0F;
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

    /// 紧凑页头（目标总高 <= 84px）：首行「中文标题 · English + 标签」，次行单行用途说明 + 分隔线。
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

    /// 实验室卡片：统一 Card 表面 + 标题/说明 + 自定义内容。
    template<typename Content>
    [[nodiscard]] auto lab_card(
        const widget::BuildContext& ui,
        const LabChrome& chrome,
        const std::string_view title,
        const std::string_view subtitle,
        Content&& content
    ) -> widget::authoring::NodeBuilder<widget::Card> {
        auto body = ui.column().gap(chrome.sm).width(widget::authoring::fill);
        body.children(ui.make<widget::Label>(std::string(title))
                          .typography_role(theme::TypographyRole::subtitle)
                          .color_token(theme::ColorToken::foreground)
                          .width(widget::authoring::fill));
        if (!subtitle.empty()) {
            body.children(ui.make<widget::Label>(std::string(subtitle))
                              .typography_role(theme::TypographyRole::caption)
                              .color_token(theme::ColorToken::muted_foreground)
                              .text_wrap(text::TextWrap::wrap)
                              .text_overflow(text::TextOverflow::clip)
                              .max_lines(2)
                              .width(widget::authoring::fill));
        }
        body.children(std::forward<Content>(content));
        return ui.make<widget::Card>().width(widget::authoring::fill).child(body.build());
    }

    /// 2–3 列等宽卡片网格行，用于在 1200x800 首屏内紧凑排布对比矩阵。
    template<typename... Cards>
    [[nodiscard]] auto
    lab_grid_row(const widget::BuildContext& ui, const LabChrome& chrome, Cards&&... cards)
        -> widget::authoring::NodeBuilder<widget::Row> {
        auto row = ui.row()
                       .gap(chrome.md)
                       .cross_alignment(widget::LayoutAlignment::stretch)
                       .width(widget::authoring::fill);
        (row.children(ui.expanded(std::forward<Cards>(cards))), ...);
        return row;
    }

    /// 标准 Stage 2 页面外壳：ScrollView + Padding(lg) + max_width(960px) Column。
    template<typename... Sections>
    [[nodiscard]] auto
    lab_page_shell(const widget::BuildContext& ui, const LabChrome& chrome, Sections&&... sections)
        -> widget::View {
        auto content =
            ui.column().gap(chrome.lg).width(widget::authoring::fill).max_width(chrome.content_max);
        (content.children(std::forward<Sections>(sections)), ...);
        return ui.scroll_view(widget::ScrollAxis::vertical)
            .width(widget::authoring::fill)
            .height(widget::authoring::fill)
            .child(ui.padding(foundation::NanInsets::all(chrome.lg))
                       .width(widget::authoring::fill)
                       .child(content.build()))
            .build();
    }

} // namespace nandina::showcase
