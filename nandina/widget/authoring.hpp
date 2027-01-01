//
// widget/authoring - thin composition helpers over concrete widgets.
//
// `NodeBuilder<Node>` composes fine-grained, non-monopolistic CRTP capability mixins via
// `detail::OptionalMixin` so each concrete widget exposes ONLY the chainable methods it
// actually supports (precise IDE completion, concise diagnostics, zero runtime overhead).
// Widget-specific or third-party extensions specialize `BuilderExtension<Derived, Node>`.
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
#include <type_traits>
#include <utility>

namespace nandina::widget::authoring
{
    // Authoring 代码可直接写 percent(50) / fill / content，同时底层类型仍归 scene 所有。
    using scene::content;
    using scene::fill;
    using scene::percent;

    template<typename Node>
    class NodeBuilder;

    /// 面向组件专属或第三方自定义组件的开放式 DSL 扩展点。
    ///
    /// 特化 `BuilderExtension<Derived, MyWidget>` 即可为 `NodeBuilder<MyWidget>` 增加原生链式
    /// 方法，既无需修改框架头文件，也不会污染其他组件的补全列表。特化体内可通过
    /// `static_cast<Derived&>(*this).get()` 访问底层控件并返回 `Derived&`。
    template<typename Derived, typename Node>
    struct BuilderExtension {};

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

        template<typename T>
        struct ReactiveTarget {
            using type = T;
        };

        template<>
        struct ReactiveTarget<std::string> {
            using type = std::string_view;
        };

        template<typename T>
        using reactive_target_t = typename ReactiveTarget<std::remove_cvref_t<T>>::type;

        /// 约束可按左值引用传入的响应式值源（如 `Signal<T>` / `Computed<T>`），
        /// 避免与静态值重载产生歧义，同时在编译期阻止绑定临时右值导致悬垂引用。
        template<typename Source, typename Target>
        concept ReactiveSourceFor =
            !std::convertible_to<Source&, Target> && requires(Source& source) {
                { source.get() } -> std::convertible_to<reactive_target_t<Target>>;
            };

        template<typename MemFn>
        struct SetterArg;

        template<typename Class, typename Ret, typename Arg>
        struct SetterArg<Ret (Class::*)(Arg)> {
            using type = std::remove_cvref_t<Arg>;
        };

        template<typename Class, typename Ret, typename Arg>
        struct SetterArg<Ret (Class::*)(Arg) noexcept> {
            using type = std::remove_cvref_t<Arg>;
        };

        template<typename MemFn>
        using setter_arg_t = typename SetterArg<MemFn>::type;

        template<typename MemFn>
        concept SingleArgSetter = requires { typename SetterArg<MemFn>::type; };

        template<
            bool Enabled,
            template<typename, typename> class Mixin,
            typename Derived,
            typename Node>
        struct OptionalMixin {};

        template<template<typename, typename> class Mixin, typename Derived, typename Node>
        struct OptionalMixin<true, Mixin, Derived, Node>: Mixin<Derived, Node> {};

        /// Mixin 访问 `NodeBuilder` 内部状态的唯一友元入口（保持空基类零开销）。
        struct BuilderAccess {
            template<typename Derived>
            [[nodiscard]] static auto node(Derived& builder) noexcept -> auto& {
                return *builder.node_;
            }

            template<typename Derived>
            [[nodiscard]] static auto node_ptr(const Derived& builder) noexcept -> const auto& {
                return builder.node_;
            }

            template<typename Derived>
            [[nodiscard]] static auto binding_scope(const Derived& builder) noexcept
                -> reactive::ReactiveScope* {
                return builder.binding_scope_;
            }

            template<typename Derived>
            [[nodiscard]] static auto callback_lifetime(const Derived& builder) noexcept
                -> const std::optional<std::weak_ptr<void>>& {
                return builder.callback_lifetime_;
            }

            template<typename Derived, typename Handler>
            [[nodiscard]] static auto guard(const Derived& builder, Handler&& handler) {
                return builder.guarded(std::forward<Handler>(handler));
            }

            template<typename Derived, typename Setter, typename Source>
            static void bind_setter(Derived& builder, Setter setter, Source& source) {
                if (builder.binding_scope_ == nullptr) {
                    throw std::logic_error(
                        "NodeBuilder reactive property binding requires a BuildContext"
                    );
                }
                using Node = typename Derived::node_type;
                builder.binding_scope_->effect([weak = std::weak_ptr<Node>(builder.node_),
                                                setter = std::move(setter),
                                                &source] {
                    if (const auto current = weak.lock()) {
                        std::invoke(setter, *current, source.get());
                    }
                });
            }
        };

        // ── 能力概念（按功能而非组件归属判定，支持未来组件无缝复用）────────

        template<typename Node>
        concept HasOnClick = requires { &Node::set_on_click; };
        template<typename Node>
        concept HasOnPress = requires { &Node::set_on_press; };
        template<typename Node>
        concept HasOnRelease = requires { &Node::set_on_release; };
        template<typename Node>
        concept HasOnCancel = requires { &Node::set_on_cancel; };
        template<typename Node>
        concept HasOnHoverChanged = requires { &Node::set_on_hover_changed; };
        template<typename Node>
        concept HasOnFocusChanged = requires { &Node::set_on_focus_changed; };
        template<typename Node>
        concept HasOnPointerEvents = requires {
            &Node::set_on_pointer_down;
            &Node::set_on_pointer_up;
            &Node::set_on_pointer_move;
            &Node::set_on_pointer_enter;
            &Node::set_on_pointer_leave;
        };
        template<typename Node>
        concept HasOnGestureEvents = requires {
            &Node::set_on_double_click;
            &Node::set_on_long_press;
            &Node::set_on_drag_start;
            &Node::set_on_drag_move;
            &Node::set_on_drag_end;
        };
        template<typename Node>
        concept HasOnSubmit = requires { &Node::set_on_submit; };
        template<typename Node>
        concept HasOnChange = requires { &Node::set_on_change; };
        template<typename Node>
        concept HasOnRatioChanged = requires { &Node::set_on_ratio_changed; };
        template<typename Node>
        concept HasOnSelect = requires { &Node::set_on_select; };
        template<typename Node>
        concept HasOnSubmenu = requires { &Node::set_on_submenu; };
        template<typename Node>
        concept HasOnClose = requires { &Node::set_on_close; };
        template<typename Node>
        concept HasOnRemove = requires { &Node::set_on_remove; };
        template<typename Node>
        concept HasOnDismiss = requires { &Node::set_on_dismiss; };
        template<typename Node>
        concept HasOnOpen = requires { &Node::set_on_open; };
        template<typename Node>
        concept HasOnConfirm = requires { &Node::set_on_confirm; };
        template<typename Node>
        concept HasOnPageChange = requires { &Node::set_on_page_change; };
        template<typename Node>
        concept HasOnSelectionChanged = requires { &Node::set_on_selection_changed; };
        template<typename Node>
        concept HasOnActivated = requires { &Node::set_on_activated; };

