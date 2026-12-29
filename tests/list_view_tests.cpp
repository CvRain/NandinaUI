// list_view_tests — 批 5 新虚拟化 ListView（IRowModel + IItemDelegate + SelectionModel<RowId>）。
//
// 覆盖：窗口物化上限、滚动换窗与行重建、data_changed 复用、delegate 变化重建、
// 指针 replace/toggle/extend、程序化选择与未知身份、reset 保留身份、键盘单/多选
// 行为、Enter 激活、首布局前 scroll_to_row 挂起、行高校验、模型令牌校验与主题 revision。
#include <nandina/reactive/graph.hpp>
#include <nandina/reactive/scope.hpp>
#include <nandina/scene/input_event.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/build_context.hpp>
#include <nandina/widget/builtin_component_traits.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/layout.hpp>
#include <nandina/widget/list_view.hpp>
#include <nandina/widget/scroll_view.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace nandina;

namespace
{
    class TestModel final: public widget::TypedRowModelBase<TestModel> {
    public:
        std::vector<std::string> names;
        std::vector<widget::RowId> ids;

        [[nodiscard]] auto row_count() const noexcept -> std::size_t override {
            return names.size();
        }
        [[nodiscard]] auto row_id(const std::size_t row) const -> widget::RowId override {
            return ids.at(row);
        }

        void reset(std::vector<std::string> next_names, const std::uint64_t first_id) {
            names = std::move(next_names);
            ids.clear();
            ids.reserve(names.size());
            for (std::size_t index = 0; index < names.size(); ++index) {
                ids.push_back(widget::RowId {.value = first_id + index});
            }
            notify_reset();
        }
        void change(const widget::RowRange range) {
            notify_data_changed(range);
        }
    };

    class OtherModel final: public widget::TypedRowModelBase<OtherModel> {
    public:
        [[nodiscard]] auto row_count() const noexcept -> std::size_t override {
            return 0;
        }
        [[nodiscard]] auto row_id(std::size_t) const -> widget::RowId override {
            return {};
        }
    };

    struct StateRecord {
        bool selected = false;
        bool current = false;
        bool hovered = false;
        bool enabled = true;
        std::uint64_t theme_revision = 0;
    };

    class TestDelegate final: public widget::TypedItemDelegate<TestModel> {
    public:
        std::size_t created = 0;
        std::size_t updated = 0;
        std::unordered_map<std::uint64_t, StateRecord> states;

    protected:
        auto create_typed(
            const widget::BuildContext& ui,
            const TestModel& model,
            const widget::ItemBinding& binding
        ) -> std::shared_ptr<scene::NanControl> override {
            ++created;
            record(binding);
            auto label =
                widget::Label::create(ui.graph(), model.names.at(binding.model_row), ui.theme());
            label->set_typography_role(theme::TypographyRole::label);
            return label;
        }
        void update_typed(
            scene::NanControl& control,
            const TestModel& model,
            const widget::ItemBinding& binding
        ) override {
            ++updated;
            record(binding);
            static_cast<widget::Label&>(control).set_text(model.names.at(binding.model_row));
        }

    private:
        void record(const widget::ItemBinding& binding) {
            states[binding.row.value] = StateRecord {
                .selected = binding.state.selected,
                .current = binding.state.current,
                .hovered = binding.state.hovered,
                .enabled = binding.state.enabled,
                .theme_revision = binding.state.theme_revision,
            };
        }
    };

    class OtherDelegate final: public widget::TypedItemDelegate<OtherModel> {
    protected:
        auto
        create_typed(const widget::BuildContext& ui, const OtherModel&, const widget::ItemBinding&)
            -> std::shared_ptr<scene::NanControl> override {
            return widget::Label::create(ui.graph(), "", ui.theme());
        }
        void
        update_typed(scene::NanControl&, const OtherModel&, const widget::ItemBinding&) override {}
    };

    struct Fixture {
        reactive::Graph graph;
        reactive::ReactiveScope scope {graph};
        theme::ThemeManager themes;
        widget::BuildContext ui {graph, scope, themes};
    };

    struct Harness {
        std::shared_ptr<widget::ListView> list;
        std::shared_ptr<TestDelegate> delegate;
    };

    auto make_names(const std::size_t count) -> std::vector<std::string> {
        std::vector<std::string> names;
        names.reserve(count);
        for (std::size_t index = 0; index < count; ++index) {
            names.push_back("n" + std::to_string(index));
        }
        return names;
    }

    auto make_harness(
        Fixture& fixture,
        TestModel& model,
        const std::size_t rows = 1000,
        const widget::SelectionMode mode = widget::SelectionMode::multiple,
        const float row_height = 32.0F
    ) -> Harness {
        model.reset(make_names(rows), 1);
        auto list = widget::ListView::create(fixture.ui, mode, row_height);
        auto delegate = std::make_shared<TestDelegate>();
        list->set_delegate(delegate);
        list->set_model(std::shared_ptr<widget::IRowModel>(&model, [](widget::IRowModel*) {}));
        return Harness {.list = std::move(list), .delegate = std::move(delegate)};
    }

    auto mount(const std::shared_ptr<widget::ListView>& list)
        -> std::unique_ptr<scene::NanSceneTree> {
        auto tree = std::make_unique<scene::NanSceneTree>();
        tree->set_root(list);
        (void)tree->layout_root(foundation::NanSize(400.0F, 300.0F));
        return tree;
    }

    auto row_id(const std::uint64_t value) -> widget::RowId {
        return widget::RowId {.value = value};
    }

    void click_node(
        scene::NanSceneTree& tree,
        scene::NanControl& node,
        const scene::KeyModifiers mods = {}
    ) {
        const auto bounds = node.global_bounds();
        tree.dispatch_mouse_button(
            scene::MouseButtonEvent {
                scene::MouseButtonEvent::Button::left,
                scene::MouseButtonEvent::Action::press,
                foundation::NanPoint(
                    (bounds.get_left() + bounds.get_right()) * 0.5F,
                    (bounds.get_top() + bounds.get_bottom()) * 0.5F
                ),
                mods,
            }
        );
    }

