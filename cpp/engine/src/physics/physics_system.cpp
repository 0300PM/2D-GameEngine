#include "b2d/physics/physics_system.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace b2d {

namespace {

constexpr Scalar kPi = Scalar{3.14159265358979323846};

Scalar crossProduct(const Vec2& left, const Vec2& right) noexcept { return left.cross(right); }

Vec2 polygonCentroid(const std::vector<Vec2>& polygon) noexcept;

Vec2 rotatePoint(const Vec2& point, Scalar radians) noexcept {
  const Scalar wrapped = std::remainder(radians, kPi * Scalar{2});
  const Scalar cosine = std::cos(wrapped);
  const Scalar sine = std::sin(wrapped);
  return Vec2{point.x * cosine - point.y * sine, point.x * sine + point.y * cosine};
}

std::vector<Vec2> polygonNormals(const std::vector<Vec2>& polygon) {
  std::vector<Vec2> normals;
  if (polygon.size() < 3) return normals;
  const Vec2 centroid = polygonCentroid(polygon);
  normals.reserve(polygon.size());
  for (std::size_t index = 0; index < polygon.size(); ++index) {
    const Vec2& current = polygon[index];
    const Vec2& next = polygon[(index + 1) % polygon.size()];
    const Vec2 edge = next - current;
    const Scalar magnitude = edge.length();
    if (magnitude <= epsilon) continue;
    Vec2 normal = Vec2{edge.y, -edge.x} / magnitude;
    if (normal.dot(current - centroid) < Scalar{0}) normal = -normal;
    normals.push_back(normal);
  }
  return normals;
}

void projectPolygon(const std::vector<Vec2>& polygon, const Vec2& axis, Scalar& minimum, Scalar& maximum) noexcept {
  minimum = std::numeric_limits<Scalar>::max();
  maximum = std::numeric_limits<Scalar>::lowest();
  for (const Vec2& point : polygon) {
    const Scalar projection = point.dot(axis);
    minimum = minOf(minimum, projection);
    maximum = maxOf(maximum, projection);
  }
}

bool separatedOnAxis(const std::vector<Vec2>& left, const std::vector<Vec2>& right, const Vec2& axis, Scalar& depth, Vec2& normal) {
  Scalar minLeft = Scalar{0};
  Scalar maxLeft = Scalar{0};
  Scalar minRight = Scalar{0};
  Scalar maxRight = Scalar{0};
  projectPolygon(left, axis, minLeft, maxLeft);
  projectPolygon(right, axis, minRight, maxRight);
  if (maxLeft < minRight || maxRight < minLeft) return true;
  const Scalar overlap = minOf(maxLeft, maxRight) - maxOf(minLeft, minRight);
  if (overlap >= depth) return false;
  depth = overlap;
  const Scalar direction = (maxLeft + minLeft) * Scalar{0.5f} - (maxRight + minRight) * Scalar{0.5f};
  normal = direction < Scalar{0} ? -axis : axis;
  return false;
}

Vec2 clampPointInAabb(const Vec2& point, const Aabb& box) noexcept {
  return Vec2{clamp(point.x, box.min.x, box.max.x), clamp(point.y, box.min.y, box.max.y)};
}

Aabb polygonBounds(const std::vector<Vec2>& polygon) noexcept {
  if (polygon.empty()) return Aabb{};
  Vec2 minimum = polygon.front();
  Vec2 maximum = polygon.front();
  for (const Vec2& point : polygon) {
    minimum = b2d::min(minimum, point);
    maximum = b2d::max(maximum, point);
  }
  return Aabb{minimum, maximum};
}

Scalar polygonArea(const std::vector<Vec2>& polygon) noexcept {
  if (polygon.size() < 3) return Scalar{0};
  Scalar total = Scalar{0};
  for (std::size_t index = 0; index < polygon.size(); ++index) {
    const Vec2& current = polygon[index];
    const Vec2& next = polygon[(index + 1) % polygon.size()];
    total += crossProduct(current, next);
  }
  return std::fabs(total) * Scalar{0.5f};
}

Vec2 polygonCentroid(const std::vector<Vec2>& polygon) noexcept {
  if (polygon.empty()) return {};
  if (polygon.size() < 3) {
    Vec2 sum{};
    for (const Vec2& point : polygon) sum += point;
    return sum / static_cast<Scalar>(polygon.size());
  }
  Scalar area = Scalar{0};
  Vec2 weighted{};
  for (std::size_t index = 0; index < polygon.size(); ++index) {
    const Vec2& current = polygon[index];
    const Vec2& next = polygon[(index + 1) % polygon.size()];
    const Scalar factor = crossProduct(current, next);
    area += factor;
    weighted += (current + next) * factor;
  }
  if (std::fabs(area) <= epsilon) {
    Vec2 sum{};
    for (const Vec2& point : polygon) sum += point;
    return sum / static_cast<Scalar>(polygon.size());
  }
  return weighted / (area * Scalar{3});
}

Aabb shapeBounds(const ColliderShape& shape, const Vec2& position, Scalar rotation) noexcept {
  const std::vector<Vec2> points = shape.worldPoints(position, rotation);
  return polygonBounds(points);
}

}

void RigidbodySettings::setMass(Scalar value) noexcept {
  mass = maxOf(value, Scalar{0.0001f});
  inverseMass = Scalar{1} / mass;
}

void RigidbodySettings::setStatic() noexcept {
  mass = Scalar{0};
  inverseMass = Scalar{0};
  allowGravity = false;
}

Scalar RigidbodySettings::inertia() const noexcept { return mass * Scalar{0.5f}; }

Scalar RigidbodySettings::inverseInertia() const noexcept {
  if (fixedRotation) return Scalar{0};
  const Scalar value = inertia();
  return value <= epsilon ? Scalar{0} : Scalar{1} / value;
}

ColliderShape ColliderShape::triangle(Scalar size, const Vec2& offset) {
  const Scalar half = size * Scalar{0.5f};
  return polygon(std::vector<Vec2>{Vec2{Scalar{0}, -size}, Vec2{half, half}, Vec2{-half, half}}, offset);
}

