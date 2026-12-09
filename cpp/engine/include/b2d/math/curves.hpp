#pragma once

#include "b2d/math/scalar.hpp"
#include "b2d/math/vec2.hpp"

#include <array>
#include <cmath>
#include <cstddef>

namespace b2d {

[[nodiscard]] inline Scalar noise1d(std::uint32_t seed, Scalar x) noexcept {
  const auto hash = [seed](std::int32_t value) noexcept {
    std::uint32_t state = static_cast<std::uint32_t>(value) ^ (seed * 0x9e3779b9u);
    state ^= state >> 16u;
    state *= 0x7feb352du;
    state ^= state >> 15u;
    state *= 0x846ca68bu;
    state ^= state >> 16u;
    return static_cast<Scalar>(state) / static_cast<Scalar>(0xffffffffu) * Scalar{2} - Scalar{1};
  };
  const Scalar floorValue = std::floor(x);
  const auto integer = static_cast<std::int32_t>(floorValue);
  const Scalar t = smoothStep(Scalar{0}, Scalar{1}, x - floorValue);
  return lerp(hash(integer), hash(integer + 1), t);
}

[[nodiscard]] inline Scalar valueNoise2d(std::uint32_t seed, Scalar x, Scalar y) noexcept {
  const auto hash = [seed](std::int32_t cellX, std::int32_t cellY) noexcept {
    std::uint32_t state = static_cast<std::uint32_t>(cellX) * 0x8da6b343u ^ static_cast<std::uint32_t>(cellY) * 0xd8163841u ^
                          (seed * 0x9e3779b9u);
    state ^= state >> 16u;
    state *= 0x7feb352du;
    state ^= state >> 15u;
    state *= 0x846ca68bu;
    state ^= state >> 16u;
    return static_cast<Scalar>(state) / static_cast<Scalar>(0xffffffffu);
  };
  const Scalar floorX = std::floor(x);
  const Scalar floorY = std::floor(y);
  const auto cellX = static_cast<std::int32_t>(floorX);
  const auto cellY = static_cast<std::int32_t>(floorY);
  const Scalar tx = smoothStep(Scalar{0}, Scalar{1}, x - floorX);
  const Scalar ty = smoothStep(Scalar{0}, Scalar{1}, y - floorY);
  const Scalar top = lerp(hash(cellX, cellY), hash(cellX + 1, cellY), tx);
  const Scalar bottom = lerp(hash(cellX, cellY + 1), hash(cellX + 1, cellY + 1), tx);
  return lerp(top, bottom, ty);
}

[[nodiscard]] inline Scalar fractalNoise2d(std::uint32_t seed, Scalar x, Scalar y, int octaves = 4, Scalar persistence = Scalar{0.5f}) noexcept {
  Scalar amplitude = Scalar{1};
  Scalar frequency = Scalar{1};
  Scalar total = Scalar{0};
  Scalar normalization = Scalar{0};
  for (int octave = 0; octave < octaves; ++octave) {
    total += valueNoise2d(seed + static_cast<std::uint32_t>(octave) * 1013u, x * frequency, y * frequency) * amplitude;
    normalization += amplitude;
    amplitude *= persistence;
    frequency *= Scalar{2};
  }
  return normalization <= epsilon ? Scalar{0} : total / normalization;
}

struct Bezier {
  Vec2 p0{};
  Vec2 p1{};
  Vec2 p2{};
  Vec2 p3{};

  [[nodiscard]] Vec2 at(Scalar t) const noexcept {
    const Scalar inverse = Scalar{1} - t;
    const Scalar a = inverse * inverse * inverse;
    const Scalar b = Scalar{3} * inverse * inverse * t;
    const Scalar c = Scalar{3} * inverse * t * t;
    const Scalar d = t * t * t;
    return p0 * a + p1 * b + p2 * c + p3 * d;
  }

  [[nodiscard]] Vec2 tangent(Scalar t) const noexcept {
    const Scalar inverse = Scalar{1} - t;
    return (p1 - p0) * (Scalar{3} * inverse * inverse) + (p2 - p1) * (Scalar{6} * inverse * t) + (p3 - p2) * (Scalar{3} * t * t);
  }

  [[nodiscard]] std::array<Vec2, 16> flatten(int segments) const noexcept {
    std::array<Vec2, 16> points{};
    const int count = segments < 2 ? 2 : (segments > 16 ? 16 : segments);
    for (int index = 0; index < count; ++index) {
      points[static_cast<std::size_t>(index)] = at(static_cast<Scalar>(index) / static_cast<Scalar>(count - 1));
    }
    return points;
  }
};

struct Spring {
  Scalar position = Scalar{0};
  Scalar velocity = Scalar{0};
  Scalar stiffness = Scalar{180};
  Scalar damping = Scalar{18};

  void setTarget(Scalar target) noexcept { target_ = target; }
  [[nodiscard]] Scalar target() const noexcept { return target_; }

  void update(Scalar deltaTime) noexcept {
    const Scalar acceleration = (target_ - position) * stiffness - velocity * damping;
    velocity += acceleration * deltaTime;
    position += velocity * deltaTime;
  }

  void reset(Scalar value) noexcept {
    position = value;
    target_ = value;
    velocity = Scalar{0};
  }

 private:
  Scalar target_ = Scalar{0};
};

}
