//
// Created by cvrain on 2026/6/30.
//

#include "scene_tree.hpp"
#include "../render/draw_context.hpp"
#include "animation_host.hpp"
#include "canvas_layer.hpp"
#include "control.hpp"

#include <algorithm>
#include <iterator>
#include <numeric>

namespace nandina::scene
{
    namespace
    {
        /// Keys that establish a keyboard/navigation intent per the D1 event-mapping table.
        /// Passive keys (bare modifiers, unrecognized keys) and editing keys do not switch
        /// modality; text editing targets already require a visible hint.
        [[nodiscard]] auto is_meaningful_keyboard_key(const foundation::LogicalKey key) -> bool {
            switch (key) {
                case foundation::LogicalKey::tab:
                case foundation::LogicalKey::left:
                case foundation::LogicalKey::right:
                case foundation::LogicalKey::up:
                case foundation::LogicalKey::down:
                case foundation::LogicalKey::home:
                case foundation::LogicalKey::end:
                case foundation::LogicalKey::page_up:
                case foundation::LogicalKey::page_down:
                case foundation::LogicalKey::enter:
                case foundation::LogicalKey::space:
                case foundation::LogicalKey::escape:
                    return true;
                default:
                    return false;
            }
        }
    } // namespace

    namespace
    {

        [[nodiscard]] auto build_chain(NanNode* leaf) -> std::vector<NanNode*> {
            std::vector<NanNode*> chain;
            for (auto* node = leaf; node != nullptr; node = node->parent()) {
                chain.push_back(node);
            }
            return chain;
        }

        /// Produce a weak_ptr<NanNode2D> from a raw pointer to a tree-owned node.
        /// All nodes inside an active tree are owned by shared_ptr (root + children),
        /// so shared_from_this() is safe here; a null input yields an empty weak_ptr.
        [[nodiscard]] auto weak_2d(NanNode2D* node) -> std::weak_ptr<NanNode2D> {
            if (node == nullptr) {
                return {};
            }
            return std::static_pointer_cast<NanNode2D>(node->shared_from_this());
        }

        void append_text(std::string& target, const std::string& value) {
            if (value.empty() || target == value) {
                return;
            }
            if (!target.empty()) {
                target += ", ";
            }
            target += value;
        }

        void merge_state(semantics::State& target, const semantics::State& source) {
            target.focusable = target.focusable || source.focusable;
            target.focused = target.focused || source.focused;
            target.disabled = target.disabled || source.disabled;
            target.read_only = target.read_only || source.read_only;
            target.invalid = target.invalid || source.invalid;
            if (!target.checked && source.checked) {
                target.checked = source.checked;
            }
            target.mixed = target.mixed || source.mixed;
            if (!target.selected && source.selected) {
                target.selected = source.selected;
            }
            if (!target.expanded && source.expanded) {
                target.expanded = source.expanded;
            }
        }

        void merge_semantics_node(semantics::Node& target, const semantics::Node& source) {
            append_text(target.properties.label, source.properties.label);
            if (target.properties.value.empty()) {
                target.properties.value = source.properties.value;
            }
            append_text(target.properties.hint, source.properties.hint);
            target.properties.actions |= source.properties.actions;
            merge_state(target.properties.state, source.properties.state);
            if (!target.bounds.is_valid()) {
                target.bounds = source.bounds;
            }
            else if (source.bounds.is_valid()) {
                target.bounds = target.bounds.united(source.bounds);
            }
            for (const auto& child: source.children) {
                merge_semantics_node(target, child);
            }
        }

        void transform_semantics_node(
            semantics::Node& node,
            const foundation::NanTransform2D& transform
        ) {
            if (node.bounds.is_valid()) {
                node.bounds = render::world_bounds_from_local(transform, node.bounds);
            }
            for (auto& child: node.children) {
                transform_semantics_node(child, transform);
            }
        }

        [[nodiscard]] auto build_semantics_nodes(NanNode* source) -> std::vector<semantics::Node> {
            if (source == nullptr || !source->is_visible_in_tree()
                || source->semantics_composition() == semantics::Composition::hidden)
            {
                return {};
            }

            std::vector<semantics::Node> children;
            for (std::size_t i = 0; i < source->child_count(); ++i) {
                auto descendants = build_semantics_nodes(source->get_child(i));
                children.insert(
                    children.end(),
                    std::make_move_iterator(descendants.begin()),
                    std::make_move_iterator(descendants.end())
                );
            }

            auto properties = source->resolved_semantics_properties();
            const auto composition = source->semantics_composition();
            const bool exposed = properties.role != semantics::Role::none
                || composition == semantics::Composition::expose
                || composition == semantics::Composition::merge_descendants;
            if (!exposed) {
                return children;
            }
            if (properties.role == semantics::Role::none) {
                properties.role = semantics::Role::generic;
            }

            semantics::Node node {
                .id = source->semantics_id(),
                .properties = std::move(properties),
                .bounds = source->as_node2d() != nullptr ? source->as_node2d()->global_bounds()
                                                         : foundation::NanRect::empty(),
                .children = composition == semantics::Composition::merge_descendants
                    ? std::vector<semantics::Node> {}
                    : std::move(children),
            };
            if (composition == semantics::Composition::merge_descendants) {
                for (const auto& child: children) {
                    merge_semantics_node(node, child);
                }
            }
            return {std::move(node)};
        }

    } // namespace

    NanSceneTree::NanSceneTree(): animation_host_(std::make_unique<AnimationHost>(*this)) {}

    NanSceneTree::PhaseScope::PhaseScope(NanSceneTree& tree, const FramePhase phase):
        tree_(&tree),
        previous_(tree.phase_) {
        tree.phase_ = phase;
    }

    NanSceneTree::PhaseScope::~PhaseScope() {
        tree_->phase_ = previous_;
    }

    NanSceneTree::~NanSceneTree() {
        // The injected text input service may already be destroyed (the window normally
        // detaches it first, but tests/owners may not). Clear the session without calling
        // through the pointer; the remaining focus transition then has no session to end.
        text_input_service_ = nullptr;
        text_input_target_ = nullptr;
        text_input_target_node_.reset();
        text_input_session_ = {};
        clear_theme_manager();
        if (root_) {
            _release_subtree_input(*root_);
        }
        _flush_deletes();
        if (root_) {
            root_->_propagate_exit_tree();
        }
    }

    auto NanSceneTree::root() const -> NanNode2D* {
        return root_.get();
    }

    auto NanSceneTree::phase() const -> FramePhase {
        return phase_;
    }

    auto NanSceneTree::enter_phase(const FramePhase phase) -> PhaseScope {
        return PhaseScope {*this, phase};
    }

