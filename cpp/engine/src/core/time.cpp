#include "b2d/core/time.hpp"

#include <chrono>

namespace b2d {

Time::Time(double maxDeltaTime) noexcept : maxDeltaTime_(maxDeltaTime > 0.001 ? maxDeltaTime : 0.001) {}

void Time::update(double rawDeltaMs) noexcept {
  advance(std::isfinite(rawDeltaMs) && rawDeltaMs > 0.0 ? rawDeltaMs / 1000.0 : 0.0);
}

void Time::advance(double rawDeltaSeconds) noexcept {
  const double raw = std::isfinite(rawDeltaSeconds) && rawDeltaSeconds > 0.0 ? rawDeltaSeconds : 0.0;
  rawDeltaTime_ = raw;
  ++frame_;
  if (paused_) {
    deltaTime_ = 0.0;
    realDeltaTime_ = 0.0;
    return;
  }
  realDeltaTime_ = raw < maxDeltaTime_ ? raw : maxDeltaTime_;
  deltaTime_ = realDeltaTime_ * timeScale_;
  elapsed_ += deltaTime_;
  realElapsed_ += realDeltaTime_;
  deltaHistory_[historyIndex_] = realDeltaTime_;
  historyIndex_ = (historyIndex_ + 1u) % 8u;
  if (historyCount_ < 8u) ++historyCount_;
  smoothed_ = smoothed_ <= 0.0 ? realDeltaTime_ : smoothed_ + (realDeltaTime_ - smoothed_) * 0.15;
  if (fixedDelta_ > 0.0) {
    const double limit = fixedDelta_ * static_cast<double>(maxFixedSteps_);
    accumulator_ += deltaTime_;
    if (accumulator_ > limit) accumulator_ = limit;
  }
}

void Time::setTimeScale(double value) noexcept {
  timeScale_ = std::isfinite(value) ? (value < 0.0 ? 0.0 : value) : 1.0;
}

void Time::setMaxDeltaTime(double value) noexcept { maxDeltaTime_ = value > 0.001 ? value : 0.001; }

void Time::setFixedStep(double hz, std::uint32_t maxSteps) noexcept {
  if (!(hz > 0.0) || !std::isfinite(hz)) {
    disableFixedStep();
    return;
  }
  fixedDelta_ = 1.0 / hz;
  maxFixedSteps_ = maxSteps < 1u ? 1u : maxSteps;
}

void Time::disableFixedStep() noexcept {
  fixedDelta_ = 0.0;
  accumulator_ = 0.0;
}

std::uint32_t Time::pendingFixedSteps() const noexcept {
  if (fixedDelta_ <= 0.0) return 0u;
  const auto steps = static_cast<std::uint32_t>(accumulator_ / fixedDelta_);
  return steps > maxFixedSteps_ ? maxFixedSteps_ : steps;
}

bool Time::consumeFixedStep() noexcept {
  if (fixedDelta_ <= 0.0 || accumulator_ < fixedDelta_) return false;
  accumulator_ -= fixedDelta_;
  return true;
}

double Time::fixedAlpha() const noexcept { return fixedDelta_ > 0.0 ? accumulator_ / fixedDelta_ : 0.0; }

void Time::pause() noexcept {
  paused_ = true;
  deltaTime_ = 0.0;
  realDeltaTime_ = 0.0;
}

void Time::resume() noexcept {
  paused_ = false;
  accumulator_ = 0.0;
}

void Time::togglePause() noexcept {
  if (paused_) {
    resume();
  } else {
    pause();
  }
}

void Time::reset() noexcept {
  elapsed_ = 0.0;
  realElapsed_ = 0.0;
  deltaTime_ = 0.0;
  realDeltaTime_ = 0.0;
  rawDeltaTime_ = 0.0;
  frame_ = 0;
  paused_ = false;
  accumulator_ = 0.0;
  smoothed_ = 0.0;
  historyCount_ = 0;
  historyIndex_ = 0;
}

double Time::smoothDeltaTime() const noexcept { return smoothed_ > 0.0 ? smoothed_ : realDeltaTime_; }

double Time::averageFps() const noexcept {
  if (historyCount_ == 0u) return 0.0;
  double total = 0.0;
  for (std::uint32_t index = 0; index < historyCount_; ++index) total += deltaHistory_[index];
  return total <= 0.0 ? 0.0 : static_cast<double>(historyCount_) / total;
}

double Time::instantaneousFps() const noexcept { return realDeltaTime_ <= 0.0 ? 0.0 : 1.0 / realDeltaTime_; }

TimeState Time::snapshot() const noexcept {
  TimeState state;
  state.elapsed = elapsed_;
  state.realElapsed = realElapsed_;
  state.deltaTime = deltaTime_;
  state.realDeltaTime = realDeltaTime_;
  state.rawDeltaTime = rawDeltaTime_;
  state.timeScale = timeScale_;
  state.fixedDelta = fixedDelta_;
  state.fixedAlpha = fixedAlpha();
  state.frame = frame_;
  state.pendingFixedSteps = pendingFixedSteps();
  state.paused = paused_;
  state.clamped = clamped();
  return state;
}

double Time::nowSeconds() noexcept {
  using Clock = std::chrono::steady_clock;
  static const auto origin = Clock::now();
  const auto now = Clock::now();
  return std::chrono::duration<double>(now - origin).count();
}

}
