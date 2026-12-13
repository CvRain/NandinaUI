//
// Reactive-layer unit tests (Catch2 v3).
// Ported from the v2 Zig reactive test suite, adapted to the C++ API.
//

#include <catch2/catch_test_macros.hpp>

#include <nandina/reactive/reactive.hpp>

#include <memory>
#include <stdexcept>

using namespace nandina::reactive;

TEST_CASE("Signal basic get/set", "[reactive][signal]") {
    Graph g;
    Signal<int> s {g, 10};
    REQUIRE(s.get() == 10);
    s.set(42);
    REQUIRE(s.get() == 42);
}

TEST_CASE("Signal set with equal value does not bump version", "[reactive][signal]") {
    Graph g;
    Signal<int> s {g, 1};
    const auto v0 = s.source_version();
    s.set(1); // equal, ignored
    REQUIRE(s.source_version() == v0);
    s.set(2); // changed, bumps
    REQUIRE(s.source_version() == v0 + 1);
}

TEST_CASE("Signal update mutates in place", "[reactive][signal]") {
    Graph g;
    Signal<int> s {g, 0};
    s.update([](int& v) { v += 5; });
    REQUIRE(s.get() == 5);
}

TEST_CASE("ReadSignal is a read-only view", "[reactive][signal]") {
    Graph g;
    Signal<int> s {g, 7};
    auto ro = s.as_readonly();
    REQUIRE(ro.get() == 7);
    s.set(8);
    REQUIRE(ro.peek() == 8);
}

TEST_CASE(
    "Property applies changes once and exposes read-only observation",
    "[reactive][property]"
) {
    int applied = 0;
    int observed = 0;
    Property<int> property {1, [&applied](const int& value) { applied = value; }};
    auto readonly = property.as_readonly();
    auto subscription = readonly.observe([&observed](const int& value) { observed = value; });

    REQUIRE_FALSE(property.set(1));
    REQUIRE(applied == 0);
    REQUIRE(observed == 0);

    REQUIRE(property.set(2));
    REQUIRE(readonly.get() == 2);
    REQUIRE(applied == 2);
    REQUIRE(observed == 2);

    subscription.disconnect();
    REQUIRE(property.set(3));
    REQUIRE(applied == 3);
    REQUIRE(observed == 2);
}

TEST_CASE("Event subscriptions may disconnect while emitting", "[reactive][event]") {
    Event<int> event;
    int first = 0;
    int second = 0;
    Subscription second_subscription;
    auto first_subscription = event.subscribe([&](const int value) {
        first += value;
        second_subscription.disconnect();
    });
    second_subscription = event.subscribe([&](const int value) { second += value; });

    event.emit(2);
    event.emit(3);

    REQUIRE(first == 5);
    REQUIRE(second == 0);
    REQUIRE(event.subscriber_count() == 1);
}

TEST_CASE("Subscription may outlive its event", "[reactive][event]") {
    Subscription subscription;
    {
        Event<> event;
        subscription = event.subscribe([] {});
        REQUIRE(subscription.connected());
    }
    REQUIRE_NOTHROW(subscription.disconnect());
}

TEST_CASE("Property binding accepts signal and computed sources", "[reactive][property][binding]") {
    Graph graph;
    EffectScope scope {graph};
    Signal<int> source {graph, 2};
    auto* doubled = make_computed(graph, [&source] { return source.get() * 2; });
    Property<int> property {0};

    property.bind(scope, *doubled);
    REQUIRE(property.get() == 4);

    source.set(5);
    REQUIRE(property.get() == 10);

    scope.clear();
    source.set(7);
    REQUIRE(property.get() == 10);
}

TEST_CASE("Effect runs once on creation", "[reactive][effect]") {
    Graph g;
    int runs = 0;
    make_effect(g, [&] { ++runs; });
    REQUIRE(runs == 1);
}

TEST_CASE("Effect re-runs when a dependency changes", "[reactive][effect]") {
    Graph g;
    Signal<int> s {g, 0};
    int seen = 0;
    int runs = 0;
    make_effect(g, [&] {
        seen = s.get();
        ++runs;
    });

    REQUIRE(runs == 1);
    REQUIRE(seen == 0);

    s.set(5);
    REQUIRE(runs == 2);
    REQUIRE(seen == 5);

    s.set(5); // equal, no re-run
    REQUIRE(runs == 2);
}

TEST_CASE("Effect stops re-running after dispose", "[reactive][effect]") {
    Graph g;
    Signal<int> s {g, 0};
    int runs = 0;
    auto* e = make_effect(g, [&] {
        (void)s.get();
        ++runs;
    });

    REQUIRE(runs == 1);
    e->dispose();
    s.set(1);
    REQUIRE(runs == 1);
}

