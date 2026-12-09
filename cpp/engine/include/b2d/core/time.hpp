#pragma once

#include "b2d/math/scalar.hpp"

#include <cstdint>

namespace b2d {

struct TimeState {
  double elapsed = 0.0;
  double realElapsed = 0.0;
  double deltaTime = 0.0;
  double realDeltaTime = 0.0;
  double rawDeltaTime = 0.0;
  double timeScale = 1.0;
  double fixedDelta = 0.0;
  double fixedAlpha = 0.0;
  std::uint32_t frame = 0;
  std::uint32_t pendingFixedSteps = 0;
  bool paused = false;
  bool clamped = false;
};

class Time {
 public:
  explicit Time(double maxDeltaTime = 0.1) noexcept;

  void update(double rawDeltaMs) noexcept;
  void advance(double rawDeltaSeconds) noexcept;

  void setTimeScale(double value) noexcept;
  [[nodiscard]] double timeScale() const noexcept { return timeScale_; }

  void setMaxDeltaTime(double value) noexcept;
  [[nodiscard]] double maxDeltaTime() const noexcept { return maxDeltaTime_; }

  void setFixedStep(double hz, std::uint32_t maxSteps = 5) noexcept;
  void disableFixedStep() noexcept;

  [[nodiscard]] std::uint32_t pendingFixedSteps() const noexcept;
  [[nodiscard]] bool consumeFixedStep() noexcept;
  [[nodiscard]] double fixedAlpha() const noexcept;

  void pause() noexcept;
  void resume() noexcept;
  [[nodiscard]] bool paused() const noexcept { return paused_; }
  void togglePause() noexcept;

  void reset() noexcept;

  [[nodiscard]] double elapsed() const noexcept { return elapsed_; }
  [[nodiscard]] double realElapsed() const noexcept { return realElapsed_; }
  [[nodiscard]] double deltaTime() const noexcept { return deltaTime_; }
  [[nodiscard]] double realDeltaTime() const noexcept { return realDeltaTime_; }
  [[nodiscard]] double rawDeltaTime() const noexcept { return rawDeltaTime_; }
  [[nodiscard]] double fixedDelta() const noexcept { return fixedDelta_; }
  [[nodiscard]] std::uint32_t frame() const noexcept { return frame_; }
  [[nodiscard]] bool clamped() const noexcept { return rawDeltaTime_ > maxDeltaTime_; }

  [[nodiscard]] double smoothDeltaTime() const noexcept;
  [[nodiscard]] double averageFps() const noexcept;
  [[nodiscard]] double instantaneousFps() const noexcept;

  [[nodiscard]] TimeState snapshot() const noexcept;

  [[nodiscard]] static double nowSeconds() noexcept;

 private:
  double elapsed_ = 0.0;
  double realElapsed_ = 0.0;
  double deltaTime_ = 0.0;
  double realDeltaTime_ = 0.0;
  double rawDeltaTime_ = 0.0;
  double timeScale_ = 1.0;
  double maxDeltaTime_ = 0.1;
  double fixedDelta_ = 0.0;
  double accumulator_ = 0.0;
  std::uint32_t maxFixedSteps_ = 5;
  std::uint32_t frame_ = 0;
  bool paused_ = false;
  double deltaHistory_[8]{};
  std::uint32_t historyIndex_ = 0;
  std::uint32_t historyCount_ = 0;
  double smoothed_ = 0.0;
};

}
