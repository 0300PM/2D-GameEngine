#pragma once

#include "b2d/math/transform.hpp"

#include <cstdint>

namespace b2d {

[[nodiscard]] inline bool intersects(const Aabb& a, const Aabb& b) noexcept { return a.overlaps(b); }

[[nodiscard]] inline bool intersects(const Circle& a, const Circle& b) noexcept { return a.overlaps(b); }

[[nodiscard]] inline bool intersects(const Aabb& box, const Circle& circle) noexcept {
  const Vec2 closest = Vec2{clamp(circle.center.x, box.min.x, box.max.x), clamp(circle.center.y, box.min.y, box.max.y)};
  return closest.distanceSquared(circle.center) <= circle.radius * circle.radius;
}

[[nodiscard]] inline bool intersects(const Circle& circle, const Aabb& box) noexcept { return intersects(box, circle); }

[[nodiscard]] inline bool pointInTriangle(const Vec2& point, const Vec2& a, const Vec2& b, const Vec2& c) noexcept {
  const Scalar d1 = (point - b).cross(a - b);
  const Scalar d2 = (point - c).cross(b - c);
  const Scalar d3 = (point - a).cross(c - a);
  const bool hasNegative = d1 < Scalar{0} || d2 < Scalar{0} || d3 < Scalar{0};
  const bool hasPositive = d1 > Scalar{0} || d2 > Scalar{0} || d3 > Scalar{0};
  return !(hasNegative && hasPositive);
}

[[nodiscard]] inline bool segmentsIntersect(const Vec2& a1, const Vec2& a2, const Vec2& b1, const Vec2& b2) noexcept {
  const Scalar d1 = (a2 - a1).cross(b1 - a1);
  const Scalar d2 = (a2 - a1).cross(b2 - a1);
  const Scalar d3 = (b2 - b1).cross(a1 - b1);
  const Scalar d4 = (b2 - b1).cross(a2 - b1);
  return ((d1 > Scalar{0}) != (d2 > Scalar{0})) && ((d3 > Scalar{0}) != (d4 > Scalar{0}));
}

struct RayHit {
  bool hit = false;
  Scalar distance = Scalar{0};
  Vec2 point{};
  Vec2 normal{};
  float u = 0.0f;
};

[[nodiscard]] inline RayHit rayAabb(const Ray& ray, const Aabb& box, Scalar maxDistance) noexcept {
  RayHit result;
  Scalar tMin = Scalar{0};
  Scalar tMax = maxDistance;
  Vec2 normal{};
  for (int axis = 0; axis < 2; ++axis) {
    const Scalar direction = ray.direction[axis];
    const Scalar origin = ray.origin[axis];
    if (std::fabs(direction) <= epsilon) {
      if (origin < box.min[axis] || origin > box.max[axis]) return result;
      continue;
    }
    const Scalar inverseDirection = Scalar{1} / direction;
    Scalar t1 = (box.min[axis] - origin) * inverseDirection;
    Scalar t2 = (box.max[axis] - origin) * inverseDirection;
    Vec2 axisNormal{Scalar{0}, Scalar{0}};
    axisNormal[axis] = direction > Scalar{0} ? Scalar{-1} : Scalar{1};
    if (t1 > t2) {
      const Scalar temporary = t1;
      t1 = t2;
      t2 = temporary;
      axisNormal[axis] = -axisNormal[axis];
    }
    if (t1 > tMin) {
      tMin = t1;
      normal = axisNormal;
    }
    tMax = minOf(tMax, t2);
    if (tMin > tMax) return result;
  }
  result.hit = true;
  result.distance = tMin;
  result.point = ray.at(tMin);
  result.normal = normal;
  return result;
}

[[nodiscard]] inline RayHit rayCircle(const Ray& ray, const Circle& circle, Scalar maxDistance) noexcept {
  RayHit result;
  const Vec2 toCenter = ray.origin - circle.center;
  const Scalar a = ray.direction.dot(ray.direction);
  const Scalar b = Scalar{2} * toCenter.dot(ray.direction);
  const Scalar c = toCenter.dot(toCenter) - circle.radius * circle.radius;
  const Scalar discriminant = b * b - Scalar{4} * a * c;
  if (discriminant < Scalar{0} || std::fabs(a) <= epsilon) return result;
  const Scalar squareRoot = std::sqrt(discriminant);
  Scalar t = (-b - squareRoot) / (Scalar{2} * a);
  if (t < Scalar{0}) t = (-b + squareRoot) / (Scalar{2} * a);
  if (t < Scalar{0} || t > maxDistance) return result;
  result.hit = true;
  result.distance = t;
  result.point = ray.at(t);
  result.normal = (result.point - circle.center).normalized();
  return result;
}

struct SweepResult {
  Scalar time = Scalar{1};
  Vec2 normal{};
  bool hit = false;
};

[[nodiscard]] inline SweepResult sweepCircleAabb(const Circle& circle, const Vec2& velocity, const Aabb& box) noexcept {
  SweepResult result;
  const Aabb expanded = box.expanded(circle.radius);
  const Ray ray{circle.center, velocity};
  Scalar closest = Scalar{1};
  for (int axis = 0; axis < 2; ++axis) {
    const Scalar direction = velocity[axis];
    if (std::fabs(direction) <= epsilon) {
      if (circle.center[axis] < expanded.min[axis] || circle.center[axis] > expanded.max[axis]) return result;
      continue;
    }
    const Scalar inverseDirection = Scalar{1} / direction;
    const Scalar nearPlane = (expanded.min[axis] - circle.center[axis]) * inverseDirection;
    const Scalar farPlane = (expanded.max[axis] - circle.center[axis]) * inverseDirection;
    const Scalar entry = minOf(nearPlane, farPlane);
    if (entry > closest) return result;
    if (entry > Scalar{0}) {
      closest = entry;
      result.hit = true;
      result.normal = Vec2{Scalar{0}, Scalar{0}};
      result.normal[axis] = direction > Scalar{0} ? Scalar{-1} : Scalar{1};
    }
  }
  (void)ray;
  result.time = closest;
  return result;
}

[[nodiscard]] inline Scalar pointSegmentDistance(const Vec2& point, const Vec2& a, const Vec2& b) noexcept {
  const Vec2 segment = b - a;
  const Scalar lengthSquared = segment.lengthSquared();
  if (lengthSquared <= epsilon) return point.distance(a);
  const Scalar t = clamp01((point - a).dot(segment) / lengthSquared);
  return point.distance(a + segment * t);
}

[[nodiscard]] inline Vec2 closestPointOnSegment(const Vec2& point, const Vec2& a, const Vec2& b) noexcept {
  const Vec2 segment = b - a;
  const Scalar lengthSquared = segment.lengthSquared();
  if (lengthSquared <= epsilon) return a;
  const Scalar t = clamp01((point - a).dot(segment) / lengthSquared);
  return a + segment * t;
}

[[nodiscard]] inline bool lineIntersection(const Vec2& a1, const Vec2& a2, const Vec2& b1, const Vec2& b2, Vec2& output) noexcept {
  const Vec2 r = a2 - a1;
  const Vec2 s = b2 - b1;
  const Scalar denominator = r.cross(s);
  if (std::fabs(denominator) <= epsilon) return false;
  const Scalar t = (b1 - a1).cross(s) / denominator;
  const Scalar u = (b1 - a1).cross(r) / denominator;
  if (t < Scalar{0} || t > Scalar{1} || u < Scalar{0} || u > Scalar{1}) return false;
  output = a1 + r * t;
  return true;
}

[[nodiscard]] inline Aabb rotatedBounds(const Vec2& center, const Vec2& size, Scalar rotation) noexcept {
  const Scalar cosine = std::fabs(std::cos(rotation));
  const Scalar sine = std::fabs(std::sin(rotation));
  const Vec2 extents{size.x * Scalar{0.5f}, size.y * Scalar{0.5f}};
  const Vec2 rotated{extents.x * cosine + extents.y * sine, extents.x * sine + extents.y * cosine};
  return Aabb{center - rotated, center + rotated};
}

[[nodiscard]] inline std::uint32_t spatialHash(int cellX, int cellY) noexcept {
  const auto x = static_cast<std::uint32_t>(cellX) * 0x8da6b343u;
  const auto y = static_cast<std::uint32_t>(cellY) * 0xd8163841u;
  std::uint32_t hash = x ^ y;
  hash ^= hash >> 16u;
  hash *= 0x7feb352du;
  hash ^= hash >> 15u;
  hash *= 0x846ca68bu;
  hash ^= hash >> 16u;
  return hash;
}

}
