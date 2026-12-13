//
// Scene-layer unit tests (Catch2 v3).
// Headless: scene/ never creates a native window, so these run without a window.
//

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <nandina/scene/canvas_layer.hpp>
#include <nandina/scene/control.hpp>
#include <nandina/scene/input_event.hpp>
#include <nandina/scene/node2d.hpp>
#include <nandina/scene/scene_tree.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace nandina;

namespace
{

    /// Records lifecycle + input callbacks into a shared trace for order assertions.
    class ProbeNode: public scene::NanNode2D {
    public:
        ProbeNode(std::vector<std::string>* trace, std::string tag, bool focusable = false):
            trace_(trace),
            tag_(std::move(tag)),
            focusable_(focusable) {}

        [[nodiscard]] auto contains_point(foundation::NanPoint local) const -> bool override {
            // Unit box centered at origin (half-extent 10) for simple hit tests.
            return local.get_x() >= -10 && local.get_x() <= 10 && local.get_y() >= -10
                && local.get_y() <= 10;
        }

        [[nodiscard]] auto global_bounds() const -> foundation::NanRect override {
            const auto p = global_position();
            return foundation::NanRect::from_xywh(p.get_x() - 10, p.get_y() - 10, 20, 20);
        }

        [[nodiscard]] auto is_focusable() const -> bool override {
            return focusable_;
        }

        void on_enter_tree() override {
            NanNode2D::on_enter_tree();
            log("enter");
        }
        void on_ready() override {
            log("ready");
        }
        void on_exit_tree() override {
            NanNode2D::on_exit_tree();
            log("exit");
        }

        auto on_input(scene::InputEvent& e) -> bool override {
            switch (e.type()) {
                case scene::EventType::mouse_enter:
                    log("hover_enter");
                    break;
                case scene::EventType::mouse_leave:
                    log("hover_leave");
                    break;
                case scene::EventType::focus_enter:
                    log("focus_enter");
                    break;
                case scene::EventType::focus_leave:
                    log("focus_leave");
                    break;
                case scene::EventType::mouse_wheel: {
                    const auto& w = static_cast<const scene::MouseWheelEvent&>(e);
                    log("wheel:" + std::to_string(static_cast<int>(w.delta().get_y())));
                    break;
                }
                case scene::EventType::text_input: {
                    const auto& t = static_cast<const scene::TextInputEvent&>(e);
                    log("text:" + std::string(t.text()));
                    break;
                }
                default:
                    break;
            }
            return false;
        }

        std::function<void(ProbeNode&)> on_enter_hook;

    protected:
        void log(const std::string& ev) {
            if (trace_) {
                trace_->push_back(tag_ + ":" + ev);
            }
        }

    private:
        std::vector<std::string>* trace_;
        std::string tag_;
        bool focusable_;
    };

    /// ProbeNode variant that runs a hook during on_enter_tree (P0 regression).
    class HookNode: public ProbeNode {
    public:
        using ProbeNode::ProbeNode;
        void on_enter_tree() override {
            ProbeNode::on_enter_tree();
            if (on_enter_hook) {
                on_enter_hook(*this);
            }
        }
    };

    class ProcessMutationNode final: public ProbeNode {
    public:
        using ProbeNode::ProbeNode;

        void on_process(float) override {
            if (mutated) {
                return;
            }
            mutated = true;
            added = std::make_shared<ProbeNode>(nullptr, "added");
            add_child(added);
        }

        bool mutated = false;
        std::shared_ptr<ProbeNode> added;
    };

    auto count(const std::vector<std::string>& trace, const std::string& what) -> int {
        int n = 0;
        for (const auto& s: trace) {
            if (s == what) {
                ++n;
            }
        }
        return n;
    }

    auto index_of(const std::vector<std::string>& trace, const std::string& what) -> long {
        for (size_t i = 0; i < trace.size(); ++i) {
            if (trace[i] == what) {
                return static_cast<long>(i);
            }
        }
        return -1;
    }

} // namespace

TEST_CASE("lifecycle callbacks fire in the correct order", "[scene][lifecycle]") {
    std::vector<std::string> trace;

    auto root = std::make_shared<ProbeNode>(&trace, "root");
    auto child = std::make_shared<ProbeNode>(&trace, "child");
    auto grandchild = std::make_shared<ProbeNode>(&trace, "gc");
    child->add_child(grandchild);
    root->add_child(child);

    scene::NanSceneTree tree;
    tree.set_root(root);

    SECTION("enter_tree is top-down") {
        REQUIRE(index_of(trace, "root:enter") < index_of(trace, "child:enter"));
        REQUIRE(index_of(trace, "child:enter") < index_of(trace, "gc:enter"));
    }
    SECTION("ready is bottom-up") {
        REQUIRE(index_of(trace, "gc:ready") < index_of(trace, "child:ready"));
        REQUIRE(index_of(trace, "child:ready") < index_of(trace, "root:ready"));
    }
    SECTION("each callback fires exactly once") {
        REQUIRE(count(trace, "root:ready") == 1);
        REQUIRE(count(trace, "gc:enter") == 1);
    }
}

TEST_CASE(
    "adding a child during on_enter_tree does not double-fire (P0)",
    "[scene][lifecycle][regression]"
) {
    std::vector<std::string> trace;

    auto root = std::make_shared<HookNode>(&trace, "root");
    root->on_enter_hook = [&trace](ProbeNode& self) {
        self.add_child(std::make_shared<ProbeNode>(&trace, "late"));
    };

    scene::NanSceneTree tree;
    tree.set_root(root);

    REQUIRE(count(trace, "late:enter") == 1);
    REQUIRE(count(trace, "late:ready") == 1);
}

TEST_CASE("hover tracking sends one enter and one leave", "[scene][hover]") {
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    auto a = std::make_shared<ProbeNode>(nullptr, "a");
    std::vector<std::string> trace;
    auto b = std::make_shared<ProbeNode>(&trace, "b");
    a->set_position(foundation::NanPoint(50, 50));
    b->set_position(foundation::NanPoint(200, 200));
    root->add_child(a);
    root->add_child(b);

    scene::NanSceneTree tree;
    tree.set_root(root);

    tree.dispatch_mouse_move(
        scene::MouseMoveEvent(foundation::NanPoint(200, 200), foundation::NanPoint(0, 0))
    );
    REQUIRE(tree.hovered_node() == b.get());
    REQUIRE(count(trace, "b:hover_enter") == 1);

    tree.dispatch_mouse_move(
        scene::MouseMoveEvent(foundation::NanPoint(500, 500), foundation::NanPoint(0, 0))
    );
    REQUIRE(tree.hovered_node() == nullptr);
    REQUIRE(count(trace, "b:hover_leave") == 1);
}

