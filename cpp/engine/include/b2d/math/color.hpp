#pragma once

#include "b2d/math/vec.hpp"

#include <cmath>
#include <cstddef>

namespace b2d {

struct Color {
  Scalar r = Scalar{0};
  Scalar g = Scalar{0};
  Scalar b = Scalar{0};
  Scalar a = Scalar{1};

  constexpr Color() noexcept = default;
  constexpr Color(Scalar red, Scalar green, Scalar blue, Scalar alpha = Scalar{1}) noexcept
      : r(red), g(green), b(blue), a(alpha) {}

  [[nodiscard]] static constexpr Color rgb(std::uint32_t hex) noexcept {
    return Color{static_cast<Scalar>((hex >> 16u) & 0xffu) / Scalar{255},
                 static_cast<Scalar>((hex >> 8u) & 0xffu) / Scalar{255},
                 static_cast<Scalar>(hex & 0xffu) / Scalar{255},
                 Scalar{1}};
  }

  [[nodiscard]] static constexpr Color rgba(std::uint32_t hex, Scalar alpha) noexcept {
    Color color = Color::rgb(hex);
    color.a = alpha;
    return color;
  }

  [[nodiscard]] static constexpr Color fromBytes(std::uint8_t red, std::uint8_t green, std::uint8_t blue, std::uint8_t alpha = 255) noexcept {
    return Color{static_cast<Scalar>(red) / Scalar{255}, static_cast<Scalar>(green) / Scalar{255},
                 static_cast<Scalar>(blue) / Scalar{255}, static_cast<Scalar>(alpha) / Scalar{255}};
  }

  [[nodiscard]] static constexpr Color white() noexcept { return Color{Scalar{1}, Scalar{1}, Scalar{1}, Scalar{1}}; }
  [[nodiscard]] static constexpr Color black() noexcept { return Color{Scalar{0}, Scalar{0}, Scalar{0}, Scalar{1}}; }
  [[nodiscard]] static constexpr Color transparent() noexcept { return Color{Scalar{0}, Scalar{0}, Scalar{0}, Scalar{0}}; }
  [[nodiscard]] static constexpr Color red() noexcept { return Color{Scalar{1}, Scalar{0}, Scalar{0}, Scalar{1}}; }
  [[nodiscard]] static constexpr Color green() noexcept { return Color{Scalar{0}, Scalar{1}, Scalar{0}, Scalar{1}}; }
  [[nodiscard]] static constexpr Color blue() noexcept { return Color{Scalar{0}, Scalar{0}, Scalar{1}, Scalar{1}}; }
  [[nodiscard]] static constexpr Color yellow() noexcept { return Color{Scalar{1}, Scalar{1}, Scalar{0}, Scalar{1}}; }
  [[nodiscard]] static constexpr Color cyan() noexcept { return Color{Scalar{0}, Scalar{1}, Scalar{1}, Scalar{1}}; }
  [[nodiscard]] static constexpr Color magenta() noexcept { return Color{Scalar{1}, Scalar{0}, Scalar{1}, Scalar{1}}; }
  [[nodiscard]] static constexpr Color gray() noexcept { return Color{Scalar{0.5f}, Scalar{0.5f}, Scalar{0.5f}, Scalar{1}}; }

  [[nodiscard]] static Color fromHsl(Scalar hue, Scalar saturation, Scalar lightness, Scalar alpha = Scalar{1}) noexcept {
    const Scalar h = wrap(hue, Scalar{0}, Scalar{1}) * Scalar{6};
    const Scalar c = (Scalar{1} - std::fabs(Scalar{2} * lightness - Scalar{1})) * saturation;
    const Scalar x = c * (Scalar{1} - std::fabs(std::fmod(h, Scalar{2}) - Scalar{1}));
    const Scalar m = lightness - c * Scalar{0.5f};
    Scalar red = Scalar{0};
    Scalar green = Scalar{0};
    Scalar blue = Scalar{0};
    const int sector = static_cast<int>(h) % 6;
    switch (sector) {
      case 0: red = c; green = x; break;
      case 1: red = x; green = c; break;
      case 2: green = c; blue = x; break;
      case 3: green = x; blue = c; break;
      case 4: red = x; blue = c; break;
      default: red = c; blue = x; break;
    }
    return Color{red + m, green + m, blue + m, alpha};
  }