    void press_key(
        scene::NanSceneTree& tree,
        const foundation::LogicalKey key,
        const scene::KeyModifiers mods = {}
    ) {
        tree.dispatch_key(scene::KeyEvent(key, scene::KeyEvent::Action::press, mods));
    }

    // 400×300 视口、32 行高 → 可见窗口 10 行。
    constexpr std::size_t kVisibleRows = 10;
    constexpr float kRowHeight = 32.0F;
} // namespace

TEST_CASE(
    "ListView uses the scrolled viewport for input before layout",
    "[list-view][input][viewport]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 100, widget::SelectionMode::single);
    auto tree = mount(harness.list);
    const foundation::NanPoint point(48.0F, 16.0F);
    tree->set_focus(harness.list.get());

    SECTION("PageDown counts both partially visible rows after a fractional scroll") {
        press_key(*tree, foundation::LogicalKey::down);
        auto phase = tree->enter_phase(scene::FramePhase::input);
        harness.list->set_scroll_offset(24.0F);
        press_key(*tree, foundation::LogicalKey::page_down);
        CHECK(harness.list->selection().contains(row_id(12)));
    }

    SECTION("wheel and subsequent input share a frame") {
        harness.list->set_scroll_behavior(scene::ScrollBehavior::stepped);
        {
            auto phase = tree->enter_phase(scene::FramePhase::input);
            tree->dispatch_mouse_wheel(
                scene::MouseWheelEvent(point, foundation::NanPoint(0.0F, -8.0F))
            );
            REQUIRE(harness.list->scroll_offset() == 320.0F);
            REQUIRE(harness.list->row_node(row_id(11)) == nullptr);

            SECTION("click the new first row") {
                tree->dispatch_mouse_button(
                    scene::MouseButtonEvent {
                        scene::MouseButtonEvent::Button::left,
                        scene::MouseButtonEvent::Action::press,
                        point,
                        {},
                    }
                );
            }
            SECTION("seed keyboard navigation at the new first row") {
                press_key(*tree, foundation::LogicalKey::down);
            }
            CHECK(harness.list->selection().selected() == std::vector<widget::RowId> {row_id(11)});
            CHECK(harness.list->row_node(row_id(11)) == nullptr);
        }
        (void)tree->layout_root(foundation::NanSize(400.0F, 300.0F));
        CHECK(harness.list->row_node(row_id(11)) != nullptr);
        CHECK(harness.list->selection().selected() == std::vector<widget::RowId> {row_id(11)});
    }
}

TEST_CASE("ListView materializes only the visible window", "[list-view][virtualization]") {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 1000);
    auto tree = mount(harness.list);

    CHECK(harness.list->row_count() == 1000);
    CHECK(harness.list->item_count() == kVisibleRows);
    CHECK(harness.delegate->created == kVisibleRows);
    CHECK(harness.list->row_node(row_id(1)) != nullptr);
    CHECK(harness.list->row_node(row_id(500)) == nullptr);
}

TEST_CASE("ListView scroll moves the window and recreates rows", "[list-view][scroll]") {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 1000);
    auto tree = mount(harness.list);

    harness.list->set_scroll_offset(kRowHeight * 100.0F);
    CHECK(harness.list->item_count() == kVisibleRows);
    CHECK(harness.list->row_node(row_id(101)) != nullptr);
    CHECK(harness.list->row_node(row_id(110)) != nullptr);
    CHECK(harness.list->row_node(row_id(1)) == nullptr);
    CHECK(harness.delegate->created == 2 * kVisibleRows);

    harness.list->set_scroll_offset(0.0F);
    CHECK(harness.list->row_node(row_id(1)) != nullptr);
    CHECK(harness.delegate->created == 3 * kVisibleRows);

    harness.list->set_scroll_offset(-1000.0F);
    CHECK(harness.list->scroll_offset() == 0.0F);
    harness.list->set_scroll_offset(1'000'000.0F);
    CHECK(harness.list->scroll_offset() == Catch::Approx(1000.0F * kRowHeight - 300.0F));
}

TEST_CASE("ListView updates reused rows on data_changed", "[list-view][delegate][reuse]") {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 1000);
    auto tree = mount(harness.list);

    auto* node = harness.list->row_node(row_id(1));
    REQUIRE(node != nullptr);
    model.names[0] = "updated";
    model.change({.first = 0, .last_exclusive = 1});

    CHECK(harness.list->row_node(row_id(1)) == node);
    CHECK(static_cast<widget::Label*>(node)->text() == "updated");
    CHECK(harness.delegate->created == kVisibleRows);
    CHECK(harness.delegate->updated >= 1);
}

TEST_CASE("ListView recreates rows when the delegate changes", "[list-view][delegate][reuse]") {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 1000);
    auto tree = mount(harness.list);

    // 旧节点可能被分配器复用同一地址，不能以地址变化证明重建；改为验证新 delegate
    // 创建了整窗行，且后续 update 只命中新 delegate。
    const auto old_created = harness.delegate->created;
    const auto old_updated = harness.delegate->updated;
    auto next = std::make_shared<TestDelegate>();
    harness.list->set_delegate(next);

    CHECK(next->created == kVisibleRows);
    CHECK(harness.delegate->created == old_created);

    model.names[0] = "updated";
    model.change({.first = 0, .last_exclusive = 1});
    CHECK(next->updated >= 1);
    CHECK(harness.delegate->updated == old_updated);
}

TEST_CASE("ListView pointer selection replaces, toggles and extends", "[list-view][selection]") {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 1000);
    auto tree = mount(harness.list);

    click_node(*tree, *harness.list->row_node(row_id(2)));
    CHECK(harness.list->selection().selected() == std::vector<widget::RowId> {row_id(2)});
    CHECK(tree->focused_node() == harness.list.get());
    CHECK(harness.delegate->states.at(2).selected);
    CHECK(harness.delegate->states.at(2).current);

    click_node(*tree, *harness.list->row_node(row_id(3)), {.ctrl = true});
    CHECK(harness.list->selection().count() == 2);

    click_node(*tree, *harness.list->row_node(row_id(4)));
    CHECK(harness.list->selection().selected() == std::vector<widget::RowId> {row_id(4)});

    click_node(*tree, *harness.list->row_node(row_id(6)), {.shift = true});
    CHECK(harness.list->selection().count() == 3);
    CHECK(harness.list->selection().contains(row_id(5)));
}

