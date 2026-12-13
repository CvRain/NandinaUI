//
// widget/radio_group - shared mutual-exclusion state for RadioButton members.
//
// A plain coordinating object (not a node): it tracks member registration order,
// enforces single selection, and drives arrow-key roving focus. Radios own the
// group via shared_ptr, so the group lives exactly as long as its members.
//

#ifndef NANDINA_EXPERIMENT_WIDGET_RADIO_GROUP_HPP
#define NANDINA_EXPERIMENT_WIDGET_RADIO_GROUP_HPP

#include "../reactive/event.hpp"
#include "roving_focus.hpp"

#include <memory>
#include <optional>
#include <vector>

namespace nandina::scene
{
    class KeyEvent;
} // namespace nandina::scene

namespace nandina::widget
{
    class RadioButton;

    class RadioGroup {
    public:
        RadioGroup() = default;

        [[nodiscard]] static auto create() -> std::shared_ptr<RadioGroup>;

        /// 由 RadioButton 自动维护。仅接受 group() 指向本组的注册，切换组请用 set_group()。
        void register_radio(RadioButton* radio);
        void unregister_radio(RadioButton* radio);

        /// 互斥选择：取消上一选中项，选中 `radio`（已选中则为 no-op）。
        void select(RadioButton* radio);
        [[nodiscard]] auto selected() const -> RadioButton*;
        /// 当前选中索引（-1 表示无选中）。
        [[nodiscard]] auto selected_index() const -> int;

        /// 方向键漫游：从 `from` 移动 focus+selection（direction -1 上一个 / +1 下一个，循环）。
        /// 内部走共享的 RovingFocus（focus_and_selection 模式），语义与迁移前一致。
        [[nodiscard]] auto move_focus(RadioButton* from, int direction) -> bool;

        /// 键盘导航入口：把方向键 / Home / End / PageUp / PageDown 交给共享漫游设施，
        /// 按 focus_and_selection 模式落地。RadioButton::on_input 转发真实按键。
        [[nodiscard]] auto handle_key(RadioButton* from, const scene::KeyEvent& event) -> bool;

        /// 选中索引变化事件（用户或程序触发）。
        [[nodiscard]] auto selection_changed() const -> const reactive::Event<int>&;

    private:
        [[nodiscard]] auto index_of(const RadioButton* radio) const -> int;
        void sync_focus();
        void sync_collection();
        /// 把 RovingFocus 的 Intent 映射回成员：选中跟随 + 控件焦点移动（含重入守卫）。
        [[nodiscard]] auto apply_intent(const std::optional<RovingFocus::Intent>& intent) -> bool;

        std::vector<RadioButton*> members_;
        // 组内漫游由共享设施负责：注册顺序即视觉顺序，索引 ↔ 控件由本类映射。
        RovingFocus focus_;
        RadioButton* selected_ = nullptr;
        reactive::Event<int> selection_changed_;
    };
} // namespace nandina::widget

#endif // NANDINA_EXPERIMENT_WIDGET_RADIO_GROUP_HPP