        template<typename Node>
        concept HasSelectionMode = requires { &Node::set_selection_mode; }
            && SingleArgSetter<decltype(&Node::set_selection_mode)>;
        template<typename Node>
        concept HasSingleChecked = requires(Node& n, bool b) { n.set_checked(b); };
        template<typename Node>
        concept HasKeyedChecked =
            requires(Node& n, std::string_view id, bool b) { n.set_checked(id, b); };
        template<typename Node>
        concept HasLabelMaxLines = requires(Node& n, int l) { n.set_label_max_lines(l); };
        template<typename Node>
        concept HasIndeterminate = requires(Node& n, bool v) { n.set_indeterminate(v); };
        template<typename Node>
        concept HasInitialsMode = requires(Node& n, AvatarInitials m) { n.set_initials_mode(m); };
        template<typename Node>
        concept HasRemovable = requires(Node& n, bool v) { n.set_removable(v); };
        template<typename Node>
        concept HasDismissible = requires(Node& n, bool v) { n.set_dismissible(v); };
        template<typename Node>
        concept HasDismissLabel = requires(Node& n, std::string s) { n.set_dismiss_label(s); };
        template<typename Node>
        concept HasBubbleMaxWidth = requires(Node& n, float w) { n.set_bubble_max_width(w); };
        template<typename Node>
        concept HasPanelWidth = requires(Node& n, float w) { n.set_panel_width(w); };
        template<typename Node>
        concept HasPanelMaxWidth = requires(Node& n, float w) { n.set_panel_max_width(w); };
        template<typename Node>
        concept HasDescriptionMaxLines =
            requires(Node& n, int l) { n.set_description_max_lines(l); };
        template<typename Node>
        concept HasDescriptionOverflow =
            requires(Node& n, theme::TextOverflow o) { n.set_description_overflow(o); };
        template<typename Node>
        concept HasMaxListHeight = requires(Node& n, float h) { n.set_max_list_height(h); };
        template<typename Node>
        concept HasPlacement =
            requires { &Node::set_placement; } && SingleArgSetter<decltype(&Node::set_placement)>;
        template<typename Node>
        concept HasAlignment =
            requires { &Node::set_alignment; } && SingleArgSetter<decltype(&Node::set_alignment)>;
        template<typename Node>
        concept HasAxis = requires(Node& n, LayoutAxis a) { n.set_axis(a); };
        template<typename Node>
        concept HasOrientation = requires { &Node::set_orientation; }
            && SingleArgSetter<decltype(&Node::set_orientation)>;
        template<typename Node>
        concept HasDisabled = requires(Node& n, bool v) { n.set_disabled(v); };
        template<typename Node>
        concept HasTabDisabled =
            requires(Node& n, std::size_t i, bool v) { n.set_tab_disabled(i, v); };
        template<typename Node>
        concept HasResizablePanes = requires(Node& n, float v, bool b) {
            n.set_ratio(v);
            n.set_default_ratio(v);
            n.set_min_first_extent(v);
            n.set_min_second_extent(v);
            n.set_min_panes_extent(v, v);
            n.set_handle_thickness(v);
            n.set_keyboard_step(v);
            n.set_reset_on_double_click(b);
        };
        template<typename Node>
        concept HasValue =
            requires { &Node::set_value; } && SingleArgSetter<decltype(&Node::set_value)>;
        template<typename Node>
        concept HasRangeSlider = requires(Node& n, float v, bool b, std::string s) {
            n.set_range(v, v);
            n.set_step(v);
            n.set_show_value_label(b);
            n.set_value_suffix(std::move(s));
            n.set_wheel_enabled(b);
        };
        template<typename Node>
        concept HasTone =
            requires { &Node::set_tone; } && SingleArgSetter<decltype(&Node::set_tone)>;
        template<typename Node>
        concept HasTreatment =
            requires { &Node::set_treatment; } && SingleArgSetter<decltype(&Node::set_treatment)>;
        template<typename Node>
        concept HasOpen = requires(Node& n, bool v) { n.set_open(v); };
        template<typename Node>
        concept HasTransitionDuration =
            requires(Node& n, float s) { n.set_transition_duration(s); };
        template<typename Node>
        concept HasUniformGap = requires(Node& n, float g) { n.set_gap(g); };
        template<typename Node>
        concept HasTwoAxisGap = requires(Node& n, float c, float r) { n.set_gap(c, r); };
        template<typename Node>
        concept HasGap = HasUniformGap<Node> || HasTwoAxisGap<Node>;
        template<typename Node>
        concept HasColumnGap = requires(Node& n, float g) { n.set_column_gap(g); };
        template<typename Node>
        concept HasRowGap = requires(Node& n, float g) { n.set_row_gap(g); };
        template<typename Node>
        concept HasRunGap = requires(Node& n, float g) { n.set_run_gap(g); };
        template<typename Node>
        concept HasColumns =
            requires { &Node::set_columns; } && SingleArgSetter<decltype(&Node::set_columns)>;
        template<typename Node>
        concept HasMainAlignment =
            requires(Node& n, LayoutAlignment a) { n.set_main_alignment(a); };
        template<typename Node>
        concept HasCrossAlignment =
            requires(Node& n, LayoutAlignment a) { n.set_cross_alignment(a); };
        template<typename Node>
        concept HasRunAlignment = requires(Node& n, LayoutAlignment a) { n.set_run_alignment(a); };
        template<typename Node>
        concept HasTextContent = requires(Node& n, std::string s) { n.set_text(std::move(s)); };
        template<typename Node>
        concept HasPlaceholder =
            requires(Node& n, std::string s) { n.set_placeholder(std::move(s)); };
        template<typename Node>
        concept HasInputPurpose =
            requires(Node& n, scene::TextInputPurpose p) { n.set_input_purpose(p); };
        template<typename Node>
        concept HasReadOnly = requires(Node& n, bool v) { n.set_read_only(v); };
        template<typename Node>
        concept HasInvalid = requires(Node& n, bool v) { n.set_invalid(v); };
        template<typename Node>
        concept HasCaret = requires(Node& n, CaretStyle s, CaretShape sh, bool b, float f) {
            n.set_caret_style(s);
            n.set_caret_shape(sh);
            n.set_caret_blink(b);
            n.set_caret_blink_interval(f);
        };
        template<typename Node>
        concept HasFontRequest =
            requires(Node& n, theme::FontRequest r) { n.set_font(std::move(r)); };
        template<typename Node>
        concept HasFontFamily =
            requires(Node& n, resource::ResourceKey k) { n.set_font_family(std::move(k)); };
        template<typename Node>
        concept HasFontWeight = requires(Node& n, int w) { n.set_font_weight(w); };
        template<typename Node>
        concept HasFontSlant = requires(Node& n, theme::FontSlant s) { n.set_font_slant(s); };
        template<typename Node>
        concept HasTextWrap = requires(Node& n, theme::TextWrap w) { n.set_wrap(w); }
            || requires(Node& n, theme::TextWrap w) { n.set_text_wrap(w); };
        template<typename Node>
        concept HasTextOverflow = requires(Node& n, theme::TextOverflow o) { n.set_overflow(o); }
            || requires(Node& n, theme::TextOverflow o) { n.set_text_overflow(o); };
        template<typename Node>
        concept HasMaxLines = requires(Node& n, int l) { n.set_max_lines(l); };
        template<typename Node>
        concept HasBoxStyle =
            requires(Node& n, theme::BoxStyle s) { n.set_box_style(std::move(s)); };
        template<typename Node>
        concept HasPadding = requires(Node& n, foundation::NanInsets i) { n.set_padding(i); };
        template<typename Node>
        concept HasContentInsets =
            requires(Node& n, foundation::NanInsets i) { n.set_content_insets(i); };
        template<typename Node>
        concept HasSource = requires(Node& n, std::string s) { n.set_source(std::move(s)); };
        template<typename Node>
        concept HasTint = requires(Node& n, foundation::NanColor c) { n.set_tint(c); };
        template<typename Node>
        concept HasPlaceholderColor =
            requires(Node& n, foundation::NanColor c) { n.set_placeholder_color(c); };
        template<typename Node>
        concept HasLoadMode = requires(Node& n, ImageLoadMode m) { n.set_load_mode(m); };
        template<typename Node>
        concept HasImageScale = requires(Node& n, ImageScale m, scene::PercentLength p) {
            n.set_scale_mode(m);
            n.set_cover_anchor(p, p);
        };
        template<typename Node>
        concept HasFontSize = requires(Node& n, float s) { n.set_font_size(s); };
        template<typename Node>
        concept HasTextSize = requires(Node& n, theme::TextSize s) { n.set_text_size(s); };
        template<typename Node>
        concept HasLeading = requires(Node& n, theme::Leading l) { n.set_leading(l); };
        template<typename Node>
        concept HasLineHeight = requires(Node& n, float f) { n.set_line_height(f); };
        template<typename Node>
        concept HasTypographyRole =
            requires(Node& n, theme::TypographyRole r) { n.set_typography_role(r); };
        template<typename Node>
        concept HasColorToken = requires(Node& n, theme::ColorToken t) { n.set_color_token(t); };
        template<typename Node>
        concept HasTextAlign = requires(Node& n, theme::TextAlign a) { n.set_align(a); }
            || requires(Node& n, theme::TextAlign a) { n.set_text_align(a); };
        template<typename Node>
        concept HasTextVerticalAlign =
            requires(Node& n, theme::TextVerticalAlign a) { n.set_vertical_align(a); };
        template<typename Node>
        concept HasWheelStep = requires(Node& n, float s) { n.set_wheel_step(s); };
        template<typename Node>
        concept HasScrollbarVisibility =
            requires(Node& n, scene::ScrollbarVisibility v) { n.set_scrollbar_visibility(v); };
        template<typename Node>
        concept HasScrollBehavior =
            requires(Node& n, scene::ScrollBehavior b) { n.set_scroll_behavior(b); };
        template<typename Node>
        concept HasContextMenuEnabled =
            requires(Node& n, bool e) { n.set_context_menu_enabled(e); };
        template<typename Node>
        concept HasTableCells =
            requires(Node& n, std::vector<std::shared_ptr<scene::NanControl>> cells) {
                n.set_header(std::move(cells));
                n.add_row(std::move(cells));
            };
        template<typename Node>
        concept HasAddChild =
            requires(Node& n, std::shared_ptr<scene::NanControl> c) { n.add(std::move(c)); };
        template<typename Node>
        concept HasSetChild =
            requires(Node& n, std::shared_ptr<scene::NanControl> c) { n.set_child(std::move(c)); };
        template<typename Node>
        concept HasExtent = requires(Node& n, float e) { n.set_extent(e); };

