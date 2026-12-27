//
// Created by cvrain on 2026/6/30.
//

#ifndef NANDINA_EXPERIMENT_SCENE_TREE_HPP
#define NANDINA_EXPERIMENT_SCENE_TREE_HPP

#include "../semantics/semantics.hpp"
#include "../text/text_layout_backend.hpp"
#include "../theme/theme_manager.hpp"
#include "clipboard.hpp"
#include "frame_scheduler.hpp"
#include "input_event.hpp"
#include "node2d.hpp"
#include "text_input_service.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace nandina::render
{
    class IRenderDevice;
    class TextureCache;
} // namespace nandina::render

namespace nandina::text
{
    class FontContext;
}

namespace nandina::scene
{
    class AnimationHost;

    /**
     * Root container and driver for the node tree.
     *
     * Owns the root node and orchestrates per-frame traversal:
     *   - process(dt): top-down, calls on_process on every node.
     *   - draw():      top-down depth-first, calls on_draw on every visible node.
     *
     * Also provides front-to-back hit-testing, hover tracking, and focus dispatch.
     * Hit-testing may use a world-space bounds coarse pass before local-space fine tests.
     */
    class NanSceneTree: private theme::ThemeObserver, private ITextInputSessionSink {
    public:
        class PhaseScope {
        public:
            PhaseScope(NanSceneTree& tree, FramePhase phase);
            ~PhaseScope();
            PhaseScope(const PhaseScope&) = delete;
            auto operator=(const PhaseScope&) -> PhaseScope& = delete;

        private:
            NanSceneTree* tree_;
            FramePhase previous_;
        };

        NanSceneTree();
        ~NanSceneTree();

        NanSceneTree(const NanSceneTree&) = delete;
        auto operator=(const NanSceneTree&) -> NanSceneTree& = delete;

        // ---- root ----

        /// The root node, or nullptr if none set.
        [[nodiscard]] auto root() const -> NanNode2D*;

        /**
         * Set the root node. Ownership transfers to the tree.
         * The previous root (and all its descendants) is destroyed.
         */
        auto set_root(std::shared_ptr<NanNode2D> root) -> void;

        [[nodiscard]] auto phase() const -> FramePhase;
        [[nodiscard]] auto enter_phase(FramePhase phase) -> PhaseScope;
        void begin_phase(FramePhase phase);
        void end_phase();
        [[nodiscard]] auto defers_tree_mutation() const -> bool;
        void defer_tree_mutation(std::function<void()> mutation);
        void flush_tree_mutations();
        void post_layout(std::function<void()> action);
        [[nodiscard]] auto flush_post_layout_actions() -> bool;
        void set_default_text_pipeline(text::TextPipeline pipeline);
        void clear_default_text_pipeline();
        [[nodiscard]] auto default_text_pipeline() const -> const text::TextPipeline*;
        void set_font_context(text::FontContext& context) noexcept;
        void clear_font_context() noexcept;
        [[nodiscard]] auto font_context() const noexcept -> text::FontContext*;
        void set_texture_cache(render::TextureCache& cache) noexcept;
        void clear_texture_cache() noexcept;
        [[nodiscard]] auto texture_cache() const noexcept -> render::TextureCache*;
        void set_theme_manager(theme::ThemeManager& manager);

        void clear_theme_manager() noexcept;
        [[nodiscard]] auto theme_manager() const noexcept -> theme::ThemeManager*;
        [[nodiscard]] auto animation_host() noexcept -> AnimationHost&;
        [[nodiscard]] auto animation_host() const noexcept -> const AnimationHost&;
        void set_clipboard(IClipboard& clipboard) noexcept;
        void clear_clipboard() noexcept;
        [[nodiscard]] auto clipboard() const noexcept -> IClipboard*;

        // ---- accessibility semantics ----

        void mark_semantics_dirty() noexcept;
        [[nodiscard]] auto semantics_dirty() const noexcept -> bool;
        [[nodiscard]] auto update_semantics() -> bool;
        [[nodiscard]] auto semantics_tree() const noexcept -> const semantics::Tree&;
        void set_semantics_transform(foundation::NanTransform2D transform) noexcept;
        [[nodiscard]] auto
        perform_semantics_action(semantics::SemanticsId id, semantics::ActionRequest request)
            -> bool;

        // ---- frame demand & on-demand redraw scheduling ----

        /// Marks the scene visually dirty so the host renders the next frame.
        void mark_paint_dirty() noexcept;
        [[nodiscard]] auto needs_paint() const noexcept -> bool;
        void clear_paint_dirty() noexcept;
        /// Resets per-frame continuous/timer wakeup requests at the start of a tick.
        void begin_frame_schedule() noexcept;
        /// Requests an immediate follow-up frame (continuous animation / physics / deferred work).
        void request_next_frame() noexcept;
        /// Requests a timed wakeup after at most `delay_ms` ms (`<= 0` requests next frame).
        void request_wakeup_after_ms(int delay_ms) noexcept;
        /// True when the scene requires continuous frame ticks without idle sleeping.
        [[nodiscard]] auto needs_continuous_frame() const noexcept -> bool;
        /// Shortest pending timer wakeup in milliseconds, or nullopt when idle.
        [[nodiscard]] auto next_wakeup_ms() const noexcept -> std::optional<int>;

