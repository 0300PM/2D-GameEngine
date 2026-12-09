#pragma once

#include "b2d/math/geometry.hpp"
#include "b2d/math/transform.hpp"
#include "b2d/math/vec.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class ColliderType : std::uint8_t { Box = 0, Circle = 1, Polygon = 2 };

using CollisionLayer = std::uint32_t;

[[nodiscard]] constexpr CollisionLayer collisionLayer(std::uint32_t bit) noexcept {
  return bit >= 32u ? 0u : (1u << bit);
}

struct ColliderShape {
  ColliderType type = ColliderType::Box;
  Vec2 size = Vec2{Scalar{32}, Scalar{32}};
  Scalar radius = Scalar{16};
  Vec2 offset{};
  std::vector<Vec2> points;

  [[nodiscard]] static ColliderShape box(Scalar width, Scalar height, const Vec2& offset = {}) noexcept {
    ColliderShape shape;
    shape.type = ColliderType::Box;
    shape.size = Vec2{width, height};
    shape.offset = offset;
    return shape;
  }

  [[nodiscard]] static ColliderShape circle(Scalar radius, const Vec2& offset = {}) noexcept {
    ColliderShape shape;
    shape.type = ColliderType::Circle;
    shape.radius = radius;
    shape.offset = offset;
    return shape;
  }

  [[nodiscard]] static ColliderShape polygon(std::vector<Vec2> points, const Vec2& offset = {}) {
    ColliderShape shape;
    shape.type = ColliderType::Polygon;
    shape.points = std::move(points);
    shape.offset = offset;
    return shape;
  }

  [[nodiscard]] static ColliderShape triangle(Scalar size, const Vec2& offset = {});
  [[nodiscard]] static ColliderShape regularPolygon(int sides, Scalar radius, const Vec2& offset = {});

  [[nodiscard]] std::vector<Vec2> worldPoints(const Vec2& position, Scalar rotation) const;
  [[nodiscard]] Aabb bounds(const Vec2& position, Scalar rotation = Scalar{0}) const;
  [[nodiscard]] Scalar area() const noexcept;
  [[nodiscard]] Vec2 centroid() const noexcept;
  [[nodiscard]] bool convex() const;
  [[nodiscard]] bool valid() const noexcept;
};

struct CollisionFilter {
  CollisionLayer layer = collisionLayer(0);
  CollisionLayer mask = 0xffffffffu;
  bool sensor = false;
  bool triggerOnly = false;

  [[nodiscard]] bool canInteractWith(const CollisionFilter& other) const noexcept {
    const bool blockedBySelf = layer != 0u && (layer & other.mask) == 0u;
    const bool blockedByOther = other.layer != 0u && (other.layer & mask) == 0u;
    return !(blockedBySelf || blockedByOther);
  }
};

struct Manifold {
  std::uint32_t bodyA = 0;
  std::uint32_t bodyB = 0;
  bool colliding = false;
  Vec2 normal{};
  Scalar depth = Scalar{0};
  Vec2 point{};
  std::vector<Vec2> points;
  bool sensor = false;

  [[nodiscard]] Scalar penetrationArea() const noexcept;
  [[nodiscard]] Vec2 direction() const noexcept { return normal * depth; }
};

[[nodiscard]] bool intersectsAabb(const Aabb& left, const Aabb& right) noexcept;
[[nodiscard]] bool intersectsCircles(const Vec2& centerA, Scalar radiusA, const Vec2& centerB, Scalar radiusB) noexcept;
[[nodiscard]] bool pointInPolygon(const Vec2& point, const std::vector<Vec2>& polygon) noexcept;
[[nodiscard]] bool pointInCircle(const Vec2& point, const Vec2& center, Scalar radius) noexcept;

[[nodiscard]] Manifold collideAabb(const Aabb& left, const Aabb& right);
[[nodiscard]] Manifold collideCircleCircle(const Vec2& centerA, Scalar radiusA, const Vec2& centerB, Scalar radiusB);
[[nodiscard]] Manifold collideCircleAabb(const Vec2& center, Scalar radius, const Aabb& box);
[[nodiscard]] Manifold collidePolygonPolygon(const std::vector<Vec2>& left, const std::vector<Vec2>& right);
[[nodiscard]] Manifold collideCirclePolygon(const Vec2& center, Scalar radius, const std::vector<Vec2>& polygon);
[[nodiscard]] Manifold collideShapes(const ColliderShape& left, const Vec2& positionA, Scalar rotationA, const ColliderShape& right,
                                     const Vec2& positionB, Scalar rotationB);