        // ── CRTP 能力 Mixin ─────────────────────────────────────────────────

        template<typename Derived, typename Node>
        struct ControlLayoutMixin {
            auto anchor_to(scene::AnchorSpec spec) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_anchors(std::move(spec));
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, scene::AnchorSpec>
            auto anchor_to(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                if (BuilderAccess::binding_scope(self) == nullptr) {
                    throw std::logic_error("NodeBuilder anchor_to binding requires a BuildContext");
                }
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, scene::AnchorSpec spec) { node.set_anchors(std::move(spec)); },
                    source
                );
                return self;
            }

            auto width(float width) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_width(width);
                return self;
            }

            auto width(scene::PercentLength width) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_width(width);
                return self;
            }

            auto width(scene::FillLength width) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_width(width);
                return self;
            }

            auto width(scene::ContentLength width) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_width(width);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, float>
            auto width(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, float v) { node.set_width(v); },
                    source
                );
                return self;
            }

            auto height(float height) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_height(height);
                return self;
            }

            auto height(scene::PercentLength height) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_height(height);
                return self;
            }

            auto height(scene::FillLength height) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_height(height);
                return self;
            }

            auto height(scene::ContentLength height) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_height(height);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, float>
            auto height(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, float v) { node.set_height(v); },
                    source
                );
                return self;
            }

            auto min_width(float width) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_min_width(width);
                return self;
            }

            auto min_width(scene::PercentLength width) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_min_width(width);
                return self;
            }

            auto max_width(float width) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_max_width(width);
                return self;
            }

            auto max_width(scene::PercentLength width) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_max_width(width);
                return self;
            }

            auto min_height(float height) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_min_height(height);
                return self;
            }

            auto min_height(scene::PercentLength height) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_min_height(height);
                return self;
            }

            auto max_height(float height) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_max_height(height);
                return self;
            }

            auto max_height(scene::PercentLength height) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_max_height(height);
                return self;
            }

            auto aspect_ratio(float ratio) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_aspect_ratio(ratio);
                return self;
            }

            auto autofocus() -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).request_focus();
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct Node2DPresentationMixin {
            auto opacity(float opacity) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_local_opacity(opacity);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, float>
            auto opacity(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, float v) { node.set_local_opacity(v); },
                    source
                );
                return self;
            }

            auto translate(foundation::NanPoint translate) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_presentation_translate(std::move(translate));
                return self;
            }

            auto scale(foundation::NanPoint scale) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_presentation_scale(std::move(scale));
                return self;
            }

            auto scale(float scale) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_presentation_scale(
                    foundation::NanPoint(scale, scale)
                );
                return self;
            }

            auto transform_origin(scene::TransformOrigin origin) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_transform_origin(origin);
                return self;
            }

            template<visual::Path Path, typename Value>
                requires property::WritableValue<Node, Path, Value>
            auto set(Path path, Value&& value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                property::write(BuilderAccess::node(self), path, std::forward<Value>(value));
                return self;
            }

            template<visual::Path Path, typename Source>
                requires property::Writable<Node, Path> && requires(Source& source) {
                    { source.get() } -> std::convertible_to<property::value_t<Path>>;
                }
            auto bind(Path path, Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                if (BuilderAccess::binding_scope(self) == nullptr) {
                    throw std::logic_error("NodeBuilder property binding requires a BuildContext");
                }
                BuilderAccess::bind_setter(
                    self,
                    [path](Node& node, auto&& value) {
                        property::write(node, path, std::forward<decltype(value)>(value));
                    },
                    source
                );
                return self;
            }

            template<visual::Path Path>
                requires property::Animatable<Node, Path>
            auto behavior(Path path, motion::Behavior<property::value_t<Path>> behavior)
                -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                property::set_behavior(BuilderAccess::node(self), path, std::move(behavior));
                return self;
            }

            /// 声明式缓动：`.behavior(visual::container.radius, motion::tween(0.3F).easing(...))`。
            template<visual::Path Path>
                requires property::Animatable<Node, Path>
            auto behavior(Path path, motion::TweenSpec spec) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                property::set_behavior(
                    BuilderAccess::node(self),
                    path,
                    spec.behavior<property::value_t<Path>>()
                );
                return self;
            }

            /// 声明式弹簧：`.spring(visual::container.radius, motion::spring().stiffness(280.0F))`。
            template<visual::Path Path>
                requires property::Springable<Node, Path>
            auto spring(Path path, motion::SpringSpec spec) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                property::set_spring(BuilderAccess::node(self), path, std::move(spec));
                return self;
            }

            /// Declare a reusable group without starting it. Capture the returned weak
            /// handle by value in callbacks and call play() after the node is mounted.
            template<NodeMotionPath... Paths>
                requires(sizeof...(Paths) > 0)
            [[nodiscard]] auto group(NanAnimationSpec<Paths...> spec) const
                -> NanAnimation<Node, Paths...> {
                const auto& self = static_cast<const Derived&>(*this);
                return NanAnimation<Node, Paths...>(
                    std::weak_ptr<Node>(BuilderAccess::node_ptr(self)),
                    std::move(spec)
                );
            }
        };

        // ── 回调 Mixin ──────────────────────────────────────────────────────

        template<typename Derived, typename Node>
        struct OnClickMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_click(std::forward<Handler>(handler));
                }
            auto on_click(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_click(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnPressMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_press(std::forward<Handler>(handler));
                }
            auto on_press(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_press(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnReleaseMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_release(std::forward<Handler>(handler));
                }
            auto on_release(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_release(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnCancelMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_cancel(std::forward<Handler>(handler));
                }
            auto on_cancel(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_cancel(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnHoverChangedMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_hover_changed(std::forward<Handler>(handler));
                }
            auto on_hover_changed(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_hover_changed(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnFocusChangedMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_focus_changed(std::forward<Handler>(handler));
                }
            auto on_focus_changed(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_focus_changed(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnPointerEventsMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_pointer_down(std::forward<Handler>(handler));
                }
            auto on_pointer_down(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_pointer_down(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }

            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_pointer_up(std::forward<Handler>(handler));
                }
            auto on_pointer_up(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_pointer_up(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }

            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_pointer_move(std::forward<Handler>(handler));
                }
            auto on_pointer_move(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_pointer_move(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }

            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_pointer_enter(std::forward<Handler>(handler));
                }
            auto on_pointer_enter(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_pointer_enter(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }

            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_pointer_leave(std::forward<Handler>(handler));
                }
            auto on_pointer_leave(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_pointer_leave(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnGestureEventsMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_double_click(std::forward<Handler>(handler));
                }
            auto on_double_click(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_double_click(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }

            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_long_press(std::forward<Handler>(handler));
                }
            auto on_long_press(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_long_press(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }

            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_drag_start(std::forward<Handler>(handler));
                }
            auto on_drag_start(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_drag_start(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }

            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_drag_move(std::forward<Handler>(handler));
                }
            auto on_drag_move(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_drag_move(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }

            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_drag_end(std::forward<Handler>(handler));
                }
            auto on_drag_end(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_drag_end(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnSubmitMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_submit(std::forward<Handler>(handler));
                }
            auto on_submit(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_submit(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnChangeMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_change(std::forward<Handler>(handler));
                }
            auto on_change(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_change(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnRatioChangedMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_ratio_changed(std::forward<Handler>(handler));
                }
            auto on_ratio_changed(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_ratio_changed(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnSelectMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_select(std::forward<Handler>(handler));
                }
            auto on_select(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_select(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnSubmenuMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_submenu(std::forward<Handler>(handler));
                }
            auto on_submenu(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_submenu(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnCloseMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_close(std::forward<Handler>(handler));
                }
            auto on_close(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_close(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnRemoveMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_remove(std::forward<Handler>(handler));
                }
            auto on_remove(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_remove(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnDismissMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_dismiss(std::forward<Handler>(handler));
                }
            auto on_dismiss(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_dismiss(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnOpenMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_open(std::forward<Handler>(handler));
                }
            auto on_open(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_open(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnConfirmMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_confirm(std::forward<Handler>(handler));
                }
            auto on_confirm(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_confirm(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnPageChangeMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_page_change(std::forward<Handler>(handler));
                }
            auto on_page_change(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_page_change(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnSelectionChangedMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_selection_changed(std::forward<Handler>(handler));
                }
            auto on_selection_changed(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_selection_changed(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OnActivatedMixin {
            template<typename Handler>
                requires requires(Node& node, Handler&& handler) {
                    node.set_on_activated(std::forward<Handler>(handler));
                }
            auto on_activated(Handler&& handler) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_on_activated(
                    BuilderAccess::guard(self, std::forward<Handler>(handler))
                );
                return self;
            }
        };

        // ── 文本与排版 Mixin ────────────────────────────────────────────────

        template<typename Derived, typename Node>
        struct TextContentMixin {
            auto text(std::string value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_text(std::move(value));
                return self;
            }

            /// 响应式文本源重载：直接传入 `Signal<std::string>` / `Computed<std::string>`。
            /// 对支持 `bind_text` 的组件（如 `Label`）走单源绑定，其余文本控件走作用域监听。
            template<typename Source>
                requires ReactiveSourceFor<Source, std::string>
            auto text(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                auto& target = BuilderAccess::node(self);
                if constexpr (requires(reactive::ReactiveScope& scope) {
                                  target.bind_text(source);
                                  target.bind_text(scope, source);
                              })
                {
                    if (auto* scope = BuilderAccess::binding_scope(self); scope != nullptr) {
                        target.bind_text(*scope, source);
                    }
                    else {
                        target.bind_text(source);
                    }
                }
                else {
                    BuilderAccess::bind_setter(
                        self,
                        [](Node& node, std::string_view value) {
                            node.set_text(std::string(value));
                        },
                        source
                    );
                }
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct FontRequestMixin {
            auto font(theme::FontRequest request) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_font(std::move(request));
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct FontFamilyMixin {
            auto font_family(resource::ResourceKey family) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_font_family(std::move(family));
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct FontWeightMixin {
            auto font_weight(int weight) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_font_weight(weight);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct FontSlantMixin {
            auto font_slant(theme::FontSlant slant) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_font_slant(slant);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct FontSizeMixin {
            auto font_size(float size) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_font_size(size);
                return self;
            }

            auto font_size(scene::PercentLength size) -> Derived&
                requires requires(Node& node) { node.set_font_size(size); }
            {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_font_size(size);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, float>
            auto font_size(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, float v) { node.set_font_size(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct TextSizeMixin {
            /// Tailwind-style size step resolved through the active theme scale.
            auto text_size(theme::TextSize size) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_text_size(size);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, theme::TextSize>
            auto text_size(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, theme::TextSize v) { node.set_text_size(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct LeadingMixin {
            /// Leading step resolved through the theme scale (line-height multiplier).
            auto leading(theme::Leading leading) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_leading(leading);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, theme::Leading>
            auto leading(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, theme::Leading v) { node.set_leading(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct LineHeightMixin {
            /// Numeric line-height multiplier; overrides `leading()`.
            auto line_height(float factor) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_line_height(factor);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, float>
            auto line_height(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, float v) { node.set_line_height(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct TypographyRoleMixin {
            /// Semantic typography role (size + leading + weight/slant defaults).
            auto typography_role(theme::TypographyRole role) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_typography_role(role);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, theme::TypographyRole>
            auto typography_role(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, theme::TypographyRole v) { node.set_typography_role(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ColorTokenMixin {
            auto color_token(theme::ColorToken token) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_color_token(token);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, theme::ColorToken>
            auto color_token(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, theme::ColorToken v) { node.set_color_token(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct TextWrapMixin {
            auto text_wrap(theme::TextWrap wrap) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                if constexpr (requires(Node& node) { node.set_wrap(wrap); }) {
                    BuilderAccess::node(self).set_wrap(wrap);
                }
                else {
                    BuilderAccess::node(self).set_text_wrap(wrap);
                }
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, theme::TextWrap>
            auto text_wrap(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, theme::TextWrap wrap) {
                        if constexpr (requires { node.set_wrap(wrap); }) {
                            node.set_wrap(wrap);
                        }
                        else {
                            node.set_text_wrap(wrap);
                        }
                    },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct TextOverflowMixin {
            auto text_overflow(theme::TextOverflow overflow) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                if constexpr (requires(Node& node) { node.set_overflow(overflow); }) {
                    BuilderAccess::node(self).set_overflow(overflow);
                }
                else {
                    BuilderAccess::node(self).set_text_overflow(overflow);
                }
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, theme::TextOverflow>
            auto text_overflow(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, theme::TextOverflow overflow) {
                        if constexpr (requires { node.set_overflow(overflow); }) {
                            node.set_overflow(overflow);
                        }
                        else {
                            node.set_text_overflow(overflow);
                        }
                    },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct MaxLinesMixin {
            auto max_lines(int lines) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_max_lines(lines);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, int>
            auto max_lines(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, int lines) { node.set_max_lines(lines); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct TextAlignMixin {
            /// 统一的水平文本对齐入口（适用于 Label / Text / Button 及未来任何支持文本对齐的组件）。
            auto text_align(theme::TextAlign align) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                if constexpr (requires(Node& node) { node.set_text_align(align); }) {
                    BuilderAccess::node(self).set_text_align(align);
                }
                else {
                    BuilderAccess::node(self).set_align(align);
                }
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, theme::TextAlign>
            auto text_align(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, theme::TextAlign align) {
                        if constexpr (requires { node.set_text_align(align); }) {
                            node.set_text_align(align);
                        }
                        else {
                            node.set_align(align);
                        }
                    },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct TextVerticalAlignMixin {
            auto text_vertical_align(theme::TextVerticalAlign align) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_vertical_align(align);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, theme::TextVerticalAlign>
            auto text_vertical_align(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, theme::TextVerticalAlign align) {
                        node.set_vertical_align(align);
                    },
                    source
                );
                return self;
            }
        };

        // ── 语义变体与交互状态 Mixin（自动推导目标参数类型）──────────────────

        template<typename Derived, typename Node>
        struct ToneMixin {
            using Tone = setter_arg_t<decltype(&Node::set_tone)>;

            auto tone(Tone value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_tone(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, Tone>
            auto tone(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, Tone v) { node.set_tone(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct TreatmentMixin {
            using Treatment = setter_arg_t<decltype(&Node::set_treatment)>;

            auto treatment(Treatment value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_treatment(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, Treatment>
            auto treatment(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, Treatment v) { node.set_treatment(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct SelectionModeMixin {
            using Mode = setter_arg_t<decltype(&Node::set_selection_mode)>;

            auto selection_mode(Mode mode) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_selection_mode(mode);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct PlacementMixin {
            using Placement = setter_arg_t<decltype(&Node::set_placement)>;

            auto placement(Placement value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_placement(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, Placement>
            auto placement(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, Placement v) { node.set_placement(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct AlignmentMixin {
            using Alignment = setter_arg_t<decltype(&Node::set_alignment)>;

            auto alignment(Alignment value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_alignment(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, Alignment>
            auto alignment(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, Alignment v) { node.set_alignment(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OrientationMixin {
            using Orientation = setter_arg_t<decltype(&Node::set_orientation)>;

            auto orientation(Orientation value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_orientation(value);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ValueMixin {
            using Value = setter_arg_t<decltype(&Node::set_value)>;

            auto value(Value val) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_value(std::move(val));
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, Value>
            auto value(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, reactive_target_t<Value> v) {
                        if constexpr (std::same_as<Value, std::string>) {
                            node.set_value(std::string(v));
                        }
                        else {
                            node.set_value(std::move(v));
                        }
                    },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct DisabledMixin {
            auto disabled(bool value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_disabled(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, bool>
            auto disabled(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, bool v) { node.set_disabled(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct CheckedMixin {
            auto checked(bool value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_checked(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, bool>
            auto checked(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, bool v) { node.set_checked(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct KeyedCheckedMixin {
            auto checked(std::string_view id, bool value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_checked(id, value);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct IndeterminateMixin {
            auto indeterminate(bool value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_indeterminate(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, bool>
            auto indeterminate(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, bool v) { node.set_indeterminate(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct OpenMixin {
            auto open(bool value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_open(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, bool>
            auto open(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, bool v) { node.set_open(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ReadOnlyMixin {
            auto read_only(bool value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_read_only(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, bool>
            auto read_only(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, bool v) { node.set_read_only(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct InvalidMixin {
            auto invalid(bool value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_invalid(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, bool>
            auto invalid(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, bool v) { node.set_invalid(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct PlaceholderMixin {
            auto placeholder(std::string value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_placeholder(std::move(value));
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, std::string>
            auto placeholder(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, std::string_view v) { node.set_placeholder(std::string(v)); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct InputPurposeMixin {
            auto input_purpose(scene::TextInputPurpose purpose) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_input_purpose(purpose);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct CaretMixin {
            /// 输入光标外观（形状/闪烁）：`TextField` / `TextArea` 上的简写。
            auto caret_style(CaretStyle style) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_caret_style(style);
                return self;
            }

            auto caret_shape(CaretShape shape) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_caret_shape(shape);
                return self;
            }

            auto caret_blink(bool value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_caret_blink(value);
                return self;
            }

            auto caret_blink_interval(float seconds) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_caret_blink_interval(seconds);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ContextMenuEnabledMixin {
            auto context_menu_enabled(bool enabled) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_context_menu_enabled(enabled);
                return self;
            }
        };

        // ── 容器、滚动与专项能力 Mixin ──────────────────────────────────────

        template<typename Derived, typename Node>
        struct GapMixin {
            auto gap(float value) -> Derived&
                requires HasUniformGap<Node>
            {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_gap(value);
                return self;
            }

            auto gap(float column_gap, float row_gap) -> Derived&
                requires HasTwoAxisGap<Node>
            {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_gap(column_gap, row_gap);
                return self;
            }

            template<typename Source>
                requires HasUniformGap<Node> && ReactiveSourceFor<Source, float>
            auto gap(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, float v) { node.set_gap(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ColumnGapMixin {
            auto column_gap(float value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_column_gap(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, float>
            auto column_gap(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, float v) { node.set_column_gap(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct RowGapMixin {
            auto row_gap(float value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_row_gap(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, float>
            auto row_gap(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, float v) { node.set_row_gap(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct RunGapMixin {
            auto run_gap(float value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_run_gap(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, float>
            auto run_gap(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, float v) { node.set_run_gap(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ColumnsMixin {
            using Columns = setter_arg_t<decltype(&Node::set_columns)>;

            auto columns(Columns value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_columns(std::move(value));
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, Columns>
            auto columns(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, Columns v) { node.set_columns(std::move(v)); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct MainAlignmentMixin {
            auto main_alignment(LayoutAlignment alignment) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_main_alignment(alignment);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, LayoutAlignment>
            auto main_alignment(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, LayoutAlignment a) { node.set_main_alignment(a); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct CrossAlignmentMixin {
            auto cross_alignment(LayoutAlignment alignment) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_cross_alignment(alignment);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, LayoutAlignment>
            auto cross_alignment(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, LayoutAlignment a) { node.set_cross_alignment(a); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct RunAlignmentMixin {
            auto run_alignment(LayoutAlignment alignment) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_run_alignment(alignment);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, LayoutAlignment>
            auto run_alignment(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, LayoutAlignment a) { node.set_run_alignment(a); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct AxisMixin {
            auto axis(LayoutAxis value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_axis(value);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct BoxStyleMixin {
            auto box_style(theme::BoxStyle style) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_box_style(std::move(style));
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct PaddingMixin {
            auto padding(foundation::NanInsets insets) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_padding(insets);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ContentInsetsMixin {
            auto content_insets(foundation::NanInsets insets) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_content_insets(insets);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct WheelStepMixin {
            auto wheel_step(float step) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_wheel_step(step);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ScrollbarVisibilityMixin {
            auto scrollbar_visibility(scene::ScrollbarVisibility visibility) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_scrollbar_visibility(visibility);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ScrollBehaviorMixin {
            auto scroll_behavior(scene::ScrollBehavior behavior) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_scroll_behavior(behavior);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct RangeSliderMixin {
            auto range(float minimum, float maximum) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_range(minimum, maximum);
                return self;
            }

            auto step(float value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_step(value);
                return self;
            }

            auto show_value_label(bool show) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_show_value_label(show);
                return self;
            }

            auto value_formatter(std::function<std::string(float)> formatter) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                const auto& lifetime_opt = BuilderAccess::callback_lifetime(self);
                if (formatter && lifetime_opt) {
                    formatter = [lifetime = *lifetime_opt, fn = std::move(formatter)](float value) {
                        if (lifetime.expired()) {
                            char buffer[32] {};
                            const auto [end, error] = std::to_chars(
                                buffer,
                                buffer + sizeof(buffer),
                                value,
                                std::chars_format::general,
                                6
                            );
                            return error == std::errc {} ? std::string(buffer, end)
                                                         : std::string {};
                        }
                        return fn(value);
                    };
                }
                BuilderAccess::node(self).set_value_formatter(std::move(formatter));
                return self;
            }

            auto value_suffix(std::string suffix) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_value_suffix(std::move(suffix));
                return self;
            }

            auto wheel_enabled(bool on) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_wheel_enabled(on);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ResizablePanesMixin {
            auto ratio(float value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_ratio(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, float>
            auto ratio(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, float v) { node.set_ratio(v); },
                    source
                );
                return self;
            }

            auto default_ratio(float value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_default_ratio(value);
                return self;
            }

            auto min_first_extent(float extent) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_min_first_extent(extent);
                return self;
            }

            auto min_second_extent(float extent) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_min_second_extent(extent);
                return self;
            }

            auto min_panes_extent(float first_extent, float second_extent) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_min_panes_extent(first_extent, second_extent);
                return self;
            }

            auto handle_thickness(float thickness) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_handle_thickness(thickness);
                return self;
            }

            auto keyboard_step(float step) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_keyboard_step(step);
                return self;
            }

            auto reset_on_double_click(bool enabled) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_reset_on_double_click(enabled);
                return self;
            }

            template<typename Child>
                requires requires(Node& node, Child&& child) {
                    node.set_first_child(materialize(std::forward<Child>(child)));
                }
            auto first_child(Child&& child) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_first_child(materialize(std::forward<Child>(child)));
                return self;
            }

            template<typename Child>
                requires requires(Node& node, Child&& child) {
                    node.set_second_child(materialize(std::forward<Child>(child)));
                }
            auto second_child(Child&& child) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_second_child(materialize(std::forward<Child>(child)));
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct LabelMaxLinesMixin {
            auto label_max_lines(int lines) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_label_max_lines(lines);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct InitialsModeMixin {
            auto initials_mode(AvatarInitials mode) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_initials_mode(mode);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct RemovableMixin {
            auto removable(bool value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_removable(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, bool>
            auto removable(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, bool v) { node.set_removable(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct DismissibleMixin {
            auto dismissible(bool value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_dismissible(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, bool>
            auto dismissible(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, bool v) { node.set_dismissible(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct DismissLabelMixin {
            auto dismiss_label(std::string label) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_dismiss_label(std::move(label));
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct BubbleMaxWidthMixin {
            auto bubble_max_width(float width) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_bubble_max_width(width);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct PanelWidthMixin {
            auto panel_width(float width) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_panel_width(width);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct PanelMaxWidthMixin {
            auto panel_max_width(float width) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_panel_max_width(width);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct DescriptionMaxLinesMixin {
            auto description_max_lines(int lines) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_description_max_lines(lines);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct DescriptionOverflowMixin {
            auto description_overflow(theme::TextOverflow overflow) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_description_overflow(overflow);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct MaxListHeightMixin {
            auto max_list_height(float height) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_max_list_height(height);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct TransitionDurationMixin {
            auto transition_duration(float seconds) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_transition_duration(seconds);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ExtentMixin {
            auto extent(float value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_extent(value);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, float>
            auto extent(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, float v) { node.set_extent(v); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct TabDisabledMixin {
            auto tab_disabled(std::size_t index, bool value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_tab_disabled(index, value);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct SourceMixin {
            auto source(std::string value) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_source(std::move(value));
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, std::string>
            auto source(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, std::string_view v) { node.set_source(std::string(v)); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct TintMixin {
            auto tint(foundation::NanColor color) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_tint(color);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, foundation::NanColor>
            auto tint(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, foundation::NanColor c) { node.set_tint(c); },
                    source
                );
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct PlaceholderColorMixin {
            auto placeholder_color(foundation::NanColor color) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_placeholder_color(color);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct LoadModeMixin {
            auto load_mode(ImageLoadMode mode) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_load_mode(mode);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ImageScaleMixin {
            auto image_scale(ImageScale mode) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_scale_mode(mode);
                return self;
            }

            template<typename Source>
                requires ReactiveSourceFor<Source, ImageScale>
            auto image_scale(Source& source) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::bind_setter(
                    self,
                    [](Node& node, ImageScale m) { node.set_scale_mode(m); },
                    source
                );
                return self;
            }

            auto cover_anchor(scene::PercentLength horizontal, scene::PercentLength vertical)
                -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_cover_anchor(horizontal, vertical);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct TableCellsMixin {
            template<typename... Cell>
            auto header_cells(Cell&&... cells) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_header({materialize(std::forward<Cell>(cells))...});
                return self;
            }

            template<typename... Cell>
            auto row_cells(Cell&&... cells) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).add_row({materialize(std::forward<Cell>(cells))...});
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ChildrenMixin {
            template<typename... Child>
                requires(AddableChild<Node, Child> && ...)
            auto children(Child&&... child) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                (static_cast<void>(
                     BuilderAccess::node(self).add(materialize(std::forward<Child>(child)))
                 ),
                 ...);
                return self;
            }
        };

        template<typename Derived, typename Node>
        struct ChildMixin {
            template<typename Child>
                requires SettableChild<Node, Child>
            auto child(Child&& child) -> Derived& {
                auto& self = static_cast<Derived&>(*this);
                BuilderAccess::node(self).set_child(materialize(std::forward<Child>(child)));
                return self;
            }
        };
    } // namespace detail

    template<typename Node>
    class NodeBuilder:
        public detail::OptionalMixin<
            std::derived_from<Node, scene::NanControl>,
            detail::ControlLayoutMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            std::derived_from<Node, scene::NanNode2D>,
            detail::Node2DPresentationMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasOnClick<Node>, detail::OnClickMixin, NodeBuilder<Node>, Node>,
        public detail::
            OptionalMixin<detail::HasOnPress<Node>, detail::OnPressMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasOnRelease<Node>,
            detail::OnReleaseMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnCancel<Node>,
            detail::OnCancelMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnHoverChanged<Node>,
            detail::OnHoverChangedMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnFocusChanged<Node>,
            detail::OnFocusChangedMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnPointerEvents<Node>,
            detail::OnPointerEventsMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnGestureEvents<Node>,
            detail::OnGestureEventsMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnSubmit<Node>,
            detail::OnSubmitMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnChange<Node>,
            detail::OnChangeMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnRatioChanged<Node>,
            detail::OnRatioChangedMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnSelect<Node>,
            detail::OnSelectMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnSubmenu<Node>,
            detail::OnSubmenuMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasOnClose<Node>, detail::OnCloseMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasOnRemove<Node>,
            detail::OnRemoveMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnDismiss<Node>,
            detail::OnDismissMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasOnOpen<Node>, detail::OnOpenMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasOnConfirm<Node>,
            detail::OnConfirmMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnPageChange<Node>,
            detail::OnPageChangeMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnSelectionChanged<Node>,
            detail::OnSelectionChangedMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOnActivated<Node>,
            detail::OnActivatedMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasTextContent<Node>,
            detail::TextContentMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasFontRequest<Node>,
            detail::FontRequestMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasFontFamily<Node>,
            detail::FontFamilyMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasFontWeight<Node>,
            detail::FontWeightMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasFontSlant<Node>,
            detail::FontSlantMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasFontSize<Node>,
            detail::FontSizeMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasTextSize<Node>,
            detail::TextSizeMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasLeading<Node>, detail::LeadingMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasLineHeight<Node>,
            detail::LineHeightMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasTypographyRole<Node>,
            detail::TypographyRoleMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasColorToken<Node>,
            detail::ColorTokenMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasTextWrap<Node>,
            detail::TextWrapMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasTextOverflow<Node>,
            detail::TextOverflowMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasMaxLines<Node>,
            detail::MaxLinesMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasTextAlign<Node>,
            detail::TextAlignMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasTextVerticalAlign<Node>,
            detail::TextVerticalAlignMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasTone<Node>, detail::ToneMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasTreatment<Node>,
            detail::TreatmentMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasSelectionMode<Node>,
            detail::SelectionModeMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasPlacement<Node>,
            detail::PlacementMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasAlignment<Node>,
            detail::AlignmentMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasOrientation<Node>,
            detail::OrientationMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasValue<Node>, detail::ValueMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasDisabled<Node>,
            detail::DisabledMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasSingleChecked<Node>,
            detail::CheckedMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasKeyedChecked<Node>,
            detail::KeyedCheckedMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasIndeterminate<Node>,
            detail::IndeterminateMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasOpen<Node>, detail::OpenMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasReadOnly<Node>,
            detail::ReadOnlyMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasInvalid<Node>, detail::InvalidMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasPlaceholder<Node>,
            detail::PlaceholderMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasInputPurpose<Node>,
            detail::InputPurposeMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasCaret<Node>, detail::CaretMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasContextMenuEnabled<Node>,
            detail::ContextMenuEnabledMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasGap<Node>, detail::GapMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasColumnGap<Node>,
            detail::ColumnGapMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasRowGap<Node>, detail::RowGapMixin, NodeBuilder<Node>, Node>,
        public detail::
            OptionalMixin<detail::HasRunGap<Node>, detail::RunGapMixin, NodeBuilder<Node>, Node>,
        public detail::
            OptionalMixin<detail::HasColumns<Node>, detail::ColumnsMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasMainAlignment<Node>,
            detail::MainAlignmentMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasCrossAlignment<Node>,
            detail::CrossAlignmentMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasRunAlignment<Node>,
            detail::RunAlignmentMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasAxis<Node>, detail::AxisMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasBoxStyle<Node>,
            detail::BoxStyleMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasPadding<Node>, detail::PaddingMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasContentInsets<Node>,
            detail::ContentInsetsMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasWheelStep<Node>,
            detail::WheelStepMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasScrollbarVisibility<Node>,
            detail::ScrollbarVisibilityMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasScrollBehavior<Node>,
            detail::ScrollBehaviorMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasRangeSlider<Node>,
            detail::RangeSliderMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasResizablePanes<Node>,
            detail::ResizablePanesMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasLabelMaxLines<Node>,
            detail::LabelMaxLinesMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasInitialsMode<Node>,
            detail::InitialsModeMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasRemovable<Node>,
            detail::RemovableMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasDismissible<Node>,
            detail::DismissibleMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasDismissLabel<Node>,
            detail::DismissLabelMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasBubbleMaxWidth<Node>,
            detail::BubbleMaxWidthMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasPanelWidth<Node>,
            detail::PanelWidthMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasPanelMaxWidth<Node>,
            detail::PanelMaxWidthMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasDescriptionMaxLines<Node>,
            detail::DescriptionMaxLinesMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasDescriptionOverflow<Node>,
            detail::DescriptionOverflowMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasMaxListHeight<Node>,
            detail::MaxListHeightMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasTransitionDuration<Node>,
            detail::TransitionDurationMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasExtent<Node>, detail::ExtentMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasTabDisabled<Node>,
            detail::TabDisabledMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasSource<Node>, detail::SourceMixin, NodeBuilder<Node>, Node>,
        public detail::
            OptionalMixin<detail::HasTint<Node>, detail::TintMixin, NodeBuilder<Node>, Node>,
        public detail::OptionalMixin<
            detail::HasPlaceholderColor<Node>,
            detail::PlaceholderColorMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasLoadMode<Node>,
            detail::LoadModeMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasImageScale<Node>,
            detail::ImageScaleMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasTableCells<Node>,
            detail::TableCellsMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::OptionalMixin<
            detail::HasAddChild<Node>,
            detail::ChildrenMixin,
            NodeBuilder<Node>,
            Node>,
        public detail::
            OptionalMixin<detail::HasSetChild<Node>, detail::ChildMixin, NodeBuilder<Node>, Node>,
        public BuilderExtension<NodeBuilder<Node>, Node> {
        friend struct detail::BuilderAccess;

        std::shared_ptr<Node> node_;
        scene::NodeRef<Node> identity_;

    public:
        using node_type = Node;

        // Author handles expose immutable relation values, not writable geometry.
        const scene::AnchorLines anchor {identity_.anchor};
        const typename scene::NodeRef<Node>::Parent parent {identity_.parent};

        explicit NodeBuilder(std::shared_ptr<Node> node): node_(std::move(node)) {
            if (!node_) {
                throw std::invalid_argument("NodeBuilder node cannot be null");
            }
            identity_.bind(node_);
        }

        /// 将当前节点登记到 `scene::NodeRef`（与 `ui.ref<T>()` 成对使用，用于锚点布局等跨节点引用）。
        template<typename Target>
            requires std::derived_from<Node, Target>
        auto ref(const scene::NodeRef<Target>& target) -> NodeBuilder& {
            target.bind(node_);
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

    // ── 自由函数工厂：用简洁的名称创建常见布局容器 ───────────────────────────
    // 这些是 make<T>(args...) 的语义别名，不引入新的对象模型。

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
