#include "theme_test_support.hpp"
//
// Theme / Select tests.
//

#include <nandina/render/render_device.hpp>
#include <nandina/scene/overlay_host.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/select.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace nandina;

namespace
{
    class RecordingDevice final: public render::IRenderDevice {
    public:
        int rounded_rects = 0;
        int rects = 0;
        int text_calls = 0;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {
            ++rects;
        }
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
        ) override {}
        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
        }
        void draw_text(
            std::string_view,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {
            ++text_calls;
        }
    };
} // namespace

TEST_CASE("select resolves field, popup, and option tokens", "[select][theme]") {
    auto design = theme::default_design_system();
    const auto style = theme::resolve_select(
        design,
        theme::ColorAppearance::light,
        theme::SelectVisualState::normal
    );

    REQUIRE(
        style.container.fill.oklch().light == Catch::Approx(design.light.background.oklch().light)
    );
    REQUIRE(style.popup.fill.oklch().light == Catch::Approx(design.light.popover.oklch().light));
    REQUIRE(
        style.value.color.oklch().light == Catch::Approx(design.light.foreground.oklch().light)
    );
    REQUIRE(
        style.option_selected.color.oklch().light
        == Catch::Approx(design.light.accent_foreground.oklch().light)
    );
    REQUIRE(style.metrics.height == Catch::Approx(36.0F));
    REQUIRE(style.metrics.preferred_width == Catch::Approx(160.0F));
}

TEST_CASE("select disabled state scales field colors", "[select][theme]") {
    const auto design = theme::default_design_system();
    const auto normal = theme::resolve_select(
        design,
        theme::ColorAppearance::light,
        theme::SelectVisualState::normal
    );
    const auto disabled = theme::resolve_select(
        design,
        theme::ColorAppearance::light,
        theme::SelectVisualState::disabled
    );

    const float expected = design.tokens.opacity.disabled;
    REQUIRE(
        disabled.container.fill.alpha() == Catch::Approx(normal.container.fill.alpha() * expected)
    );
    REQUIRE(disabled.value.color.alpha() == Catch::Approx(normal.value.color.alpha() * expected));
}

TEST_CASE("select selects by index, clamps, and closes on select", "[select][value]") {
    auto select = widget::Select::create({"A", "B", "C"});
    REQUIRE(select->selected_index() == 0);
    REQUIRE(select->selected_label() == "A");

    select->open();
    REQUIRE(select->is_open());
    select->select(2);
    REQUIRE(select->selected_index() == 2);
    REQUIRE(select->selected_label() == "C");
    REQUIRE_FALSE(select->is_open());

    select->set_selected_index(99);
    REQUIRE(select->selected_index() == 2);
    select->set_selected_index(-1);
    REQUIRE(select->selected_index() == -1);
    REQUIRE_FALSE(select->has_selection());
    REQUIRE(select->selected_label().empty());
}

TEST_CASE("select keyboard opens, navigates, selects, and escapes", "[select][keyboard]") {
    auto select = widget::Select::create({"A", "B", "C"});
    scene::NanSceneTree tree;
    tree.set_root(select);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 48.0F)) >= 1);
    tree.set_focus(select.get());

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    ); // space 打开
    REQUIRE(select->is_open());

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    ); // down
    REQUIRE(select->selected_index() == 1);

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    ); // enter 选中
    REQUIRE(select->selected_index() == 1);
    REQUIRE_FALSE(select->is_open());

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    ); // 再打开
    REQUIRE(select->is_open());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::escape, scene::KeyEvent::Action::press)
    ); // escape
    REQUIRE_FALSE(select->is_open());
}

TEST_CASE("select exposes combobox semantics", "[select][semantics]") {
    auto select = widget::Select::create({"General", "Appearance"});
    scene::NanSceneTree tree;
    tree.set_root(select);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* node = tree.semantics_tree().find(select->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.role == semantics::Role::combobox);
    REQUIRE(node->properties.label == "General");

    select->set_selected_index(1);
    REQUIRE(tree.update_semantics());
    const auto* updated = tree.semantics_tree().find(select->semantics_id());
    REQUIRE(updated->properties.label == "Appearance");
}

TEST_CASE("select paints popup only when open", "[select][paint]") {
    auto select = widget::Select::create({"A", "B"});
    scene::NanSceneTree tree;
    tree.set_root(select);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 200.0F)) >= 1);

    RecordingDevice closed_dev;
    tree.draw(closed_dev);
    // 关闭：字段 + 箭头（无 popup）。字段填充 1 + 值文本 1。
    REQUIRE(closed_dev.rounded_rects == 1);
    REQUIRE(closed_dev.text_calls == 1);

    select->open();
    RecordingDevice open_dev;
    tree.draw(open_dev);
    // 打开：字段 + popup（2 填充）+ 值文本 + 2 选项文本。
    REQUIRE(open_dev.rounded_rects == 2);
    REQUIRE(open_dev.text_calls == 3);
}

