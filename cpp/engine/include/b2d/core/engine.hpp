#pragma once

#include "b2d/core/event_bus.hpp"
#include "b2d/core/log.hpp"
#include "b2d/core/scheduler.hpp"
#include "b2d/core/time.hpp"
#include "b2d/ecs/world.hpp"
#include "b2d/ecs/entity.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/render/render_types.hpp"
#include "b2d/render/renderer.hpp"

#include "b2d/render/renderer.hpp"
#include "b2d/animation/tween.hpp"
#include "b2d/animation/animation.hpp"
#include "b2d/input/input.hpp"
#include "b2d/physics/physics_world.hpp"
#include "b2d/assets/asset_manager.hpp"
#include "b2d/audio/audio_manager.hpp"
#include "b2d/frontend/document.hpp"
#include "b2d/frontend/ui_renderer.hpp"
#include "b2d/frontend/layout.hpp"
#include "b2d/frontend/ui_tree.hpp"

#include <functional>
#include <memory>
#include <string>

namespace b2d {

struct EngineConfig {
  std::string title = "2D Game";
  int width = 1280;
  int height = 720;
  int targetFps = 60;
  bool vSync = true;
  bool fixedStep = true;
  Scalar fixedDelta = Scalar{1.0f / 60.0f};
  int maxSubSteps = 5;
  Vec2 gravity{0, 900};
  Color clearColor = Color::rgb(0x101820);
  bool debug = false;
  bool pauseOnBlur = true;
  bool autoClear = true;
  bool interpolate = true;
  int samples = 0;
  Scalar physicsScale = Scalar{1};
};

class Engine {
 public:
  explicit Engine(EngineConfig config = {});
  ~Engine();

  Engine(const Engine&) = delete;
  Engine& operator=(const Engine&) = delete;

  bool initialize();
  void shutdown();

  void update(double deltaTime);
  void fixedUpdate();
  void render();
  void frame(double deltaTime);

  [[nodiscard]] World& world() noexcept { return world_; }
  [[nodiscard]] const World& world() const noexcept { return world_; }
  [[nodiscard]] PhysicsWorld& physics() noexcept { return physics_; }
  [[nodiscard]] InputManager& input() noexcept { return input_; }
  [[nodiscard]] AudioManager& audio() noexcept { return audio_; }
  [[nodiscard]] AssetManager& assets() noexcept { return assets_; }
  [[nodiscard]] TweenManager& tweens() noexcept { return tweens_; }
  [[nodiscard]] AnimationLibrary& animations() noexcept { return animations_; }
  [[nodiscard]] Camera& camera() noexcept { return camera_; }
  [[nodiscard]] DrawList& drawList() noexcept { return drawList_; }
  [[nodiscard]] EventBus& events() noexcept { return events_; }
  [[nodiscard]] Scheduler& scheduler() noexcept { return scheduler_; }
  [[nodiscard]] Time& time() noexcept { return time_; }
  [[nodiscard]] Log& log() noexcept { return log_; }
  [[nodiscard]] Renderer* renderer() noexcept { return renderer_.get(); }
  [[nodiscard]] FrontendRuntime& frontend() noexcept { return frontend_; }
  [[nodiscard]] const EngineConfig& config() const noexcept { return config_; }

  void setRenderer(std::unique_ptr<Renderer> renderer);
  void setConfig(const EngineConfig& config);

  void pause();
  void resume();
  [[nodiscard]] bool paused() const noexcept { return paused_; }
  void setTimeScale(Scalar scale) noexcept { time_.setScale(scale); }
  [[nodiscard]] Scalar timeScale() const noexcept { return time_.scale(); }

  void setUpdateHandler(std::function<void(Scalar)> handler);
  void setFixedUpdateHandler(std::function<void(Scalar)> handler);
  void setRenderHandler(std::function<void(DrawList&)> handler);
  void setUiHandler(std::function<void(DrawList&, const InputManager&, Scalar)> handler);
  void setResizeHandler(std::function<void(int, int)> handler);

  void resize(int width, int height);
  void run();
  void quit();
  [[nodiscard]] bool running() const noexcept { return running_; }
  [[nodiscard]] std::uint64_t frameCount() const noexcept { return frameCount_; }
  [[nodiscard]] double elapsed() const noexcept { return elapsed_; }

  template <typename T, typename... Args>
  T* createSystem(Args&&... args) {
    auto system = std::make_unique<T>(std::forward<Args>(args)...);
    T* pointer = system.get();
    systems_.push_back(std::move(system));
    return pointer;
  }

  void addSystem(std::unique_ptr<System> system);

 private:
  void updateSystems(Schedule phase, Scalar deltaTime);

  EngineConfig config_;
  World world_;
  PhysicsWorld physics_;
  InputManager input_;
  AudioManager audio_;
  AssetManager assets_;
  TweenManager tweens_;
  AnimationLibrary animations_;
  Camera camera_;
  DrawList drawList_;
  EventBus events_;
  Scheduler scheduler_;
  Time time_;
  Log log_;
  std::unique_ptr<Renderer> renderer_;
  FrontendRuntime frontend_;
  std::vector<std::unique_ptr<System>> systems_;
  std::function<void(Scalar)> updateHandler_;
  std::function<void(Scalar)> fixedHandler_;
  std::function<void(DrawList&)> renderHandler_;
  std::function<void(DrawList&, const InputManager&, Scalar)> uiHandler_;
  std::function<void(int, int)> resizeHandler_;
  bool paused_ = false;
  bool running_ = false;
  bool initialized_ = false;
  std::uint64_t frameCount_ = 0;
  double elapsed_ = 0.0;
  double accumulator_ = 0.0;
};

}
