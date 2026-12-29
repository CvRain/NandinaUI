#include "theme_test_support.hpp"
//
// Widget-layer unit tests (Catch2 v3).
//
// Verifies the scene + reactive seam: a NanControl has size-based hit-testing and
// bounds; a BindableRect bound to signals updates its scene-node attributes when
// those signals change, and stops updating once unmounted (EffectScope cleared).
//

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <nandina/reactive/reactive.hpp>
#include <nandina/render/draw_context.hpp>
#include <nandina/render/render_device.hpp>
#include <nandina/scene/canvas_layer.hpp>
#include <nandina/scene/control.hpp>
#include <nandina/scene/input_event.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/text/text_layout_backend.hpp>
#include <nandina/theme/visual_state.hpp>
#include <nandina/widget/bindable_rect.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/card.hpp>
#include <nandina/widget/checkbox.hpp>
#include <nandina/widget/declarative.hpp>
#include <nandina/widget/internal/text_style_bridge.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/layout.hpp>
#include <nandina/widget/primitives/editable_text.hpp>
#include <nandina/widget/primitives/text.hpp>
#include <nandina/widget/scroll_view.hpp>
#include <nandina/widget/slider.hpp>
#include <nandina/widget/switch.hpp>
#include <nandina/widget/text_field.hpp>

#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace nandina;

namespace
{

    /// Minimal recording device (rect fills only) for asserting draw output.
    class RecordingDevice final: public render::IRenderDevice {
    public:
        struct RectCall {
            foundation::NanRect rect;
            float alpha;
        };
        struct TextCall {
            std::string text;
            float alpha;
            foundation::NanPoint position;
        };
        struct LineCall {
            foundation::NanPoint start;
            foundation::NanPoint end;
        };
        int line_count = 0;
        int outline_count = 0;
        int rounded_count = 0;
        int clip_clears = 0;
        std::vector<RectCall> rects;
        std::vector<TextCall> texts;
        std::vector<LineCall> lines;
        std::vector<foundation::NanRect> outline_rects;
        std::vector<foundation::NanRect> clips;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect& rect) override {
            clips.push_back(rect);
        }
        void clear_clip() override {
            ++clip_clears;
        }
        void draw_rect(const foundation::NanRect& r, const foundation::NanColor& c) override {
            rects.push_back({r, c.alpha()});
        }
        void draw_rect_outline(
            const foundation::NanRect& rect,
            float,
            const foundation::NanColor&
        ) override {
            ++outline_count;
            outline_rects.push_back(rect);
        }
        void
        draw_rounded_rect(const foundation::NanRect&, float, const foundation::NanColor&) override {
            ++rounded_count;
        }
        void draw_line(
            const foundation::NanPoint& start,
            const foundation::NanPoint& end,
            float,
            const foundation::NanColor&
        ) override {
            ++line_count;
            lines.push_back({.start = start, .end = end});
        }
        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
        }
        void draw_text(
            std::string_view text,
            const foundation::NanPoint& position,
            float,
            const foundation::NanColor& color
        ) override {
            texts.push_back({std::string(text), color.alpha(), position});
        }
    };

    class ScaleRecordingDevice final: public render::IRenderDevice {
    public:
        struct LineCall {
            foundation::NanPoint start;
            foundation::NanPoint end;
            float thickness = 0.0F;
        };
        struct TextCall {
            foundation::NanPoint position;
            float font_size = 0.0F;
        };

        std::vector<foundation::NanRect> rounded_rects;
        std::vector<foundation::NanRect> rects;
        std::vector<LineCall> lines;
        std::vector<TextCall> texts;
        foundation::NanPoint circle_center;
        float circle_radius = 0.0F;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect& rect, const foundation::NanColor&) override {
            rects.push_back(rect);
        }
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void draw_rounded_rect(
            const foundation::NanRect& rect,
            float,
            const foundation::NanColor&
        ) override {
            rounded_rects.push_back(rect);
        }
        void draw_line(
            const foundation::NanPoint& start,
            const foundation::NanPoint& end,
            float thickness,
            const foundation::NanColor&
        ) override {
            lines.push_back({.start = start, .end = end, .thickness = thickness});
        }
        void draw_circle(
            const foundation::NanPoint& center,
            float radius,
            const foundation::NanColor&
        ) override {
            circle_center = center;
            circle_radius = radius;
        }
        void draw_text(
            std::string_view,
            const foundation::NanPoint& position,
            float font_size,
            const foundation::NanColor&
        ) override {
            texts.push_back({.position = position, .font_size = font_size});
        }
    };

    class FixedTextLayoutBackend final: public text::ITextLayoutBackend {
    public:
        mutable int calls = 0;

        [[nodiscard]] auto layout(text::TextLayoutInput input) const
            -> text::TextLayoutResult override {
            ++calls;
            return text::TextLayoutResult {
                .size = foundation::NanSize(42.0F, 18.0F),
                .lines =
                    {
                        text::TextLayoutLine {
                            .text_offset = 0,
                            .text_length = input.text.size(),
                            .visible_text = "backend",
                            .caret_stops =
                                {
                                    text::TextCaretStop {
                                        .source_offset = 0,
                                        .x = 0.0F,
                                    },
                                    text::TextCaretStop {
                                        .source_offset =
                                            std::min<std::size_t>(1, input.text.size()),
                                        .x = 5.0F,
                                    },
                                    text::TextCaretStop {
                                        .source_offset = input.text.size(),
                                        .x = 42.0F,
                                        .affinity = text::TextAffinity::upstream,
                                    },
                                },
                            .size = foundation::NanSize(42.0F, 18.0F),
                            .baseline = 12.0F,
                        },
                    },
                .font_size = 12.0F,
                .baseline = 12.0F,
                .overflowed = false,
            };
        }
    };

    class FixedTextLayoutRenderer final: public text::ITextLayoutRenderer {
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

    class LayoutInvalidationProbe final: public scene::NanControl {
    public:
        int layouts = 0;
        bool invalidate_once = false;

    protected:
        void on_layout() override {
            ++layouts;
            if (invalidate_once) {
                invalidate_once = false;
                mark_layout_dirty();
            }
        }
    };

    class PaintMutationProbe final: public scene::NanControl {
    public:
        void on_draw(render::DrawContext&) override {
            set_size(foundation::NanSize(80.0F, 40.0F));
            mark_layout_dirty();
        }
    };

    struct RegionItem {
        int key = 0;
        std::string value;

        auto operator==(const RegionItem&) const -> bool = default;
    };

    class RegionControl final: public scene::NanControl {
    public:
        explicit RegionControl(int key): key(key) {}

        [[nodiscard]] auto is_focusable() const -> bool override {
            return true;
        }

        void on_enter_tree() override {
            ++enters;
        }

        void on_ready() override {
            ++readies;
        }

        void on_exit_tree() override {
            ++exits;
        }

        int key = 0;
        std::string value;
        int enters = 0;
        int readies = 0;
        int exits = 0;
    };

    class InteractiveRegionRow final: public widget::Row {
    public:
        explicit InteractiveRegionRow(int key, int& toggles, int& removals): key(key) {
            auto label = widget::FlexItem::create(
                scene::LayoutFlexPolicy {
                    .grow = 1.0F,
                    .shrink = 1.0F,
                    .limits = {.min_width = 80.0F},
                }
            );
            label->set_child(
                std::make_shared<scene::NanControl>(foundation::NanSize(120.0F, 32.0F))
            );
            toggle = widget::Button::create("完成");
            toggle->set_on_click([&toggles] { ++toggles; });
            remove = widget::Button::create("删除");
            remove->set_on_click([&removals] { ++removals; });
            set_gap(8.0F)
                .set_cross_alignment(widget::LayoutAlignment::stretch)
                .add(label)
                .add(toggle)
                .add(remove);
        }

        int key = 0;
        std::shared_ptr<widget::Button> toggle;
        std::shared_ptr<widget::Button> remove;
    };

    class MemoryClipboard final: public scene::IClipboard {
    public:
        [[nodiscard]] auto read_text() const -> std::optional<std::string> override {
            return text;
        }

        auto write_text(const std::string_view value) -> bool override {
            text = std::string(value);
            return writable;
        }

        std::optional<std::string> text;
        bool writable = true;
    };

    auto opaque_color(float light) -> foundation::NanColor {
        return foundation::NanColor::from(
            foundation::NanOklch {.light = light, .chroma = 0.1F, .hue = 120.0F, .alpha = 1.0F}
        );
    }

} // namespace

TEST_CASE(
    "ForEach reuses keyed controls and disposes removed scopes",
    "[widget][declarative][foreach]"
) {
    reactive::Graph graph;
    reactive::Signal<int> probe {graph, 0};
    reactive::Signal<std::vector<RegionItem>> items {
        graph,
        {{.key = 1, .value = "one"}, {.key = 2, .value = "two"}}
    };
    std::unordered_map<int, int> scope_runs;
    auto region = widget::ForEach<RegionItem, int, RegionControl>::create(
        graph,
        [](const RegionItem& item) { return item.key; },
        [&](reactive::ReactiveScope& scope, const RegionItem& item) {
            scope.effect([&, key = item.key] {
                (void)probe.get();
                ++scope_runs[key];
            });
            return std::make_shared<RegionControl>(item.key);
        },
        [](RegionControl& control, const RegionItem& item) { control.value = item.value; }
    );
    region->bind(items);
    scene::NanSceneTree tree;
    tree.set_root(region);

    auto* first = region->node_for(1);
    auto* second = region->node_for(2);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    REQUIRE(first->value == "one");
    REQUIRE(first->enters == 1);
    REQUIRE(first->readies == 1);
    tree.set_focus(first);

    items.set({{.key = 2, .value = "two updated"}, {.key = 1, .value = "one updated"}});
    REQUIRE(region->node_for(1) == first);
    REQUIRE(region->node_for(2) == second);
    REQUIRE(region->get_child(0) == second);
    REQUIRE(region->get_child(1) == first);
    REQUIRE(first->value == "one updated");
    REQUIRE(second->value == "two updated");
    REQUIRE(first->enters == 1);
    REQUIRE(first->readies == 1);
    REQUIRE(first->exits == 0);
    REQUIRE(tree.focused_node() == first);

    std::weak_ptr<scene::NanNode> removed = first->weak_from_this();
    items.set({{.key = 2, .value = "remaining"}});
    REQUIRE(region->item_count() == 1);
    REQUIRE(region->node_for(1) == nullptr);
    REQUIRE(removed.expired());
    REQUIRE(tree.focused_node() == nullptr);

    const auto removed_runs = scope_runs[1];
    const auto retained_runs = scope_runs[2];
    probe.set(1);
    REQUIRE(scope_runs[1] == removed_runs);
    REQUIRE(scope_runs[2] == retained_runs + 1);
}

TEST_CASE(
    "dynamic keyed rows keep button hit geometry and scroll extent",
    "[widget][declarative][scroll][input]"
) {
    reactive::Graph graph;
    reactive::Signal<std::vector<RegionItem>> items {
        graph,
        {{.key = 1, .value = "one"}, {.key = 2, .value = "two"}, {.key = 3, .value = "three"}}
    };
    int toggles = 0;
    int removals = 0;
    auto rows = widget::ForEach<RegionItem, int, InteractiveRegionRow>::create(
        graph,
        [](const RegionItem& item) { return item.key; },
        [&](reactive::ReactiveScope&, const RegionItem& item) {
            return std::make_shared<InteractiveRegionRow>(item.key, toggles, removals);
        }
    );
    rows->set_gap(8.0F).set_cross_alignment(widget::LayoutAlignment::stretch);
    rows->bind(items);
    auto content = widget::Column::create();
    content->set_cross_alignment(widget::LayoutAlignment::stretch).add(rows);
    auto scroll = widget::ScrollView::create();
    scroll->set_child(content);
    scene::NanSceneTree tree;
    tree.set_root(scroll);

    REQUIRE(tree.layout_root(foundation::NanSize(400.0F, 120.0F)) == 1);
    auto* first = rows->node_for(1);
    REQUIRE(first != nullptr);
    REQUIRE(first->remove->parent() == first);
    REQUIRE(first->width() == Catch::Approx(400.0F));

    const auto remove_point = first->remove->global_bounds().get_center();
    REQUIRE(tree.hit_test(remove_point) == first->remove.get());
    tree.dispatch_mouse_move(scene::MouseMoveEvent(remove_point, foundation::NanPoint {}));
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            remove_point,
        }
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            remove_point,
        }
    );
    REQUIRE(removals == 1);

    const auto toggle_point = first->toggle->global_bounds().get_center();
    REQUIRE(tree.hit_test(toggle_point) == first->toggle.get());
    tree.dispatch_mouse_move(scene::MouseMoveEvent(toggle_point, foundation::NanPoint {}));
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            toggle_point,
        }
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            toggle_point,
        }
    );
    REQUIRE(toggles == 1);

    std::vector<RegionItem> expanded;
    for (int key = 1; key <= 10; ++key) {
        expanded.push_back(RegionItem {.key = key, .value = std::to_string(key)});
    }
    items.set(std::move(expanded));
    REQUIRE(tree.layout_root(foundation::NanSize(400.0F, 120.0F)) == 1);
    REQUIRE(first->width() == Catch::Approx(400.0F));
    REQUIRE(scroll->maximum_scroll_offset().get_y() > 0.0F);

    const auto wheel_point = foundation::NanPoint(10.0F, 10.0F);
    tree.dispatch_mouse_wheel(
        scene::MouseWheelEvent(wheel_point, foundation::NanPoint(0.0F, -1.0F))
    );
    tree.process(0.016F);
    REQUIRE(scroll->scroll_offset().get_y() > 0.0F);
}

TEST_CASE(
    "ForEach rejects duplicate keys before changing children",
    "[widget][declarative][foreach]"
) {
    reactive::Graph graph;
    auto region = widget::ForEach<RegionItem, int, RegionControl>::create(
        graph,
        [](const RegionItem& item) { return item.key; },
        [](reactive::ReactiveScope&, const RegionItem& item) {
            return std::make_shared<RegionControl>(item.key);
        }
    );
    region->set_items({{.key = 1, .value = "one"}});
    auto* original = region->node_for(1);

    REQUIRE_THROWS_AS(region->set_items({{.key = 1}, {.key = 1}}), std::invalid_argument);
    REQUIRE(region->item_count() == 1);
    REQUIRE(region->node_for(1) == original);
}

TEST_CASE("ForEach preserves its tree when item creation fails", "[widget][declarative][foreach]") {
    reactive::Graph graph;
    auto region = widget::ForEach<RegionItem, int, RegionControl>::create(
        graph,
        [](const RegionItem& item) { return item.key; },
        [](reactive::ReactiveScope&, const RegionItem& item) {
            if (item.key == 2) {
                return std::shared_ptr<RegionControl> {};
            }
            return std::make_shared<RegionControl>(item.key);
        }
    );
    region->set_items({{.key = 1, .value = "one"}});
    auto* original = region->node_for(1);

    REQUIRE_THROWS_AS(region->set_items({{.key = 1}, {.key = 2}}), std::runtime_error);
    REQUIRE(region->item_count() == 1);
    REQUIRE(region->node_for(1) == original);
    REQUIRE(region->get_child(0) == original);
}

TEST_CASE(
    "IfRegion reuses stable branches and clears replaced scopes",
    "[widget][declarative][if]"
) {
    reactive::Graph graph;
    reactive::Signal<bool> condition {graph, false};
    reactive::Signal<int> probe {graph, 0};
    int true_runs = 0;
    int false_runs = 0;
    auto region = widget::IfRegion<RegionControl>::create(
        graph,
        [&](reactive::ReactiveScope& scope) {
            scope.effect([&] {
                (void)probe.get();
                ++true_runs;
            });
            return std::make_shared<RegionControl>(1);
        },
        [&](reactive::ReactiveScope& scope) {
            scope.effect([&] {
                (void)probe.get();
                ++false_runs;
            });
            return std::make_shared<RegionControl>(0);
        }
    );
    region->bind(condition);
    scene::NanSceneTree tree;
    tree.set_root(region);

    auto* false_branch = region->active_node();
    REQUIRE(false_branch != nullptr);
    condition.set(false);
    REQUIRE(region->active_node() == false_branch);

    std::weak_ptr<scene::NanNode> removed = false_branch->weak_from_this();
    condition.set(true);
    REQUIRE(region->condition());
    REQUIRE(region->active_node() != nullptr);
    REQUIRE(region->active_node()->key == 1);
    REQUIRE(removed.expired());

    const auto old_false_runs = false_runs;
    probe.set(1);
    REQUIRE(false_runs == old_false_runs);
    REQUIRE(true_runs == 2);
}

TEST_CASE("NanControl rect hit-test and bounds", "[widget][control]") {
    scene::NanControl c {foundation::NanSize(40, 20)};
    c.set_position(foundation::NanPoint(100, 50));

    SECTION("contains_point uses [0,w]x[0,h] local box") {
        REQUIRE(c.contains_point(foundation::NanPoint(0, 0)));
        REQUIRE(c.contains_point(foundation::NanPoint(40, 20)));
        REQUIRE(c.contains_point(foundation::NanPoint(20, 10)));
        REQUIRE_FALSE(c.contains_point(foundation::NanPoint(-1, 5)));
        REQUIRE_FALSE(c.contains_point(foundation::NanPoint(41, 5)));
    }

    SECTION("global_bounds reflects position + size") {
        const auto b = c.global_bounds();
        REQUIRE(b.get_left() == Catch::Approx(100.0F));
        REQUIRE(b.get_top() == Catch::Approx(50.0F));
        REQUIRE(b.get_width() == Catch::Approx(40.0F));
        REQUIRE(b.get_height() == Catch::Approx(20.0F));
    }
}

TEST_CASE("NanControl draws its background rect", "[widget][control][render]") {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(10, 10));
    root->set_background(opaque_color(0.5F));
    tree.set_root(root);

    tree.draw(dev);
    REQUIRE(dev.rects.size() == 1);
    REQUIRE(dev.rects[0].rect.get_width() == Catch::Approx(10.0F));
}

TEST_CASE(
    "scene text context is inherited without overriding explicit pipelines",
    "[widget][text][pipeline]"
) {
    reactive::Graph graph;
    FixedTextLayoutBackend inherited_backend;
    FixedTextLayoutRenderer inherited_renderer;
    FixedTextLayoutBackend explicit_backend;
    FixedTextLayoutRenderer explicit_renderer;
    scene::NanSceneTree tree;
    tree.set_default_text_pipeline({
        .backend = &inherited_backend,
        .renderer = &inherited_renderer,
    });

    auto root = std::make_shared<scene::NanControl>();
    auto label = widget::Label::create(graph, "label");
    auto button = widget::Button::create("button");
    auto field = widget::TextField::create("value", "placeholder");
    auto explicit_text = std::make_shared<widget::primitives::Text>("explicit");
    explicit_text->set_text_pipeline({
        .backend = &explicit_backend,
        .renderer = &explicit_renderer,
    });
    root->add_child(label);
    root->add_child(button);
    root->add_child(field);
    root->add_child(explicit_text);
    tree.set_root(root);

    REQUIRE(label->text_pipeline().backend == &inherited_backend);
    REQUIRE(label->text_pipeline().renderer == &inherited_renderer);
    REQUIRE(button->text_pipeline().backend == &inherited_backend);
    REQUIRE(button->text_pipeline().renderer == &inherited_renderer);
    REQUIRE(field->text_pipeline().backend == &inherited_backend);
    REQUIRE(field->placeholder_text().text_pipeline().renderer == &inherited_renderer);
    REQUIRE(explicit_text->text_pipeline().backend == &explicit_backend);
    REQUIRE(explicit_text->text_pipeline().renderer == &explicit_renderer);

    auto dynamic = widget::Label::create(graph, "dynamic");
    root->add_child(dynamic);
    REQUIRE(dynamic->text_pipeline().backend == &inherited_backend);
}

TEST_CASE("BindableRect: signal drives visibility across frames", "[widget][reactive]") {
    reactive::Graph g;
    reactive::Signal<bool> visible {g, true};

    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto rect = std::make_shared<widget::BindableRect>(g, foundation::NanSize(10, 10));
    rect->set_background(opaque_color(0.5F));
    rect->bind_visible(visible);
    tree.set_root(rect); // on_ready fires bind() -> effect reads visible

    // Frame 1: visible == true, one draw.
    tree.draw(dev);
    REQUIRE(dev.rects.size() == 1);

    // Flip signal; effect re-runs and sets visible=false. Next frame: no draw.
    visible.set(false);
    dev.rects.clear();
    tree.draw(dev);
    REQUIRE(dev.rects.empty());

    // Flip back.
    visible.set(true);
    dev.rects.clear();
    tree.draw(dev);
    REQUIRE(dev.rects.size() == 1);
}

TEST_CASE("BindableRect: signal drives background color", "[widget][reactive]") {
    reactive::Graph g;
    reactive::Signal<foundation::NanColor> color {g, opaque_color(0.3F)};

    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto rect = std::make_shared<widget::BindableRect>(g, foundation::NanSize(10, 10));
    rect->bind_background(color);
    tree.set_root(rect);

    tree.draw(dev);
    REQUIRE(dev.rects.size() == 1);
    const float a0 = dev.rects[0].alpha;
    REQUIRE(a0 == Catch::Approx(1.0F)); // opaque

    // Change to a semi-transparent color; next frame reflects it.
    color.set(opaque_color(0.3F).with_alpha(0.5F));
    dev.rects.clear();
    tree.draw(dev);
    REQUIRE(dev.rects.size() == 1);
    REQUIRE(dev.rects[0].alpha == Catch::Approx(0.5F));
}

TEST_CASE("BindableRect: signal drives position", "[widget][reactive]") {
    reactive::Graph g;
    reactive::Signal<foundation::NanPoint> pos {g, foundation::NanPoint(0, 0)};

    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto rect = std::make_shared<widget::BindableRect>(g, foundation::NanSize(10, 10));
    rect->set_background(opaque_color(0.5F));
    rect->bind_position(pos);
    tree.set_root(rect);

    tree.draw(dev);
    REQUIRE(dev.rects[0].rect.get_left() == Catch::Approx(0.0F));

    pos.set(foundation::NanPoint(100, 25));
    dev.rects.clear();
    tree.draw(dev);
    REQUIRE(dev.rects[0].rect.get_left() == Catch::Approx(100.0F));
    REQUIRE(dev.rects[0].rect.get_top() == Catch::Approx(25.0F));
}

TEST_CASE(
    "BindableRect: unmount clears subscriptions (no update after removal)",
    "[widget][reactive][lifecycle]"
) {
    reactive::Graph g;
    reactive::Signal<bool> visible {g, true};

    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(200, 200));
    auto rect_owned = std::make_shared<widget::BindableRect>(g, foundation::NanSize(10, 10));
    auto* rect = rect_owned.get();
    rect->set_background(opaque_color(0.5F));
    rect->bind_visible(visible);
    root->add_child(rect_owned);
    tree.set_root(root);

    // Bound and reacting.
    visible.set(false);
    REQUIRE_FALSE(rect->visible());

    // Remove from tree: on_exit_tree clears the EffectScope.
    auto detached = root->remove_child(*rect);
    // Signal changes now must not touch the detached widget.
    REQUIRE_NOTHROW(visible.set(true));
    // Its visible flag stays at the last bound value (no effect re-ran).
    REQUIRE_FALSE(rect->visible());
}

