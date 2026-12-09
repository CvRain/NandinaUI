/// showcase/pages/v2/display_page.cpp — Stage 2 展示与媒体组件实验室。
///
/// 切换方式：胶囊分段 ToggleGroup（图片与适配 / 文本与排版 / 头像、徽章与分隔线）+ 页内自然滚动。
/// 特色演示：
///   - 图片工作台：大视口画廊 + 实时切换素材、ImageScale、ImageAlignment 与语义色 tint；
///   - 排版实验室：拖动宽度滑块实时体验 1.0 正交 TextWrap × TextOverflow × max_lines；
///   - 展示原语：实时输入姓名生成 Avatar 首字 + Badge + Divider 全线型画廊。

#include "lab_pages.hpp"

#include "../../components/lab_chrome.hpp"

#include <nandina/widget/avatar.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/image.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/slider.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/switch.hpp>
#include <nandina/widget/text_field.hpp>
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
        struct AssetSpec {
            std::string_view label;
            std::string_view uri;
        };

        constexpr std::array kAssets {
            AssetSpec {.label = "封面一", .uri = "res://images/nandina_cover_1.jpg"},
            AssetSpec {.label = "封面二", .uri = "res://images/nandina_cover_2.jpg"},
            AssetSpec {.label = "封面三", .uri = "res://images/nandina_cover_3.jpg"},
            AssetSpec {.label = "方形徽标", .uri = "res://images/nandina_logo_1.jpg"},
        };

        struct ScaleSpec {
            std::string_view label;
            widget::ImageScale mode;
        };

        constexpr std::array kScales {
            ScaleSpec {.label = "Cover · 铺满裁剪", .mode = widget::ImageScale::cover},
            ScaleSpec {.label = "Contain · 完整居中", .mode = widget::ImageScale::contain},
            ScaleSpec {.label = "Stretch · 拉伸填满", .mode = widget::ImageScale::stretch},
        };

        struct AlignSpec {
            std::string_view label;
            widget::ImageAlignment align;
        };

        constexpr std::array kAligns {
            AlignSpec {.label = "Start", .align = widget::ImageAlignment::start},
            AlignSpec {.label = "Center", .align = widget::ImageAlignment::center},
            AlignSpec {.label = "End", .align = widget::ImageAlignment::end},
        };

        /// 视图 0：Image 大画廊工作台 + 三种缩放模式并排速览。
        auto build_image_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& asset_idx = ui.signal_value(0);
            auto& scale_idx = ui.signal_value(0);
            auto& align_idx = ui.signal_value(1);
            auto& tinted_sig = ui.signal_value(false);

            const auto accent_tint = ui.theme().palette.accent;
            const auto neutral_tint = foundation::NanColor::from_hex(0xFFFFFF);

            auto hero_image = ui.make<widget::Image>(std::string(kAssets[0].uri))
                                  .width(widget::authoring::fill)
                                  .height(232.0F)
                                  .configure([](widget::Image& img) {
                                      img.set_name("display-image-hero");
                                      img.set_scale_mode(widget::ImageScale::cover);
                                      img.set_alignment(widget::ImageAlignment::center);
                                  })
                                  .build();

            ui.bind(
                hero_image,
                [](widget::Image& img, const int idx) {
                    if (idx >= 0 && idx < static_cast<int>(kAssets.size())) {
                        img.set_source(std::string(kAssets[idx].uri));
                    }
                },
                asset_idx
            );
            ui.bind(
                hero_image,
                [](widget::Image& img, const int idx) {
                    if (idx >= 0 && idx < static_cast<int>(kScales.size())) {
                        img.set_scale_mode(kScales[idx].mode);
                    }
                },
                scale_idx
            );
            ui.bind(
                hero_image,
                [](widget::Image& img, const int idx) {
                    if (idx >= 0 && idx < static_cast<int>(kAligns.size())) {
                        img.set_alignment(kAligns[idx].align);
                    }
                },
                align_idx
            );
            ui.bind(
                hero_image,
                [accent_tint, neutral_tint](widget::Image& img, const bool tinted) {
                    img.set_tint(tinted ? accent_tint : neutral_tint);
                },
                tinted_sig
            );

            auto frame =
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
                    .child(std::move(hero_image));

            // 控制台：素材 + 缩放 + 对齐 + 着色
            auto asset_group = widget::ToggleGroup::create();
            asset_group->set_mode(widget::ToggleGroupMode::single);
            asset_group->set_allow_empty(false);
            auto asset_row = ui.row().gap(chrome.xs);
            for (int i = 0; i < static_cast<int>(kAssets.size()); ++i) {
                asset_row.children(
                    ui.make<widget::Toggle>(std::string(kAssets[i].label), asset_group)
                        .treatment(theme::ButtonTreatment::outlined)
                        .on_change([&asset_idx, i](const bool on) {
                            if (on) {
                                asset_idx.set(i);
                            }
                        })
                );
            }
            asset_group->select(0);

            auto scale_group = widget::ToggleGroup::create();
            scale_group->set_mode(widget::ToggleGroupMode::single);
            scale_group->set_allow_empty(false);
            auto scale_row = ui.row().gap(chrome.xs);
            for (int i = 0; i < static_cast<int>(kScales.size()); ++i) {
                scale_row.children(
                    ui.make<widget::Toggle>(std::string(kScales[i].label), scale_group)
                        .treatment(theme::ButtonTreatment::outlined)
                        .on_change([&scale_idx, i](const bool on) {
                            if (on) {
                                scale_idx.set(i);
                            }
                        })
                );
            }
            scale_group->select(0);

            auto align_group = widget::ToggleGroup::create();
            align_group->set_mode(widget::ToggleGroupMode::single);
            align_group->set_allow_empty(false);
            auto align_row = ui.row().gap(chrome.xs);
            for (int i = 0; i < static_cast<int>(kAligns.size()); ++i) {
                align_row.children(
                    ui.make<widget::Toggle>(std::string(kAligns[i].label), align_group)
                        .treatment(theme::ButtonTreatment::outlined)
                        .on_change([&align_idx, i](const bool on) {
                            if (on) {
                                align_idx.set(i);
                            }
                        })
                );
            }
            align_group->select(1);

            auto controls_bar =
                ui.column()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .children(
                        ui.wrap()
                            .gap(chrome.lg)
                            .width(widget::authoring::fill)
                            .configure([gap = chrome.md](widget::Wrap& w) { w.set_run_gap(gap); })
                            .children(
                                ui.column().gap(chrome.xs).children(
                                    lab_kicker(ui, "资源素材（res://）"),
                                    std::move(asset_row)
                                ),
                                ui.column().gap(chrome.xs).children(
                                    lab_kicker(ui, "缩放模式（ImageScale）"),
                                    std::move(scale_row)
                                )
                            ),
                        ui.row()
                            .gap(chrome.lg)
                            .cross_alignment(widget::LayoutAlignment::center)
                            .width(widget::authoring::fill)
                            .children(
                                ui.column().gap(chrome.xs).children(
                                    lab_kicker(ui, "Contain 对齐（ImageAlignment）"),
                                    std::move(align_row)
                                ),
                                ui.make<widget::Switch>("应用主题 accent 着色", false)
                                    .on_change([&tinted_sig](const bool on) { tinted_sig.set(on); })
                            )
                    );

            // 下方自然滚动：方形徽标三种缩放并排对照
            auto make_tile = [&](const std::string_view title, const widget::ImageScale mode) {
                auto tile_img = ui.make<widget::Image>(std::string(kAssets[3].uri))
                                    .width(widget::authoring::fill)
                                    .height(108.0F)
                                    .configure([mode](widget::Image& img) {
                                        img.set_scale_mode(mode);
                                        img.set_alignment(widget::ImageAlignment::center);
                                    })
                                    .build();
                auto tile_frame =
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
                                    .radius =
                                        theme::ThemeScalar::token(theme::ScalarToken::radius_sm),
                                }
                            );
                        })
                        .child(std::move(tile_img));
                return ui.column()
                    .gap(chrome.xs)
                    .width(widget::authoring::fill)
                    .children(std::move(tile_frame), lab_kicker(ui, title));
            };

            auto compare_row =
                ui.row()
                    .gap(chrome.lg)
                    .width(widget::authoring::fill)
                    .children(
                        ui.expanded(make_tile("Cover · 等比铺满", widget::ImageScale::cover)),
                        ui.expanded(make_tile("Contain · 完整留白", widget::ImageScale::contain)),
                        ui.expanded(make_tile("Stretch · 拉伸填满", widget::ImageScale::stretch))
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    std::move(frame),
                    lab_card(ui, chrome, "", "", std::move(controls_bar)),
                    lab_philosophy_note(
                        ui,
                        chrome,
                        "惰性加载与窗口级纹理缓存",
                        "同一张 res:// 素材在页面多处复用时只解码上传一次纹理；缩放、对齐、裁剪锚点"
                        "与主题着色均在绘制阶段零拷贝生效。"
                    ),
                    lab_section(
                        ui,
                        chrome,
                        "同一素材的三种缩放对照",
                        "选用方形徽标可最直观观察 Cover、Contain 与 Stretch 的几何差异。",
                        std::move(compare_row)
                    )
                )
                .build();
        }

        /// 视图 1：1.0 正交 TextWrap × TextOverflow 实时排版实验室。
        auto build_typography_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& wrap_sig = ui.signal_value(true);
            auto& ellipsis_sig = ui.signal_value(true);
            auto& max_lines_sig = ui.signal_value(2);
            auto& box_width_sig = ui.signal_value(420.0F);

            constexpr std::string_view kSpecimen =
                "NandinaUI 1.0 将换行（TextWrap）与溢出（TextOverflow）拆分为完全正交的两个属性。"
                "拖动下方宽度滑块，可实时观察折行、限行省略与无界自然排版的表现，同时后端自动缓存"
                "词界宽度区间，避免拖拽期间重复整形。";

            auto demo_label =
                ui.make<widget::Label>(std::string(kSpecimen))
                    .typography_role(theme::TypographyRole::body)
                    .color_token(theme::ColorToken::foreground)
                    .text_wrap(text::TextWrap::wrap)
                    .text_overflow(text::TextOverflow::ellipsis)
                    .max_lines(2)
                    .width(widget::authoring::fill)
                    .configure([](widget::Label& lbl) { lbl.set_name("display-wrap-demo-label"); })
                    .build();

            ui.bind(
                demo_label,
                [](widget::Label& lbl, const bool wrap) {
                    lbl.set_wrap(wrap ? text::TextWrap::wrap : text::TextWrap::no_wrap);
                },
                wrap_sig
            );
            ui.bind(
                demo_label,
                [](widget::Label& lbl, const bool ellipsis) {
                    lbl.set_overflow(
                        ellipsis ? text::TextOverflow::ellipsis : text::TextOverflow::clip
                    );
                },
                ellipsis_sig
            );
            ui.bind(demo_label, &widget::Label::set_max_lines, max_lines_sig);

            auto demo_box =
                ui.surface()
                    .width(420.0F)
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
                    .child(std::move(demo_label))
                    .build();
            ui.bind(
                demo_box,
                [](widget::Surface& box, const float width) { box.set_width(width); },
                box_width_sig
            );

            auto lines_group = widget::ToggleGroup::create();
            lines_group->set_mode(widget::ToggleGroupMode::single);
            lines_group->set_allow_empty(false);
            constexpr std::array<std::pair<std::string_view, int>, 4> kLineOptions {{
                {"0 不限", 0},
                {"1 行", 1},
                {"2 行", 2},
                {"3 行", 3},
            }};
            auto lines_row = ui.row().gap(chrome.xs);
            for (const auto& [label, count]: kLineOptions) {
                lines_row.children(ui.make<widget::Toggle>(std::string(label), lines_group)
                                       .treatment(theme::ButtonTreatment::outlined)
                                       .on_change([&max_lines_sig, count](const bool on) {
                                           if (on) {
                                               max_lines_sig.set(count);
                                           }
                                       }));
            }
            lines_group->select(2);

            auto controls =
                ui.column()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .children(
                        ui.wrap()
                            .gap(chrome.lg)
                            .width(widget::authoring::fill)
                            .configure([gap = chrome.md](widget::Wrap& w) { w.set_run_gap(gap); })
                            .children(
                                ui.make<widget::Switch>("自动换行（TextWrap::wrap）", true)
                                    .on_change([&wrap_sig](const bool v) { wrap_sig.set(v); }),
                                ui.make<widget::Switch>(
                                      "末尾省略号（TextOverflow::ellipsis）",
                                      true
                                )
                                    .on_change([&ellipsis_sig](const bool v) {
                                        ellipsis_sig.set(v);
                                    }),
                                std::move(lines_row)
                            ),
                        ui.column()
                            .gap(chrome.xs)
                            .width(widget::authoring::fill)
                            .children(
                                lab_kicker(ui, "动态调节容器宽度（220px – 680px）"),
                                ui.make<widget::Slider>("容器宽度", 420.0F, 220.0F, 680.0F, 10.0F)
                                    .width(widget::authoring::fill)
                                    .configure([&box_width_sig](widget::Slider& s) {
                                        s.set_show_value_label(true);
                                        s.set_on_change([&box_width_sig](const float w) {
                                            box_width_sig.set(std::round(w));
                                        });
                                    })
                            )
                    );

            auto ramp =
                ui.column()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .children(
                        ui.make<widget::Label>("Display · 视觉主标与大号数字")
                            .typography_role(theme::TypographyRole::display)
                            .color_token(theme::ColorToken::foreground),
                        ui.make<widget::Label>("Title · 页面标题与独立视口主标")
                            .typography_role(theme::TypographyRole::title)
                            .color_token(theme::ColorToken::foreground),
                        ui.make<widget::Label>("Subtitle · 分节标题与卡片层级")
                            .typography_role(theme::TypographyRole::subtitle)
                            .color_token(theme::ColorToken::foreground),
                        ui.make<widget::Label>("Body · 常规叙述正文与中英混排 NandinaUI 1.0")
                            .typography_role(theme::TypographyRole::body)
                            .color_token(theme::ColorToken::foreground),
                        ui.make<widget::Label>("Label · 字段说明与次级提示（muted_foreground）")
                            .typography_role(theme::TypographyRole::label)
                            .color_token(theme::ColorToken::muted_foreground),
                        ui.row().gap(chrome.lg).children(
                            ui.make<widget::Label>("Caption · primary")
                                .typography_role(theme::TypographyRole::caption)
                                .color_token(theme::ColorToken::primary),
                            ui.make<widget::Label>("Caption · destructive")
                                .typography_role(theme::TypographyRole::caption)
                                .color_token(theme::ColorToken::destructive)
                        )
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "正交换行与省略实验室（TextWrap × TextOverflow）",
                        "自由组合换行、裁剪/省略、最大行数与容器宽度，直观验证 1.0 文本排版契约。",
                        lab_stage(ui, chrome, std::move(demo_box), 156.0F)
                    ),
                    lab_card(ui, chrome, "", "", std::move(controls)),
                    lab_section(
                        ui,
                        chrome,
                        "语义排版阶梯（TypographyRole）",
                        "所有字号与行高由设计系统 TypeScale 派生，随系统字体缩放统一响应。",
                        lab_card(ui, chrome, "", "", std::move(ramp))
                    )
                )
                .build();
        }

        /// 视图 2：Avatar 实时首字 + Badge + Divider 线型画廊。
        auto build_primitives_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& name_sig = ui.signal_value(std::string("南天竹"));

            auto live_avatar = ui.make<widget::Avatar>("南天竹")
                                   .configure([](widget::Avatar& a) {
                                       a.scene::NanNode::set_name("display-live-avatar");
                                   })
                                   .build();
            ui.bind(live_avatar, &widget::Avatar::set_name, name_sig);

            auto avatar_demo = ui.row()
                                   .gap(chrome.lg)
                                   .cross_alignment(widget::LayoutAlignment::center)
                                   .children(
                                       std::move(live_avatar),
                                       ui.make<widget::TextField>("南天竹", "输入任意中英文姓名…")
                                           .width(240.0F)
                                           .on_change([&name_sig](const std::string_view v) {
                                               name_sig.set(std::string(v));
                                           }),
                                       ui.make<widget::Avatar>("Nandina"),
                                       ui.make<widget::Avatar>("cvrain"),
                                       ui.make<widget::Avatar>("")
                                   );

            auto badges =
                ui.wrap()
                    .gap(chrome.sm)
                    .width(widget::authoring::fill)
                    .configure([gap = chrome.sm](widget::Wrap& w) { w.set_run_gap(gap); });
            for (const std::string_view text:
                 {"Stable", "v1.0", "C++26", "CPU / SDF", "纯语义 Token", "零 VDOM"})
            {
                badges.children(ui.make<widget::Badge>(std::string(text)));
            }

            auto dividers = ui.column().gap(chrome.md).width(widget::authoring::fill);
            struct PatternSpec {
                std::string_view label;
                widget::Divider::Pattern pattern;
                float dash;
            };
            constexpr std::array kPatterns {
                PatternSpec {
                    .label = "Solid",
                    .pattern = widget::Divider::Pattern::solid,
                    .dash = 0.0F
                },
                PatternSpec {
                    .label = "Dashed",
                    .pattern = widget::Divider::Pattern::dashed,
                    .dash = 8.0F
                },
                PatternSpec {
                    .label = "Double",
                    .pattern = widget::Divider::Pattern::double_line,
                    .dash = 0.0F,
                },
                PatternSpec {
                    .label = "Double Dashed",
                    .pattern = widget::Divider::Pattern::double_dashed,
                    .dash = 8.0F,
                },
            };
            for (const auto& spec: kPatterns) {
                dividers.children(
                    ui.row()
                        .gap(chrome.md)
                        .cross_alignment(widget::LayoutAlignment::center)
                        .width(widget::authoring::fill)
                        .children(
                            lab_kicker(ui, spec.label).width(104.0F),
                            ui.expanded(ui.make<widget::Divider>()
                                            .width(widget::authoring::fill)
                                            .configure([p = spec.pattern,
                                                        d = spec.dash](widget::Divider& div) {
                                                div.set_pattern(p);
                                                if (d > 0.0F) {
                                                    div.set_dash_length(d);
                                                }
                                            }))
                        )
                );
            }

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "圆形首字头像（Avatar）",
                        "在输入框键入任意姓名实时提取首字（ASCII 自动大写，CJK 保留首个码点）。",
                        lab_stage(ui, chrome, std::move(avatar_demo), 120.0F)
                    ),
                    lab_grid_row(
                        ui,
                        chrome,
                        lab_card(
                            ui,
                            chrome,
                            "静态徽章（Badge）",
                            "纯展示胶囊标签，不可聚焦、不抢占键盘顺序。",
                            std::move(badges)
                        ),
                        lab_card(
                            ui,
                            chrome,
                            "分隔线（Divider）",
                            "实线、虚线与双线图案，同时支持水平与垂直方向。",
                            std::move(dividers)
                        )
                    )
                )
                .build();
        }
    } // namespace

    auto DisplayPage::build(app::PageContext& context) -> widget::View {
        const auto& ui = context.ui();
        const auto chrome = make_lab_chrome(ui);
        constexpr std::array<std::string_view, 5> kTags {
            "Image",
            "Avatar",
            "Badge",
            "Divider",
            "Label",
        };

        auto& active_mode = ui.signal_value(0);
        auto mode_group = widget::ToggleGroup::create();
        mode_group->set_mode(widget::ToggleGroupMode::single);
        mode_group->set_allow_empty(false);
        constexpr std::array<std::string_view, 3> kModes {
            "图片与适配",
            "文本与排版",
            "头像、徽章与分隔线",
        };
        auto mode_bar = ui.row().gap(chrome.xs);
        for (int i = 0; i < static_cast<int>(kModes.size()); ++i) {
            mode_bar.children(ui.make<widget::Toggle>(std::string(kModes[i]), mode_group)
                                  .treatment(theme::ButtonTreatment::outlined)
                                  .configure([i](widget::Toggle& t) {
                                      t.set_name("display-mode-" + std::to_string(i));
                                  })
                                  .on_change([&active_mode, i](const bool on) {
                                      if (on) {
                                          active_mode.set(i);
                                      }
                                  }));
        }
        mode_group->select(0);

        auto& is_m0 = ui.computed([&active_mode]() { return active_mode.get() == 0; });
        auto& is_m1 = ui.computed([&active_mode]() { return active_mode.get() == 1; });
        auto& is_m2 = ui.computed([&active_mode]() { return active_mode.get() == 2; });

        auto panels = lab_panel_host(
            ui,
            ui.when(
                  is_m0,
                  [chrome](widget::BuildContext b) { return build_image_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(
                  is_m1,
                  [chrome](widget::BuildContext b) { return build_typography_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(is_m2, [chrome](widget::BuildContext b) {
                  return build_primitives_panel(b, chrome);
              }).width(widget::authoring::fill)
        );

        return lab_page_shell(
            ui,
            chrome,
            lab_page_header(
                ui,
                chrome,
                "展示与媒体",
                "Display",
                "大画廊图片适配、1.0 正交排版实验室与轻量信息展示原语。",
                kTags
            ),
            std::move(mode_bar),
            std::move(panels)
        );
    }
} // namespace nandina::showcase
