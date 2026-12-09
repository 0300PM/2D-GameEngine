#include "b2d/animation/animation_controller.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

double AnimationClipDefinition::totalDuration() const noexcept {
  double total = 0.0;
  for (const AnimationClipFrame& frame : frames) total += frame.duration > 0.0 ? frame.duration : 0.1;
  return total;
}

int AnimationClipDefinition::frameAt(double time, bool& finished) const noexcept {
  if (frames.empty()) {
    finished = true;
    return -1;
  }
  const double total = totalDuration();
  double cursor = time;
  if (loop) {
    if (total <= 0.0) {
      finished = false;
      return frames.front().frameIndex;
    }
    cursor = std::fmod(cursor, total);
    if (cursor < 0.0) cursor += total;
    finished = false;
  } else if (cursor >= total) {
    finished = true;
    return frames.back().frameIndex;
  }
  for (const AnimationClipFrame& frame : frames) {
    const double duration = frame.duration > 0.0 ? frame.duration : 0.1;
    if (cursor < duration) {
      finished = false;
      return frame.frameIndex;
    }
    cursor -= duration;
  }
  finished = !loop;
  return frames.back().frameIndex;
}

AnimationClipDefinition AnimationClipDefinition::sequence(std::string name, int fromFrame, int toFrame, double frameDuration, bool loop) {
  AnimationClipDefinition clip;
  clip.name = std::move(name);
  clip.loop = loop;
  clip.frameDuration = frameDuration;
  clip.fromFrame = fromFrame;
  clip.toFrame = toFrame;
  const int step = fromFrame <= toFrame ? 1 : -1;
  for (int index = fromFrame; index != toFrame + step; index += step) clip.frames.push_back(AnimationClipFrame{index, frameDuration});
  return clip;
}

void AnimationController::addClip(const AnimationClipDefinition& clip) {
  if (clip.name.empty()) return;
  clips_[clip.name] = clip;
  ++revision_;
}

bool AnimationController::hasClip(const std::string& name) const { return clips_.find(name) != clips_.end(); }

const AnimationClipDefinition* AnimationController::clip(const std::string& name) const {
  const auto found = clips_.find(name);
  return found == clips_.end() ? nullptr : &found->second;
}

std::vector<std::string> AnimationController::clipNames() const {
  std::vector<std::string> names;
  names.reserve(clips_.size());
  for (const auto& entry : clips_) names.push_back(entry.first);
  std::sort(names.begin(), names.end());
  return names;
}

void AnimationController::removeClip(const std::string& name) {
  clips_.erase(name);
  events_.erase(name);
  if (current_ == name) stop();
  ++revision_;
}

void AnimationController::clear() {
  clips_.clear();
  events_.clear();
  transitions_.clear();
  layers_.clear();
  floats_.clear();
  bools_.clear();
  triggers_.clear();
  reset();
}

void AnimationController::addTransition(const AnimationTransition& transition) { transitions_.push_back(transition); }

bool AnimationController::play(const std::string& name, bool restart) {
  if (clips_.find(name) == clips_.end()) return false;
  if (current_ == name && !restart) return true;
  current_ = name;
  frame_ = clips_.at(name).frames.empty() ? -1 : clips_.at(name).frames.front().frameIndex;
  time_ = 0.0;
  playing_ = true;
  paused_ = false;
  finished_ = false;
  ++revision_;
  if (onFrame_ && frame_ >= 0) onFrame_(current_, frame_);
  return true;
}

bool AnimationController::queue(const std::string& name) {
  if (clips_.find(name) == clips_.end()) return false;
  queued_ = name;
  return true;
}

void AnimationController::stop() {
  playing_ = false;
  paused_ = false;
  time_ = 0.0;
  ++revision_;
}

void AnimationController::pause() {
  paused_ = true;
  ++revision_;
}

void AnimationController::resume() {
  paused_ = false;
  ++revision_;
}

void AnimationController::update(double deltaTime) {
  if (!playing_ || paused_) return;
  applyTransitions();
  if (queued_ != "" && finished_) {
    const std::string next = queued_;
    queued_.clear();
    play(next, true);
    return;
  }
  advance(deltaTime * speed_);
}

void AnimationController::updateFrame(int frame) {
  frame_ = frame;
  time_ = 0.0;
  finished_ = false;
  ++revision_;
}

double AnimationController::normalizedTime() const noexcept {
  const AnimationClipDefinition* definition = clip(current_);
  if (definition == nullptr) return 0.0;
  const double total = definition->totalDuration();
  if (total <= 0.0) return 0.0;
  return std::clamp(time_ / total, 0.0, 1.0);
}

