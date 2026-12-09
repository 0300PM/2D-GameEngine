#pragma once

#include "b2d/math/vec.hpp"

#include <cmath>

namespace b2d {

struct Transform {
  Vec2 position{};
  Scalar rotation = Scalar{0};
  Vec2 scale{Scalar{1}, Scalar{1}};

  constexpr Transform() noexcept = default;
  constexpr Transform(const Vec2& positionValue, Scalar rotationValue, const Vec2& scaleValue) noexcept
      : position(positionValue), rotation(rotationValue), scale(scaleValue) {}

  [[nodiscard]] static constexpr Transform fromPosition(Scalar x, Scalar y) noexcept {
    return Transform{Vec2{x, y}, Scalar{0}, Vec2::one()};
  }

  [[nodiscard]] static constexpr Transform identity() noexcept { return Transform{}; }

  [[nodiscard]] constexpr bool operator==(const Transform& other) const noexcept {
    return position == other.position && rotation == other.rotation && scale == other.scale;
  }

  [[nodiscard]] constexpr bool operator!=(const Transform& other) const noexcept { return !(*this == other); }

  [[nodiscard]] Transform withPosition(Scalar x, Scalar y) const noexcept {
    return Transform{Vec2{x, y}, rotation, scale};
  }

  [[nodiscard]] Transform withRotation(Scalar value) const noexcept { return Transform{position, value, scale}; }
  [[nodiscard]] Transform withScale(Scalar x, Scalar y) const noexcept { return Transform{position, rotation, Vec2{x, y}}; }
  [[nodiscard]] Transform translated(Scalar dx, Scalar dy) const noexcept { return Transform{Vec2{position.x + dx, position.y + dy}, rotation, scale}; }

  [[nodiscard]] Vec2 apply(const Vec2& point) const noexcept {
    const Scalar cosine = std::cos(rotation);
    const Scalar sine = std::sin(rotation);
    const Scalar scaledX = point.x * scale.x;
    const Scalar scaledY = point.y * scale.y;
    return Vec2{position.x + scaledX * cosine - scaledY * sine, position.y + scaledX * sine + scaledY * cosine};
  }

  [[nodiscard]] Vec2 applyVector(const Vec2& vector) const noexcept {
    const Scalar cosine = std::cos(rotation);
    const Scalar sine = std::sin(rotation);
    const Scalar scaledX = vector.x * scale.x;
    const Scalar scaledY = vector.y * scale.y;
    return Vec2{scaledX * cosine - scaledY * sine, scaledX * sine + scaledY * cosine};
  }

  [[nodiscard]] Vec2 inverseTransformPoint(const Vec2& point) const noexcept {
    const Vec2 relative = point - position;
    const Scalar cosine = std::cos(-rotation);
    const Scalar sine = std::sin(-rotation);
    const Vec2 rotated{relative.x * cosine - relative.y * sine, relative.x * sine + relative.y * cosine};
    return Vec2{safeDivide(rotated.x, scale.x, Scalar{0}), safeDivide(rotated.y, scale.y, Scalar{0})};
  }

  [[nodiscard]] bool isFinite() const noexcept { return position.isFinite() && b2d::isFinite(rotation) && scale.isFinite(); }
};

[[nodiscard]] inline Transform compose(const Transform& parent, const Transform& local) noexcept {
  const Scalar cosine = std::cos(parent.rotation);
  const Scalar sine = std::sin(parent.rotation);
  const Scalar scaledX = local.position.x * parent.scale.x;
  const Scalar scaledY = local.position.y * parent.scale.y;
  return Transform{Vec2{parent.position.x + scaledX * cosine - scaledY * sine,
                        parent.position.y + scaledX * sine + scaledY * cosine},
                   wrapAngle(parent.rotation + local.rotation),
                   Vec2{parent.scale.x * local.scale.x, parent.scale.y * local.scale.y}};
}

[[nodiscard]] inline Transform inverse(const Transform& transform) noexcept {
  const Scalar cosine = std::cos(-transform.rotation);
  const Scalar sine = std::sin(-transform.rotation);
  const Vec2 inverseScale{safeDivide(Scalar{1}, transform.scale.x, Scalar{1}), safeDivide(Scalar{1}, transform.scale.y, Scalar{1})};
  const Vec2 rotated{-transform.position.x * cosine + transform.position.y * sine,
                     -transform.position.x * sine - transform.position.y * cosine};
  return Transform{Vec2{rotated.x * inverseScale.x, rotated.y * inverseScale.y}, wrapAngle(-transform.rotation), inverseScale};
}

[[nodiscard]] inline Transform lerp(const Transform& a, const Transform& b, Scalar t) noexcept {
  return Transform{a.position.lerped(b.position, t), lerpAngle(a.rotation, b.rotation, t), a.scale.lerped(b.scale, t)};
}

struct Aabb {
  Vec2 min{};
  Vec2 max{};

  [[nodiscard]] static constexpr Aabb fromCenterSize(const Vec2& center, const Vec2& size) noexcept {
    const Vec2 half = size * Scalar{0.5f};
    return Aabb{center - half, center + half};
  }

  [[nodiscard]] static constexpr Aabb fromMinMax(const Vec2& minValue, const Vec2& maxValue) noexcept {
    return Aabb{minValue, maxValue};
  }

  [[nodiscard]] static constexpr Aabb fromRect(const Rect& rect) noexcept {
    return Aabb{Vec2{rect.x, rect.y}, Vec2{rect.right(), rect.bottom()}};
  }

  [[nodiscard]] constexpr Vec2 center() const noexcept { return (min + max) * Scalar{0.5f}; }
  [[nodiscard]] constexpr Vec2 size() const noexcept { return max - min; }
  [[nodiscard]] constexpr Vec2 halfExtents() const noexcept { return size() * Scalar{0.5f}; }
  [[nodiscard]] constexpr Rect rect() const noexcept { return Rect{min.x, min.y, max.x - min.x, max.y - min.y}; }

  [[nodiscard]] constexpr bool overlaps(const Aabb& other) const noexcept {
    return min.x < other.max.x && other.min.x < max.x && min.y < other.max.y && other.min.y < max.y;
  }

  [[nodiscard]] constexpr bool contains(const Vec2& point) const noexcept {
    return point.x >= min.x && point.x <= max.x && point.y >= min.y && point.y <= max.y;
  }

  [[nodiscard]] constexpr bool contains(const Aabb& other) const noexcept {
    return other.min.x >= min.x && other.min.y >= min.y && other.max.x <= max.x && other.max.y <= max.y;
  }

  [[nodiscard]] constexpr Aabb expanded(Scalar amount) const noexcept {
    return Aabb{Vec2{min.x - amount, min.y - amount}, Vec2{max.x + amount, max.y + amount}};
  }

  [[nodiscard]] constexpr Aabb merged(const Aabb& other) const noexcept {
    return Aabb{Vec2{minOf(min.x, other.min.x), minOf(min.y, other.min.y)}, Vec2{maxOf(max.x, other.max.x), maxOf(max.y, other.max.y)}};
  }

  [[nodiscard]] constexpr Scalar width() const noexcept { return max.x - min.x; }
  [[nodiscard]] constexpr Scalar height() const noexcept { return max.y - min.y; }
};

}
