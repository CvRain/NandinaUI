#include "list_view.hpp"

#include "internal/uniform_row_window.hpp"

#include "internal/item_host.hpp"
#include "internal/scrollbar_overlay.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace
{
    [[nodiscard]] auto make_uniform_row_window(
        const float row_height,
        const float viewport_height,
        const std::size_t item_count
    ) noexcept -> nandina::widget::internal::UniformRowWindow {
        return {row_height, viewport_height, item_count};
    }
} // namespace

namespace nandina::widget
{
    namespace
    {
        auto row_in_ranges(const std::size_t row, const std::vector<RowRange>& ranges) -> bool {
            return std::ranges::any_of(ranges, [row](const RowRange range) {
                return row >= range.first && row < range.last_exclusive;
            });
        }

        void merge_range(std::vector<RowRange>& ranges, RowRange range) {
            ranges.push_back(range);
            std::ranges::sort(ranges, {}, &RowRange::first);
            std::vector<RowRange> merged;
            merged.reserve(ranges.size());
            for (const auto& current: ranges) {
                if (merged.empty() || current.first > merged.back().last_exclusive) {
                    merged.push_back(current);
                }
                else {
                    merged.back().last_exclusive =
                        std::max(merged.back().last_exclusive, current.last_exclusive);
                }
            }
            ranges = std::move(merged);
        }

        auto make_request(
            ListView& view,
            IRowModel& model,
            const std::shared_ptr<IItemDelegate>& delegate,
            const std::size_t row,
            const RowId id,
            const ItemState state
        ) -> ItemHost::ItemRequest {
            const bool view_disabled = view.disabled();
            const bool view_focused = !view_disabled && view.get_tree() != nullptr
                && view.get_tree()->focused_node() == &view;
            std::weak_ptr<scene::NanNode> weak_view = view.weak_from_this();
            ItemHost::ItemSemantics semantics {
                .role = semantics::Role::list_item,
                .selected = state.selected,
                .focused = view_focused && state.current,
                .disabled = view_disabled,
                .actions = view_disabled ? semantics::Action::none : semantics::Action::activate,
                .collection = semantics::CollectionInfo::from_index(row, model.row_count()),
                .on_action = [weak_view = std::move(weak_view),
                              id](const semantics::ActionRequest& request) -> bool {
                    if (request.action != semantics::Action::activate) {
                        return false;
                    }
                    const auto owner = weak_view.lock();
                    if (!owner) {
                        return false;
                    }
                    auto* list = static_cast<ListView*>(owner.get());
                    if (list->disabled() || !list->display_row_for(id).has_value()) {
                        return false;
                    }
                    if (auto* tree = list->get_tree()) {
                        tree->set_focus(list);
                    }
                    return list->select(id);
                },
            };
            return ItemHost::ItemRequest {
                // 1D 列表没有列：空 ColumnId 只作为 ItemHost 的键，ItemBinding 中 column 为 nullptr。
                .id = CellId {.row = id, .column = ColumnId {}},
                .model = &model,
                .model_row = row,
                .display_index = ModelIndex {.row = row, .column = 0},
                .row = id,
                .column = nullptr,
                .state = state,
                .delegate = delegate,
                .semantics = std::move(semantics),
            };
        }
    } // namespace

    ListView::ListView(
        const widget::BuildContext& ui,
        const SelectionMode selection_mode,
        const float row_height
    ):
        ui_(ui),
        selection_(selection_mode),
        row_height_(row_height),
        scrollbar_(std::make_unique<internal::ScrollbarOverlayController>()) {
        if (!std::isfinite(row_height_) || row_height_ <= 0.0F) {
            throw std::invalid_argument("ListView row height must be finite and positive");
        }
        set_overflow(scene::ControlOverflow::clip);
        host_ = std::make_shared<ItemHost>(ui_);
        add_child(host_);
        selection_sub_ = selection_.changed().subscribe([this] {
            if (updating_selection_) {
                return;
            }
            refresh_item_states();
        });
        rebuild_all();
    }

    ListView::~ListView() = default;

    auto ListView::create(
        const widget::BuildContext& ui,
        const SelectionMode selection_mode,
        const float row_height
    ) -> std::shared_ptr<ListView> {
        return std::make_shared<ListView>(ui, selection_mode, row_height);
    }

    // ─── 模型 / delegate ────────────────────────────────────────────────────

    void ListView::set_model(std::shared_ptr<IRowModel> model) {
        if (model.get() == model_.get()) {
            return;
        }
        if (delegate_ && model) {
            const void* accepted = delegate_->accepted_model_type_token();
            if (accepted != nullptr && accepted != model->model_type_token()) {
                throw std::invalid_argument("ListView delegate model type mismatch");
            }
        }
        unsubscribe_model();
        pending_scheduled_ = false;
        if (host_) {
            // 不同模型可能复用 RowId，但 create 期的 delegate 状态与旧行无关。
            host_->reset_items();
        }
        model_ = std::move(model);
        pending_reset_ = false;
        pending_ranges_.clear();
        subscribe_model();
        rebuild_all();
    }

