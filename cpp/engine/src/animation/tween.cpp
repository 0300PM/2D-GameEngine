#include "b2d/animation/tween.hpp"

#include <algorithm>
#include <cmath>
#include <exception>

namespace b2d {

namespace {

void safeCall(const std::function<void()>& callback) {
  if (!callback) return;
  try {
    callback();
  } catch (...) {
  }
}

}

Tween::Tween(std::function<Scalar()> getter, std::function<void(Scalar)> setter, Scalar target, TweenOptions options)
    : getter_(std::move(getter)), setter_(std::move(setter)), target_(target), options_(std::move(options)) {
  if (options_.duration < 0.0) options_.duration = 0.0;
  if (options_.delay < 0.0) options_.delay = 0.0;
  if (options_.easing == nullptr) options_.easing = resolveEasing(options_.easingName);
}

void Tween::start() {
  if (!getter_ || !setter_) {
    state_ = State::Completed;
    return;
  }
  startValue_ = getter_();
  value_ = startValue_;
  if (options_.relative && !relativeApplied_) {
    target_ = startValue_ + target_;
    relativeApplied_ = true;
  }
  progress_ = Scalar{0};
  elapsed_ = 0.0;
  repeatCount_ = 0;
  reversed_ = false;
  state_ = options_.delay > 0.0 ? State::Delayed : State::Playing;
  ++revision_;
  safeCall(options_.onStart);
  if (state_ == State::Playing && options_.duration <= 0.0) complete();
}

void Tween::stopImpl() {
  if (state_ == State::Completed) return;
  state_ = State::Completed;
  ++revision_;
}

void Tween::stop() { stopImpl(); }

void Tween::pause() {
  if (state_ != State::Playing && state_ != State::Delayed) return;
  pausedFrom_ = state_;
  state_ = State::Paused;
  ++revision_;
}

void Tween::resume() {
  if (state_ != State::Paused) return;
  state_ = pausedFrom_;
  ++revision_;
}

void Tween::restart() {
  state_ = State::Idle;
  start();
}

void Tween::seek(Scalar progress) {
  progress_ = clamp01(progress);
  apply(progress_);
  if (progress_ >= Scalar{1}) complete();
}

void Tween::update(double deltaTime) {
  if (state_ == State::Completed || state_ == State::Idle || state_ == State::Paused) return;
  const double scaled = deltaTime * timeScale_;
  if (state_ == State::Delayed) {
    elapsed_ += scaled;
    if (elapsed_ < options_.delay) return;
    elapsed_ = 0.0;
    state_ = State::Playing;
  }
  elapsed_ += scaled;
  const double duration = options_.duration;
  if (duration <= 0.0) {
    progress_ = Scalar{1};
  } else {
    progress_ = static_cast<Scalar>(elapsed_ / duration);
  }
  if (progress_ >= Scalar{1}) {
    if (options_.repeat != 0) {
      if (options_.repeat > 0) --options_.repeat;
      elapsed_ = 0.0;
      if (options_.yoyo) reversed_ = !reversed_;
      safeCall(options_.onRepeat);
      progress_ = Scalar{0};
      ++revision_;
      apply(Scalar{0});
      return;
    }
    progress_ = Scalar{1};
    apply(progress_);
    complete();
    return;
  }
  apply(options_.yoyo && reversed_ ? Scalar{1} - progress_ : progress_);
  ++revision_;
  safeCall(options_.onUpdate);
}

void Tween::apply(Scalar progress) {
  const Scalar eased = options_.easing != nullptr ? options_.easing(clamp01(progress)) : clamp01(progress);
  value_ = startValue_ + (target_ - startValue_) * eased;
  if (setter_) setter_(value_);
}

void Tween::complete() {
  if (state_ == State::Completed) return;
  state_ = State::Completed;
  progress_ = Scalar{1};
  if (setter_) setter_(target_);
  value_ = target_;
  ++revision_;
  safeCall(options_.onComplete);
}

std::uint32_t TweenManager::to(std::function<Scalar()> getter, std::function<void(Scalar)> setter, Scalar target, TweenOptions options) {
  Tween tween(std::move(getter), std::move(setter), target, std::move(options));
  tween.start();
  const std::uint32_t id = nextId_++;
  ids_.push_back(id);
  tweens_.push_back(std::move(tween));
  return id;
}

std::uint32_t TweenManager::from(std::function<Scalar()> getter, std::function<void(Scalar)> setter, Scalar fromValue, TweenOptions options) {
  const Scalar target = getter ? getter() : Scalar{0};
  if (setter) setter(fromValue);
  return to(std::move(getter), std::move(setter), target, std::move(options));
}

std::uint32_t TweenManager::delay(double seconds, std::function<void()> callback) {
  TweenOptions options;
  options.duration = seconds;
  options.easing = easing::linear;
  return to([]() { return Scalar{0}; }, [callback = std::move(callback)](Scalar) { safeCall(callback); }, Scalar{1}, std::move(options));
}

std::uint32_t TweenManager::sequence(std::vector<std::pair<double, std::function<void()>>> steps, bool loop) {
  SequenceState state;
  state.id = nextId_++;
  state.steps = std::move(steps);
  state.loop = loop;
  sequences_.push_back(std::move(state));
  return sequences_.back().id;
}

std::uint32_t TweenManager::shake(Scalar amplitude, double duration, std::function<void(Scalar)> apply) {
  const std::uint32_t id = nextId_++;
  ids_.push_back(id);
  TweenOptions options;
  options.duration = duration;
  options.easing = easing::linear;
  options.easingName = "linear";
  options.tag = "shake";
  Tween tween([apply]() { return Scalar{0}; },
              [apply, amplitude](Scalar value) {
                if (apply) apply(amplitude * (Scalar{1} - value) * std::sin(value * 40.0f));
              },
              Scalar{1}, std::move(options));
  tween.start();
  tweens_.push_back(std::move(tween));
  return id;
}

void TweenManager::update(double deltaTime) {
  const double scaled = deltaTime * timeScale_;
  for (auto& tween : tweens_) {
    if (!tween.active()) continue;
    tween.update(scaled);
  }
  for (auto& sequence : sequences_) {
    if (!sequence.active) continue;
    sequence.elapsed += scaled;
    while (sequence.cursor < sequence.steps.size()) {
      const auto& step = sequence.steps[sequence.cursor];
      if (sequence.elapsed < step.first) break;
      sequence.elapsed -= step.first;
      safeCall(step.second);
      ++sequence.cursor;
      if (sequence.elapsed < 0.0) sequence.elapsed = 0.0;
      if (sequence.cursor >= sequence.steps.size()) {
        if (sequence.loop) {
          sequence.cursor = 0;
        } else {
          sequence.active = false;
        }
        break;
      }
    }
  }
  compact();
}

bool TweenManager::cancel(std::uint32_t id) {
  for (std::size_t index = 0; index < ids_.size(); ++index) {
    if (ids_[index] != id) continue;
    if (index < tweens_.size()) tweens_[index].stopImpl();
    return true;
  }
  for (auto& sequence : sequences_) {
    if (sequence.id == id) {
      sequence.active = false;
      return true;
    }
  }
  return false;
}

void TweenManager::cancelTag(const std::string& tag) {
  for (auto& tween : tweens_) {
    if (tween.tag() == tag) tween.stopImpl();
  }
}

void TweenManager::stopAll() {
  for (auto& tween : tweens_) tween.stopImpl();
  for (auto& sequence : sequences_) sequence.active = false;
  tweens_.clear();
  ids_.clear();
  sequences_.clear();
}

void TweenManager::pauseAll() {
  for (auto& tween : tweens_) tween.pause();
}

void TweenManager::resumeAll() {
  for (auto& tween : tweens_) tween.resume();
}

std::size_t TweenManager::activeCount() const noexcept {
  std::size_t total = 0;
  for (const auto& tween : tweens_) {
    if (tween.active()) ++total;
  }
  return total;
}

bool TweenManager::isActive(std::uint32_t id) const {
  for (std::size_t index = 0; index < ids_.size(); ++index) {
    if (ids_[index] == id) return index < tweens_.size() && tweens_[index].active();
  }
  return false;
}

Scalar TweenManager::progress(std::uint32_t id) const {
  for (std::size_t index = 0; index < ids_.size(); ++index) {
    if (ids_[index] == id) return index < tweens_.size() ? tweens_[index].progress() : Scalar{0};
  }
  return Scalar{0};
}

Tween* TweenManager::get(std::uint32_t id) noexcept {
  for (std::size_t index = 0; index < ids_.size() && index < tweens_.size(); ++index) {
    if (ids_[index] == id) return &tweens_[index];
  }
  return nullptr;
}

const Tween* TweenManager::get(std::uint32_t id) const noexcept {
  for (std::size_t index = 0; index < ids_.size() && index < tweens_.size(); ++index) {
    if (ids_[index] == id) return &tweens_[index];
  }
  return nullptr;
}

void TweenManager::compact() {
  if (tweens_.empty()) return;
  std::vector<Tween> kept;
  std::vector<std::uint32_t> keptIds;
  kept.reserve(tweens_.size());
  keptIds.reserve(ids_.size());
  for (std::size_t index = 0; index < tweens_.size(); ++index) {
    if (!tweens_[index].finished()) {
      kept.push_back(std::move(tweens_[index]));
      keptIds.push_back(ids_[index]);
    }
  }
  tweens_ = std::move(kept);
  ids_ = std::move(keptIds);
  sequences_.erase(std::remove_if(sequences_.begin(), sequences_.end(), [](const SequenceState& state) { return !state.active; }),
                   sequences_.end());
}

}