        // ---- per-frame traversal ----

        /// Call on_process(dt) on every node (top-down).
        /// Flushes any pending queue_delete() requests before processing.
        auto process(float dt) -> void;
        auto physics_step(float dt) -> void;
        auto advance_animations(float dt) -> void;

        /// Layout the root control to the supplied viewport. Post-layout callbacks
        /// may request one additional pass; further invalidation remains for next frame.
        auto layout_root(foundation::NanSize viewport_size) -> std::size_t;

        /// 是否正处在一次 `layout_root()` 周期内。
        ///
        /// `NanControl::set_size()` 用它区分两种尺寸变化：
        ///   - **周期外**（构造、样式变化、外部 setter）：几何真的变了，必须向上标脏，
        ///     让下一次布局跑到这里；
        ///   - **周期内**（measure / arrange 的写入）：这是布局的**输出**，父级当轮本来
        ///     就在测它、摆它，不需要再被标脏。否则 `Expanded` 的子项这种「测量值与
        ///     被指派值本来就不同」的节点会每轮把祖先链标脏，整棵树每帧重排一次。
        ///
        /// 周期内由控件**自己**显式调用 `mark_layout_dirty()`（例如 `on_layout` 里发现
        /// 需要第二轮）不受影响 —— 那是输入变化，由
        /// tests/widget_tests.cpp「layout invalidation raised during layout is preserved」
        /// 固定下来。
        [[nodiscard]] auto layout_pass_active() const noexcept -> bool;

        /// Draw every visible node (top-down, depth-first) via the given device.
        /// Brackets the frame with device.begin_frame()/end_frame() and threads a
        /// DrawContext (world transform + opacity + clip) through the traversal.
        /// Use this when the scene owns the whole frame.
        auto draw(render::IRenderDevice& device) -> void;

        /// Render the scene into an already-open frame using the given context.
        /// Does NOT call begin_frame/end_frame — the caller owns the frame. Useful
        /// when app chrome is drawn in the same frame as the scene.
        auto render(render::DrawContext& ctx) -> void;

        // ---- input dispatch ----

        /// Dispatch a mouse-button event to the deepest hit node and bubble to root.
        auto dispatch_mouse_button(const MouseButtonEvent& event) -> void;

        /// Dispatch mouse movement, maintaining hover target enter/leave/move semantics.
        auto dispatch_mouse_move(const MouseMoveEvent& event) -> void;

        /// Hit-test at the wheel position and bubble the event toward the root.
        auto dispatch_mouse_wheel(const MouseWheelEvent& event) -> void;

        /// Current deepest hovered node, or nullptr if none.
        [[nodiscard]] auto hovered_node() const -> NanNode2D*;

        /// Dispatch a key event to the focused node and bubble toward the root.
        auto dispatch_key(const KeyEvent& event) -> void;

        /// Dispatch committed text input to the focused node and bubble toward root.
        auto dispatch_text_input(const TextInputEvent& event) -> void;

        void set_pointer_capture(NanNode2D* node);
        void release_pointer_capture(NanNode2D* node = nullptr);
        [[nodiscard]] auto pointer_capture() const -> NanNode2D*;

        /// Focused node, or nullptr if none.
        [[nodiscard]] auto focused_node() const -> NanNode2D*;

        /// Assign focus to a node inside this tree, or clear focus with nullptr.
        auto set_focus(NanNode2D* node) -> void;

        /// Assign focus with an explicit request reason/interaction context. The context
        /// updates the tree's recent meaningful modality before the focus transition, so
        /// callbacks and the subsequent hint decision see this interaction.
        auto set_focus(NanNode2D* node, const FocusRequestContext& context) -> void;

        // ---- focus hint policy (D1 phase 1) ----

        /// Recent meaningful interaction modality (pointer / keyboard / unknown).
        [[nodiscard]] auto input_modality() const noexcept -> InputModality;

        /// Record a meaningful interaction. Passive events (move/hover/wheel/bare modifiers/
        /// committed text) must not call this. A change repaints the focused target only when
        /// the effective hint result changes.
        void record_input_modality(InputModality modality) noexcept;

        /// Window activation gate: inactive windows keep logical focus but pause hints.
        [[nodiscard]] auto window_active() const noexcept -> bool;
        void set_window_active(bool active) noexcept;