    auto ListView::model() const noexcept -> IRowModel* {
        return model_.get();
    }

    void ListView::set_delegate(std::shared_ptr<IItemDelegate> delegate) {
        if (delegate == delegate_) {
            return;
        }
        if (delegate && model_) {
            const void* accepted = delegate->accepted_model_type_token();
            if (accepted != nullptr && accepted != model_->model_type_token()) {
                throw std::invalid_argument("ListView delegate model type mismatch");
            }
        }
        delegate_ = std::move(delegate);
        // 旧 delegate 创建的控件不得由新 delegate 更新：整窗重建（含 scope）。
        if (host_) {
            host_->reset_items();
        }
        refresh_window();
        mark_layout_dirty();
    }

    auto ListView::delegate() const noexcept -> const std::shared_ptr<IItemDelegate>& {
        return delegate_;
    }

    // ─── 行高 / 查询 ────────────────────────────────────────────────────────

    void ListView::set_row_height(const float row_height) {
        if (!std::isfinite(row_height) || row_height <= 0.0F) {
            throw std::invalid_argument("ListView row height must be finite and positive");
        }
        if (row_height_ == row_height) {
            return;
        }
        row_height_ = row_height;
        if (traversal_phase()) {
            scroll_offset_ = clamped_offset(scroll_offset_);
            window_position();
            schedule_window_sync();
        }
        else {
            refresh_window();
        }
        mark_layout_dirty();
    }

    auto ListView::row_height() const noexcept -> float {
        return row_height_;
    }

    auto ListView::row_count() const noexcept -> std::size_t {
        return model_ != nullptr ? model_->row_count() : 0;
    }

    auto ListView::item_count() const noexcept -> std::size_t {
        return host_ != nullptr ? host_->item_count() : 0;
    }

    auto ListView::row_node(const RowId row) const -> scene::NanControl* {
        if (host_ == nullptr) {
            return nullptr;
        }
        return host_->node_for(CellId {.row = row, .column = ColumnId {}});
    }

    auto ListView::display_row_for(const RowId row) const -> std::optional<std::size_t> {
        const auto found = row_index_.find(row);
        if (found == row_index_.end()) {
            return std::nullopt;
        }
        return found->second;
    }

    auto ListView::row_id_for_display(const std::size_t display_row) const -> std::optional<RowId> {
        if (model_ == nullptr || display_row >= model_->row_count()) {
            return std::nullopt;
        }
        return model_->row_id(display_row);
    }

    // ─── 选择 ──────────────────────────────────────────────────────────────

    auto ListView::selection() const noexcept -> const SelectionModel<RowId>& {
        return selection_;
    }

    auto ListView::select(const RowId row) -> bool {
        const auto keep_alive = weak_from_this().lock();
        if (pending_reset_) {
            return false;
        }
        const auto found = row_index_.find(row);
        if (found == row_index_.end()) {
            return false;
        }
        current_row_ = row;
        scroll_to_row(found->second);
        // 返回“身份有效”，与 DataTable 程序化入口一致；合法但已选中仍是 true。
        (void)selection_.select(row);
        refresh_item_states();
        return true;
    }

    void ListView::clear_selection() {
        const auto keep_alive = weak_from_this().lock();
        (void)selection_.clear();
    }

    auto ListView::selection_changed() const noexcept -> const reactive::Event<>& {
        return selection_.changed();
    }

    void ListView::set_on_selection_changed(std::function<void()> callback) {
        user_selection_sub_.disconnect();
        if (callback) {
            user_selection_sub_ = selection_.changed().subscribe(std::move(callback));
        }
    }

    // ─── 纵向视口 ──────────────────────────────────────────────────────────

    auto ListView::scroll_offset() const noexcept -> float {
        return scroll_offset_;
    }

    auto ListView::maximum_scroll_offset() const noexcept -> float {
        if (height() <= 0.0F) {
            return 0.0F;
        }
        return make_uniform_row_window(row_height_, std::max(0.0F, height()), row_count())
            .maximum_scroll_offset();
    }

    void ListView::apply_scroll_offset_internal(const float offset) {
        // 显式 offset / 滚轮操作取消尚未落位的 scroll_to_row 目标。
        pending_scroll_row_.reset();
        const float clamped = clamped_offset(offset);
        if (clamped == scroll_offset_) {
            return;
        }
        scroll_offset_ = clamped;
        mark_paint_dirty();
        if (traversal_phase()) {
            // 当前帧先把已物化行平移到位；窗口的增删物化延迟到 post_layout。
            window_position();
            schedule_window_sync();
            return;
        }
        refresh_window();
    }

