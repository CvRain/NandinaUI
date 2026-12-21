// 物理桥负责世界像素与米的换算，Box2D 句柄和查询回调仅在本文件中使用。
#include "physics_world2d.hpp"

#include "../scene/node2d.hpp"

#include <box2d/box2d.h>

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>

namespace nandina::physics2d
{

    namespace
    {
        [[nodiscard]] auto pack_world_id(const b2WorldId id) noexcept -> std::uint32_t {
            return b2StoreWorldId(id);
        }

        [[nodiscard]] auto unpack_world_id(const std::uint32_t raw) noexcept -> b2WorldId {
            return b2LoadWorldId(raw);
        }

        [[nodiscard]] auto pack_body_id(const b2BodyId id) noexcept -> std::uint64_t {
            return b2StoreBodyId(id);
        }

        [[nodiscard]] auto unpack_body_id(const std::uint64_t raw) noexcept -> b2BodyId {
            return b2LoadBodyId(raw);
        }

        [[nodiscard]] auto pack_shape_id(const b2ShapeId id) noexcept -> std::uint64_t {
            return b2StoreShapeId(id);
        }

        [[nodiscard]] auto unpack_shape_id(const std::uint64_t raw) noexcept -> b2ShapeId {
            return b2LoadShapeId(raw);
        }

        auto finite_value(float value) -> float {
            if (!std::isfinite(value)) {
                throw std::invalid_argument("physics value must be finite");
            }
            return value;
        }

        auto non_negative(float value) -> float {
            if (!std::isfinite(value) || value < 0.0F) {
                throw std::invalid_argument("physics value must be finite and non-negative");
            }
            return value;
        }

        auto checked_point(foundation::NanPoint value) -> foundation::NanPoint {
            finite_value(value.get_x());
            finite_value(value.get_y());
            return value;
        }

        // 力矩与角冲量包含两个长度因子，分两次除避免比例平方溢出。
        auto to_b2_torque(const PhysicsWorld2D& world, float value) -> float {
            const auto scale = world.config().pixels_per_meter;
            return finite_value(value / scale / scale);
        }

        [[nodiscard]] auto to_b2_vec(const PhysicsWorld2D& world, const foundation::NanPoint value)
            -> b2Vec2 {
            const auto meters = world.pixels_to_meters(value);
            return {.x = meters.get_x(), .y = meters.get_y()};
        }

        [[nodiscard]] auto from_b2_vec(const PhysicsWorld2D& world, const b2Vec2 value)
            -> foundation::NanPoint {
            return world.meters_to_pixels(foundation::NanPoint(value.x, value.y));
        }

        void
        set_joint_anchors(auto& joint, b2BodyId a, b2BodyId b, b2Vec2 anchor_a, b2Vec2 anchor_b) {
            joint.bodyIdA = a;
            joint.bodyIdB = b;
            joint.localAnchorA = b2Body_GetLocalPoint(a, anchor_a);
            joint.localAnchorB = b2Body_GetLocalPoint(b, anchor_b);
            if (!b2IsValidVec2(joint.localAnchorA) || !b2IsValidVec2(joint.localAnchorB)) {
                throw std::invalid_argument("invalid local joint anchor");
            }
        }

        void set_joint_pivot(auto& joint, b2BodyId a, b2BodyId b, b2Vec2 anchor) {
            set_joint_anchors(joint, a, b, anchor, anchor);
            joint.referenceAngle = b2RelativeAngle(b2Body_GetRotation(b), b2Body_GetRotation(a));
        }

        // b2Shape_GetAABB 还包含预判接触的余量。查询只取当前姿态下的几何包围盒。
        auto shape_bounds(b2ShapeId id) -> b2AABB {
            const auto transform = b2Body_GetTransform(b2Shape_GetBody(id));
            if (b2Shape_GetType(id) == b2_circleShape) {
                const auto circle = b2Shape_GetCircle(id);
                return b2ComputeCircleAABB(&circle, transform);
            }
            const auto box = b2Shape_GetPolygon(id);
            return b2ComputePolygonAABB(&box, transform);
        }

        struct Ray {
            b2Vec2 origin;
            b2Vec2 translation;
        };

        auto make_ray(
            const PhysicsWorld2D& world,
            foundation::NanPoint origin,
            foundation::NanPoint target
        ) -> Ray {
            const auto start = to_b2_vec(world, origin);
            const auto delta = to_b2_vec(world, target - origin);
            const auto length_squared = b2LengthSquared(delta);
            if (!std::isfinite(length_squared) || length_squared == 0.0F) {
                throw std::invalid_argument("ray must have finite non-zero length");
            }
            return {start, delta};
        }

        auto ray_hit(
            const PhysicsWorld2D& world,
            std::shared_ptr<PhysicsShape2D> shape,
            b2Vec2 point,
            b2Vec2 normal,
            float fraction
        ) -> PhysicsRaycastHit {
            return {
                std::move(shape),
                from_b2_vec(world, point),
                foundation::NanPoint(normal.x, normal.y),
                fraction
            };
        }