TEST_CASE("control overflow constrains descendant hit testing", "[scene][hit-test][clip]") {
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    auto clip = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 40.0F));
    auto child = std::make_shared<ProbeNode>(nullptr, "child");
    clip->set_position(foundation::NanPoint(100.0F, 100.0F));
    child->set_position(foundation::NanPoint(35.0F, 20.0F));
    clip->add_child(child);
    root->add_child(clip);

    scene::NanSceneTree tree;
    tree.set_root(root);

    const auto inside = foundation::NanPoint(130.0F, 120.0F);
    const auto protruding = foundation::NanPoint(145.0F, 120.0F);
    REQUIRE(tree.hit_test(inside) == child.get());
    REQUIRE(tree.hit_test(protruding) == child.get());

    clip->set_overflow(scene::ControlOverflow::clip);
    REQUIRE(tree.hit_test(inside) == child.get());
    REQUIRE(tree.hit_test(protruding) == nullptr);
}

TEST_CASE("nested control clips prune complete descendant branches", "[scene][hit-test][clip]") {
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    auto outer = std::make_shared<scene::NanControl>(foundation::NanSize(50.0F, 50.0F));
    auto intermediary = std::make_shared<scene::NanNode2D>();
    auto inner = std::make_shared<scene::NanControl>(foundation::NanSize(50.0F, 50.0F));
    auto child = std::make_shared<ProbeNode>(nullptr, "child");
    outer->set_position(foundation::NanPoint(100.0F, 100.0F));
    outer->set_overflow(scene::ControlOverflow::clip);
    intermediary->set_position(foundation::NanPoint(30.0F, 0.0F));
    inner->set_overflow(scene::ControlOverflow::clip);
    child->set_position(foundation::NanPoint(30.0F, 20.0F));
    inner->add_child(child);
    intermediary->add_child(inner);
    outer->add_child(intermediary);
    root->add_child(outer);

    scene::NanSceneTree tree;
    tree.set_root(root);

    REQUIRE(tree.hit_test(foundation::NanPoint(150.0F, 120.0F)) == child.get());
    REQUIRE(tree.hit_test(foundation::NanPoint(160.0F, 120.0F)) == nullptr);
}

TEST_CASE(
    "transformed control clips use rendering world bounds",
    "[scene][hit-test][clip][transform]"
) {
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    auto clip = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 20.0F));
    auto child = std::make_shared<ProbeNode>(nullptr, "child");
    clip->set_position(foundation::NanPoint(100.0F, 100.0F));
    clip->set_rotation(0.5F);
    clip->set_scale(1.5F, 0.75F);
    clip->set_overflow(scene::ControlOverflow::clip);
    child->set_position(foundation::NanPoint(20.0F, 10.0F));
    clip->add_child(child);
    root->add_child(clip);

    scene::NanSceneTree tree;
    tree.set_root(root);

    const auto child_center = child->to_global(foundation::NanPoint::zero());
    REQUIRE(clip->global_bounds().contains_point(child_center));
    REQUIRE(tree.hit_test(child_center) == child.get());

    const auto outside = foundation::NanPoint(
        clip->global_bounds().get_right() + 1.0F,
        clip->global_bounds().get_top()
    );
    child->set_position(clip->to_local(outside));
    REQUIRE(tree.hit_test(outside) == nullptr);
}

TEST_CASE("clipped descendants lose hover and cannot receive click focus", "[scene][input][clip]") {
    std::vector<std::string> trace;
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    auto clip = std::make_shared<scene::NanControl>(foundation::NanSize(40.0F, 40.0F));
    auto child = std::make_shared<ProbeNode>(&trace, "child", true);
    clip->set_position(foundation::NanPoint(100.0F, 100.0F));
    clip->set_overflow(scene::ControlOverflow::clip);
    child->set_position(foundation::NanPoint(35.0F, 20.0F));
    clip->add_child(child);
    root->add_child(clip);

    scene::NanSceneTree tree;
    tree.set_root(root);
    tree.dispatch_mouse_move(
        scene::MouseMoveEvent(foundation::NanPoint(130.0F, 120.0F), foundation::NanPoint::zero())
    );
    REQUIRE(tree.hovered_node() == child.get());

    tree.dispatch_mouse_move(
        scene::MouseMoveEvent(
            foundation::NanPoint(145.0F, 120.0F),
            foundation::NanPoint(15.0F, 0.0F)
        )
    );
    REQUIRE(tree.hovered_node() == nullptr);
    REQUIRE(count(trace, "child:hover_leave") == 1);

    tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(145.0F, 120.0F)
        )
    );
    REQUIRE(tree.focused_node() == nullptr);
}

TEST_CASE("focus traversal skips non-focusable and wraps", "[scene][focus]") {
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    auto f1 = std::make_shared<ProbeNode>(nullptr, "f1", true);
    auto f2 = std::make_shared<ProbeNode>(nullptr, "f2", true);
    auto plain = std::make_shared<ProbeNode>(nullptr, "plain", false);
    root->add_child(f1);
    root->add_child(plain);
    root->add_child(f2);

    scene::NanSceneTree tree;
    tree.set_root(root);

    tree.focus_next();
    REQUIRE(tree.focused_node() == f1.get());
    tree.focus_next();
    REQUIRE(tree.focused_node() == f2.get()); // skips non-focusable plain
    tree.focus_next();
    REQUIRE(tree.focused_node() == f1.get()); // wraps
    tree.focus_previous();
    REQUIRE(tree.focused_node() == f2.get()); // wraps back
}

TEST_CASE("queue_delete dedups descendants and never dangles", "[scene][delete]") {
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    std::weak_ptr<scene::NanNode2D> parentw;
    std::weak_ptr<scene::NanNode2D> childw;
    {
        auto parent = std::make_shared<ProbeNode>(nullptr, "parent");
        auto child = std::make_shared<ProbeNode>(nullptr, "child");
        parentw = parent;
        childw = child;
        parent->add_child(child);
        root->add_child(parent); // root becomes the sole strong owner
    }

    scene::NanSceneTree tree;
    tree.set_root(root);

    SECTION("ancestor request absorbs descendant request") {
        tree.queue_delete(*parentw.lock());
        tree.queue_delete(*childw.lock()); // deduped under parent

        REQUIRE_FALSE(childw.expired());
        tree.process(0.016F); // flush
        REQUIRE(childw.expired());
        REQUIRE(parentw.expired());
        REQUIRE(root->child_count() == 0);
    }

    SECTION("node destroyed by another path before flush is skipped safely") {
        auto lone = std::make_shared<ProbeNode>(nullptr, "lone");
        root->add_child(lone);
        tree.queue_delete(*lone);
        root->remove_and_delete(*lone); // gone before flush
        REQUIRE_NOTHROW(tree.process(0.016F)); // expired weak_ptr must not crash
        REQUIRE(root->child_count() == 1); // only 'parent' subtree remains
    }
}

TEST_CASE("tree mutation during process is committed after traversal", "[scene][scheduler]") {
    auto root = std::make_shared<ProcessMutationNode>(nullptr, "root");
    scene::NanSceneTree tree;
    tree.set_root(root);

    {
        auto phase = tree.enter_phase(scene::FramePhase::process);
        tree.process(0.016F);
        REQUIRE(root->child_count() == 0);
        REQUIRE_FALSE(root->added->is_inside_tree());
    }

    tree.flush_tree_mutations();
    REQUIRE(root->child_count() == 1);
    REQUIRE(root->added->is_inside_tree());
}