        /// User preference "always show hints" for the active window; never bypasses the
        /// inactive-window gate.
        [[nodiscard]] auto focus_hint_always_visible() const noexcept -> bool;
        void set_focus_hint_always_visible(bool always) noexcept;

        /// Whether the current focus target should paint its focus hint. Returns false when
        /// nothing is focused or the window is inactive; editable targets override pointer
        /// hiding through NanNode::focus_hint_requirement().
        [[nodiscard]] auto should_show_focus_hint() const -> bool;

        /// Context-only answer for components that delegate painting to an internal active
        /// item (Tabs / DropdownMenu). It does not inspect the focused node's requirement.
        [[nodiscard]] auto focus_hint_context_visible() const noexcept -> bool;

        // ---- text input session (D1 phase 2) ----

        /// Attach/detach the window-owned text input service. Attaching syncs the session to
        /// the current focus; detaching ends it and clears composition without touching focus.
        void set_text_input_service(ITextInputService* service);
        [[nodiscard]] auto text_input_service() const noexcept -> ITextInputService*;

        /// Active session id, or `{0}` when no editable target owns a session.
        [[nodiscard]] auto active_text_input_session() const noexcept -> TextInputSession;
        [[nodiscard]] auto text_input_session_active() const noexcept -> bool;

        /// Host entry for platform text events. With an active session the event goes through
        /// the service (which tags it with the session id); otherwise committed text falls
        /// back to the legacy `TextInputEvent` dispatch and composition updates are ignored.
        void apply_text_input_event(const TextInputPlatformEvent& event);

        /// Publish the caret after layout, in window logical coordinates (never DPI pixels).
        /// Defaults suit a headless host: identity mapping and unknown client bounds.
        /// Returns unsupported without calling a service that lacks input_area.
        auto update_text_input_area(
            const foundation::NanTransform2D& world_to_window = {},
            foundation::NanRect window = foundation::NanRect::empty()
        ) -> TextInputRequestResult;

        /// Move focus forward through the tree's focusable nodes.
        auto focus_next() -> void;

        /// Move focus backward through the tree's focusable nodes.
        auto focus_previous() -> void;

        /// Focus the first focusable node contained by `scope`. This is a navigation entry
        /// point and records a keyboard context.
        auto focus_first_within(NanNode& scope) -> bool;

        /// Focus the first focusable node with an explicit request context. Popup entry and
        /// focus restoration use this form so they preserve the recent modality instead of
        /// claiming the user navigated with the keyboard.
        auto focus_first_within(NanNode& scope, const FocusRequestContext& context) -> bool;

        /// Move focus forward within `scope`, wrapping at its boundary.
        auto focus_next_within(NanNode& scope) -> bool;

        /// Move focus backward within `scope`, wrapping at its boundary.
        auto focus_previous_within(NanNode& scope) -> bool;

        // ---- deferred deletion ----

        /**
         * Queue a node for safe deletion at the start of the next process() call.
         * Safe to call from within on_process / on_draw — the node is not destroyed
         * until the current traversal completes.
         *
         * If an ancestor is already queued, this call is a no-op.
         */
        auto queue_delete(NanNode& node) -> void;
        void flush_deferred_deletes();

        // ---- hit testing ----

        /**
         * Find the deepest visible node that contains `world_point`.
         * Walks children front-to-back (higher z_index first), recursively.
         * A clipped control prunes descendants outside its world-space clip bounds.
         */
        [[nodiscard]] auto hit_test(foundation::NanPoint world_point) const -> NanNode2D*;

    private:
        friend class NanNode;
        void _release_subtree_input(NanNode& node);
        static auto _hit_test_node(NanNode2D* node, foundation::NanPoint world_point, bool* blocked)
            -> NanNode2D*;
        /// LayerStack-aware hit testing: walk layers front-to-back and honour each
        /// layer's input mode. Applies wherever a LayerStack appears in the tree,
        /// not only when it is the root. Sets `*blocked` when a `block_below` layer
        /// swallows the point so ancestors stop and do not report themselves hit.
        [[nodiscard]] static auto
        _hit_test_layer_stack(LayerStack* stack, foundation::NanPoint world_point, bool* blocked)
            -> NanNode2D*;
        static void _collect_focusable_nodes(NanNode* node, std::vector<NanNode2D*>& out);
        [[nodiscard]] static auto _find_semantics_source(NanNode* node, semantics::SemanticsId id)
            -> NanNode*;