TEST_CASE(
    "Label text follows computed state changed by buttons",
    "[widget][label][button][reactive]"
) {
    reactive::Graph graph;
    reactive::Signal<int> count {graph, 0};
    auto* text = reactive::make_computed(graph, [&] {
        return std::string("Count: ") + std::to_string(count.get());
    });

    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(320.0F, 160.0F));

    auto label = std::make_shared<widget::Label>(graph);
    label->bind_text(*text);
    root->add_child(label);

    auto decrement = std::make_shared<widget::Button>("-1");
    decrement->set_position(foundation::NanPoint(0.0F, 48.0F));
    decrement->set_on_click([&] { count.update([](int& value) { --value; }); });
    root->add_child(decrement);

    auto increment = std::make_shared<widget::Button>("+1");
    increment->set_position(foundation::NanPoint(80.0F, 48.0F));
    increment->set_on_click([&] { count.update([](int& value) { ++value; }); });
    root->add_child(increment);

    tree.set_root(root);

    tree.draw(dev);
    REQUIRE_FALSE(dev.texts.empty());
    REQUIRE(dev.texts.front().text == "Count: 0");

    tree.dispatch_mouse_move(
        scene::MouseMoveEvent {
            foundation::NanPoint(90.0F, 58.0F),
            foundation::NanPoint::zero(),
        }
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(90.0F, 58.0F),
        }
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            foundation::NanPoint(90.0F, 58.0F),
        }
    );

    dev.texts.clear();
    tree.draw(dev);
    REQUIRE(dev.texts.front().text == "Count: 1");

    tree.dispatch_mouse_move(
        scene::MouseMoveEvent {
            foundation::NanPoint(10.0F, 58.0F),
            foundation::NanPoint(-80.0F, 0.0F),
        }
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(10.0F, 58.0F),
        }
    );
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            foundation::NanPoint(10.0F, 58.0F),
        }
    );

    dev.texts.clear();
    tree.draw(dev);
    REQUIRE(dev.texts.front().text == "Count: 0");
}

TEST_CASE(
    "Text setter and property share mutation and dirty behavior",
    "[widget][text][property]"
) {
    auto text = std::make_shared<widget::primitives::Text>("initial");
    text->clear_layout_dirty();
    int changes = 0;
    auto subscription =
        text->text_property().changed().subscribe([&changes](const std::string&) { ++changes; });

    text->set_text("setter");
    REQUIRE(text->text() == "setter");
    REQUIRE(text->layout_dirty());
    REQUIRE(changes == 1);

    text->clear_layout_dirty();
    REQUIRE(text->text_property().set("property"));
    REQUIRE(text->text() == "property");
    REQUIRE(text->layout_dirty());
    REQUIRE(changes == 2);

    REQUIRE_FALSE(text->text_property().set("property"));
    REQUIRE(changes == 2);
}

TEST_CASE("Text measured height includes descent beyond the em size", "[widget][text][metrics]") {
    auto text = std::make_shared<widget::primitives::Text>("hello");
    text->set_font_size(16.0F);

    // 垂直居中应使用行高（含 ascent/descent），而非 em 尺寸。
    REQUIRE(text->laid_out_font_size() == Catch::Approx(16.0F));
    REQUIRE(text->measured_text_height() > text->laid_out_font_size());
    REQUIRE(text->measured_text_height() == Catch::Approx(16.0F * 1.2F));
}

TEST_CASE("Label binding follows tree lifetime and may be replaced", "[widget][label][property]") {
    reactive::Graph graph;
    reactive::Signal<std::string> first {graph, "first"};
    reactive::Signal<std::string> second {graph, "second"};
    auto label = widget::Label::create(graph);
    label->bind_text(first);

    scene::NanSceneTree tree;
    tree.set_root(label);
    REQUIRE(label->text() == "first");

    first.set("mounted");
    REQUIRE(label->text() == "mounted");

    label->bind_text(second);
    REQUIRE(label->text() == "second");
    first.set("ignored");
    REQUIRE(label->text() == "second");

    tree.set_root(nullptr);
    second.set("while detached");
    REQUIRE(label->text() == "second");
}

TEST_CASE("Row Column and Padding arrange control children", "[widget][layout]") {
    auto a = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 10.0F));
    auto b = std::make_shared<scene::NanControl>(foundation::NanSize(30.0F, 16.0F));
    auto c = std::make_shared<scene::NanControl>(foundation::NanSize(12.0F, 8.0F));

    auto row = widget::Row::create();
    row->set_gap(5.0F).add(a).add(b);

    REQUIRE(row->width() == Catch::Approx(55.0F));
    REQUIRE(row->height() == Catch::Approx(16.0F));
    REQUIRE(a->position().get_x() == Catch::Approx(0.0F));
    REQUIRE(b->position().get_x() == Catch::Approx(25.0F));

    auto column = widget::Column::create();
    column->set_gap(7.0F).add(row).add(c);

    REQUIRE(column->width() == Catch::Approx(55.0F));
    REQUIRE(column->height() == Catch::Approx(31.0F));
    REQUIRE(row->position().get_y() == Catch::Approx(0.0F));
    REQUIRE(c->position().get_y() == Catch::Approx(23.0F));

    auto padding = widget::Padding::create(foundation::NanInsets::symmetric(11.0F, 13.0F));
    padding->set_child(column);

    REQUIRE(column->position().get_x() == Catch::Approx(11.0F));
    REQUIRE(column->position().get_y() == Catch::Approx(13.0F));
    REQUIRE(padding->width() == Catch::Approx(77.0F));
    REQUIRE(padding->height() == Catch::Approx(57.0F));
}

TEST_CASE(
    "Layout constraints remeasure a subtree for changing root bounds",
    "[widget][layout][responsive]"
) {
    auto root = std::make_shared<scene::NanControl>();
    auto text = std::make_shared<widget::primitives::Text>("a very long line of text");
    text->set_overflow(theme::TextOverflow::ellipsis);

    auto padding = widget::Padding::create(foundation::NanInsets::all(10.0F));
    padding->set_child(text);
    root->add_child(padding);

    (void)root->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(100.0F, 80.0F))
    );
    root->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 100.0F, 80.0F));

    REQUIRE(padding->width() <= 100.0F);
    REQUIRE(text->width() <= 80.0F);

    (void)root->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(320.0F, 80.0F))
    );
    root->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 320.0F, 80.0F));

    REQUIRE(padding->width() > 100.0F);
    REQUIRE(text->width() > 80.0F);
}

TEST_CASE("Text size changes mark ancestor layout dirty", "[widget][layout][text]") {
    auto row = widget::Row::create();
    auto text = std::make_shared<widget::primitives::Text>("small");
    row->add(text);

    row->clear_layout_dirty();
    text->clear_layout_dirty();

    text->set_text("a much larger label");
    REQUIRE(text->layout_dirty());
    REQUIRE(row->layout_dirty());

    row->relayout();
    REQUIRE_FALSE(row->layout_dirty());
    REQUIRE(row->width() == Catch::Approx(text->width()));
}

TEST_CASE("layout dirtiness crosses non-control ancestors", "[widget][layout][scheduler]") {
    auto root = std::make_shared<scene::NanControl>();
    auto bridge = std::make_shared<scene::NanNode2D>();
    auto leaf = std::make_shared<scene::NanControl>();
    bridge->add_child(leaf);
    root->add_child(bridge);
    root->clear_layout_dirty();
    leaf->clear_layout_dirty();

    leaf->mark_layout_dirty();
    REQUIRE(leaf->layout_dirty());
    REQUIRE(root->layout_dirty());
}

TEST_CASE("layout invalidation raised during layout is preserved", "[widget][layout][scheduler]") {
    auto root = std::make_shared<LayoutInvalidationProbe>();
    root->invalidate_once = true;
    scene::NanSceneTree tree;
    tree.set_root(root);

    REQUIRE(tree.layout_root(foundation::NanSize(120.0F, 80.0F)) == 1);
    REQUIRE(root->layouts == 1);
    REQUIRE(root->layout_dirty());

    REQUIRE(tree.layout_root(foundation::NanSize(120.0F, 80.0F)) == 1);
    REQUIRE(root->layouts == 2);
    REQUIRE_FALSE(root->layout_dirty());
}

TEST_CASE(
    "post-layout action may request one additional layout pass",
    "[widget][layout][scheduler]"
) {
    auto root = std::make_shared<LayoutInvalidationProbe>();
    scene::NanSceneTree tree;
    tree.set_root(root);
    tree.post_layout([root] { root->mark_layout_dirty(); });

    REQUIRE(tree.layout_root(foundation::NanSize(120.0F, 80.0F)) == 2);
    REQUIRE(root->layouts == 2);
    REQUIRE_FALSE(root->layout_dirty());
}

TEST_CASE(
    "only screen canvas roots participate in viewport layout",
    "[widget][layout][canvas-layer]"
) {
    auto stack = scene::LayerStack::create();
    auto world = scene::CanvasLayer::create(scene::CanvasSpace::world, 0);
    auto hud = scene::CanvasLayer::create(scene::CanvasSpace::screen, 10);
    auto world_control = std::make_shared<LayoutInvalidationProbe>();
    auto hud_control = std::make_shared<LayoutInvalidationProbe>();
    world->add_child(world_control);
    hud->set_layout_root(hud_control);
    stack->add_layer(world);
    stack->add_layer(hud);
    scene::NanSceneTree tree;
    tree.set_root(stack);

    REQUIRE(tree.layout_root(foundation::NanSize(320.0F, 180.0F)) == 1);
    REQUIRE(hud_control->size() == foundation::NanSize(320.0F, 180.0F));
    REQUIRE(hud_control->layouts == 1);
    REQUIRE(world_control->layouts == 0);
    REQUIRE(world_control->layout_dirty());
    REQUIRE_THROWS_AS(hud->set_space(scene::CanvasSpace::world), std::logic_error);
}

TEST_CASE(
    "deferred canvas layout root is not laid out before commit",
    "[widget][layout][canvas-layer]"
) {
    auto stack = scene::LayerStack::create();
    auto layer = scene::CanvasLayer::create(scene::CanvasSpace::screen);
    auto initial = std::make_shared<LayoutInvalidationProbe>();
    auto replacement = std::make_shared<LayoutInvalidationProbe>();
    layer->set_layout_root(initial);
    stack->add_layer(layer);
    scene::NanSceneTree tree;
    tree.set_root(stack);
    (void)tree.layout_root(foundation::NanSize(200.0F, 100.0F));

    {
        auto phase = tree.enter_phase(scene::FramePhase::process);
        layer->set_layout_root(replacement);
        REQUIRE(layer->layout_root() == initial.get());
        REQUIRE(replacement->layouts == 0);
    }

    tree.flush_tree_mutations();
    REQUIRE(layer->layout_root() == replacement.get());
    REQUIRE_FALSE(initial->is_inside_tree());
    REQUIRE(replacement->is_inside_tree());
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 100.0F)) == 1);
    REQUIRE(replacement->layouts == 1);
}

TEST_CASE("paint mutation affects layout on the next frame", "[widget][layout][scheduler]") {
    RecordingDevice dev;
    auto root = std::make_shared<PaintMutationProbe>();
    scene::NanSceneTree tree;
    tree.set_root(root);

    REQUIRE(tree.layout_root(foundation::NanSize(120.0F, 80.0F)) == 1);
    REQUIRE_FALSE(root->layout_dirty());
    tree.draw(dev);
    REQUIRE(root->layout_dirty());

    REQUIRE(tree.layout_root(foundation::NanSize(120.0F, 80.0F)) == 1);
    REQUIRE_FALSE(root->layout_dirty());
}

TEST_CASE("TextStyle updates text measurement and drawing style", "[widget][text]") {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto text = std::make_shared<widget::primitives::Text>("abcdef");
    text->set_style(
        text::TextStyle {
            .color = opaque_color(0.7F).with_alpha(0.5F),
            .font_size = 20.0F,
            .overflow = theme::TextOverflow::clip,
            .max_lines = 1,
        }
    );
    (void)text->measure_layout(
        foundation::NanLayoutConstraints {
            .min_width = 0.0F,
            .max_width = 40.0F,
            .min_height = 0.0F,
            .max_height = 80.0F,
        }
    );
    tree.set_root(text);

    tree.draw(dev);

    REQUIRE(text->font_size() == Catch::Approx(20.0F));
    REQUIRE(text->overflow() == theme::TextOverflow::clip);
    REQUIRE(text->width() <= 40.0F);
    REQUIRE(text->layout_result().lines.front().text_length == text->text().size());
    REQUIRE(text->layout_result().lines.front().visible_text == text->text());
    REQUIRE(text->layout_result().lines.front().size.get_width() > text->width());
    REQUIRE(dev.texts.size() == 1);
    REQUIRE(dev.texts.front().text == text->text());
    REQUIRE(dev.texts[0].alpha == Catch::Approx(0.5F));
    REQUIRE(dev.clips.size() == 1);
    // clip 在 constrained 宽度上再放出一个字形悬垂余量，避免末字形墨迹被裁。
    REQUIRE(
        dev.clips.front().get_width()
        == Catch::Approx(40.0F + text::glyph_overhang_allowance(text->laid_out_font_size()))
    );
    REQUIRE(dev.clip_clears == 1);
}

TEST_CASE(
    "Text consumes inherited style unless the instance overrides it",
    "[widget][text][style]"
) {
    auto root = std::make_shared<scene::NanControl>();
    auto inherited = std::make_shared<widget::primitives::Text>("inherited");
    auto explicit_text = std::make_shared<widget::primitives::Text>("explicit");
    explicit_text->set_font_size(19.0F);
    explicit_text->set_color(opaque_color(0.4F));
    explicit_text->set_font_weight(500);
    root->add_child(inherited);
    root->add_child(explicit_text);

    theme::StyleContext context;
    context.font_size = theme::StyleValue<float>::explicit_value(28.0F);
    context.text_color = theme::StyleValue<foundation::NanColor>::explicit_value(
        opaque_color(0.7F).with_alpha(0.3F)
    );
    auto inherited_font = theme::FontRequest {};
    inherited_font.weight = 700;
    context.font = theme::StyleValue<theme::FontRequest>::explicit_value(inherited_font);
    root->set_style_context(context);

    REQUIRE(inherited->font_size() == Catch::Approx(28.0F));
    REQUIRE(inherited->color().alpha() == Catch::Approx(0.3F));
    REQUIRE(inherited->font().weight == 700);
    REQUIRE(explicit_text->font_size() == Catch::Approx(19.0F));
    REQUIRE(explicit_text->color().alpha() == Catch::Approx(1.0F));
    REQUIRE(explicit_text->font().weight == 500);

    context.font_size = theme::StyleValue<float>::explicit_value(32.0F);
    context.text_color = theme::StyleValue<foundation::NanColor>::initial();
    inherited_font.weight = 300;
    context.font = theme::StyleValue<theme::FontRequest>::explicit_value(inherited_font);
    root->set_style_context(context);

    REQUIRE(inherited->font_size() == Catch::Approx(32.0F));
    REQUIRE(inherited->color().alpha() == Catch::Approx(1.0F));
    REQUIRE(inherited->font().weight == 300);
    REQUIRE(explicit_text->font_size() == Catch::Approx(19.0F));
    REQUIRE(explicit_text->font().weight == 500);
}

TEST_CASE(
    "Label text size and leading resolve through the theme scale",
    "[widget][label][typography]"
) {
    reactive::Graph graph;
    auto label = widget::Label::create(graph, "text");
    REQUIRE_FALSE(label->text_size().has_value());
    REQUIRE(label->font_size() == Catch::Approx(16.0F)); // body role (base size)
    REQUIRE(label->line_height() == Catch::Approx(1.5F)); // body role normal leading

    label->set_text_size(theme::TextSize::sm);
    REQUIRE(label->font_size() == Catch::Approx(14.0F));
    label->set_text_size(theme::TextSize::xl_3);
    REQUIRE(label->font_size() == Catch::Approx(30.0F));

    REQUIRE(label->line_height() == Catch::Approx(0.0F)); // explicit text_size uses backend default
    label->set_leading(theme::Leading::normal);
    REQUIRE(label->leading().has_value());
    REQUIRE(label->line_height() == Catch::Approx(1.5F));

    label->set_line_height(1.8F);
    REQUIRE(label->line_height() == Catch::Approx(1.8F));
    label->set_leading(theme::Leading::tight); // token call supersedes the numeric override
    REQUIRE(label->line_height() == Catch::Approx(1.25F));
    label->set_line_height(0.0F); // reset restores the leading token
    REQUIRE(label->line_height() == Catch::Approx(1.25F));

    // Explicit set_font_size is the highest-priority instance override (component semantics).
    label->set_font_size(21.0F);
    label->set_text_size(theme::TextSize::sm);
    REQUIRE(label->font_size() == Catch::Approx(21.0F));
}

TEST_CASE(
    "user text scaling affects Label token sizes but leaves explicit px fixed",
    "[widget][label][typography][scaling]"
) {
    reactive::Graph graph;
    auto custom = theme::default_theme();
    custom.tokens.typography.scale.text_scale = 1.25F;

    auto default_label = widget::Label::create(graph, "text", custom);
    REQUIRE(default_label->font_size() == Catch::Approx(20.0F)); // body base 16 * 1.25
    REQUIRE(default_label->line_height() == Catch::Approx(1.5F));

    auto explicit_label = widget::Label::create(graph, "text", custom);
    explicit_label->set_font_size(21.0F);
    REQUIRE(explicit_label->font_size() == Catch::Approx(21.0F)); // CSS px stays fixed

    auto token_label = widget::Label::create(graph, "text", custom);
    token_label->set_text_size(theme::TextSize::base);
    REQUIRE(token_label->font_size() == Catch::Approx(20.0F));

    // Optional cap applies to token/role sizes after scaling.
    custom.tokens.typography.scale.max_text_px = 18.0F;
    auto capped = widget::Label::create(graph, "text", custom);
    REQUIRE(capped->font_size() == Catch::Approx(18.0F));
}

TEST_CASE(
    "Label text size and leading follow a custom theme scale",
    "[widget][label][typography]"
) {
    reactive::Graph graph;
    auto custom = theme::default_theme();
    custom.tokens.typography.scale.root_base = 20.0F;
    custom.tokens.typography.scale.ratios[theme::text_size_index(theme::TextSize::xs)] = 0.5F;
    custom.tokens.typography.scale.leading[theme::leading_index(theme::Leading::normal)] = 1.6F;

    auto label = widget::Label::create(graph, "custom", custom);
    label->set_text_size(theme::TextSize::xs);
    REQUIRE(label->font_size() == Catch::Approx(10.0F));
    label->set_text_size(theme::TextSize::base); // root base override applies to every step
    REQUIRE(label->font_size() == Catch::Approx(20.0F));
    label->set_leading(theme::Leading::normal);
    REQUIRE(label->line_height() == Catch::Approx(1.6F));
}

TEST_CASE(
    "deterministic text layout honors an explicit line-height multiplier",
    "[text][layout][line-height]"
) {
    const auto& backend = text::deterministic_text_layout_backend();
    text::TextLayoutInput input {
        .text = "aa bb cc dd ee",
        .style =
            text::TextStyle {
                .font_size = 20.0F,
                .wrap = theme::TextWrap::wrap,
                .overflow = theme::TextOverflow::clip,
                .max_lines = 3,
            },
        .constraints = foundation::NanLayoutConstraints {
            .max_width = 60.0F,
        },
    };

    const auto normal = backend.layout(input);
    REQUIRE(normal.lines.size() >= 2);
    REQUIRE(normal.lines.front().size.get_height() == Catch::Approx(20.0F * 1.2F));
    REQUIRE(
        normal.size.get_height()
        == Catch::Approx(normal.lines.front().size.get_height() * normal.lines.size())
    );

    input.style.line_height = 2.0F;
    const auto tall = backend.layout(input);
    REQUIRE(tall.lines.size() == normal.lines.size());
    REQUIRE(tall.lines.front().size.get_height() == Catch::Approx(40.0F));
    REQUIRE(tall.size.get_height() == Catch::Approx(40.0F * tall.lines.size()));

    widget::primitives::Text plain("x");
    REQUIRE_THROWS_AS(plain.set_line_height(-1.0F), std::invalid_argument);
}

TEST_CASE(
    "Label keeps component theme, StyleContext, and instance priority",
    "[widget][label][style]"
) {
    reactive::Graph graph;
    theme_test::Manager manager;
    auto themed = theme::default_theme();
    themed.palette.surface_foreground = theme::nan_color(0.62F, 0.08F, 210.0F);
    // Label defaults to the semantic body role: override the root base so the body size follows.
    themed.tokens.typography.scale.root_base = 21.0F;
    manager.set_theme(themed);

    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);
    auto label = widget::Label::create(graph, "Label");
    tree.set_root(label);
    REQUIRE(label->color().oklch().light == Catch::Approx(0.62F));
    REQUIRE(label->font_size() == Catch::Approx(21.0F));

    theme::StyleContext context;
    context.text_color = theme::StyleValue<foundation::NanColor>::explicit_value(
        theme::nan_color(0.44F, 0.08F, 210.0F)
    );
    context.font_size = theme::StyleValue<float>::explicit_value(27.0F);
    label->set_style_context(context);
    REQUIRE(label->color().oklch().light == Catch::Approx(0.44F));
    REQUIRE(label->font_size() == Catch::Approx(27.0F));

    label->clear_style_context();
    REQUIRE(label->color().oklch().light == Catch::Approx(0.62F));
    REQUIRE(label->font_size() == Catch::Approx(21.0F));

    label->set_color(theme::nan_color(0.83F, 0.08F, 210.0F));
    themed.palette.surface_foreground = theme::nan_color(0.31F, 0.08F, 210.0F);
    manager.set_theme(themed);
    REQUIRE(label->color().oklch().light == Catch::Approx(0.83F));
}

TEST_CASE("semantic label and surface colors follow theme revisions", "[widget][theme][token]") {
    reactive::Graph graph;
    theme_test::Manager manager;
    auto initial = theme::default_theme();
    // 用规范名（shadcn 约定）赋值：别名只在构造时同步，直接改别名不会回写规范字段。
    initial.palette.muted_foreground = theme::nan_color(0.38F, 0.04F, 210.0F);
    initial.palette.background = theme::nan_color(0.22F, 0.03F, 210.0F);
    manager.set_theme(initial);

    auto label = widget::Label::create(graph, "Muted");
    label->set_color_token(theme::ColorToken::muted_foreground);
    auto field = std::make_shared<widget::TextField>("value");
    field->set_placeholder("Input");
    label->add_child(field);

    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);
    tree.set_root(label);
    REQUIRE(label->color().oklch().light == Catch::Approx(0.38F));
    REQUIRE(field->resolved_style().container.fill.oklch().light == Catch::Approx(0.22F));

    auto replacement = initial;
    replacement.palette.muted_foreground = theme::nan_color(0.82F, 0.04F, 210.0F);
    replacement.palette.background = theme::nan_color(0.91F, 0.03F, 210.0F);
    manager.set_theme(replacement);
    REQUIRE(label->color().oklch().light == Catch::Approx(0.82F));
    REQUIRE(field->resolved_style().container.fill.oklch().light == Catch::Approx(0.91F));
}