    void NanSceneTree::begin_phase(const FramePhase phase) {
        phase_ = phase;
    }

    void NanSceneTree::end_phase() {
        phase_ = FramePhase::idle;
    }

    auto NanSceneTree::defers_tree_mutation() const -> bool {
        // flush 期间不延迟：待执行的 mutation 若再入队，会在本次 flush 后再也不被处理。
        if (flushing_mutations_) {
            return false;
        }
        return phase_ == FramePhase::process || phase_ == FramePhase::animation
            || phase_ == FramePhase::layout || phase_ == FramePhase::post_layout
            || phase_ == FramePhase::paint;
    }

    void NanSceneTree::defer_tree_mutation(std::function<void()> mutation) {
        tree_mutations_.push_back(std::move(mutation));
    }

    void NanSceneTree::flush_tree_mutations() {
        auto pending = std::move(tree_mutations_);
        tree_mutations_.clear();
        // 执行期间关闭"延迟"：mutation 内部的 reparent / set_layout_root 等必须立即
        // 生效，否则会二次入队（而本次 flush 已经把队列取空）从而静默丢失。
        flushing_mutations_ = true;
        for (auto& mutation: pending) {
            mutation();
        }
        flushing_mutations_ = false;
        // 二次入队的残余（如果有）在这里补齐，保持一次 flush 收敛。
        if (!tree_mutations_.empty()) {
            flush_tree_mutations();
            return;
        }
        _sync_hover_after_tree_change();
    }

    void NanSceneTree::post_layout(std::function<void()> action) {
        post_layout_actions_.push_back(std::move(action));
    }

    auto NanSceneTree::flush_post_layout_actions() -> bool {
        if (post_layout_actions_.empty()) {
            return false;
        }
        auto pending = std::move(post_layout_actions_);
        post_layout_actions_.clear();
        for (auto& action: pending) {
            action();
        }
        return true;
    }

    auto NanSceneTree::set_root(std::shared_ptr<NanNode2D> root) -> void {
        // Detach root_ before callbacks run so reentrant set_root() cannot double-exit old_root.
        auto old_root = std::exchange(root_, nullptr);
        if (old_root) {
            _release_subtree_input(*old_root);
            old_root->_propagate_exit_tree();
        }
        if (root_) {
            auto reentrant_root = std::exchange(root_, nullptr);
            _release_subtree_input(*reentrant_root);
            reentrant_root->_propagate_exit_tree();
        }

        delete_queue_.clear();
        tree_mutations_.clear();
        post_layout_actions_.clear();
        root_ = std::move(root);

        if (root_) {
            root_->_propagate_enter_tree(this);
            root_->_propagate_ready();
        }

        _sync_hover_after_tree_change();
        mark_paint_dirty();
        mark_semantics_dirty();
    }

    void NanSceneTree::set_default_text_pipeline(text::TextPipeline pipeline) {
        if (pipeline.backend == nullptr) {
            throw std::invalid_argument("default text pipeline requires a layout backend");
        }
        default_text_pipeline_ = pipeline;
    }

    void NanSceneTree::clear_default_text_pipeline() {
        default_text_pipeline_.reset();
    }

    auto NanSceneTree::default_text_pipeline() const -> const text::TextPipeline* {
        return default_text_pipeline_ ? &*default_text_pipeline_ : nullptr;
    }

    void NanSceneTree::set_font_context(text::FontContext& context) noexcept {
        font_context_ = &context;
    }

    void NanSceneTree::clear_font_context() noexcept {
        font_context_ = nullptr;
    }

    auto NanSceneTree::font_context() const noexcept -> text::FontContext* {
        return font_context_;
    }

    void NanSceneTree::set_texture_cache(render::TextureCache& cache) noexcept {
        texture_cache_ = &cache;
    }

    void NanSceneTree::clear_texture_cache() noexcept {
        texture_cache_ = nullptr;
    }

    auto NanSceneTree::texture_cache() const noexcept -> render::TextureCache* {
        return texture_cache_;
    }

    void NanSceneTree::set_theme_manager(theme::ThemeManager& manager) {
        if (theme_manager_ == &manager) {
            return;
        }
        clear_theme_manager();
        theme_manager_ = &manager;
        theme_manager_->add_observer(*this);
        if (manager.reduced_motion()) {
            animation_host_->clear();
        }
        on_theme_revision_changed(manager);
    }

    void NanSceneTree::clear_theme_manager() noexcept {
        if (theme_manager_ == nullptr) {
            return;
        }
        theme_manager_->remove_observer(*this);
        theme_manager_ = nullptr;
        if (root_) {
            root_->_propagate_theme_context_removed();
        }
    }

    auto NanSceneTree::theme_manager() const noexcept -> theme::ThemeManager* {
        return theme_manager_;
    }

    void NanSceneTree::set_clipboard(IClipboard& clipboard) noexcept {
        clipboard_ = &clipboard;
    }

    void NanSceneTree::clear_clipboard() noexcept {
        clipboard_ = nullptr;
    }

    auto NanSceneTree::clipboard() const noexcept -> IClipboard* {
        return clipboard_;
    }

    auto NanSceneTree::animation_host() noexcept -> AnimationHost& {
        return *animation_host_;
    }

    auto NanSceneTree::animation_host() const noexcept -> const AnimationHost& {
        return *animation_host_;
    }

    void NanSceneTree::mark_semantics_dirty() noexcept {
        semantics_dirty_ = true;
    }

    void NanSceneTree::mark_paint_dirty() noexcept {
        paint_dirty_ = true;
    }

    auto NanSceneTree::needs_paint() const noexcept -> bool {
        return paint_dirty_;
    }

    void NanSceneTree::clear_paint_dirty() noexcept {
        paint_dirty_ = false;
    }

    void NanSceneTree::begin_frame_schedule() noexcept {
        next_frame_requested_ = false;
        next_wakeup_ms_.reset();
    }

    void NanSceneTree::request_next_frame() noexcept {
        next_frame_requested_ = true;
    }

    void NanSceneTree::request_wakeup_after_ms(const int delay_ms) noexcept {
        if (delay_ms <= 0) {
            next_frame_requested_ = true;
            return;
        }
        if (!next_wakeup_ms_.has_value() || delay_ms < *next_wakeup_ms_) {
            next_wakeup_ms_ = delay_ms;
        }
    }

    auto NanSceneTree::needs_continuous_frame() const noexcept -> bool {
        return next_frame_requested_ || animation_host_->active_count() > 0
            || !tree_mutations_.empty() || !delete_queue_.empty() || !post_layout_actions_.empty();
    }

    auto NanSceneTree::next_wakeup_ms() const noexcept -> std::optional<int> {
        return next_wakeup_ms_;
    }

