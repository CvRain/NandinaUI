//
// widget/radio_group - shared mutual-exclusion state for RadioButton members.
//

#include "radio_group.hpp"

#include "radio_button.hpp"

#include <algorithm>
#include <cstddef>

namespace nandina::widget
{
    auto RadioGroup::create() -> std::shared_ptr<RadioGroup> {
        return std::make_shared<RadioGroup>();
    }

    void RadioGroup::register_radio(RadioButton* radio) {
        if (radio == nullptr || radio->group().get() != this
            || std::ranges::find(members_, radio) != members_.end())
        {
            return;
        }
        members_.push_back(radio);
        sync_collection();
        sync_focus();
    }

    void RadioGroup::unregister_radio(RadioButton* radio) {
        if (radio == selected_) {
            selected_ = nullptr;
        }
        if (std::erase(members_, radio) == 0) {
            return;
        }
        radio->collection_ = {};
        radio->mark_semantics_dirty();
        sync_collection();
        sync_focus();
    }

    void RadioGroup::select(RadioButton* radio) {
        if (radio == nullptr || radio == selected_ || radio->disabled() || index_of(radio) < 0) {
            return;
        }
        auto* previous = selected_;
        selected_ = radio;
        if (previous != nullptr) {
            previous->set_checked(false);
        }
        radio->set_checked(true);
        selection_changed_.emit(selected_index());
    }

    auto RadioGroup::selected() const -> RadioButton* {
        return selected_;
    }

    auto RadioGroup::selected_index() const -> int {
        return index_of(selected_);
    }

    auto RadioGroup::move_focus(RadioButton* from, const int direction) -> bool {
        if (members_.empty() || direction == 0) {
            return false;
        }
        const int current = index_of(from);
        if (current < 0) {
            return false;
        }
        // 成员的 disabled 状态可在注册后动态变化，每次漫游前按实时状态同步过滤条件。
        sync_focus();
        focus_.set_movement(RovingMovement::focus_and_selection);
        // RadioGroup 不限定排列轴：横向/纵向布局都接受上下左右键，保持迁移前语义。
        focus_.set_orientation(RovingOrientation::both);
        focus_.set_active_index(current);
        // 方向语义由共享设施统一（step 沿配置轴走一步），这里只负责把索引映射回成员
        // 并按 Intent 的两个独立决定落地：选中跟随 + 控件焦点移动。
        return apply_intent(focus_.step(direction));
    }

    auto RadioGroup::handle_key(RadioButton* from, const scene::KeyEvent& event) -> bool {
        if (members_.empty()) {
            return false;
        }
        const int current = index_of(from);
        if (current < 0) {
            return false;
        }
        sync_focus();
        focus_.set_movement(RovingMovement::focus_and_selection);
        focus_.set_orientation(RovingOrientation::both);
        focus_.set_active_index(current);
        // handle_key 统一处理方向键与 Home/End/PageUp/PageDown；非导航键返回空 Intent，
        // 由 Pressable 继续处理（Enter / Space / Tab / Escape 等不属于漫游设施）。
        return apply_intent(focus_.handle_key(event));
    }

    auto RadioGroup::apply_intent(const std::optional<RovingFocus::Intent>& intent) -> bool {
        if (!intent.has_value() || intent->index < 0
            || static_cast<std::size_t>(intent->index) >= members_.size())
        {
            return false;
        }
        auto* target = members_[static_cast<std::size_t>(intent->index)];
        if (target == nullptr || target->disabled()) {
            return false;
        }
        // `select()` emits `selection_changed_`, whose subscribers may disable or destroy `target`.
        const auto target_guard = target->weak_from_this().lock();
        if (intent->selection_follows_focus) {
            select(target);
        }
        if (intent->move_widget_focus && index_of(target) >= 0 && !target->disabled()) {
            target->request_focus();
        }
        return true;
    }

    auto RadioGroup::selection_changed() const -> const reactive::Event<int>& {
        return selection_changed_;
    }

    void RadioGroup::sync_collection() {
        for (std::size_t i = 0; i < members_.size(); ++i) {
            auto* member = members_[i];
            member->collection_ = semantics::CollectionInfo::from_index(i, members_.size());
            member->mark_semantics_dirty();
        }
    }

    void RadioGroup::sync_focus() {
        focus_.sync(members_.size(), [this](const std::size_t index) -> bool {
            const auto* member = members_[index];
            return member != nullptr && !member->disabled();
        });
    }

    auto RadioGroup::index_of(const RadioButton* radio) const -> int {
        for (std::size_t i = 0; i < members_.size(); ++i) {
            if (members_[i] == radio) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
} // namespace nandina::widget
