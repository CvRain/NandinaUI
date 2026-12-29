//
// probe/doc_snapshots/pilot_scenes — 试点组件文档预览场景（Button / TextField / DataTable / Dialog）。
//
// 场景代码与 docs/components/{button,text_field,data_table,dialog}.md 保持对应，
// 既作为交互预览程序内容，也用于批量生成高质量文档配图。
//

#include "scene_helpers.hpp"
#include "scene_registry.hpp"

#include <nandina/theme/design_system.hpp>
#include <nandina/widget/authoring.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/builtin_component_traits.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/card.hpp>
#include <nandina/widget/data_table.hpp>
#include <nandina/widget/dialog.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/text_field.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nandina::doc_snapshots
{
    namespace
    {
        using foundation::NanInsets;
        using theme::ButtonSize;
        using theme::ButtonTone;
        using theme::ButtonTreatment;
        using theme::ColorToken;
        using theme::ScalarToken;
        using theme::ThemeColor;
        using theme::ThemeScalar;
        using theme::TypographyRole;
        using widget::authoring::fill;

        // ─── 1. Button ──────────────────────────────────────────────────────────
        auto build_button_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto treatments = ui.row(
                                    ui.make<widget::Button>("主要 Filled")
                                        .tone(ButtonTone::primary)
                                        .treatment(ButtonTreatment::filled),
                                    ui.make<widget::Button>("柔和 Tonal")
                                        .tone(ButtonTone::primary)
                                        .treatment(ButtonTreatment::tonal),
                                    ui.make<widget::Button>("描边 Outlined")
                                        .tone(ButtonTone::primary)
                                        .treatment(ButtonTreatment::outlined),
                                    ui.make<widget::Button>("幽灵 Ghost")
                                        .tone(ButtonTone::primary)
                                        .treatment(ButtonTreatment::ghost),
                                    ui.make<widget::Button>("链接 Link")
                                        .tone(ButtonTone::primary)
                                        .treatment(ButtonTreatment::link)
            )
                                  .gap(12.0F)
                                  .cross_alignment(widget::LayoutAlignment::center)
                                  .build();

            auto tones_and_states = ui.row(
                                          ui.make<widget::Button>("Primary")
                                              .tone(ButtonTone::primary)
                                              .treatment(ButtonTreatment::filled),
                                          ui.make<widget::Button>("Secondary")
                                              .tone(ButtonTone::secondary)
                                              .treatment(ButtonTreatment::filled),
                                          ui.make<widget::Button>("Neutral")
                                              .tone(ButtonTone::neutral)
                                              .treatment(ButtonTreatment::outlined),
                                          ui.make<widget::Button>("删除记录")
                                              .tone(ButtonTone::danger)
                                              .treatment(ButtonTreatment::filled),
                                          ui.make<widget::Button>("危险次操作")
                                              .tone(ButtonTone::danger)
                                              .treatment(ButtonTreatment::tonal),
                                          ui.make<widget::Button>("已禁用").disabled(true)
            )
                                        .gap(12.0F)
                                        .cross_alignment(widget::LayoutAlignment::center)
                                        .build();

            auto sizes = ui.row(
                               ui.make<widget::Button>("Small 32px")
                                   .treatment(ButtonTreatment::outlined)
                                   .configure([](widget::Button& btn) {
                                       btn.set_button_size(ButtonSize::small);
                                   }),
                               ui.make<widget::Button>("Medium 36px")
                                   .treatment(ButtonTreatment::outlined)
                                   .configure([](widget::Button& btn) {
                                       btn.set_button_size(ButtonSize::medium);
                                   }),
                               ui.make<widget::Button>("Large 40px")
                                   .treatment(ButtonTreatment::outlined)
                                   .configure([](widget::Button& btn) {
                                       btn.set_button_size(ButtonSize::large);
                                   })
            )
                             .gap(12.0F)
                             .cross_alignment(widget::LayoutAlignment::center)
                             .build();

            auto content = ui.column(
                                 section_caption(ui, "视觉权重（ButtonTreatment）"),
                                 std::move(treatments),
                                 ui.make<widget::Divider>().width(fill),
                                 section_caption(ui, "语义色调与禁用态（ButtonTone / disabled）"),
                                 std::move(tones_and_states),
                                 ui.make<widget::Divider>().width(fill),
                                 section_caption(ui, "尺寸档位（ButtonSize）"),
                                 std::move(sizes)
            )
                               .gap(12.0F)
                               .width(fill)
                               .build();

            return make_preview_frame(ui, std::move(content), 24.0F);
        }

        // ─── 2. TextField ───────────────────────────────────────────────────────
        auto
        build_text_field_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto focused_input =
                ui.make<widget::TextField>("nandina-desktop", "请输入项目名称").width(fill).build();

            auto placeholder_input =
                ui.make<widget::TextField>("", "搜索组件或文档关键词…").width(fill).build();

            auto password_input = ui.make<widget::TextField>("SuperSecret123", "请输入密码")
                                      .input_purpose(scene::TextInputPurpose::password)
                                      .width(fill)
                                      .build();

            auto invalid_input = ui.make<widget::TextField>("not-an-email", "邮箱地址")
                                     .invalid(true)
                                     .width(fill)
                                     .build();

            auto readonly_input = ui.make<widget::TextField>("nan_live_9f8a2c41", "API Token")
                                      .read_only(true)
                                      .width(fill)
                                      .build();

            auto disabled_input = ui.make<widget::TextField>("系统保留字段", "不可编辑")
                                      .disabled(true)
                                      .width(fill)
                                      .build();

            auto left_col =
                ui.column(
                      field_block(ui, "聚焦态（含焦点环与插入符）", focused_input),
                      field_block(ui, "密码掩码（TextInputPurpose::password）", password_input),
                      field_block(ui, "只读态（可聚焦复制，muted 弱化底）", readonly_input)
                )
                    .gap(16.0F)
                    .width(fill)
                    .build();

            auto right_col = ui.column(
                                   field_block(ui, "常规占位（Placeholder）", placeholder_input),
                                   field_block(ui, "校验失败（invalid = true）", invalid_input),
                                   field_block(ui, "禁用态（disabled = true）", disabled_input)
            )
                                 .gap(16.0F)
                                 .width(fill)
                                 .build();

            auto columns =
                ui.row(ui.expanded(std::move(left_col)), ui.expanded(std::move(right_col)))
                    .gap(20.0F)
                    .width(fill)
                    .build();

            std::weak_ptr<widget::TextField> weak_focus = focused_input;
            after_mount = [weak_focus] {
                if (const auto field = weak_focus.lock()) {
                    field->request_focus();
                }
            };

            return make_preview_frame(ui, std::move(columns), 24.0F);
        }

        // ─── 3. DataTable ───────────────────────────────────────────────────────
        struct TaskRow {
            std::uint64_t id = 0;
            std::string code;
            std::string title;
            std::string status;
            std::string owner;
        };

        class TaskTableModel final: public widget::TypedRowModelBase<TaskTableModel> {
        public:
            std::vector<TaskRow> rows;

            [[nodiscard]] auto row_count() const noexcept -> std::size_t override {
                return rows.size();
            }

            [[nodiscard]] auto row_id(const std::size_t row) const -> widget::RowId override {
                return {.value = rows.at(row).id};
            }
        };

        class StatusBadgeDelegate final: public widget::TypedItemDelegate<TaskTableModel> {
        protected:
            auto create_typed(
                const widget::BuildContext& ui,
                const TaskTableModel& model,
                const widget::ItemBinding& binding
            ) -> std::shared_ptr<scene::NanControl> override {
                auto badge =
                    ui.make<widget::Badge>(model.rows.at(binding.model_row).status).build();
                auto row = ui.row(badge)
                               .cross_alignment(widget::LayoutAlignment::center)
                               .width(fill)
                               .height(fill)
                               .build();
                return ui.surface(std::move(row))
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::transparent(ColorToken::background),
                            .border = ThemeColor::transparent(ColorToken::border),
                            .border_width = ThemeScalar::literal(0.0F),
                            .radius = ThemeScalar::literal(4.0F),
                        }
                    )
                    .padding(NanInsets::symmetric(6.0F, 0.0F))
                    .width(fill)
                    .height(fill)
                    .build();
            }

            void update_typed(
                scene::NanControl& control,
                const TaskTableModel& model,
                const widget::ItemBinding& binding
            ) override {
                auto& cell = static_cast<widget::Surface&>(control);
                cell.set_box_style(
                    theme::BoxStyle {
                        .fill = binding.state.selected
                            ? ThemeColor::token(ColorToken::accent)
                            : ThemeColor::transparent(ColorToken::background),
                        .border = ThemeColor::transparent(ColorToken::border),
                        .border_width = ThemeScalar::literal(0.0F),
                        .radius = ThemeScalar::literal(4.0F),
                    }
                );
                auto* row = cell.child();
                if (row == nullptr || row->child_count() == 0) {
                    return;
                }
                auto* badge = static_cast<widget::Badge*>(row->get_child(0));
                if (badge == nullptr) {
                    return;
                }
                const auto& status = model.rows.at(binding.model_row).status;
                badge->set_text(status);
                if (status == "已完成") {
                    badge->set_tone(theme::BadgeTone::success);
                    badge->set_treatment(theme::BadgeTreatment::outlined);
                }
                else if (status == "进行中") {
                    badge->set_tone(theme::BadgeTone::primary);
                    badge->set_treatment(theme::BadgeTreatment::filled);
                }
                else if (status == "待复核") {
                    badge->set_tone(theme::BadgeTone::warning);
                    badge->set_treatment(theme::BadgeTreatment::outlined);
                }
                else {
                    badge->set_tone(theme::BadgeTone::neutral);
                    badge->set_treatment(theme::BadgeTreatment::outlined);
                }
            }
        };

        auto
        build_data_table_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto model = std::make_shared<TaskTableModel>();
            model->rows = {
                {.id = 101,
                 .code = "UI-101",
                 .title = "冻结 1.0 公开头文件边界",
                 .status = "已完成",
                 .owner = "Core"},
                {.id = 102,
                 .code = "UI-102",
                 .title = "组件文档统一标准与源码核对",
                 .status = "已完成",
                 .owner = "Docs"},
                {.id = 103,
                 .code = "UI-103",
                 .title = "离屏高分文档配图与预览器",
                 .status = "进行中",
                 .owner = "Tools"},
                {.id = 104,
                 .code = "UI-104",
                 .title = "Windows 双屏混合 DPI 回归",
                 .status = "待复核",
                 .owner = "Platform"},
                {.id = 105,
                 .code = "UI-105",
                 .title = "Wayland 分数缩放与 IME 验收",
                 .status = "计划中",
                 .owner = "Platform"},
            };

            auto code_col = widget::text_column<TaskTableModel>(
                {.value = "code"},
                "编号",
                [](const TaskTableModel& m, const std::size_t row) { return m.rows.at(row).code; },
                widget::TableColumn {.width = 96.0F}
            );
            widget::set_local_sort<TaskTableModel>(
                code_col,
                [](const TaskTableModel& m, const std::size_t lhs, const std::size_t rhs) {
                    return m.rows.at(lhs).code <=> m.rows.at(rhs).code;
                }
            );

            auto title_col = widget::text_column<TaskTableModel>(
                {.value = "title"},
                "任务名称",
                [](const TaskTableModel& m, const std::size_t row) { return m.rows.at(row).title; },
                widget::TableColumn {.flex = 2.2F}
            );
            widget::set_local_sort<TaskTableModel>(
                title_col,
                [](const TaskTableModel& m, const std::size_t lhs, const std::size_t rhs) {
                    return m.rows.at(lhs).title <=> m.rows.at(rhs).title;
                }
            );

            auto status_col = widget::custom_column(
                {.value = "status"},
                "状态",
                widget::TableColumn {.width = 112.0F},
                std::make_shared<StatusBadgeDelegate>()
            );

            auto owner_col = widget::text_column<TaskTableModel>(
                {.value = "owner"},
                "模块",
                [](const TaskTableModel& m, const std::size_t row) { return m.rows.at(row).owner; },
                widget::TableColumn {.width = 108.0F}
            );

            auto table = ui.make<widget::DataTable>(
                               std::vector<widget::DataTableColumn> {
                                   std::move(code_col),
                                   std::move(title_col),
                                   std::move(status_col),
                                   std::move(owner_col),
                               },
                               widget::SelectionMode::multiple,
                               widget::SelectionBehavior::rows
            )
                             .width(fill)
                             .height(212.0F)
                             .build();
            table->set_row_height(34.0F);
            table->set_model(model);

            std::weak_ptr<widget::DataTable> weak_table = table;
            after_mount = [weak_table] {
                if (const auto t = weak_table.lock()) {
                    (void)t->set_sort(
                        widget::SortSpec {
                            .column = {.value = "code"},
                            .direction = widget::SortDirection::ascending,
                        }
                    );
                    (void)t->apply_selection(
                        widget::SelectionOp::replace,
                        widget::CellId {.row = {.value = 103}, .column = {.value = "title"}}
                    );
                }
            };

            auto table_box =
                ui.surface(table)
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(ColorToken::background),
                            .border = ThemeColor::token(ColorToken::border),
                            .border_width = ThemeScalar::token(ScalarToken::border_thin),
                            .radius = ThemeScalar::token(ScalarToken::radius_md),
                        }
                    )
                    .padding(NanInsets::all(6.0F))
                    .width(fill)
                    .build();

            auto content = ui.column(
                                 section_caption(
                                     ui,
                                     "虚拟化数据表格：本地升序排序 + 整行选中 + 自定义 Badge 委托列"
                                 ),
                                 std::move(table_box)
            )
                               .gap(10.0F)
                               .width(fill)
                               .build();

            return make_preview_frame(ui, std::move(content), 20.0F);
        }

        // ─── 4. Dialog ──────────────────────────────────────────────────────────
        auto build_dialog_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto dialog = ui.make<widget::Dialog>("放弃未保存的更改？").build();
            dialog->set_content(
                ui.make<widget::Label>(
                      "当前文档有 3 处尚未保存的编辑。如果现在关闭页面，这些修改将被永久丢弃且无法恢复。"
                )
                    .text_wrap(theme::TextWrap::wrap)
                    .color_token(ColorToken::muted_foreground)
                    .width(fill)
                    .build()
            );
            dialog->set_footer(ui.row(
                                     ui.make<widget::Button>("继续编辑")
                                         .treatment(ButtonTreatment::outlined)
                                         .on_click([weak = std::weak_ptr<widget::Dialog>(dialog)] {
                                             if (const auto d = weak.lock()) {
                                                 d->close();
                                             }
                                         }),
                                     ui.make<widget::Button>("放弃更改")
                                         .tone(ButtonTone::danger)
                                         .treatment(ButtonTreatment::filled)
                                         .on_click([weak = std::weak_ptr<widget::Dialog>(dialog)] {
                                             if (const auto d = weak.lock()) {
                                                 d->close();
                                             }
                                         })
            )
                                   .gap(8.0F)
                                   .build());

            auto backdrop =
                ui.column(
                      ui.make<widget::Label>("工作区设置").typography_role(TypographyRole::title),
                      ui.make<widget::Label>(
                            "Dialog 打开后由窗口级 OverlayHost 居中承载，并铺设半透明遮罩阻断底层页面输入。"
                      )
                          .text_wrap(theme::TextWrap::wrap)
                          .color_token(ColorToken::muted_foreground),
                      ui.make<widget::Button>("重新打开对话框")
                          .treatment(ButtonTreatment::outlined)
                          .on_click([weak = std::weak_ptr<widget::Dialog>(dialog)] {
                              if (const auto d = weak.lock()) {
                                  d->open();
                              }
                          }),
                      dialog
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            std::weak_ptr<widget::Dialog> weak_dialog = dialog;
            after_mount = [weak_dialog] {
                if (const auto d = weak_dialog.lock()) {
                    d->open();
                }
            };

            return make_preview_frame(ui, std::move(backdrop), 24.0F);
        }

    } // namespace

    void register_pilot_scenes(std::vector<SnapshotScene>& out) {
        out.push_back(
            SnapshotScene {
                .id = "button",
                .title = "Button",
                .category = "输入与操作",
                .width = 780,
                .height = 310,
                .settle_frames = 4,
                .build = build_button_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "text_field",
                .title = "TextField",
                .category = "文本输入",
                .width = 780,
                .height = 300,
                .settle_frames = 4,
                .build = build_text_field_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "data_table",
                .title = "DataTable",
                .category = "数据视图",
                .width = 780,
                .height = 310,
                .settle_frames = 6,
                .build = build_data_table_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "dialog",
                .title = "Dialog",
                .category = "浮层与弹窗",
                .width = 720,
                .height = 360,
                .settle_frames = 14,
                .build = build_dialog_scene,
            }
        );
    }

} // namespace nandina::doc_snapshots
