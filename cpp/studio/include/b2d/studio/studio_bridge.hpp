#pragma once

#include <chrono>
#include <memory>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "b2d/animation/animation.hpp"
#include "b2d/animation/animation_controller.hpp"
#include "b2d/animation/tween.hpp"
#include "b2d/audio/audio_manager.hpp"
#include "b2d/core/save_system.hpp"
#include "b2d/core/scheduler.hpp"
#include "b2d/debug/debug_tools.hpp"
#include "b2d/devtools/devtools.hpp"
#include "b2d/editor/editor_core.hpp"
#include "b2d/frontend/ui_system.hpp"
#include "b2d/gameplay/gameplay_system.hpp"
#include "b2d/input/input.hpp"
#include "b2d/net/network_system.hpp"
#include "b2d/perf/optimization.hpp"
#include "b2d/physics/physics_world.hpp"
#include "b2d/platform/export.hpp"
#include "b2d/platform/platform.hpp"
#include "b2d/render/lighting_system.hpp"
#include "b2d/render/particle_system.hpp"
#include "b2d/render/renderer.hpp"
#include "b2d/render/sprite_renderer.hpp"
#include "b2d/scene/game_object.hpp"
#include "b2d/scene/scene_flow.hpp"
#include "b2d/script/script_system.hpp"
#include "b2d/tilemap/tilemap_system.hpp"
#include "b2d/world/world_systems.hpp"

namespace b2d::studio {

struct LogLine {
  double time = 0.0;
  std::string level;
  std::string message;
};

struct ModuleParam {
  std::string key;
  std::string label;
  std::string type;
  std::string value;
  double minimum = 0.0;
  double maximum = 1.0;
  std::string unit;
  std::string hint;
  std::vector<std::string> options;
};

struct ModuleAction {
  std::string id;
  std::string label;
  std::string kind;
  std::string hint;
};

struct ModuleMetric {
  std::string id;
  std::string label;
  std::string value;
  std::string tone;
};

struct ModuleColumn {
  std::string key;
  std::string label;
  std::string type;
};

struct ModuleTable {
  std::string id;
  std::string title;
  std::string emptyHint;
  std::string addLabel;
  std::vector<ModuleColumn> columns;
  std::vector<std::vector<std::string>> rows;
};

struct ModuleSection {
  std::string id;
  std::string title;
  std::string hint;
  std::vector<ModuleParam> params;
};

struct ModuleTab {
  std::string id;
  std::string label;
  std::vector<ModuleSection> sections;
  std::vector<ModuleAction> actions;
  std::vector<ModuleMetric> metrics;
  std::vector<std::string> notes;
  bool hasTable = false;
  ModuleTable table;
};

struct ModuleView {
  std::string id;
  std::string title;
  std::string group;
  std::string summary;
  std::string api;
  std::string icon;
  std::vector<ModuleTab> tabs;
};

std::string failPayload(const std::string& message);
std::string okPayload();

std::string encodeModules(const std::vector<ModuleView>& views);
std::string encodeState(const std::string& moduleId, const std::vector<ModuleParam>& params,
                        const std::vector<ModuleMetric>& metrics, const std::vector<std::vector<std::string>>& rows,
                        const std::vector<std::string>& notes);

class StudioBridge {
 public:
  StudioBridge();

  [[nodiscard]] std::string dispatch(const std::string& command, const std::string& payload);
  [[nodiscard]] std::string frame(double deltaTime);
  [[nodiscard]] std::string metrics();

  [[nodiscard]] std::string info() const;
  [[nodiscard]] std::string modules();
  [[nodiscard]] std::string moduleState(const std::string& moduleId);
  [[nodiscard]] std::string moduleAction(const std::string& payload);
  [[nodiscard]] std::string moduleUpdate(const std::string& payload);

  [[nodiscard]] std::string sceneList();
  [[nodiscard]] std::string sceneLoad(const std::string& payload);
  [[nodiscard]] std::string sceneSave(const std::string& payload);
  [[nodiscard]] std::string sceneNew(const std::string& payload);
  [[nodiscard]] std::string sceneDelete(const std::string& payload);