ColliderShape ColliderShape::regularPolygon(int sides, Scalar radius, const Vec2& offset) {
  const int count = sides < 3 ? 3 : sides;
  std::vector<Vec2> points;
  points.reserve(static_cast<std::size_t>(count));
  for (int index = 0; index < count; ++index) {
    const Scalar angle = kPi * Scalar{2} * static_cast<Scalar>(index) / static_cast<Scalar>(count) - kPi * Scalar{0.5f};
    points.push_back(Vec2{std::cos(angle) * radius, std::sin(angle) * radius});
  }
  return polygon(std::move(points), offset);
}

std::vector<Vec2> ColliderShape::worldPoints(const Vec2& position, Scalar rotation) const {
  std::vector<Vec2> result;
  const Vec2 center = position + rotatePoint(offset, rotation);
  switch (type) {
    case ColliderType::Circle: {
      const int segments = 12;
      result.reserve(static_cast<std::size_t>(segments));
      for (int index = 0; index < segments; ++index) {
        const Scalar angle = kPi * Scalar{2} * static_cast<Scalar>(index) / static_cast<Scalar>(segments);
        result.push_back(center + Vec2{std::cos(angle) * radius, std::sin(angle) * radius});
      }
      return result;
    }
    case ColliderType::Polygon: {
      result.reserve(points.size());
      for (const Vec2& point : points) result.push_back(center + rotatePoint(point, rotation));
      return result;
    }
    default: {
      const Scalar halfWidth = size.x * Scalar{0.5f};
      const Scalar halfHeight = size.y * Scalar{0.5f};
      result.reserve(4);
      result.push_back(center + rotatePoint(Vec2{-halfWidth, -halfHeight}, rotation));
      result.push_back(center + rotatePoint(Vec2{halfWidth, -halfHeight}, rotation));
      result.push_back(center + rotatePoint(Vec2{halfWidth, halfHeight}, rotation));
      result.push_back(center + rotatePoint(Vec2{-halfWidth, halfHeight}, rotation));
      return result;
    }
  }
}

Aabb ColliderShape::bounds(const Vec2& position, Scalar rotation) const { return shapeBounds(*this, position, rotation); }

Scalar ColliderShape::area() const noexcept {
  switch (type) {
    case ColliderType::Circle:
      return kPi * radius * radius;
    case ColliderType::Polygon:
      return polygonArea(points);
    default:
      return size.x * size.y;
  }
}

Vec2 ColliderShape::centroid() const noexcept {
  switch (type) {
    case ColliderType::Circle:
      return offset;
    case ColliderType::Polygon:
      return polygonCentroid(points) + offset;
    default:
      return offset;
  }
}

bool ColliderShape::convex() const {
  if (type != ColliderType::Polygon) return true;
  if (points.size() < 3) return false;
  Scalar sign = Scalar{0};
  for (std::size_t index = 0; index < points.size(); ++index) {
    const Vec2& first = points[index];
    const Vec2& second = points[(index + 1) % points.size()];
    const Vec2& third = points[(index + 2) % points.size()];
    const Scalar crossValue = crossProduct(second - first, third - second);
    if (std::fabs(crossValue) <= epsilon) continue;
    if (sign == Scalar{0}) {
      sign = crossValue;
      continue;
    }
    if ((crossValue > Scalar{0}) != (sign > Scalar{0})) return false;
  }
  return true;
}

bool ColliderShape::valid() const noexcept {
  switch (type) {
    case ColliderType::Circle:
      return radius > epsilon;
    case ColliderType::Polygon:
      return points.size() >= 3;
    default:
      return size.x > epsilon && size.y > epsilon;
  }
}

Scalar Manifold::penetrationArea() const noexcept {
  if (!colliding) return Scalar{0};
  return depth * (points.empty() ? Scalar{1} : static_cast<Scalar>(points.size()));
}

bool intersectsAabb(const Aabb& left, const Aabb& right) noexcept { return left.overlaps(right); }

bool intersectsCircles(const Vec2& centerA, Scalar radiusA, const Vec2& centerB, Scalar radiusB) noexcept {
  const Scalar combined = radiusA + radiusB;
  return centerA.distanceSquared(centerB) <= combined * combined;
}

bool pointInPolygon(const Vec2& point, const std::vector<Vec2>& polygon) noexcept {
  if (polygon.size() < 3) return false;
  bool inside = false;
  for (std::size_t index = 0, previous = polygon.size() - 1; index < polygon.size(); previous = index++) {
    const Vec2& current = polygon[index];
    const Vec2& prior = polygon[previous];
    const bool crosses = (current.y > point.y) != (prior.y > point.y);
    if (!crosses) continue;
    const Scalar denominator = prior.y - current.y;
    if (std::fabs(denominator) <= epsilon) continue;
    const Scalar intersectionX = current.x + (point.y - current.y) * (prior.x - current.x) / denominator;
    if (point.x < intersectionX) inside = !inside;
  }
  return inside;
}

bool pointInCircle(const Vec2& point, const Vec2& center, Scalar radius) noexcept {
  return point.distanceSquared(center) <= radius * radius;
}

Manifold collideAabb(const Aabb& left, const Aabb& right) {
  Manifold result;
  if (!left.overlaps(right)) return result;
  const Scalar overlapX = minOf(left.max.x, right.max.x) - maxOf(left.min.x, right.min.x);
  const Scalar overlapY = minOf(left.max.y, right.max.y) - maxOf(left.min.y, right.min.y);
  result.colliding = true;
  if (overlapX < overlapY) {
    result.depth = overlapX;
    result.normal = Vec2{left.center().x < right.center().x ? Scalar{1} : Scalar{-1}, Scalar{0}};
  } else {
    result.depth = overlapY;
    result.normal = Vec2{Scalar{0}, left.center().y < right.center().y ? Scalar{1} : Scalar{-1}};
  }
  const Aabb intersection{Vec2{maxOf(left.min.x, right.min.x), maxOf(left.min.y, right.min.y)},
                         Vec2{minOf(left.max.x, right.max.x), minOf(left.max.y, right.max.y)}};
  result.point = intersection.center();
  result.points = {intersection.min, Vec2{intersection.max.x, intersection.min.y}, intersection.max,
                   Vec2{intersection.min.x, intersection.max.y}};
  return result;
}

