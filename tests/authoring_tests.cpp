#include "theme_test_support.hpp"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <nandina/reactive/graph.hpp>
#include <nandina/reactive/signal.hpp>
#include <nandina/scene/canvas_layer.hpp>
#include <nandina/scene/input_event.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/semantics/semantics.hpp>
#include <nandina/widget/authoring.hpp>
#include <nandina/widget/build_context.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/controls.hpp>
#include <nandina/widget/declarative.hpp>
#include <nandina/widget/grid.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/layout.hpp>
#include <nandina/widget/table.hpp>
#include <nandina/widget/text_field.hpp>

#include <concepts>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

using namespace nandina;

namespace
{
    struct Item {
        int key = 0;
        std::string value;

        auto operator==(const Item&) const -> bool = default;
    };

    class ItemControl final: public scene::NanControl {
    public:
        explicit ItemControl(const int key): key(key) {}

        int key;
        std::string value;
    };

    class ScopedComponent final: public scene::NanControl {
    public:
        ScopedComponent(widget::BuildContext ui, const reactive::Event<int>& event, int& observed) {
            ui.connect(event, [&observed](const int value) { observed += value; });
        }
    };

    class ScopedItemControl final: public scene::NanControl {
    public:
        ScopedItemControl(
            widget::BuildContext ui,
            const reactive::Event<int>& selected,
            int key,
            int& selections
        ):
            key(key) {
            ui.connect(selected, [this, &selections](const int selected_key) {
                if (selected_key == this->key) {
                    ++selections;
                }
            });
        }

        int key;
        std::string value;
    };
} // namespace

TEST_CASE("authoring builders preserve concrete widget identity", "[authoring][widget]") {
    reactive::Graph graph;
    std::shared_ptr<widget::Label> title;
    std::shared_ptr<widget::Button> action;

    auto root = widget::authoring::make<widget::Column>()
                    .configure([](widget::Column& column) {
                        column.set_gap(12.0F).set_cross_alignment(widget::LayoutAlignment::stretch);
                    })
                    .children(
                        widget::authoring::make<widget::Label>(graph, "Tasks").expose(title),
                        widget::authoring::make<widget::Button>("Add")
                            .configure([](widget::Button& button) {
                                button.set_treatment(theme::ButtonTreatment::outlined);
                            })
                            .expose(action)
                    )
                    .build();

    static_assert(std::same_as<decltype(root), std::shared_ptr<widget::Column>>);
    REQUIRE(root->child_count() == 2);
    REQUIRE(root->get_child(0) == title.get());
    REQUIRE(root->get_child(1) == action.get());
    REQUIRE(title->text() == "Tasks");
    REQUIRE(action->treatment() == theme::ButtonTreatment::outlined);
    REQUIRE(root->gap() == Catch::Approx(12.0F));
}

TEST_CASE("authoring text size and leading chain on Label", "[authoring][typography]") {
    reactive::Graph graph;
    auto label = widget::authoring::make<widget::Label>(graph, "text")
                     .text_size(theme::TextSize::lg)
                     .leading(theme::Leading::tight)
                     .build();
    REQUIRE(label->font_size() == Catch::Approx(18.0F));
    REQUIRE(label->line_height() == Catch::Approx(1.25F));

    auto overridden = widget::authoring::make<widget::Label>(graph, "text")
                          .text_size(theme::TextSize::sm)
                          .leading(theme::Leading::normal)
                          .line_height(1.9F)
                          .build();
    REQUIRE(overridden->font_size() == Catch::Approx(14.0F));
    REQUIRE(overridden->line_height() == Catch::Approx(1.9F));
}

TEST_CASE(
    "imperative and authored trees resolve equivalent layout and style",
    "[authoring][layout][style]"
) {
    auto imperative_button = widget::Button::create("Continue");
    imperative_button->set_tone(theme::ButtonTone::secondary);
    imperative_button->set_treatment(theme::ButtonTreatment::outlined);
    auto imperative = widget::Column::create();
    imperative->set_gap(7.0F).set_cross_alignment(widget::LayoutAlignment::stretch);
    imperative->add(imperative_button);

    std::shared_ptr<widget::Button> authored_button;
    auto authored =
        widget::authoring::make<widget::Column>()
            .configure([](widget::Column& value) {
                value.set_gap(7.0F).set_cross_alignment(widget::LayoutAlignment::stretch);
            })
            .children(
                widget::authoring::make<widget::Button>("Continue")
                    .configure([](widget::Button& value) {
                        value.set_tone(theme::ButtonTone::secondary);
                        value.set_treatment(theme::ButtonTreatment::outlined);
                    })
                    .expose(authored_button)
            )
            .build();

    scene::NanSceneTree imperative_tree;
    imperative_tree.set_root(imperative);
    scene::NanSceneTree authored_tree;
    authored_tree.set_root(authored);
    REQUIRE(imperative_tree.layout_root(foundation::NanSize(240.0F, 100.0F)) == 1);
    REQUIRE(authored_tree.layout_root(foundation::NanSize(240.0F, 100.0F)) == 1);

    REQUIRE(authored_button->global_bounds() == imperative_button->global_bounds());
    REQUIRE(
        authored_button->resolved_style().container.border_width
        == Catch::Approx(imperative_button->resolved_style().container.border_width)
    );
    REQUIRE(authored_button->tone() == imperative_button->tone());
    REQUIRE(authored_button->treatment() == imperative_button->treatment());
}

TEST_CASE("authoring child and expose use the original concrete nodes", "[authoring][widget]") {
    std::shared_ptr<widget::Button> button;
    auto padding = widget::authoring::make<widget::Padding>(foundation::NanInsets::all(8.0F))
                       .child(widget::authoring::make<widget::Button>("Save").expose(button))
                       .build();

    REQUIRE(padding->child_count() == 1);
    REQUIRE(padding->get_child(0) == button.get());
    REQUIRE(button->parent() == padding.get());
}

TEST_CASE("authored bindings keep the concrete widget lifecycle", "[authoring][reactive]") {
    reactive::Graph graph;
    reactive::Signal<std::string> text {graph, "first"};
    auto label = widget::authoring::make<widget::Label>(graph)
                     .configure([&](widget::Label& value) { value.bind_text(text); })
                     .build();

    scene::NanSceneTree tree;
    tree.set_root(label);
    REQUIRE(label->text() == "first");
    text.set("second");
    REQUIRE(label->text() == "second");

    tree.set_root({});
    text.set("after detach");
    REQUIRE(label->text() == "second");
}

TEST_CASE("authored buttons retain input and semantics behavior", "[authoring][semantics]") {
    int activations = 0;
    auto button =
        widget::authoring::make<widget::Button>("Run")
            .configure([&](widget::Button& value) { value.set_on_click([&] { ++activations; }); })
            .build();
    scene::NanSceneTree tree;
    tree.set_root(button);
    REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 60.0F)) == 1);
    REQUIRE(tree.update_semantics());

    REQUIRE(tree.perform_semantics_action(
        button->semantics_id(),
        {.action = semantics::Action::activate}
    ));
    REQUIRE(activations == 1);
}

TEST_CASE("authoring wraps keyed regions without changing reuse", "[authoring][declarative]") {
    reactive::Graph graph;
    reactive::Signal<std::vector<Item>> items {
        graph,
        {{.key = 1, .value = "one"}, {.key = 2, .value = "two"}},
    };
    using Region = widget::ForEach<Item, int, ItemControl>;
    auto region = widget::authoring::from(
                      Region::create(
                          graph,
                          [](const Item& item) { return item.key; },
                          [](reactive::ReactiveScope&, const Item& item) {
                              return std::make_shared<ItemControl>(item.key);
                          },
                          [](ItemControl& control, const Item& item) { control.value = item.value; }
                      )
    ).configure([&](Region& value) {
         value.bind(items);
     }).build();
    scene::NanSceneTree tree;
    tree.set_root(region);

    auto* first = region->node_for(1);
    items.set({{.key = 2, .value = "updated"}, {.key = 1, .value = "retained"}});
    REQUIRE(region->node_for(1) == first);
    REQUIRE(first->value == "retained");
    REQUIRE(region->get_child(1) == first);
}

TEST_CASE("BuildContext authors scoped conditional and keyed regions", "[authoring][region]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    reactive::Signal<bool> visible {graph, false};
    reactive::Event<int> selected;
    int branch_events = 0;

    auto conditional = ui.when(visible, [&](widget::BuildContext branch) {
                             return branch.make<ScopedComponent>(selected, branch_events);
                         }).build();
    scene::NanSceneTree conditional_tree;
    conditional_tree.set_root(conditional);
    REQUIRE(conditional->active_node() == nullptr);

    visible.set(true);
    REQUIRE(conditional->active_node() != nullptr);
    selected.emit(4);
    REQUIRE(branch_events == 4);
    visible.set(false);
    selected.emit(4);
    REQUIRE(branch_events == 4);

    reactive::Signal<bool> choose_label {graph, false};
    std::shared_ptr<widget::Label> true_branch;
    std::shared_ptr<widget::Button> false_branch;
    auto choice = ui.when(
                        choose_label,
                        [&true_branch](widget::BuildContext branch) {
                            return branch.make<widget::Label>("true branch").expose(true_branch);
                        },
                        [&false_branch](widget::BuildContext branch) {
                            return branch.make<widget::Button>("false branch").expose(false_branch);
                        }
    ).build();
    scene::NanSceneTree choice_tree;
    choice_tree.set_root(choice);
    REQUIRE(choice->active_node() == false_branch.get());
    choose_label.set(true);
    REQUIRE(choice->active_node() == true_branch.get());

    reactive::Signal<std::vector<Item>> items {
        graph,
        {{.key = 1, .value = "one"}, {.key = 2, .value = "two"}},
    };
    int selections = 0;
    auto rows = ui.for_each(
                      items,
                      &Item::key,
                      [&](widget::BuildContext item, const Item& value) {
                          return item.make<ScopedItemControl>(selected, value.key, selections);
                      },
                      [](ScopedItemControl& row, const Item& value) { row.value = value.value; }
    ).build();
    STATIC_REQUIRE(
        std::same_as<decltype(rows), std::shared_ptr<widget::ForEach<Item, int, ScopedItemControl>>>
    );
    scene::NanSceneTree rows_tree;
    rows_tree.set_root(rows);
    auto* retained = rows->node_for(1);
    REQUIRE(retained != nullptr);
    REQUIRE(retained->value == "one");

    items.set({{.key = 2, .value = "updated"}, {.key = 1, .value = "retained"}});
    REQUIRE(rows->node_for(1) == retained);
    REQUIRE(retained->value == "retained");
    REQUIRE(rows->get_child(1) == retained);

    selected.emit(1);
    REQUIRE(selections == 1);
    items.set({{.key = 2, .value = "remaining"}});
    selected.emit(1);
    REQUIRE(selections == 1);

    auto simple_rows = ui.for_each(items, &Item::key, [](widget::BuildContext, const Item& value) {
                             return widget::authoring::make<ItemControl>(value.key);
                         }).build();
    scene::NanSceneTree simple_tree;
    simple_tree.set_root(simple_rows);
    REQUIRE(simple_rows->item_count() == 1);
    REQUIRE(simple_rows->node_for(2) != nullptr);
}

