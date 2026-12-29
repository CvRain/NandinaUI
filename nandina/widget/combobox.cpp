//
// widget/combobox - filterable text input with a dropdown list of options.
//
// 本文件定义两个内部类型（不进入公开头文件）：
//   * `internal::ComboboxOptionNode`——单个选项行的渲染 + 无障碍节点；
//   * `internal::ComboboxListSurface`——过滤后条目列表的容器，持有漫游与指针命中。
//
// 两者都由 Combobox 私有持有：列表表面是 Popover 的 content，选项行是它的子节点。
// 选项行不参与命中测试（`contains_point` 返回 false）：指针一律由列表表面按 y 坐标
// 解析到条目下标，这样悬停 / 点击与键盘高亮走同一条 `active_index` 路径。
//
// 与 DropdownMenu 的 `internal::MenuSurface` 是同一套模式（见该文件的说明）：两者都
// 消费 `MenuItem` 模型与共享的 `RovingFocus`。这里没有把 MenuSurface 直接复用，因为
// 它绑定动作菜单的语义（勾选指示、子菜单箭头、MenuSelection），而 Combobox 的列表只
// 有「标签 + 禁用 + 高亮」三件事，多出来的分支只会让两边都更难读。列表表面也不持有
// 焦点：焦点必须留在输入框上，否则输入无法继续过滤（见 combobox.hpp 的焦点模型）。
//

#include "combobox.hpp"

#include "internal/popup_scroll.hpp"
#include "internal/text_style_bridge.hpp"

#include "../foundation/input.hpp"
#include "popover.hpp"
#include "primitives/box_painter.hpp"
#include "primitives/text.hpp"
#include "roving_focus.hpp"
#include "text_field.hpp"

#include "../render/draw_context.hpp"
#include "../scene/input_event.hpp"
#include "../scene/overlay_host.hpp"
#include "../scene/scene_tree.hpp"
#include "../theme/theme_manager.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <utility>

namespace nandina::widget
{
    namespace
    {
        using internal::make_text_style;
        /// 从解析后的排版 + 继承的样式上下文构造文本样式（与 DropdownMenu 同款）。
        [[nodiscard]] auto lower_ascii(const char value) -> char {
            return static_cast<char>(std::tolower(static_cast<unsigned char>(value)));
        }

        /// 大小写不敏感（ASCII）子串匹配。过滤规则见 menu_model.md 的 typeahead 约定：
        /// 只匹配 label，`shortcut` 不参与。
        [[nodiscard]] auto
        contains_case_insensitive(const std::string_view haystack, const std::string_view needle)
            -> bool {
            if (needle.empty()) {
                return true;
            }
            if (haystack.size() < needle.size()) {
                return false;
            }
            for (std::size_t start = 0; start + needle.size() <= haystack.size(); ++start) {
                bool matched = true;
                for (std::size_t i = 0; i < needle.size(); ++i) {
                    if (lower_ascii(haystack[start + i]) != lower_ascii(needle[i])) {
                        matched = false;
                        break;
                    }
                }
                if (matched) {
                    return true;
                }
            }
            return false;
        }
    } // namespace

    namespace internal
    {
        /**
         * 单个选项行：只负责“这一行长什么样”与“读屏听到什么”。
         *
         * 高亮 / 悬停由 ComboboxListSurface 统一下发，指针命中由列表表面按 y 坐标完成。
         */
        class ComboboxOptionNode final: public scene::NanControl {
        public:
            /// 从模型同步展示字段（禁用可以在不重建节点的情况下变化）。
            void sync(const MenuItem& item) {
                disabled_ = item.disabled;
                if (label_ != item.label) {
                    label_ = item.label;
                    label_text_.set_text(label_);
                }
                mark_layout_dirty();
                mark_semantics_dirty();
                mark_dirty(scene::DirtyFlags::paint);
            }

            void set_style(
                theme::ResolvedComboboxStyle style,
                const theme::ResolvedStyleContext& context
            ) {
                style_ = std::move(style);
                context_ = context;
                apply_text_style();
                mark_layout_dirty();
                mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
            }

            void set_state(const bool hovered, const bool highlighted) {
                if (hovered_ == hovered && highlighted_ == highlighted) {
                    return;
                }
                hovered_ = hovered;
                highlighted_ = highlighted;
                mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
            }

            void set_row(const std::size_t index, const std::size_t count) noexcept {
                row_index_ = index;
                set_size_ = count;
            }

            [[nodiscard]] auto is_focusable() const -> bool override {
                return false;
            }

            /// 命中一律交给列表表面：选项行只提供几何与语义。
            [[nodiscard]] auto contains_point(foundation::NanPoint) const -> bool override {
                return false;
            }

            [[nodiscard]] auto semantics_properties() const -> semantics::Properties override {
                return {
                    .role = semantics::Role::list_item,
                    .label = label_,
                    .state =
                        {
                            .focusable = false,
                            .focused = highlighted_,
                            .disabled = disabled_,
                        },
                    .actions = disabled_ ? semantics::Action::none : semantics::Action::activate,
                    .collection = semantics::CollectionInfo::from_index(row_index_, set_size_),
                };
            }

            auto on_semantics_action(const semantics::ActionRequest& request) -> bool override;

        protected:
            [[nodiscard]] auto on_measure(const foundation::NanLayoutConstraints constraints)
                -> foundation::NanSize override {
                const auto& m = style_.metrics;
                const auto text_constraints = std::isfinite(constraints.max_width)
                    ? foundation::NanLayoutConstraints {
                          .min_width = 0.0F,
                          .max_width = std::max(0.0F, constraints.max_width - m.list_padding_x * 2.0F),
                          .min_height = 0.0F,
                          .max_height = m.item_height,
                      }
                    : foundation::NanLayoutConstraints::loose();
                (void)label_text_.measure_layout(text_constraints);
                return constraints.constrain(
                    foundation::NanSize(
                        label_text_.measured_text_width() + m.list_padding_x * 2.0F,
                        m.item_height
                    )
                );
            }