TEST_CASE("Computed derives lazily and caches", "[reactive][computed]") {
    Graph g;
    Signal<int> n {g, 0};
    int computes = 0;
    auto* c = make_computed(g, [&] {
        ++computes;
        return n.get();
    });

    REQUIRE(computes == 0); // not read yet, not computed
    REQUIRE(c->get() == 0);
    REQUIRE(computes == 1);
    (void)c->get(); // clean, reuse cache
    REQUIRE(computes == 1);

    n.set(1); // invalidated but not recomputed
    REQUIRE(computes == 1);
    REQUIRE(c->get() == 1); // recompute
    REQUIRE(computes == 2);
}

TEST_CASE("Computed chained dependency (computed depends on computed)", "[reactive][computed]") {
    Graph g;
    Signal<int> n {g, 2};
    auto* doubled = make_computed(g, [&] { return n.get() * 2; });
    auto* plus_one = make_computed(g, [&] { return doubled->get() + 1; });

    REQUIRE(plus_one->get() == 5); // 2*2+1
    n.set(10);
    REQUIRE(plus_one->get() == 21); // 10*2+1
}

TEST_CASE(
    "Effect depends on computed, re-runs when source changes",
    "[reactive][computed][effect]"
) {
    Graph g;
    Signal<int> n {g, 1};
    auto* doubled = make_computed(g, [&] { return n.get() * 2; });

    int seen = 0;
    int runs = 0;
    make_effect(g, [&] {
        seen = doubled->get();
        ++runs;
    });

    REQUIRE(runs == 1);
    REQUIRE(seen == 2);

    n.set(5);
    REQUIRE(runs == 2);
    REQUIRE(seen == 10);
}

TEST_CASE("Diamond dependency: effect runs once, no glitch", "[reactive][computed][diamond]") {
    Graph g;
    // a -> b, a -> c, (b,c) -> effect. Changing a should run the effect once.
    Signal<int> a {g, 1};
    auto* b = make_computed(g, [&] { return a.get() + 1; });
    auto* c = make_computed(g, [&] { return a.get() * 10; });

    int sum = 0;
    int runs = 0;
    make_effect(g, [&] {
        sum = b->get() + c->get();
        ++runs;
    });

    REQUIRE(runs == 1);
    REQUIRE(sum == 12); // (1+1) + (1*10)

    a.set(2);
    REQUIRE(runs == 2); // exactly once
    REQUIRE(sum == 23); // (2+1) + (2*10)
}

TEST_CASE(
    "Dynamic dependency: old dep stops triggering after branch switch",
    "[reactive][effect][dynamic]"
) {
    Graph g;
    Signal<bool> cond {g, true};
    Signal<int> a {g, 1};
    Signal<int> b {g, 100};

    int seen = 0;
    int runs = 0;
    make_effect(g, [&] {
        seen = cond.get() ? a.get() : b.get();
        ++runs;
    });

    REQUIRE(seen == 1);

    b.set(200); // currently depends on a, changing b should not trigger
    REQUIRE(runs == 1);

    cond.set(false); // switch to b branch
    REQUIRE(runs == 2);
    REQUIRE(seen == 200);

    a.set(5); // now depends on b, changing a should not trigger
    REQUIRE(runs == 2);

    b.set(300); // should trigger
    REQUIRE(runs == 3);
    REQUIRE(seen == 300);
}

TEST_CASE("batch merges multiple sets into one effect run", "[reactive][batch]") {
    Graph g;
    Signal<int> a {g, 0};
    Signal<int> b {g, 0};

    int sum = 0;
    int runs = 0;
    make_effect(g, [&] {
        sum = a.get() + b.get();
        ++runs;
    });
    REQUIRE(runs == 1);

    batch(g, [&] {
        a.set(10);
        b.set(20);
        REQUIRE(runs == 1); // effect not yet run inside batch
    });

    REQUIRE(runs == 2); // one run after batch exit
    REQUIRE(sum == 30);
}

TEST_CASE("nested batch flushes only at outermost exit", "[reactive][batch]") {
    Graph g;
    Signal<int> s {g, 0};
    int runs = 0;
    make_effect(g, [&] {
        (void)s.get();
        ++runs;
    });
    REQUIRE(runs == 1);

    batch(g, [&] {
        s.set(1);
        batch(g, [&] { s.set(2); });
        REQUIRE(runs == 1); // inner batch exit did not flush
    });

    REQUIRE(runs == 2);
}

