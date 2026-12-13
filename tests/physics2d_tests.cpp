#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <nandina/physics2d/physics_world2d.hpp>
#include <nandina/scene/node2d.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/widget/authoring.hpp>

#include <limits>
#include <stdexcept>

using namespace nandina;

TEST_CASE("PhysicsWorld2D validates configuration and converts units", "[physics2d]") {
    REQUIRE_THROWS_AS(
        physics2d::PhysicsWorld2D(physics2d::PhysicsWorldConfig {.pixels_per_meter = 0.0F}),
        std::invalid_argument
    );

    physics2d::PhysicsWorld2D world(
        physics2d::PhysicsWorldConfig {
            .gravity = foundation::NanPoint::zero(),
            .pixels_per_meter = 50.0F,
        }
    );
    REQUIRE(
        world.pixels_to_meters(foundation::NanPoint(100.0F, 25.0F))
        == foundation::NanPoint(2.0F, 0.5F)
    );
    REQUIRE(
        world.meters_to_pixels(foundation::NanPoint(2.0F, 0.5F))
        == foundation::NanPoint(100.0F, 25.0F)
    );
}

TEST_CASE("authoring configures the concrete physics world", "[physics2d][authoring]") {
    int events = 0;
    auto world = widget::authoring::from(
                     physics2d::PhysicsWorld2D::create(
                         physics2d::PhysicsWorldConfig {
                             .gravity = foundation::NanPoint::zero(),
                             .pixels_per_meter = 40.0F,
                         }
                     )
    )
                     .configure([&](physics2d::PhysicsWorld2D& value) {
                         value.set_event_handler([&](const auto&) { ++events; });
                     })
                     .build();

    static_assert(std::same_as<decltype(world), std::shared_ptr<physics2d::PhysicsWorld2D>>);
    REQUIRE(world->config().pixels_per_meter == Catch::Approx(40.0F));
    REQUIRE(events == 0);
}

TEST_CASE("PhysicsWorld2D uses deterministic fixed steps and caps catch-up", "[physics2d]") {
    physics2d::PhysicsWorld2D world(
        physics2d::PhysicsWorldConfig {
            .gravity = foundation::NanPoint::zero(),
            .fixed_timestep = 0.1F,
            .substeps = 1,
            .max_steps_per_tick = 2,
        }
    );

    REQUIRE(world.step(0.05F) == 0);
    REQUIRE(world.step(0.05F) == 1);
    REQUIRE(world.total_steps() == 1);
    REQUIRE(world.step(0.35F) == 2);
    REQUIRE(world.total_steps() == 3);
    REQUIRE(world.accumulator() < world.config().fixed_timestep);
}

TEST_CASE("dynamic bodies drive bound scene nodes after physics phase", "[physics2d][scene]") {
    auto root = std::make_shared<scene::NanNode2D>();
    root->set_rotation(0.25F);
    auto visual = std::make_shared<scene::NanNode2D>();
    auto world = physics2d::PhysicsWorld2D::create(
        physics2d::PhysicsWorldConfig {
            .gravity = foundation::NanPoint::zero(),
            .pixels_per_meter = 100.0F,
            .fixed_timestep = 0.1F,
            .substeps = 1,
        }
    );
    root->add_child(visual);
    root->add_child(world);
    auto body = world->create_body(
        physics2d::PhysicsBodyDef {
            .type = physics2d::PhysicsBodyType::dynamic_body,
            .position = foundation::NanPoint(10.0F, 20.0F),
            .visual = visual,
        }
    );
    body->set_position(foundation::NanPoint(110.0F, 20.0F));
    body->set_rotation(0.75F);
    scene::NanSceneTree tree;
    tree.set_root(root);

    {
        auto phase = tree.enter_phase(scene::FramePhase::physics);
        tree.physics_step(0.1F);
    }

    REQUIRE(body->position().get_x() == Catch::Approx(110.0F).margin(0.01F));
    REQUIRE(visual->global_position().get_x() == Catch::Approx(110.0F).margin(0.01F));
    REQUIRE(visual->global_position().get_y() == Catch::Approx(20.0F).margin(0.01F));
    REQUIRE(visual->global_rotation() == Catch::Approx(0.75F).margin(0.001F));
}

TEST_CASE("kinematic bodies take authoritative transforms from scene state", "[physics2d][scene]") {
    auto visual = std::make_shared<scene::NanNode2D>();
    visual->set_position(foundation::NanPoint(240.0F, 80.0F));
    auto world = physics2d::PhysicsWorld2D::create(
        physics2d::PhysicsWorldConfig {
            .gravity = foundation::NanPoint::zero(),
            .pixels_per_meter = 80.0F,
            .fixed_timestep = 0.1F,
            .substeps = 1,
        }
    );
    auto body = world->create_body(
        physics2d::PhysicsBodyDef {
            .type = physics2d::PhysicsBodyType::kinematic_body,
            .visual = visual,
        }
    );

    REQUIRE(world->step(0.1F) == 1);
    REQUIRE(body->position().get_x() == Catch::Approx(240.0F).margin(0.01F));
    REQUIRE(body->position().get_y() == Catch::Approx(80.0F).margin(0.01F));
}

