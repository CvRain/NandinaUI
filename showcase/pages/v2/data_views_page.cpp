/// showcase/pages/v2/data_views_page.cpp — Stage 2 数据视图与虚拟化实验室。
///
/// 覆盖 4 个公开组件：DataTable / ListView / TreeView / Table。
/// 切换方式：顶部 Tabs（按视图模型聚焦）+ 页内自然滚动。
/// 特色演示：
///   - DataTable：500 行非模板 IRowModel + 本地列排序 + 实时展示窗口化物化单元格数；
///   - ListView：1000 行虚拟列表 + 快速定位 scroll_to_row + 选择与激活反馈；
///   - TreeView：NandinaUI 模块架构树 + 视图持有展开态 + 全部展开/收起；
///   - Table：静态对比表，清晰说明 5 种数据展示设施的选用边界。

#include "lab_pages.hpp"

#include "../../components/lab_chrome.hpp"

#include <nandina/widget/button.hpp>
#include <nandina/widget/data_table.hpp>
#include <nandina/widget/list_view.hpp>
#include <nandina/widget/surface.hpp>
#include <nandina/widget/table.hpp>
#include <nandina/widget/tabs.hpp>
#include <nandina/widget/tree_view.hpp>

#include <array>
#include <compare>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nandina::showcase
{
    namespace
    {
        struct MetricRow {
            std::uint64_t id = 0;
            std::string name;
            std::string category;
            std::string status;
            int cost_us = 0;
        };

        class MetricRowModel final: public widget::TypedRowModelBase<MetricRowModel> {
        public:
            explicit MetricRowModel(std::size_t count) {
                static constexpr std::array<std::string_view, 5> kModules {
                    "widget",
                    "scene",
                    "text",
                    "render",
                    "theme",
                };
                static constexpr std::array<std::string_view, 4> kStatuses {
                    "Stable",
                    "Verified",
                    "Active",
                    "Baseline",
                };
                rows_.reserve(count);
                for (std::size_t i = 0; i < count; ++i) {
                    const auto mod = kModules[i % kModules.size()];
                    const auto st = kStatuses[(i * 3) % kStatuses.size()];
                    rows_.push_back(
                        MetricRow {
                            .id = i + 1,
                            .name = std::string(mod) + "::node_" + std::to_string(i + 1),
                            .category = std::string(mod),
                            .status = std::string(st),
                            .cost_us = static_cast<int>(120 + ((i * 73) % 880)),
                        }
                    );
                }
            }

            [[nodiscard]] auto row_count() const noexcept -> std::size_t override {
                return rows_.size();
            }

            [[nodiscard]] auto row_id(const std::size_t row) const -> widget::RowId override {
                return widget::RowId {rows_.at(row).id};
            }

            [[nodiscard]] auto at(const std::size_t row) const -> const MetricRow& {
                return rows_.at(row);
            }

        private:
            std::vector<MetricRow> rows_;
        };

        class ModuleTreeModel final: public widget::TypedTreeModelBase<ModuleTreeModel> {
        public:
            struct Node {
                widget::RowId id;
                std::string label;
                std::optional<widget::RowId> parent;
                std::vector<widget::RowId> children;
            };

            ModuleTreeModel() {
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
                        for (auto& n: nodes_) {
                            if (n.id == *parent) {
                                n.children.push_back(rid);
                                break;
                            }
                        }
                    }
                    return rid;
                };

                const auto core = add(1, "nandina/core（基础与响应式）", std::nullopt);
                (void)add(11, "foundation/ — 颜色空间、几何与布局约束", core);
                (void)add(12, "reactive/ — Signal / Computed / Effect 细粒度图", core);
                (void)add(13, "semantics/ — 33 种 Role 与无障碍语义动作", core);

                const auto visual = add(2, "nandina/visual（主题、文本与渲染）", std::nullopt);
                (void)add(21, "theme/ — DesignSystem、色板对比度门禁与主题族", visual);
                (void)add(22, "text/ — HarfBuzz + FriBidi 排版与区间缓存", visual);
                (void)add(23, "render/ — CPU 基准与 GPU SDF 渲染设备", visual);

                const auto ui_layer = add(3, "nandina/ui（场景树、组件与应用壳）", std::nullopt);
                (void)add(31, "scene/ — NanSceneTree、AnchorCanvas、OverlayHost", ui_layer);
                (void)add(32, "widget/ — 46 个公开组件与虚拟化数据视图", ui_layer);
                (void)add(33, "app/ — NanApplication、NanWindow、NanRouter", ui_layer);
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
                for (const auto& n: nodes_) {
                    if (n.id == id) {
                        return n;
                    }
                }
                throw std::out_of_range("ModuleTreeModel: unknown RowId");
            }

            std::vector<Node> nodes_;
        };

        auto
        frame_viewport(const widget::BuildContext& ui, std::shared_ptr<scene::NanControl> child)
            -> widget::authoring::NodeBuilder<widget::Surface> {
            return ui.surface()
                .width(widget::authoring::fill)
                .configure([](widget::Surface& box) {
                    box.set_padding(foundation::NanInsets::all(1.0F));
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
                .child(std::move(child));
        }

        /// Tab 0：500 行虚拟化 DataTable + 列排序 + 实时物化计数。
        auto build_data_table_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto model = std::make_shared<MetricRowModel>(500);

            auto name_col = widget::text_column<MetricRowModel>(
                widget::ColumnId {"name"},
                "节点名称（点击排序）",
                [](const MetricRowModel& m, const std::size_t r) { return m.at(r).name; },
                widget::TableColumn {.flex = 2.0F}
            );
            widget::set_local_sort<MetricRowModel>(
                name_col,
                [](const MetricRowModel& m, const std::size_t a, const std::size_t b) {
                    return m.at(a).name <=> m.at(b).name;
                }
            );

            auto cat_col = widget::text_column<MetricRowModel>(
                widget::ColumnId {"category"},
                "所属模块",
                [](const MetricRowModel& m, const std::size_t r) { return m.at(r).category; },
                widget::TableColumn {.width = 110.0F}
            );
            widget::set_local_sort<MetricRowModel>(
                cat_col,
                [](const MetricRowModel& m, const std::size_t a, const std::size_t b) {
                    return m.at(a).category <=> m.at(b).category;
                }
            );

            auto status_col = widget::text_column<MetricRowModel>(
                widget::ColumnId {"status"},
                "状态",
                [](const MetricRowModel& m, const std::size_t r) { return m.at(r).status; },
                widget::TableColumn {.width = 110.0F}
            );

            auto cost_col = widget::text_column<MetricRowModel>(
                widget::ColumnId {"cost"},
                "耗时 (μs)",
                [](const MetricRowModel& m, const std::size_t r) {
                    return std::to_string(m.at(r).cost_us) + " μs";
                },
                widget::TableColumn {.width = 120.0F}
            );
            widget::set_local_sort<MetricRowModel>(
                cost_col,
                [](const MetricRowModel& m, const std::size_t a, const std::size_t b) {
                    return m.at(a).cost_us <=> m.at(b).cost_us;
                }
            );

            auto status = lab_status_strip(
                ui,
                chrome,
                "模型总计 500 行（2000 单元格）· 点击表头可本地排序，支持滚轮虚拟化与 Shift/Ctrl 多选。",
                "data-table-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto table = widget::DataTable::create(
                ui,
                {std::move(name_col),
                 std::move(cat_col),
                 std::move(status_col),
                 std::move(cost_col)},
                widget::SelectionMode::multiple
            );
            table->set_name("data-views-table");
            table->set_width(scene::fill);
            table->set_height(312.0F);
            table->set_row_height(34.0F);
            table->set_model(model);
            (void)table->apply_selection(
                widget::SelectionOp::replace,
                widget::CellId {.row = widget::RowId {1}, .column = widget::ColumnId {"name"}}
            );

            std::weak_ptr<widget::DataTable> weak_table = table;
            auto update_summary = [weak_table, weak_status]() {
                if (auto t = weak_table.lock()) {
                    if (auto lbl = weak_status.lock()) {
                        std::string sort_note = "默认序";
                        if (const auto& sp = t->sort_spec(); sp.has_value()) {
                            sort_note = sp->column.value
                                + (sp->direction == widget::SortDirection::ascending ? " ↑" : " ↓");
                        }
                        lbl->set_text(
                            "总行数：" + std::to_string(t->row_count()) + " · 仅物化可见单元格："
                            + std::to_string(t->item_count()) + " · 已选单元格："
                            + std::to_string(t->selection().selected().size()) + " · 排序："
                            + sort_note
                        );
                    }
                }
            };
            table->set_on_selection_changed(update_summary);
            table->set_on_sort_changed(update_summary);

            auto actions = ui.row().gap(chrome.sm).children(
                ui.make<widget::Button>("跳至第 1 行")
                    .tone(theme::ButtonTone::neutral)
                    .treatment(theme::ButtonTreatment::outlined)
                    .configure([](widget::Button& b) {
                        b.set_button_size(theme::ButtonSize::small);
                    })
                    .on_click([weak_table, update_summary]() {
                        if (auto t = weak_table.lock()) {
                            t->scroll_to_row(0);
                            update_summary();
                        }
                    }),
                ui.make<widget::Button>("跳至第 250 行")
                    .tone(theme::ButtonTone::neutral)
                    .treatment(theme::ButtonTreatment::outlined)
                    .configure([](widget::Button& b) {
                        b.set_button_size(theme::ButtonSize::small);
                    })
                    .on_click([weak_table, update_summary]() {
                        if (auto t = weak_table.lock()) {
                            t->scroll_to_row(249);
                            update_summary();
                        }
                    }),
                ui.make<widget::Button>("清除选择")
                    .tone(theme::ButtonTone::neutral)
                    .treatment(theme::ButtonTreatment::ghost)
                    .configure([](widget::Button& b) {
                        b.set_button_size(theme::ButtonSize::small);
                    })
                    .on_click([weak_table, update_summary]() {
                        if (auto t = weak_table.lock()) {
                            t->clear_selection();
                            update_summary();
                        }
                    })
            );

            return ui.column()
                .gap(chrome.lg)
                .width(widget::authoring::fill)
                .children(
                    std::move(actions),
                    frame_viewport(ui, table),
                    status.surface,
                    lab_philosophy_note(
                        ui,
                        chrome,
                        "O(视口) 窗口化物化与非模板模型",
                        "DataTable 通过 IRowModel + DataTableColumn + IItemDelegate 解耦数据与渲染："
                        "500 行数据只在场景树中物化当前可见窗口的几十个单元格，零模板膨胀且无 RTTI 依赖。"
                    )
                )
                .build();
        }

        /// Tab 1：1000 行虚拟化 ListView。
        auto build_list_view_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto model = std::make_shared<MetricRowModel>(1000);
            auto delegate = std::make_shared<widget::TextItemDelegate>(
                [](const widget::IRowModel& raw, const std::size_t row) -> std::string {
                    const auto& m = static_cast<const MetricRowModel&>(raw);
                    const auto& item = m.at(row);
                    return "#" + std::to_string(item.id) + "  " + item.name + "  [" + item.status
                        + " · " + std::to_string(item.cost_us) + " μs]";
                }
            );

            auto status = lab_status_strip(
                ui,
                chrome,
                "1000 行一维虚拟列表 · 支持键盘 ↑/↓/PageUp/PageDown、点击选择与 Enter 激活。",
                "list-view-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto list = widget::ListView::create(ui, widget::SelectionMode::multiple, 34.0F);
            list->set_name("data-views-list");
            list->set_width(scene::fill);
            list->set_height(306.0F);
            list->set_delegate(delegate);
            list->set_model(model);
            (void)list->select(widget::RowId {1});

            std::weak_ptr<widget::ListView> weak_list = list;
            list->set_on_selection_changed([weak_list, weak_status]() {
                if (auto lv = weak_list.lock()) {
                    if (auto lbl = weak_status.lock()) {
                        lbl->set_text(
                            "ListView 总行：" + std::to_string(lv->row_count())
                            + " · 当前物化行数：" + std::to_string(lv->item_count()) + " · 已选："
                            + std::to_string(lv->selection().selected().size()) + " 行"
                        );
                    }
                }
            });
            list->set_on_activated([weak_status](const widget::RowId row) {
                if (auto lbl = weak_status.lock()) {
                    lbl->set_text("ListView 激活行 RowId=" + std::to_string(row.value));
                }
            });

            auto jump_bar = ui.row().gap(chrome.sm).children(
                ui.make<widget::Button>("顶部 (#1)")
                    .tone(theme::ButtonTone::neutral)
                    .treatment(theme::ButtonTreatment::outlined)
                    .configure([](widget::Button& b) {
                        b.set_button_size(theme::ButtonSize::small);
                    })
                    .on_click([weak_list]() {
                        if (auto lv = weak_list.lock()) {
                            lv->scroll_to_row(0);
                        }
                    }),
                ui.make<widget::Button>("中段 (#500)")
                    .tone(theme::ButtonTone::neutral)
                    .treatment(theme::ButtonTreatment::outlined)
                    .configure([](widget::Button& b) {
                        b.set_button_size(theme::ButtonSize::small);
                    })
                    .on_click([weak_list]() {
                        if (auto lv = weak_list.lock()) {
                            lv->scroll_to_row(499);
                        }
                    }),
                ui.make<widget::Button>("末尾 (#1000)")
                    .tone(theme::ButtonTone::neutral)
                    .treatment(theme::ButtonTreatment::outlined)
                    .configure([](widget::Button& b) {
                        b.set_button_size(theme::ButtonSize::small);
                    })
                    .on_click([weak_list]() {
                        if (auto lv = weak_list.lock()) {
                            lv->scroll_to_row(999);
                        }
                    })
            );

            return ui.column()
                .gap(chrome.lg)
                .width(widget::authoring::fill)
                .children(std::move(jump_bar), frame_viewport(ui, list), status.surface)
                .build();
        }

        /// Tab 2：TreeView 模块架构树。
        auto build_tree_view_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto model = std::make_shared<ModuleTreeModel>();
            auto delegate = std::make_shared<widget::TextItemDelegate>(
                [](const widget::IRowModel& raw, const std::size_t row) -> std::string {
                    return static_cast<const ModuleTreeModel&>(raw).label_for(row);
                }
            );

            auto status = lab_status_strip(
                ui,
                chrome,
                "点击左侧三角或按 ←/→ 键展开/折叠分支；展开状态由视图持有，不污染只读模型。",
                "tree-view-status"
            );
            std::weak_ptr<widget::Label> weak_status = status.label;

            auto tree = widget::TreeView::create(ui, widget::SelectionMode::single, 34.0F);
            tree->set_name("data-views-tree");
            tree->set_width(scene::fill);
            tree->set_height(306.0F);
            tree->set_delegate(delegate);
            tree->set_model(model);
            (void)tree->expand(widget::RowId {1});
            (void)tree->expand(widget::RowId {3});
            (void)tree->select(widget::RowId {32});

            std::weak_ptr<widget::TreeView> weak_tree = tree;
            auto sync_note = [weak_tree, weak_status]() {
                if (auto tv = weak_tree.lock()) {
                    if (auto lbl = weak_status.lock()) {
                        lbl->set_text(
                            "TreeView 模型节点：" + std::to_string(tv->node_count())
                            + " · 当前展开可见行：" + std::to_string(tv->row_count()) + " · 已选："
                            + std::to_string(tv->selection().selected().size())
                        );
                    }
                }
            };
            tree->set_on_expansion_changed(sync_note);
            tree->set_on_selection_changed(sync_note);

            auto controls = ui.row().gap(chrome.sm).children(
                ui.make<widget::Button>("全部展开")
                    .tone(theme::ButtonTone::neutral)
                    .treatment(theme::ButtonTreatment::outlined)
                    .configure([](widget::Button& b) {
                        b.set_button_size(theme::ButtonSize::small);
                    })
                    .on_click([weak_tree, sync_note]() {
                        if (auto tv = weak_tree.lock()) {
                            tv->expand_all();
                            sync_note();
                        }
                    }),
                ui.make<widget::Button>("全部收起")
                    .tone(theme::ButtonTone::neutral)
                    .treatment(theme::ButtonTreatment::ghost)
                    .configure([](widget::Button& b) {
                        b.set_button_size(theme::ButtonSize::small);
                    })
                    .on_click([weak_tree, sync_note]() {
                        if (auto tv = weak_tree.lock()) {
                            tv->collapse_all();
                            sync_note();
                        }
                    })
            );

            return ui.column()
                .gap(chrome.lg)
                .width(widget::authoring::fill)
                .children(std::move(controls), frame_viewport(ui, tree), status.surface)
                .build();
        }

        /// Tab 3：静态 Table（用真实 Table 对照数据组件选用边界）。
        auto build_static_table_panel(const widget::BuildContext& ui, const LabChrome& chrome)
            -> std::shared_ptr<scene::NanControl> {
            auto make_cell = [&](const std::string_view text, const bool header) {
                return ui.make<widget::Label>(std::string(text))
                    .typography_role(
                        header ? theme::TypographyRole::label : theme::TypographyRole::body
                    )
                    .color_token(
                        header ? theme::ColorToken::muted_foreground : theme::ColorToken::foreground
                    )
                    .text_wrap(text::TextWrap::wrap)
                    .width(widget::authoring::fill)
                    .build();
            };

            auto table = widget::Table::create({
                widget::TableColumn {.width = 140.0F},
                widget::TableColumn {.width = 130.0F},
                widget::TableColumn {.flex = 1.0F},
            });
            table->set_name("data-views-static-table");
            table->set_width(scene::fill);
            table->set_column_gap(chrome.lg);
            table->set_row_gap(chrome.md);
            table->set_header({
                make_cell("组件 / 设施", true),
                make_cell("虚拟化", true),
                make_cell("适用场景与契约边界", true),
            });
            table->add_row({
                make_cell("Table", false),
                make_cell("全量物化", false),
                make_cell("静态小表与文档规格对照，行高随内容自然撑开。", false),
            });
            table->add_row({
                make_cell("DataTable", false),
                make_cell("窗口化物化", false),
                make_cell("多列大数据集，固定表头、本地/外部排序、单元格导航与多选。", false),
            });
            table->add_row({
                make_cell("ListView", false),
                make_cell("窗口化物化", false),
                make_cell("长列表流与索引目录，等高行 + SelectionModel<RowId>。", false),
            });
            table->add_row({
                make_cell("TreeView", false),
                make_cell("窗口化物化", false),
                make_cell("层级目录与大纲，ITreeModel + 视图持有展开态 + 框架绘制展开器。", false),
            });

            return ui.column()
                .gap(chrome.xl)
                .width(widget::authoring::fill)
                .children(lab_section(
                    ui,
                    chrome,
                    "静态布局表格（Table）",
                    "共享列轨道与自然行高，适合几十行以内的文档表与属性表；大数据集请选用虚拟化视图。",
                    lab_card(ui, chrome, "", "", std::move(table))
                ))
                .build();
        }
    } // namespace

    auto DataViewsPage::build(app::PageContext& context) -> widget::View {
        const auto& ui = context.ui();
        const auto chrome = make_lab_chrome(ui);
        constexpr std::array<std::string_view, 4> kTags {
            "DataTable",
            "ListView",
            "TreeView",
            "Table",
        };

        auto& active_tab = ui.signal_value(0);
        auto tabs = ui.make<widget::Tabs>(std::vector<std::string> {
                                              "DataTable 数据表",
                                              "ListView 虚拟列表",
                                              "TreeView 树形视图",
                                              "Table 静态表",
                                          })
                        .width(widget::authoring::fill)
                        .configure([&active_tab](widget::Tabs& t) {
                            t.set_name("data-views-tabs");
                            t.set_selected_index(0);
                            t.set_on_change([&active_tab](const int idx) { active_tab.set(idx); });
                        });

        auto& is_t0 = ui.computed([&active_tab]() { return active_tab.get() == 0; });
        auto& is_t1 = ui.computed([&active_tab]() { return active_tab.get() == 1; });
        auto& is_t2 = ui.computed([&active_tab]() { return active_tab.get() == 2; });
        auto& is_t3 = ui.computed([&active_tab]() { return active_tab.get() == 3; });

        auto panels = lab_panel_host(
            ui,
            ui.when(
                  is_t0,
                  [chrome](widget::BuildContext b) { return build_data_table_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(
                  is_t1,
                  [chrome](widget::BuildContext b) { return build_list_view_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(
                  is_t2,
                  [chrome](widget::BuildContext b) { return build_tree_view_panel(b, chrome); }
            ).width(widget::authoring::fill),
            ui.when(is_t3, [chrome](widget::BuildContext b) {
                  return build_static_table_panel(b, chrome);
              }).width(widget::authoring::fill)
        );

        return lab_page_shell(
            ui,
            chrome,
            lab_page_header(
                ui,
                chrome,
                "数据视图",
                "Data Views",
                "面向大规模数据的窗口化虚拟视图（DataTable / ListView / TreeView）与静态 Table。",
                kTags
            ),
            std::move(tabs),
            std::move(panels)
        );
    }
} // namespace nandina::showcase
