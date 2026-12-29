//
// widget/data_table — 窗口化物化的 DataTable（experimental）。
//
// 非模板类：行模型经 shared_ptr<IRowModel> 注入；列由 DataTableColumn 唯一定义；单元格视觉
// 全部由 IItemDelegate 提供。表头固定，body 只物化 UniformRowWindow 可见窗口内的单元格。
// ItemHost/DataTableHeaderHost 是实现细节，不进入公共签名；析构函数必须在 .cpp 中完成，
// 以允许本头只前置声明它们。
//

#ifndef NANDINA_EXPERIMENT_WIDGET_DATA_TABLE_HPP
#define NANDINA_EXPERIMENT_WIDGET_DATA_TABLE_HPP

#include "../scene/control.hpp"
#include "../scene/input_event.hpp"
#include "build_context.hpp"
#include "data_identity.hpp"
#include "data_table_column.hpp"
#include "grid_navigation.hpp"
#include "header_delegate.hpp"
#include "item_delegate.hpp"
#include "row_model.hpp"
#include "table_selection_model.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace nandina::widget::internal
{
    class ScrollbarOverlayController;
    struct ScrollbarViewportSpec;
} // namespace nandina::widget::internal

namespace nandina::widget
{
    class DataTableHeaderHost;
    class ItemHost;

    class DataTable final: public scene::NanControl {
    public:
        explicit DataTable(
            const widget::BuildContext& ui,
            std::vector<DataTableColumn> columns = {},
            SelectionMode selection_mode = SelectionMode::multiple,
            SelectionBehavior selection_behavior = SelectionBehavior::cells
        );
        ~DataTable() override;

        [[nodiscard]] static auto create(
            const widget::BuildContext& ui,
            std::vector<DataTableColumn> columns = {},
            SelectionMode selection_mode = SelectionMode::multiple,
            SelectionBehavior selection_behavior = SelectionBehavior::cells
        ) -> std::shared_ptr<DataTable>;

        // ─── 模型 / 列 ──────────────────────────────────────────────────
        /// 替换模型：先在旧状态上校验现有 columns（token/结构），失败时全部不变；
        /// 成功后才断开旧订阅、替换模型并重建。
        void set_model(std::shared_ptr<IRowModel> model);
        [[nodiscard]] auto model() const noexcept -> IRowModel*;

        /// 事务性列配置：结构/token/排序配置全部校验通过才提交；失败原状态不变。
        void set_columns(std::vector<DataTableColumn> columns);
        [[nodiscard]] auto columns() const noexcept -> const std::vector<DataTableColumn>&;
        [[nodiscard]] auto column(const ColumnId& id) const noexcept -> const DataTableColumn*;

        // ─── 排序 ───────────────────────────────────────────────────────
        /// 相同状态幂等返回 false；external 先提交状态再同步发 sort_requested；
        /// local 在临时索引上 stable_sort，比较器抛异常时不改动状态/显示序。
        auto set_sort(
            std::optional<SortSpec> sort,
            SortRequestReason reason = SortRequestReason::programmatic
        ) -> bool;
        [[nodiscard]] auto sort_spec() const noexcept -> const std::optional<SortSpec>&;
        [[nodiscard]] auto sort_requested() noexcept -> reactive::Event<SortRequest>&;
        void set_on_sort_requested(std::function<void(const SortRequest&)> callback);
        /// 排序状态变更事件（local/external 排序或清除排序生效后发出）；订阅方读取 sort_spec()。
        [[nodiscard]] auto sort_changed() const noexcept -> const reactive::Event<>&;
        void set_on_sort_changed(std::function<void()> callback);

        // ─── 选择 / 导航 ─────────────────────────────────────────────────
        [[nodiscard]] auto selection() const noexcept -> const TableSelectionModel&;
        [[nodiscard]] auto selection_behavior() const noexcept -> SelectionBehavior;
        [[nodiscard]] auto selected_rows() const -> std::vector<RowId>;
        [[nodiscard]] auto selected_columns() const -> std::vector<ColumnId>;
        [[nodiscard]] auto selection_changed() const noexcept -> const reactive::Event<>&;
        void set_on_selection_changed(std::function<void()> callback);
        [[nodiscard]] auto navigation() const noexcept -> const GridNavigation&;
        /// 程序化入口先校验行/可见列身份；任一未知身份返回 false 且不改选择状态。
        auto apply_selection(SelectionOp op, CellId target, std::span<const CellId> extent = {})
            -> bool;
        auto set_current_cell(std::optional<CellId> current) -> bool;
        void clear_selection();

