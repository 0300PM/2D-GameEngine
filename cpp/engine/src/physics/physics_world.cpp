#include "b2d/physics/physics_world.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace b2d {

Aabb Shape::bounds(const Vec2& position) const noexcept {
  switch (type) {
    case ShapeType::Circle:
      return Aabb::fromCenterSize(position + offset, Vec2{radius * Scalar{2}, radius * Scalar{2}});
    case ShapeType::Capsule:
      return Aabb::fromCenterSize(position + offset, Vec2{size.x, size.y});
    case ShapeType::Polygon: {
      if (points.empty()) return Aabb::fromCenterSize(position, size);
      Vec2 minimum = points.front();
      Vec2 maximum = points.front();
      for (const auto& point : points) {
        minimum = b2d::min(minimum, point);
        maximum = b2d::max(maximum, point);
      }
      return Aabb{minimum + position + offset, maximum + position + offset};
    }
    default:
      return Aabb::fromCenterSize(position + offset, size);
  }
}

void Body::setPosition(const Vec2& position) noexcept {
  position_ = position;
  refreshBounds();
}

void Body::setVelocity(Scalar x, Scalar y) noexcept {
  def_.velocity = Vec2{x, y};
  sleeping_ = false;
  sleepingFrames_ = 0;
}

void Body::addVelocity(Scalar x, Scalar y) noexcept {
  def_.velocity.x += x;
  def_.velocity.y += y;
  sleeping_ = false;
  sleepingFrames_ = 0;
}

void Body::setRotation(Scalar radians) noexcept {
  rotation_ = radians;
  refreshBounds();
}

void Body::setEnabled(bool value) noexcept {
  def_.enabled = value;
  active_ = value;
}

void Body::setShape(const Shape& shape) noexcept {
  def_.shape = shape;
  refreshBounds();
}

void Body::setLayer(std::uint32_t layer, std::uint32_t mask) noexcept {
  def_.layer = layer;
  def_.mask = mask;
}

void Body::applyForce(const Vec2& force, Scalar deltaTime) noexcept {
  if (def_.mass <= epsilon) return;
  const Vec2 acceleration = force / def_.mass;
  def_.velocity += acceleration * deltaTime;
  sleeping_ = false;
  sleepingFrames_ = 0;
}

void Body::applyImpulse(const Vec2& impulse) noexcept {
  if (def_.mass <= epsilon) return;
  def_.velocity += impulse / def_.mass;
  sleeping_ = false;
  sleepingFrames_ = 0;
}

void Body::stop() noexcept {
  def_.velocity = Vec2{};
  def_.acceleration = Vec2{};
  def_.angularVelocity = Scalar{0};
}

BodySnapshot Body::snapshot() const noexcept {
  BodySnapshot state;
  state.position = position_;
  state.velocity = def_.velocity;
  state.acceleration = def_.acceleration;
  state.rotation = rotation_;
  state.angularVelocity = def_.angularVelocity;
  state.bounds = bounds_;
  state.sleeping = sleeping_;
  state.grounded = grounded_;
  state.touchingLeft = touchingLeft_;
  state.touchingRight = touchingRight_;
  state.touchingUp = touchingUp_;
  state.touchingDown = touchingDown_;
  return state;
}

bool Body::overlaps(const Body& other) const noexcept { return bounds_.overlaps(other.bounds_); }

Vec2 Body::closestPoint(const Vec2& point) const noexcept {
  if (def_.shape.type == ShapeType::Circle) {
    const Vec2 center = position_ + def_.shape.offset;
    const Vec2 delta = point - center;
    const Scalar length = delta.length();
    if (length <= def_.shape.radius || length <= epsilon) return point;
    return center + delta * (def_.shape.radius / length);
  }
  return bounds_.rect().closestPoint(point);
}

Scalar Body::distanceTo(const Vec2& point) const noexcept { return closestPoint(point).distance(point); }

void Body::refreshBounds() noexcept {
  bounds_ = def_.shape.bounds(position_);
  previousPosition_ = position_;
}

