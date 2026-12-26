//
// probe/doc_snapshots/scenes_display — 内容与展示类组件文档预览场景（10 个组件）。
//
// 覆盖 Label / Image / Avatar / Badge / Chip / Divider / ProgressBar / Spinner /
// Skeleton / EmptyState，用于 docs/components/<id>.md 文档配图与交互预览。
//

#include "scene_helpers.hpp"
#include "scene_registry.hpp"

#include <nandina/foundation/geometry.hpp>
#include <nandina/text/text_layout.hpp>
#include <nandina/theme/design_system.hpp>
#include <nandina/widget/authoring.hpp>
#include <nandina/widget/avatar.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/builtin_component_traits.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/chip.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/empty_state.hpp>
#include <nandina/widget/image.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/progress_bar.hpp>
#include <nandina/widget/skeleton.hpp>
#include <nandina/widget/spinner.hpp>
#include <nandina/widget/surface.hpp>

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nandina::doc_snapshots
{
    namespace
    {
        using foundation::NanInsets;
        using text::TextOverflow;
        using text::TextWrap;
        using theme::BadgeTone;
        using theme::BadgeTreatment;
        using theme::ButtonTone;
        using theme::ButtonTreatment;
        using theme::ColorToken;
        using theme::ScalarToken;
        using theme::TextAlign;
        using theme::ThemeColor;
        using theme::ThemeScalar;
        using theme::TypographyRole;
        using widget::AvatarInitials;
        using widget::Divider;
        using widget::ImageLoadMode;
        using widget::ImageScale;
        using widget::LayoutAlignment;
        using widget::SkeletonVariant;
        using widget::authoring::fill;
        using widget::authoring::percent;

        [[nodiscard]] auto make_bordered_box(
            const widget::BuildContext& ui,
            std::shared_ptr<scene::NanControl> child,
            const ColorToken fill_token = ColorToken::background,
            const NanInsets pad = NanInsets::all(12.0F)
        ) -> std::shared_ptr<scene::NanControl> {
            return ui.surface(std::move(child))
                .box_style(
                    theme::BoxStyle {
                        .fill = ThemeColor::token(fill_token),
                        .border = ThemeColor::token(ColorToken::border),
                        .border_width = ThemeScalar::token(ScalarToken::border_thin),
                        .radius = ThemeScalar::token(ScalarToken::radius_md),
                    }
                )
                .padding(pad)
                .width(fill)
                .build();
        }

        // ─── 1. Label ───────────────────────────────────────────────────────────
        auto build_label_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto role_row = [&](std::string tag, std::string sample, const TypographyRole role) {
                return ui
                    .row(
                        ui.make<widget::Label>(std::move(tag))
                            .typography_role(TypographyRole::caption)
                            .color_token(ColorToken::muted_foreground)
                            .width(64.0F),
                        ui.make<widget::Label>(std::move(sample))
                            .typography_role(role)
                            .color_token(ColorToken::foreground)
                    )
                    .gap(10.0F)
                    .cross_alignment(LayoutAlignment::center)
                    .width(fill)
                    .build();
            };

            auto hierarchy =
                ui.column(
                      section_caption(ui, "语义排版层级（TypographyRole）"),
                      ui.column(
                            role_row("display", "NandinaUI", TypographyRole::display),
                            role_row("heading", "桌面界面框架", TypographyRole::heading),
                            role_row("title", "组件排版规范", TypographyRole::title),
                            role_row("subtitle", "语义角色与标尺", TypographyRole::subtitle),
                            role_row("body", "正文采用 CJK 优先行高", TypographyRole::body),
                            role_row("label", "表单标签与字段标题", TypographyRole::label),
                            role_row("caption", "次要注释与时间戳说明", TypographyRole::caption)
                      )
                          .gap(6.0F)
                          .width(fill)
                )
                    .gap(10.0F)
                    .width(fill)
                    .build();

            auto color_row = [&](std::string text, const ColorToken token) {
                return ui.make<widget::Label>(std::move(text))
                    .typography_role(TypographyRole::label)
                    .color_token(token)
                    .build();
            };

            auto semantic_colors =
                ui.column(
                      section_caption(ui, "语义颜色（ColorToken）"),
                      ui.column(
                            color_row("foreground · 主要正文内容", ColorToken::foreground),
                            color_row(
                                "muted_foreground · 辅助说明文字",
                                ColorToken::muted_foreground
                            ),
                            color_row("primary · 品牌强调与关键提示", ColorToken::primary),
                            color_row("error · 校验失败与错误警示", ColorToken::error)
                      )
                          .gap(8.0F)
                          .width(fill)
                )
                    .gap(8.0F)
                    .width(fill)
                    .build();

            auto wrapped_sample = make_bordered_box(
                ui,
                ui.make<widget::Label>(
                      "NandinaUI 内置 FreeType、HarfBuzz 与 FriBidi 文本整形管线，在有限宽度容器内自动折行，并在超过最大行数时于末尾截断显示省略号，保证多语言卡片布局整齐稳定。"
                )
                    .typography_role(TypographyRole::label)
                    .color_token(ColorToken::foreground)
                    .text_wrap(TextWrap::wrap)
                    .text_overflow(TextOverflow::ellipsis)
                    .max_lines(2)
                    .width(fill)
                    .build(),
                ColorToken::background,
                NanInsets::all(12.0F)
            );

            auto right_col = ui.column(
                                   std::move(semantic_colors),
                                   ui.make<widget::Divider>().width(fill),
                                   field_block(
                                       ui,
                                       "折行与截断（TextWrap::wrap + ellipsis, max_lines = 2）",
                                       std::move(wrapped_sample),
                                       8.0F
                                   )
            )
                                 .gap(14.0F)
                                 .width(fill)
                                 .build();

            auto layout =
                ui.row(ui.expanded(std::move(hierarchy)), ui.expanded(std::move(right_col)))
                    .gap(24.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(layout), 22.0F);
        }

        // ─── 2. Image ───────────────────────────────────────────────────────────
        auto build_image_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto make_image_card = [&](std::string title,
                                       std::string source,
                                       const ImageScale scale_mode,
                                       const bool custom_anchor) {
                auto img = ui.make<widget::Image>(std::move(source))
                               .image_scale(scale_mode)
                               .width(fill)
                               .height(144.0F)
                               .configure([](widget::Image& image) {
                                   image.set_load_mode(ImageLoadMode::synchronous);
                               });
                if (custom_anchor) {
                    img.cover_anchor(percent(50), percent(15));
                }
                auto frame =
                    make_bordered_box(ui, img.build(), ColorToken::muted, NanInsets::all(4.0F));
                return ui.expanded(field_block(ui, std::move(title), std::move(frame), 8.0F))
                    .build();
            };

            auto gallery = ui.row(
                                 make_image_card(
                                     "contain（完整放入留白 · cover_1）",
                                     "res://images/nandina_cover_1.jpg",
                                     ImageScale::contain,
                                     false
                                 ),
                                 make_image_card(
                                     "cover（默认居中 50%, 50% · logo_1）",
                                     "res://images/nandina_logo_1.jpg",
                                     ImageScale::cover,
                                     false
                                 ),
                                 make_image_card(
                                     "cover · anchor(50%, 15%)（logo_1）",
                                     "res://images/nandina_logo_1.jpg",
                                     ImageScale::cover,
                                     true
                                 )
            )
                               .gap(16.0F)
                               .width(fill)
                               .build();

            auto content =
                ui.column(
                      section_caption(
                          ui,
                          "资源加载（res://）与缩放裁切模式（ImageScale::contain / cover + cover_anchor）"
                      ),
                      std::move(gallery)
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 22.0F);
        }

        // ─── 3. Avatar ──────────────────────────────────────────────────────────
        auto build_avatar_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto mode_item =
                [&](std::string name, const AvatarInitials mode, std::string mode_caption) {
                    auto display_name = name;
                    return ui
                        .column(
                            ui.make<widget::Avatar>(std::move(name)).initials_mode(mode),
                            ui.make<widget::Label>(std::move(display_name))
                                .typography_role(TypographyRole::label)
                                .color_token(ColorToken::foreground),
                            section_caption(ui, std::move(mode_caption))
                        )
                        .gap(4.0F)
                        .cross_alignment(LayoutAlignment::center)
                        .build();
                };

            auto initials_row = ui.row(
                                      mode_item("陈默", AvatarInitials::first, "first → 陈"),
                                      mode_item("林 晚晴", AvatarInitials::words, "words → 林晚"),
                                      mode_item("Ada Lovelace", AvatarInitials::first, "first → A"),
                                      mode_item("Ada Lovelace", AvatarInitials::words, "words → AL")
            )
                                    .gap(36.0F)
                                    .cross_alignment(LayoutAlignment::center)
                                    .build();

            auto size_item = [&](std::string name,
                                 const float box_size,
                                 const float font_size,
                                 const bool apply_override,
                                 std::string caption) {
                auto avatar =
                    ui.make<widget::Avatar>(std::move(name)).initials_mode(AvatarInitials::words);
                if (apply_override) {
                    avatar.configure([box_size, font_size](widget::Avatar& a) {
                        theme::AvatarRecipeRule rule {};
                        rule.label_font_size = ThemeScalar::literal(font_size);
                        rule.metrics_box_size = ThemeScalar::literal(box_size);
                        a.set_override(std::move(rule));
                    });
                }
                return ui.column(std::move(avatar), section_caption(ui, std::move(caption)))
                    .gap(8.0F)
                    .cross_alignment(LayoutAlignment::center)
                    .build();
            };

            auto sizes_row = ui.row(
                                   size_item("周 远", 28.0F, 11.0F, true, "28px（紧凑列表）"),
                                   size_item("张 伟", 40.0F, 14.0F, false, "40px（默认尺寸）"),
                                   size_item("Grace Hopper", 56.0F, 20.0F, true, "56px（个人资料）")
            )
                                 .gap(40.0F)
                                 .cross_alignment(LayoutAlignment::end)
                                 .build();

            auto content =
                ui.column(
                      section_caption(ui, "首字母提取模式（AvatarInitials::first / words）"),
                      std::move(initials_row),
                      ui.make<widget::Divider>().width(fill),
                      section_caption(ui, "尺寸覆盖（AvatarRecipeRule::metrics_box_size）"),
                      std::move(sizes_row)
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 22.0F);
        }

        // ─── 4. Badge ───────────────────────────────────────────────────────────
        auto build_badge_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto tone_row = [&](const BadgeTreatment treatment) {
                return ui
                    .row(
                        ui.make<widget::Badge>("中性 Neutral")
                            .tone(BadgeTone::neutral)
                            .treatment(treatment),
                        ui.make<widget::Badge>("主要 Primary")
                            .tone(BadgeTone::primary)
                            .treatment(treatment),
                        ui.make<widget::Badge>("成功 Success")
                            .tone(BadgeTone::success)
                            .treatment(treatment),
                        ui.make<widget::Badge>("警告 Warning")
                            .tone(BadgeTone::warning)
                            .treatment(treatment),
                        ui.make<widget::Badge>("危险 Danger")
                            .tone(BadgeTone::danger)
                            .treatment(treatment),
                        ui.make<widget::Badge>("信息 Info")
                            .tone(BadgeTone::info)
                            .treatment(treatment)
                    )
                    .gap(10.0F)
                    .cross_alignment(LayoutAlignment::center)
                    .build();
            };

            auto content =
                ui.column(
                      section_caption(ui, "实心填充（BadgeTreatment::filled · 6 种语义色）"),
                      tone_row(BadgeTreatment::filled),
                      ui.make<widget::Divider>().width(fill),
                      section_caption(ui, "描边轮廓（BadgeTreatment::outlined · 6 种语义色）"),
                      tone_row(BadgeTreatment::outlined)
                )
                    .gap(14.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 22.0F);
        }

        // ─── 5. Chip ────────────────────────────────────────────────────────────
        auto build_chip_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto static_row = ui.row(
                                    ui.make<widget::Chip>("C++26"),
                                    ui.make<widget::Chip>("Meson"),
                                    ui.make<widget::Chip>("SDL3"),
                                    ui.make<widget::Chip>("HarfBuzz"),
                                    ui.make<widget::Chip>("保留模式渲染")
            )
                                  .gap(10.0F)
                                  .cross_alignment(LayoutAlignment::center)
                                  .build();

            auto removable_row = ui.row(
                                       ui.make<widget::Chip>("模块：文本排版").removable(true),
                                       ui.make<widget::Chip>("优先级：高").removable(true),
                                       ui.make<widget::Chip>("里程碑：v1.0").removable(true),
                                       ui.make<widget::Chip>("仅看未关闭").removable(true)
            )
                                     .gap(10.0F)
                                     .cross_alignment(LayoutAlignment::center)
                                     .build();

            auto disabled_row =
                ui.row(
                      ui.make<widget::Chip>("平台：Linux").removable(true).disabled(true),
                      ui.make<widget::Chip>("默认分支：main").removable(true).disabled(true),
                      ui.make<widget::Chip>("只读标签").disabled(true)
                )
                    .gap(10.0F)
                    .cross_alignment(LayoutAlignment::center)
                    .build();

            auto content =
                ui.column(
                      section_caption(ui, "静态标签（removable = false）"),
                      std::move(static_row),
                      ui.make<widget::Divider>().width(fill),
                      section_caption(ui, "可移除筛选标签（removable = true）"),
                      std::move(removable_row),
                      ui.make<widget::Divider>().width(fill),
                      section_caption(ui, "禁用态（removable = true / disabled = true）"),
                      std::move(disabled_row)
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 22.0F);
        }

        // ─── 6. Divider ─────────────────────────────────────────────────────────
        auto build_divider_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto pattern_row = [&](std::string label, const Divider::Pattern pattern) {
                auto line =
                    ui.make<widget::Divider>().width(fill).configure([pattern](widget::Divider& d) {
                        d.set_orientation(Divider::Orientation::horizontal);
                        d.set_pattern(pattern);
                    });
                return ui
                    .row(
                        ui.make<widget::Label>(std::move(label))
                            .typography_role(TypographyRole::caption)
                            .color_token(ColorToken::muted_foreground)
                            .width(184.0F),
                        ui.expanded(std::move(line))
                    )
                    .gap(14.0F)
                    .cross_alignment(LayoutAlignment::center)
                    .width(fill)
                    .build();
            };

            auto v_divider = [&](const Divider::Pattern pattern) {
                return ui.make<widget::Divider>()
                    .height(18.0F)
                    .configure([pattern](widget::Divider& d) {
                        d.set_orientation(Divider::Orientation::vertical);
                        d.set_pattern(pattern);
                    })
                    .build();
            };

            auto toolbar = make_bordered_box(
                ui,
                ui.row(
                      ui.make<widget::Label>("文件").typography_role(TypographyRole::label),
                      v_divider(Divider::Pattern::solid),
                      ui.make<widget::Label>("编辑").typography_role(TypographyRole::label),
                      v_divider(Divider::Pattern::solid),
                      ui.make<widget::Label>("视图").typography_role(TypographyRole::label),
                      v_divider(Divider::Pattern::dashed),
                      ui.make<widget::Label>("导出图像").typography_role(TypographyRole::label),
                      v_divider(Divider::Pattern::double_line),
                      ui.make<widget::Label>("缩放 200%")
                          .typography_role(TypographyRole::label)
                          .color_token(ColorToken::muted_foreground)
                )
                    .gap(14.0F)
                    .cross_alignment(LayoutAlignment::center)
                    .build(),
                ColorToken::background,
                NanInsets::symmetric(14.0F, 10.0F)
            );

            auto content =
                ui.column(
                      section_caption(ui, "水平分隔线线型（Divider::Pattern）"),
                      ui.column(
                            pattern_row("solid（实线）", Divider::Pattern::solid),
                            pattern_row("dashed（虚线）", Divider::Pattern::dashed),
                            pattern_row("double_line（双实线）", Divider::Pattern::double_line),
                            pattern_row("double_dashed（双虚线）", Divider::Pattern::double_dashed)
                      )
                          .gap(12.0F)
                          .width(fill),
                      section_caption(ui, "垂直工具栏分隔（Divider::Orientation::vertical）"),
                      std::move(toolbar)
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 22.0F);
        }

        // ─── 7. ProgressBar ─────────────────────────────────────────────────────
        auto build_progress_bar_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto progress_row = [&](std::string title,
                                    std::string status_text,
                                    std::shared_ptr<scene::NanControl> bar) {
                auto header = ui.row(
                                    ui.make<widget::Label>(std::move(title))
                                        .typography_role(TypographyRole::label)
                                        .color_token(ColorToken::foreground),
                                    ui.expanded(ui.make<widget::Label>(std::move(status_text))
                                                    .typography_role(TypographyRole::caption)
                                                    .color_token(ColorToken::muted_foreground)
                                                    .text_align(TextAlign::end)
                                                    .width(fill))
                )
                                  .gap(12.0F)
                                  .cross_alignment(LayoutAlignment::center)
                                  .width(fill)
                                  .build();
                return ui.column(std::move(header), std::move(bar)).gap(6.0F).width(fill).build();
            };

            auto content =
                ui.column(
                      section_caption(ui, "确定进度、禁用态与不定长循环（ProgressBar）"),
                      progress_row(
                          "下载依赖资源",
                          "25%",
                          ui.make<widget::ProgressBar>(0.25F).width(fill).build()
                      ),
                      progress_row(
                          "编译着色器与字体缓存",
                          "68%",
                          ui.make<widget::ProgressBar>(0.68F).width(fill).build()
                      ),
                      progress_row(
                          "打包静态资源索引",
                          "100%",
                          ui.make<widget::ProgressBar>(1.0F).width(fill).build()
                      ),
                      progress_row(
                          "已暂停同步（disabled = true）",
                          "45%",
                          ui.make<widget::ProgressBar>(0.45F).disabled(true).width(fill).build()
                      ),
                      progress_row(
                          "等待远端服务响应（indeterminate = true）",
                          "进行中…",
                          ui.make<widget::ProgressBar>(0.0F).indeterminate(true).width(fill).build()
                      )
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 22.0F);
        }

        // ─── 8. Spinner ─────────────────────────────────────────────────────────
        auto build_spinner_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto inline_row = make_bordered_box(
                ui,
                ui.row(
                      ui.make<widget::Spinner>("正在加载"),
                      ui.make<widget::Label>("正在加载…")
                          .typography_role(TypographyRole::label)
                          .color_token(ColorToken::foreground),
                      ui.expanded(ui.make<widget::Label>("默认直径 16px · 描边 2px")
                                      .typography_role(TypographyRole::caption)
                                      .color_token(ColorToken::muted_foreground)
                                      .text_align(TextAlign::end)
                                      .width(fill))
                )
                    .gap(10.0F)
                    .cross_alignment(LayoutAlignment::center)
                    .width(fill)
                    .build(),
                ColorToken::background,
                NanInsets::symmetric(14.0F, 10.0F)
            );

            auto styled_spinner = [&](std::string label,
                                      const std::optional<ColorToken> color_override,
                                      const bool is_disabled,
                                      std::string caption) {
                auto spinner = ui.make<widget::Spinner>(std::move(label))
                                   .disabled(is_disabled)
                                   .configure([color_override](widget::Spinner& s) {
                                       theme::SpinnerRecipeRule rule {};
                                       rule.metrics_diameter = ThemeScalar::literal(28.0F);
                                       rule.metrics_thickness = ThemeScalar::literal(3.0F);
                                       if (color_override.has_value()) {
                                           rule.indicator = ThemeColor::token(*color_override);
                                       }
                                       s.set_override(std::move(rule));
                                   });
                return ui
                    .expanded(ui.column(std::move(spinner), section_caption(ui, std::move(caption)))
                                  .gap(10.0F)
                                  .cross_alignment(LayoutAlignment::center)
                                  .width(fill))
                    .build();
            };

            auto variants_row =
                ui.row(
                      styled_spinner("主要加载中", std::nullopt, false, "28px · primary"),
                      styled_spinner("校验通过", ColorToken::success, false, "28px · success"),
                      styled_spinner("重试同步", ColorToken::error, false, "28px · error"),
                      styled_spinner("已停用", std::nullopt, true, "28px · disabled")
                )
                    .gap(16.0F)
                    .cross_alignment(LayoutAlignment::center)
                    .width(fill)
                    .build();

            auto content =
                ui.column(
                      section_caption(ui, "内联加载提示（默认 16px）"),
                      std::move(inline_row),
                      ui.make<widget::Divider>().width(fill),
                      section_caption(ui, "放大尺寸、语义色覆盖与禁用态（SpinnerRecipeRule）"),
                      std::move(variants_row)
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 22.0F);
        }

        // ─── 9. Skeleton ────────────────────────────────────────────────────────
        auto build_skeleton_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto article_card = make_bordered_box(
                ui,
                ui.column(
                      section_caption(ui, "文章卡片骨架（rectangle + text × 3）"),
                      ui.make<widget::Skeleton>(SkeletonVariant::rectangle)
                          .width(fill)
                          .height(92.0F),
                      ui.make<widget::Skeleton>(SkeletonVariant::rectangle)
                          .width(180.0F)
                          .height(16.0F),
                      ui.make<widget::Skeleton>(SkeletonVariant::text)
                          .width(fill)
                          .configure([](widget::Skeleton& s) { s.set_lines(3); })
                )
                    .gap(12.0F)
                    .width(fill)
                    .build(),
                ColorToken::background,
                NanInsets::all(16.0F)
            );

            auto avatar_placeholder = ui.make<widget::Skeleton>(SkeletonVariant::rectangle)
                                          .width(48.0F)
                                          .height(48.0F)
                                          .configure([](widget::Skeleton& s) {
                                              theme::SkeletonRecipeRule rule {};
                                              rule.surface_radius =
                                                  ThemeScalar::token(ScalarToken::radius_full);
                                              s.set_override(std::move(rule));
                                          });

            auto profile_header =
                ui.row(
                      std::move(avatar_placeholder),
                      ui.expanded(ui.column(
                                        ui.make<widget::Skeleton>(SkeletonVariant::rectangle)
                                            .width(132.0F)
                                            .height(14.0F),
                                        ui.make<widget::Skeleton>(SkeletonVariant::rectangle)
                                            .width(88.0F)
                                            .height(10.0F)
                      )
                                      .gap(8.0F)
                                      .width(fill))
                )
                    .gap(12.0F)
                    .cross_alignment(LayoutAlignment::center)
                    .width(fill)
                    .build();

            auto profile_actions = ui.row(
                                         ui.make<widget::Skeleton>(SkeletonVariant::rectangle)
                                             .width(84.0F)
                                             .height(28.0F),
                                         ui.make<widget::Skeleton>(SkeletonVariant::rectangle)
                                             .width(68.0F)
                                             .height(28.0F)
            )
                                       .gap(10.0F)
                                       .build();

            auto profile_card = make_bordered_box(
                ui,
                ui.column(
                      section_caption(ui, "成员资料骨架（圆形头像 + 多行简介）"),
                      std::move(profile_header),
                      ui.make<widget::Divider>().width(fill),
                      ui.make<widget::Skeleton>(SkeletonVariant::text)
                          .width(fill)
                          .configure([](widget::Skeleton& s) { s.set_lines(3); }),
                      std::move(profile_actions)
                )
                    .gap(12.0F)
                    .width(fill)
                    .build(),
                ColorToken::background,
                NanInsets::all(16.0F)
            );

            auto layout =
                ui.row(ui.expanded(std::move(article_card)), ui.expanded(std::move(profile_card)))
                    .gap(18.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(layout), 22.0F);
        }

        // ─── 10. EmptyState ─────────────────────────────────────────────────────
        auto build_empty_state_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto icon_badge =
                ui.surface(ui.center(ui.make<widget::Label>("+")
                                         .typography_role(TypographyRole::heading)
                                         .color_token(ColorToken::primary))
                               .width(fill)
                               .height(fill))
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(ColorToken::muted),
                            .border = ThemeColor::token(ColorToken::border),
                            .border_width = ThemeScalar::token(ScalarToken::border_thin),
                            .radius = ThemeScalar::token(ScalarToken::radius_full),
                        }
                    )
                    .width(48.0F)
                    .height(48.0F)
                    .build();

            auto action_button = ui.make<widget::Button>("新建项目")
                                     .tone(ButtonTone::primary)
                                     .treatment(ButtonTreatment::filled)
                                     .build();

            auto empty =
                ui.make<widget::EmptyState>(
                      "暂无匹配的项目",
                      "当前筛选条件下还没有可展示的项目。你可以调整搜索关键词，或直接新建一个工作区项目。"
                )
                    .width(460.0F)
                    .build();
            empty->set_icon(std::move(icon_badge));
            empty->set_action(std::move(action_button));

            auto centered = ui.center(std::move(empty)).width(fill).height(fill).build();
            return make_preview_frame(ui, std::move(centered), 22.0F);
        }

    } // namespace

    void register_display_scenes(std::vector<SnapshotScene>& out) {
        out.push_back(
            SnapshotScene {
                .id = "label",
                .title = "Label",
                .category = "内容与展示",
                .width = 780,
                .height = 360,
                .settle_frames = 4,
                .build = build_label_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "image",
                .title = "Image",
                .category = "内容与展示",
                .width = 780,
                .height = 296,
                .settle_frames = 4,
                .build = build_image_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "avatar",
                .title = "Avatar",
                .category = "内容与展示",
                .width = 760,
                .height = 336,
                .settle_frames = 4,
                .build = build_avatar_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "badge",
                .title = "Badge",
                .category = "内容与展示",
                .width = 780,
                .height = 240,
                .settle_frames = 4,
                .build = build_badge_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "chip",
                .title = "Chip",
                .category = "内容与展示",
                .width = 760,
                .height = 316,
                .settle_frames = 4,
                .build = build_chip_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "divider",
                .title = "Divider",
                .category = "内容与展示",
                .width = 760,
                .height = 300,
                .settle_frames = 4,
                .build = build_divider_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "progress_bar",
                .title = "ProgressBar",
                .category = "内容与展示",
                .width = 760,
                .height = 336,
                .settle_frames = 8,
                .build = build_progress_bar_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "spinner",
                .title = "Spinner",
                .category = "内容与展示",
                .width = 760,
                .height = 268,
                .settle_frames = 6,
                .build = build_spinner_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "skeleton",
                .title = "Skeleton",
                .category = "内容与展示",
                .width = 780,
                .height = 340,
                .settle_frames = 4,
                .build = build_skeleton_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "empty_state",
                .title = "EmptyState",
                .category = "内容与展示",
                .width = 720,
                .height = 320,
                .settle_frames = 4,
                .build = build_empty_state_scene,
            }
        );
    }

} // namespace nandina::doc_snapshots
