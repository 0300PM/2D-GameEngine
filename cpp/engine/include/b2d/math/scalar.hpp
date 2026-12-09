#pragma once

#include <cmath>
#include <cstdint>
#include <limits>

namespace b2d {

using Scalar = float;

inline constexpr Scalar pi = 3.14159265358979323846f;
inline constexpr Scalar twoPi = pi * 2.0f;
inline constexpr Scalar halfPi = pi * 0.5f;
inline constexpr Scalar epsilon = 1.0e-6f;
inline constexpr Scalar degToRad = pi / 180.0f;
inline constexpr Scalar radToDeg = 180.0f / pi;

[[nodiscard]] constexpr Scalar radians(Scalar degrees) noexcept { return degrees * degToRad; }
[[nodiscard]] constexpr Scalar degrees(Scalar radiansValue) noexcept { return radiansValue * radToDeg; }

[[nodiscard]] constexpr Scalar clamp(Scalar value, Scalar minimum, Scalar maximum) noexcept {
  return value < minimum ? minimum : (value > maximum ? maximum : value);
}

[[nodiscard]] constexpr Scalar clamp01(Scalar value) noexcept { return clamp(value, Scalar{0}, Scalar{1}); }

[[nodiscard]] constexpr Scalar lerp(Scalar from, Scalar to, Scalar t) noexcept { return from + (to - from) * t; }

[[nodiscard]] constexpr Scalar lerpClamped(Scalar from, Scalar to, Scalar t) noexcept {
  return lerp(from, to, clamp01(t));
}

[[nodiscard]] constexpr Scalar sign(Scalar value) noexcept { return value > Scalar{0} ? Scalar{1} : (value < Scalar{0} ? Scalar{-1} : Scalar{0}); }

[[nodiscard]] constexpr Scalar square(Scalar value) noexcept { return value * value; }

[[nodiscard]] inline Scalar wrap(Scalar value, Scalar minimum, Scalar maximum) noexcept {
  const Scalar span = maximum - minimum;
  if (span <= Scalar{0}) return minimum;
  Scalar result = std::fmod(value - minimum, span);
  if (result < Scalar{0}) result += span;
  return result + minimum;
}

[[nodiscard]] inline Scalar wrapAngle(Scalar value) noexcept {
  Scalar result = std::fmod(value + pi, twoPi);
  if (result < Scalar{0}) result += twoPi;
  return result - pi;
}

[[nodiscard]] inline Scalar lerpAngle(Scalar from, Scalar to, Scalar t) noexcept {
  const Scalar delta = wrapAngle(to - from);
  return wrapAngle(from + delta * t);
}

[[nodiscard]] inline bool approximately(Scalar a, Scalar b, Scalar tolerance = epsilon) noexcept {
  return std::fabs(a - b) <= tolerance;
}

[[nodiscard]] inline bool isFinite(Scalar value) noexcept { return std::isfinite(value); }

[[nodiscard]] inline Scalar safeDivide(Scalar numerator, Scalar denominator, Scalar fallback = Scalar{0}) noexcept {
  return std::fabs(denominator) <= epsilon ? fallback : numerator / denominator;
}

[[nodiscard]] constexpr Scalar smoothStep(Scalar edge0, Scalar edge1, Scalar value) noexcept {
  if (edge1 - edge0 <= epsilon) return value < edge0 ? Scalar{0} : Scalar{1};
  const Scalar t = clamp01((value - edge0) / (edge1 - edge0));
  return t * t * (Scalar{3} - Scalar{2} * t);
}

[[nodiscard]] inline Scalar moveTowards(Scalar current, Scalar target, Scalar maxDelta) noexcept {
  const Scalar difference = target - current;
  if (std::fabs(difference) <= maxDelta) return target;
  return current + sign(difference) * maxDelta;
}

[[nodiscard]] constexpr bool isPowerOfTwo(std::uint32_t value) noexcept {
  return value != 0u && (value & (value - 1u)) == 0u;
}

[[nodiscard]] constexpr std::uint32_t nextPowerOfTwo(std::uint32_t value) noexcept {
  if (value <= 1u) return 1u;
  --value;
  value |= value >> 1u;
  value |= value >> 2u;
  value |= value >> 4u;
  value |= value >> 8u;
  value |= value >> 16u;
  return value + 1u;
}

template <typename T>
[[nodiscard]] constexpr T minOf(T a, T b) noexcept {
  return a < b ? a : b;
}

template <typename T>
[[nodiscard]] constexpr T maxOf(T a, T b) noexcept {
  return a > b ? a : b;
}

}