void AnimationController::advance(double deltaTime) {
  const AnimationClipDefinition* definition = clip(current_);
  if (definition == nullptr) {
    playing_ = false;
    return;
  }
  time_ += deltaTime;
  bool finished = false;
  const int nextFrame = definition->frameAt(time_, finished);
  fireFrameEvents(frame_, nextFrame);
  if (nextFrame != frame_) {
    frame_ = nextFrame;
    ++revision_;
    if (onFrame_ && frame_ >= 0) onFrame_(current_, frame_);
  }
  finished_ = finished;
  if (finished) {
    playing_ = false;
    if (onFinish_) onFinish_(current_);
  }
}

void AnimationController::applyTransitions() {
  for (const AnimationTransition& transition : transitions_) {
    if (transition.from != current_) continue;
    if (transition.condition && !transition.condition()) continue;
    if (transition.exitTime && !finished_) continue;
    play(transition.to, transition.interrupt);
    return;
  }
}

void AnimationController::fireFrameEvents(int previousFrame, int currentFrame) {
  if (onEvent_ == nullptr) return;
  const auto found = events_.find(current_);
  if (found == events_.end()) return;
  for (const AnimationEvent& event : found->second) {
    const bool passed = previousFrame <= currentFrame ? (event.frame > previousFrame && event.frame <= currentFrame)
                                                      : (event.frame > previousFrame || event.frame <= currentFrame);
    if (passed) onEvent_(event);
  }
}

void AnimationController::addLayer(const std::string& name, int priority) {
  const auto found = std::find_if(layers_.begin(), layers_.end(), [&name](const Layer& layer) { return layer.name == name; });
  if (found != layers_.end()) {
    found->priority = priority;
    return;
  }
  Layer layer;
  layer.name = name;
  layer.priority = priority;
  layers_.push_back(std::move(layer));
}

bool AnimationController::setLayerClip(const std::string& layer, const std::string& clipName) {
  if (clips_.find(clipName) == clips_.end()) return false;
  const auto found = std::find_if(layers_.begin(), layers_.end(), [&layer](const Layer& entry) { return entry.name == layer; });
  if (found == layers_.end()) return false;
  found->clip = clipName;
  found->time = 0.0;
  found->playing = true;
  found->finished = false;
  found->frame = clips_.at(clipName).frames.empty() ? -1 : clips_.at(clipName).frames.front().frameIndex;
  ++revision_;
  return true;
}

void AnimationController::setLayerWeight(const std::string& layer, double weight) {
  for (Layer& entry : layers_) {
    if (entry.name != layer) continue;
    entry.weight = std::clamp(weight, 0.0, 1.0);
    ++revision_;
    return;
  }
}

void AnimationController::setLayerPriority(const std::string& layer, int priority) {
  for (Layer& entry : layers_) {
    if (entry.name != layer) continue;
    entry.priority = priority;
    std::stable_sort(layers_.begin(), layers_.end(), [](const Layer& left, const Layer& right) { return left.priority < right.priority; });
    ++revision_;
    return;
  }
}

const AnimationLayerState* AnimationController::layerState(const std::string& layer) const {
  for (const Layer& entry : layers_) {
    if (entry.name != layer) continue;
    static thread_local AnimationLayerState state;
    state.name = entry.name;
    state.clip = entry.clip;
    state.frame = entry.frame;
    state.time = entry.time;
    state.weight = entry.weight;
    state.playing = entry.playing;
    state.paused = paused_;
    state.finished = entry.finished;
    state.priority = entry.priority;
    return &state;
  }
  return nullptr;
}

std::vector<AnimationLayerState> AnimationController::layers() const {
  std::vector<AnimationLayerState> result;
  result.reserve(layers_.size());
  for (const Layer& entry : layers_) {
    AnimationLayerState state;
    state.name = entry.name;
    state.clip = entry.clip;
    state.frame = entry.frame;
    state.time = entry.time;
    state.weight = entry.weight;
    state.playing = entry.playing;
    state.paused = paused_;
    state.finished = entry.finished;
    state.priority = entry.priority;
    result.push_back(std::move(state));
  }
  return result;
}

void AnimationController::removeLayer(const std::string& name) {
  layers_.erase(std::remove_if(layers_.begin(), layers_.end(), [&name](const Layer& layer) { return layer.name == name; }), layers_.end());
  ++revision_;
}

void AnimationController::storeLayer(const std::string& name, const std::string& clipName, int frame, double time, double weight,
                                     int priority, bool playing, bool finished) {
  Layer layer;
  layer.name = name;
  layer.clip = clipName;
  layer.frame = frame;
  layer.time = time;
  layer.weight = weight;
  layer.priority = priority;
  layer.playing = playing;
  layer.finished = finished;
  layers_.push_back(std::move(layer));
}

