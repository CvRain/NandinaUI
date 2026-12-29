//
// probe/doc_snapshots/scenes_overlays — 浮层与反馈组件文档预览场景
// （Popover / DropdownMenu / ContextMenu / CommandPalette / HoverCard / AlertDialog / Sheet / Tooltip）。
//
// 所有浮层场景都在 `after_mount` 中以程序化方式展开浮层，并配置充足的 `settle_frames`
// （12–14 帧），确保淡入过渡收敛至 100% 不透明度且不裁切出逻辑画布边界。
//

#include "scene_helpers.hpp"
#include "scene_registry.hpp"

#include <nandina/theme/design_system.hpp>
#include <nandina/widget/alert_dialog.hpp>
#include <nandina/widget/authoring.hpp>
#include <nandina/widget/avatar.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/builtin_component_traits.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/checkbox.hpp>
#include <nandina/widget/command_palette.hpp>
#include <nandina/widget/context_menu.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/dropdown_menu.hpp>
#include <nandina/widget/hover_card.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/menu_item.hpp>
#include <nandina/widget/overlay_placement.hpp>
#include <nandina/widget/popover.hpp>
#include <nandina/widget/sheet.hpp>
#include <nandina/widget/slider.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/switch.hpp>
#include <nandina/widget/text_field.hpp>
#include <nandina/widget/tooltip.hpp>

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nandina::doc_snapshots
{
    namespace
    {
        using foundation::NanInsets;
        using foundation::NanPoint;
        using theme::BadgeTone;
        using theme::BadgeTreatment;
        using theme::ButtonSize;
        using theme::ButtonTone;
        using theme::ButtonTreatment;
        using theme::ColorToken;
        using theme::ScalarToken;
        using theme::ThemeColor;
        using theme::ThemeScalar;
        using theme::TypographyRole;
        using widget::LayoutAlignment;
        using widget::MenuItem;
        using widget::MenuItemKind;
        using widget::MenuSelectionMode;
        using widget::OverlayAlignment;
        using widget::OverlayPlacement;
        using widget::SheetSide;
        using widget::authoring::fill;

        // ─── 1. Popover ─────────────────────────────────────────────────────────
        auto build_popover_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto trigger =
                ui.make<widget::Button>("筛选条件").treatment(ButtonTreatment::outlined).build();

            auto popover = ui.make<widget::Popover>(trigger).build();
            popover->set_placement(OverlayPlacement::bottom);
            popover->set_alignment(OverlayAlignment::start);
            popover->set_gap(8.0F);
            popover->set_viewport_padding(12.0F);

            auto active_only = ui.make<widget::Checkbox>("仅显示活跃条目", true).build();
            auto include_archived = ui.make<widget::Checkbox>("包含已归档项目", false).build();

            auto reset_btn =
                ui.make<widget::Button>("重置")
                    .treatment(ButtonTreatment::ghost)
                    .configure([](widget::Button& btn) { btn.set_button_size(ButtonSize::small); })
                    .on_click([weak_a = std::weak_ptr<widget::Checkbox>(active_only),
                               weak_b = std::weak_ptr<widget::Checkbox>(include_archived)] {
                        if (const auto a = weak_a.lock()) {
                            a->set_checked(true);
                        }
                        if (const auto b = weak_b.lock()) {
                            b->set_checked(false);
                        }
                    })
                    .build();

            auto apply_btn =
                ui.make<widget::Button>("应用")
                    .tone(ButtonTone::primary)
                    .treatment(ButtonTreatment::filled)
                    .configure([](widget::Button& btn) { btn.set_button_size(ButtonSize::small); })
                    .on_click([weak_p = std::weak_ptr<widget::Popover>(popover)] {
                        if (const auto p = weak_p.lock()) {
                            p->close();
                        }
                    })
                    .build();

            auto footer = ui.row(std::move(reset_btn), std::move(apply_btn))
                              .gap(8.0F)
                              .width(fill)
                              .configure([](widget::Row& row) {
                                  row.set_main_alignment(LayoutAlignment::end);
                              })
                              .build();

            auto form =
                ui.column(
                      ui.make<widget::Label>("视图筛选").typography_role(TypographyRole::subtitle),
                      active_only,
                      include_archived,
                      ui.make<widget::Divider>().width(fill),
                      std::move(footer)
                )
                    .gap(10.0F)
                    .width(248.0F)
                    .build();

            (void)popover->set_content(std::move(form));

            auto toolbar =
                ui.row(
                      popover,
                      ui.make<widget::Label>("非模态锚定浮层：支持外部点击、Escape 关闭与焦点循环")
                          .typography_role(TypographyRole::caption)
                          .color_token(ColorToken::muted_foreground)
                )
                    .gap(16.0F)
                    .cross_alignment(LayoutAlignment::center)
                    .width(fill)
                    .build();

            auto body = ui.column(
                              section_caption(ui, "Popover · 锚定在触发按钮下方的轻量筛选面板"),
                              std::move(toolbar)
            )
                            .gap(10.0F)
                            .width(fill)
                            .build();

            std::weak_ptr<widget::Popover> weak_popover = popover;
            after_mount = [weak_popover] {
                if (const auto p = weak_popover.lock()) {
                    p->open();
                }
            };

            return make_preview_frame(ui, std::move(body), 22.0F);
        }

        // ─── 2. DropdownMenu ────────────────────────────────────────────────────
        auto build_dropdown_menu_scene(
            const widget::BuildContext& ui,
            std::function<void()>& after_mount
        ) -> std::shared_ptr<scene::NanControl> {
            auto trigger =
                ui.make<widget::Button>("文件操作 ▾").treatment(ButtonTreatment::outlined).build();

            std::vector<MenuItem> items {
                MenuItem {.id = "group_file", .label = "文件", .kind = MenuItemKind::label},
                MenuItem {
                    .id = "new_doc",
                    .label = "新建文档",
                    .shortcut = "Ctrl+N",
                    .kind = MenuItemKind::action,
                },
                MenuItem {
                    .id = "save_doc",
                    .label = "保存更改",
                    .shortcut = "Ctrl+S",
                    .kind = MenuItemKind::action,
                },
                MenuItem {
                    .id = "auto_save",
                    .label = "自动保存",
                    .kind = MenuItemKind::checkbox,
                    .checked = true,
                },
                MenuItem {.id = "sep_export", .kind = MenuItemKind::separator},
                MenuItem {
                    .id = "export_as",
                    .label = "导出为",
                    .kind = MenuItemKind::submenu,
                    .children =
                        {
                            MenuItem {
                                .id = "export_pdf",
                                .label = "PDF 文档",
                                .kind = MenuItemKind::action,
                            },
                            MenuItem {
                                .id = "export_md",
                                .label = "Markdown",
                                .kind = MenuItemKind::action,
                            },
                            MenuItem {
                                .id = "export_png",
                                .label = "PNG 图像",
                                .kind = MenuItemKind::action,
                            },
                        },
                },
                MenuItem {
                    .id = "restore_history",
                    .label = "恢复历史版本",
                    .kind = MenuItemKind::action,
                    .disabled = true,
                },
            };

            auto menu = ui.make<widget::DropdownMenu>(trigger, std::move(items))
                            .selection_mode(MenuSelectionMode::multiple)
                            .placement(OverlayPlacement::bottom)
                            .alignment(OverlayAlignment::start)
                            .gap(6.0F)
                            .build();

            auto toolbar = ui.row(
                                 menu,
                                 ui.make<widget::Label>(
                                       "包含分组标题、快捷键提示、勾选项、分隔线、子菜单与禁用项"
                                 )
                                     .typography_role(TypographyRole::caption)
                                     .color_token(ColorToken::muted_foreground)
            )
                               .gap(16.0F)
                               .cross_alignment(LayoutAlignment::center)
                               .width(fill)
                               .build();

            auto body =
                ui.column(
                      section_caption(ui, "DropdownMenu · 基于 MenuItem 模型的锚定下拉菜单"),
                      std::move(toolbar)
                )
                    .gap(10.0F)
                    .width(fill)
                    .build();

            std::weak_ptr<widget::DropdownMenu> weak_menu = menu;
            after_mount = [weak_menu] {
                if (const auto m = weak_menu.lock()) {
                    m->open();
                }
            };

            return make_preview_frame(ui, std::move(body), 22.0F);
        }

        // ─── 3. ContextMenu ─────────────────────────────────────────────────────
        auto
        build_context_menu_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto canvas_content =
                ui.column(
                      ui.make<widget::Label>("右键点击此区域打开上下文菜单")
                          .typography_role(TypographyRole::subtitle),
                      ui.make<widget::Label>(
                            "菜单在指针位置展开，并复用 DropdownMenu 的键盘导航与关闭规则"
                      )
                          .typography_role(TypographyRole::caption)
                          .color_token(ColorToken::muted_foreground)
                )
                    .gap(6.0F)
                    .cross_alignment(LayoutAlignment::center)
                    .build();

            auto canvas = ui.surface(ui.center(std::move(canvas_content)).width(fill).height(fill))
                              .box_style(
                                  theme::BoxStyle {
                                      .fill = ThemeColor::token(ColorToken::muted),
                                      .border = ThemeColor::token(ColorToken::border),
                                      .border_width = ThemeScalar::token(ScalarToken::border_thin),
                                      .radius = ThemeScalar::token(ScalarToken::radius_md),
                                  }
                              )
                              .padding(NanInsets::all(18.0F))
                              .width(fill)
                              .height(fill)
                              .build();

            std::vector<MenuItem> items {
                MenuItem {
                    .id = "copy",
                    .label = "复制",
                    .shortcut = "Ctrl+C",
                    .kind = MenuItemKind::action,
                },
                MenuItem {
                    .id = "paste",
                    .label = "粘贴",
                    .shortcut = "Ctrl+V",
                    .kind = MenuItemKind::action,
                },
                MenuItem {
                    .id = "rename",
                    .label = "重命名",
                    .shortcut = "F2",
                    .kind = MenuItemKind::action,
                },
                MenuItem {.id = "sep_danger", .kind = MenuItemKind::separator},
                MenuItem {
                    .id = "delete",
                    .label = "删除",
                    .shortcut = "Del",
                    .kind = MenuItemKind::action,
                },
            };

            auto ctx_menu = ui.make<widget::ContextMenu>(canvas, std::move(items))
                                .width(fill)
                                .height(fill)
                                .build();

            auto body =
                ui.column(
                      section_caption(ui, "ContextMenu · 包裹目标画布并在指针坐标处弹出菜单"),
                      ui.expanded(ctx_menu)
                )
                    .gap(10.0F)
                    .width(fill)
                    .height(fill)
                    .build();

            std::weak_ptr<widget::ContextMenu> weak_ctx = ctx_menu;
            std::weak_ptr<scene::NanControl> weak_canvas = canvas;
            after_mount = [weak_ctx, weak_canvas] {
                const auto menu = weak_ctx.lock();
                if (!menu) {
                    return;
                }
                NanPoint anchor(260.0F, 108.0F);
                if (const auto target = weak_canvas.lock()) {
                    const auto bounds = target->global_bounds();
                    if (bounds.is_valid()) {
                        anchor = NanPoint(
                            bounds.get_left() + bounds.get_width() * 0.34F,
                            bounds.get_top() + 34.0F
                        );
                    }
                }
                menu->open_at(anchor);
            };

            return make_preview_frame(ui, std::move(body), 22.0F);
        }

        // ─── 4. CommandPalette ──────────────────────────────────────────────────
        auto build_command_palette_scene(
            const widget::BuildContext& ui,
            std::function<void()>& after_mount
        ) -> std::shared_ptr<scene::NanControl> {
            std::vector<MenuItem> commands {
                MenuItem {.id = "group_file", .label = "文件", .kind = MenuItemKind::label},
                MenuItem {
                    .id = "quick_open",
                    .label = "快速打开文件",
                    .shortcut = "Ctrl+P",
                    .kind = MenuItemKind::action,
                },
                MenuItem {
                    .id = "save_all",
                    .label = "保存全部文档",
                    .shortcut = "Ctrl+Shift+S",
                    .kind = MenuItemKind::action,
                },
                MenuItem {.id = "sep_view", .kind = MenuItemKind::separator},
                MenuItem {.id = "group_view", .label = "视图", .kind = MenuItemKind::label},
                MenuItem {
                    .id = "toggle_sidebar",
                    .label = "切换侧边导航栏",
                    .shortcut = "Ctrl+B",
                    .kind = MenuItemKind::action,
                },
                MenuItem {.id = "sep_theme", .kind = MenuItemKind::separator},
                MenuItem {.id = "group_theme", .label = "主题", .kind = MenuItemKind::label},
                MenuItem {
                    .id = "toggle_theme",
                    .label = "切换亮色 / 暗色主题",
                    .shortcut = "Ctrl+Shift+T",
                    .kind = MenuItemKind::action,
                },
            };

            auto palette =
                ui.make<widget::CommandPalette>(std::move(commands), "输入命令或搜索操作…")
                    .max_list_height(250.0F)
                    .build();

            auto backdrop =
                ui.column(
                      ui.make<widget::Label>("工作区命令中心")
                          .typography_role(TypographyRole::title),
                      ui.make<widget::Label>(
                            "CommandPalette 以模态浮层呈现查询框与分组命令列表，焦点始终留在输入框并实时过滤结果。"
                      )
                          .text_wrap(theme::TextWrap::wrap)
                          .color_token(ColorToken::muted_foreground),
                      ui.make<widget::Button>("打开命令面板（Ctrl+K）")
                          .treatment(ButtonTreatment::outlined)
                          .on_click([weak_p = std::weak_ptr<widget::CommandPalette>(palette)] {
                              if (const auto p = weak_p.lock()) {
                                  p->open();
                              }
                          }),
                      palette
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            std::weak_ptr<widget::CommandPalette> weak_palette = palette;
            after_mount = [weak_palette] {
                if (const auto p = weak_palette.lock()) {
                    p->open();
                }
            };

            return make_preview_frame(ui, std::move(backdrop), 24.0F);
        }

        // ─── 5. HoverCard ───────────────────────────────────────────────────────
        auto
        build_hover_card_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto trigger = ui.make<widget::Button>("@NandinaUI")
                               .tone(ButtonTone::primary)
                               .treatment(ButtonTreatment::link)
                               .build();

            auto avatar = ui.make<widget::Avatar>("Nandina UI")
                              .initials_mode(widget::AvatarInitials::words)
                              .build();

            auto identity =
                ui.column(
                      ui.make<widget::Label>("NandinaUI").typography_role(TypographyRole::subtitle),
                      ui.make<widget::Label>("@NandinaUI · 原生桌面 UI 框架")
                          .typography_role(TypographyRole::caption)
                          .color_token(ColorToken::muted_foreground)
                )
                    .gap(2.0F)
                    .build();

            auto header = ui.row(std::move(avatar), std::move(identity))
                              .gap(10.0F)
                              .cross_alignment(LayoutAlignment::center)
                              .width(fill)
                              .build();

            auto desc =
                ui.make<widget::Label>(
                      "基于 C++26 的保留模式桌面 GUI 框架，提供声明式构图 DSL、语义主题令牌与文本排版管线。"
                )
                    .text_wrap(theme::TextWrap::wrap)
                    .color_token(ColorToken::muted_foreground)
                    .width(fill)
                    .build();

            auto stats = ui.row(
                               ui.make<widget::Badge>("C++26")
                                   .tone(BadgeTone::primary)
                                   .treatment(BadgeTreatment::filled),
                               ui.make<widget::Badge>("46 组件")
                                   .tone(BadgeTone::neutral)
                                   .treatment(BadgeTreatment::outlined),
                               ui.make<widget::Badge>("SDL3")
                                   .tone(BadgeTone::success)
                                   .treatment(BadgeTreatment::outlined)
            )
                             .gap(6.0F)
                             .cross_alignment(LayoutAlignment::center)
                             .build();

            auto card_content = ui.column(std::move(header), std::move(desc), std::move(stats))
                                    .gap(10.0F)
                                    .width(fill)
                                    .build();

            auto hover_card = ui.make<widget::HoverCard>(trigger, std::move(card_content))
                                  .placement(OverlayPlacement::bottom)
                                  .alignment(OverlayAlignment::center)
                                  .gap(8.0F)
                                  .build();
            hover_card->set_viewport_padding(12.0F);
            // 留足关闭宽限期，确保离屏多帧收敛及初始交互预览时不会被无指针计时器自动收起。
            hover_card->set_close_delay(5.0F);

            auto trigger_row = ui.row(
                                     ui.make<widget::Label>("项目维护团队：")
                                         .color_token(ColorToken::muted_foreground),
                                     hover_card
            )
                                   .gap(4.0F)
                                   .cross_alignment(LayoutAlignment::center)
                                   .width(fill)
                                   .configure([](widget::Row& row) {
                                       row.set_main_alignment(LayoutAlignment::center);
                                   })
                                   .build();

            auto body =
                ui.column(
                      section_caption(ui, "HoverCard · 悬停触发且允许指针移入交互的富内容卡片"),
                      std::move(trigger_row)
                )
                    .gap(10.0F)
                    .width(fill)
                    .build();

            std::weak_ptr<widget::HoverCard> weak_card = hover_card;
            after_mount = [weak_card] {
                if (const auto card = weak_card.lock()) {
                    card->open();
                }
            };

            return make_preview_frame(ui, std::move(body), 22.0F);
        }

        // ─── 6. AlertDialog ─────────────────────────────────────────────────────
        auto
        build_alert_dialog_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto alert_dialog =
                ui.make<widget::AlertDialog>(
                      "永久删除工作区？",
                      "此操作将彻底移除「desktop-client」工作区及其全部本地缓存与索引配置，删除后无法恢复。"
                )
                    .build();
            alert_dialog->set_cancel_text("取消");
            alert_dialog->set_confirm_text("确认删除");
            alert_dialog->set_confirm_tone(ButtonTone::danger);

            auto backdrop =
                ui.column(
                      ui.make<widget::Label>("工作区管理").typography_role(TypographyRole::title),
                      ui.make<widget::Label>(
                            "AlertDialog 固定不可外部点击或 Escape 关闭，并暴露 alertdialog 断言语义，要求用户明确选择。"
                      )
                          .text_wrap(theme::TextWrap::wrap)
                          .color_token(ColorToken::muted_foreground),
                      ui.make<widget::Button>("重新触发删除确认")
                          .tone(ButtonTone::danger)
                          .treatment(ButtonTreatment::outlined)
                          .on_click([weak_d = std::weak_ptr<widget::AlertDialog>(alert_dialog)] {
                              if (const auto d = weak_d.lock()) {
                                  d->open();
                              }
                          }),
                      alert_dialog
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            std::weak_ptr<widget::AlertDialog> weak_dialog = alert_dialog;
            after_mount = [weak_dialog] {
                if (const auto d = weak_dialog.lock()) {
                    d->open();
                }
            };

            return make_preview_frame(ui, std::move(backdrop), 24.0F);
        }

        // ─── 7. Sheet ───────────────────────────────────────────────────────────
        auto build_sheet_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto sheet = ui.make<widget::Sheet>(SheetSide::right, "外观与排版设置").build();
            sheet->set_description("调整界面外观、字体缩放与默认等宽字体。");
            sheet->set_extent(320.0F);

            auto follow_system = ui.make<widget::Switch>("跟随系统外观", true).width(fill).build();

            auto scale_slider = ui.make<widget::Slider>("字体缩放比例", 1.10F, 0.80F, 1.50F, 0.05F)
                                    .show_value_label(true)
                                    .value_suffix("×")
                                    .width(fill)
                                    .build();

            auto font_field = ui.make<widget::TextField>("JetBrains Mono", "输入默认等宽字体族")
                                  .width(fill)
                                  .build();

            auto form = ui.column(
                              follow_system,
                              field_block(ui, "字体缩放比例", scale_slider),
                              field_block(ui, "默认等宽字体", font_field)
            )
                            .gap(14.0F)
                            .width(fill)
                            .build();

            auto restore_btn =
                ui.make<widget::Button>("恢复默认")
                    .treatment(ButtonTreatment::outlined)
                    .on_click([weak_sw = std::weak_ptr<widget::Switch>(follow_system),
                               weak_sl = std::weak_ptr<widget::Slider>(scale_slider),
                               weak_tf = std::weak_ptr<widget::TextField>(font_field)] {
                        if (const auto sw = weak_sw.lock()) {
                            sw->set_checked(true);
                        }
                        if (const auto sl = weak_sl.lock()) {
                            sl->set_value(1.00F);
                        }
                        if (const auto tf = weak_tf.lock()) {
                            tf->set_value("JetBrains Mono");
                        }
                    })
                    .build();

            auto done_btn = ui.make<widget::Button>("完成")
                                .tone(ButtonTone::primary)
                                .treatment(ButtonTreatment::filled)
                                .on_click([weak_s = std::weak_ptr<widget::Sheet>(sheet)] {
                                    if (const auto s = weak_s.lock()) {
                                        s->close();
                                    }
                                })
                                .build();

            auto footer = ui.row(std::move(restore_btn), std::move(done_btn))
                              .gap(8.0F)
                              .width(fill)
                              .configure([](widget::Row& row) {
                                  row.set_main_alignment(LayoutAlignment::end);
                              })
                              .build();

            (void)sheet->set_content(std::move(form));
            (void)sheet->set_footer(std::move(footer));

            auto backdrop =
                ui.column(
                      ui.make<widget::Label>("文档工作台").typography_role(TypographyRole::title),
                      ui.make<widget::Label>(
                            "Sheet 贴靠视口边缘展开，适合承载不打断主画布心智的侧边配置表单与检查器。"
                      )
                          .text_wrap(theme::TextWrap::wrap)
                          .color_token(ColorToken::muted_foreground)
                          .max_width(360.0F),
                      ui.make<widget::Button>("打开右侧设置抽屉")
                          .treatment(ButtonTreatment::outlined)
                          .on_click([weak_s = std::weak_ptr<widget::Sheet>(sheet)] {
                              if (const auto s = weak_s.lock()) {
                                  s->open();
                              }
                          }),
                      sheet
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            std::weak_ptr<widget::Sheet> weak_sheet = sheet;
            after_mount = [weak_sheet] {
                if (const auto s = weak_sheet.lock()) {
                    s->open();
                }
            };

            return make_preview_frame(ui, std::move(backdrop), 24.0F);
        }

        // ─── 8. Tooltip ─────────────────────────────────────────────────────────
        auto build_tooltip_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto sync_btn = ui.make<widget::Button>("同步资源")
                                .tone(ButtonTone::primary)
                                .treatment(ButtonTreatment::tonal)
                                .build();

            auto tooltip =
                ui.make<widget::Tooltip>("立即同步本地资源索引并刷新缓存（Ctrl+R）", sync_btn)
                    .placement(widget::OverlayPlacement::bottom)
                    .build();
            tooltip->set_delay(0.15F);

            auto toolbar_row =
                ui.row(
                      ui.make<widget::Button>("新建快照").treatment(ButtonTreatment::outlined),
                      tooltip,
                      ui.make<widget::Button>("导出报告").treatment(ButtonTreatment::outlined)
                )
                    .gap(10.0F)
                    .cross_alignment(LayoutAlignment::center)
                    .build();

            auto toolbar_surface =
                ui.surface(std::move(toolbar_row))
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(ColorToken::background),
                            .border = ThemeColor::token(ColorToken::border),
                            .border_width = ThemeScalar::token(ScalarToken::border_thin),
                            .radius = ThemeScalar::token(ScalarToken::radius_md),
                        }
                    )
                    .padding(NanInsets::symmetric(12.0F, 10.0F))
                    .build();

            auto centered_toolbar = ui.row(std::move(toolbar_surface))
                                        .width(fill)
                                        .configure([](widget::Row& row) {
                                            row.set_main_alignment(LayoutAlignment::center);
                                        })
                                        .build();

            auto body =
                ui.column(
                      section_caption(ui, "Tooltip · 指针悬停或键盘聚焦时弹出的非交互式提示气泡"),
                      std::move(centered_toolbar)
                )
                    .gap(18.0F)
                    .width(fill)
                    .build();

            std::weak_ptr<widget::Tooltip> weak_tooltip = tooltip;
            after_mount = [weak_tooltip] {
                if (const auto t = weak_tooltip.lock()) {
                    t->show();
                }
            };

            return make_preview_frame(ui, std::move(body), 22.0F);
        }

    } // namespace

    void register_overlay_scenes(std::vector<SnapshotScene>& out) {
        out.push_back(
            SnapshotScene {
                .id = "popover",
                .title = "Popover",
                .category = "浮层与反馈",
                .width = 720,
                .height = 340,
                .settle_frames = 14,
                .build = build_popover_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "dropdown_menu",
                .title = "DropdownMenu",
                .category = "浮层与反馈",
                .width = 720,
                .height = 380,
                .settle_frames = 14,
                .build = build_dropdown_menu_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "context_menu",
                .title = "ContextMenu",
                .category = "浮层与反馈",
                .width = 720,
                .height = 340,
                .settle_frames = 14,
                .build = build_context_menu_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "command_palette",
                .title = "CommandPalette",
                .category = "浮层与反馈",
                .width = 760,
                .height = 420,
                .settle_frames = 14,
                .build = build_command_palette_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "hover_card",
                .title = "HoverCard",
                .category = "浮层与反馈",
                .width = 720,
                .height = 320,
                .settle_frames = 14,
                .build = build_hover_card_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "alert_dialog",
                .title = "AlertDialog",
                .category = "浮层与反馈",
                .width = 720,
                .height = 360,
                .settle_frames = 14,
                .build = build_alert_dialog_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "sheet",
                .title = "Sheet",
                .category = "浮层与反馈",
                .width = 780,
                .height = 400,
                .settle_frames = 14,
                .build = build_sheet_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "tooltip",
                .title = "Tooltip",
                .category = "浮层与反馈",
                .width = 720,
                .height = 240,
                .settle_frames = 12,
                .build = build_tooltip_scene,
            }
        );
    }

} // namespace nandina::doc_snapshots