struct RaycastQuery {
  Vec2 origin{};
  Vec2 direction{Vec2::right()};
  Scalar maxDistance = Scalar{10000};
  CollisionLayer layerMask = 0xffffffffu;
  std::uint32_t ignoreBody = 0;
  bool solid = true;
};

struct RaycastResult {
  bool hit = false;
  std::uint32_t body = 0;
  Vec2 point{};
  Vec2 normal{};
  Scalar distance = Scalar{0};
  Scalar fraction = Scalar{0};
  std::string tag;
};

struct ShapeCastResult {
  bool hit = false;
  std::uint32_t body = 0;
  Vec2 point{};
  Vec2 normal{};
  Scalar distance = Scalar{0};
  Scalar fraction = Scalar{0};
};

struct TriggerEvent {
  std::uint32_t bodyA = 0;
  std::uint32_t bodyB = 0;
  Vec2 point{};
  Vec2 normal{};
  Scalar depth = Scalar{0};
};

struct PhysicsEvent {
  std::uint32_t bodyA = 0;
  std::uint32_t bodyB = 0;
  Vec2 normal{};
  Scalar depth = Scalar{0};
  Scalar impulse = Scalar{0};
  Vec2 point{};
};

struct BodyHandle {
  std::uint32_t id = 0;
  std::uint32_t generation = 0;

  [[nodiscard]] bool valid() const noexcept { return id != 0u; }
  [[nodiscard]] bool sameAs(const BodyHandle& other) const noexcept { return id == other.id && generation == other.generation; }
};

struct RigidbodySettings {
  Scalar mass = Scalar{1};
  Scalar inverseMass = Scalar{1};
  Vec2 velocity{};
  Vec2 acceleration{};
  Scalar gravityScale = Scalar{1};
  Scalar linearDamping = Scalar{0};
  Scalar angularVelocity = Scalar{0};
  Scalar angularDamping = Scalar{0};
  Scalar restitution = Scalar{0};
  Scalar friction = Scalar{0.3f};
  Scalar maxSpeed = Scalar{0};
  bool allowGravity = true;
  bool fixedRotation = true;
  bool kinematic = false;
  bool enabled = true;

  void setMass(Scalar value) noexcept;
  void setStatic() noexcept;
  [[nodiscard]] bool isStatic() const noexcept { return inverseMass <= epsilon; }
  [[nodiscard]] Scalar inertia() const noexcept;
  [[nodiscard]] Scalar inverseInertia() const noexcept;
};

struct ColliderSettings {
  ColliderShape shape = ColliderShape::box(32, 32);
  CollisionFilter filter{};
  Vec2 offset{};
  bool enabled = true;
  bool isTrigger = false;
};

class PhysicsBody {
 public:
  [[nodiscard]] std::uint32_t id() const noexcept { return id_; }
  [[nodiscard]] std::uint32_t generation() const noexcept { return generation_; }
  [[nodiscard]] BodyHandle handle() const noexcept { return BodyHandle{id_, generation_}; }
  [[nodiscard]] std::uint32_t ownerEntity() const noexcept { return ownerEntity_; }

  [[nodiscard]] Vec2 position() const noexcept { return position_; }
  [[nodiscard]] Scalar rotation() const noexcept { return rotation_; }
  [[nodiscard]] Vec2 velocity() const noexcept { return settings_.velocity; }
  [[nodiscard]] Vec2 acceleration() const noexcept { return settings_.acceleration; }
  [[nodiscard]] Scalar angularVelocity() const noexcept { return settings_.angularVelocity; }
  [[nodiscard]] const RigidbodySettings& settings() const noexcept { return settings_; }
  [[nodiscard]] const ColliderSettings& collider() const noexcept { return collider_; }
  [[nodiscard]] const Aabb& bounds() const noexcept { return bounds_; }
  [[nodiscard]] bool enabled() const noexcept { return enabled_ && settings_.enabled; }
  [[nodiscard]] bool active() const noexcept { return active_; }
  [[nodiscard]] bool sensor() const noexcept { return collider_.isTrigger || collider_.filter.sensor; }
  [[nodiscard]] bool kinematic() const noexcept { return settings_.kinematic; }
  [[nodiscard]] Scalar mass() const noexcept { return settings_.mass; }

