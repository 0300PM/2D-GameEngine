#include "b2d/scene/scene_manager.hpp"

#include <algorithm>

namespace b2d {

void SceneManager::attach(EventBus* events, Scheduler* scheduler) noexcept {
  events_ = events;
  scheduler_ = scheduler;
}

bool SceneManager::registerScene(const std::string& name, std::unique_ptr<FlowScene> scene) {
  if (name.empty() || scene == nullptr) return false;
  if (scenes_.find(name) != scenes_.end()) return false;
  scene->name_ = name;
  order_.push_back(name);
  scenes_[name] = std::move(scene);
  return true;
}

bool SceneManager::unregisterScene(const std::string& name) {
  const auto found = scenes_.find(name);
  if (found == scenes_.end()) return false;
  if (active_ == found->second.get()) stop();
  scenes_.erase(found);
  order_.erase(std::remove(order_.begin(), order_.end(), name), order_.end());
  return true;
}

bool SceneManager::has(const std::string& name) const { return scenes_.find(name) != scenes_.end(); }

bool SceneManager::start(const std::string& name) {
  const auto found = scenes_.find(name);
  if (found == scenes_.end()) return false;
  if (active_ != nullptr) {
    active_->onExit();
    const std::string previous = activeName_;
    active_ = nullptr;
    activeName_.clear();
    emit(previous, name);
  }
  active_ = found->second.get();
  activeName_ = name;
  paused_ = false;
  transition_ = TransitionState{};
  active_->onEnter();
  return true;
}

bool SceneManager::change(const std::string& name, const TransitionOptions& options) {
  if (scenes_.find(name) == scenes_.end()) return false;
  if (active_ == nullptr) return start(name);
  if (name == activeName_ && !transition_.active) return true;
  beginTransition(name, options);
  return true;
}

void SceneManager::beginTransition(const std::string& name, const TransitionOptions& options) {
  pendingName_ = name;
  if (options.type == TransitionType::None || options.duration <= epsilon) {
    applyPending();
    return;
  }
  transition_.type = options.type;
  transition_.duration = maxOf(options.duration, Scalar{0.0001f});
  transition_.progress = Scalar{0};
  transition_.color = options.color;
  transition_.direction = options.direction;
  transition_.active = true;
}

void SceneManager::applyPending() {
  if (pendingName_.empty()) return;
  const std::string target = pendingName_;
  pendingName_.clear();
  const auto found = scenes_.find(target);
  if (found == scenes_.end()) return;
  const std::string previous = activeName_;
  if (active_ != nullptr) {
    active_->onExit();
    active_ = nullptr;
  }
  active_ = found->second.get();
  activeName_ = target;
  active_->onEnter();
  paused_ = false;
  emit(previous, target);
}

void SceneManager::emit(const std::string& from, const std::string& to) {
  if (events_ == nullptr) return;
  SceneChangeEvent event{from, to};
  events_->emit("scene.changed", event);
}

void SceneManager::stop() {
  if (active_ != nullptr) active_->onExit();
  active_ = nullptr;
  activeName_.clear();
  pendingName_.clear();
  transition_ = TransitionState{};
  paused_ = false;
}

void SceneManager::pause() {
  if (paused_ || active_ == nullptr) return;
  paused_ = true;
  active_->onPause();
}

void SceneManager::resume() {
  if (!paused_ || active_ == nullptr) return;
  paused_ = false;
  active_->onResume();
}

void SceneManager::restart() {
  if (activeName_.empty()) return;
  const std::string current = activeName_;
  if (scenes_.find(current) == scenes_.end()) return;
  paused_ = false;
  transition_ = TransitionState{};
  active_ = scenes_.find(current)->second.get();
  activeName_ = current;
  if (active_ != nullptr) active_->onEnter();
}

void SceneManager::update(Scalar deltaTime) {
  if (transition_.active) {
    transition_.progress += deltaTime / maxOf(transition_.duration, epsilon);
    if (transition_.progress >= Scalar{1}) {
      transition_ = TransitionState{};
      applyPending();
    }
  }
  if (active_ == nullptr || paused_) return;
  active_->onUpdate(deltaTime);
}

void SceneManager::render(DrawList& list, const Rect& viewport) {
  if (active_ != nullptr) active_->onRender(list);
  drawTransition(list, viewport);
}

void SceneManager::drawTransition(DrawList& list, const Rect& viewport) {
  if (!transition_.active) return;
  const Scalar half = Scalar{0.5f};
  const Scalar progress = transition_.progress;
  const Scalar alpha = progress <= half ? progress * Scalar{2} : (Scalar{1} - progress) * Scalar{2};
  switch (transition_.type) {
    case TransitionType::Fade:
      list.rect(viewport, transition_.color.withAlpha(clamp01(alpha)));
      break;
    case TransitionType::Slide: {
      const Scalar width = viewport.width * (Scalar{1} - progress);
      const Scalar x = transition_.direction >= Scalar{0} ? viewport.x : viewport.x + viewport.width - width;
      list.rect(Rect{x, viewport.y, width, viewport.height}, transition_.color);
      break;
    }
    case TransitionType::Zoom: {
      const Scalar scale = Scalar{1} - progress;
      const Scalar width = viewport.width * clamp01(scale);
      const Scalar height = viewport.height * clamp01(scale);
      list.rect(Rect::fromCenter(viewport.center().x, viewport.center().y, width, height), transition_.color);
      break;
    }
    case TransitionType::Wipe:
      list.rect(Rect{viewport.x, viewport.y, viewport.width * progress, viewport.height}, transition_.color);
      break;
    default: break;
  }
}

std::vector<std::string> SceneManager::sceneNames() const { return order_; }

}
