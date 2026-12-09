#pragma once

#include "b2d/math/scalar.hpp"

#include <cmath>
#include <cstddef>

namespace b2d {

struct Vec2 {
  Scalar x = Scalar{0};
  Scalar y = Scalar{0};

  constexpr Vec2() noexcept = default;
  constexpr Vec2(Scalar xValue, Scalar yValue) noexcept : x(xValue), y(yValue) {}
  explicit constexpr Vec2(Scalar value) noexcept : x(value), y(value) {}

  [[nodiscard]] static constexpr Vec2 zero() noexcept { return Vec2{}; }
  [[nodiscard]] static constexpr Vec2 one() noexcept { return Vec2{Scalar{1}, Scalar{1}}; }
  [[nodiscard]] static constexpr Vec2 up() noexcept { return Vec2{Scalar{0}, Scalar{-1}}; }
  [[nodiscard]] static constexpr Vec2 down() noexcept { return Vec2{Scalar{0}, Scalar{1}}; }
  [[nodiscard]] static constexpr Vec2 left() noexcept { return Vec2{Scalar{-1}, Scalar{0}}; }
  [[nodiscard]] static constexpr Vec2 right() noexcept { return Vec2{Scalar{1}, Scalar{0}}; }

  [[nodiscard]] static Vec2 fromAngle(Scalar angle) noexcept {
    return Vec2{std::cos(angle), std::sin(angle)};
  }

  [[nodiscard]] static Vec2 fromAngleLength(Scalar angle, Scalar length) noexcept {
    return Vec2{std::cos(angle) * length, std::sin(angle) * length};
  }

  [[nodiscard]] constexpr Scalar operator[](std::size_t index) const noexcept { return index == 0 ? x : y; }
  [[nodiscard]] constexpr Scalar& operator[](std::size_t index) noexcept { return index == 0 ? x : y; }

  [[nodiscard]] constexpr Vec2 operator+(const Vec2& other) const noexcept { return Vec2{x + other.x, y + other.y}; }
  [[nodiscard]] constexpr Vec2 operator-(const Vec2& other) const noexcept { return Vec2{x - other.x, y - other.y}; }
  [[nodiscard]] constexpr Vec2 operator*(const Vec2& other) const noexcept { return Vec2{x * other.x, y * other.y}; }
  [[nodiscard]] constexpr Vec2 operator/(const Vec2& other) const noexcept { return Vec2{x / other.x, y / other.y}; }
  [[nodiscard]] constexpr Vec2 operator*(Scalar scalarValue) const noexcept { return Vec2{x * scalarValue, y * scalarValue}; }
  [[nodiscard]] constexpr Vec2 operator/(Scalar scalarValue) const noexcept { return Vec2{x / scalarValue, y / scalarValue}; }
  [[nodiscard]] constexpr Vec2 operator-() const noexcept { return Vec2{-x, -y}; }

  constexpr Vec2& operator+=(const Vec2& other) noexcept {
    x += other.x;
    y += other.y;
    return *this;
  }

  constexpr Vec2& operator-=(const Vec2& other) noexcept {
    x -= other.x;
    y -= other.y;
    return *this;
  }

  constexpr Vec2& operator*=(const Vec2& other) noexcept {
    x *= other.x;
    y *= other.y;
    return *this;
  }

  constexpr Vec2& operator*=(Scalar scalarValue) noexcept {
    x *= scalarValue;
    y *= scalarValue;
    return *this;
  }

  constexpr Vec2& operator/=(Scalar scalarValue) noexcept {
    x /= scalarValue;
    y /= scalarValue;
    return *this;
  }

  [[nodiscard]] constexpr bool operator==(const Vec2& other) const noexcept { return x == other.x && y == other.y; }
  [[nodiscard]] constexpr bool operator!=(const Vec2& other) const noexcept { return !(*this == other); }

  [[nodiscard]] constexpr Scalar dot(const Vec2& other) const noexcept { return x * other.x + y * other.y; }

  [[nodiscard]] constexpr Scalar cross(const Vec2& other) const noexcept { return x * other.y - y * other.x; }

  [[nodiscard]] constexpr Scalar lengthSquared() const noexcept { return x * x + y * y; }
  [[nodiscard]] Scalar length() const noexcept { return std::sqrt(lengthSquared()); }
  [[nodiscard]] Scalar distanceSquared(const Vec2& other) const noexcept { return (*this - other).lengthSquared(); }
  [[nodiscard]] Scalar distance(const Vec2& other) const noexcept { return std::sqrt(distanceSquared(other)); }

