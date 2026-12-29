//
// Created by cvrain on 2026/7/3.
//
// scene/control — Control-like 布局节点 (Node2D 之上的 size / 矩形语义)
//
// NanControl 在 NanNode2D 的 transform 之上引入「尺寸」概念: 一个以局部原点为
// 左上角、大小为 size 的矩形 [0,0,w,h]。它提供:
//   - 矩形命中测试 (contains_point 覆写为 [0,w]x[0,h] 判定);
//   - world_bounds (局部矩形四角变换到世界取 AABB, 供 hit-test 粗判);
//   - 可选背景色绘制 (on_draw 填充 local_rect)。
//
// 这一层是纯 scene 语义, **不依赖 reactive / raylib**, 保持内核独立。
// 数据驱动 (signal → 属性) 由 widget 层的 NanReactiveControl 在其之上完成。
//
// 坐标约定: 局部原点 = 控件左上角 (对齐 Qt/GTK/前端的 box 习惯), 与 CardNode
// 早期「中心原点」不同 —— Control 采用左上角, 便于后续 anchor / padding 布局。
//

#ifndef NANDINA_EXPERIMENT_CONTROL_HPP
#define NANDINA_EXPERIMENT_CONTROL_HPP

#include "../foundation/geometry.hpp"
#include "../foundation/layout_constraints.hpp"
#include "../foundation/nandina_color.hpp"
#include "anchors.hpp"
#include "frame_scheduler.hpp"
#include "node2d.hpp"

#include <optional>
#include <variant>

namespace nandina::scene
{

    enum class ControlOverflow {
        visible,
        clip,
    };

    /// 滚动条可见性策略（`ScrollView` / `ListView` / `DataTable` / `TreeView` / `TextArea` 共用）。
    enum class ScrollbarVisibility : std::uint8_t {
        /// 内容超出视口时按交互自动显隐（默认：空闲时渐隐至主题 `idle_opacity`，悬停/滚动时淡入）。
        automatic,
        /// 始终绘制轨道与滑块（不受空闲自动隐藏影响）。
        always,
        /// 始终隐藏滚动条，仍保留滚轮与键盘滚动。
        hidden,
    };

    /// 滚轮滚动物理策略（`ScrollView` / `ListView` / `DataTable` / `TreeView` / `TextArea` 共用）。
    enum class ScrollBehavior : std::uint8_t {
        /// 跟随主题默认策略（默认主题为丝滑阻尼滚动，开启 `reduced_motion` 时自动退化为 `stepped`）。
        automatic,
        /// 步进模式：每次滚轮输入立即到位，无缓动惯性。
        stepped,
        /// 丝滑惯性模式：滚轮输入累加到目标偏移并以帧率无关的指数阻尼平滑追随；
        /// 开启系统 `reduced_motion` 时自动退化为 `stepped`。
        smooth,
    };

    struct LayoutFlexPolicy {
        std::optional<float> basis;
        float grow = 0.0F;
        float shrink = 0.0F;
        foundation::NanLayoutConstraints limits {};
    };

    /// 父容器在布局阶段是否会独立于子项测量结果为其指派对应轴的确定尺寸。
    enum class ChildAxisAssignment {
        none, ///< 父容器直接使用子项自身测量的轴向尺寸。
        pass_through, ///< 单子项包装容器（如 Padding/Card/Expanded）；沿父链继续判定。
        assigned, ///< 父容器会在分配/排列阶段赋予有限紧尺寸（如 flex 主轴、Stack、交叉轴 stretch）。
    };

    /// 组件尺寸的类型化表达。普通数字使用逻辑 UI 单位，百分比相对于父布局在
    /// 对应轴提供的有限上界；fill 与 flex 不同，它请求整个可用约束而不是分配余量。
    struct ContentLength {
        auto operator==(const ContentLength&) const -> bool = default;
    };

    struct FillLength {
        auto operator==(const FillLength&) const -> bool = default;
    };

    struct LogicalLength {
        float value = 0.0F;
        auto operator==(const LogicalLength&) const -> bool = default;
    };

    struct PercentLength {
        float value = 0.0F;
        auto operator==(const PercentLength&) const -> bool = default;
    };

    inline constexpr ContentLength content {};
    inline constexpr FillLength fill {};

    [[nodiscard]] auto percent(float value) -> PercentLength;

    using LayoutLength = std::variant<ContentLength, LogicalLength, PercentLength, FillLength>;

    [[nodiscard]] auto resolve_layout_length(const LayoutLength& length, float available)
        -> std::optional<float>;

    struct ControlSizeSpec {
        LayoutLength width = content;
        LayoutLength height = content;
        /// min/max 与 width/height 同属类型化长度：百分比相对父布局对应轴的有限上界解析。
        std::optional<LayoutLength> min_width;
        std::optional<LayoutLength> max_width;
        std::optional<LayoutLength> min_height;
        std::optional<LayoutLength> max_height;
        std::optional<float> aspect_ratio;
    };

    /// 带尺寸的 2D 控件基类。局部矩形为 [0,0,size.w,size.h] (原点左上角)。
    class NanControl: public NanNode2D {
        friend class AnchorCanvas;

    public:
        NanControl() = default;
        explicit NanControl(const foundation::NanSize& size);

        // ---- size ----

        [[nodiscard]] auto size() const -> foundation::NanSize;
        auto set_size(foundation::NanSize size) -> void;