TEST_CASE(
    "deferred effect scope keeps values synchronous and coalesces one wave",
    "[reactive][scheduler]"
) {
    Graph graph;
    Signal<int> first {graph, 0};
    Signal<int> second {graph, 0};
    int seen = 0;
    int runs = 0;
    make_effect(graph, [&] {
        seen = first.get() + second.get();
        ++runs;
    });

    auto deferred = graph.defer_effects();
    first.set(10);
    second.set(20);

    REQUIRE(first.peek() == 10);
    REQUIRE(second.peek() == 20);
    REQUIRE(runs == 1);
    REQUIRE(graph.has_pending_effects());

    deferred.commit();
    REQUIRE(runs == 2);
    REQUIRE(seen == 30);
    REQUIRE_FALSE(graph.has_pending_effects());
}

TEST_CASE(
    "property bindings update in the deferred reactive wave",
    "[reactive][scheduler][property]"
) {
    Graph graph;
    EffectScope scope {graph};
    Signal<int> source {graph, 1};
    Property<int> property {0};
    property.bind(scope, source);
    REQUIRE(property.get() == 1);

    auto deferred = graph.defer_effects();
    source.set(2);
    source.set(3);
    graph.flush();

    REQUIRE(source.peek() == 3);
    REQUIRE(property.get() == 1);
    deferred.commit();
    REQUIRE(property.get() == 3);
}

TEST_CASE(
    "deferred effect scopes and batches flush only at the outer tick",
    "[reactive][scheduler][batch]"
) {
    Graph graph;
    Signal<int> value {graph, 0};
    int runs = 0;
    make_effect(graph, [&] {
        (void)value.get();
        ++runs;
    });

    auto outer = graph.defer_effects();
    value.set(1);
    {
        auto inner = graph.defer_effects();
        batch(graph, [&] { value.set(2); });
        inner.commit();
    }
    REQUIRE(runs == 1);

    outer.commit();
    REQUIRE(runs == 2);
    REQUIRE(value.peek() == 2);
}

TEST_CASE("abandoned deferred effect scope restores automatic flushing", "[reactive][scheduler]") {
    Graph graph;
    Signal<int> value {graph, 0};
    int seen = 0;
    int runs = 0;
    make_effect(graph, [&] {
        seen = value.get();
        ++runs;
    });

    {
        auto deferred = graph.defer_effects();
        value.set(1);
    }
    REQUIRE(runs == 1);
    REQUIRE(graph.has_pending_effects());

    value.set(2);
    REQUIRE(runs == 2);
    REQUIRE(seen == 2);
    REQUIRE_FALSE(graph.has_pending_effects());
}

TEST_CASE("deferred effect commit restores scheduling after failure", "[reactive][scheduler]") {
    Graph graph;
    Signal<int> failing {graph, 0};
    Signal<int> healthy {graph, 0};
    int healthy_runs = 0;
    make_effect(graph, [&] {
        if (failing.get() == 1) {
            throw std::runtime_error("expected failure");
        }
    });
    make_effect(graph, [&] {
        (void)healthy.get();
        ++healthy_runs;
    });

    auto deferred = graph.defer_effects();
    failing.set(1);
    REQUIRE_THROWS_AS(deferred.commit(), std::runtime_error);
    REQUIRE_FALSE(graph.has_pending_effects());

    healthy.set(1);
    REQUIRE(healthy_runs == 2);
}

TEST_CASE("self-invalidating effects advance once per deferred wave", "[reactive][scheduler]") {
    Graph graph;
    Signal<int> value {graph, 0};
    int runs = 0;
    make_effect(graph, [&] {
        const auto current = value.get();
        ++runs;
        if (current < 2) {
            value.set(current + 1);
        }
    });

    REQUIRE(runs == 1);
    REQUIRE(value.peek() == 1);

    auto first_tick = graph.defer_effects();
    first_tick.commit();
    REQUIRE(runs == 2);
    REQUIRE(value.peek() == 2);
    REQUIRE(graph.has_pending_effects());

    auto second_tick = graph.defer_effects();
    second_tick.commit();
    REQUIRE(runs == 3);
    REQUIRE_FALSE(graph.has_pending_effects());
}

TEST_CASE(
    "self-invalidating effect is deferred to the next flush",
    "[reactive][effect][scheduler]"
) {
    Graph g;
    Signal<int> value {g, 0};
    int runs = 0;
    make_effect(g, [&] {
        const int current = value.get();
        ++runs;
        if (current < 2) {
            value.set(current + 1);
        }
    });

    REQUIRE(runs == 1);
    REQUIRE(value.peek() == 1);
    REQUIRE(g.has_pending_effects());

    g.flush();
    REQUIRE(runs == 2);
    REQUIRE(value.peek() == 2);
    REQUIRE(g.has_pending_effects());

    g.flush();
    REQUIRE(runs == 3);
    REQUIRE_FALSE(g.has_pending_effects());
}