TEST_CASE("authoring configures existing canvas factories", "[authoring][canvas]") {
    auto layer = widget::authoring::from(scene::CanvasLayer::create(scene::CanvasSpace::world, 2))
                     .configure([](scene::CanvasLayer& value) {
                         value.set_input_mode(scene::LayerInputMode::block_below);
                     })
                     .build();
    auto stack = widget::authoring::from(scene::LayerStack::create())
                     .configure([&](scene::LayerStack& value) { value.add_layer(layer); })
                     .build();

    static_assert(std::same_as<decltype(layer), std::shared_ptr<scene::CanvasLayer>>);
    REQUIRE(stack->layer_at(0) == layer.get());
    REQUIRE(layer->order() == 2);
    REQUIRE(layer->input_mode() == scene::LayerInputMode::block_below);
}

TEST_CASE("authoring rejects null factory results", "[authoring]") {
    REQUIRE_THROWS_AS(
        widget::authoring::from(std::shared_ptr<widget::Button> {}),
        std::invalid_argument
    );
}

TEST_CASE("free function factories produce same types as make<T>", "[authoring][factory]") {
    using namespace widget::authoring;
    reactive::Graph graph;

    // Layout factories
    {
        auto r = row().build();
        static_assert(std::same_as<decltype(r), std::shared_ptr<widget::Row>>);
        auto c = column().build();
        static_assert(std::same_as<decltype(c), std::shared_ptr<widget::Column>>);
        auto p = padding(foundation::NanInsets::all(8.0F)).build();
        static_assert(std::same_as<decltype(p), std::shared_ptr<widget::Padding>>);
        auto ct = center().build();
        static_assert(std::same_as<decltype(ct), std::shared_ptr<widget::Center>>);
        auto ex = expanded(2).build();
        static_assert(std::same_as<decltype(ex), std::shared_ptr<widget::Expanded>>);
        REQUIRE(ex->layout_flex_factor() == 2.0F);
        auto fi = flex_item(scene::LayoutFlexPolicy {.grow = 1.0F}).build();
        static_assert(std::same_as<decltype(fi), std::shared_ptr<widget::FlexItem>>);
        auto sv = scroll_view(widget::ScrollAxis::horizontal).build();
        static_assert(std::same_as<decltype(sv), std::shared_ptr<widget::ScrollView>>);
        auto fl = flex(widget::LayoutAxis::vertical).build();
        static_assert(std::same_as<decltype(fl), std::shared_ptr<widget::Flex>>);
    }

    // Control factories
    {
        auto lb = make<widget::Label>(graph, "Hello").build();
        static_assert(std::same_as<decltype(lb), std::shared_ptr<widget::Label>>);
        REQUIRE(lb->text() == "Hello");

        auto bt = make<widget::Button>("Click").build();
        static_assert(std::same_as<decltype(bt), std::shared_ptr<widget::Button>>);
        REQUIRE(bt->text() == "Click");

        auto tf = make<widget::TextField>("val", "placeholder").build();
        static_assert(std::same_as<decltype(tf), std::shared_ptr<widget::TextField>>);
        REQUIRE(tf->value() == "val");
    }
}

TEST_CASE("authoring sizing uses the shared control constraints", "[authoring][layout][sizing]") {
    using namespace widget::authoring;

    auto control = make<scene::NanControl>(foundation::NanSize(40.0F, 20.0F))
                       .width(percent(50.0F))
                       .min_width(80.0F)
                       .max_width(180.0F)
                       .aspect_ratio(2.0F)
                       .build();

    const auto measured = control->measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 400.0F,
            .max_height = 200.0F,
        }
    );
    REQUIRE(measured.get_width() == Catch::Approx(180.0F));
    REQUIRE(measured.get_height() == Catch::Approx(90.0F));
}

TEST_CASE("authoring exposes percentage font size and limits", "[authoring][layout][sizing]") {
    using namespace widget::authoring;

    auto button = make<widget::Button>("DSL")
                      .width(percent(50.0F))
                      .height(percent(50.0F))
                      .max_width(percent(40.0F))
                      .font_size(percent(45.0F))
                      .build();
    const auto size = button->measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 400.0F,
            .max_height = 200.0F,
        }
    );
    REQUIRE(size.get_width() == Catch::Approx(160.0F));
    REQUIRE(size.get_height() == Catch::Approx(100.0F));
    REQUIRE(button->text_node().font_size() == Catch::Approx(45.0F));

    auto fixed = make<widget::Button>("Fixed").font_size(22.0F).build();
    (void)fixed->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(fixed->text_node().font_size() == Catch::Approx(22.0F));
}

TEST_CASE("BuildContext carries page services into context factories", "[authoring][context]") {
    reactive::Graph graph;
    reactive::ReactiveScope page_scope {graph};
    reactive::ReactiveScope item_scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, page_scope, themes};

    REQUIRE(&ui.graph() == &graph);
    REQUIRE(&ui.scope() == &page_scope);
    REQUIRE(&ui.theme_manager() == &themes);

    auto item_ui = ui.with_scope(item_scope);
    REQUIRE(&item_ui.graph() == &graph);
    REQUIRE(&item_ui.scope() == &item_scope);
    REQUIRE(&item_ui.theme_manager() == &themes);

    auto current = theme::default_theme();
    current.palette.primary = theme::nan_color(0.75F, 0.12F, 140.0F);
    themes.set_theme(current);
    auto action = ui.make<widget::Button>("Run").build();
    auto title = item_ui.make<widget::Label>("Scoped").build();

    REQUIRE(action->text() == "Run");
    REQUIRE(title->text() == "Scoped");
    REQUIRE(action->theme_ref().palette.primary.oklch().light == Catch::Approx(0.75F));
}

TEST_CASE("BuildContext owns custom component subscriptions", "[authoring][context][lifecycle]") {
    reactive::Graph graph;
    reactive::ReactiveScope page_scope {graph};
    reactive::Event<int> event;
    theme_test::Manager themes;
    widget::BuildContext ui {graph, page_scope, themes};
    int observed = 0;

    auto component = ui.make<ScopedComponent>(event, observed).build();
    REQUIRE_FALSE(component->weak_from_this().expired());
    REQUIRE(event.subscriber_count() == 1);
    event.emit(2);
    REQUIRE(observed == 2);

    component.reset();
    REQUIRE(event.subscriber_count() == 0);
    event.emit(3);
    REQUIRE(observed == 2);
}

TEST_CASE("BuildContext make uses typed built-in component traits", "[authoring][traits]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    reactive::Signal<std::string> text {graph, "Ready"};

    auto label = ui.make<widget::Label>(text).build();
    auto button = ui.make<widget::Button>(text).build();
    REQUIRE(label->text() == "Ready");
    REQUIRE(button->text() == "Ready");

    text.set("Running");
    REQUIRE(label->text() == "Running");
    REQUIRE(button->text() == "Running");
}

TEST_CASE("BuildContext callbacks expire with their owning scope", "[authoring][lifecycle]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    int calls = 0;

    auto first = ui.make<widget::Button>("First").on_click([&calls] { ++calls; }).build();
    scene::KeyEvent activate_first {foundation::LogicalKey::enter, scene::KeyEvent::Action::press};
    REQUIRE(first->on_input(activate_first));
    REQUIRE(calls == 1);

    scope.clear();
    scene::KeyEvent activate_expired {
        foundation::LogicalKey::enter,
        scene::KeyEvent::Action::press
    };
    REQUIRE(first->on_input(activate_expired));
    REQUIRE(calls == 1);

    auto second = ui.make<widget::Button>("Second").on_click([&calls] { ++calls; }).build();
    scene::KeyEvent activate_second {foundation::LogicalKey::enter, scene::KeyEvent::Action::press};
    REQUIRE(second->on_input(activate_second));
    REQUIRE(calls == 2);
}

TEST_CASE("boolean component traits preserve two-way signal bindings", "[authoring][traits]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    reactive::Signal<bool> checked {graph, false};

    auto checkbox = ui.make<widget::Checkbox>(checked, "Checkbox").build();
    auto switch_control = ui.make<widget::Switch>(checked, "Switch").build();
    checked.set(true);
    REQUIRE(checkbox->checked());
    REQUIRE(switch_control->checked());

    checkbox->toggle();
    REQUIRE_FALSE(checked.peek());
    REQUIRE_FALSE(switch_control->checked());
}

TEST_CASE(
    "BuildContext binds tracked values through ordinary widget setters",
    "[authoring][binding]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    reactive::Signal<std::string> text {graph, "Ready"};

    auto label = ui.make<widget::Label>(text).build();
    auto button = ui.make<widget::Button>(text).build();
    REQUIRE(label->text() == "Ready");
    REQUIRE(button->text() == "Ready");

    text.set("Running");
    REQUIRE(label->text() == "Running");
    REQUIRE(button->text() == "Running");

    label.reset();
    text.set("Done");
    REQUIRE(button->text() == "Done");
}

TEST_CASE(
    "typed visual properties compose shared parts with component capabilities",
    "[authoring][binding][visual-property]"
) {
    using LabelColor = decltype(widget::visual::label.color);
    using LabelFontSize = decltype(widget::visual::label.font_size);
    using ContainerRadius = decltype(widget::visual::container.radius);

    static_assert(widget::property::Writable<widget::Label, LabelColor>);
    static_assert(widget::property::Writable<widget::Label, LabelFontSize>);
    static_assert(widget::property::Writable<widget::Button, LabelColor>);
    static_assert(widget::property::Writable<widget::Button, ContainerRadius>);
    static_assert(!widget::property::Writable<widget::Label, ContainerRadius>);

    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};

    const auto initial = foundation::NanColor::from_oklch(0.62F, 0.12F, 255.0F);
    const auto changed = foundation::NanColor::from_oklch(0.72F, 0.18F, 35.0F);
    reactive::Signal<foundation::NanColor> color {graph, initial};
    reactive::Signal<float> radius {graph, 6.0F};

    auto label =
        ui.make<widget::Label>("Motion label").set(widget::visual::label.font_size, 22.0F).build();
    auto button = ui.make<widget::Button>("Motion button").build();
    ui.bind(label, widget::visual::label.color, color);
    ui.bind(button, widget::visual::label.color, color);
    ui.bind(button, widget::visual::container.radius, radius);

    REQUIRE(label->font_size() == Catch::Approx(22.0F));
    REQUIRE(label->color().approx_equals(initial));
    REQUIRE(button->resolved_style().label.color.approx_equals(initial));
    REQUIRE(button->resolved_style().container.radius == Catch::Approx(6.0F));

    color.set(changed);
    radius.set(24.0F);

    REQUIRE(label->color().approx_equals(changed));
    REQUIRE(button->resolved_style().label.color.approx_equals(changed));
    REQUIRE(button->resolved_style().container.radius == Catch::Approx(24.0F));
}