  void setPosition(const Vec2& value) noexcept;
  void setRotation(Scalar radians) noexcept;
  void setVelocity(const Vec2& value) noexcept;
  void setVelocity(Scalar x, Scalar y) noexcept { setVelocity(Vec2{x, y}); }
  void addVelocity(const Vec2& delta) noexcept;
  void setAcceleration(const Vec2& value) noexcept { settings_.acceleration = value; }
  void setAngularVelocity(Scalar value) noexcept { settings_.angularVelocity = value; }
  void setMass(Scalar value) noexcept;
  void setRestitution(Scalar value) noexcept;
  void setFriction(Scalar value) noexcept;
  void setGravityScale(Scalar value) noexcept;
  void setLinearDamping(Scalar value) noexcept;
  void setMaxSpeed(Scalar value) noexcept;
  void setKinematic(bool value) noexcept;
  void setEnabled(bool value) noexcept;
  void setActive(bool value) noexcept;
  void setShape(const ColliderShape& shape) noexcept;
  void setFilter(const CollisionFilter& filter) noexcept;
  void setLayer(CollisionLayer layer, CollisionLayer mask) noexcept;
  void setTrigger(bool value) noexcept;

  void applyForce(const Vec2& force, Scalar deltaTime) noexcept;
  void applyImpulse(const Vec2& impulse) noexcept;
  void applyTorque(Scalar torque, Scalar deltaTime) noexcept;
  void stop() noexcept;

  [[nodiscard]] bool overlaps(const PhysicsBody& other) const noexcept;
  [[nodiscard]] Manifold manifold(const PhysicsBody& other) const;
  [[nodiscard]] Vec2 closestPoint(const Vec2& point) const noexcept;
  [[nodiscard]] Scalar distanceTo(const Vec2& point) const noexcept;
  [[nodiscard]] Vec2 worldCenter() const noexcept { return position_ + collider_.shape.offset; }

 private:
  friend class PhysicsSystem;
  void refreshBounds() noexcept;
  void integrate(Scalar deltaTime, const Vec2& gravity) noexcept;

  std::uint32_t id_ = 0;
  std::uint32_t generation_ = 1;
  std::uint32_t ownerEntity_ = 0;
  Vec2 position_{};
  Scalar rotation_ = Scalar{0};
  Aabb bounds_{};
  RigidbodySettings settings_{};
  ColliderSettings collider_{};
  bool enabled_ = true;
  bool active_ = true;
};

using PhysicsEventHandler = std::function<void(const PhysicsEvent&)>;
using TriggerEventHandler = std::function<void(const TriggerEvent&)>;

struct PhysicsConfig {
  Vec2 gravity{Scalar{0}, Scalar{980}};
  Scalar fixedTimeStep = Scalar{1} / Scalar{60};
  std::uint32_t substeps = 1;
  std::uint32_t velocityIterations = 4;
  std::uint32_t positionIterations = 3;
  Scalar restitutionThreshold = Scalar{1};
  Scalar slop = Scalar{0.01f};
  bool enabled = true;
  bool allowSleep = true;
  bool continuous = false;
};

class PhysicsSystem {
 public:
  explicit PhysicsSystem(const PhysicsConfig& config = {});

  [[nodiscard]] PhysicsConfig& config() noexcept { return config_; }
  [[nodiscard]] const PhysicsConfig& config() const noexcept { return config_; }

  void setGravity(const Vec2& gravity) noexcept;
  [[nodiscard]] Vec2 gravity() const noexcept { return config_.gravity; }
  void setEnabled(bool value) noexcept { config_.enabled = value; }
  [[nodiscard]] bool enabled() const noexcept { return config_.enabled; }

  [[nodiscard]] std::uint32_t createBody(const RigidbodySettings& settings, const ColliderSettings& collider, const Vec2& position,
                                         std::uint32_t ownerEntity = 0);
  [[nodiscard]] std::uint32_t createStatic(const ColliderShape& shape, const Vec2& position, std::uint32_t ownerEntity = 0);
  [[nodiscard]] std::uint32_t createDynamic(const ColliderShape& shape, const Vec2& position, Scalar mass = Scalar{1},
                                            std::uint32_t ownerEntity = 0);
  [[nodiscard]] std::uint32_t createTrigger(const ColliderShape& shape, const Vec2& position, std::uint32_t ownerEntity = 0);

