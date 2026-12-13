#include "item_host.hpp"

#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace nandina::widget
{
    class ItemHost::SemanticSlot final: public scene::NanControl {
    public:
        explicit SemanticSlot(ItemSemantics semantics): semantics_(std::move(semantics)) {}

        void set_semantics(ItemSemantics next) {
            const bool changed = semantics_.role != next.role
                || semantics_.selected != next.selected || semantics_.expanded != next.expanded
                || semantics_.focused != next.focused || semantics_.disabled != next.disabled
                || semantics_.actions != next.actions || semantics_.collection != next.collection;
            semantics_ = std::move(next);
            if (changed) {
                mark_dirty(scene::DirtyFlags::semantics);
            }
        }

        void clear_action() noexcept {
            semantics_.on_action = {};
        }

        [[nodiscard]] auto contains_point(foundation::NanPoint) const -> bool override {
            return false;
        }

        [[nodiscard]] auto semantics_properties() const -> semantics::Properties override {
            return {
                .role = semantics_.role,
                .state =
                    {
                        .focusable = false,
                        .focused = semantics_.focused,
                        .disabled = semantics_.disabled,
                        .selected = semantics_.selected,
                        .expanded = semantics_.expanded,
                    },
                .actions = semantics_.actions,
                .collection = semantics_.collection,
            };
        }

        auto on_semantics_action(const semantics::ActionRequest& request) -> bool override {
            auto handler = semantics_.on_action;
            return handler ? handler(request) : false;
        }

    protected:
        void on_layout() override {
            // Owning ListView/TreeView positions the delegate child explicitly.
        }

    private:
        ItemSemantics semantics_;
    };

    auto ItemHost::Entry::mounted_child() const -> scene::NanControl* {
        return slot ? static_cast<scene::NanControl*>(slot.get()) : node.get();
    }

    ItemHost::ItemHost(const widget::BuildContext& ui): ui_(ui) {
        set_overflow(scene::ControlOverflow::clip);
    }

    auto ItemHost::binding_for(const ItemRequest& request) -> ItemBinding {
        if (request.model == nullptr) {
            throw std::invalid_argument("ItemHost request has no model");
        }
        return ItemBinding {
            .model = *request.model,
            .model_row = request.model_row,
            .display_index = request.display_index,
            .row = request.row,
            .column = request.column,
            .state = request.state,
        };
    }

    auto ItemHost::require_delegate(const ItemRequest& request)
        -> const std::shared_ptr<IItemDelegate>& {
        if (!request.delegate) {
            throw std::invalid_argument("ItemHost request has no delegate");
        }
        return request.delegate;
    }

    void ItemHost::set_items(const std::vector<ItemRequest>& items) {
        // 先把请求整体校验完，避免后一项非法时前面的 create/update 已经产生副作用。
        std::unordered_set<CellId> request_ids;
        request_ids.reserve(items.size());
        for (const auto& request: items) {
            if (!request_ids.insert(request.id).second) {
                throw std::invalid_argument("ItemHost item ids must be unique");
            }
            (void)require_delegate(request);
            (void)binding_for(request);
        }

        const bool recreate_all = scopes_released_;
        std::vector<bool> reused(entries_.size(), false);
        std::vector<std::size_t> existing(items.size(), entries_.size());
        std::vector<std::unique_ptr<Entry>> created(items.size());
        std::unordered_set<const scene::NanControl*> created_nodes;
        created_nodes.reserve(items.size());
        std::unordered_map<CellId, std::size_t> next_index;
        next_index.reserve(items.size());
        for (std::size_t item = 0; item < items.size(); ++item) {
            next_index.emplace(items[item].id, item);
        }

        // 先创建缺失项（create/update 都成功后才提交），已有项只做 update。退出树后
        // 所有旧 scope 已清空；即使 CellId 和 delegate 都未变，也必须完整重建才能恢复
        // create_item() 安装的 effect/subscription。
        for (std::size_t item = 0; item < items.size(); ++item) {
            const auto& request = items[item];
            const auto found = index_.find(request.id);
            const bool slot_matches = found != index_.end()
                && ((entries_[found->second].slot != nullptr) == request.semantics.has_value());
            if (!recreate_all && found != index_.end() && slot_matches
                && entries_[found->second].delegate == request.delegate)
            {
                reused[found->second] = true;
                existing[item] = found->second;
                continue;
            }
            const auto& delegate = request.delegate;
            auto scope = std::make_unique<reactive::ReactiveScope>(ui_.graph());
            auto node = delegate->create_item(ui_.with_scope(*scope), binding_for(request));
            if (!node) {
                throw std::runtime_error("Item delegate create_item returned null");
            }
            if (node.get() == this || node->parent() != nullptr || node->is_inside_tree()
                || node->is_ancestor_of(*this) || !created_nodes.insert(node.get()).second)
            {
                throw std::logic_error(
                    "Item delegate create_item must return a unique detached control"
                );
            }
            delegate->update_item(*node, binding_for(request));
            std::shared_ptr<SemanticSlot> slot;
            if (request.semantics.has_value()) {
                slot = std::make_shared<SemanticSlot>(*request.semantics);
                slot->add_child(node);
            }
            created[item] = std::make_unique<Entry>(Entry {
                .id = request.id,
                .node = std::move(node),
                .slot = std::move(slot),
                .delegate = delegate,
                .scope = std::move(scope),
            });
        }

        // 已有项 update：失败时 entries_ 尚未改动，索引/所有权仍一致。
        for (std::size_t item = 0; item < items.size(); ++item) {
            if (existing[item] == entries_.size()) {
                continue;
            }
            const auto& request = items[item];
            const auto& delegate = request.delegate;
            auto& entry = entries_[existing[item]];
            delegate->update_item(*entry.node, binding_for(request));
            if (entry.slot && request.semantics.has_value()) {
                entry.slot->set_semantics(*request.semantics);
            }
        }

        std::vector<Entry> next;
        next.reserve(items.size());
        for (std::size_t item = 0; item < items.size(); ++item) {
            if (existing[item] != entries_.size()) {
                next.push_back(std::move(entries_[existing[item]]));
            }
            else {
                next.push_back(std::move(*created[item]));
            }
        }

        for (auto& entry: next) {
            auto* child = entry.mounted_child();
            if (child->parent() != this) {
                if (entry.slot) {
                    add_child(entry.slot);
                }
                else {
                    add_child(entry.node);
                }
            }
        }
        for (std::size_t index = 0; index < entries_.size(); ++index) {
            if (reused[index]) {
                continue;
            }
            if (entries_[index].slot) {
                entries_[index].slot->clear_action();
            }
            if (auto* child = entries_[index].mounted_child();
                child != nullptr && child->parent() == this)
            {
                // 遍历期也可能是 set_items 的调用点，remove_and_delete 会安全延迟。
                remove_and_delete(*child);
            }
            entries_[index].scope->clear();
        }
        // 保持子项顺序与显示顺序一致：新增项由 add_child 按顺序追加在尾部，随后按目标下标
        // 逆序调用 move_child 将复用项落位到准确位置（含延迟提交场景，数学上保证任意复用/插入
        // 组合最终顺序严格等于 next）。
        const bool deferred = get_tree() != nullptr && get_tree()->defers_tree_mutation();
        for (std::size_t index = next.size(); index-- > 0;) {
            if (auto* child = next[index].mounted_child(); child != nullptr
                && child->parent() == this
                && (deferred || index >= child_count() || get_child(index) != child))
            {
                (void)move_child(*child, index);
            }
        }

        entries_ = std::move(next);
        index_ = std::move(next_index);
        scopes_released_ = false;
        mark_layout_dirty();
    }

    void ItemHost::update_items(const std::vector<ItemRequest>& items) {
        for (const auto& request: items) {
            if (const auto found = index_.find(request.id);
                found != index_.end() && entries_[found->second].delegate == request.delegate)
            {
                auto& entry = entries_[found->second];
                const auto& delegate = request.delegate;
                delegate->update_item(*entry.node, binding_for(request));
                if (entry.slot && request.semantics.has_value()) {
                    entry.slot->set_semantics(*request.semantics);
                }
            }
        }
    }

    void ItemHost::reset_items() {
        for (auto& entry: entries_) {
            if (entry.slot) {
                entry.slot->clear_action();
            }
            if (auto* child = entry.mounted_child(); child != nullptr && child->parent() == this) {
                remove_and_delete(*child);
            }
            if (entry.scope) {
                entry.scope->clear();
            }
        }
        entries_.clear();
        index_.clear();
        scopes_released_ = false;
        mark_layout_dirty();
    }

    void ItemHost::release_scopes() {
        for (auto& entry: entries_) {
            if (entry.scope) {
                entry.scope->clear();
            }
        }
        scopes_released_ = true;
    }

    void ItemHost::on_layout() {
        // DataTable measures and positions each delegate control with its final column width.
    }

    auto ItemHost::node_for(const CellId& id) const -> scene::NanControl* {
        const auto found = index_.find(id);
        return found == index_.end() ? nullptr : entries_[found->second].node.get();
    }

    auto ItemHost::slot_for(const CellId& id) const -> scene::NanControl* {
        const auto found = index_.find(id);
        return found == index_.end() ? nullptr : entries_[found->second].slot.get();
    }

    auto ItemHost::item_count() const noexcept -> std::size_t {
        return entries_.size();
    }

    void ItemHost::on_exit_tree() {
        release_scopes();
        scene::NanControl::on_exit_tree();
    }
} // namespace nandina::widget
