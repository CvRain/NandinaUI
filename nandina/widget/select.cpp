//
// widget/select - single-choice dropdown with a popup option list.
//

#include "select.hpp"

#include "internal/text_style_bridge.hpp"

#include "../foundation/input.hpp"

#include "../render/draw_context.hpp"
#include "../scene/input_event.hpp"
#include "../scene/overlay_host.hpp"
#include "../scene/scene_tree.hpp"
#include "../theme/theme_manager.hpp"
#include "internal/anchored_positioner.hpp"
#include "internal/dismiss_layer.hpp"
#include "internal/popup_scroll.hpp"
#include "primitives/box_painter.hpp"
#include "primitives/focus_ring_painter.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <utility>

namespace nandina::widget
{
    namespace
    {
        using internal::make_text_style;

        /// Build a text style from a resolved type style plus the inherited style
        /// context. Shared by the in-tree option texts and the portal popup so both
        /// render the same field/value/option typography.
        class SelectPopup final: public scene::NanControl {
        public:
            SelectPopup(
                float width,
                std::vector<std::string> options,
                theme::ResolvedSelectStyle style,
                text::TextPipeline pipeline,
                bool explicit_pipeline,
                text::FontContext* font_context,
                text::TextStyle option_style,
                text::TextStyle option_selected_style,
                int selected_index,
                std::weak_ptr<Select> owner,
                std::function<void(int)> on_select
            ):
                width_(width),
                options_(std::move(options)),
                style_(std::move(style)),
                option_style_(std::move(option_style)),
                option_selected_style_(std::move(option_selected_style)),
                owner_(std::move(owner)),
                on_select_(std::move(on_select)) {
                option_texts_.reserve(options_.size());
                for (const auto& option: options_) {
                    auto text = std::make_shared<primitives::Text>(option);
                    if (explicit_pipeline) {
                        text->set_text_pipeline(pipeline);
                    }
                    else {
                        if (pipeline.backend != nullptr) {
                            text->apply_default_text_pipeline(pipeline);
                        }
                        if (font_context != nullptr) {
                            text->apply_font_context(*font_context);
                        }
                    }
                    option_texts_.push_back(std::move(text));
                }
                set_selected(selected_index);
            }

            void apply_default_text_pipeline(const text::TextPipeline& pipeline) override {
                for (auto& text: option_texts_) {
                    text->apply_default_text_pipeline(pipeline);
                }
                mark_layout_dirty();
            }

            void apply_font_context(text::FontContext& context) override {
                for (auto& text: option_texts_) {
                    text->apply_font_context(context);
                }
                mark_layout_dirty();
            }

            /// Move the highlight only. Arrow-key navigation must not rebuild the
            /// popup (and every option text) on each key press.
            void set_selected(const int index) {
                selected_index_ = index;
                for (std::size_t i = 0; i < option_texts_.size(); ++i) {
                    const auto& next = static_cast<int>(i) == selected_index_
                        ? option_selected_style_
                        : option_style_;
                    if (!option_texts_[i]->style().approx_equals(next)) {
                        option_texts_[i]->set_style(next);
                    }
                }
                reveal_pending_ = true;
                if (scroll_.viewport_height() > 0.0F) {
                    reveal_selected();
                    reveal_pending_ = false;
                }
                mark_paint_dirty();
            }

            void set_max_list_height(const float height) noexcept {
                max_list_height_ = std::isfinite(height) ? std::max(0.0F, height) : 0.0F;
                mark_layout_dirty();
            }

            void set_budget_height(const float height) noexcept {
                budget_height_ = std::isfinite(height) ? std::max(0.0F, height) : 0.0F;
            }

            [[nodiscard]] auto scroll_offset() const noexcept -> float {
                return scroll_.offset();
            }

            [[nodiscard]] auto hovered_index() const noexcept -> int {
                return hovered_index_;
            }

            [[nodiscard]] auto is_focusable() const -> bool override {
                return false;
            }

            /// The popup sits in the overlay layer while its select sits in the
            /// content layer. A click on the popup belongs to the select, so focus
            /// must stay on the field instead of being cleared.
            [[nodiscard]] auto focus_delegate() const -> scene::NanNode2D* override {
                return owner_.lock().get();
            }

            auto on_input(scene::InputEvent& event) -> bool override {
                if (event.type() == scene::EventType::mouse_wheel) {
                    auto& wheel = static_cast<scene::MouseWheelEvent&>(event);
                    const auto local = to_local(wheel.screen_pos());
                    if (!contains_point(local)) {
                        return false;
                    }
                    const float before = scroll_.offset();
                    scroll_.scroll_by(
                        -wheel.delta().get_y() * std::max(1.0F, style_.metrics.min_height)
                    );
                    if (scroll_.offset() != before) {
                        reveal_pending_ = false;
                        hovered_index_ = hit_index(local.get_y());
                        mark_paint_dirty();
                    }
                    event.accept();
                    return true;
                }
                if (event.type() == scene::EventType::mouse_move) {
                    auto& move = static_cast<scene::MouseMoveEvent&>(event);
                    const auto local = to_local(move.screen_pos());
                    if (!contains_point(local)) {
                        return false;
                    }
                    const int index = hit_index(local.get_y());
                    if (index == hovered_index_) {
                        return false;
                    }
                    hovered_index_ = index;
                    mark_paint_dirty();
                    return false;
                }
                if (event.type() == scene::EventType::mouse_leave) {
                    if (hovered_index_ >= 0) {
                        hovered_index_ = -1;
                        mark_paint_dirty();
                    }
                    return false;
                }
                if (event.type() == scene::EventType::mouse_button) {
                    auto& mouse = static_cast<scene::MouseButtonEvent&>(event);
                    if (!mouse.is_pressed()
                        || mouse.button() != scene::MouseButtonEvent::Button::left)
                    {
                        return false;
                    }
                    const auto local = to_local(mouse.screen_pos());
                    const int index = hit_index(local.get_y());
                    if (index >= 0) {
                        const auto guard = weak_from_this().lock();
                        if (auto cb = on_select_) {
                            cb(index);
                        }
                        event.accept();
                        return true;
                    }
                }
                return false;
            }