TEST_CASE(
    "ListView programmatic selection validates identity and scrolls",
    "[list-view][selection]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 1000);
    auto tree = mount(harness.list);

    CHECK(harness.list->select(row_id(500)));
    CHECK(harness.list->selection().contains(row_id(500)));
    CHECK(harness.list->row_node(row_id(500)) != nullptr);

    // 合法但已选中：仍返回 true（“身份有效”语义），选择集合不变。
    CHECK(harness.list->select(row_id(500)));
    CHECK(harness.list->selection().count() == 1);

    CHECK_FALSE(harness.list->select(row_id(9999)));
    harness.list->clear_selection();
    CHECK(harness.list->selection().count() == 0);
}

TEST_CASE("ListView reset retains surviving identities", "[list-view][selection][model]") {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 10);
    auto tree = mount(harness.list);

    int changes = 0;
    harness.list->set_on_selection_changed([&changes] { ++changes; });
    harness.list->select(row_id(2));
    harness.list->select(row_id(3));
    CHECK(harness.list->selection().count() == 2);

    changes = 0;
    model.reset({"a"}, 3);
    CHECK(harness.list->selection().selected() == std::vector<widget::RowId> {row_id(3)});
    CHECK(changes == 1);
}

TEST_CASE("ListView keyboard moves current and single selection follows", "[list-view][keyboard]") {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 1000, widget::SelectionMode::single);
    auto tree = mount(harness.list);

    click_node(*tree, *harness.list->row_node(row_id(2)));
    REQUIRE(harness.list->selection().selected() == std::vector<widget::RowId> {row_id(2)});

    press_key(*tree, foundation::LogicalKey::down);
    CHECK(harness.list->selection().selected() == std::vector<widget::RowId> {row_id(3)});
    CHECK(harness.delegate->states.at(3).current);

    press_key(*tree, foundation::LogicalKey::home);
    CHECK(harness.list->selection().selected() == std::vector<widget::RowId> {row_id(1)});

    press_key(*tree, foundation::LogicalKey::end);
    CHECK(harness.list->selection().selected() == std::vector<widget::RowId> {row_id(1000)});
    CHECK(harness.list->row_node(row_id(1000)) != nullptr);
}

TEST_CASE(
    "ListView keyboard keeps multiple selection while moving current",
    "[list-view][keyboard]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 1000);
    auto tree = mount(harness.list);

    click_node(*tree, *harness.list->row_node(row_id(2)));
    press_key(*tree, foundation::LogicalKey::down);
    CHECK(harness.list->selection().selected() == std::vector<widget::RowId> {row_id(2)});
    CHECK(harness.delegate->states.at(3).current);

    press_key(*tree, foundation::LogicalKey::space);
    CHECK(harness.list->selection().contains(row_id(3)));

    press_key(*tree, foundation::LogicalKey::page_down);
    CHECK(harness.delegate->states.at(13).current);
}

TEST_CASE("ListView Enter activates the current row", "[list-view][activation]") {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 1000);
    auto tree = mount(harness.list);

    std::optional<widget::RowId> activated;
    harness.list->set_on_activated([&activated](const widget::RowId row) { activated = row; });

    click_node(*tree, *harness.list->row_node(row_id(2)));
    press_key(*tree, foundation::LogicalKey::enter);
    CHECK(activated == std::optional<widget::RowId>(row_id(2)));
}

TEST_CASE("ListView scroll_to_row before layout lands after layout", "[list-view][scroll]") {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 1000);

    harness.list->scroll_to_row(500);
    CHECK(harness.list->scroll_offset() == 0.0F);

    auto tree = mount(harness.list);
    CHECK(harness.list->scroll_offset() > 0.0F);
    CHECK(harness.list->row_node(row_id(501)) != nullptr);
}

TEST_CASE("ListView item state carries selection and theme revision", "[list-view][theme]") {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 10);
    auto tree = mount(harness.list);

    click_node(*tree, *harness.list->row_node(row_id(2)));
    const auto& state = harness.delegate->states.at(2);
    CHECK(state.selected);
    CHECK(state.current);
    CHECK(state.theme_revision == fixture.themes.revision());
}

TEST_CASE("ListView builds detached and materializes after mounting", "[list-view][lifecycle]") {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 100);

    CHECK(harness.list->item_count() == 0);
    auto tree = mount(harness.list);
    CHECK(harness.list->item_count() == kVisibleRows);
}

TEST_CASE("ListView rejects invalid row heights", "[list-view][validation]") {
    Fixture fixture;

    CHECK_THROWS_AS(
        widget::ListView::create(fixture.ui, widget::SelectionMode::single, 0.0F),
        std::invalid_argument
    );
    CHECK_THROWS_AS(
        widget::ListView::create(fixture.ui, widget::SelectionMode::single, -1.0F),
        std::invalid_argument
    );
    CHECK_THROWS_AS(
        widget::ListView::create(
            fixture.ui,
            widget::SelectionMode::single,
            std::numeric_limits<float>::quiet_NaN()
        ),
        std::invalid_argument
    );

    TestModel model;
    auto harness = make_harness(fixture, model, 10);
    CHECK_THROWS_AS(harness.list->set_row_height(0.0F), std::invalid_argument);
}

