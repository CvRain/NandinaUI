#include "theme_test_support.hpp"
//
// DropdownMenu tests: Popover-backed menu over the shared MenuItem model.
//

#include <nandina/reactive/graph.hpp>
#include <nandina/reactive/scope.hpp>
#include <nandina/render/render_device.hpp>
#include <nandina/scene/input_event.hpp>
#include <nandina/scene/overlay_host.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/semantics/semantics.hpp>
#include <nandina/text/text_layout_backend.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/build_context.hpp>
#include <nandina/widget/builtin_component_traits.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/dropdown_menu.hpp>
#include <nandina/widget/popover.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace nandina;

namespace
{
    class RecordingDevice final: public render::IRenderDevice {
    public:
        int rounded_rects = 0;
        int text_calls = 0;
        int lines = 0;
        std::vector<std::string> fallback_texts;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {}
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void
        draw_rounded_rect(const foundation::NanRect&, float, const foundation::NanColor&) override {
            ++rounded_rects;
        }
        void draw_line(
            const foundation::NanPoint&,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {
            ++lines;
        }
        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
        }
        void draw_text(
            std::string_view text,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {
            ++text_calls;
            fallback_texts.emplace_back(text);
        }
    };

    class FixedTextRenderer final: public text::ITextLayoutRenderer {
    public:
        int draws = 0;

        void draw(
            const text::TextLayoutResult&,
            render::DrawContext&,
            foundation::NanPoint,
            foundation::NanColor
        ) override {
            ++draws;
        }
    };

    [[nodiscard]] auto item(
        std::string id,
        std::string label,
        const widget::MenuItemKind kind = widget::MenuItemKind::action,
        const bool disabled = false,
        const bool checked = false,
        std::string shortcut = {}
    ) -> widget::MenuItem {
        widget::MenuItem result;
        result.id = std::move(id);
        result.label = std::move(label);
        result.kind = kind;
        result.disabled = disabled;
        result.checked = checked;
        result.shortcut = std::move(shortcut);
        return result;
    }

    /// 覆盖所有 kind 的一层条目，供多数用例复用。
    [[nodiscard]] auto sample_items() -> std::vector<widget::MenuItem> {
        auto more = item("more", "More Tools", widget::MenuItemKind::submenu);
        auto advanced = item("advanced", "Advanced", widget::MenuItemKind::submenu);
        advanced.children = {item("deep-action", "Deep Action")};
        more.children = {
            item("inspect", "Inspect"),
            item("pin", "Pin Panel", widget::MenuItemKind::checkbox),
            std::move(advanced),
        };
        return {
            item("new", "New File", widget::MenuItemKind::action, false, false, "Ctrl+N"),
            item("sep", "", widget::MenuItemKind::separator),
            item("group", "View", widget::MenuItemKind::label),
            item("wrap", "Word Wrap", widget::MenuItemKind::checkbox, false, true),
            item("ascii", "ASCII Mode", widget::MenuItemKind::radio, false, false),
            item("pro", "Pro Mode", widget::MenuItemKind::radio, false, true),
            std::move(more),
            item("off", "Unavailable", widget::MenuItemKind::action, true),
        };
    }

    struct MenuHarness {
        reactive::Graph graph;
        theme_test::Manager themes;
        std::shared_ptr<scene::OverlayHost> host = scene::OverlayHost::create();
        std::shared_ptr<scene::NanControl> body =
            std::make_shared<scene::NanControl>(foundation::NanSize(360.0F, 260.0F));
        std::shared_ptr<widget::Button> trigger = widget::Button::create("Open");
        std::shared_ptr<widget::DropdownMenu> menu;
        scene::NanSceneTree tree;
        foundation::NanSize viewport {360.0F, 260.0F};

        explicit MenuHarness(
            std::vector<widget::MenuItem> items = sample_items(),
            const foundation::NanPoint menu_position = foundation::NanPoint(0.0F, 80.0F)
        ):
            menu(widget::DropdownMenu::create(trigger, std::move(items))) {
            tree.set_theme_manager(themes);
            menu->set_position(menu_position);
            body->add_child(menu);
            // 第二个子节点阻止 NanControl 的单子拉伸路径把菜单撑满内容层。
            body->add_child(std::make_shared<scene::NanControl>(foundation::NanSize(1.0F, 1.0F)));
            host->set_content(body);
            tree.set_root(host);
        }

        void layout() {
            (void)tree.layout_root(viewport);
        }

        /// 打开并完成一轮布局；返回浮层里的菜单表面。
        auto open_and_layout() -> scene::NanControl* {
            layout();
            menu->open();
            layout();
            return surface();
        }

        /// 浮层面板（PopoverSurface）：DismissLayer → FocusScope → PopoverSurface。
        [[nodiscard]] auto panel(const std::size_t overlay_index = 0) const -> scene::NanControl* {
            auto* layer = host->layer_at(1);
            auto* overlay_root = layer != nullptr ? layer->layout_root() : nullptr;
            if (overlay_root == nullptr || overlay_root->child_count() <= overlay_index) {
                return nullptr;
            }
            auto* dismiss = overlay_root->get_child(overlay_index)->as_control();
            auto* scope = dismiss != nullptr && dismiss->child_count() > 0
                ? dismiss->get_child(0)->as_control()
                : nullptr;
            return scope != nullptr && scope->child_count() > 0 ? scope->get_child(0)->as_control()
                                                                : nullptr;
        }

        /// 菜单条目列表容器 = Popover 的 content。
        [[nodiscard]] auto surface(const std::size_t overlay_index = 0) const
            -> scene::NanControl* {
            auto* popover_surface = panel(overlay_index);
            return popover_surface != nullptr && popover_surface->child_count() > 0
                ? popover_surface->get_child(0)->as_control()
                : nullptr;
        }
    };

    void collect_semantics(const semantics::Node& node, std::vector<const semantics::Node*>& out) {
        out.push_back(&node);
        for (const auto& child: node.children) {
            collect_semantics(child, out);
        }
    }

    [[nodiscard]] auto semantics_nodes(const semantics::Tree& tree)
        -> std::vector<const semantics::Node*> {
        std::vector<const semantics::Node*> out;
        for (const auto& root: tree.roots) {
            collect_semantics(root, out);
        }
        return out;
    }

