//
// probe/doc_snapshots/scenes_navigation — 导航、折叠与交互反馈组件文档预览场景
// （Tabs / Breadcrumb / Pagination / Collapsible / Accordion /
//   PointerArea & GestureArea / Alert）。
//

#include "scene_helpers.hpp"
#include "scene_registry.hpp"

#include <nandina/theme/design_system.hpp>
#include <nandina/widget/accordion.hpp>
#include <nandina/widget/alert.hpp>
#include <nandina/widget/authoring.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/breadcrumb.hpp>
#include <nandina/widget/builtin_component_traits.hpp>
#include <nandina/widget/collapsible.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/gesture_area.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/pagination.hpp>
#include <nandina/widget/pointer_area.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/tabs.hpp>

#include <cmath>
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
        using theme::AlertTone;
        using theme::BadgeTone;
        using theme::BadgeTreatment;
        using theme::ColorToken;
        using theme::ScalarToken;
        using theme::ThemeColor;
        using theme::ThemeScalar;
        using theme::TypographyRole;
        using widget::authoring::fill;

        [[nodiscard]] auto make_bordered_box_style(
            const ColorToken fill_token = ColorToken::background,
            const ScalarToken radius_token = ScalarToken::radius_md
        ) -> theme::BoxStyle {
            return theme::BoxStyle {
                .fill = ThemeColor::token(fill_token),
                .border = ThemeColor::token(ColorToken::border),
                .border_width = ThemeScalar::token(ScalarToken::border_thin),
                .radius = ThemeScalar::token(radius_token),
            };
        }

        [[nodiscard]] auto
        make_kv_row(const widget::BuildContext& ui, std::string key, std::string value)
            -> std::shared_ptr<scene::NanControl> {
            return ui
                .row(
                    ui.make<widget::Label>(std::move(key))
                        .typography_role(TypographyRole::label)
                        .color_token(ColorToken::muted_foreground)
                        .width(124.0F),
                    ui.expanded(ui.make<widget::Label>(std::move(value))
                                    .typography_role(TypographyRole::label)
                                    .width(fill))
                )
                .gap(12.0F)
                .cross_alignment(widget::LayoutAlignment::center)
                .width(fill)
                .build();
        }

        // ─── 1. Tabs ────────────────────────────────────────────────────────────
        auto build_tabs_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto tabs = ui.make<widget::Tabs>(
                              std::vector<std::string> {"概览", "属性规格", "无障碍", "已归档"},
                              1
            )
                            .width(fill)
                            .build();
            tabs->set_tab_disabled(3, true);

            auto panel_title = ui.make<widget::Label>("属性规格")
                                   .typography_role(TypographyRole::subtitle)
                                   .build();
            auto panel_badge = ui.make<widget::Badge>("当前选中 · 索引 1")
                                   .tone(BadgeTone::primary)
                                   .treatment(BadgeTreatment::outlined)
                                   .build();
            auto panel_desc =
                ui.make<widget::Label>(
                      "支持 set_selected_index() 静默同步、select() 用户激活与 "
                      "set_tab_disabled() 单项禁用；选中下划线会平滑过渡到当前激活标签。"
                )
                    .color_token(ColorToken::muted_foreground)
                    .text_wrap(theme::TextWrap::wrap)
                    .width(fill)
                    .build();

            std::weak_ptr<widget::Label> weak_title = panel_title;
            std::weak_ptr<widget::Badge> weak_badge = panel_badge;
            std::weak_ptr<widget::Label> weak_desc = panel_desc;
            tabs->set_on_change([weak_title, weak_badge, weak_desc](const int index) {
                const auto title = weak_title.lock();
                const auto badge = weak_badge.lock();
                const auto desc = weak_desc.lock();
                if (!title || !badge || !desc) {
                    return;
                }
                if (index == 0) {
                    title->set_text("概览");
                    badge->set_text("当前选中 · 索引 0");
                    desc->set_text(
                        "Tabs 提供水平单选标签条与滑动指示器，适合在同一页面视图内切换并列分组内容。"
                    );
                }
                else if (index == 1) {
                    title->set_text("属性规格");
                    badge->set_text("当前选中 · 索引 1");
                    desc->set_text(
                        "支持 set_selected_index() 静默同步、select() 用户激活与 "
                        "set_tab_disabled() 单项禁用；选中下划线会平滑过渡到当前激活标签。"
                    );
                }
                else if (index == 2) {
                    title->set_text("无障碍");
                    badge->set_text("当前选中 · 索引 2");
                    desc->set_text(
                        "内置 RovingFocus 键盘漫游（左右方向键、Home / End），自动跳过已禁用标签项。"
                    );
                }
            });

            auto panel_header = ui.row(panel_title, panel_badge)
                                    .gap(10.0F)
                                    .cross_alignment(widget::LayoutAlignment::center)
                                    .width(fill)
                                    .build();

            auto panel_tags = ui.wrap(
                                    ui.make<widget::Badge>("方向键 ← / → 漫游")
                                        .tone(BadgeTone::neutral)
                                        .treatment(BadgeTreatment::outlined),
                                    ui.make<widget::Badge>("Home / End 首尾跳转")
                                        .tone(BadgeTone::neutral)
                                        .treatment(BadgeTreatment::outlined),
                                    ui.make<widget::Badge>("第 4 项已禁用")
                                        .tone(BadgeTone::warning)
                                        .treatment(BadgeTreatment::outlined)
            )
                                  .gap(8.0F)
                                  .width(fill)
                                  .build();

            auto panel_body = ui.column(std::move(panel_header), panel_desc, std::move(panel_tags))
                                  .gap(10.0F)
                                  .width(fill)
                                  .build();

            auto panel = ui.surface(std::move(panel_body))
                             .box_style(make_bordered_box_style())
                             .padding(NanInsets::all(16.0F))
                             .width(fill)
                             .build();

            auto content =
                ui.column(
                      section_caption(
                          ui,
                          "水平标签栏：默认选中「属性规格」，第 4 项通过 set_tab_disabled(3, true) 禁用"
                      ),
                      tabs,
                      std::move(panel)
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 22.0F);
        }

        // ─── 2. Breadcrumb ──────────────────────────────────────────────────────
        auto build_breadcrumb_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto noop = [] {};

            auto default_crumb = ui.make<widget::Breadcrumb>().width(fill).build();
            default_crumb->add_item("首页", noop);
            default_crumb->add_item("组件手册", noop);
            default_crumb->add_item("导航与切换", noop);
            default_crumb->add_item("Breadcrumb");

            auto custom_crumb = ui.make<widget::Breadcrumb>().width(fill).build();
            custom_crumb->set_separator("›");
            custom_crumb->add_item("工作区", noop);
            custom_crumb->add_item("NandinaUI", noop);
            custom_crumb->add_item("docs", noop);
            custom_crumb->add_item("components");

            auto default_bar = ui.surface(default_crumb)
                                   .box_style(make_bordered_box_style())
                                   .padding(NanInsets::symmetric(14.0F, 10.0F))
                                   .width(fill)
                                   .build();

            auto custom_bar = ui.surface(custom_crumb)
                                  .box_style(make_bordered_box_style())
                                  .padding(NanInsets::symmetric(14.0F, 10.0F))
                                  .width(fill)
                                  .build();

            auto content = ui.column(
                                 field_block(
                                     ui,
                                     "默认分隔符（/）— 前置层级为可点击链接，末项为当前页纯文本",
                                     std::move(default_bar),
                                     8.0F
                                 ),
                                 ui.make<widget::Divider>().width(fill),
                                 field_block(
                                     ui,
                                     "自定义分隔符（set_separator(\"›\")）— 适配路径与文档目录层级",
                                     std::move(custom_bar),
                                     8.0F
                                 )
            )
                               .gap(14.0F)
                               .width(fill)
                               .build();

            return make_preview_frame(ui, std::move(content), 24.0F);
        }

        // ─── 3. Pagination ──────────────────────────────────────────────────────
        auto build_pagination_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto short_pager = ui.make<widget::Pagination>(5, 2).build();
            auto ellipsis_pager = ui.make<widget::Pagination>(24, 12).build();
            auto disabled_pager = ui.make<widget::Pagination>(10, 1).disabled(true).build();

            auto content = ui.column(
                                 field_block(
                                     ui,
                                     "短页码全展开（page_count = 5, current = 2）",
                                     std::move(short_pager),
                                     8.0F
                                 ),
                                 ui.make<widget::Divider>().width(fill),
                                 field_block(
                                     ui,
                                     "多页码省略号折叠（page_count = 24, current = 12）",
                                     std::move(ellipsis_pager),
                                     8.0F
                                 ),
                                 ui.make<widget::Divider>().width(fill),
                                 field_block(
                                     ui,
                                     "禁用态（page_count = 10, current = 1, disabled = true）",
                                     std::move(disabled_pager),
                                     8.0F
                                 )
            )
                               .gap(14.0F)
                               .width(fill)
                               .build();

            return make_preview_frame(ui, std::move(content), 24.0F);
        }

        // ─── 4. Collapsible ─────────────────────────────────────────────────────
        auto build_collapsible_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto detail_rows =
                ui.column(
                      make_kv_row(ui, "构建工具链", "Meson + Ninja（C++26）"),
                      ui.make<widget::Divider>().width(fill),
                      make_kv_row(ui, "文本整形管线", "FreeType + HarfBuzz + FriBidi"),
                      ui.make<widget::Divider>().width(fill),
                      make_kv_row(ui, "渲染后端", "SDL3 GPU SDF / CPU 2D 双路径")
                )
                    .gap(8.0F)
                    .width(fill)
                    .build();

            auto detail_card =
                ui.surface(std::move(detail_rows))
                    .box_style(make_bordered_box_style(ColorToken::surface, ScalarToken::radius_sm))
                    .padding(NanInsets::symmetric(14.0F, 12.0F))
                    .width(fill)
                    .build();

            auto expanded_section = ui.make<widget::Collapsible>("构建与渲染管线详情（已展开）")
                                        .child(std::move(detail_card))
                                        .gap(8.0F)
                                        .width(fill)
                                        .build();
            expanded_section->set_open(true);

            auto collapsed_body =
                ui.surface(
                      ui.make<widget::Label>(
                            "触发器复用 Button 的键盘焦点与按压状态，并通过语义树暴露 expanded 状态。"
                      )
                          .color_token(ColorToken::muted_foreground)
                          .text_wrap(theme::TextWrap::wrap)
                          .width(fill)
                )
                    .box_style(make_bordered_box_style(ColorToken::surface, ScalarToken::radius_sm))
                    .padding(NanInsets::symmetric(14.0F, 10.0F))
                    .width(fill)
                    .build();

            auto collapsed_section = ui.make<widget::Collapsible>("无障碍与焦点管理说明（已收起）")
                                         .child(std::move(collapsed_body))
                                         .gap(8.0F)
                                         .width(fill)
                                         .build();
            collapsed_section->set_open(false);

            auto first_box = ui.surface(expanded_section)
                                 .box_style(make_bordered_box_style())
                                 .padding(NanInsets::symmetric(12.0F, 8.0F))
                                 .width(fill)
                                 .build();

            auto second_box = ui.surface(collapsed_section)
                                  .box_style(make_bordered_box_style())
                                  .padding(NanInsets::symmetric(12.0F, 8.0F))
                                  .width(fill)
                                  .build();

            auto content =
                ui.column(
                      section_caption(
                          ui,
                          "独立折叠面板：首项展开（set_open(true)）呈现键值详情卡，次项收起为紧凑触发条"
                      ),
                      std::move(first_box),
                      std::move(second_box)
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 22.0F);
        }

        // ─── 5. Accordion ───────────────────────────────────────────────────────
        auto build_accordion_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto make_answer = [&ui](std::string text) -> std::shared_ptr<scene::NanControl> {
                return ui
                    .padding(
                        NanInsets(12.0F, 12.0F, 4.0F, 10.0F),
                        ui.make<widget::Label>(std::move(text))
                            .color_token(ColorToken::muted_foreground)
                            .text_wrap(theme::TextWrap::wrap)
                            .width(fill)
                    )
                    .width(fill)
                    .build();
            };

            auto accordion = ui.make<widget::Accordion>().width(fill).build();
            accordion->set_mode(widget::AccordionMode::single);
            accordion->set_gap(4.0F);
            accordion->set_label("组件文档常见问题");
            accordion->set_sections({
                widget::AccordionSection {
                    .id = "design",
                    .title = "1. DesignSystem 与主题切换如何作用于已有控件？",
                    .content = make_answer(
                        "所有内置控件都通过 ThemeManager 读取不可变 DesignSystem 快照。"
                        "切换明暗外观或主题族时，控件按配方自动重新解析配色与度量，无需重建场景树。"
                    ),
                },
                widget::AccordionSection {
                    .id = "layout",
                    .title = "2. 为什么布局约束采用单次自顶向下测量协议？",
                    .content = make_answer(
                        "NanControl 结合最小/最大边界与显式 fill/percent 尺寸，"
                        "在同一帧内完成测量与排列，避免多轮回流抖动。"
                    ),
                },
                widget::AccordionSection {
                    .id = "a11y",
                    .title = "3. 单开模式下如何通过键盘在分组间快速导航？",
                    .content = make_answer(
                        "焦点位于任一分组标题时，可使用 Up / Down 方向键顺序漫游，"
                        "Home / End 跳转首尾分组，Enter / Space 展开或收起当前项。"
                    ),
                },
            });
            (void)accordion->set_open("design", true);

            auto framed_accordion = ui.surface(accordion)
                                        .box_style(make_bordered_box_style())
                                        .padding(NanInsets::all(10.0F))
                                        .width(fill)
                                        .build();

            auto content =
                ui.column(
                      section_caption(
                          ui,
                          "手风琴分组（AccordionMode::single）：首项「design」展开，其余两项保持收起"
                      ),
                      std::move(framed_accordion)
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 22.0F);
        }

        // ─── 6. PointerArea & GestureArea ───────────────────────────────────────
        auto build_pointer_and_gesture_areas_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            // Left: PointerArea
            auto pointer_badge = ui.make<widget::Badge>("监听中 · idle")
                                     .tone(BadgeTone::info)
                                     .treatment(BadgeTreatment::outlined)
                                     .build();
            auto pointer_readout = ui.make<widget::Label>("指针坐标：(148, 86)  ·  事件流就绪")
                                       .typography_role(TypographyRole::label)
                                       .width(fill)
                                       .build();

            auto pointer_card =
                ui.surface(
                      ui.column(
                            ui.row(
                                  ui.expanded(ui.make<widget::Label>("指针感知卡片")
                                                  .typography_role(TypographyRole::subtitle)),
                                  pointer_badge
                            )
                                .gap(8.0F)
                                .cross_alignment(widget::LayoutAlignment::center)
                                .width(fill),
                            ui.make<widget::Label>(
                                  "以捕获阶段监听指针进入、离开、移动与按下/抬起，不破坏子控件常规交互。"
                            )
                                .color_token(ColorToken::muted_foreground)
                                .text_wrap(theme::TextWrap::wrap)
                                .width(fill),
                            ui.surface(pointer_readout)
                                .box_style(make_bordered_box_style(
                                    ColorToken::surface,
                                    ScalarToken::radius_sm
                                ))
                                .padding(NanInsets::symmetric(12.0F, 9.0F))
                                .width(fill),
                            ui.wrap(
                                  ui.make<widget::Badge>("enter / leave")
                                      .tone(BadgeTone::neutral)
                                      .treatment(BadgeTreatment::outlined),
                                  ui.make<widget::Badge>("move")
                                      .tone(BadgeTone::neutral)
                                      .treatment(BadgeTreatment::outlined),
                                  ui.make<widget::Badge>("down / up")
                                      .tone(BadgeTone::neutral)
                                      .treatment(BadgeTreatment::outlined)
                            )
                                .gap(6.0F)
                                .width(fill)
                      )
                          .gap(10.0F)
                          .width(fill)
                )
                    .box_style(make_bordered_box_style())
                    .padding(NanInsets::all(16.0F))
                    .width(fill)
                    .build();

            std::weak_ptr<widget::Badge> weak_ptr_badge = pointer_badge;
            std::weak_ptr<widget::Label> weak_ptr_readout = pointer_readout;
            auto format_point = [](const foundation::NanPoint point) -> std::string {
                return "(" + std::to_string(std::lround(point.get_x())) + ", "
                    + std::to_string(std::lround(point.get_y())) + ")";
            };

            auto pointer_area =
                ui.make<widget::PointerArea>()
                    .child(std::move(pointer_card))
                    .width(fill)
                    .on_pointer_enter([weak_ptr_badge](const scene::MouseEnterEvent&) {
                        if (const auto badge = weak_ptr_badge.lock()) {
                            badge->set_text("悬停中 · hover");
                        }
                    })
                    .on_pointer_leave([weak_ptr_badge](const scene::MouseLeaveEvent&) {
                        if (const auto badge = weak_ptr_badge.lock()) {
                            badge->set_text("已离开 · idle");
                        }
                    })
                    .on_pointer_move([weak_ptr_readout,
                                      format_point](const scene::MouseMoveEvent& e) {
                        if (const auto readout = weak_ptr_readout.lock()) {
                            readout->set_text(
                                "指针坐标：" + format_point(e.screen_pos()) + "  ·  移动中"
                            );
                        }
                    })
                    .on_pointer_down([weak_ptr_badge,
                                      weak_ptr_readout,
                                      format_point](const scene::MouseButtonEvent& e) {
                        if (const auto badge = weak_ptr_badge.lock()) {
                            badge->set_text("按下 · down");
                        }
                        if (const auto readout = weak_ptr_readout.lock()) {
                            readout->set_text(
                                "指针坐标：" + format_point(e.screen_pos()) + "  ·  按下"
                            );
                        }
                    })
                    .on_pointer_up([weak_ptr_badge](const scene::MouseButtonEvent&) {
                        if (const auto badge = weak_ptr_badge.lock()) {
                            badge->set_text("抬起 · up");
                        }
                    })
                    .build();

            // Right: GestureArea
            auto gesture_badge = ui.make<widget::Badge>("已就绪 · 4 种手势")
                                     .tone(BadgeTone::primary)
                                     .treatment(BadgeTreatment::outlined)
                                     .build();
            auto gesture_readout = ui.make<widget::Label>("拖拽阈值 5px · 长按 500ms · 单击已就绪")
                                       .typography_role(TypographyRole::label)
                                       .width(fill)
                                       .build();

            auto gesture_card =
                ui.surface(
                      ui.column(
                            ui.row(
                                  ui.expanded(ui.make<widget::Label>("手势识别卡片")
                                                  .typography_role(TypographyRole::subtitle)),
                                  gesture_badge
                            )
                                .gap(8.0F)
                                .cross_alignment(widget::LayoutAlignment::center)
                                .width(fill),
                            ui.make<widget::Label>(
                                  "基于 PointerArea 扩展单击、双击、长按与拖拽手势，可按需配置阈值与时窗。"
                            )
                                .color_token(ColorToken::muted_foreground)
                                .text_wrap(theme::TextWrap::wrap)
                                .width(fill),
                            ui.surface(gesture_readout)
                                .box_style(make_bordered_box_style(
                                    ColorToken::surface,
                                    ScalarToken::radius_sm
                                ))
                                .padding(NanInsets::symmetric(12.0F, 9.0F))
                                .width(fill),
                            ui.wrap(
                                  ui.make<widget::Badge>("单击 Tap")
                                      .tone(BadgeTone::primary)
                                      .treatment(BadgeTreatment::filled),
                                  ui.make<widget::Badge>("双击")
                                      .tone(BadgeTone::neutral)
                                      .treatment(BadgeTreatment::outlined),
                                  ui.make<widget::Badge>("长按")
                                      .tone(BadgeTone::neutral)
                                      .treatment(BadgeTreatment::outlined),
                                  ui.make<widget::Badge>("拖拽")
                                      .tone(BadgeTone::neutral)
                                      .treatment(BadgeTreatment::outlined)
                            )
                                .gap(6.0F)
                                .width(fill)
                      )
                          .gap(10.0F)
                          .width(fill)
                )
                    .box_style(make_bordered_box_style())
                    .padding(NanInsets::all(16.0F))
                    .width(fill)
                    .build();

            std::weak_ptr<widget::Badge> weak_gest_badge = gesture_badge;
            std::weak_ptr<widget::Label> weak_gest_readout = gesture_readout;
            auto gesture_area =
                ui.make<widget::GestureArea>()
                    .child(std::move(gesture_card))
                    .width(fill)
                    .on_click([weak_gest_badge,
                               weak_gest_readout,
                               format_point](const scene::MouseButtonEvent& e) {
                        if (const auto badge = weak_gest_badge.lock()) {
                            badge->set_text("单击 Tap");
                        }
                        if (const auto readout = weak_gest_readout.lock()) {
                            readout->set_text("最近识别：单击 @ " + format_point(e.screen_pos()));
                        }
                    })
                    .on_double_click([weak_gest_badge,
                                      weak_gest_readout](const scene::MouseButtonEvent&) {
                        if (const auto badge = weak_gest_badge.lock()) {
                            badge->set_text("双击 Double");
                        }
                        if (const auto readout = weak_gest_readout.lock()) {
                            readout->set_text("最近识别：双击手势（300ms 窗口）");
                        }
                    })
                    .on_long_press([weak_gest_badge,
                                    weak_gest_readout](const scene::MouseButtonEvent&) {
                        if (const auto badge = weak_gest_badge.lock()) {
                            badge->set_text("长按 Long");
                        }
                        if (const auto readout = weak_gest_readout.lock()) {
                            readout->set_text("最近识别：长按手势（500ms 阈值）");
                        }
                    })
                    .on_drag_start([weak_gest_badge](const scene::MouseButtonEvent&) {
                        if (const auto badge = weak_gest_badge.lock()) {
                            badge->set_text("拖拽中 Drag");
                        }
                    })
                    .on_drag_move([weak_gest_readout,
                                   format_point](const scene::MouseMoveEvent& e) {
                        if (const auto readout = weak_gest_readout.lock()) {
                            readout->set_text(
                                "最近识别：拖拽移动 @ " + format_point(e.screen_pos())
                            );
                        }
                    })
                    .on_drag_end([weak_gest_badge](const scene::MouseButtonEvent&) {
                        if (const auto badge = weak_gest_badge.lock()) {
                            badge->set_text("拖拽结束");
                        }
                    })
                    .build();

            auto columns = ui.row(
                                 ui.expanded(field_block(
                                     ui,
                                     "PointerArea — 底层指针事件捕获",
                                     std::move(pointer_area),
                                     8.0F
                                 )),
                                 ui.expanded(field_block(
                                     ui,
                                     "GestureArea — 高级复合手势识别",
                                     std::move(gesture_area),
                                     8.0F
                                 ))
            )
                               .gap(18.0F)
                               .width(fill)
                               .build();

            return make_preview_frame(ui, std::move(columns), 22.0F);
        }

        // ─── 7. Alert ───────────────────────────────────────────────────────────
        auto build_alert_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto info_alert = ui.make<widget::Alert>(
                                    AlertTone::info,
                                    "版本更新说明",
                                    "NandinaUI 1.0 预发布分支已启用统一的设计令牌与文本缩放管线。"
            )
                                  .width(fill)
                                  .build();

            auto success_alert = ui.make<widget::Alert>(
                                       AlertTone::success,
                                       "资源包构建成功",
                                       "已将 24 项静态资产打包至 app.nanres，校验哈希全部通过。"
            )
                                     .width(fill)
                                     .build();

            auto warning_alert =
                ui.make<widget::Alert>(
                      AlertTone::warning,
                      "检测到本地主题覆盖",
                      "当前工作区包含临时调试配方覆盖，发布前请核对深浅外观对比度。"
                )
                    .width(fill)
                    .build();
            warning_alert->set_dismiss_label("关闭警告提示");
            warning_alert->set_dismissible(true);

            auto error_alert =
                ui.make<widget::Alert>(
                      AlertTone::error,
                      "离屏渲染设备初始化失败",
                      "未能获取可用 GPU 图形队列，请检查驱动状态或切换至 sdl2d 软件路径。"
                )
                    .width(fill)
                    .build();
            error_alert->set_dismiss_label("关闭错误提示");
            error_alert->set_dismissible(true);

            auto content =
                ui.column(
                      section_caption(
                          ui,
                          "四档语义色阶（info / success / warning / error），warning 与 error 启用可关闭按钮"
                      ),
                      std::move(info_alert),
                      std::move(success_alert),
                      std::move(warning_alert),
                      std::move(error_alert)
                )
                    .gap(10.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 20.0F);
        }

    } // namespace

    void register_navigation_scenes(std::vector<SnapshotScene>& out) {
        out.push_back(
            SnapshotScene {
                .id = "tabs",
                .title = "Tabs",
                .category = "导航与切换",
                .width = 760,
                .height = 320,
                .settle_frames = 8,
                .build = build_tabs_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "breadcrumb",
                .title = "Breadcrumb",
                .category = "导航与切换",
                .width = 760,
                .height = 270,
                .settle_frames = 4,
                .build = build_breadcrumb_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "pagination",
                .title = "Pagination",
                .category = "导航与切换",
                .width = 760,
                .height = 340,
                .settle_frames = 4,
                .build = build_pagination_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "collapsible",
                .title = "Collapsible",
                .category = "折叠与展开",
                .width = 760,
                .height = 370,
                .settle_frames = 4,
                .build = build_collapsible_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "accordion",
                .title = "Accordion",
                .category = "折叠与展开",
                .width = 760,
                .height = 340,
                .settle_frames = 4,
                .build = build_accordion_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "pointer_and_gesture_areas",
                .title = "PointerArea & GestureArea",
                .category = "交互扩展",
                .width = 780,
                .height = 340,
                .settle_frames = 4,
                .build = build_pointer_and_gesture_areas_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "alert",
                .title = "Alert",
                .category = "浮层与反馈",
                .width = 760,
                .height = 420,
                .settle_frames = 4,
                .build = build_alert_scene,
            }
        );
    }

} // namespace nandina::doc_snapshots
