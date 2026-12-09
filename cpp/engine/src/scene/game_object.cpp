#include "b2d/scene/game_object.hpp"

#include "b2d/ecs/components.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace b2d {

std::string GameObject::name() const {
  if (!valid()) return {};
  return world_->name(entity_);
}

void GameObject::setName(const std::string& value) {
  if (!valid()) return;
  world_->setName(entity_, value);
}

Vec2 GameObject::position() const {
  if (!valid()) return {};
  return world_->localTransform(entity_).position;
}

void GameObject::setPosition(const Vec2& value) {
  if (!valid()) return;
  world_->setPosition(entity_, value.x, value.y);
}

void GameObject::setPosition(Scalar x, Scalar y) { setPosition(Vec2{x, y}); }

void GameObject::translate(const Vec2& delta) {
  if (!valid()) return;
  world_->translate(entity_, delta.x, delta.y);
}

Scalar GameObject::rotation() const {
  if (!valid()) return Scalar{0};
  return world_->localTransform(entity_).rotation;
}

void GameObject::setRotation(Scalar radians) {
  if (!valid()) return;
  world_->setRotation(entity_, radians);
}

void GameObject::rotate(Scalar radians) {
  if (!valid()) return;
  world_->rotate(entity_, radians);
}

Vec2 GameObject::scale() const {
  if (!valid()) return Vec2{Scalar{1}, Scalar{1}};
  return world_->localTransform(entity_).scale;
}

void GameObject::setScale(const Vec2& value) {
  if (!valid()) return;
  world_->setScale(entity_, value.x, value.y);
}

void GameObject::setScale(Scalar uniform) {
  if (!valid()) return;
  world_->setScale(entity_, uniform, uniform);
}

Transform GameObject::localTransform() const {
  if (!valid()) return Transform{};
  return world_->localTransform(entity_);
}

void GameObject::setLocalTransform(const Transform& value) {
  if (!valid()) return;
  world_->setLocalTransform(entity_, value);
}

Transform GameObject::worldTransform() const {
  if (!valid()) return Transform{};
  return world_->worldTransform(entity_);
}

Vec2 GameObject::worldPosition() const { return worldTransform().position; }

bool GameObject::active() const {
  if (!valid()) return false;
  const Entity* entity = world_->get(entity_);
  return entity != nullptr && entity->activeInHierarchy;
}

void GameObject::setActive(bool value) {
  if (!valid()) return;
  (void)world_->setActive(entity_, value);
}

bool GameObject::visible() const {
  if (!valid()) return false;
  const Entity* entity = world_->get(entity_);
  return entity != nullptr && entity->visibility.visible;
}

void GameObject::setVisible(bool value) {
  if (!valid()) return;
  (void)world_->setVisible(entity_, value);
}

GameObject GameObject::parent() const {
  if (!valid()) return {};
  return GameObject{world_, world_->parent(entity_)};
}

std::vector<GameObject> GameObject::children() const {
  std::vector<GameObject> result;
  if (!valid()) return result;
  for (const EntityId child : world_->children(entity_)) result.emplace_back(world_, child);
  return result;
}

GameObject GameObject::child(const std::string& childName) const {
  for (const GameObject& candidate : children()) {
    if (candidate.name() == childName) return candidate;
  }
  return {};
}

bool GameObject::setParent(const GameObject& newParent) {
  if (!valid() || !newParent.valid()) return false;
  return world_->attach(entity_, newParent.id());
}

bool GameObject::detach() {
  if (!valid()) return false;
  return world_->detach(entity_);
}

bool GameObject::isDescendantOf(const GameObject& ancestor) const {
  if (!valid() || !ancestor.valid()) return false;
  return world_->isAncestor(ancestor.id(), entity_);
}

bool GameObject::addTag(const std::string& tag) {
  if (!valid()) return false;
  return world_->addTag(entity_, tag);
}

bool GameObject::removeTag(const std::string& tag) {
  if (!valid()) return false;
  return world_->removeTag(entity_, tag);
}

bool GameObject::hasTag(const std::string& tag) const {
  if (!valid()) return false;
  return world_->hasTag(entity_, tag);
}

std::vector<std::string> GameObject::tags() const {
  if (!valid()) return {};
  const Entity* entity = world_->get(entity_);
  return entity == nullptr ? std::vector<std::string>{} : entity->tags.values;
}