TEST_CASE("ListView rejects delegate model token mismatches", "[list-view][validation]") {
    Fixture fixture;
    TestModel model;
    model.reset(make_names(4), 1);
    auto model_ptr = std::shared_ptr<widget::IRowModel>(&model, [](widget::IRowModel*) {});

    auto with_other_delegate = widget::ListView::create(fixture.ui);
    with_other_delegate->set_delegate(std::make_shared<OtherDelegate>());
    CHECK_THROWS_AS(with_other_delegate->set_model(model_ptr), std::invalid_argument);
    CHECK(with_other_delegate->model() == nullptr);

    auto with_other_model = widget::ListView::create(fixture.ui);
    with_other_model->set_model(model_ptr);
    CHECK_THROWS_AS(
        with_other_model->set_delegate(std::make_shared<OtherDelegate>()),
        std::invalid_argument
    );
    CHECK(with_other_model->delegate() == nullptr);
}

TEST_CASE(
    "ListView survives layout pass before deferred shrinking reset flushes",
    "[list-view][virtualization][binding][regression]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 50);
    auto tree = mount(harness.list);
    REQUIRE(harness.list->item_count() == kVisibleRows);
    click_node(*tree, *harness.list->row_node(row_id(2)));
    REQUIRE(harness.list->selection().selected() == std::vector<widget::RowId> {row_id(2)});

    {
        auto phase = tree->enter_phase(scene::FramePhase::input);
        model.reset(make_names(3), 100);
        harness.list->mark_layout_dirty();
        REQUIRE(harness.list->has_pending_notifications());
        // Pointer input must not translate stale visible coordinates through the new model.
        click_node(*tree, *harness.list->row_node(row_id(2)));
        CHECK(harness.list->selection().selected() == std::vector<widget::RowId> {row_id(2)});
    }

    REQUIRE_NOTHROW((void)tree->layout_root(foundation::NanSize(360.0F, 300.0F)));
    CHECK_FALSE(harness.list->has_pending_notifications());
    CHECK(harness.list->row_count() == 3);
    CHECK(harness.list->item_count() == 3);
    CHECK(harness.list->row_node(row_id(100)) != nullptr);
    CHECK(harness.list->row_node(row_id(1)) == nullptr);
    CHECK_FALSE(harness.delegate->states.at(100).current);
}

TEST_CASE(
    "ListView detached layout_to materializes a newly visible window",
    "[list-view][virtualization][detached]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 50);
    REQUIRE(harness.list->item_count() == 0);

    harness.list->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 400.0F, 300.0F));
    CHECK(harness.list->item_count() == kVisibleRows);
    CHECK(harness.list->row_node(row_id(1)) != nullptr);
}

TEST_CASE(
    "fill-height ListView wrapped in detached Padding does not materialize full model",
    "[list-view][virtualization][off-tree]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 1000);
    harness.list->set_width(scene::fill);
    harness.list->set_height(scene::fill);

    auto frame = widget::Padding::create(foundation::NanInsets::all(6.0F));
    frame->set_child(harness.list);

    CHECK(harness.list->item_count() == 0);
    CHECK(harness.delegate->created == 0);

    scene::NanSceneTree tree;
    tree.set_root(frame);
    // 挂树会触发 on_ready() 的 loose relayout：它仍属预排，必须保持收缩，
    // 不能在首次真实布局前物化全模型（6px 上下 inset → 12px，而不是 100 行 × 32px）。
    CHECK(harness.list->item_count() == 0);
    CHECK(harness.delegate->created == 0);
    CHECK(frame->measured_size().get_height() == Catch::Approx(12.0F));
    (void)tree.layout_root(foundation::NanSize(400.0F, 312.0F));
    CHECK(harness.list->item_count() == kVisibleRows);
    CHECK(harness.delegate->created == kVisibleRows);
}

TEST_CASE(
    "in-tree unbounded parents keep the fill-height ListView measured from content",
    "[list-view][virtualization][pre-layout]"
) {
    Fixture fixture;
    TestModel model;

    // ScrollView 的纵向内容测量是无界（loose）的。真实布局 pass 不能把 fill 高度记成
    // min_height，否则视口会在布局期塌陷为 0 行；既有语义是按内容高度测量
    // （见 data_components_and_virtualization.md §9.9，只推荐固定高度或 fill 提供视口）。
    // 预排（离树 relayout / on_ready 的 loose relayout）才允许返回 min_height。
    SECTION("direct ScrollView child") {
        auto harness = make_harness(fixture, model, 100);
        harness.list->set_width(scene::fill);
        harness.list->set_height(scene::fill);

        auto scroll = widget::ScrollView::create();
        scroll->set_child(harness.list);
        scene::NanSceneTree tree;
        tree.set_root(scroll);
        (void)tree.layout_root(foundation::NanSize(400.0F, 300.0F));
        CHECK(harness.list->item_count() == 100);
        CHECK(harness.delegate->created == 100);
    }

    SECTION("Column inside ScrollView") {
        auto harness = make_harness(fixture, model, 100);
        harness.list->set_width(scene::fill);
        harness.list->set_height(scene::fill);

        auto column = widget::Column::create();
        column->add(harness.list);
        auto scroll = widget::ScrollView::create();
        scroll->set_child(column);
        scene::NanSceneTree tree;
        tree.set_root(scroll);
        (void)tree.layout_root(foundation::NanSize(400.0F, 300.0F));
        CHECK(harness.list->item_count() == 100);
        CHECK(harness.delegate->created == 100);
    }
}