        [[nodiscard]] auto to_b2_type(const PhysicsBodyType type) -> b2BodyType {
            switch (type) {
                case PhysicsBodyType::static_body:
                    return b2_staticBody;
                case PhysicsBodyType::kinematic_body:
                    return b2_kinematicBody;
                case PhysicsBodyType::dynamic_body:
                    return b2_dynamicBody;
            }
            return b2_staticBody;
        }
    } // namespace

    PhysicsBody2D::PhysicsBody2D(
        PhysicsWorld2D& world,
        const std::uint64_t raw_id,
        const PhysicsBodyType type
    ):
        world_(&world),
        raw_id_(raw_id),
        type_(type) {}

    auto PhysicsBody2D::valid() const -> bool {
        const auto id = unpack_body_id(raw_id_);
        return world_ != nullptr && B2_IS_NON_NULL(id) && b2Body_IsValid(id);
    }

    void PhysicsBody2D::require_valid() const {
        if (!valid()) {
            throw std::logic_error("PhysicsBody2D is not valid");
        }
    }

    auto PhysicsBody2D::type() const -> PhysicsBodyType {
        return type_;
    }

    auto PhysicsBody2D::position() const -> foundation::NanPoint {
        require_valid();
        return from_b2_vec(*world_, b2Body_GetPosition(unpack_body_id(raw_id_)));
    }

    void PhysicsBody2D::set_position(const foundation::NanPoint position) {
        require_valid();
        const auto id = unpack_body_id(raw_id_);
        b2Body_SetTransform(id, to_b2_vec(*world_, position), b2Body_GetRotation(id));
    }

    auto PhysicsBody2D::rotation() const -> float {
        require_valid();
        return b2Rot_GetAngle(b2Body_GetRotation(unpack_body_id(raw_id_)));
    }

    void PhysicsBody2D::set_rotation(const float radians) {
        require_valid();
        const auto id = unpack_body_id(raw_id_);
        b2Body_SetTransform(id, b2Body_GetPosition(id), b2MakeRot(finite_value(radians)));
    }

    auto PhysicsBody2D::linear_velocity() const -> foundation::NanPoint {
        require_valid();
        return from_b2_vec(*world_, b2Body_GetLinearVelocity(unpack_body_id(raw_id_)));
    }

    void PhysicsBody2D::set_linear_velocity(const foundation::NanPoint velocity) {
        require_valid();
        b2Body_SetLinearVelocity(unpack_body_id(raw_id_), to_b2_vec(*world_, velocity));
    }

    auto PhysicsBody2D::angular_velocity() const -> float {
        require_valid();
        return b2Body_GetAngularVelocity(unpack_body_id(raw_id_));
    }

    void PhysicsBody2D::set_angular_velocity(float radians_per_second) {
        require_valid();
        b2Body_SetAngularVelocity(unpack_body_id(raw_id_), finite_value(radians_per_second));
    }

    auto PhysicsBody2D::mass() const -> float {
        require_valid();
        return b2Body_GetMass(unpack_body_id(raw_id_));
    }

    void PhysicsBody2D::apply_force(
        foundation::NanPoint force,
        foundation::NanPoint world_point,
        bool wake
    ) {
        require_valid();
        b2Body_ApplyForce(
            unpack_body_id(raw_id_),
            to_b2_vec(*world_, force),
            to_b2_vec(*world_, world_point),
            wake
        );
    }

    void PhysicsBody2D::apply_force_to_center(foundation::NanPoint force, bool wake) {
        require_valid();
        b2Body_ApplyForceToCenter(unpack_body_id(raw_id_), to_b2_vec(*world_, force), wake);
    }

    void PhysicsBody2D::apply_linear_impulse(
        foundation::NanPoint impulse,
        foundation::NanPoint world_point,
        bool wake
    ) {
        require_valid();
        b2Body_ApplyLinearImpulse(
            unpack_body_id(raw_id_),
            to_b2_vec(*world_, impulse),
            to_b2_vec(*world_, world_point),
            wake
        );
    }

    void PhysicsBody2D::apply_linear_impulse_to_center(foundation::NanPoint impulse, bool wake) {
        require_valid();
        b2Body_ApplyLinearImpulseToCenter(
            unpack_body_id(raw_id_),
            to_b2_vec(*world_, impulse),
            wake
        );
    }

    void PhysicsBody2D::apply_torque(float torque, bool wake) {
        require_valid();
        b2Body_ApplyTorque(unpack_body_id(raw_id_), to_b2_torque(*world_, torque), wake);
    }

    void PhysicsBody2D::apply_angular_impulse(float impulse, bool wake) {
        require_valid();
        b2Body_ApplyAngularImpulse(unpack_body_id(raw_id_), to_b2_torque(*world_, impulse), wake);
    }

    void PhysicsBody2D::set_gravity_scale(float scale) {
        require_valid();
        b2Body_SetGravityScale(unpack_body_id(raw_id_), finite_value(scale));
    }

    auto PhysicsBody2D::gravity_scale() const -> float {
        require_valid();
        return b2Body_GetGravityScale(unpack_body_id(raw_id_));
    }

    void PhysicsBody2D::set_linear_damping(float damping) {
        require_valid();
        b2Body_SetLinearDamping(unpack_body_id(raw_id_), non_negative(damping));
    }