Manifold collideCircleCircle(const Vec2& centerA, Scalar radiusA, const Vec2& centerB, Scalar radiusB) {
  Manifold result;
  const Vec2 delta = centerB - centerA;
  const Scalar combined = radiusA + radiusB;
  const Scalar distanceSquared = delta.lengthSquared();
  if (distanceSquared >= combined * combined) return result;
  const Scalar distance = std::sqrt(distanceSquared);
  result.colliding = true;
  result.depth = combined - distance;
  result.normal = distance <= epsilon ? Vec2::right() : delta / distance;
  result.point = centerA + result.normal * (radiusA - result.depth * Scalar{0.5f});
  result.points = {result.point};
  return result;
}

Manifold collideCircleAabb(const Vec2& center, Scalar radius, const Aabb& box) {
  Manifold result;
  const Vec2 closest = clampPointInAabb(center, box);
  const Vec2 delta = center - closest;
  const Scalar distanceSquared = delta.lengthSquared();
  if (distanceSquared > radius * radius) return result;
  result.colliding = true;
  if (distanceSquared > epsilon) {
    const Scalar distance = std::sqrt(distanceSquared);
    result.normal = delta / distance;
    result.depth = radius - distance;
    result.point = closest;
  } else {
    const Vec2 boxCenter = box.center();
    const Vec2 offset = center - boxCenter;
    const Vec2 halfExtents = box.halfExtents();
    const Scalar overlapX = halfExtents.x - std::fabs(offset.x);
    const Scalar overlapY = halfExtents.y - std::fabs(offset.y);
    if (overlapX < overlapY) {
      result.normal = Vec2{offset.x < Scalar{0} ? Scalar{-1} : Scalar{1}, Scalar{0}};
      result.depth = radius + overlapX;
    } else {
      result.normal = Vec2{Scalar{0}, offset.y < Scalar{0} ? Scalar{-1} : Scalar{1}};
      result.depth = radius + overlapY;
    }
    result.point = center;
  }
  result.points = {result.point};
  return result;
}

Manifold collidePolygonPolygon(const std::vector<Vec2>& left, const std::vector<Vec2>& right) {
  Manifold result;
  if (left.size() < 3 || right.size() < 3) return result;
  if (!polygonBounds(left).overlaps(polygonBounds(right))) return result;
  Scalar depth = std::numeric_limits<Scalar>::max();
  Vec2 normal = Vec2::right();
  for (const Vec2& axis : polygonNormals(left)) {
    if (separatedOnAxis(left, right, axis, depth, normal)) return result;
  }
  for (const Vec2& axis : polygonNormals(right)) {
    if (separatedOnAxis(left, right, axis, depth, normal)) return result;
  }
  if (normal.dot(polygonCentroid(right) - polygonCentroid(left)) < Scalar{0}) normal = -normal;
  result.colliding = true;
  result.depth = depth;
  result.normal = normal;
  Vec2 contactPoint{};
  int hits = 0;
  for (const Vec2& point : left) {
    if (!pointInPolygon(point, right)) continue;
    contactPoint += point;
    ++hits;
    result.points.push_back(point);
  }
  for (const Vec2& point : right) {
    if (!pointInPolygon(point, left)) continue;
    contactPoint += point;
    ++hits;
    result.points.push_back(point);
  }
  if (hits > 0) {
    result.point = contactPoint / static_cast<Scalar>(hits);
  } else {
    const Aabb intersection = Aabb::fromMinMax(b2d::max(polygonBounds(left).min, polygonBounds(right).min),
                                               b2d::min(polygonBounds(left).max, polygonBounds(right).max));
    result.point = intersection.center();
    result.points = {result.point};
  }
  return result;
}

Manifold collideCirclePolygon(const Vec2& center, Scalar radius, const std::vector<Vec2>& polygon) {
  Manifold result;
  if (polygon.size() < 3) return result;
  if (!polygonBounds(polygon).expanded(radius).contains(center) && !pointInPolygon(center, polygon)) {
    const Aabb bounds = polygonBounds(polygon);
    if (clampPointInAabb(center, bounds).distanceSquared(center) > radius * radius) return result;
  }
  const bool inside = pointInPolygon(center, polygon);
  Scalar bestDistance = std::numeric_limits<Scalar>::max();
  Vec2 bestPoint{};
  Vec2 bestNormal{};
  for (std::size_t index = 0; index < polygon.size(); ++index) {
    const Vec2& first = polygon[index];
    const Vec2& second = polygon[(index + 1) % polygon.size()];
    const Vec2 closest = closestPointOnSegment(center, first, second);
    const Scalar distance = closest.distance(center);
    if (distance >= bestDistance) continue;
    bestDistance = distance;
    bestPoint = closest;
    const Vec2 edge = second - first;
    const Scalar magnitude = edge.length();
    Vec2 normal = magnitude <= epsilon ? Vec2::right() : Vec2{edge.y, -edge.x} / magnitude;
    if (normal.dot(center - closest) < Scalar{0}) normal = -normal;
    bestNormal = normal;
  }
  if (!inside && bestDistance > radius) return result;
  result.colliding = true;
  result.normal = inside ? -bestNormal : bestNormal;
  result.depth = inside ? radius + bestDistance : radius - bestDistance;
  result.point = bestPoint;
  result.points = {bestPoint};
  return result;
}