TEST_CASE("select extends hit area to the popup when open", "[select][hit-test]") {
    auto select = widget::Select::create({"A", "B"});
    // 触发器高度 40、弹窗区 44..108（gap 4 + 两行 32）。
    const auto below_trigger = foundation::NanPoint(10.0F, 50.0F);
    REQUIRE_FALSE(select->contains_point(below_trigger)); // 关闭：只命中触发器

    select->open();
    REQUIRE(select->contains_point(below_trigger)); // 打开：弹窗区域可命中
}

TEST_CASE("BuildContext select synchronizes a selected-index signal", "[select][authoring]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto& selected = ui.signal<int>(0);
    auto select =
        ui.make<widget::Select>(selected, std::vector<std::string> {"A", "B", "C"}).build();

    REQUIRE(select->selected_index() == 0);
    select->select(2);
    REQUIRE(selected.peek() == 2);

    selected.set(1);
    REQUIRE(select->selected_index() == 1);
}

TEST_CASE("a select nested in another overlay closes with its host", "[select][overlay][nested]") {
    // 场景：Dialog（或任何浮层）打开时，里面的 Select 展开下拉。下拉必须登记为那个
    // 浮层的子层 —— 否则收起 Dialog 时下拉会留在屏幕上，并指向已经消失的锚点。
    auto host = scene::OverlayHost::create();
    auto host_content = std::make_shared<scene::NanControl>(foundation::NanSize(240.0F, 160.0F));
    auto select = widget::Select::create({"A", "B", "C"});

    // 把 select 放进一个由外层浮层承载的容器里，模拟"浮层内再展开"。
    auto panel = std::make_shared<scene::NanControl>(foundation::NanSize(200.0F, 120.0F));
    panel->add_child(select);
    auto host_handle = host->present(panel);
    host->set_content(host_content);

    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(320.0F, 240.0F)) >= 1);

    // select 位于外层浮层内 -> 查询结果应是那个浮层的 id。
    REQUIRE(host->overlay_containing(*select) == host_handle.id());

    select->open();
    REQUIRE(host->overlay_count() == 2);
    // 下拉的父层是承载它的浮层，且被登记为 nested_popup 层级。
    const auto child_ids = host->overlay_child_count(host_handle.id());
    REQUIRE(child_ids == 1);

    // 收起外层：下拉随之关闭。
    host_handle.close();
    REQUIRE(host->overlay_count() == 0);
    REQUIRE_FALSE(select->is_open());
}

TEST_CASE("mounted select presents its popup through the overlay host", "[select][overlay]") {
    auto host = scene::OverlayHost::create();
    auto select = widget::Select::create({"A", "B", "C"});
    host->set_content(select);
    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 160.0F)) >= 1);

    select->open();
    REQUIRE(host->overlay_count() == 1);
    auto* surface = host->layer_at(1)->layout_root();
    REQUIRE(surface != nullptr);
    REQUIRE(surface->child_count() == 1);
    auto* dismiss = surface->get_child(0)->as_control();
    REQUIRE(dismiss != nullptr);
    REQUIRE(dismiss->child_count() == 1);
    auto* popup = dismiss->get_child(0)->as_control();
    REQUIRE(popup != nullptr);
    const auto second_option = foundation::NanPoint(
        popup->global_bounds().get_left() + 10.0F,
        popup->global_bounds().get_top() + 48.0F
    );
    REQUIRE(tree.hit_test(second_option) == popup);

    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            second_option,
        }
    );
    REQUIRE(select->selected_index() == 1);
    REQUIRE_FALSE(select->is_open());
    REQUIRE(host->overlay_count() == 0);
}

TEST_CASE("mounted select dismisses when clicking outside its popup", "[select][overlay]") {
    auto host = scene::OverlayHost::create();
    auto select = widget::Select::create({"A", "B"});
    host->set_content(select);
    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 160.0F)) >= 1);

    select->open();
    REQUIRE(host->overlay_count() == 1);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 160.0F)) >= 1);
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(220.0F, 140.0F),
        }
    );
    REQUIRE_FALSE(select->is_open());
    REQUIRE(host->overlay_count() == 0);
}

TEST_CASE("BuildContext injects the window overlay service into select", "[select][overlay]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    auto host = scene::OverlayHost::create();
    host->set_content(std::make_shared<scene::NanControl>());
    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 160.0F)) >= 1);

    widget::BuildContext ui {graph, scope, themes, nullptr, host.get()};
    auto select = ui.make<widget::Select>(std::vector<std::string> {"A", "B"}).build();
    select->open();

    REQUIRE(select->is_open());
    REQUIRE(host->overlay_count() == 1);
    select->close();
    REQUIRE(host->overlay_count() == 0);
}

