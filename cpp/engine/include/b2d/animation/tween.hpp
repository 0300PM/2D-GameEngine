#pragma once

#include "b2d/animation/easing.hpp"
#include "b2d/math/color.hpp"
#include "b2d/math/transform.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace b2d {

enum class TweenTargetProperty : std::uint8_t {
  PositionX = 0,
  PositionY = 1,
  Position = 2,
  Rotation = 3,
  ScaleX = 4,
  ScaleY = 5,
  Scale = 6,
  Alpha = 7,
  Tint = 8,
  Depth = 9,
  Custom = 10
};

struct TweenValue {
  Scalar from = Scalar{0};
  Scalar to = Scalar{0};
};

struct TweenOptions {
  double duration = 0.5;
  double delay = 0.0;
  EasingFunction easing = easing::quadOut;
  std::string easingName = "quadOut";
  int repeat = 0;
  bool yoyo = false;
  bool useFrames = false;
  bool relative = false;
  std::function<void()> onStart;
  std::function<void()> onUpdate;
  std::function<void()> onComplete;
  std::function<void()> onRepeat;
  std::string tag;
};

class Tween {
 public:
  Tween() = default;

  Tween(std::function<Scalar()> getter, std::function<void(Scalar)> setter, Scalar target, TweenOptions options);

  [[nodiscard]] bool active() const noexcept { return state_ == State::Playing || state_ == State::Delayed || state_ == State::Paused; }
  [[nodiscard]] bool finished() const noexcept { return state_ == State::Completed; }
  [[nodiscard]] bool paused() const noexcept { return state_ == State::Paused; }
  [[nodiscard]] Scalar progress() const noexcept { return progress_; }
  [[nodiscard]] double elapsed() const noexcept { return elapsed_; }
  [[nodiscard]] std::uint32_t revision() const noexcept { return revision_; }
  [[nodiscard]] const std::string& tag() const noexcept { return options_.tag; }
  [[nodiscard]] const TweenOptions& options() const noexcept { return options_; }

  void start();
  void stop();
  void pause();
  void resume();
  void restart();
  void setTimeScale(double scale) noexcept { timeScale_ = scale; }
  [[nodiscard]] double timeScale() const noexcept { return timeScale_; }
  void seek(Scalar progress);
  void setTarget(Scalar target) noexcept { target_ = target; }

  void update(double deltaTime);

  [[nodiscard]] Scalar value() const noexcept { return value_; }
  [[nodiscard]] Scalar target() const noexcept { return target_; }

 private:
  enum class State : std::uint8_t { Idle = 0, Delayed = 1, Playing = 2, Paused = 3, Completed = 4 };

  void apply(Scalar progress);
  void complete();
  void stopImpl();

  friend class TweenManager;

  std::function<Scalar()> getter_;
  std::function<void(Scalar)> setter_;
  Scalar startValue_ = Scalar{0};
  Scalar value_ = Scalar{0};
  Scalar target_ = Scalar{0};
  Scalar progress_ = Scalar{0};
  double elapsed_ = 0.0;
  double timeScale_ = 1.0;
  int repeatCount_ = 0;
  bool reversed_ = false;
  State state_ = State::Idle;
  State pausedFrom_ = State::Playing;
  bool relativeApplied_ = false;
  TweenOptions options_{};
  std::uint32_t revision_ = 0;
};

class TweenManager {
 public:
  TweenManager() = default;

  [[nodiscard]] std::uint32_t to(std::function<Scalar()> getter, std::function<void(Scalar)> setter, Scalar target,
                                TweenOptions options = {});
  [[nodiscard]] std::uint32_t from(std::function<Scalar()> getter, std::function<void(Scalar)> setter, Scalar fromValue,
                                   TweenOptions options = {});
  [[nodiscard]] std::uint32_t delay(double seconds, std::function<void()> callback);
  [[nodiscard]] std::uint32_t sequence(std::vector<std::pair<double, std::function<void()>>> steps, bool loop = false);
  [[nodiscard]] std::uint32_t shake(Scalar amplitude, double duration, std::function<void(Scalar)> apply);

  void update(double deltaTime);

  [[nodiscard]] bool cancel(std::uint32_t id);
  void cancelTag(const std::string& tag);
  void stopAll();
  void pauseAll();
  void resumeAll();
  void setTimeScale(double scale) noexcept { timeScale_ = scale; }
  [[nodiscard]] double timeScale() const noexcept { return timeScale_; }

  [[nodiscard]] std::size_t activeCount() const noexcept;
  [[nodiscard]] std::size_t totalCount() const noexcept { return tweens_.size(); }
  [[nodiscard]] bool isActive(std::uint32_t id) const;
  [[nodiscard]] Scalar progress(std::uint32_t id) const;
  [[nodiscard]] Tween* get(std::uint32_t id) noexcept;
  [[nodiscard]] const Tween* get(std::uint32_t id) const noexcept;
  void compact();

 private:
  struct SequenceState {
    std::uint32_t id = 0;
    std::vector<std::pair<double, std::function<void()>>> steps;
    std::size_t cursor = 0;
    double elapsed = 0.0;
    bool loop = false;
    bool active = true;
  };

  std::vector<Tween> tweens_;
  std::vector<std::uint32_t> ids_;
  std::vector<SequenceState> sequences_;
  std::uint32_t nextId_ = 1;
  double timeScale_ = 1.0;
};

}