TEST_CASE("Text clip intersects and restores an ancestor clip", "[widget][text][clip]") {
    RecordingDevice dev;
    render::DrawContext context(dev);
    widget::primitives::Text text("abcdef");
    text.set_style(
        text::TextStyle {
            .font_size = 20.0F,
            .overflow = theme::TextOverflow::clip,
            .max_lines = 1,
        }
    );
    (void)text.measure_layout(
        foundation::NanLayoutConstraints {
            .min_width = 0.0F,
            .max_width = 40.0F,
            .min_height = 0.0F,
            .max_height = 80.0F,
        }
    );

    {
        auto ancestor =
            context.clip().push(foundation::NanRect::from_xywh(10.0F, 10.0F, 25.0F, 30.0F));
        text.draw_at(context, foundation::NanPoint(20.0F, 5.0F));

        REQUIRE(context.clip().depth() == 1);
        REQUIRE(dev.clips.size() == 3);
        REQUIRE(dev.clips[1].get_left() == Catch::Approx(20.0F));
        REQUIRE(dev.clips[1].get_top() == Catch::Approx(10.0F));
        REQUIRE(dev.clips[1].get_width() == Catch::Approx(15.0F));
        REQUIRE(dev.clips[2].get_left() == Catch::Approx(10.0F));
        REQUIRE(dev.clips[2].get_width() == Catch::Approx(25.0F));
    }

    REQUIRE(context.clip().depth() == 0);
    REQUIRE(dev.clip_clears == 1);
}

TEST_CASE("Text layout backend controls measurement and draw output", "[widget][text][backend]") {
    FixedTextLayoutBackend backend;
    auto text = std::make_shared<widget::primitives::Text>("source", backend);
    RecordingDevice dev;
    scene::NanSceneTree tree;
    tree.set_root(text);

    (void)text->measure_layout(foundation::NanLayoutConstraints::loose());
    tree.draw(dev);

    REQUIRE(&text->layout_backend() == &backend);
    // 恰好 1 次：构造时测过一次，随后的 measure 与 draw 都命中记忆化（输入逐字段相同）。
    // 记忆化本身由「Text memoizes layout for identical inputs」单独固定。
    REQUIRE(backend.calls == 1);
    REQUIRE(text->width() == Catch::Approx(42.0F));
    REQUIRE(text->height() == Catch::Approx(18.0F));
    REQUIRE(text->layout_result().lines.front().visible_text == "backend");
    REQUIRE(dev.texts.size() == 1);
    REQUIRE(dev.texts.front().text == "backend");
    REQUIRE(dev.texts.front().position.get_y() == Catch::Approx(0.0F));
}

TEST_CASE("Text consumers forward one shared text pipeline", "[widget][text][pipeline]") {
    FixedTextLayoutBackend backend;
    FixedTextLayoutRenderer renderer;
    const text::TextPipeline pipeline {
        .backend = &backend,
        .renderer = &renderer,
    };

    reactive::Graph graph;
    auto label = widget::Label::create(graph, "label");
    auto button = widget::Button::create("button");
    widget::primitives::EditableText editable("value");
    widget::TextField field("", "placeholder");

    label->set_text_pipeline(pipeline);
    button->set_text_pipeline(pipeline);
    editable.set_text_pipeline(pipeline);
    field.set_text_pipeline(pipeline);

    REQUIRE(label->text_pipeline().backend == &backend);
    REQUIRE(label->text_pipeline().renderer == &renderer);
    REQUIRE(button->text_pipeline().backend == &backend);
    REQUIRE(button->text_node().text_pipeline().renderer == &renderer);
    REQUIRE(editable.text_pipeline().backend == &backend);
    REQUIRE(editable.text_node().text_pipeline().renderer == &renderer);
    REQUIRE(field.text_pipeline().backend == &backend);
    REQUIRE(field.editable_text().text_node().text_pipeline().renderer == &renderer);
    REQUIRE(field.placeholder_text().text_pipeline().backend == &backend);
    REQUIRE(field.placeholder_text().text_pipeline().renderer == &renderer);

    REQUIRE_THROWS_AS(
        label->set_text_pipeline(text::TextPipeline {.backend = nullptr}),
        std::invalid_argument
    );
}

TEST_CASE("Button draws through its forwarded text renderer", "[widget][button][text][pipeline]") {
    FixedTextLayoutBackend backend;
    FixedTextLayoutRenderer renderer;
    auto button = widget::Button::create("button");
    button->set_text_pipeline({.backend = &backend, .renderer = &renderer});

    RecordingDevice dev;
    scene::NanSceneTree tree;
    tree.set_root(button);
    tree.draw(dev);

    REQUIRE(renderer.draws == 1);
    REQUIRE(dev.texts.empty());
}

TEST_CASE(
    "TextField draws placeholder and value through one text pipeline",
    "[widget][text-field][pipeline]"
) {
    FixedTextLayoutBackend backend;
    FixedTextLayoutRenderer renderer;
    auto field = std::make_shared<widget::TextField>("", "placeholder");
    field->set_text_pipeline({.backend = &backend, .renderer = &renderer});

    RecordingDevice dev;
    scene::NanSceneTree tree;
    tree.set_root(field);
    tree.draw(dev);
    REQUIRE(renderer.draws == 1);
    REQUIRE(dev.texts.empty());

    field->set_value("value");
    tree.draw(dev);
    REQUIRE(renderer.draws == 2);
    REQUIRE(dev.texts.empty());
}

TEST_CASE("TextField hover state follows pointer enter and leave", "[widget][text-field][hover]") {
    auto field = std::make_shared<widget::TextField>("value");
    scene::NanSceneTree tree;
    tree.set_root(field);

    REQUIRE_FALSE(field->hovered());
    REQUIRE_FALSE(
        theme::has_text_field_state(field->visual_state(), theme::TextFieldVisualState::hovered)
    );

    scene::MouseEnterEvent enter {foundation::NanPoint(4.0F, 4.0F)};
    REQUIRE_FALSE(field->on_input(enter));
    REQUIRE(field->hovered());
    REQUIRE(
        theme::has_text_field_state(field->visual_state(), theme::TextFieldVisualState::hovered)
    );

    scene::MouseLeaveEvent leave {foundation::NanPoint(4.0F, 4.0F)};
    REQUIRE_FALSE(field->on_input(leave));
    REQUIRE_FALSE(field->hovered());
    REQUIRE_FALSE(
        theme::has_text_field_state(field->visual_state(), theme::TextFieldVisualState::hovered)
    );

    // 禁用后进入悬停不产生 hover 状态。
    field->set_disabled(true);
    scene::MouseEnterEvent enter_disabled {foundation::NanPoint(4.0F, 4.0F)};
    REQUIRE_FALSE(field->on_input(enter_disabled));
    REQUIRE_FALSE(field->hovered());
    REQUIRE_FALSE(
        theme::has_text_field_state(field->visual_state(), theme::TextFieldVisualState::hovered)
    );
}

TEST_CASE("Text exposes a layout result shared by measure and draw", "[widget][text][layout]") {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto text = std::make_shared<widget::primitives::Text>("abcdefghi");
    text->set_style(
        text::TextStyle {
            .color = opaque_color(0.8F),
            .font_size = 10.0F,
            .overflow = theme::TextOverflow::ellipsis,
            .max_lines = 1,
        }
    );

    (void)text->measure_layout(
        foundation::NanLayoutConstraints {
            .min_width = 0.0F,
            .max_width = 28.0F,
            .min_height = 0.0F,
            .max_height = 80.0F,
        }
    );
    tree.set_root(text);
    tree.draw(dev);

    const auto& layout = text->layout_result();
    REQUIRE(layout.overflowed);
    REQUIRE(layout.font_size == Catch::Approx(10.0F));
    REQUIRE(layout.size.get_width() <= 28.0F);
    REQUIRE(layout.lines.size() == 1);
    REQUIRE(layout.lines.front().visible_text == dev.texts.front().text);
    REQUIRE(layout.lines.front().visible_text.ends_with("..."));
}

TEST_CASE("Text overflow preserves UTF-8 codepoint boundaries", "[widget][text][utf8]") {
    auto text = std::make_shared<widget::primitives::Text>("中文测试字");
    text->set_style(
        text::TextStyle {
            .color = opaque_color(0.8F),
            .font_size = 10.0F,
            .overflow = theme::TextOverflow::ellipsis,
            .max_lines = 1,
        }
    );

    (void)text->measure_layout(
        foundation::NanLayoutConstraints {
            .min_width = 0.0F,
            .max_width = 23.0F,
            .min_height = 0.0F,
            .max_height = 80.0F,
        }
    );

    const auto& line = text->layout_result().lines.front();
    REQUIRE(text->layout_result().overflowed);
    REQUIRE(line.text_length == std::string("中").size());
    REQUIRE(line.visible_text == "中...");
}

TEST_CASE("deterministic caret geometry follows grapheme boundaries", "[widget][text][caret]") {
    constexpr std::string_view source =
        "a\xCC\x81"
        "b";
    widget::primitives::Text text {std::string(source)};
    text.set_style(
        text::TextStyle {
            .font_size = 10.0F,
            .overflow = theme::TextOverflow::clip,
            .max_lines = 1,
        }
    );
    (void)text.measure_layout(
        foundation::NanLayoutConstraints {
            .min_width = 0.0F,
            .max_width = 6.0F,
            .min_height = 0.0F,
            .max_height = 40.0F,
        }
    );

    const auto& layout = text.layout_result();
    const auto& line = layout.lines.front();
    REQUIRE(line.caret_stops.size() == 3);
    REQUIRE(line.caret_stops[0].source_offset == 0);
    REQUIRE(line.caret_stops[1].source_offset == 3);
    REQUIRE(line.caret_stops[2].source_offset == source.size());
    REQUIRE(line.caret_for_source(1).source_offset == 0);
    REQUIRE(line.caret_for_source(3).x == Catch::Approx(5.6F));
    REQUIRE(line.caret_stops.back().x > layout.size.get_width());
    REQUIRE(line.caret_for_x(-100.0F).source_offset == 0);
    REQUIRE(line.caret_for_x(100.0F).source_offset == source.size());
    REQUIRE(layout.caret_for_point(foundation::NanPoint(5.7F, 0.0F)).source_offset == 3);
}

TEST_CASE("empty text layout exposes one caret stop", "[widget][text][caret]") {
    widget::primitives::Text text;
    const auto& line = text.layout_result().lines.front();
    REQUIRE(line.caret_stops.size() == 1);
    REQUIRE(line.caret_stops.front().source_offset == 0);
    REQUIRE(line.caret_stops.front().x == Catch::Approx(0.0F));
}

TEST_CASE("Text wrap produces and draws actual UTF-8 lines", "[widget][text][wrap]") {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto text = std::make_shared<widget::primitives::Text>("A中文B测试");
    text->set_style(
        text::TextStyle {
            .color = opaque_color(0.8F),
            .font_size = 10.0F,
            .wrap = theme::TextWrap::wrap,
            .overflow = theme::TextOverflow::clip,
            .max_lines = 3,
        }
    );

    (void)text->measure_layout(
        foundation::NanLayoutConstraints {
            .min_width = 0.0F,
            .max_width = 17.0F,
            .min_height = 0.0F,
            .max_height = 80.0F,
        }
    );
    tree.set_root(text);
    tree.draw(dev);

    const auto& layout = text->layout_result();
    REQUIRE(layout.lines.size() == 2);
    REQUIRE_FALSE(layout.overflowed);
    REQUIRE(layout.lines[0].visible_text == "A中文");
    REQUIRE(layout.lines[0].text_offset == 0);
    REQUIRE(layout.lines[0].text_length == std::string("A中文").size());
    REQUIRE(layout.lines[1].visible_text == "B测试");
    REQUIRE(layout.lines[1].text_offset == std::string("A中文").size());
    REQUIRE(layout.size.get_height() == Catch::Approx(24.0F));
    REQUIRE(dev.texts.size() == 2);
    REQUIRE(dev.texts[0].text == "A中文");
    REQUIRE(dev.texts[1].text == "B测试");
    REQUIRE(dev.texts[1].position.get_y() - dev.texts[0].position.get_y() == Catch::Approx(12.0F));
}

TEST_CASE("Text wrap honors explicit newlines and max lines", "[widget][text][wrap]") {
    auto text = std::make_shared<widget::primitives::Text>("first\nsecond\nthird");
    text->set_style(
        text::TextStyle {
            .color = opaque_color(0.8F),
            .font_size = 10.0F,
            .wrap = theme::TextWrap::wrap,
            .overflow = theme::TextOverflow::clip,
            .max_lines = 2,
        }
    );

    (void)text->measure_layout(foundation::NanLayoutConstraints::loose());

    const auto& layout = text->layout_result();
    REQUIRE(layout.lines.size() == 2);
    REQUIRE(layout.overflowed);
    REQUIRE(layout.lines[0].visible_text == "first");
    REQUIRE(layout.lines[1].visible_text == "second");
    REQUIRE(layout.lines[1].text_offset == std::string("first\n").size());
    REQUIRE(layout.size.get_height() == Catch::Approx(24.0F));
}

TEST_CASE("EditableText accepts focused text input and backspace", "[widget][editable-text]") {
    auto edit = std::make_shared<widget::primitives::EditableText>("A");
    std::vector<std::string> changes;
    edit->set_on_change([&](std::string_view value) { changes.emplace_back(value); });

    scene::NanSceneTree tree;
    tree.set_root(edit);
    tree.dispatch_text_input(scene::TextInputEvent("x"));
    REQUIRE(edit->value() == "A");

    tree.set_focus(edit.get());
    tree.dispatch_text_input(scene::TextInputEvent("x"));
    REQUIRE(edit->value() == "Ax");
    REQUIRE(edit->caret() == 2);
    REQUIRE(changes.back() == "Ax");

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::backspace, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->value() == "A");
    REQUIRE(edit->caret() == 1);
    REQUIRE(changes.back() == "A");
}

TEST_CASE(
    "EditableText caret and backspace preserve UTF-8 boundaries",
    "[widget][editable-text][utf8]"
) {
    auto edit = std::make_shared<widget::primitives::EditableText>("A中🙂");
    scene::NanSceneTree tree;
    tree.set_root(edit);
    tree.set_focus(edit.get());

    REQUIRE(edit->caret() == std::string("A中🙂").size());
    edit->set_caret(2);
    REQUIRE(edit->caret() == 1);
    edit->set_caret(edit->value().size());

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::backspace, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->value() == "A中");
    REQUIRE(edit->caret() == std::string("A中").size());

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::backspace, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->value() == "A");
    REQUIRE(edit->caret() == 1);
}

TEST_CASE("EditableText deletes complete grapheme clusters", "[widget][editable-text][grapheme]") {
    constexpr std::string_view combined =
        "a\xCC\x81"
        "b";
    auto edit = std::make_shared<widget::primitives::EditableText>(std::string(combined));
    scene::NanSceneTree tree;
    tree.set_root(edit);
    tree.set_focus(edit.get());

    edit->set_caret(2);
    REQUIRE(edit->caret() == 0);
    edit->set_caret(edit->value().size());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::backspace, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->value() == "a\xCC\x81");
    REQUIRE(edit->caret() == 3);

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::backspace, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->value().empty());
    REQUIRE(edit->caret() == 0);

    edit->set_value(std::string(combined));
    edit->set_caret(0);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::delete_key, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->value() == "b");
    REQUIRE(edit->caret() == 0);
}

TEST_CASE(
    "EditableText keeps the caret outside graphemes joined by deletion",
    "[widget][editable-text][grapheme]"
) {
    // Removing x joins two regional indicators into a single flag.
    const std::string original = "🇨x🇳!";
    const std::string flag = "🇨🇳";
    const auto split = std::string_view("🇨").size();
    auto edit = std::make_shared<widget::primitives::EditableText>(original);
    scene::NanSceneTree tree;
    tree.set_root(edit);
    tree.set_focus(edit.get());

    SECTION("backspace") {
        edit->set_caret(split + 1);
        tree.dispatch_key(
            scene::KeyEvent(foundation::LogicalKey::backspace, scene::KeyEvent::Action::press)
        );
    }
    SECTION("forward delete") {
        edit->set_caret(split);
        tree.dispatch_key(
            scene::KeyEvent(foundation::LogicalKey::delete_key, scene::KeyEvent::Action::press)
        );
    }
    SECTION("cut a reversed selection") {
        edit->set_selection({.anchor = split + 1, .focus = split});
        MemoryClipboard clipboard;
        REQUIRE(edit->execute_edit_command(scene::EditCommand::cut, &clipboard));
        REQUIRE(clipboard.read_text() == "x");
    }

    REQUIRE(edit->value() == flag + "!");
    REQUIRE(edit->caret() == flag.size());
    REQUIRE(edit->selection().anchor == flag.size());
    REQUIRE(edit->selection().focus == flag.size());
    REQUIRE(edit->execute_edit_command(scene::EditCommand::undo, nullptr));
    REQUIRE(edit->value() == original);
    REQUIRE(edit->execute_edit_command(scene::EditCommand::redo, nullptr));
    REQUIRE(edit->caret() == flag.size());
    tree.dispatch_text_input(scene::TextInputEvent("A"));
    REQUIRE(edit->value() == flag + "A!");
}

TEST_CASE("EditableText moves through visual caret stops", "[widget][editable-text][caret]") {
    auto edit = std::make_shared<widget::primitives::EditableText>("abc");
    scene::NanSceneTree tree;
    tree.set_root(edit);
    tree.set_focus(edit.get());

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::left, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->caret() == 2);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::left, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->caret() == 1);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->caret() == 2);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::home, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->caret() == 0);
    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press));
    REQUIRE(edit->caret() == 3);
}

TEST_CASE("EditableText draws caret from layout geometry", "[widget][editable-text][caret]") {
    FixedTextLayoutBackend backend;
    auto edit = std::make_shared<widget::primitives::EditableText>("abc");
    edit->set_text_pipeline({.backend = &backend});
    edit->set_caret(1);

    RecordingDevice dev;
    scene::NanSceneTree tree;
    tree.set_root(edit);
    tree.set_focus(edit.get());
    tree.draw(dev);

    REQUIRE(dev.lines.size() == 1);
    // 1px 竖线中心线右移 0.5px，使描边完整落在 `[5.0, 6.0]` 内。
    REQUIRE(dev.lines.front().start.get_x() == Catch::Approx(5.5F));
    REQUIRE(dev.lines.front().end.get_x() == Catch::Approx(5.5F));
}

TEST_CASE(
    "EditableText caret shapes draw bar, outline, and block",
    "[widget][editable-text][caret]"
) {
    const auto draw_shape = [](widget::CaretShape shape) {
        FixedTextLayoutBackend backend;
        auto edit = std::make_shared<widget::primitives::EditableText>("abc");
        edit->set_text_pipeline({.backend = &backend});
        edit->set_caret_style(widget::CaretStyle {.shape = shape});
        edit->set_caret(0);
        RecordingDevice dev;
        scene::NanSceneTree tree;
        tree.set_root(edit);
        tree.set_focus(edit.get());
        tree.draw(dev);
        return dev;
    };

    const auto bar = draw_shape(widget::CaretShape::bar);
    REQUIRE(bar.line_count == 1);
    REQUIRE(bar.outline_rects.empty());
    REQUIRE(bar.rects.empty());
    // offset 0 处 1px 竖线中心在 0.5（覆盖 [0.0, 1.0]），不越出内容左边界。
    REQUIRE(bar.lines.front().start.get_x() == Catch::Approx(0.5F));

    const auto outline = draw_shape(widget::CaretShape::outline);
    REQUIRE(outline.line_count == 0);
    REQUIRE(outline.outline_rects.size() == 1);
    REQUIRE(outline.outline_rects.front().get_left() == Catch::Approx(0.0F));
    REQUIRE(outline.outline_rects.front().get_top() == Catch::Approx(0.0F));
    REQUIRE(outline.outline_rects.front().get_width() == Catch::Approx(5.0F));
    REQUIRE(outline.outline_rects.front().get_height() > 0.0F);

    const auto block = draw_shape(widget::CaretShape::block);
    REQUIRE(block.line_count == 0);
    REQUIRE(block.rects.size() == 1);
    REQUIRE(block.rects.front().rect.get_left() == Catch::Approx(0.0F));
    REQUIRE(block.rects.front().rect.get_width() == Catch::Approx(5.0F));
    REQUIRE(block.rects.front().rect.get_height() > 0.0F);
}

TEST_CASE(
    "EditableText empty caret geometry and blinking",
    "[widget][editable-text][caret][blink]"
) {
    auto edit = std::make_shared<widget::primitives::EditableText>("");
    const auto geometry = edit->caret_geometry();
    REQUIRE(geometry.height > 0.0F);
    REQUIRE(geometry.width > 0.0F);

    edit->set_caret_style(
        widget::CaretStyle {.shape = widget::CaretShape::bar, .blink = true, .blink_interval = 0.5F}
    );
    scene::NanSceneTree tree;
    tree.set_root(edit);
    tree.set_focus(edit.get());

    const auto draw = [&tree] {
        RecordingDevice dev;
        tree.draw(dev);
        return dev.line_count;
    };
    REQUIRE(draw() == 1); // 聚焦后立即可见
    tree.process(0.25F);
    REQUIRE(draw() == 1); // 未到相位边界
    tree.process(0.26F);
    REQUIRE(draw() == 0); // 进入隐藏相位
    REQUIRE_FALSE(edit->caret_blink_visible());
    tree.process(0.5F);
    REQUIRE(draw() == 1); // 回到显示相位

    // 编辑/移动光标会重置相位为立即可见。
    tree.process(0.5F);
    REQUIRE(draw() == 0);
    edit->set_caret(0);
    REQUIRE(draw() == 1);

    // 方向键 / Home / End 移动光标同样立即重置闪烁相位为可见。
    edit->set_value("abc");
    edit->set_caret(3);
    tree.process(0.5F);
    REQUIRE(draw() == 0);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::left, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->caret() == 2);
    REQUIRE(edit->caret_blink_visible());
    REQUIRE(draw() == 1);

    tree.process(0.5F);
    REQUIRE(draw() == 0);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::home, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->caret() == 0);
    REQUIRE(edit->caret_blink_visible());
    REQUIRE(draw() == 1);
}

TEST_CASE(
    "TextField blink marks shell paint dirty and freezes under reduced motion",
    "[widget][text-field][caret][blink][motion]"
) {
    theme_test::Manager manager;
    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);

    auto field = std::make_shared<widget::TextField>("", "Name");
    field->set_caret_blink(true);
    field->set_caret_blink_interval(0.5F);
    tree.set_root(field);
    tree.set_focus(field.get());

    const auto draw_lines = [&tree] {
        RecordingDevice dev;
        tree.draw(dev);
        return dev.line_count;
    };
    REQUIRE(draw_lines() == 1);
    field->clear_dirty(scene::DirtyFlags::paint);

    // 未跨相位边界不标脏。
    tree.process(0.25F);
    CHECK_FALSE(field->is_dirty(scene::DirtyFlags::paint));
    REQUIRE(draw_lines() == 1);

    // 跨过相位边界后外壳自身收到 paint-dirty，且光标切到隐藏相位。
    tree.process(0.26F);
    CHECK(field->is_dirty(scene::DirtyFlags::paint));
    REQUIRE(draw_lines() == 0);
    field->clear_dirty(scene::DirtyFlags::paint);

    // 开启系统 reduced_motion：立即恢复常亮并冻结后续周期重绘。
    manager.set_motion_preference(theme::MotionPreference::reduced);
    CHECK(field->is_dirty(scene::DirtyFlags::paint));
    REQUIRE(draw_lines() == 1);
    field->clear_dirty(scene::DirtyFlags::paint);

    tree.process(0.6F);
    CHECK_FALSE(field->is_dirty(scene::DirtyFlags::paint));
    REQUIRE(draw_lines() == 1);

    // 卸载主题上下文时恢复默认 reduced_motion=false，闪烁重新生效。
    tree.clear_theme_manager();
    tree.process(0.51F);
    REQUIRE(draw_lines() == 0);
}