TEST_CASE("body and world teardown invalidate external handles", "[physics2d][lifecycle]") {
    auto world = physics2d::PhysicsWorld2D::create(
        physics2d::PhysicsWorldConfig {.gravity = foundation::NanPoint::zero()}
    );
    auto first = world->create_body();
    auto second = world->create_body({.type = physics2d::PhysicsBodyType::dynamic_body});
    auto second_shape = second->create_circle(6.0F);
    REQUIRE(world->body_count() == 2);
    REQUIRE(second_shape->valid());
    REQUIRE(second_shape->body() == second.get());

    world->destroy_body(*first);
    REQUIRE_FALSE(first->valid());
    REQUIRE(world->body_count() == 1);

    second.reset();
    world.reset();
    // Creating a second world reuses Box2D world slot 0; orphaned shapes from the destroyed world
    // must stay invalid and clear their raw world/body pointers rather than aliasing the new world.
    auto next_world = physics2d::PhysicsWorld2D::create(
        physics2d::PhysicsWorldConfig {.gravity = foundation::NanPoint::zero()}
    );
    auto next_body = next_world->create_body({.type = physics2d::PhysicsBodyType::dynamic_body});
    auto next_shape = next_body->create_circle(6.0F);
    REQUIRE(next_shape->valid());

    REQUIRE_FALSE(second_shape->valid());
    REQUIRE(second_shape->body() == nullptr);
    REQUIRE_THROWS_AS(second_shape->filter(), std::logic_error);
}

TEST_CASE("box and circle shapes expose filter and sensor contracts", "[physics2d][shape]") {
    auto world = physics2d::PhysicsWorld2D::create(
        physics2d::PhysicsWorldConfig {.gravity = foundation::NanPoint::zero()}
    );
    auto body = world->create_body({.type = physics2d::PhysicsBodyType::dynamic_body});
    auto box = body->create_box(
        foundation::NanSize(20.0F, 30.0F),
        {
            .density = 2.0F,
            .filter = {.category = 2, .mask = 4, .group = -1},
        }
    );
    auto circle = body->create_circle(5.0F, {.sensor = true});

    REQUIRE(body->shape_count() == 2);
    REQUIRE(box->type() == physics2d::PhysicsShapeType::box);
    REQUIRE_FALSE(box->sensor());
    REQUIRE(circle->type() == physics2d::PhysicsShapeType::circle);
    REQUIRE(circle->sensor());
    REQUIRE(box->filter().category == 2);
    REQUIRE(box->filter().mask == 4);
    REQUIRE(box->filter().group == -1);

    body->destroy_shape(*box);
    REQUIRE_FALSE(box->valid());
    REQUIRE(body->shape_count() == 1);
}

TEST_CASE(
    "sensor events are snapshotted and shape destruction is deferred",
    "[physics2d][events]"
) {
    auto world = physics2d::PhysicsWorld2D::create(
        physics2d::PhysicsWorldConfig {
            .gravity = foundation::NanPoint::zero(),
            .fixed_timestep = 1.0F / 60.0F,
            .substeps = 2,
        }
    );
    auto sensor_body = world->create_body({.type = physics2d::PhysicsBodyType::static_body});
    auto visitor_body = world->create_body({
        .type = physics2d::PhysicsBodyType::dynamic_body,
        .position = foundation::NanPoint(5.0F, 0.0F),
    });
    auto sensor = sensor_body->create_circle(10.0F, {.sensor = true});
    auto visitor = visitor_body->create_circle(5.0F);
    std::size_t callbacks = 0;
    world->set_event_handler([&](const physics2d::PhysicsTouchEvent& event) {
        ++callbacks;
        if (event.kind == physics2d::PhysicsTouchKind::sensor_begin) {
            sensor_body->destroy_shape(*sensor);
        }
    });

    REQUIRE(world->step(1.0F / 60.0F) == 1);
    REQUIRE(callbacks >= 1);
    REQUIRE_FALSE(sensor->valid());
    REQUIRE_FALSE(world->events().empty());
    REQUIRE(world->events().front().first != nullptr);
    REQUIRE(world->events().front().second != nullptr);
    REQUIRE(visitor->valid());
}

