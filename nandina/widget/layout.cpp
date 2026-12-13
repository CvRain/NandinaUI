//
// widget/layout — minimal widget-style layout containers.
//

#include "layout.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace nandina::widget
{
    namespace
    {
        [[nodiscard]] auto
        layout_child(const scene::NanControl& parent, const std::weak_ptr<scene::NanControl>& slot)
            -> std::shared_ptr<scene::NanControl> {
            auto child = slot.lock();
            if (!child || child->parent() != &parent || !child->visible()) {
                return nullptr;
            }
            return child;
        }

        template<typename List>
        void prune_expired(List& items) {
            std::erase_if(items, [](const auto& item) { return item.expired(); });
        }

        [[nodiscard]] auto control_children(scene::NanNode& parent)
            -> std::vector<std::weak_ptr<scene::NanControl>> {
            std::vector<std::weak_ptr<scene::NanControl>> result;
            result.reserve(parent.child_count());
            for (std::size_t index = 0; index < parent.child_count(); ++index) {
                auto* node = parent.get_child(index);
                auto* control = node != nullptr ? node->as_control() : nullptr;
                if (control != nullptr) {
                    result.push_back(
                        std::static_pointer_cast<scene::NanControl>(node->shared_from_this())
                    );
                }
            }
            return result;
        }

        [[nodiscard]] auto child_constraints(foundation::NanLayoutConstraints constraints)
            -> foundation::NanLayoutConstraints {
            return {
                .min_width = 0.0F,
                .max_width = constraints.max_width,
                .min_height = 0.0F,
                .max_height = constraints.max_height,
            };
        }

        [[nodiscard]] auto alignment_offset(LayoutAlignment alignment, float available, float used)
            -> float {
            const auto remaining = std::max(0.0F, available - used);
            switch (alignment) {
                case LayoutAlignment::center:
                    return remaining * 0.5F;
                case LayoutAlignment::end:
                    return remaining;
                case LayoutAlignment::space_between:
                    return 0.0F;
                case LayoutAlignment::start:
                case LayoutAlignment::stretch:
                default:
                    return 0.0F;
            }
        }

        [[nodiscard]] auto distributed_gap(
            LayoutAlignment alignment,
            float base_gap,
            float available,
            float used,
            std::size_t count
        ) -> float {
            if (alignment != LayoutAlignment::space_between || count < 2) {
                return base_gap;
            }
            return base_gap + std::max(0.0F, available - used) / static_cast<float>(count - 1);
        }

        [[nodiscard]] auto main_extent(foundation::NanSize size, LayoutAxis axis) -> float {
            return axis == LayoutAxis::horizontal ? size.get_width() : size.get_height();
        }

        [[nodiscard]] auto cross_extent(foundation::NanSize size, LayoutAxis axis) -> float {
            return axis == LayoutAxis::horizontal ? size.get_height() : size.get_width();
        }

        [[nodiscard]] constexpr auto perpendicular_axis(LayoutAxis axis) -> LayoutAxis {
            return axis == LayoutAxis::horizontal ? LayoutAxis::vertical : LayoutAxis::horizontal;
        }

        /// 子项是否在给定轴上显式声明了尺寸。固定值与百分比算显式声明；
        /// `fill` 由父级分配空间、`content` 由内容决定，两者都不算。
        [[nodiscard]] auto has_explicit_extent(const scene::NanControl& child, LayoutAxis axis)
            -> bool {
            const auto& spec = child.size_spec();
            const auto& length = axis == LayoutAxis::horizontal ? spec.width : spec.height;
            return std::holds_alternative<scene::LogicalLength>(length)
                || std::holds_alternative<scene::PercentLength>(length);
        }

        [[nodiscard]] auto own_axis_bounds(
            const scene::NanControl& child,
            LayoutAxis target_axis,
            float percentage_basis
        ) -> std::pair<float, float> {
            const auto& spec = child.size_spec();
            const auto& own_min =
                target_axis == LayoutAxis::horizontal ? spec.min_width : spec.min_height;
            const auto& own_max =
                target_axis == LayoutAxis::horizontal ? spec.max_width : spec.max_height;
            const float low = own_min.has_value()
                ? scene::resolve_layout_length(*own_min, percentage_basis).value_or(0.0F)
                : 0.0F;
            const float raw_high = own_max.has_value()
                ? scene::resolve_layout_length(*own_max, percentage_basis)
                      .value_or(std::numeric_limits<float>::infinity())
                : std::numeric_limits<float>::infinity();
            return {low, std::max(low, raw_high)};
        }

        /// 交叉轴上的目标尺寸。`stretch` 只在子项**没有**声明该轴尺寸时生效，且仍受子项自身的
        /// `min/max` 规格钳制；子项声明了固定值或百分比时一律使用它自己的测量结果 —— 该结果已经在
        /// measure 阶段按同一份约束解析过（见 `NanControl::measure_layout`）。
        ///
        /// 原因：arrange 若越过子项自己的尺寸规格，子项就会在「measure 得到的宽度」与
        /// 「arrange 指派的宽度」之间每个布局周期来回改写尺寸；`set_size()` 每次都会把
        /// 父级标脏，而父级是在 `layout_to()` 里刚清完标记之后被标脏的，于是整棵树永不收敛。
        /// 见 docs/engineering/layout_convergence_and_text_measurement.md §2。
        ///
        /// @param axis 容器的**主轴**；交叉轴由它推出（`cross_extent` 的既有语义）。
        [[nodiscard]] auto cross_target_extent(
            const scene::NanControl& child,
            LayoutAxis axis,
            LayoutAlignment alignment,
            float available_cross,
            foundation::NanSize measured
        ) -> float {
            const auto cross_axis = perpendicular_axis(axis);
            if (alignment == LayoutAlignment::stretch && !has_explicit_extent(child, cross_axis)) {
                const auto [own_min, own_max] =
                    own_axis_bounds(child, cross_axis, std::max(0.0F, available_cross));
                return std::clamp(std::max(0.0F, available_cross), own_min, own_max);
            }
            return cross_extent(measured, axis);
        }

        [[nodiscard]] auto max_main(foundation::NanLayoutConstraints constraints, LayoutAxis axis)
            -> float {
            return axis == LayoutAxis::horizontal ? constraints.max_width : constraints.max_height;
        }

        [[nodiscard]] auto size_from_extents(float main, float cross, LayoutAxis axis)
            -> foundation::NanSize {
            if (axis == LayoutAxis::horizontal) {
                return foundation::NanSize(main, cross);
            }
            return foundation::NanSize(cross, main);
        }

        [[nodiscard]] auto rect_from_extents(
            float main_pos,
            float cross_pos,
            float main_size,
            float cross_size,
            LayoutAxis axis
        ) -> foundation::NanRect {
            if (axis == LayoutAxis::horizontal) {
                return foundation::NanRect::from_xywh(main_pos, cross_pos, main_size, cross_size);
            }
            return foundation::NanRect::from_xywh(cross_pos, main_pos, cross_size, main_size);
        }

        [[nodiscard]] auto effective_limit(float limit) -> float {
            return std::isfinite(limit) ? limit : std::numeric_limits<float>::infinity();
        }

        [[nodiscard]] auto linear_child_axis_assignment(
            const scene::NanControl& container,
            const scene::NanControl& child,
            const LayoutAxis axis,
            const LayoutAlignment cross_alignment,
            const bool horizontal
        ) -> scene::ChildAxisAssignment {
            const auto constraints = container.last_layout_constraints();
            const auto policy = child.layout_flex_policy();
            const bool assigns_main = policy.grow > 0.0F || policy.basis.has_value();
            const bool is_main_axis = (axis == LayoutAxis::horizontal) == horizontal;
            if (is_main_axis) {
                if (policy.basis.has_value()) {
                    return scene::ChildAxisAssignment::assigned;
                }
                const float main_max =
                    axis == LayoutAxis::horizontal ? constraints.max_width : constraints.max_height;
                return (policy.grow > 0.0F && std::isfinite(main_max) && main_max >= 0.0F)
                    ? scene::ChildAxisAssignment::assigned
                    : scene::ChildAxisAssignment::none;
            }
            if (assigns_main && axis == LayoutAxis::vertical && std::isfinite(constraints.max_width)
                && constraints.max_width >= 0.0F
                && (policy.basis.has_value()
                    || (std::isfinite(constraints.max_height) && constraints.max_height >= 0.0F)))
            {
                // measure_linear_container Pass 2 gives vertical flex items tight min_width == max_width.
                return scene::ChildAxisAssignment::assigned;
            }
            const auto cross_axis = perpendicular_axis(axis);
            if (cross_alignment == LayoutAlignment::stretch
                && !has_explicit_extent(child, cross_axis))
            {
                return scene::ChildAxisAssignment::pass_through;
            }
            return scene::ChildAxisAssignment::none;
        }

        struct LinearItem {
            std::shared_ptr<scene::NanControl> child;
            scene::LayoutFlexPolicy policy;
            foundation::NanSize measured;
            float base = 0.0F;
            float target = 0.0F;
            float min_main = 0.0F;
            float max_main = std::numeric_limits<float>::infinity();
        };

        [[nodiscard]] auto
        policy_limit(const foundation::NanLayoutConstraints& limits, LayoutAxis axis, bool minimum)
            -> float {
            if (axis == LayoutAxis::horizontal) {
                return minimum ? limits.min_width : effective_limit(limits.max_width);
            }
            return minimum ? limits.min_height : effective_limit(limits.max_height);
        }

        void distribute_linear(std::vector<LinearItem>& items, float item_space) {
            constexpr float epsilon = 0.001F;
            double total = 0.0;
            for (const auto& item: items) {
                total += item.target;
            }
            if (item_space > total + epsilon) {
                double free = item_space - total;
                for (std::size_t iteration = 0; iteration < items.size() && free > epsilon;
                     ++iteration)
                {
                    float weight = 0.0F;
                    for (const auto& item: items) {
                        if (item.policy.grow > 0.0F && item.target < item.max_main - epsilon) {
                            weight += item.policy.grow;
                        }
                    }
                    if (weight <= 0.0F) {
                        break;
                    }
                    const double before = free;
                    for (auto& item: items) {
                        if (item.policy.grow <= 0.0F || item.target >= item.max_main - epsilon) {
                            continue;
                        }
                        const float add = before * item.policy.grow / weight;
                        const float next = std::min(item.max_main, item.target + add);
                        free -= next - item.target;
                        item.target = next;
                    }
                }
            }
            else if (item_space + epsilon < total) {
                double deficit = total - item_space;
                for (std::size_t iteration = 0; iteration < items.size() && deficit > epsilon;
                     ++iteration)
                {
                    float weight = 0.0F;
                    for (const auto& item: items) {
                        if (item.policy.shrink > 0.0F && item.target > item.min_main + epsilon) {
                            weight += item.policy.shrink * item.base;
                        }
                    }
                    if (weight <= 0.0F) {
                        break;
                    }
                    const double before = deficit;
                    for (auto& item: items) {
                        const float item_weight = item.policy.shrink * item.base;
                        if (item_weight <= 0.0F || item.target <= item.min_main + epsilon) {
                            continue;
                        }
                        const float remove = before * item_weight / weight;
                        const float next = std::max(item.min_main, item.target - remove);
                        deficit -= item.target - next;
                        item.target = next;
                    }
                }
            }
        }

        /// Measure a linear container the same way `layout_linear_items()` arranges it.
        ///
        /// The naive measure loop gives every child the container's full main extent. Flex
        /// children (`Expanded`, `FlexItem`) then get their real share only during arrange, so a
        /// wrapping child reports the height it would have at the full width — the container
        /// reserves too little and the content paints/clips outside its box once the final width
        /// rewraps it taller. This helper runs the same distribution in the measure pass and
        /// re-measures flex children with their allocated main extent before the container
        /// publishes its size.
        [[nodiscard]] auto measure_linear_container(
            std::vector<std::weak_ptr<scene::NanControl>>& refs,
            LayoutAxis axis,
            foundation::NanLayoutConstraints constraints,
            float gap,
            LayoutAlignment cross_alignment
        ) -> foundation::NanSize {
            prune_expired(refs);
            const auto cross_axis = perpendicular_axis(axis);
            const float cross_min =
                axis == LayoutAxis::vertical ? constraints.min_width : constraints.min_height;
            const float cross_max =
                axis == LayoutAxis::vertical ? constraints.max_width : constraints.max_height;
            const bool tight_stretched_cross = cross_alignment == LayoutAlignment::stretch
                && std::isfinite(cross_max) && cross_max >= 0.0F
                && std::abs(cross_min - cross_max) <= foundation::nan_epsilon;

            const foundation::NanSize measure_basis(constraints.max_width, constraints.max_height);
            std::vector<LinearItem> items;
            for (auto& ref: refs) {
                auto child = ref.lock();
                if (!child || !child->visible()) {
                    continue;
                }
                const auto policy = child->layout_flex_policy();
                auto item_constraints = child_constraints(constraints);
                const float cross_floor =
                    std::max(0.0F, policy_limit(policy.limits, cross_axis, true));
                const float cross_ceiling = std::max(
                    cross_floor,
                    std::min(cross_max, policy_limit(policy.limits, cross_axis, false))
                );
                const bool stretch =
                    tight_stretched_cross && !has_explicit_extent(*child, cross_axis);
                if (axis == LayoutAxis::vertical) {
                    item_constraints.min_width = stretch ? cross_ceiling : cross_floor;
                    item_constraints.max_width = cross_ceiling;
                }
                else {
                    item_constraints.min_height = stretch ? cross_ceiling : cross_floor;
                    item_constraints.max_height = cross_ceiling;
                }
                const auto measured =
                    child->measure_layout_with_basis(item_constraints, measure_basis);
                const float main_basis = max_main(constraints, axis);
                const auto [own_min_m, own_max_m] = own_axis_bounds(*child, axis, main_basis);
                const float policy_min_m = std::max(0.0F, policy_limit(policy.limits, axis, true));
                const float policy_max_m =
                    std::max(policy_min_m, policy_limit(policy.limits, axis, false));
                const float capped_policy_min_m =
                    std::isfinite(own_max_m) ? std::min(policy_min_m, own_max_m) : policy_min_m;
                const float min_main = std::max(capped_policy_min_m, own_min_m);
                const float max_main = std::max(min_main, std::min(policy_max_m, own_max_m));
                const float raw_base = policy.basis.value_or(main_extent(measured, axis));
                const float base = std::clamp(raw_base, min_main, max_main);
                items.push_back(
                    LinearItem {
                        .child = std::move(child),
                        .policy = policy,
                        .measured = measured,
                        .base = base,
                        .target = base,
                        .min_main = min_main,
                        .max_main = max_main,
                    }
                );
            }
            if (items.empty()) {
                return constraints.constrain(foundation::NanSize::zero());
            }

            const float gaps = gap * static_cast<float>(items.size() - 1);
            const bool finite_main = std::isfinite(effective_limit(max_main(constraints, axis)));
            const float available_main = finite_main
                ? std::max(0.0F, effective_limit(max_main(constraints, axis)) - gaps)
                : std::numeric_limits<float>::infinity();
            if (finite_main) {
                distribute_linear(items, available_main);
            }
            for (auto& item: items) {
                const bool flex = item.policy.basis.has_value()
                    || (finite_main && (item.policy.grow > 0.0F || item.policy.shrink > 0.0F));
                if (!flex && item.target == main_extent(item.measured, axis)) {
                    continue;
                }
                // Keep the first pass cross-axis limits when assigning the final main extent.
                auto tight = item.child->last_layout_constraints();
                if (axis == LayoutAxis::horizontal) {
                    tight.min_width = tight.max_width = item.target;
                }
                else {
                    tight.min_height = tight.max_height = item.target;
                    if (flex && std::isfinite(tight.max_width)
                        && !has_explicit_extent(*item.child, cross_axis))
                    {
                        tight.min_width = tight.max_width;
                    }
                }
                item.measured = item.child->measure_layout_with_basis(tight, measure_basis);
            }

            double used_main = gaps;
            float used_cross = 0.0F;
            for (const auto& item: items) {
                used_main += main_extent(item.measured, axis);
                used_cross = std::max(used_cross, cross_extent(item.measured, axis));
            }
            return constraints.constrain(size_from_extents(used_main, used_cross, axis));
        }

        void layout_linear_items(
            std::vector<std::weak_ptr<scene::NanControl>>& refs,
            LayoutAxis axis,
            float gap,
            LayoutAlignment main_alignment,
            LayoutAlignment cross_alignment,
            foundation::NanSize container_size
        ) {
            prune_expired(refs);
            const float available_main = main_extent(container_size, axis);
            const float available_cross = cross_extent(container_size, axis);
            std::vector<LinearItem> items;
            double measured_main = 0.0;
            bool fits_limits = true;
            for (auto& ref: refs) {
                auto child = ref.lock();
                if (!child || !child->visible()) {
                    continue;
                }
                auto policy = child->layout_flex_policy();
                const auto measured = child->measured_size();
                const auto [own_min_m, own_max_m] = own_axis_bounds(*child, axis, available_main);
                const float policy_min_m = std::max(0.0F, policy_limit(policy.limits, axis, true));
                const float policy_max_m =
                    std::max(policy_min_m, policy_limit(policy.limits, axis, false));
                const float capped_policy_min_m =
                    std::isfinite(own_max_m) ? std::min(policy_min_m, own_max_m) : policy_min_m;
                const float min_main = std::max(capped_policy_min_m, own_min_m);
                const float max_main = std::max(min_main, std::min(policy_max_m, own_max_m));
                const float extent = main_extent(measured, axis);
                measured_main += extent;
                if (extent < min_main || extent > max_main) {
                    fits_limits = false;
                }
                const float raw_base = policy.basis.value_or(main_extent(measured, axis));
                const float base = std::clamp(raw_base, min_main, max_main);
                items.push_back(
                    LinearItem {
                        .child = std::move(child),
                        .policy = policy,
                        .measured = measured,
                        .base = base,
                        .target = base,
                        .min_main = min_main,
                        .max_main = max_main,
                    }
                );
            }
            if (items.empty()) {
                return;
            }
            const float base_gaps = gap * static_cast<float>(items.size() - 1);
            // A fitting pass-2 allocation already includes growth/shrinkage. Resetting
            // only the explicit bases here would redistribute the auto items' shares.
            const auto item_space = std::max(0.0F, available_main - base_gaps);
            if (fits_limits && std::abs(measured_main - item_space) <= scene::layout_size_epsilon) {
                for (auto& item: items) {
                    item.target = main_extent(item.measured, axis);
                }
            }
            else {
                distribute_linear(items, item_space);
            }
            double used_main = base_gaps;
            for (const auto& item: items) {
                used_main += item.target;
            }
            const auto effective_gap =
                distributed_gap(main_alignment, gap, available_main, used_main, items.size());
            double main_pos = alignment_offset(main_alignment, available_main, used_main);
            const auto cross_axis = perpendicular_axis(axis);
            for (auto& item: items) {
                const float min_cross =
                    std::max(0.0F, policy_limit(item.policy.limits, cross_axis, true));
                const float max_cross =
                    std::max(min_cross, policy_limit(item.policy.limits, cross_axis, false));
                const float desired_cross = cross_target_extent(
                    *item.child,
                    axis,
                    cross_alignment,
                    available_cross,
                    item.measured
                );
                const auto [own_min_c, own_max_c] =
                    own_axis_bounds(*item.child, cross_axis, std::max(0.0F, available_cross));
                const float capped_policy_min_c =
                    std::isfinite(own_max_c) ? std::min(min_cross, own_max_c) : min_cross;
                const float eff_min_cross = std::max(capped_policy_min_c, own_min_c);
                const float eff_max_cross = std::max(eff_min_cross, std::min(max_cross, own_max_c));
                const float child_cross = std::clamp(desired_cross, eff_min_cross, eff_max_cross);
                const float cross_pos =
                    alignment_offset(cross_alignment, available_cross, child_cross);
                const auto slot_rect =
                    rect_from_extents(main_pos, cross_pos, item.target, child_cross, axis);
                const auto final_measured = item.child->measure_layout_with_basis(
                    foundation::NanLayoutConstraints::tight(slot_rect.get_size()),
                    container_size
                );
                item.child->layout_to(
                    foundation::NanRect::from_origin_size(slot_rect.get_top_left(), final_measured)
                );
                main_pos += item.target + effective_gap;
            }
        }

        struct WrapRun {
            struct Child {
                std::shared_ptr<scene::NanControl> control;
                std::optional<LayoutAlignment> cross_alignment;
            };
            std::vector<Child> children;
            double main = 0.0;
            float cross = 0.0F;
        };

        [[nodiscard]] auto collect_wrap_runs(
            std::vector<std::weak_ptr<scene::NanControl>>& items,
            foundation::NanLayoutConstraints constraints,
            LayoutAxis axis,
            float gap,
            std::vector<std::pair<std::weak_ptr<scene::NanControl>, LayoutAlignment>>& overrides
        ) -> std::vector<WrapRun> {
            prune_expired(items);
            std::erase_if(overrides, [](const auto& entry) { return entry.first.expired(); });

            std::vector<WrapRun> runs;
            WrapRun current;
            const float limit = effective_limit(max_main(constraints, axis));
            const bool can_wrap = std::isfinite(limit) && limit >= 0.0F;

            for (auto& item: items) {
                auto child = item.lock();
                if (!child || !child->visible()) {
                    continue;
                }

                const auto measured = child->measure_layout(child_constraints(constraints));
                const float child_main = main_extent(measured, axis);
                const float child_cross = cross_extent(measured, axis);
                const float next_main =
                    current.children.empty() ? child_main : current.main + gap + child_main;

                if (can_wrap && !current.children.empty() && next_main > limit) {
                    runs.push_back(std::move(current));
                    current = WrapRun {};
                }

                if (!current.children.empty()) {
                    current.main += gap;
                }
                current.main += child_main;
                current.cross = std::max(current.cross, child_cross);
                const auto override = std::ranges::find_if(overrides, [&child](const auto& entry) {
                    return entry.first.lock() == child;
                });
                current.children.push_back(
                    WrapRun::Child {
                        .control = std::move(child),
                        .cross_alignment = override == overrides.end()
                            ? std::nullopt
                            : std::optional(override->second),
                    }
                );
            }

            if (!current.children.empty()) {
                runs.push_back(std::move(current));
            }
            return runs;
        }
    } // namespace

    Flex::Flex(LayoutAxis axis): axis_(axis) {}

    auto Flex::create(LayoutAxis axis) -> std::shared_ptr<Flex> {
        return std::make_shared<Flex>(axis);
    }

    auto Flex::add(std::shared_ptr<scene::NanControl> child) -> Flex& {
        if (!child) {
            throw std::runtime_error("Flex::add: child is null");
        }
        add_child(std::move(child));
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Flex::set_axis(LayoutAxis axis) -> Flex& {
        axis_ = axis;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Flex::set_gap(float gap) -> Flex& {
        gap_ = gap;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Flex::set_main_alignment(LayoutAlignment alignment) -> Flex& {
        main_alignment_ = alignment;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Flex::set_cross_alignment(LayoutAlignment alignment) -> Flex& {
        cross_alignment_ = alignment;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Flex::axis() const -> LayoutAxis {
        return axis_;
    }

    auto Flex::gap() const -> float {
        return gap_;
    }

    auto Flex::main_alignment() const -> LayoutAlignment {
        return main_alignment_;
    }

    auto Flex::cross_alignment() const -> LayoutAlignment {
        return cross_alignment_;
    }

    auto Flex::child_axis_assignment(const scene::NanControl& child, const bool horizontal) const
        -> scene::ChildAxisAssignment {
        return linear_child_axis_assignment(*this, child, axis_, cross_alignment_, horizontal);
    }

    void Flex::relayout() {
        scene::NanControl::ProvisionalRelayoutScope provisional;
        (void)measure_layout(foundation::NanLayoutConstraints::loose());
        layout_to(foundation::NanRect::from_origin_size(position(), measured_size()));
    }

    auto Flex::on_measure(foundation::NanLayoutConstraints constraints) -> foundation::NanSize {
        auto items = control_children(*this);
        return measure_linear_container(items, axis_, constraints, gap_, cross_alignment_);
    }

    auto Flex::on_layout() -> void {
        auto items = control_children(*this);
        layout_linear_items(items, axis_, gap_, main_alignment_, cross_alignment_, size());
    }

    void Flex::on_ready() {
        scene::NanControl::on_ready();
        relayout();
    }

    Wrap::Wrap(LayoutAxis axis): axis_(axis) {}

    auto Wrap::create(LayoutAxis axis) -> std::shared_ptr<Wrap> {
        return std::make_shared<Wrap>(axis);
    }

    auto Wrap::add(std::shared_ptr<scene::NanControl> child) -> Wrap& {
        return add(std::move(child), std::nullopt);
    }

    auto Wrap::add(
        std::shared_ptr<scene::NanControl> child,
        std::optional<LayoutAlignment> cross_alignment
    ) -> Wrap& {
        if (!child) {
            throw std::runtime_error("Wrap::add: child is null");
        }
        if (cross_alignment == LayoutAlignment::space_between) {
            throw std::invalid_argument("Wrap child alignment cannot be space_between");
        }
        if (cross_alignment.has_value()) {
            child_cross_alignments_.emplace_back(child, *cross_alignment);
        }
        add_child(std::move(child));
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Wrap::set_child_cross_alignment(
        scene::NanControl& child,
        std::optional<LayoutAlignment> alignment
    ) -> Wrap& {
        if (alignment == LayoutAlignment::space_between) {
            throw std::invalid_argument("Wrap child alignment cannot be space_between");
        }
        std::erase_if(child_cross_alignments_, [&child](const auto& entry) {
            const auto current = entry.first.lock();
            return current == nullptr || current.get() == &child;
        });
        if (alignment.has_value()) {
            child_cross_alignments_.emplace_back(
                std::static_pointer_cast<scene::NanControl>(child.shared_from_this()),
                *alignment
            );
        }
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Wrap::set_axis(LayoutAxis axis) -> Wrap& {
        axis_ = axis;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Wrap::set_gap(float gap) -> Wrap& {
        gap_ = gap;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Wrap::set_run_gap(float gap) -> Wrap& {
        run_gap_ = gap;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Wrap::set_main_alignment(LayoutAlignment alignment) -> Wrap& {
        main_alignment_ = alignment;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Wrap::set_cross_alignment(LayoutAlignment alignment) -> Wrap& {
        cross_alignment_ = alignment;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Wrap::set_run_alignment(LayoutAlignment alignment) -> Wrap& {
        run_alignment_ = alignment;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Wrap::axis() const -> LayoutAxis {
        return axis_;
    }

    auto Wrap::gap() const -> float {
        return gap_;
    }

    auto Wrap::run_gap() const -> float {
        return run_gap_;
    }

    auto Wrap::main_alignment() const -> LayoutAlignment {
        return main_alignment_;
    }

    auto Wrap::cross_alignment() const -> LayoutAlignment {
        return cross_alignment_;
    }

    auto Wrap::run_alignment() const -> LayoutAlignment {
        return run_alignment_;
    }

    void Wrap::relayout() {
        scene::NanControl::ProvisionalRelayoutScope provisional;
        (void)measure_layout(foundation::NanLayoutConstraints::loose());
        layout_to(foundation::NanRect::from_origin_size(position(), measured_size()));
    }

    auto Wrap::on_measure(foundation::NanLayoutConstraints constraints) -> foundation::NanSize {
        auto items = control_children(*this);
        const auto runs =
            collect_wrap_runs(items, constraints, axis_, gap_, child_cross_alignments_);
        float used_main = 0.0F;
        float used_cross = 0.0F;
        for (std::size_t i = 0; i < runs.size(); ++i) {
            used_main = std::max(used_main, static_cast<float>(runs[i].main));
            if (i > 0) {
                used_cross += run_gap_;
            }
            used_cross += runs[i].cross;
        }
        return constraints.constrain(size_from_extents(used_main, used_cross, axis_));
    }

    auto Wrap::on_layout() -> void {
        auto items = control_children(*this);
        auto runs = collect_wrap_runs(
            items,
            foundation::NanLayoutConstraints::tight(size()),
            axis_,
            gap_,
            child_cross_alignments_
        );
        const float available_main = main_extent(size(), axis_);
        const float available_cross = cross_extent(size(), axis_);
        float used_cross = 0.0F;
        for (std::size_t i = 0; i < runs.size(); ++i) {
            if (i > 0) {
                used_cross += run_gap_;
            }
            used_cross += runs[i].cross;
        }
        if (run_alignment_ == LayoutAlignment::stretch && !runs.empty()) {
            const float extra =
                std::max(0.0F, available_cross - used_cross) / static_cast<float>(runs.size());
            for (auto& run: runs) {
                run.cross += extra;
            }
            used_cross = available_cross;
        }

        const auto effective_run_gap =
            distributed_gap(run_alignment_, run_gap_, available_cross, used_cross, runs.size());
        float run_pos = alignment_offset(run_alignment_, available_cross, used_cross);
        for (const auto& run: runs) {
            const auto effective_gap = distributed_gap(
                main_alignment_,
                gap_,
                available_main,
                run.main,
                run.children.size()
            );
            double child_pos = alignment_offset(main_alignment_, available_main, run.main);
            for (const auto& item: run.children) {
                const auto& child = item.control;
                const auto child_size = child->measured_size();
                const auto child_main = main_extent(child_size, axis_);
                const auto alignment = item.cross_alignment.value_or(cross_alignment_);
                const auto child_cross =
                    cross_target_extent(*child, axis_, alignment, run.cross, child_size);
                const auto child_cross_pos =
                    run_pos + alignment_offset(alignment, run.cross, child_cross);
                child->layout_to(
                    rect_from_extents(child_pos, child_cross_pos, child_main, child_cross, axis_)
                );
                child_pos += child_main + effective_gap;
            }
            run_pos += run.cross + effective_run_gap;
        }
    }

    void Wrap::on_ready() {
        scene::NanControl::on_ready();
        relayout();
    }

    auto Column::create() -> std::shared_ptr<Column> {
        return std::make_shared<Column>();
    }

    auto Column::add(std::shared_ptr<scene::NanControl> child) -> Column& {
        if (!child) {
            throw std::runtime_error("Column::add: child is null");
        }
        add_child(std::move(child));
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Column::set_gap(float gap) -> Column& {
        gap_ = gap;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Column::set_main_alignment(LayoutAlignment alignment) -> Column& {
        main_alignment_ = alignment;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Column::set_cross_alignment(LayoutAlignment alignment) -> Column& {
        cross_alignment_ = alignment;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Column::gap() const -> float {
        return gap_;
    }

    auto Column::main_alignment() const -> LayoutAlignment {
        return main_alignment_;
    }

    auto Column::cross_alignment() const -> LayoutAlignment {
        return cross_alignment_;
    }

    auto Column::child_axis_assignment(const scene::NanControl& child, const bool horizontal) const
        -> scene::ChildAxisAssignment {
        return linear_child_axis_assignment(
            *this,
            child,
            LayoutAxis::vertical,
            cross_alignment_,
            horizontal
        );
    }

    void Column::relayout() {
        scene::NanControl::ProvisionalRelayoutScope provisional;
        (void)measure_layout(foundation::NanLayoutConstraints::loose());
        layout_to(foundation::NanRect::from_origin_size(position(), measured_size()));
    }

    auto Column::on_measure(foundation::NanLayoutConstraints constraints) -> foundation::NanSize {
        auto items = control_children(*this);
        return measure_linear_container(
            items,
            LayoutAxis::vertical,
            constraints,
            gap_,
            cross_alignment_
        );
    }

    auto Column::on_layout() -> void {
        auto items = control_children(*this);
        layout_linear_items(
            items,
            LayoutAxis::vertical,
            gap_,
            main_alignment_,
            cross_alignment_,
            size()
        );
    }

    void Column::on_ready() {
        scene::NanControl::on_ready();
        relayout();
    }

    auto Row::create() -> std::shared_ptr<Row> {
        return std::make_shared<Row>();
    }

    auto Row::add(std::shared_ptr<scene::NanControl> child) -> Row& {
        if (!child) {
            throw std::runtime_error("Row::add: child is null");
        }
        add_child(std::move(child));
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Row::set_gap(float gap) -> Row& {
        gap_ = gap;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Row::set_main_alignment(LayoutAlignment alignment) -> Row& {
        main_alignment_ = alignment;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Row::set_cross_alignment(LayoutAlignment alignment) -> Row& {
        cross_alignment_ = alignment;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Row::gap() const -> float {
        return gap_;
    }

    auto Row::main_alignment() const -> LayoutAlignment {
        return main_alignment_;
    }

    auto Row::cross_alignment() const -> LayoutAlignment {
        return cross_alignment_;
    }

    auto Row::child_axis_assignment(const scene::NanControl& child, const bool horizontal) const
        -> scene::ChildAxisAssignment {
        return linear_child_axis_assignment(
            *this,
            child,
            LayoutAxis::horizontal,
            cross_alignment_,
            horizontal
        );
    }

    void Row::relayout() {
        scene::NanControl::ProvisionalRelayoutScope provisional;
        (void)measure_layout(foundation::NanLayoutConstraints::loose());
        layout_to(foundation::NanRect::from_origin_size(position(), measured_size()));
    }

    auto Row::on_measure(foundation::NanLayoutConstraints constraints) -> foundation::NanSize {
        auto items = control_children(*this);
        return measure_linear_container(
            items,
            LayoutAxis::horizontal,
            constraints,
            gap_,
            cross_alignment_
        );
    }

    auto Row::on_layout() -> void {
        auto items = control_children(*this);
        layout_linear_items(
            items,
            LayoutAxis::horizontal,
            gap_,
            main_alignment_,
            cross_alignment_,
            size()
        );
    }

    void Row::on_ready() {
        scene::NanControl::on_ready();
        relayout();
    }

    auto Stack::create() -> std::shared_ptr<Stack> {
        return std::make_shared<Stack>();
    }

    auto Stack::add(std::shared_ptr<scene::NanControl> child) -> Stack& {
        if (!child) {
            throw std::runtime_error("Stack::add: child is null");
        }
        add_child(std::move(child));
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto
    Stack::child_axis_assignment(const scene::NanControl& child, const bool /*horizontal*/) const
        -> scene::ChildAxisAssignment {
        return child.parent() == this ? scene::ChildAxisAssignment::pass_through
                                      : scene::ChildAxisAssignment::none;
    }

    void Stack::relayout() {
        scene::NanControl::ProvisionalRelayoutScope provisional;
        (void)measure_layout(foundation::NanLayoutConstraints::loose());
        layout_to(foundation::NanRect::from_origin_size(position(), measured_size()));
    }

    auto Stack::on_measure(foundation::NanLayoutConstraints constraints) -> foundation::NanSize {
        const bool tight_w = std::isfinite(constraints.max_width)
            && std::abs(constraints.min_width - constraints.max_width) <= foundation::nan_epsilon;
        const bool tight_h = std::isfinite(constraints.max_height)
            && std::abs(constraints.min_height - constraints.max_height) <= foundation::nan_epsilon;
        const foundation::NanLayoutConstraints item_limits {
            .min_width = tight_w ? constraints.min_width : 0.0F,
            .max_width = constraints.max_width,
            .min_height = tight_h ? constraints.min_height : 0.0F,
            .max_height = constraints.max_height,
        };
        float max_width = 0.0F;
        float max_height = 0.0F;
        for (std::size_t i = 0; i < child_count(); ++i) {
            auto* child = get_child(i) != nullptr ? get_child(i)->as_control() : nullptr;
            if (!child || !child->visible()) {
                continue;
            }
            const auto measured = child->measure_layout(item_limits);
            max_width = std::max(max_width, measured.get_width());
            max_height = std::max(max_height, measured.get_height());
        }
        return constraints.constrain(foundation::NanSize(max_width, max_height));
    }

    auto Stack::on_layout() -> void {
        for (std::size_t i = 0; i < child_count(); ++i) {
            auto* child = get_child(i) != nullptr ? get_child(i)->as_control() : nullptr;
            if (!child || !child->visible()) {
                continue;
            }
            const auto measured =
                child->measure_layout(foundation::NanLayoutConstraints::tight(size()));
            child->layout_to(
                foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), measured)
            );
        }
    }

    void Stack::on_ready() {
        scene::NanControl::on_ready();
        relayout();
    }

    Padding::Padding(foundation::NanInsets insets): insets_(insets) {}

    auto Padding::create(foundation::NanInsets insets) -> std::shared_ptr<Padding> {
        return std::make_shared<Padding>(insets);
    }

    auto Padding::set_child(std::shared_ptr<scene::NanControl> child) -> Padding& {
        if (!child) {
            throw std::runtime_error("Padding::set_child: child is null");
        }
        auto current = child_.lock();
        child_ = child;
        replace_child(current.get(), std::move(child));
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Padding::child() const -> scene::NanControl* {
        return child_.lock().get();
    }

    auto Padding::set_padding(foundation::NanInsets insets) -> Padding& {
        insets_ = insets;
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Padding::padding() const -> foundation::NanInsets {
        return insets_;
    }

    auto
    Padding::child_axis_assignment(const scene::NanControl& target, const bool /*horizontal*/) const
        -> scene::ChildAxisAssignment {
        return child_.lock().get() == &target ? scene::ChildAxisAssignment::pass_through
                                              : scene::ChildAxisAssignment::none;
    }

    void Padding::relayout() {
        scene::NanControl::ProvisionalRelayoutScope provisional;
        (void)measure_layout(foundation::NanLayoutConstraints::loose());
        layout_to(foundation::NanRect::from_origin_size(position(), measured_size()));
    }

    auto Padding::on_measure(foundation::NanLayoutConstraints constraints) -> foundation::NanSize {
        auto child = layout_child(*this, child_);
        if (!child) {
            return constraints.constrain(
                foundation::NanSize(insets_.horizontal_sum(), insets_.vertical_sum())
            );
        }

        const auto measured = child->measure_layout(constraints.deflated(insets_));
        return constraints.constrain(
            foundation::NanSize(
                measured.get_width() + insets_.horizontal_sum(),
                measured.get_height() + insets_.vertical_sum()
            )
        );
    }

    auto Padding::on_layout() -> void {
        auto child = layout_child(*this, child_);
        if (!child) {
            return;
        }

        const auto content_width = std::max(0.0F, width() - insets_.horizontal_sum());
        const auto content_height = std::max(0.0F, height() - insets_.vertical_sum());
        const auto child_size = child->measured_size();
        child->layout_to(
            foundation::NanRect::from_xywh(
                insets_.get_left(),
                insets_.get_top(),
                std::min(child_size.get_width(), content_width),
                std::min(child_size.get_height(), content_height)
            )
        );
    }

    void Padding::on_ready() {
        scene::NanControl::on_ready();
        relayout();
    }

    auto Center::create() -> std::shared_ptr<Center> {
        return std::make_shared<Center>();
    }

    auto Center::set_child(std::shared_ptr<scene::NanControl> child) -> Center& {
        if (!child) {
            throw std::runtime_error("Center::set_child: child is null");
        }
        auto current = child_.lock();
        child_ = child;
        replace_child(current.get(), std::move(child));
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Center::child() const -> scene::NanControl* {
        return child_.lock().get();
    }

    void Center::relayout() {
        scene::NanControl::ProvisionalRelayoutScope provisional;
        (void)measure_layout(foundation::NanLayoutConstraints::loose());
        layout_to(foundation::NanRect::from_origin_size(position(), measured_size()));
    }

    auto Center::on_measure(foundation::NanLayoutConstraints constraints) -> foundation::NanSize {
        auto child = layout_child(*this, child_);
        if (!child) {
            return constraints.constrain(foundation::NanSize::zero());
        }

        const auto measured = child->measure_layout(child_constraints(constraints));
        return constraints.constrain(measured);
    }

    auto Center::on_layout() -> void {
        auto child = layout_child(*this, child_);
        if (!child) {
            return;
        }

        const auto child_size = child->measured_size();
        const auto child_width = std::min(child_size.get_width(), width());
        const auto child_height = std::min(child_size.get_height(), height());
        child->layout_to(
            foundation::NanRect::from_xywh(
                (width() - child_width) * 0.5F,
                (height() - child_height) * 0.5F,
                child_width,
                child_height
            )
        );
    }

    void Center::on_ready() {
        scene::NanControl::on_ready();
        relayout();
    }

    Expanded::Expanded(int flex): flex_(std::max(1, flex)) {}

    auto Expanded::create(int flex) -> std::shared_ptr<Expanded> {
        return std::make_shared<Expanded>(flex);
    }

    auto Expanded::set_child(std::shared_ptr<scene::NanControl> child) -> Expanded& {
        if (!child) {
            throw std::runtime_error("Expanded::set_child: child is null");
        }
        auto current = child_.lock();
        child_ = child;
        replace_child(current.get(), std::move(child));
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Expanded::child() const -> scene::NanControl* {
        return child_.lock().get();
    }

    auto Expanded::set_flex(int flex) -> Expanded& {
        flex_ = std::max(1, flex);
        mark_layout_dirty();
        relayout();
        return *this;
    }

    auto Expanded::flex() const -> int {
        return flex_;
    }

    auto Expanded::layout_flex_factor() const -> int {
        return flex_;
    }

    auto Expanded::
        child_axis_assignment(const scene::NanControl& target, const bool /*horizontal*/) const
        -> scene::ChildAxisAssignment {
        return child_.lock().get() == &target ? scene::ChildAxisAssignment::pass_through
                                              : scene::ChildAxisAssignment::none;
    }

    void Expanded::relayout() {
        scene::NanControl::ProvisionalRelayoutScope provisional;
        (void)measure_layout(foundation::NanLayoutConstraints::loose());
        layout_to(foundation::NanRect::from_origin_size(position(), measured_size()));
    }

    auto Expanded::on_measure(foundation::NanLayoutConstraints constraints) -> foundation::NanSize {
        const bool tight_w = std::isfinite(constraints.max_width)
            && std::abs(constraints.min_width - constraints.max_width) <= foundation::nan_epsilon;
        const bool tight_h = std::isfinite(constraints.max_height)
            && std::abs(constraints.min_height - constraints.max_height) <= foundation::nan_epsilon;
        if (tight_w && tight_h) {
            return constraints.constrain(
                foundation::NanSize(
                    std::max(0.0F, constraints.max_width),
                    std::max(0.0F, constraints.max_height)
                )
            );
        }
        auto child = layout_child(*this, child_);
        if (!child) {
            return constraints.constrain(foundation::NanSize::zero());
        }
        return constraints.constrain(child->measure_layout(constraints));
    }

    auto Expanded::on_layout() -> void {
        auto child = layout_child(*this, child_);
        if (!child) {
            return;
        }
        const auto measured =
            child->measure_layout(foundation::NanLayoutConstraints::tight(size()));
        child->layout_to(
            foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), measured)
        );
    }

    void Expanded::on_ready() {
        scene::NanControl::on_ready();
        relayout();
    }

    FlexItem::FlexItem(scene::LayoutFlexPolicy policy) {
        set_policy(policy);
    }

    auto FlexItem::create(scene::LayoutFlexPolicy policy) -> std::shared_ptr<FlexItem> {
        return std::make_shared<FlexItem>(policy);
    }

    auto FlexItem::set_child(std::shared_ptr<scene::NanControl> child) -> FlexItem& {
        if (!child) {
            throw std::runtime_error("FlexItem::set_child: child is null");
        }
        auto current = child_.lock();
        child_ = child;
        replace_child(current.get(), std::move(child));
        mark_layout_dirty();
        return *this;
    }

    auto FlexItem::child() const -> scene::NanControl* {
        return child_.lock().get();
    }

    auto FlexItem::set_policy(scene::LayoutFlexPolicy policy) -> FlexItem& {
        if ((policy.basis.has_value() && (!std::isfinite(*policy.basis) || *policy.basis < 0.0F))
            || !std::isfinite(policy.grow) || policy.grow < 0.0F || !std::isfinite(policy.shrink)
            || policy.shrink < 0.0F)
        {
            throw std::invalid_argument("FlexItem policy requires finite non-negative values");
        }
        policy.limits.min_width = std::max(0.0F, policy.limits.min_width);
        policy.limits.min_height = std::max(0.0F, policy.limits.min_height);
        policy.limits.max_width =
            std::max(policy.limits.min_width, effective_limit(policy.limits.max_width));
        policy.limits.max_height =
            std::max(policy.limits.min_height, effective_limit(policy.limits.max_height));
        policy_ = policy;
        mark_layout_dirty();
        return *this;
    }

    auto FlexItem::policy() const -> scene::LayoutFlexPolicy {
        return policy_;
    }
    auto FlexItem::layout_flex_policy() const -> scene::LayoutFlexPolicy {
        return policy_;
    }

    auto FlexItem::
        child_axis_assignment(const scene::NanControl& target, const bool /*horizontal*/) const
        -> scene::ChildAxisAssignment {
        return child_.lock().get() == &target ? scene::ChildAxisAssignment::pass_through
                                              : scene::ChildAxisAssignment::none;
    }

    auto FlexItem::on_measure(foundation::NanLayoutConstraints constraints) -> foundation::NanSize {
        auto child = layout_child(*this, child_);
        return child ? child->measure_layout(constraints)
                     : constraints.constrain(foundation::NanSize {});
    }

    auto FlexItem::on_layout() -> void {
        auto child = layout_child(*this, child_);
        if (!child) {
            return;
        }
        const auto measured =
            child->measure_layout(foundation::NanLayoutConstraints::tight(size()));
        child->layout_to(
            foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), measured)
        );
    }

} // namespace nandina::widget
