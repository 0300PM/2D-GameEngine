#include "b2d/animation/easing.hpp"

#include <cmath>
#include <unordered_map>

namespace b2d::easing {

Scalar linear(Scalar t) noexcept { return t; }
Scalar quadIn(Scalar t) noexcept { return t * t; }
Scalar quadOut(Scalar t) noexcept { return t * (Scalar{2} - t); }
Scalar quadInOut(Scalar t) noexcept {
  if (t < Scalar{0.5f}) return Scalar{2} * t * t;
  const Scalar inverse = Scalar{-2} * t + Scalar{2};
  return Scalar{1} - inverse * inverse * Scalar{0.5f};
}
Scalar cubicIn(Scalar t) noexcept { return t * t * t; }
Scalar cubicOut(Scalar t) noexcept {
  const Scalar inverse = Scalar{1} - t;
  return Scalar{1} - inverse * inverse * inverse;
}
Scalar cubicInOut(Scalar t) noexcept {
  if (t < Scalar{0.5f}) return Scalar{4} * t * t * t;
  const Scalar inverse = Scalar{-2} * t + Scalar{2};
  return Scalar{1} - inverse * inverse * inverse * Scalar{0.5f};
}
Scalar quartIn(Scalar t) noexcept { return t * t * t * t; }
Scalar quartOut(Scalar t) noexcept {
  const Scalar inverse = Scalar{1} - t;
  return Scalar{1} - inverse * inverse * inverse * inverse;
}
Scalar quartInOut(Scalar t) noexcept {
  if (t < Scalar{0.5f}) return Scalar{8} * t * t * t * t;
  const Scalar inverse = Scalar{-2} * t + Scalar{2};
  return Scalar{1} - inverse * inverse * inverse * inverse * Scalar{0.5f};
}
Scalar quintIn(Scalar t) noexcept { return t * t * t * t * t; }
Scalar quintOut(Scalar t) noexcept {
  const Scalar inverse = Scalar{1} - t;
  return Scalar{1} - inverse * inverse * inverse * inverse * inverse;
}
Scalar quintInOut(Scalar t) noexcept {
  if (t < Scalar{0.5f}) return Scalar{16} * t * t * t * t * t;
  const Scalar inverse = Scalar{-2} * t + Scalar{2};
  return Scalar{1} - inverse * inverse * inverse * inverse * inverse * Scalar{0.5f};
}
Scalar sineIn(Scalar t) noexcept { return Scalar{1} - std::cos(t * halfPi); }
Scalar sineOut(Scalar t) noexcept { return std::sin(t * halfPi); }
Scalar sineInOut(Scalar t) noexcept { return -(std::cos(pi * t) - Scalar{1}) * Scalar{0.5f}; }
Scalar expoIn(Scalar t) noexcept { return t <= Scalar{0} ? Scalar{0} : std::pow(Scalar{2}, Scalar{10} * t - Scalar{10}); }
Scalar expoOut(Scalar t) noexcept { return t >= Scalar{1} ? Scalar{1} : Scalar{1} - std::pow(Scalar{2}, Scalar{-10} * t); }
Scalar expoInOut(Scalar t) noexcept {
  if (t <= Scalar{0}) return Scalar{0};
  if (t >= Scalar{1}) return Scalar{1};
  if (t < Scalar{0.5f}) return std::pow(Scalar{2}, Scalar{20} * t - Scalar{10}) * Scalar{0.5f};
  return (Scalar{2} - std::pow(Scalar{2}, Scalar{-20} * t + Scalar{10})) * Scalar{0.5f};
}
Scalar circIn(Scalar t) noexcept { return Scalar{1} - std::sqrt(Scalar{1} - t * t); }
Scalar circOut(Scalar t) noexcept { return std::sqrt(Scalar{1} - (t - Scalar{1}) * (t - Scalar{1})); }
Scalar circInOut(Scalar t) noexcept {
  if (t < Scalar{0.5f}) return (Scalar{1} - std::sqrt(Scalar{1} - Scalar{4} * t * t)) * Scalar{0.5f};
  return (std::sqrt(Scalar{1} - std::pow(Scalar{-2} * t + Scalar{2}, Scalar{2})) + Scalar{1}) * Scalar{0.5f};
}
Scalar backIn(Scalar t) noexcept {
  constexpr Scalar c1 = Scalar{1.70158f};
  constexpr Scalar c3 = c1 + Scalar{1};
  return c3 * t * t * t - c1 * t * t;
}
Scalar backOut(Scalar t) noexcept {
  constexpr Scalar c1 = Scalar{1.70158f};
  constexpr Scalar c3 = c1 + Scalar{1};
  const Scalar inverse = t - Scalar{1};
  return Scalar{1} + c3 * inverse * inverse * inverse + c1 * inverse * inverse;
}
Scalar backInOut(Scalar t) noexcept {
  constexpr Scalar c1 = Scalar{1.70158f};
  constexpr Scalar c2 = c1 * Scalar{1.525f};
  if (t < Scalar{0.5f}) {
    const Scalar doubled = Scalar{2} * t;
    return Scalar{0.5f} * (doubled * doubled * ((c2 + Scalar{1}) * doubled - c2));
  }
  const Scalar doubled = Scalar{2} * t - Scalar{2};
  return Scalar{0.5f} * (doubled * doubled * ((c2 + Scalar{1}) * doubled + c2) + Scalar{2});
}
Scalar elasticIn(Scalar t) noexcept {
  if (t <= Scalar{0}) return Scalar{0};
  if (t >= Scalar{1}) return Scalar{1};
  constexpr Scalar c4 = twoPi / Scalar{3};
  return -std::pow(Scalar{2}, Scalar{10} * t - Scalar{10}) * std::sin((t * Scalar{10} - Scalar{10.75f}) * c4);
}
Scalar elasticOut(Scalar t) noexcept {
  if (t <= Scalar{0}) return Scalar{0};
  if (t >= Scalar{1}) return Scalar{1};
  constexpr Scalar c4 = twoPi / Scalar{3};
  return std::pow(Scalar{2}, Scalar{-10} * t) * std::sin((t * Scalar{10} - Scalar{0.75f}) * c4) + Scalar{1};
}
Scalar elasticInOut(Scalar t) noexcept {
  if (t <= Scalar{0}) return Scalar{0};
  if (t >= Scalar{1}) return Scalar{1};
  constexpr Scalar c5 = twoPi / Scalar{4.5f};
  if (t < Scalar{0.5f}) {
    return -(std::pow(Scalar{2}, Scalar{20} * t - Scalar{10}) * std::sin((Scalar{20} * t - Scalar{11.125f}) * c5)) * Scalar{0.5f};
  }
  return std::pow(Scalar{2}, Scalar{-20} * t + Scalar{10}) * std::sin((Scalar{20} * t - Scalar{11.125f}) * c5) * Scalar{0.5f} + Scalar{1};
}
Scalar bounceOut(Scalar t) noexcept {
  constexpr Scalar n1 = Scalar{7.5625f};
  constexpr Scalar d1 = Scalar{2.75f};
  if (t < Scalar{1} / d1) return n1 * t * t;
  if (t < Scalar{2} / d1) {
    const Scalar shifted = t - Scalar{1.5f} / d1;
    return n1 * shifted * shifted + Scalar{0.75f};
  }
  if (t < Scalar{2.5f} / d1) {
    const Scalar shifted = t - Scalar{2.25f} / d1;
    return n1 * shifted * shifted + Scalar{0.9375f};
  }
  const Scalar shifted = t - Scalar{2.625f} / d1;
  return n1 * shifted * shifted + Scalar{0.984375f};
}
Scalar bounceIn(Scalar t) noexcept { return Scalar{1} - bounceOut(Scalar{1} - t); }
Scalar bounceInOut(Scalar t) noexcept {
  if (t < Scalar{0.5f}) return (Scalar{1} - bounceOut(Scalar{1} - Scalar{2} * t)) * Scalar{0.5f};
  return (Scalar{1} + bounceOut(Scalar{2} * t - Scalar{1})) * Scalar{0.5f};
}
Scalar stepStart(Scalar t) noexcept { return t <= Scalar{0} ? Scalar{0} : Scalar{1}; }
Scalar stepEnd(Scalar t) noexcept { return t >= Scalar{1} ? Scalar{1} : Scalar{0}; }

}