bool GameObject::addToGroup(const std::string& group) {
  if (!valid() || group.empty()) return false;
  return world_->addTag(entity_, GroupRegistry::prefix() + group);
}

bool GameObject::removeFromGroup(const std::string& group) {
  if (!valid() || group.empty()) return false;
  return world_->removeTag(entity_, GroupRegistry::prefix() + group);
}

bool GameObject::inGroup(const std::string& group) const {
  if (!valid() || group.empty()) return false;
  return world_->hasTag(entity_, GroupRegistry::prefix() + group);
}

std::vector<std::string> GameObject::groups() const {
  std::vector<std::string> result;
  const std::string prefix = GroupRegistry::prefix();
  for (const std::string& tag : tags()) {
    if (tag.rfind(prefix, 0) != 0) continue;
    result.push_back(tag.substr(prefix.size()));
  }
  return result;
}

bool GameObject::setTexture(const std::string& textureId) {
  if (!valid()) return false;
  SpriteComponent* sprite = getComponent<SpriteComponent>();
  if (sprite == nullptr) {
    sprite = addComponent<SpriteComponent>();
    if (sprite == nullptr) return false;
  }
  sprite->setTexture(textureId);
  return true;
}

std::string GameObject::texture() const {
  const SpriteComponent* sprite = getComponent<SpriteComponent>();
  return sprite == nullptr ? std::string{} : sprite->textureId();
}

bool GameObject::destroy() {
  if (!valid()) return false;
  return world_->destroy(entity_);
}

GroupId GroupRegistry::add(const std::string& name) {
  if (name.empty()) return nullGroup;
  for (const Entry& entry : groups_) {
    if (entry.name == name) return entry.id;
  }
  Entry entry;
  entry.id = nextId_++;
  entry.name = name;
  groups_.push_back(entry);
  return entry.id;
}

bool GroupRegistry::remove(const std::string& name) {
  const auto iterator = std::find_if(groups_.begin(), groups_.end(), [&name](const Entry& entry) { return entry.name == name; });
  if (iterator == groups_.end()) return false;
  groups_.erase(iterator);
  return true;
}

bool GroupRegistry::has(const std::string& name) const { return id(name) != nullGroup; }

GroupId GroupRegistry::id(const std::string& name) const {
  for (const Entry& entry : groups_) {
    if (entry.name == name) return entry.id;
  }
  return nullGroup;
}

std::string GroupRegistry::name(GroupId groupId) const {
  for (const Entry& entry : groups_) {
    if (entry.id == groupId) return entry.name;
  }
  return {};
}

std::vector<std::string> GroupRegistry::names() const {
  std::vector<std::string> result;
  result.reserve(groups_.size());
  for (const Entry& entry : groups_) result.push_back(entry.name);
  return result;
}

void GroupRegistry::clear() {
  groups_.clear();
  nextId_ = 1;
}

bool PrefabLibrary::add(const Prefab& prefab) {
  if (!prefab.valid()) return false;
  prefabs_[prefab.id] = prefab;
  return true;
}

bool PrefabLibrary::remove(const std::string& id) { return prefabs_.erase(id) > 0; }

bool PrefabLibrary::has(const std::string& id) const { return prefabs_.find(id) != prefabs_.end(); }

const Prefab* PrefabLibrary::find(const std::string& id) const {
  const auto iterator = prefabs_.find(id);
  return iterator == prefabs_.end() ? nullptr : &iterator->second;
}

std::vector<std::string> PrefabLibrary::ids() const {
  std::vector<std::string> result;
  result.reserve(prefabs_.size());
  for (const auto& [id, prefab] : prefabs_) {
    (void)prefab;
    result.push_back(id);
  }
  std::sort(result.begin(), result.end());
  return result;
}

void PrefabLibrary::clear() { prefabs_.clear(); }

Prefab PrefabLibrary::sprite(const std::string& id, const std::string& textureId, Scalar width, Scalar height) {
  Prefab prefab;
  prefab.id = id;
  prefab.name = id;
  prefab.root.name = id;
  prefab.root.textureId = textureId;
  prefab.root.source = Rect{0, 0, width, height};
  prefab.root.useSource = true;
  PrefabComponentRecord sprite;
  sprite.typeName = "Sprite";
  sprite.properties["texture"] = textureId;
  prefab.root.components.push_back(sprite);
  prefab.defaults["texture"] = textureId;
  return prefab;
}

