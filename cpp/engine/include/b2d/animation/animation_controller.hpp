#pragma once

#include "b2d/math/vec.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct AnimationClipFrame {
  int frameIndex = 0;
  double duration = 0.1;
};

struct AnimationClipDefinition {
  std::string name;
  std::vector<AnimationClipFrame> frames;
  bool loop = true;
  double speed = 1.0;
  int fromFrame = 0;
  int toFrame = -1;
  double frameDuration = 0.1;

  [[nodiscard]] double totalDuration() const noexcept;
  [[nodiscard]] std::size_t frameCount() const noexcept { return frames.size(); }
  [[nodiscard]] int frameAt(double time, bool& finished) const noexcept;
  [[nodiscard]] static AnimationClipDefinition sequence(std::string name, int fromFrame, int toFrame, double frameDuration,
                                                        bool loop = true);
};

struct AnimationEvent {
  std::string clip;
  std::string name;
  int frame = 0;
};

struct AnimationTransition {
  std::string from;
  std::string to;
  double blend = 0.0;
  bool interrupt = true;
  bool exitTime = false;
  std::function<bool()> condition;
};

struct AnimationLayerState {
  std::string name;
  std::string clip;
  int frame = 0;
  double time = 0.0;
  double weight = 1.0;
  bool playing = false;
  bool paused = false;
  bool finished = false;
  int priority = 0;
};

class AnimationController {
 public:
  void addClip(const AnimationClipDefinition& clip);
  [[nodiscard]] bool hasClip(const std::string& name) const;
  [[nodiscard]] const AnimationClipDefinition* clip(const std::string& name) const;
  [[nodiscard]] std::vector<std::string> clipNames() const;
  void removeClip(const std::string& name);
  void clear();

  void addTransition(const AnimationTransition& transition);
  [[nodiscard]] std::size_t transitionCount() const noexcept { return transitions_.size(); }
  [[nodiscard]] const std::vector<AnimationTransition>& transitions() const noexcept { return transitions_; }

  bool play(const std::string& name, bool restart = false);
  bool queue(const std::string& name);
  void stop();
  void pause();
  void resume();
  void setSpeed(double speed) noexcept { speed_ = speed < 0.0 ? 0.0 : speed; }
  [[nodiscard]] double speed() const noexcept { return speed_; }
  void update(double deltaTime);
  void updateFrame(int frame);

  [[nodiscard]] const std::string& currentClip() const noexcept { return current_; }
  [[nodiscard]] const std::string& queuedClip() const noexcept { return queued_; }
  [[nodiscard]] int currentFrame() const noexcept { return frame_; }
  [[nodiscard]] double time() const noexcept { return time_; }
  [[nodiscard]] double normalizedTime() const noexcept;
  [[nodiscard]] bool playing() const noexcept { return playing_ && !paused_; }
  [[nodiscard]] bool paused() const noexcept { return paused_; }
  [[nodiscard]] bool finished() const noexcept { return finished_; }
  [[nodiscard]] std::uint32_t revision() const noexcept { return revision_; }

  void addLayer(const std::string& name, int priority = 0);
  bool setLayerClip(const std::string& layer, const std::string& clip);
  void setLayerWeight(const std::string& layer, double weight);
  void setLayerPriority(const std::string& layer, int priority);
  [[nodiscard]] const AnimationLayerState* layerState(const std::string& layer) const;
  [[nodiscard]] std::vector<AnimationLayerState> layers() const;
  [[nodiscard]] std::size_t layerCount() const noexcept { return layers_.size(); }
  void removeLayer(const std::string& name);

  void addEvent(const std::string& clip, const std::string& name, int frame);
  [[nodiscard]] std::vector<AnimationEvent> eventsFor(const std::string& clip) const;
  void setEventHandler(std::function<void(const AnimationEvent&)> handler) { onEvent_ = std::move(handler); }
  void setFinishHandler(std::function<void(const std::string&)> handler) { onFinish_ = std::move(handler); }
  void setFrameHandler(std::function<void(const std::string&, int)> handler) { onFrame_ = std::move(handler); }

  void setFloat(const std::string& name, double value);
  [[nodiscard]] double getFloat(const std::string& name) const;
  void setBool(const std::string& name, bool value);
  [[nodiscard]] bool getBool(const std::string& name) const;
  void setTrigger(const std::string& name);
  [[nodiscard]] bool consumeTrigger(const std::string& name);
  [[nodiscard]] bool hasTrigger(const std::string& name) const;

  [[nodiscard]] std::string stateName() const;
  void reset();

 private:
  struct Layer {
    std::string name;
    std::string clip;
    int frame = 0;
    double time = 0.0;
    double weight = 1.0;
    int priority = 0;
    bool playing = false;
    bool finished = false;
  };

  void applyTransitions();
  void advance(double deltaTime);
  void fireFrameEvents(int previousFrame, int currentFrame);
  void storeLayer(const std::string& name, const std::string& clip, int frame, double time, double weight, int priority, bool playing,
                  bool finished);

  std::unordered_map<std::string, AnimationClipDefinition> clips_;
  std::unordered_map<std::string, std::vector<AnimationEvent>> events_;
  std::vector<AnimationTransition> transitions_;
  std::vector<Layer> layers_;
  std::unordered_map<std::string, double> floats_;
  std::unordered_map<std::string, bool> bools_;
  std::unordered_map<std::string, bool> triggers_;
  std::string current_;
  std::string queued_;
  int frame_ = 0;
  double time_ = 0.0;
  double speed_ = 1.0;
  bool playing_ = false;
  bool paused_ = false;
  bool finished_ = false;
  std::uint32_t revision_ = 0;
  std::function<void(const AnimationEvent&)> onEvent_;
  std::function<void(const std::string&)> onFinish_;
  std::function<void(const std::string&, int)> onFrame_;
};

struct FrameAnimation {
  std::string name;
  int fromFrame = 0;
  int toFrame = 0;
  double frameDuration = 0.1;
  bool loop = true;
  bool pingPong = false;
  bool playing = false;
  bool paused = false;
  double time = 0.0;
  int frame = 0;
  double speed = 1.0;
  int direction = 1;

  void play(bool restart = true);
  void stop();
  void update(double deltaTime);
  [[nodiscard]] int frameCount() const noexcept { return toFrame >= fromFrame ? toFrame - fromFrame + 1 : 0; }
  [[nodiscard]] bool finished() const noexcept { return !playing && !paused; }
  [[nodiscard]] double normalizedTime() const noexcept;
};

class AnimationStateMachine {
 public:
  void addState(const std::string& name, const std::string& clip);
  void addTransition(const std::string& from, const std::string& to, std::function<bool()> condition, bool instant = false);
  bool setState(const std::string& name);
  [[nodiscard]] const std::string& state() const noexcept { return state_; }
  [[nodiscard]] const std::string& previousState() const noexcept { return previous_; }
  [[nodiscard]] AnimationController& controller() noexcept { return controller_; }
  [[nodiscard]] const AnimationController& controller() const noexcept { return controller_; }
  void update(double deltaTime);
  [[nodiscard]] std::vector<std::string> states() const;
  void clear();

 private:
  struct Transition {
    std::string from;
    std::string to;
    std::function<bool()> condition;
    bool instant = false;
  };

  std::unordered_map<std::string, std::string> stateClips_;
  std::vector<Transition> transitions_;
  AnimationController controller_;
  std::string state_;
  std::string previous_;
};

}
