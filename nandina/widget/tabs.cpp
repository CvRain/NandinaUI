//
// widget/tabs - horizontal tab bar with single selection and roving keyboard focus.
//

#include "tabs.hpp"

#include "internal/text_style_bridge.hpp"

#include "../render/draw_context.hpp"
#include "../scene/animation_host.hpp"
#include "../scene/input_event.hpp"
#include "../scene/scene_tree.hpp"
#include "../theme/theme_manager.hpp"
#include "primitives/box_painter.hpp"
#include "primitives/focus_ring_painter.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <utility>

namespace nandina::widget
{
    class Tabs::TabSemanticsNode final: public scene::NanControl {
    public:
        TabSemanticsNode(Tabs* owner, const std::size_t index): owner_(owner), index_(index) {}

        void detach_owner() noexcept {
            owner_ = nullptr;
        }

        void set_index(const std::size_t index) noexcept {
            index_ = index;
        }

        [[nodiscard]] auto contains_point(foundation::NanPoint) const -> bool override {
            return false;
        }

        [[nodiscard]] auto semantics_properties() const -> semantics::Properties override {
            if (owner_ == nullptr || index_ >= owner_->labels_.size()) {
                return {};
            }
            const bool selected = owner_->selected_index_ == static_cast<int>(index_);
            const bool disabled = owner_->disabled_ || owner_->tab_disabled(index_);
            return {
                .role = semantics::Role::tab,
                .label = owner_->labels_[index_],
                .state =
                    {
                        .focusable = false,
                        .focused = owner_->focused_ && selected && !disabled,
                        .disabled = disabled,
                        .selected = selected,
                    },
                .actions = disabled ? semantics::Action::none : semantics::Action::activate,
                .collection = semantics::CollectionInfo::from_index(index_, owner_->labels_.size()),
            };
        }

        auto on_semantics_action(const semantics::ActionRequest& request) -> bool override {
            if (owner_ == nullptr || request.action != semantics::Action::activate
                || index_ >= owner_->labels_.size())
            {
                return false;
            }
            const auto owner_guard = owner_->weak_from_this().lock();
            return owner_->update_selection(static_cast<int>(index_), true);
        }

    private:
        Tabs* owner_ = nullptr;
        std::size_t index_ = 0;
    };

    Tabs::Tabs(std::vector<std::string> labels, theme::NanTheme theme):
        labels_(std::move(labels)),
        disabled_tabs_(labels_.size()) {
        system_ = theme::design_system_shared_from_theme(theme);
        theme_view_ = theme;
        rebuild_texts();
        apply_text_styles();
        measure_labels();
        layout_tab_semantics_nodes();
    }

    Tabs::~Tabs() {
        for (const auto& node: tab_nodes_) {
            if (node != nullptr) {
                node->detach_owner();
            }
        }
    }

    auto Tabs::create(std::vector<std::string> labels, theme::NanTheme theme)
        -> std::shared_ptr<Tabs> {
        return std::make_shared<Tabs>(std::move(labels), theme);
    }

    void Tabs::set_labels(std::vector<std::string> labels) {
        labels_ = std::move(labels);
        disabled_tabs_.assign(labels_.size(), false);
        focus_.reset_typeahead();
        if (labels_.empty()) {
            selected_index_ = 0;
        }
        else if (selected_index_ >= static_cast<int>(labels_.size())) {
            selected_index_ = static_cast<int>(labels_.size()) - 1;
        }
        rebuild_texts();
        apply_text_styles();
        mark_dirty(
            scene::DirtyFlags::paint | scene::DirtyFlags::layout | scene::DirtyFlags::semantics
        );
        clear_focus_if_inactive();
    }

    auto Tabs::label_count() const -> std::size_t {
        return labels_.size();
    }

    auto Tabs::label(const std::size_t index) const -> std::string_view {
        return index < labels_.size() ? labels_[index] : std::string_view {};
    }

    void Tabs::set_tab_disabled(const std::size_t index, const bool disabled) {
        if (index >= labels_.size() || disabled_tabs_[index] == disabled) {
            return;
        }
        disabled_tabs_[index] = disabled;
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
        tab_nodes_[index]->mark_dirty(scene::DirtyFlags::semantics);
        clear_focus_if_inactive();
    }

    auto Tabs::tab_disabled(const std::size_t index) const -> bool {
        return index < disabled_tabs_.size() && disabled_tabs_[index];
    }

