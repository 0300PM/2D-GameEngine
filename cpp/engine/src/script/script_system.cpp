#include "b2d/script/script_system.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <stdexcept>

namespace b2d {

const char* scriptEventName(ScriptEvent event) {
  switch (event) {
    case ScriptEvent::OnLoad: return "OnLoad";
    case ScriptEvent::OnStart: return "OnStart";
    case ScriptEvent::OnUpdate: return "OnUpdate";
    case ScriptEvent::OnFixedUpdate: return "OnFixedUpdate";
    case ScriptEvent::OnRender: return "OnRender";
    case ScriptEvent::OnDestroy: return "OnDestroy";
    case ScriptEvent::OnEnable: return "OnEnable";
    case ScriptEvent::OnDisable: return "OnDisable";
    case ScriptEvent::OnTriggerEnter: return "OnTriggerEnter";
    case ScriptEvent::OnTriggerExit: return "OnTriggerExit";
    case ScriptEvent::OnCollision: return "OnCollision";
    case ScriptEvent::OnMessage: return "OnMessage";
    case ScriptEvent::OnSave: return "OnSave";
    case ScriptEvent::OnLoadSave: return "OnLoadSave";
    default: return "Unknown";
  }
}

const char* scriptStateName(ScriptState state) {
  switch (state) {
    case ScriptState::Unloaded: return "unloaded";
    case ScriptState::Loaded: return "loaded";
    case ScriptState::Initialized: return "initialized";
    case ScriptState::Running: return "running";
    case ScriptState::Paused: return "paused";
    case ScriptState::Failed: return "failed";
    case ScriptState::Disabled: return "disabled";
    default: return "unknown";
  }
}

const char* scriptLanguageName(ScriptLanguage language) {
  switch (language) {
    case ScriptLanguage::Lua: return "lua";
    case ScriptLanguage::CSharp: return "csharp";
    case ScriptLanguage::Native: return "native";
    default: return "unknown";
  }
}

ScriptValue ScriptValue::nil() { return ScriptValue{}; }

ScriptValue ScriptValue::of(bool value) {
  ScriptValue result;
  result.kind = Kind::Bool;
  result.boolean = value;
  return result;
}

ScriptValue ScriptValue::of(double value) {
  ScriptValue result;
  result.kind = Kind::Number;
  result.number = value;
  return result;
}

ScriptValue ScriptValue::of(int value) { return of(static_cast<double>(value)); }

ScriptValue ScriptValue::of(Scalar value) { return of(static_cast<double>(value)); }

ScriptValue ScriptValue::of(const char* value) { return of(std::string{value}); }

ScriptValue ScriptValue::of(std::string value) {
  ScriptValue result;
  result.kind = Kind::Text;
  result.text = std::move(value);
  return result;
}

ScriptValue ScriptValue::of(const Vec2& value) {
  ScriptValue result;
  result.kind = Kind::Vector;
  result.vector = value;
  return result;
}

bool ScriptValue::asBool(bool fallback) const {
  switch (kind) {
    case Kind::Bool: return boolean;
    case Kind::Number: return number != 0.0;
    case Kind::Text: return !text.empty();
    case Kind::Vector: return vector.lengthSquared() > Scalar{0};
    default: return fallback;
  }
}

double ScriptValue::asNumber(double fallback) const {
  switch (kind) {
    case Kind::Number: return number;
    case Kind::Bool: return boolean ? 1.0 : 0.0;
    case Kind::Text: {
      try {
        return std::stod(text);
      } catch (...) {
        return fallback;
      }
    }
    case Kind::Vector: return static_cast<double>(vector.x);
    default: return fallback;
  }
}

std::string ScriptValue::asText() const {
  switch (kind) {
    case Kind::Text: return text;
    case Kind::Bool: return boolean ? "true" : "false";
    case Kind::Number: return toString();
    case Kind::Vector: return "(" + std::to_string(vector.x) + ", " + std::to_string(vector.y) + ")";
    default: return "nil";
  }
}

Vec2 ScriptValue::asVector() const {
  if (kind == Kind::Vector) return vector;
  if (kind == Kind::Number) return Vec2{static_cast<Scalar>(number), static_cast<Scalar>(number)};
  return Vec2{};
}

std::string ScriptValue::toString() const {
  switch (kind) {
    case Kind::Nil: return "nil";
    case Kind::Bool: return boolean ? "true" : "false";
    case Kind::Number: {
      const double rounded = std::round(number);
      if (std::abs(number - rounded) < 1e-9) return std::to_string(static_cast<long long>(rounded));
      return std::to_string(number);
    }
    case Kind::Text: return text;
    case Kind::Vector: return asText();
    default: return "nil";
  }
}

ScriptValue ScriptContext::global(const std::string& key) const {
  const auto found = globals.find(key);
  return found == globals.end() ? ScriptValue::nil() : found->second;
}

void ScriptContext::setGlobal(const std::string& key, const ScriptValue& value) { globals[key] = value; }

void ScriptContext::print(const std::string& message) const {
  if (log != nullptr) log(message);
}

void ScriptApi::bind(const std::string& name, NativeBinding binding, const std::string& signature) {
  ScriptApiFunction function;
  function.name = name;
  function.signature = signature;
  function.binding = std::move(binding);
  functions_[name] = std::move(function);
}

void ScriptApi::bindValue(const std::string& name, const ScriptValue& value) {
  ScriptApiFunction function;
  function.name = name;
  function.constant = true;
  function.value = value;
  functions_[name] = std::move(function);
}

bool ScriptApi::has(const std::string& name) const { return functions_.find(name) != functions_.end(); }

ScriptValue ScriptApi::call(ScriptContext& context, const std::string& name, const ScriptArgs& args) const {
  const auto found = functions_.find(name);
  if (found == functions_.end()) return ScriptValue::nil();
  if (found->second.constant) return found->second.value;
  if (found->second.binding == nullptr) return ScriptValue::nil();
  return found->second.binding(context, args);
}

std::vector<std::string> ScriptApi::names() const {
  std::vector<std::string> result;
  result.reserve(functions_.size());
  for (const auto& entry : functions_) result.push_back(entry.first);
  std::sort(result.begin(), result.end());
  return result;
}

void ScriptApi::clear() { functions_.clear(); }

int EventDispatcher::subscribe(const std::string& event, const std::string& owner,
                               std::function<void(const ScriptArgs&)> handler, int priority) {
  if (handler == nullptr) return 0;
  Listener listener;
  listener.id = nextId_++;
  listener.owner = owner;
  listener.priority = priority;
  listener.handler = std::move(handler);
  std::vector<Listener>& bucket = listeners_[event];
  bucket.push_back(std::move(listener));
  std::stable_sort(bucket.begin(), bucket.end(), [](const Listener& left, const Listener& right) {
    return left.priority > right.priority;
  });
  return bucket.back().id;
}

bool EventDispatcher::unsubscribe(int id) {
  for (auto& bucket : listeners_) {
    const auto found = std::find_if(bucket.second.begin(), bucket.second.end(),
                                    [id](const Listener& listener) { return listener.id == id; });
    if (found == bucket.second.end()) continue;
    bucket.second.erase(found);
    return true;
  }
  return false;
}

void EventDispatcher::unsubscribeOwner(const std::string& owner) {
  for (auto& bucket : listeners_) {
    bucket.second.erase(std::remove_if(bucket.second.begin(), bucket.second.end(),
                                       [&owner](const Listener& listener) { return listener.owner == owner; }),
                        bucket.second.end());
  }
}

std::size_t EventDispatcher::emit(const std::string& event, const ScriptArgs& args) {
  ++emitCount_;
  const auto found = listeners_.find(event);
  if (found == listeners_.end()) return 0;
  const std::vector<Listener> snapshot = found->second;
  std::size_t called = 0;
  for (const Listener& listener : snapshot) {
    if (listener.handler == nullptr) continue;
    listener.handler(args);
    ++called;
  }
  return called;
}

std::size_t EventDispatcher::listenerCount(const std::string& event) const {
  const auto found = listeners_.find(event);
  return found == listeners_.end() ? 0 : found->second.size();
}

void EventDispatcher::clear() { listeners_.clear(); }

std::uint32_t ScriptSystem::createScript(const std::string& name, const std::string& source, ScriptLanguage language) {
  ScriptInstance instance;
  instance.id = nextId_++;
  instance.name = name;
  instance.source = source;
  instance.language = language;
  instance.state = ScriptState::Loaded;
  scripts_[instance.id] = std::move(instance);
  order_.push_back(nextId_ - 1);
  ScriptDebugInfo info;
  info.scriptId = name;
  info.state = ScriptState::Loaded;
  debug_[nextId_ - 1] = std::move(info);
  refreshStats();
  return nextId_ - 1;
}

bool ScriptSystem::removeScript(std::uint32_t id) {
  const auto found = scripts_.find(id);
  if (found == scripts_.end()) return false;
  if (found->second.state == ScriptState::Running) emitTo(id, ScriptEvent::OnDestroy);
  dispatcher_.unsubscribeOwner(found->second.name);
  scripts_.erase(found);
  order_.erase(std::remove(order_.begin(), order_.end(), id), order_.end());
  debug_.erase(id);
  breakpoints_.erase(id);
  pausedScripts_.erase(id);
  refreshStats();
  return true;
}

ScriptInstance* ScriptSystem::script(std::uint32_t id) {
  const auto found = scripts_.find(id);
  return found == scripts_.end() ? nullptr : &found->second;
}

const ScriptInstance* ScriptSystem::script(std::uint32_t id) const {
  const auto found = scripts_.find(id);
  return found == scripts_.end() ? nullptr : &found->second;
}

ScriptInstance* ScriptSystem::scriptByName(const std::string& name) {
  for (auto& entry : scripts_) {
    if (entry.second.name == name) return &entry.second;
  }
  return nullptr;
}

std::vector<std::uint32_t> ScriptSystem::scriptIds() const { return order_; }

bool ScriptSystem::bindFunction(std::uint32_t id, const std::string& name, ScriptFunction function) {
  ScriptInstance* instance = script(id);
  if (instance == nullptr || function == nullptr) return false;
  instance->functions[name] = std::move(function);
  return true;
}

bool ScriptSystem::bindFunction(std::uint32_t id, ScriptEvent event, ScriptFunction function) {
  return bindFunction(id, scriptEventName(event), std::move(function));
}

bool ScriptSystem::hasFunction(std::uint32_t id, const std::string& name) const {
  const ScriptInstance* instance = script(id);
  return instance != nullptr && instance->functions.find(name) != instance->functions.end();
}

ScriptContext ScriptSystem::makeContext(const ScriptInstance& instance, double deltaTime) const {
  ScriptContext context;
  context.scriptId = instance.name;
  context.entity = instance.entity;
  context.language = instance.language;
  context.deltaTime = deltaTime;
  context.elapsed = elapsed_;
  context.frame = frame_;
  context.globals = instance.fields;
  context.log = [this, id = instance.id](const std::string& message) { log(id, message); };
  return context;
}

void ScriptSystem::log(std::uint32_t id, const std::string& line) const {
  std::vector<std::string>& lines = debug_[id].logLines;
  lines.push_back(line);
  if (lines.size() > 128) lines.erase(lines.begin());
}

void ScriptSystem::fail(std::uint32_t id, const std::string& message) {
  ScriptInstance* instance = script(id);
  if (instance != nullptr) {
    instance->state = ScriptState::Failed;
    instance->error = message;
  }
  debug_[id].lastError = message;
  debug_[id].state = ScriptState::Failed;
  if (onError_ != nullptr) onError_(id, message);
  refreshStats();
}

ScriptValue ScriptSystem::invoke(ScriptInstance& instance, const std::string& function, const ScriptArgs& args) {
  const auto found = instance.functions.find(function);
  if (found == instance.functions.end()) return ScriptValue::nil();
  if (pausedAll_ || paused(instance.id)) return ScriptValue::nil();
  const auto breakpoint = breakpoints_.find(instance.id);
  if (breakpoint != breakpoints_.end() &&
      std::find(breakpoint->second.begin(), breakpoint->second.end(), function) != breakpoint->second.end()) {
    pausedScripts_[instance.id] = true;
    ScriptDebugInfo& info = debug_[instance.id];
    info.callStack.push_back(function);
    info.lastEvent = function;
    return ScriptValue::nil();
  }
  const auto start = std::chrono::steady_clock::now();
  ScriptContext context = makeContext(instance, 0.0);
  ScriptValue result;
  try {
    result = found->second(context, args);
  } catch (const std::exception& error) {
    fail(instance.id, error.what());
    return ScriptValue::nil();
  } catch (...) {
    fail(instance.id, "unknown script error");
    return ScriptValue::nil();
  }
  const auto end = std::chrono::steady_clock::now();
  const double durationMs = std::chrono::duration<double, std::milli>(end - start).count();
  ScriptDebugInfo& info = debug_[instance.id];
  info.lastEvent = function;
  info.lastDurationMs = durationMs;
  info.calls += 1;
  info.state = instance.state;
  stats_.totalUpdateMs += durationMs;
  for (const auto& entry : context.globals) instance.fields[entry.first] = entry.second;
  return result;
}

ScriptValue ScriptSystem::callFunction(std::uint32_t id, const std::string& name, const ScriptArgs& args) {
  ScriptInstance* instance = script(id);
  if (instance == nullptr) return ScriptValue::nil();
  if (instance->state == ScriptState::Failed) return ScriptValue::nil();
  if (!instance->enabled) return ScriptValue::nil();
  return invoke(*instance, name, args);
}

ScriptValue ScriptSystem::callBetween(std::uint32_t fromId, const std::string& name, std::uint32_t toId,
                                      const ScriptArgs& args) {
  ScriptInstance* source = script(fromId);
  ScriptInstance* target = script(toId);
  if (source == nullptr || target == nullptr) return ScriptValue::nil();
  const ScriptValue result = callFunction(toId, name, args);
  dispatcher_.emit("script:" + name, args);
  return result;
}

bool ScriptSystem::attach(std::uint32_t id, const std::string& entity) {
  ScriptInstance* instance = script(id);
  if (instance == nullptr) return false;
  instance->entity = entity;
  return true;
}

bool ScriptSystem::detach(std::uint32_t id) {
  ScriptInstance* instance = script(id);
  if (instance == nullptr) return false;
  instance->entity.clear();
  return true;
}

std::vector<std::uint32_t> ScriptSystem::scriptsFor(const std::string& entity) const {
  std::vector<std::uint32_t> result;
  for (std::uint32_t id : order_) {
    const ScriptInstance* instance = script(id);
    if (instance != nullptr && instance->entity == entity) result.push_back(id);
  }
  return result;
}

bool ScriptSystem::enable(std::uint32_t id, bool enabled) {
  ScriptInstance* instance = script(id);
  if (instance == nullptr) return false;
  instance->enabled = enabled;
  if (enabled) {
    if (instance->state == ScriptState::Disabled) instance->state = ScriptState::Loaded;
    emitTo(id, ScriptEvent::OnEnable);
  } else {
    emitTo(id, ScriptEvent::OnDisable);
    instance->state = ScriptState::Disabled;
  }
  debug_[id].state = instance->state;
  return true;
}

bool ScriptSystem::start(std::uint32_t id) {
  ScriptInstance* instance = script(id);
  if (instance == nullptr || !instance->enabled) return false;
  instance->state = ScriptState::Initialized;
  emitTo(id, ScriptEvent::OnLoad);
  emitTo(id, ScriptEvent::OnStart);
  if (instance->state == ScriptState::Failed) return false;
  instance->state = ScriptState::Running;
  debug_[id].state = instance->state;
  refreshStats();
  return true;
}

bool ScriptSystem::stop(std::uint32_t id) {
  ScriptInstance* instance = script(id);
  if (instance == nullptr) return false;
  emitTo(id, ScriptEvent::OnDestroy);
  instance->state = ScriptState::Loaded;
  debug_[id].state = instance->state;
  refreshStats();
  return true;
}

std::vector<std::uint32_t> ScriptSystem::sortedIds() const {
  std::vector<std::uint32_t> ids = order_;
  std::stable_sort(ids.begin(), ids.end(), [this](std::uint32_t left, std::uint32_t right) {
    const ScriptInstance* a = script(left);
    const ScriptInstance* b = script(right);
    if (a == nullptr || b == nullptr) return false;
    return a->executionOrder < b->executionOrder;
  });
  return ids;
}

void ScriptSystem::update(double deltaTime) {
  ++frame_;
  elapsed_ += deltaTime;
  stats_.totalUpdateMs = 0.0;
  for (std::uint32_t id : sortedIds()) {
    ScriptInstance* instance = script(id);
    if (instance == nullptr || !instance->enabled || instance->state == ScriptState::Failed) continue;
    if (instance->state != ScriptState::Running) continue;
    const auto updateFunction = instance->functions.find(scriptEventName(ScriptEvent::OnUpdate));
    if (updateFunction != instance->functions.end()) {
      (void)invoke(*instance, scriptEventName(ScriptEvent::OnUpdate), {});
      instance->ticks += 1;
    }
    dispatcher_.emit("update:" + instance->name, {ScriptValue::of(deltaTime)});
  }
  stats_.events = dispatcher_.emitCount();
}

void ScriptSystem::fixedUpdate(double step) {
  for (std::uint32_t id : sortedIds()) {
    ScriptInstance* instance = script(id);
    if (instance == nullptr || instance->state != ScriptState::Running) continue;
    (void)invoke(*instance, scriptEventName(ScriptEvent::OnFixedUpdate), {ScriptValue::of(step)});
  }
}

void ScriptSystem::emit(ScriptEvent event, const ScriptArgs& args) {
  for (std::uint32_t id : sortedIds()) {
    emitTo(id, event, args);
  }
}

void ScriptSystem::emitTo(std::uint32_t id, ScriptEvent event, const ScriptArgs& args) {
  ScriptInstance* instance = script(id);
  if (instance == nullptr) return;
  (void)invoke(*instance, scriptEventName(event), args);
}

std::uint32_t ScriptSystem::addComponent(const ScriptDescriptor& component) {
  components_[component.name] = component;
  refreshStats();
  return static_cast<std::uint32_t>(components_.size());
}

bool ScriptSystem::removeComponent(const std::string& name) { return components_.erase(name) > 0; }

const ScriptDescriptor* ScriptSystem::component(const std::string& name) const {
  const auto found = components_.find(name);
  return found == components_.end() ? nullptr : &found->second;
}

std::vector<std::string> ScriptSystem::componentNames() const {
  std::vector<std::string> result;
  result.reserve(components_.size());
  for (const auto& entry : components_) result.push_back(entry.first);
  std::sort(result.begin(), result.end());
  return result;
}

bool ScriptSystem::instantiateComponent(const std::string& name, const std::string& entity) {
  const auto found = components_.find(name);
  if (found == components_.end()) return false;
  const std::uint32_t id = createScript(name, found->second.source, found->second.language);
  ScriptInstance* instance = script(id);
  if (instance == nullptr) return false;
  instance->entity = entity;
  instance->executionOrder = found->second.executionOrder;
  instance->fields = found->second.fields;
  return start(id);
}

bool ScriptSystem::setField(std::uint32_t id, const std::string& field, const ScriptValue& value) {
  ScriptInstance* instance = script(id);
  if (instance == nullptr) return false;
  instance->fields[field] = value;
  return true;
}

ScriptValue ScriptSystem::field(std::uint32_t id, const std::string& field) const {
  const ScriptInstance* instance = script(id);
  if (instance == nullptr) return ScriptValue::nil();
  const auto found = instance->fields.find(field);
  return found == instance->fields.end() ? ScriptValue::nil() : found->second;
}

std::size_t ScriptSystem::pollChanges() {
  if (!hotReload_ || stampProvider_ == nullptr || fileReader_ == nullptr) return 0;
  std::size_t reloaded = 0;
  for (std::uint32_t id : order_) {
    ScriptInstance* instance = script(id);
    if (instance == nullptr || instance->filePath.empty()) continue;
    const std::uint64_t stamp = stampProvider_(instance->filePath);
    if (stamp == 0 || stamp == instance->stamp) continue;
    if (reload(id)) ++reloaded;
  }
  return reloaded;
}

bool ScriptSystem::reload(std::uint32_t id) {
  ScriptInstance* instance = script(id);
  if (instance == nullptr || instance->filePath.empty() || fileReader_ == nullptr) return false;
  std::string source;
  if (!fileReader_(instance->filePath, source)) {
    fail(id, "reload read failed");
    return false;
  }
  instance->source = source;
  instance->stamp = stampProvider_ != nullptr ? stampProvider_(instance->filePath) : 0;
  instance->revisions += 1;
  instance->error.clear();
  if (instance->state == ScriptState::Failed) instance->state = ScriptState::Loaded;
  ++stats_.reloads;
  if (onReload_ != nullptr) onReload_(id, source);
  refreshStats();
  return true;
}

bool ScriptSystem::setBreakpoint(std::uint32_t id, const std::string& function) {
  if (script(id) == nullptr) return false;
  std::vector<std::string>& list = breakpoints_[id];
  if (std::find(list.begin(), list.end(), function) == list.end()) list.push_back(function);
  return true;
}

bool ScriptSystem::clearBreakpoints(std::uint32_t id) { return breakpoints_.erase(id) > 0; }

bool ScriptSystem::paused(std::uint32_t id) const {
  const auto found = pausedScripts_.find(id);
  return found != pausedScripts_.end() && found->second;
}

bool ScriptSystem::resume(std::uint32_t id) {
  const auto found = pausedScripts_.find(id);
  if (found == pausedScripts_.end()) return false;
  found->second = false;
  ScriptDebugInfo& info = debug_[id];
  if (!info.callStack.empty()) info.callStack.pop_back();
  return true;
}

bool ScriptSystem::setPaused(bool paused) {
  pausedAll_ = paused;
  return true;
}

const ScriptDebugInfo& ScriptSystem::debugInfo(std::uint32_t id) const {
  static const ScriptDebugInfo empty{};
  const auto found = debug_.find(id);
  return found == debug_.end() ? empty : found->second;
}

std::vector<ScriptDebugInfo> ScriptSystem::debugSnapshot() const {
  std::vector<ScriptDebugInfo> result;
  for (std::uint32_t id : order_) {
    const auto found = debug_.find(id);
    if (found != debug_.end()) result.push_back(found->second);
  }
  return result;
}

ScriptSystem::ScriptSystem() { registerDefaultApi(); }

void ScriptSystem::registerDefaultApi() {
  api_.bindValue("VERSION", ScriptValue::of("1.0"));
  api_.bindValue("PI", ScriptValue::of(3.14159265358979));
  api_.bind("log", [](ScriptContext& context, const ScriptArgs& args) {
    std::string line;
    for (const ScriptValue& value : args) {
      if (!line.empty()) line += ' ';
      line += value.toString();
    }
    context.print(line);
    return ScriptValue::nil();
  }, "log(...)");
  api_.bind("time", [](ScriptContext& context, const ScriptArgs&) { return ScriptValue::of(context.elapsed); }, "time()");
  api_.bind("deltaTime", [](ScriptContext& context, const ScriptArgs&) { return ScriptValue::of(context.deltaTime); }, "deltaTime()");
  api_.bind("vec2", [](ScriptContext&, const ScriptArgs& args) {
    const Scalar x = args.empty() ? Scalar{0} : static_cast<Scalar>(args[0].asNumber());
    const Scalar y = args.size() < 2 ? Scalar{0} : static_cast<Scalar>(args[1].asNumber());
    return ScriptValue::of(Vec2{x, y});
  }, "vec2(x, y)");
  api_.bind("clamp", [](ScriptContext&, const ScriptArgs& args) {
    if (args.size() < 3) return ScriptValue::of(0.0);
    const double value = args[0].asNumber();
    const double low = args[1].asNumber();
    const double high = args[2].asNumber();
    return ScriptValue::of(std::min(std::max(value, low), high));
  }, "clamp(value, min, max)");
  api_.bind("lerp", [](ScriptContext&, const ScriptArgs& args) {
    if (args.size() < 3) return ScriptValue::of(0.0);
    const double from = args[0].asNumber();
    const double to = args[1].asNumber();
    const double t = args[2].asNumber();
    return ScriptValue::of(from + (to - from) * t);
  }, "lerp(a, b, t)");
  api_.bind("distance", [](ScriptContext&, const ScriptArgs& args) {
    if (args.size() < 2) return ScriptValue::of(0.0);
    return ScriptValue::of(static_cast<double>(args[0].asVector().distance(args[1].asVector())));
  }, "distance(a, b)");
  api_.bind("random", [](ScriptContext&, const ScriptArgs& args) {
    const double low = args.empty() ? 0.0 : args[0].asNumber();
    const double high = args.size() < 2 ? 1.0 : args[1].asNumber();
    const double t = static_cast<double>(std::rand()) / static_cast<double>(RAND_MAX);
    return ScriptValue::of(low + (high - low) * t);
  }, "random(min, max)");
  api_.bind("str", [](ScriptContext&, const ScriptArgs& args) {
    return ScriptValue::of(args.empty() ? std::string{"nil"} : args[0].asText());
  }, "str(value)");
}

void ScriptSystem::refreshStats() {
  ScriptStats stats;
  stats.instances = scripts_.size();
  for (const auto& entry : scripts_) {
    if (entry.second.state == ScriptState::Running) ++stats.running;
    if (entry.second.state == ScriptState::Failed) ++stats.failed;
  }
  stats.components = components_.size();
  stats.reloads = stats_.reloads;
  stats.events = dispatcher_.emitCount();
  stats.bindings = api_.size();
  stats.totalUpdateMs = stats_.totalUpdateMs;
  stats_ = stats;
}

}