TEST_CASE(
    "TextField scrolls wide outline and block carets into the viewport at line end",
    "[widget][text-field][caret][scroll]"
) {
    FixedTextLayoutBackend backend;
    auto field = std::make_shared<widget::TextField>("0123456789abcdefghij", "");
    field->set_text_pipeline({.backend = &backend});
    field->set_override({.metrics_padding_x = theme::ThemeScalar::literal(6.0F)});
    field->set_caret_shape(widget::CaretShape::block);
    field->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 80.0F, 36.0F));
    field->editable_text().set_caret(field->value().size());

    scene::NanSceneTree tree;
    tree.set_root(field);
    tree.set_focus(field.get());

    RecordingDevice dev;
    tree.draw(dev);
    REQUIRE(dev.rects.size() == 1);
    const auto& caret_rect = dev.rects.front().rect;
    CHECK(caret_rect.get_left() >= 6.0F - 0.01F);
    CHECK(caret_rect.get_right() <= 80.0F - 6.0F + 0.01F);
}

TEST_CASE(
    "TextField draws caret for an empty focused value with placeholder",
    "[widget][text-field][caret]"
) {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto field = std::make_shared<widget::TextField>("", "Name");
    tree.set_root(field);
    tree.set_focus(field.get());

    tree.draw(dev);
    REQUIRE(field->value().empty());
    REQUIRE(dev.line_count == 1); // 空输入框聚焦也画插入符
    bool placeholder_drawn = false;
    for (const auto& call: dev.texts) {
        placeholder_drawn = placeholder_drawn || call.text == "Name";
    }
    REQUIRE(placeholder_drawn);

    field->set_caret_shape(widget::CaretShape::block);
    RecordingDevice block_dev;
    tree.draw(block_dev);
    REQUIRE(block_dev.rects.size() == 1);
    REQUIRE(block_dev.rects.front().rect.get_width() > 0.0F);
}

TEST_CASE("TextField forwards caret style configuration", "[widget][text-field][caret]") {
    auto field = std::make_shared<widget::TextField>("", "Name");
    field->set_caret_shape(widget::CaretShape::outline);
    field->set_caret_blink(true);
    field->set_caret_blink_interval(0.2F);
    REQUIRE(field->caret_shape() == widget::CaretShape::outline);
    REQUIRE(field->caret_blink());
    REQUIRE(field->caret_blink_interval() == Catch::Approx(0.2F));
    REQUIRE(field->editable_text().caret_style().shape == widget::CaretShape::outline);

    field->set_caret_style(widget::CaretStyle {.shape = widget::CaretShape::bar});
    REQUIRE_FALSE(field->caret_blink());
    REQUIRE(field->caret_shape() == widget::CaretShape::bar);

    field->set_caret_blink_interval(-1.0F);
    REQUIRE(field->caret_blink_interval() == Catch::Approx(0.53F)); // 非法值回退默认
    field->set_caret_blink_interval(0.001F);
    REQUIRE(field->caret_blink_interval() == Catch::Approx(0.02F)); // 病态小间隔收敛到下限
}

TEST_CASE(
    "EditableText selection replaces and deletes once",
    "[widget][editable-text][selection]"
) {
    auto edit = std::make_shared<widget::primitives::EditableText>("abc");
    std::vector<std::string> changes;
    edit->set_on_change([&](std::string_view value) { changes.emplace_back(value); });
    scene::NanSceneTree tree;
    tree.set_root(edit);
    tree.set_focus(edit.get());

    scene::KeyModifiers shift {.shift = true};
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::left, scene::KeyEvent::Action::press, shift)
    );
    REQUIRE(edit->has_selection());
    REQUIRE(edit->selection().anchor == 3);
    REQUIRE(edit->selection().focus == 2);
    tree.dispatch_text_input(scene::TextInputEvent("X"));
    REQUIRE(edit->value() == "abX");
    REQUIRE(changes.size() == 1);

    scene::KeyModifiers ctrl {.ctrl = true};
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::a, scene::KeyEvent::Action::press, ctrl)
    );
    REQUIRE(edit->selection().anchor == 0);
    REQUIRE(edit->selection().focus == 3);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::delete_key, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->value().empty());
    REQUIRE(changes.size() == 2);
}

TEST_CASE(
    "EditableText clipboard commands preserve UTF-8 selections",
    "[widget][editable-text][clipboard]"
) {
    auto edit = std::make_shared<widget::primitives::EditableText>("A中文B");
    edit->set_selection(
        widget::primitives::TextSelection {
            .anchor = 1,
            .focus = 7,
        }
    );
    MemoryClipboard clipboard;
    scene::NanSceneTree tree;
    tree.set_clipboard(clipboard);
    tree.set_root(edit);
    tree.set_focus(edit.get());
    const scene::KeyModifiers primary {.ctrl = true};

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::c, scene::KeyEvent::Action::press, primary)
    );
    REQUIRE(clipboard.text == "中文");
    REQUIRE(edit->value() == "A中文B");

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::x, scene::KeyEvent::Action::press, primary)
    );
    REQUIRE(edit->value() == "AB");
    REQUIRE(edit->caret() == 1);

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::v, scene::KeyEvent::Action::press, primary)
    );
    REQUIRE(edit->value() == "A中文B");

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::z, scene::KeyEvent::Action::press, primary)
    );
    REQUIRE(edit->value() == "AB");
    tree.dispatch_key(
        scene::KeyEvent(
            foundation::LogicalKey::z,
            scene::KeyEvent::Action::press,
            {.shift = true, .ctrl = true}
        )
    );
    REQUIRE(edit->value() == "A中文B");
}

TEST_CASE(
    "TextField forwards clipboard shortcuts to its embedded editor",
    "[widget][text-field][clipboard]"
) {
    auto field = std::make_shared<widget::TextField>("A中文B", "");
    field->editable_text().set_selection(
        widget::primitives::TextSelection {
            .anchor = 1,
            .focus = 7,
        }
    );
    MemoryClipboard clipboard;
    scene::NanSceneTree tree;
    tree.set_clipboard(clipboard);
    tree.set_root(field);
    tree.set_focus(field.get());
    const scene::KeyModifiers primary {.ctrl = true};

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::c, scene::KeyEvent::Action::press, primary)
    );
    REQUIRE(clipboard.text == "中文");
    REQUIRE(field->value() == "A中文B");

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::x, scene::KeyEvent::Action::press, primary)
    );
    REQUIRE(clipboard.text == "中文");
    REQUIRE(field->value() == "AB");

    clipboard.text = "替换";
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::v, scene::KeyEvent::Action::press, primary)
    );
    REQUIRE(field->value() == "A替换B");
}

TEST_CASE(
    "EditableText undo redo tracks committed CJK and clears redo branches",
    "[widget][editable-text][undo][utf8]"
) {
    auto edit = std::make_shared<widget::primitives::EditableText>();
    scene::NanSceneTree tree;
    tree.set_root(edit);
    tree.set_focus(edit.get());
    const scene::KeyModifiers command {.ctrl = true};

    tree.dispatch_text_input(scene::TextInputEvent("中文"));
    tree.dispatch_text_input(scene::TextInputEvent("输入"));
    REQUIRE(edit->value() == "中文输入");
    REQUIRE(edit->can_undo());
    edit->set_value(std::string(edit->value()));
    REQUIRE(edit->can_undo());

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::z, scene::KeyEvent::Action::press, command)
    );
    REQUIRE(edit->value() == "中文");
    REQUIRE(edit->can_redo());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::y, scene::KeyEvent::Action::press, command)
    );
    REQUIRE(edit->value() == "中文输入");

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::z, scene::KeyEvent::Action::press, command)
    );
    tree.dispatch_text_input(scene::TextInputEvent("测试"));
    REQUIRE(edit->value() == "中文测试");
    REQUIRE_FALSE(edit->can_redo());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::y, scene::KeyEvent::Action::press, command)
    );
    REQUIRE(edit->value() == "中文测试");
}

TEST_CASE(
    "EditableText read-only shortcuts copy without mutating",
    "[widget][editable-text][clipboard][state]"
) {
    auto edit = std::make_shared<widget::primitives::EditableText>("只读");
    MemoryClipboard clipboard;
    clipboard.text = "替换";
    scene::NanSceneTree tree;
    tree.set_clipboard(clipboard);
    tree.set_root(edit);
    tree.set_focus(edit.get());

    tree.dispatch_text_input(scene::TextInputEvent("历史"));
    edit->set_read_only(true);
    const scene::KeyModifiers primary {.ctrl = true};
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::a, scene::KeyEvent::Action::press, primary)
    );
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::c, scene::KeyEvent::Action::press, primary)
    );
    REQUIRE(clipboard.text == "只读历史");

    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::x, scene::KeyEvent::Action::press, primary)
    );
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::v, scene::KeyEvent::Action::press, primary)
    );
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::z, scene::KeyEvent::Action::press, primary)
    );
    REQUIRE(edit->value() == "只读历史");
}

TEST_CASE(
    "EditableText read-only and composition state preserve value",
    "[widget][editable-text][state]"
) {
    auto edit = std::make_shared<widget::primitives::EditableText>("value");
    edit->set_read_only(true);
    edit->set_composition(
        widget::primitives::TextComposition {
            .text = "preedit",
            .selection_start = 2,
            .selection_end = 4,
        }
    );
    scene::NanSceneTree tree;
    tree.set_root(edit);
    tree.set_focus(edit.get());

    tree.dispatch_text_input(scene::TextInputEvent("x"));
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::backspace, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->value() == "value");
    REQUIRE(edit->composition().has_value());
    REQUIRE(edit->composition()->selection_end == 4);
    edit->clear_composition();
    REQUIRE_FALSE(edit->composition().has_value());
}

TEST_CASE(
    "EditableText renders inline composition and commits at the value caret",
    "[widget][editable-text][composition]"
) {
    auto edit = std::make_shared<widget::primitives::EditableText>("abcd");
    edit->set_caret(2);
    edit->set_composition(
        widget::primitives::TextComposition {
            .text = "XY",
            .selection_start = 0,
            .selection_end = 0,
        }
    );

    REQUIRE(edit->value() == "abcd");
    REQUIRE(edit->text_node().text() == "abXYcd");
    REQUIRE(edit->composition().has_value());

    edit->text_input_commit("XY");
    REQUIRE(edit->value() == "abXYcd");
    REQUIRE(edit->text_node().text() == "abXYcd");
    REQUIRE_FALSE(edit->composition().has_value());
}

TEST_CASE(
    "EditableText masks password purpose without changing the value",
    "[widget][editable-text][password]"
) {
    const std::string bullet = "\xE2\x80\xA2";
    auto edit = std::make_shared<widget::primitives::EditableText>("abcd");
    edit->set_text_input_purpose(scene::TextInputPurpose::password);

    REQUIRE(edit->value() == "abcd");
    REQUIRE(edit->text_node().text() == bullet + bullet + bullet + bullet);

    edit->set_caret(2);
    const auto geometry = edit->caret_geometry();
    const auto hit = edit->caret_at(foundation::NanPoint(geometry.x, geometry.top));
    CHECK(hit.source_offset == 2);

    edit->insert_text("Z");
    REQUIRE(edit->value() == "abZcd");
    REQUIRE(edit->text_node().text() == bullet + bullet + bullet + bullet + bullet);
}

TEST_CASE(
    "EditableText replaces a selection from its own value in one undoable edit",
    "[widget][editable-text][undo]"
) {
    widget::primitives::EditableText edit("abcdef");
    edit.set_selection({.anchor = 2, .focus = 0});
    int changes = 0;
    edit.set_on_change([&](std::string_view) { ++changes; });

    edit.insert_text(edit.value().substr(2, 2));
    CHECK(edit.value() == "cdcdef");
    CHECK(edit.caret() == 2);
    CHECK_FALSE(edit.has_selection());
    CHECK(changes == 1);

    REQUIRE(edit.execute_edit_command(scene::EditCommand::undo, nullptr));
    CHECK(edit.value() == "abcdef");
    CHECK(edit.selection().anchor == 2);
    CHECK(edit.selection().focus == 0);
    CHECK_FALSE(edit.can_undo());
    REQUIRE(edit.execute_edit_command(scene::EditCommand::redo, nullptr));
    CHECK(edit.value() == "cdcdef");
    CHECK(changes == 3);
}

TEST_CASE(
    "EditableText maps hits around preedit when switching password masking",
    "[widget][editable-text][composition][password]"
) {
    widget::primitives::EditableText edit("ae\xCC\x81中");
    edit.set_caret(1);
    edit.text_input_set_composition("中b", 1, 1);
    const auto hit = [&](std::size_t offset) {
        const auto& line = edit.text_node().layout_result().lines.front();
        return edit.caret_at(foundation::NanPoint(line.caret_for_source(offset).x, 0.0F))
            .source_offset;
    };

    edit.set_text_input_purpose(scene::TextInputPurpose::password);
    REQUIRE(edit.text_node().text() == "•••••");
    CHECK(edit.masked_value() == "•••");
    CHECK(hit(6) == 1);
    CHECK(hit(9) == 1);
    CHECK(hit(12) == 4);
    edit.set_text_input_purpose(scene::TextInputPurpose::text);
    REQUIRE(edit.text_node().text() == "a中be\xCC\x81中");
    CHECK(hit(4) == 1);
    CHECK(hit(5) == 1);
    CHECK(hit(8) == 4);

    edit.set_caret(3);
    CHECK(edit.caret() == 1);
    edit.set_selection({.anchor = 0, .focus = 4});
    CHECK(edit.text_node().text() == "ae\xCC\x81中b中");
    edit.clear_composition();
    CHECK(edit.text_node().text() == edit.value());
    CHECK(hit(4) == 4);
}

TEST_CASE(
    "EditableText skips preedit stops when extending across a committed grapheme",
    "[widget][editable-text][composition][caret]"
) {
    widget::primitives::EditableText edit("a中c");
    edit.set_style({.wrap = theme::TextWrap::wrap, .overflow = theme::TextOverflow::clip});
    edit.set_text_input_purpose(
        GENERATE(scene::TextInputPurpose::text, scene::TextInputPurpose::password)
    );
    edit.set_caret(1);
    edit.text_input_set_composition(GENERATE("xy", "x\ny"), 1, 1);

    scene::KeyEvent right(
        foundation::LogicalKey::right,
        scene::KeyEvent::Action::press,
        {.shift = true}
    );
    REQUIRE(edit.handle_input(right, nullptr));
    CHECK(edit.selected_text() == "中");
    CHECK(edit.caret() == 4);
    scene::KeyEvent left(
        foundation::LogicalKey::left,
        scene::KeyEvent::Action::press,
        {.shift = true}
    );
    REQUIRE(edit.handle_input(left, nullptr));
    CHECK_FALSE(edit.has_selection());
    CHECK(edit.caret() == 1);
    CHECK(edit.composition().has_value());
    CHECK(edit.value() == "a中c");
}

TEST_CASE(
    "EditableText keeps committed graphemes intact when preedit changes cluster boundaries",
    "[widget][editable-text][composition][grapheme]"
) {
    // The display pairs the first two regional indicators. Its middle stop would split 🇨🇳.
    widget::primitives::EditableText edit("🇨🇳");
    edit.set_caret(0);
    edit.text_input_set_composition("🇦", 1, 1);
    const auto& line = edit.text_node().layout_result().lines.front();
    const auto stop = line.caret_for_source(std::string_view("🇦🇨").size());
    CHECK(edit.caret_at(foundation::NanPoint(stop.x, 0.0F)).source_offset == 0);

    scene::KeyEvent right(foundation::LogicalKey::right, scene::KeyEvent::Action::press);
    REQUIRE(edit.handle_input(right, nullptr));
    CHECK(edit.caret() == edit.value().size());
    edit.text_input_commit("X");
    CHECK(edit.value() == "🇨🇳X");
}

TEST_CASE(
    "EditableText hits the new line at the exact top of its caret",
    "[widget][editable-text][caret][wrap]"
) {
    widget::primitives::EditableText edit("ab\ncd");
    edit.set_style({.wrap = theme::TextWrap::wrap, .overflow = theme::TextOverflow::clip});
    (void)edit.measure_layout(foundation::NanLayoutConstraints::loose());
    edit.set_caret(3);
    const auto caret = edit.caret_geometry();
    REQUIRE(caret.top > 0.0F);
    const auto hit = [&](float y) {
        return edit.caret_at(foundation::NanPoint(caret.x, y)).source_offset;
    };
    CHECK(hit(caret.top - 0.01F) == 0);
    CHECK(hit(caret.top) == 3);
    CHECK(hit(caret.top + caret.height) == 3);
}

TEST_CASE("TextField draws masked password text", "[widget][text-field][password]") {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto field = std::make_shared<widget::TextField>("secret", "");
    field->set_input_purpose(scene::TextInputPurpose::password);
    tree.set_root(field);
    tree.draw(dev);

    const std::string bullet = "\xE2\x80\xA2";
    REQUIRE(dev.texts.size() == 1);
    CHECK(dev.texts.front().text == bullet + bullet + bullet + bullet + bullet + bullet);
}

TEST_CASE("EditableText draws text and focused caret", "[widget][editable-text]") {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto edit = std::make_shared<widget::primitives::EditableText>("Edit");
    edit->set_style(
        text::TextStyle {
            .color = opaque_color(0.8F),
            .font_size = 16.0F,
            .overflow = theme::TextOverflow::ellipsis,
            .max_lines = 1,
        }
    );
    tree.set_root(edit);
    tree.set_focus(edit.get());

    tree.draw(dev);

    REQUIRE(dev.texts.size() == 1);
    REQUIRE(dev.texts.front().text == "Edit");
    REQUIRE(dev.line_count == 1);
}

TEST_CASE("TextField draws placeholder through semantic shell", "[widget][text-field]") {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto field = std::make_shared<widget::TextField>("", "Name");
    tree.set_root(field);

    tree.draw(dev);

    REQUIRE(field->value().empty());
    REQUIRE(field->placeholder() == "Name");
    REQUIRE(dev.rounded_count == 1);
    REQUIRE(dev.outline_count == 1);
    REQUIRE(dev.line_count == 0); // 未聚焦时不画插入符
    REQUIRE(dev.texts.size() == 1);
    REQUIRE(dev.texts.front().text == "Name");
}

TEST_CASE("TextField forwards text editing and change callback", "[widget][text-field]") {
    RecordingDevice dev;
    scene::NanSceneTree tree;
    auto field = std::make_shared<widget::TextField>("", "Name");
    std::vector<std::string> changes;
    field->set_on_change([&](std::string_view value) { changes.emplace_back(value); });
    tree.set_root(field);
    tree.set_focus(field.get());

    tree.dispatch_text_input(scene::TextInputEvent("A"));
    REQUIRE(field->value() == "A");
    REQUIRE(changes.size() == 1);
    REQUIRE(changes.back() == "A");

    tree.draw(dev);
    REQUIRE(dev.texts.size() == 1);
    REQUIRE(dev.texts.front().text == "A");
    REQUIRE(dev.line_count == 1);
}

TEST_CASE(
    "TextField pointer selection uses capture outside bounds",
    "[widget][text-field][selection]"
) {
    auto field = std::make_shared<widget::TextField>("abcdef", "");
    field->layout_to(foundation::NanRect::from_xywh(20.0F, 20.0F, 100.0F, 40.0F));
    scene::NanSceneTree tree;
    tree.set_root(field);

    tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(34.0F, 40.0F)
        )
    );
    REQUIRE(tree.pointer_capture() == field.get());
    tree.dispatch_mouse_move(
        scene::MouseMoveEvent(
            foundation::NanPoint(200.0F, 40.0F),
            foundation::NanPoint(166.0F, 0.0F)
        )
    );
    REQUIRE(field->editable_text().has_selection());
    REQUIRE(field->editable_text().selection().focus == field->value().size());
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            foundation::NanPoint(200.0F, 40.0F)
        )
    );
    REQUIRE(tree.pointer_capture() == nullptr);
}

TEST_CASE("TextField exposes semantic states and submit", "[widget][text-field][state]") {
    auto field = std::make_shared<widget::TextField>("value", "");
    std::vector<std::string> submissions;
    field->set_on_submit([&](std::string_view value) { submissions.emplace_back(value); });
    field->set_read_only(true);
    field->set_invalid(true);
    REQUIRE(field->read_only());
    REQUIRE(field->invalid());
    REQUIRE(
        theme::has_text_field_state(field->visual_state(), theme::TextFieldVisualState::read_only)
    );
    field->set_read_only(false);
    REQUIRE_FALSE(
        theme::has_text_field_state(field->visual_state(), theme::TextFieldVisualState::read_only)
    );
    field->set_read_only(true);

    scene::NanSceneTree tree;
    MemoryClipboard clipboard;
    clipboard.text = "mutated";
    tree.set_clipboard(clipboard);
    tree.set_root(field);
    tree.set_focus(field.get());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );
    REQUIRE(submissions == std::vector<std::string> {"value"});
    (void)tree.update_semantics();
    REQUIRE_FALSE(tree.perform_semantics_action(
        field->semantics_id(),
        {.action = semantics::Action::set_value, .value = "mutated"}
    ));

    field->set_disabled(true);
    REQUIRE(field->disabled());
    REQUIRE_FALSE(field->is_focusable());
    REQUIRE(tree.focused_node() == nullptr);
    tree.dispatch_text_input(scene::TextInputEvent("x"));
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::v, scene::KeyEvent::Action::press, {.ctrl = true})
    );
    REQUIRE(field->value() == "value");

    RecordingDevice dev;
    tree.draw(dev);
    REQUIRE(dev.line_count == 0);
}

TEST_CASE(
    "Row alignment positions children inside assigned bounds",
    "[widget][layout][alignment]"
) {
    auto a = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 10.0F));
    auto b = std::make_shared<scene::NanControl>(foundation::NanSize(30.0F, 14.0F));

    auto row = widget::Row::create();
    row->set_gap(10.0F)
        .set_main_alignment(widget::LayoutAlignment::center)
        .set_cross_alignment(widget::LayoutAlignment::end)
        .add(a)
        .add(b);

    (void)row->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(120.0F, 40.0F))
    );
    row->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 120.0F, 40.0F));

    REQUIRE(a->position().get_x() == Catch::Approx(30.0F));
    REQUIRE(a->position().get_y() == Catch::Approx(30.0F));
    REQUIRE(b->position().get_x() == Catch::Approx(60.0F));
    REQUIRE(b->position().get_y() == Catch::Approx(26.0F));
}

TEST_CASE(
    "Column cross stretch expands children to assigned width",
    "[widget][layout][alignment]"
) {
    auto a = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 10.0F));
    auto b = std::make_shared<scene::NanControl>(foundation::NanSize(30.0F, 14.0F));

    auto column = widget::Column::create();
    column->set_gap(6.0F)
        .set_main_alignment(widget::LayoutAlignment::end)
        .set_cross_alignment(widget::LayoutAlignment::stretch)
        .add(a)
        .add(b);

    (void)column->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(90.0F, 60.0F))
    );
    column->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 90.0F, 60.0F));

    REQUIRE(a->position().get_y() == Catch::Approx(30.0F));
    REQUIRE(a->width() == Catch::Approx(90.0F));
    REQUIRE(b->position().get_y() == Catch::Approx(46.0F));
    REQUIRE(b->width() == Catch::Approx(90.0F));
}

