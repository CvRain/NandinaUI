//
// widget/tooltip - hover-triggered floating hint over a trigger control.
//

#include "tooltip.hpp"

#include "internal/text_style_bridge.hpp"

#include "../render/draw_context.hpp"
#include "../scene/input_event.hpp"
#include "../scene/overlay_host.hpp"
#include "../scene/scene_tree.hpp"
#include "../theme/theme_manager.hpp"
#include "internal/anchored_positioner.hpp"
#include "primitives/box_painter.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace nandina::widget
{
    namespace
    {
        /// The width limit applies to the whole bubble, independently of the trigger.
        [[nodiscard]] auto measure_tooltip_bubble(
            primitives::Text& text,
            const theme::ResolvedTooltipStyle& style,
            const float max_width,
            const foundation::NanLayoutConstraints constraints
        ) -> foundation::NanSize {
            const float padding = style.metrics.padding_x * 2.0F;
            auto budget = foundation::NanLayoutConstraints::loose();
            if (max_width > 0.0F) {
                const float available = std::min(max_width, constraints.max_width);
                if (available <= padding) {
                    return foundation::NanSize(available, style.metrics.min_height);
                }
                budget.max_width = available - padding;
                budget.max_height = constraints.max_height;
            }
            (void)text.measure_layout(budget);
            const float width = text.measured_text_width() + padding;
            const float height = max_width > 0.0F
                ? std::max(style.metrics.min_height, text.measured_text_height())
                : style.metrics.min_height;
            return foundation::NanSize(
                max_width > 0.0F ? std::min(max_width, width) : width,
                height
            );
        }

        /// Shared bubble painting for the detached (in-tree) and portal paths so the
        /// two cannot drift apart.
        void paint_tooltip_bubble(
            render::DrawContext& context,
            const foundation::NanRect& world,
            const theme::ResolvedTooltipStyle& style,
            primitives::Text& text,
            const float max_width
        ) {
            primitives::BoxPainter::paint(context, world, style.container, context.opacity());
            const float padding = context.logical_to_screen(style.metrics.padding_x);
            if (max_width > 0.0F && world.get_width() <= 2 * padding) {
                return;
            }
            // Even one grapheme can exceed the available width. Ellipsis does not clip ink.
            auto clip = max_width > 0.0F
                ? context.clip().push(world.inset_by(foundation::NanInsets::horizontal(padding)))
                : render::ClipStack::Guard {nullptr, false};
            const float text_width = context.logical_to_screen(text.measured_text_width());
            const float text_height = context.logical_to_screen(text.measured_text_height());
            const float centered_x = (world.get_width() - text_width) * 0.5F;
            const float centered_y = (world.get_height() - text_height) * 0.5F;
            const float offset_x = max_width > 0.0F ? std::max(padding, centered_x) : centered_x;
            const float offset_y = max_width > 0.0F ? std::max(0.0F, centered_y) : centered_y;
            text.draw_at(
                context,
                foundation::NanPoint(world.get_left() + offset_x, world.get_top() + offset_y)
            );
        }

        /// Portal-hosted tooltip bubble. Presentational only: it must never take
        /// pointer hits, otherwise a bubble that overlaps its trigger would steal
        /// clicks from it.
        class TooltipBubble final: public scene::NanControl {
        public:
            TooltipBubble(
                std::string text,
                theme::ResolvedTooltipStyle style,
                const text::TextPipeline& pipeline,
                text::TextStyle text_style,
                float max_width
            ):
                text_(std::move(text)),
                style_(std::move(style)),
                max_width_(max_width) {
                text_.set_text_pipeline(pipeline);
                // The resolved label style must travel with the bubble, otherwise it
                // would render with the default TextStyle instead of the tooltip's
                // colour, font size and font family.
                text_.set_style(std::move(text_style));
            }

            [[nodiscard]] auto contains_point(foundation::NanPoint) const -> bool override {
                return false;
            }

        protected:
            [[nodiscard]] auto on_measure(foundation::NanLayoutConstraints constraints)
                -> foundation::NanSize override {
                return constraints.constrain(
                    measure_tooltip_bubble(text_, style_, max_width_, constraints)
                );
            }

            void on_draw(render::DrawContext& context) override {
                const auto world =
                    render::world_bounds_from_local(context.world_transform(), local_rect());
                paint_tooltip_bubble(context, world, style_, text_, max_width_);
            }

        private:
            primitives::Text text_;
            theme::ResolvedTooltipStyle style_;
            float max_width_;
        };

    } // namespace

    Tooltip::~Tooltip() = default;

    Tooltip::Tooltip(
        std::string text,
        std::shared_ptr<scene::NanControl> trigger,
        theme::NanTheme theme
    ):
        text_(std::move(text)) {
        system_ = theme::design_system_shared_from_theme(theme);
        theme_view_ = theme;
        if (trigger) {
            set_trigger(std::move(trigger));
        }
        apply_text_style();
    }

    auto Tooltip::create(
        std::string text,
        std::shared_ptr<scene::NanControl> trigger,
        theme::NanTheme theme
    ) -> std::shared_ptr<Tooltip> {
        return std::make_shared<Tooltip>(std::move(text), std::move(trigger), theme);
    }

    void Tooltip::set_text(std::string text) {
        text_.set_text(std::move(text));
        apply_text_style();
        refresh_portal();
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto Tooltip::text() const -> std::string_view {
        return text_.text();
    }

    auto Tooltip::set_trigger(std::shared_ptr<scene::NanControl> trigger) -> Tooltip& {
        if (!trigger) {
            throw std::runtime_error("Tooltip::set_trigger: trigger is null");
        }
        auto current = trigger_.lock();
        if (current != trigger) {
            const bool interaction_driven = hovered_ || keyboard_focus_;
            hovered_ = false;
            focus_within_ = false;
            keyboard_focus_ = false;
            suppressed_ = false;
            hover_time_ = 0.0F;
            if (visible_ && interaction_driven) {
                visible_ = false;
                close_portal();
                mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
            }
        }
        trigger_ = trigger;
        replace_child(current.get(), std::move(trigger));
        sync_portal();
        mark_layout_dirty();
        return *this;
    }

    void Tooltip::set_placement(const Placement placement) {
        placement_ = placement;
        sync_portal();
        mark_dirty(scene::DirtyFlags::paint);
    }

    auto Tooltip::placement() const -> Placement {
        return placement_;
    }

    auto Tooltip::set_bubble_max_width(const float width) -> Tooltip& {
        if (!std::isfinite(width) || width < 0.0F) {
            throw std::invalid_argument("tooltip bubble max width must be finite and non-negative");
        }
        if (bubble_max_width_ != width) {
            bubble_max_width_ = width;
            refresh_portal();
            mark_dirty(scene::DirtyFlags::paint);
        }
        return *this;
    }

    auto Tooltip::bubble_max_width() const -> float {
        return bubble_max_width_;
    }

    void Tooltip::set_max_lines(const int lines) {
        if (lines < 0) {
            throw std::invalid_argument("tooltip max lines must be non-negative");
        }
        if (max_lines_ != lines) {
            max_lines_ = lines;
            refresh_portal();
            mark_dirty(scene::DirtyFlags::paint);
        }
    }

    auto Tooltip::max_lines() const -> int {
        return max_lines_;
    }

    void Tooltip::set_delay(const float seconds) {
        if (!std::isfinite(seconds) || seconds < 0.0F) {
            throw std::invalid_argument("tooltip delay must be finite and non-negative");
        }
        delay_ = seconds;
    }

    auto Tooltip::delay() const -> float {
        return delay_;
    }

    auto Tooltip::visible() const -> bool {
        return visible_;
    }

    void Tooltip::show() {
        if (visible_) {
            return;
        }
        visible_ = true;
        // 程序化显示覆盖此前 Escape 的关闭意图。
        suppressed_ = false;
        sync_portal();
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }

    void Tooltip::hide() {
        if (!visible_) {
            return;
        }
        visible_ = false;
        // 主动关闭后保持关闭，直到焦点/悬停重新进入触发控件；否则下一帧的
        // hover/focus 状态会立刻把气泡弹回来（Escape 因此无法生效）。
        suppressed_ = true;
        close_portal();
        hover_time_ = 0.0F;
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }

    void Tooltip::on_exit_tree() {
        // The portal bubble lives in the overlay layer rather than under this
        // subtree, so an unmounted tooltip must release it explicitly.
        visible_ = false;
        hovered_ = false;
        focus_within_ = false;
        keyboard_focus_ = false;
        suppressed_ = false;
        hover_time_ = 0.0F;
        close_portal();
    }

    void Tooltip::set_theme(theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        system_explicit_ = true;
        theme_view_ = theme;
        apply_text_style();
        refresh_portal();
        mark_layout_dirty();
    }

    auto Tooltip::theme_ref() const -> const theme::NanTheme& {
        return theme_view_;
    }

    void Tooltip::set_override(theme::TooltipRecipeRule rule) {
        override_ = std::move(rule);
        apply_text_style();
        refresh_portal();
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::layout);
    }

    auto Tooltip::resolved_style() const -> theme::ResolvedTooltipStyle {
        auto style = theme::resolve_tooltip(*system_, appearance_);
        if (override_) {
            theme::apply_rule(*system_, appearance_, style, *override_);
        }
        return style;
    }

    void Tooltip::set_text_pipeline(text::TextPipeline pipeline) {
        text_.set_text_pipeline(std::move(pipeline));
        mark_layout_dirty();
    }

    void Tooltip::apply_default_text_pipeline(const text::TextPipeline& pipeline) {
        text_.apply_default_text_pipeline(pipeline);
        mark_layout_dirty();
    }

    void Tooltip::apply_font_context(text::FontContext& context) {
        text_.apply_font_context(context);
        mark_layout_dirty();
    }

    void Tooltip::on_style_context_changed(const theme::ResolvedStyleContext&) {
        apply_text_style();
        refresh_portal();
        mark_layout_dirty();
    }

    void Tooltip::on_theme_changed(const theme::ThemeManager& manager) {
        appearance_ = manager.appearance();
        if (!system_explicit_) {
            system_ = manager.design_system_shared();
            theme_view_ = theme::NanTheme {system_->tokens, system_->palette(appearance_)};
        }
        apply_text_style();
        refresh_portal();
        mark_layout_dirty();
    }

    auto Tooltip::on_input_capture(scene::InputEvent& event) -> bool {
        // 在捕获阶段观察焦点进出，确保即便是消费焦点事件的自定义子控件也能触发。
        if (event.type() == scene::EventType::focus_enter) {
            focus_within_ = true;
            const bool pointer_focus =
                is_inside_tree() && get_tree()->input_modality() == scene::InputModality::pointer;
            keyboard_focus_ = !pointer_focus;
            if (keyboard_focus_) {
                suppressed_ = false;
                if (!visible_) {
                    show();
                }
            }
            return false;
        }
        if (event.type() == scene::EventType::focus_leave) {
            focus_within_ = false;
            keyboard_focus_ = false;
            if (!hovered_) {
                hide();
                suppressed_ = false;
            }
            return false;
        }
        return false;
    }

    auto Tooltip::on_input(scene::InputEvent& event) -> bool {
        // 只观察悬停与气泡收起按键，不消费普通输入——触发控件仍需接收点击/键盘。
        switch (event.type()) {
            case scene::EventType::mouse_enter:
                hovered_ = true;
                hover_time_ = 0.0F;
                suppressed_ = false;
                return false;
            case scene::EventType::mouse_leave:
                hovered_ = false;
                hover_time_ = 0.0F;
                if (!keyboard_focus_) {
                    hide();
                    if (!focus_within_) {
                        suppressed_ = false;
                    }
                }
                return false;
            case scene::EventType::key: {
                auto& key = static_cast<scene::KeyEvent&>(event);
                if (!key.is_pressed() || key.logical_key() != foundation::LogicalKey::escape) {
                    return false;
                }
                // WCAG 1.4.13 可关闭：焦点仍在触发控件上时 Escape 直接收起气泡，
                // 不移动焦点、也不改变其它控件状态。冒泡阶段处理，让展开中的子控件
                // （如 Select / Combobox）先消费 Escape。
                if (!visible_ || !focus_within_) {
                    return false;
                }
                hide();
                event.accept();
                return true;
            }
            default:
                return false;
        }
    }

    void Tooltip::on_process(const float dt) {
        if (visible_) {
            // Keep a programmatically shown bubble anchored too; hiding is driven by the
            // explicit enter/leave events so `show()` / `hide()` remain authoritative.
            sync_portal();
            return;
        }
        if (suppressed_) {
            return;
        }
        if (hovered_) {
            hover_time_ += std::max(dt, 0.0F);
            if (delay_ <= 0.0F || hover_time_ >= delay_) {
                show();
            }
            else {
                const float remaining = std::max(0.0F, delay_ - hover_time_);
                request_wakeup_after_ms(
                    std::max(1, static_cast<int>(std::ceil(remaining * 1000.0F)))
                );
            }
        }
    }

    void Tooltip::sync_portal() {
        if (!visible_) {
            close_portal();
            return;
        }
        auto host = resolve_overlay_host();
        auto trigger = trigger_.lock();
        if (host == nullptr || trigger == nullptr) {
            close_portal();
            return;
        }

        const auto viewport_size = host->viewport_size();
        const auto anchor = trigger->global_bounds();
        // Positioning needs a laid-out viewport and trigger. Either can be missing on
        // the first frame or immediately after set_trigger(); skip until they are
        // valid rather than feeding the positioner an invalid rect.
        if (!viewport_size.is_valid() || !anchor.is_valid()) {
            return;
        }
        const auto viewport =
            foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), viewport_size);
        const auto options = placement_options();
        // Match the overlay surface's next layout when wrapping at a viewport edge.
        auto bubble_constraints = foundation::NanLayoutConstraints::loose();
        if (bubble_max_width_ > 0.0F) {
            bubble_constraints.max_width = viewport_size.get_width();
            bubble_constraints.max_height = viewport_size.get_height();
        }

        auto bubble = portal_bubble_.lock();
        if (bubble == nullptr || portal_handle_ == nullptr || !portal_handle_->mounted()) {
            close_portal();
            auto created = std::make_shared<TooltipBubble>(
                std::string(text()),
                resolved_style(),
                text_.text_pipeline(),
                apply_text_style(),
                bubble_max_width_
            );
            const auto bubble_size = created->measure_layout(bubble_constraints);
            if (!bubble_size.is_valid()) {
                return;
            }
            const auto position =
                internal::position_anchored_overlay(anchor, bubble_size, viewport, options);
            created->layout_to(position.rect);
            portal_bubble_ = created;
            // 与 Select 同理：位于外层浮层内时登记为子层，随外层一起关闭。
            const auto parent_id = host->overlay_containing(*this);
            const auto level =
                parent_id != 0 ? scene::OverlayLevel::nested_popup : scene::OverlayLevel::popup;
            portal_handle_ = std::make_unique<scene::OverlayHandle>(
                host->present(std::move(created), {.level = level, .parent = parent_id})
            );
            portal_anchor_ = anchor;
            portal_viewport_ = viewport_size;
            portal_placement_ = placement_;
            return;
        }

        // Nothing that affects the anchor moved: skip re-shaping the text and
        // re-running the positioner.
        if (anchor == portal_anchor_ && viewport_size == portal_viewport_
            && placement_ == portal_placement_)
        {
            return;
        }
        const auto bubble_size = bubble->measure_layout(bubble_constraints);
        if (!bubble_size.is_valid()) {
            return;
        }
        const auto position =
            internal::position_anchored_overlay(anchor, bubble_size, viewport, options);
        bubble->layout_to(position.rect);
        portal_anchor_ = anchor;
        portal_viewport_ = viewport_size;
        portal_placement_ = placement_;
    }

    void Tooltip::refresh_portal() {
        if (!visible_) {
            return;
        }
        close_portal();
        sync_portal();
    }

    void Tooltip::close_portal() {
        if (portal_handle_ != nullptr) {
            portal_handle_->close();
            portal_handle_.reset();
        }
        portal_bubble_.reset();
        portal_anchor_ = foundation::NanRect {};
        portal_viewport_ = foundation::NanSize {};
        portal_placement_ = Placement::top;
    }

    auto Tooltip::placement_options() const -> internal::AnchoredPositionOptions {
        internal::AnchoredPositionOptions options {.gap = resolved_style().metrics.gap};
        switch (placement_) {
            case Placement::top:
                options.placement = OverlayPlacement::top;
                break;
            case Placement::bottom:
                options.placement = OverlayPlacement::bottom;
                break;
            case Placement::left:
                options.placement = OverlayPlacement::left;
                break;
            case Placement::right:
                options.placement = OverlayPlacement::right;
                break;
        }
        return options;
    }

    void Tooltip::set_overlay_service(scene::OverlayHost* host) noexcept {
        overlay_service_ =
            host != nullptr ? host->weak_self() : std::weak_ptr<scene::OverlayHost> {};
    }

    auto Tooltip::resolve_overlay_host() -> std::shared_ptr<scene::OverlayHost> {
        if (auto injected = overlay_service_.lock()) {
            return injected;
        }
        // `Tooltip::create()` has no BuildContext, so fall back to the nearest
        // ancestor OverlayHost (the window installs one as the tree root). The
        // explicit `as_overlay_host()` accessor keeps this RTTI-free: a plain
        // LayerStack returns nullptr and the walk continues upward.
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

    void Tooltip::on_draw(render::DrawContext& context) {
        // With a portal the bubble belongs to the overlay layer, which paints it
        // above application content; the tooltip only draws when detached.
        if (!visible_ || portal_handle_) {
            return;
        }
        const auto style = resolved_style();
        apply_text_style();
        const auto size = measure_tooltip_bubble(
            text_,
            style,
            bubble_max_width_,
            foundation::NanLayoutConstraints::loose()
        );
        const float bubble_w = size.get_width();
        const float bubble_h = size.get_height();
        float bubble_x = (width() - bubble_w) * 0.5F;
        float bubble_y = (height() - bubble_h) * 0.5F;
        switch (placement_) {
            case Placement::top:
                bubble_y = -(style.metrics.gap + bubble_h);
                break;
            case Placement::bottom:
                bubble_y = height() + style.metrics.gap;
                break;
            case Placement::left:
                bubble_x = -(style.metrics.gap + bubble_w);
                break;
            case Placement::right:
                bubble_x = width() + style.metrics.gap;
                break;
        }

        const auto world = render::world_bounds_from_local(
            context.world_transform(),
            foundation::NanRect::from_xywh(bubble_x, bubble_y, bubble_w, bubble_h)
        );
        paint_tooltip_bubble(context, world, style, text_, bubble_max_width_);
    }

    auto Tooltip::on_measure(const foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        auto trigger = trigger_.lock();
        if (!trigger) {
            return constraints.constrain(foundation::NanSize(0.0F, 0.0F));
        }
        return constraints.constrain(trigger->measure_layout(constraints));
    }

    auto Tooltip::on_layout() -> void {
        auto trigger = trigger_.lock();
        if (!trigger) {
            return;
        }
        trigger->layout_to(local_rect());
        // The overlay surface receives the new viewport after the content layer.
        if (visible_ && is_inside_tree()) {
            auto* tree = get_tree();
            std::weak_ptr<Tooltip> weak = std::static_pointer_cast<Tooltip>(shared_from_this());
            tree->post_layout([weak, tree] {
                if (auto self = weak.lock(); self && self->get_tree() == tree) {
                    self->sync_portal();
                }
            });
        }
    }

    auto Tooltip::semantics_properties() const -> semantics::Properties {
        return {
            .role = semantics::Role::tooltip,
            .label = std::string(text()),
        };
    }

    auto Tooltip::apply_text_style() -> text::TextStyle {
        const auto style = resolved_style();
        const auto& context = resolved_style_context();
        const bool wrap = bubble_max_width_ > 0.0F && max_lines_ != 1;
        text::TextStyle text_style {
            .color = context.text_color_from_context ? context.text_color : style.label.color,
            .font_size = context.font_size_from_context ? context.font_size : style.label.font_size,
            .font = context.font_from_context ? context.font : text_.font(),
            .wrap = wrap ? text::TextWrap::wrap : text::TextWrap::no_wrap,
            .overflow =
                bubble_max_width_ > 0.0F ? text::TextOverflow::ellipsis : text::TextOverflow::clip,
            .max_lines = wrap ? max_lines_ : 1,
        };
        internal::apply_type_metrics(text_style, style.label, context.font_from_context);
        if (!text_.style().approx_equals(text_style)) {
            text_.set_style(text_style);
        }
        return text_style;
    }
} // namespace nandina::widget