  [[nodiscard]] Scalar angle() const noexcept { return std::atan2(y, x); }
  [[nodiscard]] Scalar angleTo(const Vec2& other) const noexcept { return std::atan2(other.y - y, other.x - x); }

  [[nodiscard]] Vec2 normalized() const noexcept {
    const Scalar magnitude = length();
    return magnitude <= epsilon ? Vec2{} : Vec2{x / magnitude, y / magnitude};
  }

  [[nodiscard]] Vec2 normalizedOr(const Vec2& fallback) const noexcept {
    const Scalar magnitude = length();
    return magnitude <= epsilon ? fallback : Vec2{x / magnitude, y / magnitude};
  }

  [[nodiscard]] Vec2 perpendicular() const noexcept { return Vec2{-y, x}; }
  [[nodiscard]] Vec2 rotated(Scalar angleValue) const noexcept {
    const Scalar cosine = std::cos(angleValue);
    const Scalar sine = std::sin(angleValue);
    return Vec2{x * cosine - y * sine, x * sine + y * cosine};
  }

  [[nodiscard]] Vec2 scaled(Scalar scalarX, Scalar scalarY) const noexcept { return Vec2{x * scalarX, y * scalarY}; }

  [[nodiscard]] Vec2 clampedLength(Scalar maximum) const noexcept {
    const Scalar magnitudeSquared = lengthSquared();
    if (magnitudeSquared <= maximum * maximum) return *this;
    return normalized() * maximum;
  }

  [[nodiscard]] Vec2 lerped(const Vec2& other, Scalar t) const noexcept { return Vec2{lerp(x, other.x, t), lerp(y, other.y, t)}; }

  [[nodiscard]] Vec2 floor() const noexcept { return Vec2{std::floor(x), std::floor(y)}; }
  [[nodiscard]] Vec2 ceil() const noexcept { return Vec2{std::ceil(x), std::ceil(y)}; }
  [[nodiscard]] Vec2 rounded() const noexcept { return Vec2{std::round(x), std::round(y)}; }
  [[nodiscard]] Vec2 absolute() const noexcept { return Vec2{std::fabs(x), std::fabs(y)}; }
  [[nodiscard]] Vec2 snapped(Scalar step) const noexcept { return Vec2{std::round(x / step) * step, std::round(y / step) * step}; }

  [[nodiscard]] bool isZero() const noexcept { return std::fabs(x) <= epsilon && std::fabs(y) <= epsilon; }
  [[nodiscard]] bool isFinite() const noexcept { return b2d::isFinite(x) && b2d::isFinite(y); }
};

[[nodiscard]] constexpr Vec2 operator*(Scalar scalarValue, const Vec2& vector) noexcept { return vector * scalarValue; }

[[nodiscard]] inline Scalar dot(const Vec2& a, const Vec2& b) noexcept { return a.dot(b); }
[[nodiscard]] inline Scalar cross(const Vec2& a, const Vec2& b) noexcept { return a.cross(b); }
[[nodiscard]] inline Scalar distance(const Vec2& a, const Vec2& b) noexcept { return a.distance(b); }
[[nodiscard]] inline Scalar distanceSquared(const Vec2& a, const Vec2& b) noexcept { return a.distanceSquared(b); }
[[nodiscard]] inline Vec2 lerp(const Vec2& a, const Vec2& b, Scalar t) noexcept { return a.lerped(b, t); }
[[nodiscard]] inline Vec2 min(const Vec2& a, const Vec2& b) noexcept { return Vec2{minOf(a.x, b.x), minOf(a.y, b.y)}; }
[[nodiscard]] inline Vec2 max(const Vec2& a, const Vec2& b) noexcept { return Vec2{maxOf(a.x, b.x), maxOf(a.y, b.y)}; }
[[nodiscard]] inline Vec2 clamp(const Vec2& value, const Vec2& minimum, const Vec2& maximum) noexcept {
  return Vec2{clamp(value.x, minimum.x, maximum.x), clamp(value.y, minimum.y, maximum.y)};
}
[[nodiscard]] inline Vec2 reflect(const Vec2& direction, const Vec2& normal) noexcept {
  return direction - normal * (Scalar{2} * direction.dot(normal));
}
[[nodiscard]] inline Vec2 project(const Vec2& value, const Vec2& onto) noexcept {
  const Scalar denominator = onto.lengthSquared();
  return denominator <= epsilon ? Vec2{} : onto * (value.dot(onto) / denominator);
}

}