void Body::integrate(Scalar deltaTime, const Vec2& gravity) noexcept {
  if (!enabled() || def_.type != BodyType::Dynamic || sleeping_) return;
  previousPosition_ = position_;
  if (def_.allowGravity) def_.velocity += gravity * (def_.gravityScale * deltaTime);
  def_.velocity += def_.acceleration * deltaTime;
  if (def_.drag > epsilon) {
    const Scalar damping = Scalar{1} / (Scalar{1} + def_.drag * deltaTime);
    def_.velocity *= damping;
  }
  const Scalar limit = def_.maxSpeed > epsilon ? def_.maxSpeed : Scalar{0};
  if (limit > Scalar{0} && def_.velocity.lengthSquared() > limit * limit) def_.velocity = def_.velocity.normalized() * limit;
  position_ += def_.velocity * deltaTime;
  if (!def_.fixedRotation && std::fabs(def_.angularVelocity) > epsilon) rotation_ = wrapAngle(rotation_ + def_.angularVelocity * deltaTime);
  grounded_ = false;
  touchingLeft_ = false;
  touchingRight_ = false;
  touchingUp_ = false;
  touchingDown_ = false;
  refreshBounds();
}

std::uint64_t contactKey(std::uint32_t bodyA, std::uint32_t bodyB) noexcept {
  const std::uint32_t low = bodyA < bodyB ? bodyA : bodyB;
  const std::uint32_t high = bodyA < bodyB ? bodyB : bodyA;
  return (static_cast<std::uint64_t>(low) << 32u) | static_cast<std::uint64_t>(high);
}

PhysicsWorld::PhysicsWorld(const PhysicsSettings& settings) : settings_(settings) {}

void PhysicsWorld::setGravity(Scalar x, Scalar y) noexcept {
  settings_.gravity = Vec2{x, y};
}

void PhysicsWorld::setWorldBounds(const Aabb& bounds) noexcept {
  worldBounds_ = bounds;
  hasWorldBounds_ = true;
}

void PhysicsWorld::setWorldBounds(Scalar x, Scalar y, Scalar width, Scalar height) noexcept {
  setWorldBounds(Aabb{Vec2{x, y}, Vec2{x + width, y + height}});
}

std::uint32_t PhysicsWorld::addBody(const BodyDef& definition, const Vec2& position, std::uint32_t ownerEntity) {
  Body body;
  body.id_ = nextBodyId_++;
  body.def_ = definition;
  body.position_ = position;
  body.ownerEntity_ = ownerEntity;
  body.active_ = definition.enabled && definition.type != BodyType::None;
  body.refreshBounds();
  bodies_.push_back(std::move(body));
  indexById_[bodies_.back().id_] = bodies_.size() - 1;
  if (ownerEntity != 0u) ownerToBody_[ownerEntity] = bodies_.back().id_;
  colliderCount_ = bodies_.size();
  ++generation_;
  return bodies_.back().id_;
}

Body* PhysicsWorld::body(std::uint32_t id) noexcept {
  const auto iterator = indexById_.find(id);
  if (iterator == indexById_.end()) return nullptr;
  if (iterator->second >= bodies_.size()) return nullptr;
  return &bodies_[iterator->second];
}

const Body* PhysicsWorld::body(std::uint32_t id) const noexcept {
  const auto iterator = indexById_.find(id);
  if (iterator == indexById_.end()) return nullptr;
  if (iterator->second >= bodies_.size()) return nullptr;
  return &bodies_[iterator->second];
}

Body* PhysicsWorld::bodyByOwner(std::uint32_t ownerEntity) noexcept {
  const auto iterator = ownerToBody_.find(ownerEntity);
  if (iterator == ownerToBody_.end()) return nullptr;
  return body(iterator->second);
}

bool PhysicsWorld::removeBody(std::uint32_t id) {
  const auto iterator = indexById_.find(id);
  if (iterator == indexById_.end()) return false;
  const std::size_t position = iterator->second;
  const std::uint32_t owner = bodies_[position].ownerEntity();
  if (owner != 0u) ownerToBody_.erase(owner);
  indexById_.erase(iterator);
  if (position != bodies_.size() - 1) {
    bodies_[position] = std::move(bodies_.back());
    indexById_[bodies_[position].id()] = position;
  }
  bodies_.pop_back();
  colliderCount_ = bodies_.size();
  ++generation_;
  return true;
}

std::vector<std::uint32_t> PhysicsWorld::bodyIds() const {
  std::vector<std::uint32_t> ids;
  ids.reserve(bodies_.size());
  for (const auto& body : bodies_) ids.push_back(body.id());
  return ids;
}