  [[nodiscard]] PhysicsBody* body(std::uint32_t id) noexcept;
  [[nodiscard]] const PhysicsBody* body(std::uint32_t id) const noexcept;
  [[nodiscard]] PhysicsBody* bodyByOwner(std::uint32_t ownerEntity) noexcept;
  [[nodiscard]] const PhysicsBody* bodyByOwner(std::uint32_t ownerEntity) const noexcept;
  [[nodiscard]] bool removeBody(std::uint32_t id);
  [[nodiscard]] bool destroy(std::uint32_t id) { return removeBody(id); }
  [[nodiscard]] std::vector<std::uint32_t> bodyIds() const;
  [[nodiscard]] std::size_t bodyCount() const noexcept { return bodies_.size(); }
  [[nodiscard]] std::size_t activeBodyCount() const noexcept;
  [[nodiscard]] std::uint32_t generation() const noexcept { return generation_; }

  void step(Scalar deltaTime);
  void clear();

  void setCollisionHandler(PhysicsEventHandler onBegin, PhysicsEventHandler onEnd = {});
  void setTriggerHandler(TriggerEventHandler onBegin, TriggerEventHandler onEnd = {});
  [[nodiscard]] const std::vector<Manifold>& manifolds() const noexcept { return manifolds_; }
  [[nodiscard]] std::size_t contactCount() const noexcept { return manifolds_.size(); }

  [[nodiscard]] RaycastResult raycast(const Vec2& origin, const Vec2& direction, Scalar maxDistance = Scalar{10000},
                                      CollisionLayer layerMask = 0xffffffffu, std::uint32_t ignoreBody = 0) const;
  [[nodiscard]] RaycastResult raycast(const RaycastQuery& query) const;
  [[nodiscard]] std::vector<RaycastResult> raycastAll(const RaycastQuery& query) const;
  [[nodiscard]] std::vector<RaycastResult> raycastAll(const Vec2& origin, const Vec2& direction, Scalar maxDistance = Scalar{10000},
                                                      CollisionLayer layerMask = 0xffffffffu) const;
  [[nodiscard]] ShapeCastResult circleCast(const Vec2& origin, Scalar radius, const Vec2& direction, Scalar maxDistance,
                                           CollisionLayer layerMask = 0xffffffffu, std::uint32_t ignoreBody = 0) const;
  [[nodiscard]] std::vector<std::uint32_t> queryPoint(const Vec2& point, CollisionLayer layerMask = 0xffffffffu) const;
  [[nodiscard]] std::vector<std::uint32_t> queryAabb(const Aabb& area, CollisionLayer layerMask = 0xffffffffu) const;
  [[nodiscard]] std::vector<std::uint32_t> queryCircle(const Vec2& center, Scalar radius, CollisionLayer layerMask = 0xffffffffu) const;
  [[nodiscard]] std::vector<std::uint32_t> queryPolygon(const std::vector<Vec2>& polygon, CollisionLayer layerMask = 0xffffffffu) const;

  [[nodiscard]] bool grounded(std::uint32_t id) const noexcept;
  [[nodiscard]] std::size_t colliderCount() const noexcept;
  [[nodiscard]] Aabb bounds() const noexcept;

 private:
  void broadphase(std::vector<std::pair<std::uint32_t, std::uint32_t>>& pairs) const;
  void narrowphase(std::vector<Manifold>& manifolds) const;
  void resolve(std::vector<Manifold>& manifolds);
  void dispatch();
  [[nodiscard]] bool shouldCollide(const PhysicsBody& left, const PhysicsBody& right) const noexcept;
  [[nodiscard]] Manifold shapeManifold(const PhysicsBody& left, const PhysicsBody& right) const;

  PhysicsConfig config_{};
  std::vector<PhysicsBody> bodies_;
  std::unordered_map<std::uint32_t, std::size_t> indexById_;
  std::unordered_map<std::uint32_t, std::uint32_t> ownerToBody_;
  std::vector<Manifold> manifolds_;
  std::vector<std::pair<std::uint64_t, Manifold>> activeContacts_;
  std::vector<std::pair<std::uint64_t, Manifold>> previousContacts_;
  PhysicsEventHandler onCollisionBegin_;
  PhysicsEventHandler onCollisionEnd_;
  TriggerEventHandler onTriggerBegin_;
  TriggerEventHandler onTriggerEnd_;
  std::uint32_t nextBodyId_ = 1;
  std::uint32_t generation_ = 0;
};

[[nodiscard]] std::uint64_t manifoldKey(std::uint32_t bodyA, std::uint32_t bodyB) noexcept;

}
