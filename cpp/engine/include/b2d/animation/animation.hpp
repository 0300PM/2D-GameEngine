#pragma once

#include "b2d/core/hash.hpp"
#include "b2d/math/color.hpp"
#include "b2d/math/vec.hpp"

#include <cstddef>
#include <functional>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct TextureFrame {
  std::string name;
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;
  double duration = 0.1;
  int pivotX = 0;
  int pivotY = 0;

  [[nodiscard]] Rect rect() const noexcept { return Rect{static_cast<Scalar>(x), static_cast<Scalar>(y), static_cast<Scalar>(width), static_cast<Scalar>(height)}; }
};

struct AnimationAtlas {
  std::string textureId;
  std::vector<TextureFrame> frames;
  std::unordered_map<std::string, std::size_t> index;

  void buildIndex();
  [[nodiscard]] const TextureFrame* find(const std::string& name) const;
};

struct AnimationFrame {
  std::string frame;
  double duration = 0.1;
};

struct AnimationClip {
  std::string key;
  std::vector<AnimationFrame> frames;
  bool loop = true;
  bool yoyo = false;
  double speed = 1.0;

  [[nodiscard]] double totalDuration() const noexcept {
    double total = 0.0;
    for (const auto& frame : frames) total += frame.duration > 0.0 ? frame.duration : 0.1;
    return total;
  }

  [[nodiscard]] std::size_t frameAt(double time) const noexcept {
    if (frames.empty()) return 0;
    if (frames.size() == 1) return 0;
    const double total = totalDuration();
    if (total <= 0.0) return 0;
    double cursor = time;
    if (loop) {
      cursor = std::fmod(cursor, total);
      if (cursor < 0.0) cursor += total;
    } else if (cursor >= total) {
      return frames.size() - 1;
    }
    for (std::size_t index = 0; index < frames.size(); ++index) {
      const double duration = frames[index].duration > 0.0 ? frames[index].duration : 0.1;
      if (cursor < duration) return index;
      cursor -= duration;
    }
    return frames.size() - 1;
  }
};

struct AnimationState {
  std::string key;
  std::size_t frameIndex = 0;
  double time = 0.0;
  bool playing = false;
  bool paused = false;
  bool completed = false;
  double speed = 1.0;
};

class AnimationLibrary {
 public:
  void addClip(AnimationClip clip);
  void addAtlas(AnimationAtlas atlas);
  [[nodiscard]] const AnimationClip* clip(const std::string& key) const;
  [[nodiscard]] const AnimationAtlas* atlas(const std::string& textureId) const;
  [[nodiscard]] bool hasClip(const std::string& key) const;
  [[nodiscard]] std::vector<std::string> clipKeys() const;
  void clear();

 private:
  std::unordered_map<std::string, AnimationClip> clips_;
  std::unordered_map<std::string, AnimationAtlas> atlases_;
};

class Animator {
 public:
  Animator() = default;

  void setLibrary(const AnimationLibrary* library) noexcept { library_ = library; }
  [[nodiscard]] const AnimationLibrary* library() const noexcept { return library_; }

  [[nodiscard]] bool play(const std::string& key, bool restart = false, int startFrame = 0);
  void stop();
  void pause();
  void resume();
  void setSpeed(double speed) noexcept { state_.speed = speed > 0.0 ? speed : 0.0; }
  void setFrame(int index);
  void setFrameName(const std::string& frameName);
  void update(double deltaTime);

  [[nodiscard]] const AnimationState& state() const noexcept { return state_; }
  [[nodiscard]] const std::string& currentFrame() const;
  [[nodiscard]] bool playing() const noexcept { return state_.playing && !state_.paused; }
  [[nodiscard]] std::uint32_t revision() const noexcept { return revision_; }
  [[nodiscard]] const AnimationClip* clip() const noexcept { return clip_; }

  void setCompleteHandler(std::function<void(const std::string&)> handler) { onComplete_ = std::move(handler); }
  void setFrameHandler(std::function<void(const std::string&, std::size_t)> handler) { onFrame_ = std::move(handler); }

 private:
  const AnimationLibrary* library_ = nullptr;
  const AnimationClip* clip_ = nullptr;
  AnimationState state_{};
  std::uint32_t revision_ = 0;
  std::function<void(const std::string&)> onComplete_;
  std::function<void(const std::string&, std::size_t)> onFrame_;
};

}