std::size_t PhysicsWorld::activeBodyCount() const noexcept {
  std::size_t total = 0;
  for (const auto& body : bodies_) {
    if (body.enabled()) ++total;
  }
  return total;
}

void PhysicsWorld::clear() {
  bodies_.clear();
  indexById_.clear();
  ownerToBody_.clear();
  contacts_.clear();
  activeContacts_.clear();
  previousContacts_.clear();
  colliderCount_ = 0;
  ++generation_;
}

void PhysicsWorld::setContactHandler(ContactCallback onBegin, ContactCallback onEnd) {
  onContactBegin_ = std::move(onBegin);
  onContactEnd_ = std::move(onEnd);
}

void PhysicsWorld::setOverlapHandler(ContactCallback onBegin, ContactCallback onEnd) {
  onOverlapBegin_ = std::move(onBegin);
  onOverlapEnd_ = std::move(onEnd);
}

void PhysicsWorld::step(Scalar deltaTime) {
  if (!settings_.enabled || deltaTime <= Scalar{0}) return;
  const std::uint32_t substeps = settings_.substeps < 1u ? 1u : settings_.substeps;
  const Scalar step = deltaTime / static_cast<Scalar>(substeps);
  for (std::uint32_t iteration = 0; iteration < substeps; ++iteration) {
    for (auto& body : bodies_) {
      body.integrate(step, settings_.gravity);
      if (hasWorldBounds_) applyWorldBounds(body);
    }
    contacts_.clear();
    broadphase(contacts_);
    resolve(contacts_, step);
  }
  dispatchContacts();
  if (settings_.allowSleep) {
    for (auto& body : bodies_) {
      if (body.def_.type != BodyType::Dynamic || !body.enabled()) continue;
      if (body.def_.velocity.lengthSquared() <= settings_.sleepThreshold * settings_.sleepThreshold) {
        ++body.sleepingFrames_;
        if (body.sleepingFrames_ >= settings_.sleepFrames) body.sleeping_ = true;
      } else {
        body.sleepingFrames_ = 0;
        body.sleeping_ = false;
      }
    }
  }
  ++generation_;
}

void PhysicsWorld::applyWorldBounds(Body& body) {
  if (!body.def_.collideWorldBounds || body.def_.type != BodyType::Dynamic) return;
  Aabb bounds = body.bounds_;
  Vec2 position = body.position_;
  bool touched = false;
  if (bounds.min.x < worldBounds_.min.x) {
    position.x += worldBounds_.min.x - bounds.min.x;
    if (body.def_.velocity.x < Scalar{0}) body.def_.velocity.x = body.def_.bounceWorldBounds ? -body.def_.velocity.x * body.def_.restitution : Scalar{0};
    body.touchingLeft_ = true;
    touched = true;
  } else if (bounds.max.x > worldBounds_.max.x) {
    position.x -= bounds.max.x - worldBounds_.max.x;
    if (body.def_.velocity.x > Scalar{0}) body.def_.velocity.x = body.def_.bounceWorldBounds ? -body.def_.velocity.x * body.def_.restitution : Scalar{0};
    body.touchingRight_ = true;
    touched = true;
  }
  if (bounds.min.y < worldBounds_.min.y) {
    position.y += worldBounds_.min.y - bounds.min.y;
    if (body.def_.velocity.y < Scalar{0}) body.def_.velocity.y = body.def_.bounceWorldBounds ? -body.def_.velocity.y * body.def_.restitution : Scalar{0};
    body.touchingUp_ = true;
    touched = true;
  } else if (bounds.max.y > worldBounds_.max.y) {
    position.y -= bounds.max.y - worldBounds_.max.y;
    if (body.def_.velocity.y > Scalar{0}) body.def_.velocity.y = body.def_.bounceWorldBounds ? -body.def_.velocity.y * body.def_.restitution : Scalar{0};
    body.touchingDown_ = true;
    body.grounded_ = true;
    touched = true;
  }
  if (touched) body.setPosition(position);
}

bool PhysicsWorld::shouldCollide(const Body& left, const Body& right) const noexcept {
  if (left.id() == right.id()) return false;
  if (!left.enabled() || !right.enabled()) return false;
  if ((left.def_.layer & right.def_.mask) == 0u) return false;
  if ((right.def_.layer & left.def_.mask) == 0u) return false;
  if (left.def_.type == BodyType::Static && right.def_.type == BodyType::Static) return false;
  if (left.def_.type == BodyType::Kinematic && right.def_.type == BodyType::Kinematic) return false;
  return true;
}

