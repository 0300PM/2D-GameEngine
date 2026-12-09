#pragma once

#include "b2d/ecs/component.hpp"
#include "b2d/ecs/entity.hpp"
#include "b2d/ecs/schedule.hpp"
#include "b2d/math/transform.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace b2d {

class World;

struct WorldStats {
  std::size_t entities = 0;
  std::size_t activeEntities = 0;
  std::size_t components = 0;
  std::size_t queuedDestroy = 0;
  std::size_t capacity = 0;
  std::uint32_t nextId = 0;
};

class World {
 public:
  explicit World(std::size_t capacity = 256);
  ~World();

  World(const World&) = delete;
  World& operator=(const World&) = delete;
  World(World&&) noexcept;
  World& operator=(World&&) noexcept;

  [[nodiscard]] EntityId create(const Transform& local = Transform{}, EntityId parent = nullEntity, bool active = true);
  [[nodiscard]] bool destroy(EntityId id);
  void destroyQueued();
  void clear();

  [[nodiscard]] bool alive(EntityId id) const noexcept;
  [[nodiscard]] std::size_t count() const noexcept { return count_; }
  [[nodiscard]] std::size_t activeCount() const noexcept { return activeCount_; }
  [[nodiscard]] const WorldStats& stats() const noexcept;
  [[nodiscard]] std::size_t capacity() const noexcept { return slots_.size(); }

  [[nodiscard]] Entity* get(EntityId id) noexcept;
  [[nodiscard]] const Entity* get(EntityId id) const noexcept;

  [[nodiscard]] const Transform& worldTransform(EntityId id) noexcept;
  [[nodiscard]] const Transform& localTransform(EntityId id) const noexcept;
  [[nodiscard]] EntityId parent(EntityId id) const noexcept;
  [[nodiscard]] const std::vector<EntityId>& children(EntityId id) const noexcept;
  [[nodiscard]] bool activeInHierarchy(EntityId id) const noexcept;
  [[nodiscard]] std::uint32_t depth(EntityId id) const noexcept;

  void setLocalTransform(EntityId id, const Transform& transform) noexcept;
  void setPosition(EntityId id, Scalar x, Scalar y) noexcept;
  void translate(EntityId id, Scalar dx, Scalar dy) noexcept;
  void setRotation(EntityId id, Scalar radians) noexcept;
  void rotate(EntityId id, Scalar deltaRadians) noexcept;
  void setScale(EntityId id, Scalar scaleX, Scalar scaleY) noexcept;
  void setScale(EntityId id, Scalar uniformScale) noexcept { setScale(id, uniformScale, uniformScale); }

  [[nodiscard]] bool setActive(EntityId id, bool active);
  [[nodiscard]] bool setVisible(EntityId id, bool visible);

  [[nodiscard]] bool attach(EntityId child, EntityId parent);
  [[nodiscard]] bool detach(EntityId child);
  [[nodiscard]] bool isAncestor(EntityId ancestor, EntityId descendant) const noexcept;

  [[nodiscard]] bool addTag(EntityId id, const std::string& tag);
  [[nodiscard]] bool removeTag(EntityId id, const std::string& tag);
  [[nodiscard]] bool hasTag(EntityId id, std::string_view tag) const noexcept;
  [[nodiscard]] bool hasAnyTag(EntityId id, const std::vector<std::string>& tags) const noexcept;
  [[nodiscard]] bool hasAllTags(EntityId id, const std::vector<std::string>& tags) const noexcept;

  void setName(EntityId id, std::string name);
  [[nodiscard]] const std::string& name(EntityId id) const noexcept;
  [[nodiscard]] EntityId findByName(std::string_view name) const noexcept;

  [[nodiscard]] std::vector<EntityId> findByTag(std::string_view tag) const;
  [[nodiscard]] std::vector<EntityId> findByTags(const std::vector<std::string>& tags, bool requireAll) const;
  [[nodiscard]] std::vector<EntityId> findIf(const std::function<bool(const Entity&)>& predicate) const;
  [[nodiscard]] EntityId findFirst(const std::function<bool(const Entity&)>& predicate) const noexcept;

  [[nodiscard]] Component* addComponent(EntityId id, std::unique_ptr<Component> component);
  [[nodiscard]] Component* getComponent(EntityId id, std::uint32_t typeId) noexcept;
  [[nodiscard]] const Component* getComponent(EntityId id, std::uint32_t typeId) const noexcept;
  [[nodiscard]] std::vector<Component*> components(EntityId id);
  [[nodiscard]] bool removeComponent(EntityId id, std::uint32_t typeId);
  [[nodiscard]] std::size_t componentCount() const noexcept { return componentCount_; }

  template <typename T, typename... Args>
  T* add(EntityId id, Args&&... args) {
    auto component = std::make_unique<T>(std::forward<Args>(args)...);
    T* raw = component.get();
    if (addComponent(id, std::move(component)) == nullptr) return nullptr;
    return raw;
  }

  template <typename T>
  [[nodiscard]] T* get(EntityId id) noexcept {
    auto* component = getComponent(id, componentTypeId<T>());
    return static_cast<T*>(component);
  }

  template <typename T>
  [[nodiscard]] const T* get(EntityId id) const noexcept {
    const auto* component = getComponent(id, componentTypeId<T>());
    return static_cast<const T*>(component);
  }

  template <typename T>
  [[nodiscard]] bool remove(EntityId id) {
    return removeComponent(id, componentTypeId<T>());
  }

  void markWorldDirty(EntityId id) noexcept;
  void markRenderDirty(EntityId id) noexcept;
  void markComponentsDirty() noexcept;
  [[nodiscard]] bool componentsDirty() const noexcept { return componentsDirty_; }
  [[nodiscard]] Schedule& schedule() noexcept { return schedule_; }

  void forEach(const std::function<void(EntityId, Entity&)>& visitor);
  void forEachActive(const std::function<void(EntityId, Entity&)>& visitor);

  [[nodiscard]] std::vector<EntityId> allEntities() const;
  [[nodiscard]] std::vector<EntityId> rootEntities() const;

  void update(Scalar deltaTime);
  void fixedUpdate(Scalar fixedDelta);

  [[nodiscard]] std::uint32_t version() const noexcept { return version_; }

 private:
  void recomputeActivation(EntityId id);
  void recomputeWorld(EntityId id);
  void destroyRecursive(EntityId id);
  void attachComponent(Entity* entity, Component* component);
  void detachComponent(Component* component);
  void refreshStats();

  std::vector<Entity> slots_;
  std::vector<EntityId> freeIds_;
  EntityId nextId_ = 1u;
  std::size_t count_ = 0;
  std::size_t activeCount_ = 0;
  std::size_t componentCount_ = 0;
  std::vector<EntityId> destroyQueue_;
  Schedule schedule_;
  bool componentsDirty_ = true;
  std::uint32_t version_ = 0;
  mutable WorldStats stats_{};
};

}
