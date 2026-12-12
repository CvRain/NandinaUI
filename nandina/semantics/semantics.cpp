//
// semantics/semantics - platform-independent accessibility tree contract.
//

#include "semantics.hpp"

#include <limits>

namespace nandina::semantics
{

    auto CollectionInfo::from_index(
        const std::size_t index,
        const std::size_t count,
        const std::size_t level
    ) noexcept -> CollectionInfo {
        constexpr auto max = std::numeric_limits<std::uint32_t>::max();
        return {
            .level = level <= max ? static_cast<std::uint32_t>(level) : 0U,
            .pos_in_set = index < max ? static_cast<std::uint32_t>(index + 1) : 0U,
            .set_size = count <= max ? static_cast<std::uint32_t>(count) : 0U,
        };
    }

    auto Node::find(const SemanticsId target) const noexcept -> const Node* {
        if (id == target) {
            return this;
        }
        for (const auto& child: children) {
            if (const auto* found = child.find(target); found != nullptr) {
                return found;
            }
        }
        return nullptr;
    }

    auto Tree::find(const SemanticsId target) const noexcept -> const Node* {
        for (const auto& root: roots) {
            if (const auto* found = root.find(target); found != nullptr) {
                return found;
            }
        }
        return nullptr;
    }

    auto Tree::empty() const noexcept -> bool {
        return roots.empty();
    }

    auto role_name(const Role role) noexcept -> std::string_view {
        switch (role) {
            case Role::none:
                return "none";
            case Role::generic:
                return "generic";
            case Role::button:
                return "button";
            case Role::static_text:
                return "static-text";
            case Role::text_field:
                return "text-field";
            case Role::list:
                return "list";
            case Role::list_item:
                return "list-item";
            case Role::checkbox:
                return "checkbox";
            case Role::slider:
                return "slider";
            case Role::switch_control:
                return "switch";
            case Role::progress_bar:
                return "progress-bar";
            case Role::radio:
                return "radio";
            case Role::tab:
                return "tab";
            case Role::tooltip:
                return "tooltip";
            case Role::combobox:
                return "combobox";
            case Role::separator:
                return "separator";
            case Role::dialog:
                return "dialog";
            case Role::table:
                return "table";
            case Role::row:
                return "row";
            case Role::column_header:
                return "columnheader";
            case Role::cell:
                return "cell";
            case Role::alert_dialog:
                return "alertdialog";
            case Role::menu:
                return "menu";
            case Role::menu_item:
                return "menu-item";
            case Role::menu_item_checkbox:
                return "menu-item-checkbox";
            case Role::menu_item_radio:
                return "menu-item-radio";
            case Role::tree:
                return "tree";
            case Role::tree_item:
                return "tree-item";
            case Role::tab_list:
                return "tab-list";
            case Role::toggle:
                return "toggle";
            case Role::navigation:
                return "navigation";
            case Role::link:
                return "link";
            case Role::alert:
                return "alert";
        }
        return "none";
    }

} // namespace nandina::semantics