TEST_CASE("dynamic shape bodies respond to gravity", "[physics2d][simulation]") {
    auto world = physics2d::PhysicsWorld2D::create(
        physics2d::PhysicsWorldConfig {
            .gravity = foundation::NanPoint(0.0F, 1000.0F),
            .fixed_timestep = 0.1F,
            .substeps = 4,
        }
    );
    auto body = world->create_body({
        .type = physics2d::PhysicsBodyType::dynamic_body,
        .position = foundation::NanPoint(0.0F, 0.0F),
    });
    (void)body->create_circle(5.0F);
    REQUIRE(world->step(0.1F) == 1);
    REQUIRE(body->position().get_y() > 0.0F);
}

namespace
{
    using foundation::NanPoint;
    using foundation::NanRect;
    using foundation::NanSize;
    using physics2d::PhysicsBodyType;
    using physics2d::PhysicsJointType;
    using physics2d::PhysicsWorld2D;

    constexpr auto INF = std::numeric_limits<float>::infinity();
    constexpr auto NOT_A_NUMBER = std::numeric_limits<float>::quiet_NaN();

    auto unit_box(PhysicsWorld2D& world, NanPoint position = NanPoint::zero())
        -> std::shared_ptr<physics2d::PhysicsBody2D> {
        auto body =
            world.create_body({.type = PhysicsBodyType::dynamic_body, .position = position});
        const auto side = world.config().pixels_per_meter;
        body->create_box(NanSize(side, side));
        return body;
    }

    void advance(PhysicsWorld2D& world, int frames) {
        for (int i = 0; i < frames; ++i) {
            world.step(world.config().fixed_timestep);
        }
    }
} // namespace

TEST_CASE("Forces and impulses use pixel lengths and world lever arms", "[physics2d][forces]") {
    PhysicsWorld2D world(
        {.gravity = NanPoint::zero(), .pixels_per_meter = 50, .fixed_timestep = 0.1F, .substeps = 1}
    );
    const auto body = unit_box(world, NanPoint(100, 150));
    REQUIRE(body->mass() == Catch::Approx(1));
    CHECK(body->gravity_scale() == 1);
    // A 1 m square has inertia 1/6 kg·m². A 25 px lever arm is 0.5 m.
    SECTION("instant velocity change") {
        body->apply_linear_impulse_to_center(NanPoint(0, 50));
        CHECK(body->linear_velocity().get_y() == Catch::Approx(50));
        CHECK(body->angular_velocity() == 0);
        body->apply_linear_impulse(NanPoint(0, 50), NanPoint(125, 150));
        CHECK(body->linear_velocity().get_y() == Catch::Approx(100));
        CHECK(body->angular_velocity() == Catch::Approx(3));
        body->apply_angular_impulse(-2500);
        CHECK(body->angular_velocity() == Catch::Approx(-3));
    }
    SECTION("forces integrate for one step") {
        body->apply_force_to_center(NanPoint(100, 0));
        body->apply_force(NanPoint(0, 50), NanPoint(125, 150));
        CHECK(body->linear_velocity() == NanPoint::zero());
        advance(world, 1);
        CHECK(body->linear_velocity().get_x() == Catch::Approx(10));
        CHECK(body->linear_velocity().get_y() == Catch::Approx(5));
        CHECK(body->angular_velocity() == Catch::Approx(0.3F));
        body->apply_torque(-2500);
        advance(world, 1);
        CHECK(body->linear_velocity().get_x() == Catch::Approx(10));
        CHECK(body->angular_velocity() == Catch::Approx(-0.3F));
    }
    SECTION("sleeping bodies honor wake") {
        advance(world, 12);
        body->apply_linear_impulse_to_center(NanPoint(50, 0), false);
        CHECK(body->linear_velocity() == NanPoint::zero());
        body->apply_linear_impulse_to_center(NanPoint(50, 0));
        CHECK(body->linear_velocity().get_x() == Catch::Approx(50));
    }
}

TEST_CASE("Damping and gravity scale affect fixed steps", "[physics2d][damping]") {
    PhysicsWorld2D world({.gravity = NanPoint(0, 100), .fixed_timestep = 0.1F, .substeps = 1});
    const auto body = world.create_body(
        {.type = PhysicsBodyType::dynamic_body,
         .linear_velocity = NanPoint(80, 0),
         .angular_velocity = 6,
         .linear_damping = 10,
         .angular_damping = 20,
         .gravity_scale = -2}
    );
    body->create_box(NanSize(100, 100));
    CHECK(body->gravity_scale() == -2);
    advance(world, 1);
    CHECK(body->linear_velocity().get_x() == Catch::Approx(40));
    CHECK(body->linear_velocity().get_y() == Catch::Approx(-20));
    CHECK(body->angular_velocity() == Catch::Approx(2));
    body->set_gravity_scale(0);
    body->set_linear_damping(0);
    body->set_angular_velocity(-4);
    body->set_angular_damping(10);
    advance(world, 1);
    CHECK(body->linear_velocity().get_x() == Catch::Approx(40));
    CHECK(body->linear_velocity().get_y() == Catch::Approx(-20));
    CHECK(body->angular_velocity() == Catch::Approx(-2));
}

