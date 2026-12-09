#include "b2d/animation/animation.hpp"

#include <cmath>
#include <functional>

namespace b2d {

void AnimationAtlas::buildIndex() {
  index.clear();
  index.reserve(frames.size());
  for (std::size_t position = 0; position < frames.size(); ++position) index[frames[position].name] = position;
}

const TextureFrame* AnimationAtlas::find(const std::string& name) const {
  const auto iterator = index.find(name);
  if (iterator == index.end()) return nullptr;
  return &frames[iterator->second];
}

void AnimationLibrary::addClip(AnimationClip clip) {
  if (clip.key.empty()) return;
  const std::string key = clip.key;
  clips_[key] = std::move(clip);
}

void AnimationLibrary::addAtlas(AnimationAtlas atlas) {
  if (atlas.textureId.empty()) return;
  atlas.buildIndex();
  const std::string id = atlas.textureId;
  atlases_[id] = std::move(atlas);
}

const AnimationClip* AnimationLibrary::clip(const std::string& key) const {
  const auto iterator = clips_.find(key);
  return iterator == clips_.end() ? nullptr : &iterator->second;
}

const AnimationAtlas* AnimationLibrary::atlas(const std::string& textureId) const {
  const auto iterator = atlases_.find(textureId);
  return iterator == atlases_.end() ? nullptr : &iterator->second;
}

bool AnimationLibrary::hasClip(const std::string& key) const { return clips_.find(key) != clips_.end(); }

std::vector<std::string> AnimationLibrary::clipKeys() const {
  std::vector<std::string> keys;
  keys.reserve(clips_.size());
  for (const auto& [key, clip] : clips_) keys.push_back(key);
  return keys;
}

void AnimationLibrary::clear() {
  clips_.clear();
  atlases_.clear();
}

bool Animator::play(const std::string& key, bool restart, int startFrame) {
  if (library_ == nullptr) return false;
  const AnimationClip* clip = library_->clip(key);
  if (clip == nullptr || clip->frames.empty()) return false;
  if (!restart && clip_ == clip && state_.playing && !state_.completed) return true;
  clip_ = clip;
  state_.key = key;
  state_.time = 0.0;
  state_.playing = true;
  state_.paused = false;
  state_.completed = false;
  const std::size_t index = startFrame > 0 ? static_cast<std::size_t>(startFrame) : 0u;
  state_.frameIndex = index < clip->frames.size() ? index : 0u;
  ++revision_;
  return true;
}

void Animator::stop() {
  state_.playing = false;
  state_.paused = false;
  state_.time = 0.0;
  ++revision_;
}

void Animator::pause() {
  if (!state_.playing) return;
  state_.paused = true;
  ++revision_;
}

void Animator::resume() {
  if (!state_.paused) return;
  state_.paused = false;
  ++revision_;
}

void Animator::setFrame(int index) {
  if (clip_ == nullptr || clip_->frames.empty()) return;
  const int clamped = index < 0 ? 0 : (static_cast<std::size_t>(index) >= clip_->frames.size() ? static_cast<int>(clip_->frames.size()) - 1 : index);
  state_.frameIndex = static_cast<std::size_t>(clamped);
  state_.time = 0.0;
  ++revision_;
}

void Animator::setFrameName(const std::string& frameName) {
  if (clip_ == nullptr) return;
  for (std::size_t index = 0; index < clip_->frames.size(); ++index) {
    if (clip_->frames[index].frame != frameName) continue;
    state_.frameIndex = index;
    state_.time = 0.0;
    ++revision_;
    return;
  }
}

void Animator::update(double deltaTime) {
  if (clip_ == nullptr || !state_.playing || state_.paused) return;
  state_.time += deltaTime * state_.speed * clip_->speed;
  const double total = clip_->totalDuration();
  if (!clip_->loop && state_.time >= total) {
    state_.completed = true;
    state_.playing = false;
    state_.frameIndex = clip_->frames.size() - 1;
    ++revision_;
    if (onComplete_) onComplete_(state_.key);
    return;
  }
  const std::size_t previous = state_.frameIndex;
  const std::size_t next = clip_->frameAt(state_.time);
  if (next == previous) return;
  state_.frameIndex = next;
  ++revision_;
  if (onFrame_ && !clip_->frames[next].frame.empty()) onFrame_(clip_->frames[next].frame, next);
}

const std::string& Animator::currentFrame() const {
  static const std::string empty;
  if (clip_ == nullptr || clip_->frames.empty()) return empty;
  const std::size_t index = state_.frameIndex < clip_->frames.size() ? state_.frameIndex : clip_->frames.size() - 1;
  return clip_->frames[index].frame;
}

}