TEST_CASE("moving a select reuses its popup instead of rebuilding it", "[select][overlay]") {
    auto host = scene::OverlayHost::create();
    auto select = widget::Select::create({"A", "B", "C"});
    // Keep the select at its natural size inside a container: a sole content root
    // would be stretched to the whole viewport and mask the anchor movement.
    auto content = std::make_shared<scene::NanControl>(foundation::NanSize(240.0F, 240.0F));
    select->set_position(foundation::NanPoint(20.0F, 20.0F));
    content->add_child(select);
    content->add_child(std::make_shared<scene::NanControl>(foundation::NanSize(1.0F, 1.0F)));
    host->set_content(content);

    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 240.0F)) >= 1);

    select->open();
    auto* dismiss = host->layer_at(1)->layout_root()->get_child(0)->as_control();
    REQUIRE(dismiss != nullptr);
    auto* before = dismiss->get_child(0)->as_control();
    REQUIRE(before != nullptr);
    const auto before_top = before->global_bounds().get_top();

    // The anchor moves (scroll / re-layout); the same popup should follow it rather
    // than being torn down and rebuilt every frame.
    select->set_position(foundation::NanPoint(20.0F, 60.0F));
    select->on_process(0.016F);

    auto* after = dismiss->get_child(0)->as_control();
    REQUIRE(after == before);
    REQUIRE(after->global_bounds().get_top() > before_top);
}

TEST_CASE("releasing over the field keeps the popup open", "[select][overlay]") {
    auto host = scene::OverlayHost::create();
    auto select = widget::Select::create({"A", "B", "C"});
    // A sole content root would be stretched over the viewport, so keep the field at
    // its natural size: the release must land on the field, not on the popup.
    auto content = std::make_shared<scene::NanControl>(foundation::NanSize(240.0F, 240.0F));
    select->set_position(foundation::NanPoint(20.0F, 20.0F));
    content->add_child(select);
    content->add_child(std::make_shared<scene::NanControl>(foundation::NanSize(1.0F, 1.0F)));
    host->set_content(content);

    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 240.0F)) >= 1);

    const auto field = foundation::NanPoint(
        select->global_bounds().get_left() + 10.0F,
        select->global_bounds().get_top() + 10.0F
    );
    REQUIRE(select->global_bounds().contains_point(field));

    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            field,
        }
    );
    REQUIRE(select->is_open());
    REQUIRE(host->overlay_count() == 1);
    REQUIRE(tree.focused_node() == select.get());

    // Real frames lay out between the press and the release, which is what makes the
    // overlay surface hit-testable under the pointer by the time the button comes up.
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 240.0F)) >= 1);

    // The button comes up over the field the user just clicked. The pointer is now over
    // the overlay surface, but that must not move focus off the field and tear the
    // popup down before the user can pick an option.
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            field,
        }
    );
    REQUIRE(select->is_open());
    REQUIRE(host->overlay_count() == 1);
    REQUIRE(tree.focused_node() == select.get());
}

TEST_CASE("selecting an option while the field holds focus", "[select][overlay]") {
    auto host = scene::OverlayHost::create();
    auto select = widget::Select::create({"A", "B", "C"});
    host->set_content(select);
    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 200.0F)) >= 1);

    // A real interaction focuses the field first (the click on it) and then clicks an
    // option, so the focus change and the option click land in the same dispatch.
    tree.set_focus(select.get());
    select->open();
    REQUIRE(host->overlay_count() == 1);

    auto* dismiss = host->layer_at(1)->layout_root()->get_child(0)->as_control();
    REQUIRE(dismiss != nullptr);
    auto* popup = dismiss->get_child(0)->as_control();
    REQUIRE(popup != nullptr);
    const auto option = foundation::NanPoint(
        popup->global_bounds().get_left() + 10.0F,
        popup->global_bounds().get_top() + 48.0F
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            option,
        }
    );

    REQUIRE(select->selected_index() == 1);
    REQUIRE_FALSE(select->is_open());
    REQUIRE(host->overlay_count() == 0);
    // The field keeps focus, the way it did while the popup was drawn inside it.
    REQUIRE(tree.focused_node() == select.get());
}

TEST_CASE("select popup supports home, end and typeahead", "[select][keyboard]") {
    auto select = widget::Select::create({"Alpha", "Bravo", "Charlie", "Avocado"});
    scene::NanSceneTree tree;
    tree.set_root(select);
    REQUIRE(tree.layout_root(foundation::NanSize(220.0F, 48.0F)) >= 1);
    tree.set_focus(select.get());

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    ); // space 打开
    REQUIRE(select->is_open());

    // Home / End 由共享漫游设施提供。
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press)
    ); // end
    REQUIRE(select->selected_index() == 3);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::home, scene::KeyEvent::Action::press)
    ); // home
    REQUIRE(select->selected_index() == 0);

    // typeahead：当前在 Alpha(0)，按 b 跳到 Bravo。
    tree.dispatch_text_input(scene::TextInputEvent("b"));
    REQUIRE(select->selected_index() == 1);

    // 前缀累积：a + v 命中 Avocado。
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::home, scene::KeyEvent::Action::press)
    ); // 回到 Alpha
    REQUIRE(select->selected_index() == 0);
    tree.dispatch_text_input(scene::TextInputEvent("a"));
    tree.dispatch_text_input(scene::TextInputEvent("v"));
    REQUIRE(select->selected_index() == 3);
}

