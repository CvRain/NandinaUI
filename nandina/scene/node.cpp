//
// Created by cvrain on 2026/6/30.
//

#include "node.hpp"
#include "../render/draw_context.hpp"
#include "../theme/theme_manager.hpp"
#include "animation_host.hpp"
#include "control.hpp"
#include "node2d.hpp"
#include "scene_tree.hpp"
#include "text_input_service.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace nandina::scene
{

    namespace
    {
        std::atomic<semantics::SemanticsId> next_semantics_id {1};

        /// 诊断用：把节点地址渲染成短字符串（nullptr 显示为 "-"）。
        [[nodiscard]] auto node_id(const NanNode* node) -> std::string {
            if (node == nullptr) {
                return "-";
            }
            return std::to_string(reinterpret_cast<std::uintptr_t>(node));
        }
    } // namespace

    NanNode::NanNode(): semantics_id_(next_semantics_id.fetch_add(1, std::memory_order_relaxed)) {}

    NanNode::~NanNode() {
        // Remove from tree before destruction (calls on_exit_tree on children).
        if (tree_) {
            _propagate_exit_tree();
        }
        // Children are automatically destroyed by unique_ptr.
    }

    auto NanNode::parent() const -> NanNode* {
        return parent_.lock().get();
    }

    auto NanNode::child_count() const -> size_t {
        return children_.size();
    }

    auto NanNode::get_child(const size_t index) const -> NanNode* {
        if (index < children_.size()) {
            return children_[index].get();
        }
        return nullptr;
    }

    auto NanNode::is_ancestor_of(const NanNode& other) const -> bool {
        for (auto* p = other.parent(); p != nullptr; p = p->parent()) {
            if (p == this) {
                return true;
            }
        }
        return false;
    }

    auto NanNode::is_inside_tree() const -> bool {
        return tree_ != nullptr;
    }

    auto NanNode::get_tree() const -> NanSceneTree* {
        return tree_;
    }

    void NanNode::set_style_context(theme::StyleContext context) {
        style_context_ = std::move(context);
        const auto* inherited = parent() != nullptr ? &parent()->resolved_style_context_ : nullptr;
        _resolve_style_context(inherited);
    }

    void NanNode::clear_style_context() {
        set_style_context({});
    }

    auto NanNode::style_context() const -> const theme::StyleContext& {
        return style_context_;
    }

    auto NanNode::resolved_style_context() const -> const theme::ResolvedStyleContext& {
        return resolved_style_context_;
    }

    auto NanNode::add_child(std::shared_ptr<NanNode> child) -> NanNode& {
        return insert_child(npos, std::move(child));
    }

    auto NanNode::insert_child(const std::size_t index, std::shared_ptr<NanNode> child)
        -> NanNode& {
        if (!child) {
            throw std::runtime_error("NanNode::insert_child: child is null");
        }
        // 报错带上两侧节点的 name（可能为空）与地址，并直接给出出路。历史上这条
        // 消息只有一句话，拖拽换父场景下定位成本很高。
        if (!child->parent_.expired()) {
            const auto* owner = child->parent();
            throw std::logic_error(
                std::string("NanNode::insert_child: child already has a parent (child='")
                + std::string(child->name()) + "' @" + node_id(child.get()) + ", parent='"
                + (owner != nullptr ? std::string(owner->name()) : std::string()) + "' @"
                + node_id(owner) + "); detach it first or call reparent()"
            );
        }
        if (child->tree_ != nullptr) {
            throw std::logic_error(
                std::string("NanNode::insert_child: child is already in a tree (child='")
                + std::string(child->name()) + "' @" + node_id(child.get())
                + "); detach it from its current tree first"
            );
        }

        const auto* parent_2d = as_node2d();
        const auto* child_2d = child->as_node2d();
        if ((parent_2d != nullptr) != (child_2d != nullptr)) {
            throw std::runtime_error(
                "NanNode::insert_child: cannot mix NanNode and NanNode2D on the same edge"
            );
        }
        if (!accepts_child(*child)) {
            throw std::runtime_error("NanNode::insert_child: parent rejects this child type");
        }
        if (const auto* control = child->as_control()) {
            control->validate_anchor_parent(*this);
        }

        if (tree_ != nullptr && tree_->defers_tree_mutation()) {
            auto* raw = child.get();
            auto parent = shared_from_this();
            tree_->defer_tree_mutation(
                [parent = std::move(parent), index, child = std::move(child)]() mutable {
                    parent->insert_child(index, std::move(child));
                }
            );
            return *raw;
        }

        child->parent_ = weak_from_this();
        if (auto* spatial = child->as_node2d()) {
            spatial->mark_dirty(DirtyFlags::transform | DirtyFlags::paint);
        }
        auto* raw = child.get();
        children_.insert(
            children_.begin() + static_cast<std::ptrdiff_t>(std::min(index, children_.size())),
            std::move(child)
        );

        raw->_resolve_style_context(&resolved_style_context_);

        // If this node is already in a tree, propagate enter_tree to the new subtree.
        if (tree_) {
            raw->_propagate_enter_tree(tree_);
            raw->_propagate_ready();
        }

        if (auto* control = as_control(); control != nullptr) {
            control->mark_layout_dirty();
        }
        mark_paint_dirty();
        mark_semantics_dirty();

        return *raw;
    }

    auto NanNode::reparent(const std::shared_ptr<NanNode>& child, const std::size_t index)
        -> NanNode& {
        reparent_deferred_ = false;
        if (!child) {
            throw std::runtime_error("NanNode::reparent: child is null");
        }
        if (child.get() == this) {
            throw std::logic_error("NanNode::reparent: a node cannot be its own parent");
        }
        // 防护：把祖先挂到自己下面会形成环，遍历会无限递归。
        if (child->is_ancestor_of(*this)) {
            throw std::logic_error(
                std::string("NanNode::reparent: would create a cycle (child='")
                + std::string(child->name()) + "' is an ancestor of '" + std::string(name()) + "')"
            );
        }

        // Validate the new edge before detaching from the old parent. Without this
        // preflight a rejected NanNode/NanNode2D edge (or a custom accepts_child()
        // failure) would leave the node detached after insert_child() throws.
        if (child->parent() != this) {
            const auto* parent_2d = as_node2d();
            const auto* child_2d = child->as_node2d();
            if ((parent_2d != nullptr) != (child_2d != nullptr)) {
                throw std::runtime_error(
                    "NanNode::reparent: cannot mix NanNode and NanNode2D on the same edge"
                );
            }
            if (!accepts_child(*child)) {
                throw std::runtime_error("NanNode::reparent: parent rejects this child type");
            }
        }

        // 树遍历期间：整体延后到本帧的安全提交点，避免改动兄弟数组。
        if (const auto* control = child->as_control()) {
            control->validate_anchor_parent(*this);
        }

        if (tree_ != nullptr && tree_->defers_tree_mutation()) {
            reparent_deferred_ = true;
            auto parent = shared_from_this();
            tree_->defer_tree_mutation([parent = std::move(parent), child, index]() mutable {
                parent->reparent(child, index);
            });
            return *this;
        }

        const auto target = index == npos ? children_.size() : index;

        // 同一父节点下重排：交给 move_child，不触发 exit/enter。
        if (child->parent() == this) {
            (void)move_child(*child, target);
            return *this;
        }

        // 先完整 detach：旧父节点负责生命周期与失效标记。
        if (auto* owner = child->parent(); owner != nullptr) {
            (void)owner->remove_child(*child);
        }
        insert_child(target, child);
        return *this;
    }

    auto NanNode::is_reparent_deferred() const noexcept -> bool {
        return reparent_deferred_;
    }

    auto NanNode::move_child(NanNode& child, const std::size_t index) -> bool {
        if (child.parent() != this) {
            return false;
        }
        if (tree_ != nullptr && tree_->defers_tree_mutation()) {
            auto parent = shared_from_this();
            auto target = child.weak_from_this();
            tree_->defer_tree_mutation([parent = std::move(parent), target, index] {
                if (auto current = target.lock();
                    current != nullptr && current->parent() == parent.get())
                {
                    (void)parent->move_child(*current, index);
                }
            });
            return true;
        }

        const auto current = std::ranges::find(children_, &child, &std::shared_ptr<NanNode>::get);
        if (current == children_.end()) {
            return false;
        }
        const auto old_index = static_cast<std::size_t>(std::distance(children_.begin(), current));
        const auto target_index = std::min(index, children_.size() - 1);
        if (old_index == target_index) {
            return true;
        }
        auto owned = std::move(*current);
        children_.erase(current);
        children_.insert(
            children_.begin() + static_cast<std::ptrdiff_t>(target_index),
            std::move(owned)
        );
        if (auto* control = as_control(); control != nullptr) {
            control->mark_layout_dirty();
        }
        mark_paint_dirty();
        mark_semantics_dirty();
        return true;
    }

    auto NanNode::detach_child(NanNode& child, const bool resolve_detached_style)
        -> std::shared_ptr<NanNode> {
        if (tree_ != nullptr && tree_->defers_tree_mutation()) {
            throw std::logic_error(
                "NanNode::remove_child cannot return ownership during tree traversal; "
                "use remove_and_delete or queue_delete"
            );
        }
        for (auto it = children_.begin(); it != children_.end(); ++it) {
            if (it->get() == &child) {
                // Exit callbacks may remove this parent or append siblings. Keep the
                // parent link for leave events, but unlink the slot before callbacks.
                auto keep_alive = weak_from_this().lock();
                auto result = std::move(*it);
                children_.erase(it);
                if (tree_) {
                    tree_->_release_subtree_input(child);
                    child._propagate_exit_tree();
                }
                child.parent_.reset();
                if (auto* spatial = child.as_node2d()) {
                    spatial->mark_dirty(DirtyFlags::transform | DirtyFlags::paint);
                }
                // 即将立即销毁的节点（remove_and_delete）跳过离树样式重算：否则整棵
                // 子树会逐个重解析 ResolvedStyleContext 并再回调一次
                // on_style_context_changed()。框架自身不设置 StyleContext；只有作者覆盖
                // 字体/字号时该回调才可能触发 Text 重整形。
                if (resolve_detached_style) {
                    child._resolve_style_context(nullptr);
                }
                if (auto* control = as_control(); control != nullptr) {
                    control->mark_layout_dirty();
                }
                mark_paint_dirty();
                mark_semantics_dirty();
                return result;
            }
        }
        return nullptr;
    }

    auto NanNode::remove_child(NanNode& child) -> std::shared_ptr<NanNode> {
        return detach_child(child, true);
    }

    auto NanNode::replace_child(NanNode* current, std::shared_ptr<NanNode> replacement)
        -> NanNode& {
        if (!replacement) {
            throw std::runtime_error("NanNode::replace_child: replacement is null");
        }
        if (current == replacement.get()) {
            return *replacement;
        }
        if (tree_ != nullptr && tree_->defers_tree_mutation()) {
            auto* raw = replacement.get();
            auto parent = shared_from_this();
            auto current_weak =
                current != nullptr ? current->weak_from_this() : std::weak_ptr<NanNode> {};
            tree_->defer_tree_mutation([parent = std::move(parent),
                                        current_weak,
                                        replacement = std::move(replacement)]() mutable {
                auto current_shared = current_weak.lock();
                auto* attached =
                    current_shared != nullptr && current_shared->parent() == parent.get()
                    ? current_shared.get()
                    : nullptr;
                parent->replace_child(attached, std::move(replacement));
            });
            return *raw;
        }
        if (current != nullptr && current->parent() == this) {
            remove_and_delete(*current);
        }
        return add_child(std::move(replacement));
    }

    void NanNode::remove_and_delete(NanNode& child) {
        if (tree_ != nullptr && tree_->defers_tree_mutation()) {
            auto parent = shared_from_this();
            auto target = child.shared_from_this();
            tree_->defer_tree_mutation([parent = std::move(parent), target = std::move(target)] {
                if (target->parent() == parent.get()) {
                    parent->remove_and_delete(*target);
                }
            });
            return;
        }
        (void)detach_child(child, false); // shared_ptr goes out of scope, child is destroyed.
    }

    auto NanNode::name() const -> std::string_view {
        return name_;
    }

    void NanNode::set_name(std::string name) {
        name_ = std::move(name);
    }

    auto NanNode::semantics_id() const noexcept -> semantics::SemanticsId {
        return semantics_id_;
    }

    void NanNode::set_semantics_composition(const semantics::Composition composition) {
        if (semantics_composition_ == composition) {
            return;
        }
        semantics_composition_ = composition;
        mark_semantics_dirty();
    }

    auto NanNode::semantics_composition() const noexcept -> semantics::Composition {
        return semantics_composition_;
    }

    void NanNode::set_semantics_override(semantics::Properties properties) {
        semantics_override_ = std::move(properties);
        mark_semantics_dirty();
    }

    void NanNode::clear_semantics_override() {
        if (!semantics_override_) {
            return;
        }
        semantics_override_.reset();
        mark_semantics_dirty();
    }

    auto NanNode::resolved_semantics_properties() const -> semantics::Properties {
        return semantics_override_.value_or(semantics_properties());
    }

    void NanNode::mark_semantics_dirty() {
        if (tree_ != nullptr) {
            tree_->mark_semantics_dirty();
        }
    }

    auto NanNode::local_opacity() const -> float {
        return 1.0F;
    }

    void NanNode::mark_paint_dirty() {
        if (tree_ != nullptr) {
            tree_->mark_paint_dirty();
        }
        for (auto* node = this; node != nullptr; node = node->parent()) {
            if (auto* control = node->as_control(); control != nullptr) {
                control->mark_dirty(DirtyFlags::paint);
                return;
            }
        }
    }

    void NanNode::request_next_frame() noexcept {
        if (tree_ != nullptr) {
            tree_->request_next_frame();
        }
    }

    void NanNode::request_wakeup_after_ms(const int delay_ms) noexcept {
        if (tree_ != nullptr) {
            tree_->request_wakeup_after_ms(delay_ms);
        }
    }

    void NanNode::on_enter_tree() {}
    void NanNode::on_ready() {}
    void NanNode::on_exit_tree() {}

    auto NanNode::on_input(InputEvent& /*event*/) -> bool {
        return false;
    }

    auto NanNode::on_input_capture(InputEvent& /*event*/) -> bool {
        return false;
    }

    void NanNode::on_process(float /*dt*/) {}
    void NanNode::physics_step(float /*dt*/) {}
    void NanNode::on_draw(render::DrawContext& /*ctx*/) {}

    void NanNode::on_draw_overlay(render::DrawContext& /*ctx*/) {}

    auto NanNode::z_index_hint() const -> int {
        return 0;
    }

    auto NanNode::subtree_z_index_hint() const -> int {
        int max_z = z_index_hint();
        for (const auto& child: children_) {
            max_z = std::max(max_z, child->subtree_z_index_hint());
        }
        return max_z;
    }

    auto NanNode::is_focusable() const -> bool {
        return false;
    }

    auto NanNode::focus_delegate() const -> NanNode2D* {
        return nullptr;
    }

    auto NanNode::focus_hint_requirement() const -> FocusHintRequirement {
        return FocusHintRequirement::context_dependent;
    }

    void NanNode::notify_text_input_config_changed() {
        if (tree_ != nullptr && tree_->focused_node() == this) {
            // The platform consumes purpose and multiline only at session start.
            tree_->_sync_text_input_session(TextInputEndReason::target_invalid, true);
        }
    }

    auto NanNode::text_input_target() -> ITextInputTarget* {
        return nullptr;
    }

    auto NanNode::text_input_caret_rect() -> foundation::NanRect {
        auto* target = text_input_target();
        return target != nullptr ? target->text_input_caret_area() : foundation::NanRect::empty();
    }

    auto NanNode::is_visible_in_tree() const -> bool {
        auto* p = parent();
        return p == nullptr || p->is_visible_in_tree();
    }

    void NanNode::apply_default_text_pipeline(const text::TextPipeline& /*pipeline*/) {}

    void NanNode::apply_font_context(text::FontContext& /*context*/) {}

    void NanNode::apply_texture_cache(render::TextureCache& /*cache*/) {}

    void NanNode::on_style_context_changed(
        const theme::ResolvedStyleContext& /*context*/
    ) {}

    void NanNode::on_theme_changed(const theme::ThemeManager& /*manager*/) {}

    void NanNode::on_theme_motion_changed(const theme::ThemeManager& /*manager*/) {}

    void NanNode::on_theme_context_removed() {}

    auto NanNode::semantics_properties() const -> semantics::Properties {
        return {};
    }

    auto NanNode::on_semantics_action(const semantics::ActionRequest& /*request*/) -> bool {
        return false;
    }

    auto NanNode::is_tree_ready() const noexcept -> bool {
        if (tree_ == nullptr) {
            return false;
        }
        for (auto* node = this; node != nullptr; node = node->parent()) {
            if (node->ready_state_ != ReadyState::ready) {
                return false;
            }
        }
        return true;
    }

    void NanNode::_set_tree(NanSceneTree* tree) {
        tree_ = tree;
    }

    void NanNode::_propagate_enter_tree(NanSceneTree* tree) {
        // Idempotent: if a user calls add_child() from inside on_enter_tree(),
        // add_child already propagated enter_tree into the new subtree (because
        // tree_ was set). The parent's own children loop must not enter it again.
        if (tree_ == tree) {
            return;
        }
        // 子类可以在构造函数中组装子树；此时父节点尚未由 shared_ptr 持有，
        // insert_child() 无法取得有效 weak_from_this()。挂树前统一补全父链，
        // 保证全局变换、命中测试和输入冒泡看到真实层级。
        const auto self = weak_from_this();
        for (auto& child: children_) {
            child->parent_ = self;
        }
        tree_ = tree;
        // 只解析本节点自身上下文：下方循环已按自顶向下顺序遍历所有子节点，
        // 若这里整棵子树递归解析会退化成 O(depth * N)。
        const auto* inherited = parent() != nullptr ? &parent()->resolved_style_context_ : nullptr;
        (void)_apply_style_context(inherited);
        if (const auto* pipeline = tree->default_text_pipeline(); pipeline != nullptr) {
            apply_default_text_pipeline(*pipeline);
        }
        if (auto* context = tree->font_context(); context != nullptr) {
            apply_font_context(*context);
        }
        if (auto* cache = tree->texture_cache(); cache != nullptr) {
            apply_texture_cache(*cache);
        }
        if (const auto* manager = tree->theme_manager(); manager != nullptr) {
            on_theme_changed(*manager);
        }
        on_enter_tree();
        for (auto& child: children_) {
            child->_propagate_enter_tree(tree);
        }
    }

    void NanNode::_propagate_ready() {
        // Children first (bottom-up).
        for (auto& child: children_) {
            child->_propagate_ready();
        }
        // Idempotent: a node added during on_enter_tree() is readied immediately by
        // add_child; the later top-level ready sweep must not fire on_ready twice.
        if (ready_state_ == ReadyState::pending) {
            ready_state_ = ReadyState::notifying;
            on_ready();
            // A callback can detach the node synchronously.
            if (ready_state_ == ReadyState::notifying) {
                ready_state_ = ReadyState::ready;
            }
        }
    }

    void NanNode::_propagate_exit_tree() {
        ready_state_ = ReadyState::exiting;
        if (tree_ != nullptr) {
            tree_->animation_host().cancel_owner(*this);
        }
        on_exit_tree();
        on_theme_context_removed();
        // Snapshot children before walking so sibling removal/insertion in on_exit_tree()
        // cannot invalidate iteration over children_.
        const auto snapshot = children_;
        for (const auto& child: snapshot) {
            if (child != nullptr && child->tree_ != nullptr) {
                child->_propagate_exit_tree();
            }
        }
        tree_ = nullptr;
        ready_state_ = ReadyState::pending;
    }

    void NanNode::_propagate_process(const float dt) {
        on_process(dt);
        for (auto& child: children_) {
            child->_propagate_process(dt);
        }
    }

    void NanNode::_propagate_physics(const float dt) {
        physics_step(dt);
        for (auto& child: children_) {
            child->_propagate_physics(dt);
        }
    }

    auto NanNode::_apply_style_context(const theme::ResolvedStyleContext* inherited) -> bool {
        const auto next = theme::resolve_style_context(style_context_, inherited);
        if (next == resolved_style_context_) {
            return false;
        }
        resolved_style_context_ = next;
        on_style_context_changed(resolved_style_context_);
        return true;
    }

    void NanNode::_resolve_style_context(const theme::ResolvedStyleContext* inherited) {
        if (!_apply_style_context(inherited)) {
            return;
        }
        // 值未变时整棵子树都不需要重算：子节点的解析结果是
        // (自身 StyleContext, 本节点已解析值) 的纯函数，本节点值不变即结果不变。
        for (auto& child: children_) {
            child->_resolve_style_context(&resolved_style_context_);
        }
    }

    void NanNode::_propagate_theme_changed(const theme::ThemeManager& manager) {
        on_theme_changed(manager);
        for (auto& child: children_) {
            child->_propagate_theme_changed(manager);
        }
    }

    void NanNode::_propagate_theme_motion_changed(const theme::ThemeManager& manager) {
        on_theme_motion_changed(manager);
        // Snapshot children before walking so callbacks (e.g. Popover finish_close) that detach
        // overlays or siblings cannot invalidate iteration over children_.
        const auto snapshot = children_;
        for (const auto& child: snapshot) {
            if (child != nullptr && child->tree_ != nullptr) {
                child->_propagate_theme_motion_changed(manager);
            }
        }
    }

    void NanNode::_propagate_theme_context_removed() {
        on_theme_context_removed();
        for (auto& child: children_) {
            child->_propagate_theme_context_removed();
        }
    }

    auto NanNode::_push_draw_transform(render::DrawContext& /*ctx*/) -> foundation::NanTransform2D {
        // Base node has no spatial transform; leave ctx.world unchanged.
        // NanNode2D overrides this to compose its local transform onto the parent.
        return {};
    }

    void NanNode::_pop_draw_transform(
        render::DrawContext& /*ctx*/,
        const foundation::NanTransform2D& /*saved*/
    ) {}

    auto NanNode::_push_child_clip(render::DrawContext& /*ctx*/) -> render::ClipStack::Guard {
        return {nullptr, false};
    }

    void NanNode::_propagate_draw(render::DrawContext& ctx) {
        if (!is_visible_in_tree()) {
            return; // Whole subtree skipped (visibility is a subtree property).
        }

        // Update world transform for this node (virtual: no RTTI in traversal).
        const auto saved_world = _push_draw_transform(ctx);
        const float saved_opacity = ctx.opacity_;
        ctx.opacity_ *= local_opacity();

        on_draw(ctx);

        {
            auto child_clip = _push_child_clip(ctx);

            if (!children_.empty()) {
                // z-order: stable_sort keeps insertion order among equal z (unchanged).
                std::vector<size_t> indices(children_.size());
                for (size_t i = 0; i < children_.size(); ++i) {
                    indices[i] = i;
                }
                std::stable_sort(indices.begin(), indices.end(), [this](size_t a, size_t b) {
                    return children_[a]->subtree_z_index_hint()
                        < children_[b]->subtree_z_index_hint();
                });

                for (size_t idx: indices) {
                    children_[idx]->_propagate_draw(ctx);
                }
            }
        }

        on_draw_overlay(ctx);

        ctx.opacity_ = saved_opacity;
        _pop_draw_transform(ctx, saved_world);
    }

} // namespace nandina::scene