TEST_CASE("ownership-returning removal is rejected during traversal", "[scene][scheduler]") {
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    auto child = std::make_shared<ProbeNode>(nullptr, "child");
    root->add_child(child);
    scene::NanSceneTree tree;
    tree.set_root(root);

    {
        auto phase = tree.enter_phase(scene::FramePhase::paint);
        REQUIRE_THROWS_AS(root->remove_child(*child), std::logic_error);
        REQUIRE_NOTHROW(root->remove_and_delete(*child));
        REQUIRE(root->child_count() == 1);
    }

    tree.flush_tree_mutations();
    REQUIRE(root->child_count() == 0);
}

TEST_CASE("moving a child preserves lifecycle and focus", "[scene][scheduler][identity]") {
    std::vector<std::string> trace;
    auto root = std::make_shared<ProbeNode>(&trace, "root");
    auto first = std::make_shared<ProbeNode>(&trace, "first", true);
    auto second = std::make_shared<ProbeNode>(&trace, "second", true);
    auto third = std::make_shared<ProbeNode>(&trace, "third", true);
    root->add_child(first);
    root->add_child(third);
    root->insert_child(1, second);
    REQUIRE(root->get_child(0) == first.get());
    REQUIRE(root->get_child(1) == second.get());
    REQUIRE(root->get_child(2) == third.get());
    scene::NanSceneTree tree;
    tree.set_root(root);
    tree.set_focus(second.get());
    trace.clear();

    REQUIRE(root->move_child(*third, 0));
    REQUIRE(root->get_child(0) == third.get());
    REQUIRE(root->get_child(1) == first.get());
    REQUIRE(root->get_child(2) == second.get());
    REQUIRE(tree.focused_node() == second.get());
    REQUIRE(trace.empty());

    REQUIRE_FALSE(root->move_child(*root, 0));
}

TEST_CASE("replacing the scene root discards old frame queues", "[scene][scheduler]") {
    auto old_root = std::make_shared<ProbeNode>(nullptr, "old");
    auto queued_child = std::make_shared<ProbeNode>(nullptr, "queued");
    auto new_root = std::make_shared<ProbeNode>(nullptr, "new");
    scene::NanSceneTree tree;
    tree.set_root(old_root);

    bool post_layout_ran = false;
    {
        auto phase = tree.enter_phase(scene::FramePhase::process);
        old_root->add_child(queued_child);
        tree.post_layout([&post_layout_ran] { post_layout_ran = true; });
    }

    tree.set_root(new_root);
    tree.flush_tree_mutations();
    (void)tree.flush_post_layout_actions();

    REQUIRE(old_root->child_count() == 0);
    REQUIRE_FALSE(queued_child->is_inside_tree());
    REQUIRE_FALSE(post_layout_ran);
    REQUIRE(tree.root() == new_root.get());
}

TEST_CASE(
    "canvas layer input honors order transform and blocking",
    "[scene][canvas-layer][input]"
) {
    auto stack = scene::LayerStack::create();
    auto world = scene::CanvasLayer::create(scene::CanvasSpace::world, 0);
    auto hud = scene::CanvasLayer::create(scene::CanvasSpace::screen, 10);
    auto world_target = std::make_shared<ProbeNode>(nullptr, "world");
    auto hud_target = std::make_shared<ProbeNode>(nullptr, "hud");
    foundation::NanTransform2D camera;
    camera.set_position(foundation::NanPoint(100.0F, 50.0F));
    world->set_canvas_transform(camera);
    world_target->set_position(foundation::NanPoint(10.0F, 10.0F));
    hud_target->set_position(foundation::NanPoint(110.0F, 60.0F));
    world->add_child(world_target);
    hud->add_child(hud_target);
    stack->add_layer(world);
    stack->add_layer(hud);
    scene::NanSceneTree tree;
    tree.set_root(stack);

    REQUIRE(tree.hit_test(foundation::NanPoint(110.0F, 60.0F)) == hud_target.get());
    hud_target->set_position(foundation::NanPoint(300.0F, 300.0F));
    REQUIRE(tree.hit_test(foundation::NanPoint(110.0F, 60.0F)) == world_target.get());

    hud->set_input_mode(scene::LayerInputMode::block_below);
    REQUIRE(tree.hit_test(foundation::NanPoint(110.0F, 60.0F)) == nullptr);
    hud->set_input_mode(scene::LayerInputMode::disabled);
    REQUIRE(tree.hit_test(foundation::NanPoint(110.0F, 60.0F)) == world_target.get());
}

TEST_CASE(
    "nested canvas transforms preserve global positioning",
    "[scene][canvas-layer][transform]"
) {
    auto stack = scene::LayerStack::create();
    auto layer = scene::CanvasLayer::create(scene::CanvasSpace::world);
    foundation::NanTransform2D canvas;
    canvas.set_position(foundation::NanPoint(80.0F, 40.0F));
    canvas.set_rotation(0.35F);
    canvas.set_scale_xy(1.5F, 1.5F);
    layer->set_canvas_transform(canvas);
    auto parent = std::make_shared<scene::NanNode2D>();
    parent->set_position(foundation::NanPoint(12.0F, 9.0F));
    parent->set_rotation(-0.2F);
    auto child = std::make_shared<ProbeNode>(nullptr, "child");
    parent->add_child(child);
    layer->add_child(parent);
    stack->add_layer(layer);
    scene::NanSceneTree tree;
    tree.set_root(stack);

    const foundation::NanPoint target(175.0F, 95.0F);
    child->set_global_position(target);
    REQUIRE(child->global_position().get_x() == Catch::Approx(target.get_x()).margin(0.001F));
    REQUIRE(child->global_position().get_y() == Catch::Approx(target.get_y()).margin(0.001F));
    REQUIRE(
        child->to_global(foundation::NanPoint::zero()).get_x()
        == Catch::Approx(target.get_x()).margin(0.001F)
    );
}

TEST_CASE(
    "disabled canvas invalidates focus capture and traversal",
    "[scene][canvas-layer][input]"
) {
    auto stack = scene::LayerStack::create();
    auto back = scene::CanvasLayer::create(scene::CanvasSpace::screen, 0);
    auto front = scene::CanvasLayer::create(scene::CanvasSpace::screen, 10);
    auto back_target = std::make_shared<ProbeNode>(nullptr, "back", true);
    auto front_target = std::make_shared<ProbeNode>(nullptr, "front", true);
    back->add_child(back_target);
    front->add_child(front_target);
    stack->add_layer(front);
    stack->add_layer(back);
    scene::NanSceneTree tree;
    tree.set_root(stack);

    tree.focus_next();
    REQUIRE(tree.focused_node() == back_target.get());
    tree.focus_next();
    REQUIRE(tree.focused_node() == front_target.get());
    tree.set_pointer_capture(front_target.get());
    REQUIRE(tree.pointer_capture() == front_target.get());

    front->set_input_mode(scene::LayerInputMode::disabled);
    tree.dispatch_key(scene::KeyEvent(foundation::LogicalKey::a, scene::KeyEvent::Action::press));
    REQUIRE(tree.focused_node() == nullptr);
    tree.dispatch_mouse_move(
        scene::MouseMoveEvent(foundation::NanPoint::zero(), foundation::NanPoint::zero())
    );
    REQUIRE(tree.pointer_capture() == nullptr);
    tree.focus_next();
    REQUIRE(tree.focused_node() == back_target.get());
}

