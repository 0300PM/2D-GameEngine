#pragma once

#include "b2d/math/scalar.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace b2d {

class Random {
 public:
  explicit Random(std::uint32_t seed = 0x9e3779b9u) noexcept;

  [[nodiscard]] std::uint32_t seed() const noexcept { return initialSeed_; }
  [[nodiscard]] std::uint32_t state() const noexcept { return state_; }
  void setState(std::uint32_t state) noexcept { state_ = state; }
  void reseed(std::uint32_t seed) noexcept;
  void reset() noexcept { state_ = initialSeed_; }

  [[nodiscard]] std::uint32_t nextUint() noexcept;
  [[nodiscard]] double next() noexcept;
  [[nodiscard]] Scalar nextFloat() noexcept { return static_cast<Scalar>(next()); }

  [[nodiscard]] double floatRange(double minimum, double maximum);
  [[nodiscard]] Scalar range(Scalar minimum, Scalar maximum) noexcept;
  [[nodiscard]] int intRange(int minimum, int maximum);
  [[nodiscard]] std::int64_t longRange(std::int64_t minimum, std::int64_t maximum);
  [[nodiscard]] bool chance(double probability = 0.5) noexcept;
  [[nodiscard]] int sign() noexcept;
  [[nodiscard]] std::size_t index(std::size_t size);
  [[nodiscard]] std::size_t weightedIndex(const double* weights, std::size_t count);

  [[nodiscard]] bool boolean() noexcept { return (nextUint() & 1u) == 1u; }

  template <typename T>
  [[nodiscard]] const T& pick(const std::vector<T>& values) {
    return values[index(values.size())];
  }

  template <typename T, std::size_t N>
  [[nodiscard]] const T& pick(const std::array<T, N>& values) {
    return values[index(N)];
  }

  template <typename T>
  void shuffle(std::vector<T>& values) noexcept {
    for (std::size_t position = values.size(); position > 1; --position) {
      const std::size_t swap = index(position);
      if (swap != position - 1) std::swap(values[position - 1], values[swap]);
    }
  }

  [[nodiscard]] Random fork(std::string_view salt) const noexcept;

  [[nodiscard]] std::vector<double> sample(std::size_t count);
  [[nodiscard]] Scalar gaussian(Scalar mean = Scalar{0}, Scalar deviation = Scalar{1});

  [[nodiscard]] std::string stateToken() const;

 private:
  std::uint32_t initialSeed_;
  std::uint32_t state_;
  bool hasSpare_ = false;
  Scalar spare_ = Scalar{0};
};

class Xoshiro128 {
 public:
  explicit Xoshiro128(std::uint32_t seed = 0x9e3779b9u) noexcept;
  [[nodiscard]] std::uint32_t nextUint() noexcept;
  [[nodiscard]] double next() noexcept;
  [[nodiscard]] Scalar range(Scalar minimum, Scalar maximum) noexcept;
  void reseed(std::uint32_t seed) noexcept;

 private:
  std::array<std::uint32_t, 4> state_{};
};

}