TEST_CASE(
    "select keyboard navigation notifies once on confirm and reverts preview on cancel",
    "[select][keyboard][events]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    auto& bound_index = ui.signal<int>(0);
    auto select =
        ui.make<widget::Select>(bound_index, std::vector<std::string> {"Alpha", "Bravo", "Charlie"})
            .build();

    std::vector<int> callback_values;
    std::vector<int> event_values;
    select->set_on_change([&](const int idx) { callback_values.push_back(idx); });
    auto sub =
        select->selection_changed().subscribe([&](const int idx) { event_values.push_back(idx); });

    scene::NanSceneTree tree;
    tree.set_root(select);
    REQUIRE(tree.layout_root(foundation::NanSize(220.0F, 48.0F)) >= 1);
    tree.set_focus(select.get());

    // 1. Open -> Down (preview only, no event yet) -> Enter confirms and notifies once.
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    );
    REQUIRE(select->is_open());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(select->selected_index() == 1);
    CHECK(callback_values.empty());
    CHECK(event_values.empty());
    CHECK(bound_index.peek() == 0);

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );
    REQUIRE_FALSE(select->is_open());
    REQUIRE(select->selected_index() == 1);
    CHECK(callback_values == std::vector<int> {1});
    CHECK(event_values == std::vector<int> {1});
    CHECK(bound_index.peek() == 1);

    // 2. Open -> Down -> Space confirms and notifies once.
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );
    REQUIRE(select->is_open());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(select->selected_index() == 2);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    );
    REQUIRE_FALSE(select->is_open());
    CHECK(select->selected_index() == 2);
    CHECK(callback_values == std::vector<int> {1, 2});
    CHECK(event_values == std::vector<int> {1, 2});
    CHECK(bound_index.peek() == 2);

    // 3. Open -> typeahead ("a" -> 0) -> Enter confirms and notifies once.
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    );
    tree.dispatch_text_input(scene::TextInputEvent("a"));
    REQUIRE(select->selected_index() == 0);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );
    CHECK(select->selected_index() == 0);
    CHECK(callback_values == std::vector<int> {1, 2, 0});
    CHECK(event_values == std::vector<int> {1, 2, 0});
    CHECK(bound_index.peek() == 0);

    // 4. Open -> Down -> Up (back to committed 0) -> Enter emits nothing.
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    );
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::up, scene::KeyEvent::Action::press));
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );
    CHECK(select->selected_index() == 0);
    CHECK(callback_values == std::vector<int> {1, 2, 0});
    CHECK(event_values == std::vector<int> {1, 2, 0});

    // 5. Open -> Down (preview 1) -> Escape cancels and reverts to committed 0 without notifying.
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    );
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(select->selected_index() == 1);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::escape, scene::KeyEvent::Action::press)
    );
    REQUIRE_FALSE(select->is_open());
    CHECK(select->selected_index() == 0);
    CHECK(bound_index.peek() == 0);
    CHECK(callback_values == std::vector<int> {1, 2, 0});
    CHECK(event_values == std::vector<int> {1, 2, 0});

    // 6. Open -> Down (preview 1) -> external programmatic set_selected_index(2) -> Escape keeps 2.
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::space, scene::KeyEvent::Action::press)
    );
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    select->set_selected_index(2);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::escape, scene::KeyEvent::Action::press)
    );
    CHECK(select->selected_index() == 2);
}

