//
// probe/doc_snapshots/scene_helpers — 组件文档预览场景共用构图辅助函数。
//

#ifndef NANDINA_DOC_SNAPSHOTS_SCENE_HELPERS_HPP
#define NANDINA_DOC_SNAPSHOTS_SCENE_HELPERS_HPP

#include <nandina/theme/design_system.hpp>
#include <nandina/widget/authoring.hpp>
#include <nandina/widget/builtin_component_traits.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/surface.hpp>

#include <memory>
#include <string>
#include <utility>

namespace nandina::doc_snapshots
{
    [[nodiscard]] inline auto section_caption(const widget::BuildContext& ui, std::string text)
        -> std::shared_ptr<widget::Label> {
        return ui.make<widget::Label>(std::move(text))
            .typography_role(theme::TypographyRole::caption)
            .color_token(theme::ColorToken::muted_foreground)
            .build();
    }

    [[nodiscard]] inline auto field_block(
        const widget::BuildContext& ui,
        std::string title,
        std::shared_ptr<scene::NanControl> control,
        const float gap = 6.0F
    ) -> std::shared_ptr<scene::NanControl> {
        return ui.column(section_caption(ui, std::move(title)), std::move(control))
            .gap(gap)
            .width(widget::authoring::fill)
            .build();
    }

    /// 统一预览画框：柔和外留白 + 带 1px 语义边框的圆角卡片容器。
    [[nodiscard]] inline auto make_preview_frame(
        const widget::BuildContext& ui,
        std::shared_ptr<scene::NanControl> body,
        const float pad = 22.0F
    ) -> std::shared_ptr<scene::NanControl> {
        auto frame =
            ui.surface(std::move(body))
                .box_style(
                    theme::BoxStyle {
                        .fill = theme::ThemeColor::token(theme::ColorToken::surface),
                        .border = theme::ThemeColor::token(theme::ColorToken::border),
                        .border_width = theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                        .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_lg),
                    }
                )
                .padding(foundation::NanInsets::all(pad))
                .width(widget::authoring::fill)
                .height(widget::authoring::fill)
                .build();
        return ui.padding(foundation::NanInsets::all(16.0F), std::move(frame))
            .width(widget::authoring::fill)
            .height(widget::authoring::fill)
            .build();
    }

} // namespace nandina::doc_snapshots

#endif // NANDINA_DOC_SNAPSHOTS_SCENE_HELPERS_HPP