    void ListView::set_scroll_offset(const float offset) {
        if (scrollbar_) {
            scrollbar_->cancel_smooth_scroll();
        }
        apply_scroll_offset_internal(offset);
    }

    void ListView::scroll_to_row(const std::size_t display_row) {
        if (model_ == nullptr || display_row >= model_->row_count()) {
            pending_scroll_row_.reset();
            return;
        }
        if (height() <= 0.0F) {
            pending_scroll_row_ = display_row;
            return;
        }
        pending_scroll_row_.reset();
        if (const auto target =
                make_uniform_row_window(row_height_, std::max(0.0F, height()), row_count())
                    .reveal_offset(display_row, scroll_offset_))
        {
            set_scroll_offset(*target);
        }
    }

    void ListView::set_wheel_step(const float step) {
        if (!std::isfinite(step) || step < 0.0F) {
            throw std::invalid_argument("ListView wheel step must be finite and non-negative");
        }
        wheel_step_ = step;
    }

    void ListView::set_scrollbar_visibility(const scene::ScrollbarVisibility visibility) {
        if (scrollbar_visibility_ == visibility) {
            return;
        }
        scrollbar_visibility_ = visibility;
        if (visibility == scene::ScrollbarVisibility::hidden && scrollbar_) {
            scrollbar_->reset(this);
        }
        mark_paint_dirty();
    }

    auto ListView::scrollbar_visibility() const noexcept -> scene::ScrollbarVisibility {
        return scrollbar_visibility_;
    }

    void ListView::set_scroll_behavior(const scene::ScrollBehavior behavior) {
        if (scroll_behavior_ == behavior) {
            return;
        }
        scroll_behavior_ = behavior;
        if (behavior == scene::ScrollBehavior::stepped && scrollbar_) {
            scrollbar_->cancel_smooth_scroll();
        }
    }

    auto ListView::scroll_behavior() const noexcept -> scene::ScrollBehavior {
        return scroll_behavior_;
    }

    auto ListView::scrollbar_spec() const -> internal::ScrollbarViewportSpec {
        return {
            .viewport = local_rect(),
            .content_size = foundation::NanSize(
                std::max(0.0F, width()),
                static_cast<float>(row_count()) * row_height_
            ),
            .scroll_offset = foundation::NanPoint(0.0F, scroll_offset_),
            .vertical_enabled = true,
            .horizontal_enabled = false,
            .visibility = scrollbar_visibility_,
        };
    }

    // ─── 激活 ──────────────────────────────────────────────────────────────

    auto ListView::activated() const noexcept -> const reactive::Event<RowId>& {
        return activated_;
    }

    void ListView::set_on_activated(std::function<void(RowId)> callback) {
        activation_sub_.disconnect();
        if (callback) {
            activation_sub_ = activated_.subscribe(std::move(callback));
        }
    }

    void ListView::set_disabled(const bool disabled) {
        if (disabled_ == disabled) {
            return;
        }
        disabled_ = disabled;
        if (disabled_) {
            hovered_row_.reset();
            if (scrollbar_) {
                scrollbar_->reset(this);
            }
            if (auto* tree = get_tree(); tree != nullptr && tree->focused_node() == this) {
                tree->set_focus(nullptr);
            }
        }
        mark_dirty(scene::DirtyFlags::semantics);
        refresh_item_states();
    }

    auto ListView::disabled() const noexcept -> bool {
        return disabled_;
    }

    auto ListView::has_pending_notifications() const noexcept -> bool {
        return pending_reset_ || !pending_ranges_.empty() || pending_scheduled_
            || pending_window_sync_;
    }

    // ─── 通知状态机 ────────────────────────────────────────────────────────

    auto ListView::traversal_phase() const -> bool {
        const auto* tree = get_tree();
        return tree != nullptr && tree->phase() != scene::FramePhase::idle;
    }

    void ListView::subscribe_model() {
        if (subscribed_ || !model_) {
            return;
        }
        reset_sub_ = model_->reset_event().subscribe([this] { on_model_reset(); });
        changed_sub_ = model_->data_changed_event().subscribe([this](const RowRange range) {
            on_model_data_changed(range);
        });
        subscribed_ = true;
    }

    void ListView::unsubscribe_model() {
        reset_sub_.disconnect();
        changed_sub_.disconnect();
        subscribed_ = false;
    }

    void ListView::on_model_reset() {
        if (traversal_phase()) {
            pending_reset_ = true;
            pending_ranges_.clear();
            schedule_pending();
            return;
        }
        pending_reset_ = false;
        pending_ranges_.clear();
        rebuild_all();
    }

