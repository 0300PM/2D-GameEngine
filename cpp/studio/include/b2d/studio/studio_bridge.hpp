#pragma once

#include <chrono>
#include <memory>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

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
#include "b2d/ai/navigation.hpp"
#include "b2d/ai/behavior_tree.hpp"
#include "b2d/animation/advanced_animation.hpp"
#include "b2d/net/network_system.hpp"
#include "b2d/perf/optimization.hpp"
#include "b2d/physics/physics_world.hpp"
#include "b2d/core/game_save.hpp"
#include "b2d/platform/export.hpp"
#include "b2d/platform/platform.hpp"
#include "b2d/scene/game_object.hpp"
#include "b2d/render/lighting.hpp"
#include "b2d/render/lighting_system.hpp"
#include "b2d/render/particle_system.hpp"
#include "b2d/render/renderer.hpp"
#include "b2d/render/sprite_renderer.hpp"
#include "b2d/scene/scene_flow.hpp"
#include "b2d/scene/scene_manager.hpp"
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
std::string encodeModules(const std::vector<ModuleView>& views, const std::string& activeScene);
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
  [[nodiscard]] std::string jsonError(const std::string& command) const;
  [[nodiscard]] std::string jsonUnknown(const std::string& command) const;
  [[nodiscard]] std::string jsonUndo(const std::string& label) const;
  [[nodiscard]] std::string jsonSceneList() const;
  [[nodiscard]] std::string jsonHierarchy() const;
  [[nodiscard]] std::string jsonInspector() const;
  [[nodiscard]] std::string jsonAssets() const;
  [[nodiscard]] std::string jsonSaves() const;
  [[nodiscard]] std::string jsonCrashes() const;
  [[nodiscard]] std::string jsonGraphs() const;
  [[nodiscard]] std::string jsonMaterials() const;
  [[nodiscard]] std::string jsonDocs() const;
  [[nodiscard]] std::string jsonTests() const;
  [[nodiscard]] std::string jsonBenchmark();
  [[nodiscard]] std::string jsonProfiler();
  [[nodiscard]] std::string jsonExport(const std::string& payload);
  [[nodiscard]] std::string jsonScript(const std::string& payload);
  [[nodiscard]] std::string jsonFiles(const std::string& payload);
  [[nodiscard]] std::string jsonDocsSearch(const std::string& payload) const;
  [[nodiscard]] std::string jsonGraphAction(const std::string& payload);
  [[nodiscard]] std::string jsonShader(const std::string& payload);
  [[nodiscard]] std::string jsonMaterial(const std::string& payload);
  [[nodiscard]] std::string jsonVersion(const std::string& payload);
  [[nodiscard]] std::string jsonBackup();
  [[nodiscard]] std::string jsonSaveWrite(const std::string& payload);
  [[nodiscard]] std::string jsonScriptCheck(const std::string& payload);
  [[nodiscard]] std::string jsonScriptHotReload();
  [[nodiscard]] std::string jsonEntity(const std::string& payload);
  [[nodiscard]] std::string jsonEntityDelete(const std::string& payload);
  [[nodiscard]] std::string jsonEntityUpdate(const std::string& payload);
  [[nodiscard]] std::string jsonEntityDuplicate(const std::string& payload);
  [[nodiscard]] std::string jsonSceneNew(const std::string& payload);
  [[nodiscard]] std::string jsonSceneLoad(const std::string& payload);
  [[nodiscard]] std::string jsonSceneSave(const std::string& payload);
  [[nodiscard]] std::string jsonSceneDelete(const std::string& payload);
  [[nodiscard]] std::string jsonModuleAction(const std::string& payload);
  [[nodiscard]] std::string jsonModuleUpdate(const std::string& payload);
  [[nodiscard]] std::string jsonModuleState(const std::string& payload);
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

  b2d::World world_;
  b2d::PhysicsWorld physics_;
  b2d::PhysicsSystem physicsSystem_;
  b2d::InputManager input_;
  b2d::AudioManager audio_;
  b2d::NullAudioBackend audioBackend_{};
  b2d::TweenManager tweens_;
  b2d::AnimationLibrary animationLibrary_;
  b2d::Animator animator_;
  b2d::AnimationController animationController_;
  b2d::SkeletonAnimator skeleton_;
  b2d::ParticleSystem particles_;
  b2d::Lighting2D lighting_;
  b2d::LightingSettings lightingSettings_{};
  b2d::NavGrid navigation_;
  b2d::NavGridSettings navSettings_{};
  b2d::GameplayContext gameplay_;
  b2d::NetworkContext network_;
  b2d::SceneManager sceneManager_;
  b2d::SceneFlow sceneFlow_;
  std::unique_ptr<b2d::Scene> scene_ = std::make_unique<b2d::Scene>();
  b2d::SceneEditor editor_;
  b2d::CommandHistory history_;
  b2d::ScriptSystem scriptSystem_;
  b2d::Tilemap tilemap_;
  b2d::Tileset tileset_;
  b2d::UiDocument ui_;
  b2d::DevTools devtools_;
  b2d::WorldSystems worldSystems_{};
  b2d::ProceduralSettings proceduralSettings_{};
  b2d::TerrainSettings terrainSettings_{};
  b2d::NetworkSession session_;
  b2d::SaveGameSystem saves_;
  b2d::CheckpointSystem checkpoints_;
  b2d::DebugConsole debugConsole_;
  b2d::DebugDraw debugDraw_;
  b2d::CpuProfiler cpuProfiler_;
  b2d::GpuProfiler gpuProfiler_;
  b2d::MemoryMonitor memory_;
  b2d::FrameTimeMonitor frameTime_;
  b2d::PerformanceMonitor perf_;
  b2d::FrameTimer fixedTimer_;
  b2d::FrameLimiter limiter_;
  b2d::ThreadPool threadPool_;
  b2d::QuadTree quadTree_;
  b2d::DrawList drawList_;
  b2d::Camera2D camera_;
  b2d::Scheduler scheduler_;
  b2d::BackupManager backups_;
  b2d::ProjectVersionControl versions_;
  b2d::HotReloader hotReloader_;
  b2d::CrashReporter crashes_;
  b2d::ApiDocumentation docs_;
  b2d::ShaderEditor shaders_;
  b2d::MaterialLibrary materials_;
  b2d::NodeGraph graph_{"PlayerGraph"};
  b2d::TestRunner tests_;
  b2d::IntegrationSuite integration_;
  b2d::BenchmarkSystem benchmarks_;
  b2d::ExportPipeline exporter_;
  b2d::ResolutionManager resolutions_{};

  std::string activeScene_ = "Untitled";
  std::string projectPath_ = "projects/demo";
  std::string graphJson_ = "{\"nodes\":[],\"links\":[]}";
  b2d::Resolution resolution_{1280, 720, 60};
  b2d::ScaleMode scaleMode_ = b2d::ScaleMode::Fit;
  std::string renderBackend_ = "software";
  bool fullscreen_ = false;
  bool vsync_ = true;
  int targetFps_ = 60;
  bool limitFps_ = true;
  std::vector<UndoSnapshot> undo_;
  std::vector<UndoSnapshot> redo_;
};

}