void AnimationController::addEvent(const std::string& clipName, const std::string& name, int frame) {
  events_[clipName].push_back(AnimationEvent{clipName, name, frame});
}

std::vector<AnimationEvent> AnimationController::eventsFor(const std::string& clipName) const {
  const auto found = events_.find(clipName);
  return found == events_.end() ? std::vector<AnimationEvent>{} : found->second;
}

void AnimationController::setFloat(const std::string& name, double value) { floats_[name] = value; }

double AnimationController::getFloat(const std::string& name) const {
  const auto found = floats_.find(name);
  return found == floats_.end() ? 0.0 : found->second;
}

void AnimationController::setBool(const std::string& name, bool value) { bools_[name] = value; }

bool AnimationController::getBool(const std::string& name) const {
  const auto found = bools_.find(name);
  return found == bools_.end() ? false : found->second;
}

void AnimationController::setTrigger(const std::string& name) { triggers_[name] = true; }

bool AnimationController::consumeTrigger(const std::string& name) {
  const auto found = triggers_.find(name);
  if (found == triggers_.end() || !found->second) return false;
  found->second = false;
  return true;
}

bool AnimationController::hasTrigger(const std::string& name) const {
  const auto found = triggers_.find(name);
  return found != triggers_.end() && found->second;
}

std::string AnimationController::stateName() const {
  if (current_.empty()) return "idle";
  if (paused_) return current_ + ":paused";
  if (!playing_) return current_ + ":stopped";
  return current_;
}

void AnimationController::reset() {
  current_.clear();
  queued_.clear();
  frame_ = 0;
  time_ = 0.0;
  speed_ = 1.0;
  playing_ = false;
  paused_ = false;
  finished_ = false;
  ++revision_;
}

void FrameAnimation::play(bool restart) {
  if (restart) {
    time = 0.0;
    frame = fromFrame;
    direction = 1;
  }
  playing = true;
  paused = false;
}

void FrameAnimation::stop() {
  playing = false;
  paused = false;
  time = 0.0;
  frame = fromFrame;
  direction = 1;
}

void FrameAnimation::update(double deltaTime) {
  if (!playing || paused) return;
  const int count = frameCount();
  if (count <= 0) {
    playing = false;
    return;
  }
  time += deltaTime * speed;
  while (time >= frameDuration && frameDuration > 0.0) {
    time -= frameDuration;
    frame += direction;
    if (pingPong) {
      if (frame > toFrame) {
        frame = toFrame - 1;
        direction = -1;
      } else if (frame < fromFrame) {
        if (!loop) {
          playing = false;
          frame = fromFrame;
          time = 0.0;
          return;
        }
        frame = fromFrame + 1;
        direction = 1;
      }
    } else if (frame > toFrame) {
      if (loop) {
        frame = fromFrame;
      } else {
        frame = toFrame;
        playing = false;
        time = 0.0;
        return;
      }
    }
  }
}

double FrameAnimation::normalizedTime() const noexcept {
  const int count = frameCount();
  if (count <= 0) return 0.0;
  return std::clamp(static_cast<double>(frame - fromFrame) / static_cast<double>(count), 0.0, 1.0);
}

void AnimationStateMachine::addState(const std::string& name, const std::string& clipName) { stateClips_[name] = clipName; }

void AnimationStateMachine::addTransition(const std::string& from, const std::string& to, std::function<bool()> condition, bool instant) {
  transitions_.push_back(Transition{from, to, std::move(condition), instant});
}

bool AnimationStateMachine::setState(const std::string& name) {
  const auto found = stateClips_.find(name);
  if (found == stateClips_.end()) return false;
  if (!state_.empty() && !controller_.play(found->second, true)) return false;
  previous_ = state_;
  state_ = name;
  controller_.play(found->second, true);
  return true;
}

void AnimationStateMachine::update(double deltaTime) {
  for (const Transition& transition : transitions_) {
    if (!transition.from.empty() && transition.from != state_) continue;
    if (transition.condition && !transition.condition()) continue;
    if (transition.instant) {
      setState(transition.to);
      break;
    }
    setState(transition.to);
    break;
  }
  controller_.update(deltaTime);
}

std::vector<std::string> AnimationStateMachine::states() const {
  std::vector<std::string> names;
  names.reserve(stateClips_.size());
  for (const auto& entry : stateClips_) names.push_back(entry.first);
  std::sort(names.begin(), names.end());
  return names;
}

void AnimationStateMachine::clear() {
  stateClips_.clear();
  transitions_.clear();
  controller_.clear();
  state_.clear();
  previous_.clear();
}

}