    [[nodiscard]] auto find_semantics_role(
        const semantics::Tree& tree,
        const semantics::Role role,
        const std::string_view label = {}
    ) -> const semantics::Node* {
        for (const auto* node: semantics_nodes(tree)) {
            if (node->properties.role == role && (label.empty() || node->properties.label == label))
            {
                return node;
            }
        }
        return nullptr;
    }
} // namespace

TEST_CASE("dropdown menu is closed and sized to its trigger by default", "[dropdown-menu]") {
    widget::DropdownMenu empty;
    REQUIRE_FALSE(empty.is_open());
    REQUIRE(empty.trigger() == nullptr);
    REQUIRE(empty.item_count() == 0);
    REQUIRE(empty.active_index() == -1);
    REQUIRE(empty.selection_mode() == widget::MenuSelectionMode::none);
    REQUIRE(empty.z_index_hint() == 0);
    const auto measured = empty.measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(measured.get_width() == Catch::Approx(0.0F));
    REQUIRE(measured.get_height() == Catch::Approx(0.0F));

    auto trigger = widget::Button::create("Open");
    auto menu = widget::DropdownMenu::create(trigger, sample_items());
    const auto measured_menu = menu->measure_layout(foundation::NanLayoutConstraints::loose());
    const auto measured_trigger =
        trigger->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(measured_menu.get_width() == Catch::Approx(measured_trigger.get_width()));
    REQUIRE(measured_menu.get_height() == Catch::Approx(measured_trigger.get_height()));
    REQUIRE(menu->item_count() == 8);
    REQUIRE(menu->items().size() == 8);
}

TEST_CASE(
    "dropdown menu scrolls long lists, caps their height and pages inside the viewport",
    "[dropdown-menu][scroll]"
) {
    std::vector<widget::MenuItem> items;
    items.reserve(50);
    for (int i = 0; i < 50; ++i) {
        items.push_back(item("item-" + std::to_string(i), "Item " + std::to_string(i)));
    }
    MenuHarness harness(std::move(items));
    harness.menu->set_max_list_height(96.0F);
    auto* surface = harness.open_and_layout();
    REQUIRE(surface != nullptr);
    REQUIRE(surface->height() <= 96.0F);

    // Open at the first row, then wheel down: the list offset moves and rows shift up.
    const float first_before = surface->get_child(0)->as_control()->position().get_y();
    const auto surface_center = surface->global_bounds().get_center();
    harness.tree.dispatch_mouse_wheel(
        scene::MouseWheelEvent(surface_center, foundation::NanPoint(0.0F, -3.0F))
    );
    harness.layout();
    const float first_after = surface->get_child(0)->as_control()->position().get_y();
    REQUIRE(first_after < first_before);

    // PageDown is handled by the menu surface, not by RovingFocus's first/last mapping.
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::home, scene::KeyEvent::Action::press)
    );
    harness.layout();
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::page_down, scene::KeyEvent::Action::press)
    );
    harness.layout();
    REQUIRE(harness.menu->active_index() > 0);
    REQUIRE(harness.menu->active_index() < 49);

    // End reveals the last row inside the (clipped) surface.
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press)
    );
    harness.layout();
    auto* last_row = surface->get_child(surface->child_count() - 1)->as_control();
    REQUIRE(last_row != nullptr);
    const auto surface_bounds = surface->global_bounds();
    const auto last_bounds = last_row->global_bounds();
    REQUIRE(last_bounds.get_top() >= surface_bounds.get_top() - 1.0F);
    REQUIRE(last_bounds.get_bottom() <= surface_bounds.get_bottom() + 1.0F);

    // Pointer hit testing uses content coordinates: click a row visible after End and
    // expect its id (not a row that would be at that screen position without offset).
    std::string selected;
    harness.menu->set_on_select([&selected](const std::string_view id) { selected = id; });
    std::size_t visible_index = 0;
    for (std::size_t i = 0; i < surface->child_count(); ++i) {
        auto* row = surface->get_child(i)->as_control();
        if (row == nullptr) {
            continue;
        }
        const auto bounds = row->global_bounds();
        const auto center = bounds.get_center();
        if (center.get_y() > surface_bounds.get_top() + 2.0F
            && center.get_y() < surface_bounds.get_bottom() - 2.0F)
        {
            visible_index = i;
            break;
        }
    }
    REQUIRE(visible_index < surface->child_count());
    const auto click_point =
        surface->get_child(visible_index)->as_control()->global_bounds().get_center();
    harness.tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            click_point
        )
    );
    REQUIRE(selected == "item-" + std::to_string(visible_index));

    // max_list_height(0) is the "no extra cap" mode, but the panel still cannot exceed
    // the anchor/viewport budget and must remain scrollable.
    harness.menu->close();
    harness.menu->set_max_list_height(0.0F);
    surface = harness.open_and_layout();
    REQUIRE(surface != nullptr);
    REQUIRE(surface->height() > 0.0F);
    REQUIRE(
        surface->height()
        < surface->measure_layout(foundation::NanLayoutConstraints::loose()).get_height()
    );
}

TEST_CASE("dropdown menu open and close are idempotent", "[dropdown-menu][overlay]") {
    MenuHarness harness;
    harness.layout();

    harness.menu->open();
    REQUIRE(harness.menu->is_open());
    harness.menu->open();
    REQUIRE(harness.menu->is_open());
    REQUIRE(harness.host->overlay_count() == 1);
    REQUIRE(harness.surface() != nullptr);

    harness.menu->close();
    REQUIRE_FALSE(harness.menu->is_open());
    harness.menu->close();
    REQUIRE_FALSE(harness.menu->is_open());
    REQUIRE(harness.host->overlay_count() == 0);

    harness.menu->toggle();
    REQUIRE(harness.menu->is_open());
    harness.menu->toggle();
    REQUIRE_FALSE(harness.menu->is_open());
}

TEST_CASE("dropdown menu renders every MenuItemKind", "[dropdown-menu][render]") {
    MenuHarness harness;
    auto* surface = harness.open_and_layout();
    REQUIRE(surface != nullptr);
    // 每个条目一个子节点（含结构条目）。
    REQUIRE(surface->child_count() == sample_items().size());

    for (std::size_t i = 0; i < surface->child_count(); ++i) {
        auto* row = surface->get_child(i)->as_control();
        REQUIRE(row != nullptr);
        REQUIRE(row->global_bounds().get_height() > 0.0F);
    }

    RecordingDevice device;
    harness.tree.draw(device);
    // 文本（new / group / checkbox / radio / submenu / disabled）+ 分隔线 + submenu 箭头。
    REQUIRE(device.text_calls >= 7);
    REQUIRE(device.lines >= 1);
    REQUIRE(device.rounded_rects >= 1);
}

TEST_CASE(
    "dropdown menu item text uses the tree text pipeline renderer",
    "[dropdown-menu][render][text]"
) {
    FixedTextRenderer renderer;
    MenuHarness harness;
    harness.tree.set_default_text_pipeline(
        text::TextPipeline {
            .backend = &text::deterministic_text_layout_backend(),
            .renderer = &renderer,
        }
    );
    harness.menu->set_items(sample_items());
    auto* surface = harness.open_and_layout();
    REQUIRE(surface != nullptr);

    RecordingDevice device;
    harness.tree.draw(device);
    // MenuItemNode must forward the tree pipeline to its embedded Text; otherwise the
    // fallback debug-font path draws labels through IRenderDevice::draw_text. The trigger
    // was mounted before the default pipeline was installed, so its "Open" label may
    // still use that fallback; no menu label may reach it.
    CHECK(renderer.draws > 0);
    for (const auto& text: device.fallback_texts) {
        CHECK(text == "Open");
    }
}

TEST_CASE(
    "dropdown menu moves the highlight with arrows skipping structure",
    "[dropdown-menu][keyboard]"
) {
    MenuHarness harness;
    auto* surface = harness.open_and_layout();
    REQUIRE(surface != nullptr);
    REQUIRE(harness.tree.focused_node() == surface);
    // 打开时高亮落在首个可聚焦条目。
    REQUIRE(harness.menu->active_index() == 0);

    // Down 跳过 separator(1) 与 label(2)，落到 Word Wrap(3)。
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(harness.menu->active_index() == 3);
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(harness.menu->active_index() == 4);

    // Up 回到 Word Wrap；方向键绝不能改动任何勾选状态。
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::up, scene::KeyEvent::Action::press)
    );
    REQUIRE(harness.menu->active_index() == 3);
    REQUIRE(harness.menu->items()[3].checked);
    REQUIRE(harness.menu->items()[5].checked);

    // End / Home / PageDown / PageUp 都由共享漫游设施回答。
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press)
    ); // end
    REQUIRE(harness.menu->active_index() == 7); // disabled 条目仍可聚焦
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::home, scene::KeyEvent::Action::press)
    ); // home
    REQUIRE(harness.menu->active_index() == 0);
    // PageDown/PageUp page within the content height (not RovingFocus's first/last
    // mapping); for a short menu this still moves by a viewport-sized step.
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::page_down, scene::KeyEvent::Action::press)
    ); // page down
    REQUIRE(harness.menu->active_index() > 0);
    REQUIRE(harness.menu->active_index() < 7);
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::page_up, scene::KeyEvent::Action::press)
    ); // page up
    REQUIRE(harness.menu->active_index() == 0);
}

TEST_CASE("dropdown menu typeahead matches labels only", "[dropdown-menu][keyboard]") {
    MenuHarness harness;
    (void)harness.open_and_layout();

    // "p" 命中 Pro Mode（label 起始匹配，ASCII 大小写不敏感）。
    harness.tree.dispatch_text_input(scene::TextInputEvent("p"));
    REQUIRE(harness.menu->active_index() == 5);

    // "w" 命中 Word Wrap。
    harness.tree.dispatch_text_input(scene::TextInputEvent("w"));
    REQUIRE(harness.menu->active_index() == 3);

    // shortcut 不参与匹配："Ctrl+N" 不能让 "c" 命中 New File。
    harness.tree.dispatch_text_input(scene::TextInputEvent("c"));
    REQUIRE(harness.menu->active_index() != 0);
}

TEST_CASE(
    "dropdown menu activates action items with enter and space",
    "[dropdown-menu][keyboard][callback]"
) {
    MenuHarness harness;
    std::vector<std::string> selected;
    harness.menu->set_on_select([&selected](const std::string_view id) {
        selected.emplace_back(id);
    });
    int events = 0;
    auto subscription =
        harness.menu->item_selected().subscribe([&events](const std::string&) { ++events; });
    (void)harness.open_and_layout();

    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    ); // enter
    REQUIRE(selected == std::vector<std::string> {"new"});
    REQUIRE(events == 1);
    // action 选中即关闭。
    REQUIRE_FALSE(harness.menu->is_open());

    // Space 同样激活。
    (void)harness.open_and_layout();
    REQUIRE(harness.menu->active_index() == 0);
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    ); // space
    REQUIRE(selected.size() == 2);
    REQUIRE(selected.back() == "new");
    REQUIRE_FALSE(harness.menu->is_open());
}

