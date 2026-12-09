#pragma once

#include "b2d/math/vec.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class ScriptLanguage : std::uint8_t { Lua = 0, CSharp = 1, Native = 2 };

enum class ScriptState : std::uint8_t {
  Unloaded = 0,
  Loaded = 1,
  Initialized = 2,
  Running = 3,
  Paused = 4,
  Failed = 5,
  Disabled = 6
};

enum class ScriptEvent : std::uint8_t {
  OnLoad = 0,
  OnStart = 1,
  OnUpdate = 2,
  OnFixedUpdate = 3,
  OnRender = 4,
  OnDestroy = 5,
  OnEnable = 6,
  OnDisable = 7,
  OnTriggerEnter = 8,
  OnTriggerExit = 9,
  OnCollision = 10,
  OnMessage = 11,
  OnSave = 12,
  OnLoadSave = 13,
  Count = 14
};

[[nodiscard]] const char* scriptEventName(ScriptEvent event);
[[nodiscard]] const char* scriptStateName(ScriptState state);
[[nodiscard]] const char* scriptLanguageName(ScriptLanguage language);

struct ScriptValue {
  enum class Kind : std::uint8_t { Nil = 0, Bool = 1, Number = 2, Text = 3, Vector = 4 };

  Kind kind = Kind::Nil;
  bool boolean = false;
  double number = 0.0;
  std::string text;
  Vec2 vector{};

  [[nodiscard]] static ScriptValue nil();
  [[nodiscard]] static ScriptValue of(bool value);
  [[nodiscard]] static ScriptValue of(double value);
  [[nodiscard]] static ScriptValue of(int value);
  [[nodiscard]] static ScriptValue of(Scalar value);
  [[nodiscard]] static ScriptValue of(const char* value);
  [[nodiscard]] static ScriptValue of(std::string value);
  [[nodiscard]] static ScriptValue of(const Vec2& value);
  [[nodiscard]] bool isNil() const noexcept { return kind == Kind::Nil; }
  [[nodiscard]] bool asBool(bool fallback = false) const;
  [[nodiscard]] double asNumber(double fallback = 0.0) const;
  [[nodiscard]] std::string asText() const;
  [[nodiscard]] Vec2 asVector() const;
  [[nodiscard]] std::string toString() const;
};

using ScriptArgs = std::vector<ScriptValue>;
using ScriptReturn = ScriptValue;

struct ScriptContext {
  std::string scriptId;
  std::string entity;
  ScriptLanguage language = ScriptLanguage::Lua;
  double deltaTime = 0.0;
  double elapsed = 0.0;
  std::uint64_t frame = 0;
  std::unordered_map<std::string, ScriptValue> globals;
  std::function<void(const std::string&)> log;

  [[nodiscard]] ScriptValue global(const std::string& key) const;
  void setGlobal(const std::string& key, const ScriptValue& value);
  void print(const std::string& message) const;
};

using ScriptFunction = std::function<ScriptReturn(ScriptContext&, const ScriptArgs&)>;
using NativeBinding = std::function<ScriptReturn(ScriptContext&, const ScriptArgs&)>;

struct ScriptApiFunction {
  std::string name;
  std::string signature;
  NativeBinding binding;
  bool constant = false;
  ScriptValue value{};
};

class ScriptApi {
 public:
  void bind(const std::string& name, NativeBinding binding, const std::string& signature = "");
  void bindValue(const std::string& name, const ScriptValue& value);
  bool has(const std::string& name) const;
  [[nodiscard]] ScriptValue call(ScriptContext& context, const std::string& name, const ScriptArgs& args) const;
  [[nodiscard]] std::vector<std::string> names() const;
  [[nodiscard]] std::size_t size() const noexcept { return functions_.size(); }
  void clear();

 private:
  std::unordered_map<std::string, ScriptApiFunction> functions_;
};

struct ScriptHook {
  std::string owner;
  std::string function;
  int priority = 0;
  bool once = false;
};