TEST_CASE(
    "pre-layout virtualization covers percent height, min_height, content length and layout_to",
    "[list-view][virtualization][off-tree]"
) {
    Fixture fixture;
    TestModel model;

    SECTION("percent height collapses only during pre-layout") {
        auto harness = make_harness(fixture, model, 100);
        harness.list->set_width(scene::fill);
        harness.list->set_height(scene::percent(50.0F));
        auto frame = widget::Padding::create(foundation::NanInsets::all(0.0F));
        frame->set_child(harness.list);
        CHECK(harness.list->item_count() == 0);
        CHECK(harness.list->measured_size().get_height() == Catch::Approx(0.0F));

        scene::NanSceneTree tree;
        tree.set_root(frame);
        CHECK(harness.list->item_count() == 0);
        (void)tree.layout_root(foundation::NanSize(400.0F, 300.0F));
        // 有界父级下 percent 高度按父级紧约束落位为 300px → 10 个可见行；
        // 关键契约只是“预排收缩、真实布局恢复”，不把内容高带进布局。
        CHECK(harness.list->item_count() == kVisibleRows);
        CHECK(harness.delegate->created == kVisibleRows);
    }

    SECTION("min_height is preserved by the pre-layout early return") {
        auto harness = make_harness(fixture, model, 100);
        harness.list->set_width(scene::fill);
        harness.list->set_height(scene::fill);
        harness.list->set_min_height(120.0F);
        auto frame = widget::Padding::create(foundation::NanInsets::all(0.0F));
        frame->set_child(harness.list);
        CHECK(harness.list->measured_size().get_height() == Catch::Approx(120.0F));
        // 预排返回值保留 min_height：离树预排后视口就是 120px（3.75 行 → 4 个可见行），
        // 该布局由 Padding::relayout() 落位，不属于全模型物化。
        CHECK(harness.list->item_count() == 4);
        CHECK(harness.delegate->created == 4);
    }

    SECTION("content-length height still measures the full model off-tree") {
        auto harness = make_harness(fixture, model, 100);
        auto frame = widget::Padding::create(foundation::NanInsets::all(0.0F));
        frame->set_child(harness.list);
        CHECK(harness.list->measured_size().get_height() == Catch::Approx(100.0F * kRowHeight));
        CHECK(harness.list->item_count() == 100);
        CHECK(harness.delegate->created == 100);
    }

    SECTION("off-tree explicit layout_to still materializes the visible window") {
        auto harness = make_harness(fixture, model, 100);
        harness.list->set_width(scene::fill);
        harness.list->set_height(scene::fill);
        harness.list->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 400.0F, 300.0F));
        CHECK(harness.list->item_count() == kVisibleRows);
        CHECK(harness.delegate->created == kVisibleRows);
    }
}

TEST_CASE(
    "ListView reports absolute positions across window and model changes",
    "[list-view][semantics][collection]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 100);
    auto tree = mount(harness.list);
    harness.list->set_scroll_offset(kRowHeight * 50.0F);
    (void)tree->layout_root(foundation::NanSize(400.0F, 300.0F));
    REQUIRE(tree->update_semantics());
    const auto* list = tree->semantics_tree().find(harness.list->semantics_id());
    REQUIRE(list != nullptr);
    REQUIRE(list->children.size() == kVisibleRows);
    for (std::size_t i = 0; i < kVisibleRows; ++i) {
        const auto& info = list->children[i].properties.collection;
        CHECK(info.level == 0);
        CHECK(info.pos_in_set == 51 + i);
        CHECK(info.set_size == 100);
    }

    const auto first = list->children.front().id;
    model.reset(make_names(80), 1);
    REQUIRE(tree->update_semantics());
    const auto* reused = tree->semantics_tree().find(first);
    REQUIRE(reused != nullptr);
    CHECK(reused->properties.collection == semantics::CollectionInfo {0, 51, 80});
}

TEST_CASE(
    "ListView exposes ordered list_item row semantics and supports row activation",
    "[list-view][semantics]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 30);
    auto tree = mount(harness.list);

    REQUIRE(tree->update_semantics());
    const auto* list_node = tree->semantics_tree().find(harness.list->semantics_id());
    REQUIRE(list_node != nullptr);
    CHECK(list_node->properties.role == semantics::Role::list);
    CHECK(list_node->properties.state.focusable);
    CHECK(semantics::supports(list_node->properties.actions, semantics::Action::focus));
    REQUIRE(list_node->children.size() == kVisibleRows);

    // Every visible row is wrapped as Role::list_item in ascending display order with full-row bounds.
    for (std::size_t i = 0; i < list_node->children.size(); ++i) {
        const auto& row_sem = list_node->children[i];
        CHECK(row_sem.properties.role == semantics::Role::list_item);
        CHECK(row_sem.properties.state.selected == false);
        CHECK(semantics::supports(row_sem.properties.actions, semantics::Action::activate));
        CHECK(row_sem.bounds.get_width() == Catch::Approx(400.0F));
        CHECK(row_sem.bounds.get_height() == Catch::Approx(kRowHeight));
        if (i > 0) {
            CHECK(row_sem.bounds.get_top() > list_node->children[i - 1].bounds.get_top());
        }
    }

    // Activating the 3rd row selects and focuses it.
    const auto third_id = list_node->children[2].id;
    REQUIRE(tree->perform_semantics_action(third_id, {semantics::Action::activate}));
    CHECK(harness.list->selection().contains(row_id(3)));
    CHECK(tree->focused_node() == harness.list.get());
    REQUIRE(tree->update_semantics());
    list_node = tree->semantics_tree().find(harness.list->semantics_id());
    REQUIRE(list_node != nullptr);
    CHECK(list_node->properties.state.focused);
    CHECK(list_node->children[2].properties.state.selected == true);
    CHECK(list_node->children[2].properties.state.focused);

    // Scrolling down and back up preserves top-to-bottom semantics child order.
    harness.list->set_scroll_offset(kRowHeight * 5.0F);
    (void)tree->layout_root(foundation::NanSize(400.0F, 300.0F));
    harness.list->set_scroll_offset(0.0F);
    (void)tree->layout_root(foundation::NanSize(400.0F, 300.0F));
    REQUIRE(tree->update_semantics());
    list_node = tree->semantics_tree().find(harness.list->semantics_id());
    REQUIRE(list_node != nullptr);
    REQUIRE(list_node->children.size() == kVisibleRows);
    for (std::size_t i = 1; i < list_node->children.size(); ++i) {
        CHECK(
            list_node->children[i].bounds.get_top() > list_node->children[i - 1].bounds.get_top()
        );
    }

    // Owner-release safety when selection_changed destroys ListView during row activation.
    const auto first_id = list_node->children[0].id;
    auto tag = std::make_shared<std::string>("list-safe");
    std::string observed;
    harness.list->set_on_selection_changed([&, tag] {
        tree->set_root(nullptr);
        harness.list.reset();
        observed = *tag;
    });
    CHECK(tree->perform_semantics_action(first_id, {semantics::Action::activate}));
    CHECK(harness.list == nullptr);
    CHECK(observed == "list-safe");
}