    void PhysicsBody2D::set_angular_damping(float damping) {
        require_valid();
        b2Body_SetAngularDamping(unpack_body_id(raw_id_), non_negative(damping));
    }

    auto PhysicsBody2D::visual() const -> scene::NanNode2D* {
        return visual_.lock().get();
    }
    void PhysicsBody2D::bind_visual(const std::shared_ptr<scene::NanNode2D>& visual) {
        visual_ = visual;
    }

    auto PhysicsBody2D::shape_count() const -> std::size_t {
        return shapes_.size();
    }

    auto PhysicsBody2D::create_box(const foundation::NanSize size, PhysicsShapeDef def)
        -> std::shared_ptr<PhysicsShape2D> {
        if (!valid() || !std::isfinite(size.get_width()) || !std::isfinite(size.get_height())
            || size.get_width() <= 0.0F || size.get_height() <= 0.0F || !std::isfinite(def.density)
            || def.density < 0.0F || !std::isfinite(def.friction) || def.friction < 0.0F
            || !std::isfinite(def.restitution) || def.restitution < 0.0F)
        {
            throw std::invalid_argument("invalid physics box");
        }
        auto shape_def = b2DefaultShapeDef();
        shape_def.density = def.density;
        shape_def.material.friction = def.friction;
        shape_def.material.restitution = def.restitution;
        shape_def.filter = {def.filter.category, def.filter.mask, def.filter.group};
        shape_def.isSensor = def.sensor;
        shape_def.enableSensorEvents = def.enable_events;
        shape_def.enableContactEvents = def.enable_events;
        const auto polygon = b2MakeBox(
            size.get_width() / (2.0F * world_->config().pixels_per_meter),
            size.get_height() / (2.0F * world_->config().pixels_per_meter)
        );
        const auto shape_id = b2CreatePolygonShape(unpack_body_id(raw_id_), &shape_def, &polygon);
        if (B2_IS_NULL(shape_id)) {
            throw std::runtime_error("failed to create Box2D box shape");
        }
        auto shape = std::shared_ptr<PhysicsShape2D>(new PhysicsShape2D(
            *world_,
            *this,
            pack_shape_id(shape_id),
            PhysicsShapeType::box,
            def.sensor
        ));
        shapes_.push_back(shape);
        return shape;
    }

    auto PhysicsBody2D::create_circle(const float radius, PhysicsShapeDef def)
        -> std::shared_ptr<PhysicsShape2D> {
        if (!valid() || !std::isfinite(radius) || radius <= 0.0F || !std::isfinite(def.density)
            || def.density < 0.0F || !std::isfinite(def.friction) || def.friction < 0.0F
            || !std::isfinite(def.restitution) || def.restitution < 0.0F)
        {
            throw std::invalid_argument("invalid physics circle");
        }
        auto shape_def = b2DefaultShapeDef();
        shape_def.density = def.density;
        shape_def.material.friction = def.friction;
        shape_def.material.restitution = def.restitution;
        shape_def.filter = {def.filter.category, def.filter.mask, def.filter.group};
        shape_def.isSensor = def.sensor;
        shape_def.enableSensorEvents = def.enable_events;
        shape_def.enableContactEvents = def.enable_events;
        const b2Circle circle {
            .center = {0.0F, 0.0F},
            .radius = radius / world_->config().pixels_per_meter,
        };
        const auto shape_id = b2CreateCircleShape(unpack_body_id(raw_id_), &shape_def, &circle);
        if (B2_IS_NULL(shape_id)) {
            throw std::runtime_error("failed to create Box2D circle shape");
        }
        auto shape = std::shared_ptr<PhysicsShape2D>(new PhysicsShape2D(
            *world_,
            *this,
            pack_shape_id(shape_id),
            PhysicsShapeType::circle,
            def.sensor
        ));
        shapes_.push_back(shape);
        return shape;
    }

    void PhysicsBody2D::destroy_shape(PhysicsShape2D& shape) {
        if (world_ != nullptr && shape.body_ == this) {
            world_->destroy_shape(shape);
        }
    }

    PhysicsShape2D::PhysicsShape2D(
        PhysicsWorld2D& world,
        PhysicsBody2D& body,
        const std::uint64_t raw_id,
        const PhysicsShapeType type,
        const bool sensor
    ):
        world_(&world),
        body_(&body),
        raw_id_(raw_id),
        type_(type),
        sensor_(sensor) {}

    auto PhysicsShape2D::valid() const -> bool {
        const auto id = unpack_shape_id(raw_id_);
        return world_ != nullptr && B2_IS_NON_NULL(id) && b2Shape_IsValid(id);
    }
    auto PhysicsShape2D::type() const -> PhysicsShapeType {
        return type_;
    }
    auto PhysicsShape2D::sensor() const -> bool {
        return sensor_;
    }
    auto PhysicsShape2D::body() const -> PhysicsBody2D* {
        return body_;
    }
    auto PhysicsShape2D::filter() const -> PhysicsFilter {
        if (!valid()) {
            throw std::logic_error("PhysicsShape2D is not valid");
        }
        const auto value = b2Shape_GetFilter(unpack_shape_id(raw_id_));
        return {.category = value.categoryBits, .mask = value.maskBits, .group = value.groupIndex};
    }
    void PhysicsShape2D::set_filter(const PhysicsFilter filter) {
        if (!valid()) {
            throw std::logic_error("PhysicsShape2D is not valid");
        }
        b2Shape_SetFilter(unpack_shape_id(raw_id_), {filter.category, filter.mask, filter.group});
    }