void PhysicsWorld::broadphase(std::vector<Contact>& contacts) {
  const std::size_t count = bodies_.size();
  if (count < 2) return;
  for (std::size_t left = 0; left + 1 < count; ++left) {
    Body& first = bodies_[left];
    if (!first.enabled()) continue;
    for (std::size_t right = left + 1; right < count; ++right) {
      Body& second = bodies_[right];
      if (!second.enabled()) continue;
      if (!first.bounds_.overlaps(second.bounds_)) continue;
      if (!shouldCollide(first, second)) continue;
      narrowphase(first.id(), second.id(), contacts);
    }
  }
}

void PhysicsWorld::narrowphase(std::uint32_t bodyA, std::uint32_t bodyB, std::vector<Contact>& contacts) const {
  const Body* first = body(bodyA);
  const Body* second = body(bodyB);
  if (first == nullptr || second == nullptr) return;
  const Aabb& boundsA = first->bounds_;
  const Aabb& boundsB = second->bounds_;
  const Vec2 overlapLeft{boundsA.max.x - boundsB.min.x, boundsA.max.y - boundsB.min.y};
  const Vec2 overlapRight{boundsB.max.x - boundsA.min.x, boundsB.max.y - boundsA.min.y};
  Contact contact;
  contact.bodyA = bodyA;
  contact.bodyB = bodyB;
  contact.sensor = first->def_.sensor || second->def_.sensor;
  if (first->def_.shape.type == ShapeType::Circle && second->def_.shape.type == ShapeType::Circle) {
    const Vec2 centerA = first->position_ + first->def_.shape.offset;
    const Vec2 centerB = second->position_ + second->def_.shape.offset;
    const Vec2 delta = centerB - centerA;
    const Scalar distance = delta.length();
    const Scalar combined = first->def_.shape.radius + second->def_.shape.radius;
    if (distance >= combined || distance <= epsilon) return;
    contact.normal = delta / distance;
    contact.depth = combined - distance;
    contact.point = centerA + contact.normal * first->def_.shape.radius;
    contacts.push_back(contact);
    return;
  }
  const Scalar depthX = minOf(overlapLeft.x, overlapRight.x);
  const Scalar depthY = minOf(overlapLeft.y, overlapRight.y);
  if (depthX <= Scalar{0} || depthY <= Scalar{0}) return;
  if (depthX < depthY) {
    contact.depth = depthX;
    contact.normal = Vec2{overlapLeft.x < overlapRight.x ? Scalar{1} : Scalar{-1}, Scalar{0}};
  } else {
    contact.depth = depthY;
    contact.normal = Vec2{Scalar{0}, overlapLeft.y < overlapRight.y ? Scalar{1} : Scalar{-1}};
  }
  contact.point = Vec2{maxOf(boundsA.min.x, boundsB.min.x) + minOf(boundsA.max.x, boundsB.max.x),
                       maxOf(boundsA.min.y, boundsB.min.y) + minOf(boundsA.max.y, boundsB.max.y)} *
                  Scalar{0.5f};
  contacts.push_back(contact);
}

