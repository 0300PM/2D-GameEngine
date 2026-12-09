#pragma once

#include "b2d/ai/navigation.hpp"
#include "b2d/animation/advanced_animation.hpp"
#include "b2d/animation/animation_controller.hpp"
#include "b2d/assets/resource_manager.hpp"
#include "b2d/audio/audio_system.hpp"
#include "b2d/frontend/ui_system.hpp"
#include "b2d/input/input_system.hpp"
#include "b2d/physics/physics_system.hpp"
#include "b2d/render/lighting_system.hpp"
#include "b2d/render/particle_system.hpp"
#include "b2d/render/sprite_renderer.hpp"
#include "b2d/scene/game_object.hpp"
#include "b2d/scene/scene_flow.hpp"
#include "b2d/script/script_system.hpp"
#include "b2d/tilemap/tilemap_system.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class PipelineStage : std::uint8_t {
  Resources = 0,
  Input = 1,
  Scripts = 2,
  Physics = 3,
  Navigation = 4,
  Animation = 5,
  Lighting = 6,
  Audio = 7,
  Ui = 8,
  Render = 9,
  Count = 10
};

struct RenderPipelineConfig {
  Vec2 resolution{1920, 1080};
  Scalar fixedStep = Scalar{1.0f / 60.0f};
  int maxFixedStepsPerFrame = 5;
  bool runPhysics = true;
  bool runLighting = true;
  bool runParticles = true;
  bool runUi = true;
  bool runAudio = true;
  bool runScripts = true;
  bool runHotReload = true;
  bool clampDeltaTime = true;
  Scalar maximumDeltaTime = Scalar{0.25f};
};

struct PipelineTimings {
  Scalar resources = Scalar{0};
  Scalar input = Scalar{0};
  Scalar scripts = Scalar{0};
  Scalar physics = Scalar{0};
  Scalar navigation = Scalar{0};
  Scalar animation = Scalar{0};
  Scalar lighting = Scalar{0};
  Scalar audio = Scalar{0};
  Scalar ui = Scalar{0};
  Scalar render = Scalar{0};
  Scalar total = Scalar{0};

  [[nodiscard]] Scalar stage(PipelineStage stage) const noexcept;
  [[nodiscard]] Scalar fixedUpdate() const noexcept { return physics + scripts + navigation; }
  [[nodiscard]] Scalar draw() const noexcept { return lighting + render; }
};

struct PipelineStats {
  std::uint64_t frames = 0;
  std::uint64_t fixedSteps = 0;
  std::uint64_t drawCalls = 0;
  std::uint64_t submittedCommands = 0;
  std::uint64_t culledCommands = 0;
  std::uint64_t reloads = 0;
  std::size_t entities = 0;
  std::size_t textures = 0;
  std::size_t particles = 0;
  std::size_t lights = 0;
  std::size_t scripts = 0;
  std::size_t widgets = 0;
  std::size_t assetBytes = 0;
  Scalar averageFrameTime = Scalar{0};
  Scalar averageFps = Scalar{0};
};

enum class FramePhase : std::uint8_t { Idle = 0, Fixed = 1, Update = 2, Draw = 3, Present = 4 };

struct FrameContext {
  std::uint64_t frame = 0;
  Scalar deltaTime = Scalar{0};
  Scalar fixedDeltaTime = Scalar{0};
  int fixedSteps = 0;
  Scalar totalTime = Scalar{0};
  FramePhase phase = FramePhase::Idle;
  bool paused = false;
  Scalar timeScale = Scalar{1};
};

class FrameTimer {
 public:
  void reset() noexcept;
  void tick(Scalar deltaTime) noexcept;
  [[nodiscard]] Scalar averageFrameTime() const noexcept { return average_; }
  [[nodiscard]] Scalar averageFps() const noexcept;
  [[nodiscard]] Scalar worstFrameTime() const noexcept { return worst_; }
  [[nodiscard]] std::uint64_t samples() const noexcept { return samples_; }
  [[nodiscard]] Scalar smoothed(Scalar deltaTime) const noexcept;

 private:
  Scalar average_ = Scalar{1.0f / 60.0f};
  Scalar worst_ = Scalar{0};
  std::uint64_t samples_ = 0;
};

struct PipelineCallbacks {
  std::function<void(FrameContext&)> onBeginFrame;
  std::function<void(FrameContext&)> onFixedUpdate;
  std::function<void(FrameContext&)> onUpdate;
  std::function<void(FrameContext&)> onDraw;
  std::function<void(FrameContext&)> onEndFrame;
};

class GamePipeline {
 public:
  GamePipeline();
  ~GamePipeline();
  GamePipeline(const GamePipeline&) = delete;
  GamePipeline& operator=(const GamePipeline&) = delete;