Manifold collideShapes(const ColliderShape& left, const Vec2& positionA, Scalar rotationA, const ColliderShape& right,
                       const Vec2& positionB, Scalar rotationB) {
  const Vec2 centerA = positionA + rotatePoint(left.offset, rotationA);
  const Vec2 centerB = positionB + rotatePoint(right.offset, rotationB);
  if (left.type == ColliderType::Circle && right.type == ColliderType::Circle) {
    return collideCircleCircle(centerA, left.radius, centerB, right.radius);
  }
  if (left.type == ColliderType::Circle) {
    const Aabb box = right.bounds(positionB, rotationB);
    if (right.type == ColliderType::Box) {
      Manifold result = collideCircleAabb(centerA, left.radius, box);
      return result;
    }
    return collideCirclePolygon(centerA, left.radius, right.worldPoints(positionB, rotationB));
  }
  if (right.type == ColliderType::Circle) {
    if (left.type == ColliderType::Box) {
      Manifold result = collideCircleAabb(centerB, right.radius, left.bounds(positionA, rotationA));
      result.normal = -result.normal;
      return result;
    }
    Manifold result = collideCirclePolygon(centerB, right.radius, left.worldPoints(positionA, rotationA));
    result.normal = -result.normal;
    return result;
  }
  return collidePolygonPolygon(left.worldPoints(positionA, rotationA), right.worldPoints(positionB, rotationB));
}

void PhysicsBody::setPosition(const Vec2& value) noexcept {
  position_ = value;
  refreshBounds();
}

void PhysicsBody::setRotation(Scalar radians) noexcept {
  rotation_ = radians;
  refreshBounds();
}

void PhysicsBody::setVelocity(const Vec2& value) noexcept { settings_.velocity = value; }

void PhysicsBody::addVelocity(const Vec2& delta) noexcept { settings_.velocity += delta; }

void PhysicsBody::setMass(Scalar value) noexcept {
  if (value <= Scalar{0}) {
    settings_.setStatic();
    return;
  }
  settings_.setMass(value);
}

void PhysicsBody::setRestitution(Scalar value) noexcept { settings_.restitution = clamp01(value); }

void PhysicsBody::setFriction(Scalar value) noexcept { settings_.friction = maxOf(value, Scalar{0}); }

void PhysicsBody::setGravityScale(Scalar value) noexcept { settings_.gravityScale = value; }

void PhysicsBody::setLinearDamping(Scalar value) noexcept { settings_.linearDamping = maxOf(value, Scalar{0}); }

void PhysicsBody::setMaxSpeed(Scalar value) noexcept { settings_.maxSpeed = maxOf(value, Scalar{0}); }

void PhysicsBody::setKinematic(bool value) noexcept { settings_.kinematic = value; }

void PhysicsBody::setEnabled(bool value) noexcept { enabled_ = value; }

void PhysicsBody::setActive(bool value) noexcept { active_ = value; }

void PhysicsBody::setShape(const ColliderShape& shape) noexcept {
  collider_.shape = shape;
  refreshBounds();
}

void PhysicsBody::setFilter(const CollisionFilter& filter) noexcept { collider_.filter = filter; }

void PhysicsBody::setLayer(CollisionLayer layer, CollisionLayer mask) noexcept {
  collider_.filter.layer = layer;
  collider_.filter.mask = mask;
}

void PhysicsBody::setTrigger(bool value) noexcept {
  collider_.isTrigger = value;
  collider_.filter.sensor = value;
}

void PhysicsBody::applyForce(const Vec2& force, Scalar deltaTime) noexcept {
  if (settings_.inverseMass <= epsilon) return;
  settings_.velocity += force * (settings_.inverseMass * deltaTime);
}

void PhysicsBody::applyImpulse(const Vec2& impulse) noexcept {
  if (settings_.inverseMass <= epsilon) return;
  settings_.velocity += impulse * settings_.inverseMass;
}

void PhysicsBody::applyTorque(Scalar torque, Scalar deltaTime) noexcept {
  if (settings_.fixedRotation) return;
  settings_.angularVelocity += torque * settings_.inverseInertia() * deltaTime;
}

void PhysicsBody::stop() noexcept {
  settings_.velocity = {};
  settings_.acceleration = {};
  settings_.angularVelocity = Scalar{0};
}

bool PhysicsBody::overlaps(const PhysicsBody& other) const noexcept { return bounds_.overlaps(other.bounds_); }

Manifold PhysicsBody::manifold(const PhysicsBody& other) const {
  return collideShapes(collider_.shape, position_, rotation_, other.collider_.shape, other.position_, other.rotation_);
}

Vec2 PhysicsBody::closestPoint(const Vec2& point) const noexcept {
  const Vec2 center = position_ + collider_.shape.offset;
  switch (collider_.shape.type) {
    case ColliderType::Circle: {
      const Vec2 delta = point - center;
      const Scalar distance = delta.length();
      if (distance <= epsilon) return center;
      return center + delta / distance * collider_.shape.radius;
    }
    case ColliderType::Polygon: {
      const std::vector<Vec2> points = collider_.shape.worldPoints(position_, rotation_);
      if (points.size() < 2) return center;
      Vec2 best = points.front();
      Scalar bestDistance = best.distanceSquared(point);
      for (std::size_t index = 0; index < points.size(); ++index) {
        const Vec2 candidate = closestPointOnSegment(point, points[index], points[(index + 1) % points.size()]);
        const Scalar candidateDistance = candidate.distanceSquared(point);
        if (candidateDistance >= bestDistance) continue;
        best = candidate;
        bestDistance = candidateDistance;
      }
      return best;
    }
    default:
      return clampPointInAabb(point, bounds_);
  }
}

Scalar PhysicsBody::distanceTo(const Vec2& point) const noexcept { return closestPoint(point).distance(point); }

void PhysicsBody::refreshBounds() noexcept { bounds_ = shapeBounds(collider_.shape, position_, rotation_); }