TEST_CASE("effect failure restores graph scheduling state", "[reactive][effect][scheduler]") {
    Graph g;
    Signal<int> failing {g, 0};
    Signal<int> healthy {g, 0};
    int healthy_runs = 0;

    make_effect(g, [&] {
        if (failing.get() == 1) {
            throw std::runtime_error("expected failure");
        }
    });
    make_effect(g, [&] {
        (void)healthy.get();
        ++healthy_runs;
    });

    REQUIRE_THROWS_AS(failing.set(1), std::runtime_error);
    REQUIRE_FALSE(g.has_pending_effects());

    healthy.set(1);
    REQUIRE(healthy_runs == 2);
}

TEST_CASE("effect failure restores dependency tracking context", "[reactive][effect][scheduler]") {
    Graph graph;
    Signal<int> failing {graph, 0};
    Signal<int> unrelated {graph, 0};
    int runs = 0;

    make_effect(graph, [&] {
        ++runs;
        if (failing.get() == 1) {
            throw std::runtime_error("expected failure");
        }
    });

    REQUIRE_THROWS_AS(failing.set(1), std::runtime_error);
    (void)unrelated.get();
    unrelated.set(1);
    REQUIRE(runs == 2);
}

TEST_CASE("EffectScope clears all effects together", "[reactive][effect][scope]") {
    Graph g;
    Signal<int> s {g, 0};
    int runs_a = 0;
    int runs_b = 0;

    EffectScope scope {g};
    scope.add([&] {
        (void)s.get();
        ++runs_a;
    });
    scope.add([&] {
        (void)s.get();
        ++runs_b;
    });
    REQUIRE(scope.count() == 2);

    s.set(1);
    REQUIRE(runs_a == 2);
    REQUIRE(runs_b == 2);

    scope.clear();
    s.set(2);
    REQUIRE(runs_a == 2); // no re-run after clear
    REQUIRE(runs_b == 2);
}

TEST_CASE("ReactiveScope owns signals computed values and effects", "[reactive][scope]") {
    Graph g;
    int seen = 0;
    int runs = 0;
    Signal<int>* count = nullptr;

    {
        ReactiveScope scope {g};
        count = &scope.signal<int>(1);
        auto& doubled = scope.computed([&] { return count->get() * 2; });
        scope.effect([&] {
            seen = doubled.get();
            ++runs;
        });

        REQUIRE(scope.signal_count() == 1);
        REQUIRE(scope.computed_count() == 1);
        REQUIRE(scope.effect_count() == 1);
        REQUIRE(seen == 2);
        REQUIRE(runs == 1);

        count->set(3);
        REQUIRE(seen == 6);
        REQUIRE(runs == 2);

        scope.clear();
        REQUIRE(scope.signal_count() == 0);
        REQUIRE(scope.computed_count() == 0);
        REQUIRE(scope.effect_count() == 0);
    }
}

TEST_CASE("ReactiveScope disconnects owned event subscriptions", "[reactive][scope][event]") {
    Graph graph;
    Event<int> event;
    int observed = 0;

    ReactiveScope scope {graph};
    scope.connect(event, [&](const int value) { observed += value; });
    REQUIRE(scope.subscription_count() == 1);
    REQUIRE(event.subscriber_count() == 1);

    event.emit(3);
    REQUIRE(observed == 3);

    scope.clear();
    REQUIRE(scope.subscription_count() == 0);
    REQUIRE(event.subscriber_count() == 0);
    event.emit(4);
    REQUIRE(observed == 3);
}

TEST_CASE("Undisposed effect is released by Graph destruction", "[reactive][lifetime]") {
    // No leak / crash: effect and computed outlive their handles but the Graph
    // owns them and tears down cleanly. (Signal must outlive the Graph.)
    Graph g;
    Signal<int> s {g, 0};
    make_effect(g, [&] { (void)s.get(); });
    (void)make_computed(g, [&] { return s.get() + 1; });
    s.set(1);
    // Graph destructor runs here — must not crash.
}

TEST_CASE("creating an effect keeps deferred pending effects queued", "[reactive][graph]") {
    nandina::reactive::Graph graph;
    nandina::reactive::Signal<int> value(graph, 0);
    nandina::reactive::ReactiveScope scope(graph);

    int observed = -1;
    scope.effect([&value, &observed] { observed = value.get(); });
    REQUIRE(observed == 0);

    int other = 0;
    {
        auto deferred = graph.defer_effects();
        value.set(7);
        REQUIRE(observed == 0);
        // make_effect() runs its initial pass through Graph::run_effect_once().
        // That must not discard the deferred effect queued above.
        scope.effect([&value, &other] { other = value.peek(); });
        REQUIRE(observed == 0);
        deferred.commit();
    }
    REQUIRE(other == 7);
    REQUIRE(observed == 7);
}