TEST_CASE("LayerStack rejects non-layer children", "[scene][canvas-layer]") {
    auto stack = scene::LayerStack::create();
    REQUIRE_THROWS_AS(stack->add_child(std::make_shared<scene::NanNode2D>()), std::runtime_error);
    REQUIRE(stack->child_count() == 0);
    REQUIRE(stack->layer_count() == 0);
}

TEST_CASE("derived LayerStack preserves layer admission contract", "[scene][canvas-layer]") {
    class CustomStack final: public scene::LayerStack {};
    auto stack = std::make_shared<CustomStack>();
    auto layer = scene::CanvasLayer::create();
    REQUIRE_NOTHROW(stack->add_layer(layer));
    REQUIRE_THROWS_AS(stack->add_child(std::make_shared<scene::NanNode2D>()), std::runtime_error);
    REQUIRE(stack->layer_count() == 1);
}

TEST_CASE("removed and re-added node readies again", "[scene][lifecycle]") {
    std::vector<std::string> trace;
    auto root = std::make_shared<ProbeNode>(&trace, "root");
    auto n = std::make_shared<ProbeNode>(&trace, "n");
    root->add_child(n);

    scene::NanSceneTree tree;
    tree.set_root(root);
    REQUIRE(count(trace, "n:ready") == 1);

    auto detached = root->remove_child(*n);
    REQUIRE(count(trace, "n:exit") == 1);
    root->add_child(detached);
    REQUIRE(count(trace, "n:ready") == 2);
}

TEST_CASE("mouse wheel dispatches to hovered node and bubbles", "[scene][wheel]") {
    std::vector<std::string> parent_trace;
    std::vector<std::string> child_trace;
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    auto parent = std::make_shared<ProbeNode>(&parent_trace, "parent");
    auto child = std::make_shared<ProbeNode>(&child_trace, "child");
    parent->set_position(foundation::NanPoint(100, 100));
    // child sits at same world position as parent (local origin), so hit-test
    // lands on child (deepest) and the wheel event bubbles up to parent.
    parent->add_child(child);
    root->add_child(parent);

    scene::NanSceneTree tree;
    tree.set_root(root);

    SECTION("falls back to hit-test when nothing hovered") {
        tree.dispatch_mouse_wheel(
            scene::MouseWheelEvent(foundation::NanPoint(100, 100), foundation::NanPoint(0, 3))
        );
        REQUIRE(count(child_trace, "child:wheel:3") == 1);
        REQUIRE(count(parent_trace, "parent:wheel:3") == 1); // bubbled to parent
    }

    SECTION("uses current hover target") {
        tree.dispatch_mouse_move(
            scene::MouseMoveEvent(foundation::NanPoint(100, 100), foundation::NanPoint(0, 0))
        );
        REQUIRE(tree.hovered_node() == child.get());
        tree.dispatch_mouse_wheel(
            scene::MouseWheelEvent(foundation::NanPoint(100, 100), foundation::NanPoint(0, -2))
        );
        REQUIRE(count(child_trace, "child:wheel:-2") == 1);
    }
}

TEST_CASE("text input dispatches to the focused node", "[scene][text]") {
    std::vector<std::string> trace;
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    auto field = std::make_shared<ProbeNode>(&trace, "field", true);
    root->add_child(field);

    scene::NanSceneTree tree;
    tree.set_root(root);

    SECTION("no focus: text input is dropped") {
        tree.dispatch_text_input(scene::TextInputEvent("hi"));
        REQUIRE(count(trace, "field:text:hi") == 0);
    }

    SECTION("with focus: text reaches the focused node") {
        tree.set_focus(field.get());
        tree.dispatch_text_input(scene::TextInputEvent("hi"));
        REQUIRE(count(trace, "field:text:hi") == 1);
    }
}

TEST_CASE("modifiers propagate through button and key events", "[scene][modifiers]") {
    scene::KeyModifiers mods;
    mods.ctrl = true;
    mods.shift = true;

    scene::KeyEvent key(foundation::LogicalKey::a, scene::KeyEvent::Action::press, mods);
    REQUIRE(key.modifiers().ctrl);
    REQUIRE(key.modifiers().shift);
    REQUIRE_FALSE(key.modifiers().alt);
    REQUIRE(key.modifiers().any());

    scene::MouseButtonEvent btn(
        scene::MouseButtonEvent::Button::left,
        scene::MouseButtonEvent::Action::press,
        foundation::NanPoint(0, 0),
        mods
    );
    REQUIRE(btn.modifiers().ctrl);
    REQUIRE(btn.type() == scene::EventType::mouse_button);
}

TEST_CASE("StyleContext resolves four-state inherited values", "[scene][style]") {
    const auto inherited = theme::ResolvedStyleContext {
        .font_size = 24.0F,
        .locale = "zh-CN",
        .direction = theme::TextDirection::left_to_right,
    };

    theme::StyleContext local;
    local.font_size = theme::StyleValue<float>::initial();
    local.locale = theme::StyleValue<std::string>::inherit();
    local.direction = theme::StyleValue<theme::TextDirection>::explicit_value(
        theme::TextDirection::right_to_left
    );

    const auto resolved = theme::resolve_style_context(local, &inherited);
    REQUIRE(resolved.font_size == Catch::Approx(16.0F));
    REQUIRE(resolved.locale == "zh-CN");
    REQUIRE(resolved.direction == theme::TextDirection::right_to_left);
    REQUIRE(
        theme::resolve_style_value(local.font_size, 12.0F, &inherited.font_size, false)
        == Catch::Approx(12.0F)
    );
    REQUIRE(
        theme::resolve_style_value(
            theme::StyleValue<int> {},
            3,
            static_cast<const int*>(nullptr),
            false
        )
        == 3
    );
    REQUIRE_THROWS_AS(local.font_size.value(), std::logic_error);
}

TEST_CASE("local opacity defaults to opaque, clamps, and rejects non-finite", "[scene][opacity]") {
    auto node = std::make_shared<scene::NanNode2D>();
    REQUIRE(node->local_opacity() == Catch::Approx(1.0F));

    node->set_local_opacity(0.25F);
    REQUIRE(node->local_opacity() == Catch::Approx(0.25F));

    node->set_local_opacity(2.0F);
    REQUIRE(node->local_opacity() == Catch::Approx(1.0F));

    node->set_local_opacity(-0.5F);
    REQUIRE(node->local_opacity() == Catch::Approx(0.0F));

    // Opacity does not flip visibility: a fully transparent node stays visible.
    REQUIRE(node->visible());

    REQUIRE_THROWS_AS(
        node->set_local_opacity(std::numeric_limits<float>::quiet_NaN()),
        std::invalid_argument
    );
    REQUIRE_THROWS_AS(
        node->set_local_opacity(std::numeric_limits<float>::infinity()),
        std::invalid_argument
    );
}