class EventDispatcher {
 public:
  int subscribe(const std::string& event, const std::string& owner, std::function<void(const ScriptArgs&)> handler,
                int priority = 0);
  bool unsubscribe(int id);
  void unsubscribeOwner(const std::string& owner);
  std::size_t emit(const std::string& event, const ScriptArgs& args = {});
  [[nodiscard]] std::size_t listenerCount(const std::string& event) const;
  [[nodiscard]] std::size_t eventCount() const noexcept { return listeners_.size(); }
  [[nodiscard]] std::size_t emitCount() const noexcept { return emitCount_; }
  void clear();

 private:
  struct Listener {
    int id = 0;
    std::string owner;
    int priority = 0;
    std::function<void(const ScriptArgs&)> handler;
  };

  std::unordered_map<std::string, std::vector<Listener>> listeners_;
  int nextId_ = 1;
  std::size_t emitCount_ = 0;
};

struct ScriptDescriptor {
  std::string name;
  ScriptLanguage language = ScriptLanguage::Lua;
  std::string source;
  std::string filePath;
  bool enabled = true;
  int executionOrder = 0;
  std::vector<std::string> dependencies;
  std::unordered_map<std::string, ScriptValue> fields;
};

class ScriptSystem;

struct ScriptInstance {
  std::uint32_t id = 0;
  std::string name;
  std::string entity;
  ScriptLanguage language = ScriptLanguage::Lua;
  ScriptState state = ScriptState::Unloaded;
  std::string source;
  std::string filePath;
  std::string error;
  bool enabled = true;
  int executionOrder = 0;
  std::uint64_t revisions = 0;
  std::uint64_t ticks = 0;
  std::unordered_map<std::string, ScriptFunction> functions;
  std::unordered_map<std::string, ScriptValue> fields;
  std::uint64_t stamp = 0;
};

struct ScriptDebugInfo {
  std::string scriptId;
  ScriptState state = ScriptState::Unloaded;
  std::string lastEvent;
  std::string lastError;
  double lastDurationMs = 0.0;
  std::uint64_t calls = 0;
  std::vector<std::string> callStack;
  std::vector<std::string> logLines;
};

struct ScriptStats {
  std::size_t instances = 0;
  std::size_t running = 0;
  std::size_t failed = 0;
  std::size_t components = 0;
  std::size_t reloads = 0;
  std::size_t events = 0;
  std::size_t bindings = 0;
  double totalUpdateMs = 0.0;
};

class ScriptSystem {
 public:
  ScriptSystem();
  ScriptSystem(const ScriptSystem&) = delete;
  ScriptSystem& operator=(const ScriptSystem&) = delete;

  [[nodiscard]] ScriptApi& api() noexcept { return api_; }
  [[nodiscard]] const ScriptApi& api() const noexcept { return api_; }
  [[nodiscard]] EventDispatcher& events() noexcept { return dispatcher_; }
  [[nodiscard]] const EventDispatcher& events() const noexcept { return dispatcher_; }

  std::uint32_t createScript(const std::string& name, const std::string& source, ScriptLanguage language = ScriptLanguage::Lua);
  bool removeScript(std::uint32_t id);
  [[nodiscard]] ScriptInstance* script(std::uint32_t id);
  [[nodiscard]] const ScriptInstance* script(std::uint32_t id) const;
  [[nodiscard]] ScriptInstance* scriptByName(const std::string& name);
  [[nodiscard]] std::vector<std::uint32_t> scriptIds() const;
  [[nodiscard]] std::size_t scriptCount() const noexcept { return order_.size(); }

  bool bindFunction(std::uint32_t id, const std::string& name, ScriptFunction function);
  bool bindFunction(std::uint32_t id, ScriptEvent event, ScriptFunction function);
  bool hasFunction(std::uint32_t id, const std::string& name) const;
  [[nodiscard]] ScriptValue callFunction(std::uint32_t id, const std::string& name, const ScriptArgs& args = {});
  [[nodiscard]] ScriptValue callBetween(std::uint32_t fromId, const std::string& name, std::uint32_t toId,
                                        const ScriptArgs& args = {});
  bool attach(std::uint32_t id, const std::string& entity);
  bool detach(std::uint32_t id);
  [[nodiscard]] std::vector<std::uint32_t> scriptsFor(const std::string& entity) const;