    PhysicsJoint2D::PhysicsJoint2D(
        PhysicsWorld2D& world,
        PhysicsBody2D& a,
        PhysicsBody2D& b,
        PhysicsJointType type,
        std::uint64_t raw_id
    ):
        world_(&world),
        body_a_(&a),
        body_b_(&b),
        type_(type),
        raw_id_(raw_id) {}

    auto PhysicsJoint2D::valid() const -> bool {
        return world_ != nullptr && b2Joint_IsValid(b2LoadJointId(raw_id_));
    }

    auto PhysicsJoint2D::type() const noexcept -> PhysicsJointType {
        return type_;
    }

    auto PhysicsJoint2D::body_a() const noexcept -> PhysicsBody2D* {
        return body_a_;
    }

    auto PhysicsJoint2D::body_b() const noexcept -> PhysicsBody2D* {
        return body_b_;
    }

    auto PhysicsJoint2D::collide_connected() const -> bool {
        if (!valid()) {
            throw std::logic_error("PhysicsJoint2D is not valid");
        }
        return b2Joint_GetCollideConnected(b2LoadJointId(raw_id_));
    }

    void PhysicsJoint2D::invalidate() noexcept {
        raw_id_ = 0;
        world_ = nullptr;
        body_a_ = nullptr;
        body_b_ = nullptr;
    }

    PhysicsWorld2D::PhysicsWorld2D(PhysicsWorldConfig config): config_(config) {
        if (!std::isfinite(config_.pixels_per_meter) || config_.pixels_per_meter <= 0.0F) {
            throw std::invalid_argument("pixels_per_meter must be finite and positive");
        }
        if (!std::isfinite(config_.fixed_timestep) || config_.fixed_timestep <= 0.0F) {
            throw std::invalid_argument("fixed_timestep must be finite and positive");
        }
        if (config_.substeps <= 0 || config_.max_steps_per_tick <= 0) {
            throw std::invalid_argument("physics step counts must be positive");
        }
        auto definition = b2DefaultWorldDef();
        definition.gravity = to_b2_vec(*this, config_.gravity);
        const auto world_id = b2CreateWorld(&definition);
        if (B2_IS_NULL(world_id)) {
            throw std::runtime_error("failed to create Box2D world");
        }
        raw_world_id_ = pack_world_id(world_id);
    }

    PhysicsWorld2D::~PhysicsWorld2D() {
        destroy_world();
    }

    auto PhysicsWorld2D::create(PhysicsWorldConfig config) -> std::shared_ptr<PhysicsWorld2D> {
        return std::make_shared<PhysicsWorld2D>(config);
    }

    auto PhysicsWorld2D::config() const -> const PhysicsWorldConfig& {
        return config_;
    }
    auto PhysicsWorld2D::body_count() const -> std::size_t {
        return bodies_.size();
    }
    auto PhysicsWorld2D::accumulator() const -> float {
        return accumulator_;
    }
    auto PhysicsWorld2D::total_steps() const -> std::size_t {
        return total_steps_;
    }
    auto PhysicsWorld2D::events() const -> const std::vector<PhysicsTouchEvent>& {
        return events_;
    }
    void PhysicsWorld2D::set_event_handler(std::function<void(const PhysicsTouchEvent&)> handler) {
        event_handler_ =
            handler ? std::make_shared<decltype(handler)>(std::move(handler)) : nullptr;
    }

    auto PhysicsWorld2D::pixels_to_meters(const foundation::NanPoint value) const
        -> foundation::NanPoint {
        return checked_point(value * (1.0F / config_.pixels_per_meter));
    }

    auto PhysicsWorld2D::meters_to_pixels(const foundation::NanPoint value) const
        -> foundation::NanPoint {
        return checked_point(value * config_.pixels_per_meter);
    }

    auto PhysicsWorld2D::find_shape(const std::uint64_t raw_shape_id) const
        -> std::shared_ptr<PhysicsShape2D> {
        // 结束事件可能引用已销毁的形状。有效形状只需在所属刚体中查找。
        const auto id = unpack_shape_id(raw_shape_id);
        if (!b2Shape_IsValid(id)) {
            return nullptr;
        }
        const auto* body = static_cast<PhysicsBody2D*>(b2Body_GetUserData(b2Shape_GetBody(id)));
        if (body == nullptr) {
            return nullptr;
        }
        for (const auto& shape: body->shapes_) {
            if (shape->raw_id_ == raw_shape_id) {
                return shape;
            }
        }
        return nullptr;
    }

    auto PhysicsWorld2D::query_aabb(foundation::NanRect rect, PhysicsQueryFilter filter) const
        -> std::vector<std::shared_ptr<PhysicsShape2D>> {
        if (finite_value(rect.get_width()) <= 0.0F || finite_value(rect.get_height()) <= 0.0F) {
            throw std::invalid_argument("query rectangle must have positive width and height");
        }
        return query_bounds(rect.get_top_left(), rect.get_bottom_right(), filter, false);
    }