namespace b2d {

namespace {

const std::vector<std::string>& names() {
  static const std::vector<std::string> values = {
      "linear",      "quadIn",     "quadOut",    "quadInOut",  "cubicIn",     "cubicOut",   "cubicInOut",  "quartIn",
      "quartOut",    "quartInOut", "quintIn",    "quintOut",   "quintInOut",  "sineIn",     "sineOut",     "sineInOut",
      "expoIn",      "expoOut",    "expoInOut",  "circIn",     "circOut",     "circInOut",  "backIn",      "backOut",
      "backInOut",   "elasticIn",  "elasticOut", "elasticInOut", "bounceIn",  "bounceOut",  "bounceInOut", "stepStart",
      "stepEnd"};
  return values;
}

const std::unordered_map<std::string, EasingFunction>& table() {
  static const std::unordered_map<std::string, EasingFunction> values = {
      {"linear", easing::linear},
      {"quadIn", easing::quadIn},
      {"quadOut", easing::quadOut},
      {"quadInOut", easing::quadInOut},
      {"cubicIn", easing::cubicIn},
      {"cubicOut", easing::cubicOut},
      {"cubicInOut", easing::cubicInOut},
      {"quartIn", easing::quartIn},
      {"quartOut", easing::quartOut},
      {"quartInOut", easing::quartInOut},
      {"quintIn", easing::quintIn},
      {"quintOut", easing::quintOut},
      {"quintInOut", easing::quintInOut},
      {"sineIn", easing::sineIn},
      {"sineOut", easing::sineOut},
      {"sineInOut", easing::sineInOut},
      {"expoIn", easing::expoIn},
      {"expoOut", easing::expoOut},
      {"expoInOut", easing::expoInOut},
      {"circIn", easing::circIn},
      {"circOut", easing::circOut},
      {"circInOut", easing::circInOut},
      {"backIn", easing::backIn},
      {"backOut", easing::backOut},
      {"backInOut", easing::backInOut},
      {"elasticIn", easing::elasticIn},
      {"elasticOut", easing::elasticOut},
      {"elasticInOut", easing::elasticInOut},
      {"bounceIn", easing::bounceIn},
      {"bounceOut", easing::bounceOut},
      {"bounceInOut", easing::bounceInOut},
      {"stepStart", easing::stepStart},
      {"stepEnd", easing::stepEnd}};
  return values;
}

}

EasingFunction resolveEasing(const std::string& name) noexcept {
  const auto& values = table();
  const auto iterator = values.find(name);
  return iterator == values.end() ? easing::linear : iterator->second;
}

const std::vector<std::string>& easingNames() noexcept { return names(); }

}
