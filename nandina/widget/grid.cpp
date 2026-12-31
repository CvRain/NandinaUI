//
// widget/grid — grid layout container implementation.
//

#include "grid.hpp"

#include "../scene/scene_tree.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <variant>
#include <vector>

namespace nandina::widget
{
    namespace
    {
        [[nodiscard]] auto collect_controls(scene::NanNode& parent)
            -> std::vector<std::shared_ptr<scene::NanControl>> {
            std::vector<std::shared_ptr<scene::NanControl>> result;
            result.reserve(parent.child_count());
            for (std::size_t i = 0; i < parent.child_count(); ++i) {
                auto* node = parent.get_child(i);
                auto* control = node != nullptr ? node->as_control() : nullptr;
                if (control != nullptr && control->visible()) {
                    result.push_back(
                        std::static_pointer_cast<scene::NanControl>(node->shared_from_this())
                    );
                }
            }
            return result;
        }

        [[nodiscard]] auto effective_limit(const float value) -> float {
            return std::isfinite(value) && value >= 0.0F ? value
                                                         : std::numeric_limits<float>::infinity();
        }

        [[nodiscard]] auto cell_constraints(
            const scene::NanControl& child,
            float min_width,
            float max_width,
            float max_height
        ) -> foundation::NanLayoutConstraints {
            auto limits = child.layout_flex_policy().limits;
            const float safe_max_w = effective_limit(max_width);
            const float safe_max_h = effective_limit(max_height);
            limits.max_width = std::min(safe_max_w, effective_limit(limits.max_width));
            limits.min_width =
                std::min(limits.max_width, std::max(0.0F, std::max(min_width, limits.min_width)));
            limits.max_height = std::min(safe_max_h, effective_limit(limits.max_height));
            limits.min_height = std::min(std::max(0.0F, limits.min_height), limits.max_height);
            return limits;
        }

        [[nodiscard]] auto alignment_offset(LayoutAlignment alignment, float available, float used)
            -> float {
            const auto remaining = std::max(0.0F, available - used);
            switch (alignment) {
                case LayoutAlignment::center:
                    return remaining * 0.5F;
                case LayoutAlignment::end:
                    return remaining;
                case LayoutAlignment::stretch:
                case LayoutAlignment::start:
                case LayoutAlignment::space_between:
                default:
                    return 0.0F;
            }
        }
    } // namespace

    Grid::Grid(const int columns): columns_(std::max(1, columns)) {}

    auto Grid::create(const int columns) -> std::shared_ptr<Grid> {
        return std::make_shared<Grid>(columns);
    }

    auto Grid::add(std::shared_ptr<scene::NanControl> child) -> Grid& {
        NanControl::add_child(std::move(child));
        mark_layout_dirty();
        return *this;
    }

    auto Grid::set_columns(const int columns) -> Grid& {
        columns_ = std::max(1, columns);
        mark_layout_dirty();
        return *this;
    }

    auto Grid::set_column_gap(const float gap) -> Grid& {
        column_gap_ = std::max(0.0F, gap);
        mark_layout_dirty();
        return *this;
    }

    auto Grid::set_row_gap(const float gap) -> Grid& {
        row_gap_ = std::max(0.0F, gap);
        mark_layout_dirty();
        return *this;
    }

    auto Grid::set_gap(const float gap) -> Grid& {
        return set_gap(gap, gap);
    }

    auto Grid::set_gap(const float column_gap, const float row_gap) -> Grid& {
        column_gap_ = std::max(0.0F, column_gap);
        row_gap_ = std::max(0.0F, row_gap);
        mark_layout_dirty();
        return *this;
    }

    auto Grid::set_cross_alignment(const LayoutAlignment alignment) -> Grid& {
        cross_alignment_ = alignment;
        mark_layout_dirty();
        return *this;
    }

    auto Grid::columns() const -> int {
        return columns_;
    }

    auto Grid::column_gap() const -> float {
        return column_gap_;
    }

    auto Grid::row_gap() const -> float {
        return row_gap_;
    }

    auto Grid::cross_alignment() const -> LayoutAlignment {
        return cross_alignment_;
    }

    void Grid::relayout() {
        mark_layout_dirty();
        if (!is_inside_tree()) {
            return;
        }
        // 只重排自己，绝不能把**自己的尺寸当成 viewport** 去重排整棵树。
        //
        // `layout_root(size())` 会把窗口的 viewport 覆盖成这个 grid 的尺寸：整棵树的
        // 内容根会被"紧贴"到这个假 viewport 上，于是常驻外壳（标题行、工具栏、导航栏）
        // 连同整个列一起塌缩到 grid 那么宽，而它们内部的子节点仍按自然宽度摆放 ——
        // 父子尺寸互相矛盾。更糟的是它每帧都与窗口真正的 `layout_root(窗口尺寸)`
        // 来回打架，尺寸永远不收敛；`on_frame` 阶段做的断言正好看到塌缩后的那一帧。
        // 这就是 playground 菜单页绘制断言失败的根因（该页是唯一使用 Grid 的页面）。
        // 容器自查表见 Column / Row / Flex / Padding：它们都只重排自身。
        scene::NanControl::ProvisionalRelayoutScope provisional;
        (void)measure_layout(foundation::NanLayoutConstraints::loose());
        layout_to(foundation::NanRect::from_origin_size(position(), measured_size()));
    }