TEST_CASE("dropdown menu does not activate a disabled item", "[dropdown-menu][keyboard]") {
    MenuHarness harness;
    std::vector<std::string> selected;
    harness.menu->set_on_select([&selected](const std::string_view id) {
        selected.emplace_back(id);
    });
    (void)harness.open_and_layout();

    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press)
    ); // end
    REQUIRE(harness.menu->active_index() == 7); // disabled 可聚焦
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    ); // enter
    REQUIRE(selected.empty());
    REQUIRE(harness.menu->is_open());
}

TEST_CASE("dropdown menu checkbox toggles and stays open", "[dropdown-menu][selection]") {
    MenuHarness harness;
    harness.menu->set_selection_mode(widget::MenuSelectionMode::multiple);
    std::vector<std::string> selected;
    harness.menu->set_on_select([&selected](const std::string_view id) {
        selected.emplace_back(id);
    });
    (void)harness.open_and_layout();

    // Word Wrap 初始为 checked。
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    ); // down → 3
    REQUIRE(harness.menu->active_index() == 3);
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    ); // enter
    REQUIRE_FALSE(harness.menu->items()[3].checked);
    REQUIRE(selected == std::vector<std::string> {"wrap"});
    // 勾选菜单不关闭。
    REQUIRE(harness.menu->is_open());

    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    ); // enter 再切回
    REQUIRE(harness.menu->items()[3].checked);
    REQUIRE(harness.menu->checked_ids() == std::vector<std::string> {"wrap", "pro"});
}

TEST_CASE(
    "dropdown menu radio selection clears siblings in single mode",
    "[dropdown-menu][selection]"
) {
    MenuHarness harness;
    harness.menu->set_selection_mode(widget::MenuSelectionMode::single);
    (void)harness.open_and_layout();
    REQUIRE(harness.menu->items()[5].checked); // Pro Mode 初始选中

    // Down 两次到 ASCII Mode(4)，Enter 选中它。
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(harness.menu->active_index() == 4);
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );

    REQUIRE(harness.menu->items()[4].checked);
    REQUIRE_FALSE(harness.menu->items()[5].checked);
    // single 的互斥只发生在 radio 之间：同层的 checkbox 选择不受影响（见 menu_model.md）。
    REQUIRE(harness.menu->items()[3].checked);
    REQUIRE(harness.menu->checked_ids() == std::vector<std::string> {"wrap", "ascii"});
    // 单选菜单也保持打开，方便连续比较。
    REQUIRE(harness.menu->is_open());
}

TEST_CASE(
    "dropdown menu selection mode none blocks toggling but still notifies",
    "[dropdown-menu][selection]"
) {
    MenuHarness harness;
    REQUIRE(harness.menu->selection_mode() == widget::MenuSelectionMode::none);
    std::vector<std::string> selected;
    harness.menu->set_on_select([&selected](const std::string_view id) {
        selected.emplace_back(id);
    });
    (void)harness.open_and_layout();

    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    ); // → Word Wrap
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );
    // none 模式不改变勾选状态，但条目的用户激活仍然通知。
    REQUIRE(harness.menu->items()[3].checked);
    REQUIRE(selected == std::vector<std::string> {"wrap"});
    REQUIRE(harness.menu->is_open());
}

TEST_CASE(
    "dropdown menu opens a submenu and returns focus with left or escape",
    "[dropdown-menu][submenu][keyboard]"
) {
    MenuHarness harness;
    std::vector<std::string> opened;
    harness.menu->set_on_submenu([&opened](const std::string_view id) { opened.emplace_back(id); });
    auto* parent_surface = harness.open_and_layout();

    // End 前先移到 submenu（More Tools 在索引 6）。
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press)
    ); // end → 7
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::up, scene::KeyEvent::Action::press)
    ); // up → 6
    REQUIRE(harness.menu->active_index() == 6);
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    ); // right
    harness.layout();
    REQUIRE(opened == std::vector<std::string> {"more"});
    REQUIRE(harness.menu->is_open());
    REQUIRE(harness.host->overlay_count() == 2);
    auto* child_surface = harness.surface(1);
    REQUIRE(child_surface != nullptr);
    REQUIRE(harness.tree.focused_node() == child_surface);

    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::left, scene::KeyEvent::Action::press)
    ); // left
    REQUIRE(harness.host->overlay_count() == 1);
    REQUIRE(harness.tree.focused_node() == parent_surface);
    REQUIRE(harness.menu->is_open());

    // Enter 同样展开；Escape 只关闭当前层并把焦点还给父菜单。
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 2);
    REQUIRE(opened == std::vector<std::string> {"more", "more"});
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::escape, scene::KeyEvent::Action::press)
    );
    REQUIRE(harness.host->overlay_count() == 1);
    REQUIRE(harness.tree.focused_node() == parent_surface);
}

TEST_CASE(
    "dropdown menu wheel closes an open submenu instead of leaving it anchored to a scrolled row",
    "[dropdown-menu][submenu][scroll]"
) {
    MenuHarness harness;
    auto* parent_surface = harness.open_and_layout();
    REQUIRE(parent_surface != nullptr);
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press)
    );
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::up, scene::KeyEvent::Action::press)
    );
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 2);

    const auto center = parent_surface->global_bounds().get_center();
    harness.tree.dispatch_mouse_wheel(
        scene::MouseWheelEvent(center, foundation::NanPoint(0.0F, -2.0F))
    );
    harness.tree.flush_tree_mutations();
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 1);
    REQUIRE(harness.menu->is_open());
}

TEST_CASE(
    "dropdown menu action closes the complete recursive menu tree",
    "[dropdown-menu][submenu][keyboard]"
) {
    MenuHarness harness;
    std::vector<std::string> selected;
    harness.menu->set_on_select([&selected](const std::string_view id) {
        selected.emplace_back(id);
    });
    (void)harness.open_and_layout();

    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press)
    ); // end → 7
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::up, scene::KeyEvent::Action::press)
    ); // up → 6
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    ); // child
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 2);

    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    ); // pin
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    ); // advanced
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    ); // grandchild
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 3);
    REQUIRE(harness.tree.focused_node() == harness.surface(2));

    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );
    REQUIRE(selected == std::vector<std::string> {"deep-action"});
    REQUIRE_FALSE(harness.menu->is_open());
    REQUIRE(harness.host->overlay_count() == 0);
}

TEST_CASE(
    "dropdown menu keeps submenu checks open and syncs them to the root model",
    "[dropdown-menu][submenu][selection]"
) {
    MenuHarness harness;
    harness.menu->set_selection_mode(widget::MenuSelectionMode::multiple);
    std::vector<std::string> selected;
    harness.menu->set_on_select([&selected](const std::string_view id) {
        selected.emplace_back(id);
    });
    (void)harness.open_and_layout();

    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press)
    );
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::up, scene::KeyEvent::Action::press)
    );
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    harness.layout();
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    ); // pin
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );

    REQUIRE(selected == std::vector<std::string> {"pin"});
    REQUIRE(harness.menu->items()[6].children[1].checked);
    REQUIRE(harness.menu->is_open());
    REQUIRE(harness.host->overlay_count() == 2);
}

TEST_CASE(
    "submenu pointer layer passes parent menu clicks through",
    "[dropdown-menu][submenu][pointer]"
) {
    MenuHarness harness;
    harness.viewport = foundation::NanSize(720.0F, 400.0F);
    harness.menu->set_selection_mode(widget::MenuSelectionMode::multiple);
    auto* parent_surface = harness.open_and_layout();
    auto* submenu_row = parent_surface->get_child(6)->as_control();
    harness.tree.dispatch_mouse_move(
        scene::MouseMoveEvent(
            submenu_row->global_bounds().get_center(),
            foundation::NanPoint(1.0F, 0.0F)
        )
    );
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 2);

    // 不先发送 mouse move，直接点父层 checkbox：子层的关闭面不能吞掉这个 press。
    auto* checkbox_row = parent_surface->get_child(3)->as_control();
    harness.tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            checkbox_row->global_bounds().get_center()
        )
    );
    REQUIRE_FALSE(harness.menu->items()[3].checked);
    REQUIRE(harness.menu->is_open());
    REQUIRE(harness.host->overlay_count() == 1);
}

TEST_CASE("dropdown menu does not open disabled or empty submenus", "[dropdown-menu][submenu]") {
    auto disabled = item("disabled", "Disabled", widget::MenuItemKind::submenu, true);
    disabled.children = {item("hidden", "Hidden")};
    auto empty = item("empty", "Empty", widget::MenuItemKind::submenu);
    MenuHarness harness({std::move(disabled), std::move(empty)});
    auto* surface = harness.open_and_layout();

    auto* disabled_row = surface->get_child(0)->as_control();
    harness.tree.dispatch_mouse_move(
        scene::MouseMoveEvent(
            disabled_row->global_bounds().get_center(),
            foundation::NanPoint(1.0F, 0.0F)
        )
    );
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    REQUIRE(harness.host->overlay_count() == 1);

    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(harness.menu->active_index() == 1);
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    REQUIRE(harness.host->overlay_count() == 1);
}