    void ListView::on_model_data_changed(const RowRange range) {
        if (pending_reset_) {
            return;
        }
        if (!traversal_phase()) {
            apply_data_changes({range});
            return;
        }
        merge_range(pending_ranges_, range);
        schedule_pending();
    }

    void ListView::schedule_pending() {
        if (pending_scheduled_) {
            return;
        }
        auto* tree = get_tree();
        if (tree == nullptr) {
            apply_pending();
            return;
        }
        pending_scheduled_ = true;
        std::weak_ptr<ListView> weak = std::static_pointer_cast<ListView>(shared_from_this());
        tree->post_layout([weak, tree] {
            if (auto list = weak.lock(); list != nullptr && list->get_tree() == tree) {
                list->apply_pending();
            }
        });
    }

    void ListView::apply_pending() {
        pending_scheduled_ = false;
        if (pending_reset_) {
            pending_reset_ = false;
            pending_ranges_.clear();
            rebuild_all();
            return;
        }
        auto ranges = std::move(pending_ranges_);
        pending_ranges_.clear();
        if (!ranges.empty()) {
            apply_data_changes(ranges);
        }
        // A window sync queued in the same post-layout batch was deferred until the model
        // ledger was rebuilt; apply it now against the new row set.
        if (pending_window_sync_) {
            pending_window_sync_ = false;
            refresh_window();
        }
    }

    void ListView::rebuild_all() {
        const auto keep_alive = weak_from_this().lock();
        // 结构性重建读取模型当前快照；旧范围的排队动作属于上一代数据，直接丢弃。
        pending_scheduled_ = false;
        pending_reset_ = false;
        pending_ranges_.clear();
        pending_window_sync_ = false;
        ordered_rows_.clear();
        row_index_.clear();
        hovered_row_.reset();
        if (model_ == nullptr) {
            visible_first_ = 0;
            visible_end_ = 0;
            scroll_offset_ = 0.0F;
            pending_scroll_row_.reset();
            current_row_.reset();
            if (host_) {
                host_->reset_items();
            }
            mark_layout_dirty();
            (void)selection_.retain(ordered_rows_);
            return;
        }
        const std::size_t count = model_->row_count();
        ordered_rows_.reserve(count);
        row_index_.reserve(count);
        for (std::size_t row = 0; row < count; ++row) {
            const RowId id = model_->row_id(row);
            ordered_rows_.push_back(id);
            row_index_.emplace(id, row);
        }
        retain_selection();
        refresh_window();
    }

    void ListView::apply_data_changes(const std::vector<RowRange>& ranges) {
        if (model_ == nullptr || delegate_ == nullptr || ranges.empty()) {
            return;
        }
        std::vector<ItemHost::ItemRequest> requests;
        const std::size_t end = std::min(visible_end_, model_->row_count());
        if (end > visible_first_) {
            requests.reserve(end - visible_first_);
        }
        for (std::size_t row = visible_first_; row < end; ++row) {
            if (!row_in_ranges(row, ranges)) {
                continue;
            }
            const RowId id = model_->row_id(row);
            requests.push_back(
                make_request(*this, *model_, delegate_, row, id, item_state_for(id))
            );
        }
        if (!requests.empty()) {
            host_->update_items(requests);
            mark_layout_dirty();
        }
    }

    void ListView::retain_selection() {
        if (current_row_.has_value() && !row_index_.contains(*current_row_)) {
            current_row_.reset();
        }
        const bool previous = std::exchange(updating_selection_, true);
        try {
            (void)selection_.retain(ordered_rows_);
        }
        catch (...) {
            updating_selection_ = previous;
            refresh_window();
            throw;
        }
        updating_selection_ = previous;
    }

    auto ListView::item_state_for(const RowId row) const -> ItemState {
        return ItemState {
            .selected = selection_.contains(row),
            .current = current_row_.has_value() && *current_row_ == row,
            .hovered = !disabled_ && hovered_row_.has_value() && *hovered_row_ == row,
            .enabled = !disabled_,
            .theme_revision = ui_.theme_manager().revision(),
        };
    }

    void ListView::set_hovered_row(std::optional<RowId> row) {
        if (disabled_) {
            row.reset();
        }
        if (hovered_row_ == row) {
            return;
        }
        const auto previous = hovered_row_;
        hovered_row_ = row;
        refresh_hovered_rows(previous, hovered_row_);
    }