            auto on_draw(render::DrawContext& context) -> void override {
                const auto world =
                    render::world_bounds_from_local(context.world_transform(), local_rect());
                const float opacity = context.opacity();
                const auto& m = style_.metrics;

                // 悬停优先于键盘高亮：鼠标在条目上时按 hover 面绘制（同 DropdownMenu）。
                if (hovered_ || highlighted_) {
                    primitives::BoxPainter::paint_fill(
                        context,
                        world,
                        theme::ResolvedBoxStyle {
                            .fill = hovered_ ? style_.hover_fill : style_.focus_fill,
                            .border = style_.focus_fill.with_alpha(0.0F),
                            .border_width = 0.0F,
                            .radius = m.item_radius,
                        },
                        opacity
                    );
                }

                const float pad_x = context.logical_to_screen(m.list_padding_x);
                const float text_height =
                    context.logical_to_screen(label_text_.measured_text_height());
                label_text_.draw_at(
                    context,
                    foundation::NanPoint(
                        world.get_left() + pad_x,
                        world.get_top() + (world.get_height() - text_height) * 0.5F
                    )
                );
            }

        private:
            void apply_text_style() {
                auto style = make_text_style(
                    context_,
                    style_.option,
                    label_text_.font(),
                    theme::TextOverflow::ellipsis
                );
                if (disabled_) {
                    style.color = style_.disabled_label;
                }
                if (!label_text_.style().approx_equals(style)) {
                    label_text_.set_style(style);
                }
            }

            void apply_default_text_pipeline(const text::TextPipeline& pipeline) override {
                label_text_.apply_default_text_pipeline(pipeline);
                mark_layout_dirty();
                mark_dirty(scene::DirtyFlags::paint);
            }

            void apply_font_context(text::FontContext& context) override {
                label_text_.apply_font_context(context);
                mark_layout_dirty();
                mark_dirty(scene::DirtyFlags::paint);
            }

            std::size_t row_index_ = 0;
            std::size_t set_size_ = 0;
            std::string label_;
            bool disabled_ = false;
            bool hovered_ = false;
            bool highlighted_ = false;
            theme::ResolvedComboboxStyle style_;
            theme::ResolvedStyleContext context_;
            primitives::Text label_text_;
        };

        /**
         * 过滤后条目列表：Popover 的 content。
         *
         * 持有**副本**（`set_items` 进来的是过滤结果），因此 Combobox 换掉条目模型时这里
         * 不会留下悬垂引用。表面自身不可聚焦：焦点必须留在输入框上，否则用户无法继续
         * 输入过滤；点击选项行通过 `focus_delegate()` 仍然落在输入框。
         */
        class ComboboxListSurface final: public scene::NanControl {
        public:
            explicit ComboboxListSurface(std::function<void(std::string_view)> on_activate):
                on_activate_(std::move(on_activate)) {
                focus_.set_movement(RovingMovement::selection_only);
                focus_.set_orientation(RovingOrientation::vertical);
                set_overflow(scene::ControlOverflow::clip);
            }

            void set_items(std::vector<MenuItem> items) {
                items_ = std::move(items);
                row_tops_.clear();
                row_bottoms_.clear();
                rebuild_nodes();
                scroll_.reset();
                reset_highlight();
                mark_dirty(
                    scene::DirtyFlags::paint | scene::DirtyFlags::layout
                    | scene::DirtyFlags::semantics
                );
            }

            [[nodiscard]] auto items() const -> const std::vector<MenuItem>& {
                return items_;
            }

            void set_style(
                theme::ResolvedComboboxStyle style,
                const theme::ResolvedStyleContext& context
            ) {
                style_ = std::move(style);
                context_ = context;
                style_ready_ = true;
                for (auto& node: item_nodes_) {
                    node->set_style(style_, context_);
                }
                mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::layout);
            }

            /// 点击选项行时把焦点交还给输入框（表面自身不可聚焦）。
            void set_focus_delegate(std::weak_ptr<scene::NanControl> delegate) {
                delegate_ = std::move(delegate);
            }

            /// 高亮落到第一个可聚焦条目（打开 / 重新过滤时调用）。
            void reset_highlight() {
                set_highlight_edge(/*from_end=*/false);
            }

            /// 高亮落到首个或末个可聚焦条目。关闭状态下按 Down / Up 打开时用它：
            /// 这一次按键只负责"打开并落位"，不再叠加一次移动。
            void set_highlight_edge(const bool from_end) {
                sync_roving();
                focus_.set_active_index(from_end ? last_focusable() : first_focusable());
                sync_highlight_states();
                reveal_pending_ = true;
                mark_layout_dirty();
            }

            /// 高亮落到指定 id 对应的可聚焦条目（未命中时保留现状）。
            void highlight_id(const std::string_view id) {
                if (id.empty()) {
                    return;
                }
                for (std::size_t i = 0; i < items_.size(); ++i) {
                    if (items_[i].id == id && menu_item_is_focusable(items_[i])) {
                        sync_roving();
                        focus_.set_active_index(static_cast<int>(i));
                        sync_highlight_states();
                        reveal_pending_ = true;
                        mark_layout_dirty();
                        return;
                    }
                }
            }

            void clear_hover() {
                if (hovered_ < 0) {
                    return;
                }
                hovered_ = -1;
                sync_highlight_states();
            }

            [[nodiscard]] auto active_index() const -> int {
                return focus_.active_index();
            }

            /// 把导航键交给共享漫游设施；返回是否消费。
            auto handle_key(const scene::KeyEvent& event) -> bool {
                if (!event.is_press_or_repeat()) {
                    return false;
                }
                if (event.logical_key() == foundation::LogicalKey::page_up
                    || event.logical_key() == foundation::LogicalKey::page_down)
                {
                    const bool down = event.logical_key() == foundation::LogicalKey::page_down;
                    const int target = page_target(down);
                    if (target >= 0) {
                        focus_.set_active_index(target);
                        hovered_ = -1;
                        sync_highlight_states();
                        reveal_pending_ = true;
                        mark_layout_dirty();
                    }
                    return true;
                }
                if (!focus_.handle_key(event).has_value()) {
                    return false;
                }
                // 键盘导航结束指针悬停：此后的高亮用 focus 配色；布局阶段把 active 行滚进视口。
                hovered_ = -1;
                sync_highlight_states();
                reveal_pending_ = true;
                mark_layout_dirty();
                return true;
            }