void PhysicsWorld::resolve(std::vector<Contact>& contacts, Scalar deltaTime) {
  (void)deltaTime;
  for (const auto& contact : contacts) {
    Body* first = body(contact.bodyA);
    Body* second = body(contact.bodyB);
    if (first == nullptr || second == nullptr) continue;
    if (contact.sensor) continue;
    const bool firstDynamic = first->def_.type == BodyType::Dynamic && !first->def_.immovable;
    const bool secondDynamic = second->def_.type == BodyType::Dynamic && !second->def_.immovable;
    if (!firstDynamic && !secondDynamic) continue;
    const Scalar firstShare = firstDynamic && secondDynamic ? Scalar{0.5f} : (firstDynamic ? Scalar{1} : Scalar{0});
    const Scalar secondShare = firstDynamic && secondDynamic ? Scalar{0.5f} : (secondDynamic ? Scalar{1} : Scalar{0});
    const Vec2 normal = contact.normal;
    if (firstDynamic) {
      first->position_ -= normal * (contact.depth * firstShare);
      first->refreshBounds();
    }
    if (secondDynamic) {
      second->position_ += normal * (contact.depth * secondShare);
      second->refreshBounds();
    }
    const Vec2 relative = second->def_.velocity - first->def_.velocity;
    const Scalar normalVelocity = relative.dot(normal);
    if (normalVelocity > Scalar{0}) continue;
    const Scalar restitution = maxOf(first->def_.restitution, second->def_.restitution);
    const Scalar denominator = (firstDynamic ? Scalar{1} : Scalar{0}) + (secondDynamic ? Scalar{1} : Scalar{0});
    if (denominator <= epsilon) continue;
    const Scalar impulseMagnitude = -(Scalar{1} + restitution) * normalVelocity / denominator;
    const Vec2 impulse = normal * impulseMagnitude;
    if (firstDynamic) first->def_.velocity -= impulse;
    if (secondDynamic) second->def_.velocity += impulse;
    const Vec2 tangent = relative - normal * normalVelocity;
    const Scalar tangentLength = tangent.length();
    if (tangentLength > epsilon) {
      const Vec2 tangentNormal = tangent / tangentLength;
      const Scalar friction = std::sqrt(first->def_.friction * second->def_.friction);
      const Scalar frictionMagnitude = clamp(relative.dot(tangentNormal) / denominator, -impulseMagnitude, impulseMagnitude) * friction;
      const Vec2 frictionImpulse = tangentNormal * frictionMagnitude;
      if (firstDynamic) first->def_.velocity += frictionImpulse;
      if (secondDynamic) second->def_.velocity -= frictionImpulse;
    }
    if (normal.y > Scalar{0.5f}) {
      if (firstDynamic) first->grounded_ = true;
      if (secondDynamic) second->touchingDown_ = true;
    }
    if (normal.y < Scalar{-0.5f}) {
      if (firstDynamic) first->touchingUp_ = true;
      if (secondDynamic) second->grounded_ = true;
    }
    if (normal.x > Scalar{0.5f}) {
      if (firstDynamic) first->touchingRight_ = true;
      if (secondDynamic) second->touchingLeft_ = true;
    }
    if (normal.x < Scalar{-0.5f}) {
      if (firstDynamic) first->touchingLeft_ = true;
      if (secondDynamic) second->touchingRight_ = true;
    }
    if (firstDynamic || secondDynamic) {
      first->sleepingFrames_ = 0;
      first->sleeping_ = false;
      second->sleepingFrames_ = 0;
      second->sleeping_ = false;
    }
  }
}

void PhysicsWorld::dispatchContacts() {
  previousContacts_ = activeContacts_;
  activeContacts_.clear();
  for (const auto& contact : contacts_) {
    const std::uint64_t key = contactKey(contact.bodyA, contact.bodyB);
    bool exists = false;
    for (const auto& previous : previousContacts_) {
      if (previous.first != key) continue;
      exists = true;
      break;
    }
    activeContacts_.emplace_back(key, contact);
    if (exists) continue;
    if (contact.sensor) {
      if (onOverlapBegin_) onOverlapBegin_(contact);
    } else if (onContactBegin_) {
      onContactBegin_(contact);
    }
  }
  for (const auto& previous : previousContacts_) {
    bool stillActive = false;
    for (const auto& current : activeContacts_) {
      if (current.first != previous.first) continue;
      stillActive = true;
      break;
    }
    if (stillActive) continue;
    if (previous.second.sensor) {
      if (onOverlapEnd_) onOverlapEnd_(previous.second);
    } else if (onContactEnd_) {
      onContactEnd_(previous.second);
    }
  }
}

bool PhysicsWorld::overlapsShape(const Body& left, const Body& right) const noexcept {
  if (!left.bounds_.overlaps(right.bounds_)) return false;
  if (left.def_.shape.type == ShapeType::Circle && right.def_.shape.type == ShapeType::Circle) {
    const Scalar combined = left.def_.shape.radius + right.def_.shape.radius;
    return (left.position_ + left.def_.shape.offset).distanceSquared(right.position_ + right.def_.shape.offset) <= combined * combined;
  }
  return true;
}