    auto Grid::on_measure(const foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        last_measure_max_height_ = effective_limit(constraints.max_height);
        const auto children = collect_controls(*this);
        if (children.empty()) {
            return constraints.constrain(foundation::NanSize::zero());
        }

        const int total_children = static_cast<int>(children.size());
        const int row_count = (total_children + columns_ - 1) / columns_; // ceil division

        // Total gap space
        const float total_column_gap = column_gap_ * static_cast<float>(std::max(0, columns_ - 1));
        const float total_row_gap = row_gap_ * static_cast<float>(std::max(0, row_count - 1));

        // Discover the common track width before asking for width-dependent heights.
        const float count = static_cast<float>(columns_);
        float total_width = constraints.max_width;
        if (constraints.min_width != constraints.max_width) {
            const float cell_limit =
                std::max(0.0F, constraints.max_width - total_column_gap) / count;
            float widest = 0.0F;
            for (const auto& child: children) {
                const auto measured = child->measure_layout_with_basis(
                    cell_constraints(*child, 0.0F, cell_limit, last_measure_max_height_),
                    foundation::NanSize(cell_limit, last_measure_max_height_)
                );
                widest = std::max(widest, measured.get_width());
            }
            total_width = std::clamp(
                total_column_gap + widest * count,
                constraints.min_width,
                constraints.max_width
            );
        }
        const float cell_width = std::max(0.0F, total_width - total_column_gap) / count;
        std::vector<float> row_heights(static_cast<std::size_t>(row_count), 0.0F);
        for (int i = 0; i < total_children; ++i) {
            const auto& child = children[static_cast<std::size_t>(i)];
            const auto measured = child->measure_layout_with_basis(
                cell_constraints(*child, cell_width, cell_width, last_measure_max_height_),
                foundation::NanSize(cell_width, last_measure_max_height_)
            );
            auto& height = row_heights[static_cast<std::size_t>(i / columns_)];
            height = std::max(height, measured.get_height());
        }
        float total_height = total_row_gap;
        for (const auto h: row_heights) {
            total_height += h;
        }

        return constraints.constrain(foundation::NanSize(total_width, total_height));
    }

    auto Grid::on_layout() -> void {
        const auto children = collect_controls(*this);
        if (children.empty() || columns_ <= 0) {
            return;
        }

        const auto container_size = size();
        const int total_children = static_cast<int>(children.size());
        const int row_count = (total_children + columns_ - 1) / columns_;

        const float total_column_gap = column_gap_ * static_cast<float>(std::max(0, columns_ - 1));

        const float available_width = std::max(0.0F, container_size.get_width() - total_column_gap);
        const float cell_width = available_width / static_cast<float>(columns_);

        // Measure to get row heights
        const float height_basis = last_measure_max_height_;
        const foundation::NanSize cell_basis(cell_width, height_basis);
        std::vector<float> row_heights(static_cast<std::size_t>(row_count), 0.0F);
        for (int i = 0; i < total_children; ++i) {
            const int row = i / columns_;
            auto& child = children[static_cast<std::size_t>(i)];
            // Keep the measure pass height bound: a content-sized grid may be
            // shorter than the basis used for its children's percentages.
            const auto limits = cell_constraints(*child, cell_width, cell_width, height_basis);
            const auto measured = child->measure_layout_with_basis(limits, cell_basis);
            row_heights[static_cast<std::size_t>(row)] =
                std::max(row_heights[static_cast<std::size_t>(row)], measured.get_height());
        }

        // Layout each child
        float y = 0.0F;
        for (int row = 0; row < row_count; ++row) {
            const float row_height = row_heights[static_cast<std::size_t>(row)];
            float x = 0.0F;
            const int cols_in_row = std::min(columns_, total_children - row * columns_);

            for (int col = 0; col < cols_in_row; ++col) {
                const int idx = row * columns_ + col;
                auto& child = children[static_cast<std::size_t>(idx)];

                auto measured = child->measured_size();
                const auto& height_spec = child->size_spec().height;
                if (cross_alignment_ == LayoutAlignment::stretch
                    && !std::holds_alternative<scene::LogicalLength>(height_spec)
                    && !std::holds_alternative<scene::PercentLength>(height_spec))
                {
                    auto limits = cell_constraints(*child, cell_width, cell_width, height_basis);
                    limits.min_height = std::min(row_height, limits.max_height);
                    measured = child->measure_layout_with_basis(limits, cell_basis);
                }

                const float child_y =
                    alignment_offset(cross_alignment_, row_height, measured.get_height());

                child->layout_to(
                    foundation::NanRect::from_xywh(
                        x,
                        y + child_y,
                        measured.get_width(),
                        measured.get_height()
                    )
                );
                x += cell_width + column_gap_;
            }
            y += row_height + row_gap_;
        }
    }

    void Grid::on_ready() {
        scene::NanControl::on_ready();
        relayout();
    }

} // namespace nandina::widget