  [[nodiscard]] std::string hierarchy();
  [[nodiscard]] std::string entityCreate(const std::string& payload);
  [[nodiscard]] std::string entityDelete(const std::string& payload);
  [[nodiscard]] std::string entityUpdate(const std::string& payload);
  [[nodiscard]] std::string entityDuplicate(const std::string& payload);
  [[nodiscard]] std::string inspector(const std::string& payload);
  [[nodiscard]] std::string undo();
  [[nodiscard]] std::string redo();

  [[nodiscard]] std::string assetsScan(const std::string& payload);
  [[nodiscard]] std::string exportRun(const std::string& payload);
  [[nodiscard]] std::string saveWrite(const std::string& payload);
  [[nodiscard]] std::string saveList();
  [[nodiscard]] std::string crashList();

  [[nodiscard]] std::string scriptCheck(const std::string& payload);
  [[nodiscard]] std::string scriptRun(const std::string& payload);
  [[nodiscard]] std::string scriptHotReload();

  [[nodiscard]] std::string graphCreate(const std::string& payload);
  [[nodiscard]] std::string graphList();
  [[nodiscard]] std::string graphAction(const std::string& payload);

  [[nodiscard]] std::string shaderCreate(const std::string& payload);
  [[nodiscard]] std::string shaderCompile(const std::string& payload);
  [[nodiscard]] std::string materialCreate(const std::string& payload);
  [[nodiscard]] std::string materialList();

  [[nodiscard]] std::string testsRun(const std::string& payload);
  [[nodiscard]] std::string benchmarkRun();
  [[nodiscard]] std::string docsSearch(const std::string& payload);
  [[nodiscard]] std::string docsRender();

  [[nodiscard]] std::string filesList(const std::string& payload);
  [[nodiscard]] std::string projectVersion(const std::string& payload);
  [[nodiscard]] std::string projectBackup();

  [[nodiscard]] std::string networkConfig(const std::string& payload);
  [[nodiscard]] std::string profilerSnapshot();
  [[nodiscard]] std::string perfConfig(const std::string& payload);

  [[nodiscard]] std::string proceduralGenerate(const std::string& payload);
  [[nodiscard]] std::string terrainGenerate(const std::string& payload);
  [[nodiscard]] std::string weatherSet(const std::string& payload);
  [[nodiscard]] std::string postEffects(const std::string& payload);
  [[nodiscard]] std::string lightingSet(const std::string& payload);

  [[nodiscard]] std::string uiTree(const std::string& payload);
  [[nodiscard]] std::string tilemapState(const std::string& payload);
  [[nodiscard]] std::string animationState(const std::string& payload);
  [[nodiscard]] std::string particlesState(const std::string& payload);
  [[nodiscard]] std::string gameplayState();
  [[nodiscard]] std::string dialogueAction(const std::string& payload);
  [[nodiscard]] std::string inputState();
  [[nodiscard]] std::string audioState(const std::string& payload);
  [[nodiscard]] std::string navState(const std::string& payload);
  [[nodiscard]] std::string timeState(const std::string& payload);
  [[nodiscard]] std::string platformState(const std::string& payload);
  [[nodiscard]] std::string physicsState(const std::string& payload);
  [[nodiscard]] std::string worldState(const std::string& payload);
  [[nodiscard]] std::string state(const std::string& moduleId);
  [[nodiscard]] std::vector<ModuleView> buildModules();
  [[nodiscard]] std::vector<ModuleParam> collectParams(const std::string& moduleId);
  [[nodiscard]] std::vector<ModuleMetric> collectMetrics(const std::string& moduleId);
  [[nodiscard]] std::vector<std::vector<std::string>> collectRows(const std::string& moduleId);
  [[nodiscard]] std::vector<std::string> collectNotes(const std::string& moduleId);
  [[nodiscard]] std::string applyUpdate(const std::string& moduleId, const std::string& key, const std::string& value);
  [[nodiscard]] std::string applyAction(const std::string& moduleId, const std::string& actionId);
  [[nodiscard]] std::string applyTableAction(const std::string& moduleId, const std::string& action,
                                             const std::string& rowId, const std::string& field,
                                             const std::string& value);
  void logLine(const std::string& level, const std::string& message);

