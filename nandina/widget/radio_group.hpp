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
#include <string_view>
#include <vector>

namespace nandina::scene
{
    class KeyEvent;
    class TextInputEvent;
} // namespace nandina::scene

namespace nandina::widget
{
    class RadioButton;

    class RadioGroup: public std::enable_shared_from_this<RadioGroup> {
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

        /// 文本输入（typeahead）：按成员标签前缀移动焦点并同步选中，跳过禁用成员。
        /// RadioButton::on_input 转发真实文本输入。
        [[nodiscard]] auto handle_text(RadioButton* from, const scene::TextInputEvent& event)
            -> bool;

        /// 文本输入（typeahead）便捷入口：以当前聚焦或选中成员为起点按标签前缀匹配并同步选中。
        [[nodiscard]] auto handle_text(std::string_view text) -> bool;

        /// typeahead 缓冲超时推进（组不是节点，由持焦点的成员在 on_process 里代为转发）。
        void advance_time(float dt);

        /// 当前 typeahead 缓冲（委托给 RovingFocus；供测试与可访问性读取）。
        [[nodiscard]] auto typeahead_buffer() const -> std::string_view;

        /// 选中索引变化事件（用户或程序触发）。
        [[nodiscard]] auto selection_changed() const -> const reactive::Event<int>&;

    private:
        friend class RadioButton;

        [[nodiscard]] auto index_of(const RadioButton* radio) const -> int;
        void sync_checked(RadioButton* radio, bool checked);
        void on_member_focus_leave(const RadioButton* leaving);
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