Prefab PrefabLibrary::label(const std::string& id, const std::string& text, Scalar fontSize) {
  Prefab prefab;
  prefab.id = id;
  prefab.name = id;
  prefab.root.name = id;
  PrefabComponentRecord labelRecord;
  labelRecord.typeName = "Text";
  labelRecord.properties["text"] = text;
  labelRecord.properties["fontSize"] = std::to_string(static_cast<double>(fontSize));
  prefab.root.components.push_back(labelRecord);
  prefab.defaults["text"] = text;
  return prefab;
}

PrefabLibrary PrefabLibrary::createDefault() {
  PrefabLibrary library;
  (void)library.add(sprite("player", "hero", Scalar{32}, Scalar{32}));
  (void)library.add(sprite("coin", "coin", Scalar{16}, Scalar{16}));
  (void)library.add(sprite("enemy", "enemy", Scalar{32}, Scalar{32}));
  (void)library.add(label("score-label", "0", Scalar{24}));
  return library;
}

GameObject GameObjectFactory::create(const std::string& objectName, const Transform& transform, EntityId parent) {
  if (world_ == nullptr) return {};
  const EntityId id = world_->create(transform, parent);
  if (id == nullEntity) return {};
  world_->setName(id, objectName);
  return GameObject{world_, id};
}

GameObject GameObjectFactory::createSprite(const std::string& objectName, const std::string& textureId, const Vec2& position, EntityId parent) {
  GameObject object = create(objectName, Transform{position, Scalar{0}, Vec2{Scalar{1}, Scalar{1}}}, parent);
  if (!object.valid()) return object;
  (void)object.setTexture(textureId);
  return object;
}

GameObject GameObjectFactory::duplicate(const GameObject& source, EntityId parent) {
  if (world_ == nullptr || !source.valid() || source.world() != world_) return {};
  const EntityId targetParent = parent == nullEntity ? world_->parent(source.id()) : parent;
  const std::string copyName = source.name().empty() ? "copy" : source.name() + " copy";
  GameObject copy = create(copyName, source.localTransform(), targetParent);
  if (!copy.valid()) return {};
  const Entity* entity = source.world()->get(source.id());
  if (entity == nullptr) return copy;
  copy.setActive(entity->visibility.active);
  copy.setVisible(entity->visibility.visible);
  for (const std::string& tag : entity->tags.values) (void)world_->addTag(copy.id(), tag);
  if (const SpriteComponent* sprite = source.getComponent<SpriteComponent>()) {
    SpriteComponent* clone = copy.addComponent<SpriteComponent>();
    if (clone != nullptr) {
      clone->setTexture(sprite->textureId());
      clone->setTint(sprite->tint());
      clone->setSize(sprite->size());
      clone->setOpacity(sprite->opacity());
    }
  }
  if (const ShapeComponent* shape = source.getComponent<ShapeComponent>()) {
    ShapeComponent* clone = copy.addComponent<ShapeComponent>();
    if (clone != nullptr) {
      clone->setKind(shape->kind());
    }
  }
  for (const GameObject& child : source.children()) (void)duplicate(child, copy.id());
  return copy;
}

bool GameObjectFactory::destroy(const GameObject& object) {
  if (world_ == nullptr || !object.valid()) return false;
  return world_->destroy(object.id());
}

std::size_t GameObjectFactory::destroyTagged(const std::string& tag) {
  if (world_ == nullptr) return 0;
  std::size_t removed = 0;
  for (const EntityId id : world_->findByTag(tag)) {
    if (world_->destroy(id)) ++removed;
  }
  world_->destroyQueued();
  return removed;
}

std::size_t GameObjectFactory::destroyGroup(const std::string& group) {
  if (world_ == nullptr) return 0;
  std::size_t removed = 0;
  for (const EntityId id : world_->findByTag(GroupRegistry::prefix() + group)) {
    if (world_->destroy(id)) ++removed;
  }
  world_->destroyQueued();
  return removed;
}

std::size_t GameObjectFactory::destroyChildren(const GameObject& parent) {
  if (world_ == nullptr || !parent.valid()) return 0;
  std::size_t removed = 0;
  for (const EntityId child : world_->children(parent.id())) {
    if (world_->destroy(child)) ++removed;
  }
  world_->destroyQueued();
  return removed;
}

