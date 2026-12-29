//
// probe/doc_snapshots/scenes_containers — 容器、数据视图与布局原语文档预览场景。
//
// 覆盖 8 个文档场景：Card / AspectRatio / Resizable / Table / ListView / TreeView /
// Surface / layout_containers，与 docs/components/ 对应章节保持一致。
//

#include "scene_helpers.hpp"
#include "scene_registry.hpp"

#include <nandina/scene/anchor_canvas.hpp>
#include <nandina/scene/node_ref.hpp>
#include <nandina/theme/design_system.hpp>
#include <nandina/widget/aspect_ratio.hpp>
#include <nandina/widget/authoring.hpp>
#include <nandina/widget/badge.hpp>
#include <nandina/widget/builtin_component_traits.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/card.hpp>
#include <nandina/widget/chip.hpp>
#include <nandina/widget/divider.hpp>
#include <nandina/widget/grid.hpp>
#include <nandina/widget/image.hpp>
#include <nandina/widget/item_delegate.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/layout.hpp>
#include <nandina/widget/list_view.hpp>
#include <nandina/widget/resizable.hpp>
#include <nandina/widget/row_model.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/table.hpp>
#include <nandina/widget/tree_model.hpp>
#include <nandina/widget/tree_view.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nandina::doc_snapshots
{
    namespace
    {
        using foundation::NanInsets;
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
        using widget::LayoutAxis;
        using widget::authoring::fill;

        [[nodiscard]] auto make_bordered_box(
            const widget::BuildContext& ui,
            std::shared_ptr<scene::NanControl> child,
            const ColorToken fill_token,
            const NanInsets padding,
            const ScalarToken radius = ScalarToken::radius_md
        ) -> widget::authoring::NodeBuilder<widget::Surface> {
            return ui.surface(std::move(child))
                .box_style(
                    theme::BoxStyle {
                        .fill = ThemeColor::token(fill_token),
                        .border = ThemeColor::token(ColorToken::border),
                        .border_width = ThemeScalar::token(ScalarToken::border_thin),
                        .radius = ThemeScalar::token(radius),
                    }
                )
                .padding(padding)
                .width(fill);
        }

        // ─── 1. Card ────────────────────────────────────────────────────────────
        auto build_card_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto left_header = ui.row(
                                     ui.make<widget::Label>("发布检查清单")
                                         .typography_role(TypographyRole::subtitle)
                                         .color_token(ColorToken::card_foreground),
                                     ui.make<widget::Badge>("v1.0")
                                         .tone(BadgeTone::primary)
                                         .treatment(BadgeTreatment::outlined)
            )
                                   .cross_alignment(LayoutAlignment::center)
                                   .width(fill)
                                   .configure([](widget::Row& r) {
                                       r.set_main_alignment(LayoutAlignment::space_between);
                                   });

            auto left_actions = ui.row(
                                      ui.make<widget::Button>("查看详情")
                                          .tone(ButtonTone::primary)
                                          .treatment(ButtonTreatment::filled)
                                          .configure([](widget::Button& b) {
                                              b.set_button_size(ButtonSize::small);
                                          }),
                                      ui.make<widget::Button>("稍后处理")
                                          .tone(ButtonTone::neutral)
                                          .treatment(ButtonTreatment::outlined)
                                          .configure([](widget::Button& b) {
                                              b.set_button_size(ButtonSize::small);
                                          })
            )
                                    .gap(8.0F)
                                    .cross_alignment(LayoutAlignment::center);

            auto default_card =
                ui.make<widget::Card>()
                    .width(fill)
                    .height(216.0F)
                    .child(
                        ui.column(
                              std::move(left_header),
                              ui.make<widget::Label>(
                                    "Card 默认应用设计系统配方中的内边距、圆角、边框与柔和阴影，适合承载结构化摘要信息与操作入口。"
                              )
                                  .typography_role(TypographyRole::body)
                                  .color_token(ColorToken::muted_foreground)
                                  .text_wrap(theme::TextWrap::wrap)
                                  .width(fill),
                              std::move(left_actions)
                        )
                            .gap(12.0F)
                            .width(fill)
                    )
                    .build();

            auto media_body =
                ui.padding(
                      NanInsets::symmetric(16.0F, 12.0F),
                      ui.column(
                            ui.make<widget::Label>("南天竹视觉主题")
                                .typography_role(TypographyRole::subtitle)
                                .color_token(ColorToken::card_foreground),
                            ui.make<widget::Label>(
                                  "将 content_insets 设为 0 后，顶部封面图可紧贴卡片边界，正文区域再独立设置内边距。"
                            )
                                .typography_role(TypographyRole::caption)
                                .color_token(ColorToken::muted_foreground)
                                .text_wrap(theme::TextWrap::wrap)
                                .width(fill)
                      )
                          .gap(6.0F)
                          .width(fill)
                )
                    .width(fill);

            auto media_card =
                ui.make<widget::Card>()
                    .content_insets(NanInsets::all(0.0F))
                    .width(fill)
                    .height(216.0F)
                    .child(ui.column(
                                 ui.make<widget::Image>("res://images/nandina_cover_2.jpg")
                                     .image_scale(widget::ImageScale::cover)
                                     .width(fill)
                                     .height(110.0F),
                                 std::move(media_body)
                    )
                               .width(fill))
                    .build();

            auto row = ui.row(
                             ui.expanded(field_block(
                                 ui,
                                 "默认内边距卡片（Card Recipe Insets）",
                                 std::move(default_card),
                                 8.0F
                             )),
                             ui.expanded(field_block(
                                 ui,
                                 "零内边距媒体卡片（content_insets = 0）",
                                 std::move(media_card),
                                 8.0F
                             ))
            )
                           .gap(20.0F)
                           .width(fill)
                           .build();

            return make_preview_frame(ui, std::move(row), 22.0F);
        }

        // ─── 2. AspectRatio ─────────────────────────────────────────────────────
        auto build_aspect_ratio_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto make_ratio_column = [&](std::string ratio_badge,
                                         BadgeTone tone,
                                         BadgeTreatment treatment,
                                         std::string note,
                                         const float ratio,
                                         std::shared_ptr<scene::NanControl> inner) {
                auto header = ui.row(
                                    ui.make<widget::Badge>(std::move(ratio_badge))
                                        .tone(tone)
                                        .treatment(treatment),
                                    ui.make<widget::Label>(std::move(note))
                                        .typography_role(TypographyRole::caption)
                                        .color_token(ColorToken::muted_foreground)
                )
                                  .gap(8.0F)
                                  .cross_alignment(LayoutAlignment::center);

                auto stage = make_bordered_box(
                                 ui,
                                 ui.aspect_ratio(ratio, LayoutAlignment::center)
                                     .width(fill)
                                     .height(fill)
                                     .child(std::move(inner))
                                     .build(),
                                 ColorToken::muted,
                                 NanInsets::all(8.0F),
                                 ScalarToken::radius_md
                )
                                 .height(168.0F);

                return ui.column(std::move(header), std::move(stage)).gap(8.0F).width(fill).build();
            };

            auto media_16_9 = ui.make<widget::Image>("res://images/nandina_cover_1.jpg")
                                  .image_scale(widget::ImageScale::cover)
                                  .width(fill)
                                  .height(fill)
                                  .build();

            auto box_4_3 =
                ui.surface(ui.center(ui.column(
                                           ui.make<widget::Label>("4 : 3")
                                               .typography_role(TypographyRole::subtitle)
                                               .color_token(ColorToken::primary_foreground),
                                           ui.make<widget::Label>("标准卡片比例")
                                               .typography_role(TypographyRole::caption)
                                               .color_token(ColorToken::primary_foreground)
                           )
                                         .gap(2.0F)
                                         .cross_alignment(LayoutAlignment::center)))
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(ColorToken::primary),
                            .border = ThemeColor::transparent(ColorToken::border),
                            .border_width = ThemeScalar::literal(0.0F),
                            .radius = ThemeScalar::token(ScalarToken::radius_sm),
                        }
                    )
                    .padding(NanInsets::all(8.0F))
                    .width(fill)
                    .height(fill)
                    .build();

            auto box_1_1 =
                ui.surface(ui.center(ui.column(
                                           ui.make<widget::Label>("1 : 1")
                                               .typography_role(TypographyRole::subtitle)
                                               .color_token(ColorToken::accent_foreground),
                                           ui.make<widget::Label>("等比方形")
                                               .typography_role(TypographyRole::caption)
                                               .color_token(ColorToken::muted_foreground)
                           )
                                         .gap(2.0F)
                                         .cross_alignment(LayoutAlignment::center)))
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(ColorToken::accent),
                            .border = ThemeColor::token(ColorToken::primary),
                            .border_width = ThemeScalar::literal(1.5F),
                            .radius = ThemeScalar::token(ScalarToken::radius_sm),
                        }
                    )
                    .padding(NanInsets::all(8.0F))
                    .width(fill)
                    .height(fill)
                    .build();

            auto cards = ui.row(
                               ui.expanded(make_ratio_column(
                                   "16 : 9",
                                   BadgeTone::primary,
                                   BadgeTreatment::filled,
                                   "宽屏封面",
                                   16.0F / 9.0F,
                                   std::move(media_16_9)
                               )),
                               ui.expanded(make_ratio_column(
                                   "4 : 3",
                                   BadgeTone::info,
                                   BadgeTreatment::outlined,
                                   "内容画框",
                                   4.0F / 3.0F,
                                   std::move(box_4_3)
                               )),
                               ui.expanded(make_ratio_column(
                                   "1 : 1",
                                   BadgeTone::success,
                                   BadgeTreatment::outlined,
                                   "方形缩略图",
                                   1.0F,
                                   std::move(box_1_1)
                               ))
            )
                             .gap(16.0F)
                             .width(fill);

            auto content =
                ui.column(
                      section_caption(
                          ui,
                          "固定宽高比内接容器（AspectRatio）：等大外框内自动求取最大内接矩形"
                      ),
                      std::move(cards)
                )
                    .gap(12.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 20.0F);
        }

        // ─── 3. Resizable ───────────────────────────────────────────────────────
        auto build_resizable_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto make_outline_item = [&](std::string text,
                                         const bool active) -> std::shared_ptr<scene::NanControl> {
                if (active) {
                    return ui
                        .surface(ui.make<widget::Label>(std::move(text))
                                     .typography_role(TypographyRole::label)
                                     .color_token(ColorToken::accent_foreground))
                        .box_style(
                            theme::BoxStyle {
                                .fill = ThemeColor::token(ColorToken::accent),
                                .border = ThemeColor::transparent(ColorToken::border),
                                .border_width = ThemeScalar::literal(0.0F),
                                .radius = ThemeScalar::token(ScalarToken::radius_sm),
                            }
                        )
                        .padding(NanInsets::symmetric(8.0F, 5.0F))
                        .width(fill)
                        .build();
                }
                return ui
                    .padding(
                        NanInsets::symmetric(8.0F, 3.0F),
                        ui.make<widget::Label>(std::move(text))
                            .typography_role(TypographyRole::caption)
                            .color_token(ColorToken::muted_foreground)
                    )
                    .width(fill)
                    .build();
            };

            auto left_header = ui.row(
                                     ui.make<widget::Label>("文档大纲")
                                         .typography_role(TypographyRole::subtitle)
                                         .color_token(ColorToken::foreground),
                                     ui.make<widget::Badge>("36%")
                                         .tone(BadgeTone::neutral)
                                         .treatment(BadgeTreatment::outlined)
            )
                                   .cross_alignment(LayoutAlignment::center)
                                   .width(fill)
                                   .configure([](widget::Row& r) {
                                       r.set_main_alignment(LayoutAlignment::space_between);
                                   });

            auto left_pane = make_bordered_box(
                                 ui,
                                 ui.column(
                                       std::move(left_header),
                                       ui.make<widget::Divider>().width(fill),
                                       make_outline_item("1. 容器架构概览", true),
                                       make_outline_item("2. 最小宽度夹取", false),
                                       make_outline_item("3. 键盘滑块语义", false),
                                       make_outline_item("4. 双击比例复位", false)
                                 )
                                     .gap(6.0F)
                                     .width(fill)
                                     .build(),
                                 ColorToken::background,
                                 NanInsets::all(14.0F)
            )
                                 .height(fill)
                                 .build();

            auto right_header = ui.row(
                                      ui.make<widget::Label>("主编辑与预览区")
                                          .typography_role(TypographyRole::subtitle)
                                          .color_token(ColorToken::card_foreground),
                                      ui.make<widget::Badge>("64%")
                                          .tone(BadgeTone::primary)
                                          .treatment(BadgeTreatment::filled)
            )
                                    .cross_alignment(LayoutAlignment::center)
                                    .width(fill)
                                    .configure([](widget::Row& r) {
                                        r.set_main_alignment(LayoutAlignment::space_between);
                                    });

            auto meta_strip =
                ui.surface(ui.make<widget::Label>(
                                 "min_first = 160px · min_second = 240px · 双击手柄复原默认比例"
                           )
                               .typography_role(TypographyRole::caption)
                               .color_token(ColorToken::muted_foreground)
                               .text_wrap(theme::TextWrap::wrap)
                               .width(fill))
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(ColorToken::muted),
                            .border = ThemeColor::transparent(ColorToken::border),
                            .border_width = ThemeScalar::literal(0.0F),
                            .radius = ThemeScalar::token(ScalarToken::radius_sm),
                        }
                    )
                    .padding(NanInsets::symmetric(10.0F, 8.0F))
                    .width(fill);

            auto right_pane =
                make_bordered_box(
                    ui,
                    ui.column(
                          std::move(right_header),
                          ui.make<widget::Divider>().width(fill),
                          ui.make<widget::Label>(
                                "Resizable 按比例（ratio ∈ [0, 1]）切分左右或上下双栏，窗口缩放时保持分栏比例不跳变；拖拽中间手柄可实时调节宽度，且手柄原生暴露无障碍 Role::slider 语义。"
                          )
                              .typography_role(TypographyRole::body)
                              .color_token(ColorToken::muted_foreground)
                              .text_wrap(theme::TextWrap::wrap)
                              .width(fill),
                          std::move(meta_strip)
                    )
                        .gap(10.0F)
                        .width(fill)
                        .build(),
                    ColorToken::card,
                    NanInsets::all(16.0F)
                )
                    .height(fill)
                    .build();

            auto split =
                ui.resizable(LayoutAxis::horizontal, std::move(left_pane), std::move(right_pane))
                    .ratio(0.36F)
                    .default_ratio(0.36F)
                    .min_panes_extent(160.0F, 240.0F)
                    .width(fill)
                    .height(228.0F)
                    .build();

            auto content =
                ui.column(
                      section_caption(
                          ui,
                          "可拖拽双栏分屏容器（Resizable · ratio = 0.36）：拖拽分割手柄或使用 ← / → 键微调"
                      ),
                      std::move(split)
                )
                    .gap(10.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 20.0F);
        }

        // ─── 4. Table ───────────────────────────────────────────────────────────
        auto build_table_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto header_cell = [&](std::string text) {
                return ui.make<widget::Label>(std::move(text))
                    .typography_role(TypographyRole::label)
                    .color_token(ColorToken::muted_foreground)
                    .width(fill)
                    .build();
            };

            auto text_cell = [&](std::string text, const bool bold_name = false) {
                return ui.make<widget::Label>(std::move(text))
                    .typography_role(bold_name ? TypographyRole::label : TypographyRole::body)
                    .color_token(bold_name ? ColorToken::foreground : ColorToken::muted_foreground)
                    .text_wrap(theme::TextWrap::wrap)
                    .width(fill)
                    .build();
            };

            auto badge_cell = [&](std::string text,
                                  const BadgeTone tone,
                                  const BadgeTreatment treatment) {
                return ui
                    .row(ui.make<widget::Badge>(std::move(text)).tone(tone).treatment(treatment))
                    .cross_alignment(LayoutAlignment::center)
                    .width(fill)
                    .build();
            };

            auto table =
                ui.make<widget::Table>(std::vector<widget::TableColumn> {
                                           widget::TableColumn {.width = 98.0F},
                                           widget::TableColumn {.width = 112.0F},
                                           widget::TableColumn {.width = 64.0F},
                                           widget::TableColumn {.flex = 1.0F},
                                       })
                    .width(fill)
                    .configure([](widget::Table& t) {
                        t.set_column_gap(14.0F);
                        t.set_row_gap(12.0F);
                    })
                    .header_cells(
                        header_cell("组件"),
                        header_cell("物化策略"),
                        header_cell("阶段"),
                        header_cell("适用场景与行高特征")
                    )
                    .row_cells(
                        text_cell("Table", true),
                        badge_cell("全量物化", BadgeTone::neutral, BadgeTreatment::outlined),
                        text_cell("v1.0"),
                        text_cell("静态小表与文档属性对照，行高按单元格内容自然撑开。")
                    )
                    .row_cells(
                        text_cell("DataTable", true),
                        badge_cell("窗口虚拟化", BadgeTone::primary, BadgeTreatment::filled),
                        text_cell("v1.0"),
                        text_cell(
                            "多列大数据集视图，内置固定表头、本地或外部列排序、单元格键盘导航与多选模型，超长描述文本自动换行撑高行轨。"
                        )
                    )
                    .row_cells(
                        text_cell("ListView", true),
                        badge_cell("窗口虚拟化", BadgeTone::success, BadgeTreatment::outlined),
                        text_cell("v1.0"),
                        text_cell("一维等高长列表，搭配 IRowModel 与可复用 IItemDelegate。")
                    )
                    .row_cells(
                        text_cell("TreeView", true),
                        badge_cell("窗口虚拟化", BadgeTone::info, BadgeTreatment::outlined),
                        text_cell("v1.0"),
                        text_cell("层级目录与大纲视图，视图持有展开状态并由框架绘制展开器。")
                    )
                    .build();

            auto framed = make_bordered_box(
                ui,
                std::move(table),
                ColorToken::card,
                NanInsets::symmetric(16.0F, 14.0F)
            );

            auto content =
                ui.column(
                      section_caption(
                          ui,
                          "静态布局表格（Table）：固定列宽 + 弹性列轨道 + 自然换行行高 + 嵌套 Badge 单元格"
                      ),
                      std::move(framed)
                )
                    .gap(10.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 20.0F);
        }

        // ─── 5. ListView ────────────────────────────────────────────────────────
        struct ModuleEntry {
            std::uint64_t id = 0;
            std::string label;
        };

        class SnapshotListModel final: public widget::TypedRowModelBase<SnapshotListModel> {
        public:
            std::vector<ModuleEntry> items;

            [[nodiscard]] auto row_count() const noexcept -> std::size_t override {
                return items.size();
            }

            [[nodiscard]] auto row_id(const std::size_t row) const -> widget::RowId override {
                return widget::RowId {items.at(row).id};
            }
        };

        auto
        build_list_view_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto model = std::make_shared<SnapshotListModel>();
            model->items = {
                {.id = 1, .label = "01  foundation/geometry.hpp  ·  几何矩形、内边距与布局约束"},
                {.id = 2,
                 .label = "02  reactive/signal.hpp  ·  细粒度响应式 Signal / Computed / Effect"},
                {.id = 3, .label = "03  theme/design_system.hpp  ·  语义色板、配方书与对比度门禁"},
                {.id = 4,
                 .label = "04  text/text_layout.hpp  ·  HarfBuzz + FriBidi 排版与区间缓存"},
                {.id = 5,
                 .label = "05  render/sdl_device.hpp  ·  CPU 基准与 SDL3 GPU SDF 双路径渲染"},
                {.id = 6, .label = "06  scene/scene_tree.hpp  ·  保留模式场景树、脏标与焦点分发"},
                {.id = 7, .label = "07  scene/anchor_canvas.hpp  ·  声明式兄弟/父容器锚点求解器"},
                {.id = 8,
                 .label = "08  widget/list_view.hpp  ·  一维等高虚拟列表与窗口化 ItemHost"},
                {.id = 9, .label = "09  widget/tree_view.hpp  ·  视图持有展开态的层级虚拟树"},
                {.id = 10, .label = "10  widget/data_table.hpp  ·  固定表头、排序与单元格选择矩阵"},
                {.id = 11, .label = "11  app/nan_router.hpp  ·  页面路由、异步加载与延迟分区计时"},
                {.id = 12, .label = "12  resource/nanres.hpp  ·  SQLite / 内存多后端统一资源解析"},
            };

            auto delegate = std::make_shared<widget::TextItemDelegate>(
                [](const widget::IRowModel& raw, const std::size_t row) -> std::string {
                    return static_cast<const SnapshotListModel&>(raw).items.at(row).label;
                }
            );

            auto list = ui.make<widget::ListView>(widget::SelectionMode::multiple, 34.0F)
                            .width(fill)
                            .height(210.0F)
                            .build();
            list->set_delegate(std::move(delegate));
            list->set_model(model);

            std::weak_ptr<widget::ListView> weak_list = list;
            after_mount = [weak_list] {
                if (const auto lv = weak_list.lock()) {
                    (void)lv->select(widget::RowId {2});
                    (void)lv->select(widget::RowId {4});
                }
            };

            auto framed = make_bordered_box(
                ui,
                std::move(list),
                ColorToken::background,
                NanInsets::all(4.0F)
            );

            auto content =
                ui.column(
                      section_caption(
                          ui,
                          "一维虚拟化列表（ListView · SelectionMode::multiple）：12 项模型，210px 视口仅物化可见行"
                      ),
                      std::move(framed)
                )
                    .gap(10.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 20.0F);
        }

        // ─── 6. TreeView ────────────────────────────────────────────────────────
        class ProjectTreeModel final: public widget::TypedTreeModelBase<ProjectTreeModel> {
        public:
            struct Node {
                widget::RowId id;
                std::string label;
                std::optional<widget::RowId> parent;
                std::vector<widget::RowId> children;
            };

            ProjectTreeModel() {
                auto add = [&](const std::uint64_t id,
                               std::string label,
                               const std::optional<widget::RowId> parent) -> widget::RowId {
                    const widget::RowId rid {id};
                    nodes_.push_back(
                        Node {
                            .id = rid,
                            .label = std::move(label),
                            .parent = parent,
                            .children = {},
                        }
                    );
                    if (parent.has_value()) {
                        for (auto& node: nodes_) {
                            if (node.id == *parent) {
                                node.children.push_back(rid);
                                break;
                            }
                        }
                    }
                    return rid;
                };

                const auto nandina_dir = add(1, "nandina/", std::nullopt);
                const auto foundation_dir = add(11, "foundation/  — 几何、颜色与约束", nandina_dir);
                (void)add(111, "geometry.hpp", foundation_dir);
                (void)add(112, "nandina_color.hpp", foundation_dir);

                const auto scene_dir = add(12, "scene/  — 场景树、锚点与浮层", nandina_dir);
                (void)add(121, "control.hpp", scene_dir);
                (void)add(122, "anchor_canvas.hpp", scene_dir);

                const auto widget_dir = add(13, "widget/  — 46 个公开组件", nandina_dir);
                (void)add(131, "button.hpp", widget_dir);
                (void)add(132, "text_field.hpp", widget_dir);

                const auto docs_dir = add(2, "docs/", std::nullopt);
                const auto components_dir = add(21, "components/  — 组件参考手册", docs_dir);
                (void)add(211, "button.md", components_dir);
                (void)add(212, "tree_view.md", components_dir);
            }

            [[nodiscard]] auto row_count() const noexcept -> std::size_t override {
                return nodes_.size();
            }

            [[nodiscard]] auto row_id(const std::size_t row) const -> widget::RowId override {
                return nodes_.at(row).id;
            }

            [[nodiscard]] auto parent(const widget::RowId row) const
                -> std::optional<widget::RowId> override {
                return find(row).parent;
            }

            [[nodiscard]] auto child_count(const widget::RowId row) const -> std::size_t override {
                return find(row).children.size();
            }

            [[nodiscard]] auto child(const widget::RowId row, const std::size_t index) const
                -> widget::RowId override {
                return find(row).children.at(index);
            }

            [[nodiscard]] auto label_for(const std::size_t model_row) const -> const std::string& {
                return nodes_.at(model_row).label;
            }

        private:
            [[nodiscard]] auto find(const widget::RowId id) const -> const Node& {
                for (const auto& node: nodes_) {
                    if (node.id == id) {
                        return node;
                    }
                }
                throw std::out_of_range("ProjectTreeModel: unknown RowId");
            }

            std::vector<Node> nodes_;
        };

        auto
        build_tree_view_scene(const widget::BuildContext& ui, std::function<void()>& after_mount)
            -> std::shared_ptr<scene::NanControl> {
            auto model = std::make_shared<ProjectTreeModel>();
            auto delegate = std::make_shared<widget::TextItemDelegate>(
                [](const widget::IRowModel& raw, const std::size_t row) -> std::string {
                    return static_cast<const ProjectTreeModel&>(raw).label_for(row);
                }
            );

            auto tree = ui.make<widget::TreeView>(widget::SelectionMode::single, 30.0F)
                            .width(fill)
                            .height(246.0F)
                            .build();
            tree->set_delegate(std::move(delegate));
            tree->set_model(model);

            std::weak_ptr<widget::TreeView> weak_tree = tree;
            after_mount = [weak_tree] {
                if (const auto tv = weak_tree.lock()) {
                    (void)tv->expand(widget::RowId {1});
                    (void)tv->expand(widget::RowId {13});
                    (void)tv->expand(widget::RowId {2});
                    (void)tv->select(widget::RowId {131});
                }
            };

            auto framed = make_bordered_box(
                ui,
                std::move(tree),
                ColorToken::background,
                NanInsets::all(4.0F)
            );

            auto content =
                ui.column(
                      section_caption(
                          ui,
                          "虚拟化树形视图（TreeView · ITreeModel）：视图持有展开态，框架绘制缩进与展开器"
                      ),
                      std::move(framed)
                )
                    .gap(10.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 20.0F);
        }

        // ─── 7. Surface ─────────────────────────────────────────────────────────
        auto build_surface_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto default_surface =
                ui.surface(
                      ui.column(
                            ui.make<widget::Badge>("surface + border")
                                .tone(BadgeTone::neutral)
                                .treatment(BadgeTreatment::outlined),
                            ui.make<widget::Label>("默认语义表面")
                                .typography_role(TypographyRole::subtitle)
                                .color_token(ColorToken::surface_foreground),
                            ui.make<widget::Label>(
                                  "使用 ColorToken::surface 填充与 1px 语义边框，自动随亮/暗外观与主题族重解析。"
                            )
                                .typography_role(TypographyRole::caption)
                                .color_token(ColorToken::muted_foreground)
                                .text_wrap(theme::TextWrap::wrap)
                                .width(fill)
                      )
                          .gap(8.0F)
                          .width(fill)
                )
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(ColorToken::surface),
                            .border = ThemeColor::token(ColorToken::border),
                            .border_width = ThemeScalar::token(ScalarToken::border_thin),
                            .radius = ThemeScalar::token(ScalarToken::radius_md),
                        }
                    )
                    .padding(NanInsets::all(16.0F))
                    .width(fill)
                    .height(196.0F)
                    .build();

            auto custom_surface =
                ui.surface(
                      ui.column(
                            ui.make<widget::Badge>("radius = 20px")
                                .tone(BadgeTone::primary)
                                .treatment(BadgeTreatment::filled),
                            ui.make<widget::Label>("高亮圆角卡片")
                                .typography_role(TypographyRole::subtitle)
                                .color_token(ColorToken::accent_foreground),
                            ui.make<widget::Label>(
                                  "组合 accent 底色、2px primary 描边与自定义 20px 大圆角，适合选中卡片或重点提示块。"
                            )
                                .typography_role(TypographyRole::caption)
                                .color_token(ColorToken::accent_foreground)
                                .text_wrap(theme::TextWrap::wrap)
                                .width(fill)
                      )
                          .gap(8.0F)
                          .width(fill)
                )
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(ColorToken::accent),
                            .border = ThemeColor::token(ColorToken::primary),
                            .border_width = ThemeScalar::literal(2.0F),
                            .radius = ThemeScalar::literal(20.0F),
                        }
                    )
                    .padding(NanInsets::all(16.0F))
                    .width(fill)
                    .height(196.0F)
                    .build();

            auto media_surface =
                ui.surface(ui.column(
                                 ui.make<widget::Image>("res://images/nandina_cover_3.jpg")
                                     .image_scale(widget::ImageScale::cover)
                                     .width(fill)
                                     .height(114.0F),
                                 ui.padding(
                                       NanInsets::symmetric(12.0F, 10.0F),
                                       ui.column(
                                             ui.make<widget::Label>("全出血媒体容器")
                                                 .typography_role(TypographyRole::label)
                                                 .color_token(ColorToken::card_foreground),
                                             ui.make<widget::Label>("padding = 0，封面直抵边框")
                                                 .typography_role(TypographyRole::caption)
                                                 .color_token(ColorToken::muted_foreground)
                                       )
                                           .gap(3.0F)
                                           .width(fill)
                                 )
                                     .width(fill)
                           )
                               .width(fill))
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(ColorToken::card),
                            .border = ThemeColor::token(ColorToken::border),
                            .border_width = ThemeScalar::token(ScalarToken::border_thin),
                            .radius = ThemeScalar::token(ScalarToken::radius_md),
                        }
                    )
                    .padding(NanInsets::all(0.0F))
                    .width(fill)
                    .height(196.0F)
                    .build();

            auto columns = ui.row(
                                 ui.expanded(field_block(
                                     ui,
                                     "默认表面（surface + border）",
                                     std::move(default_surface),
                                     8.0F
                                 )),
                                 ui.expanded(field_block(
                                     ui,
                                     "自定义强调（accent + 2px primary）",
                                     std::move(custom_surface),
                                     8.0F
                                 )),
                                 ui.expanded(field_block(
                                     ui,
                                     "零内边距媒体（padding = 0）",
                                     std::move(media_surface),
                                     8.0F
                                 ))
            )
                               .gap(16.0F)
                               .width(fill)
                               .build();

            return make_preview_frame(ui, std::move(columns), 22.0F);
        }

        // ─── 8. Layout Containers & Sizing Primitives ───────────────────────────
        auto build_layout_containers_scene(
            const widget::BuildContext& ui,
            std::function<void()>& /*after_mount*/
        ) -> std::shared_ptr<scene::NanControl> {
            auto make_tile = [&](std::string badge_text,
                                 std::string subtitle,
                                 std::shared_ptr<scene::NanControl> demo) {
                auto header = ui.row(
                                    ui.make<widget::Badge>(std::move(badge_text))
                                        .tone(BadgeTone::neutral)
                                        .treatment(BadgeTreatment::outlined),
                                    ui.make<widget::Label>(std::move(subtitle))
                                        .typography_role(TypographyRole::caption)
                                        .color_token(ColorToken::muted_foreground)
                )
                                  .gap(8.0F)
                                  .cross_alignment(LayoutAlignment::center)
                                  .width(fill);

                return make_bordered_box(
                           ui,
                           ui.column(std::move(header), std::move(demo))
                               .gap(10.0F)
                               .width(fill)
                               .build(),
                           ColorToken::background,
                           NanInsets::all(12.0F)
                )
                    .height(148.0F)
                    .build();
            };

            // Tile 1: Row + Expanded (flex 1 : 2)
            auto fixed_slot =
                ui.surface(ui.center(ui.make<widget::Label>("64px")
                                         .typography_role(TypographyRole::caption)
                                         .color_token(ColorToken::muted_foreground)))
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(ColorToken::muted),
                            .border = ThemeColor::token(ColorToken::border),
                            .border_width = ThemeScalar::token(ScalarToken::border_thin),
                            .radius = ThemeScalar::token(ScalarToken::radius_sm),
                        }
                    )
                    .padding(NanInsets::all(4.0F))
                    .width(64.0F)
                    .height(fill);

            auto flex_1_slot =
                ui.surface(ui.center(ui.make<widget::Label>("flex = 1")
                                         .typography_role(TypographyRole::label)
                                         .color_token(ColorToken::accent_foreground)))
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(ColorToken::accent),
                            .border = ThemeColor::token(ColorToken::border),
                            .border_width = ThemeScalar::token(ScalarToken::border_thin),
                            .radius = ThemeScalar::token(ScalarToken::radius_sm),
                        }
                    )
                    .padding(NanInsets::all(4.0F))
                    .width(fill)
                    .height(fill);

            auto flex_2_slot =
                ui.surface(ui.center(ui.make<widget::Label>("flex = 2")
                                         .typography_role(TypographyRole::label)
                                         .color_token(ColorToken::primary_foreground)))
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(ColorToken::primary),
                            .border = ThemeColor::transparent(ColorToken::border),
                            .border_width = ThemeScalar::literal(0.0F),
                            .radius = ThemeScalar::token(ScalarToken::radius_sm),
                        }
                    )
                    .padding(NanInsets::all(4.0F))
                    .width(fill)
                    .height(fill);

            auto row_demo = ui.row(
                                  std::move(fixed_slot),
                                  ui.expanded(1, std::move(flex_1_slot)),
                                  ui.expanded(2, std::move(flex_2_slot))
            )
                                .gap(8.0F)
                                .width(fill)
                                .height(84.0F)
                                .build();

            // Tile 2: Wrap auto-wrapping chips
            auto wrap_demo = ui.wrap(
                                   ui.make<widget::Chip>("C++26"),
                                   ui.make<widget::Chip>("Retained Tree"),
                                   ui.make<widget::Chip>("Signal"),
                                   ui.make<widget::Chip>("HarfBuzz"),
                                   ui.make<widget::Chip>("SDL3 GPU"),
                                   ui.make<widget::Chip>("Themes"),
                                   ui.make<widget::Chip>("Anchors")
            )
                                 .gap(8.0F)
                                 .width(fill)
                                 .configure([](widget::Wrap& w) { w.set_run_gap(8.0F); })
                                 .build();

            // Tile 3: Grid (3-column equal cards)
            auto make_grid_cell = [&](std::string text, const bool highlight = false) {
                return ui
                    .surface(ui.center(ui.make<widget::Label>(std::move(text))
                                           .typography_role(TypographyRole::caption)
                                           .color_token(
                                               highlight ? ColorToken::accent_foreground
                                                         : ColorToken::foreground
                                           )))
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(
                                highlight ? ColorToken::accent : ColorToken::surface
                            ),
                            .border = ThemeColor::token(ColorToken::border),
                            .border_width = ThemeScalar::token(ScalarToken::border_thin),
                            .radius = ThemeScalar::token(ScalarToken::radius_sm),
                        }
                    )
                    .padding(NanInsets::all(4.0F))
                    .width(fill)
                    .height(38.0F)
                    .build();
            };

            auto grid_demo = ui.grid(
                                   3,
                                   make_grid_cell("Col 1", true),
                                   make_grid_cell("Col 2"),
                                   make_grid_cell("Col 3"),
                                   make_grid_cell("Col 4"),
                                   make_grid_cell("Col 5", true),
                                   make_grid_cell("Col 6")
            )
                                 .width(fill)
                                 .configure([](widget::Grid& g) { g.set_gap(8.0F, 8.0F); })
                                 .build();

            // Tile 4: Stack / AnchorCanvas layered badge overlay
            scene::NodeRef<widget::Surface> base_ref;
            scene::NodeRef<widget::Badge> tl_ref;
            scene::NodeRef<widget::Badge> tr_ref;
            scene::NodeRef<widget::Badge> br_ref;

            auto base_layer =
                ui.surface(ui.center(ui.make<widget::Label>("AnchorCanvas 叠层画布")
                                         .typography_role(TypographyRole::caption)
                                         .color_token(ColorToken::muted_foreground)))
                    .bind(base_ref)
                    .box_style(
                        theme::BoxStyle {
                            .fill = ThemeColor::token(ColorToken::muted),
                            .border = ThemeColor::token(ColorToken::border),
                            .border_width = ThemeScalar::token(ScalarToken::border_thin),
                            .radius = ThemeScalar::token(ScalarToken::radius_sm),
                        }
                    )
                    .padding(NanInsets::all(6.0F))
                    .anchor_to({
                        .left = base_ref.parent.anchor.left,
                        .right = base_ref.parent.anchor.right,
                        .top = base_ref.parent.anchor.top,
                        .bottom = base_ref.parent.anchor.bottom,
                    })
                    .build();

            auto tl_badge = ui.make<widget::Badge>("TOP-LEFT")
                                .tone(BadgeTone::neutral)
                                .treatment(BadgeTreatment::outlined)
                                .bind(tl_ref)
                                .anchor_to({
                                    .left = tl_ref.parent.anchor.left + 8.0F,
                                    .top = tl_ref.parent.anchor.top + 8.0F,
                                })
                                .build();

            auto tr_badge = ui.make<widget::Badge>("LIVE")
                                .tone(BadgeTone::success)
                                .treatment(BadgeTreatment::filled)
                                .bind(tr_ref)
                                .anchor_to({
                                    .right = tr_ref.parent.anchor.right - 8.0F,
                                    .top = tr_ref.parent.anchor.top + 8.0F,
                                })
                                .build();

            auto br_badge = ui.make<widget::Badge>("OVERLAY")
                                .tone(BadgeTone::primary)
                                .treatment(BadgeTreatment::filled)
                                .bind(br_ref)
                                .anchor_to({
                                    .right = br_ref.parent.anchor.right - 8.0F,
                                    .bottom = br_ref.parent.anchor.bottom - 8.0F,
                                })
                                .build();

            auto anchor_demo = ui.anchor_canvas(
                                     std::move(base_layer),
                                     std::move(tl_badge),
                                     std::move(tr_badge),
                                     std::move(br_badge)
            )
                                   .width(fill)
                                   .height(84.0F)
                                   .build();

            auto grid =
                ui.grid(
                      2,
                      make_tile("1. Row + Expanded", "固定宽 + flex 1 : 2", std::move(row_demo)),
                      make_tile("2. Wrap", "流式自动换行", std::move(wrap_demo)),
                      make_tile("3. Grid (3 cols)", "等宽列轨道", std::move(grid_demo)),
                      make_tile("4. AnchorCanvas", "角标叠层锚定", std::move(anchor_demo))
                )
                    .width(fill)
                    .configure([](widget::Grid& g) { g.set_gap(14.0F, 14.0F); })
                    .build();

            auto content =
                ui.column(
                      section_caption(
                          ui,
                          "核心布局容器心智图：弹性分配（Row + Expanded）、自动换行（Wrap）、等宽网格（Grid）与锚点叠层（AnchorCanvas）"
                      ),
                      std::move(grid)
                )
                    .gap(10.0F)
                    .width(fill)
                    .build();

            return make_preview_frame(ui, std::move(content), 20.0F);
        }

    } // namespace

    void register_container_scenes(std::vector<SnapshotScene>& out) {
        out.push_back(
            SnapshotScene {
                .id = "card",
                .title = "Card",
                .category = "内容与展示",
                .width = 780,
                .height = 340,
                .settle_frames = 6,
                .build = build_card_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "aspect_ratio",
                .title = "AspectRatio",
                .category = "内容与展示",
                .width = 780,
                .height = 320,
                .settle_frames = 6,
                .build = build_aspect_ratio_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "resizable",
                .title = "Resizable",
                .category = "内容与展示",
                .width = 780,
                .height = 340,
                .settle_frames = 4,
                .build = build_resizable_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "table",
                .title = "Table",
                .category = "内容与展示",
                .width = 780,
                .height = 428,
                .settle_frames = 4,
                .build = build_table_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "list_view",
                .title = "ListView",
                .category = "内容与展示",
                .width = 780,
                .height = 330,
                .settle_frames = 6,
                .build = build_list_view_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "tree_view",
                .title = "TreeView",
                .category = "内容与展示",
                .width = 780,
                .height = 366,
                .settle_frames = 6,
                .build = build_tree_view_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "surface",
                .title = "Surface",
                .category = "布局与表面",
                .width = 780,
                .height = 316,
                .settle_frames = 6,
                .build = build_surface_scene,
            }
        );
        out.push_back(
            SnapshotScene {
                .id = "layout_containers",
                .title = "布局容器与尺寸原语",
                .category = "布局与表面",
                .width = 800,
                .height = 420,
                .settle_frames = 4,
                .build = build_layout_containers_scene,
            }
        );
    }

} // namespace nandina::doc_snapshots
