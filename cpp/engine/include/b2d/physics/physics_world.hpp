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

enum class BodyType : std::uint8_t { None = 0, Dynamic = 1, Static = 2, Kinematic = 3 };
enum class ShapeType : std::uint8_t { Box = 0, Circle = 1, Capsule = 2, Polygon = 3 };

struct Shape {
  ShapeType type = ShapeType::Box;
  Vec2 size = Vec2{Scalar{32}, Scalar{32}};
  Scalar radius = Scalar{16};
  Vec2 offset{};
  std::vector<Vec2> points;

  [[nodiscard]] static Shape box(Scalar width, Scalar height, const Vec2& offset = {}) noexcept {
    Shape shape;
    shape.type = ShapeType::Box;
    shape.size = Vec2{width, height};
    shape.offset = offset;
    return shape;
  }

  [[nodiscard]] static Shape circle(Scalar radius, const Vec2& offset = {}) noexcept {
    Shape shape;
    shape.type = ShapeType::Circle;
    shape.radius = radius;
    shape.offset = offset;
    return shape;
  }

  [[nodiscard]] static Shape capsule(Scalar width, Scalar height, const Vec2& offset = {}) noexcept {
    Shape shape;
    shape.type = ShapeType::Capsule;
    shape.size = Vec2{width, height};
    shape.offset = offset;
    return shape;
  }

  [[nodiscard]] static Shape polygon(std::vector<Vec2> points, const Vec2& offset = {}) {
    Shape shape;
    shape.type = ShapeType::Polygon;
    shape.points = std::move(points);
    shape.offset = offset;
    return shape;
  }

  [[nodiscard]] Aabb bounds(const Vec2& position) const noexcept;
  [[nodiscard]] Scalar halfWidth() const noexcept { return size.x * Scalar{0.5f}; }
  [[nodiscard]] Scalar halfHeight() const noexcept { return size.y * Scalar{0.5f}; }
};

struct BodyDef {
  BodyType type = BodyType::Dynamic;
  Shape shape = Shape::box(32, 32);
  Vec2 velocity{};
  Vec2 acceleration{};
  Scalar gravityScale = Scalar{1};
  Scalar drag = Scalar{0};
  Scalar angularDrag = Scalar{0};
  Scalar angularVelocity = Scalar{0};
  Scalar mass = Scalar{1};
  Scalar restitution = Scalar{0};
  Scalar friction = Scalar{0};
  Scalar maxSpeed = Scalar{0};
  bool immovable = false;
  bool allowGravity = true;
  bool collideWorldBounds = false;
  bool bounceWorldBounds = false;
  bool sensor = false;
  bool fixedRotation = true;
  bool enabled = true;
  std::uint32_t layer = 1u;
  std::uint32_t mask = 0xffffffffu;
  std::string tag;
};

struct Contact {
  std::uint32_t bodyA = 0;
  std::uint32_t bodyB = 0;
  Vec2 point{};
  Vec2 normal{};
  Scalar depth = Scalar{0};
  bool sensor = false;
};

struct RaycastHit {
  bool hit = false;
  std::uint32_t body = 0;
  Vec2 point{};
  Vec2 normal{};
  Scalar distance = Scalar{0};
  std::string tag;
};

struct BodySnapshot {
  Vec2 position{};
  Vec2 velocity{};
  Vec2 acceleration{};
  Scalar rotation = Scalar{0};
  Scalar angularVelocity = Scalar{0};
  Aabb bounds{};
  bool sleeping = false;
  bool grounded = false;
  bool touchingLeft = false;
  bool touchingRight = false;
  bool touchingUp = false;
  bool touchingDown = false;
};