GameObject GameObjectFactory::instantiate(const Prefab& prefab, const PrefabInstanceOptions& options) {
  if (world_ == nullptr || !prefab.valid()) return {};
  const EntityId id = instantiateNode(prefab.root, options.parent, options, true);
  if (id == nullEntity) return {};
  if (!prefab.id.empty()) {
    Entity* entity = world_->get(id);
    if (entity != nullptr) entity->prefabId = prefab.id;
  }
  return GameObject{world_, id};
}

GameObject GameObjectFactory::instantiate(const std::string& prefabId, const PrefabLibrary& library, const PrefabInstanceOptions& options) {
  const Prefab* prefab = library.find(prefabId);
  if (prefab == nullptr) return {};
  return instantiate(*prefab, options);
}

EntityId GameObjectFactory::instantiateNode(const PrefabNode& node, EntityId parent, const PrefabInstanceOptions& options, bool isRoot) {
  if (world_ == nullptr) return nullEntity;
  Transform transform = node.transform;
  if (isRoot) {
    if (options.applyPosition) transform.position = options.position;
    transform.rotation = options.rotation;
    transform.scale = options.scale;
  }
  const std::string objectName = isRoot && !options.name.empty() ? options.name : node.name;
  const EntityId id = world_->create(transform, parent);
  if (id == nullEntity) return nullEntity;
  world_->setName(id, objectName);
  (void)world_->setActive(id, node.active);
  (void)world_->setVisible(id, node.visible);
  for (const std::string& tag : node.tags) (void)world_->addTag(id, tag);
  for (const std::string& group : node.groups) (void)world_->addTag(id, GroupRegistry::prefix() + group);
  if (!node.textureId.empty()) {
    GameObject object{world_, id};
    (void)object.setTexture(node.textureId);
    if (SpriteComponent* sprite = object.getComponent<SpriteComponent>()) {
      if (node.useSource) sprite->setSize(Vec2{node.source.width, node.source.height});
    }
  }
  for (const PrefabComponentRecord& record : node.components) {
    if (record.typeName != "Text") continue;
    GameObject object{world_, id};
    TextComponent* text = object.addComponent<TextComponent>();
    if (text == nullptr) continue;
    const auto value = record.properties.find("text");
    if (value != record.properties.end()) text->setText(value->second);
    const auto size = record.properties.find("fontSize");
    if (size != record.properties.end()) text->setFontSize(static_cast<Scalar>(std::atof(size->second.c_str())));
  }
  GameObject instance{world_, id};
  for (const auto& [key, value] : options.overrides) {
    if (key == "texture") {
      (void)instance.setTexture(value);
    } else if (key == "text") {
      if (TextComponent* text = instance.getComponent<TextComponent>()) text->setText(value);
    }
  }
  for (const PrefabNode& child : node.children) (void)instantiateNode(child, id, options, false);
  return id;
}

std::vector<GameObject> GameObjectFactory::find(const std::string& objectName) const {
  std::vector<GameObject> result;
  if (world_ == nullptr) return result;
  for (const EntityId id : world_->allEntities()) {
    if (world_->name(id) == objectName) result.emplace_back(world_, id);
  }
  return result;
}

std::vector<GameObject> GameObjectFactory::findByTag(const std::string& tag) const {
  std::vector<GameObject> result;
  if (world_ == nullptr) return result;
  for (const EntityId id : world_->findByTag(tag)) result.emplace_back(world_, id);
  return result;
}

std::vector<GameObject> GameObjectFactory::findByGroup(const std::string& group) const { return findByTag(GroupRegistry::prefix() + group); }

std::vector<GameObject> GameObjectFactory::all() const {
  std::vector<GameObject> result;
  if (world_ == nullptr) return result;
  for (const EntityId id : world_->allEntities()) result.emplace_back(world_, id);
  return result;
}

Scene::Scene(std::string name, std::size_t capacity) : name_(std::move(name)), world_(capacity), factory_(&world_) {}

GameObject Scene::create(const std::string& objectName, const Transform& transform, EntityId parent) {
  return factory_.create(objectName, transform, parent);
}

GameObject Scene::instantiate(const Prefab& prefab, const PrefabInstanceOptions& options) { return factory_.instantiate(prefab, options); }

GameObject Scene::instantiate(const std::string& prefabId, const PrefabLibrary& library, const PrefabInstanceOptions& options) {
  return factory_.instantiate(prefabId, library, options);
}

std::size_t Scene::groupSize(const std::string& groupName) {
  (void)groups_.add(groupName);
  return factory_.findByGroup(groupName).size();
}