TEST_CASE(
    "ListView tracks ItemState::hovered without redundant rebuilds and clears on leave, scroll and reset",
    "[list-view][hover]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 100);
    auto tree = mount(harness.list);

    const auto created_after_mount = harness.delegate->created;
    const auto updated_after_mount = harness.delegate->updated;

    auto* row2 = harness.list->row_node(row_id(2));
    auto* row3 = harness.list->row_node(row_id(3));
    REQUIRE(row2 != nullptr);
    REQUIRE(row3 != nullptr);

    // 1. Moving into row 2 sets hovered only on row 2 without creating new nodes.
    const auto row2_center = row2->global_bounds().get_center();
    tree->dispatch_mouse_move(scene::MouseMoveEvent(row2_center, foundation::NanPoint(1.0F, 0.0F)));
    CHECK(harness.delegate->states.at(2).hovered);
    CHECK_FALSE(harness.delegate->states.at(1).hovered);
    CHECK_FALSE(harness.delegate->states.at(3).hovered);
    CHECK(harness.delegate->created == created_after_mount);
    CHECK(harness.delegate->updated == updated_after_mount + 1);

    // 2. Moving within the same row triggers zero redundant delegate updates or rebuilds.
    const auto updated_on_row2 = harness.delegate->updated;
    const auto row2_shifted =
        foundation::NanPoint(row2_center.get_x() + 12.0F, row2_center.get_y());
    tree->dispatch_mouse_move(
        scene::MouseMoveEvent(row2_shifted, foundation::NanPoint(12.0F, 0.0F))
    );
    CHECK(harness.delegate->states.at(2).hovered);
    CHECK(harness.delegate->created == created_after_mount);
    CHECK(harness.delegate->updated == updated_on_row2);

    // 3. Moving to row 3 updates only row 2 (false) and row 3 (true).
    const auto row3_center = row3->global_bounds().get_center();
    tree->dispatch_mouse_move(scene::MouseMoveEvent(row3_center, row3_center - row2_shifted));
    CHECK_FALSE(harness.delegate->states.at(2).hovered);
    CHECK(harness.delegate->states.at(3).hovered);
    CHECK(harness.delegate->created == created_after_mount);
    CHECK(harness.delegate->updated == updated_on_row2 + 2);

    // 4. Leaving the list clears hover.
    tree->dispatch_mouse_move(
        scene::MouseMoveEvent(
            foundation::NanPoint(900.0F, 900.0F),
            foundation::NanPoint(1.0F, 1.0F)
        )
    );
    CHECK_FALSE(harness.delegate->states.at(3).hovered);

    // 5. Scrolling a hovered row out of the visible window clears hover.
    tree->dispatch_mouse_move(scene::MouseMoveEvent(row2_center, foundation::NanPoint(1.0F, 0.0F)));
    REQUIRE(harness.delegate->states.at(2).hovered);
    harness.list->set_scroll_offset(kRowHeight * 30.0F);
    harness.list->set_scroll_offset(0.0F);
    CHECK_FALSE(harness.delegate->states.at(2).hovered);

    // 5b. Wheel scrolling shifts hover to the new row under the pointer.
    harness.list->set_scroll_behavior(scene::ScrollBehavior::stepped);
    row2 = harness.list->row_node(row_id(2));
    REQUIRE(row2 != nullptr);
    const auto wheel_pos = row2->global_bounds().get_center();
    tree->dispatch_mouse_move(scene::MouseMoveEvent(wheel_pos, foundation::NanPoint(1.0F, 0.0F)));
    REQUIRE(harness.delegate->states.at(2).hovered);
    // Scroll down by 20px (row 2 stays visible at y=[12,44); pointer y=48 is now over row 3).
    tree->dispatch_mouse_wheel(
        scene::MouseWheelEvent(wheel_pos, foundation::NanPoint(0.0F, -0.5F))
    );
    CHECK_FALSE(harness.delegate->states.at(2).hovered);
    CHECK(harness.delegate->states.at(3).hovered);
    // Scroll further so row 3 leaves the visible window; pointer y=48+100=148 lands on display row 4 (row_id 5).
    tree->dispatch_mouse_wheel(
        scene::MouseWheelEvent(wheel_pos, foundation::NanPoint(0.0F, -2.0F))
    );
    CHECK(harness.list->row_node(row_id(3)) == nullptr);
    CHECK(harness.delegate->states.at(5).hovered);

    // 6. Model reset clears hover even when surviving ids stay in the visible window.
    harness.list->set_scroll_offset(0.0F);
    row2 = harness.list->row_node(row_id(2));
    REQUIRE(row2 != nullptr);
    tree->dispatch_mouse_move(
        scene::MouseMoveEvent(row2->global_bounds().get_center(), foundation::NanPoint(1.0F, 0.0F))
    );
    REQUIRE(harness.delegate->states.at(2).hovered);
    model.reset(make_names(20), 1);
    CHECK_FALSE(harness.delegate->states.at(2).hovered);
}

