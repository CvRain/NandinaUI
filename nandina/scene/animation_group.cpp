//
// scene/animation_group - parallel / sequential / stagger composition implementation.
//

#include "animation_group.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace nandina::scene
{
    auto AnimationGroup::parallel(std::vector<Clip> clips) -> AnimationGroup {
        for (auto& clip: clips) {
            clip.ready = [](float) { return true; };
        }
        return AnimationGroup(std::move(clips));
    }

    auto AnimationGroup::sequential(std::vector<Clip> clips) -> AnimationGroup {
        if (clips.empty()) {
            return AnimationGroup {};
        }
        clips.front().ready = [](float) { return true; };
        for (std::size_t i = 1; i < clips.size(); ++i) {
            const Clip* previous = &clips[i - 1];
            clips[i].ready = [previous](float) {
                return previous->started && !previous->animating();
            };
        }
        return AnimationGroup(std::move(clips));
    }

    auto AnimationGroup::stagger(std::vector<Clip> clips, const float interval) -> AnimationGroup {
        if (!std::isfinite(interval) || interval < 0.0F) {
            throw std::invalid_argument(
                "animation stagger interval must be finite and non-negative"
            );
        }
        float delay = 0.0F;
        for (auto& clip: clips) {
            const float at = delay;
            clip.ready = [at](const float elapsed) { return elapsed >= at; };
            delay += interval;
        }
        return AnimationGroup(std::move(clips));
    }

    void AnimationGroup::validate_owner(const NanNode2D& owner) const {
        std::vector<const void*> identities;
        for (const auto& clip: clips_) {
            if (clip.owner == nullptr) {
                throw std::invalid_argument("animation clip owner must not be null");
            }
            // The host already holds the submitting node. Other owners must still be
            // alive in the same tree before any borrowed property can be touched.
            if (clip.owner != &owner) {
                const auto participant = clip.owner_ref.lock();
                if (!participant || participant.get() != clip.owner
                    || participant->get_tree() != owner.get_tree())
                {
                    throw std::invalid_argument(
                        "animation clip owner must belong to the host tree"
                    );
                }
            }
            else if (!clip.owner_ref.expired()) {
                if (const auto self = clip.owner_ref.lock(); self.get() != &owner) {
                    throw std::invalid_argument("animation clip owner reference mismatch");
                }
            }
            if (clip.identity == nullptr || !clip.ready || !clip.start || !clip.tick
                || !clip.animating || !clip.finish)
            {
                throw std::invalid_argument(
                    "animation clips require a property identity and valid callbacks"
                );
            }
            if (std::ranges::find(identities, clip.identity) != identities.end()) {
                throw std::invalid_argument("animation group cannot repeat a property");
            }
            identities.push_back(clip.identity);
        }
    }

    void AnimationGroup::bind_hosted(const std::shared_ptr<NanNode>& primary) {
        hosted_ = true;
        for (auto& clip: clips_) {
            if (clip.owner == primary.get() && clip.owner_ref.expired()) {
                clip.owner_ref = primary;
            }
        }
    }

    auto AnimationGroup::lock_participants() const -> std::vector<std::shared_ptr<NanNode>> {
        std::vector<std::shared_ptr<NanNode>> locked;
        locked.reserve(clips_.size());
        for (const auto& clip: clips_) {
            if (auto participant = clip.owner_ref.lock()) {
                locked.push_back(std::move(participant));
            }
        }
        return locked;
    }

    auto AnimationGroup::participants_alive_in(const NanSceneTree* tree) const -> bool {
        if (tree == nullptr) {
            return false;
        }
        for (const auto& clip: clips_) {
            const auto participant = clip.owner_ref.lock();
            if (!participant || participant.get() != clip.owner || participant->get_tree() != tree)
            {
                return false;
            }
        }
        return true;
    }

    auto AnimationGroup::involves(const NanNode& node) const -> bool {
        return std::ranges::any_of(clips_, [this, &node](const Clip& clip) {
            if (hosted_) {
                const auto participant = clip.owner_ref.lock();
                return participant != nullptr && participant.get() == &node;
            }
            return clip.owner == &node;
        });
    }

    auto AnimationGroup::targets(const void* identity) const -> bool {
        return std::ranges::any_of(clips_, [identity](const Clip& clip) {
            return clip.identity == identity;
        });
    }

    void AnimationGroup::advance(const float dt) {
        if (finished_ || !std::isfinite(dt) || dt < 0.0F) {
            return;
        }
        const auto pinned =
            hosted_ ? lock_participants() : std::vector<std::shared_ptr<NanNode>> {};
        elapsed_ += dt;
        for (auto& clip: clips_) {
            if (hosted_) {
                const auto live = clip.owner_ref.lock();
                if (!live) {
                    continue;
                }
            }
            if (!clip.started && clip.ready(elapsed_)) {
                // Mark started before invoking start() so reentrant finish() cannot double-start.
                clip.started = true;
                clip.start();
                if (finished_) {
                    return;
                }
                clip.owner->mark_dirty(clip.dirty);
            }
        }
        for (auto& clip: clips_) {
            if (!clip.started) {
                continue;
            }
            if (hosted_) {
                const auto live = clip.owner_ref.lock();
                if (!live) {
                    continue;
                }
            }
            const bool changed = clip.tick(dt);
            if (finished_) {
                return;
            }
            if (changed) {
                clip.owner->mark_dirty(clip.dirty);
            }
        }
    }

    void AnimationGroup::finish() {
        if (finished_) {
            return;
        }
        finished_ = true;
        const auto pinned =
            hosted_ ? lock_participants() : std::vector<std::shared_ptr<NanNode>> {};
        for (auto& clip: clips_) {
            if (hosted_) {
                const auto live = clip.owner_ref.lock();
                if (!live) {
                    continue;
                }
            }
            if (!clip.started) {
                clip.started = true;
                clip.start();
            }
            clip.finish();
            clip.owner->mark_dirty(clip.dirty);
        }
    }

    auto AnimationGroup::finished() const -> bool {
        if (finished_) {
            return true;
        }
        for (const auto& clip: clips_) {
            if (hosted_) {
                const auto live = clip.owner_ref.lock();
                if (!live) {
                    continue;
                }
            }
            if (!clip.started) {
                return false;
            }
            if (clip.animating()) {
                return false;
            }
        }
        return true;
    }

    auto AnimationGroup::identities() const -> std::vector<const void*> {
        std::vector<const void*> result;
        result.reserve(clips_.size());
        for (const auto& clip: clips_) {
            if (clip.identity != nullptr) {
                result.push_back(clip.identity);
            }
        }
        return result;
    }
} // namespace nandina::scene