TEST_CASE(
    "Row and Column distribute main-axis space between children",
    "[widget][layout][alignment]"
) {
    auto a = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 10.0F));
    auto b = std::make_shared<scene::NanControl>(foundation::NanSize(30.0F, 10.0F));
    auto c = std::make_shared<scene::NanControl>(foundation::NanSize(10.0F, 10.0F));

    auto row = widget::Row::create();
    row->set_gap(5.0F)
        .set_main_alignment(widget::LayoutAlignment::space_between)
        .add(a)
        .add(b)
        .add(c);

    (void)row->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(120.0F, 20.0F))
    );
    row->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 120.0F, 20.0F));

    REQUIRE(a->position().get_x() == Catch::Approx(0.0F));
    REQUIRE(b->position().get_x() == Catch::Approx(50.0F));
    REQUIRE(c->position().get_x() == Catch::Approx(110.0F));

    auto top = std::make_shared<scene::NanControl>(foundation::NanSize(10.0F, 20.0F));
    auto bottom = std::make_shared<scene::NanControl>(foundation::NanSize(10.0F, 30.0F));
    auto column = widget::Column::create();
    column->set_gap(5.0F)
        .set_main_alignment(widget::LayoutAlignment::space_between)
        .add(top)
        .add(bottom);

    (void)column->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(40.0F, 100.0F))
    );
    column->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 40.0F, 100.0F));

    REQUIRE(top->position().get_y() == Catch::Approx(0.0F));
    REQUIRE(bottom->position().get_y() == Catch::Approx(70.0F));
}

TEST_CASE("Center positions a single child in assigned bounds", "[widget][layout][center]") {
    auto child = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 20.0F));
    auto center = widget::Center::create();
    center->set_child(child);

    (void)center->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(120.0F, 80.0F))
    );
    center->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 120.0F, 80.0F));

    REQUIRE(child->position().get_x() == Catch::Approx(40.0F));
    REQUIRE(child->position().get_y() == Catch::Approx(30.0F));
    REQUIRE(child->width() == Catch::Approx(40.0F));
    REQUIRE(child->height() == Catch::Approx(20.0F));
}

TEST_CASE("NanControl single child layout fills parent bounds", "[widget][layout][root]") {
    auto root = std::make_shared<scene::NanControl>();
    auto child = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 20.0F));
    root->add_child(child);

    (void)root->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(200.0F, 120.0F))
    );
    root->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 200.0F, 120.0F));

    REQUIRE(child->position().get_x() == Catch::Approx(0.0F));
    REQUIRE(child->position().get_y() == Catch::Approx(0.0F));
    REQUIRE(child->width() == Catch::Approx(200.0F));
    REQUIRE(child->height() == Catch::Approx(120.0F));
}

TEST_CASE("NanControl resolves typed component dimensions", "[widget][layout][sizing]") {
    auto control = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 20.0F));
    control->set_width(scene::percent(50.0F)).set_min_width(80.0F).set_max_width(180.0F);

    const auto measured = control->measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 400.0F,
            .max_height = 100.0F,
        }
    );
    REQUIRE(measured.get_width() == Catch::Approx(180.0F));
    REQUIRE(measured.get_height() == Catch::Approx(20.0F));

    control->set_width(120.0F).set_height(scene::fill);
    const auto fixed = control->measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 400.0F,
            .max_height = 90.0F,
        }
    );
    REQUIRE(fixed.get_width() == Catch::Approx(120.0F));
    REQUIRE(fixed.get_height() == Catch::Approx(90.0F));
}

TEST_CASE("NanControl resolves percentage min and max limits", "[widget][layout][sizing]") {
    auto capped = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 20.0F));
    capped->set_width(scene::percent(50.0F)).set_max_width(scene::percent(25.0F));
    const auto capped_size = capped->measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 400.0F,
            .max_height = 100.0F,
        }
    );
    REQUIRE(capped_size.get_width() == Catch::Approx(100.0F));

    auto floored = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 20.0F));
    floored->set_width(scene::percent(10.0F)).set_min_width(scene::percent(30.0F));
    const auto floored_size = floored->measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 400.0F,
            .max_height = 100.0F,
        }
    );
    REQUIRE(floored_size.get_width() == Catch::Approx(120.0F));

    auto shorted = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 20.0F));
    shorted->set_height(scene::percent(50.0F)).set_max_height(scene::percent(20.0F));
    const auto shorted_size = shorted->measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 400.0F,
            .max_height = 100.0F,
        }
    );
    REQUIRE(shorted_size.get_height() == Catch::Approx(20.0F));
}

TEST_CASE("scaled component paint keeps logical layout unchanged", "[widget][render][scale]") {
    constexpr float scale = 2.0F;
    const auto transform = foundation::NanTransform2D::from_scale(scale);

    ScaleRecordingDevice checkbox_device;
    widget::Checkbox checkbox("Scaled checkbox", true);
    const auto checkbox_size = checkbox.measure_layout(foundation::NanLayoutConstraints::loose());
    checkbox.layout_to(
        foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), checkbox_size)
    );
    render::DrawContext checkbox_context(checkbox_device, transform, {.logical_to_screen = scale});
    checkbox.on_draw(checkbox_context);
    const auto checkbox_style = checkbox.resolved_style();
    REQUIRE(checkbox.measured_size() == checkbox_size);
    REQUIRE(
        checkbox_device.rounded_rects.front().get_width()
        == Catch::Approx(checkbox_style.metrics.box_size * scale)
    );
    REQUIRE(checkbox_device.lines.size() == 2);
    REQUIRE(checkbox_device.lines.front().thickness == Catch::Approx(4.0F));
    const auto checkbox_box = checkbox_device.rounded_rects.front();
    REQUIRE(
        checkbox_device.lines.front().start.get_x()
        == Catch::Approx(checkbox_box.get_left() + checkbox_box.get_width() * 0.22F)
    );
    REQUIRE(
        checkbox_device.lines.back().end.get_x()
        == Catch::Approx(checkbox_box.get_left() + checkbox_box.get_width() * 0.80F)
    );

    ScaleRecordingDevice switch_device;
    widget::Switch switch_control("Scaled switch", true);
    const auto switch_size =
        switch_control.measure_layout(foundation::NanLayoutConstraints::loose());
    switch_control.layout_to(
        foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), switch_size)
    );
    render::DrawContext switch_context(switch_device, transform, {.logical_to_screen = scale});
    switch_control.on_draw(switch_context);
    const auto switch_style = switch_control.resolved_style();
    REQUIRE(switch_control.measured_size() == switch_size);
    REQUIRE(
        switch_device.rounded_rects.front().get_width()
        == Catch::Approx(switch_style.metrics.track_width * scale)
    );
    REQUIRE(
        switch_device.rounded_rects.at(1).get_width()
        == Catch::Approx(switch_style.metrics.thumb_size * scale)
    );

    ScaleRecordingDevice slider_device;
    widget::Slider slider("Scaled slider", 0.5F);
    const auto slider_size = slider.measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 200.0F,
            .max_height = 40.0F,
        }
    );
    slider.layout_to(
        foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), slider_size)
    );
    render::DrawContext slider_context(slider_device, transform, {.logical_to_screen = scale});
    slider.on_draw(slider_context);
    const auto slider_style = slider.resolved_style();
    REQUIRE(slider.measured_size() == slider_size);
    REQUIRE(slider_device.circle_radius == Catch::Approx(slider_style.thumb.radius * scale));
}

TEST_CASE(
    "scaled button paint does not feed world width back into text layout",
    "[widget][render][scale]"
) {
    widget::Button button("A button label that must remain logically constrained");
    const auto logical_size = button.measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 180.0F,
            .max_height = 48.0F,
        }
    );
    button.layout_to(
        foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), logical_size)
    );
    const auto before = button.measured_size();

    ScaleRecordingDevice device;
    render::DrawContext context(
        device,
        foundation::NanTransform2D::from_scale(2.0F),
        {.logical_to_screen = 2.0F}
    );
    button.on_draw(context);

    REQUIRE(button.measured_size() == before);
    REQUIRE(button.last_layout_constraints().max_width == Catch::Approx(180.0F));
    REQUIRE_FALSE(device.texts.empty());
    // 逻辑字号 14（label_sm）× 2 倍视口缩放。
    REQUIRE(device.texts.front().font_size == Catch::Approx(28.0F));
}

TEST_CASE(
    "scaled editable text keeps selection and caret geometry in screen space",
    "[widget][render][scale]"
) {
    FixedTextLayoutBackend backend;
    widget::primitives::EditableText edit("abc");
    edit.set_text_pipeline({.backend = &backend});
    (void)edit.measure_layout(foundation::NanLayoutConstraints::loose());
    edit.set_selection(
        widget::primitives::TextSelection {
            .anchor = 0,
            .focus = 1,
        }
    );

    ScaleRecordingDevice device;
    scene::FocusEnterEvent focus;
    (void)edit.on_input(focus);
    render::DrawContext context(
        device,
        foundation::NanTransform2D::from_scale(2.0F),
        {.logical_to_screen = 2.0F}
    );
    edit.on_draw(context);

    REQUIRE(device.rects.size() == 1);
    REQUIRE(device.rects.front().get_left() == Catch::Approx(0.0F));
    REQUIRE(device.rects.front().get_width() == Catch::Approx(10.0F));
    REQUIRE(device.rects.front().get_height() == Catch::Approx(36.0F));
    REQUIRE(device.lines.size() == 1);
    // 2x 缩放下 2px 竖线占 [10.0, 12.0]，中心线为 11.0（不越过左边界）。
    REQUIRE(device.lines.front().start.get_x() == Catch::Approx(11.0F));
    REQUIRE(device.lines.front().end.get_y() == Catch::Approx(36.0F));
    REQUIRE(device.lines.front().thickness == Catch::Approx(2.0F));
}

TEST_CASE(
    "Percentage sizing falls back to content on an unbounded axis",
    "[widget][layout][sizing]"
) {
    scene::NanControl control(foundation::NanSize(42.0F, 18.0F));
    control.set_width(scene::percent(50.0F));

    const auto measured = control.measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(measured.get_width() == Catch::Approx(42.0F));
    REQUIRE(measured.get_height() == Catch::Approx(18.0F));
}

TEST_CASE("Aspect ratio derives the unspecified component axis", "[widget][layout][sizing]") {
    scene::NanControl from_width(foundation::NanSize(10.0F, 10.0F));
    from_width.set_width(scene::percent(50.0F)).set_aspect_ratio(16.0F / 9.0F);
    const auto landscape = from_width.measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 320.0F,
            .max_height = 200.0F,
        }
    );
    REQUIRE(landscape.get_width() == Catch::Approx(160.0F));
    REQUIRE(landscape.get_height() == Catch::Approx(90.0F));

    scene::NanControl from_height(foundation::NanSize(10.0F, 10.0F));
    from_height.set_height(60.0F).set_aspect_ratio(2.0F);
    const auto landscape_from_height = from_height.measure_layout(
        foundation::NanLayoutConstraints {
            .max_width = 200.0F,
            .max_height = 100.0F,
        }
    );
    REQUIRE(landscape_from_height.get_width() == Catch::Approx(120.0F));
    REQUIRE(landscape_from_height.get_height() == Catch::Approx(60.0F));
}

TEST_CASE(
    "Percentage sizing is distinct from flex remaining-space distribution",
    "[widget][layout][sizing]"
) {
    auto percentage = std::make_shared<scene::NanControl>(foundation::NanSize(10.0F, 10.0F));
    percentage->set_width(scene::percent(50.0F));
    auto expanded = widget::Expanded::create();
    expanded->set_child(std::make_shared<scene::NanControl>(foundation::NanSize(5.0F, 10.0F)));

    auto row = widget::Row::create();
    row->set_gap(10.0F).add(percentage).add(expanded);
    (void)row->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(200.0F, 20.0F))
    );
    row->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 200.0F, 20.0F));

    REQUIRE(percentage->width() == Catch::Approx(100.0F));
    REQUIRE(expanded->position().get_x() == Catch::Approx(110.0F));
    REQUIRE(expanded->width() == Catch::Approx(90.0F));
}

TEST_CASE(
    "Row distributes remaining width across Expanded children",
    "[widget][layout][expanded]"
) {
    auto fixed = std::make_shared<scene::NanControl>(foundation::NanSize(30.0F, 10.0F));
    auto first_child = std::make_shared<scene::NanControl>(foundation::NanSize(5.0F, 10.0F));
    auto second_child = std::make_shared<scene::NanControl>(foundation::NanSize(5.0F, 10.0F));
    auto first = widget::Expanded::create(1);
    auto second = widget::Expanded::create(2);
    first->set_child(first_child);
    second->set_child(second_child);

    auto row = widget::Row::create();
    row->set_gap(5.0F).add(fixed).add(first).add(second);

    (void)row->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(155.0F, 20.0F))
    );
    row->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 155.0F, 20.0F));

    REQUIRE(fixed->width() == Catch::Approx(30.0F));
    REQUIRE(first->position().get_x() == Catch::Approx(35.0F));
    REQUIRE(first->width() == Catch::Approx(38.333F).margin(0.01F));
    REQUIRE(second->position().get_x() == Catch::Approx(78.333F).margin(0.01F));
    REQUIRE(second->width() == Catch::Approx(76.666F).margin(0.01F));
    REQUIRE(first_child->width() == Catch::Approx(first->width()));
    REQUIRE(second_child->width() == Catch::Approx(second->width()));
}

TEST_CASE(
    "Column distributes remaining height across Expanded children",
    "[widget][layout][expanded]"
) {
    auto fixed = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 12.0F));
    auto expanded_child = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 5.0F));
    auto expanded = widget::Expanded::create();
    expanded->set_child(expanded_child);

    auto column = widget::Column::create();
    column->set_gap(8.0F).add(fixed).add(expanded);

    (void)column->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(80.0F, 100.0F))
    );
    column->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 80.0F, 100.0F));

    REQUIRE(fixed->height() == Catch::Approx(12.0F));
    REQUIRE(expanded->position().get_y() == Catch::Approx(20.0F));
    REQUIRE(expanded->height() == Catch::Approx(80.0F));
    REQUIRE(expanded_child->height() == Catch::Approx(80.0F));
}

TEST_CASE("Flex supports both axes and Expanded children", "[widget][layout][flex]") {
    auto fixed = std::make_shared<scene::NanControl>(foundation::NanSize(24.0F, 10.0F));
    auto expanded_child = std::make_shared<scene::NanControl>(foundation::NanSize(4.0F, 4.0F));
    auto expanded = widget::Expanded::create(2);
    expanded->set_child(expanded_child);

    auto flex = widget::Flex::create(widget::LayoutAxis::horizontal);
    flex->set_gap(6.0F)
        .set_cross_alignment(widget::LayoutAlignment::stretch)
        .add(fixed)
        .add(expanded);

    (void)flex->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(120.0F, 30.0F))
    );
    flex->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 120.0F, 30.0F));

    REQUIRE(fixed->position().get_x() == Catch::Approx(0.0F));
    REQUIRE(fixed->height() == Catch::Approx(30.0F));
    REQUIRE(expanded->position().get_x() == Catch::Approx(30.0F));
    REQUIRE(expanded->width() == Catch::Approx(90.0F));
    REQUIRE(expanded_child->width() == Catch::Approx(90.0F));

    auto vertical_fixed = std::make_shared<scene::NanControl>(foundation::NanSize(24.0F, 10.0F));
    auto vertical_expanded_child =
        std::make_shared<scene::NanControl>(foundation::NanSize(4.0F, 4.0F));
    auto vertical_expanded = widget::Expanded::create(2);
    vertical_expanded->set_child(vertical_expanded_child);

    auto vertical = widget::Flex::create(widget::LayoutAxis::vertical);
    vertical->set_gap(6.0F)
        .set_cross_alignment(widget::LayoutAlignment::stretch)
        .add(vertical_fixed)
        .add(vertical_expanded);

    (void)vertical->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(80.0F, 140.0F))
    );
    vertical->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 80.0F, 140.0F));

    REQUIRE(vertical_fixed->position().get_y() == Catch::Approx(0.0F));
    REQUIRE(vertical_fixed->width() == Catch::Approx(80.0F));
    REQUIRE(vertical_expanded->position().get_y() == Catch::Approx(16.0F));
    REQUIRE(vertical_expanded->height() == Catch::Approx(124.0F));
    REQUIRE(vertical_expanded_child->height() == Catch::Approx(124.0F));
}

TEST_CASE("Flex distributes main-axis space between fixed children", "[widget][layout][flex]") {
    auto a = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 10.0F));
    auto b = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 10.0F));
    auto c = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 10.0F));

    auto flex = widget::Flex::create(widget::LayoutAxis::horizontal);
    flex->set_gap(4.0F)
        .set_main_alignment(widget::LayoutAlignment::space_between)
        .add(a)
        .add(b)
        .add(c);

    (void)flex->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(120.0F, 20.0F))
    );
    flex->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 120.0F, 20.0F));

    REQUIRE(a->position().get_x() == Catch::Approx(0.0F));
    REQUIRE(b->position().get_x() == Catch::Approx(50.0F));
    REQUIRE(c->position().get_x() == Catch::Approx(100.0F));
}

TEST_CASE("FlexItem grows and redistributes at max limits", "[widget][layout][flex]") {
    auto a_child = std::make_shared<scene::NanControl>(foundation::NanSize(10.0F, 10.0F));
    auto b_child = std::make_shared<scene::NanControl>(foundation::NanSize(10.0F, 10.0F));
    auto a = widget::FlexItem::create(
        scene::LayoutFlexPolicy {
            .basis = 20.0F,
            .grow = 1.0F,
            .limits = {.max_width = 30.0F},
        }
    );
    auto b = widget::FlexItem::create(scene::LayoutFlexPolicy {.basis = 20.0F, .grow = 1.0F});
    a->set_child(a_child);
    b->set_child(b_child);
    auto row = widget::Row::create();
    row->add(a).add(b);

    (void)row->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(90.0F, 20.0F))
    );
    row->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 90.0F, 20.0F));

    REQUIRE(a->width() == Catch::Approx(30.0F));
    REQUIRE(b->width() == Catch::Approx(60.0F));
    REQUIRE(a_child->size() == a->size());
    REQUIRE(b_child->size() == b->size());
}

TEST_CASE("FlexItem shrinks by scaled basis and respects minima", "[widget][layout][flex]") {
    auto a = widget::FlexItem::create(
        scene::LayoutFlexPolicy {
            .basis = 100.0F,
            .shrink = 1.0F,
            .limits = {.min_width = 70.0F},
        }
    );
    auto b = widget::FlexItem::create(
        scene::LayoutFlexPolicy {
            .basis = 100.0F,
            .shrink = 1.0F,
            .limits = {.min_width = 20.0F},
        }
    );
    a->set_child(std::make_shared<scene::NanControl>(foundation::NanSize(100.0F, 10.0F)));
    b->set_child(std::make_shared<scene::NanControl>(foundation::NanSize(100.0F, 10.0F)));
    auto row = widget::Row::create();
    row->add(a).add(b);

    (void)row->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(120.0F, 20.0F))
    );
    row->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 120.0F, 20.0F));

    REQUIRE(a->width() == Catch::Approx(70.0F));
    REQUIRE(b->width() == Catch::Approx(50.0F));
}

TEST_CASE("Wrap flows horizontal children into multiple runs", "[widget][layout][wrap]") {
    auto a = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 10.0F));
    auto b = std::make_shared<scene::NanControl>(foundation::NanSize(30.0F, 20.0F));
    auto c = std::make_shared<scene::NanControl>(foundation::NanSize(50.0F, 12.0F));
    auto d = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 8.0F));

    auto wrap = widget::Wrap::create();
    wrap->set_gap(5.0F).set_run_gap(7.0F).add(a).add(b).add(c).add(d);

    (void)wrap->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(80.0F, 64.0F))
    );
    wrap->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 80.0F, 64.0F));

    REQUIRE(a->position().get_x() == Catch::Approx(0.0F));
    REQUIRE(a->position().get_y() == Catch::Approx(0.0F));
    REQUIRE(b->position().get_x() == Catch::Approx(45.0F));
    REQUIRE(b->position().get_y() == Catch::Approx(0.0F));
    REQUIRE(c->position().get_x() == Catch::Approx(0.0F));
    REQUIRE(c->position().get_y() == Catch::Approx(27.0F));
    REQUIRE(d->position().get_x() == Catch::Approx(55.0F));
    REQUIRE(d->position().get_y() == Catch::Approx(27.0F));
}

TEST_CASE("Wrap distributes space independently inside each run", "[widget][layout][wrap]") {
    auto a = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 10.0F));
    auto b = std::make_shared<scene::NanControl>(foundation::NanSize(30.0F, 20.0F));
    auto c = std::make_shared<scene::NanControl>(foundation::NanSize(50.0F, 12.0F));
    auto d = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 8.0F));

    auto wrap = widget::Wrap::create();
    wrap->set_gap(5.0F)
        .set_run_gap(7.0F)
        .set_main_alignment(widget::LayoutAlignment::space_between)
        .add(a)
        .add(b)
        .add(c)
        .add(d);

    (void)wrap->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(80.0F, 64.0F))
    );
    wrap->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 80.0F, 64.0F));

    REQUIRE(a->position().get_x() == Catch::Approx(0.0F));
    REQUIRE(b->position().get_x() == Catch::Approx(50.0F));
    REQUIRE(c->position().get_x() == Catch::Approx(0.0F));
    REQUIRE(d->position().get_x() == Catch::Approx(60.0F));
    REQUIRE(c->position().get_y() == Catch::Approx(27.0F));
}

TEST_CASE("Wrap distributes spare cross-axis space between runs", "[widget][layout][wrap]") {
    auto a = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 10.0F));
    auto b = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 20.0F));

    auto wrap = widget::Wrap::create();
    wrap->set_run_gap(5.0F).set_run_alignment(widget::LayoutAlignment::space_between).add(a).add(b);

    (void)wrap->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(40.0F, 80.0F))
    );
    wrap->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 40.0F, 80.0F));

    REQUIRE(a->position().get_y() == Catch::Approx(0.0F));
    REQUIRE(b->position().get_y() == Catch::Approx(60.0F));
}

TEST_CASE("Wrap stretches runs and honors child cross alignment", "[widget][layout][wrap]") {
    auto a = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 10.0F));
    auto b = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 20.0F));
    auto wrap = widget::Wrap::create();
    wrap->set_run_gap(5.0F)
        .set_run_alignment(widget::LayoutAlignment::stretch)
        .add(a, widget::LayoutAlignment::end)
        .add(b, widget::LayoutAlignment::stretch);

    (void)wrap->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(40.0F, 80.0F))
    );
    wrap->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 40.0F, 80.0F));

    REQUIRE(a->position().get_y() == Catch::Approx(22.5F));
    REQUIRE(a->height() == Catch::Approx(10.0F));
    REQUIRE(b->position().get_y() == Catch::Approx(37.5F));
    REQUIRE(b->height() == Catch::Approx(42.5F));
}