        protected:
            [[nodiscard]] auto on_measure(foundation::NanLayoutConstraints constraints)
                -> foundation::NanSize override {
                const auto row = std::max(0.0F, style_.metrics.min_height);
                const float content_height = row * static_cast<float>(options_.size());
                float available = std::isfinite(constraints.max_height)
                    ? std::max(internal::kMinimumPopupExtent, constraints.max_height)
                    : content_height;
                if (budget_height_ > 0.0F) {
                    available = std::min(available, budget_height_);
                }
                const float cap =
                    max_list_height_ > 0.0F ? std::min(available, max_list_height_) : available;
                return constraints.constrain(
                    foundation::NanSize(width_, std::min(content_height, cap))
                );
            }

            void on_layout() override {
                const auto row = std::max(0.0F, style_.metrics.min_height);
                scroll_.set_metrics(row * static_cast<float>(options_.size()), height());
                if (reveal_pending_) {
                    reveal_pending_ = false;
                    reveal_selected();
                }
            }

            void on_draw(render::DrawContext& context) override {
                const auto world =
                    render::world_bounds_from_local(context.world_transform(), local_rect());
                auto clip = context.clip().push(world);
                primitives::BoxPainter::paint(context, world, style_.popup, context.opacity());
                const float row_height = context.logical_to_screen(style_.metrics.min_height);
                const float offset = context.logical_to_screen(scroll_.offset());
                for (std::size_t index = 0; index < option_texts_.size(); ++index) {
                    const float top =
                        world.get_top() + row_height * static_cast<float>(index) - offset;
                    if (top + row_height < world.get_top() || top > world.get_bottom()) {
                        continue;
                    }
                    if (static_cast<int>(index) == hovered_index_) {
                        auto hover = style_.popup;
                        hover.fill = style_.option_hover_fill;
                        hover.border = style_.option_hover_fill.with_alpha(0.0F);
                        hover.border_width = 0.0F;
                        hover.radius = 0.0F;
                        primitives::BoxPainter::paint_fill(
                            context,
                            foundation::NanRect::from_xywh(
                                world.get_left(),
                                top,
                                world.get_width(),
                                row_height
                            ),
                            hover,
                            context.opacity()
                        );
                    }
                    auto& text = *option_texts_[index];
                    (void)text.measure_layout(foundation::NanLayoutConstraints::loose());
                    const float text_height =
                        context.logical_to_screen(text.measured_text_height());
                    text.draw_at(
                        context,
                        foundation::NanPoint(
                            world.get_left() + context.logical_to_screen(style_.metrics.padding_x),
                            top + (row_height - text_height) * 0.5F
                        )
                    );
                }
            }

        private:
            void reveal_selected() {
                if (selected_index_ < 0
                    || static_cast<std::size_t>(selected_index_) >= options_.size())
                {
                    return;
                }
                const auto row = std::max(0.0F, style_.metrics.min_height);
                (void)scroll_.reveal(
                    row * static_cast<float>(selected_index_),
                    row * static_cast<float>(selected_index_ + 1)
                );
            }

            [[nodiscard]] auto hit_index(const float local_y) const -> int {
                if (!std::isfinite(local_y) || local_y < 0.0F || local_y > height()) {
                    return -1;
                }
                const auto row = std::max(0.0F, style_.metrics.min_height);
                if (row <= 0.0F) {
                    return -1;
                }
                const int index = static_cast<int>((local_y + scroll_.offset()) / row);
                return index >= 0 && index < static_cast<int>(options_.size()) ? index : -1;
            }

            float width_ = 0.0F;
            std::vector<std::string> options_;
            theme::ResolvedSelectStyle style_;
            text::TextStyle option_style_;
            text::TextStyle option_selected_style_;
            std::vector<std::shared_ptr<primitives::Text>> option_texts_;
            std::weak_ptr<Select> owner_;
            int selected_index_ = 0;
            int hovered_index_ = -1;
            float max_list_height_ = 320.0F;
            float budget_height_ = 0.0F;
            bool reveal_pending_ = false;
            internal::PopupScrollState scroll_;
            std::function<void(int)> on_select_;
        };
    } // namespace

    Select::~Select() = default;

    Select::Select(std::vector<std::string> options, theme::NanTheme theme):
        options_(std::move(options)),
        popup_scroll_(std::make_unique<internal::PopupScrollState>()) {
        selected_index_ = options_.empty() ? -1 : 0;
        system_ = theme::design_system_shared_from_theme(theme);
        theme_view_ = theme;
        rebuild_texts();
        apply_text_styles();
        const auto style = resolved_style();
        set_size(foundation::NanSize(style.metrics.preferred_width, style.metrics.height));
    }

    auto Select::create(std::vector<std::string> options, theme::NanTheme theme)
        -> std::shared_ptr<Select> {
        return std::make_shared<Select>(std::move(options), theme);
    }

    void Select::set_options(std::vector<std::string> options) {
        options_ = std::move(options);
        if (options_.empty()) {
            selected_index_ = -1;
            open_committed_index_.reset();
            close_with_revert(false);
            focused_ = false;
            if (is_inside_tree() && get_tree()->focused_node() == this) {
                get_tree()->set_focus(nullptr);
            }
        }
        else if (selected_index_ < 0) {
            // 无选中保持无选中（placeholder 契约）；不从空构造自动选中首项。
            open_committed_index_.reset();
        }
        else {
            const int last = static_cast<int>(options_.size()) - 1;
            selected_index_ = std::clamp(selected_index_, 0, last);
            if (open_committed_index_.has_value()) {
                open_committed_index_ = std::clamp(*open_committed_index_, 0, last);
            }
        }
        rebuild_texts();
        apply_text_styles();
        mark_dirty(
            scene::DirtyFlags::paint | scene::DirtyFlags::layout | scene::DirtyFlags::semantics
        );
        refresh_portal();
    }