void PhysicsBody::integrate(Scalar deltaTime, const Vec2& gravity) noexcept {
  if (settings_.kinematic) {
    position_ += settings_.velocity * deltaTime;
    refreshBounds();
    return;
  }
  if (settings_.allowGravity) settings_.velocity += gravity * (settings_.gravityScale * deltaTime);
  settings_.velocity += settings_.acceleration * deltaTime;
  if (settings_.linearDamping > Scalar{0}) {
    const Scalar damping = clamp01(Scalar{1} - settings_.linearDamping * deltaTime);
    settings_.velocity *= damping;
  }
  if (settings_.maxSpeed > Scalar{0}) {
    const Scalar speed = settings_.velocity.length();
    if (speed > settings_.maxSpeed) settings_.velocity = settings_.velocity / speed * settings_.maxSpeed;
  }
  if (!settings_.fixedRotation) {
    settings_.angularVelocity *= clamp01(Scalar{1} - settings_.angularDamping * deltaTime);
    rotation_ += settings_.angularVelocity * deltaTime;
  }
  settings_.acceleration = {};
  position_ += settings_.velocity * deltaTime;
  refreshBounds();
}

namespace {

RayHit raySegment(const Ray& ray, const Vec2& first, const Vec2& second, Scalar maxDistance) noexcept {
  RayHit result;
  const Vec2 edge = second - first;
  const Scalar denominator = crossProduct(ray.direction, edge);
  if (std::fabs(denominator) <= epsilon) return result;
  const Vec2 difference = first - ray.origin;
  const Scalar along = crossProduct(difference, edge) / denominator;
  const Scalar edgeFactor = crossProduct(difference, ray.direction) / denominator;
  if (along < Scalar{0} || along > maxDistance) return result;
  if (edgeFactor < Scalar{0} || edgeFactor > Scalar{1}) return result;
  result.hit = true;
  result.distance = along;
  result.point = ray.at(along);
  Vec2 normal = edge.perpendicular().normalizedOr(Vec2::right());
  if (normal.dot(ray.direction) > Scalar{0}) normal = -normal;
  result.normal = normal;
  return result;
}

RayHit rayPolygon(const Ray& ray, const std::vector<Vec2>& polygon, Scalar maxDistance) noexcept {
  RayHit best;
  best.distance = maxDistance;
  for (std::size_t index = 0; index < polygon.size(); ++index) {
    const RayHit hit = raySegment(ray, polygon[index], polygon[(index + 1) % polygon.size()], best.distance);
    if (!hit.hit || hit.distance >= best.distance) continue;
    best = hit;
  }
  return best;
}

}

std::uint64_t manifoldKey(std::uint32_t bodyA, std::uint32_t bodyB) noexcept {
  const std::uint32_t low = minOf(bodyA, bodyB);
  const std::uint32_t high = maxOf(bodyA, bodyB);
  return (static_cast<std::uint64_t>(low) << 32u) | static_cast<std::uint64_t>(high);
}

PhysicsSystem::PhysicsSystem(const PhysicsConfig& config) : config_(config) {}

void PhysicsSystem::setGravity(const Vec2& gravity) noexcept { config_.gravity = gravity; }

std::uint32_t PhysicsSystem::createBody(const RigidbodySettings& settings, const ColliderSettings& collider, const Vec2& position,
                                        std::uint32_t ownerEntity) {
  PhysicsBody body;
  body.id_ = nextBodyId_++;
  body.generation_ = 1;
  body.ownerEntity_ = ownerEntity;
  body.position_ = position;
  body.settings_ = settings;
  if (!settings.isStatic()) body.settings_.setMass(settings.mass);
  body.collider_ = collider;
  body.refreshBounds();
  bodies_.push_back(std::move(body));
  const PhysicsBody& stored = bodies_.back();
  indexById_[stored.id_] = bodies_.size() - 1u;
  if (ownerEntity != 0u) ownerToBody_[ownerEntity] = stored.id_;
  ++generation_;
  return stored.id_;
}

std::uint32_t PhysicsSystem::createStatic(const ColliderShape& shape, const Vec2& position, std::uint32_t ownerEntity) {
  RigidbodySettings settings;
  settings.setStatic();
  ColliderSettings collider;
  collider.shape = shape;
  return createBody(settings, collider, position, ownerEntity);
}

std::uint32_t PhysicsSystem::createDynamic(const ColliderShape& shape, const Vec2& position, Scalar mass, std::uint32_t ownerEntity) {
  RigidbodySettings settings;
  settings.setMass(mass);
  ColliderSettings collider;
  collider.shape = shape;
  return createBody(settings, collider, position, ownerEntity);
}

std::uint32_t PhysicsSystem::createTrigger(const ColliderShape& shape, const Vec2& position, std::uint32_t ownerEntity) {
  RigidbodySettings settings;
  settings.setStatic();
  ColliderSettings collider;
  collider.shape = shape;
  collider.isTrigger = true;
  collider.filter.sensor = true;
  return createBody(settings, collider, position, ownerEntity);
}

PhysicsBody* PhysicsSystem::body(std::uint32_t id) noexcept {
  const auto iterator = indexById_.find(id);
  return iterator == indexById_.end() ? nullptr : &bodies_[iterator->second];
}

const PhysicsBody* PhysicsSystem::body(std::uint32_t id) const noexcept {
  const auto iterator = indexById_.find(id);
  return iterator == indexById_.end() ? nullptr : &bodies_[iterator->second];
}

PhysicsBody* PhysicsSystem::bodyByOwner(std::uint32_t ownerEntity) noexcept {
  const auto iterator = ownerToBody_.find(ownerEntity);
  return iterator == ownerToBody_.end() ? nullptr : body(iterator->second);
}

const PhysicsBody* PhysicsSystem::bodyByOwner(std::uint32_t ownerEntity) const noexcept {
  const auto iterator = ownerToBody_.find(ownerEntity);
  return iterator == ownerToBody_.end() ? nullptr : body(iterator->second);
}

bool PhysicsSystem::removeBody(std::uint32_t id) {
  const auto iterator = indexById_.find(id);
  if (iterator == indexById_.end()) return false;
  const std::size_t index = iterator->second;
  if (bodies_[index].ownerEntity_ != 0u) ownerToBody_.erase(bodies_[index].ownerEntity_);
  bodies_.erase(bodies_.begin() + static_cast<std::ptrdiff_t>(index));
  indexById_.erase(iterator);
  for (std::size_t position = index; position < bodies_.size(); ++position) indexById_[bodies_[position].id_] = position;
  activeContacts_.erase(std::remove_if(activeContacts_.begin(), activeContacts_.end(),
                                       [id](const auto& entry) { return entry.first == id || (entry.first >> 32u) == id; }),
                        activeContacts_.end());
  ++generation_;
  return true;
}

