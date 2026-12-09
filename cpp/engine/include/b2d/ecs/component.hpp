#pragma once

#include "b2d/ecs/entity.hpp"
#include "b2d/ecs/schedule.hpp"
#include "b2d/ecs/world.hpp"
#include "b2d/math/transform.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>

namespace b2d {

class World;

class Component {
 public:
  Component() = default;
  virtual ~Component() = default;

  Component(const Component&) = delete;
  Component& operator=(const Component&) = delete;
  Component(Component&&) = delete;
  Component& operator=(Component&&) = delete;

  [[nodiscard]] EntityId owner() const noexcept { return owner_; }
  [[nodiscard]] bool enabled() const noexcept { return enabled_; }
  [[nodiscard]] SystemPhase phase() const noexcept { return phase_; }
  [[nodiscard]] int order() const noexcept { return order_; }
  [[nodiscard]] std::uint32_t sequence() const noexcept { return sequence_; }
  [[nodiscard]] std::uint32_t typeId() const noexcept { return typeId_; }
  [[nodiscard]] bool attached() const noexcept { return owner_ != nullEntity; }

  template <typename T>
  [[nodiscard]] T* getComponent() noexcept;

  void setEnabled(bool value) {
    if (enabled_ == value) return;
    enabled_ = value;
    if (attached()) {
      if (value && activeInHierarchy_) onEnable();
      if (!value && activeInHierarchy_) onDisable();
      markDirty();
    }
  }

  void setPhase(SystemPhase value) {
    if (phase_ == value) return;
    phase_ = value;
    markDirty();
  }

  void setOrder(int value) {
    if (order_ == value) return;
    order_ = value;
    markDirty();
  }

  virtual void onAttach() {}
  virtual void onDetach() {}
  virtual void onEnable() {}
  virtual void onDisable() {}
  virtual void onUpdate(Scalar deltaTime) { (void)deltaTime; }
  virtual void onFixedUpdate(Scalar fixedDelta) { (void)fixedDelta; }
  virtual void onDestroy() {}
  virtual void onSerialize(std::string& output) const { (void)output; }
  [[nodiscard]] virtual const char* typeName() const noexcept { return "Component"; }

  [[nodiscard]] World* world() const noexcept { return world_; }

  template <typename T>
  [[nodiscard]] T* entity() noexcept {
    return world_ == nullptr ? nullptr : world_->get<T>(owner_);
  }

 protected:
  void markDirty();

  EntityId owner_ = nullEntity;
  World* world_ = nullptr;
  bool enabled_ = true;
  bool activeInHierarchy_ = false;
  SystemPhase phase_ = SystemPhase::Behavior;
  int order_ = 0;
  std::uint32_t sequence_ = 0;
  std::uint32_t typeId_ = 0;

  friend class World;
};

template <typename T>
class ComponentRegistry {
 public:
  [[nodiscard]] static std::uint32_t typeId() {
    static const std::uint32_t id = ++counter_;
    return id;
  }

 private:
  inline static std::uint32_t counter_ = 0;
};

template <typename T>
[[nodiscard]] std::uint32_t componentTypeId() {
  return ComponentRegistry<T>::typeId();
}

}