    auto PhysicsWorld2D::query_point(foundation::NanPoint point, PhysicsQueryFilter filter) const
        -> std::vector<std::shared_ptr<PhysicsShape2D>> {
        return query_bounds(point, point, filter, true);
    }

    auto PhysicsWorld2D::query_bounds(
        foundation::NanPoint lower,
        foundation::NanPoint upper,
        PhysicsQueryFilter filter,
        bool test_point
    ) const -> std::vector<std::shared_ptr<PhysicsShape2D>> {
        struct Query {
            const PhysicsWorld2D& world;
            b2AABB bounds;
            bool test_point;
            std::vector<std::shared_ptr<PhysicsShape2D>> shapes;
            std::exception_ptr error;
        };
        Query query {
            *this,
            {to_b2_vec(*this, lower), to_b2_vec(*this, upper)},
            test_point,
            {},
            nullptr,
        };
        auto collect = [](b2ShapeId id, void* context) -> bool {
            auto& q = *static_cast<Query*>(context);
            try {
                const bool hit = q.test_point ? b2Shape_TestPoint(id, q.bounds.lowerBound)
                                              : b2AABB_Overlaps(q.bounds, shape_bounds(id));
                if (hit) {
                    q.shapes.push_back(q.world.find_shape(pack_shape_id(id)));
                }
                return true;
            }
            catch (...) {
                q.error = std::current_exception();
                return false;
            }
        };
        b2World_OverlapAABB(
            unpack_world_id(raw_world_id_),
            query.bounds,
            {filter.category, filter.mask},
            collect,
            &query
        );
        if (query.error) {
            std::rethrow_exception(query.error);
        }
        return std::move(query.shapes);
    }

    auto PhysicsWorld2D::raycast_closest(
        foundation::NanPoint origin,
        foundation::NanPoint target,
        PhysicsQueryFilter filter
    ) const -> std::optional<PhysicsRaycastHit> {
        const auto ray = make_ray(*this, origin, target);
        const auto hit = b2World_CastRayClosest(
            unpack_world_id(raw_world_id_),
            ray.origin,
            ray.translation,
            {filter.category, filter.mask}
        );
        if (!hit.hit) {
            return std::nullopt;
        }
        return ray_hit(
            *this,
            find_shape(pack_shape_id(hit.shapeId)),
            hit.point,
            hit.normal,
            hit.fraction
        );
    }

    auto PhysicsWorld2D::raycast_all(
        foundation::NanPoint origin,
        foundation::NanPoint target,
        PhysicsQueryFilter filter
    ) const -> std::vector<PhysicsRaycastHit> {
        const auto ray = make_ray(*this, origin, target);
        struct Query {
            const PhysicsWorld2D& world;
            std::vector<PhysicsRaycastHit> hits;
            std::exception_ptr error;
        };
        Query query {*this, {}, nullptr};
        auto collect = [](b2ShapeId id,
                          b2Vec2 point,
                          b2Vec2 normal,
                          float fraction,
                          void* context) {
            if (fraction == 0.0F) {
                return -1.0F;
            }
            auto& q = *static_cast<Query*>(context);
            try {
                q.hits.push_back(
                    ray_hit(q.world, q.world.find_shape(pack_shape_id(id)), point, normal, fraction)
                );
                return 1.0F;
            }
            catch (...) {
                q.error = std::current_exception();
                return 0.0F;
            }
        };
        b2World_CastRay(
            unpack_world_id(raw_world_id_),
            ray.origin,
            ray.translation,
            {filter.category, filter.mask},
            collect,
            &query
        );
        if (query.error) {
            std::rethrow_exception(query.error);
        }
        std::ranges::sort(query.hits, {}, &PhysicsRaycastHit::fraction);
        return std::move(query.hits);
    }

    void PhysicsWorld2D::collect_events() {
        const auto world_id = unpack_world_id(raw_world_id_);
        const auto contacts = b2World_GetContactEvents(world_id);
        for (int i = 0; i < contacts.beginCount; ++i) {
            auto first = find_shape(pack_shape_id(contacts.beginEvents[i].shapeIdA));
            auto second = find_shape(pack_shape_id(contacts.beginEvents[i].shapeIdB));
            if (first != nullptr && second != nullptr) {
                events_.push_back(
                    {PhysicsTouchKind::contact_begin, std::move(first), std::move(second)}
                );
            }
        }
        for (int i = 0; i < contacts.endCount; ++i) {
            auto first = find_shape(pack_shape_id(contacts.endEvents[i].shapeIdA));
            auto second = find_shape(pack_shape_id(contacts.endEvents[i].shapeIdB));
            if (first != nullptr && second != nullptr) {
                events_.push_back(
                    {PhysicsTouchKind::contact_end, std::move(first), std::move(second)}
                );
            }
        }

        const auto sensors = b2World_GetSensorEvents(world_id);
        for (int i = 0; i < sensors.beginCount; ++i) {
            auto sensor = find_shape(pack_shape_id(sensors.beginEvents[i].sensorShapeId));
            auto visitor = find_shape(pack_shape_id(sensors.beginEvents[i].visitorShapeId));
            if (sensor != nullptr && visitor != nullptr) {
                events_.push_back(
                    {PhysicsTouchKind::sensor_begin, std::move(sensor), std::move(visitor)}
                );
            }
        }
        for (int i = 0; i < sensors.endCount; ++i) {
            auto sensor = find_shape(pack_shape_id(sensors.endEvents[i].sensorShapeId));
            auto visitor = find_shape(pack_shape_id(sensors.endEvents[i].visitorShapeId));
            if (sensor != nullptr && visitor != nullptr) {
                events_.push_back(
                    {PhysicsTouchKind::sensor_end, std::move(sensor), std::move(visitor)}
                );
            }
        }
    }

