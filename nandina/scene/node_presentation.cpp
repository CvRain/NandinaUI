#include "node_presentation.hpp"

#include "node2d.hpp"
#include "property_endpoint.hpp"

#include <algorithm>
#include <utility>

namespace nandina::scene
{
    struct NodePresentation::Impl {
        explicit Impl(NanNode2D& owner):
            opacity(owner, 1.0F, DirtyFlags::paint),
            translate(
                owner,
                foundation::NanPoint(0.0F, 0.0F),
                DirtyFlags::paint | DirtyFlags::transform
            ),
            scale(
                owner,
                foundation::NanPoint(1.0F, 1.0F),
                DirtyFlags::paint | DirtyFlags::transform
            ) {}

        PropertyEndpoint<float> opacity;
        PropertyEndpoint<foundation::NanPoint> translate;
        PropertyEndpoint<foundation::NanPoint> scale;
    };

    NodePresentation::NodePresentation(NanNode2D& owner): impl_(std::make_unique<Impl>(owner)) {}
    NodePresentation::~NodePresentation() = default;

    NodePresentation::OpacityProperty::OpacityProperty(NodePresentation& presentation) noexcept:
        presentation_(&presentation) {}

    void NodePresentation::OpacityProperty::set(const float opacity) {
        presentation_->impl_->opacity.set(visual::validated_target(visual::opacity_t {}, opacity));
    }

    void NodePresentation::OpacityProperty::set_behavior(motion::Behavior<float> behavior) {
        presentation_->impl_->opacity.set_behavior(std::move(behavior));
    }

    void NodePresentation::OpacityProperty::set_spring(motion::SpringSpec spec) {
        presentation_->impl_->opacity.set_spring(std::move(spec));
    }

    void NodePresentation::OpacityProperty::clear_spring() {
        presentation_->impl_->opacity.clear_spring();
    }

    auto
    NodePresentation::OpacityProperty::clip(const float opacity, motion::Behavior<float> behavior)
        -> AnimationClip {
        return presentation_->impl_->opacity.clip(
            visual::validated_target(visual::opacity_t {}, opacity),
            std::move(behavior)
        );
    }

    auto NodePresentation::OpacityProperty::clip(float opacity, motion::SpringSpec spec)
        -> AnimationClip {
        return presentation_->impl_->opacity.clip(
            visual::validated_target(visual::opacity_t {}, opacity),
            spec
        );
    }

    auto NodePresentation::OpacityProperty::keyframe_clip(motion::AnimatedProperty<float> timeline)
        -> AnimationClip {
        return presentation_->impl_->opacity.keyframe_clip(std::move(timeline));
    }

    auto NodePresentation::OpacityProperty::value() const noexcept -> const float* {
        return presentation_->impl_->opacity.value();
    }

    auto NodePresentation::OpacityProperty::target() const noexcept -> const float* {
        return presentation_->impl_->opacity.target();
    }

    NodePresentation::TranslateProperty::TranslateProperty(NodePresentation& presentation) noexcept:
        presentation_(&presentation) {}

    void NodePresentation::TranslateProperty::set(foundation::NanPoint translate) {
        presentation_->impl_->translate.set(
            visual::validated_target(visual::translate_t {}, translate)
        );
    }

    void NodePresentation::TranslateProperty::set_behavior(
        motion::Behavior<foundation::NanPoint> behavior
    ) {
        presentation_->impl_->translate.set_behavior(std::move(behavior));
    }

    auto NodePresentation::TranslateProperty::clip(
        foundation::NanPoint translate,
        motion::Behavior<foundation::NanPoint> behavior
    ) -> AnimationClip {
        return presentation_->impl_->translate.clip(
            visual::validated_target(visual::translate_t {}, translate),
            std::move(behavior)
        );
    }

    auto NodePresentation::TranslateProperty::keyframe_clip(
        motion::AnimatedProperty<foundation::NanPoint> timeline
    ) -> AnimationClip {
        return presentation_->impl_->translate.keyframe_clip(std::move(timeline));
    }

    auto NodePresentation::TranslateProperty::value() const noexcept
        -> const foundation::NanPoint* {
        return presentation_->impl_->translate.value();
    }

    auto NodePresentation::TranslateProperty::target() const noexcept
        -> const foundation::NanPoint* {
        return presentation_->impl_->translate.target();
    }

    NodePresentation::ScaleProperty::ScaleProperty(NodePresentation& presentation) noexcept:
        presentation_(&presentation) {}

    void NodePresentation::ScaleProperty::set(foundation::NanPoint scale) {
        presentation_->impl_->scale.set(visual::validated_target(visual::scale_t {}, scale));
    }

    void
    NodePresentation::ScaleProperty::set_behavior(motion::Behavior<foundation::NanPoint> behavior) {
        presentation_->impl_->scale.set_behavior(std::move(behavior));
    }

    auto NodePresentation::ScaleProperty::clip(
        foundation::NanPoint scale,
        motion::Behavior<foundation::NanPoint> behavior
    ) -> AnimationClip {
        return presentation_->impl_->scale.clip(
            visual::validated_target(visual::scale_t {}, scale),
            std::move(behavior)
        );
    }

    auto NodePresentation::ScaleProperty::keyframe_clip(
        motion::AnimatedProperty<foundation::NanPoint> timeline
    ) -> AnimationClip {
        return presentation_->impl_->scale.keyframe_clip(std::move(timeline));
    }

    auto NodePresentation::ScaleProperty::value() const noexcept -> const foundation::NanPoint* {
        return presentation_->impl_->scale.value();
    }

    auto NodePresentation::ScaleProperty::target() const noexcept -> const foundation::NanPoint* {
        return presentation_->impl_->scale.target();
    }

    auto NodePresentation::property(visual::opacity_t) noexcept -> OpacityProperty {
        return OpacityProperty(*this);
    }

    auto NodePresentation::property(visual::translate_t) noexcept -> TranslateProperty {
        return TranslateProperty(*this);
    }

    auto NodePresentation::property(visual::scale_t) noexcept -> ScaleProperty {
        return ScaleProperty(*this);
    }

    auto NodePresentation::opacity() const noexcept -> float {
        // 呈现边界钳制：弹簧的中间值可以过冲到 [0,1] 之外，物理状态保持不钳制。
        return std::clamp(*impl_->opacity.value(), 0.0F, 1.0F);
    }

    auto NodePresentation::translate() const noexcept -> foundation::NanPoint {
        return *impl_->translate.value();
    }

    auto NodePresentation::scale() const noexcept -> foundation::NanPoint {
        return *impl_->scale.value();
    }
} // namespace nandina::scene