TEST_CASE(
    "ListView disabled state rejects input, clears hover and focus, updates semantics and supports NodeBuilder",
    "[list-view][disabled][semantics]"
) {
    Fixture fixture;
    TestModel model;
    model.reset(make_names(40), 1);
    auto delegate = std::make_shared<TestDelegate>();

    auto list = fixture.ui.make<widget::ListView>(widget::SelectionMode::multiple, kRowHeight)
                    .disabled(true)
                    .build();
    REQUIRE(list->disabled());
    list->set_delegate(delegate);
    list->set_model(std::shared_ptr<widget::IRowModel>(&model, [](widget::IRowModel*) {}));

    auto tree = mount(list);
    auto& list_control = static_cast<scene::NanControl&>(*list);
    CHECK_FALSE(list_control.is_focusable());
    CHECK_FALSE(delegate->states.at(1).enabled);
    CHECK_FALSE(delegate->states.at(1).hovered);

    // Disabled semantics: root and materialized list_item rows report disabled and omit actions.
    REQUIRE(tree->update_semantics());
    const auto* list_sem = tree->semantics_tree().find(list->semantics_id());
    REQUIRE(list_sem != nullptr);
    CHECK(list_sem->properties.state.disabled);
    CHECK_FALSE(list_sem->properties.state.focusable);
    CHECK(list_sem->properties.actions == semantics::Action::none);
    REQUIRE(list_sem->children.size() == kVisibleRows);
    CHECK(list_sem->children[0].properties.state.disabled);
    CHECK(list_sem->children[0].properties.actions == semantics::Action::none);
    CHECK_FALSE(
        tree->perform_semantics_action(list_sem->children[0].id, {semantics::Action::activate})
    );

    // Disabled ignores pointer hover, click, wheel and keyboard.
    auto* row2 = list->row_node(row_id(2));
    REQUIRE(row2 != nullptr);
    const auto row2_center = row2->global_bounds().get_center();
    tree->dispatch_mouse_move(scene::MouseMoveEvent(row2_center, foundation::NanPoint(1.0F, 0.0F)));
    CHECK_FALSE(delegate->states.at(2).hovered);
    click_node(*tree, *row2);
    CHECK(list->selection().count() == 0);
    CHECK(tree->focused_node() == nullptr);
    tree->dispatch_mouse_wheel(
        scene::MouseWheelEvent(row2_center, foundation::NanPoint(0.0F, -2.0F))
    );
    CHECK(list->scroll_offset() == 0.0F);

    // Re-enable: interaction, focus, hover and semantics actions work again.
    list->set_disabled(false);
    CHECK_FALSE(list->disabled());
    CHECK(list_control.is_focusable());
    CHECK(delegate->states.at(2).enabled);

    tree->dispatch_mouse_move(scene::MouseMoveEvent(row2_center, foundation::NanPoint(1.0F, 0.0F)));
    CHECK(delegate->states.at(2).hovered);
    click_node(*tree, *row2);
    CHECK(list->selection().contains(row_id(2)));
    CHECK(tree->focused_node() == list.get());

    // Disabling while focused & hovered clears both focus and hover and blocks subsequent keys.
    int activations = 0;
    list->set_on_activated([&activations](widget::RowId) { ++activations; });
    list->set_disabled(true);
    CHECK(tree->focused_node() == nullptr);
    CHECK_FALSE(delegate->states.at(2).hovered);
    CHECK_FALSE(delegate->states.at(2).enabled);

    scene::KeyEvent down(foundation::LogicalKey::down, scene::KeyEvent::Action::press);
    CHECK_FALSE(list_control.on_input(down));
    scene::KeyEvent enter(foundation::LogicalKey::enter, scene::KeyEvent::Action::press);
    CHECK_FALSE(list_control.on_input(enter));
    CHECK(activations == 0);

    REQUIRE(tree->update_semantics());
    list_sem = tree->semantics_tree().find(list->semantics_id());
    REQUIRE(list_sem != nullptr);
    CHECK(list_sem->properties.state.disabled);
    CHECK_FALSE(list_sem->properties.state.focused);
    CHECK(list_sem->properties.actions == semantics::Action::none);
}

TEST_CASE(
    "ListView text rows restore selected color after re-enabling",
    "[list-view][disabled][delegate]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model);
    harness.list->set_delegate(std::make_shared<widget::TextItemDelegate>());
    auto tree = mount(harness.list);
    auto* label = static_cast<widget::Label*>(harness.list->row_node(row_id(1)));
    REQUIRE(label != nullptr);
    click_node(*tree, *label);
    CHECK(label->color_token() == theme::ColorToken::accent_foreground);
    harness.list->set_disabled(true);
    CHECK(label->color_token() == theme::ColorToken::muted_foreground);
    harness.list->set_disabled(false);
    CHECK(label->color_token() == theme::ColorToken::accent_foreground);
}

TEST_CASE(
    "ListView wheel scrolling inside FramePhase::input resolves hover against the scrolled window",
    "[list-view][hover][input-phase]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 40);
    harness.list->set_scroll_behavior(scene::ScrollBehavior::stepped);
    auto tree = mount(harness.list);

    auto* row2 = harness.list->row_node(row_id(2));
    REQUIRE(row2 != nullptr);
    const auto wheel_pos = row2->global_bounds().get_center();
    tree->dispatch_mouse_move(scene::MouseMoveEvent(wheel_pos, foundation::NanPoint(1.0F, 0.0F)));
    REQUIRE(harness.delegate->states.at(2).hovered);

    {
        auto phase = tree->enter_phase(scene::FramePhase::input);
        // Wheel scroll far enough to move completely past the previously materialized window.
        tree->dispatch_mouse_wheel(
            scene::MouseWheelEvent(wheel_pos, foundation::NanPoint(0.0F, -12.0F))
        );
    }
    REQUIRE(tree->flush_post_layout_actions());
    (void)tree->layout_root(foundation::NanSize(400.0F, 300.0F));

    // scroll_offset = 12 * 40 = 480; wheel_pos.y = 48 -> content y = 528 -> display row 16 (row_id 17).
    REQUIRE(harness.list->row_node(row_id(2)) == nullptr);
    REQUIRE(harness.list->row_node(row_id(17)) != nullptr);
    CHECK(harness.delegate->states.at(17).hovered);
    CHECK_FALSE(harness.delegate->states.at(2).hovered);
}

TEST_CASE("ListView keeps the view alive through callbacks", "[list-view][lifecycle][regression]") {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 3);
    std::weak_ptr weak = harness.list;
    const auto release = [&] {
        harness.list.reset();
        REQUIRE_FALSE(weak.expired());
    };

    SECTION("select") {
        harness.list->set_on_selection_changed(release);
        harness.list->select(row_id(3));
    }
    SECTION("clear") {
        harness.list->select(row_id(1));
        harness.list->set_on_selection_changed(release);
        harness.list->clear_selection();
    }
    SECTION("reset") {
        harness.list->select(row_id(1));
        harness.list->set_on_selection_changed(release);
        model.reset({}, 1);
    }
    SECTION("activation") {
        harness.list->select(row_id(1));
        harness.list->set_on_activated([&](widget::RowId) { release(); });
        scene::KeyEvent key(foundation::LogicalKey::enter, scene::KeyEvent::Action::press, {});
        static_cast<scene::NanNode&>(*harness.list).on_input(key);
    }
    CHECK(weak.expired());
}