    void Tabs::set_selected_index(const int index) {
        update_selection(index, false);
    }

    auto Tabs::selected_index() const -> int {
        return selected_index_;
    }

    auto Tabs::selected_label() const -> std::string_view {
        return label(static_cast<std::size_t>(selected_index_));
    }

    void Tabs::select(const int index) {
        update_selection(index, true);
    }

    auto Tabs::update_selection(const int index, const bool user_initiated) -> bool {
        if (labels_.empty()) {
            return false;
        }
        const int clamped = std::clamp(index, 0, static_cast<int>(labels_.size()) - 1);
        if (user_initiated && (disabled_ || disabled_tabs_[clamped])) {
            return false;
        }
        if (selected_index_ == clamped) {
            return true;
        }
        selected_index_ = clamped;
        if (apply_text_styles()) {
            mark_layout_dirty();
        }
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
        mark_tab_semantics_dirty();
        sync_indicator(user_initiated);
        if (!user_initiated) {
            return true;
        }
        const auto self = weak_from_this().lock();
        const int committed = selected_index_;
        if (auto callback = on_change_) {
            callback(committed);
        }
        selection_changed_.emit(committed);
        return true;
    }

    void Tabs::set_disabled(const bool disabled) {
        if (disabled_ == disabled) {
            return;
        }
        update_interaction_state(disabled, false);
        clear_focus_if_inactive();
    }

    void Tabs::update_interaction_state(const bool disabled, const bool focused) {
        if (disabled_ == disabled && focused_ == focused) {
            return;
        }
        const auto before = resolved_style().metrics;
        disabled_ = disabled;
        focused_ = focused;
        const auto after = resolved_style().metrics;
        const bool type_changed = apply_text_styles();
        if (type_changed || before.gap != after.gap || before.padding_x != after.padding_x
            || before.min_height != after.min_height)
        {
            mark_layout_dirty();
        }
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
        mark_tab_semantics_dirty();
    }

    void Tabs::clear_focus_if_inactive() {
        if (is_focusable()) {
            return;
        }
        hovered_ = false;
        update_interaction_state(disabled_, false);
        focus_.reset_typeahead();
        if (is_inside_tree() && get_tree()->focused_node() == this) {
            // 失焦回调可重入或释放最后一个外部引用。各 setter 完成更新后才分发。
            const auto self = weak_from_this().lock();
            get_tree()->set_focus(nullptr);
        }
    }

    auto Tabs::disabled() const -> bool {
        return disabled_;
    }

    void Tabs::set_on_change(std::function<void(int)> callback) {
        on_change_ = std::move(callback);
    }

    auto Tabs::selection_changed() const -> const reactive::Event<int>& {
        return selection_changed_;
    }

    void Tabs::set_theme(theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        system_explicit_ = true;
        theme_view_ = theme;
        apply_text_styles();
        mark_layout_dirty();
    }

    auto Tabs::theme_ref() const -> const theme::NanTheme& {
        return theme_view_;
    }

