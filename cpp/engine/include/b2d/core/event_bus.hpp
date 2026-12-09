#pragma once

#include "b2d/core/vector.hpp"
#include "b2d/math/scalar.hpp"
#include "b2d/math/vec.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

class World;

using EventId = std::uint64_t;

class EventBus {
 public:
  using Handler = std::function<void(const void*)>;

  struct TypedHandler {
    EventId id = 0;
    std::string event;
    Handler handler;
    bool once = false;
  };

  EventBus() = default;
  EventBus(const EventBus&) = delete;
  EventBus& operator=(const EventBus&) = delete;

  template <typename T>
  EventId on(const std::string& event, std::function<void(const T&)> handler) {
    TypedHandler entry;
    entry.id = ++nextId_;
    entry.event = event;
    entry.handler = [callback = std::move(handler)](const void* payload) {
      if (payload == nullptr) return;
      callback(*static_cast<const T*>(payload));
    };
    handlers_[event].push_back(std::move(entry));
    return nextId_;
  }

  template <typename T>
  EventId once(const std::string& event, std::function<void(const T&)> handler) {
    const EventId id = on<T>(event, std::move(handler));
    for (auto& entry : handlers_[event]) {
      if (entry.id == id) entry.once = true;
    }
    return id;
  }

  [[nodiscard]] bool off(const std::string& event, EventId id);
  void off(EventId id);
  void offAll(const std::string& event);

  template <typename T>
  void emit(const std::string& event, const T& payload) {
    emitRaw(event, &payload);
  }

  void emitRaw(const std::string& event, const void* payload);

  template <typename T>
  [[nodiscard]] bool emitCancelable(const std::string& event, T& payload) {
    bool cancelled = false;
    emitRawCancelable(event, &payload, cancelled);
    return cancelled;
  }

  void emitRawCancelable(const std::string& event, const void* payload, bool& cancelled);

  void update();
  void clear();
  void clearPrefix(const std::string& prefix);

  [[nodiscard]] std::size_t listenerCount(const std::string& event) const;
  [[nodiscard]] std::size_t totalListeners() const noexcept;
  [[nodiscard]] const std::vector<std::string>& eventNames() const noexcept { return names_; }

  void setErrorHandler(std::function<void(const std::string&, const std::string&)> handler) {
    errorHandler_ = std::move(handler);
  }

 private:
  void invoke(const TypedHandler& entry, const void* payload);

  std::unordered_map<std::string, std::vector<TypedHandler>> handlers_;
  std::vector<TypedHandler> pending_;
  std::vector<std::string> names_;
  std::vector<std::string> queue_;
  std::function<void(const std::string&, const std::string&)> errorHandler_;
  EventId nextId_ = 0;
  bool emitting_ = false;
};

struct EngineEvents {
  static constexpr const char* engineStarted = "engine:started";
  static constexpr const char* engineStopped = "engine:stopped";
  static constexpr const char* enginePaused = "engine:paused";
  static constexpr const char* engineResumed = "engine:resumed";
  static constexpr const char* timeScaleChanged = "engine:timeScale";
  static constexpr const char* sceneStarted = "scene:started";
  static constexpr const char* sceneStopped = "scene:stopped";
  static constexpr const char* objectCreated = "object:created";
  static constexpr const char* objectDestroyed = "object:destroyed";
  static constexpr const char* assetLoaded = "asset:loaded";
  static constexpr const char* assetFailed = "asset:failed";
  static constexpr const char* audioUnlocked = "audio:unlocked";
  static constexpr const char* collisionStart = "physics:collision-start";
  static constexpr const char* collisionEnd = "physics:collision-end";
  static constexpr const char* overlapStart = "physics:overlap-start";
  static constexpr const char* resize = "engine:resize";
  static constexpr const char* visibilityChanged = "engine:visibility";
  static constexpr const char* inputAction = "input:action";
};

}
