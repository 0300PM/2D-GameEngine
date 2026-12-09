#include "b2d/studio/studio_bridge.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "b2d/animation/advanced_animation.hpp"
#include "b2d/animation/animation.hpp"
#include "b2d/animation/animation_controller.hpp"
#include "b2d/animation/easing.hpp"
#include "b2d/audio/audio_manager.hpp"
#include "b2d/core/save_system.hpp"
#include "b2d/core/scheduler.hpp"
#include "b2d/debug/debug_tools.hpp"
#include "b2d/devtools/devtools.hpp"
#include "b2d/ecs/world.hpp"
#include "b2d/editor/editor_core.hpp"
#include "b2d/frontend/ui_system.hpp"
#include "b2d/gameplay/gameplay_system.hpp"
#include "b2d/input/input.hpp"
#include "b2d/net/network_system.hpp"
#include "b2d/perf/optimization.hpp"
#include "b2d/physics/physics_world.hpp"
#include "b2d/platform/export.hpp"
#include "b2d/platform/platform.hpp"
#include "b2d/render/lighting.hpp"
#include "b2d/render/particle_system.hpp"
#include "b2d/render/sprite_renderer.hpp"
#include "b2d/script/script_system.hpp"
#include "b2d/tilemap/tilemap_system.hpp"
#include "b2d/world/world_systems.hpp"