TEST_CASE(
    "ListView finishes a shrinking reset when selection notification throws",
    "[list-view][selection][model][regression]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 20);
    auto tree = mount(harness.list);
    REQUIRE(harness.list->select(row_id(20)));
    harness.list->set_on_selection_changed([] { throw std::runtime_error("selection failed"); });

    CHECK_THROWS_AS(model.reset({"only"}, 1), std::runtime_error);
    CHECK(harness.list->scroll_offset() == 0.0F);
    CHECK(harness.list->row_count() == 1);
    CHECK(harness.list->item_count() == 1);
    CHECK(harness.list->row_node(row_id(1)) != nullptr);
    harness.list->set_on_selection_changed({});
    REQUIRE(harness.list->select(row_id(1)));
    harness.list->clear_selection();
    CHECK_FALSE(harness.delegate->states.at(1).selected);
}

TEST_CASE(
    "ListView Home starts at the first row without a current row",
    "[list-view][keyboard][regression]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 20, widget::SelectionMode::single);
    auto tree = mount(harness.list);
    harness.list->set_scroll_offset(harness.list->maximum_scroll_offset());
    tree->set_focus(harness.list.get());

    press_key(*tree, foundation::LogicalKey::home);
    CHECK(harness.list->selection().contains(row_id(1)));
    CHECK(harness.list->scroll_offset() == 0.0F);
}

TEST_CASE("ListView keeps the nested selection in view", "[list-view][selection][regression]") {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 20, widget::SelectionMode::single);
    auto tree = mount(harness.list);
    harness.list->set_on_selection_changed([&] {
        if (harness.list->selection().contains(row_id(1))) {
            harness.list->select(row_id(20));
        }
    });

    SECTION("programmatic") {
        REQUIRE(harness.list->select(row_id(1)));
    }
    SECTION("keyboard") {
        tree->set_focus(harness.list.get());
        press_key(*tree, foundation::LogicalKey::down);
    }
    SECTION("pointer") {
        click_node(*tree, *harness.list->row_node(row_id(1)));
    }
    CHECK(harness.list->selection().contains(row_id(20)));
    CHECK(harness.list->row_node(row_id(20)) != nullptr);
}

TEST_CASE(
    "ListView rejects removed identities while reset is pending",
    "[list-view][model][regression]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 3);
    auto tree = mount(harness.list);
    {
        auto phase = tree->enter_phase(scene::FramePhase::process);
        model.reset({"only"}, 1);
        CHECK_FALSE(harness.list->select(row_id(2)));
        CHECK(harness.list->selection().selected().empty());
    }
    (void)tree->layout_root(foundation::NanSize(400.0F, 300.0F));
    CHECK(harness.list->select(row_id(1)));
}

TEST_CASE(
    "ListView defers content updates behind a pending reset",
    "[list-view][model][regression]"
) {
    Fixture fixture;
    TestModel model;
    auto harness = make_harness(fixture, model, 3);
    auto tree = mount(harness.list);
    auto* node = static_cast<widget::Label*>(harness.list->row_node(row_id(2)));
    REQUIRE(node != nullptr);
    {
        auto phase = tree->enter_phase(scene::FramePhase::process);
        model.reset({"updated"}, 2);
    }
    model.change({0, 1});
    CHECK(node->text() == "n1");
    (void)tree->layout_root(foundation::NanSize(400.0F, 300.0F));
    node = static_cast<widget::Label*>(harness.list->row_node(row_id(2)));
    REQUIRE(node != nullptr);
    CHECK(node->text() == "updated");
}

TEST_CASE(
    "ListView waits for a deferred reset before scrolling and survives focus_leave mutation on click",
    "[list-view][model][focus][regression]"
) {
    SECTION("deferred reset blocks premature refresh_window on scroll") {
        Fixture fixture;
        TestModel model;
        auto harness = make_harness(fixture, model, 20);
        auto tree = mount(harness.list);
        {
            auto phase = tree->enter_phase(scene::FramePhase::process);
            model.reset({"only"}, 100);
        }
        CHECK_NOTHROW(harness.list->set_scroll_offset(32.0F));
        (void)tree->layout_root(foundation::NanSize(400.0F, 300.0F));
        CHECK(harness.list->scroll_offset() == 0.0F);
        CHECK(harness.list->item_count() == 1);
        CHECK(harness.list->row_node(row_id(100)) != nullptr);
    }

    SECTION("click survives focus_leave shrinking the model or disabling the list") {
        class MutateOnBlur final: public scene::NanControl {
        public:
            std::function<void()> on_blur;
            [[nodiscard]] auto is_focusable() const -> bool override {
                return true;
            }
            auto on_input(scene::InputEvent& event) -> bool override {
                if (event.type() == scene::EventType::focus_leave && on_blur) {
                    on_blur();
                }
                return false;
            }
        };

        Fixture fixture;
        TestModel model;
        auto harness = make_harness(fixture, model, 5);
        auto blur_node = std::make_shared<MutateOnBlur>();
        auto root = widget::Column::create();
        root->add(blur_node).add(harness.list);
        scene::NanSceneTree tree;
        tree.set_root(root);
        (void)tree.layout_root(foundation::NanSize(400.0F, 300.0F));

        auto* row3 = harness.list->row_node(row_id(3));
        REQUIRE(row3 != nullptr);
        tree.set_focus(blur_node.get());
        blur_node->on_blur = [&] { model.reset({"only"}, 100); };

        CHECK_NOTHROW(click_node(tree, *row3));
        CHECK(harness.list->selection().selected().empty());
        CHECK(harness.list->row_node(row_id(100)) != nullptr);
    }
}
