#include "b2d/core/random.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace b2d {

Random::Random(std::uint32_t seed) noexcept : initialSeed_(seed == 0u ? 1u : seed), state_(initialSeed_) {}

void Random::reseed(std::uint32_t seed) noexcept {
  initialSeed_ = seed == 0u ? 1u : seed;
  state_ = initialSeed_;
  hasSpare_ = false;
}

std::uint32_t Random::nextUint() noexcept {
  state_ = state_ + 0x6d2b79f5u;
  std::uint32_t value = state_;
  value = (value ^ (value >> 15u)) * (value | 1u);
  value ^= value + (value ^ (value >> 7u)) * (value | 61u);
  return value ^ (value >> 14u);
}

double Random::next() noexcept { return static_cast<double>(nextUint()) / 4294967296.0; }

double Random::floatRange(double minimum, double maximum) {
  if (maximum < minimum) throw std::invalid_argument("Random::floatRange: maximum must be >= minimum");
  return minimum + next() * (maximum - minimum);
}

Scalar Random::range(Scalar minimum, Scalar maximum) noexcept {
  if (maximum <= minimum) return minimum;
  return minimum + nextFloat() * (maximum - minimum);
}

int Random::intRange(int minimum, int maximum) {
  if (maximum < minimum) throw std::invalid_argument("Random::intRange: maximum must be >= minimum");
  const auto span = static_cast<std::uint32_t>(maximum - minimum) + 1u;
  return minimum + static_cast<int>(nextUint() % span);
}

std::int64_t Random::longRange(std::int64_t minimum, std::int64_t maximum) {
  if (maximum < minimum) throw std::invalid_argument("Random::longRange: maximum must be >= minimum");
  const auto span = static_cast<std::uint64_t>(maximum - minimum) + 1u;
  return minimum + static_cast<std::int64_t>(static_cast<std::uint64_t>(next() * static_cast<double>(span)));
}

bool Random::chance(double probability) noexcept { return next() < probability; }

int Random::sign() noexcept { return (nextUint() & 1u) == 1u ? 1 : -1; }

std::size_t Random::index(std::size_t size) {
  if (size == 0u) throw std::invalid_argument("Random::index: empty collection");
  const auto value = static_cast<std::size_t>(next() * static_cast<double>(size));
  return value < size ? value : size - 1u;
}

std::size_t Random::weightedIndex(const double* weights, std::size_t count) {
  if (weights == nullptr || count == 0u) throw std::invalid_argument("Random::weightedIndex: empty weights");
  double total = 0.0;
  for (std::size_t index = 0; index < count; ++index) total += weights[index] > 0.0 ? weights[index] : 0.0;
  if (total <= 0.0) return 0u;
  double roll = next() * total;
  for (std::size_t position = 0; position < count; ++position) {
    roll -= weights[position] > 0.0 ? weights[position] : 0.0;
    if (roll <= 0.0) return position;
  }
  return count - 1u;
}

Random Random::fork(std::string_view salt) const noexcept {
  std::uint32_t hash = 2166136261u;
  for (const char character : salt) {
    hash ^= static_cast<std::uint8_t>(character);
    hash *= 16777619u;
  }
  return Random(state_ ^ hash);
}

std::vector<double> Random::sample(std::size_t count) {
  std::vector<double> out(count);
  for (auto& value : out) value = next();
  return out;
}

Scalar Random::gaussian(Scalar mean, Scalar deviation) {
  if (hasSpare_) {
    hasSpare_ = false;
    return mean + deviation * spare_;
  }
  const Scalar first = range(epsilon, Scalar{1});
  const Scalar second = range(Scalar{0}, twoPi);
  const Scalar magnitude = std::sqrt(Scalar{-2} * std::log(first));
  spare_ = magnitude * std::sin(second);
  hasSpare_ = true;
  return mean + deviation * magnitude * std::cos(second);
}

std::string Random::stateToken() const {
  static constexpr char digits[] = "0123456789abcdef";
  std::uint32_t value = state_;
  std::string out(8, '0');
  for (int position = 7; position >= 0; --position) {
    out[static_cast<std::size_t>(position)] = digits[value & 0xfu];
    value >>= 4u;
  }
  return out;
}

Xoshiro128::Xoshiro128(std::uint32_t seed) noexcept { reseed(seed); }

void Xoshiro128::reseed(std::uint32_t seed) noexcept {
  std::uint32_t value = seed == 0u ? 1u : seed;
  for (auto& slot : state_) {
    value ^= value << 13u;
    value ^= value >> 17u;
    value ^= value << 5u;
    slot = value;
  }
}

std::uint32_t Xoshiro128::nextUint() noexcept {
  const std::uint32_t result = state_[0] + state_[3];
  const std::uint32_t shifted = state_[1] << 9u;
  state_[2] ^= state_[0];
  state_[3] ^= state_[1];
  state_[1] ^= state_[2];
  state_[0] ^= state_[3];
  state_[2] ^= shifted;
  state_[3] = (state_[3] << 11u) | (state_[3] >> 21u);
  return result;
}

double Xoshiro128::next() noexcept { return static_cast<double>(nextUint()) / 4294967296.0; }

Scalar Xoshiro128::range(Scalar minimum, Scalar maximum) noexcept {
  return maximum <= minimum ? minimum : minimum + static_cast<Scalar>(next()) * (maximum - minimum);
}

}