TEST_CASE("BuildContext text fields synchronize writable string signals", "[authoring][binding]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};
    reactive::Signal<std::string> draft {graph, "Task"};
    auto field = ui.make<widget::TextField>(draft, "Add a task").build();

    REQUIRE(field->value() == "Task");
    draft.set("Updated");
    REQUIRE(field->value() == "Updated");

    scene::NanSceneTree tree;
    tree.set_root(field);
    tree.set_focus(field.get());
    field->editable_text().set_caret(field->value().size());
    tree.dispatch_text_input(scene::TextInputEvent("!"));
    REQUIRE(draft.peek() == "Updated!");
}

TEST_CASE("free function DSL trees match imperative construction", "[authoring][factory][layout]") {
    using namespace widget::authoring;
    reactive::Graph graph;

    // Imperative
    auto imp_button = widget::Button::create("Save");
    imp_button->set_tone(theme::ButtonTone::primary);
    auto imp = widget::Column::create();
    imp->set_gap(4.0F).set_cross_alignment(widget::LayoutAlignment::stretch);
    imp->add(imp_button);

    // DSL with free functions
    std::shared_ptr<widget::Button> dsl_button;
    auto dsl =
        column()
            .configure([](widget::Column& c) {
                c.set_gap(4.0F).set_cross_alignment(widget::LayoutAlignment::stretch);
            })
            .children(
                make<widget::Button>("Save")
                    .configure([](widget::Button& b) { b.set_tone(theme::ButtonTone::primary); })
                    .expose(dsl_button)
            )
            .build();

    scene::NanSceneTree imp_tree;
    imp_tree.set_root(imp);
    scene::NanSceneTree dsl_tree;
    dsl_tree.set_root(dsl);
    REQUIRE(imp_tree.layout_root(foundation::NanSize(200.0F, 80.0F)) == 1);
    REQUIRE(dsl_tree.layout_root(foundation::NanSize(200.0F, 80.0F)) == 1);

    REQUIRE(dsl_button->tone() == imp_button->tone());
    REQUIRE(dsl_button->global_bounds() == imp_button->global_bounds());
    REQUIRE(dsl->child_count() == imp->child_count());
    REQUIRE(dsl->gap() == Catch::Approx(imp->gap()));
}

TEST_CASE("NodeBuilder forwards common widget modifiers", "[authoring][modifier]") {
    reactive::Graph graph;
    int clicks = 0;
    auto button = widget::authoring::make<widget::Button>("Save")
                      .tone(theme::ButtonTone::secondary)
                      .treatment(theme::ButtonTreatment::outlined)
                      .on_click([&] { ++clicks; })
                      .build();
    auto label = widget::authoring::make<widget::Label>(graph, "Heading")
                     .font_size(22.0F)
                     .color_token(theme::ColorToken::surface_variant_foreground)
                     .build();
    auto field = widget::authoring::make<widget::TextField>("", "Task").autofocus().build();
    auto column = widget::authoring::column()
                      .gap(9.0F)
                      .cross_alignment(widget::LayoutAlignment::stretch)
                      .children(label, field, button)
                      .build();

    REQUIRE(column->gap() == Catch::Approx(9.0F));
    REQUIRE(column->cross_alignment() == widget::LayoutAlignment::stretch);
    REQUIRE(label->font_size() == Catch::Approx(22.0F));
    REQUIRE(label->color_token() == theme::ColorToken::surface_variant_foreground);
    REQUIRE(button->tone() == theme::ButtonTone::secondary);
    REQUIRE(button->treatment() == theme::ButtonTreatment::outlined);

    scene::NanSceneTree tree;
    tree.set_root(column);
    REQUIRE(tree.layout_root(foundation::NanSize(240.0F, 120.0F)) >= 1);
    REQUIRE(tree.focused_node() == field.get());
    REQUIRE(tree.update_semantics());
    REQUIRE(tree.perform_semantics_action(
        button->semantics_id(),
        {.action = semantics::Action::activate}
    ));
    REQUIRE(clicks == 1);
}

TEST_CASE("free function factories compose nested layout trees", "[authoring][factory][layout]") {
    using namespace widget::authoring;
    reactive::Graph graph;

    std::shared_ptr<widget::Label> title_label;
    std::shared_ptr<widget::Button> action_btn;
    std::shared_ptr<widget::Column> column_node;
    std::shared_ptr<widget::Row> row_node;
    auto root =
        padding(foundation::NanInsets::all(12.0F))
            .child(
                column()
                    .expose(column_node)
                    .configure([](widget::Column& c) {
                        c.set_gap(8.0F).set_cross_alignment(widget::LayoutAlignment::stretch);
                    })
                    .children(
                        make<widget::Label>(graph, "Settings").expose(title_label),
                        row()
                            .expose(row_node)
                            .configure([](widget::Row& r) {
                                r.set_gap(6.0F).set_cross_alignment(
                                    widget::LayoutAlignment::center
                                );
                            })
                            .children(
                                expanded().child(make<widget::Label>(graph, "Status")),
                                make<widget::Button>("Apply").expose(action_btn)
                            )
                    )
            )
            .build();

    REQUIRE(root->child_count() == 1);
    REQUIRE(root->get_child(0) != nullptr);
    auto* col = column_node.get();
    REQUIRE(col != nullptr);
    REQUIRE(col->child_count() == 2);
    REQUIRE(col->get_child(0) == title_label.get());
    REQUIRE(title_label->text() == "Settings");

    auto* row = row_node.get();
    REQUIRE(row != nullptr);
    REQUIRE(row->child_count() == 2);
    REQUIRE(row->get_child(1) == action_btn.get());
    REQUIRE(action_btn->text() == "Apply");
}

TEST_CASE("free function factories support expose and configure", "[authoring][factory]") {
    using namespace widget::authoring;
    reactive::Graph graph;

    std::shared_ptr<widget::Label> exposed;
    auto root = column()
                    .children(
                        make<widget::Label>(graph, "First"),
                        make<widget::Label>(graph, "Second")
                            .configure([](widget::Label& l) { l.set_font_size(18.0F); })
                            .expose(exposed)
                    )
                    .build();

    REQUIRE(root->child_count() == 2);
    REQUIRE(exposed != nullptr);
    REQUIRE(exposed->text() == "Second");
    REQUIRE(exposed->font_size() == Catch::Approx(18.0F));
    REQUIRE(root->get_child(1) == exposed.get());
}

TEST_CASE("grid factory produces correct concrete type", "[authoring][factory][grid]") {
    using namespace widget::authoring;
    auto g = grid(3).build();
    static_assert(std::same_as<decltype(g), std::shared_ptr<widget::Grid>>);
    REQUIRE(g->columns() == 3);
    REQUIRE(g->column_gap() == Catch::Approx(0.0F));
    REQUIRE(g->row_gap() == Catch::Approx(0.0F));
}

TEST_CASE("grid layout arranges children in rows and columns", "[authoring][factory][grid]") {
    using namespace widget::authoring;
    reactive::Graph graph;

    std::shared_ptr<widget::Label> a;
    std::shared_ptr<widget::Label> b;
    std::shared_ptr<widget::Label> c;
    std::shared_ptr<widget::Label> d;
    auto g = grid(2)
                 .configure([](widget::Grid& gr) { gr.set_column_gap(8.0F).set_row_gap(4.0F); })
                 .children(
                     make<widget::Label>(graph, "A").expose(a),
                     make<widget::Label>(graph, "B").expose(b),
                     make<widget::Label>(graph, "C").expose(c),
                     make<widget::Label>(graph, "D").expose(d)
                 )
                 .build();

    REQUIRE(g->columns() == 2);
    REQUIRE(g->column_gap() == Catch::Approx(8.0F));
    REQUIRE(g->row_gap() == Catch::Approx(4.0F));
    REQUIRE(g->child_count() == 4);

    scene::NanSceneTree tree;
    tree.set_root(g);
    REQUIRE(tree.layout_root(foundation::NanSize(400.0F, 200.0F)) == 1);

    // A (row 0, col 0) should be above C (row 1, col 0)
    REQUIRE(a->global_bounds().get_y() < c->global_bounds().get_y());
    // B (row 0, col 1) should be to the right of A
    REQUIRE(b->global_bounds().get_x() == Catch::Approx(a->global_bounds().get_right() + 8.0F));
    // C and D should be in row 1 (below A and B)
    REQUIRE(c->global_bounds().get_y() > b->global_bounds().get_bottom());
}

TEST_CASE(
    "a Grid relayout must not take over the tree viewport",
    "[authoring][factory][grid][layout]"
) {
    // 回归：`Grid::relayout()` 曾经调用 `get_tree()->layout_root(size())`，也就是拿
    // **自己的尺寸当 viewport** 去重排整棵树。后果是整棵内容树被"紧贴"到这个假
    // viewport 上：常驻外壳连同它的列一起塌缩，而内部子节点仍按自然宽度摆放，
    // 父子尺寸互相矛盾；而且它每帧都与窗口真正的 layout_root 打架，永不收敛。
    // 触发点正是"页面在已经布局过的树里构建"——Grid 进入场景树时收到 on_ready。
    auto cell = [] {
        return std::make_shared<scene::NanControl>(foundation::NanSize(60.0F, 20.0F));
    };

    // 用普通 NanControl 当根：Column / Row 这类容器在 `add()` 里会调用自己的
    // `relayout()`（把自身尺寸改成内容尺寸），那是另一个话题，会掩盖这里要断言的东西。
    scene::NanSceneTree tree;
    auto root = std::make_shared<scene::NanControl>();
    root->add_child(cell());
    tree.set_root(root);

    const foundation::NanSize viewport(800.0F, 600.0F);
    REQUIRE(tree.layout_root(viewport) == 1);
    REQUIRE(root->size().get_width() == Catch::Approx(viewport.get_width()));
    REQUIRE(root->size().get_height() == Catch::Approx(viewport.get_height()));

    // 往已经布局过的树里插入一个 Grid：它会收到 on_ready → relayout()。
    auto grid = widget::Grid::create(2);
    grid->add(cell());
    grid->add(cell());
    root->add_child(grid);

    // 关键断言：整棵树的 viewport 不能被 grid 的尺寸顶替。
    // 任何容器只应重排自身（见 Column / Row / Flex / Padding 的同名自查表）。
    REQUIRE(root->size().get_width() == Catch::Approx(viewport.get_width()));
    REQUIRE(root->size().get_height() == Catch::Approx(viewport.get_height()));
}