TEST_CASE("ScrollView clamps offsets and translates content", "[widget][scroll]") {
    auto content = std::make_shared<scene::NanControl>(foundation::NanSize(50.0F, 200.0F));
    auto scroll = widget::ScrollView::create(widget::ScrollAxis::vertical);
    scroll->set_child(content);
    (void)scroll->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(100.0F, 80.0F))
    );
    scroll->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 100.0F, 80.0F));

    REQUIRE(scroll->overflow() == scene::ControlOverflow::clip);
    REQUIRE(scroll->content_size() == foundation::NanSize(100.0F, 200.0F));
    REQUIRE(scroll->maximum_scroll_offset() == foundation::NanPoint(0.0F, 120.0F));
    scroll->set_scroll_offset(foundation::NanPoint(20.0F, 500.0F));
    REQUIRE(scroll->scroll_offset() == foundation::NanPoint(0.0F, 120.0F));
    REQUIRE(content->position() == foundation::NanPoint(0.0F, -120.0F));
}

TEST_CASE("focus and scroll intents wait for mounting and layout", "[widget][intent]") {
    SECTION("focus") {
        auto field = widget::TextField::create("", "Name");
        field->request_focus();
        scene::NanSceneTree tree;
        tree.set_root(field);

        REQUIRE(tree.focused_node() == nullptr);
        REQUIRE(tree.layout_root(foundation::NanSize(160.0F, 48.0F)) == 1);
        REQUIRE(tree.focused_node() == field.get());
    }

    SECTION("scroll to end") {
        auto content = std::make_shared<scene::NanControl>(foundation::NanSize(100.0F, 240.0F));
        auto scroll = widget::ScrollView::create();
        scroll->set_child(content);
        scroll->request_scroll_to_end();
        scene::NanSceneTree tree;
        tree.set_root(scroll);

        REQUIRE(scroll->scroll_offset() == foundation::NanPoint::zero());
        REQUIRE(tree.layout_root(foundation::NanSize(100.0F, 80.0F)) == 1);
        REQUIRE(scroll->scroll_offset() == foundation::NanPoint(0.0F, 160.0F));
        REQUIRE(content->position() == foundation::NanPoint(0.0F, -160.0F));
    }
}

TEST_CASE("ScrollView replaces content safely during process", "[widget][scroll][scheduler]") {
    auto scroll = widget::ScrollView::create(widget::ScrollAxis::vertical);
    auto initial = std::make_shared<scene::NanControl>(foundation::NanSize(100.0F, 100.0F));
    auto first = std::make_shared<scene::NanControl>(foundation::NanSize(100.0F, 200.0F));
    auto final = std::make_shared<scene::NanControl>(foundation::NanSize(100.0F, 300.0F));
    scroll->set_child(initial);
    scene::NanSceneTree tree;
    tree.set_root(scroll);

    {
        auto phase = tree.enter_phase(scene::FramePhase::process);
        REQUIRE_NOTHROW(scroll->set_child(first));
        REQUIRE_NOTHROW(scroll->set_child(final));
        REQUIRE(scroll->child() == final.get());
        REQUIRE(scroll->child_count() == 1);
    }

    tree.flush_tree_mutations();
    REQUIRE(scroll->child() == final.get());
    REQUIRE(scroll->child_count() == 1);
    REQUIRE(scroll->get_child(0) == final.get());
    REQUIRE_FALSE(initial->is_inside_tree());
    REQUIRE_FALSE(first->is_inside_tree());
    REQUIRE(final->is_inside_tree());
}

TEST_CASE("ScrollView consumes wheel only when offset changes", "[widget][scroll][input]") {
    auto content = std::make_shared<scene::NanControl>(foundation::NanSize(100.0F, 200.0F));
    auto scroll = widget::ScrollView::create();
    scroll->set_child(content).set_wheel_step(25.0F);
    (void)scroll->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(100.0F, 80.0F))
    );
    scroll->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 100.0F, 80.0F));

    scene::MouseWheelEvent down(
        foundation::NanPoint(10.0F, 10.0F),
        foundation::NanPoint(0.0F, -1.0F)
    );
    REQUIRE(scroll->on_input(down));
    REQUIRE(down.is_accepted());
    REQUIRE(scroll->scroll_offset().get_y() == Catch::Approx(25.0F));

    scroll->set_scroll_offset(scroll->maximum_scroll_offset());
    scene::MouseWheelEvent at_end(
        foundation::NanPoint(10.0F, 10.0F),
        foundation::NanPoint(0.0F, -1.0F)
    );
    REQUIRE_FALSE(scroll->on_input(at_end));
    REQUIRE_FALSE(at_end.is_accepted());
}

TEST_CASE("Flow wraps again when assigned bounds shrink", "[widget][layout][wrap]") {
    auto a = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 10.0F));
    auto b = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 10.0F));
    auto c = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 10.0F));

    auto flow = widget::Flow::create();
    flow->set_gap(4.0F).set_run_gap(6.0F).add(a).add(b).add(c);

    (void)flow->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(132.0F, 40.0F))
    );
    flow->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 132.0F, 40.0F));
    REQUIRE(c->position().get_y() == Catch::Approx(0.0F));

    flow->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 84.0F, 60.0F));
    REQUIRE(a->position().get_y() == Catch::Approx(0.0F));
    REQUIRE(b->position().get_y() == Catch::Approx(0.0F));
    REQUIRE(c->position().get_x() == Catch::Approx(0.0F));
    REQUIRE(c->position().get_y() == Catch::Approx(16.0F));
}

TEST_CASE("Wrap supports vertical axis and run alignment", "[widget][layout][wrap]") {
    auto a = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 35.0F));
    auto b = std::make_shared<scene::NanControl>(foundation::NanSize(30.0F, 20.0F));
    auto c = std::make_shared<scene::NanControl>(foundation::NanSize(18.0F, 30.0F));

    auto wrap = widget::Wrap::create(widget::LayoutAxis::vertical);
    wrap->set_gap(5.0F)
        .set_run_gap(10.0F)
        .set_main_alignment(widget::LayoutAlignment::center)
        .set_cross_alignment(widget::LayoutAlignment::end)
        .set_run_alignment(widget::LayoutAlignment::center)
        .add(a)
        .add(b)
        .add(c);

    (void)wrap->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(100.0F, 60.0F))
    );
    wrap->layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 100.0F, 60.0F));

    REQUIRE(a->position().get_x() == Catch::Approx(31.0F));
    REQUIRE(a->position().get_y() == Catch::Approx(0.0F));
    REQUIRE(b->position().get_x() == Catch::Approx(21.0F));
    REQUIRE(b->position().get_y() == Catch::Approx(40.0F));
    REQUIRE(c->position().get_x() == Catch::Approx(61.0F));
    REQUIRE(c->position().get_y() == Catch::Approx(15.0F));
}

TEST_CASE("text align offset is a pure function of box slack", "[widget][text][align]") {
    using text::text_align_offset;
    using theme::TextAlign;

    REQUIRE(text_align_offset(TextAlign::start, 100.0F, 40.0F) == Catch::Approx(0.0F));
    REQUIRE(text_align_offset(TextAlign::center, 100.0F, 40.0F) == Catch::Approx(30.0F));
    REQUIRE(text_align_offset(TextAlign::end, 100.0F, 40.0F) == Catch::Approx(60.0F));

    // 收缩包裹（盒子宽度 == 文本宽度）：三种取值结果完全一致。这不是缺陷，是对齐的
    // 定义域 —— 没有富余空间就没有可对齐的余地。
    for (const auto align: {TextAlign::start, TextAlign::center, TextAlign::end}) {
        REQUIRE(text_align_offset(align, 40.0F, 40.0F) == Catch::Approx(0.0F));
    }
    // 盒子比行还窄时宁可贴左：负偏移会把行首推出盒子、直接裁掉开头的字。
    REQUIRE(text_align_offset(TextAlign::end, 20.0F, 40.0F) == Catch::Approx(0.0F));
}

TEST_CASE("TextStyle comparison notices an align change", "[widget][text][align]") {
    // 这条守的是"把 20 份比较函数收敛成一份"这笔投资：比较里漏掉 align，set_align()
    // 之后的重设样式就会被判成"没变化"而跳过 —— 又回到静默失效。
    text::TextStyle a;
    text::TextStyle b;
    REQUIRE(a.approx_equals(b));

    b.align = theme::TextAlign::center;
    REQUIRE_FALSE(a.approx_equals(b));

    b.align = a.align;
    REQUIRE(a.approx_equals(b));
    // 其余字段仍按容差比较，不受影响。
    b.font_size = a.font_size + foundation::nan_epsilon * 0.5F;
    REQUIRE(a.approx_equals(b));
}

TEST_CASE("Text draws each line at its aligned origin", "[widget][text][align][render]") {
    FixedTextLayoutBackend backend;
    RecordingDevice dev;
    render::DrawContext context(dev);
    widget::primitives::Text text("abcdef", backend);
    text.set_style(
        text::TextStyle {
            .font_size = 12.0F,
            .overflow = theme::TextOverflow::clip,
            .max_lines = 1,
        }
    );
    // 固定后端给出 42x18 的一行。
    const auto measured = text.measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(measured.get_width() == Catch::Approx(42.0F));

    // 盒子 100 宽：三种对齐的起点分别是 0 / 29 / 58。
    const auto box = foundation::NanRect::from_xywh(0.0F, 0.0F, 100.0F, 18.0F);

    text.set_align(theme::TextAlign::center);
    text.draw_in(context, box);
    REQUIRE(dev.texts.size() == 1);
    REQUIRE(dev.texts[0].position.get_x() == Catch::Approx(29.0F));

    text.set_align(theme::TextAlign::end);
    text.draw_in(context, box);
    REQUIRE(dev.texts.size() == 2);
    REQUIRE(dev.texts[1].position.get_x() == Catch::Approx(58.0F));

    text.set_align(theme::TextAlign::start);
    text.draw_in(context, box);
    REQUIRE(dev.texts[2].position.get_x() == Catch::Approx(0.0F));

    // 对齐只影响绘制：测量结果不变（否则布局会跟着抖）。
    REQUIRE(
        text.measure_layout(foundation::NanLayoutConstraints::loose()).get_width()
        == Catch::Approx(42.0F)
    );
    REQUIRE(text.align() == theme::TextAlign::start);

    // draw_at() 没有盒子，因此不对齐 —— 用文本自身的测量尺寸当盒子。
    text.set_align(theme::TextAlign::center);
    text.draw_at(context, foundation::NanPoint(5.0F, 0.0F));
    REQUIRE(dev.texts[3].position.get_x() == Catch::Approx(5.0F));
}

TEST_CASE(
    "a stretched Text honors its assigned box for alignment",
    "[widget][text][align][layout]"
) {
    // 布局中的 Text：on_draw 用被指派的矩形，所以被拉伸到容器宽度后对齐自动生效，
    // 调用方不需要再算居中偏移。
    FixedTextLayoutBackend backend;
    RecordingDevice dev;
    render::DrawContext context(dev);
    widget::primitives::Text text("abcdef", backend);
    text.set_align(theme::TextAlign::center);
    const auto natural = text.measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(natural.get_width() == Catch::Approx(42.0F));

    // 指派一个比文本宽得多的矩形。
    text.layout_to(foundation::NanRect::from_xywh(0.0F, 0.0F, 200.0F, 18.0F));
    REQUIRE(text.width() == Catch::Approx(200.0F));

    const auto world =
        render::world_bounds_from_local(context.world_transform(), text.local_rect());
    text.draw_in(context, world);
    REQUIRE(dev.texts.size() == 1);
    REQUIRE(dev.texts[0].position.get_x() == Catch::Approx((200.0F - 42.0F) * 0.5F));
}

TEST_CASE("Text memoizes layout for identical inputs", "[widget][text][cache]") {
    // 容器每加一个子项就 relayout() 一次，整棵子树被反复测量：showcase 的 Label 页在
    // 构建期产生约 1.4 万次测量。Text 因此按**完整排版输入**记忆化 —— 命中意味着输入逐
    // 字段相同，结果必然相同，所以不存在「忘了失效」这类静默错误（颜色不进键，它不影响
    // 排版）。见 docs/engineering/text_shaping_cost.md §5.1。
    FixedTextLayoutBackend backend;
    auto text = std::make_shared<widget::primitives::Text>("source", backend);

    (void)text->measure_layout(foundation::NanLayoutConstraints::loose());
    const auto after_first = backend.calls;
    REQUIRE(after_first >= 1);

    // 同样的输入再来一次：不再调后端。
    (void)text->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(backend.calls == after_first);
    REQUIRE(text->metrics_cache_hits() >= 1);
    REQUIRE(text->width() == Catch::Approx(42.0F));

    // 换约束：是不相同的输入，必须重新测量；再来一次又命中。
    (void)text->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(10.0F, 10.0F))
    );
    const auto after_tight = backend.calls;
    REQUIRE(after_tight > after_first);
    (void)text->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(10.0F, 10.0F))
    );
    REQUIRE(backend.calls == after_tight);

    // 文本变了：重新测量。
    text->set_text("different source");
    (void)text->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(backend.calls > after_tight);
    REQUIRE(
        text->layout_result().lines.front().text_length == std::string("different source").size()
    );

    // 样式变了：重新测量（字号影响排版）。
    const auto after_text = backend.calls;
    text->set_font_size(24.0F);
    (void)text->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(backend.calls > after_text);

    // 换后端必须清缓存：后端不在键里，否则会复用上一个后端的结果。
    FixedTextLayoutBackend other;
    text->set_text_pipeline(text::TextPipeline {.backend = &other});
    (void)text->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(other.calls >= 1);
    const auto after_switch = other.calls;
    (void)text->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(other.calls == after_switch);
}

TEST_CASE(
    "Text reuses cached shaping across min/height changes, wider unwrapped widths and backend switches",
    "[widget][text][cache]"
) {
    FixedTextLayoutBackend backend;
    auto text = std::make_shared<widget::primitives::Text>("short", backend);

    (void)text->measure_layout(
        foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 300.0F}
    );
    const int calls_after_initial = backend.calls;
    REQUIRE(calls_after_initial >= 1);

    // Changing only min_width / min_height / max_height reuses the cached shaping result.
    (void)text->measure_layout(
        foundation::NanLayoutConstraints::tight(foundation::NanSize(300.0F, 40.0F))
    );
    CHECK(backend.calls == calls_after_initial);
    CHECK(text->width() == Catch::Approx(300.0F));
    CHECK(text->height() == Catch::Approx(40.0F));

    // Varying max_width while the unwrapped text (42 DIP) still fits reuses cached shaping.
    for (const float w: {299.0F, 240.0F, 180.0F, 100.0F, 50.0F}) {
        (void)text->measure_layout(
            foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = w}
        );
        CHECK(text->width() == Catch::Approx(42.0F));
    }
    CHECK(backend.calls == calls_after_initial);

    // Narrowing max_width below natural width + 1 DIP must re-shape.
    (void)text->measure_layout(
        foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 30.0F}
    );
    CHECK(backend.calls == calls_after_initial + 1);

    // set_layout_backend and apply_default_text_pipeline must invalidate stale backend cache.
    FixedTextLayoutBackend second_backend;
    text->set_layout_backend(second_backend);
    const int second_calls = second_backend.calls;
    REQUIRE(second_calls >= 1);
    (void)text->measure_layout(
        foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 300.0F}
    );
    CHECK(second_backend.calls >= second_calls);
}

TEST_CASE(
    "Text reuses cached wrapped layouts across certified width intervals during resize",
    "[widget][text][cache][wrap]"
) {
    // 10px per ASCII byte word-wrap backend certifying exact [wrap_width_floor, wrap_width_ceiling).
    struct WordWrapIntervalBackend final: public text::ITextLayoutBackend {
        bool certify_intervals = true;
        mutable int calls = 0;

        [[nodiscard]] auto layout(text::TextLayoutInput input) const
            -> text::TextLayoutResult override {
            ++calls;
            constexpr float kCharWidth = 10.0F;
            constexpr float kLineHeight = 20.0F;
            const float limit = std::isfinite(input.constraints.max_width)
                ? input.constraints.max_width
                : std::numeric_limits<float>::infinity();

            text::TextLayoutResult out;
            float floor_w = 0.0F;
            float ceiling_w = std::numeric_limits<float>::infinity();
            float max_line_w = 0.0F;

            std::size_t cursor = 0;
            while (cursor < input.text.size()) {
                while (cursor < input.text.size() && input.text[cursor] == ' ') {
                    ++cursor;
                }
                if (cursor >= input.text.size()) {
                    break;
                }
                std::size_t line_end = cursor;
                while (line_end < input.text.size() && input.text[line_end] != ' ') {
                    ++line_end;
                }
                while (line_end < input.text.size()) {
                    std::size_t next_start = line_end;
                    while (next_start < input.text.size() && input.text[next_start] == ' ') {
                        ++next_start;
                    }
                    if (next_start >= input.text.size()) {
                        break;
                    }
                    std::size_t next_end = next_start;
                    while (next_end < input.text.size() && input.text[next_end] != ' ') {
                        ++next_end;
                    }
                    const float candidate_w = static_cast<float>(next_end - cursor) * kCharWidth;
                    if (candidate_w <= limit) {
                        line_end = next_end;
                    }
                    else {
                        ceiling_w = std::min(ceiling_w, candidate_w);
                        break;
                    }
                }
                const float line_w = static_cast<float>(line_end - cursor) * kCharWidth;
                floor_w = std::max(floor_w, line_w);
                max_line_w = std::max(max_line_w, line_w);
                out.lines.push_back(
                    text::TextLayoutLine {
                        .text_offset = cursor,
                        .text_length = line_end - cursor,
                        .visible_text = std::string(input.text.substr(cursor, line_end - cursor)),
                        .size = foundation::NanSize(line_w, kLineHeight),
                        .baseline = 16.0F,
                    }
                );
                cursor = line_end;
            }

            out.size =
                foundation::NanSize(max_line_w, static_cast<float>(out.lines.size()) * kLineHeight);
            if (certify_intervals && std::isfinite(limit)) {
                out.wrap_width_floor = floor_w;
                out.wrap_width_ceiling = ceiling_w;
            }
            return out;
        }
    };

    WordWrapIntervalBackend backend;
    const std::string paragraph = "alpha beta gamma delta epsilon";
    widget::primitives::Text text_node(paragraph, backend);
    text_node.set_style(
        text::TextStyle {
            .font_size = 16.0F,
            .wrap = theme::TextWrap::wrap,
            .overflow = theme::TextOverflow::clip,
            .max_lines = 8,
        }
    );
    const int baseline_calls = backend.calls;

    WordWrapIntervalBackend reference_backend;
    // Sweep 1px resize steps across 220..120 (101 steps): certified intervals cover multiple word
    // break regimes while only re-shaping when max_width actually crosses a break threshold.
    for (int w = 220; w >= 120; --w) {
        const auto constraints = foundation::NanLayoutConstraints {
            .min_width = static_cast<float>(w),
            .max_width = static_cast<float>(w),
        };
        (void)text_node.measure_layout(constraints);
        const auto uncached = reference_backend.layout(
            text::TextLayoutInput {
                .text = paragraph,
                .style = text_node.style(),
                .constraints = constraints,
            }
        );
        CHECK(text_node.width() == Catch::Approx(static_cast<float>(w)));
        CHECK(text_node.height() == Catch::Approx(uncached.size.get_height()));
        REQUIRE(text_node.layout_result().lines.size() == uncached.lines.size());
        for (std::size_t i = 0; i < uncached.lines.size(); ++i) {
            CHECK(
                text_node.layout_result().lines[i].visible_text == uncached.lines[i].visible_text
            );
        }
    }
    CHECK(backend.calls - baseline_calls <= 5);

    // Without an interval certificate (default [0, 0)), Text must conservatively re-measure on
    // distinct wrapped widths rather than returning stale line breaks.
    WordWrapIntervalBackend uncertified_backend;
    uncertified_backend.certify_intervals = false;
    widget::primitives::Text uncertified(paragraph, uncertified_backend);
    uncertified.set_style(text_node.style());
    const int uncertified_base = uncertified_backend.calls;
    (void)uncertified.measure_layout(
        foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 180.0F}
    );
    (void)uncertified.measure_layout(
        foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 179.0F}
    );
    CHECK(uncertified_backend.calls == uncertified_base + 2);
}

TEST_CASE("Text keeps a large layout correct while caching", "[widget][text][cache]") {
    // 大结果只留一条（字节预算）：无论命中与否，尺寸都必须与后端报告的一致。
    FixedTextLayoutBackend backend;
    std::string source(9000, 'x');
    auto text = std::make_shared<widget::primitives::Text>(source, backend);

    for (int round = 0; round < 3; ++round) {
        (void)text->measure_layout(foundation::NanLayoutConstraints::loose());
        REQUIRE(text->width() == Catch::Approx(42.0F));
        REQUIRE(text->height() == Catch::Approx(18.0F));
        (void)text->measure_layout(
            foundation::NanLayoutConstraints::tight(foundation::NanSize(20.0F, 20.0F))
        );
        REQUIRE(text->width() == Catch::Approx(20.0F));
        REQUIRE(text->height() == Catch::Approx(20.0F));
    }
}

TEST_CASE("Text aligns and clips its screen-space box exactly once", "[widget][text-box][scale]") {
    const auto scale = GENERATE(1.0F, 1.5F, 2.0F);
    const auto dpi = GENERATE(1.0F, 2.0F);
    FixedTextLayoutBackend backend;
    RecordingDevice device;
    render::DrawContext ctx(
        device,
        foundation::NanTransform2D::from_scale(scale),
        {.logical_to_screen = scale, .screen_to_physical = dpi}
    );
    widget::primitives::Text value("fixed", backend);
    value.set_overflow(theme::TextOverflow::clip);
    value.set_align(theme::TextAlign::center);
    value.set_vertical_align(theme::TextVerticalAlign::center);
    value.draw_in(ctx, foundation::NanRect::from_xywh(50, 70, 100 * scale, 60 * scale));
    REQUIRE(device.texts.size() == 1);
    CHECK(device.texts[0].position.get_x() == Catch::Approx(50 + 29 * scale));
    CHECK(device.texts[0].position.get_y() == Catch::Approx(70 + 21 * scale));
    REQUIRE(device.clips.size() == 1);
    CHECK(device.clips[0].get_left() == 50);
    CHECK(device.clips[0].get_top() == 70);
    CHECK(device.clips[0].get_width() == Catch::Approx(102 * scale));
    CHECK(device.clips[0].get_height() == Catch::Approx(60 * scale));
    CHECK(device.clip_clears == 1);
    // An unboxed primitive keeps its specified origin at any viewport/DPI scale.
    value.set_align(theme::TextAlign::end);
    value.set_vertical_align(theme::TextVerticalAlign::bottom);
    value.draw_at(ctx, foundation::NanPoint(5, 7));
    REQUIRE(device.texts.size() == 2);
    CHECK(device.texts.back().position.get_x() == Catch::Approx(5));
    CHECK(device.texts.back().position.get_y() == Catch::Approx(7));
}