TEST_CASE(
    "Property direct writes replace bindings even when equal",
    "[reactive][property][replacement]"
) {
    Graph graph;
    EffectScope scope(graph);
    Signal<int> source(graph, 2);
    Property<int> property(0);
    int changes = 0;
    auto watch = property.changed().subscribe([&](const int&) { ++changes; });
    property.bind(scope, source);
    REQUIRE(property.is_bound());
    REQUIRE(property.as_readonly().is_bound());
    REQUIRE(property.get() == 2);
    REQUIRE(changes == 1);
    REQUIRE_FALSE(property.set(2));
    REQUIRE_FALSE(property.is_bound());
    source.set(3);
    REQUIRE(property.get() == 2);
    REQUIRE(changes == 1);
    property.bind(scope, source);
    REQUIRE(property.get() == 3);
    property.unbind();
    source.set(4);
    REQUIRE(property.get() == 3);
    REQUIRE_FALSE(property.is_bound());
}

TEST_CASE(
    "Property replacement guards queued effects before reading sources",
    "[reactive][property][replacement]"
) {
    Graph graph;
    EffectScope scope(graph);
    Signal<int> first(graph, 1), second(graph, 10);
    struct Source {
        Signal<int>& signal;
        int reads = 0;
        auto get() -> const int& {
            ++reads;
            return signal.get();
        }
    } old {first}, current {second};
    Property<int> property(0);
    property.bind(scope, old);
    const auto old_reads = old.reads;
    auto deferred = graph.defer_effects();
    first.set(2);
    property.bind(scope, current);
    deferred.commit();
    REQUIRE(property.get() == 10);
    REQUIRE(old.reads == old_reads);
    second.set(20);
    REQUIRE(property.get() == 20);
    scope.clear();
    REQUIRE_FALSE(property.is_bound());
    second.set(30);
    REQUIRE(property.get() == 20);
}

TEST_CASE(
    "Property target destruction and scope generations stop bound callbacks",
    "[reactive][property][replacement]"
) {
    Graph graph;
    ReactiveScope scope(graph);
    auto& source = scope.signal_value(1);
    auto property = std::make_unique<Property<int>>(0);
    property->bind(scope, source);
    REQUIRE(property->get() == 1);
    auto deferred = graph.defer_effects();
    source.set(2);
    property.reset();
    REQUIRE_NOTHROW(deferred.commit());
    Property<int> retained(0);
    retained.bind(scope, source);
    REQUIRE(retained.is_bound());
    scope.clear(); // owns and destroys source after the effect
    REQUIRE_FALSE(retained.is_bound());
    auto& next = scope.signal_value(7);
    retained.bind(scope, next);
    REQUIRE(retained.get() == 7);
    REQUIRE(retained.is_bound());
}

TEST_CASE(
    "Property binding callbacks may directly replace their own write",
    "[reactive][property][replacement]"
) {
    Graph graph;
    EffectScope scope(graph);
    Signal<int> source(graph, 1);
    Property<int> property(0);
    auto watch = property.changed().subscribe([&](const int& value) {
        if (value == 2)
            property.set(99);
    });
    property.bind(scope, source);
    source.set(2);
    REQUIRE(property.get() == 99);
    REQUIRE_FALSE(property.is_bound());
    source.set(3);
    REQUIRE(property.get() == 99);
}

TEST_CASE(
    "Property failed initial bindings leave their last value unbound",
    "[reactive][property][replacement]"
) {
    Graph graph;
    EffectScope scope(graph);
    Signal<int> source(graph, 1);
    Property<int> property(0);
    property.bind(scope, source);
    struct Broken {
        auto get() -> const int& {
            throw std::runtime_error("source failure");
        }
    } broken;
    REQUIRE_THROWS_AS(property.bind(scope, broken), std::runtime_error);
    REQUIRE_FALSE(property.is_bound());
    source.set(2);
    REQUIRE(property.get() == 1);
    REQUIRE_FALSE(graph.has_pending_effects());
    property.bind(scope, source);
    REQUIRE(property.get() == 2);
    REQUIRE(property.is_bound());
}

TEST_CASE(
    "Property rechecks binding identity after evaluating a source",
    "[reactive][property][replacement]"
) {
    Graph graph;
    EffectScope scope(graph);
    Signal<int> signal(graph, 1);
    Property<int> property(0);
    struct Source {
        Signal<int>& signal;
        Property<int>& property;
        bool replace = false;
        auto get() -> const int& {
            const auto& value = signal.get();
            if (replace) {
                replace = false;
                property.set(99);
            }
            return value;
        }
    } source {signal, property};
    property.bind(scope, source);
    source.replace = true;
    signal.set(2);
    REQUIRE(property.get() == 99);
    REQUIRE_FALSE(property.is_bound());
}