TEST_CASE("dropdown menu programmatic checked is silent", "[dropdown-menu][value]") {
    auto menu = widget::DropdownMenu::create(nullptr, sample_items());
    REQUIRE(menu->checked_ids() == std::vector<std::string> {"wrap", "pro"});
    int events = 0;
    auto subscription =
        menu->item_selected().subscribe([&events](const std::string&) { ++events; });

    REQUIRE(menu->set_checked("ascii", true));
    // 静默：不触发 item_selected（也不做 single 互斥清理）。
    REQUIRE(events == 0);
    REQUIRE(menu->checked_ids() == std::vector<std::string> {"wrap", "ascii", "pro"});
    REQUIRE_FALSE(menu->set_checked("nope", true));
    REQUIRE_FALSE(menu->set_checked("new", true)); // action 条目不可勾选
}

TEST_CASE("dropdown menu hover and click drive the same highlight", "[dropdown-menu][pointer]") {
    MenuHarness harness;
    std::vector<std::string> selected;
    harness.menu->set_on_select([&selected](const std::string_view id) {
        selected.emplace_back(id);
    });
    auto* surface = harness.open_and_layout();
    REQUIRE(surface != nullptr);
    REQUIRE(harness.menu->active_index() == 0);

    // 悬停到索引 3（Word Wrap）。
    auto* row = surface->get_child(3)->as_control();
    harness.tree.dispatch_mouse_move(
        scene::MouseMoveEvent(row->global_bounds().get_center(), foundation::NanPoint(1.0F, 0.0F))
    );
    REQUIRE(harness.menu->active_index() == 3);

    // 悬停到结构性条目（separator, 索引 1）不改高亮。
    auto* separator = surface->get_child(1)->as_control();
    harness.tree.dispatch_mouse_move(
        scene::MouseMoveEvent(
            separator->global_bounds().get_center(),
            foundation::NanPoint(1.0F, 0.0F)
        )
    );
    REQUIRE(harness.menu->active_index() == 3);

    // 点击 action 条目激活并关闭。
    auto* action_row = surface->get_child(0)->as_control();
    harness.tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            action_row->global_bounds().get_center()
        )
    );
    REQUIRE(selected == std::vector<std::string> {"new"});
    REQUIRE_FALSE(harness.menu->is_open());
}

TEST_CASE("dropdown menu escape closes through the dismiss layer", "[dropdown-menu][keyboard]") {
    MenuHarness harness;
    int closes = 0;
    harness.menu->set_on_close([&closes] { ++closes; });
    (void)harness.open_and_layout();
    REQUIRE(harness.menu->is_open());

    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::escape, scene::KeyEvent::Action::press)
    ); // escape
    REQUIRE_FALSE(harness.menu->is_open());
    REQUIRE(harness.host->overlay_count() == 0);
    REQUIRE(closes == 1);
}

TEST_CASE(
    "dropdown menu numbers each surface without structural rows",
    "[dropdown-menu][semantics][collection]"
) {
    MenuHarness harness;
    (void)harness.open_and_layout();
    REQUIRE(harness.tree.update_semantics());
    const auto& tree = harness.tree.semantics_tree();
    const auto* menu = find_semantics_role(tree, semantics::Role::menu, "menu");
    REQUIRE(menu != nullptr);
    const auto& rows = menu->children;
    REQUIRE(rows.size() == 8);
    CHECK(rows[0].properties.collection == semantics::CollectionInfo {0, 1, 6});
    CHECK(rows[1].properties.collection == semantics::CollectionInfo {});
    CHECK(rows[2].properties.collection == semantics::CollectionInfo {});
    CHECK(rows[3].properties.collection == semantics::CollectionInfo {0, 2, 6});
    CHECK(rows[5].properties.collection == semantics::CollectionInfo {0, 4, 6});
    CHECK(rows[6].properties.collection == semantics::CollectionInfo {0, 5, 6});
    CHECK(rows[7].properties.collection == semantics::CollectionInfo {0, 6, 6});

    const auto submenu_id = rows[6].id;
    REQUIRE(harness.tree.perform_semantics_action(submenu_id, {semantics::Action::activate}));
    harness.layout();
    REQUIRE(harness.tree.update_semantics());
    const auto* pin = find_semantics_role(tree, semantics::Role::menu_item_checkbox, "Pin Panel");
    REQUIRE(pin != nullptr);
    CHECK(pin->properties.collection == semantics::CollectionInfo {0, 2, 3});
}

TEST_CASE("dropdown menu exposes menu surface and item semantics", "[dropdown-menu][semantics]") {
    MenuHarness harness;
    (void)harness.open_and_layout();
    REQUIRE(harness.tree.update_semantics());

    const auto& tree = harness.tree.semantics_tree();
    const auto* surface = find_semantics_role(tree, semantics::Role::menu, "menu");
    REQUIRE(surface != nullptr);

    const auto* action = find_semantics_role(tree, semantics::Role::menu_item, "New File");
    REQUIRE(action != nullptr);
    REQUIRE(semantics::supports(action->properties.actions, semantics::Action::activate));
    REQUIRE(action->properties.hint == "Ctrl+N");
    REQUIRE_FALSE(action->properties.state.disabled);

    const auto* separator = find_semantics_role(tree, semantics::Role::separator);
    REQUIRE(separator != nullptr);

    const auto* group = find_semantics_role(tree, semantics::Role::static_text, "View");
    REQUIRE(group != nullptr);

    const auto* checkbox =
        find_semantics_role(tree, semantics::Role::menu_item_checkbox, "Word Wrap");
    REQUIRE(checkbox != nullptr);
    REQUIRE(checkbox->properties.state.checked.has_value());
    REQUIRE(*checkbox->properties.state.checked);

    const auto* radio = find_semantics_role(tree, semantics::Role::menu_item_radio, "Pro Mode");
    REQUIRE(radio != nullptr);
    REQUIRE(radio->properties.state.checked.has_value());
    REQUIRE(*radio->properties.state.checked);

    const auto* disabled = find_semantics_role(tree, semantics::Role::menu_item, "Unavailable");
    REQUIRE(disabled != nullptr);
    REQUIRE(disabled->properties.state.disabled);
    REQUIRE_FALSE(semantics::supports(disabled->properties.actions, semantics::Action::activate));

    // 菜单容器的展开状态在 DropdownMenu 自己身上，用结构化 expanded 表达。
    const auto* container = tree.find(harness.menu->semantics_id());
    REQUIRE(container != nullptr);
    REQUIRE(container->properties.state.expanded.has_value());
    REQUIRE(*container->properties.state.expanded);
    REQUIRE_FALSE(container->properties.state.checked.has_value());
}

TEST_CASE(
    "dropdown menu item rows execute semantics activate action",
    "[dropdown-menu][semantics][action]"
) {
    MenuHarness harness;
    std::vector<std::string> selected;
    harness.menu->set_on_select([&](const std::string_view id) { selected.emplace_back(id); });
    (void)harness.open_and_layout();
    REQUIRE(harness.tree.update_semantics());

    const auto* action =
        find_semantics_role(harness.tree.semantics_tree(), semantics::Role::menu_item, "New File");
    REQUIRE(action != nullptr);
    const auto action_id = action->id;

    const auto* disabled = find_semantics_role(
        harness.tree.semantics_tree(),
        semantics::Role::menu_item,
        "Unavailable"
    );
    REQUIRE(disabled != nullptr);
    CHECK_FALSE(harness.tree.perform_semantics_action(disabled->id, {semantics::Action::activate}));
    CHECK(selected.empty());

    CHECK(harness.tree.perform_semantics_action(action_id, {semantics::Action::activate}));
    CHECK(selected == std::vector<std::string> {"new"});
    CHECK_FALSE(harness.menu->is_open());

    // Releasing the owning DropdownMenu inside on_select during semantics activation stays safe.
    (void)harness.open_and_layout();
    REQUIRE(harness.tree.update_semantics());
    const auto* reopen_action =
        find_semantics_role(harness.tree.semantics_tree(), semantics::Role::menu_item, "New File");
    REQUIRE(reopen_action != nullptr);
    const auto reopen_action_id = reopen_action->id;
    auto tag = std::make_shared<std::string>("menu-safe");
    std::string observed;
    harness.menu->set_on_select([&, tag](const std::string_view id) {
        selected.emplace_back(id);
        harness.body->remove_child(*harness.menu);
        harness.menu.reset();
        observed = *tag;
    });
    CHECK(harness.tree.perform_semantics_action(reopen_action_id, {semantics::Action::activate}));
    CHECK(harness.menu == nullptr);
    CHECK(observed == "menu-safe");
    CHECK(selected == std::vector<std::string> {"new", "new"});
}