    void PhysicsWorld2D::flush_pending_destroys() {
        // 先销毁显式排队的关节，再由刚体销毁其余关联关节。
        auto joints = std::move(pending_joint_destroys_);
        pending_joint_destroys_.clear();
        for (auto* joint: joints) {
            if (joint != nullptr) {
                destroy_joint(*joint);
            }
        }
        auto shapes = std::move(pending_shape_destroys_);
        pending_shape_destroys_.clear();
        for (auto* shape: shapes) {
            if (shape != nullptr) {
                shape->destroy_pending_ = false;
                destroy_shape(*shape);
            }
        }
        auto bodies = std::move(pending_body_destroys_);
        pending_body_destroys_.clear();
        for (auto* body: bodies) {
            if (body != nullptr) {
                destroy_body(*body);
            }
        }
    }

    auto PhysicsWorld2D::create_body(PhysicsBodyDef def) -> std::shared_ptr<PhysicsBody2D> {
        const auto world_id = unpack_world_id(raw_world_id_);
        if (!b2World_IsValid(world_id)) {
            throw std::logic_error("PhysicsWorld2D is not valid");
        }
        auto definition = b2DefaultBodyDef();
        definition.type = to_b2_type(def.type);
        definition.position = to_b2_vec(*this, def.position);
        definition.rotation = b2MakeRot(finite_value(def.rotation));
        definition.linearVelocity = to_b2_vec(*this, def.linear_velocity);
        definition.angularVelocity = finite_value(def.angular_velocity);
        definition.linearDamping = non_negative(def.linear_damping);
        definition.angularDamping = non_negative(def.angular_damping);
        definition.gravityScale = finite_value(def.gravity_scale);
        definition.fixedRotation = def.fixed_rotation;
        definition.isBullet = def.bullet;
        const auto id = b2CreateBody(world_id, &definition);
        if (B2_IS_NULL(id)) {
            throw std::runtime_error("failed to create Box2D body");
        }
        auto body =
            std::shared_ptr<PhysicsBody2D>(new PhysicsBody2D(*this, pack_body_id(id), def.type));
        b2Body_SetUserData(id, body.get());
        body->bind_visual(def.visual);
        bodies_.push_back(body);
        return body;
    }

    void PhysicsWorld2D::destroy_body(PhysicsBody2D& body) {
        if (body.world_ != this) {
            return;
        }
        if (stepping_) {
            if (std::ranges::find(pending_body_destroys_, &body) == pending_body_destroys_.end()) {
                pending_body_destroys_.push_back(&body);
            }
            return;
        }
        // Box2D 会随刚体销毁底层关节，此处只解除外部句柄。
        std::erase_if(joints_, [&body](const auto& joint) {
            if (joint->body_a_ != &body && joint->body_b_ != &body) {
                return false;
            }
            joint->invalidate();
            return true;
        });
        for (const auto& shape: body.shapes_) {
            shape->raw_id_ = 0;
            shape->world_ = nullptr;
            shape->body_ = nullptr;
        }
        body.shapes_.clear();
        if (body.valid()) {
            b2DestroyBody(unpack_body_id(body.raw_id_));
        }
        body.raw_id_ = 0;
        body.world_ = nullptr;
        body.visual_.reset();
        std::erase_if(bodies_, [&body](const auto& owned) { return owned.get() == &body; });
    }

    void PhysicsWorld2D::destroy_shape(PhysicsShape2D& shape) {
        if (shape.world_ != this || shape.destroy_pending_) {
            return;
        }
        if (stepping_) {
            shape.destroy_pending_ = true;
            pending_shape_destroys_.push_back(&shape);
            return;
        }
        auto* owner = shape.body_;
        if (shape.valid()) {
            b2DestroyShape(unpack_shape_id(shape.raw_id_), true);
        }
        shape.raw_id_ = 0;
        shape.world_ = nullptr;
        shape.body_ = nullptr;
        shape.destroy_pending_ = false;
        if (owner != nullptr) {
            std::erase_if(owner->shapes_, [&shape](const auto& owned) {
                return owned.get() == &shape;
            });
        }
    }

    void
    PhysicsWorld2D::validate_joint_bodies(const PhysicsBody2D& a, const PhysicsBody2D& b) const {
        a.require_valid();
        b.require_valid();
        if (&a == &b || a.world_ != this || b.world_ != this) {
            throw std::invalid_argument("joint requires two distinct bodies in this world");
        }
    }