TEST_CASE("grid with single column behaves like a column", "[authoring][factory][grid]") {
    using namespace widget::authoring;
    reactive::Graph graph;

    auto g = grid(1)
                 .configure([](widget::Grid& gr) {
                     gr.set_row_gap(5.0F).set_cross_alignment(widget::LayoutAlignment::stretch);
                 })
                 .children(
                     make<widget::Label>(graph, "One"),
                     make<widget::Label>(graph, "Two"),
                     make<widget::Label>(graph, "Three")
                 )
                 .build();

    scene::NanSceneTree tree;
    tree.set_root(g);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 300.0F)) == 1);

    REQUIRE(g->child_count() == 3);
    auto* first = g->get_child(0)->as_control();
    auto* last = g->get_child(2)->as_control();
    REQUIRE(first != nullptr);
    REQUIRE(last != nullptr);
    // Stacked vertically
    REQUIRE(first->global_bounds().get_y() < last->global_bounds().get_y());
    // All same x position (left-aligned)
    REQUIRE(first->global_bounds().get_x() == Catch::Approx(last->global_bounds().get_x()));
}

TEST_CASE("grid with 0 children produces empty measured size", "[authoring][factory][grid]") {
    using namespace widget::authoring;
    auto g = grid(3).configure(
                        [](widget::Grid& gr) { gr.set_column_gap(10.0F).set_row_gap(6.0F); }
    ).build();

    scene::NanSceneTree tree;
    tree.set_root(g);
    // Layout succeeds with zero children (no crash).
    REQUIRE(tree.layout_root(foundation::NanSize(400.0F, 200.0F)) == 1);
    REQUIRE(g->child_count() == 0);
}

TEST_CASE("grid with cross_alignment lays out children correctly", "[authoring][factory][grid]") {
    using namespace widget::authoring;
    reactive::Graph graph;

    std::shared_ptr<widget::Label> left_label;
    std::shared_ptr<widget::Label> right_label;
    auto g = grid(2)
                 .configure([](widget::Grid& gr) {
                     gr.set_row_gap(4.0F).set_cross_alignment(widget::LayoutAlignment::center);
                 })
                 .children(
                     make<widget::Label>(graph, "Short").expose(left_label),
                     make<widget::Label>(graph, "Longer").expose(right_label)
                 )
                 .build();

    scene::NanSceneTree tree;
    tree.set_root(g);
    REQUIRE(tree.layout_root(foundation::NanSize(400.0F, 200.0F)) == 1);

    // Both children exist and are in the same row.
    REQUIRE(left_label != nullptr);
    REQUIRE(right_label != nullptr);
    REQUIRE(
        left_label->global_bounds().get_y() == Catch::Approx(right_label->global_bounds().get_y())
    );
}

namespace
{
    template<typename T>
    concept TextBoxBuilder = requires(T& builder) {
        builder.text_align(theme::TextAlign::end);
        builder.text_vertical_align(theme::TextVerticalAlign::bottom);
    };
    static_assert(TextBoxBuilder<widget::authoring::NodeBuilder<widget::Label>>);
    static_assert(TextBoxBuilder<widget::authoring::NodeBuilder<widget::primitives::Text>>);
    static_assert(!TextBoxBuilder<widget::authoring::NodeBuilder<widget::Button>>);
    static_assert(!TextBoxBuilder<widget::authoring::NodeBuilder<widget::Column>>);
} // namespace

TEST_CASE("Label builder exposes both text alignment axes", "[authoring][text-box]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme_test::Manager themes;
    widget::BuildContext ui(graph, scope, themes);
    const auto label = ui.make<widget::Label>("Aligned")
                           .text_align(theme::TextAlign::end)
                           .text_vertical_align(theme::TextVerticalAlign::bottom)
                           .height(60)
                           .build();
    CHECK(label->align() == theme::TextAlign::end);
    CHECK(label->vertical_align() == theme::TextVerticalAlign::bottom);
    CHECK(label->style().vertical_align == theme::TextVerticalAlign::bottom);
}

TEST_CASE(
    "Label authors replace text bindings through all supported entries",
    "[authoring][label-contract]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme_test::Manager themes;
    widget::BuildContext ui(graph, scope, themes);
    reactive::Signal<std::string> first(graph, "source"), second(graph, "second");
    auto builder = ui.make<widget::Label>(first);
    auto label = builder.build();
    REQUIRE(label->text_is_bound());
    builder.text("source");
    first.set("old source");
    REQUIRE(label->text() == "source");
    REQUIRE_FALSE(label->text_is_bound());
    builder.text(second);
    REQUIRE(label->text() == "second");
    ui.bind(label, &widget::Label::set_text, first);
    REQUIRE(label->text() == "old source");
    second.set("old second");
    REQUIRE(label->text() == "old source");
    label->text_property().set("literal");
    first.set("never revived");
    REQUIRE(label->text() == "literal");
    builder.text(second);
    label->unbind_text();
    second.set("ignored after builder unbind");
    REQUIRE(label->text() == "old second");
    builder.text(first);
    scene::NanSceneTree tree;
    tree.set_root(label);
    tree.set_root(nullptr);
    REQUIRE_FALSE(label->text_is_bound());
    first.set("detached");
    REQUIRE(label->text() == "never revived");
}

TEST_CASE(
    "Label page bindings expire before page-owned source destruction",
    "[authoring][label-contract]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme_test::Manager themes;
    widget::BuildContext ui(graph, scope, themes);
    auto& source = scope.signal_value(std::string("page"));
    auto label = ui.make<widget::Label>(source).build();
    REQUIRE(label->text_is_bound());
    scope.clear();
    REQUIRE_FALSE(label->text_is_bound());
    label->set_text("retained");
    auto& next = scope.signal_value(std::string("next"));
    ui.bind(label, &widget::Label::set_text, next);
    REQUIRE(label->text() == "next");
    REQUIRE(label->text_is_bound());
}

TEST_CASE(
    "Label typography authoring and layout results need no primitive header",
    "[authoring][label-contract]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme_test::Manager themes;
    widget::BuildContext ui(graph, scope, themes);
    auto label = ui.make<widget::Label>("one two three four")
                     .font(theme::FontRequest {})
                     .font_weight(650)
                     .font_slant(theme::FontSlant::italic)
                     .font_family(resource::ResourceKey("fonts/body"))
                     .font_size(12)
                     .text_wrap(theme::TextWrap::wrap)
                     .text_overflow(theme::TextOverflow::clip)
                     .max_lines(2)
                     .width(50)
                     .build();
    REQUIRE(label->font().weight == 650);
    REQUIRE(label->font().slant == theme::FontSlant::italic);
    REQUIRE(label->font().family == resource::ResourceKey("fonts/body"));
    REQUIRE(label->wrap() == theme::TextWrap::wrap);
    REQUIRE(label->overflow() == theme::TextOverflow::clip);
    REQUIRE(label->max_lines() == 2);
    (void)label->measure_layout(foundation::NanLayoutConstraints {.max_width = 50});
    REQUIRE(label->line_count() == 2);
    REQUIRE(label->overflowed());
    REQUIRE_THROWS_AS(ui.make<widget::Label>().font_weight(0), std::invalid_argument);

    // Clearing explicit overrides needs only <nandina/widget/label.hpp> / authoring surface.
    label->clear_font_family();
    label->clear_font_weight();
    label->clear_font_slant();
    label->clear_font_size();
    REQUIRE_FALSE(label->has_font_override());
    REQUIRE_FALSE(label->has_font_size_override());
    REQUIRE_FALSE(label->font().family.has_value());
    REQUIRE(label->font().weight == 400);
    REQUIRE(label->font().slant == theme::FontSlant::normal);
    REQUIRE(label->font_size() == Catch::Approx(16.0F));
    REQUIRE(label->line_height() == Catch::Approx(1.5F));
}

namespace
{
    template<typename T>
    concept LabelTypographyBuilder = requires(T& builder) {
        builder.font_weight(400);
        builder.font_slant(theme::FontSlant::normal);
        builder.text_wrap(theme::TextWrap::wrap);
        builder.text_overflow(theme::TextOverflow::clip);
        builder.max_lines(3);
    };
    static_assert(LabelTypographyBuilder<widget::authoring::NodeBuilder<widget::Label>>);
    static_assert(!LabelTypographyBuilder<widget::authoring::NodeBuilder<widget::Column>>);
    static_assert(!LabelTypographyBuilder<widget::authoring::NodeBuilder<widget::Button>>);
} // namespace

TEST_CASE("plain Label builders use the control binding scope", "[authoring][label-contract]") {
    reactive::Graph graph;
    reactive::Signal<std::string> source(graph, "initial");
    auto builder = widget::authoring::make<widget::Label>(graph).text(source);
    auto label = builder.build();
    REQUIRE(label->text() == "initial");
    REQUIRE(label->text_is_bound());
    source.set("next");
    REQUIRE(label->text() == "next");
    builder.text("literal");
    source.set("ignored");
    REQUIRE(label->text() == "literal");
}

TEST_CASE(
    "managed Label binding preserves the null-target no-op",
    "[authoring][label-contract][null-target]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme_test::Manager themes;
    widget::BuildContext ui(graph, scope, themes);
    reactive::Signal<std::string> source(graph, "text");
    const std::shared_ptr<widget::Label> absent;
    REQUIRE_NOTHROW(ui.bind(absent, &widget::Label::set_text, source));
    REQUIRE_NOTHROW(source.set("next"));
}

TEST_CASE("authoring typography role chains on Label", "[authoring][typography]") {
    reactive::Graph graph;
    auto label = widget::authoring::make<widget::Label>(graph, "title")
                     .typography_role(theme::TypographyRole::heading)
                     .build();
    REQUIRE(label->typography_role() == theme::TypographyRole::heading);
    REQUIRE(label->font_size() == Catch::Approx(24.0F));
    REQUIRE(label->line_height() == Catch::Approx(1.375F));
    REQUIRE(label->font().weight == 600);
}