    auto Select::option_count() const -> std::size_t {
        return options_.size();
    }

    auto Select::option(const std::size_t index) const -> std::string_view {
        return index < options_.size() ? options_[index] : std::string_view {};
    }

    void Select::set_placeholder(std::string placeholder) {
        if (placeholder_ == placeholder) {
            return;
        }
        placeholder_ = std::move(placeholder);
        rebuild_texts();
        apply_text_styles();
        mark_dirty(
            scene::DirtyFlags::paint | scene::DirtyFlags::layout | scene::DirtyFlags::semantics
        );
    }

    auto Select::placeholder() const -> std::string_view {
        return placeholder_;
    }

    auto Select::has_selection() const noexcept -> bool {
        return selected_index_ >= 0 && static_cast<std::size_t>(selected_index_) < options_.size();
    }

    void Select::clear_selection() {
        const bool had_selection = has_selection();
        if (!had_selection && !open_) {
            return;
        }
        selected_index_ = -1;
        if (open_) {
            close_with_revert(false);
        }
        rebuild_texts();
        apply_text_styles();
        mark_dirty(
            scene::DirtyFlags::paint | scene::DirtyFlags::layout | scene::DirtyFlags::semantics
        );
        refresh_portal();
    }

    void Select::set_max_list_height(const float height) {
        if (!std::isfinite(height) || height < 0.0F) {
            throw std::invalid_argument("Select max list height must be finite and non-negative");
        }
        if (max_list_height_ == height) {
            return;
        }
        max_list_height_ = height;
        refresh_portal();
        mark_layout_dirty();
    }

    auto Select::max_list_height() const noexcept -> float {
        return max_list_height_;
    }

    void Select::preview_selected_index(const int index) {
        if (options_.empty()) {
            selected_index_ = -1;
            return;
        }
        const int clamped =
            index < 0 ? -1 : std::clamp(index, 0, static_cast<int>(options_.size()) - 1);
        if (selected_index_ == clamped) {
            return;
        }
        selected_index_ = clamped;
        apply_text_styles();
        reveal_popup_selected();
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }

    void Select::set_selected_index(const int index) {
        preview_selected_index(index);
        if (open_) {
            open_committed_index_ =
                has_selection() ? std::optional<int>(selected_index_) : std::nullopt;
        }
    }

    void Select::reveal_popup_selected() {
        const auto style = resolved_style();
        const float row = std::max(0.0F, style.metrics.min_height);
        if (has_selection()) {
            const auto index = static_cast<float>(selected_index_);
            popup_scroll_->reveal(row * index, row * (index + 1.0F));
        }
        else {
            popup_scroll_->reset();
        }
        if (portal_set_selected_) {
            portal_set_selected_(selected_index_);
        }
        if (open_) {
            mark_layout_dirty();
        }
    }

    auto Select::popup_content_height() const -> float {
        const auto style = resolved_style();
        return std::max(0.0F, style.metrics.min_height) * static_cast<float>(options_.size());
    }

    auto Select::tree_popup_height() const -> float {
        float height = max_list_height_ > 0.0F ? std::min(popup_content_height(), max_list_height_)
                                               : popup_content_height();
        // Tree fallback has no host viewport callback; approximate it with the topmost
        // ancestor bounds (same shape as Popover::tree_viewport) and never let the
        // popup extend past the window.
        const scene::NanNode* top = this;
        for (const auto* node = parent(); node != nullptr; node = node->parent()) {
            top = node;
        }
        const auto* control = top != this ? top->as_control() : nullptr;
        if (control != nullptr) {
            const auto viewport = control->global_bounds();
            const auto field = scene::NanControl::global_bounds();
            const auto style = resolved_style();
            if (viewport.is_valid() && field.is_valid()) {
                const float available = viewport.get_bottom() - field.get_top()
                    - style.metrics.height - style.metrics.gap - style.metrics.padding_x;
                height = std::min(height, std::max(internal::kMinimumPopupExtent, available));
            }
        }
        return height;
    }

    auto Select::selected_index() const -> int {
        return selected_index_;
    }

    auto Select::selected_label() const -> std::string_view {
        return has_selection() ? option(static_cast<std::size_t>(selected_index_))
                               : std::string_view {};
    }

    void Select::select(const int index) {
        if (disabled_ || options_.empty()) {
            return;
        }
        if (index < 0 || static_cast<std::size_t>(index) >= options_.size()) {
            return;
        }
        const bool was_open = open_;
        const auto committed = open_committed_index_;
        // A no-selection popup opens with a preview at index 0; committing it must still
        // fire once even though the preview index already equals the target.
        const int before = was_open ? (committed.has_value() ? *committed : -1) : selected_index_;
        open_committed_index_.reset();
        // Close before updating the index so the portal popup is torn down cleanly
        // before final text styles and change notifications run (and never outlives
        // its own input handler).
        close_with_revert(false);
        preview_selected_index(index);
        if (before != selected_index_) {
            const auto self = weak_from_this().lock();
            const int committed_index = selected_index_;
            if (auto callback = on_change_) {
                callback(committed_index);
            }
            selection_changed_.emit(committed_index);
        }
    }

    void Select::open() {
        if (disabled_ || open_ || options_.empty()) {
            return;
        }
        open_committed_index_ =
            has_selection() ? std::optional<int>(selected_index_) : std::nullopt;
        open_ = true;
        // No committed value: preview the first option while cancelling restores none.
        if (!open_committed_index_.has_value() && !options_.empty()) {
            preview_selected_index(0);
        }
        popup_viewport_height_ = tree_popup_height();
        popup_scroll_->set_metrics(popup_content_height(), popup_viewport_height_);
        reveal_popup_selected();
        popup_hovered_index_ = -1;
        sync_portal();
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }

    void Select::close() {
        close_with_revert(true);
    }