std::vector<std::uint32_t> PhysicsSystem::bodyIds() const {
  std::vector<std::uint32_t> ids;
  ids.reserve(bodies_.size());
  for (const PhysicsBody& body : bodies_) ids.push_back(body.id());
  return ids;
}

std::size_t PhysicsSystem::activeBodyCount() const noexcept {
  std::size_t count = 0;
  for (const PhysicsBody& body : bodies_) {
    if (body.enabled() && body.active()) ++count;
  }
  return count;
}

void PhysicsSystem::step(Scalar deltaTime) {
  if (!config_.enabled || deltaTime <= Scalar{0}) return;
  const std::uint32_t substeps = config_.substeps < 1u ? 1u : config_.substeps;
  const Scalar stepTime = deltaTime / static_cast<Scalar>(substeps);
  for (std::uint32_t iteration = 0; iteration < substeps; ++iteration) {
    for (PhysicsBody& body : bodies_) {
      if (!body.enabled() || !body.active()) continue;
      if (body.settings_.inverseMass <= epsilon && !body.kinematic()) continue;
      body.integrate(stepTime, config_.gravity);
    }
    std::vector<std::pair<std::uint32_t, std::uint32_t>> pairs;
    broadphase(pairs);
    manifolds_.clear();
    for (const auto& pair : pairs) {
      const PhysicsBody* first = body(pair.first);
      const PhysicsBody* second = body(pair.second);
      if (first == nullptr || second == nullptr) continue;
      Manifold manifold = shapeManifold(*first, *second);
      if (!manifold.colliding) continue;
      manifold.sensor = first->sensor() || second->sensor();
      manifold.bodyA = first->id();
      manifold.bodyB = second->id();
      manifolds_.push_back(manifold);
    }
    resolve(manifolds_);
  }
  dispatch();
  ++generation_;
}

void PhysicsSystem::clear() {
  bodies_.clear();
  indexById_.clear();
  ownerToBody_.clear();
  manifolds_.clear();
  activeContacts_.clear();
  previousContacts_.clear();
  nextBodyId_ = 1;
  ++generation_;
}

void PhysicsSystem::setCollisionHandler(PhysicsEventHandler onBegin, PhysicsEventHandler onEnd) {
  onCollisionBegin_ = std::move(onBegin);
  onCollisionEnd_ = std::move(onEnd);
}

void PhysicsSystem::setTriggerHandler(TriggerEventHandler onBegin, TriggerEventHandler onEnd) {
  onTriggerBegin_ = std::move(onBegin);
  onTriggerEnd_ = std::move(onEnd);
}

RaycastResult PhysicsSystem::raycast(const Vec2& origin, const Vec2& direction, Scalar maxDistance, CollisionLayer layerMask,
                                     std::uint32_t ignoreBody) const {
  RaycastQuery query;
  query.origin = origin;
  query.direction = direction;
  query.maxDistance = maxDistance;
  query.layerMask = layerMask;
  query.ignoreBody = ignoreBody;
  return raycast(query);
}

RaycastResult PhysicsSystem::raycast(const RaycastQuery& query) const {
  std::vector<RaycastResult> hits = raycastAll(query);
  RaycastResult best;
  if (hits.empty()) return best;
  best = hits.front();
  best.hit = true;
  return best;
}

std::vector<RaycastResult> PhysicsSystem::raycastAll(const Vec2& origin, const Vec2& direction, Scalar maxDistance,
                                                     CollisionLayer layerMask) const {
  RaycastQuery query;
  query.origin = origin;
  query.direction = direction;
  query.maxDistance = maxDistance;
  query.layerMask = layerMask;
  return raycastAll(query);
}

std::vector<RaycastResult> PhysicsSystem::raycastAll(const RaycastQuery& query) const {
  std::vector<RaycastResult> results;
  const Vec2 direction = query.direction.normalizedOr(Vec2::right());
  const Ray ray{query.origin, direction};
  for (const PhysicsBody& body : bodies_) {
    if (!body.enabled() || !body.active()) continue;
    if (body.id() == query.ignoreBody) continue;
    if ((body.collider_.filter.layer & query.layerMask) == 0u) continue;
    RayHit hit;
    if (body.collider_.shape.type == ColliderType::Circle) {
      const Circle circle{body.position_ + body.collider_.shape.offset, body.collider_.shape.radius};
      hit = rayCircle(ray, circle, query.maxDistance);
    } else if (body.collider_.shape.type == ColliderType::Polygon) {
      hit = rayPolygon(ray, body.collider_.shape.worldPoints(body.position_, body.rotation_), query.maxDistance);
    } else {
      hit = rayAabb(ray, body.bounds_, query.maxDistance);
    }
    if (!hit.hit || hit.distance > query.maxDistance) continue;
    RaycastResult result;
    result.hit = true;
    result.body = body.id();
    result.point = hit.point;
    result.normal = hit.normal;
    result.distance = hit.distance;
    result.fraction = query.maxDistance <= epsilon ? Scalar{0} : hit.distance / query.maxDistance;
    results.push_back(result);
  }
  std::sort(results.begin(), results.end(), [](const RaycastResult& left, const RaycastResult& right) { return left.distance < right.distance; });
  return results;
}

