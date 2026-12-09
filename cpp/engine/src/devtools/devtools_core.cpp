#include "b2d/devtools/devtools.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <sstream>

namespace b2d {

namespace {

std::uint64_t nowSeconds() {
  const auto ticks = std::chrono::steady_clock::now().time_since_epoch();
  return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::seconds>(ticks).count());
}

double nowMillis() {
  const auto ticks = std::chrono::steady_clock::now().time_since_epoch();
  return std::chrono::duration<double, std::milli>(ticks).count();
}

}

DevTools::DevTools(DevToolsSettings settings) : settings_(settings) {
  HotReloadSettings hot = hotReload_.settings();
  hot.enabled = settings_.enableHotReload;
  hotReload_.setSettings(hot);
}

void DevTools::setSettings(const DevToolsSettings& settings) {
  settings_ = settings;
  HotReloadSettings hot = hotReload_.settings();
  hot.enabled = settings.enableHotReload;
  hotReload_.setSettings(hot);
  if (!settings.captureCrashes) crashes_.setSink(nullptr);
}

void DevTools::registerBuiltinNodes() {
  scripts_.registerNode("event.start", [](const std::vector<ScriptDatum>&, const ScriptTrigger&) {
    return VisualScriptRuntime::boolean(true);
  });
  scripts_.registerNode("event.tick", [](const std::vector<ScriptDatum>& args, const ScriptTrigger& event) {
    const double delta = args.empty() ? 0.016 : args.front().number;
    (void)event;
    return VisualScriptRuntime::number(delta);
  });
  scripts_.registerNode("math.constant", [](const std::vector<ScriptDatum>& args, const ScriptTrigger&) {
    return args.empty() ? VisualScriptRuntime::number(0.0) : args.front();
  });
  scripts_.registerNode("math.add", [](const std::vector<ScriptDatum>& args, const ScriptTrigger&) {
    double total = 0.0;
    for (const ScriptDatum& value : args) total += value.number;
    return VisualScriptRuntime::number(total);
  });
  scripts_.registerNode("math.multiply", [](const std::vector<ScriptDatum>& args, const ScriptTrigger&) {
    double total = args.empty() ? 0.0 : 1.0;
    for (const ScriptDatum& value : args) total *= value.number;
    return VisualScriptRuntime::number(total);
  });
  scripts_.registerNode("math.clamp", [](const std::vector<ScriptDatum>& args, const ScriptTrigger&) {
    const double value = args.size() > 0 ? args[0].number : 0.0;
    const double low = args.size() > 1 ? args[1].number : 0.0;
    const double high = args.size() > 2 ? args[2].number : 1.0;
    return VisualScriptRuntime::number(std::min(std::max(value, low), high));
  });
  scripts_.registerNode("logic.compare", [](const std::vector<ScriptDatum>& args, const ScriptTrigger& event) {
    const double left = args.size() > 0 ? args[0].number : 0.0;
    const double right = args.size() > 1 ? args[1].number : 0.0;
    const auto found = event.arguments.empty() ? std::string{"eq"} : event.arguments.front().string;
    if (found == "gt") return VisualScriptRuntime::boolean(left > right);
    if (found == "lt") return VisualScriptRuntime::boolean(left < right);
    if (found == "gte") return VisualScriptRuntime::boolean(left >= right);
    if (found == "lte") return VisualScriptRuntime::boolean(left <= right);
    return VisualScriptRuntime::boolean(std::abs(left - right) < 1e-6);
  });
  scripts_.registerNode("logic.branch", [](const std::vector<ScriptDatum>& args, const ScriptTrigger&) {
    const bool condition = args.empty() ? false : args.front().boolean;
    return VisualScriptRuntime::boolean(condition);
  });
  scripts_.registerNode("entity.setPosition", [](const std::vector<ScriptDatum>& args, const ScriptTrigger&) {
    const double x = args.size() > 0 ? args[0].number : 0.0;
    const double y = args.size() > 1 ? args[1].number : 0.0;
    return VisualScriptRuntime::vector(static_cast<float>(x), static_cast<float>(y));
  });
  scripts_.registerNode("entity.getPosition", [](const std::vector<ScriptDatum>&, const ScriptTrigger&) {
    return VisualScriptRuntime::vector(0.0f, 0.0f);
  });
  scripts_.registerNode("debug.log", [](const std::vector<ScriptDatum>& args, const ScriptTrigger&) {
    return args.empty() ? VisualScriptRuntime::string({}) : args.front();
  });
}

