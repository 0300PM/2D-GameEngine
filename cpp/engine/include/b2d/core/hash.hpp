#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>

namespace b2d {

using FnvHash = std::uint64_t;
inline constexpr FnvHash fnvOffsetBasis = 0xcbf29ce484222325ull;
inline constexpr FnvHash fnvPrime = 0x100000001b3ull;

[[nodiscard]] constexpr FnvHash hashString(std::string_view text, FnvHash seed = fnvOffsetBasis) noexcept {
  FnvHash hash = seed;
  for (const char character : text) {
    hash ^= static_cast<unsigned char>(character);
    hash *= fnvPrime;
  }
  return hash;
}

[[nodiscard]] constexpr std::uint32_t hashString32(std::string_view text) noexcept {
  std::uint32_t hash = 0x811c9dc5u;
  for (const char character : text) {
    hash ^= static_cast<unsigned char>(character);
    hash *= 0x01000193u;
  }
  return hash;
}

[[nodiscard]] constexpr FnvHash hashBytes(const void* data, std::size_t size, FnvHash seed = fnvOffsetBasis) noexcept {
  const auto* bytes = static_cast<const unsigned char*>(data);
  FnvHash hash = seed;
  for (std::size_t index = 0; index < size; ++index) {
    hash ^= bytes[index];
    hash *= fnvPrime;
  }
  return hash;
}

[[nodiscard]] std::string hashHex(FnvHash value);
[[nodiscard]] std::string hashHex32(std::uint32_t value);

struct HashedName {
  FnvHash hash = 0;
  std::string text;

  HashedName() = default;
  HashedName(const char* value) : hash(hashString(value)), text(value) {}
  explicit HashedName(std::string value) : hash(hashString(value)), text(std::move(value)) {}

  [[nodiscard]] bool operator==(const HashedName& other) const noexcept { return hash == other.hash && text == other.text; }
  [[nodiscard]] operator std::string_view() const noexcept { return text; }
};

struct HashedNameEqual {
  using is_transparent = void;

  [[nodiscard]] bool operator()(const HashedName& left, const HashedName& right) const noexcept { return left.hash == right.hash && left.text == right.text; }
  [[nodiscard]] bool operator()(const HashedName& left, std::string_view right) const noexcept { return left.text == right; }
  [[nodiscard]] bool operator()(std::string_view left, const HashedName& right) const noexcept { return left == right.text; }
};

struct HashedNameHash {
  using is_transparent = void;

  [[nodiscard]] std::size_t operator()(const HashedName& value) const noexcept { return static_cast<std::size_t>(value.hash); }
  [[nodiscard]] std::size_t operator()(std::string_view value) const noexcept { return static_cast<std::size_t>(hashString(value)); }
};

template <typename T>
using NameMap = std::unordered_map<HashedName, T, HashedNameHash, HashedNameEqual>;

}