    auto PhysicsWorld2D::store_joint(
        PhysicsBody2D& a,
        PhysicsBody2D& b,
        PhysicsJointType type,
        std::uint64_t raw_id
    ) -> std::shared_ptr<PhysicsJoint2D> {
        if (B2_IS_NULL(b2LoadJointId(raw_id))) {
            throw std::runtime_error("failed to create Box2D joint");
        }
        auto joint = std::shared_ptr<PhysicsJoint2D>(new PhysicsJoint2D(*this, a, b, type, raw_id));
        joints_.push_back(joint);
        return joint;
    }

    auto PhysicsWorld2D::create_distance_joint(
        PhysicsBody2D& a,
        PhysicsBody2D& b,
        foundation::NanPoint anchor_a,
        foundation::NanPoint anchor_b,
        PhysicsDistanceJointDef def
    ) -> std::shared_ptr<PhysicsJoint2D> {
        validate_joint_bodies(a, b);
        auto joint = b2DefaultDistanceJointDef();
        const auto start = to_b2_vec(*this, anchor_a);
        const auto end = to_b2_vec(*this, anchor_b);
        set_joint_anchors(joint, unpack_body_id(a.raw_id_), unpack_body_id(b.raw_id_), start, end);
        const auto scale = config_.pixels_per_meter;
        joint.length = finite_value(def.length ? *def.length / scale : b2Distance(start, end));
        joint.minLength = non_negative(def.min_length.value_or(0.0F) / scale);
        if (def.max_length) {
            joint.maxLength = finite_value(*def.max_length / scale);
        }
        if (joint.length <= 0.0F || joint.maxLength <= 0.0F || joint.minLength > joint.maxLength) {
            throw std::invalid_argument("invalid distance joint length or limits");
        }
        joint.hertz = non_negative(def.hertz);
        joint.dampingRatio = non_negative(def.damping_ratio);
        joint.enableLimit = def.min_length.has_value() || def.max_length.has_value();
        // Box2D 的刚性分支忽略限位。仅限长时用零频弹簧，等长上下界直接固定长度。
        joint.enableSpring = def.enable_spring || joint.enableLimit;
        if (!def.enable_spring) {
            joint.hertz = 0.0F;
        }
        // Box2D clamps distance joint minLength to B2_LINEAR_SLOP (0.005 m * lengthUnitsPerMeter)
        // while keeping maxLength against the unclamped minLength; clamp both so sub-slop limits
        // cannot invert minLength > maxLength and silently disable limits.
        if (joint.enableLimit) {
            const float linear_slop = 0.005F * b2GetLengthUnitsPerMeter();
            joint.minLength = std::max(joint.minLength, linear_slop);
            joint.maxLength = std::max(joint.maxLength, linear_slop);
            if (joint.minLength == joint.maxLength) {
                joint.length = joint.minLength;
            }
        }
        joint.collideConnected = def.collide_connected;
        const auto id = b2CreateDistanceJoint(unpack_world_id(raw_world_id_), &joint);
        return store_joint(a, b, PhysicsJointType::distance, b2StoreJointId(id));
    }

    auto PhysicsWorld2D::create_revolute_joint(
        PhysicsBody2D& a,
        PhysicsBody2D& b,
        foundation::NanPoint anchor,
        PhysicsRevoluteJointDef def
    ) -> std::shared_ptr<PhysicsJoint2D> {
        validate_joint_bodies(a, b);
        auto joint = b2DefaultRevoluteJointDef();
        set_joint_pivot(
            joint,
            unpack_body_id(a.raw_id_),
            unpack_body_id(b.raw_id_),
            to_b2_vec(*this, anchor)
        );
        joint.enableLimit = def.enable_limit;
        joint.lowerAngle = finite_value(def.lower_angle);
        joint.upperAngle = finite_value(def.upper_angle);
        constexpr float MAX_ANGLE = 0.99F * B2_PI;
        if (joint.lowerAngle < -MAX_ANGLE || joint.upperAngle > MAX_ANGLE
            || joint.lowerAngle > joint.upperAngle)
        {
            throw std::invalid_argument("invalid revolute joint angle limits");
        }
        joint.enableMotor = def.enable_motor;
        joint.motorSpeed = finite_value(def.motor_speed);
        joint.maxMotorTorque = to_b2_torque(*this, non_negative(def.max_motor_torque));
        joint.collideConnected = def.collide_connected;
        const auto id = b2CreateRevoluteJoint(unpack_world_id(raw_world_id_), &joint);
        return store_joint(a, b, PhysicsJointType::revolute, b2StoreJointId(id));
    }

    auto PhysicsWorld2D::create_weld_joint(
        PhysicsBody2D& a,
        PhysicsBody2D& b,
        foundation::NanPoint anchor,
        PhysicsWeldJointDef def
    ) -> std::shared_ptr<PhysicsJoint2D> {
        validate_joint_bodies(a, b);
        auto joint = b2DefaultWeldJointDef();
        set_joint_pivot(
            joint,
            unpack_body_id(a.raw_id_),
            unpack_body_id(b.raw_id_),
            to_b2_vec(*this, anchor)
        );
        joint.linearHertz = non_negative(def.linear_hertz);
        joint.angularHertz = non_negative(def.angular_hertz);
        joint.linearDampingRatio = non_negative(def.linear_damping_ratio);
        joint.angularDampingRatio = non_negative(def.angular_damping_ratio);
        joint.collideConnected = def.collide_connected;
        const auto id = b2CreateWeldJoint(unpack_world_id(raw_world_id_), &joint);
        return store_joint(a, b, PhysicsJointType::weld, b2StoreJointId(id));
    }