  [[nodiscard]] static constexpr Color fromHexString(const char* text) noexcept {
    if (text == nullptr) return Color::white();
    std::uint32_t value = 0;
    std::size_t digits = 0;
    if (text[0] == '#') ++text;
    for (std::size_t index = 0; text[index] != '\0'; ++index) {
      const char character = text[index];
      std::uint32_t digit = 0;
      if (character >= '0' && character <= '9') digit = static_cast<std::uint32_t>(character - '0');
      else if (character >= 'a' && character <= 'f') digit = static_cast<std::uint32_t>(character - 'a' + 10);
      else if (character >= 'A' && character <= 'F') digit = static_cast<std::uint32_t>(character - 'A' + 10);
      else break;
      value = value * 16u + digit;
      ++digits;
      if (digits == 8) break;
    }
    if (digits == 3) {
      const std::uint32_t red = (value >> 8u) & 0xfu;
      const std::uint32_t green = (value >> 4u) & 0xfu;
      const std::uint32_t blue = value & 0xfu;
      return Color::rgb((red * 17u) << 16u | (green * 17u) << 8u | (blue * 17u));
    }
    if (digits == 6) return Color::rgb(value);
    if (digits == 8) return Color::rgba(value >> 8u, static_cast<Scalar>(value & 0xffu) / Scalar{255});
    return Color::white();
  }

  [[nodiscard]] static constexpr std::uint32_t packRgba(const Color& color) noexcept {
    const auto toByte = [](Scalar value) {
      const Scalar scaled = clamp01(value) * Scalar{255} + Scalar{0.5f};
      return static_cast<std::uint32_t>(scaled);
    };
    return (toByte(color.r) << 24u) | (toByte(color.g) << 16u) | (toByte(color.b) << 8u) | toByte(color.a);
  }

  [[nodiscard]] static constexpr Color unpackRgba(std::uint32_t packed) noexcept {
    return Color::fromBytes(static_cast<std::uint8_t>((packed >> 24u) & 0xffu), static_cast<std::uint8_t>((packed >> 16u) & 0xffu),
                            static_cast<std::uint8_t>((packed >> 8u) & 0xffu), static_cast<std::uint8_t>(packed & 0xffu));
  }

  [[nodiscard]] constexpr std::uint32_t toHex() const noexcept { return (packRgba(*this) >> 8u) & 0xffffffu; }

  [[nodiscard]] constexpr Color operator*(Scalar factor) const noexcept { return Color{r * factor, g * factor, b * factor, a * factor}; }

  [[nodiscard]] constexpr Color withAlpha(Scalar alpha) const noexcept { return Color{r, g, b, alpha}; }
  [[nodiscard]] constexpr Color opaque() const noexcept { return Color{r, g, b, Scalar{1}}; }

  [[nodiscard]] constexpr Color lerped(const Color& other, Scalar t) const noexcept {
    return Color{lerp(r, other.r, t), lerp(g, other.g, t), lerp(b, other.b, t), lerp(a, other.a, t)};
  }

  [[nodiscard]] constexpr Color multiplied(const Color& other) const noexcept {
    return Color{r * other.r, g * other.g, b * other.b, a * other.a};
  }

  [[nodiscard]] constexpr Scalar luminance() const noexcept { return r * Scalar{0.2126f} + g * Scalar{0.7152f} + b * Scalar{0.0722f}; }

  [[nodiscard]] constexpr bool isVisible() const noexcept { return a > epsilon; }
};

[[nodiscard]] inline Color lerp(const Color& a, const Color& b, Scalar t) noexcept { return a.lerped(b, t); }

struct Gradient {
  Color start = Color::white();
  Color end = Color::black();

  [[nodiscard]] constexpr Color sample(Scalar t) const noexcept { return start.lerped(end, clamp01(t)); }
};

struct Tint {
  Color color = Color::white();
  Scalar amount = Scalar{0};

  [[nodiscard]] constexpr Color apply(const Color& source) const noexcept {
    return source.lerped(source.multiplied(color), clamp01(amount));
  }
};

}
