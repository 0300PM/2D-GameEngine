#include "b2d/studio/studio_bridge.hpp"

#include <algorithm>
#include <cmath>

namespace b2d::studio {

namespace {

using detail::jsonInt;
using detail::jsonText;
using detail::numberText;

[[nodiscard]] std::string sceneListPayload(const std::string& active, const std::vector<std::string>& names,
                                           const SceneFlow& flow) {
  std::string out = "{\"ok\":true,\"active\":";
  detail::str(out, active);
  out += ",\"scenes\":[";
  for (std::size_t index = 0; index < names.size(); ++index) {
    if (index > 0) out += ',';
    const SceneDefinition* definition = flow.definition(names[index]);
    out += '{';
    detail::appendString(out, "name", names[index], true);
    detail::appendString(out, "path", definition != nullptr ? definition->path : names[index] + ".scene.json", false);
    detail::appendString(out, "displayName", definition != nullptr ? definition->displayName : names[index], false);
    detail::appendBool(out, "active", names[index] == active, false);
    detail::appendBool(out, "persistent", definition != nullptr && definition->persistent, false);
    out += '}';
  }
  out += "]}";
  return out;
}

}

std::string StudioBridge::sceneList() {
  return sceneListPayload(activeScene_, sceneFlow_.sceneNames(), sceneFlow_);
}

std::string StudioBridge::sceneLoad(const std::string& payload) {
  const std::string name = jsonText(payload, "name", "");
  if (name.empty() || !sceneFlow_.hasScene(name)) return failPayload("Brak sceny: " + name);
  loadSceneIntoEditor(name);
  activeScene_ = name;
  return sceneList();
}

std::string StudioBridge::sceneSave(const std::string& payload) {
  const std::string name = jsonText(payload, "name", activeScene_);
  std::ofstream file(scenePath(name), std::ios::binary);
  if (!file) return failPayload("Nie można zapisać sceny: " + name);
  file << editor_.serializeScene().toString();
  logLine("info", "Zapisano scenę " + name);
  return okPayload();
}

std::string StudioBridge::sceneNew(const std::string& payload) {
  const std::string name = jsonText(payload, "name", "NowaScena");
  SceneDefinition definition;
  definition.name = name;
  definition.displayName = name;
  definition.path = name + ".scene.json";
  if (!sceneFlow_.registerScene(definition)) return failPayload("Scena już istnieje: " + name);
  logLine("info", "Utworzono scenę " + name);
  return sceneList();
}

std::string StudioBridge::sceneDelete(const std::string& payload) {
  const std::string name = jsonText(payload, "name", "");
  if (!sceneFlow_.unregisterScene(name)) return failPayload("Brak sceny: " + name);
  return sceneList();
}

std::string StudioBridge::hierarchy() {
  return jsonHierarchy();
}

std::string StudioBridge::entityCreate(const std::string& payload) {
  const std::string name = jsonText(payload, "name", "Obiekt");
  requestUndoSnapshot("Dodanie " + name);
  const GameObject object = scene_->create(name);
  editor_.select(object.id());
  logLine("info", "Dodano obiekt " + name);
  return "{\"ok\":true,\"id\":" + std::to_string(object.id()) + "}";
}

std::string StudioBridge::entityDelete(const std::string& payload) {
  const EntityId id = static_cast<EntityId>(jsonInt(payload, "id", 0));
  if (!world_.alive(id)) return failPayload("Brak obiektu o id " + std::to_string(id));
  requestUndoSnapshot("Usunięcie obiektu");
  world_.destroy(id);
  return okPayload();
}

std::string StudioBridge::entityUpdate(const std::string& payload) {
  const EntityId id = static_cast<EntityId>(jsonInt(payload, "id", 0));
  if (!world_.alive(id)) return failPayload("Brak obiektu o id " + std::to_string(id));
  requestUndoSnapshot("Edycja obiektu");
  Transform transform = world_.localTransform(id);
  transform.position.x = static_cast<Scalar>(jsonNumber(payload, "x", static_cast<double>(transform.position.x)));
  transform.position.y = static_cast<Scalar>(jsonNumber(payload, "y", static_cast<double>(transform.position.y)));
  world_.setLocalTransform(id, transform);
  return okPayload();
}

std::string StudioBridge::entityDuplicate(const std::string& payload) {
  const EntityId id = static_cast<EntityId>(jsonInt(payload, "id", 0));
  if (!world_.alive(id)) return failPayload("Brak obiektu o id " + std::to_string(id));
  requestUndoSnapshot("Duplikacja obiektu");
  const GameObject copy = scene_->create(world_.name(id) + " (kopia)", world_.localTransform(id));
  editor_.select(copy.id());
  return "{\"ok\":true,\"id\":" + std::to_string(copy.id()) + "}";
}

std::string StudioBridge::inspector(const std::string& payload) {
  (void)payload;
  return jsonInspector();
}

std::string StudioBridge::assetsScan(const std::string& payload) {
  (void)payload;
  return jsonAssets();
}

std::string StudioBridge::exportRun(const std::string& payload) {
  return jsonExport(payload);
}

std::string StudioBridge::saveWrite(const std::string& payload) {
  return jsonSaveWrite(payload);
}

std::string StudioBridge::saveList() {
  return jsonSaves();
}

std::string StudioBridge::crashList() {
  return jsonCrashes();
}

std::string StudioBridge::scriptCheck(const std::string& payload) {
  return jsonScriptCheck(payload);
}

std::string StudioBridge::scriptRun(const std::string& payload) {
  return jsonScript(payload);
}

std::string StudioBridge::scriptHotReload() {
  return jsonScriptHotReload();
}

std::string StudioBridge::graphCreate(const std::string& payload) {
  return jsonGraphAction(payload);
}

std::string StudioBridge::graphList() {
  return jsonGraphs();
}

std::string StudioBridge::graphAction(const std::string& payload) {
  return jsonGraphAction(payload);
}

std::string StudioBridge::shaderCreate(const std::string& payload) {
  return jsonShader(payload);
}

std::string StudioBridge::shaderCompile(const std::string& payload) {
  return jsonShader(payload);
}

std::string StudioBridge::materialCreate(const std::string& payload) {
  return jsonMaterial(payload);
}

std::string StudioBridge::materialList() {
  return jsonMaterials();
}

std::string StudioBridge::testsRun(const std::string& payload) {
  (void)payload;
  tests_.runAll();
  return jsonTests();
}

std::string StudioBridge::benchmarkRun() {
  return jsonBenchmark();
}

std::string StudioBridge::docsSearch(const std::string& payload) {
  return jsonDocsSearch(payload);
}

std::string StudioBridge::docsRender() {
  return jsonDocs();
}

std::string StudioBridge::filesList(const std::string& payload) {
  return jsonFiles(payload);
}

std::string StudioBridge::projectVersion(const std::string& payload) {
  return jsonVersion(payload);
}

std::string StudioBridge::projectBackup() {
  return jsonBackup();
}

std::string StudioBridge::networkConfig(const std::string& payload) {
  return moduleUpdate("{\"module\":\"network\",\"key\":\"" + jsonText(payload, "key", "port") + "\",\"value\":\"" +
                      jsonText(payload, "value", "27015") + "\"}");
}

std::string StudioBridge::profilerSnapshot() {
  return jsonProfiler();
}

std::string StudioBridge::perfConfig(const std::string& payload) {
  return moduleUpdate("{\"module\":\"optimization\",\"key\":\"" + jsonText(payload, "key", "targetFps") + "\",\"value\":\"" +
                      jsonText(payload, "value", "60") + "\"}");
}

std::string StudioBridge::proceduralGenerate(const std::string& payload) {
  (void)payload;
  return moduleAction("{\"module\":\"world\",\"action\":\"w.generate\"}");
}

std::string StudioBridge::terrainGenerate(const std::string& payload) {
  (void)payload;
  return moduleAction("{\"module\":\"world\",\"action\":\"w.terrain\"}");
}

std::string StudioBridge::weatherSet(const std::string& payload) {
  return moduleUpdate("{\"module\":\"world\",\"key\":\"weather.kind\",\"value\":\"" + jsonText(payload, "kind", "Rain") + "\"}");
}

std::string StudioBridge::postEffects(const std::string& payload) {
  return moduleUpdate("{\"module\":\"render\",\"key\":\"" + jsonText(payload, "key", "backend") + "\",\"value\":\"" +
                      jsonText(payload, "value", "software") + "\"}");
}

std::string StudioBridge::lightingSet(const std::string& payload) {
  return moduleUpdate("{\"module\":\"lighting\",\"key\":\"" + jsonText(payload, "key", "darkness") + "\",\"value\":\"" +
                      jsonText(payload, "value", "0.85") + "\"}");
}

std::string StudioBridge::uiTree(const std::string& payload) {
  (void)payload;
  return moduleState("ui");
}

std::string StudioBridge::tilemapState(const std::string& payload) {
  (void)payload;
  return moduleState("tilemap");
}

std::string StudioBridge::animationState(const std::string& payload) {
  (void)payload;
  return moduleState("animation");
}

std::string StudioBridge::particlesState(const std::string& payload) {
  (void)payload;
  return moduleState("particles");
}

std::string StudioBridge::gameplayState() {
  return moduleState("gameplay");
}

std::string StudioBridge::dialogueAction(const std::string& payload) {
  (void)payload;
  return moduleState("gameplay");
}

std::string StudioBridge::inputState() {
  return moduleState("input");
}

std::string StudioBridge::audioState(const std::string& payload) {
  (void)payload;
  return moduleState("audio");
}

std::string StudioBridge::navState(const std::string& payload) {
  (void)payload;
  return moduleState("ai");
}

std::string StudioBridge::timeState(const std::string& payload) {
  (void)payload;
  return moduleState("world");
}

std::string StudioBridge::platformState(const std::string& payload) {
  (void)payload;
  return moduleState("platform");
}

std::string StudioBridge::physicsState(const std::string& payload) {
  (void)payload;
  return moduleState("physics");
}

std::string StudioBridge::worldState(const std::string& payload) {
  (void)payload;
  return moduleState("world");
}

void StudioBridge::loadSceneIntoEditor(const std::string& name) {
  scene_->setName(name);
  activeScene_ = name;
  editor_.setScene(scene_.get());
}

std::string StudioBridge::scenePath(const std::string& name) const {
  return projectPath_ + "/" + name + ".scene.json";
}

std::string StudioBridge::projectRoot() const {
  return projectPath_;
}

}