class Body {
 public:
  [[nodiscard]] std::uint32_t id() const noexcept { return id_; }
  [[nodiscard]] BodyType type() const noexcept { return def_.type; }
  [[nodiscard]] const BodyDef& definition() const noexcept { return def_; }
  [[nodiscard]] BodyDef& definition() noexcept { return def_; }
  [[nodiscard]] const Vec2& position() const noexcept { return position_; }
  [[nodiscard]] const Vec2& velocity() const noexcept { return def_.velocity; }
  [[nodiscard]] const Vec2& acceleration() const noexcept { return def_.acceleration; }
  [[nodiscard]] Scalar rotation() const noexcept { return rotation_; }
  [[nodiscard]] const Aabb& bounds() const noexcept { return bounds_; }
  [[nodiscard]] bool enabled() const noexcept { return def_.enabled && def_.type != BodyType::None; }
  [[nodiscard]] bool sleeping() const noexcept { return sleeping_; }
  [[nodiscard]] bool grounded() const noexcept { return grounded_; }
  [[nodiscard]] bool touchingLeft() const noexcept { return touchingLeft_; }
  [[nodiscard]] bool touchingRight() const noexcept { return touchingRight_; }
  [[nodiscard]] bool touchingUp() const noexcept { return touchingUp_; }
  [[nodiscard]] bool touchingDown() const noexcept { return touchingDown_; }
  [[nodiscard]] std::uint32_t ownerEntity() const noexcept { return ownerEntity_; }
  [[nodiscard]] bool active() const noexcept { return active_; }

  void setPosition(const Vec2& position) noexcept;
  void setVelocity(Scalar x, Scalar y) noexcept;
  void setVelocity(const Vec2& velocity) noexcept { setVelocity(velocity.x, velocity.y); }
  void addVelocity(Scalar x, Scalar y) noexcept;
  void setAcceleration(const Vec2& acceleration) noexcept { def_.acceleration = acceleration; }
  void setRotation(Scalar radians) noexcept;
  void setAngularVelocity(Scalar value) noexcept { def_.angularVelocity = value; }
  void setImmovable(bool value) noexcept { def_.immovable = value; }
  void setEnabled(bool value) noexcept;
  void setGravityScale(Scalar value) noexcept { def_.gravityScale = value; }
  void setDrag(Scalar value) noexcept { def_.drag = value; }
  void setMaxSpeed(Scalar value) noexcept { def_.maxSpeed = value; }
  void setCollideWorldBounds(bool value) noexcept { def_.collideWorldBounds = value; }
  void setShape(const Shape& shape) noexcept;
  void setLayer(std::uint32_t layer, std::uint32_t mask) noexcept;
  void applyForce(const Vec2& force, Scalar deltaTime) noexcept;
  void applyImpulse(const Vec2& impulse) noexcept;
  void stop() noexcept;
  [[nodiscard]] BodySnapshot snapshot() const noexcept;

  [[nodiscard]] bool overlaps(const Body& other) const noexcept;
  [[nodiscard]] Vec2 closestPoint(const Vec2& point) const noexcept;
  [[nodiscard]] Scalar distanceTo(const Vec2& point) const noexcept;

 private:
  friend class PhysicsWorld;
  void refreshBounds() noexcept;
  void integrate(Scalar deltaTime, const Vec2& gravity) noexcept;

  std::uint32_t id_ = 0;
  std::uint32_t ownerEntity_ = 0;
  BodyDef def_{};
  Vec2 position_{};
  Vec2 previousPosition_{};
  Scalar rotation_ = Scalar{0};
  Aabb bounds_{};
  bool sleeping_ = false;
  bool grounded_ = false;
  bool touchingLeft_ = false;
  bool touchingRight_ = false;
  bool touchingUp_ = false;
  bool touchingDown_ = false;
  bool active_ = true;
  std::uint32_t sleepingFrames_ = 0;
};

using ContactCallback = std::function<void(const Contact&)>;

struct PhysicsSettings {
  Vec2 gravity{};
  std::uint32_t substeps = 1;
  bool enabled = true;
  bool debugDraw = false;
  bool allowSleep = true;
  Scalar sleepThreshold = Scalar{2};
  std::uint32_t sleepFrames = 40;
  Scalar maxSpeed = Scalar{4000};
  bool quadtreeBroadphase = false;
};

class PhysicsWorld {
 public:
  explicit PhysicsWorld(const PhysicsSettings& settings = {});

  void setGravity(Scalar x, Scalar y) noexcept;
  void setGravity(const Vec2& gravity) noexcept { setGravity(gravity.x, gravity.y); }
  [[nodiscard]] const Vec2& gravity() const noexcept { return settings_.gravity; }
  [[nodiscard]] PhysicsSettings& settings() noexcept { return settings_; }
  [[nodiscard]] const PhysicsSettings& settings() const noexcept { return settings_; }