    void ListView::refresh_hovered_rows(
        const std::optional<RowId> previous,
        const std::optional<RowId> current
    ) {
        if (model_ == nullptr || delegate_ == nullptr || pending_reset_ || visible_window_empty()) {
            return;
        }
        const std::size_t end = std::min(visible_end_, model_->row_count());
        std::vector<ItemHost::ItemRequest> requests;
        requests.reserve(2);
        const auto append = [&](const std::optional<RowId> candidate) {
            if (!candidate.has_value()) {
                return;
            }
            const auto found = row_index_.find(*candidate);
            if (found == row_index_.end() || found->second < visible_first_ || found->second >= end)
            {
                return;
            }
            requests.push_back(make_request(
                *this,
                *model_,
                delegate_,
                found->second,
                *candidate,
                item_state_for(*candidate)
            ));
        };
        append(previous);
        append(current);
        if (!requests.empty()) {
            host_->update_items(requests);
        }
    }

    void ListView::clear_hover_if_outside_window() {
        if (!hovered_row_.has_value()) {
            return;
        }
        const auto found = row_index_.find(*hovered_row_);
        if (found == row_index_.end() || found->second < visible_first_
            || found->second >= visible_end_)
        {
            hovered_row_.reset();
        }
    }

    void ListView::refresh_item_states() {
        if (model_ == nullptr || delegate_ == nullptr || pending_reset_ || visible_window_empty()) {
            return;
        }
        std::vector<ItemHost::ItemRequest> requests;
        const std::size_t end = std::min(visible_end_, model_->row_count());
        if (end > visible_first_) {
            requests.reserve(end - visible_first_);
        }
        for (std::size_t row = visible_first_; row < end; ++row) {
            const RowId id = model_->row_id(row);
            requests.push_back(
                make_request(*this, *model_, delegate_, row, id, item_state_for(id))
            );
        }
        if (!requests.empty()) {
            host_->update_items(requests);
            mark_layout_dirty();
        }
    }

    auto ListView::row_at(const foundation::NanPoint local) const -> std::optional<RowId> {
        if (model_ == nullptr || !(local.get_x() >= 0.0F && local.get_x() <= width())) {
            return std::nullopt;
        }
        const auto math =
            make_uniform_row_window(row_height_, std::max(0.0F, height()), row_count());
        const auto window = pending_window_sync_
            ? math.visible_window(scroll_offset_)
            : internal::RowWindow {visible_first_, visible_end_};
        const auto row = math.hit_row(local.get_y(), scroll_offset_, window);
        if (pending_reset_ || !row.has_value() || *row >= model_->row_count()) {
            return std::nullopt;
        }
        return model_->row_id(*row);
    }

    auto ListView::handle_key(scene::KeyEvent& key_event) -> bool {
        if (!key_event.is_press_or_repeat() || pending_reset_) {
            return false;
        }
        const auto logical = key_event.logical_key();
        if (key_event.is_pressed()) {
            if (logical == foundation::LogicalKey::enter) {
                if (!current_row_.has_value()) {
                    return false;
                }
                activated_.emit(*current_row_);
                return true;
            }
            if (logical == foundation::LogicalKey::space) {
                if (!current_row_.has_value()) {
                    return false;
                }
                (void)selection_.toggle(*current_row_);
                return true;
            }
        }
        if (model_ == nullptr || row_count() == 0) {
            return false;
        }
        const bool directional =
            logical == foundation::LogicalKey::up || logical == foundation::LogicalKey::down;
        const bool navigation_key = directional || logical == foundation::LogicalKey::home
            || logical == foundation::LogicalKey::end || logical == foundation::LogicalKey::page_up
            || logical == foundation::LogicalKey::page_down;
        if (!navigation_key) {
            return false;
        }
        const std::size_t count = row_count();
        const auto math = make_uniform_row_window(row_height_, std::max(0.0F, height()), count);
        const auto window = math.visible_window(scroll_offset_);
        std::optional<std::size_t> current;
        if (current_row_.has_value()) {
            if (const auto found = row_index_.find(*current_row_); found != row_index_.end()) {
                current = found->second;
            }
        }
        if (!current.has_value()) {
            // 播种键盘游标：方向键从可见窗口边缘开始；multiple 模式只移动、不选中。
            std::size_t seed = 0;
            if (logical == foundation::LogicalKey::end) {
                seed = count - 1;
            }
            else if (
                logical == foundation::LogicalKey::up || logical == foundation::LogicalKey::page_up
            )
            {
                seed = window.empty() ? 0 : window.end - 1;
                seed = std::min(seed, count - 1);
            }
            else if (logical != foundation::LogicalKey::home && !window.empty()) {
                seed = std::min(window.first, count - 1);
            }
            const RowId id = model_->row_id(seed);
            current_row_ = id;
            scroll_to_row(seed);
            if (selection_.mode() == SelectionMode::single) {
                (void)selection_.select(id);
            }
            refresh_item_states();
            return true;
        }
        const std::size_t page = std::max<std::size_t>(1, window.count());
        std::size_t next = *current;
        switch (logical) {
            case foundation::LogicalKey::up:
                next = *current > 0 ? *current - 1 : 0;
                break;
            case foundation::LogicalKey::down:
                next = std::min(*current + 1, count - 1);
                break;
            case foundation::LogicalKey::home:
                next = 0;
                break;
            case foundation::LogicalKey::end:
                next = count - 1;
                break;
            case foundation::LogicalKey::page_up:
                next = *current > page ? *current - page : 0;
                break;
            case foundation::LogicalKey::page_down:
                next = std::min(*current + page, count - 1);
                break;
            default:
                return false;
        }
        const RowId id = model_->row_id(next);
        current_row_ = id;
        scroll_to_row(next);
        if (selection_.mode() == SelectionMode::single) {
            (void)selection_.select(id);
        }
        refresh_item_states();
        return true;
    }