RaycastHit PhysicsWorld::raycast(const Vec2& origin, const Vec2& direction, Scalar maxDistance, std::uint32_t layerMask,
                                 std::uint32_t ignoreBody) const {
  RaycastHit best;
  best.distance = maxDistance;
  const Vec2 normalized = direction.normalizedOr(Vec2::right());
  const Ray ray{origin, normalized};
  for (const auto& body : bodies_) {
    if (!body.enabled() || body.id() == ignoreBody) continue;
    if ((body.def_.layer & layerMask) == 0u) continue;
    RayHit hit;
    if (body.def_.shape.type == ShapeType::Circle) {
      hit = rayCircle(ray, Circle{body.position_ + body.def_.shape.offset, body.def_.shape.radius}, maxDistance);
    } else {
      hit = rayAabb(ray, body.bounds_, maxDistance);
    }
    if (!hit.hit || hit.distance >= best.distance) continue;
    best.hit = true;
    best.distance = hit.distance;
    best.point = hit.point;
    best.normal = hit.normal;
    best.body = body.id();
    best.tag = body.def_.tag;
  }
  return best;
}

std::vector<RaycastHit> PhysicsWorld::raycastAll(const Vec2& origin, const Vec2& direction, Scalar maxDistance,
                                                 std::uint32_t layerMask) const {
  std::vector<RaycastHit> hits;
  const Vec2 normalized = direction.normalizedOr(Vec2::right());
  const Ray ray{origin, normalized};
  for (const auto& body : bodies_) {
    if (!body.enabled()) continue;
    if ((body.def_.layer & layerMask) == 0u) continue;
    RayHit hit;
    if (body.def_.shape.type == ShapeType::Circle) {
      hit = rayCircle(ray, Circle{body.position_ + body.def_.shape.offset, body.def_.shape.radius}, maxDistance);
    } else {
      hit = rayAabb(ray, body.bounds_, maxDistance);
    }
    if (!hit.hit) continue;
    RaycastHit result;
    result.hit = true;
    result.distance = hit.distance;
    result.point = hit.point;
    result.normal = hit.normal;
    result.body = body.id();
    result.tag = body.def_.tag;
    hits.push_back(result);
  }
  std::sort(hits.begin(), hits.end(), [](const RaycastHit& left, const RaycastHit& right) { return left.distance < right.distance; });
  return hits;
}

std::vector<std::uint32_t> PhysicsWorld::queryPoint(const Vec2& point, std::uint32_t layerMask) const {
  std::vector<std::uint32_t> ids;
  for (const auto& body : bodies_) {
    if (!body.enabled() || (body.def_.layer & layerMask) == 0u) continue;
    if (body.def_.shape.type == ShapeType::Circle) {
      const Circle circle{body.position_ + body.def_.shape.offset, body.def_.shape.radius};
      if (circle.contains(point)) ids.push_back(body.id());
      continue;
    }
    if (body.bounds_.rect().contains(point)) ids.push_back(body.id());
  }
  return ids;
}

std::vector<std::uint32_t> PhysicsWorld::queryAabb(const Aabb& area, std::uint32_t layerMask) const {
  std::vector<std::uint32_t> ids;
  for (const auto& body : bodies_) {
    if (!body.enabled() || (body.def_.layer & layerMask) == 0u) continue;
    if (body.bounds_.overlaps(area)) ids.push_back(body.id());
  }
  return ids;
}

std::vector<std::uint32_t> PhysicsWorld::queryCircle(const Vec2& center, Scalar radius, std::uint32_t layerMask) const {
  std::vector<std::uint32_t> ids;
  const Aabb area = Aabb::fromCenterSize(center, Vec2{radius * Scalar{2}, radius * Scalar{2}});
  for (const auto& body : bodies_) {
    if (!body.enabled() || (body.def_.layer & layerMask) == 0u) continue;
    if (!body.bounds_.overlaps(area)) continue;
    if (body.def_.shape.type == ShapeType::Circle) {
      const Scalar combined = radius + body.def_.shape.radius;
      if ((body.position_ + body.def_.shape.offset).distanceSquared(center) > combined * combined) continue;
    }
    ids.push_back(body.id());
  }
  return ids;
}

bool PhysicsWorld::isGrounded(std::uint32_t bodyId) const noexcept {
  const Body* target = body(bodyId);
  return target != nullptr && target->grounded_;
}

Aabb PhysicsWorld::computeBounds() const noexcept {
  if (bodies_.empty()) return Aabb{};
  Aabb result = bodies_.front().bounds_;
  for (const auto& body : bodies_) result = result.merged(body.bounds_);
  return result;
}

}