TEST_CASE(
    "Body inputs reject invalid numbers and expired handles",
    "[physics2d][body][validation]"
) {
    const NanPoint bad(INF, 0);
    const auto zero = NanPoint::zero();
    REQUIRE_THROWS_AS(
        PhysicsWorld2D(physics2d::PhysicsWorldConfig {.gravity = bad}),
        std::invalid_argument
    );
    PhysicsWorld2D world;
    CHECK_THROWS_AS(world.create_body({.position = bad}), std::invalid_argument);
    CHECK_THROWS_AS(world.create_body({.rotation = NOT_A_NUMBER}), std::invalid_argument);
    CHECK_THROWS_AS(world.create_body({.linear_velocity = bad}), std::invalid_argument);
    CHECK_THROWS_AS(world.create_body({.angular_velocity = INF}), std::invalid_argument);
    CHECK_THROWS_AS(world.create_body({.linear_damping = -1}), std::invalid_argument);
    CHECK_THROWS_AS(world.create_body({.angular_damping = NOT_A_NUMBER}), std::invalid_argument);
    CHECK_THROWS_AS(world.create_body({.gravity_scale = INF}), std::invalid_argument);
    CHECK(world.body_count() == 0);
    const auto body = unit_box(world);
    CHECK_THROWS_AS(body->set_position(bad), std::invalid_argument);
    CHECK_THROWS_AS(body->set_rotation(INF), std::invalid_argument);
    CHECK_THROWS_AS(body->set_linear_velocity(bad), std::invalid_argument);
    CHECK_THROWS_AS(body->set_angular_velocity(NOT_A_NUMBER), std::invalid_argument);
    CHECK_THROWS_AS(body->set_linear_damping(-1), std::invalid_argument);
    CHECK_THROWS_AS(body->set_angular_damping(INF), std::invalid_argument);
    CHECK_THROWS_AS(body->set_gravity_scale(NOT_A_NUMBER), std::invalid_argument);
    CHECK_THROWS_AS(body->apply_force(bad, zero), std::invalid_argument);
    CHECK_THROWS_AS(body->apply_force(zero, bad), std::invalid_argument);
    CHECK_THROWS_AS(body->apply_force_to_center(bad), std::invalid_argument);
    CHECK_THROWS_AS(body->apply_linear_impulse(zero, bad), std::invalid_argument);
    CHECK_THROWS_AS(body->apply_linear_impulse(bad, zero), std::invalid_argument);
    CHECK_THROWS_AS(body->apply_linear_impulse_to_center(bad), std::invalid_argument);
    CHECK_THROWS_AS(body->apply_torque(INF), std::invalid_argument);
    CHECK_THROWS_AS(body->apply_angular_impulse(NOT_A_NUMBER), std::invalid_argument);
    world.destroy_body(*body);
    CHECK_THROWS_AS(body->mass(), std::logic_error);
    CHECK_THROWS_AS(body->angular_velocity(), std::logic_error);
    CHECK_THROWS_AS(body->set_angular_velocity(0), std::logic_error);
    CHECK_THROWS_AS(body->gravity_scale(), std::logic_error);
    CHECK_THROWS_AS(body->set_gravity_scale(1), std::logic_error);
    CHECK_THROWS_AS(body->set_linear_damping(1), std::logic_error);
    CHECK_THROWS_AS(body->set_angular_damping(1), std::logic_error);
    CHECK_THROWS_AS(body->apply_force(zero, zero), std::logic_error);
    CHECK_THROWS_AS(body->apply_force_to_center(zero), std::logic_error);
    CHECK_THROWS_AS(body->apply_linear_impulse(zero, zero), std::logic_error);
    CHECK_THROWS_AS(body->apply_linear_impulse_to_center(zero), std::logic_error);
    CHECK_THROWS_AS(body->apply_torque(1), std::logic_error);
    CHECK_THROWS_AS(body->apply_angular_impulse(1), std::logic_error);
}

