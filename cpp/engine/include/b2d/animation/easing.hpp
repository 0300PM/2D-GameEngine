#pragma once

#include "b2d/math/scalar.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace b2d {

using EasingFunction = Scalar (*)(Scalar);

namespace easing {

[[nodiscard]] Scalar linear(Scalar t) noexcept;
[[nodiscard]] Scalar quadIn(Scalar t) noexcept;
[[nodiscard]] Scalar quadOut(Scalar t) noexcept;
[[nodiscard]] Scalar quadInOut(Scalar t) noexcept;
[[nodiscard]] Scalar cubicIn(Scalar t) noexcept;
[[nodiscard]] Scalar cubicOut(Scalar t) noexcept;
[[nodiscard]] Scalar cubicInOut(Scalar t) noexcept;
[[nodiscard]] Scalar quartIn(Scalar t) noexcept;
[[nodiscard]] Scalar quartOut(Scalar t) noexcept;
[[nodiscard]] Scalar quartInOut(Scalar t) noexcept;
[[nodiscard]] Scalar quintIn(Scalar t) noexcept;
[[nodiscard]] Scalar quintOut(Scalar t) noexcept;
[[nodiscard]] Scalar quintInOut(Scalar t) noexcept;
[[nodiscard]] Scalar sineIn(Scalar t) noexcept;
[[nodiscard]] Scalar sineOut(Scalar t) noexcept;
[[nodiscard]] Scalar sineInOut(Scalar t) noexcept;
[[nodiscard]] Scalar expoIn(Scalar t) noexcept;
[[nodiscard]] Scalar expoOut(Scalar t) noexcept;
[[nodiscard]] Scalar expoInOut(Scalar t) noexcept;
[[nodiscard]] Scalar circIn(Scalar t) noexcept;
[[nodiscard]] Scalar circOut(Scalar t) noexcept;
[[nodiscard]] Scalar circInOut(Scalar t) noexcept;
[[nodiscard]] Scalar backIn(Scalar t) noexcept;
[[nodiscard]] Scalar backOut(Scalar t) noexcept;
[[nodiscard]] Scalar backInOut(Scalar t) noexcept;
[[nodiscard]] Scalar elasticIn(Scalar t) noexcept;
[[nodiscard]] Scalar elasticOut(Scalar t) noexcept;
[[nodiscard]] Scalar elasticInOut(Scalar t) noexcept;
[[nodiscard]] Scalar bounceIn(Scalar t) noexcept;
[[nodiscard]] Scalar bounceOut(Scalar t) noexcept;
[[nodiscard]] Scalar bounceInOut(Scalar t) noexcept;
[[nodiscard]] Scalar stepStart(Scalar t) noexcept;
[[nodiscard]] Scalar stepEnd(Scalar t) noexcept;

}

[[nodiscard]] EasingFunction resolveEasing(const std::string& name) noexcept;
[[nodiscard]] const std::vector<std::string>& easingNames() noexcept;

struct EasingCurve {
  EasingFunction function = easing::linear;
  std::function<Scalar(Scalar)> custom{};

  [[nodiscard]] Scalar operator()(Scalar t) const {
    const Scalar clamped = clamp01(t);
    if (custom) return custom(clamped);
    return function(clamped);
  }
};

}