  [[nodiscard]] const std::vector<LogLine>& console() const noexcept { return console_; }
  [[nodiscard]] std::string version() const;
  [[nodiscard]] std::string consoleJson() const;

 private:
  struct UndoSnapshot {
    std::string label;
    SaveValue scene;
    std::size_t objects = 0;
  };

  void buildDefaultInputProfile();
  void seedDebugConsole();
  void registerDefaultDevtools();
  void requestUndoSnapshot(const std::string& label);
  void loadSceneIntoEditor(const std::string& name);
  [[nodiscard]] double clampedFps() const;
  [[nodiscard]] std::string scenePath(const std::string& name) const;
  [[nodiscard]] std::string projectRoot() const;

  std::chrono::time_point<std::chrono::steady_clock> clockStarted_;
  std::vector<LogLine> console_;
  std::uint64_t frames_ = 0;
  double totalTime_ = 0.0;

  World world_;
  PhysicsWorld physics_;
  PhysicsSystem physicsSystem_;
  InputManager input_;
  AudioManager audio_;
  NullAudioBackend audioBackend_{};
  TweenManager tweens_;
  AnimationLibrary animationLibrary_;
  Animator animator_{animationLibrary_};
  AnimationController animationController_;
  SkeletonAnimator skeleton_;
  ParticleSystem particles_;
  ParticleEmitter emitter_;
  LightingSystem lighting_;
  LightingSettings lightingSettings_{};
  NavGrid navigation_;
  NavGridSettings navSettings_{};
  GameplayContext gameplay_;
  NetworkContext network_;
  SceneManager sceneManager_;
  SceneFlow sceneFlow_;
  std::unique_ptr<Scene> scene_ = std::make_unique<Scene>();
  SceneEditor editor_;
  ScriptSystem scriptSystem_;
  Tilemap tilemap_;
  Tileset tileset_;
  UiDocument ui_;
  DevTools devtools_;
  WorldSystems worldSystems_{};
  ProceduralSettings proceduralSettings_{};
  TerrainSettings terrainSettings_{};
  NetworkSession session_;
  SaveGameSystem saves_;
  CheckpointSystem checkpoints_;
  DebugConsole debugConsole_;
  DebugDraw debugDraw_;
  CpuProfiler cpuProfiler_;
  GpuProfiler gpuProfiler_;
  MemoryMonitor memory_;
  FrameTimeMonitor frameTime_;
  PerformanceMonitor perf_;
  FrameTimer fixedTimer_;
  FrameLimiter limiter_;
  ThreadPool threadPool_;
  ObjectPool<DrawCommand> pool_;
  TextureAtlas atlas_;
  QuadTree quadTree_{Rect{-4096, -4096, 8192, 8192}};
  DrawList drawList_;
  Camera2D camera_;
  Scheduler scheduler_;
  BackupManager backups_;
  ProjectVersionControl versions_;
  HotReloader hotReloader_;
  CrashReporter crashes_;
  ApiDocumentation docs_;
  ShaderEditor shaders_;
  MaterialLibrary materials_;
  NodeGraph graph_{"PlayerGraph"};
  TestRunner tests_;
  IntegrationSuite integration_;
  BenchmarkSystem benchmarks_;
  ExportPipeline exporter_;
  ResolutionManager resolutions_{};

  std::string activeScene_ = "Untitled";
  std::string projectPath_ = "projects/demo";
  std::string graphJson_ = "{\"nodes\":[],\"links\":[]}";
  Resolution resolution_{1280, 720, 60};
  ScaleMode scaleMode_ = ScaleMode::Fit;
  std::string renderBackend_ = "software";
  bool fullscreen_ = false;
  bool vsync_ = true;
  int targetFps_ = 60;
  bool limitFps_ = true;
  std::vector<UndoSnapshot> undo_;
  std::vector<UndoSnapshot> redo_;
};

}