            auto handle_mouse_wheel(scene::MouseWheelEvent& event) -> bool {
                const auto local = to_local(event.screen_pos());
                if (!contains_point(local)) {
                    return false;
                }
                const float step = std::max(1.0F, std::max(0.0F, style_.metrics.item_height));
                const float before = scroll_.offset();
                scroll_.scroll_by(-event.delta().get_y() * step);
                if (scroll_.offset() != before) {
                    reveal_pending_ = false;
                    clear_hover();
                    mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::layout);
                    mark_semantics_dirty();
                }
                event.accept();
                return true;
            }

            /// 按视口高度翻页（不环绕）；无 active 时从首/末项开始。
            [[nodiscard]] auto page_target(const bool down) const -> int {
                const int first = first_focusable();
                if (first < 0) {
                    return -1;
                }
                const int last = last_focusable();
                if (scroll_.content_height() <= scroll_.viewport_height()) {
                    return down ? last : first;
                }
                const float item_h = std::max(1.0F, style_.metrics.item_height);
                const float budget = std::max(item_h, scroll_.viewport_height() - item_h);
                const int start = focus_.active_index();
                int target = (start >= 0 && static_cast<std::size_t>(start) < items_.size()
                              && menu_item_is_focusable(items_[static_cast<std::size_t>(start)]))
                    ? start
                    : -1;
                int index = target >= 0 ? target : (down ? -1 : static_cast<int>(items_.size()));
                float travelled = 0.0F;
                while (true) {
                    index += down ? 1 : -1;
                    if (index < 0 || static_cast<std::size_t>(index) >= items_.size()) {
                        break;
                    }
                    const float row_height = index < static_cast<int>(row_bottoms_.size())
                        ? row_bottoms_[static_cast<std::size_t>(index)]
                            - row_tops_[static_cast<std::size_t>(index)]
                        : style_.metrics.item_height;
                    travelled += std::max(0.0F, row_height);
                    if (menu_item_is_focusable(items_[static_cast<std::size_t>(index)])) {
                        target = index;
                    }
                    if (travelled >= budget && target != start && target >= 0) {
                        break;
                    }
                }
                return target >= 0 ? target : (down ? last : first);
            }

            [[nodiscard]] auto is_focusable() const -> bool override {
                return false;
            }

            [[nodiscard]] auto focus_delegate() const -> scene::NanNode2D* override {
                return delegate_.lock().get();
            }

            auto on_input(scene::InputEvent& event) -> bool override {
                switch (event.type()) {
                    case scene::EventType::focus_enter:
                        mark_semantics_dirty();
                        return false;
                    case scene::EventType::focus_leave:
                        mark_semantics_dirty();
                        return false;
                    case scene::EventType::mouse_move:
                        return handle_mouse_move(static_cast<scene::MouseMoveEvent&>(event));
                    case scene::EventType::mouse_leave:
                        clear_hover();
                        return false;
                    case scene::EventType::mouse_button:
                        return handle_mouse_button(static_cast<scene::MouseButtonEvent&>(event));
                    case scene::EventType::mouse_wheel:
                        return handle_mouse_wheel(static_cast<scene::MouseWheelEvent&>(event));
                    default:
                        return false;
                }
            }

            [[nodiscard]] auto activate_index_from_semantics(const std::size_t index) -> bool {
                if (index >= items_.size() || !menu_item_is_activatable(items_[index])) {
                    return false;
                }
                activate_index(static_cast<int>(index));
                return true;
            }

        protected:
            [[nodiscard]] auto on_measure(const foundation::NanLayoutConstraints constraints)
                -> foundation::NanSize override {
                const auto& m = style_.metrics;
                float content_width = 0.0F;
                float content_height = m.list_padding_y * 2.0F;
                for (auto& node: item_nodes_) {
                    const auto measured =
                        node->measure_layout(foundation::NanLayoutConstraints::loose());
                    content_width = std::max(content_width, measured.get_width());
                    content_height += measured.get_height();
                }
                const float viewport_height = std::isfinite(constraints.max_height)
                    ? std::max(internal::kMinimumPopupExtent, constraints.max_height)
                    : content_height;
                return constraints.constrain(
                    foundation::NanSize(
                        std::max(m.min_width, content_width + m.list_padding_x * 2.0F),
                        std::min(content_height, viewport_height)
                    )
                );
            }

            void on_layout() override {
                const auto& m = style_.metrics;
                const float content_width = std::max(0.0F, width() - m.list_padding_x * 2.0F);
                row_tops_.resize(item_nodes_.size());
                row_bottoms_.resize(item_nodes_.size());
                float y = m.list_padding_y;
                for (std::size_t i = 0; i < item_nodes_.size(); ++i) {
                    auto& node = *item_nodes_[i];
                    const auto measured =
                        node.measure_layout(foundation::NanLayoutConstraints::loose());
                    row_tops_[i] = y;
                    y += measured.get_height();
                    row_bottoms_[i] = y;
                }
                scroll_.set_metrics(y + m.list_padding_y, height());
                if (reveal_pending_) {
                    reveal_pending_ = false;
                    const int active = focus_.active_index();
                    if (active >= 0 && static_cast<std::size_t>(active) < row_tops_.size()) {
                        const float top = active == first_focusable()
                            ? 0.0F
                            : row_tops_[static_cast<std::size_t>(active)];
                        const float bottom = active == last_focusable()
                            ? scroll_.content_height()
                            : row_bottoms_[static_cast<std::size_t>(active)];
                        (void)scroll_.reveal(top, bottom);
                    }
                }
                const float offset = scroll_.offset();
                for (std::size_t i = 0; i < item_nodes_.size(); ++i) {
                    const float row_height = row_bottoms_[i] - row_tops_[i];
                    (void)item_nodes_[i]->measure_layout(
                        foundation::NanLayoutConstraints::tight(
                            foundation::NanSize(content_width, row_height)
                        )
                    );
                    item_nodes_[i]->layout_to(
                        foundation::NanRect::from_xywh(
                            m.list_padding_x,
                            row_tops_[i] - offset,
                            content_width,
                            row_height
                        )
                    );
                }
            }

