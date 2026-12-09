#include "b2d/studio/studio_bridge.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "b2d/animation/easing.hpp"
#include "b2d/core/save_system.hpp"

namespace b2d::studio {

using detail::appendBool;
using detail::appendInt;
using detail::appendNumber;
using detail::appendString;
using detail::appendStringList;
using detail::boolText;
using detail::key;
using detail::numberText;
using detail::quoted;
using detail::str;
using detail::jsonInt;
using detail::jsonNumber;
using detail::jsonText;

namespace {

[[nodiscard]] std::string hexOf(const Color& color) {
  return detail::colorHex(color);
}

[[nodiscard]] std::string transformJson(const Transform& transform) {
  std::string out = "{";
  appendNumber(out, "x", static_cast<double>(transform.position.x), true);
  appendNumber(out, "y", static_cast<double>(transform.position.y), false);
  appendNumber(out, "rotation", static_cast<double>(transform.rotation), false);
  appendNumber(out, "scaleX", static_cast<double>(transform.scale.x), false);
  appendNumber(out, "scaleY", static_cast<double>(transform.scale.y), false);
  out += '}';
  return out;
}

[[nodiscard]] std::string stringListJson(const std::vector<std::string>& values) {
  std::string out = "[";
  for (std::size_t index = 0; index < values.size(); ++index) {
    if (index > 0) out += ',';
    str(out, values[index]);
  }
  out += ']';
  return out;
}

}

std::string StudioBridge::jsonError(const std::string& command) const {
  return failPayload("Komenda nie powiodła się: " + command);
}

std::string StudioBridge::jsonUnknown(const std::string& command) const {
  return failPayload("Nieznana komenda: " + command);
}

std::string StudioBridge::jsonUndo(const std::string& label) const {
  std::string out = "{\"ok\":true,\"label\":";
  str(out, label);
  out += '}';
  return out;
}

std::string StudioBridge::jsonSceneList() const {
  std::string out = "{\"ok\":true,\"active\":";
  str(out, activeScene_);
  out += ",\"scenes\":[";
  const std::vector<std::string> names = sceneFlow_.sceneNames();
  for (std::size_t index = 0; index < names.size(); ++index) {
    if (index > 0) out += ',';
    const SceneDefinition* definition = sceneFlow_.definition(names[index]);
    out += '{';
    appendString(out, "name", names[index], true);
    appendString(out, "path", definition != nullptr ? definition->path : names[index] + ".scene.json", false);
    appendString(out, "displayName", definition != nullptr ? definition->displayName : names[index], false);
    appendBool(out, "active", names[index] == activeScene_, false);
    appendBool(out, "persistent", definition != nullptr && definition->persistent, false);
    appendString(out, "background", hexOf(definition != nullptr ? definition->background : Color::rgb(0x0b1016)), false);
    out += '}';
  }
  out += "]}";
  return out;
}

std::string StudioBridge::jsonHierarchy() const {
  std::string out = "{\"ok\":true,\"scene\":";
  str(out, activeScene_);
  out += ",\"nodes\":[";
  bool first = true;
  world_.forEach([this, &out, &first](EntityId id, Entity& entity) {
    (void)entity;
    const Transform& transform = world_.localTransform(id);
    if (!first) out += ',';
    first = false;
    out += '{';
    appendInt(out, "id", static_cast<long long>(id), true);
    appendString(out, "name", world_.name(id), false);
    appendString(out, "tags", stringListJson(world_.tags(id)), false);
    appendBool(out, "active", world_.active(id), false);
    appendBool(out, "visible", world_.visible(id), false);
    appendBool(out, "selected", editor_.isSelected(id), false);
    out += ",\"transform\":";
    out += transformJson(transform);
    out += '}';
  });
  out += "],";
  appendInt(out, "count", static_cast<long long>(world_.count()), false);
  out += '}';
  return out;
}

std::string StudioBridge::jsonInspector() const {
  const std::vector<EntityId> selection = editor_.selection();
  const EntityId id = selection.empty() ? nullEntity : selection.front();
  std::string out = "{\"ok\":true,\"id\":";
  out += std::to_string(id);
  out += ",\"valid\":";
  out += world_.alive(id) ? "true" : "false";
  if (!world_.alive(id)) {
    out += ",\"name\":\"\",\"fields\":[]}";
    return out;
  }
  appendString(out, "name", world_.name(id), false);
  appendBool(out, "active", world_.active(id), false);
  appendBool(out, "visible", world_.visible(id), false);
  appendString(out, "tags", stringListJson(world_.tags(id)), false);
  out += ",\"transform\":";
  out += transformJson(world_.localTransform(id));
  out += ",\"fields\":[";
  bool first = true;
  const auto push = [&out, &first](const std::string& label, const std::string& value, bool editable) {
    if (!first) out += ',';
    first = false;
    out += '{';
    appendString(out, "label", label, true);
    appendString(out, "value", value, false);
    appendBool(out, "editable", editable, false);
    out += '}';
  };
  push("Pozycja", numberText(static_cast<double>(world_.localTransform(id).position.x), 2) + " / " +
                     numberText(static_cast<double>(world_.localTransform(id).position.y), 2), false);
  push("Rotacja", numberText(static_cast<double>(world_.localTransform(id).rotation), 3), false);
  push("Skala", numberText(static_cast<double>(world_.localTransform(id).scale.x), 2) + " / " +
                    numberText(static_cast<double>(world_.localTransform(id).scale.y), 2), false);
  push("Tagów", std::to_string(world_.tags(id).size()), false);
  push("Grup", std::to_string(world_.groups(id).size()), false);
  out += "],\"scripts\":[";
  bool firstScript = true;
  for (const std::uint32_t scriptId : scriptSystem_.scriptIds()) {
    const ScriptInstance* instance = scriptSystem_.script(scriptId);
    if (instance == nullptr) continue;
    if (instance->entity != world_.name(id)) continue;
    if (!firstScript) out += ',';
    firstScript = false;
    out += '{';
    appendInt(out, "id", static_cast<long long>(scriptId), true);
    appendString(out, "name", instance->name, false);
    appendString(out, "language", scriptLanguageName(instance->language), false);
    appendString(out, "state", scriptStateName(instance->state), false);
    out += '}';
  }
  out += "]}";
  return out;
}

std::string StudioBridge::jsonAssets() const {
  const std::vector<ProjectFileEntry> files = devtools_.files().all();
  std::string out = "{\"ok\":true,\"root\":";
  str(out, projectPath_);
  out += ",\"files\":[";
  for (std::size_t index = 0; index < files.size(); ++index) {
    if (index > 0) out += ',';
    out += '{';
    appendString(out, "path", files[index].path, true);
    appendString(out, "kind", files[index].kind, false);
    appendInt(out, "bytes", static_cast<long long>(files[index].size), false);
    appendBool(out, "dirty", files[index].dirty, false);
    out += '}';
  }
  out += "],";
  appendInt(out, "count", static_cast<long long>(files.size()), false);
  appendInt(out, "bytes", static_cast<long long>(devtools_.files().totalBytes()), false);
  out += '}';
  return out;
}

std::string StudioBridge::jsonSaves() const {
  std::string out = "{\"ok\":true,\"slots\":[";
  const auto slots = saves_.slots();
  for (std::size_t index = 0; index < slots.size(); ++index) {
    if (index > 0) out += ',';
    out += '{';
    appendString(out, "id", slots[index].id, true);
    appendString(out, "label", slots[index].label, false);
    appendNumber(out, "timestamp", slots[index].timestamp, false);
    out += '}';
  }
  out += "],";
  appendInt(out, "checkpoints", static_cast<long long>(checkpoints_.count()), false);
  out += '}';
  return out;
}

std::string StudioBridge::jsonCrashes() const {
  std::string out = "{\"ok\":true,\"crashes\":[";
  const auto reports = crashes_.reports();
  for (std::size_t index = 0; index < reports.size(); ++index) {
    if (index > 0) out += ',';
    out += '{';
    appendString(out, "id", reports[index].id, true);
    appendString(out, "message", reports[index].message, false);
    appendString(out, "stack", reports[index].stack, false);
    appendNumber(out, "timestamp", reports[index].timestamp, false);
    out += '}';
  }
  out += "]}";
  return out;
}

std::string StudioBridge::jsonGraphs() const {
  std::string out = "{\"ok\":true,\"nodes\":[";
  bool first = true;
  for (const NodeDefinition& node : graph_.nodes()) {
    if (!first) out += ',';
    first = false;
    out += '{';
    appendInt(out, "id", static_cast<long long>(node.id), true);
    appendString(out, "title", node.title, false);
    appendString(out, "category", node.category, false);
    appendNumber(out, "x", static_cast<double>(node.position.x), false);
    appendNumber(out, "y", static_cast<double>(node.position.y), false);
    out += '}';
  }
  out += "],";
  appendInt(out, "links", static_cast<long long>(graph_.linkCount()), false);
  out += ",\"serialized\":";
  str(out, graphJson_);
  out += '}';
  return out;
}

std::string StudioBridge::jsonMaterials() const {
  std::string out = "{\"ok\":true,\"materials\":[";
  const auto names = materials_.names();
  for (std::size_t index = 0; index < names.size(); ++index) {
    if (index > 0) out += ',';
    const MaterialDefinition* material = materials_.find(names[index]);
    out += '{';
    appendString(out, "name", names[index], true);
    appendString(out, "shader", material != nullptr ? material->shader : std::string{}, false);
    appendString(out, "tint", hexOf(material != nullptr ? material->tint : Color::white()), false);
    out += '}';
  }
  out += "]}";
  return out;
}

std::string StudioBridge::jsonDocs() const {
  std::string out = "{\"ok\":true,\"entries\":[";
  const auto entries = docs_.all();
  for (std::size_t index = 0; index < entries.size(); ++index) {
    if (index > 0) out += ',';
    out += '{';
    appendString(out, "name", entries[index].name, true);
    appendString(out, "signature", entries[index].signature, false);
    appendString(out, "summary", entries[index].summary, false);
    appendString(out, "category", entries[index].category, false);
    out += '}';
  }
  out += "],";
  appendInt(out, "count", static_cast<long long>(entries.size()), false);
  out += ",\"markdown\":";
  str(out, docs_.renderMarkdown());
  out += '}';
  return out;
}

std::string StudioBridge::jsonTests() const {
  std::string out = "{\"ok\":true,\"results\":[";
  const auto results = tests_.results();
  for (std::size_t index = 0; index < results.size(); ++index) {
    if (index > 0) out += ',';
    out += '{';
    appendString(out, "name", results[index].name, false);
    appendBool(out, "passed", results[index].passed, false);
    appendNumber(out, "duration", results[index].duration, false);
    appendString(out, "message", results[index].message, false);
    out += '}';
  }
  out += "],";
  appendInt(out, "passed", static_cast<long long>(tests_.passed()), false);
  appendInt(out, "failed", static_cast<long long>(tests_.failed()), false);
  out += '}';
  return out;
}

std::string StudioBridge::jsonBenchmark() {
  const auto report = benchmarks_.runAll();
  std::string out = "{\"ok\":true,\"entries\":[";
  for (std::size_t index = 0; index < report.entries.size(); ++index) {
    if (index > 0) out += ',';
    out += '{';
    appendString(out, "name", report.entries[index].name, true);
    appendNumber(out, "average", report.entries[index].average, false);
    appendNumber(out, "minimum", report.entries[index].minimum, false);
    appendNumber(out, "maximum", report.entries[index].maximum, false);
    out += '}';
  }
  out += "],";
  appendNumber(out, "total", report.total, false);
  out += '}';
  return out;
}

std::string StudioBridge::jsonProfiler() {
  std::string out = "{\"ok\":true,\"fps\":";
  out += numberText(clampedFps(), 1);
  out += ",\"cpu\":[";
  const auto samples = cpuProfiler_.top(12);
  for (std::size_t index = 0; index < samples.size(); ++index) {
    if (index > 0) out += ',';
    out += '{';
    appendString(out, "name", samples[index].name, true);
    appendNumber(out, "total", samples[index].totalSeconds * 1000.0, false);
    appendNumber(out, "peak", samples[index].peakSeconds * 1000.0, false);
    appendInt(out, "calls", static_cast<long long>(samples[index].calls), false);
    out += '}';
  }
  out += "],";
  const GpuFrameStats& gpu = gpuProfiler_.current();
  appendInt(out, "drawCalls", static_cast<long long>(gpu.drawCalls), false);
  appendInt(out, "vertices", static_cast<long long>(gpu.vertices), false);
  appendInt(out, "batches", static_cast<long long>(gpu.batches), false);
  appendInt(out, "textureSwitches", static_cast<long long>(gpu.textureSwitches), false);
  out += ",\"memory\":{";
  appendInt(out, "bytes", static_cast<long long>(memory_.current().bytes), true);
  appendInt(out, "peakBytes", static_cast<long long>(memory_.peak().bytes), false);
  appendInt(out, "entities", static_cast<long long>(memory_.current().entities), false);
  appendInt(out, "textures", static_cast<long long>(memory_.current().textures), false);
  out += "},\"frame\":{";
  appendNumber(out, "averageMs", perf_.averageFrame() * 1000.0, true);
  appendNumber(out, "worstMs", perf_.worstFrame() * 1000.0, false);
  appendNumber(out, "lastMs", perf_.lastFrame() * 1000.0, false);
  appendInt(out, "overBudget", static_cast<long long>(perf_.overBudget()), false);
  out += "}}";
  return out;
}

std::string StudioBridge::jsonExport(const std::string& payload) {
  const std::string target = jsonText(payload, "target", "Windows");
  const int index = jsonInt(payload, "targetIndex", 0);
  exporter_.setTarget(static_cast<ExportTarget>(std::clamp(index, 0, 5)));
  const ExportReport report = exporter_.run();
  std::string out = "{\"ok\":";
  out += report.success ? "true" : "false";
  out += ",\"target\":";
  str(out, target);
  out += ",\"stages\":[";
  for (std::size_t stageIndex = 0; stageIndex < report.stages.size(); ++stageIndex) {
    if (stageIndex > 0) out += ',';
    out += '{';
    appendString(out, "name", report.stages[stageIndex].name, true);
    appendBool(out, "passed", report.stages[stageIndex].passed, false);
    appendString(out, "message", report.stages[stageIndex].message, false);
    out += '}';
  }
  out += "],";
  appendString(out, "output", report.outputPath, false);
  if (!report.success) {
    out += ",\"error\":";
    str(out, report.error);
  }
  out += '}';
  return out;
}

std::string StudioBridge::jsonScript(const std::string& payload) {
  const std::string language = jsonText(payload, "language", "lua");
  const std::string entity = jsonText(payload, "entity", "Player");
  const ScriptLanguage kind = language == "csharp" ? ScriptLanguage::CSharp
                              : (language == "native" ? ScriptLanguage::Native : ScriptLanguage::Lua);
  const std::string source = jsonText(payload, "source", "");
  const std::uint32_t id = scriptSystem_.createScript(kind, entity, source);
  logLine("info", "Utworzono skrypt " + scriptLanguageName(kind) + " dla " + entity);
  std::string out = "{\"ok\":true,\"id\":";
  out += std::to_string(id);
  appendString(out, "language", scriptLanguageName(kind), false);
  appendString(out, "entity", entity, false);
  out += '}';
  return out;
}

std::string StudioBridge::jsonScriptCheck(const std::string& payload) {
  const std::string source = jsonText(payload, "source", "");
  const std::string language = jsonText(payload, "language", "lua");
  const ScriptLanguage kind = language == "csharp" ? ScriptLanguage::CSharp
                              : (language == "native" ? ScriptLanguage::Native : ScriptLanguage::Lua);
  const auto diagnostics = scriptSystem_.validate(kind, source);
  std::string out = "{\"ok\":true,\"diagnostics\":[";
  for (std::size_t index = 0; index < diagnostics.size(); ++index) {
    if (index > 0) out += ',';
    out += '{';
    appendInt(out, "line", diagnostics[index].line, true);
    appendString(out, "severity", diagnostics[index].severity, false);
    appendString(out, "message", diagnostics[index].message, false);
    out += '}';
  }
  out += "]}";
  return out;
}

std::string StudioBridge::jsonScriptHotReload() {
  const std::size_t reloaded = scriptSystem_.reloadChanged();
  logLine("info", "Hot reload: " + std::to_string(reloaded) + " skryptów");
  std::string out = "{\"ok\":true,\"reloaded\":";
  out += std::to_string(reloaded);
  out += '}';
  return out;
}

std::string StudioBridge::jsonFiles(const std::string& payload) {
  const std::string root = jsonText(payload, "root", projectPath_);
  std::string out = "{\"ok\":true,\"root\":";
  str(out, root);
  out += ",\"entries\":[";
  std::error_code error;
  bool first = true;
  if (std::filesystem::exists(root, error)) {
    for (const auto& entry : std::filesystem::directory_iterator(root, error)) {
      if (error) break;
      if (!first) out += ',';
      first = false;
      out += '{';
      appendString(out, "name", entry.path().filename().string(), true);
      appendString(out, "path", entry.path().string(), false);
      appendBool(out, "directory", entry.is_directory(), false);
      appendInt(out, "bytes", entry.is_regular_file() ? static_cast<long long>(entry.file_size()) : 0, false);
      out += '}';
    }
  }
  out += "]}";
  return out;
}

std::string StudioBridge::jsonDocsSearch(const std::string& payload) const {
  const std::string query = jsonText(payload, "query", "");
  const auto found = docs_.search(query);
  std::string out = "{\"ok\":true,\"results\":[";
  for (std::size_t index = 0; index < found.size(); ++index) {
    if (index > 0) out += ',';
    out += '{';
    appendString(out, "name", found[index].name, true);
    appendString(out, "signature", found[index].signature, false);
    appendString(out, "summary", found[index].summary, false);
    out += '}';
  }
  out += "]}";
  return out;
}

std::string StudioBridge::jsonGraphAction(const std::string& payload) {
  const std::string action = jsonText(payload, "action", "");
  if (action == "addNode") {
    NodeDefinition node;
    node.title = jsonText(payload, "title", "Event Start");
    node.category = jsonText(payload, "category", "Event");
    node.position = Vec2{static_cast<Scalar>(jsonNumber(payload, "x", 0.0)), static_cast<Scalar>(jsonNumber(payload, "y", 0.0))};
    const std::uint32_t id = graph_.addNode(node);
    graphJson_ = graph_.serialize().toString();
    std::string out = "{\"ok\":true,\"id\":";
    out += std::to_string(id);
    out += '}';
    return out;
  }
  if (action == "clear") {
    graph_.clear();
    graphJson_ = "{\"nodes\":[],\"links\":[]}";
    return okPayload();
  }
  if (action == "link") {
    const std::uint32_t from = static_cast<std::uint32_t>(jsonInt(payload, "from", 0));
    const std::uint32_t to = static_cast<std::uint32_t>(jsonInt(payload, "to", 0));
    const bool linked = graph_.link(from, to);
    graphJson_ = graph_.serialize().toString();
    return linked ? okPayload() : failPayload("Nie udało się połączyć węzłów");
  }
  return failPayload("Nieznana akcja grafu: " + action);
}

std::string StudioBridge::jsonShader(const std::string& payload) {
  const std::string name = jsonText(payload, "name", "NowyShader");
  const std::string source = jsonText(payload, "source", "");
  shaders_.setSource(name, source);
  const auto errors = shaders_.compile(name);
  std::string out = "{\"ok\":";
  out += errors.empty() ? "true" : "false";
  out += ",\"name\":";
  str(out, name);
  out += ",\"errors\":[";
  for (std::size_t index = 0; index < errors.size(); ++index) {
    if (index > 0) out += ',';
    str(out, errors[index]);
  }
  out += "]}";
  return out;
}

std::string StudioBridge::jsonMaterial(const std::string& payload) {
  MaterialDefinition material;
  material.name = jsonText(payload, "name", "NowyMaterial");
  material.shader = jsonText(payload, "shader", "default");
  material.tint = detail::colorFromHex(jsonText(payload, "tint", "#ffffffff"));
  materials_.add(material);
  return jsonMaterials();
}

std::string StudioBridge::jsonVersion(const std::string& payload) {
  const std::string message = jsonText(payload, "message", "Zmiany z edytora");
  versions_.commit(message, jsonText(payload, "author", "studio"));
  std::string out = "{\"ok\":true,\"revision\":";
  out += std::to_string(versions_.revision());
  out += '}';
  return out;
}

std::string StudioBridge::jsonBackup() {
  const std::string path = backups_.create(projectPath_);
  logLine("info", "Backup projektu: " + path);
  std::string out = "{\"ok\":true,\"path\":";
  str(out, path);
  out += '}';
  return out;
}

std::string StudioBridge::jsonSaveWrite(const std::string& payload) {
  const std::string slot = jsonText(payload, "slot", "slot1");
  const bool written = saves_.save(slot, editor_.serializeScene());
  return written ? okPayload() : failPayload("Nie udało się zapisać slotu " + slot);
}

std::string StudioBridge::jsonEntity(const std::string& payload) {
  const std::string name = jsonText(payload, "name", "Obiekt");
  const Scalar x = static_cast<Scalar>(jsonNumber(payload, "x", 0.0));
  const Scalar y = static_cast<Scalar>(jsonNumber(payload, "y", 0.0));
  requestUndoSnapshot("Dodanie " + name);
  const GameObject object = scene_->create(name, Transform{Vec2{x, y}, Scalar{0}, Vec2{1, 1}});
  editor_.select(object.id());
  logLine("info", "Dodano obiekt " + name);
  std::string out = "{\"ok\":true,\"id\":";
  out += std::to_string(object.id());
  appendString(out, "name", name, false);
  out += '}';
  return out;
}

std::string StudioBridge::jsonEntityDelete(const std::string& payload) {
  const EntityId id = static_cast<EntityId>(jsonInt(payload, "id", 0));
  if (!world_.alive(id)) return failPayload("Brak obiektu o id " + std::to_string(id));
  requestUndoSnapshot("Usunięcie obiektu");
  world_.destroy(id);
  return okPayload();
}

std::string StudioBridge::jsonEntityUpdate(const std::string& payload) {
  const EntityId id = static_cast<EntityId>(jsonInt(payload, "id", 0));
  if (!world_.alive(id)) return failPayload("Brak obiektu o id " + std::to_string(id));
  requestUndoSnapshot("Edycja obiektu");
  Transform transform = world_.localTransform(id);
  transform.position.x = static_cast<Scalar>(jsonNumber(payload, "x", static_cast<double>(transform.position.x)));
  transform.position.y = static_cast<Scalar>(jsonNumber(payload, "y", static_cast<double>(transform.position.y)));
  transform.rotation = static_cast<Scalar>(jsonNumber(payload, "rotation", static_cast<double>(transform.rotation)));
  transform.scale.x = static_cast<Scalar>(jsonNumber(payload, "scaleX", static_cast<double>(transform.scale.x)));
  transform.scale.y = static_cast<Scalar>(jsonNumber(payload, "scaleY", static_cast<double>(transform.scale.y)));
  world_.setLocalTransform(id, transform);
  const std::string name = jsonText(payload, "name", "");
  if (!name.empty()) world_.setName(id, name);
  return okPayload();
}

std::string StudioBridge::jsonEntityDuplicate(const std::string& payload) {
  const EntityId id = static_cast<EntityId>(jsonInt(payload, "id", 0));
  if (!world_.alive(id)) return failPayload("Brak obiektu o id " + std::to_string(id));
  requestUndoSnapshot("Duplikacja obiektu");
  const GameObject source = world_.object(id);
  const GameObject copy = scene_->create(world_.name(id) + " (kopia)", world_.localTransform(id));
  copy.setScale(source.scale());
  editor_.select(copy.id());
  std::string out = "{\"ok\":true,\"id\":";
  out += std::to_string(copy.id());
  out += '}';
  return out;
}

std::string StudioBridge::jsonSceneNew(const std::string& payload) {
  const std::string name = jsonText(payload, "name", "NowaScena");
  SceneDefinition definition;
  definition.name = name;
  definition.displayName = name;
  definition.path = name + ".scene.json";
  if (!sceneFlow_.registerScene(definition)) return failPayload("Scena już istnieje: " + name);
  logLine("info", "Utworzono scenę " + name);
  return jsonSceneList();
}

std::string StudioBridge::jsonSceneLoad(const std::string& payload) {
  const std::string name = jsonText(payload, "name", "");
  if (name.empty() || !sceneFlow_.hasScene(name)) return failPayload("Brak sceny: " + name);
  loadSceneIntoEditor(name);
  activeScene_ = name;
  return jsonSceneList();
}

std::string StudioBridge::jsonSceneSave(const std::string& payload) {
  const std::string name = jsonText(payload, "name", activeScene_);
  std::ofstream file(scenePath(name), std::ios::binary);
  if (!file) return failPayload("Nie można zapisać sceny: " + name);
  file << editor_.serializeScene().toString();
  logLine("info", "Zapisano scenę " + name);
  return okPayload();
}

std::string StudioBridge::jsonSceneDelete(const std::string& payload) {
  const std::string name = jsonText(payload, "name", "");
  if (!sceneFlow_.unregisterScene(name)) return failPayload("Brak sceny: " + name);
  return jsonSceneList();
}

std::string StudioBridge::jsonModuleState(const std::string& payload) {
  return moduleState(jsonText(payload, "module", ""));
}

std::string StudioBridge::jsonModuleAction(const std::string& payload) {
  return moduleAction(payload);
}

std::string StudioBridge::jsonModuleUpdate(const std::string& payload) {
  return moduleUpdate(payload);
}

}
