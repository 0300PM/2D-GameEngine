#pragma once

#include "b2d/core/event_bus.hpp"
#include "b2d/core/scheduler.hpp"
#include "b2d/render/renderer.hpp"

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class TransitionType : std::uint8_t {
  None = 0,
  Fade = 1,
  Slide = 2,
  Zoom = 3,
  Wipe = 4
};

struct TransitionOptions {
  TransitionType type = TransitionType::Fade;
  Scalar duration = Scalar{0.45f};
  Color color = Color::rgb(0x0b1016);
  Scalar direction = Scalar{1};
};

struct TransitionState {
  TransitionType type = TransitionType::None;
  Scalar progress = Scalar{0};
  Scalar duration = Scalar{0};
  Color color = Color::rgb(0x0b1016);
  Scalar direction = Scalar{1};
  bool active = false;
};

struct SceneChangeEvent {
  std::string from;
  std::string to;
};

class FlowScene {
 public:
  virtual ~FlowScene() = default;

  virtual void onEnter() {}
  virtual void onExit() {}
  virtual void onPause() {}
  virtual void onResume() {}
  virtual void onUpdate(Scalar deltaTime) { (void)deltaTime; }
  virtual void onRender(DrawList& list) { (void)list; }

  [[nodiscard]] const std::string& name() const noexcept { return name_; }

 private:
  friend class SceneManager;
  std::string name_;
};

class SceneManager {
 public:
  SceneManager() = default;
  SceneManager(const SceneManager&) = delete;
  SceneManager& operator=(const SceneManager&) = delete;

  void attach(EventBus* events, Scheduler* scheduler) noexcept;

  [[nodiscard]] bool registerScene(const std::string& name, std::unique_ptr<FlowScene> scene);
  [[nodiscard]] bool unregisterScene(const std::string& name);
  [[nodiscard]] bool has(const std::string& name) const;

  [[nodiscard]] bool start(const std::string& name);
  [[nodiscard]] bool change(const std::string& name, const TransitionOptions& options = {});
  void stop();
  void pause();
  void resume();
  void restart();

  [[nodiscard]] FlowScene* active() noexcept { return active_; }
  [[nodiscard]] const FlowScene* active() const noexcept { return active_; }
  [[nodiscard]] const std::string& activeName() const noexcept { return activeName_; }
  [[nodiscard]] const std::string& pendingName() const noexcept { return pendingName_; }
  [[nodiscard]] bool transitioning() const noexcept { return transition_.active; }
  [[nodiscard]] bool paused() const noexcept { return paused_; }
  [[nodiscard]] const TransitionState& transition() const noexcept { return transition_; }

  void update(Scalar deltaTime);
  void render(DrawList& list, const Rect& viewport);

  [[nodiscard]] std::vector<std::string> sceneNames() const;
  [[nodiscard]] std::size_t sceneCount() const noexcept { return scenes_.size(); }

 private:
  void beginTransition(const std::string& name, const TransitionOptions& options);
  void applyPending();
  void emit(const std::string& from, const std::string& to);
  void drawTransition(DrawList& list, const Rect& viewport);

  std::unordered_map<std::string, std::unique_ptr<FlowScene>> scenes_;
  std::vector<std::string> order_;
  FlowScene* active_ = nullptr;
  std::string activeName_;
  std::string pendingName_;
  TransitionState transition_{};
  EventBus* events_ = nullptr;
  Scheduler* scheduler_ = nullptr;
  bool paused_ = false;
};

}
