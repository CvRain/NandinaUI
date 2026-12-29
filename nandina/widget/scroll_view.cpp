//
// widget/scroll_view — clipped single-child scrolling viewport.
//

#include "scroll_view.hpp"

#include "../scene/input_event.hpp"
#include "../scene/scene_tree.hpp"
#include "../theme/theme_manager.hpp"
#include "internal/scrollbar_overlay.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace nandina::widget
{
    namespace
    {
        [[nodiscard]] auto layout_child(const ScrollView& view) -> scene::NanControl* {
            auto* child = view.child();
            return child && child->parent() == &view && child->visible() ? child : nullptr;
        }
    } // namespace

    ScrollView::ScrollView(const ScrollAxis axis):
        axis_(axis),
        scrollbar_(std::make_unique<internal::ScrollbarOverlayController>()),
        system_(theme::default_design_system_shared()) {
        set_overflow(scene::ControlOverflow::clip);
    }

    ScrollView::~ScrollView() = default;

    auto ScrollView::create(const ScrollAxis axis) -> std::shared_ptr<ScrollView> {
        return std::make_shared<ScrollView>(axis);
    }

    auto ScrollView::set_child(std::shared_ptr<scene::NanControl> child) -> ScrollView& {
        if (!child) {
            throw std::runtime_error("ScrollView::set_child: child is null");
        }
        auto current = child_.lock();
        child_ = child;
        replace_child(current.get(), std::move(child));
        mark_layout_dirty();
        return *this;
    }

    auto ScrollView::set_axis(const ScrollAxis axis) -> ScrollView& {
        axis_ = axis;
        mark_layout_dirty();
        clamp_offset();
        return *this;
    }

    void ScrollView::apply_scroll_offset_internal(const foundation::NanPoint offset) {
        const auto before = offset_;
        offset_ = offset;
        clamp_offset();
        apply_child_position();
        if (offset_ != before) {
            mark_paint_dirty();
        }
    }

    auto ScrollView::set_scroll_offset(const foundation::NanPoint offset) -> ScrollView& {
        if (scrollbar_) {
            scrollbar_->cancel_smooth_scroll();
        }
        apply_scroll_offset_internal(offset);
        return *this;
    }

    auto ScrollView::scroll_by(const foundation::NanPoint delta) -> ScrollView& {
        return set_scroll_offset(offset_ + delta);
    }

    auto ScrollView::set_wheel_step(const float step) -> ScrollView& {
        if (!std::isfinite(step) || step < 0.0F) {
            throw std::invalid_argument("ScrollView wheel step must be finite and non-negative");
        }
        wheel_step_ = step;
        return *this;
    }

    auto ScrollView::set_scrollbar_visibility(const scene::ScrollbarVisibility visibility)
        -> ScrollView& {
        if (scrollbar_visibility_ == visibility) {
            return *this;
        }
        scrollbar_visibility_ = visibility;
        if (visibility == scene::ScrollbarVisibility::hidden && scrollbar_) {
            scrollbar_->reset(this);
        }
        mark_paint_dirty();
        return *this;
    }

    auto ScrollView::set_scroll_behavior(const scene::ScrollBehavior behavior) -> ScrollView& {
        if (scroll_behavior_ == behavior) {
            return *this;
        }
        scroll_behavior_ = behavior;
        if (behavior == scene::ScrollBehavior::stepped && scrollbar_) {
            scrollbar_->cancel_smooth_scroll();
        }
        return *this;
    }

    void ScrollView::request_scroll_to_end() {
        scroll_to_end_requested_ = true;
        schedule_scroll_to_end();
    }

    auto ScrollView::child() const -> scene::NanControl* {
        return child_.lock().get();
    }
    auto ScrollView::axis() const -> ScrollAxis {
        return axis_;
    }
    auto ScrollView::scroll_offset() const -> foundation::NanPoint {
        return offset_;
    }
    auto ScrollView::content_size() const -> foundation::NanSize {
        return content_size_;
    }
    auto ScrollView::wheel_step() const -> float {
        return wheel_step_;
    }
    auto ScrollView::scrollbar_visibility() const noexcept -> scene::ScrollbarVisibility {
        return scrollbar_visibility_;
    }
    auto ScrollView::scroll_behavior() const noexcept -> scene::ScrollBehavior {
        return scroll_behavior_;
    }

    auto
    ScrollView::child_axis_assignment(const scene::NanControl& target, const bool horizontal) const
        -> scene::ChildAxisAssignment {
        if (child_.lock().get() != &target) {
            return scene::ChildAxisAssignment::none;
        }
        if (axis_ == ScrollAxis::vertical && horizontal) {
            const auto constraints = last_layout_constraints();
            const float hi = width() > 0.0F ? width() : constraints.max_width;
            return (std::isfinite(hi) && hi >= 0.0F) ? scene::ChildAxisAssignment::assigned
                                                     : scene::ChildAxisAssignment::pass_through;
        }
        if (axis_ == ScrollAxis::horizontal && !horizontal) {
            return scene::ChildAxisAssignment::pass_through;
        }
        return scene::ChildAxisAssignment::none;
    }

    auto ScrollView::maximum_scroll_offset() const -> foundation::NanPoint {
        return foundation::NanPoint(
            axis_ == ScrollAxis::vertical ? 0.0F
                                          : std::max(0.0F, content_size_.get_width() - width()),
            axis_ == ScrollAxis::horizontal ? 0.0F
                                            : std::max(0.0F, content_size_.get_height() - height())
        );
    }

    auto ScrollView::scrollbar_spec() const -> internal::ScrollbarViewportSpec {
        return {
            .viewport = local_rect(),
            .content_size = content_size_,
            .scroll_offset = offset_,
            .vertical_enabled = axis_ != ScrollAxis::horizontal,
            .horizontal_enabled = axis_ != ScrollAxis::vertical,
            .visibility = scrollbar_visibility_,
        };
    }

    auto ScrollView::on_input_capture(scene::InputEvent& event) -> bool {
        if (!scrollbar_ || !system_) {
            return false;
        }
        return scrollbar_->handle_capture_input(
            *this,
            event,
            scrollbar_spec(),
            *system_,
            appearance_,
            [this](const foundation::NanPoint next) { set_scroll_offset(next); }
        );
    }

    auto ScrollView::on_input(scene::InputEvent& event) -> bool {
        if (event.type() == scene::EventType::key) {
            const auto& key = static_cast<const scene::KeyEvent&>(event);
            if (!key.is_press_or_repeat() || key.modifiers().ctrl || key.modifiers().alt
                || key.modifiers().super)
            {
                return false;
            }
            const auto before = offset_;
            const float page_y = std::max(wheel_step_, height() * 0.9F);
            const float page_x = std::max(wheel_step_, width() * 0.9F);
            using foundation::LogicalKey;
            switch (key.logical_key()) {
                case LogicalKey::page_up:
                    if (axis_ != ScrollAxis::horizontal) {
                        scroll_by(foundation::NanPoint(0.0F, -page_y));
                    }
                    else {
                        scroll_by(foundation::NanPoint(-page_x, 0.0F));
                    }
                    break;
                case LogicalKey::page_down:
                    if (axis_ != ScrollAxis::horizontal) {
                        scroll_by(foundation::NanPoint(0.0F, page_y));
                    }
                    else {
                        scroll_by(foundation::NanPoint(page_x, 0.0F));
                    }
                    break;
                case LogicalKey::home:
                    set_scroll_offset(
                        foundation::NanPoint(
                            axis_ == ScrollAxis::horizontal ? 0.0F : offset_.get_x(),
                            axis_ == ScrollAxis::horizontal ? offset_.get_y() : 0.0F
                        )
                    );
                    break;
                case LogicalKey::end: {
                    const auto max_off = maximum_scroll_offset();
                    set_scroll_offset(
                        foundation::NanPoint(
                            axis_ == ScrollAxis::horizontal ? max_off.get_x() : offset_.get_x(),
                            axis_ == ScrollAxis::horizontal ? offset_.get_y() : max_off.get_y()
                        )
                    );
                    break;
                }
                case LogicalKey::up:
                    if (axis_ != ScrollAxis::horizontal) {
                        scroll_by(foundation::NanPoint(0.0F, -wheel_step_));
                    }
                    break;
                case LogicalKey::down:
                    if (axis_ != ScrollAxis::horizontal) {
                        scroll_by(foundation::NanPoint(0.0F, wheel_step_));
                    }
                    break;
                case LogicalKey::left:
                    if (axis_ != ScrollAxis::vertical) {
                        scroll_by(foundation::NanPoint(-wheel_step_, 0.0F));
                    }
                    break;
                case LogicalKey::right:
                    if (axis_ != ScrollAxis::vertical) {
                        scroll_by(foundation::NanPoint(wheel_step_, 0.0F));
                    }
                    break;
                default:
                    return false;
            }
            if (offset_ != before) {
                if (scrollbar_ && system_) {
                    scrollbar_->notify_scrolled(*this, *system_, appearance_);
                }
                event.accept();
                return true;
            }
            return false;
        }
        if (event.type() != scene::EventType::mouse_wheel) {
            return false;
        }
        const auto& wheel = static_cast<const scene::MouseWheelEvent&>(event);
        auto delta = wheel.delta();
        float dx = -delta.get_x() * wheel_step_;
        float dy = -delta.get_y() * wheel_step_;
        if (axis_ == ScrollAxis::horizontal && dx == 0.0F) {
            dx = dy;
        }
        if (axis_ == ScrollAxis::vertical) {
            dx = 0.0F;
        }
        if (axis_ == ScrollAxis::horizontal) {
            dy = 0.0F;
        }
        if (scrollbar_ && system_) {
            const bool consumed = scrollbar_->apply_wheel_delta(
                *this,
                offset_,
                maximum_scroll_offset(),
                foundation::NanPoint(dx, dy),
                scroll_behavior_,
                *system_,
                appearance_,
                [this](const foundation::NanPoint next) { apply_scroll_offset_internal(next); }
            );
            if (consumed) {
                event.accept();
                return true;
            }
            return false;
        }
        const auto before = offset_;
        scroll_by(foundation::NanPoint(dx, dy));
        if (offset_ != before) {
            event.accept();
            return true;
        }
        return false;
    }

    void ScrollView::on_process(const float dt) {
        if (!scrollbar_ || !system_) {
            return;
        }
        scrollbar_->tick(
            *this,
            dt,
            scrollbar_spec(),
            *system_,
            appearance_,
            [this](const foundation::NanPoint next) { apply_scroll_offset_internal(next); }
        );
    }

    void ScrollView::on_draw_overlay(render::DrawContext& ctx) {
        if (!scrollbar_ || !system_) {
            return;
        }
        scrollbar_->paint(ctx, scrollbar_spec(), *system_, appearance_);
    }

    void ScrollView::on_theme_changed(const theme::ThemeManager& manager) {
        system_ = manager.design_system_shared();
        appearance_ = manager.appearance();
        if (scrollbar_) {
            scrollbar_->set_reduced_motion(manager.reduced_motion(), this);
        }
        mark_paint_dirty();
    }

    void ScrollView::on_theme_motion_changed(const theme::ThemeManager& manager) {
        if (scrollbar_) {
            scrollbar_->set_reduced_motion(manager.reduced_motion(), this);
        }
    }

    void ScrollView::on_theme_context_removed() {
        system_ = theme::default_design_system_shared();
        appearance_ = theme::ColorAppearance::light;
        if (scrollbar_) {
            scrollbar_->set_reduced_motion(false, this);
        }
        mark_paint_dirty();
    }

    void ScrollView::on_enter_tree() {
        scene::NanControl::on_enter_tree();
        schedule_scroll_to_end();
    }

    void ScrollView::on_exit_tree() {
        scroll_to_end_requested_ = false;
        scroll_to_end_scheduled_ = false;
        ++scroll_request_generation_;
        if (scrollbar_) {
            scrollbar_->reset(this);
        }
        scene::NanControl::on_exit_tree();
    }

    auto ScrollView::on_measure(foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        auto* current = layout_child(*this);
        if (!current) {
            content_size_ = foundation::NanSize {};
            return constraints.constrain(content_size_);
        }
        auto child_limits = foundation::NanLayoutConstraints::loose();
        if (axis_ == ScrollAxis::vertical) {
            // 与 on_layout() 使用**同一份**横向契约。arrange 阶段内容被摆在 ScrollView 自己的
            // 宽度上（limits.min_width = width()），所以 measure 阶段也必须在同一宽度上测量。
            // 若这里只给上界（min = 0），内容会在「自己的 max_width 生效」与「被父级 min
            // 强制拉宽」两个宽度之间来回跳变：每个布局周期产生两次尺寸写入，每次都把祖先链
            // 标脏，整棵树永不收敛，文本每帧重新整形。
            // 见 docs/engineering/layout_convergence_and_text_measurement.md §2。
            // 仅当旧宽度仍在本次约束内时复用；紧约束（包括零宽）优先。
            const auto cross_width = width() > 0.0F
                ? std::clamp(width(), constraints.min_width, constraints.max_width)
                : constraints.max_width;
            if (std::isfinite(cross_width)) {
                child_limits.min_width = cross_width;
                child_limits.max_width = cross_width;
            }
        }
        else if (axis_ == ScrollAxis::horizontal) {
            child_limits.max_height = constraints.max_height;
            if (std::isfinite(constraints.max_height)
                && std::abs(constraints.min_height - constraints.max_height)
                    <= foundation::nan_epsilon)
            {
                child_limits.min_height = constraints.min_height;
            }
        }
        // ScrollAxis::both：两轴都可滚动，两轴都保持 loose —— 这是既有契约
        // （见 tests/anchors_boundary_tests.cpp「scroll views constrain only their
        // non-scrolling axis」）。此时 on_layout() 也同样使用 loose，两侧一致。
        content_size_ = current->measure_layout(child_limits);
        return constraints.constrain(content_size_);
    }

    auto ScrollView::on_layout() -> void {
        auto* current = layout_child(*this);
        if (!current) {
            content_size_ = foundation::NanSize {};
            offset_ = foundation::NanPoint {};
            return;
        }
        foundation::NanLayoutConstraints limits = foundation::NanLayoutConstraints::loose();
        if (axis_ == ScrollAxis::vertical) {
            limits.min_width = width();
            limits.max_width = width();
        }
        else if (axis_ == ScrollAxis::horizontal) {
            limits.min_height = height();
            limits.max_height = height();
        }
        content_size_ = current->measure_layout(limits);
        clamp_offset();
        current->layout_to(
            foundation::NanRect::from_xywh(
                -offset_.get_x(),
                -offset_.get_y(),
                content_size_.get_width(),
                content_size_.get_height()
            )
        );
    }

    void ScrollView::clamp_offset() {
        const auto maximum = maximum_scroll_offset();
        offset_.set_x(std::clamp(offset_.get_x(), 0.0F, maximum.get_x()));
        offset_.set_y(std::clamp(offset_.get_y(), 0.0F, maximum.get_y()));
    }

    void ScrollView::apply_child_position() {
        if (auto* current = layout_child(*this)) {
            current->set_position(foundation::NanPoint(-offset_.get_x(), -offset_.get_y()));
        }
    }

    void ScrollView::schedule_scroll_to_end() {
        if (!scroll_to_end_requested_ || scroll_to_end_scheduled_ || !is_inside_tree()) {
            return;
        }
        auto* tree = get_tree();
        auto weak =
            std::weak_ptr<ScrollView>(std::static_pointer_cast<ScrollView>(shared_from_this()));
        const auto generation = scroll_request_generation_;
        scroll_to_end_scheduled_ = true;
        tree->post_layout([weak = std::move(weak), tree, generation] {
            const auto view = weak.lock();
            if (!view || view->scroll_request_generation_ != generation) {
                return;
            }
            view->scroll_to_end_scheduled_ = false;
            if (!view->scroll_to_end_requested_ || view->get_tree() != tree) {
                return;
            }
            view->scroll_to_end_requested_ = false;
            view->set_scroll_offset(view->maximum_scroll_offset());
        });
    }
} // namespace nandina::widget