TEST_CASE("local opacity change marks only paint dirty", "[scene][opacity]") {
    auto control = std::make_shared<scene::NanControl>(foundation::NanSize(10.0F, 10.0F));
    control->clear_dirty(
        scene::DirtyFlags::paint | scene::DirtyFlags::layout | scene::DirtyFlags::semantics
    );

    control->set_local_opacity(0.5F);

    REQUIRE(control->is_dirty(scene::DirtyFlags::paint));
    REQUIRE_FALSE(control->is_dirty(scene::DirtyFlags::layout));
    REQUIRE_FALSE(control->is_dirty(scene::DirtyFlags::semantics));
}

TEST_CASE("StyleContext changes propagate through the scene hierarchy", "[scene][style]") {
    auto root = std::make_shared<scene::NanNode2D>();
    auto inherited_child = std::make_shared<scene::NanNode2D>();
    auto initial_child = std::make_shared<scene::NanNode2D>();
    auto grandchild = std::make_shared<scene::NanNode2D>();

    theme::StyleContext initial_override;
    initial_override.font_size = theme::StyleValue<float>::initial();
    initial_child->set_style_context(initial_override);
    initial_child->add_child(grandchild);
    root->add_child(inherited_child);
    root->add_child(initial_child);

    theme::StyleContext root_style;
    root_style.font_size = theme::StyleValue<float>::explicit_value(24.0F);
    root_style.locale = theme::StyleValue<std::string>::explicit_value("zh-CN");
    root->set_style_context(root_style);

    REQUIRE(inherited_child->resolved_style_context().font_size == Catch::Approx(24.0F));
    REQUIRE(inherited_child->resolved_style_context().locale == "zh-CN");
    REQUIRE(initial_child->resolved_style_context().font_size == Catch::Approx(16.0F));
    REQUIRE(grandchild->resolved_style_context().font_size == Catch::Approx(16.0F));
    REQUIRE(grandchild->resolved_style_context().locale == "zh-CN");

    root_style.font_size = theme::StyleValue<float>::explicit_value(30.0F);
    root_style.locale = theme::StyleValue<std::string>::explicit_value("en-GB");
    root->set_style_context(root_style);

    REQUIRE(inherited_child->resolved_style_context().font_size == Catch::Approx(30.0F));
    REQUIRE(inherited_child->resolved_style_context().locale == "en-GB");
    REQUIRE(initial_child->resolved_style_context().font_size == Catch::Approx(16.0F));
    REQUIRE(grandchild->resolved_style_context().locale == "en-GB");

    auto detached = root->remove_child(*inherited_child);
    REQUIRE(detached->resolved_style_context().font_size == Catch::Approx(16.0F));
    REQUIRE(detached->resolved_style_context().locale == "und");

    root->add_child(detached);
    REQUIRE(detached->resolved_style_context().font_size == Catch::Approx(30.0F));
    REQUIRE(detached->resolved_style_context().locale == "en-GB");
}

TEST_CASE(
    "StyleContext skips no-op cascades on insert/enter and skips detached style work on delete",
    "[scene][style][perf]"
) {
    class StyleSpy final: public scene::NanNode2D {
    public:
        int style_changes = 0;

    protected:
        void on_style_context_changed(const theme::ResolvedStyleContext&) override {
            ++style_changes;
        }
    };

    auto root = std::make_shared<StyleSpy>();
    auto branch = std::make_shared<StyleSpy>();
    auto leaf = std::make_shared<StyleSpy>();
    branch->add_child(leaf);
    root->add_child(branch);

    // Default StyleContext across insert_child and enter_tree must not fire redundant callbacks.
    scene::NanSceneTree tree;
    tree.set_root(root);
    CHECK(root->style_changes == 0);
    CHECK(branch->style_changes == 0);
    CHECK(leaf->style_changes == 0);

    // Explicit root override notifies each descendant exactly once.
    theme::StyleContext custom;
    custom.font_size = theme::StyleValue<float>::explicit_value(22.0F);
    root->set_style_context(custom);
    CHECK(root->style_changes == 1);
    CHECK(branch->style_changes == 1);
    CHECK(leaf->style_changes == 1);

    // Re-applying an identical StyleContext is a no-op.
    root->set_style_context(custom);
    CHECK(root->style_changes == 1);
    CHECK(branch->style_changes == 1);
    CHECK(leaf->style_changes == 1);

    // remove_and_delete must not waste style-context recomputation on nodes being destroyed.
    const auto branch_raw = branch;
    const auto leaf_raw = leaf;
    root->remove_and_delete(*branch);
    CHECK(branch_raw->style_changes == 1);
    CHECK(leaf_raw->style_changes == 1);
}

TEST_CASE(
    "detached-but-retained nodes re-resolve their style context on re-attach",
    "[scene][style][detach]"
) {
    class StyleSpy final: public scene::NanNode2D {
    public:
        int style_changes = 0;
        int exits = 0;

    protected:
        void on_style_context_changed(const theme::ResolvedStyleContext&) override {
            ++style_changes;
        }
        void on_exit_tree() override {
            ++exits;
        }
    };

    const auto style = [](const char* locale, const float font_size) {
        theme::StyleContext context;
        context.locale = theme::StyleValue<std::string>::explicit_value(locale);
        context.font_size = theme::StyleValue<float>::explicit_value(font_size);
        return context;
    };
    const auto make_branch = []() {
        auto branch = std::make_shared<StyleSpy>();
        auto leaf = std::make_shared<StyleSpy>();
        branch->add_child(leaf);
        return std::pair {branch, leaf};
    };
    const auto attach_to_new_parent = [&style](const std::shared_ptr<StyleSpy>& node) {
        auto parent = std::make_shared<StyleSpy>();
        parent->set_style_context(style("en-GB", 30.0F));
        parent->add_child(node);
        return parent;
    };

    // remove_and_delete 跳过离树样式重算；若外部 shared_ptr 把节点留住并重新挂到
    // 新父节点下，insert_child() 必须重新解析整棵子树，不能把旧父链的上下文带过去。
    SECTION("remove_and_delete") {
        auto old_parent = std::make_shared<StyleSpy>();
        old_parent->set_style_context(style("zh-CN", 22.0F));
        auto [branch, leaf] = make_branch();
        old_parent->add_child(branch);
        // 退出树通知只在旧父节点确实在树内时传播：先把旧父挂树。
        scene::NanSceneTree old_tree;
        old_tree.set_root(old_parent);
        REQUIRE(branch->resolved_style_context().locale == "zh-CN");
        REQUIRE(leaf->resolved_style_context().locale == "zh-CN");
        const auto branch_changes = branch->style_changes;
        const auto leaf_changes = leaf->style_changes;

        old_parent->remove_and_delete(*branch);
        CHECK_FALSE(branch->is_inside_tree());
        CHECK(branch->style_changes == branch_changes);
        CHECK(leaf->style_changes == leaf_changes);
        // 跳过的是离树样式重算，退出树通知仍必须传播。
        CHECK(branch->exits == 1);
        CHECK(leaf->exits == 1);

        const auto new_parent = attach_to_new_parent(branch);
        REQUIRE(new_parent->child_count() == 1);
        CHECK(branch->resolved_style_context().locale == "en-GB");
        CHECK(branch->resolved_style_context().font_size == Catch::Approx(30.0F));
        CHECK(leaf->resolved_style_context().locale == "en-GB");
        CHECK(leaf->resolved_style_context().font_size == Catch::Approx(30.0F));
        CHECK(branch->style_changes == branch_changes + 1);
        CHECK(leaf->style_changes == leaf_changes + 1);
    }

    // replace_child 内部同样走 remove_and_delete：被替换（但被外部持有）的节点
    // 重新插入时也必须重新解析。
    SECTION("replace_child") {
        auto old_parent = std::make_shared<StyleSpy>();
        old_parent->set_style_context(style("zh-CN", 22.0F));
        auto [branch, leaf] = make_branch();
        old_parent->add_child(branch);
        scene::NanSceneTree old_tree;
        old_tree.set_root(old_parent);
        REQUIRE(branch->resolved_style_context().locale == "zh-CN");

        auto replacement = std::make_shared<StyleSpy>();
        old_parent->replace_child(branch.get(), replacement);
        CHECK_FALSE(branch->is_inside_tree());
        CHECK(branch->exits == 1);
        CHECK(leaf->exits == 1);
        REQUIRE(old_parent->child_count() == 1);
        CHECK(old_parent->get_child(0) == replacement.get());

        (void)attach_to_new_parent(branch);
        CHECK(branch->resolved_style_context().locale == "en-GB");
        CHECK(leaf->resolved_style_context().locale == "en-GB");
    }
}