void DevTools::installDefaults() {
  Material sprite;
  sprite.name = "sprite-default";
  sprite.shader = "sprite";
  sprite.parameters.push_back(MaterialParameter{"tint", 1.0f, 0.0f, 1.0f, "color"});
  sprite.parameters.push_back(MaterialParameter{"opacity", 1.0f, 0.0f, 1.0f, "slider"});
  (void)materials_.add(sprite);

  ShaderDefinition shader;
  shader.name = "sprite";
  shader.vertex.source = ShaderEditor::defaultSpriteShader();
  shader.fragment.source = ShaderEditor::defaultFragmentShader();
  shader.uniforms = {"projection", "model", "tint"};
  (void)shaders_.setShader(shader);

  if (docs_.size() == 0) {
    DocEntry entry;
    entry.name = "Engine";
    entry.qualifiedName = "b2d::Engine";
    entry.kind = DocKind::Class;
    entry.summary = "Root object owning world, physics, renderer and frontend runtime.";
    entry.since = "0.1";
    entry.tags = {"core", "engine"};
    (void)docs_.add(entry);
  }
  registerBuiltinNodes();
}

TestRunSummary DevTools::runAllTests() {
  TestRunSummary summary = tests_.run();
  return summary;
}

SaveValue DevTools::serialize() const {
  SaveValue root = SaveValue::makeObject();
  root["docs"] = docs_.serialize();
  root["materials"] = materials_.serialize();
  root["files"] = files_.serialize();
  root["versions"] = versions_.serialize();
  root["backups"] = backups_.serialize();
  root["crashes"] = crashes_.serialize();
  root["hotReload"] = hotReload_.serialize();
  root["settings"]["enableHotReload"] = SaveValue::makeBool(settings_.enableHotReload);
  root["settings"]["captureCrashes"] = SaveValue::makeBool(settings_.captureCrashes);
  root["settings"]["benchmarkOnStart"] = SaveValue::makeBool(settings_.benchmarkOnStart);
  root["settings"]["strictApiDocs"] = SaveValue::makeBool(settings_.strictApiDocs);
  return root;
}

bool DevTools::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  if (value.has("docs")) (void)docs_.deserialize(value["docs"]);
  if (value.has("materials")) (void)materials_.deserialize(value["materials"]);
  if (value.has("files")) (void)files_.deserialize(value["files"]);
  if (value.has("versions")) (void)versions_.deserialize(value["versions"]);
  if (value.has("backups")) (void)backups_.deserialize(value["backups"]);
  if (value.has("crashes")) (void)crashes_.deserialize(value["crashes"]);
  if (value.has("hotReload")) (void)hotReload_.deserialize(value["hotReload"]);
  if (value.has("settings")) {
    const SaveValue& settings = value["settings"];
    settings_ = DevToolsSettings{};
    settings_.enableHotReload = settings["enableHotReload"].asBool(settings_.enableHotReload);
    settings_.captureCrashes = settings["captureCrashes"].asBool(settings_.captureCrashes);
    settings_.benchmarkOnStart = settings["benchmarkOnStart"].asBool(settings_.benchmarkOnStart);
    settings_.strictApiDocs = settings["strictApiDocs"].asBool(settings_.strictApiDocs);
    setSettings(settings_);
  }
  return true;
}

void DevTools::clear() {
  docs_.clear();
  materials_.clear();
  shaders_.clear();
  files_.clear();
  versions_.clear();
  backups_.clear();
  tests_.clear();
  benchmarks_.clear();
  crashes_.clear();
  hotReload_.clear();
}

}