TEST_CASE(
    "mounted select clicking previewed option notifies once and outside click reverts preview",
    "[select][overlay][events]"
) {
    auto host = scene::OverlayHost::create();
    auto select = widget::Select::create({"A", "B", "C"});
    auto content = std::make_shared<scene::NanControl>(foundation::NanSize(240.0F, 200.0F));
    content->add_child(select);
    content->add_child(std::make_shared<scene::NanControl>(foundation::NanSize(1.0F, 1.0F)));
    host->set_content(content);
    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 200.0F)) >= 1);

    std::vector<int> notified;
    select->set_on_change([&](const int idx) { notified.push_back(idx); });

    // Open -> keyboard Down (preview = 1) -> click option 1 must still emit 1 once.
    tree.set_focus(select.get());
    select->open();
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(select->selected_index() == 1);
    CHECK(notified.empty());

    auto* dismiss = host->layer_at(1)->layout_root()->get_child(0)->as_control();
    REQUIRE(dismiss != nullptr);
    auto* popup = dismiss->get_child(0)->as_control();
    REQUIRE(popup != nullptr);
    const auto second_option = foundation::NanPoint(
        popup->global_bounds().get_left() + 10.0F,
        popup->global_bounds().get_top() + 48.0F
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            second_option,
        }
    );
    CHECK_FALSE(select->is_open());
    CHECK(select->selected_index() == 1);
    CHECK(notified == std::vector<int> {1});

    // Open (committed = 1) -> keyboard Down (preview = 2) -> click outside reverts to 1 silently.
    select->open();
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(select->selected_index() == 2);
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(230.0F, 190.0F),
        }
    );
    CHECK_FALSE(select->is_open());
    CHECK(select->selected_index() == 1);
    CHECK(notified == std::vector<int> {1});

    // Focus leave while open reverts uncommitted preview silently.
    tree.set_focus(select.get());
    select->open();
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(select->selected_index() == 2);
    tree.set_focus(nullptr);
    CHECK_FALSE(select->is_open());
    CHECK(select->selected_index() == 1);
    CHECK(notified == std::vector<int> {1});

    // Disabling while open reverts uncommitted preview silently.
    tree.set_focus(select.get());
    select->open();
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(select->selected_index() == 2);
    select->set_disabled(true);
    CHECK_FALSE(select->is_open());
    CHECK(select->selected_index() == 1);
    CHECK(notified == std::vector<int> {1});
    select->set_disabled(false);

    // Exiting the scene tree while open closes and reverts preview silently.
    tree.set_focus(select.get());
    select->open();
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(select->selected_index() == 2);
    content->remove_child(*select);
    CHECK_FALSE(select->is_open());
    CHECK(host->overlay_count() == 0);
    CHECK(select->selected_index() == 1);
    CHECK(notified == std::vector<int> {1});
}

TEST_CASE(
    "select on_change releasing owner keeps selection_changed safe",
    "[select][events][lifecycle]"
) {
    auto select = widget::Select::create({"A", "B"});
    std::vector<int> event_values;
    auto sub =
        select->selection_changed().subscribe([&](const int idx) { event_values.push_back(idx); });
    select->set_on_change([&select](const int) { select.reset(); });

    select->open();
    select->select(1);
    CHECK(select == nullptr);
    CHECK(event_values == std::vector<int> {1});
}

TEST_CASE(
    "inline select trigger click reverts preview, original option click stays silent, and close "
    "resets typeahead",
    "[select][inline][events]"
) {
    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(240.0F, 240.0F));
    auto select = widget::Select::create({"Avocado", "Banana", "Cherry"});
    select->set_selected_index(2);
    root->add_child(select);
    scene::NanSceneTree tree;
    tree.set_root(root);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 240.0F)) >= 1);

    std::vector<int> notified;
    select->set_on_change([&](const int idx) { notified.push_back(idx); });

    // 1. Inline mode (no OverlayHost): open -> Up (preview 1) -> click trigger center (y=18)
    //    must close and revert to 2 silently (must not hit option 0 via negative truncation).
    tree.set_focus(select.get());
    select->open();
    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::up, scene::KeyEvent::Action::press));
    REQUIRE(select->selected_index() == 1);
    const auto field_center = foundation::NanPoint(
        select->global_bounds().get_left() + 10.0F,
        select->global_bounds().get_top() + 18.0F
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            field_center,
        }
    );
    CHECK_FALSE(select->is_open());
    CHECK(select->selected_index() == 2);
    CHECK(notified.empty());

    // 2. Open -> Up (preview 1) -> click original committed option 2 -> closes silently.
    select->open();
    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::up, scene::KeyEvent::Action::press));
    REQUIRE(select->selected_index() == 1);
    const auto third_option = foundation::NanPoint(
        select->global_bounds().get_left() + 10.0F,
        select->global_bounds().get_top() + 40.0F + 32.0F * 2.0F + 10.0F
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            third_option,
        }
    );
    CHECK_FALSE(select->is_open());
    CHECK(select->selected_index() == 2);
    CHECK(notified.empty());

    // 3. Close clears typeahead buffer so reopening immediately starts a fresh prefix.
    select->open();
    tree.dispatch_text_input(scene::TextInputEvent("a"));
    REQUIRE(select->selected_index() == 0);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::escape, scene::KeyEvent::Action::press)
    );
    REQUIRE(select->selected_index() == 2);

    select->open();
    tree.dispatch_text_input(scene::TextInputEvent("b"));
    CHECK(select->selected_index() == 1);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::escape, scene::KeyEvent::Action::press)
    );
    CHECK(select->selected_index() == 2);

    // 4. Shrinking set_options while open clamps committed baseline safely.
    select->open();
    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::up, scene::KeyEvent::Action::press));
    select->set_options({"Only"});
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::escape, scene::KeyEvent::Action::press)
    );
    CHECK(select->selected_index() == 0);
    CHECK(notified.empty());
}

