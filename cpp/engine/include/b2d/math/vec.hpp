#pragma once

#include "b2d/math/vec2.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

struct Vec3 {
  Scalar x = Scalar{0};
  Scalar y = Scalar{0};
  Scalar z = Scalar{0};

  constexpr Vec3() noexcept = default;
  constexpr Vec3(Scalar xValue, Scalar yValue, Scalar zValue) noexcept : x(xValue), y(yValue), z(zValue) {}
  explicit constexpr Vec3(Scalar value) noexcept : x(value), y(value), z(value) {}

  [[nodiscard]] static constexpr Vec3 zero() noexcept { return Vec3{}; }
  [[nodiscard]] static constexpr Vec3 one() noexcept { return Vec3{Scalar{1}, Scalar{1}, Scalar{1}}; }

  [[nodiscard]] constexpr Vec3 operator+(const Vec3& other) const noexcept { return Vec3{x + other.x, y + other.y, z + other.z}; }
  [[nodiscard]] constexpr Vec3 operator-(const Vec3& other) const noexcept { return Vec3{x - other.x, y - other.y, z - other.z}; }
  [[nodiscard]] constexpr Vec3 operator*(Scalar value) const noexcept { return Vec3{x * value, y * value, z * value}; }
  [[nodiscard]] constexpr Vec3 operator/(Scalar value) const noexcept { return Vec3{x / value, y / value, z / value}; }
  [[nodiscard]] constexpr Vec3 operator-() const noexcept { return Vec3{-x, -y, -z}; }
  [[nodiscard]] constexpr bool operator==(const Vec3& other) const noexcept { return x == other.x && y == other.y && z == other.z; }

  constexpr Vec3& operator+=(const Vec3& other) noexcept {
    x += other.x;
    y += other.y;
    z += other.z;
    return *this;
  }

  [[nodiscard]] constexpr Scalar dot(const Vec3& other) const noexcept { return x * other.x + y * other.y + z * other.z; }
  [[nodiscard]] constexpr Scalar lengthSquared() const noexcept { return dot(*this); }
  [[nodiscard]] Scalar length() const noexcept { return std::sqrt(lengthSquared()); }

  [[nodiscard]] Vec3 normalized() const noexcept {
    const Scalar magnitude = length();
    return magnitude <= epsilon ? Vec3{} : Vec3{x / magnitude, y / magnitude, z / magnitude};
  }

  [[nodiscard]] Vec2 xy() const noexcept { return Vec2{x, y}; }
  [[nodiscard]] bool isFinite() const noexcept { return b2d::isFinite(x) && b2d::isFinite(y) && b2d::isFinite(z); }
};

struct Vec4 {
  Scalar x = Scalar{0};
  Scalar y = Scalar{0};
  Scalar z = Scalar{0};
  Scalar w = Scalar{0};

  constexpr Vec4() noexcept = default;
  constexpr Vec4(Scalar xValue, Scalar yValue, Scalar zValue, Scalar wValue) noexcept
      : x(xValue), y(yValue), z(zValue), w(wValue) {}
  explicit constexpr Vec4(Scalar value) noexcept : x(value), y(value), z(value), w(value) {}

  [[nodiscard]] static constexpr Vec4 zero() noexcept { return Vec4{}; }
  [[nodiscard]] static constexpr Vec4 one() noexcept { return Vec4{Scalar{1}}; }

  [[nodiscard]] constexpr Vec4 operator+(const Vec4& other) const noexcept { return Vec4{x + other.x, y + other.y, z + other.z, w + other.w}; }
  [[nodiscard]] constexpr Vec4 operator-(const Vec4& other) const noexcept { return Vec4{x - other.x, y - other.y, z - other.z, w - other.w}; }
  [[nodiscard]] constexpr Vec4 operator*(Scalar value) const noexcept { return Vec4{x * value, y * value, z * value, w * value}; }
  [[nodiscard]] constexpr bool operator==(const Vec4& other) const noexcept { return x == other.x && y == other.y && z == other.z && w == other.w; }

  [[nodiscard]] constexpr Scalar dot(const Vec4& other) const noexcept { return x * other.x + y * other.y + z * other.z + w * other.w; }
  [[nodiscard]] constexpr Scalar lengthSquared() const noexcept { return dot(*this); }
  [[nodiscard]] Scalar length() const noexcept { return std::sqrt(lengthSquared()); }

  [[nodiscard]] Vec4 normalized() const noexcept {
    const Scalar magnitude = length();
    return magnitude <= epsilon ? Vec4{} : Vec4{x / magnitude, y / magnitude, z / magnitude, w / magnitude};
  }

  [[nodiscard]] Vec2 xy() const noexcept { return Vec2{x, y}; }
  [[nodiscard]] Vec3 xyz() const noexcept { return Vec3{x, y, z}; }
  [[nodiscard]] bool isFinite() const noexcept {
    return b2d::isFinite(x) && b2d::isFinite(y) && b2d::isFinite(z) && b2d::isFinite(w);
  }
};

struct Rect {
  Scalar x = Scalar{0};
  Scalar y = Scalar{0};
  Scalar width = Scalar{0};
  Scalar height = Scalar{0};

  constexpr Rect() noexcept = default;
  constexpr Rect(Scalar xValue, Scalar yValue, Scalar widthValue, Scalar heightValue) noexcept
      : x(xValue), y(yValue), width(widthValue), height(heightValue) {}

  [[nodiscard]] static constexpr Rect fromMinMax(Scalar minX, Scalar minY, Scalar maxX, Scalar maxY) noexcept {
    return Rect{minX, minY, maxX - minX, maxY - minY};
  }