        // ─── 查询 / 布局 ─────────────────────────────────────────────────
        [[nodiscard]] auto row_count() const noexcept -> std::size_t;
        [[nodiscard]] auto column_count() const noexcept -> std::size_t;
        /// 已物化的单元格数（可见窗口行 × 可见列）；窗口外的行不创建节点。
        [[nodiscard]] auto item_count() const noexcept -> std::size_t;
        /// 只对已物化单元格返回节点；窗口外返回 nullptr。
        [[nodiscard]] auto cell_node(const CellId& id) const -> scene::NanControl*;
        [[nodiscard]] auto header_node(const ColumnId& id) const -> scene::NanControl*;
        [[nodiscard]] auto model_row_for_display(std::size_t display_row) const
            -> std::optional<std::size_t>;
        [[nodiscard]] auto display_row_for(RowId row) const -> std::optional<std::size_t>;

        void set_row_height(float row_height);
        [[nodiscard]] auto row_height() const noexcept -> float;
        void set_show_header(bool show_header) noexcept;
        [[nodiscard]] auto show_header() const noexcept -> bool;

        // ─── 纵向视口（3a 内部；3b 接输入与键盘）────────────────────────
        /// 当前纵向滚动偏移（已夹取到 [0, maximum_scroll_offset()]）。
        [[nodiscard]] auto scroll_offset() const noexcept -> float;
        /// 全量内容高度超出 body 视口时允许的最大偏移；无可见列时为 0。
        [[nodiscard]] auto maximum_scroll_offset() const noexcept -> float;
        /// 设置偏移（已夹取）；遍历期延迟窗口物化到 post_layout。
        void set_scroll_offset(float offset);
        /// 滚动到让 display_row 行完整可见；首布局前（视口高度未知）挂起到 on_layout。
        void scroll_to_row(std::size_t display_row);
        void set_scrollbar_visibility(scene::ScrollbarVisibility visibility);
        [[nodiscard]] auto scrollbar_visibility() const noexcept -> scene::ScrollbarVisibility;
        void set_scroll_behavior(scene::ScrollBehavior behavior);
        [[nodiscard]] auto scroll_behavior() const noexcept -> scene::ScrollBehavior;

        // ─── 通知状态机（诊断）─────────────────────────────────────────
        [[nodiscard]] auto has_pending_notifications() const noexcept -> bool;

    protected:
        [[nodiscard]] auto is_focusable() const -> bool override;
        [[nodiscard]] auto semantics_properties() const -> semantics::Properties override;
        auto on_measure(foundation::NanLayoutConstraints constraints)
            -> foundation::NanSize override;
        auto on_layout() -> void override;
        auto on_input_capture(scene::InputEvent& event) -> bool override;
        auto on_input(scene::InputEvent& event) -> bool override;
        void on_process(float dt) override;
        void on_draw_overlay(render::DrawContext& ctx) override;
        void on_enter_tree() override;
        void on_ready() override;
        void on_exit_tree() override;
        void on_theme_changed(const theme::ThemeManager& manager) override;
        void on_theme_motion_changed(const theme::ThemeManager& manager) override;
        void on_theme_context_removed() override;

    private:
        void
        validate_columns(const std::vector<DataTableColumn>& columns, const IRowModel* model) const;
        void commit_columns(std::vector<DataTableColumn> columns);
        [[nodiscard]] auto
        build_default_delegates(const std::vector<DataTableColumn>& columns) const
            -> std::vector<std::shared_ptr<IItemDelegate>>;

        [[nodiscard]] auto find_column(const ColumnId& id) const noexcept -> const DataTableColumn*;
        [[nodiscard]] auto find_column_index(const ColumnId& id) const noexcept
            -> std::optional<std::size_t>;
        [[nodiscard]] auto visible_column_indices() const -> std::vector<std::size_t>;
        [[nodiscard]] auto column_widths(float available_width) const -> std::vector<float>;

        void subscribe_model();
        void unsubscribe_model();
        [[nodiscard]] auto traversal_phase() const -> bool;
        void on_model_reset();
        void on_model_data_changed(RowRange range);
        void schedule_pending();
        void apply_pending();
        void apply_data_changes(const std::vector<RowRange>& ranges);
        void rebuild_all();
        void apply_sort_to_display();
        void sync_derived(bool reveal_selection = false);
        void retain_selection();
        void sync_navigation();
        [[nodiscard]] auto contains_cell(const CellId& cell) const -> bool;
        [[nodiscard]] auto item_state_for(const CellId& cell) const -> ItemState;
        void refresh_cell_states();
        void materialize_cells();
        void update_cells_in_ranges(const std::vector<RowRange>& ranges);
        void handle_header_click(const ColumnId& id);
        void emit_sort_request(std::optional<SortSpec> sort, SortRequestReason reason);