TEST_CASE(
    "select executes semantics activate, increment, decrement, set_value and reports expanded",
    "[select][semantics][action]"
) {
    auto select = widget::Select::create({"Alpha", "Beta", "Gamma"});
    std::vector<int> changes;
    select->set_on_change([&](const int idx) { changes.push_back(idx); });

    scene::NanSceneTree tree;
    tree.set_root(select);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 80.0F)) >= 1);
    REQUIRE(tree.update_semantics());

    const auto* node = tree.semantics_tree().find(select->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.state.expanded == false);
    CHECK(semantics::supports(node->properties.actions, semantics::Action::focus));
    CHECK(semantics::supports(node->properties.actions, semantics::Action::activate));
    CHECK(semantics::supports(node->properties.actions, semantics::Action::increment));
    CHECK(semantics::supports(node->properties.actions, semantics::Action::decrement));
    CHECK(semantics::supports(node->properties.actions, semantics::Action::set_value));

    CHECK(tree.perform_semantics_action(select->semantics_id(), {semantics::Action::activate}));
    CHECK(select->is_open());
    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(select->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.state.expanded == true);

    CHECK(tree.perform_semantics_action(select->semantics_id(), {semantics::Action::activate}));
    CHECK_FALSE(select->is_open());

    CHECK(tree.perform_semantics_action(select->semantics_id(), {semantics::Action::increment}));
    CHECK(select->selected_index() == 1);

    CHECK(
        tree.perform_semantics_action(select->semantics_id(), {semantics::Action::set_value, "2"})
    );
    CHECK(select->selected_index() == 2);

    CHECK(tree.perform_semantics_action(select->semantics_id(), {semantics::Action::decrement}));
    CHECK(select->selected_index() == 1);

    CHECK_FALSE(
        tree.perform_semantics_action(select->semantics_id(), {semantics::Action::set_value, "bad"})
    );
    CHECK(changes == std::vector<int> {1, 2, 1});

    select->set_disabled(true);
    CHECK_FALSE(
        tree.perform_semantics_action(select->semantics_id(), {semantics::Action::activate})
    );
    select->set_disabled(false);

    // Emptying options while focused and open closes popup, clears expanded, and releases focus.
    tree.set_focus(select.get());
    select->open();
    REQUIRE(select->is_open());
    REQUIRE(tree.focused_node() == select.get());
    select->set_options({});
    CHECK_FALSE(select->is_open());
    CHECK(tree.focused_node() == nullptr);
    select->open();
    CHECK_FALSE(select->is_open());
    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(select->semantics_id());
    REQUIRE(node != nullptr);
    CHECK_FALSE(node->properties.state.focusable);
    CHECK(node->properties.state.expanded == false);
    CHECK(node->properties.actions == semantics::Action::none);
}

TEST_CASE("select supports placeholder and a no-selection state", "[select][placeholder]") {
    auto select = widget::Select::create({"Alpha", "Bravo", "Charlie"});
    select->set_placeholder("Choose one");
    select->clear_selection();
    REQUIRE(select->selected_index() == -1);
    REQUIRE_FALSE(select->has_selection());
    REQUIRE(select->selected_label().empty());
    REQUIRE(select->placeholder() == "Choose one");

    // Empty construction -> later set_options keeps the no-selection/placeholder state.
    auto empty = widget::Select::create({});
    REQUIRE(empty->selected_index() == -1);
    empty->set_placeholder("Pick");
    empty->set_options({"One", "Two"});
    REQUIRE(empty->selected_index() == -1);
    REQUIRE_FALSE(empty->has_selection());

    // Open with no committed value previews the first option; cancel restores none.
    select->open();
    REQUIRE(select->is_open());
    REQUIRE(select->selected_index() == 0);
    select->close();
    REQUIRE(select->selected_index() == -1);
    REQUIRE_FALSE(select->has_selection());

    // Commit path fires once and closes; a programmatic clear stays silent.
    int changes = 0;
    select->set_on_change([&changes](int) { ++changes; });
    select->open();
    select->select(1);
    REQUIRE(select->selected_index() == 1);
    REQUIRE(changes == 1);
    REQUIRE_FALSE(select->is_open());
    select->clear_selection();
    REQUIRE(select->selected_index() == -1);
    REQUIRE(changes == 1);
}