TEST_CASE(
    "dropdown menu set_items while open resyncs without dangling state",
    "[dropdown-menu][mutation]"
) {
    MenuHarness harness;
    (void)harness.open_and_layout();
    // 先取副本：绝不跨 set_items() 持有 items() 的引用（widget 内部存储会被替换）。
    const auto before = harness.menu->items();
    REQUIRE(before.size() == 8);

    std::vector<widget::MenuItem> replacement {
        item("copy", "Copy"),
        item("paste", "Paste", widget::MenuItemKind::action, true),
    };
    harness.menu->set_items(std::move(replacement));
    harness.layout();

    REQUIRE(harness.menu->item_count() == 2);
    REQUIRE(harness.menu->is_open());
    REQUIRE(harness.host->overlay_count() == 1);
    // 条目视图已重建（不残留旧节点），高亮重新落在首个可聚焦条目。
    auto* surface = harness.surface();
    REQUIRE(surface != nullptr);
    REQUIRE(surface->child_count() == 2);
    REQUIRE(harness.menu->active_index() == 0);
    REQUIRE(harness.menu->items()[0].id == "copy");

    // 重建后键盘仍然可用，且不会触发旧的条目。
    std::vector<std::string> selected;
    harness.menu->set_on_select([&selected](const std::string_view id) {
        selected.emplace_back(id);
    });
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    ); // down → 1
    REQUIRE(harness.menu->active_index() == 1);
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    ); // disabled
    REQUIRE(selected.empty());
    REQUIRE(harness.menu->is_open());
}

TEST_CASE(
    "dropdown menu survives set_items from inside an input phase",
    "[dropdown-menu][mutation]"
) {
    MenuHarness harness;
    harness.menu->set_selection_mode(widget::MenuSelectionMode::multiple);
    auto* menu = harness.menu.get();
    bool replaced = false;
    menu->set_on_select([&](const std::string_view id) {
        if (id == "wrap" && !replaced) {
            replaced = true;
            menu->set_items({item("x", "Xenon"), item("y", "Yttrium")});
        }
    });
    (void)harness.open_and_layout();

    // 在输入阶段里替换条目：浮层的同步移除会被延迟，重建必须排到安全提交点。
    {
        auto phase = harness.tree.enter_phase(scene::FramePhase::input);
        harness.tree.dispatch_key(
            scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
        ); // down → Word Wrap
        harness.tree.dispatch_key(
            scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
        ); // 回调里 set_items
    }
    REQUIRE(replaced);
    harness.tree.flush_tree_mutations();
    harness.layout();

    REQUIRE(menu->item_count() == 2);
    REQUIRE(menu->is_open());
    REQUIRE(harness.host->overlay_count() == 1);
    auto* surface = harness.surface();
    REQUIRE(surface != nullptr);
    REQUIRE(surface->child_count() == 2);
    REQUIRE(menu->active_index() == 0);
}

TEST_CASE("destroying an open dropdown menu releases its overlay", "[dropdown-menu][lifetime]") {
    MenuHarness harness;
    (void)harness.open_and_layout();
    REQUIRE(harness.host->overlay_count() == 1);

    // 把菜单从场景树里摘下来再销毁：浮层必须跟着释放，不留下指向已消失锚点的孤儿。
    auto menu = harness.menu;
    (void)harness.body->remove_child(*menu);
    menu.reset();
    REQUIRE(harness.host->overlay_count() == 0);
}

TEST_CASE("dropdown menu works without an overlay host", "[dropdown-menu][fallback]") {
    auto trigger = widget::Button::create("Open");
    auto menu = widget::DropdownMenu::create(trigger, sample_items());
    std::vector<std::string> selected;
    menu->set_on_select([&selected](const std::string_view id) { selected.emplace_back(id); });

    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(300.0F, 240.0F));
    root->add_child(menu);
    root->add_child(std::make_shared<scene::NanControl>(foundation::NanSize(1.0F, 1.0F)));
    scene::NanSceneTree tree;
    tree.set_root(root);
    REQUIRE(tree.layout_root(foundation::NanSize(300.0F, 240.0F)) >= 1);

    REQUIRE(menu->z_index_hint() == 0);
    menu->open();
    root->mark_layout_dirty();
    REQUIRE(tree.layout_root(foundation::NanSize(300.0F, 240.0F)) >= 1);
    REQUIRE(menu->is_open());
    REQUIRE(menu->z_index_hint() == 1);
    // 树内回退时内容确实在菜单子树里，并且焦点落到了菜单表面。
    REQUIRE(menu->is_visible_in_tree());
    REQUIRE(tree.focused_node() != nullptr);
    REQUIRE(menu->active_index() == 0);

    // 高亮与激活在回退模式下同样工作。
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    ); // down → 3
    REQUIRE(menu->active_index() == 3);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::up, scene::KeyEvent::Action::press)
    ); // up → 0
    REQUIRE(menu->active_index() == 0);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    ); // enter → action 关闭
    REQUIRE_FALSE(menu->is_open());
    REQUIRE(selected == std::vector<std::string> {"new"});
}

TEST_CASE("dropdown menu authoring via ComponentTraits", "[dropdown-menu][authoring]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    auto host = scene::OverlayHost::create();
    host->set_content(std::make_shared<scene::NanControl>(foundation::NanSize(240.0F, 160.0F)));
    scene::NanSceneTree host_tree;
    host_tree.set_root(host);
    REQUIRE(host_tree.layout_root(foundation::NanSize(240.0F, 160.0F)) >= 1);

    widget::BuildContext ui {graph, scope, themes, nullptr, host.get()};

    // 默认构造路径（测试门槛里的 ui.make<DropdownMenu>()）。
    auto empty = ui.make<widget::DropdownMenu>().build();
    REQUIRE(empty->trigger() == nullptr);
    REQUIRE_FALSE(empty->is_open());
    REQUIRE(empty->item_count() == 0);

    auto trigger = ui.make<widget::Button>("Open").build();
    auto menu = ui.make<widget::DropdownMenu>(trigger, sample_items()).build();
    REQUIRE(menu->trigger() == trigger);
    REQUIRE(menu->item_count() == 8);

    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(240.0F, 160.0F));
    root->add_child(menu);
    root->add_child(std::make_shared<scene::NanControl>(foundation::NanSize(1.0F, 1.0F)));
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(root);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 160.0F)) >= 1);

    // 服务来自 BuildContext 注入：挂在普通控件根下也能 portal。
    menu->open();
    REQUIRE(host->overlay_count() == 1);
    menu->close();
    REQUIRE(host->overlay_count() == 0);
}

TEST_CASE("dropdown menu recipe resolves semantic roles", "[dropdown-menu][theme]") {
    const auto design = theme::default_design_system();
    const auto light = theme::resolve_dropdown_menu(design, theme::ColorAppearance::light);
    const auto dark = theme::resolve_dropdown_menu(design, theme::ColorAppearance::dark);

    REQUIRE(
        light.item_label.color.oklch().light == Catch::Approx(design.light.foreground.oklch().light)
    );
    REQUIRE(
        light.item_shortcut.color.oklch().light
        == Catch::Approx(design.light.muted_foreground.oklch().light)
    );
    REQUIRE(
        light.group_label.color.oklch().light
        == Catch::Approx(design.light.muted_foreground.oklch().light)
    );
    REQUIRE(light.separator.alpha() > 0.0F);
    REQUIRE(light.hover_fill.alpha() > 0.0F);
    REQUIRE(light.checked_indicator.alpha() > 0.0F);
    // 默认值引用语义标量：改 token 会跟着变。
    REQUIRE(light.metrics.item_height == Catch::Approx(32.0F));
    REQUIRE(light.metrics.padding_x == Catch::Approx(design.tokens.spacing.xs));
    REQUIRE(light.metrics.min_width == Catch::Approx(160.0F));
    // 亮暗文本 / 状态面不同：默认值只用语义角色，不写字面量。
    REQUIRE_FALSE(light.item_label.color == dark.item_label.color);
    REQUIRE_FALSE(light.hover_fill == dark.hover_fill);
}

