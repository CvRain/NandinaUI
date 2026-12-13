#ifndef NANDINA_EXPERIMENT_PHYSICS_WORLD2D_HPP
#define NANDINA_EXPERIMENT_PHYSICS_WORLD2D_HPP

#include "../foundation/geometry.hpp"
#include "../scene/node2d.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace nandina::scene
{
    class NanNode2D;
}

namespace nandina::physics2d
{

    enum class PhysicsBodyType {
        static_body,
        kinematic_body,
        dynamic_body,
    };

    struct PhysicsWorldConfig {
        foundation::NanPoint gravity {0.0F, 980.0F};
        float pixels_per_meter = 100.0F;
        float fixed_timestep = 1.0F / 60.0F;
        int substeps = 4;
        int max_steps_per_tick = 8;
    };

    struct PhysicsBodyDef {
        PhysicsBodyType type = PhysicsBodyType::static_body;
        foundation::NanPoint position {};
        float rotation = 0.0F;
        foundation::NanPoint linear_velocity {};
        float angular_velocity = 0.0F;
        bool fixed_rotation = false;
        bool bullet = false;
        std::shared_ptr<scene::NanNode2D> visual;
        float linear_damping = 0.0F;
        float angular_damping = 0.0F;
        float gravity_scale = 1.0F;
    };

    struct PhysicsFilter {
        std::uint64_t category = 1;
        std::uint64_t mask = ~std::uint64_t {0};
        int group = 0;
    };

    struct PhysicsShapeDef {
        float density = 1.0F;
        float friction = 0.6F;
        float restitution = 0.0F;
        PhysicsFilter filter {};
        bool sensor = false;
        bool enable_events = true;
    };

    enum class PhysicsShapeType {
        box,
        circle,
    };

    enum class PhysicsJointType {
        distance,
        revolute,
        weld,
    };

    /// 未指定静长时取初始锚距。指定任一边界即可限制长度，弹簧可独立开关。
    struct PhysicsDistanceJointDef {
        std::optional<float> length;
        bool enable_spring = false;
        float hertz = 0.0F;
        float damping_ratio = 0.0F;
        std::optional<float> min_length;
        std::optional<float> max_length;
        bool collide_connected = false;
    };

    /// 限位相对于创建时的姿态（rad），马达速度为 rad/s，最大力矩为 kg·px²/s²。
    struct PhysicsRevoluteJointDef {
        bool enable_limit = false;
        float lower_angle = 0.0F;
        float upper_angle = 0.0F;
        bool enable_motor = false;
        float motor_speed = 0.0F;
        float max_motor_torque = 0.0F;
        bool collide_connected = false;
    };

    /// 频率为零表示对应方向刚性焊接。
    struct PhysicsWeldJointDef {
        float linear_hertz = 0.0F;
        float angular_hertz = 0.0F;
        float linear_damping_ratio = 0.0F;
        float angular_damping_ratio = 0.0F;
        bool collide_connected = false;
    };

    enum class PhysicsTouchKind {
        contact_begin,
        contact_end,
        sensor_begin,
        sensor_end,
    };

    class PhysicsWorld2D;
    class PhysicsShape2D;

    /// 查询与形状的 category 都要命中对方的 mask。
    struct PhysicsQueryFilter {
        std::uint64_t category = 1;
        std::uint64_t mask = ~std::uint64_t {0};
    };

    struct PhysicsRaycastHit {
        std::shared_ptr<PhysicsShape2D> shape;
        foundation::NanPoint point;
        foundation::NanPoint normal;
        float fraction;
    };

    struct PhysicsTouchEvent {
        PhysicsTouchKind kind;
        std::shared_ptr<PhysicsShape2D> first;
        std::shared_ptr<PhysicsShape2D> second;
    };

    class PhysicsBody2D final {
        friend class PhysicsWorld2D;

    public:
        ~PhysicsBody2D() = default;
        PhysicsBody2D(const PhysicsBody2D&) = delete;
        auto operator=(const PhysicsBody2D&) -> PhysicsBody2D& = delete;