    // ─── 窗口 / 视口辅助 ───────────────────────────────────────────────────

    auto ListView::clamped_offset(const float offset) const noexcept -> float {
        if (height() <= 0.0F) {
            return 0.0F;
        }
        return make_uniform_row_window(row_height_, std::max(0.0F, height()), row_count())
            .clamp_offset(offset);
    }

    void ListView::refresh_window() {
        if (pending_reset_) {
            return;
        }
        const auto math =
            make_uniform_row_window(row_height_, std::max(0.0F, height()), row_count());
        scroll_offset_ = clamped_offset(scroll_offset_);
        const auto window = math.visible_window(scroll_offset_);
        visible_first_ = window.first;
        visible_end_ = window.end;
        clear_hover_if_outside_window();
        materialize_rows();
        window_position();
        mark_layout_dirty();
    }

    void ListView::schedule_window_sync() {
        if (pending_window_sync_) {
            return;
        }
        pending_window_sync_ = true;
        auto* tree = get_tree();
        if (tree == nullptr) {
            apply_window_sync();
            return;
        }
        std::weak_ptr<ListView> weak = std::static_pointer_cast<ListView>(shared_from_this());
        tree->post_layout([weak, tree] {
            if (auto list = weak.lock(); list != nullptr && list->get_tree() == tree) {
                list->apply_window_sync();
            }
        });
    }

    void ListView::apply_window_sync() {
        // 同一帧内模型回调可能还排在窗口动作之后：先重建账本，避免数据收缩时读旧索引；
        // 若前面的 rebuild_all 已消费并清掉 pending_window_sync_，则不重复物化。
        if (!pending_window_sync_ || pending_reset_ || !pending_ranges_.empty()
            || pending_scheduled_)
        {
            return;
        }
        pending_window_sync_ = false;
        refresh_window();
    }

    void ListView::materialize_rows() {
        if (model_ == nullptr || delegate_ == nullptr) {
            if (host_) {
                host_->reset_items();
            }
            return;
        }
        std::vector<ItemHost::ItemRequest> requests;
        const std::size_t end = std::min(visible_end_, model_->row_count());
        if (end > visible_first_) {
            requests.reserve(end - visible_first_);
        }
        for (std::size_t row = visible_first_; row < end; ++row) {
            const RowId id = model_->row_id(row);
            requests.push_back(
                make_request(*this, *model_, delegate_, row, id, item_state_for(id))
            );
        }
        host_->set_items(requests);
    }

    void ListView::window_position() {
        if (host_ == nullptr) {
            return;
        }
        const float viewport_width = std::max(0.0F, width());
        const float viewport_height = std::max(0.0F, height());
        host_->layout_to(
            foundation::NanRect::from_xywh(0.0F, 0.0F, viewport_width, viewport_height)
        );
        if (model_ == nullptr || delegate_ == nullptr || pending_reset_) {
            return;
        }
        const std::size_t end = std::min(visible_end_, model_->row_count());
        for (std::size_t row = visible_first_; row < end; ++row) {
            const RowId id = model_->row_id(row);
            const CellId key {.row = id, .column = ColumnId {}};
            const auto slot_rect = foundation::NanRect::from_xywh(
                0.0F,
                static_cast<float>(row) * row_height_ - scroll_offset_,
                viewport_width,
                row_height_
            );
            if (auto* slot = host_->slot_for(key); slot != nullptr) {
                slot->layout_to(slot_rect);
                if (auto* node = host_->node_for(key); node != nullptr) {
                    const auto local_rect =
                        foundation::NanRect::from_xywh(0.0F, 0.0F, viewport_width, row_height_);
                    (void)node->measure_layout(
                        foundation::NanLayoutConstraints::tight(local_rect.get_size())
                    );
                    node->layout_to(local_rect);
                }
            }
            else if (auto* node = host_->node_for(key); node != nullptr) {
                (void)node->measure_layout(
                    foundation::NanLayoutConstraints::tight(slot_rect.get_size())
                );
                node->layout_to(slot_rect);
            }
        }
    }