TEST_CASE(
    "changing an interior node style re-resolves only its own subtree",
    "[scene][style][perf]"
) {
    class StyleSpy final: public scene::NanNode2D {
    public:
        int style_changes = 0;

    protected:
        void on_style_context_changed(const theme::ResolvedStyleContext&) override {
            ++style_changes;
        }
    };

    auto root = std::make_shared<StyleSpy>();
    auto branch = std::make_shared<StyleSpy>();
    auto leaf = std::make_shared<StyleSpy>();
    auto sibling = std::make_shared<StyleSpy>();
    branch->add_child(leaf);
    root->add_child(branch);
    root->add_child(sibling);

    scene::NanSceneTree tree;
    tree.set_root(root);
    REQUIRE(root->style_changes == 0);
    REQUIRE(sibling->style_changes == 0);

    theme::StyleContext context;
    context.font_size = theme::StyleValue<float>::explicit_value(28.0F);
    branch->set_style_context(context);

    // 祖先与兄弟节点的已解析值不可能受影响，剪枝不得触碰它们。
    CHECK(root->style_changes == 0);
    CHECK(sibling->style_changes == 0);
    CHECK(branch->style_changes == 1);
    CHECK(leaf->style_changes == 1);
    CHECK(leaf->resolved_style_context().font_size == Catch::Approx(28.0F));
}

TEST_CASE(
    "collection numbers outside uint32 range stay unknown",
    "[scene][semantics][collection]"
) {
    using semantics::CollectionInfo;
    constexpr std::size_t max = std::numeric_limits<std::uint32_t>::max();
    static_assert(CollectionInfo::from_index(0, 0) == CollectionInfo {0, 0, 0});
    static_assert(CollectionInfo::from_index(5, 3, 2) == CollectionInfo {2, 0, 0});
    CHECK(CollectionInfo::from_index(0, 0) == CollectionInfo {0, 0, 0});
    CHECK(CollectionInfo::from_index(5, 3, 2) == CollectionInfo {2, 0, 0});
    CHECK(CollectionInfo::from_index(max - 1, max, max) == CollectionInfo {max, max, max});

    if constexpr (sizeof(std::size_t) > sizeof(std::uint32_t)) {
        constexpr auto count = max + 3;
        CHECK(CollectionInfo::from_index(2, count) == CollectionInfo {0, 3, 0});
        CHECK(CollectionInfo::from_index(max - 1, count).pos_in_set == max);
        CHECK(CollectionInfo::from_index(max, count).pos_in_set == 0);
        CHECK(CollectionInfo::from_index(max + 1, count).pos_in_set == 0);
        CHECK(CollectionInfo::from_index(1, 2, max + 2) == CollectionInfo {0, 2, 2});
    }
}

TEST_CASE("collection metadata belongs to the exposed node", "[scene][semantics][collection]") {
    const semantics::Properties defaults;
    CHECK(defaults.collection.level == 0);
    CHECK(defaults.collection.pos_in_set == 0);
    CHECK(defaults.collection.set_size == 0);

    const semantics::CollectionInfo info {1, 2, 4};
    CHECK(info != semantics::CollectionInfo {2, 2, 4});
    CHECK(info != semantics::CollectionInfo {1, 3, 4});
    CHECK(info != semantics::CollectionInfo {1, 2, 5});

    auto root = std::make_shared<scene::NanControl>();
    root->set_semantics_composition(semantics::Composition::merge_descendants);
    auto child = std::make_shared<scene::NanControl>();
    child->set_semantics_override(
        {.role = semantics::Role::tree_item, .label = "Child", .collection = {2, 1, 3}}
    );
    root->add_child(child);
    scene::NanSceneTree tree;
    tree.set_root(root);
    REQUIRE(tree.update_semantics());
    const auto& snapshot = tree.semantics_tree();
    REQUIRE(snapshot.roots.size() == 1);
    CHECK(snapshot.roots.front().properties.label == "Child");
    CHECK(snapshot.roots.front().properties.collection == semantics::CollectionInfo {});

    const auto revision = snapshot.revision;
    root->set_semantics_override({.collection = info});
    REQUIRE(tree.update_semantics());
    CHECK(snapshot.revision == revision + 1);
    CHECK(snapshot.roots.front().properties.collection == info);
}

TEST_CASE("semantics snapshots merge and hide composed descendants", "[scene][semantics]") {
    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(240.0F, 120.0F));
    root->set_semantics_composition(semantics::Composition::merge_descendants);
    root->set_semantics_override(
        semantics::Properties {
            .role = semantics::Role::generic,
            .label = "Todo panel",
        }
    );

    auto visible = std::make_shared<scene::NanControl>(foundation::NanSize(80.0F, 24.0F));
    visible->set_semantics_override(
        semantics::Properties {
            .role = semantics::Role::static_text,
            .label = "Visible child",
        }
    );
    auto hidden = std::make_shared<scene::NanControl>(foundation::NanSize(80.0F, 24.0F));
    hidden->set_semantics_composition(semantics::Composition::hidden);
    hidden->set_semantics_override(
        semantics::Properties {
            .role = semantics::Role::static_text,
            .label = "Hidden child",
        }
    );
    root->add_child(visible);
    root->add_child(hidden);

    scene::NanSceneTree tree;
    tree.set_root(root);
    REQUIRE(tree.semantics_dirty());
    REQUIRE(tree.update_semantics());
    REQUIRE_FALSE(tree.semantics_dirty());
    REQUIRE(tree.semantics_tree().roots.size() == 1);

    const auto& semantic_root = tree.semantics_tree().roots.front();
    REQUIRE(semantic_root.id == root->semantics_id());
    REQUIRE(semantic_root.properties.role == semantics::Role::generic);
    REQUIRE(semantic_root.properties.label == "Todo panel, Visible child");
    REQUIRE(semantic_root.children.empty());
    REQUIRE(tree.semantics_tree().find(visible->semantics_id()) == nullptr);
    REQUIRE_FALSE(tree.update_semantics());

    const auto revision = tree.semantics_tree().revision;
    visible->set_semantics_override(
        semantics::Properties {
            .role = semantics::Role::static_text,
            .label = "Updated child",
        }
    );
    REQUIRE(tree.semantics_dirty());
    REQUIRE(tree.update_semantics());
    REQUIRE(tree.semantics_tree().revision == revision + 1);
    REQUIRE(tree.semantics_tree().roots.front().properties.label == "Todo panel, Updated child");
}