            [[nodiscard]] auto semantics_properties() const -> semantics::Properties override {
                // 与 DropdownMenu 的 MenuSurface 同款：语义角色返回列表容器，条目行分别
                // 用 Role::list_item 暴露标签与禁用状态。
                return {
                    .role = semantics::Role::list,
                    .label = "options",
                    .state = {.focusable = false},
                };
            }

        private:
            void rebuild_nodes() {
                for (auto& node: item_nodes_) {
                    if (node != nullptr && node->parent() == this) {
                        (void)remove_child(*node);
                    }
                }
                item_nodes_.clear();
                item_nodes_.reserve(items_.size());
                for (std::size_t i = 0; i < items_.size(); ++i) {
                    const auto& item = items_[i];
                    auto node = std::make_shared<ComboboxOptionNode>();
                    node->set_row(i, items_.size());
                    node->sync(item);
                    if (style_ready_) {
                        node->set_style(style_, context_);
                    }
                    add_child(node);
                    item_nodes_.push_back(std::move(node));
                }
            }

            void sync_roving() {
                const auto& items = items_;
                focus_.sync(
                    items.size(),
                    [&items](const std::size_t index) {
                        return menu_item_is_focusable(items[index]);
                    },
                    [&items](const std::size_t index) -> std::string_view {
                        return menu_item_typeahead_text(items[index]);
                    }
                );
            }

            void sync_highlight_states() {
                const int active = focus_.active_index();
                for (std::size_t i = 0; i < item_nodes_.size(); ++i) {
                    item_nodes_[i]->set_state(
                        static_cast<int>(i) == hovered_,
                        static_cast<int>(i) == active
                    );
                }
            }

            [[nodiscard]] auto first_focusable() const -> int {
                for (std::size_t i = 0; i < items_.size(); ++i) {
                    if (menu_item_is_focusable(items_[i])) {
                        return static_cast<int>(i);
                    }
                }
                return -1;
            }

            [[nodiscard]] auto last_focusable() const -> int {
                for (std::size_t i = items_.size(); i > 0; --i) {
                    if (menu_item_is_focusable(items_[i - 1])) {
                        return static_cast<int>(i - 1);
                    }
                }
                return -1;
            }

            [[nodiscard]] auto hit_index(const float local_y) const -> int {
                if (!std::isfinite(local_y) || local_y < 0.0F || local_y > height()) {
                    return -1;
                }
                const float content_y = local_y + scroll_.offset();
                for (std::size_t i = 0; i < item_nodes_.size(); ++i) {
                    if (i < row_tops_.size() && content_y >= row_tops_[i]
                        && content_y <= row_bottoms_[i])
                    {
                        return static_cast<int>(i);
                    }
                }
                return -1;
            }

            void activate_index(const int index) {
                if (index < 0 || static_cast<std::size_t>(index) >= items_.size()) {
                    return;
                }
                const auto& item = items_[static_cast<std::size_t>(index)];
                if (!menu_item_is_activatable(item)) {
                    return;
                }
                // 拷贝 id 与回调：用户回调里可能 set_items() 或替换回调。
                const std::string id = item.id;
                if (auto callback = on_activate_) {
                    callback(id);
                }
            }

            auto handle_mouse_move(scene::MouseMoveEvent& event) -> bool {
                const auto local = to_local(event.screen_pos());
                const int index = hit_index(local.get_y());
                if (index < 0) {
                    return false;
                }
                const auto target = static_cast<std::size_t>(index);
                if (!menu_item_is_focusable(items_[target])) {
                    return false;
                }
                hovered_ = index;
                focus_.set_active_index(index);
                sync_highlight_states();
                event.accept();
                return true;
            }

            auto handle_mouse_button(scene::MouseButtonEvent& event) -> bool {
                if (!event.is_pressed() || event.button() != scene::MouseButtonEvent::Button::left)
                {
                    return false;
                }
                const auto local = to_local(event.screen_pos());
                const int index = hit_index(local.get_y());
                if (index < 0) {
                    return false;
                }
                if (menu_item_is_focusable(items_[static_cast<std::size_t>(index)])) {
                    hovered_ = index;
                    focus_.set_active_index(index);
                    sync_highlight_states();
                }
                // 禁用条目在这里是 no-op（activate_index 会拒绝）。
                activate_index(index);
                event.accept();
                return true;
            }