    // ─── 布局 / 输入 / 生命周期 ─────────────────────────────────────────────

    auto ListView::is_focusable() const -> bool {
        return !disabled_;
    }

    auto ListView::semantics_properties() const -> semantics::Properties {
        const bool focused_now =
            !disabled_ && get_tree() != nullptr && get_tree()->focused_node() == this;
        return {
            .role = semantics::Role::list,
            .state =
                {
                    .focusable = !disabled_,
                    .focused = focused_now,
                    .disabled = disabled_,
                },
            .actions = disabled_ ? semantics::Action::none : semantics::Action::focus,
        };
    }

    auto ListView::on_measure(const foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        const float cross_width = width() > 0.0F ? width() : constraints.max_width;
        const float measured_width =
            std::isfinite(cross_width) ? cross_width : constraints.min_width;
        // 声明了 fill/percent 高度的虚拟化视口在**预排**阶段不按全量行数撑开，避免离树
        // 包裹容器（Padding/Surface/Column）或树内 on_ready 的 loose relayout 触发全模型物化。
        // 真实布局 pass 里的无界父容器（ScrollView/Column 等）保持既有“按内容高度测量”
        // 语义，否则视口会在布局期塌陷为 0（见 data_components_and_virtualization.md §9.9）。
        const bool parent_sized_height =
            std::holds_alternative<scene::FillLength>(size_spec().height)
            || std::holds_alternative<scene::PercentLength>(size_spec().height);
        const auto* tree = get_tree();
        const bool pre_layout_measure = tree == nullptr || !tree->layout_pass_active();
        if (pre_layout_measure && !std::isfinite(constraints.max_height) && parent_sized_height) {
            return constraints.constrain(
                foundation::NanSize(measured_width, constraints.min_height)
            );
        }
        const double content_height =
            static_cast<double>(row_count()) * static_cast<double>(row_height_);
        if (!std::isfinite(measured_width) || measured_width < 0.0F
            || !std::isfinite(content_height) || content_height < 0.0
            || content_height > static_cast<double>(std::numeric_limits<float>::max()))
        {
            throw std::invalid_argument(
                "ListView content extent must fit finite layout coordinates"
            );
        }
        return constraints.constrain(
            foundation::NanSize(measured_width, static_cast<float>(content_height))
        );
    }

    auto ListView::on_layout() -> void {
        const auto math =
            make_uniform_row_window(row_height_, std::max(0.0F, height()), row_count());
        // 首布局前挂起的滚动目标在这里按真实视口高度落位。
        if (pending_scroll_row_.has_value()) {
            if (const auto target = math.reveal_offset(*pending_scroll_row_, scroll_offset_)) {
                scroll_offset_ = *target;
            }
            pending_scroll_row_.reset();
        }
        scroll_offset_ = clamped_offset(scroll_offset_);
        const auto window = math.visible_window(scroll_offset_);
        const bool window_changed = window.first != visible_first_ || window.end != visible_end_;
        window_position();
        if (window_changed) {
            // 布局遍历期不能增删节点；post_layout 物化后由第二次布局落位。
            schedule_window_sync();
        }
    }

    auto ListView::on_input_capture(scene::InputEvent& event) -> bool {
        if (disabled_ || !scrollbar_) {
            return false;
        }
        const auto& manager = ui_.theme_manager();
        return scrollbar_->handle_capture_input(
            *this,
            event,
            scrollbar_spec(),
            *manager.design_system_shared(),
            manager.appearance(),
            [this](const foundation::NanPoint next) { set_scroll_offset(next.get_y()); }
        );
    }