TEST_CASE(
    "Text aligns a multiline block without changing line geometry",
    "[widget][text-box][multiline]"
) {
    RecordingDevice device;
    render::DrawContext ctx(device);
    widget::primitives::Text value("ab\ncd");
    value.set_style(
        {.font_size = 10,
         .wrap = theme::TextWrap::wrap,
         .overflow = theme::TextOverflow::clip,
         .max_lines = 3}
    );
    (void)value.measure_layout(foundation::NanLayoutConstraints {.max_width = 100});
    REQUIRE(value.layout_result().lines.size() == 2);
    REQUIRE(value.measured_text_height() == Catch::Approx(24));
    const auto baseline = value.layout_result().lines.front().baseline;
    const auto caret = value.layout_result().lines.back().caret_for_source(5);
    for (const auto& [align, y]:
         {std::pair {theme::TextVerticalAlign::top, 0.0F},
          std::pair {theme::TextVerticalAlign::center, 18.0F},
          std::pair {theme::TextVerticalAlign::bottom, 36.0F}})
    {
        value.set_vertical_align(align);
        device.texts.clear();
        value.draw_in(ctx, foundation::NanRect::from_xywh(10, 20, 100, 60));
        REQUIRE(device.texts.size() == 2);
        CHECK(device.texts[0].position.get_y() == Catch::Approx(20 + y));
        CHECK(device.texts[1].position.get_y() == Catch::Approx(32 + y));
        CHECK(value.layout_result().lines.front().baseline == baseline);
        CHECK(value.layout_result().lines.back().caret_for_source(5).x == caret.x);
        CHECK(value.measured_text_height() == Catch::Approx(24));
        device.texts.clear();
        value.draw_in(ctx, foundation::NanRect::from_xywh(10, 20, 100, 10));
        CHECK(device.texts[0].position.get_y() == Catch::Approx(20));
    }
}

TEST_CASE(
    "Label alignment changes only paint and preserves measured state",
    "[widget][text-box][cache]"
) {
    reactive::Graph graph;
    FixedTextLayoutBackend backend;
    auto label = widget::Label::create(graph, "label");
    label->set_layout_backend(backend);
    scene::NanSceneTree tree;
    tree.set_root(label);
    REQUIRE(tree.layout_root(foundation::NanSize(200, 80)) == 1);
    const auto calls = backend.calls;
    const auto natural = label->layout_result().size;
    label->clear_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::semantics);
    label->set_vertical_align(theme::TextVerticalAlign::center);
    label->set_align(theme::TextAlign::end);
    CHECK(label->is_dirty(scene::DirtyFlags::paint));
    CHECK_FALSE(label->layout_dirty());
    CHECK_FALSE(label->is_dirty(scene::DirtyFlags::semantics));
    CHECK(tree.layout_root(foundation::NanSize(200, 80)) == 0);
    RecordingDevice device;
    tree.draw(device);
    REQUIRE(device.texts.size() == 1);
    CHECK(device.texts[0].position.get_y() == Catch::Approx(31));
    CHECK(device.texts[0].position.get_x() == Catch::Approx(158));
    CHECK(label->layout_result().size == natural);
    CHECK(backend.calls == calls);
    label->clear_dirty(scene::DirtyFlags::paint);
    label->set_vertical_align(theme::TextVerticalAlign::center);
    label->set_align(theme::TextAlign::end);
    CHECK_FALSE(label->is_dirty(scene::DirtyFlags::paint));
}

TEST_CASE(
    "Paint-only style replacement and remeasurement reuse shaped metrics",
    "[widget][text-box][cache]"
) {
    FixedTextLayoutBackend backend;
    auto value = std::make_shared<widget::primitives::Text>("text", backend);
    scene::NanSceneTree tree;
    tree.set_root(value);
    const auto size = foundation::NanSize(200, 80);
    (void)tree.layout_root(size);
    const auto calls = backend.calls;
    auto style = value->style();
    style.align = theme::TextAlign::end;
    style.vertical_align = theme::TextVerticalAlign::bottom;
    style.color =
        foundation::NanColor::from(foundation::NanHexRgb {.red = 10, .green = 20, .blue = 30});
    value->set_style(style);
    CHECK_FALSE(value->layout_dirty());
    CHECK(tree.layout_root(size) == 0);
    CHECK(backend.calls == calls);
    (void)value->measure_layout(foundation::NanLayoutConstraints::tight(size));
    CHECK(backend.calls == calls);
    value->set_align(theme::TextAlign::center);
    value->set_vertical_align(theme::TextVerticalAlign::center);
    (void)value->measure_layout(foundation::NanLayoutConstraints::tight(size));
    CHECK(backend.calls == calls);
    auto changed = value->style();
    changed.font_size += 2;
    value->set_style(changed);
    CHECK(value->layout_dirty());
    CHECK(backend.calls > calls);
}

TEST_CASE("TextStyle comparison detects vertical alignment", "[widget][text-box][style]") {
    text::TextStyle top;
    auto centered = top;
    centered.vertical_align = theme::TextVerticalAlign::center;
    CHECK_FALSE(top.approx_equals(centered));
    CHECK(centered.approx_equals(centered));
}

TEST_CASE(
    "Text layout renderers receive the vertically aligned block origin",
    "[widget][text-box][renderer]"
) {
    class Renderer final: public text::ITextLayoutRenderer {
    public:
        foundation::NanPoint position;
        float line_origin = 0;
        float baseline = 0;
        void draw(
            const text::TextLayoutResult& layout,
            render::DrawContext&,
            foundation::NanPoint at,
            foundation::NanColor
        ) override {
            position = at;
            line_origin = layout.lines.front().origin_x;
            baseline = layout.lines.front().baseline;
        }
    } renderer;
    FixedTextLayoutBackend backend;
    RecordingDevice device;
    const float scale = 2;
    render::DrawContext ctx(
        device,
        foundation::NanTransform2D::from_scale(scale),
        {.logical_to_screen = scale, .screen_to_physical = 2}
    );
    widget::primitives::Text value("text", backend);
    value.set_layout_renderer(&renderer);
    value.set_align(theme::TextAlign::end);
    value.set_vertical_align(theme::TextVerticalAlign::bottom);
    value.draw_in(ctx, foundation::NanRect::from_xywh(30, 40, 200, 120));
    CHECK(renderer.position.get_x() == Catch::Approx(30));
    CHECK(renderer.position.get_y() == Catch::Approx(124));
    CHECK(renderer.line_origin == Catch::Approx(58));
    CHECK(renderer.baseline == Catch::Approx(12));
    CHECK(device.texts.empty());
}

TEST_CASE(
    "Label wrapping preserves natural height through Card and ScrollView resize",
    "[widget][text-box][natural-height]"
) {
    reactive::Graph graph;
    auto label = widget::Label::create(
        graph,
        "Natural text height follows the available width. 中文 and 日本語 wrap with the same "
        "constraints as the surrounding card, without a fixed label height."
    );
    label->set_font_size(10);
    label->set_wrap(theme::TextWrap::wrap);
    label->set_overflow(theme::TextOverflow::clip);
    label->set_max_lines(100);
    auto column = widget::Column::create();
    column->set_cross_alignment(widget::LayoutAlignment::stretch).add(label);
    auto card = widget::Card::create();
    card->set_child(column);
    auto scroll = widget::ScrollView::create();
    scroll->set_child(card);
    scene::NanSceneTree tree;
    tree.set_root(scroll);
    std::size_t wide_lines = 0;
    float wide_height = 0;
    for (const auto width: {360.0F, 140.0F, 360.0F}) {
        const foundation::NanSize viewport(width, 40);
        (void)tree.layout_root(viewport);
        REQUIRE(tree.layout_root(viewport) == 0);
        const auto lines = label->layout_result().lines.size();
        CHECK(label->height() == Catch::Approx(label->measured_text_height()));
        CHECK(column->height() == Catch::Approx(label->height()));
        CHECK(scroll->content_size().get_height() == Catch::Approx(card->height()));
        CHECK(
            scroll->maximum_scroll_offset().get_y()
            == Catch::Approx(std::max(0.0F, card->height() - 40))
        );
        if (wide_lines == 0) {
            wide_lines = lines;
            wide_height = label->height();
        }
        else if (width == 140) {
            CHECK(lines > wide_lines);
            CHECK(label->height() > wide_height);
        }
        else {
            CHECK(lines == wide_lines);
            CHECK(label->height() == Catch::Approx(wide_height));
        }
        label->set_vertical_align(theme::TextVerticalAlign::bottom);
        CHECK(tree.layout_root(viewport) == 0);
    }
}

TEST_CASE(
    "Unboxed multiline Text keeps short lines at the requested origin",
    "[widget][text-box][draw-at]"
) {
    const float scale = GENERATE(1.0F, 2.0F);
    RecordingDevice device;
    render::DrawContext ctx(
        device,
        foundation::NanTransform2D::from_scale(scale),
        {.logical_to_screen = scale}
    );
    widget::primitives::Text value("abcd\nx");
    value.set_style(
        {.font_size = 10,
         .wrap = theme::TextWrap::wrap,
         .overflow = theme::TextOverflow::clip,
         .max_lines = 3}
    );
    value.set_align(theme::TextAlign::end);
    value.set_vertical_align(theme::TextVerticalAlign::bottom);
    value.draw_at(ctx, foundation::NanPoint(10, 20));
    REQUIRE(device.texts.size() == 2);
    CHECK(device.texts[0].position.get_x() == Catch::Approx(10));
    CHECK(device.texts[1].position.get_x() == Catch::Approx(10));
    CHECK(device.texts[1].position.get_y() == Catch::Approx(20 + 12 * scale));
}
// The deterministic backend constrains layout.size to the assigned height.
// Vertical placement must use natural line heights rather than layout.size.
TEST_CASE("a tightly assigned Label centers its natural line height", "[widget][text-box][tight]") {
    reactive::Graph graph;
    auto label = widget::Label::create(graph, "Natural line");
    label->set_font_size(10);
    label->set_vertical_align(theme::TextVerticalAlign::center);
    scene::NanSceneTree tree;
    tree.set_root(label);
    REQUIRE(tree.layout_root(foundation::NanSize(200, 80)) == 1);
    REQUIRE(label->measured_text_height() == Catch::Approx(12));
    RecordingDevice device;
    tree.draw(device);
    REQUIRE(device.texts.size() == 1);
    CHECK(device.texts[0].position.get_y() == Catch::Approx(34));
}

TEST_CASE(
    "Label text binding uses one writer across setter and property",
    "[widget][label][author-contract]"
) {
    reactive::Graph graph;
    reactive::Signal<std::string> first(graph, "first"), second(graph, "second");
    auto label = widget::Label::create(graph);
    label->bind_text(first);
    REQUIRE(label->text() == "first"); // no mounting prerequisite
    REQUIRE(label->text_is_bound());
    label->set_text("first");
    REQUIRE_FALSE(label->text_is_bound());
    first.set("ignored");
    REQUIRE(label->text() == "first");
    label->bind_text(second);
    REQUIRE(label->text() == "second");
    REQUIRE_FALSE(label->text_property().set("second"));
    second.set("ignored property");
    REQUIRE(label->text() == "second");
    label->bind_text(first);
    label->unbind_text();
    first.set("ignored explicit");
    REQUIRE(label->text() == "ignored");
    label->bind_text(second);
    scene::NanSceneTree tree;
    tree.set_root(label);
    tree.set_root(nullptr);
    REQUIRE_FALSE(label->text_is_bound());
    second.set("after detach");
    tree.set_root(label);
    REQUIRE(label->text() == "ignored property");
    REQUIRE_FALSE(label->text_is_bound());
}

TEST_CASE(
    "Label layout queries follow current finite-width layout",
    "[widget][label][author-contract]"
) {
    reactive::Graph graph;
    auto label = widget::Label::create(graph, "one two three four five 中文 日本語");
    label->set_wrap(theme::TextWrap::wrap);
    label->set_overflow(theme::TextOverflow::clip);
    label->set_font_size(10);
    label->set_max_lines(20);
    (void)label->measure_layout(foundation::NanLayoutConstraints {.max_width = 70});
    REQUIRE(label->line_count() > 1);
    REQUIRE(label->line_count() == label->layout_result().lines.size());
    REQUIRE_FALSE(label->overflowed());
    label->set_max_lines(1);
    (void)label->measure_layout(foundation::NanLayoutConstraints {.max_width = 70});
    REQUIRE(label->line_count() == 1);
    REQUIRE(label->overflowed());
    label->set_text("short");
    REQUIRE(label->line_count() == 1);
    REQUIRE_FALSE(label->overflowed());
}

TEST_CASE(
    "Label font authoring invalidates injected layout without a font service",
    "[widget][label][author-contract][font-input]"
) {
    reactive::Graph graph;
    FixedTextLayoutBackend backend;
    auto label = widget::Label::create(graph, "font input");
    label->set_layout_backend(backend);
    (void)label->measure_layout(foundation::NanLayoutConstraints::loose());
    label->clear_layout_dirty();
    const auto calls = backend.calls;
    label->set_font_weight(700);
    REQUIRE(label->layout_dirty());
    REQUIRE(backend.calls > calls);
    const auto after = backend.calls;
    label->clear_layout_dirty();
    label->set_font_weight(700);
    REQUIRE_FALSE(label->layout_dirty());
    REQUIRE(backend.calls == after);
}

TEST_CASE(
    "Text context font changes invalidate an explicit layout backend",
    "[widget][label][author-contract][font-input]"
) {
    FixedTextLayoutBackend backend;
    auto value = std::make_shared<widget::primitives::Text>("context", backend);
    theme::ResolvedStyleContext context;
    context.font_size = value->font_size();
    context.text_color = value->color();
    context.font = value->font();
    value->on_style_context_changed(context);
    value->clear_layout_dirty();
    const auto calls = backend.calls;
    context.font.weight = 700;
    value->on_style_context_changed(context);
    REQUIRE(value->layout_dirty());
    REQUIRE(backend.calls > calls);
    REQUIRE(value->font().weight == 700);
}

TEST_CASE(
    "text style bridge applies resolved role line height and weight",
    "[widget][typography][role-metrics]"
) {
    theme::ResolvedStyleContext context;
    theme::ResolvedTypeStyle type;
    type.font_size = 18.0F;
    type.line_height = 1.5F;
    type.font_weight = 700;
    type.font_slant = theme::FontSlant::italic;

    theme::FontRequest fallback;
    fallback.weight = 400;
    const auto style = widget::internal::make_text_style(context, type, fallback);
    REQUIRE(style.font_size == Catch::Approx(18.0F));
    REQUIRE(style.line_height == Catch::Approx(1.5F));
    REQUIRE(style.font.weight == 700);
    REQUIRE(style.font.slant == theme::FontSlant::italic);

    // An explicit style-context font stays authoritative for weight/slant.
    context.font_from_context = true;
    context.font.weight = 300;
    context.font.slant = theme::FontSlant::normal;
    const auto explicit_style = widget::internal::make_text_style(context, type, fallback);
    REQUIRE(explicit_style.font.weight == 300);
    REQUIRE(explicit_style.font.slant == theme::FontSlant::normal);
    REQUIRE(explicit_style.line_height == Catch::Approx(1.5F));
}

TEST_CASE("Label typography role supplies semantic type metrics", "[widget][label][typography]") {
    reactive::Graph graph;
    auto label = widget::Label::create(graph, "heading");
    REQUIRE_FALSE(label->typography_role().has_value());

    label->set_typography_role(theme::TypographyRole::display);
    REQUIRE(label->typography_role() == theme::TypographyRole::display);
    REQUIRE(label->font_size() == Catch::Approx(36.0F));
    REQUIRE(label->line_height() == Catch::Approx(1.25F));
    REQUIRE(label->font().weight == 600);

    label->set_typography_role(theme::TypographyRole::body);
    REQUIRE(label->font_size() == Catch::Approx(16.0F));
    REQUIRE(label->line_height() == Catch::Approx(1.5F));
    REQUIRE(label->font().weight == 400);

    // Explicit size/leading overrides win over the role's corresponding field.
    label->set_text_size(theme::TextSize::sm);
    REQUIRE(label->font_size() == Catch::Approx(14.0F));
    label->set_font_size(21.0F);
    REQUIRE(label->font_size() == Catch::Approx(21.0F));
    label->set_leading(theme::Leading::loose);
    REQUIRE(label->line_height() == Catch::Approx(2.0F));
    label->set_line_height(1.8F);
    REQUIRE(label->line_height() == Catch::Approx(1.8F));

    // An explicit font weight is not overwritten by later role changes.
    label->set_typography_role(theme::TypographyRole::heading);
    REQUIRE(label->font().weight == 600);
    label->set_font_weight(300);
    REQUIRE(label->font().weight == 300);
    label->set_typography_role(theme::TypographyRole::display);
    REQUIRE(label->font().weight == 300);
}

TEST_CASE("Label typography role follows a custom theme scale", "[widget][label][typography]") {
    reactive::Graph graph;
    auto custom = theme::default_theme();
    custom.tokens.typography.scale.root_base = 20.0F;
    custom.tokens.typography.scale.leading[theme::leading_index(theme::Leading::normal)] = 1.6F;

    auto label = widget::Label::create(graph, "body", custom);
    label->set_typography_role(theme::TypographyRole::display);
    REQUIRE(label->font_size() == Catch::Approx(45.0F)); // 20 * 2.25
    label->set_typography_role(theme::TypographyRole::body);
    REQUIRE(label->font_size() == Catch::Approx(20.0F)); // 20 * 1.0
    REQUIRE(label->line_height() == Catch::Approx(1.6F)); // theme leading override
}

TEST_CASE(
    "Label typography role uses the theme-overridden role table",
    "[widget][label][typography]"
) {
    reactive::Graph graph;
    auto custom = theme::default_theme();
    auto& scale = custom.tokens.typography.scale;
    scale.roles[theme::typography_role_index(theme::TypographyRole::heading)] =
        theme::TypographyRoleStyle {
            .size = theme::TextSize::xl_5,
            .leading = theme::Leading::loose,
            .font_weight = 700,
    };

    auto label = widget::Label::create(graph, "heading", custom);
    label->set_typography_role(theme::TypographyRole::heading);
    REQUIRE(label->font_size() == Catch::Approx(48.0F));
    REQUIRE(label->line_height() == Catch::Approx(2.0F));
    REQUIRE(label->font().weight == 700);

    // The default role table is still the canonical one.
    auto baseline = widget::Label::create(graph, "heading");
    baseline->set_typography_role(theme::TypographyRole::heading);
    REQUIRE(baseline->font_size() == Catch::Approx(24.0F));
    REQUIRE(baseline->line_height() == Catch::Approx(1.375F));
}

TEST_CASE(
    "default Button label consumes the semantic role metrics",
    "[widget][button][typography][role-metrics]"
) {
    auto button = widget::Button::create("button");
    const auto& style = button->text_node().style();
    REQUIRE(style.line_height == Catch::Approx(1.25F));
    REQUIRE(style.font.weight == 500);
    REQUIRE(style.font.slant == theme::FontSlant::normal);

    // An explicit component font weight stays authoritative over the role weight.
    auto explicit_button = widget::Button::create("button");
    explicit_button->set_font_weight(700);
    (void)explicit_button->measure_layout(foundation::NanLayoutConstraints::loose());
    REQUIRE(explicit_button->text_node().style().font.weight == 700);
}

TEST_CASE(
    "default TextField value and placeholder consume the semantic role metrics",
    "[widget][text-field][typography][role-metrics]"
) {
    widget::TextField field("value", "placeholder");
    REQUIRE(field.editable_text().text_node().style().line_height == Catch::Approx(1.25F));
    REQUIRE(field.placeholder_text().style().line_height == Catch::Approx(1.25F));
    REQUIRE(field.placeholder_text().style().font.weight == 500);
    REQUIRE(field.placeholder_text().style().font_size == Catch::Approx(14.0F));
}

TEST_CASE(
    "Sub-field font overrides and clear_font_family keep orthogonal inheritance and role metrics",
    "[widget][label][override-reset]"
) {
    reactive::Graph graph;
    theme_test::Manager manager;
    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);

    auto root = std::make_shared<scene::NanControl>();
    auto label = widget::Label::create(graph, "orthogonal");
    root->add_child(label);
    tree.set_root(root);

    // 1. Overriding only font family or slant must NOT block TypographyRole font weight.
    label->set_font_family(resource::ResourceKey("fonts/mono"));
    label->set_font_slant(theme::FontSlant::italic);
    label->set_typography_role(theme::TypographyRole::heading);
    CHECK(label->font().family == resource::ResourceKey("fonts/mono"));
    CHECK(label->font().slant == theme::FontSlant::italic);
    CHECK(label->font().weight == 600);

    // 2. clear_font_family() must restore inherited StyleContext family instead of locking it out.
    theme::StyleContext context;
    theme::FontRequest inherited_font;
    inherited_font.family = resource::ResourceKey("fonts/context-sans");
    inherited_font.weight = 500;
    context.font = theme::StyleValue<theme::FontRequest>::explicit_value(inherited_font);
    root->set_style_context(context);

    CHECK(label->font().family == resource::ResourceKey("fonts/mono"));
    label->clear_font_family();
    CHECK(label->font().family == resource::ResourceKey("fonts/context-sans"));
    CHECK(label->font().weight == 500);
    CHECK(label->font().slant == theme::FontSlant::italic);

    // 3. Label::set_text_size() immediately reconciles to backend default leading (0.0F) both
    // detached and in-tree, and clear_text_size() restores body normal leading (1.5F).
    root->clear_style_context();
    auto scaled_label = widget::Label::create(graph, "scaled");
    scaled_label->set_text_size(theme::TextSize::xl_2);
    CHECK(scaled_label->line_height() == Catch::Approx(0.0F));
    root->add_child(scaled_label);
    CHECK(scaled_label->line_height() == Catch::Approx(0.0F));

    auto next_theme = theme::default_theme();
    next_theme.tokens.typography.scale.root_base = 18.0F;
    manager.set_theme(next_theme);
    CHECK(scaled_label->font_size() == Catch::Approx(27.0F));
    CHECK(scaled_label->line_height() == Catch::Approx(0.0F));
    scaled_label->clear_text_size();
    CHECK(scaled_label->font_size() == Catch::Approx(18.0F));
    CHECK(scaled_label->line_height() == Catch::Approx(1.5F));
}