TEST_CASE(
    "clearing an old Property scope does not cancel the replacement scope",
    "[reactive][property][replacement]"
) {
    Graph graph;
    EffectScope first_scope(graph), second_scope(graph);
    Signal<int> first(graph, 1), second(graph, 2);
    Property<int> property(0);
    property.bind(first_scope, first);
    property.bind(second_scope, second);
    first_scope.clear();
    REQUIRE(property.is_bound());
    second.set(3);
    REQUIRE(property.get() == 3);
    second_scope.clear();
    REQUIRE_FALSE(property.is_bound());
    REQUIRE(property.get() == 3);
}

TEST_CASE(
    "scope owns one non-reactive service per exact type and generation",
    "[reactive][scope][own]"
) {
    Graph graph;
    ReactiveScope scope(graph);
    struct First {
        int value;
        explicit First(int initial): value(initial) {}
    };
    struct Second {
        int value;
        explicit Second(int initial): value(initial) {}
    };
    auto& first = scope.own<First>(1);
    CHECK(&first == &scope.own<First>(9));
    CHECK(first.value == 1);
    CHECK(scope.own<Second>(4).value == 4);
    scope.clear();
    CHECK(scope.own<First>(7).value == 7);
}

TEST_CASE(
    "scope releases services after reactors and before owned signals",
    "[reactive][scope][own]"
) {
    Graph graph;
    ReactiveScope scope(graph);
    auto& source = scope.signal_value(3);
    int runs = 0;
    scope.effect([&] {
        (void)source.get();
        ++runs;
    });
    struct Service {
        Signal<int>& source;
        std::weak_ptr<void> generation;
        bool& released;
        Service(Signal<int>& value, std::weak_ptr<void> lifetime, bool& flag):
            source(value),
            generation(std::move(lifetime)),
            released(flag) {}
        ~Service() {
            CHECK(generation.expired());
            CHECK(source.peek() == 3);
            source.set(8); // Signals are alive; scope reactors must already be gone.
            released = true;
        }
    };
    bool released = false;
    (void)scope.own<Service>(source, scope.lifetime(), released);
    scope.clear();
    CHECK(released);
    CHECK(runs == 1);
}

TEST_CASE("failed service construction leaves the scope usable", "[reactive][scope][own]") {
    Graph graph;
    ReactiveScope scope(graph);
    struct Service {
        explicit Service(bool fail) {
            if (fail) {
                throw std::runtime_error("construction failure");
            }
        }
    };
    CHECK_THROWS_AS(scope.own<Service>(true), std::runtime_error);
    REQUIRE_NOTHROW(scope.own<Service>(false));
    REQUIRE_NOTHROW(scope.clear());
}

TEST_CASE(
    "disposing the running effect preserves its queued successor",
    "[reactive][effect][regression][queue]"
) {
    Graph graph;
    Signal<int> value(graph, 0);
    Effect* first = nullptr;
    first = make_effect(graph, [&] {
        if (value.get() == 1) {
            first->dispose();
        }
    });
    int seen = 0;
    make_effect(graph, [&] { seen = value.get(); });
    value.set(1);
    REQUIRE(seen == 1);
    value.set(2);
    REQUIRE(seen == 2);
}

TEST_CASE(
    "scope teardown keeps the active callback alive without tracking later reads",
    "[reactive][scope][regression][active]"
) {
    Graph graph;
    Signal<int> value(graph, 0);
    Signal<int> other(graph, 0);
    auto scope = std::make_unique<ReactiveScope>(graph);
    std::weak_ptr<int> capture;
    int runs = 0;
    scope->effect([&, owned = std::make_shared<int>(42)] {
        capture = owned;
        ++runs;
        if (value.get() == 1) {
            scope.reset();
            REQUIRE_FALSE(capture.expired());
            (void)other.get();
        }
    });
    value.set(1);
    REQUIRE(capture.expired());
    other.set(1);
    REQUIRE(runs == 2);
}

TEST_CASE("scopes forget explicitly disposed handles", "[reactive][scope][regression][handles]") {
    Graph graph;
    EffectScope effects(graph);
    ReactiveScope scope(graph);
    effects.add([] {})->dispose();
    scope.effect([] {}).dispose();
    scope.computed([] { return 1; }).dispose();
    CHECK(effects.count() == 0);
    CHECK(scope.effect_count() == 0);
    CHECK(scope.computed_count() == 0);
    int runs = 0;
    Signal<int> value(graph, 0);
    make_effect(graph, [&] { runs += value.get(); });
    scope.clear();
    effects.clear();
    value.set(1);
    REQUIRE(runs == 1);
}