std::vector<GameObject> Scene::tagged(const std::string& tag) const { return factory_.findByTag(tag); }

std::vector<GameObject> Scene::grouped(const std::string& groupName) const { return factory_.findByGroup(groupName); }

std::vector<GameObject> Scene::roots() const {
  std::vector<GameObject> result;
  World* world = const_cast<World*>(&world_);
  for (const EntityId id : world_.rootEntities()) result.emplace_back(world, id);
  return result;
}

GameObject Scene::find(const std::string& objectName) const {
  const EntityId id = world_.findByName(objectName);
  World* world = const_cast<World*>(&world_);
  return GameObject{world, id};
}

void Scene::update(Scalar deltaTime) { world_.update(deltaTime); }

void Scene::fixedUpdate(Scalar fixedDelta) { world_.fixedUpdate(fixedDelta); }

void Scene::clear() {
  world_.clear();
  groups_.clear();
}

bool SceneStack::registerScene(std::unique_ptr<Scene> scene) {
  if (scene == nullptr || scene->name().empty()) return false;
  if (scenes_.find(scene->name()) != scenes_.end()) return false;
  scenes_[scene->name()] = std::move(scene);
  return true;
}

bool SceneStack::unregisterScene(const std::string& name) {
  const auto iterator = scenes_.find(name);
  if (iterator == scenes_.end()) return false;
  stack_.erase(std::remove(stack_.begin(), stack_.end(), name), stack_.end());
  scenes_.erase(iterator);
  return true;
}

bool SceneStack::has(const std::string& name) const { return scenes_.find(name) != scenes_.end(); }

std::vector<std::string> SceneStack::names() const {
  std::vector<std::string> result;
  result.reserve(scenes_.size());
  for (const auto& [name, scene] : scenes_) {
    (void)scene;
    result.push_back(name);
  }
  std::sort(result.begin(), result.end());
  return result;
}

bool SceneStack::push(const std::string& name) {
  if (!has(name)) return false;
  stack_.push_back(name);
  return true;
}

bool SceneStack::pop() {
  if (stack_.empty()) return false;
  stack_.pop_back();
  return true;
}

bool SceneStack::replace(const std::string& name, Scalar duration) {
  if (!has(name)) return false;
  beginTransition(name, duration);
  return true;
}

bool SceneStack::popTo(const std::string& name) {
  if (!has(name)) return false;
  const auto iterator = std::find(stack_.rbegin(), stack_.rend(), name);
  if (iterator == stack_.rend()) {
    beginTransition(name, Scalar{0});
    return true;
  }
  const std::size_t keep = static_cast<std::size_t>(std::distance(iterator, stack_.rend()));
  stack_.resize(keep);
  return true;
}

void SceneStack::clearStack() { stack_.clear(); }

Scene* SceneStack::active() noexcept {
  if (stack_.empty()) return nullptr;
  const auto iterator = scenes_.find(stack_.back());
  return iterator == scenes_.end() ? nullptr : iterator->second.get();
}

const Scene* SceneStack::active() const noexcept {
  if (stack_.empty()) return nullptr;
  const auto iterator = scenes_.find(stack_.back());
  return iterator == scenes_.end() ? nullptr : iterator->second.get();
}

const std::string& SceneStack::activeName() const noexcept {
  static const std::string empty;
  return stack_.empty() ? empty : stack_.back();
}

void SceneStack::update(Scalar deltaTime) {
  if (transition_.active) {
    transition_.elapsed += deltaTime;
    if (transition_.elapsed >= transition_.duration) applyPending();
  }
  Scene* scene = active();
  if (scene != nullptr) scene->update(deltaTime);
}

Scalar SceneStack::transitionAlpha() const {
  if (!transition_.active) return Scalar{0};
  return transition_.progress();
}

void SceneStack::beginTransition(const std::string& to, Scalar duration) {
  if (stack_.empty() || duration <= epsilon) {
    stack_.clear();
    stack_.push_back(to);
    return;
  }
  transition_.from = activeName();
  transition_.to = to;
  transition_.duration = duration;
  transition_.elapsed = Scalar{0};
  transition_.active = true;
  pending_ = to;
}

void SceneStack::applyPending() {
  transition_.active = false;
  transition_.elapsed = transition_.duration;
  if (pending_.empty()) return;
  stack_.clear();
  stack_.push_back(pending_);
  pending_.clear();
}

}