  void setWorldBounds(const Aabb& bounds) noexcept;
  void setWorldBounds(Scalar x, Scalar y, Scalar width, Scalar height) noexcept;
  [[nodiscard]] const Aabb& worldBounds() const noexcept { return worldBounds_; }
  [[nodiscard]] bool hasWorldBounds() const noexcept { return hasWorldBounds_; }

  [[nodiscard]] std::uint32_t addBody(const BodyDef& definition, const Vec2& position, std::uint32_t ownerEntity = 0);
  [[nodiscard]] Body* body(std::uint32_t id) noexcept;
  [[nodiscard]] const Body* body(std::uint32_t id) const noexcept;
  [[nodiscard]] Body* bodyByOwner(std::uint32_t ownerEntity) noexcept;
  [[nodiscard]] bool removeBody(std::uint32_t id);
  [[nodiscard]] std::vector<std::uint32_t> bodyIds() const;
  [[nodiscard]] std::size_t bodyCount() const noexcept { return bodies_.size(); }
  [[nodiscard]] std::size_t activeBodyCount() const noexcept;

  void step(Scalar deltaTime);
  void clear();

  void setContactHandler(ContactCallback onBegin, ContactCallback onEnd = {});
  void setOverlapHandler(ContactCallback onBegin, ContactCallback onEnd = {});
  [[nodiscard]] const std::vector<Contact>& contacts() const noexcept { return contacts_; }

  [[nodiscard]] RaycastHit raycast(const Vec2& origin, const Vec2& direction, Scalar maxDistance = Scalar{10000},
                                   std::uint32_t layerMask = 0xffffffffu, std::uint32_t ignoreBody = 0) const;
  [[nodiscard]] std::vector<RaycastHit> raycastAll(const Vec2& origin, const Vec2& direction, Scalar maxDistance = Scalar{10000},
                                                   std::uint32_t layerMask = 0xffffffffu) const;
  [[nodiscard]] std::vector<std::uint32_t> queryPoint(const Vec2& point, std::uint32_t layerMask = 0xffffffffu) const;
  [[nodiscard]] std::vector<std::uint32_t> queryAabb(const Aabb& area, std::uint32_t layerMask = 0xffffffffu) const;
  [[nodiscard]] std::vector<std::uint32_t> queryCircle(const Vec2& center, Scalar radius, std::uint32_t layerMask = 0xffffffffu) const;

  [[nodiscard]] bool isGrounded(std::uint32_t bodyId) const noexcept;
  [[nodiscard]] std::size_t colliderCount() const noexcept { return colliderCount_; }
  [[nodiscard]] Aabb computeBounds() const noexcept;
  [[nodiscard]] std::uint32_t generation() const noexcept { return generation_; }

  void setEnabled(bool enabled) noexcept { settings_.enabled = enabled; }
  [[nodiscard]] bool enabled() const noexcept { return settings_.enabled; }

 private:
  void broadphase(std::vector<Contact>& contacts);
  void narrowphase(std::uint32_t bodyA, std::uint32_t bodyB, std::vector<Contact>& contacts) const;
  void resolve(std::vector<Contact>& contacts, Scalar deltaTime);
  void applyWorldBounds(Body& body);
  void dispatchContacts();
  [[nodiscard]] bool shouldCollide(const Body& left, const Body& right) const noexcept;
  [[nodiscard]] bool overlapsShape(const Body& left, const Body& right) const noexcept;

  PhysicsSettings settings_{};
  std::vector<Body> bodies_;
  std::unordered_map<std::uint32_t, std::size_t> indexById_;
  std::unordered_map<std::uint32_t, std::uint32_t> ownerToBody_;
  std::vector<Contact> contacts_;
  std::vector<std::pair<std::uint64_t, Contact>> activeContacts_;
  std::vector<std::pair<std::uint64_t, Contact>> previousContacts_;
  Aabb worldBounds_{};
  bool hasWorldBounds_ = false;
  ContactCallback onContactBegin_;
  ContactCallback onContactEnd_;
  ContactCallback onOverlapBegin_;
  ContactCallback onOverlapEnd_;
  std::uint32_t nextBodyId_ = 1;
  std::size_t colliderCount_ = 0;
  std::uint32_t generation_ = 0;
};

[[nodiscard]] std::uint64_t contactKey(std::uint32_t bodyA, std::uint32_t bodyB) noexcept;

}