        [[nodiscard]] auto valid() const -> bool;
        [[nodiscard]] auto type() const -> PhysicsBodyType;
        [[nodiscard]] auto position() const -> foundation::NanPoint;
        void set_position(foundation::NanPoint position);
        [[nodiscard]] auto rotation() const -> float;
        void set_rotation(float radians);
        [[nodiscard]] auto linear_velocity() const -> foundation::NanPoint;
        void set_linear_velocity(foundation::NanPoint velocity);
        [[nodiscard]] auto angular_velocity() const -> float;
        void set_angular_velocity(float radians_per_second);
        [[nodiscard]] auto mass() const -> float;
        /// 世界坐标用 px。力用 kg·px/s²，线冲量用 kg·px/s，力矩和角冲量多一个 px 因子。
        void
        apply_force(foundation::NanPoint force, foundation::NanPoint world_point, bool wake = true);
        void apply_force_to_center(foundation::NanPoint force, bool wake = true);
        void apply_linear_impulse(
            foundation::NanPoint impulse,
            foundation::NanPoint world_point,
            bool wake = true
        );
        void apply_linear_impulse_to_center(foundation::NanPoint impulse, bool wake = true);
        void apply_torque(float torque, bool wake = true);
        void apply_angular_impulse(float impulse, bool wake = true);
        void set_gravity_scale(float scale);
        [[nodiscard]] auto gravity_scale() const -> float;
        void set_linear_damping(float damping);
        void set_angular_damping(float damping);

        [[nodiscard]] auto visual() const -> scene::NanNode2D*;
        void bind_visual(const std::shared_ptr<scene::NanNode2D>& visual);
        [[nodiscard]] auto shape_count() const -> std::size_t;
        auto create_box(foundation::NanSize size, PhysicsShapeDef def = {})
            -> std::shared_ptr<PhysicsShape2D>;
        auto create_circle(float radius, PhysicsShapeDef def = {})
            -> std::shared_ptr<PhysicsShape2D>;
        void destroy_shape(PhysicsShape2D& shape);

    private:
        void require_valid() const;
        PhysicsBody2D(PhysicsWorld2D& world, std::uint64_t raw_id, PhysicsBodyType type);

        PhysicsWorld2D* world_;
        std::uint64_t raw_id_ = 0;
        PhysicsBodyType type_;
        std::weak_ptr<scene::NanNode2D> visual_;
        std::vector<std::shared_ptr<PhysicsShape2D>> shapes_;
    };

    class PhysicsShape2D final {
        friend class PhysicsWorld2D;
        friend class PhysicsBody2D;

    public:
        ~PhysicsShape2D() = default;
        PhysicsShape2D(const PhysicsShape2D&) = delete;
        auto operator=(const PhysicsShape2D&) -> PhysicsShape2D& = delete;

        [[nodiscard]] auto valid() const -> bool;
        [[nodiscard]] auto type() const -> PhysicsShapeType;
        [[nodiscard]] auto sensor() const -> bool;
        [[nodiscard]] auto body() const -> PhysicsBody2D*;
        [[nodiscard]] auto filter() const -> PhysicsFilter;
        void set_filter(PhysicsFilter filter);

    private:
        PhysicsShape2D(
            PhysicsWorld2D& world,
            PhysicsBody2D& body,
            std::uint64_t raw_id,
            PhysicsShapeType type,
            bool sensor
        );

        PhysicsWorld2D* world_;
        PhysicsBody2D* body_;
        std::uint64_t raw_id_ = 0;
        PhysicsShapeType type_;
        bool sensor_;
        bool destroy_pending_ = false;
    };

    /// 世界持有关节。任一端或世界销毁后，外部句柄失效，两端借用指针均返回空。
    class PhysicsJoint2D final {
        friend class PhysicsWorld2D;

    public:
        PhysicsJoint2D(const PhysicsJoint2D&) = delete;
        auto operator=(const PhysicsJoint2D&) -> PhysicsJoint2D& = delete;

        [[nodiscard]] auto valid() const -> bool;
        [[nodiscard]] auto type() const noexcept -> PhysicsJointType;
        [[nodiscard]] auto body_a() const noexcept -> PhysicsBody2D*;
        [[nodiscard]] auto body_b() const noexcept -> PhysicsBody2D*;
        [[nodiscard]] auto collide_connected() const -> bool;

    private:
        PhysicsJoint2D(
            PhysicsWorld2D& world,
            PhysicsBody2D& a,
            PhysicsBody2D& b,
            PhysicsJointType type,
            std::uint64_t raw_id
        );
        void invalidate() noexcept;

        PhysicsWorld2D* world_;
        PhysicsBody2D* body_a_;
        PhysicsBody2D* body_b_;
        PhysicsJointType type_;
        std::uint64_t raw_id_;
    };

    class PhysicsWorld2D final: public scene::NanNode2D {
    public:
        explicit PhysicsWorld2D(PhysicsWorldConfig config = {});
        ~PhysicsWorld2D() override;

        [[nodiscard]] static auto create(PhysicsWorldConfig config = {})
            -> std::shared_ptr<PhysicsWorld2D>;