        // ─── 窗口 / 视口────────────────────────────────────────────────
        [[nodiscard]] auto scrollbar_spec() const -> internal::ScrollbarViewportSpec;
        void apply_scroll_offset_internal(float offset);
        [[nodiscard]] auto header_height() const noexcept -> float;
        [[nodiscard]] auto body_viewport_height() const noexcept -> float;
        /// 无可见列时没有 body 视口：offset 恒为 0（零视口仍会算出内容高度，
        /// 不能直接用于滚动）。
        [[nodiscard]] auto clamped_offset(float offset) const noexcept -> float;
        /// 按当前视口重算偏移/窗口并只物化窗口内单元格（idle 相位调用）。
        void refresh_window();
        /// 遍历期不能改树：挂到 post_layout 再物化窗口。
        void schedule_window_sync();
        void apply_window_sync();
        void position_window();

        // ─── 指针 / 键盘选择（3b）──────────────────────────────────────
        [[nodiscard]] auto
        cell_at_display(std::size_t display_row, std::size_t visible_column) const
            -> std::optional<CellId>;
        [[nodiscard]] auto display_index_of(const CellId& cell) const -> std::optional<ModelIndex>;
        [[nodiscard]] auto unit_extent(const CellId& target) const -> std::vector<CellId>;
        [[nodiscard]] auto expand_programmatic_extent(
            SelectionOp op,
            const CellId& target,
            std::span<const CellId> extent
        ) const -> std::vector<CellId>;
        /// 以显示序展开 anchor→target 的矩形、整行或整列。
        [[nodiscard]] auto extent_between(const CellId& anchor, const CellId& target) const
            -> std::vector<CellId>;
        /// body 局部坐标 → 单元格身份；表头/窗口外/列外返回 nullopt。
        [[nodiscard]] auto hit_cell(foundation::NanPoint local) const -> std::optional<CellId>;
        auto handle_key(scene::KeyEvent& key_event) -> bool;
        void focus_cell(const CellId& target, bool extend);

        widget::BuildContext ui_;
        std::vector<DataTableColumn> columns_;
        std::vector<std::shared_ptr<IItemDelegate>> default_delegates_;
        std::shared_ptr<IRowModel> model_;
        std::vector<std::size_t> display_order_;
        std::unordered_map<RowId, std::size_t> display_row_for_row_;
        std::vector<std::size_t> visible_columns_;
        std::vector<float> column_offsets_;

        std::shared_ptr<ItemHost> host_;
        std::shared_ptr<DataTableHeaderHost> header_;
        std::shared_ptr<IHeaderDelegate> default_header_delegate_;

        TableSelectionModel selection_;
        GridNavigation navigation_;
        std::optional<SortSpec> sort_;

        reactive::Event<SortRequest> sort_requested_;
        reactive::Event<> sort_changed_;
        reactive::Subscription sort_callback_sub_;
        reactive::Subscription user_sort_changed_sub_;
        std::function<void(const SortRequest&)> user_sort_callback_;
        reactive::Subscription reset_sub_;
        reactive::Subscription changed_sub_;
        reactive::Subscription selection_sub_;
        reactive::Subscription user_selection_sub_;
        bool subscribed_ = false;
        bool updating_selection_ = false;

        bool pending_reset_ = false;
        std::vector<RowRange> pending_ranges_;
        bool pending_scheduled_ = false;

        [[nodiscard]] auto visible_window_count() const noexcept -> std::size_t;
        std::size_t visible_first_ = 0;
        std::size_t visible_end_ = 0;
        float scroll_offset_ = 0.0F;
        float wheel_step_ = 40.0F;
        bool pending_window_sync_ = false;
        bool pending_sort_reveal_ = false;
        std::optional<std::size_t> pending_scroll_row_;

        float row_height_ = 32.0F;
        bool show_header_ = true;
        scene::ScrollbarVisibility scrollbar_visibility_ = scene::ScrollbarVisibility::automatic;
        scene::ScrollBehavior scroll_behavior_ = scene::ScrollBehavior::automatic;
        std::unique_ptr<internal::ScrollbarOverlayController> scrollbar_;
    };
} // namespace nandina::widget

#endif // NANDINA_EXPERIMENT_WIDGET_DATA_TABLE_HPP