namespace
{
    template<typename Arg>
    concept RowAcceptsArg = requires(widget::BuildContext& ui, Arg&& arg) {
        ui.row(std::forward<Arg>(arg));
        widget::authoring::row(std::forward<Arg>(arg));
    };

    template<typename Arg>
    concept ColumnAcceptsArg = requires(widget::BuildContext& ui, Arg&& arg) {
        ui.column(std::forward<Arg>(arg));
        widget::authoring::column(std::forward<Arg>(arg));
    };

    template<typename Arg>
    concept CenterAcceptsArg = requires(widget::BuildContext& ui, Arg&& arg) {
        ui.center(std::forward<Arg>(arg));
        widget::authoring::center(std::forward<Arg>(arg));
    };

    template<typename Arg>
    concept SurfaceAcceptsArg = requires(widget::BuildContext& ui, Arg&& arg) {
        ui.surface(std::forward<Arg>(arg));
        widget::authoring::surface(std::forward<Arg>(arg));
    };

    template<typename Arg>
    concept PaddingAcceptsArg =
        requires(widget::BuildContext& ui, foundation::NanInsets insets, Arg&& arg) {
            ui.padding(insets, std::forward<Arg>(arg));
            widget::authoring::padding(insets, std::forward<Arg>(arg));
        };

    template<typename Arg>
    concept GridChildAcceptsArg = requires(widget::BuildContext& ui, Arg&& arg) {
        ui.grid(2, std::forward<Arg>(arg));
        widget::authoring::grid(2, std::forward<Arg>(arg));
    };

    static_assert(RowAcceptsArg<std::shared_ptr<widget::Label>>);
    static_assert(RowAcceptsArg<widget::authoring::NodeBuilder<widget::Button>>);
    static_assert(!RowAcceptsArg<int>);
    static_assert(!RowAcceptsArg<float>);
    static_assert(!RowAcceptsArg<std::string_view>);

    static_assert(ColumnAcceptsArg<std::shared_ptr<widget::Label>>);
    static_assert(!ColumnAcceptsArg<int>);
    static_assert(!ColumnAcceptsArg<widget::LayoutAxis>);

    static_assert(CenterAcceptsArg<std::shared_ptr<widget::Label>>);
    static_assert(CenterAcceptsArg<widget::authoring::NodeBuilder<widget::Label>>);
    static_assert(!CenterAcceptsArg<int>);
    static_assert(!CenterAcceptsArg<foundation::NanInsets>);

    static_assert(SurfaceAcceptsArg<std::shared_ptr<widget::Label>>);
    static_assert(SurfaceAcceptsArg<widget::authoring::NodeBuilder<widget::Label>>);
    static_assert(!SurfaceAcceptsArg<int>);
    static_assert(!SurfaceAcceptsArg<theme::BoxStyle>);

    static_assert(PaddingAcceptsArg<std::shared_ptr<widget::Label>>);
    static_assert(!PaddingAcceptsArg<float>);

    static_assert(GridChildAcceptsArg<std::shared_ptr<widget::Label>>);
    static_assert(!GridChildAcceptsArg<int>);
} // namespace

TEST_CASE(
    "multi-child factory shorthands preserve child order layout and post-insertion configuration",
    "[authoring][factory][shorthand]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme_test::Manager themes;
    widget::BuildContext ui(graph, scope, themes);

    std::shared_ptr<widget::Label> first;
    std::shared_ptr<widget::Label> second;
    std::shared_ptr<widget::Button> third;
    auto shorthand_col = ui.column(
                               ui.make<widget::Label>("First").expose(first),
                               ui.make<widget::Label>("Second").expose(second),
                               ui.make<widget::Button>("Third").expose(third)
    )
                             .gap(10.0F)
                             .cross_alignment(widget::LayoutAlignment::stretch)
                             .width(240.0F)
                             .build();

    auto chained_col = ui.column()
                           .gap(10.0F)
                           .cross_alignment(widget::LayoutAlignment::stretch)
                           .width(240.0F)
                           .children(
                               ui.make<widget::Label>("First"),
                               ui.make<widget::Label>("Second"),
                               ui.make<widget::Button>("Third")
                           )
                           .build();

    REQUIRE(shorthand_col->child_count() == 3);
    CHECK(shorthand_col->get_child(0) == first.get());
    CHECK(shorthand_col->get_child(1) == second.get());
    CHECK(shorthand_col->get_child(2) == third.get());
    CHECK(shorthand_col->gap() == Catch::Approx(10.0F));
    CHECK(shorthand_col->cross_alignment() == widget::LayoutAlignment::stretch);

    scene::NanSceneTree tree_a;
    tree_a.set_root(shorthand_col);
    scene::NanSceneTree tree_b;
    tree_b.set_root(chained_col);
    REQUIRE(tree_a.layout_root(foundation::NanSize(240.0F, 180.0F)) == 1);
    REQUIRE(tree_b.layout_root(foundation::NanSize(240.0F, 180.0F)) == 1);
    for (std::size_t i = 0; i < 3; ++i) {
        CHECK(
            shorthand_col->get_child(i)->as_control()->global_bounds()
            == chained_col->get_child(i)->as_control()->global_bounds()
        );
    }

    auto row_node =
        ui.row(ui.make<widget::Label>("Left"), ui.make<widget::Button>("Right")).gap(6.0F).build();
    REQUIRE(row_node->child_count() == 2);
    CHECK(row_node->gap() == Catch::Approx(6.0F));

    auto stack_node = ui.stack(ui.make<widget::Label>("Back"), ui.make<widget::Label>("Front"))
                          .width(120.0F)
                          .height(40.0F)
                          .build();
    REQUIRE(stack_node->child_count() == 2);

    auto canvas_node = ui.anchor_canvas(ui.make<widget::Label>("A"), ui.make<widget::Label>("B"))
                           .width(160.0F)
                           .height(90.0F)
                           .build();
    REQUIRE(canvas_node->child_count() == 2);

    auto flex_h = ui.flex(ui.make<widget::Label>("H1"), ui.make<widget::Label>("H2")).build();
    REQUIRE(flex_h->axis() == widget::LayoutAxis::horizontal);
    REQUIRE(flex_h->child_count() == 2);

    auto flex_v = ui.flex(
                        widget::LayoutAxis::vertical,
                        ui.make<widget::Label>("V1"),
                        ui.make<widget::Label>("V2")
    )
                      .gap(4.0F)
                      .build();
    REQUIRE(flex_v->axis() == widget::LayoutAxis::vertical);
    REQUIRE(flex_v->child_count() == 2);
    CHECK(flex_v->gap() == Catch::Approx(4.0F));

    auto wrap_default = ui.wrap().build();
    CHECK(wrap_default->axis() == widget::LayoutAxis::horizontal);
    CHECK(wrap_default->child_count() == 0);

    auto wrap_h =
        ui.wrap(ui.make<widget::Button>("A"), ui.make<widget::Button>("B")).gap(5.0F).build();
    REQUIRE(wrap_h->axis() == widget::LayoutAxis::horizontal);
    REQUIRE(wrap_h->child_count() == 2);
    CHECK(wrap_h->gap() == Catch::Approx(5.0F));

    auto wrap_v = ui.wrap(
                        widget::LayoutAxis::vertical,
                        ui.make<widget::Button>("A"),
                        ui.make<widget::Button>("B")
    )
                      .build();
    REQUIRE(wrap_v->axis() == widget::LayoutAxis::vertical);
    REQUIRE(wrap_v->child_count() == 2);

    auto grid_node = ui.grid(
                           2,
                           ui.make<widget::Label>("1"),
                           ui.make<widget::Label>("2"),
                           ui.make<widget::Label>("3")
    )
                         .build();
    REQUIRE(grid_node->columns() == 2);
    REQUIRE(grid_node->child_count() == 3);

    // Free-function counterparts in widget::authoring.
    auto free_row = widget::authoring::row(
                        widget::authoring::make<widget::Label>(graph, "L"),
                        widget::authoring::make<widget::Button>("R")
    )
                        .build();
    auto free_wrap = widget::authoring::wrap(
                         widget::authoring::make<widget::Button>("W1"),
                         widget::authoring::make<widget::Button>("W2")
    )
                         .build();
    auto free_grid = widget::authoring::grid(
                         3,
                         widget::authoring::make<widget::Label>(graph, "G1"),
                         widget::authoring::make<widget::Label>(graph, "G2")
    )
                         .build();
    CHECK(free_row->child_count() == 2);
    CHECK(free_wrap->child_count() == 2);
    CHECK(free_grid->columns() == 3);
    CHECK(free_grid->child_count() == 2);
}