  [[nodiscard]] static constexpr Rect fromCenter(Scalar centerX, Scalar centerY, Scalar widthValue, Scalar heightValue) noexcept {
    return Rect{centerX - widthValue * Scalar{0.5f}, centerY - heightValue * Scalar{0.5f}, widthValue, heightValue};
  }

  [[nodiscard]] static constexpr Rect fromTopLeft(Scalar xValue, Scalar yValue, Scalar widthValue, Scalar heightValue) noexcept {
    return Rect{xValue, yValue, widthValue, heightValue};
  }

  [[nodiscard]] static Rect fromPoints(const Vec2& a, const Vec2& b) noexcept {
    return Rect::fromMinMax(minOf(a.x, b.x), minOf(a.y, b.y), maxOf(a.x, b.x), maxOf(a.y, b.y));
  }

  [[nodiscard]] constexpr Scalar left() const noexcept { return x; }
  [[nodiscard]] constexpr Scalar top() const noexcept { return y; }
  [[nodiscard]] constexpr Scalar right() const noexcept { return x + width; }
  [[nodiscard]] constexpr Scalar bottom() const noexcept { return y + height; }
  [[nodiscard]] constexpr Scalar centerX() const noexcept { return x + width * Scalar{0.5f}; }
  [[nodiscard]] constexpr Scalar centerY() const noexcept { return y + height * Scalar{0.5f}; }
  [[nodiscard]] constexpr Vec2 center() const noexcept { return Vec2{centerX(), centerY()}; }
  [[nodiscard]] constexpr Vec2 position() const noexcept { return Vec2{x, y}; }
  [[nodiscard]] constexpr Vec2 size() const noexcept { return Vec2{width, height}; }
  [[nodiscard]] constexpr Vec2 topLeft() const noexcept { return Vec2{x, y}; }
  [[nodiscard]] constexpr Vec2 bottomRight() const noexcept { return Vec2{right(), bottom()}; }
  [[nodiscard]] constexpr Scalar area() const noexcept { return width * height; }

  [[nodiscard]] constexpr bool isEmpty() const noexcept { return width <= Scalar{0} || height <= Scalar{0}; }

  [[nodiscard]] constexpr bool overlaps(const Rect& other) const noexcept {
    return x < other.x + other.width && other.x < x + width && y < other.y + other.height && other.y < y + height;
  }

  [[nodiscard]] constexpr bool contains(const Rect& other) const noexcept {
    return other.x >= x && other.y >= y && other.x + other.width <= x + width && other.y + other.height <= y + height;
  }

  [[nodiscard]] constexpr bool contains(const Vec2& point) const noexcept {
    return point.x >= x && point.x <= x + width && point.y >= y && point.y <= y + height;
  }

  [[nodiscard]] constexpr bool contains(Scalar pointX, Scalar pointY) const noexcept {
    return pointX >= x && pointX <= x + width && pointY >= y && pointY <= y + height;
  }

  [[nodiscard]] constexpr Rect intersection(const Rect& other) const noexcept {
    const Scalar minX = maxOf(x, other.x);
    const Scalar minY = maxOf(y, other.y);
    const Scalar maxX = minOf(right(), other.right());
    const Scalar maxY = minOf(bottom(), other.bottom());
    if (maxX <= minX || maxY <= minY) return Rect{minX, minY, Scalar{0}, Scalar{0}};
    return Rect::fromMinMax(minX, minY, maxX, maxY);
  }

  [[nodiscard]] constexpr Rect unionWith(const Rect& other) const noexcept {
    if (isEmpty()) return other;
    if (other.isEmpty()) return *this;
    return Rect::fromMinMax(minOf(x, other.x), minOf(y, other.y), maxOf(right(), other.right()), maxOf(bottom(), other.bottom()));
  }

  [[nodiscard]] constexpr Rect expanded(Scalar amount) const noexcept {
    return Rect{x - amount, y - amount, width + amount * Scalar{2}, height + amount * Scalar{2}};
  }

  [[nodiscard]] constexpr Rect offset(Scalar offsetX, Scalar offsetY) const noexcept {
    return Rect{x + offsetX, y + offsetY, width, height};
  }

  [[nodiscard]] constexpr Rect scaled(Scalar factor) const noexcept {
    return Rect{x * factor, y * factor, width * factor, height * factor};
  }

  [[nodiscard]] constexpr Vec2 closestPoint(const Vec2& point) const noexcept {
    return Vec2{clamp(point.x, x, right()), clamp(point.y, y, bottom())};
  }

  [[nodiscard]] constexpr bool operator==(const Rect& other) const noexcept {
    return x == other.x && y == other.y && width == other.width && height == other.height;
  }
};

struct Circle {
  Vec2 center;
  Scalar radius = Scalar{0};

  [[nodiscard]] bool contains(const Vec2& point) const noexcept {
    return center.distanceSquared(point) <= radius * radius;
  }

  [[nodiscard]] bool overlaps(const Circle& other) const noexcept {
    const Scalar combined = radius + other.radius;
    return center.distanceSquared(other.center) <= combined * combined;
  }

  [[nodiscard]] constexpr Rect bounds() const noexcept { return Rect::fromCenter(center.x, center.y, radius * Scalar{2}, radius * Scalar{2}); }
};

struct Ray {
  Vec2 origin;
  Vec2 direction;

  [[nodiscard]] static Ray fromPoints(const Vec2& from, const Vec2& to) noexcept {
    return Ray{from, (to - from).normalizedOr(Vec2::right())};
  }

  [[nodiscard]] Vec2 at(Scalar distanceAlongRay) const noexcept { return origin + direction * distanceAlongRay; }
};

}