TEST_CASE(
    "effect installation cannot outlive its scope generation",
    "[reactive][scope][regression][install]"
) {
    Graph graph;
    Signal<int> value(graph, 0);
    int runs = 0;
    ReactiveScope scope(graph);
    REQUIRE_THROWS_AS(
        scope.effect([&] {
            (void)value.get();
            ++runs;
            scope.clear();
        }),
        std::logic_error
    );
    REQUIRE(scope.effect_count() == 0);
    value.set(1);
    REQUIRE(runs == 1);
}

TEST_CASE(
    "initial callback may destroy its EffectScope",
    "[reactive][scope][regression][destroy]"
) {
    Graph graph;
    auto scope = std::make_unique<EffectScope>(graph);
    REQUIRE_THROWS_AS(scope->add([&] { scope.reset(); }), std::logic_error);
}

TEST_CASE(
    "computed disposed during evaluation cannot return a dangling reference",
    "[reactive][computed][regression][dispose]"
) {
    Graph graph;
    ReactiveScope scope(graph);
    auto& derived = scope.computed([&] {
        scope.clear();
        return 7;
    });
    REQUIRE_THROWS_AS((void)derived.get(), std::logic_error);
    REQUIRE(scope.computed_count() == 0);
}

TEST_CASE(
    "failed computed reads retry and keep notifying downstream",
    "[reactive][computed][regression][retry]"
) {
    Graph graph;
    Signal<int> value(graph, 1);
    auto* doubled = make_computed(graph, [&] {
        if (value.get() < 0) {
            throw std::runtime_error("negative");
        }
        return value.get() * 2;
    });
    int seen = 0;
    make_effect(graph, [&] { seen = doubled->get(); });
    REQUIRE_THROWS_AS(value.set(-1), std::runtime_error);
    CHECK_THROWS_AS((void)doubled->peek(), std::runtime_error);
    value.set(3);
    REQUIRE(seen == 6);
}

TEST_CASE(
    "failed flush re-arms skipped direct and derived effects and next wave",
    "[reactive][scheduler][regression][rearm]"
) {
    Graph graph;
    Signal<int> value(graph, 0);
    int direct = 0, derived = 0, feedback = 0;
    auto* doubled = make_computed(graph, [&] { return value.get() * 2; });
    make_effect(graph, [&] {
        feedback = value.get();
        if (feedback == 1) {
            value.set(2);
            throw std::runtime_error("stop wave");
        }
    });
    make_effect(graph, [&] { direct = value.get(); });
    make_effect(graph, [&] { derived = doubled->get(); });
    REQUIRE_THROWS_AS(value.set(1), std::runtime_error);
    REQUIRE_FALSE(graph.has_pending_effects());
    REQUIRE(direct == 0);
    REQUIRE(derived == 0);
    value.set(3);
    CHECK(direct == 3);
    CHECK(derived == 6);
    CHECK(feedback == 3);
}

TEST_CASE(
    "batch exit propagates an effect exception and restores scheduling",
    "[reactive][batch][regression][exit]"
) {
    Graph graph;
    Signal<int> value(graph, 0);
    int seen = 0;
    make_effect(graph, [&] {
        if (value.get() == 1) {
            throw std::runtime_error("flush");
        }
        seen = value.get();
    });
    REQUIRE_THROWS_AS(
        batch(graph, [&] { batch(graph, [&] { value.set(1); }); }),
        std::runtime_error
    );
    value.set(2);
    REQUIRE(seen == 2);
}

TEST_CASE(
    "batch preserves the body error when exit also throws",
    "[reactive][batch][regression][unwind]"
) {
    Graph graph;
    Signal<int> value(graph, 0);
    make_effect(graph, [&] {
        if (value.get() == 1) {
            throw std::runtime_error("flush");
        }
    });
    REQUIRE_THROWS_AS(
        batch(
            graph,
            [&] {
                value.set(1);
                throw std::logic_error("body");
            }
        ),
        std::logic_error
    );
    REQUIRE_FALSE(graph.has_pending_effects());
    REQUIRE_NOTHROW(value.set(2));
}

TEST_CASE(
    "destroying the last event owner stops the current emission",
    "[reactive][event][regression][last-owner]"
) {
    auto event = std::make_unique<Event<>>();
    int calls = 0;
    auto first = event->subscribe([&] { event.reset(); });
    auto second = event->subscribe([&] { ++calls; });
    event->emit();
    REQUIRE(calls == 0);
}