TEST_CASE(
    "single-child factory shorthands and child accessors stay symmetric and prepared",
    "[authoring][factory][shorthand]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme_test::Manager themes;
    widget::BuildContext ui(graph, scope, themes);

    // Empty single-child containers report nullptr from child().
    CHECK(ui.padding(foundation::NanInsets::all(4.0F)).build()->child() == nullptr);
    CHECK(ui.surface().build()->child() == nullptr);
    CHECK(ui.center().build()->child() == nullptr);
    CHECK(ui.expanded().build()->child() == nullptr);
    CHECK(ui.flex_item().build()->child() == nullptr);
    CHECK(ui.scroll_view().build()->child() == nullptr);

    std::shared_ptr<widget::Label> padded_label;
    auto padded = ui.padding(
                        foundation::NanInsets::symmetric(4.0F, 8.0F),
                        ui.make<widget::Label>("Padded").expose(padded_label)
    )
                      .build();
    REQUIRE(padded->child_count() == 1);
    CHECK(padded->child() == padded_label.get());

    reactive::Signal<float> radius(graph, 6.0F);
    std::shared_ptr<widget::Label> surface_label;
    auto surfaced = ui.surface(ui.make<widget::Label>("Surfaced").expose(surface_label))
                        .padding(foundation::NanInsets::all(6.0F))
                        .bind(widget::visual::container.radius, radius)
                        .build();
    REQUIRE(surfaced->child_count() == 1);
    CHECK(surfaced->child() == surface_label.get());
    CHECK(surfaced->resolved_style().radius == Catch::Approx(6.0F));
    radius.set(14.0F);
    CHECK(surfaced->resolved_style().radius == Catch::Approx(14.0F));

    auto replacement = ui.make<widget::Label>("Replaced").build();
    surfaced->set_child(replacement);
    CHECK(surfaced->child_count() == 1);
    CHECK(surfaced->child() == replacement.get());
    CHECK(surface_label->parent() == nullptr);

    std::shared_ptr<widget::Label> centered_label;
    auto centered = ui.center(ui.make<widget::Label>("Centered").expose(centered_label)).build();
    CHECK(centered->child() == centered_label.get());

    std::shared_ptr<widget::Label> exp1_label;
    std::shared_ptr<widget::Label> exp2_label;
    auto exp1 = ui.expanded(ui.make<widget::Label>("Flex1").expose(exp1_label)).build();
    auto exp2 = ui.expanded(3, ui.make<widget::Label>("Flex3").expose(exp2_label)).build();
    CHECK(exp1->flex() == 1);
    CHECK(exp1->child() == exp1_label.get());
    CHECK(exp2->flex() == 3);
    CHECK(exp2->child() == exp2_label.get());

    std::shared_ptr<widget::Label> flex_default_label;
    std::shared_ptr<widget::Label> flex_policy_label;
    auto item_default =
        ui.flex_item(ui.make<widget::Label>("Item1").expose(flex_default_label)).build();
    auto item_policy = ui.flex_item(
                             scene::LayoutFlexPolicy {.grow = 2.0F, .shrink = 0.5F},
                             ui.make<widget::Label>("Item2").expose(flex_policy_label)
    )
                           .build();
    CHECK(item_default->child() == flex_default_label.get());
    CHECK(item_policy->child() == flex_policy_label.get());
    CHECK(item_policy->policy().grow == Catch::Approx(2.0F));

    std::shared_ptr<widget::Column> scroll_v_body;
    std::shared_ptr<widget::Row> scroll_h_body;
    auto scroll_v =
        ui.scroll_view(ui.column(ui.make<widget::Label>("RowA")).expose(scroll_v_body)).build();
    auto scroll_h = ui.scroll_view(
                          widget::ScrollAxis::horizontal,
                          ui.row(ui.make<widget::Label>("ColA")).expose(scroll_h_body)
    )
                        .build();
    CHECK(scroll_v->axis() == widget::ScrollAxis::vertical);
    CHECK(scroll_v->child() == scroll_v_body.get());
    CHECK(scroll_h->axis() == widget::ScrollAxis::horizontal);
    CHECK(scroll_h->child() == scroll_h_body.get());

    // Free-function single-child overloads in widget::authoring.
    auto free_surface_default =
        widget::authoring::surface(widget::authoring::make<widget::Label>(graph, "S1")).build();
    auto free_surface_themed = widget::authoring::surface(
                                   themes.theme(),
                                   widget::authoring::make<widget::Label>(graph, "S2")
    )
                                   .build();
    auto free_expanded =
        widget::authoring::expanded(2, widget::authoring::make<widget::Label>(graph, "E2")).build();
    CHECK(free_surface_default->child() != nullptr);
    CHECK(free_surface_themed->child() != nullptr);
    CHECK(free_expanded->flex() == 2);
    CHECK(free_expanded->child() != nullptr);
}

TEST_CASE(
    "fill consumes the full main-axis limit while expanded shares remaining space",
    "[authoring][factory][shorthand][layout]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme_test::Manager themes;
    widget::BuildContext ui(graph, scope, themes);

    auto fill_row = ui.row(
                          ui.make<widget::Label>("Title").width(scene::fill),
                          ui.make<widget::Button>("Tail").width(40.0F)
    )
                        .width(200.0F)
                        .height(40.0F)
                        .build();
    auto expanded_row = ui.row(
                              ui.expanded(ui.make<widget::Label>("Title")),
                              ui.make<widget::Button>("Tail").width(40.0F)
    )
                            .width(200.0F)
                            .height(40.0F)
                            .build();

    scene::NanSceneTree fill_tree;
    fill_tree.set_root(fill_row);
    fill_row->mark_layout_dirty();
    REQUIRE(fill_tree.layout_root(foundation::NanSize(200.0F, 40.0F)) == 1);
    scene::NanSceneTree expanded_tree;
    expanded_tree.set_root(expanded_row);
    expanded_row->mark_layout_dirty();
    REQUIRE(expanded_tree.layout_root(foundation::NanSize(200.0F, 40.0F)) == 1);

    auto* fill_tail = fill_row->get_child(1)->as_control();
    auto* expanded_label = expanded_row->get_child(0)->as_control();
    auto* expanded_tail = expanded_row->get_child(1)->as_control();
    REQUIRE(fill_tail != nullptr);
    REQUIRE(expanded_label != nullptr);
    REQUIRE(expanded_tail != nullptr);
    CHECK(fill_tail->global_bounds().get_left() == Catch::Approx(200.0F));
    CHECK(expanded_label->global_bounds().get_width() == Catch::Approx(160.0F));
    CHECK(expanded_tail->global_bounds().get_left() == Catch::Approx(160.0F));
}

TEST_CASE(
    "authoring text field exposes placeholder, read-only, and invalid shorthands",
    "[authoring][text-field]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};

    auto field = ui.make<widget::TextField>("value", "initial")
                     .placeholder("Enter a value")
                     .read_only(true)
                     .invalid(true)
                     .build();
    REQUIRE(field->placeholder() == "Enter a value");
    REQUIRE(field->read_only());
    REQUIRE(field->invalid());
}

TEST_CASE(
    "authoring caret shorthands configure TextField and TextArea",
    "[authoring][text-field][caret]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};

    auto field = ui.make<widget::TextField>("", "Name")
                     .caret_shape(widget::CaretShape::outline)
                     .caret_blink(true)
                     .caret_blink_interval(0.2F)
                     .build();
    CHECK(field->caret_shape() == widget::CaretShape::outline);
    CHECK(field->caret_blink());
    CHECK(field->caret_blink_interval() == Catch::Approx(0.2F));

    auto area = ui.make<widget::TextArea>("", "Notes")
                    .caret_style(widget::CaretStyle {.shape = widget::CaretShape::block})
                    .build();
    CHECK(area->caret_shape() == widget::CaretShape::block);
}

TEST_CASE(
    "authoring text_wrap and text_overflow shorthands work on Label and Button",
    "[authoring][text][wrap]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};

    auto label = ui.make<widget::Label>("Multi-line text")
                     .text_wrap(theme::TextWrap::wrap)
                     .text_overflow(theme::TextOverflow::ellipsis)
                     .max_lines(2)
                     .build();
    CHECK(label->wrap() == theme::TextWrap::wrap);
    CHECK(label->overflow() == theme::TextOverflow::ellipsis);
    CHECK(label->max_lines() == 2);

    auto button = ui.make<widget::Button>("Wrapped Button")
                      .text_wrap(theme::TextWrap::wrap)
                      .text_overflow(theme::TextOverflow::clip)
                      .build();
    CHECK(button->text_wrap() == theme::TextWrap::wrap);
    CHECK(button->text_overflow() == theme::TextOverflow::clip);
}

TEST_CASE(
    "text-bearing and form widgets support zero-arg create and ui.make defaults",
    "[authoring][defaults]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    widget::BuildContext ui {graph, scope, themes};

    // Direct T::create() with default empty text/label.
    CHECK(widget::Button::create()->text().empty());
    CHECK(widget::Checkbox::create()->label().empty());
    CHECK(widget::Switch::create()->label().empty());
    CHECK(widget::Toggle::create()->text().empty());
    CHECK(widget::Badge::create()->text().empty());
    CHECK(widget::Chip::create()->text().empty());
    CHECK(widget::RadioButton::create()->label().empty());
    CHECK(widget::Slider::create()->label().empty());

    // Authoring ui.make<T>() with zero extra arguments.
    auto button = ui.make<widget::Button>().build();
    CHECK(button->text().empty());
    button->set_text("Submit");
    CHECK(button->text() == "Submit");

    CHECK(ui.make<widget::Checkbox>().build()->label().empty());
    CHECK(ui.make<widget::Switch>().build()->label().empty());
    CHECK(ui.make<widget::Toggle>().build()->text().empty());
    CHECK(ui.make<widget::Badge>().build()->text().empty());
    CHECK(ui.make<widget::Chip>().build()->text().empty());
    CHECK(ui.make<widget::RadioButton>().build()->label().empty());
    CHECK(ui.make<widget::Slider>().build()->label().empty());
    CHECK(ui.make<widget::TextField>().build()->value().empty());
    CHECK(ui.make<widget::TextArea>().build()->value().empty());
    CHECK(ui.make<widget::Avatar>().build()->name().empty());
    CHECK(ui.make<widget::Dialog>().build()->title().empty());
    auto alert = ui.make<widget::Alert>().build();
    CHECK(alert->tone() == theme::AlertTone::info);
    CHECK(alert->title().empty());
    CHECK(ui.make<widget::Tabs>().build()->label_count() == 0);
    CHECK(ui.make<widget::Select>().build()->option_count() == 0);

    // Signal-bound overloads with defaulted label/placeholder remain unambiguous.
    reactive::Signal<bool> flag(graph, true);
    reactive::Signal<float> level(graph, 0.5F);
    reactive::Signal<std::string> text(graph, "hello");

    auto bound_checkbox = ui.make<widget::Checkbox>(flag).build();
    CHECK(bound_checkbox->label().empty());
    CHECK(bound_checkbox->checked());

    auto bound_switch = ui.make<widget::Switch>(flag).build();
    CHECK(bound_switch->label().empty());
    CHECK(bound_switch->checked());

    auto bound_toggle = ui.make<widget::Toggle>(flag).build();
    CHECK(bound_toggle->text().empty());
    CHECK(bound_toggle->checked());

    auto bound_slider = ui.make<widget::Slider>(level).build();
    CHECK(bound_slider->label().empty());
    CHECK(bound_slider->value() == Catch::Approx(0.5F));

    auto bound_field = ui.make<widget::TextField>(text).build();
    CHECK(bound_field->value() == "hello");
    CHECK(bound_field->placeholder().empty());

    auto bound_area = ui.make<widget::TextArea>(text).build();
    CHECK(bound_area->value() == "hello");
    CHECK(bound_area->placeholder().empty());
}

namespace
{
    class CustomExtendedWidget final: public scene::NanControl {
    public:
        explicit CustomExtendedWidget(widget::BuildContext) {}

        void set_custom_tag(std::string tag) {
            tag_ = std::move(tag);
        }

        [[nodiscard]] auto custom_tag() const -> std::string_view {
            return tag_;
        }

    private:
        std::string tag_;
    };
} // namespace

template<typename Derived>
struct nandina::widget::authoring::BuilderExtension<Derived, CustomExtendedWidget> {
    auto custom_tag(std::string tag) -> Derived& {
        auto& self = static_cast<Derived&>(*this);
        self.get().set_custom_tag(std::move(tag));
        return self;
    }
};

