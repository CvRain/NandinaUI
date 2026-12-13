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
        std::vector<std::uint64_t> active_ids;
        active_ids.reserve(tracks_.size());
        for (const auto& track: tracks_) {
            active_ids.push_back(track.id);
        }
        for (const auto track_id: active_ids) {
            const auto found = std::ranges::find(tracks_, track_id, &Track::id);
            if (found == tracks_.end()) {
                continue;
            }
            const auto owner = found->owner.lock();
            auto* node = owner != nullptr ? owner->as_node2d() : nullptr;
            const auto group_pins = found->group ? found->group->lock_participants()
                                                 : std::vector<std::shared_ptr<NanNode>> {};
            const bool group_invalid = found->group && !found->group->participants_alive_in(tree_);
            if (node == nullptr || node->get_tree() != tree_ || group_invalid) {
                auto track = std::move(*found);
                tracks_.erase(found);
                if (owner != nullptr || !group_pins.empty()) {
                    track.finish();
                }
                continue;
            }

            // Copy tick/dirty_flags out before invoking: callbacks can cancel tracks or append
            // new tracks (reallocating tracks_), which would invalidate references into tracks_.
            const auto tick = found->tick;
            const auto dirty_flags = found->dirty_flags;
            const auto result = tick(dt);
            const auto after = std::ranges::find(tracks_, track_id, &Track::id);
            if (after == tracks_.end()) {
                continue;
            }
            if (result.changed) {
                node->mark_dirty(dirty_flags);
            }
            if (!result.active) {
                tracks_.erase(after);
            }
        }
    }

    void AnimationHost::cancel_owner(const NanNode& owner) {
        // Detach all matching tracks before finish callbacks can re-enter cancellation.
        const auto keep_alive = owner.weak_from_this().lock();
        std::vector<Track> pending;
        std::erase_if(tracks_, [&](Track& track) {
            const auto current = track.owner.lock();
            if (current.get() == &owner || (track.group && track.group->involves(owner))) {
                pending.push_back(std::move(track));
                return true;
            }
            return current == nullptr;
        });
        for (const auto& track: pending) {
            const auto primary = track.owner.lock();
            const auto group_pins = track.group ? track.group->lock_participants()
                                                : std::vector<std::shared_ptr<NanNode>> {};
            if (primary != nullptr || !group_pins.empty()) {
                track.finish();
            }
        }
    }

    void AnimationHost::clear() {
        // Detach the batch before finish callbacks can cancel their own owner.
        auto pending = std::exchange(tracks_, {});
        for (const auto& track: pending) {
            const auto owner = track.owner.lock();
            const auto group_pins = track.group ? track.group->lock_participants()
                                                : std::vector<std::shared_ptr<NanNode>> {};
            auto* node = owner != nullptr ? owner->as_node2d() : nullptr;
            if (node == nullptr && group_pins.empty()) {
                continue;
            }
            track.finish();
            if (node != nullptr) {
                node->mark_dirty(track.dirty_flags);
            }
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
        group.bind_hosted(keep_alive);
        const auto participants = group.lock_participants();
        const auto conflicts = group.identities();
        for (const auto* identity: conflicts) {
            cancel_conflicting(identity);
        }
        if (!group.participants_alive_in(tree_) || reduced_motion()) {
            group.finish();
            return;
        }
        // Start ready clips now so an all-zero-duration parallel group is complete
        // at submission, while delayed/sequential groups retain frame scheduling.
        group.advance(0.0F);
        if (!group.participants_alive_in(tree_) || reduced_motion()) {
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
            shared
        );
    }

    void AnimationHost::upsert(
        std::weak_ptr<NanNode> owner,
        const void* identity,
        std::function<TickResult(float)> tick,
        std::function<void()> finish,
        const DirtyFlags dirty_flags,
        std::shared_ptr<AnimationGroup> group
    ) {
        const auto existing =
            std::ranges::find(tracks_, identity, [](const Track& track) { return track.identity; });
        if (existing != tracks_.end()) {
            existing->id = next_track_id_++;
            existing->owner = std::move(owner);
            existing->tick = std::move(tick);
            existing->finish = std::move(finish);
            existing->dirty_flags |= dirty_flags;
            existing->group = std::move(group);
            return;
        }
        tracks_.push_back(
            Track {
                .id = next_track_id_++,
                .owner = std::move(owner),
                .identity = identity,
                .tick = std::move(tick),
                .finish = std::move(finish),
                .dirty_flags = dirty_flags,
                .group = std::move(group),
            }
        );
    }

    void AnimationHost::cancel_property(const void* identity) noexcept {
        std::erase_if(tracks_, [identity](const Track& track) {
            return track.identity == identity;
        });
    }

    void AnimationHost::cancel_conflicting(const void* identity) noexcept {
        // Detach all matching tracks before finish callbacks can re-enter cancellation.
        // Ordinary retargeting keeps its current value; group tracks finish with owner pinned.
        std::vector<Track> pending;
        std::erase_if(tracks_, [&](Track& track) {
            if (track.identity == identity || (track.group && track.group->targets(identity))) {
                pending.push_back(std::move(track));
                return true;
            }
            return false;
        });
        for (const auto& track: pending) {
            if (track.identity != identity) {
                const auto keep_alive = track.owner.lock();
                const auto group_pins = track.group ? track.group->lock_participants()
                                                    : std::vector<std::shared_ptr<NanNode>> {};
                if (keep_alive != nullptr || !group_pins.empty()) {
                    track.finish();
                }
            }
        }
    }

    auto AnimationHost::reduced_motion() const noexcept -> bool {
        const auto* manager = tree_->theme_manager();
        return manager != nullptr && manager->reduced_motion();
    }
} // namespace nandina::scene
