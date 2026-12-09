#include "b2d/ecs/world.hpp"

#include <algorithm>

namespace b2d {

void Component::markDirty() {
  if (world_ == nullptr || owner_ == nullEntity) return;
  world_->markComponentsDirty();
}

void Schedule::rebuild(World& world) {
  entries_.clear();
  const std::vector<EntityId> ids = world.allEntities();
  std::size_t expected = world.componentCount();
  entries_.reserve(expected);
  for (const EntityId id : ids) {
    const Entity* entity = world.get(id);
    if (entity == nullptr || !entity->activeInHierarchy) continue;
    for (const auto& component : entity->components) {
      if (component == nullptr || !component->enabled()) continue;
      entries_.push_back(ScheduleEntry{id, component.get(), component->phase(), component->order(), component->sequence()});
    }
  }
  std::sort(entries_.begin(), entries_.end(), [](const ScheduleEntry& left, const ScheduleEntry& right) {
    return Schedule::before(left, right);
  });
  phaseRanges_.assign(static_cast<std::size_t>(SystemPhase::Count) + 1u, 0u);
  std::size_t cursor = 0;
  for (std::uint32_t rank = 0; rank < static_cast<std::uint32_t>(SystemPhase::Count); ++rank) {
    while (cursor < entries_.size() && phaseRank(entries_[cursor].phase) == rank) ++cursor;
    phaseRanges_[rank + 1u] = static_cast<std::uint32_t>(cursor);
  }
  dirty_ = false;
  ++revision_;
}

std::vector<Component*> Schedule::phaseComponents(SystemPhase phase) {
  std::vector<Component*> out;
  if (dirty_) return out;
  const auto rank = static_cast<std::size_t>(phase);
  if (rank + 1u >= phaseRanges_.size()) return out;
  const std::uint32_t begin = phaseRanges_[rank];
  const std::uint32_t end = phaseRanges_[rank + 1u];
  out.reserve(end - begin);
  for (std::uint32_t index = begin; index < end; ++index) out.push_back(entries_[index].component);
  return out;
}

void Schedule::clear() noexcept {
  entries_.clear();
  phaseRanges_.clear();
  dirty_ = true;
  ++revision_;
}

World::World(std::size_t capacity) {
  slots_.resize(capacity < 16u ? 16u : capacity);
  schedule_.clear();
}

World::~World() = default;

World::World(World&& other) noexcept
    : slots_(std::move(other.slots_)),
      freeIds_(std::move(other.freeIds_)),
      nextId_(other.nextId_),
      count_(other.count_),
      activeCount_(other.activeCount_),
      componentCount_(other.componentCount_),
      destroyQueue_(std::move(other.destroyQueue_)),
      schedule_(std::move(other.schedule_)),
      componentsDirty_(other.componentsDirty_),
      version_(other.version_) {
  other.nextId_ = 1u;
  other.count_ = 0;
  other.activeCount_ = 0;
  other.componentCount_ = 0;
}

World& World::operator=(World&& other) noexcept {
  if (this == &other) return *this;
  slots_ = std::move(other.slots_);
  freeIds_ = std::move(other.freeIds_);
  nextId_ = other.nextId_;
  count_ = other.count_;
  activeCount_ = other.activeCount_;
  componentCount_ = other.componentCount_;
  destroyQueue_ = std::move(other.destroyQueue_);
  schedule_ = std::move(other.schedule_);
  componentsDirty_ = other.componentsDirty_;
  version_ = other.version_;
  other.nextId_ = 1u;
  other.count_ = 0;
  other.activeCount_ = 0;
  other.componentCount_ = 0;
  return *this;
}

EntityId World::create(const Transform& local, EntityId parent, bool active) {
  EntityId id = nullEntity;
  if (!freeIds_.empty()) {
    id = freeIds_.back();
    freeIds_.pop_back();
  } else {
    if (nextId_ >= slots_.size()) slots_.resize(static_cast<std::size_t>(nextId_) * 2u);
    id = nextId_++;
  }
  Entity& entity = slots_[id];
  entity = Entity{};
  entity.id = id;
  entity.alive = true;
  entity.local = local;
  entity.world = local;
  entity.visibility.active = active;
  entity.visibility.visible = true;
  entity.activeInHierarchy = active;
  entity.worldDirty = false;
  if (parent != nullEntity && alive(parent)) {
    entity.parent = parent;
    entity.depth = slots_[parent].depth + 1u;
    entity.activeInHierarchy = active && slots_[parent].activeInHierarchy;
    slots_[parent].children.push_back(id);
  }
  ++count_;
  if (entity.activeInHierarchy) ++activeCount_;
  markWorldDirty(id);
  componentsDirty_ = true;
  ++version_;
  return id;
}

bool World::destroy(EntityId id) {
  if (!alive(id)) return false;
  destroyRecursive(id);
  ++version_;
  return true;
}

void World::destroyRecursive(EntityId id) {
  Entity& entity = slots_[id];
  if (!entity.alive) return;
  std::vector<EntityId> stack{id};
  while (!stack.empty()) {
    const EntityId current = stack.back();
    stack.pop_back();
    Entity& target = slots_[current];
    if (!target.alive) continue;
    for (const EntityId child : target.children) stack.push_back(child);
    for (auto& component : target.components) {
      if (component == nullptr) continue;
      detachComponent(component.get());
    }
    target.components.clear();
    if (target.parent != nullEntity && alive(target.parent)) {
      auto& siblings = slots_[target.parent].children;
      const auto iterator = std::find(siblings.begin(), siblings.end(), current);
      if (iterator != siblings.end()) siblings.erase(iterator);
    }
    if (target.activeInHierarchy && activeCount_ > 0) --activeCount_;
    if (count_ > 0) --count_;
    target.alive = false;
    target.children.clear();
    target.tags.values.clear();
    target.parent = nullEntity;
    target.components.clear();
    freeIds_.push_back(current);
  }
  componentsDirty_ = true;
  schedule_.markDirty();
}

void World::destroyQueued() {
  if (destroyQueue_.empty()) return;
  const std::vector<EntityId> queue = destroyQueue_;
  destroyQueue_.clear();
  for (const EntityId id : queue) (void)destroy(id);
}

void World::clear() {
  for (auto& entity : slots_) {
    if (!entity.alive) continue;
    for (auto& component : entity.components) {
      if (component == nullptr) continue;
      detachComponent(component.get());
    }
    entity = Entity{};
  }
  freeIds_.clear();
  nextId_ = 1u;
  count_ = 0;
  activeCount_ = 0;
  componentCount_ = 0;
  destroyQueue_.clear();
  schedule_.clear();
  componentsDirty_ = true;
  ++version_;
}

bool World::alive(EntityId id) const noexcept { return id < slots_.size() && slots_[id].alive; }

const WorldStats& World::stats() const noexcept {
  stats_.entities = count_;
  stats_.activeEntities = activeCount_;
  stats_.components = componentCount_;
  stats_.queuedDestroy = destroyQueue_.size();
  stats_.capacity = slots_.size();
  stats_.nextId = nextId_;
  return stats_;
}

Entity* World::get(EntityId id) noexcept { return alive(id) ? &slots_[id] : nullptr; }

const Entity* World::get(EntityId id) const noexcept { return alive(id) ? &slots_[id] : nullptr; }

const Transform& World::worldTransform(EntityId id) noexcept {
  Entity& entity = slots_[id];
  if (entity.worldDirty) recomputeWorld(id);
  return entity.world;
}

const Transform& World::localTransform(EntityId id) const noexcept { return slots_[id].local; }

EntityId World::parent(EntityId id) const noexcept { return alive(id) ? slots_[id].parent : nullEntity; }

const std::vector<EntityId>& World::children(EntityId id) const noexcept { return slots_[id].children; }

bool World::activeInHierarchy(EntityId id) const noexcept { return alive(id) && slots_[id].activeInHierarchy; }

std::uint32_t World::depth(EntityId id) const noexcept { return alive(id) ? slots_[id].depth : 0u; }

void World::setLocalTransform(EntityId id, const Transform& transform) noexcept {
  if (!alive(id)) return;
  slots_[id].local = transform;
  markWorldDirty(id);
}

void World::setPosition(EntityId id, Scalar x, Scalar y) noexcept {
  if (!alive(id)) return;
  slots_[id].local.position = Vec2{x, y};
  markWorldDirty(id);
}

void World::translate(EntityId id, Scalar dx, Scalar dy) noexcept {
  if (!alive(id)) return;
  slots_[id].local.position.x += dx;
  slots_[id].local.position.y += dy;
  markWorldDirty(id);
}

void World::setRotation(EntityId id, Scalar radians) noexcept {
  if (!alive(id)) return;
  slots_[id].local.rotation = radians;
  markWorldDirty(id);
}

void World::rotate(EntityId id, Scalar deltaRadians) noexcept {
  if (!alive(id)) return;
  slots_[id].local.rotation += deltaRadians;
  markWorldDirty(id);
}

void World::setScale(EntityId id, Scalar scaleX, Scalar scaleY) noexcept {
  if (!alive(id)) return;
  slots_[id].local.scale = Vec2{scaleX, scaleY};
  markWorldDirty(id);
}

bool World::setActive(EntityId id, bool active) {
  if (!alive(id)) return false;
  Entity& entity = slots_[id];
  if (entity.visibility.active == active) return false;
  entity.visibility.active = active;
  recomputeActivation(id);
  return true;
}

bool World::setVisible(EntityId id, bool visible) {
  if (!alive(id)) return false;
  Entity& entity = slots_[id];
  if (entity.visibility.visible == visible) return false;
  entity.visibility.visible = visible;
  entity.dirtyFlags |= dirtyBit(DirtyFlag::Render);
  return true;
}

bool World::attach(EntityId child, EntityId parentId) {
  if (!alive(child) || !alive(parentId) || child == parentId) return false;
  if (isAncestor(child, parentId)) return false;
  Entity& target = slots_[child];
  if (target.parent != nullEntity) (void)detach(child);
  target.parent = parentId;
  target.depth = slots_[parentId].depth + 1u;
  slots_[parentId].children.push_back(child);
  recomputeActivation(child);
  markWorldDirty(child);
  componentsDirty_ = true;
  ++version_;
  return true;
}

bool World::detach(EntityId child) {
  if (!alive(child)) return false;
  Entity& entity = slots_[child];
  const EntityId currentParent = entity.parent;
  if (currentParent == nullEntity) return false;
  auto& siblings = slots_[currentParent].children;
  const auto iterator = std::find(siblings.begin(), siblings.end(), child);
  if (iterator != siblings.end()) siblings.erase(iterator);
  entity.parent = nullEntity;
  entity.depth = 0u;
  recomputeActivation(child);
  markWorldDirty(child);
  componentsDirty_ = true;
  ++version_;
  return true;
}

bool World::isAncestor(EntityId ancestor, EntityId descendant) const noexcept {
  if (!alive(ancestor) || !alive(descendant)) return false;
  EntityId cursor = slots_[descendant].parent;
  std::size_t guard = 0;
  while (cursor != nullEntity && guard++ < maxHierarchyDepth * 4u) {
    if (cursor == ancestor) return true;
    if (!alive(cursor)) return false;
    cursor = slots_[cursor].parent;
  }
  return false;
}

bool World::addTag(EntityId id, const std::string& tag) {
  if (!alive(id)) return false;
  if (!slots_[id].tags.add(tag)) return false;
  ++version_;
  return true;
}

bool World::removeTag(EntityId id, const std::string& tag) {
  if (!alive(id)) return false;
  if (!slots_[id].tags.remove(tag)) return false;
  ++version_;
  return true;
}

bool World::hasTag(EntityId id, std::string_view tag) const noexcept {
  if (!alive(id)) return false;
  const auto& values = slots_[id].tags.values;
  for (const auto& value : values) {
    if (value == tag) return true;
  }
  return false;
}

bool World::hasAnyTag(EntityId id, const std::vector<std::string>& tags) const noexcept {
  for (const auto& tag : tags) {
    if (hasTag(id, tag)) return true;
  }
  return false;
}

bool World::hasAllTags(EntityId id, const std::vector<std::string>& tags) const noexcept {
  for (const auto& tag : tags) {
    if (!hasTag(id, tag)) return false;
  }
  return true;
}

void World::setName(EntityId id, std::string nameValue) {
  if (!alive(id)) return;
  slots_[id].name.value = std::move(nameValue);
  ++version_;
}

const std::string& World::name(EntityId id) const noexcept {
  static const std::string empty;
  return alive(id) ? slots_[id].name.value : empty;
}

EntityId World::findByName(std::string_view nameValue) const noexcept {
  if (nameValue.empty()) return nullEntity;
  for (const auto& entity : slots_) {
    if (entity.alive && entity.name.value == nameValue) return entity.id;
  }
  return nullEntity;
}

std::vector<EntityId> World::findByTag(std::string_view tag) const {
  std::vector<EntityId> out;
  for (const auto& entity : slots_) {
    if (!entity.alive) continue;
    for (const auto& value : entity.tags.values) {
      if (value == tag) {
        out.push_back(entity.id);
        break;
      }
    }
  }
  return out;
}

std::vector<EntityId> World::findByTags(const std::vector<std::string>& tags, bool requireAll) const {
  std::vector<EntityId> out;
  for (const auto& entity : slots_) {
    if (!entity.alive) continue;
    bool matched = requireAll;
    for (const auto& tag : tags) {
      bool has = false;
      for (const auto& value : entity.tags.values) {
        if (value == tag) {
          has = true;
          break;
        }
      }
      if (requireAll) {
        if (!has) {
          matched = false;
          break;
        }
      } else if (has) {
        matched = true;
        break;
      }
    }
    if (matched) out.push_back(entity.id);
  }
  return out;
}

std::vector<EntityId> World::findIf(const std::function<bool(const Entity&)>& predicate) const {
  std::vector<EntityId> out;
  for (const auto& entity : slots_) {
    if (!entity.alive) continue;
    if (predicate(entity)) out.push_back(entity.id);
  }
  return out;
}

EntityId World::findFirst(const std::function<bool(const Entity&)>& predicate) const noexcept {
  for (const auto& entity : slots_) {
    if (!entity.alive) continue;
    if (predicate(entity)) return entity.id;
  }
  return nullEntity;
}

Component* World::addComponent(EntityId id, std::unique_ptr<Component> component) {
  if (!alive(id) || component == nullptr) return nullptr;
  Component* raw = component.get();
  if (raw->typeId_ == 0u) raw->typeId_ = componentTypeId<Component>();
  for (auto& existing : slots_[id].components) {
    if (existing != nullptr && existing->typeId() == raw->typeId()) {
      detachComponent(existing.get());
      existing = std::move(component);
      attachComponent(&slots_[id], raw);
      componentsDirty_ = true;
      schedule_.markDirty();
      ++version_;
      return raw;
    }
  }
  slots_[id].components.push_back(std::move(component));
  attachComponent(&slots_[id], raw);
  componentsDirty_ = true;
  schedule_.markDirty();
  ++version_;
  return raw;
}

Component* World::getComponent(EntityId id, std::uint32_t typeId) noexcept {
  if (!alive(id)) return nullptr;
  for (auto& component : slots_[id].components) {
    if (component != nullptr && component->typeId() == typeId) return component.get();
  }
  return nullptr;
}

const Component* World::getComponent(EntityId id, std::uint32_t typeId) const noexcept {
  if (!alive(id)) return nullptr;
  for (const auto& component : slots_[id].components) {
    if (component != nullptr && component->typeId() == typeId) return component.get();
  }
  return nullptr;
}

std::vector<Component*> World::components(EntityId id) {
  std::vector<Component*> out;
  if (!alive(id)) return out;
  out.reserve(slots_[id].components.size());
  for (auto& component : slots_[id].components) out.push_back(component.get());
  return out;
}

bool World::removeComponent(EntityId id, std::uint32_t typeId) {
  if (!alive(id)) return false;
  auto& list = slots_[id].components;
  for (auto iterator = list.begin(); iterator != list.end(); ++iterator) {
    if (*iterator == nullptr || (*iterator)->typeId() != typeId) continue;
    detachComponent(iterator->get());
    list.erase(iterator);
    componentsDirty_ = true;
    schedule_.markDirty();
    ++version_;
    return true;
  }
  return false;
}

void World::attachComponent(Entity* entity, Component* component) {
  component->owner_ = entity->id;
  component->world_ = this;
  if (component->typeId_ == 0u) component->typeId_ = componentTypeId<Component>();
  component->activeInHierarchy_ = entity->activeInHierarchy;
  ++componentCount_;
  component->onAttach();
  if (entity->activeInHierarchy && component->enabled()) component->onEnable();
}

void World::detachComponent(Component* component) {
  if (component == nullptr) return;
  if (component->activeInHierarchy_ && component->enabled()) component->onDisable();
  component->onDetach();
  component->owner_ = nullEntity;
  component->world_ = nullptr;
  component->activeInHierarchy_ = false;
  if (componentCount_ > 0) --componentCount_;
}

void World::markWorldDirty(EntityId id) noexcept {
  if (!alive(id)) return;
  std::vector<EntityId> stack{id};
  while (!stack.empty()) {
    const EntityId current = stack.back();
    stack.pop_back();
    Entity& entity = slots_[current];
    if (!entity.alive) continue;
    entity.worldDirty = true;
    entity.dirtyFlags |= dirtyBit(DirtyFlag::Transform) | dirtyBit(DirtyFlag::Render);
    for (const EntityId child : entity.children) stack.push_back(child);
  }
}

void World::markRenderDirty(EntityId id) noexcept {
  if (!alive(id)) return;
  Entity& entity = slots_[id];
  entity.dirtyFlags |= dirtyBit(DirtyFlag::Render);
  ++entity.renderRevision;
}

void World::markComponentsDirty() noexcept {
  componentsDirty_ = true;
  schedule_.markDirty();
}

void World::recomputeWorld(EntityId id) {
  Entity& entity = slots_[id];
  if (entity.parent == nullEntity || !alive(entity.parent)) {
    entity.world = entity.local;
  } else {
    entity.world = compose(worldTransform(entity.parent), entity.local);
  }
  entity.worldDirty = false;
}

void World::recomputeActivation(EntityId id) {
  std::vector<EntityId> stack{id};
  while (!stack.empty()) {
    const EntityId current = stack.back();
    stack.pop_back();
    Entity& entity = slots_[current];
    if (!entity.alive) continue;
    const bool parentActive = entity.parent == nullEntity ? true : slots_[entity.parent].activeInHierarchy;
    const bool next = entity.visibility.active && parentActive;
    if (next == entity.activeInHierarchy) continue;
    entity.activeInHierarchy = next;
    if (next) {
      ++activeCount_;
    } else if (activeCount_ > 0) {
      --activeCount_;
    }
    for (auto& component : entity.components) {
      if (component == nullptr) continue;
      component->activeInHierarchy_ = next;
      if (!component->enabled()) continue;
      if (next) component->onEnable();
      else component->onDisable();
    }
    entity.dirtyFlags |= dirtyBit(DirtyFlag::Activation) | dirtyBit(DirtyFlag::Components);
    for (const EntityId child : entity.children) stack.push_back(child);
  }
  componentsDirty_ = true;
  schedule_.markDirty();
}

void World::forEach(const std::function<void(EntityId, Entity&)>& visitor) {
  for (auto& entity : slots_) {
    if (!entity.alive) continue;
    visitor(entity.id, entity);
  }
}

void World::forEachActive(const std::function<void(EntityId, Entity&)>& visitor) {
  for (auto& entity : slots_) {
    if (!entity.alive || !entity.activeInHierarchy) continue;
    visitor(entity.id, entity);
  }
}

std::vector<EntityId> World::allEntities() const {
  std::vector<EntityId> out;
  out.reserve(count_);
  for (const auto& entity : slots_) {
    if (entity.alive) out.push_back(entity.id);
  }
  return out;
}

std::vector<EntityId> World::rootEntities() const {
  std::vector<EntityId> out;
  for (const auto& entity : slots_) {
    if (entity.alive && entity.parent == nullEntity) out.push_back(entity.id);
  }
  return out;
}

void World::update(Scalar deltaTime) {
  if (schedule_.dirty()) schedule_.rebuild(*this);
  const auto& entries = schedule_.entries();
  for (const auto& entry : entries) {
    if (entry.component == nullptr || !entry.component->enabled()) continue;
    entry.component->onUpdate(deltaTime);
  }
  destroyQueued();
}

void World::fixedUpdate(Scalar fixedDelta) {
  if (schedule_.dirty()) schedule_.rebuild(*this);
  const auto& entries = schedule_.entries();
  for (const auto& entry : entries) {
    if (entry.component == nullptr || !entry.component->enabled()) continue;
    entry.component->onFixedUpdate(fixedDelta);
  }
}

}