ShapeCastResult PhysicsSystem::circleCast(const Vec2& origin, Scalar radius, const Vec2& direction, Scalar maxDistance,
                                          CollisionLayer layerMask, std::uint32_t ignoreBody) const {
  ShapeCastResult best;
  const Vec2 normalized = direction.normalizedOr(Vec2::right());
  const Aabb swept = Aabb::fromMinMax(b2d::min(origin, origin + normalized * maxDistance) - Vec2{radius, radius},
                                      b2d::max(origin, origin + normalized * maxDistance) + Vec2{radius, radius});
  for (const PhysicsBody& body : bodies_) {
    if (!body.enabled() || !body.active() || body.id() == ignoreBody) continue;
    if ((body.collider_.filter.layer & layerMask) == 0u) continue;
    if (!swept.overlaps(body.bounds_)) continue;
    const Scalar distance = pointSegmentDistance(body.position_ + body.collider_.shape.offset, origin, origin + normalized * maxDistance);
    const Scalar combined = radius + body.bounds_.size().length() * Scalar{0.5f};
    if (distance > combined) continue;
    const Vec2 delta = body.position_ + body.collider_.shape.offset - origin;
    const Scalar along = clamp(delta.dot(normalized), Scalar{0}, maxDistance);
    if (best.hit && along >= best.distance) continue;
    best.hit = true;
    best.body = body.id();
    best.distance = along;
    best.fraction = maxDistance <= epsilon ? Scalar{0} : along / maxDistance;
    best.point = origin + normalized * along;
    best.normal = (delta - normalized * along).normalizedOr(-normalized);
  }
  return best;
}

std::vector<std::uint32_t> PhysicsSystem::queryPoint(const Vec2& point, CollisionLayer layerMask) const {
  std::vector<std::uint32_t> ids;
  for (const PhysicsBody& body : bodies_) {
    if (!body.enabled() || !body.active() || (body.collider_.filter.layer & layerMask) == 0u) continue;
    if (!body.bounds_.contains(point)) continue;
    if (body.collider_.shape.type == ColliderType::Circle) {
      if (!pointInCircle(point, body.position_ + body.collider_.shape.offset, body.collider_.shape.radius)) continue;
    } else if (body.collider_.shape.type == ColliderType::Polygon) {
      if (!pointInPolygon(point, body.collider_.shape.worldPoints(body.position_, body.rotation_))) continue;
    }
    ids.push_back(body.id());
  }
  return ids;
}

std::vector<std::uint32_t> PhysicsSystem::queryAabb(const Aabb& area, CollisionLayer layerMask) const {
  std::vector<std::uint32_t> ids;
  for (const PhysicsBody& body : bodies_) {
    if (!body.enabled() || !body.active() || (body.collider_.filter.layer & layerMask) == 0u) continue;
    if (body.bounds_.overlaps(area)) ids.push_back(body.id());
  }
  return ids;
}

std::vector<std::uint32_t> PhysicsSystem::queryCircle(const Vec2& center, Scalar radius, CollisionLayer layerMask) const {
  std::vector<std::uint32_t> ids;
  const Aabb area = Aabb::fromCenterSize(center, Vec2{radius * Scalar{2}, radius * Scalar{2}});
  for (const PhysicsBody& body : bodies_) {
    if (!body.enabled() || !body.active() || (body.collider_.filter.layer & layerMask) == 0u) continue;
    if (!body.bounds_.overlaps(area)) continue;
    if (body.collider_.shape.type == ColliderType::Circle) {
      if (!intersectsCircles(center, radius, body.position_ + body.collider_.shape.offset, body.collider_.shape.radius)) continue;
    } else if (body.distanceTo(center) > radius) {
      continue;
    }
    ids.push_back(body.id());
  }
  return ids;
}

std::vector<std::uint32_t> PhysicsSystem::queryPolygon(const std::vector<Vec2>& polygon, CollisionLayer layerMask) const {
  std::vector<std::uint32_t> ids;
  if (polygon.size() < 3) return ids;
  const Aabb area = polygonBounds(polygon);
  for (const PhysicsBody& body : bodies_) {
    if (!body.enabled() || !body.active() || (body.collider_.filter.layer & layerMask) == 0u) continue;
    if (!body.bounds_.overlaps(area)) continue;
    const std::vector<Vec2> points = body.collider_.shape.worldPoints(body.position_, body.rotation_);
    bool inside = false;
    for (const Vec2& point : points) {
      if (!pointInPolygon(point, polygon)) continue;
      inside = true;
      break;
    }
    if (!inside) {
      for (const Vec2& point : polygon) {
        if (!pointInPolygon(point, points)) continue;
        inside = true;
        break;
      }
    }
    if (inside) ids.push_back(body.id());
  }
  return ids;
}

bool PhysicsSystem::grounded(std::uint32_t id) const noexcept {
  const PhysicsBody* target = body(id);
  if (target == nullptr) return false;
  const Aabb probe = Aabb::fromMinMax(Vec2{target->bounds_.min.x, target->bounds_.max.y},
                                      Vec2{target->bounds_.max.x, target->bounds_.max.y + Scalar{2}});
  for (const PhysicsBody& body : bodies_) {
    if (body.id() == id || !body.enabled() || !body.active()) continue;
    if (body.sensor()) continue;
    if (body.bounds_.overlaps(probe)) return true;
  }
  return false;
}

std::size_t PhysicsSystem::colliderCount() const noexcept { return bodies_.size(); }

Aabb PhysicsSystem::bounds() const noexcept {
  if (bodies_.empty()) return Aabb{};
  Aabb result = bodies_.front().bounds_;
  for (const PhysicsBody& body : bodies_) result = result.merged(body.bounds_);
  return result;
}

bool PhysicsSystem::shouldCollide(const PhysicsBody& left, const PhysicsBody& right) const noexcept {
  if (left.id() == right.id()) return false;
  if (!left.enabled() || !right.enabled()) return false;
  if (!left.active() || !right.active()) return false;
  if (!left.collider_.filter.canInteractWith(right.collider_.filter)) return false;
  if (left.collider_.isTrigger || right.collider_.isTrigger) return true;
  if (left.settings_.inverseMass <= epsilon && right.settings_.inverseMass <= epsilon && !left.kinematic() && !right.kinematic()) return false;
  return true;
}

Manifold PhysicsSystem::shapeManifold(const PhysicsBody& left, const PhysicsBody& right) const {
  return collideShapes(left.collider_.shape, left.position_, left.rotation_, right.collider_.shape, right.position_, right.rotation_);
}

