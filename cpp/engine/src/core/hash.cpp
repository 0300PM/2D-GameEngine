#include "b2d/core/hash.hpp"

namespace b2d {

std::string hashHex(FnvHash value) {
  static constexpr char digits[] = "0123456789abcdef";
  std::string out(16, '0');
  for (int index = 15; index >= 0; --index) {
    out[static_cast<std::size_t>(index)] = digits[value & 0xfull];
    value >>= 4u;
  }
  return out;
}

std::string hashHex32(std::uint32_t value) {
  static constexpr char digits[] = "0123456789abcdef";
  std::string out(8, '0');
  for (int index = 7; index >= 0; --index) {
    out[static_cast<std::size_t>(index)] = digits[value & 0xfu];
    value >>= 4u;
  }
  return out;
}

}
