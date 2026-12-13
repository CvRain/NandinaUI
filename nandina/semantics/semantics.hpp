//
// semantics/semantics - platform-independent accessibility tree contract.
//

#ifndef NANDINA_EXPERIMENT_SEMANTICS_SEMANTICS_HPP
#define NANDINA_EXPERIMENT_SEMANTICS_SEMANTICS_HPP

#include "../foundation/geometry.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nandina::semantics
{

    using SemanticsId = std::uint64_t;

    enum class Role : std::uint8_t {
        none,
        generic,
        button,
        static_text,
        text_field,
        list,
        list_item,
        checkbox,
        slider,
        switch_control,
        progress_bar,
        radio,
        tab,
        tooltip,
        combobox,
        separator,
        dialog,
        /// 断言式的模态对话框（ARIA alertdialog）：要求用户做出响应，而不是"可以选择关掉"。
        /// 与 dialog 的区别不是外观，而是读屏的播报策略，因此是两个 role。
        alert_dialog,
        table,
        row,
        column_header,
        cell,
        /// Menu container (e.g. DropdownMenu / ContextMenu popup surface).
        menu,
        /// Action or submenu item inside a menu.
        menu_item,
        /// Checkable menu item inside a menu.
        menu_item_checkbox,
        /// Mutually exclusive radio item inside a menu.
        menu_item_radio,
        /// Hierarchical tree view container (per-row tree_item nodes follow in 3B-2).
        tree,
        /// Individual item node inside a tree view.
        tree_item,
        /// Container of tabs (reserved for multi-node Tabs composition).
        tab_list,
        /// Two-state pressable toggle button (distinct from Checkbox and Switch).
        toggle,
        /// Navigation landmark container (e.g. Breadcrumb, Pagination).
        navigation,
        /// Interactive navigation link (e.g. BreadcrumbLink).
        link,
        /// Inline status/alert banner role (role only; platform live-region announcements are
        /// separate from this enum).
        alert,
    };

    enum class Composition : std::uint8_t {
        automatic,
        expose,
        merge_descendants,
        hidden,
    };

    enum class Action : std::uint16_t {
        none = 0,
        activate = 1U << 0U,
        focus = 1U << 1U,
        set_value = 1U << 2U,
        increment = 1U << 3U,
        decrement = 1U << 4U,
    };

    [[nodiscard]] constexpr auto operator|(Action lhs, Action rhs) -> Action {
        return static_cast<Action>(
            static_cast<std::uint16_t>(lhs) | static_cast<std::uint16_t>(rhs)
        );
    }

    constexpr auto operator|=(Action& lhs, Action rhs) -> Action& {
        lhs = lhs | rhs;
        return lhs;
    }

    [[nodiscard]] constexpr auto supports(Action actions, Action action) -> bool {
        return (static_cast<std::uint16_t>(actions) & static_cast<std::uint16_t>(action)) != 0;
    }

    struct State {
        bool focusable = false;
        bool focused = false;
        bool disabled = false;
        bool read_only = false;
        bool invalid = false;
        std::optional<bool> checked;
        /// Checkbox mixed/indeterminate value; consumers should prefer this over checked.
        bool mixed = false;
        std::optional<bool> selected;
        /// Disclosure state; absent for controls without expandable content.
        std::optional<bool> expanded;
    };

    /// Membership of this node only. Merging descendants keeps the parent's collection.
    /// Each value outside the uint32_t range is reported as zero (unknown).
    struct CollectionInfo {
        /// One-based hierarchical level, or zero for a flat collection.
        std::uint32_t level = 0;
        /// One-based position among siblings, or zero when not applicable.
        std::uint32_t pos_in_set = 0;
        /// Total number of siblings including this item, or zero when unknown or inapplicable.
        std::uint32_t set_size = 0;

        /// Convert a zero-based index and count, optionally with a one-based tree level.
        /// When `count == 0` or `index >= count`, `pos_in_set` and `set_size` are reported as 0.
        [[nodiscard]] static constexpr auto from_index(
            const std::size_t index,
            const std::size_t count,
            const std::size_t level = 0
        ) noexcept -> CollectionInfo {
            constexpr auto max = std::numeric_limits<std::uint32_t>::max();
            const auto level_u32 = level <= max ? static_cast<std::uint32_t>(level) : 0U;
            if (count == 0 || index >= count) {
                return {.level = level_u32, .pos_in_set = 0U, .set_size = 0U};
            }
            return {
                .level = level_u32,
                .pos_in_set = index < max ? static_cast<std::uint32_t>(index + 1) : 0U,
                .set_size = count <= max ? static_cast<std::uint32_t>(count) : 0U,
            };
        }

        [[nodiscard]] constexpr auto operator==(const CollectionInfo&) const noexcept
            -> bool = default;
    };

    struct Properties {
        Role role = Role::none;
        std::string label;
        std::string value;
        std::string hint;
        State state;
        Action actions = Action::none;
        CollectionInfo collection;
    };

    struct ActionRequest {
        Action action = Action::none;
        std::string value;
    };

    struct Node {
        SemanticsId id = 0;
        Properties properties;
        foundation::NanRect bounds;
        std::vector<Node> children;

        [[nodiscard]] auto find(SemanticsId target) const noexcept -> const Node*;
    };

    struct Tree {
        std::uint64_t revision = 0;
        std::vector<Node> roots;

        [[nodiscard]] auto find(SemanticsId target) const noexcept -> const Node*;
        [[nodiscard]] auto empty() const noexcept -> bool;
    };

    [[nodiscard]] auto role_name(Role role) noexcept -> std::string_view;

} // namespace nandina::semantics

#endif // NANDINA_EXPERIMENT_SEMANTICS_SEMANTICS_HPP