    void Tabs::set_override(theme::TabsRecipeRule rule) {
        override_ = std::move(rule);
        apply_text_styles();
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::layout);
    }

    auto Tabs::visual_state() const -> theme::TabsVisualState {
        if (disabled_) {
            return theme::TabsVisualState::disabled;
        }
        if (focused_) {
            return theme::TabsVisualState::focused;
        }
        return theme::TabsVisualState::normal;
    }

    auto Tabs::resolved_style() const -> theme::ResolvedTabsStyle {
        return resolve_style(false);
    }

    auto Tabs::resolve_style(const bool disabled_tab) const -> theme::ResolvedTabsStyle {
        auto style = theme::resolve_tabs(*system_, appearance_, visual_state());
        if (disabled_tab) {
            const float alpha = system_->tokens.opacity.disabled;
            for (auto* color: {&style.label.color, &style.label_selected.color}) {
                *color = color->with_alpha(color->alpha() * alpha);
            }
        }
        if (override_) {
            theme::apply_rule(*system_, appearance_, style, *override_);
        }
        return style;
    }

    void Tabs::set_text_pipeline(text::TextPipeline pipeline) {
        explicit_text_pipeline_ = pipeline;
        for (auto& text: label_texts_) {
            text->set_text_pipeline(pipeline);
        }
        mark_layout_dirty();
    }

    void Tabs::apply_default_text_pipeline(const text::TextPipeline& pipeline) {
        default_text_pipeline_ = pipeline;
        for (auto& text: label_texts_) {
            text->apply_default_text_pipeline(pipeline);
        }
        mark_layout_dirty();
    }

    void Tabs::apply_font_context(text::FontContext& context) {
        font_context_ = &context;
        for (auto& text: label_texts_) {
            text->apply_font_context(context);
        }
        mark_layout_dirty();
    }

    void Tabs::on_exit_tree() {
        font_context_ = nullptr;
        default_text_pipeline_.reset();
        for (auto& text: label_texts_) {
            text->clear_font_context();
        }
        scene::NanControl::on_exit_tree();
    }

    void Tabs::on_style_context_changed(const theme::ResolvedStyleContext&) {
        apply_text_styles();
        mark_layout_dirty();
    }

    void Tabs::on_theme_changed(const theme::ThemeManager& manager) {
        appearance_ = manager.appearance();
        if (!system_explicit_) {
            system_ = manager.design_system_shared();
            theme_view_ = theme::NanTheme {system_->tokens, system_->palette(appearance_)};
        }
        apply_text_styles();
        mark_layout_dirty();
    }

    auto Tabs::is_focusable() const -> bool {
        return !disabled_ && std::ranges::find(disabled_tabs_, false) != disabled_tabs_.end();
    }

    void Tabs::on_process(float dt) {
        // typeahead 缓冲按时间衰减；不推进的话一次输入会永久生效。
        focus_.advance_time(dt);
        if (const auto ms = focus_.remaining_typeahead_ms()) {
            request_wakeup_after_ms(*ms);
        }
    }

    auto Tabs::on_input(scene::InputEvent& event) -> bool {
        if (event.type() == scene::EventType::mouse_enter) {
            hovered_ = is_focusable();
            return false;
        }
        if (event.type() == scene::EventType::mouse_leave) {
            hovered_ = false;
            return false;
        }
        if (event.type() == scene::EventType::focus_enter
            || event.type() == scene::EventType::focus_leave)
        {
            update_interaction_state(
                disabled_,
                event.type() == scene::EventType::focus_enter && is_focusable()
            );
            return false;
        }
        if (!is_focusable()) {
            return false;
        }
        if (event.type() == scene::EventType::mouse_button) {
            auto& mouse = static_cast<scene::MouseButtonEvent&>(event);
            if (mouse.button() != scene::MouseButtonEvent::Button::left || !mouse.is_pressed()) {
                return false;
            }
            const int index = hit_index(mouse.screen_pos());
            if (index >= 0 && update_selection(index, true)) {
                event.accept();
                return true;
            }
            return false;
        }
        if (event.type() == scene::EventType::text_input) {
            sync_roving();
            const auto intent = focus_.handle_text(static_cast<scene::TextInputEvent&>(event));
            if (!intent.has_value()) {
                return false;
            }
            if (intent->selection_follows_focus) {
                select(intent->index);
            }
            event.accept();
            return true;
        }
        if (event.type() == scene::EventType::key) {
            auto& key = static_cast<scene::KeyEvent&>(event);
            if (!key.is_press_or_repeat()) {
                return false;
            }
            // 方向键 / Home / End / PageUp / PageDown 统一交给共享漫游设施。
            // selection_only：焦点留在标签条上；选中按 Intent::selection_follows_focus 落地
            // （保持既有行为）。
            sync_roving();
            const auto intent = focus_.handle_key(key);
            if (!intent.has_value()) {
                return false;
            }
            if (intent->selection_follows_focus) {
                select(intent->index);
            }
            event.accept();
            return true;
        }
        return false;
    }

    void Tabs::on_draw(render::DrawContext& context) {
        const auto style = resolved_style();
        const auto world = render::world_bounds_from_local(context.world_transform(), local_rect());
        const float opacity = context.opacity();

        apply_text_styles();
        measure_labels();

        // 1. 列表容器背景/边框（透明则 no-op）。
        primitives::BoxPainter::paint(context, world, style.container, opacity);

        const bool has_selected =
            selected_index_ >= 0 && static_cast<std::size_t>(selected_index_) < labels_.size();
        const float padding = context.logical_to_screen(style.metrics.padding_x);

        // 2. 选中标签 pill 背景（shadcn 风格，透明则跳过）。
        if (has_selected && style.selected_background.fill.alpha() > 0.0F) {
            const std::size_t selected = static_cast<std::size_t>(selected_index_);
            const float selected_x = context.logical_to_screen(tab_offsets_[selected]);
            const float selected_width =
                context.logical_to_screen(label_texts_[selected]->measured_text_width());
            const auto pill = foundation::NanRect::from_xywh(
                world.get_left() + selected_x - padding,
                world.get_top() + padding,
                selected_width + padding * 2.0F,
                std::max(0.0F, world.get_height() - padding * 2.0F)
            );
            primitives::BoxPainter::paint(context, pill, style.selected_background, opacity);
        }

        // 3. 标签。
        for (std::size_t i = 0; i < label_texts_.size(); ++i) {
            const float text_height =
                context.logical_to_screen(label_texts_[i]->measured_text_height());
            const auto position = foundation::NanPoint(
                world.get_left() + context.logical_to_screen(tab_offsets_[i]),
                world.get_top() + (world.get_height() - text_height) * 0.5F
            );
            label_texts_[i]->draw_at(context, position);
        }

        // 4. 下划线指示条（透明则跳过；x/宽由 tween 驱动，切换时平滑过渡）。
        if (has_selected && style.indicator.alpha() > 0.0F && style.indicator_thickness > 0.0F) {
            const float thickness = context.logical_to_screen(style.indicator_thickness);
            const float selected_x = context.logical_to_screen(indicator_x_.value());
            const float selected_width = context.logical_to_screen(indicator_width_.value());
            const auto indicator = foundation::NanRect::from_xywh(
                world.get_left() + selected_x,
                world.get_bottom() - thickness,
                std::max(0.0F, selected_width),
                thickness
            );
            context.device().draw_rounded_rect(
                indicator,
                context.logical_to_screen(thickness * 0.5F),
                style.indicator.with_alpha(style.indicator.alpha() * opacity)
            );
        }

        // 5. 焦点提示（D1）：容器持有真实焦点、活动项漫游。提示环画在当前活动标签上，
        // 选中项禁用时回退到整栏。纯模态切换由 scene 只标本节点 paint。
        if (focused_ && !disabled_ && style.focus.width > 0.0F) {
            if (const auto* tree = get_tree();
                tree != nullptr && tree->focus_hint_context_visible())
            {
                foundation::NanRect hint = world;
                float radius = style.container.radius;
                if (has_selected && !disabled_tabs_[selected_index_]) {
                    const std::size_t selected = static_cast<std::size_t>(selected_index_);
                    const float selected_x = context.logical_to_screen(tab_offsets_[selected]);
                    const float selected_width =
                        context.logical_to_screen(label_texts_[selected]->measured_text_width());
                    hint = foundation::NanRect::from_xywh(
                        world.get_left() + selected_x - padding,
                        world.get_top() + padding,
                        selected_width + padding * 2.0F,
                        std::max(0.0F, world.get_height() - padding * 2.0F)
                    );
                    radius = style.selected_background.radius;
                }
                primitives::FocusRingPainter::paint(context, hint, style.focus, opacity, radius);
            }
        }
    }

    auto Tabs::on_measure(const foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        const auto style = resolved_style();
        apply_text_styles();
        measure_labels();

        float total_width = style.metrics.padding_x * 2.0F;
        float max_height = 0.0F;
        for (std::size_t i = 0; i < label_texts_.size(); ++i) {
            total_width += label_texts_[i]->measured_text_width();
            if (i > 0) {
                total_width += style.metrics.gap;
            }
            max_height = std::max(max_height, label_texts_[i]->laid_out_font_size());
        }
        return constraints.constrain(
            foundation::NanSize(total_width, std::max(style.metrics.min_height, max_height))
        );
    }

    void Tabs::on_layout() {
        apply_text_styles();
        measure_labels();
        layout_tab_semantics_nodes();
    }

    auto Tabs::semantics_properties() const -> semantics::Properties {
        const bool interactive = is_focusable();
        return {
            .role = semantics::Role::tab_list,
            .label = std::string(selected_label()),
            .value = std::to_string(selected_index_),
            .state =
                {
                    .focusable = interactive,
                    .focused = focused_,
                    .disabled = disabled_ || (!labels_.empty() && !interactive),
                },
            .actions = interactive ? (semantics::Action::focus | semantics::Action::increment
                                      | semantics::Action::decrement | semantics::Action::set_value)
                                   : semantics::Action::none,
        };
    }

    auto Tabs::on_semantics_action(const semantics::ActionRequest& request) -> bool {
        if (!is_focusable()) {
            return false;
        }
        if (request.action == semantics::Action::increment
            || request.action == semantics::Action::decrement)
        {
            // 语义步进保留原有边界行为，只有键盘方向键循环。
            sync_roving(false);
            const int delta = request.action == semantics::Action::increment ? 1 : -1;
            if (const auto intent = focus_.step(delta)) {
                select(intent->index);
            }
            return true;
        }
        if (request.action != semantics::Action::set_value) {
            return false;
        }
        int requested = 0;
        const char* begin = request.value.data();
        const char* end = begin + request.value.size();
        const auto [parsed, error] = std::from_chars(begin, end, requested);
        if (error != std::errc {} || parsed != end) {
            return false;
        }
        return update_selection(requested, true);
    }

    void Tabs::rebuild_texts() {
        label_texts_.clear();
        label_texts_.reserve(labels_.size());
        for (const auto& label: labels_) {
            auto text = std::make_shared<primitives::Text>(label);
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
            label_texts_.push_back(std::move(text));
        }
        tab_offsets_.assign(labels_.size(), 0.0F);
        sync_tab_semantics_nodes();
    }

    void Tabs::sync_tab_semantics_nodes() {
        while (tab_nodes_.size() > labels_.size()) {
            auto node = std::move(tab_nodes_.back());
            tab_nodes_.pop_back();
            if (node != nullptr) {
                node->detach_owner();
                if (node->parent() == this) {
                    if (is_inside_tree()) {
                        remove_and_delete(*node);
                    }
                    else {
                        (void)remove_child(*node);
                    }
                }
            }
        }
        for (std::size_t i = 0; i < tab_nodes_.size(); ++i) {
            tab_nodes_[i]->set_index(i);
            tab_nodes_[i]->mark_dirty(scene::DirtyFlags::semantics);
        }
        while (tab_nodes_.size() < labels_.size()) {
            const std::size_t index = tab_nodes_.size();
            auto node = std::make_shared<TabSemanticsNode>(this, index);
            add_child(node);
            tab_nodes_.push_back(std::move(node));
        }
    }

    void Tabs::mark_tab_semantics_dirty() {
        for (const auto& node: tab_nodes_) {
            if (node != nullptr) {
                node->mark_dirty(scene::DirtyFlags::semantics);
            }
        }
    }

    void Tabs::layout_tab_semantics_nodes() {
        const float tab_height = std::max(0.0F, height());
        float left = 0.0F;
        for (std::size_t i = 0; i < tab_nodes_.size(); ++i) {
            const float right = std::max(left, tab_right(i));
            tab_nodes_[i]->layout_to(foundation::NanRect::from_ltrb(left, 0.0F, right, tab_height));
            left = right;
        }
    }

    void Tabs::sync_roving(const bool loop) {
        focus_.set_movement(RovingMovement::selection_only);
        focus_.set_orientation(RovingOrientation::horizontal);
        focus_.set_loop(loop);
        focus_.sync(
            labels_.size(),
            [this](std::size_t index) { return !disabled_tabs_[index]; },
            [this](std::size_t index) -> std::string_view { return labels_[index]; }
        );
        focus_.set_active_index(selected_index_);
    }

    auto Tabs::apply_text_styles() -> bool {
        bool metrics_changed = false;
        const auto normal = resolved_style();
        std::optional<theme::ResolvedTabsStyle> disabled;
        const auto& context = resolved_style_context();
        for (std::size_t i = 0; i < label_texts_.size(); ++i) {
            const bool dim = disabled_tabs_[i] && !disabled_;
            if (dim && !disabled) {
                disabled = resolve_style(true);
            }
            const auto& style = dim ? *disabled : normal;
            const auto& type =
                static_cast<int>(i) == selected_index_ ? style.label_selected : style.label;
            text::TextStyle text_style {
                .color = context.text_color_from_context ? context.text_color : type.color,
                .font_size = context.font_size_from_context ? context.font_size : type.font_size,
                .font = context.font_from_context ? context.font : label_texts_[i]->font(),
                .overflow = theme::TextOverflow::clip,
                .max_lines = 1,
            };
            internal::apply_type_metrics(text_style, type, context.font_from_context);
            const auto& previous = label_texts_[i]->style();
            if (!previous.approx_equals(text_style)) {
                // 比较继承和实例覆盖后的实际度量，纯颜色变化无需重排。
                metrics_changed |= previous.font_size != text_style.font_size
                    || previous.font != text_style.font
                    || previous.line_height != text_style.line_height;
                label_texts_[i]->set_style(text_style);
            }
        }
        return metrics_changed;
    }

    void Tabs::measure_labels() {
        float x = resolved_style().metrics.padding_x;
        const float gap = resolved_style().metrics.gap;
        for (std::size_t i = 0; i < label_texts_.size(); ++i) {
            (void)label_texts_[i]->measure_layout(foundation::NanLayoutConstraints::loose());
            tab_offsets_[i] = x;
            x += label_texts_[i]->measured_text_width() + gap;
        }
        // 空闲时吸附指示条到当前选中项（首次绘制 / 程序化选中 / 主题变化）。
        const bool has =
            selected_index_ >= 0 && static_cast<std::size_t>(selected_index_) < label_texts_.size();
        if (has && !indicator_x_.is_animating() && !indicator_width_.is_animating()) {
            const auto selected = static_cast<std::size_t>(selected_index_);
            indicator_x_.clear_behavior();
            indicator_width_.clear_behavior();
            indicator_x_.set_target(tab_offsets_[selected]);
            indicator_width_.set_target(label_texts_[selected]->measured_text_width());
        }
    }

    void Tabs::sync_indicator(const bool animate) {
        // 注意：不能在选中后立即 measure_labels()——那会把指示条吸附到新目标，
        // 导致动画变成 new→new 的空操作。这里直接用上一次 measure 的偏移，
        // 从「当前（旧）值」动画到新目标。
        const bool has =
            selected_index_ >= 0 && static_cast<std::size_t>(selected_index_) < label_texts_.size();
        if (!has) {
            return;
        }
        const auto selected = static_cast<std::size_t>(selected_index_);
        const float target_x = tab_offsets_[selected];
        const float target_width = label_texts_[selected]->measured_text_width();

        if (animate && labels_.size() > 1) {
            const float duration = system_->tokens.motion.medium_duration;
            indicator_x_.set_behavior(motion::Behavior<float>(duration));
            indicator_width_.set_behavior(motion::Behavior<float>(duration));
        }
        else {
            indicator_x_.clear_behavior();
            indicator_width_.clear_behavior();
        }

        if (auto* tree = get_tree(); tree != nullptr) {
            tree->animation_host()
                .set_target(*this, indicator_x_, target_x, scene::DirtyFlags::paint);
            tree->animation_host()
                .set_target(*this, indicator_width_, target_width, scene::DirtyFlags::paint);
        }
        else {
            // 未挂载：无 Host 推进，直接吸附。
            indicator_x_.clear_behavior();
            indicator_width_.clear_behavior();
            indicator_x_.set_target(target_x);
            indicator_width_.set_target(target_width);
        }
    }

    // 相邻文字之间的中点归右项。末项只含右内边距，不吞掉拉伸后的空白。
    auto Tabs::tab_right(const std::size_t index) const -> float {
        const float end = tab_offsets_[index] + label_texts_[index]->measured_text_width();
        const float right = index + 1 == labels_.size() ? end + tab_offsets_.front()
                                                        : (end + tab_offsets_[index + 1]) * 0.5F;
        return std::min(right, width());
    }

    auto Tabs::hit_index(const foundation::NanPoint screen_pos) const -> int {
        // 直接取右侧语义节点的起点，避免多层平移或逆变换舍入使边界归属不同。
        const auto transform = global_transform();
        const bool aligned = transform.rotation() == 0.0F && transform.scale_x() > 0.0F;
        const float x = aligned ? screen_pos.get_x() : to_local(screen_pos).get_x();
        if (x < (aligned ? transform.position().get_x() : 0.0F)) {
            return -1;
        }
        for (std::size_t i = 0; i < tab_nodes_.size(); ++i) {
            const float right = !aligned    ? tab_right(i)
                : i + 1 < tab_nodes_.size() ? tab_nodes_[i + 1]->global_position().get_x()
                                            : tab_nodes_[i]->global_bounds().get_right();
            if (x < right) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
} // namespace nandina::widget