        [[nodiscard]] auto width() const -> float;
        [[nodiscard]] auto height() const -> float;

        auto set_width(float width) -> NanControl&;
        auto set_width(PercentLength width) -> NanControl&;
        auto set_width(FillLength width) -> NanControl&;
        auto set_width(ContentLength width) -> NanControl&;
        auto set_height(float height) -> NanControl&;
        auto set_height(PercentLength height) -> NanControl&;
        auto set_height(FillLength height) -> NanControl&;
        auto set_height(ContentLength height) -> NanControl&;
        auto set_min_width(float width) -> NanControl&;
        auto set_min_width(PercentLength width) -> NanControl&;
        auto set_max_width(float width) -> NanControl&;
        auto set_max_width(PercentLength width) -> NanControl&;
        auto set_min_height(float height) -> NanControl&;
        auto set_min_height(PercentLength height) -> NanControl&;
        auto set_max_height(float height) -> NanControl&;
        auto set_max_height(PercentLength height) -> NanControl&;
        auto set_aspect_ratio(float ratio) -> NanControl&;
        auto clear_aspect_ratio() -> NanControl&;
        [[nodiscard]] auto size_spec() const -> const ControlSizeSpec&;

        auto set_anchors(AnchorSpec spec) -> NanControl&;
        [[nodiscard]] auto anchors() const -> const AnchorSpec&;
        [[nodiscard]] virtual auto is_anchor_canvas() const -> bool {
            return false;
        }
        /// Checks the prospective parent before attach/reparent, without mutating either tree.
        void validate_anchor_parent(const NanNode& prospective_parent) const;

        /// 局部空间矩形 [0,0,w,h]。
        [[nodiscard]] auto local_rect() const -> foundation::NanRect;

        // ---- layout protocol ----

        [[nodiscard]] auto measured_size() const -> foundation::NanSize;
        [[nodiscard]] auto last_layout_constraints() const -> foundation::NanLayoutConstraints;
        [[nodiscard]] auto layout_dirty() const -> bool;
        auto mark_layout_dirty() -> void;
        auto clear_layout_dirty() -> void;
        [[nodiscard]] virtual auto layout_flex_factor() const -> int;
        [[nodiscard]] virtual auto layout_flex_policy() const -> LayoutFlexPolicy;
        [[nodiscard]] virtual auto
        child_axis_assignment(const NanControl& child, bool horizontal) const
            -> ChildAxisAssignment;

        /// RAII scope marking eager container mutation/ready `relayout()` passes outside a real
        /// `NanSceneTree::layout_root()` or caller-invoked `measure_layout` / `layout_to`.
        class ProvisionalRelayoutScope {
        public:
            ProvisionalRelayoutScope() noexcept;
            ~ProvisionalRelayoutScope() noexcept;
            ProvisionalRelayoutScope(const ProvisionalRelayoutScope&) = delete;
            auto operator=(const ProvisionalRelayoutScope&) -> ProvisionalRelayoutScope& = delete;
        };
        [[nodiscard]] static auto provisional_relayout_active() noexcept -> bool;

        [[nodiscard]] auto measure_layout(foundation::NanLayoutConstraints constraints)
            -> foundation::NanSize;
        [[nodiscard]] auto measure_layout_with_basis(
            foundation::NanLayoutConstraints constraints,
            foundation::NanSize percentage_basis
        ) -> foundation::NanSize;
        auto layout_to(foundation::NanRect rect) -> void;

        // ---- background (可选) ----

        /// 设置背景填充色; 未设置时 on_draw 不绘制背景 (透明容器)。
        auto set_background(foundation::NanColor color) -> void;
        auto clear_background() -> void;

        [[nodiscard]] auto background() const -> const std::optional<foundation::NanColor>&;

        auto set_overflow(ControlOverflow overflow) -> void;
        [[nodiscard]] auto overflow() const -> ControlOverflow;

        // ---- overrides ----

        /// 矩形命中: 局部点落在 [0,w]x[0,h] 内。
        [[nodiscard]] auto contains_point(foundation::NanPoint local_point) const -> bool override;

        /// 世界空间 AABB: 局部矩形四角变换取包围盒 (旋转时为 AABB)。
        [[nodiscard]] auto global_bounds() const -> foundation::NanRect override;

        /// 默认绘制: 若设置了背景色, 填充世界空间矩形 (乘继承 opacity)。
        auto on_draw(render::DrawContext& ctx) -> void override;

        [[nodiscard]] auto as_control() -> NanControl* override {
            return this;
        }
        [[nodiscard]] auto as_control() const -> const NanControl* override {
            return this;
        }

    protected:
        [[nodiscard]] virtual auto on_measure(foundation::NanLayoutConstraints constraints)
            -> foundation::NanSize;
        virtual auto on_layout() -> void;

        [[nodiscard]] auto _push_child_clip(render::DrawContext& ctx)
            -> render::ClipStack::Guard override;

    private:
        foundation::NanSize size_ {};
        foundation::NanSize measured_size_ {};
        foundation::NanLayoutConstraints last_layout_constraints_ {};
        std::optional<foundation::NanColor> background_;
        ControlOverflow overflow_ = ControlOverflow::visible;
        ControlSizeSpec size_spec_;
        std::unique_ptr<AnchorSpec> anchors_;
    };

} // namespace nandina::scene

#endif // NANDINA_EXPERIMENT_CONTROL_HPP