TEST_CASE("semantics bounds follow the root viewport transform", "[scene][semantics][viewport]") {
    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(20.0F, 10.0F));
    root->set_semantics_override(
        semantics::Properties {.role = semantics::Role::generic, .label = "Viewport root"}
    );

    scene::NanSceneTree tree;
    tree.set_root(root);
    tree.set_semantics_transform(
        foundation::NanTransform2D {
            foundation::NanPoint(10.0F, 20.0F),
            0.0F,
            foundation::NanPoint(2.0F, 2.0F),
        }
    );
    REQUIRE(tree.update_semantics());
    REQUIRE(
        tree.semantics_tree().roots.front().bounds
        == foundation::NanRect::from_xywh(10.0F, 20.0F, 40.0F, 20.0F)
    );
}

namespace
{
    std::weak_ptr<scene::NanControl> g_self_removal_probe;
    bool g_alive_after_self_removal = false;

    /// Removes itself from the tree from inside its own input handler — the pattern a
    /// dropdown popup uses when a click selects an option and closes the popup.
    class SelfRemovingControl final: public scene::NanControl {
    public:
        explicit SelfRemovingControl(foundation::NanSize size): scene::NanControl(size) {}

        auto on_input(scene::InputEvent& event) -> bool override {
            if (event.type() != scene::EventType::mouse_button
                || !static_cast<scene::MouseButtonEvent&>(event).is_pressed())
            {
                return false;
            }
            if (auto* parent_node = parent(); parent_node != nullptr) {
                parent_node->remove_and_delete(*this);
            }
            g_alive_after_self_removal = !g_self_removal_probe.expired();
            event.accept();
            return true;
        }
    };
} // namespace

TEST_CASE("input dispatch pins the event path while handlers run", "[scene][input]") {
    auto root = std::make_shared<scene::NanControl>(foundation::NanSize(100.0F, 100.0F));
    g_self_removal_probe.reset();
    {
        // Only the parent owns the child, so removing it would destroy it immediately
        // unless the dispatch keeps the event path alive.
        auto child = std::make_shared<SelfRemovingControl>(foundation::NanSize(40.0F, 40.0F));
        root->add_child(child);
        g_self_removal_probe = child;
    }

    scene::NanSceneTree tree;
    tree.set_root(root);
    REQUIRE(tree.layout_root(foundation::NanSize(100.0F, 100.0F)) >= 1);

    g_alive_after_self_removal = false;
    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(10.0F, 10.0F),
        }
    );

    // A handler may remove nodes on the dispatch path; they must survive until the
    // event has finished bubbling, then be destroyed normally.
    REQUIRE(g_alive_after_self_removal);
    REQUIRE(g_self_removal_probe.expired());
}

TEST_CASE("focus follows the press and is not re-resolved on release", "[scene][input][focus]") {
    std::vector<std::string> trace;
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    auto field = std::make_shared<ProbeNode>(&trace, "field", true);
    const auto point = foundation::NanPoint(50.0F, 50.0F);
    field->set_position(point);
    root->add_child(field);

    scene::NanSceneTree tree;
    tree.set_root(root);

    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            point,
        }
    );
    REQUIRE(tree.focused_node() == field.get());

    // The press opened a floating layer, which is now the topmost node under the
    // pointer. Releasing over it must not hand focus to the layer: focus follows the
    // press, so a control that closes on focus loss survives its own click.
    auto layer = std::make_shared<ProbeNode>(&trace, "layer");
    layer->set_position(point);
    root->add_child(layer);
    REQUIRE(tree.hit_test(point) == layer.get());

    tree.dispatch_mouse_button(
        scene::MouseButtonEvent {
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::release,
            point,
        }
    );
    REQUIRE(tree.focused_node() == field.get());
    REQUIRE(count(trace, "field:focus_leave") == 0);
}

TEST_CASE("semantics::role_name maps every frozen Role deterministically", "[semantics][role]") {
    using semantics::Role;
    using semantics::role_name;

    struct RoleCase {
        Role role;
        std::string_view expected;
    };

    const RoleCase cases[] = {
        {Role::none, "none"},
        {Role::generic, "generic"},
        {Role::button, "button"},
        {Role::static_text, "static-text"},
        {Role::text_field, "text-field"},
        {Role::list, "list"},
        {Role::list_item, "list-item"},
        {Role::checkbox, "checkbox"},
        {Role::slider, "slider"},
        {Role::switch_control, "switch"},
        {Role::progress_bar, "progress-bar"},
        {Role::radio, "radio"},
        {Role::tab, "tab"},
        {Role::tooltip, "tooltip"},
        {Role::combobox, "combobox"},
        {Role::separator, "separator"},
        {Role::dialog, "dialog"},
        {Role::alert_dialog, "alertdialog"},
        {Role::table, "table"},
        {Role::row, "row"},
        {Role::column_header, "columnheader"},
        {Role::cell, "cell"},
        {Role::menu, "menu"},
        {Role::menu_item, "menu-item"},
        {Role::menu_item_checkbox, "menu-item-checkbox"},
        {Role::menu_item_radio, "menu-item-radio"},
        {Role::tree, "tree"},
        {Role::tree_item, "tree-item"},
        {Role::tab_list, "tab-list"},
        {Role::toggle, "toggle"},
        {Role::navigation, "navigation"},
        {Role::link, "link"},
        {Role::alert, "alert"},
    };

    // Guard against new enum values appended without updating this table.
    STATIC_REQUIRE(static_cast<std::size_t>(Role::alert) + 1U == std::size(cases));
    for (std::size_t i = 0; i < std::size(cases); ++i) {
        CHECK(static_cast<std::size_t>(cases[i].role) == i);
        CHECK(role_name(cases[i].role) == cases[i].expected);
    }
}

TEST_CASE("deferred add_child preserves insertion order on flush", "[scene][mutation][order]") {
    auto root = std::make_shared<scene::NanNode2D>();
    root->set_name("root");
    scene::NanSceneTree tree;
    tree.set_root(root);

    auto make_named = [](const char* name) {
        auto node = std::make_shared<scene::NanNode2D>();
        node->set_name(name);
        return node;
    };

    {
        auto phase = tree.enter_phase(scene::FramePhase::layout);
        root->add_child(make_named("first"));
        root->add_child(make_named("second"));
        root->add_child(make_named("third"));
    }
    tree.flush_tree_mutations();

    REQUIRE(root->child_count() == 3);
    CHECK(root->get_child(0)->name() == "first");
    CHECK(root->get_child(1)->name() == "second");
    CHECK(root->get_child(2)->name() == "third");
}

