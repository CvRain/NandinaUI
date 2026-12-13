//
// scene/property_endpoint - scene-aware endpoint for an optional animated value.
//

#ifndef NANDINA_SCENE_PROPERTY_ENDPOINT_HPP
#define NANDINA_SCENE_PROPERTY_ENDPOINT_HPP

#include "../foundation/motion/animated_property.hpp"
#include "../foundation/motion/behavior.hpp"
#include "../foundation/motion/spring.hpp"
#include "animation_group.hpp"
#include "animation_host.hpp"
#include "scene_tree.hpp"

#include <concepts>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace nandina::scene
{
    template<typename T>
        requires std::copyable<T> && std::equality_comparable<T>
    class PropertyEndpoint {
    public:
        PropertyEndpoint(NanNode2D& owner, const DirtyFlags dirty_flags) noexcept:
            owner_(&owner),
            dirty_flags_(dirty_flags) {}

        PropertyEndpoint(NanNode2D& owner, T initial, const DirtyFlags dirty_flags):
            owner_(&owner),
            dirty_flags_(dirty_flags),
            property_(std::move(initial)) {}

        void set(T target) {
            if (!property_) {
                property_.emplace(std::move(target));
                install_behavior();
                owner_->mark_dirty(dirty_flags_);
                return;
            }

            if (auto* tree = owner_->get_tree(); tree != nullptr) {
                tree->animation_host()
                    .set_target(*owner_, *property_, std::move(target), dirty_flags_);
                return;
            }

            const T previous = property_->value();
            property_->set_target(std::move(target));
            property_->finish();
            if (!(previous == property_->value())) {
                owner_->mark_dirty(dirty_flags_);
            }
        }

        void set_behavior(motion::Behavior<T> behavior) {
            cancel_conflicts();
            behavior_ = std::move(behavior);
            if constexpr (std::is_floating_point_v<T>) {
                spring_.reset();
            }
            if (!property_) {
                return;
            }
            const T previous = property_->value();
            property_->set_behavior(*behavior_);
            reconcile(previous);
        }

        void clear_behavior() {
            cancel_conflicts();
            behavior_.reset();
            if (!property_) {
                return;
            }
            const T previous = property_->value();
            property_->clear_behavior();
            reconcile(previous);
        }

        /// 为浮点类型安装弹簧行为（与 Behavior 互斥）。非浮点类型不可调用。
        void set_spring(motion::SpringSpec spec)
            requires std::is_floating_point_v<T>
        {
            cancel_conflicts();
            spring_ = std::move(spec);
            behavior_.reset();
            if (!property_) {
                return;
            }
            const T previous = property_->value();
            property_->set_spring(*spring_);
            reconcile(previous);
        }

        void clear_spring()
            requires std::is_floating_point_v<T>
        {
            cancel_conflicts();
            spring_.reset();
            if (!property_) {
                return;
            }
            const T previous = property_->value();
            property_->clear_spring();
            reconcile(previous);
        }

        /// Borrows this endpoint and its value until playback completes. Creating
        /// a clip has no side effects; starting it adopts its persistent policy.
        [[nodiscard]] auto clip(T target, motion::Behavior<T> policy) -> AnimationClip {
            if (!property_) {
                throw std::logic_error("cannot create an animation clip without a value");
            }
            auto result = AnimationGroup::clip(
                *owner_,
                *property_,
                std::move(target),
                std::move(policy),
                dirty_flags_
            );
            result.start = [this, start = std::move(result.start)] {
                // The group is the sole scheduler. Record the policy for future writes.
                start();
                behavior_ = property_->behavior();
                spring_ = property_->spring();
            };
            return result;
        }

        template<typename U = T>
            requires std::floating_point<U>
        [[nodiscard]] auto clip(T target, motion::SpringSpec spec) -> AnimationClip {
            if (!property_) {
                throw std::logic_error("cannot create an animation clip without a value");
            }
            auto result = AnimationGroup::clip(*owner_, *property_, target, spec, dirty_flags_);
            result.start = [this, start = std::move(result.start)] {
                start();
                behavior_ = property_->behavior();
                spring_ = property_->spring();
            };
            return result;
        }

        /// Keyframes are a one-shot timeline. Leave the endpoint at its final value.
        [[nodiscard]] auto keyframe_clip(std::vector<motion::Keyframe<T>> frames) -> AnimationClip {
            if (!property_) {
                throw std::logic_error("keyframe clip requires a value");
            }
            motion::AnimatedProperty<T> timeline;
            timeline.set_keyframes(std::move(frames));
            return AnimationGroup::property_clip(
                *owner_,
                *property_,
                dirty_flags_,
                [this, timeline = std::move(timeline)]() mutable {
                    behavior_.reset();
                    spring_.reset();
                    *property_ = std::move(timeline);
                }
            );
        }

        void clear() {
            if (!property_) {
                return;
            }
            cancel_conflicts();
            property_->clear_behavior();
            if constexpr (std::is_floating_point_v<T>) {
                property_->clear_spring();
            }
            if (auto* tree = owner_->get_tree(); tree != nullptr) {
                tree->animation_host()
                    .set_target(*owner_, *property_, property_->target(), dirty_flags_);
            }
            property_.reset();
            owner_->mark_dirty(dirty_flags_);
        }

        [[nodiscard]] auto has_value() const noexcept -> bool {
            return property_.has_value();
        }

        [[nodiscard]] auto value() const noexcept -> const T* {
            return property_ ? std::addressof(property_->value()) : nullptr;
        }

        [[nodiscard]] auto target() const noexcept -> const T* {
            return property_ ? std::addressof(property_->target()) : nullptr;
        }

        [[nodiscard]] auto behavior() const noexcept -> const std::optional<motion::Behavior<T>>& {
            return behavior_;
        }

        [[nodiscard]] auto spring() const noexcept -> std::optional<motion::SpringSpec> {
            return spring_;
        }

    private:
        void cancel_conflicts() {
            if (property_) {
                if (auto* tree = owner_->get_tree(); tree != nullptr) {
                    tree->animation_host().cancel_conflicting(std::addressof(*property_));
                }
            }
        }

        void install_behavior() {
            if (behavior_) {
                property_->set_behavior(*behavior_);
            }
            if constexpr (std::is_floating_point_v<T>) {
                if (spring_) {
                    property_->set_spring(*spring_);
                }
            }
        }

        void reconcile(const T& previous) {
            if (auto* tree = owner_->get_tree(); tree != nullptr) {
                tree->animation_host()
                    .set_target(*owner_, *property_, property_->target(), dirty_flags_);
            }
            else if (property_->is_animating()) {
                property_->finish();
            }
            if (!(previous == property_->value())) {
                owner_->mark_dirty(dirty_flags_);
            }
        }

        NanNode2D* owner_;
        DirtyFlags dirty_flags_;
        std::optional<motion::AnimatedProperty<T>> property_;
        std::optional<motion::Behavior<T>> behavior_;
        std::optional<motion::SpringSpec> spring_;
    };
} // namespace nandina::scene

#endif // NANDINA_SCENE_PROPERTY_ENDPOINT_HPP
