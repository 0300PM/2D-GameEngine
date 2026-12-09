#include "b2d/scene/scene_flow.hpp"

#include "b2d/render/renderer.hpp"

#include <algorithm>

namespace b2d {

bool SceneFlow::registerScene(const SceneDefinition& sceneDefinition) {
  if (sceneDefinition.name.empty()) return false;
  if (definitions_.find(sceneDefinition.name) == definitions_.end()) order_.push_back(sceneDefinition.name);
  definitions_[sceneDefinition.name] = sceneDefinition;
  return true;
}

bool SceneFlow::unregisterScene(const std::string& name) {
  if (definitions_.find(name) == definitions_.end()) return false;
  definitions_.erase(name);
  order_.erase(std::remove(order_.begin(), order_.end(), name), order_.end());
  loaded_.erase(name);
  if (manager_ != nullptr) (void)manager_->unregisterScene(name);
  if (activeScene_ == name) activeScene_.clear();
  return true;
}

bool SceneFlow::hasScene(const std::string& name) const { return definitions_.find(name) != definitions_.end(); }

const SceneDefinition* SceneFlow::definition(const std::string& name) const {
  const auto found = definitions_.find(name);
  return found == definitions_.end() ? nullptr : &found->second;
}

std::vector<std::string> SceneFlow::sceneNames() const { return order_; }

bool SceneFlow::load(const std::string& name) {
  const SceneDefinition* sceneDefinition = definition(name);
  if (sceneDefinition == nullptr) return false;
  if (loaded_.find(name) != loaded_.end()) return true;
  if (loader_) {
    if (!loader_(*sceneDefinition)) return false;
  }
  loaded_.insert(name);
  return true;
}

bool SceneFlow::loaded(const std::string& name) const { return loaded_.find(name) != loaded_.end(); }

bool SceneFlow::unload(const std::string& name) {
  if (loaded_.erase(name) == 0) return false;
  if (manager_ != nullptr) (void)manager_->unregisterScene(name);
  return true;
}

void SceneFlow::unloadAll() {
  for (const std::string& name : order_) {
    if (manager_ != nullptr) (void)manager_->unregisterScene(name);
  }
  loaded_.clear();
}

bool SceneFlow::goTo(const std::string& name, const TransitionOptions& options) {
  if (!hasScene(name)) return false;
  if (loadState_ == SceneLoadState::Loading) return false;
  pendingScene_ = name;
  transition_ = options;
  beginLoad(name);
  return true;
}

bool SceneFlow::nextLevel(const TransitionOptions& options) {
  if (levelOrder_.empty()) return false;
  const int current = levelIndex(activeScene_);
  const int next = current < 0 ? 0 : current + 1;
  if (next >= static_cast<int>(levelOrder_.size())) return false;
  return goTo(levelOrder_[static_cast<std::size_t>(next)], options);
}

bool SceneFlow::previousLevel(const TransitionOptions& options) {
  if (levelOrder_.empty()) return false;
  const int current = levelIndex(activeScene_);
  const int previous = current <= 0 ? 0 : current - 1;
  if (current <= 0) return false;
  return goTo(levelOrder_[static_cast<std::size_t>(previous)], options);
}

void SceneFlow::setLevelOrder(const std::vector<std::string>& levelSequence) { levelOrder_ = levelSequence; }

int SceneFlow::levelIndex(const std::string& name) const {
  const auto found = std::find(levelOrder_.begin(), levelOrder_.end(), name);
  return found == levelOrder_.end() ? -1 : static_cast<int>(found - levelOrder_.begin());
}

void SceneFlow::markPersistent(const std::string& id) {
  if (!id.empty()) persistentIds_.insert(id);
}

void SceneFlow::unmarkPersistent(const std::string& id) { persistentIds_.erase(id); }

void SceneFlow::storePersistent(const std::string& id, const std::string& value) {
  if (id.empty()) return;
  persistentIds_.insert(id);
  PersistentObject object;
  object.id = id;
  object.value = value;
  object.originScene = activeScene_;
  persistent_[id] = object;
}

const std::string* SceneFlow::persistent(const std::string& id) const {
  const auto found = persistent_.find(id);
  return found == persistent_.end() ? nullptr : &found->second.value;
}

void SceneFlow::carryOver(const std::string& id, const std::string& value) { storePersistent(id, value); }

void SceneFlow::clearPersistent() {
  persistent_.clear();
  persistentIds_.clear();
}

void SceneFlow::beginLoad(const std::string& name) {
  loadState_ = SceneLoadState::Loading;
  loadProgress_ = Scalar{0};
  loadTimer_ = Scalar{0};
  loaderFinished_ = false;
  const SceneDefinition* sceneDefinition = definition(name);
  if (sceneDefinition != nullptr) minimumLoadTime_ = sceneDefinition->minimumLoadTime;
}

void SceneFlow::completeLoad() {
  const std::string next = pendingScene_;
  if (next.empty()) {
    loadState_ = SceneLoadState::Idle;
    return;
  }
  if (!loaded(next)) {
    loadState_ = SceneLoadState::Failed;
    return;
  }
  if (!activeScene_.empty() && onExit_) onExit_(activeScene_);
  const std::string previous = activeScene_;
  activeScene_ = next;
  pendingScene_.clear();
  loadState_ = SceneLoadState::Ready;
  loadProgress_ = Scalar{1};
  if (manager_ != nullptr) {
    if (!previous.empty() && previous != next) {
      (void)manager_->change(next, transition_);
    } else {
      (void)manager_->start(next);
    }
  }
  if (onEnter_) onEnter_(next);
}

void SceneFlow::update(Scalar deltaTime) {
  if (loadState_ != SceneLoadState::Loading) return;
  loadTimer_ += deltaTime;
  const Scalar target = minimumLoadTime_ > Scalar{0} ? loadTimer_ / minimumLoadTime_ : Scalar{1};
  loadProgress_ = target > Scalar{1} ? Scalar{1} : target;
  if (!loaderFinished_) {
    const SceneDefinition* sceneDefinition = definition(pendingScene_);
    if (sceneDefinition == nullptr) {
      loadState_ = SceneLoadState::Failed;
      return;
    }
    if (loader_) {
      loaderFinished_ = loader_(*sceneDefinition);
      if (!loaderFinished_) return;
      loaded_.insert(pendingScene_);
    } else {
      loaderFinished_ = true;
      loaded_.insert(pendingScene_);
    }
  }
  if (loadProgress_ >= Scalar{1}) completeLoad();
}

void SceneFlow::render(DrawList& list, const Rect& viewport) {
  if (!loadingVisible()) return;
  drawLoading(list, viewport);
}

void SceneFlow::drawLoading(DrawList& list, const Rect& viewport) const {
  const SceneDefinition* sceneDefinition = definition(pendingScene_);
  const Color background = sceneDefinition != nullptr ? sceneDefinition->background : Color::rgb(0x0b1016);
  const Color barColor = sceneDefinition != nullptr ? sceneDefinition->loadingBar : Color::rgb(0x4da3ff);
  list.rect(viewport, background);
  const Scalar barWidth = viewport.width * Scalar{0.4f};
  const Scalar barHeight = Scalar{8};
  const Scalar barX = viewport.x + (viewport.width - barWidth) * Scalar{0.5f};
  const Scalar barY = viewport.y + viewport.height * Scalar{0.55f};
  list.rect(Rect{barX, barY, barWidth, barHeight}, Color{background.r * Scalar{2}, background.g * Scalar{2}, background.b * Scalar{2}, Scalar{1}});
  list.rect(Rect{barX, barY, barWidth * loadProgress_, barHeight}, barColor);
}

void SceneFlow::reset() {
  definitions_.clear();
  order_.clear();
  loaded_.clear();
  persistent_.clear();
  persistentIds_.clear();
  levelOrder_.clear();
  activeScene_.clear();
  pendingScene_.clear();
  loadState_ = SceneLoadState::Idle;
  loadProgress_ = Scalar{0};
  loadTimer_ = Scalar{0};
  loaderFinished_ = false;
}

}
