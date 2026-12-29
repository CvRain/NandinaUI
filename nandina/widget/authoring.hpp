//
// widget/authoring - thin composition helpers over concrete widgets.
//

#ifndef NANDINA_EXPERIMENT_WIDGET_AUTHORING_HPP
#define NANDINA_EXPERIMENT_WIDGET_AUTHORING_HPP

#include "../foundation/geometry.hpp"
#include "../foundation/motion/spec.hpp"
#include "../reactive/graph.hpp"
#include "../reactive/scope.hpp"
#include "../scene/anchor_canvas.hpp"
#include "../scene/control.hpp"
#include "../scene/node_ref.hpp"
#include "../scene/text_input_service.hpp"
#include "../text/text_layout.hpp"
#include "../theme/nan_style.hpp"
#include "../theme/theme.hpp"
#include "../theme/visual_state.hpp"
#include "animation_authoring.hpp"
#include "aspect_ratio.hpp"
#include "avatar.hpp"
#include "grid.hpp"
#include "image.hpp"
#include "layout.hpp"
#include "primitives/editable_text.hpp"
#include "resizable.hpp"
#include "scroll_view.hpp"
#include "surface.hpp"
#include "visual_property.hpp"

#include <charconv>
#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace nandina::widget::authoring
{
    // Authoring 代码可直接写 percent(50) / fill / content，同时底层类型仍归 scene 所有。
    using scene::content;
    using scene::fill;
    using scene::percent;

    template<typename Node>
    class NodeBuilder;

    namespace detail
    {
        template<typename Node>
        [[nodiscard]] auto materialize(std::shared_ptr<Node> node) -> std::shared_ptr<Node> {
            return node;
        }

        template<typename Node>
        [[nodiscard]] auto materialize(const NodeBuilder<Node>& builder) -> std::shared_ptr<Node> {
            return builder.build();
        }

        template<typename Parent, typename Child>
        concept AddableChild = requires(Parent& parent, Child&& child) {
            parent.add(materialize(std::forward<Child>(child)));
        };

        template<typename Parent, typename Child>
        concept SettableChild = requires(Parent& parent, Child&& child) {
            parent.set_child(materialize(std::forward<Child>(child)));
        };
    } // namespace detail

    template<typename Node>
    class NodeBuilder {
        std::shared_ptr<Node> node_;
        scene::NodeRef<Node> identity_;

    public:
        // Author handles expose immutable relation values, not writable geometry.
        const scene::AnchorLines anchor {identity_.anchor};
        const typename scene::NodeRef<Node>::Parent parent {identity_.parent};

        explicit NodeBuilder(std::shared_ptr<Node> node): node_(std::move(node)) {
            if (!node_) {
                throw std::invalid_argument("NodeBuilder node cannot be null");
            }
            identity_.bind(node_);
        }

        template<typename Target>
            requires std::derived_from<Node, Target>
        auto bind(const scene::NodeRef<Target>& ref) -> NodeBuilder& {
            ref.bind(node_);
            return *this;
        }

        auto anchor_to(scene::AnchorSpec spec) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_anchors(std::move(spec));
            return *this;
        }

        template<typename Source>
            requires std::derived_from<Node, scene::NanControl> && requires(Source& source) {
                { source.get() } -> std::convertible_to<scene::AnchorSpec>;
            }
        auto anchor_to(Source& source) -> NodeBuilder& {
            if (!binding_scope_) {
                throw std::logic_error("NodeBuilder anchor_to binding requires a BuildContext");
            }
            binding_scope_->effect([weak = std::weak_ptr<Node>(node_), &source] {
                if (const auto current = weak.lock()) {
                    current->set_anchors(source.get());
                }
            });
            return *this;
        }

        /// Prevent subsequently installed application callbacks from entering after
        /// their owning build scope has been cleared.
        auto guard_callbacks(std::weak_ptr<void> lifetime) -> NodeBuilder& {
            callback_lifetime_ = std::move(lifetime);
            return *this;
        }

        auto bind_scope(reactive::ReactiveScope& scope) noexcept -> NodeBuilder& {
            binding_scope_ = &scope;
            return *this;
        }

        template<typename... Configure>
            requires(std::invocable<Configure, Node&> && ...)
        auto configure(Configure&&... configure) -> NodeBuilder& {
            (static_cast<void>(std::invoke(std::forward<Configure>(configure), *node_)), ...);
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_click(std::forward<Handler>(handler));
            }
        auto on_click(Handler&& handler) -> NodeBuilder& {
            node_->set_on_click(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_press(std::forward<Handler>(handler));
            }
        auto on_press(Handler&& handler) -> NodeBuilder& {
            node_->set_on_press(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_release(std::forward<Handler>(handler));
            }
        auto on_release(Handler&& handler) -> NodeBuilder& {
            node_->set_on_release(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_cancel(std::forward<Handler>(handler));
            }
        auto on_cancel(Handler&& handler) -> NodeBuilder& {
            node_->set_on_cancel(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_hover_changed(std::forward<Handler>(handler));
            }
        auto on_hover_changed(Handler&& handler) -> NodeBuilder& {
            node_->set_on_hover_changed(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_focus_changed(std::forward<Handler>(handler));
            }
        auto on_focus_changed(Handler&& handler) -> NodeBuilder& {
            node_->set_on_focus_changed(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_pointer_down(std::forward<Handler>(handler));
            }
        auto on_pointer_down(Handler&& handler) -> NodeBuilder& {
            node_->set_on_pointer_down(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_pointer_up(std::forward<Handler>(handler));
            }
        auto on_pointer_up(Handler&& handler) -> NodeBuilder& {
            node_->set_on_pointer_up(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_pointer_move(std::forward<Handler>(handler));
            }
        auto on_pointer_move(Handler&& handler) -> NodeBuilder& {
            node_->set_on_pointer_move(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_pointer_enter(std::forward<Handler>(handler));
            }
        auto on_pointer_enter(Handler&& handler) -> NodeBuilder& {
            node_->set_on_pointer_enter(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_pointer_leave(std::forward<Handler>(handler));
            }
        auto on_pointer_leave(Handler&& handler) -> NodeBuilder& {
            node_->set_on_pointer_leave(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_double_click(std::forward<Handler>(handler));
            }
        auto on_double_click(Handler&& handler) -> NodeBuilder& {
            node_->set_on_double_click(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_long_press(std::forward<Handler>(handler));
            }
        auto on_long_press(Handler&& handler) -> NodeBuilder& {
            node_->set_on_long_press(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_drag_start(std::forward<Handler>(handler));
            }
        auto on_drag_start(Handler&& handler) -> NodeBuilder& {
            node_->set_on_drag_start(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_drag_move(std::forward<Handler>(handler));
            }
        auto on_drag_move(Handler&& handler) -> NodeBuilder& {
            node_->set_on_drag_move(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_drag_end(std::forward<Handler>(handler));
            }
        auto on_drag_end(Handler&& handler) -> NodeBuilder& {
            node_->set_on_drag_end(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_submit(std::forward<Handler>(handler));
            }
        auto on_submit(Handler&& handler) -> NodeBuilder& {
            node_->set_on_submit(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_change(std::forward<Handler>(handler));
            }
        auto on_change(Handler&& handler) -> NodeBuilder& {
            node_->set_on_change(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_ratio_changed(std::forward<Handler>(handler));
            }
        auto on_ratio_changed(Handler&& handler) -> NodeBuilder& {
            node_->set_on_ratio_changed(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_select(std::forward<Handler>(handler));
            }
        auto on_select(Handler&& handler) -> NodeBuilder& {
            node_->set_on_select(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_submenu(std::forward<Handler>(handler));
            }
        auto on_submenu(Handler&& handler) -> NodeBuilder& {
            node_->set_on_submenu(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_close(std::forward<Handler>(handler));
            }
        auto on_close(Handler&& handler) -> NodeBuilder& {
            node_->set_on_close(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Handler>
            requires requires(Node& node, Handler&& handler) {
                node.set_on_remove(std::forward<Handler>(handler));
            }
        auto on_remove(Handler&& handler) -> NodeBuilder& {
            node_->set_on_remove(guarded(std::forward<Handler>(handler)));
            return *this;
        }

        template<typename Mode>
            requires requires(Node& node, Mode value) { node.set_selection_mode(value); }
        auto selection_mode(Mode mode) -> NodeBuilder& {
            node_->set_selection_mode(mode);
            return *this;
        }

        auto checked(std::string_view id, bool checked) -> NodeBuilder&
            requires requires(Node& node) { node.set_checked(id, checked); }
        {
            node_->set_checked(id, checked);
            return *this;
        }

        auto label_max_lines(int lines) -> NodeBuilder&
            requires requires(Node& node) { node.set_label_max_lines(lines); }
        {
            node_->set_label_max_lines(lines);
            return *this;
        }

        auto indeterminate(bool indeterminate) -> NodeBuilder&
            requires requires(Node& node) { node.set_indeterminate(indeterminate); }
        {
            node_->set_indeterminate(indeterminate);
            return *this;
        }

        auto initials_mode(AvatarInitials mode) -> NodeBuilder&
            requires requires(Node& node) { node.set_initials_mode(mode); }
        {
            node_->set_initials_mode(mode);
            return *this;
        }

        auto removable(bool removable) -> NodeBuilder&
            requires requires(Node& node) { node.set_removable(removable); }
        {
            node_->set_removable(removable);
            return *this;
        }

        auto bubble_max_width(float width) -> NodeBuilder&
            requires requires(Node& node) { node.set_bubble_max_width(width); }
        {
            node_->set_bubble_max_width(width);
            return *this;
        }

        auto panel_width(float width) -> NodeBuilder&
            requires requires(Node& node) { node.set_panel_width(width); }
        {
            node_->set_panel_width(width);
            return *this;
        }

        auto panel_max_width(float width) -> NodeBuilder&
            requires requires(Node& node) { node.set_panel_max_width(width); }
        {
            node_->set_panel_max_width(width);
            return *this;
        }

        auto description_max_lines(int lines) -> NodeBuilder&
            requires requires(Node& node) { node.set_description_max_lines(lines); }
        {
            node_->set_description_max_lines(lines);
            return *this;
        }

        auto description_overflow(theme::TextOverflow overflow) -> NodeBuilder&
            requires requires(Node& node) { node.set_description_overflow(overflow); }
        {
            node_->set_description_overflow(overflow);
            return *this;
        }

        auto max_list_height(float height) -> NodeBuilder&
            requires requires(Node& node) { node.set_max_list_height(height); }
        {
            node_->set_max_list_height(height);
            return *this;
        }

        template<typename Placement>
            requires requires(Node& node, Placement value) { node.set_placement(value); }
        auto placement(Placement placement) -> NodeBuilder& {
            node_->set_placement(placement);
            return *this;
        }

        template<typename Alignment>
            requires requires(Node& node, Alignment value) { node.set_alignment(value); }
        auto alignment(Alignment alignment) -> NodeBuilder& {
            node_->set_alignment(alignment);
            return *this;
        }

        auto ratio(float value) -> NodeBuilder&
            requires requires(Node& node) { node.set_ratio(value); }
        {
            node_->set_ratio(value);
            return *this;
        }

        auto default_ratio(float value) -> NodeBuilder&
            requires requires(Node& node) { node.set_default_ratio(value); }
        {
            node_->set_default_ratio(value);
            return *this;
        }

        auto min_first_extent(float extent) -> NodeBuilder&
            requires requires(Node& node) { node.set_min_first_extent(extent); }
        {
            node_->set_min_first_extent(extent);
            return *this;
        }

        auto min_second_extent(float extent) -> NodeBuilder&
            requires requires(Node& node) { node.set_min_second_extent(extent); }
        {
            node_->set_min_second_extent(extent);
            return *this;
        }

        auto min_panes_extent(float first_extent, float second_extent) -> NodeBuilder&
            requires requires(Node& node) {
                node.set_min_panes_extent(first_extent, second_extent);
            }
        {
            node_->set_min_panes_extent(first_extent, second_extent);
            return *this;
        }

        auto handle_thickness(float thickness) -> NodeBuilder&
            requires requires(Node& node) { node.set_handle_thickness(thickness); }
        {
            node_->set_handle_thickness(thickness);
            return *this;
        }

        auto keyboard_step(float step) -> NodeBuilder&
            requires requires(Node& node) { node.set_keyboard_step(step); }
        {
            node_->set_keyboard_step(step);
            return *this;
        }

        auto reset_on_double_click(bool enabled) -> NodeBuilder&
            requires requires(Node& node) { node.set_reset_on_double_click(enabled); }
        {
            node_->set_reset_on_double_click(enabled);
            return *this;
        }

        auto alignment(LayoutAlignment value) -> NodeBuilder&
            requires requires(Node& node) { node.set_alignment(value); }
        {
            node_->set_alignment(value);
            return *this;
        }

        auto axis(LayoutAxis value) -> NodeBuilder&
            requires requires(Node& node) { node.set_axis(value); }
        {
            node_->set_axis(value);
            return *this;
        }

        auto disabled(bool value) -> NodeBuilder&
            requires requires(Node& node) { node.set_disabled(value); }
        {
            node_->set_disabled(value);
            return *this;
        }

        auto tab_disabled(std::size_t index, bool value) -> NodeBuilder&
            requires requires(Node& node) { node.set_tab_disabled(index, value); }
        {
            node_->set_tab_disabled(index, value);
            return *this;
        }

        template<typename Child>
            requires requires(Node& node, Child&& child) {
                node.set_first_child(detail::materialize(std::forward<Child>(child)));
            }
        auto first_child(Child&& child) -> NodeBuilder& {
            node_->set_first_child(detail::materialize(std::forward<Child>(child)));
            return *this;
        }

        template<typename Child>
            requires requires(Node& node, Child&& child) {
                node.set_second_child(detail::materialize(std::forward<Child>(child)));
            }
        auto second_child(Child&& child) -> NodeBuilder& {
            node_->set_second_child(detail::materialize(std::forward<Child>(child)));
            return *this;
        }

        auto checked(bool checked) -> NodeBuilder&
            requires requires(Node& node) { node.set_checked(checked); }
        {
            node_->set_checked(checked);
            return *this;
        }

        auto value(float value) -> NodeBuilder&
            requires requires(Node& node) { node.set_value(value); }
        {
            node_->set_value(value);
            return *this;
        }

        auto range(float minimum, float maximum) -> NodeBuilder&
            requires requires(Node& node) { node.set_range(minimum, maximum); }
        {
            node_->set_range(minimum, maximum);
            return *this;
        }

        auto step(float step) -> NodeBuilder&
            requires requires(Node& node) { node.set_step(step); }
        {
            node_->set_step(step);
            return *this;
        }

        auto show_value_label(bool show) -> NodeBuilder&
            requires requires(Node& node) { node.set_show_value_label(show); }
        {
            node_->set_show_value_label(show);
            return *this;
        }

        auto value_formatter(std::function<std::string(float)> formatter) -> NodeBuilder&
            requires requires(Node& node) { node.set_value_formatter(std::move(formatter)); }
        {
            if (formatter && callback_lifetime_) {
                formatter = [lifetime = *callback_lifetime_,
                             fn = std::move(formatter)](float value) {
                    if (lifetime.expired()) {
                        char buffer[32] {};
                        const auto [end, error] = std::to_chars(
                            buffer,
                            buffer + sizeof(buffer),
                            value,
                            std::chars_format::general,
                            6
                        );
                        return error == std::errc {} ? std::string(buffer, end) : std::string {};
                    }
                    return fn(value);
                };
            }
            node_->set_value_formatter(std::move(formatter));
            return *this;
        }

        auto value_suffix(std::string suffix) -> NodeBuilder&
            requires requires(Node& node) { node.set_value_suffix(std::move(suffix)); }
        {
            node_->set_value_suffix(std::move(suffix));
            return *this;
        }

        auto wheel_enabled(bool on) -> NodeBuilder&
            requires requires(Node& node) { node.set_wheel_enabled(on); }
        {
            node_->set_wheel_enabled(on);
            return *this;
        }

        auto tone(theme::ButtonTone tone) -> NodeBuilder&
            requires requires(Node& node) { node.set_tone(tone); }
        {
            node_->set_tone(tone);
            return *this;
        }

        auto treatment(theme::ButtonTreatment treatment) -> NodeBuilder&
            requires requires(Node& node) { node.set_treatment(treatment); }
        {
            node_->set_treatment(treatment);
            return *this;
        }

        auto tone(theme::BadgeTone tone) -> NodeBuilder&
            requires requires(Node& node) { node.set_tone(tone); }
        {
            node_->set_tone(tone);
            return *this;
        }

        auto treatment(theme::BadgeTreatment treatment) -> NodeBuilder&
            requires requires(Node& node) { node.set_treatment(treatment); }
        {
            node_->set_treatment(treatment);
            return *this;
        }

        auto open(bool value) -> NodeBuilder&
            requires requires(Node& node) { node.set_open(value); }
        {
            node_->set_open(value);
            return *this;
        }

        auto transition_duration(float seconds) -> NodeBuilder&
            requires requires(Node& node) { node.set_transition_duration(seconds); }
        {
            node_->set_transition_duration(seconds);
            return *this;
        }

        auto gap(float gap) -> NodeBuilder&
            requires requires(Node& node) { node.set_gap(gap); }
        {
            node_->set_gap(gap);
            return *this;
        }

        auto width(float width) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_width(width);
            return *this;
        }

        auto width(scene::PercentLength width) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_width(width);
            return *this;
        }

        auto width(scene::FillLength width) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_width(width);
            return *this;
        }

        auto width(scene::ContentLength width) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_width(width);
            return *this;
        }

        auto height(float height) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_height(height);
            return *this;
        }

        auto height(scene::PercentLength height) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_height(height);
            return *this;
        }

        auto height(scene::FillLength height) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_height(height);
            return *this;
        }

        auto height(scene::ContentLength height) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_height(height);
            return *this;
        }

        auto min_width(float width) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_min_width(width);
            return *this;
        }

        auto min_width(scene::PercentLength width) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_min_width(width);
            return *this;
        }

        auto max_width(float width) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_max_width(width);
            return *this;
        }

        auto max_width(scene::PercentLength width) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_max_width(width);
            return *this;
        }

        auto min_height(float height) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_min_height(height);
            return *this;
        }

        auto min_height(scene::PercentLength height) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_min_height(height);
            return *this;
        }

        auto max_height(float height) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_max_height(height);
            return *this;
        }

        auto max_height(scene::PercentLength height) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_max_height(height);
            return *this;
        }

        auto aspect_ratio(float ratio) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanControl>
        {
            node_->set_aspect_ratio(ratio);
            return *this;
        }

        auto cross_alignment(LayoutAlignment alignment) -> NodeBuilder&
            requires requires(Node& node) { node.set_cross_alignment(alignment); }
        {
            node_->set_cross_alignment(alignment);
            return *this;
        }

        auto text(std::string value) -> NodeBuilder&
            requires requires(Node& node) { node.set_text(std::move(value)); }
        {
            node_->set_text(std::move(value));
            return *this;
        }

        auto dismiss_label(std::string label) -> NodeBuilder&
            requires requires(Node& node) { node.set_dismiss_label(std::move(label)); }
        {
            node_->set_dismiss_label(std::move(label));
            return *this;
        }

        auto placeholder(std::string value) -> NodeBuilder&
            requires requires(Node& node) { node.set_placeholder(std::move(value)); }
        {
            node_->set_placeholder(std::move(value));
            return *this;
        }

        auto input_purpose(scene::TextInputPurpose purpose) -> NodeBuilder&
            requires requires(Node& node) { node.set_input_purpose(purpose); }
        {
            node_->set_input_purpose(purpose);
            return *this;
        }

        auto read_only(bool value) -> NodeBuilder&
            requires requires(Node& node) { node.set_read_only(value); }
        {
            node_->set_read_only(value);
            return *this;
        }

        auto invalid(bool value) -> NodeBuilder&
            requires requires(Node& node) { node.set_invalid(value); }
        {
            node_->set_invalid(value);
            return *this;
        }

        /// 输入光标外观（形状/闪烁）：`TextField` / `TextArea` 上的简写。
        auto caret_style(CaretStyle style) -> NodeBuilder&
            requires requires(Node& node) { node.set_caret_style(style); }
        {
            node_->set_caret_style(style);
            return *this;
        }

        auto caret_shape(CaretShape shape) -> NodeBuilder&
            requires requires(Node& node) { node.set_caret_shape(shape); }
        {
            node_->set_caret_shape(shape);
            return *this;
        }

        auto caret_blink(bool value) -> NodeBuilder&
            requires requires(Node& node) { node.set_caret_blink(value); }
        {
            node_->set_caret_blink(value);
            return *this;
        }

        auto caret_blink_interval(float seconds) -> NodeBuilder&
            requires requires(Node& node) { node.set_caret_blink_interval(seconds); }
        {
            node_->set_caret_blink_interval(seconds);
            return *this;
        }

        template<typename Source>
            requires requires(Node& node, reactive::ReactiveScope& scope, Source& source) {
                node.bind_text(source);
                node.bind_text(scope, source);
            }
        auto bind_text(Source& source) -> NodeBuilder& {
            if (binding_scope_ != nullptr) {
                node_->bind_text(*binding_scope_, source);
            }
            else {
                node_->bind_text(source);
            }
            return *this;
        }

        auto unbind_text() -> NodeBuilder&
            requires requires(Node& node) { node.unbind_text(); }
        {
            node_->unbind_text();
            return *this;
        }

        auto font(theme::FontRequest request) -> NodeBuilder&
            requires requires(Node& node) { node.set_font(std::move(request)); }
        {
            node_->set_font(std::move(request));
            return *this;
        }

        auto font_family(resource::ResourceKey family) -> NodeBuilder&
            requires requires(Node& node) { node.set_font_family(std::move(family)); }
        {
            node_->set_font_family(std::move(family));
            return *this;
        }

        auto font_weight(int weight) -> NodeBuilder&
            requires requires(Node& node) { node.set_font_weight(weight); }
        {
            node_->set_font_weight(weight);
            return *this;
        }

        auto font_slant(theme::FontSlant slant) -> NodeBuilder&
            requires requires(Node& node) { node.set_font_slant(slant); }
        {
            node_->set_font_slant(slant);
            return *this;
        }

        auto text_wrap(theme::TextWrap wrap) -> NodeBuilder&
            requires requires(Node& node) { node.set_wrap(wrap); }
        || requires(Node& node) { node.set_text_wrap(wrap); }
        {
            if constexpr (requires(Node& node) { node.set_wrap(wrap); }) {
                node_->set_wrap(wrap);
            }
            else {
                node_->set_text_wrap(wrap);
            }
            return *this;
        }

        auto text_overflow(theme::TextOverflow overflow) -> NodeBuilder&
            requires requires(Node& node) { node.set_overflow(overflow); }
        || requires(Node& node) { node.set_text_overflow(overflow); }
        {
            if constexpr (requires(Node& node) { node.set_overflow(overflow); }) {
                node_->set_overflow(overflow);
            }
            else {
                node_->set_text_overflow(overflow);
            }
            return *this;
        }

        auto max_lines(int lines) -> NodeBuilder&
            requires requires(Node& node) { node.set_max_lines(lines); }
        {
            node_->set_max_lines(lines);
            return *this;
        }

        auto box_style(theme::BoxStyle style) -> NodeBuilder&
            requires requires(Node& node) { node.set_box_style(std::move(style)); }
        {
            node_->set_box_style(std::move(style));
            return *this;
        }

        auto padding(foundation::NanInsets insets) -> NodeBuilder&
            requires requires(Node& node) { node.set_padding(insets); }
        {
            node_->set_padding(insets);
            return *this;
        }

        auto content_insets(foundation::NanInsets insets) -> NodeBuilder&
            requires requires(Node& node) { node.set_content_insets(insets); }
        {
            node_->set_content_insets(insets);
            return *this;
        }

        auto image_scale(ImageScale mode) -> NodeBuilder&
            requires requires(Node& node) { node.set_scale_mode(mode); }
        {
            node_->set_scale_mode(mode);
            return *this;
        }

        auto cover_anchor(scene::PercentLength horizontal, scene::PercentLength vertical)
            -> NodeBuilder&
            requires requires(Node& node) { node.set_cover_anchor(horizontal, vertical); }
        {
            node_->set_cover_anchor(horizontal, vertical);
            return *this;
        }

        auto font_size(float size) -> NodeBuilder&
            requires requires(Node& node) { node.set_font_size(size); }
        {
            node_->set_font_size(size);
            return *this;
        }

        auto font_size(scene::PercentLength size) -> NodeBuilder&
            requires requires(Node& node) { node.set_font_size(size); }
        {
            node_->set_font_size(size);
            return *this;
        }

        /// Tailwind-style size step resolved through the active theme scale (P4.6 Step 1).
        auto text_size(theme::TextSize size) -> NodeBuilder&
            requires requires(Node& node) { node.set_text_size(size); }
        {
            node_->set_text_size(size);
            return *this;
        }

        /// Leading step resolved through the theme scale (line-height multiplier).
        auto leading(theme::Leading leading) -> NodeBuilder&
            requires requires(Node& node) { node.set_leading(leading); }
        {
            node_->set_leading(leading);
            return *this;
        }

        /// Numeric line-height multiplier; overrides `leading()`.
        auto line_height(float factor) -> NodeBuilder&
            requires requires(Node& node) { node.set_line_height(factor); }
        {
            node_->set_line_height(factor);
            return *this;
        }

        /// Semantic typography role (size + leading + weight/slant defaults).
        auto typography_role(theme::TypographyRole role) -> NodeBuilder&
            requires requires(Node& node) { node.set_typography_role(role); }
        {
            node_->set_typography_role(role);
            return *this;
        }

        auto color_token(theme::ColorToken token) -> NodeBuilder&
            requires requires(Node& node) { node.set_color_token(token); }
        {
            node_->set_color_token(token);
            return *this;
        }

        /// Placement inside the assigned text box. Composite labels use their recipe API.
        auto text_align(theme::TextAlign align) -> NodeBuilder&
            requires requires(Node& node) { node.set_align(align); }
        {
            node_->set_align(align);
            return *this;
        }

        auto text_vertical_align(theme::TextVerticalAlign align) -> NodeBuilder&
            requires requires(Node& node) { node.set_vertical_align(align); }
        {
            node_->set_vertical_align(align);
            return *this;
        }

        /// 文本对齐。对齐是配方字段（`label_align`），这里只是把它接到作者侧 ——
        /// 没有这条入口，作者只能去改文本节点，然后被下一次样式应用盖掉。
        auto label_align(theme::TextAlign align) -> NodeBuilder&
            requires requires(Node& node) { node.set_label_align(align); }
        {
            node_->set_label_align(align);
            return *this;
        }

        auto wheel_step(float step) -> NodeBuilder&
            requires requires(Node& node) { node.set_wheel_step(step); }
        {
            node_->set_wheel_step(step);
            return *this;
        }

        auto scrollbar_visibility(scene::ScrollbarVisibility visibility) -> NodeBuilder&
            requires requires(Node& node) { node.set_scrollbar_visibility(visibility); }
        {
            node_->set_scrollbar_visibility(visibility);
            return *this;
        }

        auto scroll_behavior(scene::ScrollBehavior behavior) -> NodeBuilder&
            requires requires(Node& node) { node.set_scroll_behavior(behavior); }
        {
            node_->set_scroll_behavior(behavior);
            return *this;
        }

        auto context_menu_enabled(bool enabled) -> NodeBuilder&
            requires requires(Node& node) { node.set_context_menu_enabled(enabled); }
        {
            node_->set_context_menu_enabled(enabled);
            return *this;
        }

        auto autofocus() -> NodeBuilder&
            requires requires(Node& node) { node.request_focus(); }
        {
            node_->request_focus();
            return *this;
        }

        auto opacity(float opacity) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanNode2D>
        {
            node_->set_local_opacity(opacity);
            return *this;
        }

        auto translate(foundation::NanPoint translate) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanNode2D>
        {
            node_->set_presentation_translate(std::move(translate));
            return *this;
        }

        auto scale(foundation::NanPoint scale) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanNode2D>
        {
            node_->set_presentation_scale(std::move(scale));
            return *this;
        }

        auto scale(float scale) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanNode2D>
        {
            node_->set_presentation_scale(foundation::NanPoint(scale, scale));
            return *this;
        }

        auto transform_origin(scene::TransformOrigin origin) -> NodeBuilder&
            requires std::derived_from<Node, scene::NanNode2D>
        {
            node_->set_transform_origin(origin);
            return *this;
        }

        template<visual::Path Path, typename Value>
            requires property::WritableValue<Node, Path, Value>
        auto set(Path path, Value&& value) -> NodeBuilder& {
            property::write(*node_, path, std::forward<Value>(value));
            return *this;
        }

        template<visual::Path Path, typename Source>
            requires property::Writable<Node, Path> && requires(Source& source) {
                { source.get() } -> std::convertible_to<property::value_t<Path>>;
            }
        auto bind(Path path, Source& source) -> NodeBuilder& {
            if (binding_scope_ == nullptr) {
                throw std::logic_error("NodeBuilder property binding requires a BuildContext");
            }
            binding_scope_->effect([weak = std::weak_ptr<Node>(node_), path, &source] {
                if (const auto current = weak.lock()) {
                    property::write(*current, path, source.get());
                }
            });
            return *this;
        }

        template<visual::Path Path>
            requires property::Animatable<Node, Path>
        auto behavior(Path path, motion::Behavior<property::value_t<Path>> behavior)
            -> NodeBuilder& {
            property::set_behavior(*node_, path, std::move(behavior));
            return *this;
        }

        /// 声明式缓动：`.behavior(visual::container.radius, motion::tween(0.3F).easing(...))`。
        template<visual::Path Path>
            requires property::Animatable<Node, Path>
        auto behavior(Path path, motion::TweenSpec spec) -> NodeBuilder& {
            property::set_behavior(*node_, path, spec.behavior<property::value_t<Path>>());
            return *this;
        }

        /// 声明式弹簧：`.spring(visual::container.radius, motion::spring().stiffness(280.0F))`。
        template<visual::Path Path>
            requires property::Springable<Node, Path>
        auto spring(Path path, motion::SpringSpec spec) -> NodeBuilder& {
            property::set_spring(*node_, path, std::move(spec));
            return *this;
        }

        /// Declare a reusable group without starting it. Capture the returned weak
        /// handle by value in callbacks and call play() after the node is mounted.
        template<NodeMotionPath... Paths>
            requires std::derived_from<Node, scene::NanNode2D> && (sizeof...(Paths) > 0)
        [[nodiscard]] auto group(NanAnimationSpec<Paths...> spec) const
            -> NanAnimation<Node, Paths...> {
            return NanAnimation<Node, Paths...>(std::weak_ptr<Node>(node_), std::move(spec));
        }

        template<typename... Cell>
            requires requires(Node& node, std::vector<std::shared_ptr<scene::NanControl>> cells) {
                node.set_header(std::move(cells));
            }
        auto header_cells(Cell&&... cells) -> NodeBuilder& {
            node_->set_header({detail::materialize(std::forward<Cell>(cells))...});
            return *this;
        }

        template<typename... Cell>
            requires requires(Node& node, std::vector<std::shared_ptr<scene::NanControl>> cells) {
                node.add_row(std::move(cells));
            }
        auto row_cells(Cell&&... cells) -> NodeBuilder& {
            node_->add_row({detail::materialize(std::forward<Cell>(cells))...});
            return *this;
        }

        template<typename... Child>
            requires(detail::AddableChild<Node, Child> && ...)
        auto children(Child&&... child) -> NodeBuilder& {
            (static_cast<void>(node_->add(detail::materialize(std::forward<Child>(child)))), ...);
            return *this;
        }

        template<typename Child>
            requires detail::SettableChild<Node, Child>
        auto child(Child&& child) -> NodeBuilder& {
            node_->set_child(detail::materialize(std::forward<Child>(child)));
            return *this;
        }

        auto expose(std::shared_ptr<Node>& target) -> NodeBuilder& {
            target = node_;
            return *this;
        }

        [[nodiscard]] auto get() noexcept -> Node& {
            return *node_;
        }

        [[nodiscard]] auto get() const noexcept -> const Node& {
            return *node_;
        }

        [[nodiscard]] auto build() const -> std::shared_ptr<Node> {
            return node_;
        }

    private:
        template<typename Handler>
        [[nodiscard]] auto guarded(Handler&& handler) const {
            return [lifetime = callback_lifetime_,
                    handler = std::forward<Handler>(handler)](auto&&... args) mutable {
                if (lifetime.has_value() && lifetime->expired()) {
                    return;
                }
                static_cast<void>(std::invoke(handler, std::forward<decltype(args)>(args)...));
            };
        }

        std::optional<std::weak_ptr<void>> callback_lifetime_;
        reactive::ReactiveScope* binding_scope_ = nullptr;
    };

    template<typename Node, typename... Args>
        requires std::constructible_from<Node, Args...>
    [[nodiscard]] auto make(Args&&... args) -> NodeBuilder<Node> {
        return NodeBuilder<Node>(std::make_shared<Node>(std::forward<Args>(args)...));
    }

    template<typename Node>
    [[nodiscard]] auto from(std::shared_ptr<Node> node) -> NodeBuilder<Node> {
        return NodeBuilder<Node>(std::move(node));
    }

    // ──自由函数工厂：用简洁的名称创建常见控件 ────────────────
    // 这些是 make<T>(args...) 的语义别名，不引入新的对象模型。

    // ── 布局 ──

    [[nodiscard]] inline auto row() -> NodeBuilder<Row> {
        return make<Row>();
    }

    template<typename... Child>
        requires(sizeof...(Child) > 0) && (detail::AddableChild<Row, Child> && ...)
    [[nodiscard]] inline auto row(Child&&... children) -> NodeBuilder<Row> {
        return row().children(std::forward<Child>(children)...);
    }

    [[nodiscard]] inline auto column() -> NodeBuilder<Column> {
        return make<Column>();
    }

    template<typename... Child>
        requires(sizeof...(Child) > 0) && (detail::AddableChild<Column, Child> && ...)
    [[nodiscard]] inline auto column(Child&&... children) -> NodeBuilder<Column> {
        return column().children(std::forward<Child>(children)...);
    }

    [[nodiscard]] inline auto anchor_canvas() -> NodeBuilder<scene::AnchorCanvas> {
        return make<scene::AnchorCanvas>();
    }

    template<typename... Child>
        requires(sizeof...(Child) > 0) && (detail::AddableChild<scene::AnchorCanvas, Child> && ...)
    [[nodiscard]] inline auto anchor_canvas(Child&&... children)
        -> NodeBuilder<scene::AnchorCanvas> {
        return anchor_canvas().children(std::forward<Child>(children)...);
    }

    [[nodiscard]] inline auto flex(LayoutAxis axis = LayoutAxis::horizontal) -> NodeBuilder<Flex> {
        return make<Flex>(axis);
    }

    template<typename... Child>
        requires(sizeof...(Child) > 0) && (detail::AddableChild<Flex, Child> && ...)
    [[nodiscard]] inline auto flex(Child&&... children) -> NodeBuilder<Flex> {
        return flex().children(std::forward<Child>(children)...);
    }

    template<typename... Child>
        requires(sizeof...(Child) > 0) && (detail::AddableChild<Flex, Child> && ...)
    [[nodiscard]] inline auto flex(LayoutAxis axis, Child&&... children) -> NodeBuilder<Flex> {
        return flex(axis).children(std::forward<Child>(children)...);
    }

    [[nodiscard]] inline auto wrap(LayoutAxis axis = LayoutAxis::horizontal) -> NodeBuilder<Wrap> {
        return make<Wrap>(axis);
    }

    template<typename... Child>
        requires(sizeof...(Child) > 0) && (detail::AddableChild<Wrap, Child> && ...)
    [[nodiscard]] inline auto wrap(Child&&... children) -> NodeBuilder<Wrap> {
        return wrap().children(std::forward<Child>(children)...);
    }

    template<typename... Child>
        requires(sizeof...(Child) > 0) && (detail::AddableChild<Wrap, Child> && ...)
    [[nodiscard]] inline auto wrap(LayoutAxis axis, Child&&... children) -> NodeBuilder<Wrap> {
        return wrap(axis).children(std::forward<Child>(children)...);
    }

    [[nodiscard]] inline auto surface(theme::NanTheme theme = theme::default_theme())
        -> NodeBuilder<Surface> {
        return make<Surface>(std::move(theme));
    }

    template<typename Child>
        requires detail::SettableChild<Surface, Child>
    [[nodiscard]] inline auto surface(Child&& child) -> NodeBuilder<Surface> {
        return surface().child(std::forward<Child>(child));
    }

    template<typename Child>
        requires detail::SettableChild<Surface, Child>
    [[nodiscard]] inline auto surface(theme::NanTheme theme, Child&& child)
        -> NodeBuilder<Surface> {
        return surface(std::move(theme)).child(std::forward<Child>(child));
    }

    [[nodiscard]] inline auto padding(foundation::NanInsets insets) -> NodeBuilder<Padding> {
        return make<Padding>(insets);
    }

    template<typename Child>
        requires detail::SettableChild<Padding, Child>
    [[nodiscard]] inline auto padding(foundation::NanInsets insets, Child&& child)
        -> NodeBuilder<Padding> {
        return padding(insets).child(std::forward<Child>(child));
    }

    [[nodiscard]] inline auto center() -> NodeBuilder<Center> {
        return make<Center>();
    }

    template<typename Child>
        requires detail::SettableChild<Center, Child>
    [[nodiscard]] inline auto center(Child&& child) -> NodeBuilder<Center> {
        return center().child(std::forward<Child>(child));
    }

    [[nodiscard]] inline auto expanded(int flex_factor = 1) -> NodeBuilder<Expanded> {
        return make<Expanded>(flex_factor);
    }

    template<typename Child>
        requires detail::SettableChild<Expanded, Child>
    [[nodiscard]] inline auto expanded(Child&& child) -> NodeBuilder<Expanded> {
        return expanded().child(std::forward<Child>(child));
    }

    template<typename Child>
        requires detail::SettableChild<Expanded, Child>
    [[nodiscard]] inline auto expanded(int flex_factor, Child&& child) -> NodeBuilder<Expanded> {
        return expanded(flex_factor).child(std::forward<Child>(child));
    }

    [[nodiscard]] inline auto flex_item(scene::LayoutFlexPolicy policy = {})
        -> NodeBuilder<FlexItem> {
        return make<FlexItem>(policy);
    }

    template<typename Child>
        requires detail::SettableChild<FlexItem, Child>
    [[nodiscard]] inline auto flex_item(Child&& child) -> NodeBuilder<FlexItem> {
        return flex_item().child(std::forward<Child>(child));
    }

    template<typename Child>
        requires detail::SettableChild<FlexItem, Child>
    [[nodiscard]] inline auto flex_item(scene::LayoutFlexPolicy policy, Child&& child)
        -> NodeBuilder<FlexItem> {
        return flex_item(policy).child(std::forward<Child>(child));
    }

    [[nodiscard]] inline auto scroll_view(ScrollAxis axis = ScrollAxis::vertical)
        -> NodeBuilder<ScrollView> {
        return make<ScrollView>(axis);
    }

    template<typename Child>
        requires detail::SettableChild<ScrollView, Child>
    [[nodiscard]] inline auto scroll_view(Child&& child) -> NodeBuilder<ScrollView> {
        return scroll_view().child(std::forward<Child>(child));
    }

    template<typename Child>
        requires detail::SettableChild<ScrollView, Child>
    [[nodiscard]] inline auto scroll_view(ScrollAxis axis, Child&& child)
        -> NodeBuilder<ScrollView> {
        return scroll_view(axis).child(std::forward<Child>(child));
    }

    [[nodiscard]] inline auto grid(int columns = 2) -> NodeBuilder<Grid> {
        return make<Grid>(columns);
    }

    template<typename... Child>
        requires(sizeof...(Child) > 0) && (detail::AddableChild<Grid, Child> && ...)
    [[nodiscard]] inline auto grid(int columns, Child&&... children) -> NodeBuilder<Grid> {
        return grid(columns).children(std::forward<Child>(children)...);
    }

    [[nodiscard]] inline auto stack() -> NodeBuilder<Stack> {
        return make<Stack>();
    }

    template<typename... Child>
        requires(sizeof...(Child) > 0) && (detail::AddableChild<Stack, Child> && ...)
    [[nodiscard]] inline auto stack(Child&&... children) -> NodeBuilder<Stack> {
        return stack().children(std::forward<Child>(children)...);
    }

    [[nodiscard]] inline auto
    aspect_ratio(float ratio = 1.0F, LayoutAlignment alignment = LayoutAlignment::center)
        -> NodeBuilder<AspectRatio> {
        return make<AspectRatio>(ratio, alignment);
    }

    template<typename Child>
        requires detail::SettableChild<AspectRatio, Child>
    [[nodiscard]] inline auto aspect_ratio(Child&& child) -> NodeBuilder<AspectRatio> {
        return aspect_ratio().child(std::forward<Child>(child));
    }

    template<typename Child>
        requires detail::SettableChild<AspectRatio, Child>
    [[nodiscard]] inline auto aspect_ratio(float ratio, Child&& child) -> NodeBuilder<AspectRatio> {
        return aspect_ratio(ratio).child(std::forward<Child>(child));
    }

    template<typename Child>
        requires detail::SettableChild<AspectRatio, Child>
    [[nodiscard]] inline auto aspect_ratio(float ratio, LayoutAlignment alignment, Child&& child)
        -> NodeBuilder<AspectRatio> {
        return aspect_ratio(ratio, alignment).child(std::forward<Child>(child));
    }

    [[nodiscard]] inline auto resizable(
        LayoutAxis axis = LayoutAxis::horizontal,
        theme::NanTheme theme = theme::default_theme()
    ) -> NodeBuilder<Resizable> {
        return make<Resizable>(axis, std::move(theme));
    }

    template<typename First, typename Second>
        requires detail::AddableChild<Resizable, First> && detail::AddableChild<Resizable, Second>
    [[nodiscard]] inline auto resizable(First&& first, Second&& second) -> NodeBuilder<Resizable> {
        return resizable().children(std::forward<First>(first), std::forward<Second>(second));
    }

    template<typename First, typename Second>
        requires detail::AddableChild<Resizable, First> && detail::AddableChild<Resizable, Second>
    [[nodiscard]] inline auto resizable(LayoutAxis axis, First&& first, Second&& second)
        -> NodeBuilder<Resizable> {
        return resizable(axis).children(std::forward<First>(first), std::forward<Second>(second));
    }

} // namespace nandina::widget::authoring

namespace nandina::widget
{
    /// Public root-view result. Builders remain the preferred composition type and
    /// materialize to this retained scene node at the page boundary.
    using View = std::shared_ptr<scene::NanNode2D>;
} // namespace nandina::widget

#endif // NANDINA_EXPERIMENT_WIDGET_AUTHORING_HPP