namespace
{
    template<typename B>
    concept HasBuilderOnClick = requires(B& b) { b.on_click([] {}); };
    template<typename B>
    concept HasBuilderLabelAlign = requires(B& b) { b.label_align(theme::TextAlign::center); };
    template<typename B>
    concept HasBuilderTextAlign = requires(B& b) { b.text_align(theme::TextAlign::center); };
    template<typename B>
    concept HasBuilderTextVerticalAlign =
        requires(B& b) { b.text_vertical_align(theme::TextVerticalAlign::center); };
    template<typename B, typename T>
    concept HasBuilderTone = requires(B& b, T tone) { b.tone(tone); };
    template<typename B>
    concept HasBuilderIndeterminate = requires(B& b) { b.indeterminate(true); };
    template<typename B>
    concept HasBuilderRatio = requires(B& b) { b.ratio(0.5F); };
    template<typename B>
    concept HasBuilderPlacement = requires(B& b) { b.placement(widget::OverlayPlacement::top); };
    template<typename B>
    concept HasBuilderOverlayAlignment =
        requires(B& b) { b.alignment(widget::OverlayAlignment::center); };
    template<typename B>
    concept HasBuilderLayoutAlignment =
        requires(B& b) { b.alignment(widget::LayoutAlignment::center); };
    template<typename B>
    concept HasBuilderBindText =
        requires(B& b, reactive::Signal<std::string>& s) { b.bind_text(s); };
    template<typename B>
    concept HasBuilderBindRef =
        requires(B& b, const scene::NodeRef<scene::NanControl>& r) { b.bind(r); };
    template<typename B>
    concept HasBuilderRef =
        requires(B& b, const scene::NodeRef<scene::NanControl>& r) { b.ref(r); };
    template<typename B>
    concept HasBuilderCustomTag = requires(B& b) { b.custom_tag("ok"); };
    template<typename B>
    concept HasBuilderRvalueSignalText =
        requires(B& b, reactive::Signal<std::string>&& s) { b.text(std::move(s)); };
    template<typename B>
    concept HasBuilderOrientationAxis =
        requires(B& b) { b.orientation(widget::LayoutAxis::vertical); };
    template<typename B>
    concept HasBuilderUniformGap = requires(B& b) { b.gap(12.0F); };
    template<typename B>
    concept HasBuilderTwoAxisGap = requires(B& b) { b.gap(12.0F, 8.0F); };
    template<typename B>
    concept HasBuilderColumnGap = requires(B& b) { b.column_gap(10.0F); };
    template<typename B>
    concept HasBuilderRowGap = requires(B& b) { b.row_gap(8.0F); };
    template<typename B>
    concept HasBuilderRunGap = requires(B& b) { b.run_gap(8.0F); };
    template<typename B>
    concept HasBuilderIntColumns = requires(B& b) { b.columns(3); };
    template<typename B>
    concept HasBuilderSignalIntColumns = requires(B& b, reactive::Signal<int>& s) { b.columns(s); };
    template<typename B>
    concept HasBuilderRvalueSignalIntColumns =
        requires(B& b, reactive::Signal<int>&& s) { b.columns(std::move(s)); };
    template<typename B>
    concept HasBuilderTableColumns =
        requires(B& b, std::vector<widget::TableColumn> cols) { b.columns(std::move(cols)); };
    template<typename B>
    concept HasBuilderMainAlignment =
        requires(B& b) { b.main_alignment(widget::LayoutAlignment::center); };
    template<typename B>
    concept HasBuilderRunAlignment =
        requires(B& b) { b.run_alignment(widget::LayoutAlignment::center); };

    using LabelBuilder = widget::authoring::NodeBuilder<widget::Label>;
    using ButtonBuilder = widget::authoring::NodeBuilder<widget::Button>;
    using BadgeBuilder = widget::authoring::NodeBuilder<widget::Badge>;
    using AlertBuilder = widget::authoring::NodeBuilder<widget::Alert>;
    using TooltipBuilder = widget::authoring::NodeBuilder<widget::Tooltip>;
    using DividerBuilder = widget::authoring::NodeBuilder<widget::Divider>;
    using GridBuilder = widget::authoring::NodeBuilder<widget::Grid>;
    using TableBuilder = widget::authoring::NodeBuilder<widget::Table>;
    using RowBuilder = widget::authoring::NodeBuilder<widget::Row>;
    using ColumnBuilder = widget::authoring::NodeBuilder<widget::Column>;
    using FlexBuilder = widget::authoring::NodeBuilder<widget::Flex>;
    using WrapBuilder = widget::authoring::NodeBuilder<widget::Wrap>;
    using CustomBuilder = widget::authoring::NodeBuilder<CustomExtendedWidget>;

    // Label only sees text capabilities, never button/overlay/checkbox/resizable/layout methods.
    static_assert(HasBuilderTextAlign<LabelBuilder>);
    static_assert(HasBuilderTextVerticalAlign<LabelBuilder>);
    static_assert(HasBuilderRef<LabelBuilder>);
    static_assert(!HasBuilderOnClick<LabelBuilder>);
    static_assert(!HasBuilderLabelAlign<LabelBuilder>);
    static_assert(!HasBuilderTone<LabelBuilder, theme::ButtonTone>);
    static_assert(!HasBuilderIndeterminate<LabelBuilder>);
    static_assert(!HasBuilderRatio<LabelBuilder>);
    static_assert(!HasBuilderPlacement<LabelBuilder>);
    static_assert(!HasBuilderOverlayAlignment<LabelBuilder>);
    static_assert(!HasBuilderLayoutAlignment<LabelBuilder>);
    static_assert(!HasBuilderBindText<LabelBuilder>);
    static_assert(!HasBuilderBindRef<LabelBuilder>);
    static_assert(!HasBuilderCustomTag<LabelBuilder>);
    static_assert(!HasBuilderRvalueSignalText<LabelBuilder>);
    static_assert(!HasBuilderUniformGap<LabelBuilder>);
    static_assert(!HasBuilderTwoAxisGap<LabelBuilder>);
    static_assert(!HasBuilderColumnGap<LabelBuilder>);
    static_assert(!HasBuilderRowGap<LabelBuilder>);
    static_assert(!HasBuilderRunGap<LabelBuilder>);
    static_assert(!HasBuilderIntColumns<LabelBuilder>);
    static_assert(!HasBuilderMainAlignment<LabelBuilder>);
    static_assert(!HasBuilderRunAlignment<LabelBuilder>);

    // Button shares unified text_align, gets only ButtonTone, never vertical align or layout-only methods.
    static_assert(HasBuilderOnClick<ButtonBuilder>);
    static_assert(HasBuilderTextAlign<ButtonBuilder>);
    static_assert(HasBuilderTone<ButtonBuilder, theme::ButtonTone>);
    static_assert(!HasBuilderTone<ButtonBuilder, theme::BadgeTone>);
    static_assert(!HasBuilderLabelAlign<ButtonBuilder>);
    static_assert(!HasBuilderTextVerticalAlign<ButtonBuilder>);
    static_assert(!HasBuilderIndeterminate<ButtonBuilder>);
    static_assert(!HasBuilderPlacement<ButtonBuilder>);
    static_assert(!HasBuilderIntColumns<ButtonBuilder>);
    static_assert(!HasBuilderColumnGap<ButtonBuilder>);
    static_assert(!HasBuilderRowGap<ButtonBuilder>);
    static_assert(!HasBuilderRunGap<ButtonBuilder>);
    static_assert(!HasBuilderMainAlignment<ButtonBuilder>);

    // Layout & grid containers expose only their own spacing, alignment and columns capabilities.
    static_assert(HasBuilderUniformGap<GridBuilder>);
    static_assert(HasBuilderTwoAxisGap<GridBuilder>);
    static_assert(HasBuilderColumnGap<GridBuilder>);
    static_assert(HasBuilderRowGap<GridBuilder>);
    static_assert(HasBuilderIntColumns<GridBuilder>);
    static_assert(HasBuilderSignalIntColumns<GridBuilder>);
    static_assert(!HasBuilderRvalueSignalIntColumns<GridBuilder>);
    static_assert(!HasBuilderRunGap<GridBuilder>);
    static_assert(!HasBuilderMainAlignment<GridBuilder>);
    static_assert(!HasBuilderRunAlignment<GridBuilder>);

    static_assert(HasBuilderColumnGap<TableBuilder>);
    static_assert(HasBuilderRowGap<TableBuilder>);
    static_assert(HasBuilderTableColumns<TableBuilder>);
    static_assert(!HasBuilderUniformGap<TableBuilder>);
    static_assert(!HasBuilderTwoAxisGap<TableBuilder>);

    static_assert(HasBuilderUniformGap<RowBuilder>);
    static_assert(!HasBuilderTwoAxisGap<RowBuilder>);
    static_assert(HasBuilderMainAlignment<RowBuilder>);
    static_assert(!HasBuilderRunGap<RowBuilder>);
    static_assert(!HasBuilderRunAlignment<RowBuilder>);

    static_assert(HasBuilderUniformGap<ColumnBuilder>);
    static_assert(HasBuilderMainAlignment<ColumnBuilder>);
    static_assert(HasBuilderUniformGap<FlexBuilder>);
    static_assert(HasBuilderMainAlignment<FlexBuilder>);

    static_assert(HasBuilderUniformGap<WrapBuilder>);
    static_assert(!HasBuilderTwoAxisGap<WrapBuilder>);
    static_assert(HasBuilderRunGap<WrapBuilder>);
    static_assert(HasBuilderMainAlignment<WrapBuilder>);
    static_assert(HasBuilderRunAlignment<WrapBuilder>);

    // Non-monopolistic mixins work uniformly across Badge, Alert, Tooltip, Divider.
    static_assert(HasBuilderTone<BadgeBuilder, theme::BadgeTone>);
    static_assert(!HasBuilderTone<BadgeBuilder, theme::ButtonTone>);
    static_assert(HasBuilderTone<AlertBuilder, theme::AlertTone>);
    static_assert(HasBuilderPlacement<TooltipBuilder>);
    static_assert(HasBuilderOrientationAxis<DividerBuilder>);

    // Third-party BuilderExtension attaches only to its target widget.
    static_assert(HasBuilderCustomTag<CustomBuilder>);
} // namespace