    auto NanSceneTree::semantics_dirty() const noexcept -> bool {
        return semantics_dirty_;
    }

    auto NanSceneTree::update_semantics() -> bool {
        if (!semantics_dirty_) {
            return false;
        }
        semantics_tree_.roots = build_semantics_nodes(root_.get());
        for (auto& root: semantics_tree_.roots) {
            transform_semantics_node(root, semantics_transform_);
        }
        ++semantics_tree_.revision;
        semantics_dirty_ = false;
        return true;
    }

    auto NanSceneTree::semantics_tree() const noexcept -> const semantics::Tree& {
        return semantics_tree_;
    }

    void NanSceneTree::set_semantics_transform(foundation::NanTransform2D transform) noexcept {
        if (semantics_transform_.position() == transform.position()
            && semantics_transform_.rotation() == transform.rotation()
            && semantics_transform_.scale() == transform.scale())
        {
            return;
        }
        semantics_transform_ = transform;
        mark_semantics_dirty();
    }

    auto NanSceneTree::perform_semantics_action(
        const semantics::SemanticsId id,
        semantics::ActionRequest request
    ) -> bool {
        (void)update_semantics();
        const auto* snapshot = semantics_tree_.find(id);
        if (snapshot == nullptr
            || !semantics::supports(snapshot->properties.actions, request.action))
        {
            return false;
        }
        auto* source = _find_semantics_source(root_.get(), id);
        if (source == nullptr) {
            return false;
        }
        if (request.action == semantics::Action::focus) {
            auto* target = source->as_node2d();
            if (target == nullptr) {
                return false;
            }
            if (!target->is_focusable()) {
                if (auto* delegate = target->focus_delegate();
                    delegate != nullptr && delegate->is_focusable())
                {
                    target = delegate;
                }
                else {
                    return false;
                }
            }
            set_focus(target);
            return true;
        }
        auto keep_alive = source->shared_from_this();
        return source->on_semantics_action(request);
    }

    void NanSceneTree::on_theme_revision_changed(const theme::ThemeManager& manager) {
        mark_paint_dirty();
        if (root_) {
            root_->_propagate_theme_changed(manager);
        }
    }

    void NanSceneTree::on_theme_invalidated(
        const theme::ThemeManager& manager,
        const theme::ThemeInvalidation invalidation
    ) {
        if (invalidation.motion && manager.reduced_motion()) {
            animation_host_->clear();
        }
        if (invalidation.visual()) {
            on_theme_revision_changed(manager);
        }
        if (invalidation.motion && root_) {
            root_->_propagate_theme_motion_changed(manager);
        }
    }

    void NanSceneTree::on_theme_manager_destroyed(const theme::ThemeManager& manager) noexcept {
        if (theme_manager_ != &manager) {
            return;
        }
        theme_manager_ = nullptr;
        if (root_) {
            root_->_propagate_theme_context_removed();
        }
    }

    auto NanSceneTree::process(const float dt) -> void {
        _flush_deletes();
        if (root_) {
            root_->_propagate_process(dt);
        }
    }

    auto NanSceneTree::physics_step(const float dt) -> void {
        if (root_) {
            root_->_propagate_physics(dt);
        }
    }

    auto NanSceneTree::advance_animations(const float dt) -> void {
        const bool had_active = animation_host_->active_count() > 0;
        animation_host_->advance(dt);
        // 动画在本帧刚结束时再补一帧 process，供 Dialog/Sheet/Popover 等在下一帧完成
        // closing -> closed 卸载与焦点恢复。
        if (had_active && animation_host_->active_count() == 0) {
            request_next_frame();
        }
    }

    namespace
    {
        [[nodiscard]] auto
        root_settled_at_viewport(const NanControl& control, const foundation::NanSize viewport_size)
            -> bool {
            if (control.layout_dirty()) {
                return false;
            }
            if (control.size() == viewport_size) {
                return true;
            }
            const auto last = control.last_layout_constraints();
            return control.size() == control.measured_size()
                && last.min_width == viewport_size.get_width()
                && last.max_width == viewport_size.get_width()
                && last.min_height == viewport_size.get_height()
                && last.max_height == viewport_size.get_height();
        }
    } // namespace