  [[nodiscard]] RenderPipelineConfig& config() noexcept { return config_; }
  [[nodiscard]] const RenderPipelineConfig& config() const noexcept { return config_; }

  [[nodiscard]] ResourceManager& resources() noexcept { return resources_; }
  [[nodiscard]] const ResourceManager& resources() const noexcept { return resources_; }
  [[nodiscard]] InputSystem& input() noexcept { return input_; }
  [[nodiscard]] ScriptSystem& scripts() noexcept { return scripts_; }
  [[nodiscard]] PhysicsSystem& physics() noexcept { return physics_; }
  [[nodiscard]] AnimationController& animation() noexcept { return animation_; }
  [[nodiscard]] AdvancedAnimator& advancedAnimation() noexcept { return advancedAnimation_; }
  [[nodiscard]] ParticleSystem& particles() noexcept { return particles_; }
  [[nodiscard]] Lighting2D& lighting() noexcept { return lighting_; }
  [[nodiscard]] AudioSystem& audio() noexcept { return audio_; }
  [[nodiscard]] UiSystem& ui() noexcept { return ui_; }
  [[nodiscard]] SceneStack& scenes() noexcept { return scenes_; }
  [[nodiscard]] LayerStack& layers() noexcept { return layers_; }
  [[nodiscard]] Camera2D& camera() noexcept { return camera_; }
  [[nodiscard]] DrawList& drawList() noexcept { return drawList_; }
  [[nodiscard]] TextureCache& textures() noexcept { return textures_; }
  [[nodiscard]] NavGrid& navigation() noexcept { return navigation_; }

  void setResolution(const Vec2& resolution);
  [[nodiscard]] Vec2 resolution() const noexcept { return config_.resolution; }

  void setPaused(bool paused) noexcept { paused_ = paused; }
  [[nodiscard]] bool paused() const noexcept { return paused_; }
  void setTimeScale(Scalar scale) noexcept;
  [[nodiscard]] Scalar timeScale() const noexcept { return timeScale_; }
  void setMaximumSubSteps(int steps) noexcept;

  void beginFrame(Scalar deltaTime);
  void fixedUpdate(Scalar fixedDelta);
  void update(Scalar deltaTime);
  void draw();
  void endFrame();
  void frame(Scalar deltaTime);

  void setCallbacks(PipelineCallbacks callbacks) { callbacks_ = std::move(callbacks); }
  [[nodiscard]] PipelineCallbacks& callbacks() noexcept { return callbacks_; }

  void setStageEnabled(PipelineStage stage, bool enabled) noexcept;
  [[nodiscard]] bool stageEnabled(PipelineStage stage) const noexcept;

  [[nodiscard]] const FrameContext& frameContext() const noexcept { return context_; }
  [[nodiscard]] const PipelineTimings& timings() const noexcept { return timings_; }
  [[nodiscard]] const PipelineStats& stats() const noexcept { return stats_; }
  [[nodiscard]] const FrameTimer& timer() const noexcept { return timer_; }
  [[nodiscard]] Scalar totalTime() const noexcept { return totalTime_; }
  [[nodiscard]] std::uint64_t frameCount() const noexcept { return context_.frame; }

  void refreshStats();
  void reset();

  [[nodiscard]] bool bindBody(const std::string& entity, std::uint32_t bodyId);
  [[nodiscard]] bool unbindBody(const std::string& entity);
  [[nodiscard]] std::uint32_t bodyFor(const std::string& entity) const;

 private:
  void registerDefaultScriptApi();
  void syncSceneToPhysics();
  void syncPhysicsToScene();

  RenderPipelineConfig config_{};
  ResourceManager resources_{};
  InputSystem input_{};
  ScriptSystem scripts_{};
  PhysicsSystem physics_{};
  AnimationController animation_{};
  AdvancedAnimator advancedAnimation_{};
  ParticleSystem particles_{ParticleSystemSettings{}};
  Lighting2D lighting_{};
  AudioSystem audio_{};
  UiSystem ui_{};
  SceneStack scenes_{};
  LayerStack layers_{};
  Camera2D camera_{};
  DrawList drawList_{};
  TextureCache textures_{};
  NavGrid navigation_{};

  PipelineCallbacks callbacks_{};
  PipelineTimings timings_{};
  PipelineStats stats_{};
  FrameTimer timer_{};
  FrameContext context_{};
  std::vector<bool> stageEnabled_{};
  std::unordered_map<std::string, std::uint32_t> bodyBindings_{};
  Scalar totalTime_ = Scalar{0};
  Scalar accumulator_ = Scalar{0};
  Scalar timeScale_ = Scalar{1};
  bool paused_ = false;
};

[[nodiscard]] const char* pipelineStageName(PipelineStage stage) noexcept;

}