TEST_CASE(
    "select no-selection semantics/actions and closed arrow keys follow the contract",
    "[select][placeholder][semantics]"
) {
    auto select = widget::Select::create({"Alpha", "Bravo", "Charlie"});
    select->set_placeholder("Choose one");
    select->clear_selection();
    scene::NanSceneTree tree;
    tree.set_root(select);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 48.0F)) >= 1);
    REQUIRE(tree.update_semantics());
    auto* node = tree.semantics_tree().find(select->semantics_id());
    REQUIRE(node != nullptr);
    REQUIRE(node->properties.label == "Choose one");
    REQUIRE(node->properties.value.empty());
    REQUIRE_FALSE(tree.perform_semantics_action(
        select->semantics_id(),
        {.action = semantics::Action::set_value, .value = ""}
    ));

    tree.set_focus(select.get());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(select->selected_index() == 0);
    select->clear_selection();
    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::up, scene::KeyEvent::Action::press));
    REQUIRE(select->selected_index() == 2);
    select->clear_selection();
    REQUIRE(tree.perform_semantics_action(
        select->semantics_id(),
        {.action = semantics::Action::increment}
    ));
    REQUIRE(select->selected_index() == 0);
    select->clear_selection();
    REQUIRE(tree.perform_semantics_action(
        select->semantics_id(),
        {.action = semantics::Action::decrement}
    ));
    REQUIRE(select->selected_index() == 2);
}

TEST_CASE("select trigger exposes hover/pressed visual states", "[select][state]") {
    auto select = widget::Select::create({"A", "B"});
    scene::NanSceneTree tree;
    tree.set_root(select);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 48.0F)) >= 1);

    const auto field = select->global_bounds().get_center();
    tree.dispatch_mouse_move(scene::MouseMoveEvent(field, foundation::NanPoint {}));
    REQUIRE(theme::has_select_state(select->visual_state(), theme::SelectVisualState::hovered));
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            field,
        }
    );
    REQUIRE(theme::has_select_state(select->visual_state(), theme::SelectVisualState::pressed));
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            field,
        }
    );
    REQUIRE_FALSE(
        theme::has_select_state(select->visual_state(), theme::SelectVisualState::pressed)
    );
    REQUIRE(select->is_open());
}

TEST_CASE(
    "select scrolls long popup lists and keeps the committed selection reachable",
    "[select][scroll]"
) {
    std::vector<std::string> options;
    options.reserve(50);
    for (int i = 0; i < 50; ++i) {
        options.push_back("Option " + std::to_string(i));
    }
    auto host = scene::OverlayHost::create();
    auto select = widget::Select::create(std::move(options));
    select->set_max_list_height(80.0F);
    select->set_selected_index(40);
    host->set_content(select);
    scene::NanSceneTree tree;
    tree.set_root(host);
    REQUIRE(tree.layout_root(foundation::NanSize(300.0F, 240.0F)) >= 1);
    tree.set_focus(select.get());
    select->open();
    REQUIRE(tree.layout_root(foundation::NanSize(300.0F, 240.0F)) >= 1);
    REQUIRE(host->overlay_count() == 1);

    auto* dismiss = host->layer_at(1)->layout_root()->get_child(0)->as_control();
    REQUIRE(dismiss != nullptr);
    auto* popup = dismiss->get_child(0)->as_control();
    REQUIRE(popup != nullptr);
    REQUIRE(popup->height() <= 80.0F);
    // Opening with index 40 scrolls that option into view instead of starting at row 0.
    REQUIRE(select->selected_index() == 40);

    const auto center = popup->global_bounds().get_center();
    tree.dispatch_mouse_wheel(scene::MouseWheelEvent(center, foundation::NanPoint(0.0F, -2.0F)));
    REQUIRE(popup->height() <= 80.0F);
    REQUIRE(popup->height() > 0.0F);
    (void)tree.layout_root(foundation::NanSize(300.0F, 240.0F));
    REQUIRE(popup->height() <= 80.0F);

    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press));
    REQUIRE(select->selected_index() == 49);
}

TEST_CASE(
    "select tree fallback scrolls and hits options with offset",
    "[select][scroll][fallback]"
) {
    std::vector<std::string> options;
    for (int i = 0; i < 20; ++i) {
        options.push_back("Option " + std::to_string(i));
    }
    auto select = widget::Select::create(std::move(options));
    select->set_max_list_height(72.0F);
    scene::NanSceneTree tree;
    tree.set_root(select);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 200.0F)) >= 1);
    select->open();
    REQUIRE(select->is_open());
    const auto style = select->resolved_style();
    const auto popup_top =
        select->global_bounds().get_top() + style.metrics.height + style.metrics.gap;
    const auto center =
        foundation::NanPoint(select->global_bounds().get_left() + 20.0F, popup_top + 20.0F);
    tree.dispatch_mouse_wheel(scene::MouseWheelEvent(center, foundation::NanPoint(0.0F, -1.0F)));
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 200.0F)) >= 1);
    // Click within the clipped popup still resolves to a real option after the offset.
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            center,
        }
    );
    REQUIRE_FALSE(select->is_open());
}