namespace b2d::studio {
namespace {

using Clock = std::chrono::steady_clock;

constexpr double frameBudget = 1.0 / 60.0;

[[nodiscard]] double secondsSince(const Clock::time_point& start) {
  return std::chrono::duration<double>(Clock::now() - start).count();
}

[[nodiscard]] int toInt(Scalar value) {
  return static_cast<int>(std::lround(static_cast<double>(value)));
}

[[nodiscard]] Scalar toScalar(int value) {
  return static_cast<Scalar>(value);
}

[[nodiscard]] ScriptDescriptor makeDescriptor(const std::string& name, const std::string& description) {
  ScriptDescriptor descriptor;
  descriptor.name = name;
  descriptor.source = description;
  descriptor.language = ScriptLanguage::Lua;
  return descriptor;
}

}

StudioBridge::StudioBridge()
    : quadTree_(b2d::Aabb{b2d::Vec2{-4096.0f, -4096.0f}, b2d::Vec2{4096.0f, 4096.0f}}, 6, 8),
      devtools_(b2d::DevToolsSettings{}),
      clockStarted_(Clock::now()) {
  animator_.setLibrary(&animationLibrary_);
  audio_.setBackend(&audioBackend_);
  audio_.registerTone("ui-click", 880.0, 0.08, Scalar{0.4f});
  audio_.registerTone("ui-confirm", 660.0, 0.12, Scalar{0.5f});
  audio_.registerNoise("impact", 0.18, Scalar{0.35f});
  audio_.registerTone("music-theme", 220.0, 2.4, Scalar{0.6f});
  navigation_.resize(navSettings_);
  worldSystems_.procedural().setSettings(proceduralSettings_);
  worldSystems_.terrain().setSettings(terrainSettings_);
  lighting_.configure(lightingSettings_);
  ui_.setResolution(Vec2{toScalar(resolution_.width), toScalar(resolution_.height)});
  scriptSystem_.setHotReload(true);
  scriptSystem_.setOnError([this](std::uint32_t id, const std::string& message) {
    const ScriptInstance* instance = scriptSystem_.script(id);
    logLine("error", "Skrypt " + (instance != nullptr ? instance->name : std::to_string(id)) + ": " + message);
  });
  scriptSystem_.addComponent(makeDescriptor("Damageable", "Apply damage and react to hits"));
  scriptSystem_.addComponent(makeDescriptor("Patrol", "Walk between waypoints"));
  scriptSystem_.addComponent(makeDescriptor("Pickup", "Collect an item on overlap"));
  buildDefaultInputProfile();
  seedDebugConsole();
}

void StudioBridge::buildDefaultInputProfile() {
  input_.bindActionKeys("MoveLeft", {b2d::KeyCode::A, b2d::KeyCode::Left});
  input_.bindActionKeys("MoveRight", {b2d::KeyCode::D, b2d::KeyCode::Right});
  input_.bindActionKeys("MoveUp", {b2d::KeyCode::W, b2d::KeyCode::Up});
  input_.bindActionKeys("MoveDown", {b2d::KeyCode::S, b2d::KeyCode::Down});
  input_.bindActionKeys("Jump", {KeyCode::Space});
  input_.bindActionMouse("Attack", {MouseButton::Left});
  input_.bindActionGamepad("Attack", {GamepadButton::A});
  input_.bindActionKeys("Interact", {KeyCode::E});
  input_.bindActionKeys("Pause", {KeyCode::Escape});
}

void StudioBridge::seedDebugConsole() {
  debugConsole_.info("Studio bridge gotowy");
  debugConsole_.info("Wersja: " + version());
}

std::string StudioBridge::version() const {
  return "B2D Studio 2.0.0";
}

void StudioBridge::logLine(const std::string& level, const std::string& message) {
  const double stamp = secondsSince(clockStarted_);
  console_.push_back(LogLine{stamp, level, message});
  if (console_.size() > 400u) console_.erase(console_.begin());
}

std::string StudioBridge::dispatch(const std::string& command, const std::string& payload) {
  if (command == "studio_info") return info();
  if (command == "editor_modules") return modules();
  if (command == "module_state") return moduleState(payload);
  if (command == "module_action") return moduleAction(payload);
  if (command == "module_update") return moduleUpdate(payload);
  if (command == "scene_list") return sceneList();
  if (command == "scene_load") return sceneLoad(payload);
  if (command == "scene_save") return sceneSave(payload);
  if (command == "scene_new") return sceneNew(payload);
  if (command == "scene_delete") return sceneDelete(payload);
  if (command == "hierarchy") return hierarchy();
  if (command == "entity_create") return entityCreate(payload);
  if (command == "entity_delete") return entityDelete(payload);
  if (command == "entity_update") return entityUpdate(payload);
  if (command == "entity_duplicate") return entityDuplicate(payload);
  if (command == "inspector") return inspector(payload);
  if (command == "undo") return undo();
  if (command == "redo") return redo();
  if (command == "assets_scan") return assetsScan(payload);
  if (command == "export_run") return exportRun(payload);
  if (command == "save_write") return saveWrite(payload);
  if (command == "save_list") return saveList();
  if (command == "crash_list") return crashList();
  if (command == "script_check") return scriptCheck(payload);
  if (command == "script_run") return scriptRun(payload);
  if (command == "script_hot_reload") return scriptHotReload();
  if (command == "graph_create") return graphCreate(payload);
  if (command == "graph_list") return graphList();
  if (command == "graph_action") return graphAction(payload);
  if (command == "shader_create") return shaderCreate(payload);
  if (command == "shader_compile") return shaderCompile(payload);
  if (command == "material_create") return materialCreate(payload);
  if (command == "material_list") return materialList();
  if (command == "tests_run") return testsRun(payload);
  if (command == "benchmark_run") return benchmarkRun();
  if (command == "docs_search") return docsSearch(payload);
  if (command == "docs_render") return docsRender();
  if (command == "files_list") return filesList(payload);
  if (command == "project_version") return projectVersion(payload);
  if (command == "project_backup") return projectBackup();
  if (command == "network_config") return networkConfig(payload);
  if (command == "profiler_snapshot") return profilerSnapshot();
  if (command == "perf_config") return perfConfig(payload);
  if (command == "procedural_generate") return proceduralGenerate(payload);
  if (command == "terrain_generate") return terrainGenerate(payload);
  if (command == "weather_set") return weatherSet(payload);
  if (command == "post_effects") return postEffects(payload);
  if (command == "lighting_set") return lightingSet(payload);
  if (command == "ui_tree") return uiTree(payload);
  if (command == "tilemap_state") return tilemapState(payload);
  if (command == "animation_state") return animationState(payload);
  if (command == "particles_state") return particlesState(payload);
  if (command == "gameplay_state") return gameplayState();
  if (command == "dialogue_action") return dialogueAction(payload);
  if (command == "input_state") return inputState();
  if (command == "audio_state") return audioState(payload);
  if (command == "nav_state") return navState(payload);
  if (command == "time_state") return timeState(payload);
  if (command == "platform_state") return platformState(payload);
  if (command == "physics_state") return physicsState(payload);
  if (command == "world_state") return worldState(payload);
  return failPayload("Nieznana komenda: " + command);
}

std::string StudioBridge::info() const {
  std::ostringstream out;
  out << "{\"ok\":true,\"version\":\"" << version() << "\",\"backend\":\"native-bridge\",\"console\":"
      << console_.size() << ",\"uptime\":" << secondsSince(clockStarted_) << "}";
  return out.str();
}

std::string StudioBridge::frame(double deltaTime) {
  const double clamped = std::clamp(deltaTime, 0.0, 0.25);
  const Scalar step = static_cast<Scalar>(clamped);

  ++frames_;
  totalTime_ += clamped;

  audio_.update(clamped);
  scheduler_.update(clamped);
  input_.update();

  world_.forEach([this, step](EntityId id, Entity& entity) {
    (void)entity;
    const Transform& transform = world_.localTransform(id);
    if (transform.position.x > 4096 || transform.position.x < -4096) {
      world_.setPosition(id, 0, static_cast<Scalar>(transform.position.y));
    }
  });
  world_.destroyQueued();
  worldSystems_.update(step);
  scriptSystem_.update(clamped);
  gameplay_.statusEffects.update(clamped);
  gameplay_.buffs.update(clamped);
  gameplay_.cooldowns.update(clamped);
  tweens_.update(clamped);
  animator_.update(clamped);
  particles_.update(step);
  session_.update(clamped);

  frameTime_.advance(clamped);
  perf_.beginFrame();
  perf_.addSample("update", clamped);
  perf_.endFrame();

  const std::size_t commands = drawList_.size();
  drawList_.clear();
  std::ostringstream out;
  out << "{\"ok\":true,\"frame\":" << frames_ << ",\"commands\":" << commands << ",\"delta\":" << clamped << "}";
  return out.str();
}

std::string StudioBridge::metrics() {
  std::ostringstream out;
  out << "{\"ok\":true,\"fps\":" << clampedFps() << ",\"frameMs\":" << frameTime_.stats().delta * 1000.0
      << ",\"averageMs\":" << perf_.averageFrame() * 1000.0 << ",\"worstMs\":" << perf_.worstFrame() * 1000.0
      << ",\"frames\":" << frames_ << ",\"entities\":" << world_.count() << ",\"drawCalls\":" << drawList_.size()
      << ",\"culled\":" << perf_.culled() << ",\"batches\":" << perf_.batches()
      << ",\"memoryKb\":" << static_cast<double>(memory_.current() / 1024u) << ",\"overBudget\":" << perf_.overBudget()
      << ",\"time\":\"" << worldSystems_.clock().now().toString() << "\"}";
  return out.str();
}

double StudioBridge::clampedFps() const {
  const double delta = frameTime_.stats().delta;
  if (delta <= 0.0) return 0.0;
  return std::min(1000.0, 1.0 / delta);
}

void StudioBridge::requestUndoSnapshot(const std::string& label) {
  undo_.push_back(UndoSnapshot{label, editor_.serializeScene(), world_.count()});
  if (undo_.size() > 64u) undo_.erase(undo_.begin());
  redo_.clear();
}

std::string StudioBridge::undo() {
  if (undo_.empty()) return failPayload("Brak operacji do cofniecia");
  UndoSnapshot snapshot = undo_.back();
  undo_.pop_back();
  redo_.push_back(UndoSnapshot{snapshot.label, editor_.serializeScene(), world_.count()});
  editor_.applyScene(snapshot.scene);
  logLine("info", "Cofnięto: " + snapshot.label);
  return "{\"ok\":true,\"label\":\"" + snapshot.label + "\"}";
}

std::string StudioBridge::redo() {
  if (redo_.empty()) return failPayload("Brak operacji do ponowienia");
  UndoSnapshot snapshot = redo_.back();
  redo_.pop_back();
  undo_.push_back(UndoSnapshot{snapshot.label, editor_.serializeScene(), world_.count()});
  editor_.applyScene(snapshot.scene);
  logLine("info", "Ponowiono: " + snapshot.label);
  return "{\"ok\":true,\"label\":\"" + snapshot.label + "\"}";
}

}