TEST_CASE("removing the input subtree releases all targets", "[scene][input][regression]") {
    class RemovingNode final: public ProbeNode {
    public:
        using ProbeNode::ProbeNode;
        auto on_input(scene::InputEvent& event) -> bool override {
            if (event.type() == scene::EventType::key) {
                parent()->parent()->remove_and_delete(*parent());
                return true;
            }
            return ProbeNode::on_input(event);
        }
    };
    std::vector<std::string> trace;
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    auto branch = std::make_shared<ProbeNode>(nullptr, "branch");
    auto child = std::make_shared<RemovingNode>(&trace, "child", true);
    branch->add_child(child);
    root->add_child(branch);
    scene::NanSceneTree tree;
    tree.set_root(root);
    tree.set_focus(child.get());
    tree.dispatch_mouse_move(scene::MouseMoveEvent(foundation::NanPoint(), foundation::NanPoint()));
    REQUIRE(tree.hovered_node() == child.get());
    tree.set_pointer_capture(child.get());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::enter, scene::KeyEvent::Action::press)
    );
    CHECK(tree.focused_node() == nullptr);
    CHECK(tree.hovered_node() == nullptr);
    CHECK(tree.pointer_capture() == nullptr);
    tree.dispatch_text_input(scene::TextInputEvent {"late"});
    CHECK(count(trace, "child:text:late") == 0);
}

TEST_CASE("leave handlers may remove the incoming target", "[scene][input][regression]") {
    class LeaveNode final: public ProbeNode {
    public:
        using ProbeNode::ProbeNode;
        auto on_input(scene::InputEvent& event) -> bool override {
            if (event.type() == scene::EventType::focus_leave
                || event.type() == scene::EventType::mouse_leave)
            {
                parent()->remove_and_delete(*parent()->get_child(1));
            }
            return false;
        }
    };
    std::vector<std::string> trace;
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    auto old = std::make_shared<LeaveNode>(nullptr, "old", true);
    auto next = std::make_shared<ProbeNode>(&trace, "next", true);
    next->set_position(foundation::NanPoint(50, 50));
    root->add_child(old);
    root->add_child(next);
    scene::NanSceneTree tree;
    tree.set_root(root);
    SECTION("focus") {
        tree.set_focus(old.get());
        tree.set_focus(next.get());
        CHECK(count(trace, "next:focus_enter") == 0);
        CHECK(count(trace, "next:focus_leave") == 0);
        CHECK(tree.focused_node() == nullptr);
    }
    SECTION("hover") {
        tree.dispatch_mouse_move(scene::MouseMoveEvent(old->position(), foundation::NanPoint()));
        tree.dispatch_mouse_move(scene::MouseMoveEvent(next->position(), foundation::NanPoint()));
        CHECK(count(trace, "next:hover_enter") == 0);
        CHECK(count(trace, "next:hover_leave") == 0);
        CHECK(tree.hovered_node() == nullptr);
    }
}

TEST_CASE(
    "semantic actions pin their source through self removal",
    "[scene][semantics][regression]"
) {
    class ActionNode final: public scene::NanControl {
    public:
        auto on_semantics_action(const semantics::ActionRequest&) -> bool override {
            const auto self = weak_from_this();
            parent()->remove_and_delete(*this);
            return !self.expired();
        }
    };
    auto root = std::make_shared<scene::NanControl>();
    auto node = std::make_shared<ActionNode>();
    node->set_semantics_override(
        {.role = semantics::Role::button, .actions = semantics::Action::activate}
    );
    const auto id = node->semantics_id();
    root->add_child(std::move(node));
    scene::NanSceneTree tree;
    tree.set_root(root);
    CHECK(tree.perform_semantics_action(id, {semantics::Action::activate}));
    CHECK_FALSE(tree.perform_semantics_action(id, {semantics::Action::activate}));
}

TEST_CASE(
    "queued removal does not follow a node into another tree",
    "[scene][delete][regression]"
) {
    scene::NanSceneTree first;
    scene::NanSceneTree second;
    auto source = std::make_shared<scene::NanControl>();
    auto target = std::make_shared<scene::NanControl>();
    auto child = std::make_shared<scene::NanControl>();
    source->add_child(child);
    first.set_root(source);
    second.set_root(target);
    first.queue_delete(*child);
    target->reparent(child);
    first.flush_deferred_deletes();
    CHECK(child->get_tree() == &second);
}

TEST_CASE("queued root deletion releases pointer capture", "[scene][delete][regression]") {
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    scene::NanSceneTree tree;
    tree.set_root(root);
    tree.set_pointer_capture(root.get());
    tree.queue_delete(*root);
    tree.flush_deferred_deletes();
    CHECK(tree.pointer_capture() == nullptr);
}

TEST_CASE("leaving a subtree cannot reclaim input during removal", "[scene][input][regression]") {
    class LeavingNode final: public ProbeNode {
    public:
        using ProbeNode::ProbeNode;
        auto on_input(scene::InputEvent& event) -> bool override {
            if (event.type() == scene::EventType::focus_leave) {
                get_tree()->set_focus(this);
                get_tree()->set_pointer_capture(this);
            }
            return false;
        }
    };
    auto root = std::make_shared<ProbeNode>(nullptr, "root");
    auto child = std::make_shared<LeavingNode>(nullptr, "child", true);
    root->add_child(child);
    scene::NanSceneTree tree;
    tree.set_root(root);
    tree.set_focus(child.get());
    REQUIRE(tree.focused_node() == child.get());
    SECTION("child") {
        root->remove_and_delete(*child);
    }
    SECTION("whole tree") {
        tree.set_root(nullptr);
    }
    CHECK(tree.focused_node() == nullptr);
    CHECK(tree.pointer_capture() == nullptr);
}

TEST_CASE(
    "queued root deletion survives focus_leave replacing the root",
    "[scene][delete][focus][regression]"
) {
    class SwapRootOnLeave final: public ProbeNode {
    public:
        std::shared_ptr<scene::NanNode2D> replacement;
        using ProbeNode::ProbeNode;
        auto on_input(scene::InputEvent& event) -> bool override {
            if (event.type() == scene::EventType::focus_leave && replacement != nullptr) {
                auto next = std::move(replacement);
                get_tree()->set_root(std::move(next));
            }
            return false;
        }
    };
    auto old_root = std::make_shared<SwapRootOnLeave>(nullptr, "old", true);
    auto new_root = std::make_shared<ProbeNode>(nullptr, "new", true);
    old_root->replacement = new_root;

    scene::NanSceneTree tree;
    tree.set_root(old_root);
    tree.set_focus(old_root.get());
    tree.queue_delete(*old_root);
    tree.flush_deferred_deletes();

    CHECK_FALSE(old_root->is_inside_tree());
    CHECK(tree.root() == new_root.get());
    CHECK(new_root->is_inside_tree());
}