    auto
    NanSceneTree::_layout_layer_stack(LayerStack& stack, const foundation::NanSize viewport_size)
        -> bool {
        bool laid_out = false;
        for (auto* layer: stack.layers_in_order()) {
            auto* control = layer->space() == CanvasSpace::screen ? layer->layout_root() : nullptr;
            if (control == nullptr || root_settled_at_viewport(*control, viewport_size)) {
                continue;
            }
            const auto measured =
                control->measure_layout(foundation::NanLayoutConstraints::tight(viewport_size));
            control->layout_to(
                foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), measured)
            );
            laid_out = true;
        }
        return laid_out;
    }

    auto NanSceneTree::_layout_nested_layer_stacks(
        NanNode2D* node,
        const foundation::NanSize viewport_size
    ) -> bool {
        if (node == nullptr) {
            return false;
        }
        if (auto* stack = node->as_layer_stack(); stack != nullptr) {
            bool laid_out = _layout_layer_stack(*stack, viewport_size);
            for (auto* layer: stack->layers_in_order()) {
                auto* control =
                    layer->space() == CanvasSpace::screen ? layer->layout_root() : nullptr;
                if (control != nullptr && control != node) {
                    laid_out = _layout_nested_layer_stacks(control, viewport_size) || laid_out;
                }
            }
            return laid_out;
        }
        bool laid_out = false;
        for (std::size_t index = 0; index < node->child_count(); ++index) {
            auto* raw = node->get_child(index);
            auto* child = raw != nullptr ? raw->as_node2d() : nullptr;
            if (child != nullptr) {
                laid_out = _layout_nested_layer_stacks(child, viewport_size) || laid_out;
            }
        }
        return laid_out;
    }

    auto NanSceneTree::_layout_root_once(const foundation::NanSize viewport_size) -> bool {
        if (auto* stack = root_ != nullptr ? root_->as_layer_stack() : nullptr; stack != nullptr) {
            return _layout_layer_stack(*stack, viewport_size);
        }

        bool laid_out = false;
        auto* control = root_ != nullptr ? root_->as_control() : nullptr;
        if (control != nullptr && !root_settled_at_viewport(*control, viewport_size)) {
            const auto measured =
                control->measure_layout(foundation::NanLayoutConstraints::tight(viewport_size));
            control->layout_to(
                foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), measured)
            );
            laid_out = true;
        }
        if (root_ != nullptr) {
            laid_out = _layout_nested_layer_stacks(root_.get(), viewport_size) || laid_out;
        }
        return laid_out;
    }

    auto NanSceneTree::layout_pass_active() const noexcept -> bool {
        return layout_pass_depth_ > 0;
    }

    auto NanSceneTree::layout_root(const foundation::NanSize viewport_size) -> std::size_t {
        struct PassScope {
            NanSceneTree& tree;
            explicit PassScope(NanSceneTree& owner): tree(owner) {
                ++tree.layout_pass_depth_;
            }
            ~PassScope() {
                --tree.layout_pass_depth_;
            }
        } pass_scope {*this};
        std::size_t passes = 0;
        {
            auto phase = enter_phase(FramePhase::layout);
            if (_layout_root_once(viewport_size)) {
                ++passes;
            }
        }
        flush_tree_mutations();

        bool ran_actions = false;
        {
            auto phase = enter_phase(FramePhase::post_layout);
            ran_actions = flush_post_layout_actions();
        }
        flush_tree_mutations();

        if (ran_actions) {
            {
                auto phase = enter_phase(FramePhase::layout);
                if (_layout_root_once(viewport_size)) {
                    ++passes;
                }
            }
            flush_tree_mutations();
        }
        if (passes > 0) {
            mark_semantics_dirty();
        }
        return passes;
    }

    auto NanSceneTree::draw(render::IRenderDevice& device) -> void {
        device.begin_frame();
        render::DrawContext ctx {device};
        render(ctx);
        device.end_frame();
        flush_tree_mutations();
    }

    auto NanSceneTree::render(render::DrawContext& ctx) -> void {
        // 绘制前先清除脏标记：若节点在 on_draw() 内触发同步资源加载并再次标脏，
        // 新的 paint_dirty_ 得以保留并在下一帧生效。
        paint_dirty_ = false;
        auto phase = enter_phase(FramePhase::paint);
        if (root_) {
            root_->_propagate_draw(ctx);
        }
    }

    auto NanSceneTree::dispatch_mouse_button(const MouseButtonEvent& event) -> void {
        auto copy = event;
        auto* captured = pointer_capture_.lock().get();
        if (!_input_enabled_for(captured)) {
            pointer_capture_.reset();
            captured = nullptr;
        }
        auto* hit =
            !copy.is_pressed() && captured != nullptr ? captured : hit_test(copy.screen_pos());
        if (!hit) {
            return;
        }

        // Changing focus can run a handler that closes a floating layer, which
        // destroys the hit target before it receives the event (a dropdown closes
        // when its field loses focus). Pin the hit target across the focus change so
        // the click is still delivered to a live node.
        auto pinned_hit = hit->weak_from_this().lock();

        // Focus follows the press, never the release. A press may open a floating
        // layer that still sits under the pointer when the button comes back up, and
        // re-resolving focus there would hand it to the layer instead of the control
        // the user actually clicked: a Select closes on focus loss, so its popup
        // would be torn down at button-up before an option could be picked.
        if (copy.is_pressed()) {
            // Pointer interaction is established before callbacks can move focus, so a
            // focus request inside the press handler observes the pointing context.
            record_input_modality(InputModality::pointer);
            set_focus(_find_focus_target(hit));
        }
        _bubble_input(hit, copy);
        if (!copy.is_pressed() && captured != nullptr) {
            pointer_capture_.reset();
        }
    }

    auto NanSceneTree::dispatch_mouse_move(const MouseMoveEvent& event) -> void {
        has_mouse_pos_ = true;
        last_mouse_pos_ = event.screen_pos();

        auto* hit = hit_test(event.screen_pos());
        _transition_hover(hit, event.screen_pos());

        auto* target = pointer_capture_.lock().get();
        if (!_input_enabled_for(target)) {
            pointer_capture_.reset();
            target = nullptr;
        }
        if (target == nullptr) {
            target = hovered_node_.lock().get();
        }
        if (!target) {
            return;
        }

        auto copy = event;
        _bubble_input(target, copy);
    }

    auto NanSceneTree::hovered_node() const -> NanNode2D* {
        return hovered_node_.lock().get();
    }

    auto NanSceneTree::dispatch_key(const KeyEvent& event) -> void {
        auto* focused = focused_node_.lock().get();
        if (!_input_enabled_for(focused)) {
            _transition_focus(nullptr);
            return;
        }

        if (event.is_press_or_repeat() && is_meaningful_keyboard_key(event.logical_key())) {
            record_input_modality(InputModality::keyboard);
        }

        auto copy = event;
        _bubble_input(focused, copy);
    }

    auto NanSceneTree::dispatch_mouse_wheel(const MouseWheelEvent& event) -> void {
        auto* target = hit_test(event.screen_pos());
        if (!target) {
            return;
        }

        auto copy = event;
        _bubble_input(target, copy);
    }

    auto NanSceneTree::dispatch_text_input(const TextInputEvent& event) -> void {
        auto* focused = focused_node_.lock().get();
        if (!_input_enabled_for(focused)) {
            _transition_focus(nullptr);
            return;
        }

        auto copy = event;
        _bubble_input(focused, copy);
    }

    auto NanSceneTree::focused_node() const -> NanNode2D* {
        return focused_node_.lock().get();
    }

    void NanSceneTree::set_pointer_capture(NanNode2D* node) {
        if (node == nullptr || !node->is_inside_tree() || node->get_tree() != this) {
            return;
        }
        if (!_input_enabled_for(node)) {
            return;
        }
        pointer_capture_ = weak_2d(node);
    }

    void NanSceneTree::release_pointer_capture(NanNode2D* node) {
        auto* captured = pointer_capture_.lock().get();
        if (node == nullptr || captured == node) {
            pointer_capture_.reset();
        }
    }

    auto NanSceneTree::pointer_capture() const -> NanNode2D* {
        return pointer_capture_.lock().get();
    }

    auto NanSceneTree::set_focus(NanNode2D* node) -> void {
        set_focus(node, FocusRequestContext {});
    }

    auto NanSceneTree::set_focus(NanNode2D* node, const FocusRequestContext& context) -> void {
        if (node
            && (!node->is_inside_tree() || node->get_tree() != this || !node->is_visible_in_tree()
                || !node->is_focusable() || !_input_enabled_for(node)))
        {
            return;
        }

        if (context.modality.has_value()) {
            input_modality_ = *context.modality;
        }
        else if (context.reason == FocusRequestReason::pointer) {
            input_modality_ = InputModality::pointer;
        }
        else if (context.reason == FocusRequestReason::navigation) {
            input_modality_ = InputModality::keyboard;
        }
        // programmatic / restore / popup / accessibility keep the recent meaningful
        // modality; with no history the hint defaults to visible.

        _transition_focus(node);
        // Re-focusing the current node does not run the transition body, but the request
        // context may have changed the effective hint. Refresh unconditionally (no-op when
        // the result is unchanged) so paint invalidation is never skipped in that case.
        _refresh_focus_hint();
    }

    auto NanSceneTree::input_modality() const noexcept -> InputModality {
        return input_modality_;
    }

    void NanSceneTree::record_input_modality(const InputModality modality) noexcept {
        if (input_modality_ == modality) {
            return;
        }
        input_modality_ = modality;
        _refresh_focus_hint();
    }

    auto NanSceneTree::window_active() const noexcept -> bool {
        return window_active_;
    }

    void NanSceneTree::set_window_active(const bool active) noexcept {
        if (window_active_ == active) {
            return;
        }
        window_active_ = active;
        _refresh_focus_hint();
        _sync_text_input_session(TextInputEndReason::window_inactive);
    }

    auto NanSceneTree::focus_hint_always_visible() const noexcept -> bool {
        return focus_hint_always_visible_;
    }

    void NanSceneTree::set_focus_hint_always_visible(const bool always) noexcept {
        if (focus_hint_always_visible_ == always) {
            return;
        }
        focus_hint_always_visible_ = always;
        _refresh_focus_hint();
    }

    auto NanSceneTree::should_show_focus_hint() const -> bool {
        const auto* focused = focused_node_.lock().get();
        if (focused == nullptr || !window_active_) {
            return false;
        }
        if (focus_hint_always_visible_
            || focused->focus_hint_requirement() == FocusHintRequirement::always_required)
        {
            return true;
        }
        return input_modality_ != InputModality::pointer;
    }

    auto NanSceneTree::focus_hint_context_visible() const noexcept -> bool {
        return window_active_
            && (focus_hint_always_visible_ || input_modality_ != InputModality::pointer);
    }

    void NanSceneTree::_refresh_focus_hint() {
        const bool next = should_show_focus_hint();
        if (next == focus_hint_visible_) {
            return;
        }
        focus_hint_visible_ = next;
        if (auto* focused = focused_node_.lock().get()) {
            // Hint visibility is paint-only: focus, semantics, layout and transform do not
            // change when only the modality gate flips.
            focused->mark_dirty(DirtyFlags::paint);
        }
    }

    auto NanSceneTree::_focus_with_navigation(NanNode2D* node) -> void {
        input_modality_ = InputModality::keyboard;
        _transition_focus(node);
        // Re-focusing the current node does not run the transition body, but the request
        // context may have changed the effective hint. Refresh unconditionally (no-op when
        // the result is unchanged) so paint invalidation is never skipped in that case.
        _refresh_focus_hint();
    }

    auto NanSceneTree::set_text_input_service(ITextInputService* service) -> void {
        if (text_input_service_ == service) {
            return;
        }
        if (text_input_service_ != nullptr) {
            _end_text_input_session(TextInputEndReason::service_detached);
            text_input_service_->set_sink(nullptr);
        }
        text_input_service_ = service;
        if (text_input_service_ != nullptr) {
            text_input_service_->set_sink(this);
            _sync_text_input_session(TextInputEndReason::target_invalid);
        }
    }

    auto NanSceneTree::text_input_service() const noexcept -> ITextInputService* {
        return text_input_service_;
    }

    auto NanSceneTree::active_text_input_session() const noexcept -> TextInputSession {
        return text_input_session_;
    }

    auto NanSceneTree::text_input_session_active() const noexcept -> bool {
        return text_input_session_.operator bool() && text_input_target_ != nullptr;
    }

    auto NanSceneTree::_session_target_valid(const TextInputSession session) -> ITextInputTarget* {
        if (!text_input_session_active() || session != text_input_session_) {
            return nullptr;
        }
        const auto node = text_input_target_node_.lock();
        if (!node || focused_node_.lock().get() != node.get()) {
            return nullptr;
        }
        return text_input_target_;
    }

    void NanSceneTree::_end_text_input_session(const TextInputEndReason reason) {
        // A restart can keep the same focus. Retire the id before either callback so a
        // synchronous commit from the old session cannot pass the focus and identity checks.
        const auto session = std::exchange(text_input_session_, TextInputSession {});
        auto* target = std::exchange(text_input_target_, nullptr);
        const auto owner = text_input_target_node_.lock();
        text_input_target_node_.reset();
        if (target != nullptr && owner) {
            mark_paint_dirty();
            target->text_input_cancel_composition();
        }
        if (text_input_service_ != nullptr && session) {
            text_input_service_->end_session(session, reason);
        }
    }

    void NanSceneTree::_sync_text_input_session(
        const TextInputEndReason reason,
        const bool restart
    ) {
        ITextInputTarget* desired = nullptr;
        if (window_active_ && text_input_service_ != nullptr) {
            if (auto* focused = focused_node(); focused != nullptr) {
                auto* target = focused->text_input_target();
                if (target != nullptr && !target->text_input_read_only()) {
                    desired = target;
                }
            }
        }
        if (!restart && desired != nullptr && desired == text_input_target_
            && text_input_session_.operator bool())
        {
            return;
        }

        _end_text_input_session(reason);
        if (desired == nullptr) {
            return;
        }

        auto* focused = focused_node();
        if (focused == nullptr || !window_active_ || text_input_service_ == nullptr
            || text_input_session_active() || focused->text_input_target() != desired
            || desired->text_input_read_only())
        {
            return;
        }
        const TextInputSession session {.id = ++next_text_input_session_};
        const auto result = text_input_service_->begin_session(
            TextInputBeginRequest {
                .session = session,
                .purpose = desired->text_input_purpose(),
                .multiline = desired->text_input_multiline(),
            }
        );
        if (result != TextInputRequestResult::accepted) {
            return;
        }
        text_input_session_ = session;
        text_input_target_ = desired;
        text_input_target_node_ = focused->weak_from_this();
    }

    void NanSceneTree::apply_text_input_event(const TextInputPlatformEvent& event) {
        if (text_input_service_ != nullptr && text_input_session_active()) {
            text_input_service_->dispatch(event);
            return;
        }
        if (event.type == TextInputEventType::composition_committed) {
            dispatch_text_input(TextInputEvent {event.text});
        }
        // Composition events without a session/service have no editing target to update.
    }

    auto NanSceneTree::update_text_input_area(
        const foundation::NanTransform2D& world_to_window,
        const foundation::NanRect window
    ) -> TextInputRequestResult {
        if (!text_input_session_active() || text_input_service_ == nullptr) {
            return TextInputRequestResult::unavailable;
        }
        if (!has_capability(text_input_service_->capabilities(), TextInputCapabilities::input_area))
        {
            return TextInputRequestResult::unsupported;
        }
        if (_session_target_valid(text_input_session_) == nullptr) {
            return TextInputRequestResult::unavailable;
        }
        auto* focused = focused_node();
        if (focused == nullptr) {
            return TextInputRequestResult::unavailable;
        }
        const auto caret = focused->text_input_caret_rect();
        return text_input_service_->update_caret_area(
            text_input_session_,
            TextInputArea {
                .caret = render::world_bounds_from_local(
                    world_to_window * focused->global_transform(),
                    caret
                ),
                .window = window,
            }
        );
    }

    void NanSceneTree::on_composition_updated(
        const TextInputSession session,
        const std::string_view text,
        const std::size_t selection_start,
        const std::size_t selection_end
    ) {
        auto* target = _session_target_valid(session);
        if (target == nullptr) {
            return;
        }
        // Embedded editors are detached from the tree. Their layout invalidation cannot
        // request a frame for the owning field, including preedit-only caret changes.
        mark_paint_dirty();
        if (text.empty()) {
            target->text_input_cancel_composition();
            return;
        }
        target->text_input_set_composition(text, selection_start, selection_end);
    }

    void
    NanSceneTree::on_text_committed(const TextInputSession session, const std::string_view text) {
        auto* target = _session_target_valid(session);
        if (target == nullptr || text.empty()) {
            return;
        }
        target->text_input_commit(text);
    }

    void NanSceneTree::on_composition_cancelled(const TextInputSession session) {
        if (auto* target = _session_target_valid(session); target != nullptr) {
            mark_paint_dirty();
            target->text_input_cancel_composition();
        }
    }

    void NanSceneTree::on_keyboard_visibility_changed(
        const TextInputSession session,
        const TextInputKeyboardVisibility visibility
    ) {
        // The hint policy must not depend on soft-keyboard visibility; phase 2 only records
        // that the platform reported it. No consumer exists until a session UI needs it.
        (void)session;
        (void)visibility;
    }

    auto NanSceneTree::focus_next() -> void {
        if (!root_) {
            return;
        }

        std::vector<NanNode2D*> nodes;
        _collect_focusable_nodes(root_.get(), nodes);
        if (nodes.empty()) {
            _focus_with_navigation(nullptr);
            return;
        }

        auto* focused = focused_node_.lock().get();
        if (!focused) {
            _focus_with_navigation(nodes.front());
            return;
        }

        const auto it = std::ranges::find(nodes, focused);
        if (it == nodes.end() || std::next(it) == nodes.end()) {
            _focus_with_navigation(nodes.front());
            return;
        }

        _focus_with_navigation(*std::next(it));
    }

    auto NanSceneTree::focus_previous() -> void {
        if (!root_) {
            return;
        }

        std::vector<NanNode2D*> nodes;
        _collect_focusable_nodes(root_.get(), nodes);
        if (nodes.empty()) {
            _focus_with_navigation(nullptr);
            return;
        }

        auto* focused = focused_node_.lock().get();
        if (!focused) {
            _focus_with_navigation(nodes.back());
            return;
        }

        const auto it = std::ranges::find(nodes, focused);
        if (it == nodes.end() || it == nodes.begin()) {
            _focus_with_navigation(nodes.back());
            return;
        }

        _focus_with_navigation(*std::prev(it));
    }

    auto NanSceneTree::focus_first_within(NanNode& scope) -> bool {
        if (!scope.is_inside_tree() || scope.get_tree() != this) {
            return false;
        }
        std::vector<NanNode2D*> nodes;
        _collect_focusable_nodes(&scope, nodes);
        if (nodes.empty()) {
            return false;
        }
        _focus_with_navigation(nodes.front());
        return true;
    }

    auto NanSceneTree::focus_first_within(NanNode& scope, const FocusRequestContext& context)
        -> bool {
        if (!scope.is_inside_tree() || scope.get_tree() != this) {
            return false;
        }
        std::vector<NanNode2D*> nodes;
        _collect_focusable_nodes(&scope, nodes);
        if (nodes.empty()) {
            return false;
        }
        set_focus(nodes.front(), context);
        return focused_node() == nodes.front();
    }

    auto NanSceneTree::focus_next_within(NanNode& scope) -> bool {
        if (!scope.is_inside_tree() || scope.get_tree() != this) {
            return false;
        }
        std::vector<NanNode2D*> nodes;
        _collect_focusable_nodes(&scope, nodes);
        if (nodes.empty()) {
            return false;
        }
        const auto found = std::ranges::find(nodes, focused_node_.lock().get());
        _focus_with_navigation(
            found == nodes.end() || std::next(found) == nodes.end() ? nodes.front()
                                                                    : *std::next(found)
        );
        return true;
    }

    auto NanSceneTree::focus_previous_within(NanNode& scope) -> bool {
        if (!scope.is_inside_tree() || scope.get_tree() != this) {
            return false;
        }
        std::vector<NanNode2D*> nodes;
        _collect_focusable_nodes(&scope, nodes);
        if (nodes.empty()) {
            return false;
        }
        const auto found = std::ranges::find(nodes, focused_node_.lock().get());
        _focus_with_navigation(
            found == nodes.end() || found == nodes.begin() ? nodes.back() : *std::prev(found)
        );
        return true;
    }

    auto NanSceneTree::queue_delete(NanNode& node) -> void {
        for (const auto& queued_weak: delete_queue_) {
            auto queued = queued_weak.lock();
            if (!queued) {
                continue;
            }
            if (queued.get() == &node || queued->is_ancestor_of(node)) {
                return;
            }
        }

        std::erase_if(delete_queue_, [&node](const std::weak_ptr<NanNode>& queued_weak) {
            auto queued = queued_weak.lock();
            return !queued || node.is_ancestor_of(*queued);
        });

        delete_queue_.push_back(node.weak_from_this());
    }

    void NanSceneTree::flush_deferred_deletes() {
        _flush_deletes();
    }

    auto NanSceneTree::hit_test(const foundation::NanPoint world_point) const -> NanNode2D* {
        if (!root_) {
            return nullptr;
        }

        bool blocked = false;
        if (auto* stack = root_->as_layer_stack(); stack != nullptr) {
            return _hit_test_layer_stack(stack, world_point, &blocked);
        }

        return _hit_test_node(root_.get(), world_point, &blocked);
    }

    auto NanSceneTree::_hit_test_layer_stack(
        LayerStack* stack,
        const foundation::NanPoint world_point,
        bool* blocked
    ) -> NanNode2D* {
        if (stack == nullptr) {
            return nullptr;
        }

        for (auto* layer: stack->layers_in_order(true)) {
            if (!layer->is_visible_in_tree() || layer->input_mode() == LayerInputMode::disabled) {
                continue;
            }
            const auto child_count = layer->child_count();
            if (child_count > 0) {
                std::vector<std::size_t> indices(child_count);
                std::iota(indices.begin(), indices.end(), static_cast<std::size_t>(0));
                std::ranges::stable_sort(
                    indices,
                    [layer](const std::size_t a, const std::size_t b) {
                        const auto* lhs = layer->get_child(a);
                        const auto* rhs = layer->get_child(b);
                        return (lhs != nullptr ? lhs->subtree_z_index_hint() : 0)
                            > (rhs != nullptr ? rhs->subtree_z_index_hint() : 0);
                    }
                );
                for (const auto index: indices) {
                    auto* child = layer->get_child(index);
                    auto* node = child != nullptr ? child->as_node2d() : nullptr;
                    bool child_blocked = false;
                    if (auto* hit = _hit_test_node(node, world_point, &child_blocked);
                        hit != nullptr)
                    {
                        return hit;
                    }
                    if (child_blocked) {
                        if (blocked != nullptr) {
                            *blocked = true;
                        }
                        return nullptr;
                    }
                }
            }
            if (layer->input_mode() == LayerInputMode::block_below) {
                if (blocked != nullptr) {
                    *blocked = true;
                }
                return nullptr;
            }
        }
        return nullptr;
    }

    auto NanSceneTree::_hit_test_node(
        NanNode2D* node,
        const foundation::NanPoint world_point,
        bool* blocked
    ) -> NanNode2D* {
        if (!node || !node->is_visible_in_tree()) {
            return nullptr;
        }

        // A LayerStack nested below the root still owns screen-space layers with
        // their own ordering and input modes; delegate instead of treating it as a
        // plain node.
        if (auto* stack = node->as_layer_stack(); stack != nullptr) {
            return _hit_test_layer_stack(stack, world_point, blocked);
        }

        bool visit_children = true;
        if (const auto* control = node->as_control();
            control != nullptr && control->overflow() == ControlOverflow::clip)
        {
            const auto clip_bounds = control->global_bounds();
            visit_children = clip_bounds.is_valid() && clip_bounds.contains_point(world_point);
        }

        const auto count = node->child_count();
        if (visit_children && count > 0) {
            std::vector<size_t> indices(count);
            std::iota(indices.begin(), indices.end(), static_cast<size_t>(0));

            std::ranges::stable_sort(indices, [node](const size_t a, const size_t b) {
                const auto* raw_a = node->get_child(a);
                const auto* raw_b = node->get_child(b);
                const auto* child_a = raw_a ? raw_a->as_node2d() : nullptr;
                const auto* child_b = raw_b ? raw_b->as_node2d() : nullptr;
                const int za = child_a ? child_a->subtree_z_index_hint() : 0;
                const int zb = child_b ? child_b->subtree_z_index_hint() : 0;
                if (za != zb) {
                    return za > zb;
                }
                return a > b;
            });

            for (const auto idx: indices) {
                auto* raw_child = node->get_child(idx);
                auto* child = raw_child ? raw_child->as_node2d() : nullptr;
                if (!child) {
                    continue;
                }

                bool child_blocked = false;
                if (auto* hit = _hit_test_node(child, world_point, &child_blocked); hit != nullptr)
                {
                    return hit;
                }
                if (child_blocked) {
                    if (blocked != nullptr) {
                        *blocked = true;
                    }
                    return nullptr;
                }
            }
        }

        const auto bounds = node->global_bounds();
        if (bounds.is_valid() && !bounds.contains_point(world_point)) {
            return nullptr;
        }

        if (const auto local_point = node->to_local(world_point); node->contains_point(local_point))
        {
            return node;
        }

        return nullptr;
    }

    void NanSceneTree::_collect_focusable_nodes(NanNode* node, std::vector<NanNode2D*>& out) {
        if (!node) {
            return;
        }

        if (auto* stack = node->as_layer_stack(); stack != nullptr) {
            for (auto* layer: stack->layers_in_order()) {
                if (layer->is_visible_in_tree() && layer->input_mode() != LayerInputMode::disabled)
                {
                    _collect_focusable_nodes(layer, out);
                }
            }
            return;
        }
        if (auto* layer = node->as_canvas_layer(); layer != nullptr
            && (!layer->is_visible_in_tree() || layer->input_mode() == LayerInputMode::disabled))
        {
            return;
        }

        if (auto* node_2d = node->as_node2d();
            node_2d && node_2d->is_visible_in_tree() && node_2d->is_focusable())
        {
            out.push_back(node_2d);
        }

        for (size_t i = 0; i < node->child_count(); ++i) {
            _collect_focusable_nodes(node->get_child(i), out);
        }
    }

    auto NanSceneTree::_find_semantics_source(NanNode* node, const semantics::SemanticsId id)
        -> NanNode* {
        if (node == nullptr) {
            return nullptr;
        }
        if (node->semantics_id() == id) {
            return node;
        }
        for (std::size_t i = 0; i < node->child_count(); ++i) {
            if (auto* found = _find_semantics_source(node->get_child(i), id); found != nullptr) {
                return found;
            }
        }
        return nullptr;
    }

    auto
    NanSceneTree::_bubble_input(NanNode* start, InputEvent& event, const NanNode* stop_exclusive)
        -> void {
        std::vector<NanNode*> path;
        for (auto* node = start; node != nullptr && node != stop_exclusive; node = node->parent()) {
            path.push_back(node);
        }
        // An input handler may close a floating layer and thereby remove nodes that
        // are still on this dispatch path (a popup that closes itself after a click,
        // or a dismiss layer whose callback fires). Pin the whole path for the
        // duration of the dispatch so no handler returns into, or bubbles past, a
        // node that was just destroyed. The nodes are still detached from the tree
        // immediately; only their destruction is postponed until the event finishes.
        std::vector<std::shared_ptr<NanNode>> pinned;
        pinned.reserve(path.size());
        for (auto* node: path) {
            if (auto keep_alive = node->weak_from_this().lock(); keep_alive != nullptr) {
                pinned.push_back(std::move(keep_alive));
            }
        }
        for (auto it = path.rbegin(); it != path.rend(); ++it) {
            if ((*it)->on_input_capture(event) || event.is_accepted()) {
                return;
            }
        }
        for (auto* node = start; node != nullptr && node != stop_exclusive; node = node->parent()) {
            if (node->on_input(event) || event.is_accepted()) {
                break;
            }
        }
    }

    auto NanSceneTree::_find_focus_target(NanNode* start) const -> NanNode2D* {
        for (auto* node = start; node != nullptr; node = node->parent()) {
            auto* node_2d = node->as_node2d();
            if (node_2d == nullptr || !node_2d->is_visible_in_tree()) {
                continue;
            }
            if (node_2d->is_focusable()) {
                return node_2d;
            }
            // Floating content may belong to a control in another subtree; focus that
            // control instead of clearing focus.
            if (auto* delegate = node_2d->focus_delegate(); delegate != nullptr) {
                return delegate;
            }
        }

        return nullptr;
    }

    auto
    NanSceneTree::_transition_hover(NanNode2D* next_hover, const foundation::NanPoint screen_pos)
        -> void {
        auto* old_hover = hovered_node_.lock().get();
        if (next_hover == old_hover) {
            return;
        }

        const auto gen = ++hover_transition_gen_;
        const bool suppress_old_leave = (old_hover != nullptr && old_hover == pending_hover_enter_);
        if (suppress_old_leave) {
            pending_hover_enter_ = nullptr;
        }

        hovered_node_ = weak_2d(next_hover);
        pending_hover_enter_ = next_hover;

        const auto old_chain = build_chain(old_hover);
        const auto new_chain = build_chain(next_hover);

        size_t old_idx = old_chain.size();
        size_t new_idx = new_chain.size();
        while (old_idx > 0 && new_idx > 0 && old_chain[old_idx - 1] == new_chain[new_idx - 1]) {
            --old_idx;
            --new_idx;
        }

        const auto* common_ancestor = (old_idx < old_chain.size()) ? old_chain[old_idx] : nullptr;

        if (old_hover && !suppress_old_leave) {
            MouseLeaveEvent leave_event(screen_pos);
            _bubble_input(old_hover, leave_event, common_ancestor);
        }

        if (hover_transition_gen_ == gen) {
            pending_hover_enter_ = nullptr;
            if (next_hover && hovered_node() == next_hover) {
                if (!_input_enabled_for(next_hover)) {
                    hovered_node_.reset();
                }
                else {
                    MouseEnterEvent enter_event(screen_pos);
                    _bubble_input(next_hover, enter_event, common_ancestor);
                }
            }
        }
    }

    auto NanSceneTree::_transition_focus(NanNode2D* next_focus) -> void {
        auto* old_focus = focused_node_.lock().get();
        if (next_focus == old_focus) {
            return;
        }

        const auto gen = ++focus_transition_gen_;
        const bool suppress_old_leave = (old_focus != nullptr && old_focus == pending_focus_enter_);
        if (suppress_old_leave) {
            pending_focus_enter_ = nullptr;
        }

        focused_node_ = weak_2d(next_focus);
        pending_focus_enter_ = next_focus;

        const auto old_chain = build_chain(old_focus);
        const auto new_chain = build_chain(next_focus);

        size_t old_idx = old_chain.size();
        size_t new_idx = new_chain.size();
        while (old_idx > 0 && new_idx > 0 && old_chain[old_idx - 1] == new_chain[new_idx - 1]) {
            --old_idx;
            --new_idx;
        }

        const auto* common_ancestor = (old_idx < old_chain.size()) ? old_chain[old_idx] : nullptr;

        if (old_focus && !suppress_old_leave) {
            FocusLeaveEvent leave_event;
            _bubble_input(old_focus, leave_event, common_ancestor);
        }

        if (focus_transition_gen_ == gen) {
            pending_focus_enter_ = nullptr;
            if (next_focus && focused_node() == next_focus) {
                if (!_input_enabled_for(next_focus) || !next_focus->is_focusable()) {
                    focused_node_.reset();
                }
                else {
                    FocusEnterEvent enter_event;
                    _bubble_input(next_focus, enter_event, common_ancestor);
                }
            }
        }
        mark_semantics_dirty();
        _refresh_focus_hint();
        _sync_text_input_session(TextInputEndReason::focus_lost);
    }

    auto NanSceneTree::_sync_hover_after_tree_change() -> void {
        if (!has_mouse_pos_) {
            hovered_node_.reset();
            return;
        }

        _transition_hover(hit_test(last_mouse_pos_), last_mouse_pos_);
    }

    auto NanSceneTree::_hovered_is_inside(const NanNode& node) const -> bool {
        auto* hovered = hovered_node_.lock().get();
        if (!hovered) {
            return false;
        }

        return hovered == &node || node.is_ancestor_of(*hovered);
    }

    auto NanSceneTree::_focused_is_inside(const NanNode& node) const -> bool {
        auto* focused = focused_node_.lock().get();
        if (!focused) {
            return false;
        }

        return focused == &node || node.is_ancestor_of(*focused);
    }

    auto NanSceneTree::_input_enabled_for(const NanNode* node) -> bool {
        if (node == nullptr || !node->is_visible_in_tree()) {
            return false;
        }
        for (auto* current = node; current != nullptr; current = current->parent()) {
            if (current->ready_state_ == NanNode::ReadyState::exiting) {
                return false;
            }
            if (const auto* layer = current->as_canvas_layer();
                layer != nullptr && layer->input_mode() == LayerInputMode::disabled)
            {
                return false;
            }
        }
        return true;
    }

    void NanSceneTree::_release_subtree_input(NanNode& node) {
        // Leave handlers may redirect input outside the subtree, but cannot reclaim it.
        node.ready_state_ = NanNode::ReadyState::exiting;
        if (auto* captured = pointer_capture();
            captured && (captured == &node || node.is_ancestor_of(*captured)))
        {
            pointer_capture_.reset();
        }
        if (_hovered_is_inside(node)) {
            _transition_hover(nullptr, last_mouse_pos_);
        }
        if (_focused_is_inside(node)) {
            _transition_focus(nullptr);
        }
    }

    auto NanSceneTree::_flush_deletes() -> void {
        if (delete_queue_.empty()) {
            return;
        }

        // Move out and clear first: destroying a node can trigger callbacks that
        // re-enter queue_delete; those requests belong to the next flush.
        auto pending = std::move(delete_queue_);
        delete_queue_.clear();

        for (const auto& node_weak: pending) {
            auto node_shared = node_weak.lock();
            if (!node_shared) {
                continue; // Already destroyed by another path — weak_ptr expired.
            }
            auto* node = node_shared.get();

            if (node->get_tree() != this) {
                continue;
            }

            if (auto* parent = node->parent()) {
                parent->remove_and_delete(*node);
            }
            else if (node == root_.get()) {
                auto old_root = std::exchange(root_, nullptr);
                _release_subtree_input(*old_root);
                old_root->_propagate_exit_tree();
            }
        }

        _sync_hover_after_tree_change();
    }

} // namespace nandina::scene
