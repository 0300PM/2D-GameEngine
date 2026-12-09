#pragma once

#include "b2d/math/vec.hpp"

#include <array>

namespace b2d {

struct Mat3 {
  std::array<Scalar, 9> m{};

  constexpr Mat3() noexcept { m = {Scalar{1}, Scalar{0}, Scalar{0}, Scalar{0}, Scalar{1}, Scalar{0}, Scalar{0}, Scalar{0}, Scalar{1}}; }

  [[nodiscard]] static constexpr Mat3 identity() noexcept { return Mat3{}; }

  [[nodiscard]] static constexpr Mat3 translation(Scalar tx, Scalar ty) noexcept {
    Mat3 result;
    result.m = {Scalar{1}, Scalar{0}, tx, Scalar{0}, Scalar{1}, ty, Scalar{0}, Scalar{0}, Scalar{1}};
    return result;
  }

  [[nodiscard]] static constexpr Mat3 scaling(Scalar sx, Scalar sy) noexcept {
    Mat3 result;
    result.m = {sx, Scalar{0}, Scalar{0}, Scalar{0}, sy, Scalar{0}, Scalar{0}, Scalar{0}, Scalar{1}};
    return result;
  }

  [[nodiscard]] static Mat3 rotation(Scalar angle) noexcept {
    const Scalar cosine = std::cos(angle);
    const Scalar sine = std::sin(angle);
    Mat3 result;
    result.m = {cosine, -sine, Scalar{0}, sine, cosine, Scalar{0}, Scalar{0}, Scalar{0}, Scalar{1}};
    return result;
  }

  [[nodiscard]] static constexpr Mat3 fromTransform(const Vec2& position, Scalar angle, const Vec2& scale) noexcept {
    return Mat3::translation(position.x, position.y) * Mat3::rotation(angle) * Mat3::scaling(scale.x, scale.y);
  }

  [[nodiscard]] constexpr Mat3 operator*(const Mat3& other) const noexcept {
    Mat3 result;
    for (std::size_t row = 0; row < 3; ++row) {
      for (std::size_t column = 0; column < 3; ++column) {
        Scalar sum = Scalar{0};
        for (std::size_t k = 0; k < 3; ++k) sum += m[row * 3 + k] * other.m[k * 3 + column];
        result.m[row * 3 + column] = sum;
      }
    }
    return result;
  }

  [[nodiscard]] constexpr Vec2 transformPoint(const Vec2& point) const noexcept {
    return Vec2{m[0] * point.x + m[1] * point.y + m[2], m[3] * point.x + m[4] * point.y + m[5]};
  }

  [[nodiscard]] constexpr Vec2 transformVector(const Vec2& vector) const noexcept {
    return Vec2{m[0] * vector.x + m[1] * vector.y, m[3] * vector.x + m[4] * vector.y};
  }

  [[nodiscard]] Mat3 inverted() const noexcept {
    const Scalar a = m[0];
    const Scalar b = m[1];
    const Scalar c = m[2];
    const Scalar d = m[3];
    const Scalar e = m[4];
    const Scalar f = m[5];
    const Scalar determinant = a * e - b * d;
    if (std::fabs(determinant) <= epsilon) return Mat3::identity();
    const Scalar inverseDeterminant = Scalar{1} / determinant;
    Mat3 result;
    result.m = {(e) * inverseDeterminant, (-b) * inverseDeterminant, (b * f - c * e) * inverseDeterminant,
                (-d) * inverseDeterminant, (a) * inverseDeterminant, (c * d - a * f) * inverseDeterminant,
                Scalar{0}, Scalar{0}, Scalar{1}};
    return result;
  }

  [[nodiscard]] constexpr Scalar translationX() const noexcept { return m[2]; }
  [[nodiscard]] constexpr Scalar translationY() const noexcept { return m[5]; }
  [[nodiscard]] Scalar rotationAngle() const noexcept { return std::atan2(m[3], m[0]); }
  [[nodiscard]] Vec2 scaleVector() const noexcept { return Vec2{std::sqrt(m[0] * m[0] + m[3] * m[3]), std::sqrt(m[1] * m[1] + m[4] * m[4])}; }
};

}