TEST_CASE(
    "NodeBuilder unified reactive property overloads and BuilderExtension",
    "[authoring][mixins][reactive]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme_test::Manager themes;
    widget::BuildContext ui(graph, scope, themes);

    auto& count = ui.signal<int>(10);
    auto& text = ui.computed([&count] { return std::to_string(count.get()); });
    auto& disabled = ui.signal<bool>(false);
    auto& checked = ui.signal<bool>(true);
    auto& slider_val = ui.signal<float>(0.25F);
    auto& field_val = ui.signal<std::string>("init");
    auto& align = ui.signal<theme::TextAlign>(theme::TextAlign::center);
    auto& valign = ui.signal<theme::TextVerticalAlign>(theme::TextVerticalAlign::center);
    auto& btn_tone = ui.signal<theme::ButtonTone>(theme::ButtonTone::primary);

    auto label = ui.make<widget::Label>()
                     .width(50)
                     .height(50)
                     .text(text)
                     .text_align(align)
                     .text_vertical_align(valign)
                     .build();

    auto button = ui.make<widget::Button>()
                      .text(text)
                      .tone(btn_tone)
                      .text_align(theme::TextAlign::start)
                      .disabled(disabled)
                      .build();

    auto checkbox = ui.make<widget::Checkbox>("Accept").checked(checked).build();
    auto slider = ui.make<widget::Slider>("Level").value(slider_val).build();
    auto field = ui.make<widget::TextField>().value(field_val).build();
    auto custom = ui.make<CustomExtendedWidget>().width(40).custom_tag("ext").build();

    CHECK(label->text() == "10");
    CHECK(label->align() == theme::TextAlign::center);
    CHECK(label->vertical_align() == theme::TextVerticalAlign::center);
    CHECK(button->text() == "10");
    CHECK(button->tone() == theme::ButtonTone::primary);
    CHECK(button->resolved_style().label.align == theme::TextAlign::start);
    CHECK_FALSE(button->disabled());
    CHECK(checkbox->checked());
    CHECK(slider->value() == Catch::Approx(0.25F));
    CHECK(field->value() == "init");
    CHECK(custom->custom_tag() == "ext");

    count.set(42);
    disabled.set(true);
    checked.set(false);
    slider_val.set(0.75F);
    field_val.set("updated");
    align.set(theme::TextAlign::end);
    valign.set(theme::TextVerticalAlign::bottom);
    btn_tone.set(theme::ButtonTone::danger);

    CHECK(label->text() == "42");
    CHECK(label->align() == theme::TextAlign::end);
    CHECK(label->vertical_align() == theme::TextVerticalAlign::bottom);
    CHECK(button->text() == "42");
    CHECK(button->tone() == theme::ButtonTone::danger);
    CHECK(button->disabled());
    CHECK_FALSE(checkbox->checked());
    CHECK(slider->value() == Catch::Approx(0.75F));
    CHECK(field->value() == "updated");
}

TEST_CASE(
    "NodeBuilder exposes Grid/Table/Row/Wrap spacing, columns and alignment mixins",
    "[authoring][mixins][layout][grid]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme_test::Manager themes;
    widget::BuildContext ui(graph, scope, themes);

    // Grid uniform 1-arg and 2-arg gap, plus explicit column_gap/row_gap.
    auto uniform_grid = ui.grid(2).gap(12.0F).build();
    CHECK(uniform_grid->columns() == 2);
    CHECK(uniform_grid->column_gap() == Catch::Approx(12.0F));
    CHECK(uniform_grid->row_gap() == Catch::Approx(12.0F));

    auto split_grid = ui.grid(3).gap(16.0F, 8.0F).build();
    CHECK(split_grid->columns() == 3);
    CHECK(split_grid->column_gap() == Catch::Approx(16.0F));
    CHECK(split_grid->row_gap() == Catch::Approx(8.0F));

    // Reactive Grid columns and gaps update live and preserve clamping invariants.
    auto& cols = ui.signal<int>(2);
    auto& col_gap = ui.signal<float>(10.0F);
    auto& row_gap = ui.signal<float>(6.0F);
    auto& cross_align = ui.signal<widget::LayoutAlignment>(widget::LayoutAlignment::center);
    auto reactive_grid = ui.grid()
                             .columns(cols)
                             .column_gap(col_gap)
                             .row_gap(row_gap)
                             .cross_alignment(cross_align)
                             .build();

    CHECK(reactive_grid->columns() == 2);
    CHECK(reactive_grid->column_gap() == Catch::Approx(10.0F));
    CHECK(reactive_grid->row_gap() == Catch::Approx(6.0F));
    CHECK(reactive_grid->cross_alignment() == widget::LayoutAlignment::center);

    cols.set(4);
    col_gap.set(18.0F);
    row_gap.set(14.0F);
    cross_align.set(widget::LayoutAlignment::stretch);
    CHECK(reactive_grid->columns() == 4);
    CHECK(reactive_grid->column_gap() == Catch::Approx(18.0F));
    CHECK(reactive_grid->row_gap() == Catch::Approx(14.0F));
    CHECK(reactive_grid->cross_alignment() == widget::LayoutAlignment::stretch);

    cols.set(0);
    col_gap.set(-5.0F);
    CHECK(reactive_grid->columns() == 1);
    CHECK(reactive_grid->column_gap() == Catch::Approx(0.0F));

    // Reactive uniform gap on Grid binds cleanly to 1-arg Grid::set_gap(float).
    auto& uniform_gap = ui.signal<float>(8.0F);
    auto reactive_uniform_grid = ui.grid(2).gap(uniform_gap).build();
    CHECK(reactive_uniform_grid->column_gap() == Catch::Approx(8.0F));
    CHECK(reactive_uniform_grid->row_gap() == Catch::Approx(8.0F));
    uniform_gap.set(20.0F);
    CHECK(reactive_uniform_grid->column_gap() == Catch::Approx(20.0F));
    CHECK(reactive_uniform_grid->row_gap() == Catch::Approx(20.0F));

    // Row/Column/Wrap main_alignment, run_gap and run_alignment (static & reactive).
    auto& main_align = ui.signal<widget::LayoutAlignment>(widget::LayoutAlignment::space_between);
    auto& run_gap = ui.signal<float>(12.0F);
    auto& run_align = ui.signal<widget::LayoutAlignment>(widget::LayoutAlignment::center);

    auto row = ui.row().main_alignment(main_align).build();
    auto wrap = ui.wrap()
                    .gap(8.0F)
                    .run_gap(run_gap)
                    .main_alignment(widget::LayoutAlignment::end)
                    .run_alignment(run_align)
                    .build();

    CHECK(row->main_alignment() == widget::LayoutAlignment::space_between);
    CHECK(wrap->gap() == Catch::Approx(8.0F));
    CHECK(wrap->run_gap() == Catch::Approx(12.0F));
    CHECK(wrap->main_alignment() == widget::LayoutAlignment::end);
    CHECK(wrap->run_alignment() == widget::LayoutAlignment::center);

    main_align.set(widget::LayoutAlignment::center);
    run_gap.set(24.0F);
    run_align.set(widget::LayoutAlignment::stretch);
    CHECK(row->main_alignment() == widget::LayoutAlignment::center);
    CHECK(wrap->run_gap() == Catch::Approx(24.0F));
    CHECK(wrap->run_alignment() == widget::LayoutAlignment::stretch);
}

TEST_CASE(
    "NodeBuilder exposes Image source, scale, alignment, tint, placeholder and load_mode",
    "[authoring][mixins][image]"
) {
    using ImageBuilder = widget::authoring::NodeBuilder<widget::Image>;
    using LabelBuilder = widget::authoring::NodeBuilder<widget::Label>;

    constexpr auto has_source = []<typename B>() {
        return requires(B& b) { b.source("res://assets/a.png"); };
    };
    constexpr auto has_signal_source = []<typename B>() {
        return requires(B& b, reactive::Signal<std::string>& s) { b.source(s); };
    };
    constexpr auto has_signal_scale = []<typename B>() {
        return requires(B& b, reactive::Signal<widget::ImageScale>& s) { b.image_scale(s); };
    };
    constexpr auto has_tint = []<typename B>() {
        return requires(B& b) { b.tint(foundation::NanColor::from_hex(0xFFFFFF)); };
    };
    constexpr auto has_signal_tint = []<typename B>() {
        return requires(B& b, reactive::Signal<foundation::NanColor>& s) { b.tint(s); };
    };
    constexpr auto has_placeholder_and_load_mode = []<typename B>() {
        return requires(B& b) {
            b.placeholder_color(foundation::NanColor::from_hex(0x222222));
            b.load_mode(widget::ImageLoadMode::synchronous);
        };
    };

    static_assert(has_source.template operator()<ImageBuilder>());
    static_assert(has_signal_source.template operator()<ImageBuilder>());
    static_assert(has_signal_scale.template operator()<ImageBuilder>());
    static_assert(has_tint.template operator()<ImageBuilder>());
    static_assert(has_signal_tint.template operator()<ImageBuilder>());
    static_assert(has_placeholder_and_load_mode.template operator()<ImageBuilder>());
    static_assert(!has_source.template operator()<LabelBuilder>());
    static_assert(!has_tint.template operator()<LabelBuilder>());
    static_assert(!has_placeholder_and_load_mode.template operator()<LabelBuilder>());

    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme_test::Manager themes;
    widget::BuildContext ui(graph, scope, themes);

    auto& uri = ui.signal<std::string>("res://assets/alice.jpg");
    auto& scale = ui.signal<widget::ImageScale>(widget::ImageScale::cover);
    auto& align = ui.signal<widget::ImageAlignment>(widget::ImageAlignment::center);
    auto& tint = ui.signal<foundation::NanColor>(foundation::NanColor::from_hex(0xFFFFFF));

    auto img = ui.make<widget::Image>()
                   .source(uri)
                   .image_scale(scale)
                   .alignment(align)
                   .tint(tint)
                   .placeholder_color(foundation::NanColor::from_hex(0x111111))
                   .load_mode(widget::ImageLoadMode::synchronous)
                   .build();

    CHECK(img->source() == "res://assets/alice.jpg");
    CHECK(img->scale_mode() == widget::ImageScale::cover);
    CHECK(img->alignment() == widget::ImageAlignment::center);
    CHECK(img->tint() == foundation::NanColor::from_hex(0xFFFFFF));
    CHECK(img->placeholder_color() == foundation::NanColor::from_hex(0x111111));
    CHECK(img->load_mode() == widget::ImageLoadMode::synchronous);

    uri.set("res://assets/bob.png");
    scale.set(widget::ImageScale::contain);
    align.set(widget::ImageAlignment::end);
    tint.set(foundation::NanColor::from_hex(0xFF8800));

    CHECK(img->source() == "res://assets/bob.png");
    CHECK(img->scale_mode() == widget::ImageScale::contain);
    CHECK(img->alignment() == widget::ImageAlignment::end);
    CHECK(img->tint() == foundation::NanColor::from_hex(0xFF8800));
}
