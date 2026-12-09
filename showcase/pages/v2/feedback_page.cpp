/// showcase/pages/v2/feedback_page.cpp — Stage 2 反馈与状态组件实验室。
///
/// 覆盖 5 个公开组件：Alert / ProgressBar / Spinner / Skeleton / EmptyState。
/// 切换方式：胶囊分段 ToggleGroup（告警横幅 / 进度与加载 / 骨架与空状态）+ 页内自然滚动。

#include "lab_pages.hpp"

#include "../../components/lab_chrome.hpp"

#include <nandina/widget/alert.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/empty_state.hpp>
#include <nandina/widget/progress_bar.hpp>
#include <nandina/widget/skeleton.hpp>
#include <nandina/widget/slider.hpp>
#include <nandina/widget/spinner.hpp>
#include <nandina/widget/switch.hpp>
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
        struct AlertToneSpec {
            std::string_view label;
            theme::AlertTone tone;
            std::string_view title;
            std::string_view description;
        };

        constexpr std::array kAlertTones {
            AlertToneSpec {
                .label = "Info · 提示",
                .tone = theme::AlertTone::info,
                .title = "主题快照已同步",
                .description = "所有已挂载控件已按最新设计系统令牌重算样式，无需重建场景树。",
            },
            AlertToneSpec {
                .label = "Success · 成功",
                .tone = theme::AlertTone::success,
                .title = "视觉基线校验通过",
                .description = "Linux CPU 与 GPU SDF 双路径像素差异均为 0，确定性哈希匹配。",
            },
            AlertToneSpec {
                .label = "Warning · 警告",
                .tone = theme::AlertTone::warning,
                .title = "字体回退已启用",
                .description = "部分 CJK 码点未在首选字族中命中，已自动切换到系统后备字体。",
            },
            AlertToneSpec {
                .label = "Error · 错误",
                .tone = theme::AlertTone::error,
                .title = "资源包校验失败",
                .description = "请重新运行 nanres 打包资源并核对 manifest 中的哈希摘要。",
            },
        };

        /// 视图 0：Alert 实时交互台 + 四种语义色全览。
        auto build_alert_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& tone_idx = ui.signal_value(0);
            auto& dismissible_sig = ui.signal_value(true);
            auto& visible_sig = ui.signal_value(true);

            auto status = lab_status_strip(
                ui,
                chrome,
                "切换语义色或点击关闭按钮，观察命名槽位与条件显隐行为。",
                "feedback-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto alert_slot = ui.when(
                visible_sig,
                [&tone_idx, &dismissible_sig, &visible_sig, weak_status](widget::BuildContext b) {
                    const int current = tone_idx.get();
                    const auto& initial = kAlertTones
                        [(current >= 0 && current < static_cast<int>(kAlertTones.size())) ? current
                                                                                          : 0];
                    auto alert =
                        b.make<widget::Alert>(
                             initial.tone,
                             std::string(initial.title),
                             std::string(initial.description)
                        )
                            .width(widget::authoring::fill)
                            .configure([&](widget::Alert& a) {
                                a.set_name("feedback-hero-alert");
                                a.set_dismissible(dismissible_sig.get());
                                a.set_action(
                                    b.make<widget::Button>("查看详情")
                                        .tone(theme::ButtonTone::neutral)
                                        .treatment(theme::ButtonTreatment::outlined)
                                        .configure([](widget::Button& btn) {
                                            btn.set_button_size(theme::ButtonSize::small);
                                        })
                                        .on_click([weak_status]() {
                                            if (auto lbl = weak_status.lock()) {
                                                lbl->set_text("Alert action 槽位按钮被点击。");
                                            }
                                        })
                                        .build()
                                );
                                a.set_on_dismiss([&visible_sig, weak_status]() {
                                    visible_sig.set(false);
                                    if (auto lbl = weak_status.lock()) {
                                        lbl->set_text("Alert 已关闭（点击“重新显示横幅”恢复）。");
                                    }
                                });
                            })
                            .build();

                    b.bind(
                        alert,
                        [](widget::Alert& a, const int idx) {
                            if (idx >= 0 && idx < static_cast<int>(kAlertTones.size())) {
                                a.set_tone(kAlertTones[idx].tone);
                                a.set_title(std::string(kAlertTones[idx].title));
                                a.set_description(std::string(kAlertTones[idx].description));
                            }
                        },
                        tone_idx
                    );
                    b.bind(alert, &widget::Alert::set_dismissible, dismissible_sig);
                    return alert;
                },
                [&visible_sig, weak_status](widget::BuildContext b) {
                    return b.make<widget::Button>("重新显示横幅")
                        .tone(theme::ButtonTone::primary)
                        .treatment(theme::ButtonTreatment::outlined)
                        .configure([](widget::Button& btn) {
                            btn.set_name("feedback-alert-restore");
                        })
                        .on_click([&visible_sig, weak_status]() {
                            visible_sig.set(true);
                            if (auto lbl = weak_status.lock()) {
                                lbl->set_text("Alert 横幅已恢复显示。");
                            }
                        })
                        .build();
                }
            );

            auto tone_group = widget::ToggleGroup::create();
            tone_group->set_mode(widget::ToggleGroupMode::single);
            tone_group->set_allow_empty(false);
            auto tone_row = ui.row().gap(chrome.xs);
            for (int i = 0; i < static_cast<int>(kAlertTones.size()); ++i) {
                tone_row.children(
                    ui.make<widget::Toggle>(std::string(kAlertTones[i].label), tone_group)
                        .treatment(theme::ButtonTreatment::outlined)
                        .on_change([&tone_idx, i](const bool on) {
                            if (on) {
                                tone_idx.set(i);
                            }
                        })
                );
            }
            tone_group->select(0);

            auto controls =
                ui.wrap()
                    .gap(chrome.lg)
                    .width(widget::authoring::fill)
                    .configure([gap = chrome.md](widget::Wrap& w) { w.set_run_gap(gap); })
                    .children(
                        std::move(tone_row),
                        ui.make<widget::Switch>("允许关闭（dismissible）", true)
                            .on_change([&dismissible_sig](const bool on) {
                                dismissible_sig.set(on);
                            })
                    );

            auto stage_col =
                ui.column()
                    .gap(chrome.lg)
                    .width(widget::authoring::fill)
                    .children(alert_slot.width(widget::authoring::fill), std::move(controls));

            // 下方自然滚动：四种语义色并列对照
            auto gallery = ui.column().gap(chrome.md).width(widget::authoring::fill);
            for (const auto& spec: kAlertTones) {
                gallery.children(ui.make<widget::Alert>(
                                       spec.tone,
                                       std::string(spec.title),
                                       std::string(spec.description)
                )
                                     .width(widget::authoring::fill));
            }

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "内联告警横幅（Alert）",
                        "支持命名槽位（icon / action）与可选关闭按钮；内容为空时自动塌缩为零高度。",
                        lab_stage(ui, chrome, std::move(stage_col), 176.0F)
                    ),
                    status.surface,
                    lab_philosophy_note(
                        ui,
                        chrome,
                        "语义槽位与零残留条件挂载",
                        "Alert 本体不抢占焦点，只把交互留给 action 槽位和内部关闭按钮；"
                        "配合 IfRegion 可按信号干净地卸载或恢复。"
                    ),
                    lab_section(
                        ui,
                        chrome,
                        "四种告警语义色（AlertTone）",
                        "info / success / warning / error 均映射至主题语义色对，亮暗切换自动保证可读对比度。",
                        std::move(gallery)
                    )
                )
                .build();
        }

        /// 视图 1：ProgressBar + Spinner 实时控制与减弱动效演示。
        auto build_progress_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& progress_sig = ui.signal_value(0.64F);
            auto& disabled_sig = ui.signal_value(false);

            auto& pct_text = ui.computed([&progress_sig]() {
                const int pct = static_cast<int>(std::round(progress_sig.get() * 100.0F));
                return "当前进度：" + std::to_string(pct) + "%";
            });
            auto pct_label = ui.make<widget::Label>(pct_text.get())
                                 .typography_role(theme::TypographyRole::label)
                                 .color_token(theme::ColorToken::foreground)
                                 .build();
            ui.bind(pct_label, &widget::Label::set_text, pct_text);

            auto bar = ui.make<widget::ProgressBar>(0.64F)
                           .width(widget::authoring::fill)
                           .configure([](widget::ProgressBar& p) {
                               p.set_name("feedback-progress-bar");
                               p.set_label("资源编译进度");
                           })
                           .build();
            ui.bind(bar, &widget::ProgressBar::set_value, progress_sig);
            ui.bind(bar, &widget::ProgressBar::set_disabled, disabled_sig);

            auto presets = ui.row().gap(chrome.xs);
            for (const auto& [label, val]:
                 std::array<std::pair<std::string_view, float>, 4> {
                     {{"0%", 0.0F}, {"35%", 0.35F}, {"72%", 0.72F}, {"100%", 1.0F}}
                 })
            {
                presets.children(ui.make<widget::Button>(std::string(label))
                                     .tone(theme::ButtonTone::neutral)
                                     .treatment(theme::ButtonTreatment::outlined)
                                     .configure([](widget::Button& b) {
                                         b.set_button_size(theme::ButtonSize::small);
                                     })
                                     .on_click([&progress_sig, val]() { progress_sig.set(val); }));
            }

            auto bar_col =
                ui.column()
                    .gap(chrome.md)
                    .width(widget::authoring::fill)
                    .children(
                        std::move(pct_label),
                        std::move(bar),
                        ui.make<widget::Slider>("进度调节", 0.64F, 0.0F, 1.0F, 0.02F)
                            .width(widget::authoring::fill)
                            .configure([&progress_sig](widget::Slider& s) {
                                s.set_on_change([&progress_sig](const float v) {
                                    progress_sig.set(v);
                                });
                            }),
                        ui.wrap()
                            .gap(chrome.md)
                            .width(widget::authoring::fill)
                            .configure([gap = chrome.sm](widget::Wrap& w) { w.set_run_gap(gap); })
                            .children(
                                std::move(presets),
                                ui.make<widget::Switch>("禁用状态", false)
                                    .on_change([&disabled_sig](const bool on) {
                                        disabled_sig.set(on);
                                    })
                            )
                    );

            auto spinner_row =
                ui.row()
                    .gap(chrome.xl)
                    .cross_alignment(widget::LayoutAlignment::center)
                    .children(
                        ui.column()
                            .gap(chrome.xs)
                            .cross_alignment(widget::LayoutAlignment::center)
                            .children(
                                ui.make<widget::Spinner>().configure([](widget::Spinner& s) {
                                    s.set_name("feedback-spinner-active");
                                    s.set_label("加载中");
                                }),
                                lab_kicker(ui, "运行中（跟随左下角“减弱动效”即时冻结）")
                            ),
                        ui.column()
                            .gap(chrome.xs)
                            .cross_alignment(widget::LayoutAlignment::center)
                            .children(
                                ui.make<widget::Spinner>().disabled(true),
                                lab_kicker(ui, "禁用态")
                            )
                    );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(
                    lab_section(
                        ui,
                        chrome,
                        "确定性进度条（ProgressBar）",
                        "用于已知总量的后台任务，支持范围钳制与语义无障碍数值播报。",
                        lab_stage(ui, chrome, std::move(bar_col), 176.0F)
                    ),
                    lab_section(
                        ui,
                        chrome,
                        "不确定加载指示（Spinner）",
                        "按帧推进弧线旋转；在左侧控制坞开启“减弱动效”后会立即停止每帧重绘唤醒。",
                        lab_stage(ui, chrome, std::move(spinner_row), 120.0F)
                    )
                )
                .build();
        }

        /// 视图 2：Skeleton → EmptyState → Ready 状态流转演示。
        auto build_loading_states_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto& phase_sig = ui.signal_value(0);
            auto phase_group = widget::ToggleGroup::create();
            phase_group->set_mode(widget::ToggleGroupMode::single);
            phase_group->set_allow_empty(false);
            constexpr std::array<std::string_view, 3> kPhases {
                "Skeleton · 加载占位",
                "EmptyState · 空集合",
                "Ready · 已就绪",
            };
            auto phase_bar = ui.row().gap(chrome.xs);
            for (int i = 0; i < static_cast<int>(kPhases.size()); ++i) {
                phase_bar.children(ui.make<widget::Toggle>(std::string(kPhases[i]), phase_group)
                                       .treatment(theme::ButtonTreatment::outlined)
                                       .configure([i](widget::Toggle& t) {
                                           t.set_name("feedback-phase-" + std::to_string(i));
                                       })
                                       .on_change([&phase_sig, i](const bool on) {
                                           if (on) {
                                               phase_sig.set(i);
                                           }
                                       }));
            }
            phase_group->select(0);

            auto& is_skeleton = ui.computed([&phase_sig]() { return phase_sig.get() == 0; });
            auto& is_empty = ui.computed([&phase_sig]() { return phase_sig.get() == 1; });
            auto& is_ready = ui.computed([&phase_sig]() { return phase_sig.get() == 2; });

            auto stage_content = lab_panel_host(
                ui,
                ui.when(
                      is_skeleton,
                      [chrome](widget::BuildContext b) {
                          return b.column()
                              .gap(chrome.md)
                              .width(420.0F)
                              .children(
                                  b.make<widget::Skeleton>()
                                      .width(widget::authoring::fill)
                                      .height(96.0F)
                                      .configure([](widget::Skeleton& sk) {
                                          sk.set_name("feedback-skeleton-rect");
                                          sk.set_variant(widget::SkeletonVariant::rectangle);
                                      }),
                                  b.make<widget::Skeleton>()
                                      .width(widget::authoring::fill)
                                      .configure([](widget::Skeleton& sk) {
                                          sk.set_name("feedback-skeleton-text");
                                          sk.set_variant(widget::SkeletonVariant::text);
                                          sk.set_lines(3);
                                      })
                              )
                              .build();
                      }
                ).width(widget::authoring::fill),
                ui.when(
                      is_empty,
                      [&phase_sig, phase_group](widget::BuildContext b) {
                          return b.make<widget::EmptyState>()
                              .width(widget::authoring::fill)
                              .configure([&](widget::EmptyState& es) {
                                  es.set_name("feedback-empty-state");
                                  es.set_icon(b.make<widget::Badge>("EMPTY").build());
                                  es.set_title("暂无渲染快照记录");
                                  es.set_description(
                                      "当前工作区尚未生成对比基线。点击下方按钮模拟写入示例数据。"
                                  );
                                  es.set_action(b.make<widget::Button>("载入示例数据")
                                                    .tone(theme::ButtonTone::primary)
                                                    .treatment(theme::ButtonTreatment::filled)
                                                    .on_click([&phase_sig, phase_group]() {
                                                        phase_sig.set(2);
                                                        phase_group->select(2);
                                                    })
                                                    .build());
                              })
                              .build();
                      }
                ).width(widget::authoring::fill),
                ui.when(is_ready, [chrome](widget::BuildContext b) {
                      return lab_card(
                                 b,
                                 chrome,
                                 "数据已就绪",
                                 "平滑替换 Skeleton / EmptyState，页面几何高度保持稳定。",
                                 b.make<widget::Label>(
                                      "共加载 13 个实验室页面、46 个公开组件条目与双路径回归元数据。"
                                 )
                                     .typography_role(theme::TypographyRole::body)
                                     .color_token(theme::ColorToken::foreground)
                                     .text_wrap(text::TextWrap::wrap)
                                     .width(widget::authoring::fill)
                      )
                          .build();
                  }).width(widget::authoring::fill)
            );

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(lab_section(
                    ui,
                    chrome,
                    "加载占位与空状态流转（Skeleton & EmptyState）",
                    "切换三个阶段观察 Skeleton（矩形块 + 多行末行收窄文本）与 EmptyState 命名槽位的真实衔接。",
                    ui.column()
                        .gap(chrome.md)
                        .width(widget::authoring::fill)
                        .children(
                            std::move(phase_bar),
                            lab_stage(ui, chrome, std::move(stage_content), 220.0F)
                        )
                ))
                .build();
        }
    } // namespace

    auto FeedbackPage::build(app::PageContext& context) -> widget::View {
        const auto& ui = context.ui();
        const auto chrome = make_lab_chrome(ui);
        constexpr std::array<std::string_view, 5> kTags {
            "Alert",
            "ProgressBar",
            "Spinner",
            "Skeleton",
            "EmptyState",
        };

        auto& active_mode = ui.signal_value(0);
        auto mode_group = widget::ToggleGroup::create();
        mode_group->set_mode(widget::ToggleGroupMode::single);
        mode_group->set_allow_empty(false);
        constexpr std::array<std::string_view, 3> kModes {
            "告警横幅",
            "进度与加载",
            "骨架与空状态",
        };
        auto mode_bar = ui.row().gap(chrome.xs);
        for (int i = 0; i < static_cast<int>(kModes.size()); ++i) {
            mode_bar.children(ui.make<widget::Toggle>(std::string(kModes[i]), mode_group)
                                  .treatment(theme::ButtonTreatment::outlined)
                                  .configure([i](widget::Toggle& t) {
                                      t.set_name("feedback-mode-" + std::to_string(i));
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
                  [chrome](widget::BuildContext b) { return build_alert_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(
                  is_m1,
                  [chrome](widget::BuildContext b) { return build_progress_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(is_m2, [chrome](widget::BuildContext b) {
                  return build_loading_states_panel(b, chrome);
              }).width(widget::authoring::fill)
        );

        return lab_page_shell(
            ui,
            chrome,
            lab_page_header(
                ui,
                chrome,
                "反馈与状态",
                "Feedback",
                "内联状态告警、确定性与不确定进度、加载骨架占位与空集合引导。",
                kTags
            ),
            std::move(mode_bar),
            std::move(panels)
        );
    }
} // namespace nandina::showcase