TEST_CASE(
    "Text apply_derived_style keeps fields non-explicit while honoring per-field overrides and resets",
    "[widget][text][override-reset]"
) {
    FixedTextLayoutBackend backend;
    auto root = std::make_shared<scene::NanControl>();
    auto value = std::make_shared<widget::primitives::Text>("derived", backend);
    root->add_child(value);
    scene::NanSceneTree tree;
    tree.set_root(root);

    text::TextStyle derived {
        .color = opaque_color(0.25F),
        .font_size = 18.0F,
        .line_height = 1.4F,
        .font =
            theme::FontRequest {
                .family = resource::ResourceKey("fonts/derived"),
                .weight = 500,
                .slant = theme::FontSlant::normal,
            },
        .wrap = theme::TextWrap::wrap,
        .overflow = theme::TextOverflow::clip,
        .max_lines = 4,
        .align = theme::TextAlign::center,
        .vertical_align = theme::TextVerticalAlign::center,
    };
    value->apply_derived_style(derived);
    REQUIRE(value->has_derived_style());
    REQUIRE_FALSE(value->has_color_override());
    REQUIRE_FALSE(value->has_font_size_override());
    REQUIRE_FALSE(value->has_line_height_override());
    REQUIRE_FALSE(value->has_font_override());
    CHECK(value->font_size() == Catch::Approx(18.0F));
    CHECK(value->line_height() == Catch::Approx(1.4F));
    CHECK(value->font().family == resource::ResourceKey("fonts/derived"));
    CHECK(value->font().weight == 500);
    CHECK(value->wrap() == theme::TextWrap::wrap);
    CHECK(value->overflow() == theme::TextOverflow::clip);
    CHECK(value->max_lines() == 4);
    CHECK(value->align() == theme::TextAlign::center);

    // StyleContext still overrides derived_style_ because derived_style_ is not explicit.
    theme::StyleContext context;
    context.font_size = theme::StyleValue<float>::explicit_value(22.0F);
    context.text_color =
        theme::StyleValue<foundation::NanColor>::explicit_value(opaque_color(0.6F));
    root->set_style_context(context);
    CHECK(value->font_size() == Catch::Approx(22.0F));
    CHECK(value->color().oklch().light == Catch::Approx(0.6F));

    // Instance per-field overrides beat both StyleContext and later apply_derived_style() calls.
    value->set_color(opaque_color(0.9F));
    value->set_font_size(26.0F);
    value->set_line_height(1.8F);
    value->set_font_weight(700);
    value->set_font_slant(theme::FontSlant::italic);
    REQUIRE(value->has_color_override());
    REQUIRE(value->has_font_size_override());
    REQUIRE(value->has_line_height_override());
    REQUIRE(value->has_font_override());
    REQUIRE_FALSE(value->has_font_family_override());
    REQUIRE(value->has_font_weight_override());
    REQUIRE(value->has_font_slant_override());

    derived.font_size = 15.0F;
    derived.line_height = 1.25F;
    derived.font.weight = 400;
    value->set_align(theme::TextAlign::end);
    value->set_max_lines(2);
    REQUIRE(value->has_align_override());
    REQUIRE(value->has_max_lines_override());
    value->apply_derived_style(derived);
    CHECK(value->color().oklch().light == Catch::Approx(0.9F));
    CHECK(value->font_size() == Catch::Approx(26.0F));
    CHECK(value->line_height() == Catch::Approx(1.8F));
    CHECK(value->font().weight == 700);
    CHECK(value->font().slant == theme::FontSlant::italic);
    CHECK(value->align() == theme::TextAlign::end); // explicit box override preserved
    CHECK(value->max_lines() == 2);

    value->clear_align();
    value->clear_max_lines();
    CHECK_FALSE(value->has_align_override());
    CHECK_FALSE(value->has_max_lines_override());
    CHECK(value->align() == theme::TextAlign::center); // derived_style_ restored
    CHECK(value->max_lines() == 4);

    // Clearing only color must be paint-only: zero reshape and zero layout invalidation.
    (void)tree.layout_root(foundation::NanSize(200, 80));
    const auto calls_before_color_clear = backend.calls;
    value->clear_color();
    CHECK_FALSE(value->has_color_override());
    CHECK(value->color().oklch().light == Catch::Approx(0.6F));
    CHECK_FALSE(value->layout_dirty());
    CHECK(backend.calls == calls_before_color_clear);

    // Per-field clears restore StyleContext / derived_style_ step by step.
    value->clear_font_size();
    CHECK_FALSE(value->has_font_size_override());
    CHECK(value->font_size() == Catch::Approx(22.0F)); // StyleContext wins over derived 15.0F

    root->clear_style_context();
    CHECK(value->font_size() == Catch::Approx(15.0F)); // derived_style_ now visible
    CHECK(value->color().oklch().light == Catch::Approx(0.25F));

    value->clear_line_height();
    CHECK_FALSE(value->has_line_height_override());
    CHECK(value->line_height() == Catch::Approx(1.25F));

    value->clear_font_weight();
    CHECK_FALSE(value->has_font_weight_override());
    CHECK(value->has_font_slant_override());
    CHECK(value->font().weight == 400);
    CHECK(value->font().slant == theme::FontSlant::italic);

    value->clear_font();
    CHECK_FALSE(value->has_font_override());
    CHECK(value->font().slant == theme::FontSlant::normal);
    CHECK(value->font().family == resource::ResourceKey("fonts/derived"));

    // Full set_style() marks overrides explicit; clear_style_overrides() + clear_derived_style()
    // restores initial defaults while preserving box overflow/max_lines/alignment.
    auto snapshot = value->style();
    snapshot.font_size = 30.0F;
    snapshot.line_height = 0.0F;
    snapshot.font.weight = 800;
    value->set_style(snapshot);
    REQUIRE(value->has_font_size_override());
    REQUIRE(value->has_line_height_override());
    REQUIRE(value->has_font_weight_override());

    value->clear_style_overrides();
    CHECK_FALSE(value->has_color_override());
    CHECK_FALSE(value->has_font_size_override());
    CHECK_FALSE(value->has_line_height_override());
    CHECK_FALSE(value->has_font_override());
    CHECK(value->font_size() == Catch::Approx(15.0F));
    CHECK(value->line_height() == Catch::Approx(1.25F));
    CHECK(value->wrap() == theme::TextWrap::wrap);
    CHECK(value->overflow() == theme::TextOverflow::clip);
    CHECK(value->max_lines() == 4);

    // Clear box overrides set by set_style(snapshot) so clear_derived_style() unwinds to
    // TextStyle{} box defaults (no_wrap / ellipsis / 0 / start / top).
    value->clear_wrap();
    value->clear_overflow();
    value->clear_max_lines();
    value->clear_align();
    value->clear_vertical_align();
    value->clear_derived_style();
    CHECK_FALSE(value->has_derived_style());
    CHECK(value->font_size() == Catch::Approx(16.0F));
    CHECK(value->line_height() == Catch::Approx(0.0F));
    CHECK_FALSE(value->font().family.has_value());
    CHECK(value->wrap() == theme::TextWrap::no_wrap);
    CHECK(value->overflow() == theme::TextOverflow::ellipsis);
    CHECK(value->max_lines() == 0);
    CHECK(value->align() == theme::TextAlign::start);
    CHECK(value->vertical_align() == theme::TextVerticalAlign::top);

    // Invalid inputs throw without poisoning explicit flags.
    auto bad_style = value->style();
    bad_style.line_height = -0.5F;
    REQUIRE_THROWS_AS(value->set_style(bad_style), std::invalid_argument);
    REQUIRE_THROWS_AS(value->apply_derived_style(bad_style), std::invalid_argument);
    CHECK_FALSE(value->has_line_height_override());
    REQUIRE_THROWS_AS(value->set_font_weight(0), std::invalid_argument);
    CHECK_FALSE(value->has_font_weight_override());
}

TEST_CASE(
    "Label per-field and semantic token clears unwind cleanly across priority tiers",
    "[widget][label][override-reset]"
) {
    reactive::Graph graph;
    theme_test::Manager manager;
    auto custom = theme::default_theme();
    custom.palette.surface_foreground = theme::nan_color(0.22F, 0.02F, 220.0F);
    custom.palette.muted_foreground = theme::nan_color(0.52F, 0.02F, 220.0F);
    manager.set_theme(custom);

    scene::NanSceneTree tree;
    tree.set_theme_manager(manager);
    auto label = widget::Label::create(graph, "priority", custom);
    tree.set_root(label);

    // Layer semantic tokens + instance explicit overrides simultaneously.
    label->set_typography_role(theme::TypographyRole::heading); // 24px, 1.375, weight 600
    label->set_text_size(theme::TextSize::sm); // 14px
    label->set_leading(theme::Leading::loose); // 2.0
    label->set_color_token(theme::ColorToken::muted_foreground);
    label->set_color(theme::nan_color(0.85F, 0.1F, 30.0F));
    label->set_font_size(29.0F);
    label->set_line_height(1.9F);
    label->set_font_weight(800);
    label->set_font_slant(theme::FontSlant::oblique);

    CHECK(label->color().oklch().light == Catch::Approx(0.85F));
    CHECK(label->font_size() == Catch::Approx(29.0F));
    CHECK(label->line_height() == Catch::Approx(1.9F));
    CHECK(label->font().weight == 800);
    CHECK(label->font().slant == theme::FontSlant::oblique);

    // Unwind instance overrides one by one -> reveals semantic tokens underneath.
    label->clear_color();
    CHECK(label->color().oklch().light == Catch::Approx(0.52F)); // muted_foreground

    label->clear_font_size();
    CHECK(label->font_size() == Catch::Approx(14.0F)); // TextSize::sm

    label->clear_line_height();
    CHECK(label->line_height() == Catch::Approx(2.0F)); // Leading::loose

    label->clear_font_weight();
    CHECK(label->font().weight == 600); // heading role weight restored
    CHECK(label->font().slant == theme::FontSlant::oblique);

    label->clear_font_slant();
    CHECK(label->font().slant == theme::FontSlant::normal);

    // Unwind semantic tokens one by one -> reveals TypographyRole::heading, then body default.
    label->clear_text_size();
    CHECK_FALSE(label->text_size().has_value());
    CHECK(label->font_size() == Catch::Approx(24.0F)); // heading size

    label->clear_leading();
    CHECK_FALSE(label->leading().has_value());
    CHECK(label->line_height() == Catch::Approx(1.375F)); // heading snug leading

    label->clear_typography_role();
    CHECK_FALSE(label->typography_role().has_value());
    CHECK(label->font_size() == Catch::Approx(16.0F)); // body base size
    CHECK(label->line_height() == Catch::Approx(1.5F)); // body normal leading
    CHECK(label->font().weight == 400); // body normal weight

    label->clear_color_token();
    CHECK(label->color_token() == theme::ColorToken::surface_foreground);
    CHECK(label->color().oklch().light == Catch::Approx(0.22F));

    // Bulk clear_style_overrides() clears instance overrides while preserving semantic tokens.
    label->set_typography_role(theme::TypographyRole::title); // 20px, 1.375, weight 600
    label->set_color_token(theme::ColorToken::muted_foreground);
    label->set_color(theme::nan_color(0.75F, 0.1F, 30.0F));
    label->set_font_size(31.0F);
    label->set_font_weight(300);
    label->clear_style_overrides();
    CHECK(label->typography_role() == theme::TypographyRole::title);
    CHECK(label->color_token() == theme::ColorToken::muted_foreground);
    CHECK(label->color().oklch().light == Catch::Approx(0.52F));
    CHECK(label->font_size() == Catch::Approx(20.0F));
    CHECK(label->line_height() == Catch::Approx(1.375F));
    CHECK(label->font().weight == 600);

    // Visual font_size property endpoint updates Label fallback leading identically to set_font_size.
    auto prop_label = widget::Label::create(graph, "prop", custom);
    CHECK(prop_label->line_height() == Catch::Approx(1.5F));
    prop_label->property(widget::visual::font_size_t {}).set(24.0F);
    CHECK(prop_label->has_font_size_override());
    CHECK(prop_label->font_size() == Catch::Approx(24.0F));
    CHECK(prop_label->line_height() == Catch::Approx(0.0F));
    prop_label->clear_font_size();
    CHECK(prop_label->line_height() == Catch::Approx(1.5F));
}

TEST_CASE(
    "TextField masks password purpose in semantics and never exposes plaintext",
    "[widget][text-field][password][semantics]"
) {
    const std::string bullet = "\xE2\x80\xA2";
    auto field = std::make_shared<widget::TextField>("secret", "");
    field->set_input_purpose(scene::TextInputPurpose::password);

    scene::NanSceneTree tree;
    tree.set_root(field);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 40.0F)) >= 1);
    REQUIRE(tree.update_semantics());
    const auto* node = tree.semantics_tree().find(field->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.value == bullet + bullet + bullet + bullet + bullet + bullet);
    CHECK(node->properties.value.find("secret") == std::string::npos);

    // A purpose change after the semantics tree was built must republish the masked value.
    field->set_input_purpose(scene::TextInputPurpose::text);
    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(field->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.value == "secret");

    field->set_input_purpose(scene::TextInputPurpose::password);
    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(field->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.value == bullet + bullet + bullet + bullet + bullet + bullet);

    // Active preedit must not leak into the semantic value either. The semantic value tracks
    // the committed value only (same rule as non-password fields), so composition changes do
    // not require a rebuild; any republish still has to stay masked.
    field->editable_text().text_input_set_composition("XYZ", 0, 3);
    (void)tree.update_semantics();
    node = tree.semantics_tree().find(field->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.value == bullet + bullet + bullet + bullet + bullet + bullet);
    CHECK(node->properties.value.find("XYZ") == std::string::npos);

    // Repeating the same purpose must not spuriously dirty semantics or layout.
    field->editable_text().text_input_cancel_composition();
    (void)tree.layout_root(foundation::NanSize(200.0F, 40.0F));
    (void)tree.update_semantics();
    field->set_input_purpose(scene::TextInputPurpose::password);
    CHECK_FALSE(tree.update_semantics());
    CHECK(tree.layout_root(foundation::NanSize(200.0F, 40.0F)) == 0);

    // Toggling password -> text on a mounted field must mark layout/paint dirty too
    // so visual glyphs refresh alongside semantics.
    field->set_input_purpose(scene::TextInputPurpose::text);
    CHECK(tree.layout_root(foundation::NanSize(200.0F, 40.0F)) >= 1);
    CHECK(tree.update_semantics());

    // Non-password purposes (e.g. email) stay unmasked; Action::set_value under password
    // stays masked; empty string and multi-byte/grapheme text match visual bullet count.
    field->set_input_purpose(scene::TextInputPurpose::email);
    REQUIRE(tree.update_semantics());
    CHECK(tree.semantics_tree().find(field->semantics_id())->properties.value == "secret");

    field->set_input_purpose(scene::TextInputPurpose::password);
    REQUIRE(tree.update_semantics());
    REQUIRE(tree.perform_semantics_action(
        field->semantics_id(),
        semantics::ActionRequest {
            .action = semantics::Action::set_value,
            .value = "a\xE4\xB8\xAD\xF0\x9F\x98\x80", // "a中😀" = 3 graphemes
        }
    ));
    REQUIRE(tree.update_semantics());
    node = tree.semantics_tree().find(field->semantics_id());
    REQUIRE(node != nullptr);
    CHECK(node->properties.value == bullet + bullet + bullet);
    CHECK(node->properties.value == field->editable_text().text_node().text());

    field->set_value("");
    REQUIRE(tree.update_semantics());
    CHECK(tree.semantics_tree().find(field->semantics_id())->properties.value.empty());
}

TEST_CASE(
    "TextWrap and TextOverflow contracts cover max_lines=0, wrap+ellipsis, height clamp, and cache invalidation",
    "[widget][text][wrap][ellipsis]"
) {
    const auto& backend = text::deterministic_text_layout_backend();
    const text::TextStyle default_style {};
    CHECK(default_style.wrap == theme::TextWrap::no_wrap);
    CHECK(default_style.overflow == theme::TextOverflow::ellipsis);
    CHECK(default_style.max_lines == 0);

    // 1. no_wrap ignores max_lines and remains single-line; ellipsis vs clip.
    {
        const auto ellipsized = backend.layout(
            text::TextLayoutInput {
                .text = "abcdefghijklmno",
                .style =
                    text::TextStyle {
                        .font_size = 12.0F,
                        .wrap = theme::TextWrap::no_wrap,
                        .overflow = theme::TextOverflow::ellipsis,
                        .max_lines = 5,
                    },
                .constraints =
                    foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 60.0F},
            }
        );
        REQUIRE(ellipsized.lines.size() == 1);
        CHECK(ellipsized.overflowed);
        CHECK(ellipsized.lines[0].visible_text.ends_with("..."));
        CHECK(ellipsized.lines[0].size.get_width() <= 60.0F + foundation::nan_epsilon);

        const auto clipped = backend.layout(
            text::TextLayoutInput {
                .text = "abcdefghijklmno",
                .style =
                    text::TextStyle {
                        .font_size = 12.0F,
                        .wrap = theme::TextWrap::no_wrap,
                        .overflow = theme::TextOverflow::clip,
                        .max_lines = 5,
                    },
                .constraints =
                    foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 60.0F},
            }
        );
        REQUIRE(clipped.lines.size() == 1);
        CHECK(clipped.overflowed);
        CHECK_FALSE(clipped.lines[0].visible_text.ends_with("..."));
    }

    // 2. wrap + max_lines == 0 wraps all lines unlimited.
    const std::string paragraph = "one two three four five six seven eight nine ten eleven twelve";
    const auto unlimited = backend.layout(
        text::TextLayoutInput {
            .text = paragraph,
            .style =
                text::TextStyle {
                    .font_size = 12.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::clip,
                    .max_lines = 0,
                },
            .constraints = foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 80.0F},
        }
    );
    REQUIRE(unlimited.lines.size() >= 4);
    CHECK_FALSE(unlimited.overflowed);

    // 3. wrap + clip MUST NOT truncate on finite max_height (TextArea / scrollable text contract).
    const float line_h = unlimited.lines[0].size.get_height();
    const auto clip_tight_height = backend.layout(
        text::TextLayoutInput {
            .text = paragraph,
            .style =
                text::TextStyle {
                    .font_size = 12.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::clip,
                    .max_lines = 0,
                },
            .constraints = foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = 80.0F,
                .min_height = 0.0F,
                .max_height = line_h * 2.0F,
            },
        }
    );
    CHECK(clip_tight_height.lines.size() == unlimited.lines.size());
    CHECK_FALSE(clip_tight_height.overflowed);

    // 4. wrap + ellipsis clamps by max_lines and adds trailing ellipsis.
    const auto max_lines_ellipsis = backend.layout(
        text::TextLayoutInput {
            .text = paragraph,
            .style =
                text::TextStyle {
                    .font_size = 12.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::ellipsis,
                    .max_lines = 2,
                },
            .constraints = foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 80.0F},
        }
    );
    REQUIRE(max_lines_ellipsis.lines.size() == 2);
    CHECK(max_lines_ellipsis.overflowed);
    CHECK(max_lines_ellipsis.lines.back().visible_text.ends_with("..."));
    CHECK(max_lines_ellipsis.lines.back().size.get_width() <= 80.0F + foundation::nan_epsilon);

    // 5. wrap + ellipsis clamps by finite max_height (including max_height < line_height -> 1 line).
    const auto height_clamped_2 = backend.layout(
        text::TextLayoutInput {
            .text = paragraph,
            .style =
                text::TextStyle {
                    .font_size = 12.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::ellipsis,
                    .max_lines = 0,
                },
            .constraints = foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = 80.0F,
                .min_height = 0.0F,
                .max_height = line_h * 2.4F,
            },
        }
    );
    REQUIRE(height_clamped_2.lines.size() == 2);
    CHECK(height_clamped_2.overflowed);
    CHECK(height_clamped_2.lines.back().visible_text.ends_with("..."));

    const auto height_clamped_sub_line = backend.layout(
        text::TextLayoutInput {
            .text = paragraph,
            .style =
                text::TextStyle {
                    .font_size = 12.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::ellipsis,
                    .max_lines = 0,
                },
            .constraints = foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = 80.0F,
                .min_height = 0.0F,
                .max_height = line_h * 0.4F,
            },
        }
    );
    REQUIRE(height_clamped_sub_line.lines.size() == 1);
    CHECK(height_clamped_sub_line.overflowed);
    CHECK(height_clamped_sub_line.lines[0].visible_text.ends_with("..."));

    // 6. Truncated trailing newline paragraphs under wrap + ellipsis still ellipsize last line.
    const auto multi_para_ellipsis = backend.layout(
        text::TextLayoutInput {
            .text = "first\nsecond\nthird",
            .style =
                text::TextStyle {
                    .font_size = 12.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::ellipsis,
                    .max_lines = 2,
                },
            .constraints =
                foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 200.0F},
        }
    );
    REQUIRE(multi_para_ellipsis.lines.size() == 2);
    CHECK(multi_para_ellipsis.overflowed);
    CHECK(multi_para_ellipsis.lines[1].visible_text == "second...");

    // 7. Tiny width smaller than "..." falls back cleanly without overflowing max_width.
    const auto tiny_width = backend.layout(
        text::TextLayoutInput {
            .text = "hello world",
            .style =
                text::TextStyle {
                    .font_size = 12.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::ellipsis,
                    .max_lines = 1,
                },
            .constraints = foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 4.0F},
        }
    );
    REQUIRE(tiny_width.lines.size() == 1);
    CHECK(tiny_width.overflowed);
    CHECK(tiny_width.lines[0].size.get_width() <= 4.0F + foundation::nan_epsilon);

    // 8. Text metrics cache must invalidate on max_height changes under wrap + ellipsis,
    //    and set_wrap/clear_wrap/has_wrap_override behave orthogonally.
    widget::primitives::Text text_node(paragraph, backend);
    CHECK_FALSE(text_node.has_wrap_override());
    CHECK(text_node.wrap() == theme::TextWrap::no_wrap);
    text_node.set_font_size(12.0F);
    text_node.set_wrap(theme::TextWrap::wrap);
    text_node.set_overflow(theme::TextOverflow::ellipsis);
    text_node.set_max_lines(0);
    CHECK(text_node.has_wrap_override());
    CHECK(text_node.wrap() == theme::TextWrap::wrap);

    const auto tall_measure = text_node.measure_layout(
        foundation::NanLayoutConstraints {
            .min_width = 0.0F,
            .max_width = 80.0F,
            .min_height = 0.0F,
            .max_height = line_h * 5.0F,
        }
    );
    const auto short_measure = text_node.measure_layout(
        foundation::NanLayoutConstraints {
            .min_width = 0.0F,
            .max_width = 80.0F,
            .min_height = 0.0F,
            .max_height = line_h * 2.1F,
        }
    );
    CHECK(tall_measure.get_height() > short_measure.get_height() + line_h * 0.5F);
    CHECK(short_measure.get_height() == Catch::Approx(line_h * 2.0F));

    text_node.clear_wrap();
    CHECK_FALSE(text_node.has_wrap_override());
    CHECK(text_node.wrap() == theme::TextWrap::no_wrap);
}

TEST_CASE(
    "Text rechecks a fractional line height at the ellipsis threshold",
    "[widget][text][cache][regression]"
) {
    widget::primitives::Text node("a\nb\nc\nd\ne\nf");
    node.set_wrap(theme::TextWrap::wrap);
    REQUIRE(node.line_count() == 6);
    const float height = node.layout_result().size.get_height();
    CHECK(node.measured_text_height() == height);
    const foundation::NanLayoutConstraints below {.max_height = std::nextafter(height, 0.0F)};
    (void)node.measure_layout(below);
    CHECK(node.line_count() == 5);
    CHECK(node.overflowed());
    CHECK(node.layout_result().lines.back().visible_text == "e...");
    (void)node.measure_layout({.max_height = height});
    CHECK(node.line_count() == 6);
    CHECK_FALSE(node.overflowed());
}

TEST_CASE(
    "Wrapped oversized graphemes are clipped to the assigned box",
    "[widget][text][wrap][clip][regression]"
) {
    widget::primitives::Text node("ab");
    node.set_wrap(theme::TextWrap::wrap);
    (void)node.measure_layout({.max_width = 1});
    RecordingDevice device;
    render::DrawContext context(device);
    node.draw_in(context, foundation::NanRect::from_xywh(8, 2, 1, 60));
    CHECK(device.texts.size() == 2);
    REQUIRE(device.clips.size() == 1);
    CHECK(device.clips.front().get_left() == 8);
    CHECK(device.clips.front().get_width() == 1);
    CHECK(context.clip().depth() == 0);
}
