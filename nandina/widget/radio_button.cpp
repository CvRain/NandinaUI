//
// widget/radio_button - semantic single-choice control (radio group member).
//

#include "radio_button.hpp"

#include "internal/text_style_bridge.hpp"

#include "../foundation/input.hpp"

#include "../render/draw_context.hpp"
#include "../scene/input_event.hpp"
#include "../theme/theme_manager.hpp"
#include "primitives/box_painter.hpp"
#include "primitives/focus_ring_painter.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nandina::widget
{
    namespace
    {} // namespace

    RadioButton::RadioButton(
        std::string label,
        std::shared_ptr<RadioGroup> group,
        theme::NanTheme theme
    ):
        text_(std::move(label)) {
        system_ = theme::design_system_shared_from_theme(theme);
        theme_view_ = theme;
        set_group(std::move(group));
        apply_metrics();
    }

    RadioButton::~RadioButton() {
        if (group_) {
            group_->unregister_radio(this);
        }
    }

    auto
    RadioButton::create(std::string label, std::shared_ptr<RadioGroup> group, theme::NanTheme theme)
        -> std::shared_ptr<RadioButton> {
        return std::make_shared<RadioButton>(std::move(label), std::move(group), theme);
    }

    void RadioButton::set_label(std::string label) {
        text_.set_text(std::move(label));
        apply_metrics();
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto RadioButton::label() const -> std::string_view {
        return text_.text();
    }

    void RadioButton::apply_checked(const bool checked) {
        if (checked_ == checked) {
            return;
        }
        checked_ = checked;
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }

    void RadioButton::set_checked(const bool checked) {
        if (group_) {
            group_->sync_checked(this, checked);
            return;
        }
        apply_checked(checked);
    }

    auto RadioButton::checked() const -> bool {
        return checked_;
    }

    void RadioButton::select() {
        if (disabled()) {
            return;
        }
        const auto self = weak_from_this().lock();
        const auto group = group_;
        const bool previous = checked_;
        if (group) {
            group->select(this);
        }
        else if (!checked_) {
            apply_checked(true);
        }
        if (checked_ && !previous) {
            if (auto callback = on_change_) {
                callback(true);
            }
            checked_changed_.emit(true);
        }
    }

    void RadioButton::set_group(std::shared_ptr<RadioGroup> group) {
        if (group_ == group) {
            return;
        }
        if (group_) {
            group_->unregister_radio(this);
        }
        group_ = std::move(group);
        if (group_) {
            group_->register_radio(this);
        }
    }

    auto RadioButton::group() const -> const std::shared_ptr<RadioGroup>& {
        return group_;
    }

    void RadioButton::set_on_change(std::function<void(bool)> callback) {
        on_change_ = std::move(callback);
    }

    auto RadioButton::checked_changed() const -> const reactive::Event<bool>& {
        return checked_changed_;
    }

    void RadioButton::set_theme(theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        system_explicit_ = true;
        theme_view_ = theme;
        apply_metrics();
        mark_layout_dirty();
    }

    auto RadioButton::theme_ref() const -> const theme::NanTheme& {
        return theme_view_;
    }

    void RadioButton::set_override(theme::RadioButtonRecipeRule rule) {
        override_ = std::move(rule);
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::layout);
    }

    auto RadioButton::visual_state() const -> theme::RadioButtonVisualState {
        if (disabled()) {
            return theme::RadioButtonVisualState::disabled;
        }
        if (pressed()) {
            return theme::RadioButtonVisualState::pressed;
        }
        if (hovered()) {
            return theme::RadioButtonVisualState::hovered;
        }
        if (focused()) {
            return theme::RadioButtonVisualState::focused;
        }
        return theme::RadioButtonVisualState::normal;
    }

    auto RadioButton::resolved_style() const -> theme::ResolvedRadioButtonStyle {
        return resolved_style(visual_state());
    }

    auto RadioButton::resolved_style(const theme::RadioButtonVisualState state) const
        -> theme::ResolvedRadioButtonStyle {
        auto style = theme::resolve_radio_button(*system_, appearance_, checked_, state);
        if (override_) {
            theme::apply_rule(*system_, appearance_, style, *override_);
        }
        return style;
    }

    void RadioButton::set_text_pipeline(text::TextPipeline pipeline) {
        text_.set_text_pipeline(std::move(pipeline));
        apply_metrics();
        mark_layout_dirty();
    }

    auto RadioButton::text_pipeline() const -> text::TextPipeline {
        return text_.text_pipeline();
    }

    void RadioButton::apply_default_text_pipeline(const text::TextPipeline& pipeline) {
        text_.apply_default_text_pipeline(pipeline);
        apply_metrics();
        mark_layout_dirty();
    }

    void RadioButton::apply_font_context(text::FontContext& context) {
        text_.apply_font_context(context);
        apply_metrics();
        mark_layout_dirty();
    }

    void RadioButton::on_style_context_changed(const theme::ResolvedStyleContext&) {
        apply_metrics();
        mark_layout_dirty();
    }

    void RadioButton::on_theme_changed(const theme::ThemeManager& manager) {
        appearance_ = manager.appearance();
        if (!system_explicit_) {
            system_ = manager.design_system_shared();
            theme_view_ = theme::NanTheme {system_->tokens, system_->palette(appearance_)};
        }
        apply_metrics();
        mark_layout_dirty();
    }

    auto RadioButton::on_input(scene::InputEvent& event) -> bool {
        if (event.type() == scene::EventType::focus_leave) {
            if (const auto group = group_; group != nullptr) {
                group->on_member_focus_leave(this);
            }
            return primitives::Pressable::on_input(event);
        }
        if (disabled()) {
            return primitives::Pressable::on_input(event);
        }
        if (const auto group = group_; group != nullptr) {
            if (event.type() == scene::EventType::key) {
                auto& key = static_cast<scene::KeyEvent&>(event);
                // 方向键 / Home / End / PageUp / PageDown 统一交给 RadioGroup 的共享漫游入口；
                // 非导航键返回 false，继续走 Pressable（Enter / Space 激活）。
                if (key.is_press_or_repeat() && group->handle_key(this, key)) {
                    event.accept();
                    return true;
                }
            }
            else if (event.type() == scene::EventType::text_input) {
                if (group->handle_text(this, static_cast<scene::TextInputEvent&>(event))) {
                    event.accept();
                    return true;
                }
            }
        }
        return primitives::Pressable::on_input(event);
    }

    void RadioButton::on_process(const float dt) {
        // 组不是场景节点，没有自己的 dt 来源。焦点在场景树里是排他的，因此由持焦点的
        // 成员代为推进组的 typeahead 时钟，每帧恰好一次。
        if (group_ && focused()) {
            group_->advance_time(dt);
            if (!group_->typeahead_buffer().empty()) {
                request_wakeup_after_ms(250);
            }
        }
    }

    void RadioButton::on_draw(render::DrawContext& context) {
        const auto style = resolved_style();
        const auto world = render::world_bounds_from_local(context.world_transform(), local_rect());
        const float box_size = context.logical_to_screen(style.metrics.box_size);
        const float box_top = world.get_top() + (world.get_height() - box_size) * 0.5F;
        const auto box =
            foundation::NanRect::from_xywh(world.get_left(), box_top, box_size, box_size);
        const float opacity = context.opacity();

        primitives::BoxPainter::paint(context, box, style.indicator, opacity);
        if (checked_) {
            const auto dot = style.dot.with_alpha(style.dot.alpha() * opacity);
            context.device().draw_circle(
                foundation::NanPoint(
                    box.get_left() + box_size * 0.5F,
                    box.get_top() + box_size * 0.5F
                ),
                context.logical_to_screen(style.metrics.box_size * 0.25F),
                dot
            );
        }

        apply_text_style();
        const float text_height = context.logical_to_screen(text_.measured_text_height());
        const auto text_position = foundation::NanPoint(
            box.get_right() + context.logical_to_screen(style.metrics.gap),
            world.get_top() + (world.get_height() - text_height) * 0.5F
        );
        text_.draw_at(context, text_position);

        if (focused() && !disabled() && primitives::focus_hint_visible(*this)) {
            // 焦点环按 focused 状态独立解析：hovered / pressed / dragging 只决定控件的
            // 指针反馈，不能把键盘焦点提示吃掉。
            const auto focused_style = resolved_style(theme::RadioButtonVisualState::focused);
            primitives::FocusRingPainter::paint(
                context,
                world,
                focused_style.focus,
                opacity,
                style.indicator.radius
            );
        }
    }

    auto RadioButton::on_measure(const foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        const auto style = resolved_style();
        apply_text_style();
        const float text_width = std::isfinite(constraints.max_width)
            ? std::max(0.0F, constraints.max_width - style.metrics.box_size - style.metrics.gap)
            : constraints.max_width;
        const auto text_size = text_.measure_layout(
            foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = text_width,
                .min_height = 0.0F,
                .max_height = constraints.max_height,
            }
        );
        return constraints.constrain(
            foundation::NanSize(
                style.metrics.box_size + style.metrics.gap + text_size.get_width(),
                std::max(style.metrics.min_height, text_size.get_height())
            )
        );
    }

    void RadioButton::on_click() {
        select();
    }

    void RadioButton::on_pressable_state_changed() {
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    }

    auto RadioButton::semantics_properties() const -> semantics::Properties {
        return {
            .role = semantics::Role::radio,
            .label = std::string(label()),
            .state =
                {
                    .focusable = !disabled(),
                    .focused = focused(),
                    .disabled = disabled(),
                    .checked = checked_,
                },
            .actions = disabled() ? semantics::Action::none
                                  : semantics::Action::activate | semantics::Action::focus,
            .collection = collection_,
        };
    }

    auto RadioButton::on_semantics_action(const semantics::ActionRequest& request) -> bool {
        if (request.action != semantics::Action::activate || disabled()) {
            return false;
        }
        activate();
        return true;
    }

    void RadioButton::apply_metrics() {
        apply_text_style();
        const auto style = resolved_style();
        (void)text_.measure_layout(foundation::NanLayoutConstraints::loose());
        set_size(
            foundation::NanSize(
                style.metrics.box_size + style.metrics.gap + text_.width(),
                std::max(style.metrics.min_height, text_.height())
            )
        );
    }

    void RadioButton::apply_text_style() {
        const auto style = resolved_style();
        const auto& context = resolved_style_context();
        text::TextStyle text_style {
            .color = context.text_color_from_context ? context.text_color : style.label.color,
            .font_size = context.font_size_from_context ? context.font_size : style.label.font_size,
            .font = context.font_from_context ? context.font : text_.font(),
            .overflow = theme::TextOverflow::clip,
            .max_lines = 1,
        };
        internal::apply_type_metrics(text_style, style.label, context.font_from_context);
        if (!text_.style().approx_equals(text_style)) {
            text_.set_style(text_style);
        }
    }
} // namespace nandina::widget
