#pragma once

#include "b2d/core/event_bus.hpp"
#include "b2d/ecs/world.hpp"
#include "b2d/math/vec.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class PluginState : std::uint8_t {
  Registered = 0,
  Initialized = 1,
  Started = 2,
  Stopped = 3,
  Failed = 4
};

struct PluginInfo {
  std::string id;
  std::string version = "1.0.0";
  std::string author;
  std::string description;
  std::vector<std::string> dependencies;
  int priority = 0;
};

class PluginContext {
 public:
  PluginContext(World& world, EventBus& events) noexcept : world_(&world), events_(&events) {}

  [[nodiscard]] World& world() noexcept { return *world_; }
  [[nodiscard]] EventBus& events() noexcept { return *events_; }

  template <typename T>
  [[nodiscard]] T* service() const noexcept {
    const auto found = services_.find(componentTypeId<T>());
    if (found == services_.end()) return nullptr;
    return static_cast<T*>(found->second);
  }

  void log(const std::string& message);

  template <typename T>
  void setService(T* service) {
    services_[componentTypeId<T>()] = static_cast<void*>(service);
  }

 private:
  World* world_ = nullptr;
  EventBus* events_ = nullptr;
  std::unordered_map<std::uint32_t, void*> services_;
};

class Plugin {
 public:
  virtual ~Plugin() = default;

  [[nodiscard]] virtual PluginInfo info() const = 0;
  virtual bool onInitialize(PluginContext& context) {
    (void)context;
    return true;
  }
  virtual void onStart(PluginContext& context) { (void)context; }
  virtual void onStop(PluginContext& context) { (void)context; }
  virtual void onUpdate(PluginContext& context, Scalar deltaTime) {
    (void)context;
    (void)deltaTime;
  }
  virtual void onShutdown(PluginContext& context) { (void)context; }
};

struct PluginEntry {
  std::unique_ptr<Plugin> instance;
  PluginInfo info{};
  PluginState state = PluginState::Registered;
  std::string error;
};

class PluginManager {
 public:
  PluginManager(World& world, EventBus& events) : context_(world, events) {}
  PluginManager(const PluginManager&) = delete;
  PluginManager& operator=(const PluginManager&) = delete;

  [[nodiscard]] bool registerPlugin(std::unique_ptr<Plugin> plugin);
  [[nodiscard]] bool unregisterPlugin(const std::string& id);
  [[nodiscard]] bool has(const std::string& id) const;

  [[nodiscard]] bool initializeAll();
  void startAll();
  void stopAll();
  void updateAll(Scalar deltaTime);
  void shutdownAll();

  [[nodiscard]] Plugin* plugin(const std::string& id) noexcept;
  [[nodiscard]] PluginState state(const std::string& id) const;
  [[nodiscard]] const std::string& lastError(const std::string& id) const;
  [[nodiscard]] std::vector<std::string> ids() const;
  [[nodiscard]] std::size_t count() const noexcept { return entries_.size(); }
  [[nodiscard]] PluginContext& context() noexcept { return context_; }

 private:
  [[nodiscard]] PluginEntry* find(const std::string& id) noexcept;
  [[nodiscard]] const PluginEntry* find(const std::string& id) const noexcept;
  void sortByPriority();
  [[nodiscard]] bool dependenciesReady(const PluginInfo& info) const;

  std::vector<PluginEntry> entries_;
  PluginContext context_;
  std::string empty_;
};

}