    void PhysicsWorld2D::destroy_joint(PhysicsJoint2D& joint) {
        if (joint.world_ != this) {
            return;
        }
        if (stepping_) {
            if (!std::ranges::contains(pending_joint_destroys_, &joint)) {
                pending_joint_destroys_.push_back(&joint);
            }
            return;
        }
        if (joint.valid()) {
            b2DestroyJoint(b2LoadJointId(joint.raw_id_));
        }
        joint.invalidate();
        const auto* target = &joint;
        std::erase_if(joints_, [target](const auto& owned) { return owned.get() == target; });
    }

    auto PhysicsWorld2D::joint_count() const noexcept -> std::size_t {
        return joints_.size();
    }

    void PhysicsWorld2D::sync_scene_to_physics() {
        for (const auto& body: bodies_) {
            auto visual = body->visual_.lock();
            if (!body->valid() || visual == nullptr || body->type_ == PhysicsBodyType::dynamic_body)
            {
                continue;
            }
            b2Body_SetTransform(
                unpack_body_id(body->raw_id_),
                to_b2_vec(*this, visual->global_position()),
                b2MakeRot(finite_value(visual->global_rotation()))
            );
        }
    }

    void PhysicsWorld2D::sync_physics_to_scene() {
        for (const auto& body: bodies_) {
            auto visual = body->visual_.lock();
            if (!body->valid() || visual == nullptr || body->type_ != PhysicsBodyType::dynamic_body)
            {
                continue;
            }
            const auto id = unpack_body_id(body->raw_id_);
            visual->set_global_position(from_b2_vec(*this, b2Body_GetPosition(id)));
            const auto parent_rotation =
                visual->parent() != nullptr && visual->parent()->as_node2d() != nullptr
                ? visual->parent()->as_node2d()->global_rotation()
                : 0.0F;
            visual->set_rotation(b2Rot_GetAngle(b2Body_GetRotation(id)) - parent_rotation);
        }
    }

    auto PhysicsWorld2D::step(const float dt) -> int {
        const auto world_id = unpack_world_id(raw_world_id_);
        if (!std::isfinite(dt) || dt < 0.0F || !b2World_IsValid(world_id)) {
            return 0;
        }
        if (stepping_) {
            throw std::logic_error("PhysicsWorld2D::step cannot be re-entered");
        }
        // 回调可以释放世界的最后一个外部所有者，或在请求销毁后抛出异常。
        const auto keep_alive = weak_from_this().lock();
        struct StepScope {
            PhysicsWorld2D& world;
            ~StepScope() {
                world.stepping_ = false;
                world.flush_pending_destroys();
            }
        } scope {*this};
        accumulator_ += dt;
        events_.clear();
        int steps = 0;
        stepping_ = true;
        while (accumulator_ >= config_.fixed_timestep && steps < config_.max_steps_per_tick) {
            sync_scene_to_physics();
            b2World_Step(world_id, config_.fixed_timestep, config_.substeps);
            // 派发期间仍显示前一步的计数。回调抛出时也要结算已完成的物理步。
            struct CompletedStep {
                PhysicsWorld2D& world;
                ~CompletedStep() {
                    world.accumulator_ -= world.config_.fixed_timestep;
                    ++world.total_steps_;
                }
            } completed {*this};
            const auto event_begin = events_.size();
            collect_events();
            for (auto index = event_begin; index < events_.size(); ++index) {
                if (const auto handler = event_handler_) {
                    (*handler)(events_[index]);
                }
            }
            sync_physics_to_scene();
            ++steps;
        }
        if (steps == config_.max_steps_per_tick && accumulator_ >= config_.fixed_timestep) {
            accumulator_ = std::fmod(accumulator_, config_.fixed_timestep);
        }
        return steps;
    }

    void PhysicsWorld2D::physics_step(const float dt) {
        (void)step(dt);
        if (raw_world_id_ != 0 && !bodies_.empty()) {
            request_next_frame();
        }
    }

    void PhysicsWorld2D::destroy_world() {
        for (const auto& joint: joints_) {
            joint->invalidate();
        }
        joints_.clear();
        pending_joint_destroys_.clear();
        for (const auto& body: bodies_) {
            for (const auto& shape: body->shapes_) {
                shape->raw_id_ = 0;
                shape->world_ = nullptr;
                shape->body_ = nullptr;
                shape->destroy_pending_ = false;
            }
            body->shapes_.clear();
            body->raw_id_ = 0;
            body->world_ = nullptr;
            body->visual_.reset();
        }
        bodies_.clear();
        events_.clear();
        pending_body_destroys_.clear();
        pending_shape_destroys_.clear();
        const auto world_id = unpack_world_id(raw_world_id_);
        if (B2_IS_NON_NULL(world_id) && b2World_IsValid(world_id)) {
            b2DestroyWorld(world_id);
        }
        raw_world_id_ = 0;
        accumulator_ = 0.0F;
    }

} // namespace nandina::physics2d