TEST_CASE("AABB and point queries distinguish bounds and geometry", "[physics2d][query]") {
    PhysicsWorld2D world({.pixels_per_meter = 40});
    const auto center = NanPoint(80, 40);
    const auto body = world.create_body({.position = center});
    const auto sensor =
        body->create_circle(20, {.filter = {.category = 2, .mask = 4}, .sensor = true});
    const auto box = body->create_box(NanSize(10, 10));
    const physics2d::PhysicsQueryFilter only_sensor {.category = 4, .mask = 2};
    const NanRect corner(96, 56, 99, 59);
    const auto bounds = world.query_aabb(corner, only_sensor);
    REQUIRE(bounds.size() == 1);
    CHECK(bounds.front() == sensor);
    CHECK(world.query_aabb(NanRect(100.25F, 39, 102, 41), only_sensor).empty());
    const auto centered = world.query_aabb(NanRect(77, 37, 83, 43));
    REQUIRE(centered.size() == 1);
    CHECK(centered.front() == box);
    CHECK(world.query_point(NanPoint(98, 58), only_sensor).empty());
    const auto point = world.query_point(center, only_sensor);
    REQUIRE(point.size() == 1);
    CHECK(point.front() == sensor);
    CHECK(world.query_aabb(corner, {.category = 1, .mask = 2}).empty());
    const auto only_box = world.query_point(center, {.category = 4, .mask = 1});
    REQUIRE(only_box.size() == 1);
    CHECK(only_box.front() == box);
    CHECK(world.query_point(center, {.category = 4}).size() == 2);
    body->set_position(NanPoint(200, 80));
    CHECK(world.query_point(center, only_sensor).empty());
    body->destroy_shape(*sensor);
    CHECK_FALSE(point.front()->valid());
    CHECK(world.query_point(body->position(), only_sensor).empty());
}

TEST_CASE("Ray casts return sorted pixel hits and unit normals", "[physics2d][raycast]") {
    PhysicsWorld2D world({.pixels_per_meter = 50});
    const auto far_body = world.create_body({.position = NanPoint(160, 20)});
    const auto far_shape = far_body->create_box(NanSize(20, 20), {.filter = {.category = 2}});
    const auto near_body =
        world.create_body({.type = PhysicsBodyType::dynamic_body, .position = NanPoint(60, 20)});
    const auto near_shape = near_body->create_circle(10, {.sensor = true});
    const NanPoint start(0, 20);
    const NanPoint end(200, 20);
    const auto hits = world.raycast_all(start, end);
    REQUIRE(hits.size() == 2);
    CHECK(hits[0].shape == near_shape);
    CHECK(hits[0].fraction == Catch::Approx(0.25F));
    CHECK(hits[0].point.get_x() == Catch::Approx(50));
    CHECK(hits[0].point.get_y() == Catch::Approx(20));
    CHECK(hits[0].normal.get_x() == Catch::Approx(-1));
    CHECK(hits[0].normal.get_y() == Catch::Approx(0).margin(0.0001));
    CHECK(hits[1].shape == far_shape);
    CHECK(hits[1].fraction == Catch::Approx(0.75F));
    const auto closest = world.raycast_closest(start, end);
    REQUIRE(closest);
    CHECK(closest->shape == near_shape);
    CHECK(closest->fraction == Catch::Approx(hits.front().fraction));
    const auto filtered = world.raycast_closest(start, end, {.mask = 2});
    REQUIRE(filtered);
    CHECK(filtered->shape == far_shape);
    CHECK(world.raycast_all(start, end, {.mask = 1}).size() == 1);
    const auto inside = world.raycast_all(near_body->position(), end);
    REQUIRE(inside.size() == 1);
    CHECK(inside.front().shape == far_shape);
    CHECK_FALSE(world.raycast_closest(end, NanPoint(220, 20)));
    CHECK(world.raycast_all(start, NanPoint(10, 20)).empty());
}

TEST_CASE("Queries reject degenerate and non-finite inputs", "[physics2d][query][validation]") {
    PhysicsWorld2D world;
    const auto p = NanPoint::zero();
    CHECK_THROWS_AS(world.query_aabb(NanRect(0, 0, 0, 10)), std::invalid_argument);
    CHECK_THROWS_AS(world.query_aabb(NanRect(0, 10, 5, 0)), std::invalid_argument);
    CHECK_THROWS_AS(world.query_aabb(NanRect(0, 0, INF, 1)), std::invalid_argument);
    CHECK_THROWS_AS(world.query_point(NanPoint(0, NOT_A_NUMBER)), std::invalid_argument);
    CHECK_THROWS_AS(world.raycast_closest(p, p), std::invalid_argument);
    CHECK_THROWS_AS(world.raycast_all(p, p), std::invalid_argument);
    CHECK_THROWS_AS(world.raycast_closest(NanPoint(INF, 0), p), std::invalid_argument);
    CHECK_THROWS_AS(world.raycast_all(p, NanPoint(0, NOT_A_NUMBER)), std::invalid_argument);
    const auto limit = std::numeric_limits<float>::max();
    CHECK_THROWS_AS(
        world.raycast_all(NanPoint(-limit, 0), NanPoint(limit, 0)),
        std::invalid_argument
    );
}