TEST_CASE(
    "event snapshots preserve handler state across nested emission",
    "[reactive][event][regression][snapshot]"
) {
    Event<> event;
    Subscription late;
    int seen = 0;
    int added = 0;
    auto first = event.subscribe([&, count = 0]() mutable {
        seen = ++count;
        if (!late.connected()) {
            late = event.subscribe([&] { ++added; });
            event.emit();
        }
    });
    event.emit();
    REQUIRE(added == 1);
    REQUIRE(seen == 2);
}

TEST_CASE(
    "property apply may release the target before change notification",
    "[reactive][property][regression][apply]"
) {
    std::unique_ptr<Property<int>> property;
    property = std::make_unique<Property<int>>(0, [&](const int&) { property.reset(); });
    int calls = 0;
    auto watch = property->changed().subscribe([&](const int&) { ++calls; });
    REQUIRE(property->set(1));
    REQUIRE(calls == 0);
}

TEST_CASE(
    "computed writes cannot flush a subscriber against an unfinished cache",
    "[reactive][computed][regression][pull]"
) {
    Graph graph;
    Signal<int> source(graph, 0);
    Signal<int> trigger(graph, 0);
    auto* derived = make_computed(graph, [&] {
        const auto current = source.get();
        if (current == 1) {
            trigger.set(1);
        }
        return current + 10;
    });
    int seen = 0;
    make_effect(graph, [&] {
        (void)trigger.get();
        seen = derived->get();
    });
    {
        auto deferred = graph.defer_effects();
        source.set(1);
    }
    REQUIRE(derived->peek() == 11);
    REQUIRE(seen == 11);
}

TEST_CASE(
    "subscription reflects the lifetime of shared event owners",
    "[reactive][event][regression][connected]"
) {
    Subscription token;
    {
        Event<> event;
        token = event.subscribe([] {});
        auto copy = event;
        event = Event<> {};
        REQUIRE(token.connected());
    }
    REQUIRE_FALSE(token.connected());
}

TEST_CASE(
    "failed initial run leaves nested feedback schedulable",
    "[reactive][scheduler][regression][nested]"
) {
    Graph graph;
    Signal<int> value(graph, 0);
    int seen = -1;
    REQUIRE_THROWS_AS(
        make_effect(
            graph,
            [&] {
                make_effect(graph, [&] {
                    seen = value.get();
                    if (seen == 0) {
                        value.set(1);
                    }
                });
                throw std::runtime_error("initial");
            }
        ),
        std::runtime_error
    );
    value.set(2);
    REQUIRE(seen == 2);
}

TEST_CASE(
    "recursive computed read cannot publish an unfinished result",
    "[reactive][computed][regression][cycle]"
) {
    Graph graph;
    Signal<bool> loop(graph, true);
    Computed<int>* value = nullptr;
    value = make_computed(graph, [&] { return loop.get() ? value->get() + 1 : 7; });
    REQUIRE_THROWS_AS((void)value->get(), std::logic_error);
    loop.set(false);
    REQUIRE(value->get() == 7);
}

TEST_CASE(
    "property observers retain their change argument across nested writes",
    "[reactive][property][regression][argument]"
) {
    Property<int> property(0);
    auto watch = property.changed().subscribe([&](const int& value) {
        if (value == 1) {
            property.set(2);
            REQUIRE(value == 1);
        }
    });
    REQUIRE(property.set(1));
    REQUIRE(property.get() == 2);
}

TEST_CASE(
    "computed cleans deferred flush on throw and rejects disposed reads during flush",
    "[reactive][computed][regression]"
) {
    Graph graph;

    // 1. Throwing after writing a signal drains pending effects and clears flush_requested_.
    Signal<int> side(graph, 0);
    int seen = 0;
    auto* watcher = make_effect(graph, [&] { seen = side.get(); });
    (void)watcher;
    REQUIRE(seen == 0);

    auto* throwing = make_computed(graph, [&]() -> int {
        side.set(42);
        throw std::runtime_error("boom");
    });
    REQUIRE_THROWS_AS((void)throwing->get(), std::runtime_error);
    CHECK_FALSE(graph.has_pending_effects());
    CHECK(seen == 42);

    // 2. Disposed computed throws if read during its own deferred flush.
    Signal<int> trigger(graph, 0);
    Computed<int>* target = nullptr;
    bool read_threw = false;
    auto* disposer = make_effect(graph, [&] {
        if (trigger.get() == 1 && target != nullptr) {
            target->dispose();
            try {
                (void)target->get();
            }
            catch (const std::logic_error&) {
                read_threw = true;
            }
        }
    });
    (void)disposer;
    target = make_computed(graph, [&]() -> int {
        trigger.set(1);
        return 9;
    });
    REQUIRE_THROWS_AS((void)target->get(), std::logic_error);
    CHECK(read_threw);
}