    void Select::close_with_revert(const bool revert) {
        const auto committed = open_committed_index_;
        open_committed_index_.reset();
        if (!open_) {
            return;
        }
        open_ = false;
        pressed_ = false;
        popup_hovered_index_ = -1;
        focus_.reset_typeahead();
        close_portal();
        if (revert) {
            if (committed.has_value()) {
                if (*committed != selected_index_) {
                    preview_selected_index(*committed);
                }
            }
            else if (selected_index_ != -1) {
                // Opened with no committed selection: cancel restores placeholder.
                preview_selected_index(-1);
            }
        }
        popup_scroll_->reset();
        popup_viewport_height_ = 0.0F;
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }

    auto Select::is_open() const -> bool {
        return open_;
    }

    void Select::set_disabled(const bool disabled) {
        if (disabled_ == disabled) {
            return;
        }
        disabled_ = disabled;
        if (disabled_) {
            close();
            focused_ = false;
            hovered_ = false;
            pressed_ = false;
            if (is_inside_tree() && get_tree()->focused_node() == this) {
                get_tree()->set_focus(nullptr);
            }
        }
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }

    auto Select::disabled() const -> bool {
        return disabled_;
    }

    void Select::set_on_change(std::function<void(int)> callback) {
        on_change_ = std::move(callback);
    }

    auto Select::selection_changed() const -> const reactive::Event<int>& {
        return selection_changed_;
    }

    void Select::set_theme(theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        system_explicit_ = true;
        theme_view_ = theme;
        apply_text_styles();
        refresh_portal();
        mark_layout_dirty();
    }

    auto Select::theme_ref() const -> const theme::NanTheme& {
        return theme_view_;
    }