        [[nodiscard]] auto config() const -> const PhysicsWorldConfig&;
        [[nodiscard]] auto body_count() const -> std::size_t;
        [[nodiscard]] auto accumulator() const -> float;
        [[nodiscard]] auto total_steps() const -> std::size_t;
        [[nodiscard]] auto events() const -> const std::vector<PhysicsTouchEvent>&;
        void set_event_handler(std::function<void(const PhysicsTouchEvent&)> handler);

        [[nodiscard]] auto pixels_to_meters(foundation::NanPoint value) const
            -> foundation::NanPoint;
        [[nodiscard]] auto meters_to_pixels(foundation::NanPoint value) const
            -> foundation::NanPoint;

        auto create_body(PhysicsBodyDef def = {}) -> std::shared_ptr<PhysicsBody2D>;
        void destroy_body(PhysicsBody2D& body);
        void destroy_shape(PhysicsShape2D& shape);
        /// 锚点均为世界像素坐标。两端必须是当前世界中不同的有效刚体。
        auto create_distance_joint(
            PhysicsBody2D& a,
            PhysicsBody2D& b,
            foundation::NanPoint anchor_a,
            foundation::NanPoint anchor_b,
            PhysicsDistanceJointDef def = {}
        ) -> std::shared_ptr<PhysicsJoint2D>;
        auto create_revolute_joint(
            PhysicsBody2D& a,
            PhysicsBody2D& b,
            foundation::NanPoint anchor,
            PhysicsRevoluteJointDef def = {}
        ) -> std::shared_ptr<PhysicsJoint2D>;
        auto create_weld_joint(
            PhysicsBody2D& a,
            PhysicsBody2D& b,
            foundation::NanPoint anchor,
            PhysicsWeldJointDef def = {}
        ) -> std::shared_ptr<PhysicsJoint2D>;
        /// 事件回调中的销毁在本次 step 结束时生效。
        void destroy_joint(PhysicsJoint2D& joint);
        [[nodiscard]] auto joint_count() const noexcept -> std::size_t;

        /// 矩形须有正面积。点查询按实际形状判定，包含传感器。
        [[nodiscard]] auto
        query_aabb(foundation::NanRect rect, PhysicsQueryFilter filter = {}) const
            -> std::vector<std::shared_ptr<PhysicsShape2D>>;
        [[nodiscard]] auto
        query_point(foundation::NanPoint point, PhysicsQueryFilter filter = {}) const
            -> std::vector<std::shared_ptr<PhysicsShape2D>>;
        /// 世界像素线段须有非零长度。忽略起点重叠，全部命中按 fraction 递增排列。
        [[nodiscard]] auto raycast_closest(
            foundation::NanPoint origin,
            foundation::NanPoint target,
            PhysicsQueryFilter filter = {}
        ) const -> std::optional<PhysicsRaycastHit>;
        [[nodiscard]] auto raycast_all(
            foundation::NanPoint origin,
            foundation::NanPoint target,
            PhysicsQueryFilter filter = {}
        ) const -> std::vector<PhysicsRaycastHit>;

        auto step(float dt) -> int;
        void physics_step(float dt) override;

    private:
        friend class PhysicsBody2D;

        void validate_joint_bodies(const PhysicsBody2D& a, const PhysicsBody2D& b) const;
        auto
        store_joint(PhysicsBody2D& a, PhysicsBody2D& b, PhysicsJointType type, std::uint64_t raw_id)
            -> std::shared_ptr<PhysicsJoint2D>;
        [[nodiscard]] auto query_bounds(
            foundation::NanPoint lower,
            foundation::NanPoint upper,
            PhysicsQueryFilter filter,
            bool test_point
        ) const -> std::vector<std::shared_ptr<PhysicsShape2D>>;
        [[nodiscard]] auto find_shape(std::uint64_t raw_shape_id) const
            -> std::shared_ptr<PhysicsShape2D>;
        void collect_events();
        void flush_pending_destroys();
        void sync_scene_to_physics();
        void sync_physics_to_scene();
        void destroy_world();

        PhysicsWorldConfig config_;
        std::uint32_t raw_world_id_ = 0;
        std::vector<std::shared_ptr<PhysicsBody2D>> bodies_;
        std::vector<std::shared_ptr<PhysicsJoint2D>> joints_;
        float accumulator_ = 0.0F;
        std::size_t total_steps_ = 0;
        bool stepping_ = false;
        std::vector<PhysicsTouchEvent> events_;
        std::shared_ptr<std::function<void(const PhysicsTouchEvent&)>> event_handler_;
        std::vector<PhysicsJoint2D*> pending_joint_destroys_;
        std::vector<PhysicsBody2D*> pending_body_destroys_;
        std::vector<PhysicsShape2D*> pending_shape_destroys_;
    };

} // namespace nandina::physics2d

#endif // NANDINA_EXPERIMENT_PHYSICS_WORLD2D_HPP
