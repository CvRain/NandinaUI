//
// widget/radio_group - shared mutual-exclusion state for RadioButton members.
//

#include "radio_group.hpp"

#include "radio_button.hpp"

#include "../scene/input_event.hpp"
#include "../scene/scene_tree.hpp"

#include <algorithm>
#include <cstddef>
#include <string>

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
        if (radio->checked()) {
            if (selected_ == nullptr) {
                selected_ = radio;
            }
            else if (selected_ != radio) {
                radio->apply_checked(false);
            }
        }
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
        const auto self_group = weak_from_this().lock();
        const auto target_guard = radio->weak_from_this().lock();
        auto* previous = selected_;
        selected_ = radio;
        if (previous != nullptr) {
            previous->apply_checked(false);
        }
        radio->apply_checked(true);
        selection_changed_.emit(selected_index());
    }

    void RadioGroup::sync_checked(RadioButton* radio, const bool checked) {
        if (radio == nullptr || index_of(radio) < 0) {
            return;
        }
        if (checked) {
            if (selected_ != nullptr && selected_ != radio) {
                selected_->apply_checked(false);
            }
            selected_ = radio;
            radio->apply_checked(true);
            return;
        }
        radio->apply_checked(false);
        if (selected_ == radio) {
            selected_ = nullptr;
        }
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
        focus_.set_active_index(current);
        // handle_key 统一处理方向键与 Home/End/PageUp/PageDown；非导航键返回空 Intent，
        // 由 Pressable 继续处理（Enter / Space / Tab / Escape 等不属于漫游设施）。
        return apply_intent(focus_.handle_key(event));
    }

    auto RadioGroup::handle_text(RadioButton* from, const scene::TextInputEvent& event) -> bool {
        if (members_.empty()) {
            return false;
        }
        const int current = index_of(from);
        if (current < 0) {
            return false;
        }
        sync_focus();
        focus_.set_active_index(current);
        return apply_intent(focus_.handle_text(event));
    }

    auto RadioGroup::handle_text(const std::string_view text) -> bool {
        if (members_.empty() || text.empty()) {
            return false;
        }
        sync_focus();
        int current = -1;
        for (std::size_t i = 0; i < members_.size(); ++i) {
            if (members_[i] != nullptr && members_[i]->focused()) {
                current = static_cast<int>(i);
                break;
            }
        }
        if (current < 0 && selected_ != nullptr) {
            current = index_of(selected_);
        }
        // 未聚焦且未选中时把起点设为末位，使 RovingFocus 的 (start + 1) % size 从索引 0 开始查找。
        if (current < 0) {
            current = static_cast<int>(members_.size()) - 1;
        }
        focus_.set_active_index(current);
        const scene::TextInputEvent event {std::string(text)};
        return apply_intent(focus_.handle_text(event));
    }

    void RadioGroup::advance_time(const float dt) {
        focus_.advance_time(dt);
    }

    void RadioGroup::on_member_focus_leave(const RadioButton* leaving) {
        const auto* tree = leaving != nullptr ? leaving->get_tree() : nullptr;
        const auto* next_focus = tree != nullptr ? tree->focused_node() : nullptr;
        for (const auto* member: members_) {
            if (member != nullptr && member == next_focus) {
                return;
            }
        }
        focus_.reset_typeahead();
    }

    auto RadioGroup::typeahead_buffer() const -> std::string_view {
        return focus_.typeahead_buffer();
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
        // `select()` emits `selection_changed_`, whose subscribers may disable or destroy `target`
        // or drop the last external reference to this group.
        const auto self_group = weak_from_this().lock();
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
        focus_.set_movement(RovingMovement::focus_and_selection);
        focus_.set_orientation(RovingOrientation::both);
        focus_.sync(
            members_.size(),
            [this](const std::size_t index) -> bool {
                const auto* member = members_[index];
                return member != nullptr && !member->disabled();
            },
            [this](const std::size_t index) -> std::string_view {
                const auto* member = members_[index];
                return member != nullptr ? member->label() : std::string_view {};
            }
        );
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