    void Select::set_override(theme::SelectRecipeRule rule) {
        override_ = std::move(rule);
        apply_text_styles();
        refresh_portal();
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::layout);
    }

    auto Select::visual_state() const -> theme::SelectVisualState {
        auto state = theme::SelectVisualState::normal;
        if (disabled_) {
            state = state | theme::SelectVisualState::disabled;
        }
        else {
            if (focused_) {
                state = state | theme::SelectVisualState::focused;
            }
            if (hovered_) {
                state = state | theme::SelectVisualState::hovered;
            }
            if (pressed_) {
                state = state | theme::SelectVisualState::pressed;
            }
        }
        return state;
    }

    auto Select::resolved_style() const -> theme::ResolvedSelectStyle {
        auto style = theme::resolve_select(*system_, appearance_, visual_state());
        if (override_) {
            theme::apply_rule(*system_, appearance_, style, *override_);
        }
        return style;
    }

    void Select::set_text_pipeline(text::TextPipeline pipeline) {
        explicit_text_pipeline_ = pipeline;
        value_text_.set_text_pipeline(pipeline);
        for (auto& text: option_texts_) {
            text->set_text_pipeline(pipeline);
        }
        refresh_portal();
        mark_layout_dirty();
    }

    void Select::apply_default_text_pipeline(const text::TextPipeline& pipeline) {
        default_text_pipeline_ = pipeline;
        value_text_.apply_default_text_pipeline(pipeline);
        for (auto& text: option_texts_) {
            text->apply_default_text_pipeline(pipeline);
        }
        refresh_portal();
        mark_layout_dirty();
    }

    void Select::apply_font_context(text::FontContext& context) {
        font_context_ = &context;
        value_text_.apply_font_context(context);
        for (auto& text: option_texts_) {
            text->apply_font_context(context);
        }
        refresh_portal();
        mark_layout_dirty();
    }

    void Select::on_style_context_changed(const theme::ResolvedStyleContext&) {
        apply_text_styles();
        refresh_portal();
        mark_layout_dirty();
    }

    void Select::on_theme_changed(const theme::ThemeManager& manager) {
        appearance_ = manager.appearance();
        if (!system_explicit_) {
            system_ = manager.design_system_shared();
            theme_view_ = theme::NanTheme {system_->tokens, system_->palette(appearance_)};
        }
        apply_text_styles();
        refresh_portal();
        mark_layout_dirty();
    }

    auto Select::z_index_hint() const -> int {
        return open_ ? 1 : 0;
    }

    auto Select::global_bounds() const -> foundation::NanRect {
        if (!open_ || portal_handle_ != nullptr) {
            const auto style = resolved_style();
            return render::world_bounds_from_local(
                global_transform(),
                foundation::NanRect::from_xywh(0.0F, 0.0F, width(), style.metrics.height)
            );
        }
        const auto style = resolved_style();
        const auto extended = foundation::NanRect::from_xywh(
            0.0F,
            0.0F,
            width(),
            style.metrics.height + style.metrics.gap + tree_popup_height()
        );
        return render::world_bounds_from_local(global_transform(), extended);
    }

    auto Select::contains_point(const foundation::NanPoint local_point) const -> bool {
        const auto style = resolved_style();
        if (local_point.get_x() >= 0.0F && local_point.get_x() <= width()
            && local_point.get_y() >= 0.0F && local_point.get_y() <= style.metrics.height)
        {
            return true;
        }
        if (!open_ || portal_handle_ != nullptr) {
            return false;
        }
        const float popup_top = style.metrics.height + style.metrics.gap;
        const float popup_bottom = popup_top + tree_popup_height();
        return local_point.get_x() >= 0.0F && local_point.get_x() <= width()
            && local_point.get_y() >= popup_top && local_point.get_y() <= popup_bottom;
    }

    auto Select::is_focusable() const -> bool {
        return !disabled_ && !options_.empty();
    }

    void Select::sync_roving() {
        focus_.set_movement(RovingMovement::selection_only);
        focus_.set_orientation(RovingOrientation::vertical);
        const auto& options = options_;
        focus_.sync(options.size(), {}, [&options](std::size_t index) -> std::string_view {
            return options[index];
        });
        focus_.set_active_index(selected_index_);
    }

    auto Select::on_input(scene::InputEvent& event) -> bool {
        if (event.type() == scene::EventType::focus_enter) {
            focused_ = !disabled_;
            mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
            return false;
        }
        if (event.type() == scene::EventType::focus_leave) {
            focused_ = false;
            pressed_ = false;
            close();
            mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
            return false;
        }
        if (disabled_) {
            return false;
        }
        if (event.type() == scene::EventType::mouse_enter
            || event.type() == scene::EventType::mouse_move)
        {
            if (event.type() == scene::EventType::mouse_move) {
                const auto local =
                    to_local(static_cast<scene::MouseMoveEvent&>(event).screen_pos());
                const auto style = resolved_style();
                if (open_ && portal_handle_ == nullptr) {
                    const int hovered_option = hit_option(local.get_y());
                    if (hovered_option != popup_hovered_index_) {
                        popup_hovered_index_ = hovered_option;
                        mark_paint_dirty();
                    }
                }
                if (local.get_y() < 0.0F || local.get_y() > style.metrics.height) {
                    if (hovered_ || pressed_) {
                        hovered_ = false;
                        pressed_ = false;
                        mark_paint_dirty();
                    }
                    return false;
                }
            }
            if (!hovered_) {
                hovered_ = true;
                mark_paint_dirty();
            }
            return false;
        }
        if (event.type() == scene::EventType::mouse_leave) {
            if (hovered_ || pressed_ || popup_hovered_index_ >= 0) {
                hovered_ = false;
                pressed_ = false;
                popup_hovered_index_ = -1;
                mark_paint_dirty();
            }
            return false;
        }
        if (event.type() == scene::EventType::mouse_wheel) {
            auto& wheel = static_cast<scene::MouseWheelEvent&>(event);
            if (!open_ || portal_handle_ != nullptr) {
                return false;
            }
            const auto local = to_local(wheel.screen_pos());
            const auto style = resolved_style();
            const float popup_top = style.metrics.height + style.metrics.gap;
            const float popup_bottom = popup_top + tree_popup_height();
            if (local.get_x() < 0.0F || local.get_x() > width() || local.get_y() < popup_top
                || local.get_y() > popup_bottom)
            {
                return false;
            }
            const float before = popup_scroll_->offset();
            popup_scroll_->scroll_by(
                -wheel.delta().get_y() * std::max(1.0F, style.metrics.min_height)
            );
            if (popup_scroll_->offset() != before) {
                popup_hovered_index_ = hit_option(local.get_y());
                mark_paint_dirty();
            }
            event.accept();
            return true;
        }
        if (event.type() == scene::EventType::mouse_button) {
            auto& mouse = static_cast<scene::MouseButtonEvent&>(event);
            if (mouse.button() != scene::MouseButtonEvent::Button::left) {
                return false;
            }
            if (!mouse.is_pressed()) {
                if (pressed_) {
                    pressed_ = false;
                    mark_paint_dirty();
                }
                return false;
            }
            pressed_ = true;
            hovered_ = true;
            mark_paint_dirty();
            const auto local = to_local(mouse.screen_pos());
            if (open_) {
                if (portal_handle_ != nullptr) {
                    close();
                }
                else {
                    const int hit = hit_option(local.get_y());
                    if (hit >= 0) {
                        select(hit);
                    }
                    else {
                        close();
                    }
                }
            }
            else if (local.get_y() >= 0.0F && local.get_y() <= resolved_style().metrics.height) {
                open();
            }
            event.accept();
            return true;
        }
        if (event.type() == scene::EventType::key) {
            auto& key = static_cast<scene::KeyEvent&>(event);
            if (!key.is_press_or_repeat()) {
                return false;
            }
            if (key.is_pressed() && key.logical_key() == foundation::LogicalKey::escape && open_) {
                close();
                event.accept();
                return true;
            }
            if (key.is_pressed()
                && (key.logical_key() == foundation::LogicalKey::enter
                    || key.logical_key() == foundation::LogicalKey::space))
            {
                if (open_) {
                    select(has_selection() ? selected_index_ : 0);
                }
                else {
                    open();
                }
                event.accept();
                return true;
            }
            if (!open_ && key.is_pressed() && !options_.empty()
                && (key.logical_key() == foundation::LogicalKey::up
                    || key.logical_key() == foundation::LogicalKey::down))
            {
                if (!has_selection()) {
                    // 无选中时的对称落位：Down 选首项、Up 选末项。
                    select(
                        key.logical_key() == foundation::LogicalKey::down
                            ? 0
                            : static_cast<int>(options_.size()) - 1
                    );
                }
                else {
                    // 已有选中时关闭态按 Up/Down 仅打开弹层，不意外改写当前选项。
                    open();
                }
                event.accept();
                return true;
            }
            if (open_ && !options_.empty()) {
                if (key.logical_key() == foundation::LogicalKey::page_up
                    || key.logical_key() == foundation::LogicalKey::page_down)
                {
                    const bool down = key.logical_key() == foundation::LogicalKey::page_down;
                    const auto style = resolved_style();
                    const float row = std::max(0.0F, style.metrics.min_height);
                    const float content = popup_content_height();
                    const float viewport = popup_viewport_height_;
                    int target = selected_index_;
                    if (viewport <= 0.0F || content <= viewport) {
                        target = down ? static_cast<int>(options_.size()) - 1 : 0;
                    }
                    else {
                        const float budget = std::max(row, viewport - row);
                        float travelled = 0.0F;
                        int index = target;
                        while (true) {
                            index += down ? 1 : -1;
                            if (index < 0 || static_cast<std::size_t>(index) >= options_.size()) {
                                break;
                            }
                            travelled += row;
                            target = index;
                            if (travelled >= budget) {
                                break;
                            }
                        }
                    }
                    if (target >= 0) {
                        preview_selected_index(target);
                    }
                    event.accept();
                    return true;
                }
                // 弹出列表的漫游：selection_only（焦点留在触发字段上），垂直方向，
                // 方向键 / Home / End 统一交给共享设施。
                sync_roving();
                const auto intent = focus_.handle_key(key);
                if (intent.has_value()) {
                    if (intent->selection_follows_focus) {
                        preview_selected_index(intent->index);
                    }
                    event.accept();
                    return true;
                }
            }
            return false;
        }
        if (event.type() == scene::EventType::text_input && open_ && !options_.empty()) {
            // 弹出列表打开时按字母跳转（typeahead）。
            sync_roving();
            const auto intent = focus_.handle_text(static_cast<scene::TextInputEvent&>(event));
            if (intent.has_value()) {
                if (intent->selection_follows_focus) {
                    preview_selected_index(intent->index);
                }
                event.accept();
                return true;
            }
            return false;
        }
        return false;
    }

    void Select::on_draw(render::DrawContext& context) {
        const auto style = resolved_style();
        const auto world = render::world_bounds_from_local(context.world_transform(), local_rect());
        const float opacity = context.opacity();

        apply_text_styles();

        // 触发字段。
        const auto field = foundation::NanRect::from_xywh(
            world.get_left(),
            world.get_top(),
            world.get_width(),
            context.logical_to_screen(style.metrics.height)
        );
        primitives::BoxPainter::paint(context, field, style.container, opacity);

        (void)value_text_.measure_layout(foundation::NanLayoutConstraints::loose());
        const float value_height = context.logical_to_screen(value_text_.measured_text_height());
        const auto value_pos = foundation::NanPoint(
            field.get_left() + context.logical_to_screen(style.metrics.padding_x),
            field.get_top() + (field.get_height() - value_height) * 0.5F
        );
        value_text_.draw_at(context, value_pos);

        // 折叠箭头（右端）。
        const float cx = field.get_right() - context.logical_to_screen(style.metrics.padding_x);
        const float cy = field.get_top() + field.get_height() * 0.5F;
        const float arm = context.logical_to_screen(4.0F);
        const auto arrow_color = style.value.color.with_alpha(style.value.color.alpha() * opacity);
        context.device().draw_line(
            foundation::NanPoint(cx - arm, cy - arm * 0.5F),
            foundation::NanPoint(cx, cy + arm * 0.5F),
            context.logical_to_screen(1.5F),
            arrow_color
        );
        context.device().draw_line(
            foundation::NanPoint(cx, cy + arm * 0.5F),
            foundation::NanPoint(cx + arm, cy - arm * 0.5F),
            context.logical_to_screen(1.5F),
            arrow_color
        );

        // 弹出列表（树内回退；portal 托管时由 SelectPopup 自己绘制）。
        if (open_ && portal_handle_ == nullptr) {
            const float logical_popup_h = tree_popup_height();
            const auto popup_h = context.logical_to_screen(logical_popup_h);
            const float row_h = context.logical_to_screen(style.metrics.min_height);
            const float gap = context.logical_to_screen(style.metrics.gap);
            const float popup_top = field.get_bottom() + gap;
            const auto popup = foundation::NanRect::from_xywh(
                field.get_left(),
                popup_top,
                field.get_width(),
                popup_h
            );
            // PopupScrollState 始终使用逻辑像素，避免高 DPI 下把 offset 二次放大。
            popup_scroll_->set_metrics(popup_content_height(), logical_popup_h);
            popup_viewport_height_ = logical_popup_h;
            auto clip = context.clip().push(popup);
            primitives::BoxPainter::paint(context, popup, style.popup, opacity);
            const float offset = context.logical_to_screen(popup_scroll_->offset());

            for (std::size_t i = 0; i < option_texts_.size(); ++i) {
                const float top = popup.get_top() + row_h * static_cast<float>(i) - offset;
                if (top + row_h < popup.get_top() || top > popup.get_bottom()) {
                    continue;
                }
                if (static_cast<int>(i) == popup_hovered_index_) {
                    auto hover = style.popup;
                    hover.fill = style.option_hover_fill;
                    hover.border = style.option_hover_fill.with_alpha(0.0F);
                    hover.border_width = 0.0F;
                    hover.radius = 0.0F;
                    primitives::BoxPainter::paint_fill(
                        context,
                        foundation::NanRect::from_xywh(
                            popup.get_left(),
                            top,
                            popup.get_width(),
                            row_h
                        ),
                        hover,
                        opacity
                    );
                }
                (void)option_texts_[i]->measure_layout(foundation::NanLayoutConstraints::loose());
                const float option_height =
                    context.logical_to_screen(option_texts_[i]->measured_text_height());
                const auto pos = foundation::NanPoint(
                    popup.get_left() + context.logical_to_screen(style.metrics.padding_x),
                    top + (row_h - option_height) * 0.5F
                );
                option_texts_[i]->draw_at(context, pos);
            }
        }

        if (focused_ && !disabled_ && style.focus.width > 0.0F
            && primitives::focus_hint_visible(*this))
        {
            primitives::FocusRingPainter::paint(
                context,
                field,
                style.focus,
                opacity,
                style.container.radius
            );
        }
    }

    void Select::on_process(const float dt) {
        // typeahead 缓冲按时间衰减。
        focus_.advance_time(dt);
        if (const auto ms = focus_.remaining_typeahead_ms()) {
            request_wakeup_after_ms(*ms);
        }
        if (open_) {
            sync_portal();
        }
    }

    void Select::on_exit_tree() {
        close();
        font_context_ = nullptr;
        default_text_pipeline_.reset();
        value_text_.clear_font_context();
        for (auto& text: option_texts_) {
            if (text) {
                text->clear_font_context();
            }
        }
        scene::NanControl::on_exit_tree();
    }

    void Select::set_overlay_service(scene::OverlayHost* host) noexcept {
        overlay_service_ =
            host != nullptr ? host->weak_self() : std::weak_ptr<scene::OverlayHost> {};
    }

    auto Select::resolve_overlay_host() -> std::shared_ptr<scene::OverlayHost> {
        if (auto injected = overlay_service_.lock()) {
            return injected;
        }
        for (auto* node = parent(); node != nullptr; node = node->parent()) {
            auto* node_2d = node->as_node2d();
            auto* stack = node_2d != nullptr ? node_2d->as_layer_stack() : nullptr;
            if (stack == nullptr) {
                continue;
            }
            if (auto* host = stack->as_overlay_host(); host != nullptr) {
                return host->weak_self().lock();
            }
        }
        return nullptr;
    }

    void Select::sync_portal() {
        if (!open_) {
            close_portal();
            return;
        }
        auto host = resolve_overlay_host();
        if (host == nullptr || options_.empty()) {
            close_portal();
            return;
        }
        const auto viewport_size = host->viewport_size();
        const auto style = resolved_style();
        // 触发字段的可见高度是配方 metrics.height；根节点被宿主拉伸时控制矩形会比
        // 字段高得多，用控制 bounds 会误判“下方没有空间”而只显示 1px。
        const auto field_bounds = scene::NanControl::global_bounds();
        const auto anchor = foundation::NanRect::from_xywh(
            field_bounds.get_left(),
            field_bounds.get_top(),
            field_bounds.get_width(),
            style.metrics.height
        );
        if (!viewport_size.is_valid() || !anchor.is_valid() || width() <= 0.0F) {
            return;
        }
        if (portal_handle_ != nullptr && !portal_handle_->mounted()) {
            close_portal();
        }
        if (portal_handle_ != nullptr && anchor == portal_anchor_
            && viewport_size == portal_viewport_)
        {
            return;
        }

        const auto viewport =
            foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), viewport_size);
        const auto viewport_padding =
            std::max(0.0F, std::min(style.metrics.padding_x, viewport_size.get_height() * 0.5F));

        /// Measure the popup under the shared height budget and get its anchored rect.
        const auto place_popup = [&](const std::shared_ptr<SelectPopup>& popup) {
            popup->set_budget_height(0.0F);
            popup->set_max_list_height(max_list_height_);
            const auto ideal = popup->measure_layout(foundation::NanLayoutConstraints::loose());
            if (!ideal.is_valid()) {
                return std::pair<foundation::NanSize, foundation::NanRect> {};
            }
            const auto budget = internal::resolve_popup_placement(
                anchor,
                viewport,
                OverlayPlacement::bottom,
                style.metrics.gap,
                viewport_padding,
                ideal.get_height(),
                max_list_height_
            );
            popup->set_budget_height(budget.surface_height);
            const auto size = popup->measure_layout(
                foundation::NanLayoutConstraints {
                    .min_width = 0.0F,
                    .max_width = std::max(
                        internal::kMinimumPopupExtent,
                        viewport.get_width() - viewport_padding * 2.0F
                    ),
                    .min_height = 0.0F,
                    .max_height = budget.surface_height,
                }
            );
            if (!size.is_valid()) {
                return std::pair<foundation::NanSize, foundation::NanRect> {};
            }
            auto options = internal::AnchoredPositionOptions {
                .placement = budget.placement,
                .alignment = OverlayAlignment::start,
                .gap = style.metrics.gap,
                .viewport_padding = viewport_padding,
                .flip = false, // vertical side already chosen by the budget
            };
            const auto position =
                internal::position_anchored_overlay(anchor, size, viewport, options);
            popup_viewport_height_ = size.get_height();
            popup_scroll_->set_metrics(popup_content_height(), size.get_height());
            return std::pair<foundation::NanSize, foundation::NanRect> {size, position.rect};
        };

        // Move the existing popup instead of rebuilding it: while the page scrolls
        // the anchor changes every frame, and a rebuild would re-create every option
        // text object each time. Only opening or a content change recreates the popup.
        if (auto popup_base = portal_popup_.lock();
            popup_base != nullptr && portal_handle_ != nullptr)
        {
            auto popup = std::static_pointer_cast<SelectPopup>(popup_base);
            const auto [popup_size, popup_rect] = place_popup(popup);
            if (!popup_size.is_valid() || !popup_rect.is_valid()) {
                return;
            }
            if (portal_set_selected_) {
                portal_set_selected_(selected_index_);
            }
            popup->set_position(popup_rect.get_top_left());
            popup->layout_to(
                foundation::NanRect::from_origin_size(popup_rect.get_top_left(), popup_size)
            );
            portal_anchor_ = anchor;
            portal_viewport_ = viewport_size;
            return;
        }

        close_portal();
        const auto& context = resolved_style_context();
        const auto& option_font =
            option_texts_.empty() ? value_text_.font() : option_texts_.front()->font();
        auto self = std::static_pointer_cast<Select>(shared_from_this());
        auto popup = std::make_shared<SelectPopup>(
            width(),
            options_,
            style,
            explicit_text_pipeline_
                ? *explicit_text_pipeline_
                : (default_text_pipeline_ ? *default_text_pipeline_ : value_text_.text_pipeline()),
            explicit_text_pipeline_.has_value(),
            font_context_,
            make_text_style(context, style.option, option_font),
            make_text_style(context, style.option_selected, option_font),
            selected_index_,
            std::weak_ptr<Select>(self),
            [weak = std::weak_ptr<Select>(self)](const int index) {
                if (auto select = weak.lock()) {
                    select->select(index);
                }
            }
        );
        popup->set_max_list_height(max_list_height_);
        const auto [popup_size, popup_rect] = place_popup(popup);
        if (!popup_size.is_valid() || !popup_rect.is_valid()) {
            return;
        }
        popup->set_position(popup_rect.get_top_left());
        popup->layout_to(
            foundation::NanRect::from_origin_size(popup_rect.get_top_left(), popup_size)
        );

        auto dismiss = std::make_shared<internal::DismissLayer>(
            [weak = std::weak_ptr<Select>(self)](const internal::DismissReason) {
                if (auto select = weak.lock()) {
                    select->close();
                }
            }
        );
        dismiss->set_content(popup);
        portal_popup_ = popup;
        portal_set_selected_ = [weak = std::weak_ptr<SelectPopup>(popup)](const int index) {
            if (auto popup_ptr = weak.lock()) {
                popup_ptr->set_selected(index);
            }
        };
        // 模态内容里再展开的下拉必须压过模态遮罩，否则会被埋掉且点不到。
        // 自己若位于别的浮层里（例如 Dialog 打开时下拉），就把新浮层登记为它的子层：
        // 外层收起时内层会随之关闭，不会留下指向已消失锚点的孤儿。
        const auto parent_id = host->overlay_containing(*this);
        const auto level =
            parent_id != 0 ? scene::OverlayLevel::nested_popup : scene::OverlayLevel::popup;
        portal_handle_ = std::make_unique<scene::OverlayHandle>(
            host->present(std::move(dismiss), {.level = level, .parent = parent_id})
        );
        portal_anchor_ = anchor;
        portal_viewport_ = viewport_size;
    }

    void Select::refresh_portal() {
        if (!open_) {
            return;
        }
        close_portal();
        sync_portal();
        if (portal_handle_ == nullptr) {
            popup_viewport_height_ = tree_popup_height();
            popup_scroll_->set_metrics(popup_content_height(), popup_viewport_height_);
            reveal_popup_selected();
        }
    }

    void Select::close_portal() {
        if (portal_handle_ != nullptr) {
            portal_handle_->close();
            portal_handle_.reset();
        }
        portal_popup_.reset();
        portal_set_selected_ = nullptr;
        portal_anchor_ = foundation::NanRect {};
        portal_viewport_ = foundation::NanSize {};
    }

    auto Select::on_measure(const foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        const auto style = resolved_style();
        apply_text_styles();
        float max_width = style.metrics.preferred_width;
        (void)value_text_.measure_layout(foundation::NanLayoutConstraints::loose());
        max_width =
            std::max(max_width, value_text_.measured_text_width() + style.metrics.padding_x * 2.0F);
        for (auto& text: option_texts_) {
            (void)text->measure_layout(foundation::NanLayoutConstraints::loose());
            max_width =
                std::max(max_width, text->measured_text_width() + style.metrics.padding_x * 2.0F);
        }
        return constraints.constrain(foundation::NanSize(max_width, style.metrics.height));
    }

    auto Select::semantics_properties() const -> semantics::Properties {
        const bool interactive = !disabled_ && !options_.empty();
        return {
            .role = semantics::Role::combobox,
            .label = has_selection() ? std::string(selected_label()) : std::string(placeholder_),
            .value = has_selection() ? std::to_string(selected_index_) : std::string {},
            .state =
                {
                    .focusable = interactive,
                    .focused = focused_,
                    .disabled = disabled_,
                    .expanded = open_,
                },
            .actions = interactive ? (semantics::Action::focus | semantics::Action::activate
                                      | semantics::Action::increment | semantics::Action::decrement
                                      | semantics::Action::set_value)
                                   : semantics::Action::none,
        };
    }

    auto Select::on_semantics_action(const semantics::ActionRequest& request) -> bool {
        if (disabled_ || options_.empty()) {
            return false;
        }
        if (request.action == semantics::Action::activate) {
            if (open_) {
                close();
            }
            else {
                open();
            }
            return true;
        }
        if (request.action == semantics::Action::increment) {
            select(has_selection() ? selected_index_ + 1 : 0);
            return true;
        }
        if (request.action == semantics::Action::decrement) {
            select(has_selection() ? selected_index_ - 1 : static_cast<int>(options_.size()) - 1);
            return true;
        }
        if (request.action != semantics::Action::set_value) {
            return false;
        }
        int requested = 0;
        const char* begin = request.value.data();
        const char* end = begin + request.value.size();
        const auto [parsed, error] = std::from_chars(begin, end, requested);
        // Empty / negative / out-of-range values are rejected: set_value is not a
        // backdoor for clear_selection() (which is silent and programmatic only).
        if (error != std::errc {} || parsed != end || requested < 0
            || static_cast<std::size_t>(requested) >= options_.size())
        {
            return false;
        }
        select(requested);
        return true;
    }

    void Select::rebuild_texts() {
        value_text_.set_text(has_selection() ? std::string(selected_label()) : placeholder_);
        option_texts_.clear();
        option_texts_.reserve(options_.size());
        for (const auto& option: options_) {
            auto text = std::make_shared<primitives::Text>(option);
            if (explicit_text_pipeline_) {
                text->set_text_pipeline(*explicit_text_pipeline_);
            }
            else {
                if (default_text_pipeline_) {
                    text->apply_default_text_pipeline(*default_text_pipeline_);
                }
                if (font_context_ != nullptr) {
                    text->apply_font_context(*font_context_);
                }
            }
            option_texts_.push_back(std::move(text));
        }
    }

    void Select::apply_text_styles() {
        const auto style = resolved_style();
        const auto& context = resolved_style_context();
        value_text_.set_text(has_selection() ? std::string(selected_label()) : placeholder_);
        const auto& value_type = has_selection() ? style.value : style.placeholder;
        const auto value_style = make_text_style(context, value_type, value_text_.font());
        if (!value_text_.style().approx_equals(value_style)) {
            value_text_.set_style(value_style);
        }
        for (std::size_t i = 0; i < option_texts_.size(); ++i) {
            const auto& type =
                static_cast<int>(i) == selected_index_ ? style.option_selected : style.option;
            const auto option_style = make_text_style(context, type, option_texts_[i]->font());
            if (!option_texts_[i]->style().approx_equals(option_style)) {
                option_texts_[i]->set_style(option_style);
            }
        }
    }

    auto Select::hit_option(const float local_y) const -> int {
        const auto style = resolved_style();
        const float popup_top = style.metrics.height + style.metrics.gap;
        const float popup_bottom = popup_top + tree_popup_height();
        const float row_h = style.metrics.min_height;
        if (local_y < popup_top || local_y > popup_bottom || row_h <= 0.0F) {
            return -1;
        }
        const int index = static_cast<int>((local_y - popup_top + popup_scroll_->offset()) / row_h);
        if (index < 0 || index >= static_cast<int>(options_.size())) {
            return -1;
        }
        return index;
    }
} // namespace nandina::widget
