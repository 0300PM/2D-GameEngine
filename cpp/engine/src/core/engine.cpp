#include "b2d/core/engine.hpp"

#include "b2d/render/software_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace b2d {

Engine::Engine(EngineConfig config) : config_(config) {
  physics_.setGravity(config_.gravity);
  camera_.setViewportSize(Vec2{static_cast<Scalar>(config_.width), static_cast<Scalar>(config_.height)});
  camera_.setBackgroundColor(config_.clearColor);
  time_.setFixedStep(static_cast<double>(Scalar{1} / config_.fixedDelta), static_cast<std::uint32_t>(config_.maxSubSteps));
}

Engine::~Engine() { shutdown(); }

bool Engine::initialize() {
  if (initialized_) return true;
  if (renderer_ == nullptr) renderer_ = std::make_unique<SoftwareRenderer>(config_.width, config_.height);
  renderer_->resize(config_.width, config_.height);
  frontend_.setViewport(Vec2{static_cast<Scalar>(config_.width), static_cast<Scalar>(config_.height)});
  audio_.update(0.0);
  initialized_ = true;
  running_ = true;
  log_.info("engine initialized");
  return true;
}

void Engine::shutdown() {
  if (!initialized_) return;
  audio_.stopAll();
  systems_.clear();
  frontend_.clear();
  tweens_.clear();
  world_.clear();
  physics_.clear();
  drawList_.clear();
  assets_.clear();
  running_ = false;
  initialized_ = false;
}

void Engine::setRenderer(std::unique_ptr<Renderer> renderer) {
  renderer_ = std::move(renderer);
  if (renderer_ != nullptr) renderer_->resize(config_.width, config_.height);
}

void Engine::setConfig(const EngineConfig& config) {
  config_ = config;
  physics_.setGravity(config_.gravity);
  time_.setFixedStep(static_cast<double>(Scalar{1} / config_.fixedDelta), static_cast<std::uint32_t>(config_.maxSubSteps));
  resize(config_.width, config_.height);
}

void Engine::setUpdateHandler(std::function<void(Scalar)> handler) { updateHandler_ = std::move(handler); }

void Engine::setFixedUpdateHandler(std::function<void(Scalar)> handler) { fixedHandler_ = std::move(handler); }

void Engine::setRenderHandler(std::function<void(DrawList&)> handler) { renderHandler_ = std::move(handler); }

void Engine::setResizeHandler(std::function<void(int, int)> handler) { resizeHandler_ = std::move(handler); }

void Engine::setUiHandler(std::function<void(DrawList&, const InputManager&, Scalar)> handler) { uiHandler_ = std::move(handler); }

void Engine::resize(int width, int height) {
  config_.width = maxOf(width, 1);
  config_.height = maxOf(height, 1);
  if (renderer_ != nullptr) renderer_->resize(config_.width, config_.height);
  camera_.setViewportSize(Vec2{static_cast<Scalar>(config_.width), static_cast<Scalar>(config_.height)});
  frontend_.setViewport(Vec2{static_cast<Scalar>(config_.width), static_cast<Scalar>(config_.height)});
  if (resizeHandler_) resizeHandler_(config_.width, config_.height);
}

void Engine::pause() {
  paused_ = true;
  time_.pause();
}

void Engine::resume() {
  paused_ = false;
  time_.resume();
}

void Engine::quit() { running_ = false; }

void Engine::run() {
  if (!initialize()) return;
  while (running_) {
    frame(static_cast<double>(config_.fixedDelta));
    if (frameCount_ > 0xffffffffu) break;
  }
  shutdown();
}

void Engine::addSystem(std::unique_ptr<System> system) {
  if (system == nullptr) return;
  systems_.push_back(std::move(system));
}

void Engine::updateSystems(Schedule phase, Scalar deltaTime) {
  const auto components = world_.schedule().phaseComponents(phase);
  for (Component* component : components) {
    if (component == nullptr || !component->enabled()) continue;
    if (phase == SystemPhase::Physics) {
      component->onFixedUpdate(deltaTime);
    } else {
      component->onUpdate(deltaTime);
    }
  }
}

void Engine::update(double deltaTime) {
  const Scalar dt = static_cast<Scalar>(deltaTime);
  if (dt <= Scalar{0}) return;
  elapsed_ += deltaTime;
  ++frameCount_;

  input_.update();
  frontend_.update(input_, dt);
  camera_.updateEffects(dt);
  tweens_.update(dt);
  animations_.update(dt);
  scheduler_.update(deltaTime);
  audio_.update(deltaTime);

  if (updateHandler_) updateHandler_(dt);
  world_.update(dt);
  updateSystems(SystemPhase::Input, dt);
  updateSystems(SystemPhase::Behavior, dt);
  updateSystems(SystemPhase::Animation, dt);
  events_.flush();
}

void Engine::fixedUpdate() {
  const Scalar dt = static_cast<Scalar>(time_.fixedDelta());
  if (fixedHandler_) fixedHandler_(dt);
  world_.fixedUpdate(dt);
  physics_.step(dt);
  updateSystems(SystemPhase::Physics, dt);
  events_.flush();
}

void Engine::render() {
  if (renderer_ == nullptr) return;
  drawList_.clear();
  RenderTarget target;
  target.width = config_.width;
  target.height = config_.height;
  renderer_->beginFrame(camera_, target);
  if (renderHandler_) renderHandler_(drawList_);
  for (Component* component : world_.schedule().phaseComponents(SystemPhase::Render)) {
    if (component != nullptr && component->enabled()) component->onUpdate(static_cast<Scalar>(time_.deltaTime()));
  }
  if (uiHandler_) {
    uiHandler_(drawList_, input_, static_cast<Scalar>(time_.deltaTime()));
  } else {
    frontend_.render(drawList_);
  }
  drawList_.cull(camera_.visibleBounds());
  drawList_.sortByDepth();
  for (const auto& command : drawList_.commands()) renderer_->submit(command);
  renderer_->endFrame();
}

void Engine::frame(double deltaTime) {
  if (!initialized_ && !initialize()) return;
  time_.advance(deltaTime);
  const Scalar dt = static_cast<Scalar>(time_.deltaTime());
  if (!paused_ && dt > Scalar{0}) update(dt);
  if (!paused_ && config_.fixedStep) {
    while (time_.consumeFixedStep()) fixedUpdate();
  }
  render();
}

}