            std::vector<MenuItem> items_;
            std::vector<std::shared_ptr<ComboboxOptionNode>> item_nodes_;
            std::vector<float> row_tops_;
            std::vector<float> row_bottoms_;
            internal::PopupScrollState scroll_;
            bool reveal_pending_ = false;
            RovingFocus focus_;
            std::weak_ptr<scene::NanControl> delegate_;
            int hovered_ = -1;
            bool style_ready_ = false;
            theme::ResolvedComboboxStyle style_;
            theme::ResolvedStyleContext context_;
            std::function<void(std::string_view)> on_activate_;
        };

        auto ComboboxOptionNode::on_semantics_action(const semantics::ActionRequest& request)
            -> bool {
            if (request.action != semantics::Action::activate || disabled_) {
                return false;
            }
            auto* parent_node = parent();
            if (parent_node == nullptr) {
                return false;
            }
            const auto self = weak_from_this().lock();
            const auto surface_guard = parent_node->weak_from_this().lock();
            return static_cast<ComboboxListSurface*>(parent_node)
                ->activate_index_from_semantics(row_index_);
        }
    } // namespace internal

    Combobox::Combobox(
        std::vector<MenuItem> items,
        std::string value,
        std::string placeholder,
        theme::NanTheme theme
    ):
        items_(std::move(items)) {
        system_ = theme::design_system_shared_from_theme(theme);
        theme_view_ = theme;

        // 可编辑文本：光标 / 选区 / 输入法 / 文本绘制全部复用 TextField。它的语义节点
        // 隐藏：可访问性的输入面是 Combobox 自己（否则读屏会听到两层输入框）。
        text_field_ = std::make_shared<TextField>(std::move(value), std::move(placeholder), theme);
        text_field_->set_semantics_composition(semantics::Composition::hidden);
        text_field_->set_on_change([this](const std::string_view text) {
            handle_field_text_changed(text);
        });

        // 浮层基座：面板配方由 Popover 自己解析，本组件只负责输入框与条目列表。
        popover_ = std::make_shared<Popover>(nullptr, nullptr, theme);
        surface_ =
            std::make_shared<internal::ComboboxListSurface>([this](const std::string_view id) {
                activate_id(id);
            });
        surface_->set_focus_delegate(text_field_);

        // 初始文本与选中的一致性：value 恰好等于某个可激活条目的 label 时即选中它；
        // 先建立选中/已提交态再灌列表，这样带默认选中值的 Combobox 首次打开仍列出全部选项。
        (void)sync_selected_from_text();
        if (!selected_id_.empty()) {
            committed_id_ = selected_id_;
            filter_active_ = false;
        }
        else {
            filter_active_ = !text().empty();
        }

        // 先给出真实配方再灌条目：条目节点在重建时就能拿到有效的字号 / 度量。
        sync_field_style();
        sync_surface_style();
        refresh_filter();
        popover_->set_content(surface_);
        popover_->set_trigger(text_field_);
        sync_popover_gap();
        popover_->set_on_open([this] { handle_opened(); });
        popover_->set_on_close([this] { handle_closed(); });
        popover_->configure_scrollable_content(max_list_height_);
        add_child(popover_);
    }

    Combobox::~Combobox() = default;

    auto Combobox::create(
        std::vector<MenuItem> items,
        std::string value,
        std::string placeholder,
        theme::NanTheme theme
    ) -> std::shared_ptr<Combobox> {
        return std::make_shared<Combobox>(
            std::move(items),
            std::move(value),
            std::move(placeholder),
            theme
        );
    }

    // ─── 条目 ────────────────────────────────────────────────────────────

    void Combobox::set_items(std::vector<MenuItem> items) {
        items_ = std::move(items);
        // 已确认的选项跟随 id 改名；编辑中的查询则保留原文，不能被列表刷新覆盖。
        if (!committed_id_.empty()) {
            const auto* committed = find_menu_item(items_, committed_id_);
            if (committed == nullptr || !menu_item_is_activatable(*committed)) {
                if (!filter_active_) {
                    clear_selection();
                    return;
                }
                committed_id_.clear();
            }
            else if (!filter_active_ && text() != committed->label) {
                text_field_->set_value(committed->label);
                change_emitted_ = false;
            }
        }
        (void)sync_selected_from_text();
        refresh_filter();
        // 列表表面是持久对象，过滤结果就地替换；面板尺寸由脏标记在下一轮布局中重算，
        // 不需要重建浮层 —— 重建会让 FocusScope 抢走输入焦点。
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto Combobox::items() const -> const std::vector<MenuItem>& {
        return items_;
    }

    auto Combobox::item_count() const -> std::size_t {
        return items_.size();
    }

    auto Combobox::filtered_ids() const -> std::vector<std::string> {
        std::vector<std::string> ids;
        ids.reserve(surface_->items().size());
        for (const auto& item: surface_->items()) {
            ids.push_back(item.id);
        }
        return ids;
    }

    // ─── 文本 / 值 ───────────────────────────────────────────────────────

    void Combobox::set_text(std::string text) {
        text_field_->set_value(std::move(text));
        change_emitted_ = false;
        filter_active_ = true;
        (void)sync_selected_from_text();
        refresh_filter();
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto Combobox::text() const -> std::string_view {
        return text_field_->value();
    }

    void Combobox::set_placeholder(std::string placeholder) {
        text_field_->set_placeholder(std::move(placeholder));
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto Combobox::placeholder() const -> std::string_view {
        return text_field_->placeholder();
    }

    auto Combobox::selected_id() const -> std::string_view {
        return selected_id_;
    }

    auto Combobox::set_selected_id(const std::string_view id) -> bool {
        const auto* item = find_menu_item(items_, id);
        if (item == nullptr || !menu_item_is_activatable(*item)) {
            return false;
        }
        // 先取副本：set_value 之后还会经过过滤与回调路径，不能持有条目指针。
        const std::string label = item->label;
        const std::string stable_id = item->id;
        text_field_->set_value(label);
        selected_id_ = stable_id;
        committed_id_ = stable_id;
        change_emitted_ = false;
        filter_active_ = false;
        refresh_filter();
        mark_layout_dirty();
        mark_semantics_dirty();
        return true;
    }

    void Combobox::clear_selection() {
        text_field_->set_value({});
        selected_id_.clear();
        committed_id_.clear();
        change_emitted_ = false;
        filter_active_ = false;
        refresh_filter();
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    void Combobox::set_allow_custom_value(const bool allow) {
        allow_custom_value_ = allow;
    }

    auto Combobox::allow_custom_value() const -> bool {
        return allow_custom_value_;
    }

    // ─── 浮层 ────────────────────────────────────────────────────────────

    void Combobox::open() {
        if (disabled_ || popover_->is_open()) {
            return;
        }
        refresh_filter();
        sync_popover_gap();
        opening_programmatically_ = true;
        popover_->open();
        opening_programmatically_ = false;
    }

    void Combobox::close() {
        popover_->close();
    }

    auto Combobox::is_open() const -> bool {
        return popover_->is_open();
    }

    void Combobox::set_max_list_height(const float height) {
        if (!std::isfinite(height) || height < 0.0F) {
            throw std::invalid_argument("Combobox max list height must be finite and non-negative");
        }
        if (max_list_height_ == height) {
            return;
        }
        max_list_height_ = height;
        popover_->configure_scrollable_content(height);
        mark_layout_dirty();
    }

    auto Combobox::max_list_height() const noexcept -> float {
        return max_list_height_;
    }

    auto Combobox::active_index() const -> int {
        return surface_->active_index();
    }

    // ─── 回调 / 事件 ─────────────────────────────────────────────────────

    void Combobox::set_on_change(
        std::function<void(std::string_view text, std::string_view id)> callback
    ) {
        on_change_ = std::move(callback);
    }

    auto Combobox::item_selected() const -> const reactive::Event<std::string>& {
        return item_selected_;
    }

    void Combobox::set_on_close(std::function<void()> callback) {
        on_close_ = std::move(callback);
    }

    void Combobox::set_disabled(const bool disabled) {
        if (disabled_ == disabled) {
            return;
        }
        disabled_ = disabled;
        text_field_->set_disabled(disabled);
        if (disabled_) {
            close();
        }
        sync_field_style();
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto Combobox::disabled() const -> bool {
        return disabled_;
    }

    // ─── 主题 ────────────────────────────────────────────────────────────

    void Combobox::set_theme(theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        system_explicit_ = true;
        theme_view_ = theme;
        // 输入框与面板同属一个控件：显式整份主题一并下发，避免外壳跟随系统而面板不跟随。
        text_field_->set_theme(theme);
        popover_->set_theme(theme);
        sync_field_style();
        sync_surface_style();
        mark_layout_dirty();
    }

    auto Combobox::theme_ref() const -> const theme::NanTheme& {
        return theme_view_;
    }

    void Combobox::set_override(theme::ComboboxRecipeRule rule) {
        override_ = std::move(rule);
        sync_field_style();
        sync_surface_style();
        mark_dirty(
            scene::DirtyFlags::paint | scene::DirtyFlags::layout | scene::DirtyFlags::semantics
        );
    }

    auto Combobox::resolved_style() const -> theme::ResolvedComboboxStyle {
        auto style = theme::resolve_combobox(*system_, appearance_, visual_state());
        if (override_) {
            theme::apply_rule(*system_, appearance_, style, *override_);
        }
        return style;
    }

    auto Combobox::visual_state() const -> theme::ComboboxVisualState {
        if (disabled_) {
            return theme::ComboboxVisualState::disabled;
        }
        if (focused_) {
            return theme::ComboboxVisualState::focused;
        }
        return theme::ComboboxVisualState::normal;
    }

    void Combobox::on_style_context_changed(const theme::ResolvedStyleContext& /*context*/) {
        sync_field_style();
        sync_surface_style();
        mark_layout_dirty();
    }

    void Combobox::on_theme_changed(const theme::ThemeManager& manager) {
        appearance_ = manager.appearance();
        if (!system_explicit_) {
            system_ = manager.design_system_shared();
            theme_view_ = theme::NanTheme {system_->tokens, system_->palette(appearance_)};
        }
        sync_field_style();
        sync_surface_style();
        mark_layout_dirty();
    }

    // ─── 输入 / 生命周期 ─────────────────────────────────────────────────

    auto Combobox::on_input_capture(scene::InputEvent& event) -> bool {
        if (disabled_) {
            return false;
        }
        switch (event.type()) {
            case scene::EventType::focus_enter:
                focused_ = true;
                sync_field_style();
                mark_semantics_dirty();
                return false;
            case scene::EventType::focus_leave:
                focused_ = false;
                sync_field_style();
                mark_semantics_dirty();
                // 打开浮层期间 FocusScope 会短暂接管焦点，那不是用户失焦。
                if (!popover_->is_open()) {
                    commit_unmatched();
                }
                return false;
            case scene::EventType::key:
                return handle_capture_key(static_cast<scene::KeyEvent&>(event));
            default:
                return false;
        }
    }

    auto Combobox::handle_capture_key(scene::KeyEvent& event) -> bool {
        if (!event.is_press_or_repeat()) {
            return false;
        }
        const auto code = event.logical_key();
        const bool alt = event.modifiers().alt;

        if (code == foundation::LogicalKey::down || code == foundation::LogicalKey::up) {
            if (alt && event.is_pressed()) {
                // Alt+Down / Alt+Up：显式开合，不移动高亮。
                code == foundation::LogicalKey::down ? open() : close();
                event.accept();
                return true;
            }
            if (!popover_->is_open() && event.is_pressed()) {
                // 关闭状态下这一次按键只负责"打开并落在首/末项"。先设好目标高亮再
                // present 浮层，首趟布局即可直接把末项滚入视口。
                if (!disabled_) {
                    refresh_filter();
                    surface_->set_highlight_edge(code == foundation::LogicalKey::up);
                    sync_popover_gap();
                    opening_programmatically_ = true;
                    popover_->open();
                    opening_programmatically_ = false;
                }
                event.accept();
                return true;
            }
            (void)surface_->handle_key(event);
            event.accept();
            return true;
        }

        if (code == foundation::LogicalKey::enter && event.is_pressed()) {
            handle_capture_enter();
            event.accept();
            return true;
        }

        if (code == foundation::LogicalKey::escape && event.is_pressed()) {
            if (popover_->is_open()) {
                close();
                event.accept();
                return true;
            }
            // 关闭状态下让 Escape 继续冒泡（对话框等外层可以据此关闭）。
            return false;
        }

        if (code == foundation::LogicalKey::home || code == foundation::LogicalKey::end
            || code == foundation::LogicalKey::page_up || code == foundation::LogicalKey::page_down)
        {
            if (popover_->is_open() && surface_->handle_key(event)) {
                event.accept();
                return true;
            }
            // 关闭时 Home / End 仍是输入框的光标移动，交给 TextField。
            return false;
        }

        if (code == foundation::LogicalKey::space && event.is_pressed()) {
            // 消费空格键码，阻止 Popover 的「触发键开合」把输入空格当成开关；空格字符
            // 本身由平台的 TextInputEvent 送达（EditableText 只从 text_input 插入文本）。
            event.accept();
            return true;
        }

        // 可打印字符、Backspace、左右键、Ctrl+A 等一律落到 TextField。
        return false;
    }

    void Combobox::handle_capture_enter() {
        if (popover_->is_open()) {
            const int active = surface_->active_index();
            const auto& visible = surface_->items();
            if (active >= 0 && static_cast<std::size_t>(active) < visible.size()) {
                activate_id(visible[static_cast<std::size_t>(active)].id);
            }
            return;
        }
        // 关闭状态下的 Enter 是“提交当前文本”：
        //   * 文本恰好等于某个可激活条目的 label -> 提交这次匹配（程序化 set_text 静默，
        //     事件在这里补发；用户输入路径已被 notify_change 去重）；
        //   * 允许自定义值 -> 带出未匹配文本；
        //   * 否则是 no-op（绝不因此打开浮层）。
        if (commit_matching_text()) {
            notify_change(text_field_->value(), selected_id_);
            return;
        }
        if (allow_custom_value_) {
            notify_change(text_field_->value(), {});
        }
    }

    void Combobox::on_process(const float /*dt*/) {
        if (!popover_->is_open()) {
            focus_restore_pending_ = false;
            return;
        }
        // 首次打开时锚点可能尚未布局，浮层会在后续帧才托管成功；那时 FocusScope 才
        // 抢走焦点，所以恢复动作也要跟着重试。
        if (focus_restore_pending_) {
            focus_restore_pending_ = !restore_field_focus();
            if (focus_restore_pending_) {
                request_next_frame();
            }
            return;
        }
        if (auto* tree = get_tree(); tree != nullptr && surface_->parent() != nullptr) {
            auto* focused = tree->focused_node();
            auto* popover_surface = surface_->parent();
            auto* focus_scope = popover_surface->parent();
            if (focused != nullptr
                && (focused == surface_.get() || focused == popover_surface
                    || (focus_scope != nullptr && focused == focus_scope)))
            {
                (void)restore_field_focus();
            }
        }
    }

    void Combobox::on_exit_tree() {
        surface_->clear_hover();
        focus_restore_pending_ = false;
        focused_ = false;
        scene::NanControl::on_exit_tree();
    }

    auto Combobox::z_index_hint() const -> int {
        return popover_ != nullptr ? popover_->z_index_hint() : 0;
    }

    auto Combobox::focus_delegate() const -> scene::NanNode2D* {
        return disabled_ ? nullptr : text_field_.get();
    }

    // ─── 布局 / 语义 ─────────────────────────────────────────────────────

    auto Combobox::on_measure(const foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        // Popover 的测量就是触发控件（输入框）的自然尺寸；再用配方的首选宽度 / 高度把
        // 空内容时的尺寸兜住，否则没有文本 / 占位时控件会塌成一条线。
        const auto field_size = popover_->measure_layout(foundation::NanLayoutConstraints::loose());
        const auto style = resolved_style();
        return constraints.constrain(
            foundation::NanSize(
                std::max(field_size.get_width(), style.metrics.preferred_width),
                std::max(field_size.get_height(), style.metrics.height)
            )
        );
    }

    void Combobox::on_layout() {
        popover_->layout_to(local_rect());
    }

    auto Combobox::semantics_properties() const -> semantics::Properties {
        return {
            .role = semantics::Role::combobox,
            // 展开状态用结构化 `state.expanded` 表达；`value` 保留当前文本，
            // checked 只属于可勾选控件。
            .label = std::string(text_field_->placeholder()),
            .value = std::string(text_field_->value()),
            .state =
                {
                    .focusable = !disabled_,
                    .focused = focused_,
                    .disabled = disabled_,
                    .expanded = popover_->is_open(),
                },
            .actions = disabled_ ? semantics::Action::none
                                 : (semantics::Action::focus | semantics::Action::set_value
                                    | semantics::Action::activate),
        };
    }

    auto Combobox::on_semantics_action(const semantics::ActionRequest& request) -> bool {
        if (disabled_) {
            return false;
        }
        if (request.action == semantics::Action::activate) {
            open();
            return true;
        }
        if (request.action == semantics::Action::set_value) {
            set_text(request.value);
            return true;
        }
        return false;
    }

    // ─── 内部 ────────────────────────────────────────────────────────────

    void Combobox::set_overlay_service(scene::OverlayHost* host) noexcept {
        popover_->set_overlay_service(host);
    }

    void Combobox::refresh_filter() {
        if (auto* tree = surface_->get_tree(); tree && tree->defers_tree_mutation()) {
            if (!filter_refresh_pending_) {
                if (auto self_shared = weak_from_this().lock()) {
                    filter_refresh_pending_ = true;
                    std::weak_ptr<Combobox> weak = std::static_pointer_cast<Combobox>(self_shared);
                    tree->defer_tree_mutation([weak] {
                        if (auto self = weak.lock(); self && self->filter_refresh_pending_) {
                            self->filter_refresh_pending_ = false;
                            self->refresh_filter();
                        }
                    });
                }
            }
            return;
        }
        filter_refresh_pending_ = false;
        // 仅当用户主动编辑或程序化 `set_text()` 时按当前文本筛选；若当前只显示已提交的选中项
        // 标签，打开列表时应展示全部候选项，避免已有选中值把其余选项全部藏掉。
        const bool apply_query =
            filter_active_ || selected_id_.empty() || selected_id_ != committed_id_;
        const std::string_view query = apply_query ? text_field_->value() : std::string_view {};
        std::vector<MenuItem> visible;
        visible.reserve(items_.size());
        for (const auto& item: items_) {
            // 结构性条目（separator / label）不列；disabled 条目仍列出（可聚焦、不可激活）。
            if (!menu_item_is_focusable(item)) {
                continue;
            }
            if (!contains_case_insensitive(item.label, query)) {
                continue;
            }
            // 副本而不是引用：`set_items` 换掉 items_ 的存储时列表不会留下悬垂引用。
            visible.push_back(item);
        }
        surface_->set_items(std::move(visible));
        if (!apply_query && !selected_id_.empty()) {
            surface_->highlight_id(selected_id_);
        }
        sync_surface_style();
        // In-place filtering changes the content height without changing the trigger
        // anchor; Popover must recompute its height budget / dismiss hit bounds.
        popover_->note_content_metrics_changed();
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    void Combobox::sync_field_style() {
        const auto style = resolved_style();
        // 输入框外壳与文本都由组合的 TextField 绘制：把解析后的配方转成它的实例覆盖，
        // 这样 ComboboxRecipe 的每个字段都有真实视觉落点（不画第二层壳，避免双层描边）。
        text_field_->set_override(
            theme::TextFieldRecipeRule {
                .container_fill = theme::ThemeColor::literal(style.input.fill),
                .container_border = theme::ThemeColor::literal(style.input.border),
                .container_border_width = theme::ThemeScalar::literal(style.input.border_width),
                .container_radius = theme::ThemeScalar::literal(style.input.radius),
                .value_color = theme::ThemeColor::literal(style.value.color),
                .placeholder_color = theme::ThemeColor::literal(style.placeholder.color),
                .selection_color = theme::ThemeColor::literal(style.selection),
                .focus_ring_color = theme::ThemeColor::literal(style.focus.color),
                .focus_ring_width = theme::ThemeScalar::literal(style.focus.width),
                .font_size = theme::ThemeScalar::literal(style.value.font_size),
                .metrics_height = theme::ThemeScalar::literal(style.metrics.height),
                .metrics_padding_x = theme::ThemeScalar::literal(style.metrics.padding_x),
            }
        );
    }

    void Combobox::sync_surface_style() {
        surface_->set_style(resolved_style(), resolved_style_context());
    }

    void Combobox::sync_popover_gap() {
        const float gap = resolved_style().metrics.gap;
        popover_->set_gap(std::isfinite(gap) ? std::max(0.0F, gap) : 0.0F);
    }

    auto Combobox::restore_field_focus() -> bool {
        auto* tree = get_tree();
        if (tree == nullptr || !text_field_->is_inside_tree()) {
            return false;
        }
        tree->set_focus(text_field_.get());
        return tree->focused_node() == text_field_.get();
    }

    void Combobox::handle_field_text_changed(const std::string_view /*text*/) {
        const auto current = text_field_->value();
        filter_active_ = true;
        (void)sync_selected_from_text();
        notify_change(current, selected_id_);
        refresh_filter();
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    void Combobox::activate_id(const std::string_view id) {
        const auto self = weak_from_this().lock();
        const auto* found = find_menu_item(items_, id);
        if (found == nullptr || !menu_item_is_activatable(*found)) {
            return;
        }
        // 先取副本：用户回调里可能 set_items() 并替换整个容器。
        const std::string label = found->label;
        const std::string stable_id = found->id;

        text_field_->set_value(label); // 静默：事件由下面的 notify_change 统一发出
        selected_id_ = stable_id;
        committed_id_ = stable_id;
        change_emitted_ = false;
        filter_active_ = false;
        notify_change(label, stable_id);
        item_selected_.emit(stable_id);
        // 选中即关闭；关闭路径不会再提交未匹配文本（此时文本正好等于标签）。
        close();
        refresh_filter();
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    void Combobox::handle_opened() {
        if (!opening_programmatically_) {
            refresh_filter();
            sync_popover_gap();
        }
        // 托管完成后 FocusScope 会把焦点拿走（它需要一个焦点落点）。列表行刻意不可聚焦，
        // 因此这里把焦点交还输入框；托管尚未完成时（锚点还没布局）由 on_process 重试。
        focus_restore_pending_ = !restore_field_focus();
        mark_semantics_dirty();
    }

    void Combobox::handle_closed() {
        const auto keep_alive = weak_from_this().lock();
        surface_->clear_hover();
        commit_unmatched();
        if (auto callback = on_close_) {
            callback();
        }
        mark_semantics_dirty();
    }

    void Combobox::commit_unmatched() {
        if (commit_matching_text()) {
            // 文本正好等于某个可激活条目的 label：选中状态已就位，无需收尾。
            return;
        }
        if (allow_custom_value_) {
            // 允许自由文本：不强制匹配，未匹配文本由 on_change 带出（与输入时同一个
            // 值对会被 notify_change 去重）。
            const auto current = text_field_->value();
            if (!current.empty()) {
                notify_change(current, {});
            }
            return;
        }
        restore_committed_text();
    }

    auto Combobox::commit_matching_text() -> bool {
        if (!sync_selected_from_text()) {
            return false;
        }
        committed_id_ = selected_id_;
        filter_active_ = false;
        return true;
    }

    auto Combobox::sync_selected_from_text() -> bool {
        const auto value = text_field_->value();
        if (value.empty()) {
            selected_id_.clear();
            return false;
        }
        // 同名时优先保留已确认的 id，其次保留编辑中的匹配，最后才取首项。
        const MenuItem* match = nullptr;
        for (const auto& item: items_) {
            if (!menu_item_is_activatable(item) || item.label != value) {
                continue;
            }
            if (item.id == committed_id_) {
                match = &item;
                break;
            }
            if (match == nullptr || item.id == selected_id_) {
                match = &item;
            }
        }
        if (match == nullptr) {
            selected_id_.clear();
            return false;
        }
        selected_id_ = match->id;
        return true;
    }

    void Combobox::restore_committed_text() {
        // 按身份静默恢复，不能用旧标签反查并误选另一个同名项。
        if (committed_id_.empty() && text().empty()) {
            return;
        }
        if (!committed_id_.empty() && set_selected_id(committed_id_)) {
            return;
        }
        clear_selection();
    }

    void Combobox::notify_change(const std::string_view text, const std::string_view id) {
        // 输入与失焦 / 关闭收尾走同一条出口：值对相同就不重复通知。
        if (change_emitted_ && last_change_text_ == text && last_change_id_ == id) {
            return;
        }
        last_change_text_ = std::string(text);
        last_change_id_ = std::string(id);
        change_emitted_ = true;
        if (auto callback = on_change_) {
            callback(text, id);
        }
    }
} // namespace nandina::widget
