//
// scene/animation_host - scene-owned scheduler for active animated properties.
//

#include "animation_host.hpp"
#include "scene_tree.hpp"

#include <algorithm>
#include <cmath>

namespace nandina::scene
{
    AnimationHost::AnimationHost(NanSceneTree& tree) noexcept: tree_(&tree) {}

    void AnimationHost::advance(const float dt) {
        if (reduced_motion()) {
            clear();
            return;
        }
        if (!std::isfinite(dt) || dt <= 0.0F) {
            return;
        }
        for (std::size_t index = 0; index < tracks_.size();) {
            const auto owner = tracks_[index].owner.lock();
            auto* node = owner != nullptr ? owner->as_node2d() : nullptr;
            if (node == nullptr || node->get_tree() != tree_) {
                auto track = std::move(tracks_[index]);
                tracks_.erase(tracks_.begin() + static_cast<std::ptrdiff_t>(index));
                if (owner != nullptr) {
                    track.finish();
                }
                continue;
            }

            // A clip can remove its owner and cancel this track during tick.
            const auto identity = tracks_[index].identity;
            const auto result = tracks_[index].tick(dt);
            if (index >= tracks_.size() || tracks_[index].identity != identity) {
                continue;
            }
            if (result.changed) {
                node->mark_dirty(tracks_[index].dirty_flags);
            }
            if (result.active) {
                ++index;
            }
            else {
                tracks_.erase(tracks_.begin() + static_cast<std::ptrdiff_t>(index));
            }
        }
    }

    void AnimationHost::cancel_owner(const NanNode& owner) {
        // Detach all matching tracks before finish callbacks can re-enter cancellation.
        const auto keep_alive = owner.weak_from_this().lock();
        std::vector<std::function<void()>> pending;
        std::erase_if(tracks_, [&](const Track& track) {
            const auto current = track.owner.lock();
            if (current.get() == &owner) {
                pending.push_back(track.finish);
                return true;
            }
            return current == nullptr;
        });
        for (const auto& finish: pending) {
            finish();
        }
    }

    void AnimationHost::clear() {
        // Detach the batch before finish callbacks can cancel their own owner.
        auto pending = std::exchange(tracks_, {});
        for (const auto& track: pending) {
            const auto owner = track.owner.lock();
            auto* node = owner != nullptr ? owner->as_node2d() : nullptr;
            if (node == nullptr) {
                continue;
            }
            track.finish();
            node->mark_dirty(track.dirty_flags);
        }
    }

    auto AnimationHost::active_count() const noexcept -> std::size_t {
        return tracks_.size();
    }

    void AnimationHost::run(NanNode2D& owner, AnimationGroup group) {
        if (owner.get_tree() != tree_) {
            throw std::invalid_argument("animation owner must belong to the host scene tree");
        }
        auto keep_alive = owner.weak_from_this().lock();
        if (!keep_alive) {
            throw std::logic_error("animation owner must be managed by shared_ptr");
        }
        group.validate_owner(owner);
        const auto conflicts = group.identities();
        for (const auto* identity: conflicts) {
            cancel_conflicting(identity);
        }
        if (reduced_motion()) {
            group.finish();
            return;
        }
        // Start ready clips now so an all-zero-duration parallel group is complete
        // at submission, while delayed/sequential groups retain frame scheduling.
        group.advance(0.0F);
        if (owner.get_tree() != tree_ || reduced_motion()) {
            group.finish();
            return;
        }
        if (group.finished()) {
            return;
        }
        auto shared = std::make_shared<AnimationGroup>(std::move(group));
        upsert(
            keep_alive,
            static_cast<const void*>(shared.get()),
            [shared](const float dt) {
                const auto active = shared;
                active->advance(dt);
                return TickResult {
                    .changed = false,
                    .active = !active->finished(),
                };
            },
            [shared] { shared->finish(); },
            DirtyFlags::none,
            conflicts
        );
    }

    void AnimationHost::upsert(
        std::weak_ptr<NanNode> owner,
        const void* identity,
        std::function<TickResult(float)> tick,
        std::function<void()> finish,
        const DirtyFlags dirty_flags,
        std::vector<const void*> conflicts
    ) {
        const auto existing =
            std::ranges::find(tracks_, identity, [](const Track& track) { return track.identity; });
        if (existing != tracks_.end()) {
            existing->owner = std::move(owner);
            existing->tick = std::move(tick);
            existing->finish = std::move(finish);
            existing->dirty_flags |= dirty_flags;
            existing->conflicts = std::move(conflicts);
            return;
        }
        tracks_.push_back(
            Track {
                .owner = std::move(owner),
                .identity = identity,
                .tick = std::move(tick),
                .finish = std::move(finish),
                .dirty_flags = dirty_flags,
                .conflicts = std::move(conflicts),
            }
        );
    }

    void AnimationHost::cancel_property(const void* identity) noexcept {
        std::erase_if(tracks_, [identity](const Track& track) {
            return track.identity == identity;
        });
    }

    void AnimationHost::cancel_conflicting(const void* identity) noexcept {
        const auto found = std::ranges::find_if(tracks_, [identity](const Track& track) {
            return track.identity == identity || std::ranges::contains(track.conflicts, identity);
        });
        if (found == tracks_.end()) {
            return;
        }
        // Remove the sole scheduler before finish can re-enter owner cancellation.
        // Ordinary retargeting keeps its current value.
        auto track = std::move(*found);
        tracks_.erase(found);
        if (track.identity != identity) {
            track.finish();
        }
    }

    auto AnimationHost::reduced_motion() const noexcept -> bool {
        const auto* manager = tree_->theme_manager();
        return manager != nullptr && manager->reduced_motion();
    }
} // namespace nandina::scene