    auto ListView::on_input(scene::InputEvent& event) -> bool {
        const auto keep_alive = weak_from_this().lock();
        if (event.type() == scene::EventType::focus_enter
            || event.type() == scene::EventType::focus_leave)
        {
            mark_dirty(scene::DirtyFlags::semantics);
            refresh_item_states();
            return false;
        }
        if (event.type() == scene::EventType::mouse_leave) {
            set_hovered_row(std::nullopt);
            return false;
        }
        if (disabled_) {
            return false;
        }
        if (event.type() == scene::EventType::mouse_move) {
            auto& mouse = static_cast<scene::MouseMoveEvent&>(event);
            set_hovered_row(row_at(to_local(mouse.screen_pos())));
            return false;
        }
        if (event.type() == scene::EventType::mouse_button) {
            auto& mouse = static_cast<scene::MouseButtonEvent&>(event);
            if (mouse.button() != scene::MouseButtonEvent::Button::left || !mouse.is_pressed()) {
                return false;
            }
            const auto row = row_at(to_local(mouse.screen_pos()));
            if (!row.has_value()) {
                return false;
            }
            if (auto* tree = get_tree()) {
                tree->set_focus(this);
            }
            if (disabled_ || pending_reset_) {
                return false;
            }
            const auto found = row_index_.find(*row);
            if (found == row_index_.end()) {
                return false;
            }
            current_row_ = *row;
            scroll_to_row(found->second);
            const auto mods = mouse.modifiers();
            if (mods.shift) {
                const auto anchor = selection_.anchor().value_or(*row);
                (void)selection_.select_range(ordered_rows_, anchor, *row);
            }
            else if (mods.ctrl && selection_.mode() != SelectionMode::single) {
                (void)selection_.toggle(*row);
            }
            else {
                // 普通点击 = 独占选中：multiple 模式下也清掉其它行。
                (void)selection_.select_range(ordered_rows_, *row, *row);
            }
            refresh_item_states();
            event.accept();
            return true;
        }
        if (event.type() == scene::EventType::mouse_wheel) {
            auto& wheel = static_cast<scene::MouseWheelEvent&>(event);
            const float dy = -wheel.delta().get_y() * wheel_step_;
            if (scrollbar_) {
                const auto& manager = ui_.theme_manager();
                const bool consumed = scrollbar_->apply_wheel_delta(
                    *this,
                    foundation::NanPoint(0.0F, scroll_offset_),
                    foundation::NanPoint(0.0F, maximum_scroll_offset()),
                    foundation::NanPoint(0.0F, dy),
                    scroll_behavior_,
                    *manager.design_system_shared(),
                    manager.appearance(),
                    [this](const foundation::NanPoint next) {
                        apply_scroll_offset_internal(next.get_y());
                    }
                );
                if (!consumed) {
                    return false;
                }
                set_hovered_row(row_at(to_local(wheel.screen_pos())));
                event.accept();
                return true;
            }
            const float before = scroll_offset_;
            set_scroll_offset(scroll_offset_ + dy);
            if (scroll_offset_ == before) {
                return false;
            }
            set_hovered_row(row_at(to_local(wheel.screen_pos())));
            event.accept();
            return true;
        }
        if (event.type() == scene::EventType::key) {
            auto& key = static_cast<scene::KeyEvent&>(event);
            if (!handle_key(key)) {
                return false;
            }
            event.accept();
            return true;
        }
        return false;
    }

    void ListView::on_process(const float dt) {
        if (!scrollbar_) {
            return;
        }
        const auto& manager = ui_.theme_manager();
        scrollbar_->tick(
            *this,
            dt,
            scrollbar_spec(),
            *manager.design_system_shared(),
            manager.appearance(),
            [this](const foundation::NanPoint next) { apply_scroll_offset_internal(next.get_y()); }
        );
    }

    void ListView::on_draw_overlay(render::DrawContext& ctx) {
        if (!scrollbar_) {
            return;
        }
        const auto& manager = ui_.theme_manager();
        scrollbar_
            ->paint(ctx, scrollbar_spec(), *manager.design_system_shared(), manager.appearance());
    }

    void ListView::on_enter_tree() {
        scene::NanControl::on_enter_tree();
        if (scrollbar_) {
            scrollbar_->set_reduced_motion(ui_.theme_manager().reduced_motion(), this);
        }
        subscribe_model();
    }

    void ListView::on_ready() {
        scene::NanControl::on_ready();
        rebuild_all();
    }

    void ListView::on_exit_tree() {
        unsubscribe_model();
        pending_scheduled_ = false;
        pending_reset_ = false;
        pending_ranges_.clear();
        pending_window_sync_ = false;
        hovered_row_.reset();
        if (scrollbar_) {
            scrollbar_->reset(this);
        }
        if (host_) {
            host_->release_scopes();
        }
        scene::NanControl::on_exit_tree();
    }

    void ListView::on_theme_changed(const theme::ThemeManager& manager) {
        if (scrollbar_) {
            scrollbar_->set_reduced_motion(manager.reduced_motion(), this);
        }
        // 作者 delegate 通过新的 ItemState.theme_revision 感知主题变化；控件自身的主题
        // 由场景树传播更新。
        refresh_item_states();
        mark_paint_dirty();
        mark_layout_dirty();
    }

    void ListView::on_theme_motion_changed(const theme::ThemeManager& manager) {
        if (scrollbar_) {
            scrollbar_->set_reduced_motion(manager.reduced_motion(), this);
        }
    }

    void ListView::on_theme_context_removed() {
        if (scrollbar_) {
            scrollbar_->set_reduced_motion(false, this);
        }
    }

    auto ListView::visible_window_empty() const noexcept -> bool {
        return visible_first_ >= visible_end_;
    }
} // namespace nandina::widget