TEST_CASE("Distance joints hold, spring and limit in pixels", "[physics2d][distance]") {
    PhysicsWorld2D world({.gravity = NanPoint::zero(), .pixels_per_meter = 50});
    const auto a = world.create_body();
    const auto b = unit_box(world, NanPoint(100, 0));
    SECTION("rigid rest length uses the original anchors") {
        const auto joint = world.create_distance_joint(*a, *b, NanPoint(10, 0), NanPoint(80, 0));
        CHECK(joint->type() == PhysicsJointType::distance);
        b->set_linear_velocity(NanPoint(200, 0));
        advance(world, 20);
        CHECK(b->position().get_x() == Catch::Approx(100).margin(0.1));
    }
    SECTION("a damped spring converges to its rest length") {
        world.create_distance_joint(
            *a,
            *b,
            a->position(),
            b->position(),
            {.length = 60, .enable_spring = true, .hertz = 3, .damping_ratio = 1}
        );
        advance(world, 1);
        CHECK(b->position().get_x() > 80);
        CHECK(b->position().get_x() < 100);
        advance(world, 60);
        CHECK(b->position().get_x() == Catch::Approx(60).margin(0.25));
    }
    SECTION("limits work without a restoring force") {
        world.create_distance_joint(
            *a,
            *b,
            a->position(),
            b->position(),
            {.min_length = 80, .max_length = 120}
        );
        b->set_linear_velocity(NanPoint(120, 0));
        advance(world, 20);
        CHECK(b->position().get_x() == Catch::Approx(120).margin(0.25));
        b->set_linear_velocity(NanPoint(-180, 0));
        advance(world, 20);
        CHECK(b->position().get_x() == Catch::Approx(80).margin(0.25));
    }
}

TEST_CASE("Revolute motor stops at relative angular limits", "[physics2d][revolute]") {
    PhysicsWorld2D world({.gravity = NanPoint::zero(), .pixels_per_meter = 50});
    const auto a = world.create_body({.rotation = -0.25F});
    const auto b = unit_box(world, NanPoint(80, 0));
    b->set_rotation(0.4F);
    const auto joint = world.create_revolute_joint(
        *a,
        *b,
        b->position(),
        {.enable_limit = true,
         .lower_angle = -0.1F,
         .upper_angle = 0.3F,
         .enable_motor = true,
         .motor_speed = 2,
         .max_motor_torque = 2500}
    );
    CHECK(joint->type() == PhysicsJointType::revolute);
    advance(world, 1);
    CHECK(b->angular_velocity() == Catch::Approx(0.1F).margin(0.001));
    advance(world, 60);
    CHECK(b->rotation() == Catch::Approx(0.7F).margin(0.02));
    CHECK(b->position().get_x() == Catch::Approx(80).margin(0.01));
}

TEST_CASE("Weld joints preserve offsets and damp displacement", "[physics2d][weld]") {
    PhysicsWorld2D world({.gravity = NanPoint::zero(), .pixels_per_meter = 50});
    const auto a = world.create_body({.position = NanPoint(20, 0), .rotation = 0.25F});
    const auto b = unit_box(world, NanPoint(80, 0));
    b->set_rotation(-0.4F);
    SECTION("rigid weld follows a moved anchor") {
        const auto joint = world.create_weld_joint(*a, *b, NanPoint(30, 0));
        CHECK(joint->type() == PhysicsJointType::weld);
        a->set_position(NanPoint(40, 0));
        advance(world, 30);
        CHECK(b->position().get_x() == Catch::Approx(100).margin(0.1));
        CHECK(b->rotation() == Catch::Approx(-0.4F).margin(0.01));
    }
    SECTION("elastic weld returns gradually in both axes") {
        world.create_weld_joint(
            *a,
            *b,
            b->position(),
            {.linear_hertz = 2,
             .angular_hertz = 2,
             .linear_damping_ratio = 1,
             .angular_damping_ratio = 1}
        );
        b->set_position(NanPoint(120, 0));
        b->set_rotation(0.4F);
        advance(world, 1);
        CHECK(b->position().get_x() > 110);
        CHECK(b->position().get_x() < 120);
        CHECK(b->rotation() > 0.2F);
        CHECK(b->rotation() < 0.4F);
        advance(world, 90);
        CHECK(b->position().get_x() == Catch::Approx(80).margin(0.25));
        CHECK(b->rotation() == Catch::Approx(-0.4F).margin(0.01));
    }
}