  bool enable(std::uint32_t id, bool enabled);
  bool start(std::uint32_t id);
  bool stop(std::uint32_t id);
  void update(double deltaTime);
  void fixedUpdate(double step);
  void emit(ScriptEvent event, const ScriptArgs& args = {});
  void emitTo(std::uint32_t id, ScriptEvent event, const ScriptArgs& args = {});

  std::uint32_t addComponent(const ScriptDescriptor& component);
  bool removeComponent(const std::string& name);
  [[nodiscard]] const ScriptDescriptor* component(const std::string& name) const;
  [[nodiscard]] std::vector<std::string> componentNames() const;
  [[nodiscard]] std::size_t componentCount() const noexcept { return components_.size(); }
  bool instantiateComponent(const std::string& name, const std::string& entity);
  bool setField(std::uint32_t id, const std::string& field, const ScriptValue& value);
  [[nodiscard]] ScriptValue field(std::uint32_t id, const std::string& field) const;

  void setFileReader(std::function<bool(const std::string&, std::string&)> reader) { fileReader_ = std::move(reader); }
  void setStampProvider(std::function<std::uint64_t(const std::string&)> provider) { stampProvider_ = std::move(provider); }
  void setHotReload(bool enabled) noexcept { hotReload_ = enabled; }
  [[nodiscard]] bool hotReload() const noexcept { return hotReload_; }
  [[nodiscard]] std::size_t pollChanges();
  bool reload(std::uint32_t id);
  void setOnReload(std::function<void(std::uint32_t, const std::string&)> handler) { onReload_ = std::move(handler); }

  bool setBreakpoint(std::uint32_t id, const std::string& function);
  bool clearBreakpoints(std::uint32_t id);
  [[nodiscard]] bool paused(std::uint32_t id) const;
  bool resume(std::uint32_t id);
  bool setPaused(bool paused);
  [[nodiscard]] bool paused() const noexcept { return pausedAll_; }
  [[nodiscard]] const ScriptDebugInfo& debugInfo(std::uint32_t id) const;
  [[nodiscard]] std::vector<ScriptDebugInfo> debugSnapshot() const;
  void log(std::uint32_t id, const std::string& line) const;

  void setOnError(std::function<void(std::uint32_t, const std::string&)> handler) { onError_ = std::move(handler); }
  [[nodiscard]] const ScriptStats& stats() const noexcept { return stats_; }
  void refreshStats();

 private:
  [[nodiscard]] ScriptContext makeContext(const ScriptInstance& instance, double deltaTime) const;
  [[nodiscard]] ScriptValue invoke(ScriptInstance& instance, const std::string& function, const ScriptArgs& args);
  [[nodiscard]] std::vector<std::uint32_t> sortedIds() const;
  void registerDefaultApi();
  void fail(std::uint32_t id, const std::string& message);

  ScriptApi api_{};
  EventDispatcher dispatcher_{};
  std::unordered_map<std::uint32_t, ScriptInstance> scripts_;
  std::vector<std::uint32_t> order_;
  std::unordered_map<std::string, ScriptDescriptor> components_;
  mutable std::unordered_map<std::uint32_t, ScriptDebugInfo> debug_;
  std::unordered_map<std::uint32_t, std::vector<std::string>> breakpoints_;
  std::unordered_map<std::uint32_t, bool> pausedScripts_;
  std::function<bool(const std::string&, std::string&)> fileReader_;
  std::function<std::uint64_t(const std::string&)> stampProvider_;
  std::function<void(std::uint32_t, const std::string&)> onReload_;
  std::function<void(std::uint32_t, const std::string&)> onError_;
  ScriptStats stats_{};
  std::uint32_t nextId_ = 1;
  std::uint64_t frame_ = 0;
  double elapsed_ = 0.0;
  bool hotReload_ = false;
  bool pausedAll_ = false;
};

}