TEST_CASE(
    "dropdown menu theme switch and instance override change resolved style",
    "[dropdown-menu][theme][override]"
) {
    MenuHarness harness;
    harness.layout();
    auto* menu = harness.menu.get();
    const auto& design = harness.themes.design_system();
    const auto initial = menu->resolved_style();

    menu->set_override(
        theme::DropdownMenuRecipeRule {
            .item_label_color = theme::ThemeColor::token(theme::ColorToken::error),
            .metrics_item_height = theme::ThemeScalar::literal(21.0F),
        }
    );
    const auto overridden = menu->resolved_style();
    REQUIRE(
        overridden.item_label.color.oklch().light == Catch::Approx(design.light.error.oklch().light)
    );
    REQUIRE(overridden.metrics.item_height == Catch::Approx(21.0F));
    // 未覆盖的字段保持默认。
    REQUIRE(overridden.metrics.padding_x == Catch::Approx(initial.metrics.padding_x));
    REQUIRE(overridden.item_shortcut.color.approx_equals(initial.item_shortcut.color));

    // 主题切换：DesignSystem 的规则层同样作用到解析结果（守住 apply_rule 四步同步）。
    auto next = theme::default_design_system();
    next.components.dropdown_menu.rules.push_back(
        theme::DropdownMenuRecipeRule {
            .focus_fill = theme::ThemeColor::token(theme::ColorToken::warning),
            .metrics_padding_y = theme::ThemeScalar::literal(19.0F),
        }
    );
    harness.themes.apply(std::make_shared<const theme::DesignSystem>(std::move(next)));
    const auto themed = menu->resolved_style();
    REQUIRE(
        themed.focus_fill.oklch().light
        == Catch::Approx(harness.themes.design_system().light.warning.oklch().light)
    );
    REQUIRE(themed.metrics.padding_y == Catch::Approx(19.0F));
    // 实例覆盖在系统切换后保留并压过规则层。
    REQUIRE(themed.metrics.item_height == Catch::Approx(21.0F));
    REQUIRE(
        themed.item_label.color.oklch().light
        == Catch::Approx(harness.themes.design_system().light.error.oklch().light)
    );

    // 显式 NanTheme 覆盖（不再跟随系统切换）。先清掉实例覆盖，否则它会继续压过主题。
    menu->set_override(theme::DropdownMenuRecipeRule {});
    auto explicit_theme = theme::default_theme();
    explicit_theme.tokens.spacing.xs = 7.0F;
    menu->set_theme(explicit_theme);
    REQUIRE(menu->theme_ref().tokens.spacing.xs == Catch::Approx(7.0F));
    REQUIRE(menu->resolved_style().metrics.padding_x == Catch::Approx(7.0F));
}

TEST_CASE("dropdown menu recipe rule covers every field", "[dropdown-menu][theme][override]") {
    MenuHarness harness;
    harness.layout();
    auto* menu = harness.menu.get();
    const auto& ds = harness.themes.design_system();

    menu->set_override(
        theme::DropdownMenuRecipeRule {
            .item_label_color = theme::ThemeColor::token(theme::ColorToken::error),
            .item_label_font_size = theme::ThemeScalar::literal(11.0F),
            .item_shortcut_color = theme::ThemeColor::token(theme::ColorToken::warning),
            .item_shortcut_font_size = theme::ThemeScalar::literal(12.0F),
            .group_label_color = theme::ThemeColor::token(theme::ColorToken::success),
            .group_label_font_size = theme::ThemeScalar::literal(13.0F),
            .disabled_label = theme::ThemeColor::token(theme::ColorToken::info),
            .hover_fill = theme::ThemeColor::token(theme::ColorToken::primary),
            .focus_fill = theme::ThemeColor::token(theme::ColorToken::tertiary),
            .checked_indicator = theme::ThemeColor::token(theme::ColorToken::destructive),
            .separator = theme::ThemeColor::token(theme::ColorToken::ring),
            .metrics_item_height = theme::ThemeScalar::literal(41.0F),
            .metrics_padding_x = theme::ThemeScalar::literal(12.0F),
            .metrics_padding_y = theme::ThemeScalar::literal(13.0F),
            .metrics_gap = theme::ThemeScalar::literal(14.0F),
            .metrics_item_radius = theme::ThemeScalar::literal(15.0F),
            .metrics_separator_thickness = theme::ThemeScalar::literal(1.5F),
            .metrics_min_width = theme::ThemeScalar::literal(222.0F),
        }
    );

    const auto style = menu->resolved_style();
    REQUIRE(style.item_label.color.oklch().light == Catch::Approx(ds.light.error.oklch().light));
    REQUIRE(style.item_label.font_size == Catch::Approx(11.0F));
    REQUIRE(
        style.item_shortcut.color.oklch().light == Catch::Approx(ds.light.warning.oklch().light)
    );
    REQUIRE(style.item_shortcut.font_size == Catch::Approx(12.0F));
    REQUIRE(style.group_label.color.oklch().light == Catch::Approx(ds.light.success.oklch().light));
    REQUIRE(style.group_label.font_size == Catch::Approx(13.0F));
    REQUIRE(style.disabled_label.oklch().light == Catch::Approx(ds.light.info.oklch().light));
    REQUIRE(style.hover_fill.oklch().light == Catch::Approx(ds.light.primary.oklch().light));
    REQUIRE(style.focus_fill.oklch().light == Catch::Approx(ds.light.tertiary.oklch().light));
    REQUIRE(
        style.checked_indicator.oklch().light == Catch::Approx(ds.light.destructive.oklch().light)
    );
    REQUIRE(style.separator.oklch().light == Catch::Approx(ds.light.ring.oklch().light));
    REQUIRE(style.metrics.item_height == Catch::Approx(41.0F));
    REQUIRE(style.metrics.padding_x == Catch::Approx(12.0F));
    REQUIRE(style.metrics.padding_y == Catch::Approx(13.0F));
    REQUIRE(style.metrics.gap == Catch::Approx(14.0F));
    REQUIRE(style.metrics.item_radius == Catch::Approx(15.0F));
    REQUIRE(style.metrics.separator_thickness == Catch::Approx(1.5F));
    REQUIRE(style.metrics.min_width == Catch::Approx(222.0F));
}

TEST_CASE(
    "dropdown menu delegates placement and alignment to its popover",
    "[dropdown-menu][overlay]"
) {
    // 两条短条目：面板够矮，视口也留了上下翻转的空间。
    MenuHarness harness(
        {item("a", "Alpha"), item("b", "Beta")},
        foundation::NanPoint(120.0F, 200.0F)
    );
    harness.viewport = foundation::NanSize(360.0F, 420.0F);
    harness.menu->set_gap(16.0F);
    harness.layout();
    const auto anchor = harness.menu->global_bounds();

    harness.menu->open();
    harness.layout();
    auto* panel = harness.panel();
    REQUIRE(panel != nullptr);
    REQUIRE(
        panel->global_bounds().get_top() == Catch::Approx(anchor.get_bottom() + 16.0F).margin(1.0F)
    );

    harness.menu->set_placement(widget::OverlayPlacement::top);
    harness.layout();
    panel = harness.panel();
    REQUIRE(
        panel->global_bounds().get_bottom() == Catch::Approx(anchor.get_top() - 16.0F).margin(1.0F)
    );

    harness.menu->set_alignment(widget::OverlayAlignment::center);
    harness.layout();
    panel = harness.panel();
    REQUIRE(
        panel->global_bounds().get_center().get_x()
        == Catch::Approx(anchor.get_center().get_x()).margin(1.0F)
    );
    REQUIRE(harness.menu->is_open());
    REQUIRE(harness.host->overlay_count() == 1);
}

TEST_CASE("dropdown menu max list height validates input", "[dropdown-menu][scroll]") {
    auto menu = widget::DropdownMenu::create(nullptr, {});
    REQUIRE_THROWS_AS(menu->set_max_list_height(-1.0F), std::invalid_argument);
    menu->set_max_list_height(0.0F);
    REQUIRE(menu->max_list_height() == 0.0F);
}