TEST_CASE(
    "Joint handles detach on explicit, body and world teardown",
    "[physics2d][joint][lifecycle]"
) {
    auto world = PhysicsWorld2D::create();
    const auto a = world->create_body();
    const auto b = unit_box(*world, NanPoint(100, 0));
    const auto c = unit_box(*world, NanPoint(200, 0));
    const auto ab = world->create_distance_joint(
        *a,
        *b,
        a->position(),
        b->position(),
        {.collide_connected = true}
    );
    const auto bc = world->create_weld_joint(*b, *c, b->position());
    const auto ac = world->create_revolute_joint(*a, *c, a->position());
    CHECK(world->joint_count() == 3);
    CHECK(ab->body_a() == a.get());
    CHECK(ab->body_b() == b.get());
    CHECK(ab->collide_connected());
    CHECK_FALSE(bc->collide_connected());
    PhysicsWorld2D other;
    other.destroy_joint(*ac);
    CHECK(ac->valid());
    world->destroy_joint(*ac);
    world->destroy_joint(*ac);
    CHECK_FALSE(ac->valid());
    CHECK(ac->body_a() == nullptr);
    CHECK(ac->body_b() == nullptr);
    CHECK_THROWS_AS(ac->collide_connected(), std::logic_error);
    CHECK(world->joint_count() == 2);
    const auto survivor = world->create_weld_joint(*a, *c, a->position());
    world->destroy_body(*b);
    CHECK_FALSE(ab->valid());
    CHECK_FALSE(bc->valid());
    CHECK(ab->body_a() == nullptr);
    CHECK(bc->body_b() == nullptr);
    CHECK(survivor->valid());
    CHECK(world->joint_count() == 1);
    world.reset();
    CHECK_FALSE(survivor->valid());
    CHECK(survivor->body_a() == nullptr);
    CHECK(survivor->body_b() == nullptr);
    CHECK_FALSE(c->valid());
}

TEST_CASE("Step callbacks defer joint destruction safely", "[physics2d][joint][events]") {
    auto world = PhysicsWorld2D::create({.gravity = NanPoint::zero()});
    const auto sensor = world->create_body();
    sensor->create_circle(10, {.sensor = true});
    const auto visitor = unit_box(*world);
    const auto anchor = world->create_body({.position = NanPoint(100, 0)});
    const auto joint = world->create_weld_joint(*anchor, *visitor, visitor->position());
    const auto dt = world->config().fixed_timestep;
    bool called = false;
    SECTION("explicit and attached joints share the same pending body") {
        const auto other =
            world
                ->create_distance_joint(*visitor, *anchor, visitor->position(), anchor->position());
        world->set_event_handler([&](const auto&) {
            called = true;
            world->destroy_body(*visitor);
            world->destroy_joint(*joint);
            world->destroy_joint(*joint);
            CHECK(world->joint_count() == 2);
            CHECK(joint->valid());
            CHECK(other->valid());
            CHECK_THROWS_AS(world->step(dt), std::logic_error);
        });
        REQUIRE(world->step(dt) == 1);
        CHECK(world->joint_count() == 0);
        CHECK_FALSE(other->valid());
        CHECK_FALSE(visitor->valid());
    }
    SECTION("exception unwinding also flushes the queue") {
        world->set_event_handler([&](const auto&) {
            called = true;
            world->destroy_joint(*joint);
            CHECK(joint->valid());
            throw std::runtime_error("event handler");
        });
        CHECK_THROWS_AS(world->step(dt), std::runtime_error);
        CHECK(world->joint_count() == 0);
        CHECK(visitor->valid());
        CHECK(world->total_steps() == 1);
        CHECK(world->accumulator() == 0);
        world->set_event_handler({});
        CHECK(world->step(dt) == 1);
    }
    SECTION("callback can disconnect itself and release the world") {
        world->set_event_handler([&](const auto&) {
            called = true;
            world->set_event_handler({});
            world.reset();
            CHECK(joint->valid());
        });
        REQUIRE(world->step(dt) == 1);
        CHECK_FALSE(world);
    }
    REQUIRE(called);
    CHECK_FALSE(joint->valid());
    CHECK(joint->body_a() == nullptr);
    CHECK(joint->body_b() == nullptr);
}