TEST_CASE("select option hover highlights independently from the preview", "[select][hover]") {
    auto select = widget::Select::create({"Alpha", "Bravo", "Charlie"});
    scene::NanSceneTree tree;
    tree.set_root(select);
    REQUIRE(tree.layout_root(foundation::NanSize(220.0F, 220.0F)) >= 1);
    select->open();
    (void)tree.layout_root(foundation::NanSize(220.0F, 220.0F));
    REQUIRE(select->selected_index() == 0);

    RecordingDevice before;
    tree.draw(before);
    const auto style = select->resolved_style();
    const auto popup_top =
        select->global_bounds().get_top() + style.metrics.height + style.metrics.gap;
    const auto row = style.metrics.min_height;
    const auto second_row =
        foundation::NanPoint(select->global_bounds().get_left() + 10.0F, popup_top + row * 1.5F);
    tree.dispatch_mouse_move(scene::MouseMoveEvent(second_row, foundation::NanPoint {}));
    RecordingDevice after;
    tree.draw(after);
    REQUIRE(after.rects > before.rects);
    // Hover only paints; it must not commit/preview the second row.
    REQUIRE(select->selected_index() == 0);
}

TEST_CASE("select rejects invalid max list heights", "[select][scroll]") {
    auto select = widget::Select::create({"A"});
    REQUIRE_THROWS_AS(select->set_max_list_height(-1.0F), std::invalid_argument);
    REQUIRE_THROWS_AS(
        select->set_max_list_height(std::numeric_limits<float>::infinity()),
        std::invalid_argument
    );
    select->set_max_list_height(0.0F);
    REQUIRE(select->max_list_height() == 0.0F);
}

TEST_CASE(
    "select closed Up/Down opens without overwriting an existing selection, and reveals row 40 on open",
    "[select][scroll][regression]"
) {
    std::vector<std::string> options;
    for (int i = 0; i < 50; ++i) {
        options.push_back("Opt " + std::to_string(i));
    }
    auto select = widget::Select::create(options);
    select->set_selected_index(10);
    select->set_max_list_height(120.0F);
    int changes = 0;
    select->set_on_change([&](int) { ++changes; });

    scene::NanSceneTree tree;
    tree.set_root(select);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 260.0F)) >= 1);
    tree.set_focus(select.get());

    // Closed with existing selection: Down opens the popup without jumping back to 0.
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(select->is_open());
    REQUIRE(select->selected_index() == 10);
    REQUIRE(changes == 0);
    select->close();

    // Opening with row 40 selected must reveal row 40 in-tree so clicking the visible
    // popup hits a high-indexed option instead of row 0.
    select->set_selected_index(40);
    select->open();
    (void)tree.layout_root(foundation::NanSize(240.0F, 260.0F));
    const auto style = select->resolved_style();
    const float popup_top =
        select->global_bounds().get_top() + style.metrics.height + style.metrics.gap;
    const float bottom_row_y = popup_top + 120.0F - style.metrics.min_height * 0.5F;
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(select->global_bounds().get_left() + 12.0F, bottom_row_y),
        }
    );
    REQUIRE_FALSE(select->is_open());
    REQUIRE(select->selected_index() == 40);

    // Programmatic set_selected_index(-1) while open syncs the committed baseline so Escape
    // keeps unselected instead of reverting to 40.
    select->open();
    select->set_selected_index(-1);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::escape, scene::KeyEvent::Action::press)
    );
    REQUIRE_FALSE(select->is_open());
    REQUIRE(select->selected_index() == -1);
}

TEST_CASE("select rebuilt options inherit text pipeline", "[select][text][pipeline]") {
    class SpyRenderer final: public text::ITextLayoutRenderer {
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

    SpyRenderer renderer;
    scene::NanSceneTree tree;
    tree.set_default_text_pipeline({
        .backend = &text::deterministic_text_layout_backend(),
        .renderer = &renderer,
    });

    auto select = widget::Select::create({"Old"});
    tree.set_root(select);
    select->set_options({"Alpha", "Beta", "Gamma"});
    select->open();
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 260.0F)) >= 1);

    RecordingDevice device;
    tree.draw(device);
    CHECK(device.text_calls == 0);
    // 1 trigger value text + 3 inline popup option texts = 4 draws.
    CHECK(renderer.draws == 4);
}

TEST_CASE("select pages using replacement options before paint", "[select][scroll][regression]") {
    auto select = widget::Select::create({"Old"});
    scene::NanSceneTree tree;
    tree.set_root(select);
    (void)tree.layout_root(foundation::NanSize(240.0F, 260.0F));
    tree.set_focus(select.get());
    select->open();
    select->set_options({"One", "Two", "Three"});
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::page_down, scene::KeyEvent::Action::press)
    );
    CHECK(select->selected_index() == 2);
}