TEST_CASE(
    "dropdown menu grows back after shrinking, preserves scroll across relayout, and reveals leading header",
    "[dropdown-menu][scroll][regression]"
) {
    std::vector<widget::MenuItem> items;
    items.push_back(widget::MenuItem {.label = "Group A", .kind = widget::MenuItemKind::label});
    for (int i = 0; i < 20; ++i) {
        items.push_back(
            widget::MenuItem {
                .id = "item-" + std::to_string(i),
                .label = "Item " + std::to_string(i),
            }
        );
    }
    MenuHarness harness(std::move(items));
    harness.layout();
    harness.menu->set_max_list_height(96.0F);
    harness.menu->open();
    harness.layout();

    auto* panel = harness.panel();
    REQUIRE(panel != nullptr);
    const float shrunk_h = panel->height();
    REQUIRE(shrunk_h <= 96.0F);

    // Growing max_list_height back must expand the panel without tearing down the portal.
    harness.menu->set_max_list_height(260.0F);
    harness.layout();
    panel = harness.panel();
    REQUIRE(panel != nullptr);
    REQUIRE(panel->height() > shrunk_h);
    REQUIRE(panel->height() <= 260.0F);

    // Scroll to the end then press Home: the leading group header ("Group A") must be visible at top.
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press)
    );
    harness.layout();
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::home, scene::KeyEvent::Action::press)
    );
    harness.layout();
    REQUIRE(harness.menu->active_index() == 1);
    // Re-measuring with loose constraints must not reset a scrolled offset to 0.
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press)
    );
    harness.layout();
    const auto* last_item =
        panel->get_child(0) != nullptr && panel->get_child(0)->child_count() > 20
        ? panel->get_child(0)->get_child(20)->as_control()
        : nullptr;
    REQUIRE(last_item != nullptr);
    const float last_y_before = last_item->position().get_y();
    (void)panel->measure_layout(foundation::NanLayoutConstraints::loose());
    harness.layout();
    REQUIRE(last_item->position().get_y() == Catch::Approx(last_y_before));

    // Close and reopen: scroll resets to the top so item 0/header is visible again.
    harness.menu->close();
    harness.layout();
    harness.menu->open();
    harness.layout();
    panel = harness.panel();
    REQUIRE(panel != nullptr);
    const auto* header_node =
        panel->get_child(0) != nullptr && panel->get_child(0)->child_count() > 0
        ? panel->get_child(0)->get_child(0)->as_control()
        : nullptr;
    REQUIRE(header_node != nullptr);
    REQUIRE(header_node->position().get_y() >= 0.0F);
}

TEST_CASE(
    "dropdown menu submenu safe-polygon defers diagonal crossing and commits on exit or timeout",
    "[dropdown-menu][submenu][pointer][safe-polygon]"
) {
    auto sub_a = item("sub-a", "Export", widget::MenuItemKind::submenu);
    sub_a.children = {
        item("pdf", "PDF Document"),
        item("png", "PNG Image"),
        item("svg", "SVG Vector"),
        item("webp", "WebP Image"),
    };
    auto sub_b = item("sub-b", "Share", widget::MenuItemKind::submenu);
    sub_b.children = {item("link", "Copy Link")};

    MenuHarness harness(
        {
            item("open", "Open"),
            std::move(sub_a),
            item("rename", "Rename"),
            std::move(sub_b),
            item("sep", "", widget::MenuItemKind::separator),
        },
        foundation::NanPoint(20.0F, 40.0F)
    );
    harness.viewport = foundation::NanSize(720.0F, 420.0F);
    auto* parent_surface = harness.open_and_layout();
    REQUIRE(parent_surface != nullptr);

    auto* sub_a_row = parent_surface->get_child(1)->as_control();
    auto* rename_row = parent_surface->get_child(2)->as_control();
    auto* sub_b_row = parent_surface->get_child(3)->as_control();
    REQUIRE(sub_a_row != nullptr);
    REQUIRE(rename_row != nullptr);
    REQUIRE(sub_b_row != nullptr);

    // 1. Hovering a submenu row opens it immediately.
    const auto sub_a_bounds = sub_a_row->global_bounds();
    const auto origin = foundation::NanPoint(
        sub_a_bounds.get_left() + sub_a_bounds.get_width() * 0.25F,
        sub_a_bounds.get_center().get_y()
    );
    harness.tree.dispatch_mouse_move(
        scene::MouseMoveEvent(origin, foundation::NanPoint(1.0F, 0.0F))
    );
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 2);
    auto* sub_panel = harness.panel(1);
    auto* sub_surface = harness.surface(1);
    REQUIRE(sub_panel != nullptr);
    REQUIRE(sub_surface != nullptr);
    REQUIRE(sub_panel->global_bounds().get_left() > origin.get_x());

    // 2. Diagonal move across "Rename" toward the open submenu stays inside the safe triangle:
    //    submenu remains open during the grace window.
    const auto rename_bounds = rename_row->global_bounds();
    const auto diagonal =
        foundation::NanPoint(sub_a_bounds.get_right() - 10.0F, rename_bounds.get_center().get_y());
    harness.tree.dispatch_mouse_move(scene::MouseMoveEvent(diagonal, diagonal - origin));
    harness.tree.process(0.10F);
    CHECK(harness.host->overlay_count() == 2);
    CHECK(harness.menu->active_index() == 1);

    SECTION("resting on a separator cancels the previous pending row") {
        const auto separator =
            parent_surface->get_child(4)->as_control()->global_bounds().get_center();
        harness.tree.dispatch_mouse_move(scene::MouseMoveEvent(separator, separator - diagonal));
        harness.tree.process(0.5F);
        harness.layout();
        CHECK(harness.host->overlay_count() == 2);
        CHECK(harness.menu->active_index() == 1);
    }
    SECTION("keyboard navigation supersedes pointer intent") {
        harness.tree.dispatch_key(
            scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
        );
        harness.tree.process(0.5F);
        harness.layout();
        CHECK(harness.host->overlay_count() == 2);
        CHECK(harness.menu->active_index() == 1);
    }
    SECTION("pointer navigation") {
        // 3. Entering the submenu cancels the pending close; further ticks keep the submenu open.
        const auto sub_item_center =
            sub_surface->get_child(2)->as_control()->global_bounds().get_center();
        harness.tree.dispatch_mouse_move(
            scene::MouseMoveEvent(sub_item_center, sub_item_center - diagonal)
        );
        harness.tree.process(0.50F);
        CHECK(harness.host->overlay_count() == 2);

        // 4. Return to Export, cross diagonally into Rename, then stop: grace timeout commits close.
        harness.tree.dispatch_mouse_move(scene::MouseMoveEvent(origin, origin - sub_item_center));
        harness.layout();
        REQUIRE(harness.host->overlay_count() == 2);

        harness.tree.dispatch_mouse_move(scene::MouseMoveEvent(diagonal, diagonal - origin));
        harness.tree.process(0.10F);
        CHECK(harness.host->overlay_count() == 2);
        harness.tree.process(0.25F);
        harness.layout();
        CHECK(harness.host->overlay_count() == 1);
        CHECK(harness.menu->active_index() == 2);

        // 5. Re-open Export, then move straight vertically down to Rename (outside triangle):
        //    closes immediately without waiting for timeout.
        harness.tree.dispatch_mouse_move(
            scene::MouseMoveEvent(origin, foundation::NanPoint(0.0F, -1.0F))
        );
        harness.layout();
        REQUIRE(harness.host->overlay_count() == 2);

        const auto straight_down =
            foundation::NanPoint(origin.get_x(), rename_bounds.get_center().get_y());
        harness.tree.dispatch_mouse_move(
            scene::MouseMoveEvent(straight_down, straight_down - origin)
        );
        harness.layout();
        CHECK(harness.host->overlay_count() == 1);
        CHECK(harness.menu->active_index() == 2);

        // 5b. Re-open Export, cross diagonally into Rename, then backtrack away from submenu:
        //     reversing direction cancels safe-polygon protection immediately.
        harness.tree.dispatch_mouse_move(scene::MouseMoveEvent(origin, origin - straight_down));
        harness.layout();
        REQUIRE(harness.host->overlay_count() == 2);

        harness.tree.dispatch_mouse_move(scene::MouseMoveEvent(diagonal, diagonal - origin));
        CHECK(harness.host->overlay_count() == 2);
        const auto backtrack =
            foundation::NanPoint(diagonal.get_x() - 24.0F, rename_bounds.get_center().get_y());
        harness.tree.dispatch_mouse_move(scene::MouseMoveEvent(backtrack, backtrack - diagonal));
        harness.layout();
        CHECK(harness.host->overlay_count() == 1);
        CHECK(harness.menu->active_index() == 2);

        // 6. Re-open Export, cross diagonally into Share (inside triangle), then wait for timeout:
        //    switches cleanly to Share's submenu.
        harness.tree.dispatch_mouse_move(scene::MouseMoveEvent(origin, origin - straight_down));
        harness.layout();
        REQUIRE(harness.host->overlay_count() == 2);

        const auto sub_b_bounds = sub_b_row->global_bounds();
        const auto diagonal_to_b = foundation::NanPoint(
            sub_b_bounds.get_right() - 8.0F,
            sub_b_bounds.get_center().get_y()
        );
        harness.tree.dispatch_mouse_move(
            scene::MouseMoveEvent(diagonal_to_b, diagonal_to_b - origin)
        );
        harness.tree.process(0.10F);
        CHECK(harness.menu->active_index() == 1);
        CHECK(harness.host->overlay_count() == 2);
        harness.tree.process(0.25F);
        harness.layout();
        CHECK(harness.menu->active_index() == 3);
        REQUIRE(harness.host->overlay_count() == 2);
        auto* switched_surface = harness.surface(1);
        REQUIRE(switched_surface != nullptr);
        CHECK(switched_surface->child_count() == 1);
    }
}