TEST_CASE(
    "Joint creation validates bodies, anchors and parameters",
    "[physics2d][joint][validation]"
) {
    PhysicsWorld2D world;
    PhysicsWorld2D other;
    const auto a = world.create_body();
    const auto b = unit_box(world, NanPoint(100, 0));
    const auto foreign = other.create_body();
    const auto p = a->position();
    const auto q = b->position();
    const NanPoint bad(0, NOT_A_NUMBER);
    CHECK_THROWS_AS(world.create_distance_joint(*a, *a, p, q), std::invalid_argument);
    CHECK_THROWS_AS(world.create_revolute_joint(*a, *foreign, p), std::invalid_argument);
    CHECK_THROWS_AS(other.create_weld_joint(*a, *b, p), std::invalid_argument);
    CHECK_THROWS_AS(world.create_distance_joint(*a, *b, bad, q), std::invalid_argument);
    CHECK_THROWS_AS(world.create_distance_joint(*a, *b, p, bad), std::invalid_argument);
    CHECK_THROWS_AS(world.create_revolute_joint(*a, *b, bad), std::invalid_argument);
    CHECK_THROWS_AS(world.create_weld_joint(*a, *b, bad), std::invalid_argument);
    CHECK_THROWS_AS(world.create_distance_joint(*a, *b, p, p), std::invalid_argument);
    const auto distance = [&](physics2d::PhysicsDistanceJointDef def) {
        world.create_distance_joint(*a, *b, p, q, def);
    };
    CHECK_THROWS_AS(distance({.length = 0}), std::invalid_argument);
    CHECK_THROWS_AS(distance({.length = INF}), std::invalid_argument);
    CHECK_THROWS_AS(distance({.hertz = -1}), std::invalid_argument);
    CHECK_THROWS_AS(distance({.damping_ratio = NOT_A_NUMBER}), std::invalid_argument);
    CHECK_THROWS_AS(distance({.min_length = -1}), std::invalid_argument);
    CHECK_THROWS_AS(distance({.max_length = INF}), std::invalid_argument);
    CHECK_THROWS_AS(distance({.min_length = 80, .max_length = 60}), std::invalid_argument);
    const auto hinge = [&](physics2d::PhysicsRevoluteJointDef def) {
        world.create_revolute_joint(*a, *b, p, def);
    };
    CHECK_THROWS_AS(hinge({.lower_angle = 1, .upper_angle = -1}), std::invalid_argument);
    CHECK_THROWS_AS(hinge({.lower_angle = -4}), std::invalid_argument);
    CHECK_THROWS_AS(hinge({.upper_angle = 4}), std::invalid_argument);
    CHECK_THROWS_AS(hinge({.lower_angle = NOT_A_NUMBER}), std::invalid_argument);
    CHECK_THROWS_AS(hinge({.motor_speed = INF}), std::invalid_argument);
    CHECK_THROWS_AS(hinge({.max_motor_torque = -1}), std::invalid_argument);
    const auto weld = [&](physics2d::PhysicsWeldJointDef def) {
        world.create_weld_joint(*a, *b, p, def);
    };
    CHECK_THROWS_AS(weld({.linear_hertz = -1}), std::invalid_argument);
    CHECK_THROWS_AS(weld({.angular_hertz = INF}), std::invalid_argument);
    CHECK_THROWS_AS(weld({.linear_damping_ratio = NOT_A_NUMBER}), std::invalid_argument);
    CHECK_THROWS_AS(weld({.angular_damping_ratio = -1}), std::invalid_argument);
    world.destroy_body(*a);
    CHECK_THROWS_AS(world.create_weld_joint(*a, *b, p), std::logic_error);
    CHECK(world.joint_count() == 0);
}

TEST_CASE(
    "Distance joint handles equal limits and sub-slop limits without inverting bounds",
    "[physics2d][joint][regression]"
) {
    PhysicsWorld2D world({.gravity = NanPoint(0, 0), .pixels_per_meter = 100.0F});
    const auto anchor = world.create_body({.type = PhysicsBodyType::static_body});
    const auto mover = unit_box(world, NanPoint(100, 0));

    // Sub-slop max_length (0.25 px < 0.5 px B2_LINEAR_SLOP) must clamp both bounds cleanly
    // instead of inverting minLength > maxLength inside Box2D.
    const auto tight = world.create_distance_joint(
        *anchor,
        *mover,
        NanPoint(0, 0),
        NanPoint(100, 0),
        {.min_length = 0.0F, .max_length = 0.25F}
    );
    REQUIRE(tight->valid());
    mover->set_linear_velocity(NanPoint(200, 0));
    world.step(0.1F);
    CHECK(mover->position().get_x() < 50.0F);
    world.destroy_joint(*tight);
    CHECK_FALSE(tight->valid());

    // Equal min/max limits pin distance cleanly.
    const auto fixed_mover = unit_box(world, NanPoint(80, 0));
    const auto pinned = world.create_distance_joint(
        *anchor,
        *fixed_mover,
        NanPoint(0, 0),
        NanPoint(80, 0),
        {.min_length = 80.0F, .max_length = 80.0F}
    );
    REQUIRE(pinned->valid());
    fixed_mover->set_linear_velocity(NanPoint(300, 0));
    world.step(0.1F);
    CHECK(fixed_mover->position().get_x() == Catch::Approx(80.0F).margin(2.0F));
}