        auto
        _bubble_input(NanNode* start, InputEvent& event, const NanNode* stop_exclusive = nullptr)
            -> void;
        [[nodiscard]] auto _find_focus_target(NanNode* start) const -> NanNode2D*;
        auto _transition_hover(NanNode2D* next_hover, foundation::NanPoint screen_pos) -> void;
        auto _transition_focus(NanNode2D* next_focus) -> void;
        /// Recompute the cached hint result for the current focus target. A changed result
        /// marks only DirtyFlags::paint on that target (no layout/semantics/transform flags).
        auto _refresh_focus_hint() -> void;
        /// Keep the text session aligned with focus/window state. Ending uses the given reason
        /// when the session is actually closed.
        void _sync_text_input_session(TextInputEndReason reason, bool restart = false);
        void _end_text_input_session(TextInputEndReason reason);
        [[nodiscard]] auto _session_target_valid(TextInputSession session) -> ITextInputTarget*;

        // ITextInputSessionSink: platform events are filtered by session identity and by the
        // target still being the focused node before any widget state changes.
        void on_composition_updated(
            TextInputSession session,
            std::string_view text,
            std::size_t selection_start,
            std::size_t selection_end
        ) override;
        void on_text_committed(TextInputSession session, std::string_view text) override;
        void on_composition_cancelled(TextInputSession session) override;
        void on_keyboard_visibility_changed(
            TextInputSession session,
            TextInputKeyboardVisibility visibility
        ) override;
        /// Focus navigation helper: navigation is keyboard interaction.
        auto _focus_with_navigation(NanNode2D* node) -> void;
        auto _sync_hover_after_tree_change() -> void;
        auto _hovered_is_inside(const NanNode& node) const -> bool;
        auto _focused_is_inside(const NanNode& node) const -> bool;
        [[nodiscard]] static auto _input_enabled_for(const NanNode* node) -> bool;
        auto _flush_deletes() -> void;
        auto _layout_root_once(foundation::NanSize viewport_size) -> bool;
        /// Lay out every screen-space layer root of this stack against the viewport.
        [[nodiscard]] static auto
        _layout_layer_stack(LayerStack& stack, foundation::NanSize viewport_size) -> bool;
        /// Find LayerStacks anywhere below `node` and lay out their layers. Needed
        /// because a LayerStack is a NanNode2D, so ordinary control layout skips it.
        [[nodiscard]] static auto
        _layout_nested_layer_stacks(NanNode2D* node, foundation::NanSize viewport_size) -> bool;
        void on_theme_revision_changed(const theme::ThemeManager& manager) override;
        void on_theme_invalidated(
            const theme::ThemeManager& manager,
            theme::ThemeInvalidation invalidation
        ) override;
        void on_theme_manager_destroyed(const theme::ThemeManager& manager) noexcept override;

        std::shared_ptr<NanNode2D> root_;
        // Deferred-delete requests and interaction targets are weak: if a node is
        // destroyed by another path before we act on it, the weak_ptr simply expires
        // instead of dangling.
        std::vector<std::weak_ptr<NanNode>> delete_queue_;
        std::vector<std::function<void()>> tree_mutations_;
        /// True while flush_tree_mutations() runs pending mutations: reparent 等操作
        /// 在这期间必须**立即**执行，否则会二次入队并丢失。
        bool flushing_mutations_ = false;
        std::vector<std::function<void()>> post_layout_actions_;
        /// 布局周期嵌套深度；`layout_pass_active()` 即 `> 0`。
        int layout_pass_depth_ = 0;
        std::weak_ptr<NanNode2D> hovered_node_;
        std::weak_ptr<NanNode2D> focused_node_;
        std::weak_ptr<NanNode2D> pointer_capture_;
        std::uint64_t hover_transition_gen_ = 0;
        std::uint64_t focus_transition_gen_ = 0;
        NanNode2D* pending_hover_enter_ = nullptr;
        NanNode2D* pending_focus_enter_ = nullptr;
        foundation::NanPoint last_mouse_pos_ {};
        bool has_mouse_pos_ = false;
        InputModality input_modality_ = InputModality::unknown;
        bool window_active_ = true;
        bool focus_hint_always_visible_ = false;
        bool focus_hint_visible_ = false;
        ITextInputService* text_input_service_ = nullptr;
        ITextInputTarget* text_input_target_ = nullptr;
        std::weak_ptr<NanNode> text_input_target_node_;
        TextInputSession text_input_session_ {};
        std::uint64_t next_text_input_session_ = 0;
        std::optional<text::TextPipeline> default_text_pipeline_;
        text::FontContext* font_context_ = nullptr;
        render::TextureCache* texture_cache_ = nullptr;
        theme::ThemeManager* theme_manager_ = nullptr;
        IClipboard* clipboard_ = nullptr;
        semantics::Tree semantics_tree_;
        foundation::NanTransform2D semantics_transform_;
        bool semantics_dirty_ = true;
        bool paint_dirty_ = true;
        bool next_frame_requested_ = false;
        std::optional<int> next_wakeup_ms_;
        FramePhase phase_ = FramePhase::idle;
        std::unique_ptr<AnimationHost> animation_host_;
    };

} // namespace nandina::scene

#endif // NANDINA_EXPERIMENT_SCENE_TREE_HPP