TEST_CASE(
    "dropdown menu submenu safe-polygon supports left-flipped submenus and immediate clicks",
    "[dropdown-menu][submenu][pointer][safe-polygon]"
) {
    auto sub = item("sub", "More", widget::MenuItemKind::submenu);
    sub.children = {
        item("one", "First Option"),
        item("two", "Second Option"),
        item("three", "Third Option"),
        item("four", "Fourth Option"),
    };

    // Place trigger near the right viewport edge so the submenu flips to the left side.
    MenuHarness harness(
        {
            std::move(sub),
            item("below", "Below Item"),
        },
        foundation::NanPoint(540.0F, 40.0F)
    );
    harness.viewport = foundation::NanSize(620.0F, 400.0F);
    std::vector<std::string> selected;
    harness.menu->set_on_select([&](const std::string_view id) { selected.emplace_back(id); });
    auto* parent_surface = harness.open_and_layout();
    REQUIRE(parent_surface != nullptr);

    auto* sub_row = parent_surface->get_child(0)->as_control();
    auto* below_row = parent_surface->get_child(1)->as_control();
    REQUIRE(sub_row != nullptr);
    REQUIRE(below_row != nullptr);

    const auto sub_bounds = sub_row->global_bounds();
    const auto origin = foundation::NanPoint(
        sub_bounds.get_right() - sub_bounds.get_width() * 0.25F,
        sub_bounds.get_center().get_y()
    );
    harness.tree.dispatch_mouse_move(
        scene::MouseMoveEvent(origin, foundation::NanPoint(-1.0F, 0.0F))
    );
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 2);
    auto* sub_panel = harness.panel(1);
    REQUIRE(sub_panel != nullptr);
    REQUIRE(sub_panel->global_bounds().get_right() < origin.get_x());

    // Diagonal move toward left-side submenu across "Below Item" stays protected.
    const auto below_bounds = below_row->global_bounds();
    const auto diagonal_left =
        foundation::NanPoint(sub_bounds.get_left() + 8.0F, below_bounds.get_center().get_y());
    harness.tree.dispatch_mouse_move(scene::MouseMoveEvent(diagonal_left, diagonal_left - origin));
    harness.tree.process(0.10F);
    CHECK(harness.host->overlay_count() == 2);
    CHECK(harness.menu->active_index() == 0);

    // Clicking "Below Item" while inside the safe triangle activates immediately without waiting.
    harness.tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            diagonal_left
        )
    );
    CHECK(selected == std::vector<std::string> {"below"});
    CHECK_FALSE(harness.menu->is_open());
    CHECK(harness.host->overlay_count() == 0);
}

TEST_CASE(
    "dropdown menu clears parent safe-polygon origin after entering submenu and allows empty-id submenu hover",
    "[dropdown-menu][submenu][pointer][safe-polygon]"
) {
    SECTION("returning from submenu to sibling row switches immediately without 280ms stall") {
        auto sub = item("sub", "Export", widget::MenuItemKind::submenu);
        sub.children = {
            item("pdf", "PDF Document"),
            item("png", "PNG Image"),
            item("svg", "SVG Vector"),
        };

        MenuHarness harness(
            {
                std::move(sub),
                item("rename", "Rename"),
            },
            foundation::NanPoint(20.0F, 40.0F)
        );
        harness.viewport = foundation::NanSize(720.0F, 420.0F);
        auto* parent_surface = harness.open_and_layout();
        REQUIRE(parent_surface != nullptr);

        auto* sub_row = parent_surface->get_child(0)->as_control();
        auto* rename_row = parent_surface->get_child(1)->as_control();
        REQUIRE(sub_row != nullptr);
        REQUIRE(rename_row != nullptr);

        const auto sub_bounds = sub_row->global_bounds();
        const auto origin = foundation::NanPoint(
            sub_bounds.get_left() + sub_bounds.get_width() * 0.25F,
            sub_bounds.get_center().get_y()
        );
        harness.tree.dispatch_mouse_move(
            scene::MouseMoveEvent(origin, foundation::NanPoint(1.0F, 0.0F))
        );
        harness.layout();
        REQUIRE(harness.host->overlay_count() == 2);

        // Move into the open submenu so the parent's safe-polygon state must be cleared.
        auto* sub_surface = harness.surface(1);
        REQUIRE(sub_surface != nullptr);
        const auto sub_item_center =
            sub_surface->get_child(1)->as_control()->global_bounds().get_center();
        harness.tree.dispatch_mouse_move(
            scene::MouseMoveEvent(sub_item_center, sub_item_center - origin)
        );
        REQUIRE(harness.host->overlay_count() == 2);

        // Move directly back to the right side of the sibling row (inside the old triangle):
        // must switch immediately instead of stalling in the stale safe-polygon.
        const auto rename_bounds = rename_row->global_bounds();
        const auto return_target = foundation::NanPoint(
            sub_bounds.get_right() - 10.0F,
            rename_bounds.get_center().get_y()
        );
        harness.tree.dispatch_mouse_move(
            scene::MouseMoveEvent(return_target, return_target - sub_item_center)
        );
        harness.layout();
        CHECK(harness.host->overlay_count() == 1);
        CHECK(harness.menu->active_index() == 1);
    }

    SECTION("empty-id submenu item still opens on hover when no submenu is open") {
        auto sub = item("", "Unnamed Submenu", widget::MenuItemKind::submenu);
        sub.children = {item("child", "Child")};

        MenuHarness harness({std::move(sub)}, foundation::NanPoint(20.0F, 40.0F));
        harness.viewport = foundation::NanSize(600.0F, 400.0F);
        auto* parent_surface = harness.open_and_layout();
        REQUIRE(parent_surface != nullptr);

        const auto row_center =
            parent_surface->get_child(0)->as_control()->global_bounds().get_center();
        harness.tree.dispatch_mouse_move(
            scene::MouseMoveEvent(row_center, foundation::NanPoint(1.0F, 0.0F))
        );
        harness.layout();
        CHECK(harness.host->overlay_count() == 2);
    }
}

TEST_CASE("dropdown menu has no highlight for structural rows", "[dropdown-menu][regression]") {
    MenuHarness harness({item("title", "Group", widget::MenuItemKind::label)});
    REQUIRE(harness.open_and_layout() != nullptr);
    CHECK(harness.menu->active_index() == -1);
}

TEST_CASE(
    "dropdown menu replaces open rows during process",
    "[dropdown-menu][mutation][regression]"
) {
    MenuHarness harness;
    REQUIRE(harness.open_and_layout() != nullptr);
    const auto height = harness.panel()->height();
    {
        auto phase = harness.tree.enter_phase(scene::FramePhase::process);
        harness.menu->set_items({item("one", "One")});
    }
    harness.tree.flush_tree_mutations();
    harness.layout();
    REQUIRE(harness.surface() != nullptr);
    CHECK(harness.surface()->child_count() == 1);
    CHECK(harness.panel()->height() < height);
    CHECK(harness.tree.focused_node() == harness.surface());
}

TEST_CASE(
    "dropdown menu survives owner release in on_close",
    "[dropdown-menu][callback][regression]"
) {
    auto menu = widget::DropdownMenu::create();
    std::weak_ptr weak = menu;
    menu->set_on_close([&] {
        auto observer = weak;
        menu.reset();
        CHECK_FALSE(observer.expired());
    });
    menu->open();
    menu->close();
    CHECK(weak.expired());
}

TEST_CASE(
    "dropdown menu deferred set_items reflects model immediately and cannot overwrite later sync update",
    "[dropdown-menu][mutation][regression]"
) {
    MenuHarness harness;
    REQUIRE(harness.open_and_layout() != nullptr);
    {
        auto phase = harness.tree.enter_phase(scene::FramePhase::process);
        harness.menu->set_items({item("stale", "Stale")});
        CHECK(harness.menu->item_count() == 1);
        CHECK(harness.menu->items()[0].id == "stale");
    }
    harness.menu->close();
    harness.menu->set_items({item("fresh-a", "Fresh A"), item("fresh-b", "Fresh B")});
    harness.tree.flush_tree_mutations();

    REQUIRE(harness.menu->item_count() == 2);
    CHECK(harness.menu->items()[0].id == "fresh-a");
    CHECK(harness.menu->items()[1].id == "fresh-b");
}