void PhysicsSystem::broadphase(std::vector<std::pair<std::uint32_t, std::uint32_t>>& pairs) const {
  const std::size_t count = bodies_.size();
  if (count < 2) return;
  for (std::size_t left = 0; left + 1 < count; ++left) {
    const PhysicsBody& first = bodies_[left];
    if (!first.enabled() || !first.active()) continue;
    for (std::size_t right = left + 1; right < count; ++right) {
      const PhysicsBody& second = bodies_[right];
      if (!second.enabled() || !second.active()) continue;
      if (!first.bounds_.overlaps(second.bounds_)) continue;
      if (!shouldCollide(first, second)) continue;
      pairs.emplace_back(first.id(), second.id());
    }
  }
}

void PhysicsSystem::narrowphase(std::vector<Manifold>& manifolds) const {
  std::vector<std::pair<std::uint32_t, std::uint32_t>> pairs;
  broadphase(pairs);
  for (const auto& pair : pairs) {
    const PhysicsBody* first = body(pair.first);
    const PhysicsBody* second = body(pair.second);
    if (first == nullptr || second == nullptr) continue;
    Manifold manifold = shapeManifold(*first, *second);
    if (!manifold.colliding) continue;
    manifold.sensor = first->sensor() || second->sensor();
    manifold.bodyA = first->id();
    manifold.bodyB = second->id();
    manifolds.push_back(manifold);
  }
}

void PhysicsSystem::resolve(std::vector<Manifold>& manifolds) {
  for (const Manifold& manifold : manifolds) {
    if (manifold.sensor) continue;
    PhysicsBody* first = body(manifold.bodyA);
    PhysicsBody* second = body(manifold.bodyB);
    if (first == nullptr || second == nullptr) continue;
    const bool firstDynamic = first->settings_.inverseMass > epsilon;
    const bool secondDynamic = second->settings_.inverseMass > epsilon;
    if (!firstDynamic && !secondDynamic) continue;
    const Scalar inverseMassA = firstDynamic ? first->settings_.inverseMass : Scalar{0};
    const Scalar inverseMassB = secondDynamic ? second->settings_.inverseMass : Scalar{0};
    const Scalar inverseSum = inverseMassA + inverseMassB;
    if (inverseSum <= epsilon) continue;
    const Vec2 normal = manifold.normal;
    const Scalar depth = maxOf(manifold.depth - config_.slop, Scalar{0});
    const Scalar correction = depth / inverseSum * Scalar{0.8f};
    if (firstDynamic) {
      first->position_ -= normal * (correction * inverseMassA);
      first->refreshBounds();
    }
    if (secondDynamic) {
      second->position_ += normal * (correction * inverseMassB);
      second->refreshBounds();
    }
    const Vec2 relative = second->settings_.velocity - first->settings_.velocity;
    const Scalar normalVelocity = relative.dot(normal);
    if (normalVelocity > Scalar{0}) continue;
    Scalar restitution = maxOf(first->settings_.restitution, second->settings_.restitution);
    if (std::fabs(normalVelocity) < config_.restitutionThreshold) restitution = Scalar{0};
    const Scalar impulseMagnitude = -(Scalar{1} + restitution) * normalVelocity / inverseSum;
    const Vec2 impulse = normal * impulseMagnitude;
    if (firstDynamic) first->settings_.velocity -= impulse * inverseMassA;
    if (secondDynamic) second->settings_.velocity += impulse * inverseMassB;
    const Vec2 tangentVelocity = relative - normal * normalVelocity;
    const Scalar tangentSpeed = tangentVelocity.length();
    if (tangentSpeed <= epsilon) continue;
    const Vec2 tangent = tangentVelocity / tangentSpeed;
    const Scalar friction = std::sqrt(first->settings_.friction * second->settings_.friction);
    Scalar frictionMagnitude = -tangentSpeed / inverseSum;
    frictionMagnitude = clamp(frictionMagnitude, -impulseMagnitude * friction, impulseMagnitude * friction);
    const Vec2 frictionImpulse = tangent * frictionMagnitude;
    if (firstDynamic) first->settings_.velocity -= frictionImpulse * inverseMassA;
    if (secondDynamic) second->settings_.velocity += frictionImpulse * inverseMassB;
  }
}

void PhysicsSystem::dispatch() {
  previousContacts_ = activeContacts_;
  activeContacts_.clear();
  for (const Manifold& manifold : manifolds_) {
    const std::uint64_t key = manifoldKey(manifold.bodyA, manifold.bodyB);
    activeContacts_.emplace_back(key, manifold);
    bool existed = false;
    for (const auto& previous : previousContacts_) {
      if (previous.first != key) continue;
      existed = true;
      break;
    }
    if (existed) continue;
    if (manifold.sensor) {
      if (onTriggerBegin_) onTriggerBegin_(TriggerEvent{manifold.bodyA, manifold.bodyB, manifold.point, manifold.normal, manifold.depth});
      continue;
    }
    if (!onCollisionBegin_) continue;
    PhysicsEvent event;
    event.bodyA = manifold.bodyA;
    event.bodyB = manifold.bodyB;
    event.normal = manifold.normal;
    event.depth = manifold.depth;
    event.point = manifold.point;
    onCollisionBegin_(event);
  }
  for (const auto& previous : previousContacts_) {
    bool stillActive = false;
    for (const auto& current : activeContacts_) {
      if (current.first != previous.first) continue;
      stillActive = true;
      break;
    }
    if (stillActive) continue;
    const Manifold& manifold = previous.second;
    if (manifold.sensor) {
      if (onTriggerEnd_) onTriggerEnd_(TriggerEvent{manifold.bodyA, manifold.bodyB, manifold.point, manifold.normal, manifold.depth});
      continue;
    }
    if (!onCollisionEnd_) continue;
    PhysicsEvent event;
    event.bodyA = manifold.bodyA;
    event.bodyB = manifold.bodyB;
    event.normal = manifold.normal;
    event.depth = manifold.depth;
    event.point = manifold.point;
    onCollisionEnd_(event);
  }
}

}
