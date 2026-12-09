#include "b2d/core/game_save.hpp"

#include "b2d/audio/audio_system.hpp"
#include "b2d/ecs/components.hpp"
#include "b2d/scene/scene_flow.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <utility>

namespace b2d {

namespace {

[[nodiscard]] SaveValue vecToValue(const Vec2& value) {
  SaveValue out = SaveValue::makeArray();
  out.push(SaveValue::makeNumber(value.x));
  out.push(SaveValue::makeNumber(value.y));
  return out;
}

[[nodiscard]] Vec2 valueToVec(const SaveValue& value, const Vec2& fallback = {}) {
  if (!value.isArray() || value.array.size() < 2u) return fallback;
  return Vec2{static_cast<Scalar>(value.array[0].asNumber(fallback.x)), static_cast<Scalar>(value.array[1].asNumber(fallback.y))};
}

[[nodiscard]] SaveValue transformToValue(const Transform& value) {
  SaveValue out = SaveValue::makeObject();
  out["x"] = SaveValue::makeNumber(value.position.x);
  out["y"] = SaveValue::makeNumber(value.position.y);
  out["rotation"] = SaveValue::makeNumber(value.rotation);
  out["scaleX"] = SaveValue::makeNumber(value.scale.x);
  out["scaleY"] = SaveValue::makeNumber(value.scale.y);
  return out;
}

[[nodiscard]] Transform valueToTransform(const SaveValue& value, const Transform& fallback = Transform{}) {
  if (!value.isObject()) return fallback;
  Transform out = fallback;
  out.position = Vec2{static_cast<Scalar>(value["x"].asNumber(fallback.position.x)),
                      static_cast<Scalar>(value["y"].asNumber(fallback.position.y))};
  out.rotation = static_cast<Scalar>(value["rotation"].asNumber(fallback.rotation));
  out.scale = Vec2{static_cast<Scalar>(value["scaleX"].asNumber(fallback.scale.x)),
                   static_cast<Scalar>(value["scaleY"].asNumber(fallback.scale.y))};
  return out;
}

[[nodiscard]] SaveValue stringListToValue(const std::vector<std::string>& values) {
  SaveValue out = SaveValue::makeArray();
  for (const auto& entry : values) out.push(SaveValue::makeString(entry));
  return out;
}

[[nodiscard]] std::vector<std::string> valueToStringList(const SaveValue& value) {
  std::vector<std::string> out;
  if (!value.isArray()) return out;
  out.reserve(value.array.size());
  for (const auto& entry : value.array) {
    if (entry.isString()) out.push_back(entry.string);
  }
  return out;
}

[[nodiscard]] SaveValue colorToValue(const Color& color) {
  SaveValue out = SaveValue::makeArray();
  out.push(SaveValue::makeNumber(color.r));
  out.push(SaveValue::makeNumber(color.g));
  out.push(SaveValue::makeNumber(color.b));
  out.push(SaveValue::makeNumber(color.a));
  return out;
}

[[nodiscard]] Color valueToColor(const SaveValue& value, const Color& fallback = Color::white()) {
  if (!value.isArray() || value.array.size() < 4u) return fallback;
  return Color{static_cast<Scalar>(value.array[0].asNumber(fallback.r)), static_cast<Scalar>(value.array[1].asNumber(fallback.g)),
               static_cast<Scalar>(value.array[2].asNumber(fallback.b)), static_cast<Scalar>(value.array[3].asNumber(fallback.a))};
}

[[nodiscard]] SaveValue colliderToValue(const ColliderShape& shape) {
  SaveValue out = SaveValue::makeObject();
  out["type"] = SaveValue::makeNumber(static_cast<double>(static_cast<int>(shape.type)));
  out["width"] = SaveValue::makeNumber(shape.size.x);
  out["height"] = SaveValue::makeNumber(shape.size.y);
  out["radius"] = SaveValue::makeNumber(shape.radius);
  out["offset"] = vecToValue(shape.offset);
  SaveValue points = SaveValue::makeArray();
  for (const auto& point : shape.points) points.push(vecToValue(point));
  out["points"] = std::move(points);
  return out;
}

[[nodiscard]] ColliderShape valueToCollider(const SaveValue& value, const ColliderShape& fallback = ColliderShape::box(32, 32)) {
  if (!value.isObject()) return fallback;
  ColliderShape out = fallback;
  const int type = static_cast<int>(value["type"].asNumber(static_cast<double>(static_cast<int>(fallback.type))));
  out.type = type == 1 ? ColliderType::Circle : (type == 2 ? ColliderType::Polygon : ColliderType::Box);
  out.size = Vec2{static_cast<Scalar>(value["width"].asNumber(fallback.size.x)),
                  static_cast<Scalar>(value["height"].asNumber(fallback.size.y))};
  out.radius = static_cast<Scalar>(value["radius"].asNumber(fallback.radius));
  out.offset = valueToVec(value["offset"], fallback.offset);
  const SaveValue& points = value["points"];
  out.points.clear();
  if (points.isArray()) {
    for (const auto& entry : points.array) out.points.push_back(valueToVec(entry));
  }
  return out;
}

[[nodiscard]] SaveValue bodyToValue(const PhysicsBodyRecord& record) {
  SaveValue out = SaveValue::makeObject();
  out["id"] = SaveValue::makeNumber(static_cast<double>(record.id));
  out["owner"] = SaveValue::makeString(record.owner);
  out["kinematic"] = SaveValue::makeBool(record.kinematic);
  out["trigger"] = SaveValue::makeBool(record.trigger);
  out["static"] = SaveValue::makeBool(record.staticBody);
  out["x"] = SaveValue::makeNumber(record.position.x);
  out["y"] = SaveValue::makeNumber(record.position.y);
  out["rotation"] = SaveValue::makeNumber(record.rotation);
  out["mass"] = SaveValue::makeNumber(record.settings.mass);
  out["velocityX"] = SaveValue::makeNumber(record.settings.velocity.x);
  out["velocityY"] = SaveValue::makeNumber(record.settings.velocity.y);
  out["restitution"] = SaveValue::makeNumber(record.settings.restitution);
  out["friction"] = SaveValue::makeNumber(record.settings.friction);
  out["gravityScale"] = SaveValue::makeNumber(record.settings.gravityScale);
  out["linearDamping"] = SaveValue::makeNumber(record.settings.linearDamping);
  out["allowGravity"] = SaveValue::makeBool(record.settings.allowGravity);
  out["fixedRotation"] = SaveValue::makeBool(record.settings.fixedRotation);
  out["shape"] = colliderToValue(record.collider.shape);
  out["layer"] = SaveValue::makeNumber(static_cast<double>(record.collider.filter.layer));
  out["mask"] = SaveValue::makeNumber(static_cast<double>(record.collider.filter.mask));
  return out;
}

[[nodiscard]] PhysicsBodyRecord valueToBody(const SaveValue& value) {
  PhysicsBodyRecord record;
  record.id = static_cast<std::uint32_t>(value["id"].asNumber(0.0));
  record.owner = value["owner"].asString();
  record.kinematic = value["kinematic"].asBool(false);
  record.trigger = value["trigger"].asBool(false);
  record.staticBody = value["static"].asBool(false);
  record.position = Vec2{static_cast<Scalar>(value["x"].asNumber(0.0)), static_cast<Scalar>(value["y"].asNumber(0.0))};
  record.rotation = static_cast<Scalar>(value["rotation"].asNumber(0.0));
  record.settings.mass = static_cast<Scalar>(value["mass"].asNumber(1.0));
  record.settings.velocity = Vec2{static_cast<Scalar>(value["velocityX"].asNumber(0.0)),
                                  static_cast<Scalar>(value["velocityY"].asNumber(0.0))};
  record.settings.restitution = static_cast<Scalar>(value["restitution"].asNumber(0.0));
  record.settings.friction = static_cast<Scalar>(value["friction"].asNumber(0.3));
  record.settings.gravityScale = static_cast<Scalar>(value["gravityScale"].asNumber(1.0));
  record.settings.linearDamping = static_cast<Scalar>(value["linearDamping"].asNumber(0.0));
  record.settings.allowGravity = value["allowGravity"].asBool(true);
  record.settings.fixedRotation = value["fixedRotation"].asBool(true);
  record.collider.shape = valueToCollider(value["shape"]);
  record.collider.filter.layer = static_cast<CollisionLayer>(value["layer"].asNumber(1.0));
  record.collider.filter.mask = static_cast<CollisionLayer>(value["mask"].asNumber(4294967295.0));
  record.collider.isTrigger = record.trigger;
  return record;
}

[[nodiscard]] ComponentRecord spriteRecord(const SpriteComponent& sprite) {
  ComponentRecord record;
  record.type = "Sprite";
  record.data["texture"] = SaveValue::makeString(sprite.textureId());
  record.data["frame"] = SaveValue::makeString(sprite.frame());
  record.data["tint"] = colorToValue(sprite.tint());
  record.data["width"] = SaveValue::makeNumber(sprite.size().x);
  record.data["height"] = SaveValue::makeNumber(sprite.size().y);
  record.data["opacity"] = SaveValue::makeNumber(sprite.opacity());
  return record;
}

[[nodiscard]] ComponentRecord textRecord(const TextComponent& text) {
  ComponentRecord record;
  record.type = "Text";
  record.data["text"] = SaveValue::makeString(text.text());
  record.data["fontSize"] = SaveValue::makeNumber(text.style().fontSize);
  record.data["color"] = colorToValue(text.style().color);
  record.data["align"] = SaveValue::makeNumber(static_cast<double>(text.style().align));
  return record;
}

[[nodiscard]] ComponentRecord shapeRecord(const ShapeComponent& shape) {
  ComponentRecord record;
  record.type = "Shape";
  record.data["kind"] = SaveValue::makeNumber(static_cast<double>(static_cast<int>(shape.kind())));
  return record;
}

void applySprite(SpriteComponent& sprite, const SaveValue& data) {
  sprite.setTexture(data["texture"].asString());
  if (data.has("frame")) sprite.setFrame(data["frame"].asString());
  sprite.setTint(valueToColor(data["tint"], sprite.tint()));
  sprite.setSize(Vec2{static_cast<Scalar>(data["width"].asNumber(sprite.size().x)),
                      static_cast<Scalar>(data["height"].asNumber(sprite.size().y))});
  sprite.setOpacity(static_cast<Scalar>(data["opacity"].asNumber(1.0)));
}

void applyText(TextComponent& text, const SaveValue& data) {
  text.setText(data["text"].asString());
  text.setFontSize(static_cast<Scalar>(data["fontSize"].asNumber(16.0)));
  text.setColor(valueToColor(data["color"], text.style().color));
  text.setAlign(static_cast<int>(data["align"].asNumber(0.0)));
}

void applyShape(ShapeComponent& shape, const SaveValue& data) {
  const int kind = static_cast<int>(data["kind"].asNumber(0.0));
  shape.setKind(kind == 1 ? ShapeComponent::Kind::Circle : (kind == 2 ? ShapeComponent::Kind::Polygon : (kind == 3 ? ShapeComponent::Kind::Line : ShapeComponent::Kind::Rect)));
}

}

bool SerializedObject::valid() const noexcept { return registry_ != nullptr && registry_->contains(id_); }

const ObjectRecord* SerializedObject::record() const noexcept { return registry_ == nullptr ? nullptr : registry_->find(id_); }

const std::string& SerializedObject::name() const {
  static const std::string empty;
  const ObjectRecord* entry = record();
  return entry == nullptr ? empty : entry->name;
}

Vec2 SerializedObject::position() const {
  const ObjectRecord* entry = record();
  return entry == nullptr ? Vec2{} : entry->transform.position;
}

void SerializedObject::setPosition(const Vec2& value) {
  ObjectRecord* entry = registry_ == nullptr ? nullptr : registry_->find(id_);
  if (entry != nullptr) entry->transform.position = value;
}

bool SerializedObject::active() const noexcept {
  const ObjectRecord* entry = record();
  return entry != nullptr && entry->active;
}

void SerializedObject::setActive(bool value) {
  ObjectRecord* entry = registry_ == nullptr ? nullptr : registry_->find(id_);
  if (entry != nullptr) entry->active = value;
}

bool SerializedObject::visible() const noexcept {
  const ObjectRecord* entry = record();
  return entry != nullptr && entry->visible;
}

void SerializedObject::setVisible(bool value) {
  ObjectRecord* entry = registry_ == nullptr ? nullptr : registry_->find(id_);
  if (entry != nullptr) entry->visible = value;
}

bool SerializedObject::hasTag(const std::string& tag) const {
  const ObjectRecord* entry = record();
  if (entry == nullptr) return false;
  return std::find(entry->tags.begin(), entry->tags.end(), tag) != entry->tags.end();
}

bool SerializedObject::addTag(const std::string& tag) {
  ObjectRecord* entry = registry_ == nullptr ? nullptr : registry_->find(id_);
  if (entry == nullptr || tag.empty()) return false;
  if (std::find(entry->tags.begin(), entry->tags.end(), tag) != entry->tags.end()) return false;
  entry->tags.push_back(tag);
  return true;
}

bool SerializedObject::removeTag(const std::string& tag) {
  ObjectRecord* entry = registry_ == nullptr ? nullptr : registry_->find(id_);
  if (entry == nullptr) return false;
  const auto position = std::find(entry->tags.begin(), entry->tags.end(), tag);
  if (position == entry->tags.end()) return false;
  entry->tags.erase(position);
  return true;
}

bool SerializedObject::addToGroup(const std::string& group) {
  ObjectRecord* entry = registry_ == nullptr ? nullptr : registry_->find(id_);
  if (entry == nullptr || group.empty()) return false;
  if (std::find(entry->groups.begin(), entry->groups.end(), group) != entry->groups.end()) return false;
  entry->groups.push_back(group);
  return true;
}

std::vector<std::string> SerializedObject::groups() const {
  const ObjectRecord* entry = record();
  return entry == nullptr ? std::vector<std::string>{} : entry->groups;
}

SerializedObject SerializedObject::parent() const {
  const ObjectRecord* entry = record();
  if (entry == nullptr || registry_ == nullptr || entry->parent == nullObject) return {};
  return SerializedObject{registry_, entry->parent};
}

std::vector<SerializedObject> SerializedObject::children() const {
  std::vector<SerializedObject> out;
  if (registry_ == nullptr) return out;
  for (const ObjectId child : registry_->childrenOf(id_)) out.emplace_back(registry_, child);
  return out;
}

bool SerializedObject::setParent(const SerializedObject& target) {
  return registry_ != nullptr && registry_->setParent(id_, target.id_);
}

bool SerializedObject::destroy() { return registry_ != nullptr && registry_->destroy(id_); }

const ComponentRecord* SerializedObject::component(const std::string& type) const {
  const ObjectRecord* entry = record();
  if (entry == nullptr) return nullptr;
  for (const auto& component : entry->components) {
    if (component.type == type) return &component;
  }
  return nullptr;
}

bool SerializedObject::hasComponent(const std::string& type) const { return component(type) != nullptr; }

ComponentRecord& SerializedObject::setComponent(const std::string& type) {
  static ComponentRecord fallback;
  ObjectRecord* entry = registry_ == nullptr ? nullptr : registry_->find(id_);
  if (entry == nullptr) return fallback;
  for (auto& component : entry->components) {
    if (component.type == type) return component;
  }
  entry->components.push_back(ComponentRecord{type, SaveValue::makeObject()});
  return entry->components.back();
}

bool SerializedObject::removeComponent(const std::string& type) {
  ObjectRecord* entry = registry_ == nullptr ? nullptr : registry_->find(id_);
  if (entry == nullptr) return false;
  const auto position = std::find_if(entry->components.begin(), entry->components.end(),
                                     [&type](const ComponentRecord& record) { return record.type == type; });
  if (position == entry->components.end()) return false;
  entry->components.erase(position);
  return true;
}

std::vector<std::string> SerializedObject::componentTypes() const {
  std::vector<std::string> out;
  const ObjectRecord* entry = record();
  if (entry == nullptr) return out;
  out.reserve(entry->components.size());
  for (const auto& component : entry->components) out.push_back(component.type);
  return out;
}

SerializedObject ObjectRegistry::create(const std::string& name, const Transform& transform, ObjectId parent) {
  ObjectRecord record;
  record.id = nextId_++;
  record.parent = parent;
  record.name = name;
  record.transform = transform;
  indexById_[record.id] = objects_.size();
  objects_.push_back(std::move(record));
  return SerializedObject{this, objects_.back().id};
}

SerializedObject ObjectRegistry::wrap(ObjectId id) {
  if (!contains(id)) return {};
  return SerializedObject{this, id};
}

bool ObjectRegistry::contains(ObjectId id) const noexcept { return indexById_.find(id) != indexById_.end(); }

bool ObjectRegistry::destroy(ObjectId id) {
  if (!contains(id)) return false;
  std::vector<ObjectId> doomed{id};
  for (std::size_t index = 0; index < doomed.size(); ++index) {
    for (const auto& entry : objects_) {
      if (entry.parent == doomed[index]) doomed.push_back(entry.id);
    }
  }
  for (const ObjectId target : doomed) {
    const auto position = indexById_.find(target);
    if (position == indexById_.end()) continue;
    objects_.erase(objects_.begin() + static_cast<std::ptrdiff_t>(position->second));
    indexById_.erase(position);
    for (auto& entry : indexById_) {
      if (entry.second > 0u) --entry.second;
    }
  }
  return true;
}

void ObjectRegistry::clear() {
  objects_.clear();
  indexById_.clear();
  nextId_ = 1u;
}

const ObjectRecord* ObjectRegistry::find(ObjectId id) const noexcept {
  const auto position = indexById_.find(id);
  return position == indexById_.end() ? nullptr : &objects_[position->second];
}

ObjectRecord* ObjectRegistry::find(ObjectId id) noexcept {
  const auto position = indexById_.find(id);
  return position == indexById_.end() ? nullptr : &objects_[position->second];
}

ObjectId ObjectRegistry::idOf(const std::string& name) const {
  for (const auto& entry : objects_) {
    if (entry.name == name) return entry.id;
  }
  return nullObject;
}

std::vector<ObjectId> ObjectRegistry::ids() const {
  std::vector<ObjectId> out;
  out.reserve(objects_.size());
  for (const auto& entry : objects_) out.push_back(entry.id);
  return out;
}

std::vector<ObjectId> ObjectRegistry::roots() const {
  std::vector<ObjectId> out;
  for (const auto& entry : objects_) {
    if (entry.parent == nullObject) out.push_back(entry.id);
  }
  return out;
}

std::vector<ObjectId> ObjectRegistry::findByTag(const std::string& tag) const {
  std::vector<ObjectId> out;
  for (const auto& entry : objects_) {
    if (std::find(entry.tags.begin(), entry.tags.end(), tag) != entry.tags.end()) out.push_back(entry.id);
  }
  return out;
}

std::vector<ObjectId> ObjectRegistry::findByGroup(const std::string& group) const {
  std::vector<ObjectId> out;
  for (const auto& entry : objects_) {
    if (std::find(entry.groups.begin(), entry.groups.end(), group) != entry.groups.end()) out.push_back(entry.id);
  }
  return out;
}

std::vector<ObjectId> ObjectRegistry::childrenOf(ObjectId id) const {
  std::vector<ObjectId> out;
  for (const auto& entry : objects_) {
    if (entry.parent == id) out.push_back(entry.id);
  }
  return out;
}

bool ObjectRegistry::setParent(ObjectId child, ObjectId parent) {
  if (child == parent) return false;
  ObjectRecord* record = find(child);
  if (record == nullptr) return false;
  if (parent != nullObject && !contains(parent)) return false;
  record->parent = parent;
  return true;
}

void ObjectRegistry::forEach(const std::function<void(ObjectRecord&)>& visitor) {
  for (auto& entry : objects_) visitor(entry);
}

void ObjectRegistry::forEach(const std::function<void(const ObjectRecord&)>& visitor) const {
  for (const auto& entry : objects_) visitor(entry);
}

void SceneSerializer::saveObjects(const Scene& scene, SceneRecord& record) {
  record.name = scene.name();
  record.objects.clear();
  std::unordered_map<EntityId, ObjectId> ids;
  ObjectId next = 1u;
  World& world = const_cast<World&>(scene.world());
  std::vector<GameObject> objects;
  for (std::size_t index = 0; index < world.capacity(); ++index) {
    const EntityId id = static_cast<EntityId>(index + 1u);
    if (!world.alive(id)) continue;
    objects.emplace_back(&world, id);
  }
  for (const auto& object : objects) ids[object.id()] = next++;
  record.objects.reserve(objects.size());
  std::printf("B1\n");
  for (const auto& object : objects) {
    std::printf("B2\n");
    ObjectRecord entry;
    entry.id = ids[object.id()];
    entry.name = object.name();
    entry.transform = object.localTransform();
    entry.active = object.active();
    entry.visible = object.visible();
    entry.tags = object.tags();
    entry.groups = object.groups();
    std::printf("B3\n");
    const EntityId parent = object.world() == nullptr ? nullEntity : object.world()->parent(object.id());
    std::printf("B4\n");
    entry.parent = parent == nullEntity ? nullObject : ids[parent];
    std::printf("B4a\n");
    const SpriteComponent* sprite = object.getComponent<SpriteComponent>();
    std::printf("B4b\n");
    if (sprite != nullptr) {
      std::printf("B4c tex='%s'\n", sprite->textureId().c_str());
      ComponentRecord sr = spriteRecord(*sprite);
      std::printf("B4d\n");
      entry.components.push_back(std::move(sr));
      std::printf("B4e\n");
    }
    const TextComponent* text = object.getComponent<TextComponent>();
    if (text != nullptr) entry.components.push_back(textRecord(*text));
    const ShapeComponent* shape = object.getComponent<ShapeComponent>();
    if (shape != nullptr) entry.components.push_back(shapeRecord(*shape));
    std::printf("B5\n");
    record.objects.push_back(std::move(entry));
  }
}

bool SceneSerializer::loadObjects(Scene& scene, const SceneRecord& record) {
  scene.clear();
  std::unordered_map<ObjectId, EntityId> ids;
  std::unordered_map<ObjectId, std::string> names;
  for (const auto& entry : record.objects) names[entry.id] = entry.name;
  const auto parentOf = [&record, &ids](const ObjectRecord& entry) -> EntityId {
    if (entry.parent == nullObject) return nullEntity;
    const auto found = ids.find(entry.parent);
    return found == ids.end() ? nullEntity : found->second;
  };
  for (const auto& entry : record.objects) {
    GameObject object = scene.create(entry.name, entry.transform, parentOf(entry));
    if (!object.valid()) return false;
    ids[entry.id] = object.id();
    object.setActive(entry.active);
    object.setVisible(entry.visible);
    for (const auto& tag : entry.tags) (void)object.addTag(tag);
    for (const auto& group : entry.groups) (void)object.addToGroup(group);
    for (const auto& component : entry.components) {
      if (component.type == "Sprite") {
        auto* sprite = object.addComponent<SpriteComponent>();
        if (sprite != nullptr) applySprite(*sprite, component.data);
      } else if (component.type == "Text") {
        auto* text = object.addComponent<TextComponent>();
        if (text != nullptr) applyText(*text, component.data);
      } else if (component.type == "Shape") {
        auto* shape = object.addComponent<ShapeComponent>();
        if (shape != nullptr) applyShape(*shape, component.data);
      }
    }
  }
  return true;
}

void SceneSerializer::savePhysics(const PhysicsSystem& physics, SceneRecord& record) {
  record.bodies.clear();
  for (const std::uint32_t id : physics.bodyIds()) {
    const PhysicsBody* body = physics.body(id);
    if (body == nullptr) continue;
    PhysicsBodyRecord entry;
    entry.id = body->id();
    entry.kinematic = body->kinematic();
    entry.trigger = body->sensor();
    entry.staticBody = body->settings().isStatic();
    entry.settings = body->settings();
    entry.collider = body->collider();
    entry.position = body->position();
    entry.rotation = body->rotation();
    if (body->ownerEntity() != 0u) entry.owner = std::to_string(body->ownerEntity());
    record.bodies.push_back(std::move(entry));
  }
}

bool SceneSerializer::loadPhysics(PhysicsSystem& physics, const SceneRecord& record) {
  physics.clear();
  for (const auto& entry : record.bodies) {
    RigidbodySettings settings = entry.settings;
    ColliderSettings collider = entry.collider;
    collider.isTrigger = entry.trigger;
    const std::uint32_t owner = entry.owner.empty() ? 0u : static_cast<std::uint32_t>(std::strtoul(entry.owner.c_str(), nullptr, 10));
    if (physics.createBody(settings, collider, entry.position, owner) == 0u) return false;
  }
  return true;
}

std::string SceneSerializer::serialize(const SceneRecord& record, DataFormat format) {
  SaveValue root = SaveValue::makeObject();
  root["name"] = SaveValue::makeString(record.name);
  root["seed"] = SaveValue::makeNumber(static_cast<double>(record.seed));
  SaveValue objects = SaveValue::makeArray();
  for (const auto& entry : record.objects) {
    SaveValue node = SaveValue::makeObject();
    node["id"] = SaveValue::makeNumber(static_cast<double>(entry.id));
    node["parent"] = SaveValue::makeNumber(static_cast<double>(entry.parent));
    node["name"] = SaveValue::makeString(entry.name);
    node["prefab"] = SaveValue::makeString(entry.prefab);
    node["active"] = SaveValue::makeBool(entry.active);
    node["visible"] = SaveValue::makeBool(entry.visible);
    node["transform"] = transformToValue(entry.transform);
    node["tags"] = stringListToValue(entry.tags);
    node["groups"] = stringListToValue(entry.groups);
    SaveValue components = SaveValue::makeArray();
    for (const auto& component : entry.components) {
      SaveValue item = SaveValue::makeObject();
      item["type"] = SaveValue::makeString(component.type);
      item["data"] = component.data;
      components.push(std::move(item));
    }
    node["components"] = std::move(components);
    objects.push(std::move(node));
  }
  root["objects"] = std::move(objects);
  SaveValue bodies = SaveValue::makeArray();
  for (const auto& entry : record.bodies) bodies.push(bodyToValue(entry));
  root["bodies"] = std::move(bodies);
  root["user"] = record.user;
  return serializeValue(root, format);
}

bool SceneSerializer::deserialize(const std::string& text, SceneRecord& record, DataFormat format) {
  SaveValue root;
  if (!deserializeValue(text, root, format)) return false;
  record.name = root["name"].asString();
  record.seed = static_cast<std::uint64_t>(root["seed"].asNumber(0.0));
  record.objects.clear();
  const SaveValue& objects = root["objects"];
  if (objects.isArray()) {
    for (const auto& node : objects.array) {
      ObjectRecord entry;
      entry.id = static_cast<ObjectId>(node["id"].asNumber(0.0));
      entry.parent = static_cast<ObjectId>(node["parent"].asNumber(0.0));
      entry.name = node["name"].asString();
      entry.prefab = node["prefab"].asString();
      entry.active = node["active"].asBool(true);
      entry.visible = node["visible"].asBool(true);
      entry.transform = valueToTransform(node["transform"]);
      entry.tags = valueToStringList(node["tags"]);
      entry.groups = valueToStringList(node["groups"]);
      const SaveValue& components = node["components"];
      if (components.isArray()) {
        for (const auto& item : components.array) {
          ComponentRecord component;
          component.type = item["type"].asString();
          component.data = item["data"];
          entry.components.push_back(std::move(component));
        }
      }
      std::printf("B5\n");
    record.objects.push_back(std::move(entry));
    }
  }
  record.bodies.clear();
  const SaveValue& bodies = root["bodies"];
  if (bodies.isArray()) {
    for (const auto& node : bodies.array) record.bodies.push_back(valueToBody(node));
  }
  record.user = root["user"];
  return true;
}

void ObjectSerializerRegistry::add(ObjectSerializer serializer) {
  if (serializer.type.empty()) return;
  serializers_[serializer.type] = std::move(serializer);
}

bool ObjectSerializerRegistry::has(const std::string& type) const { return serializers_.find(type) != serializers_.end(); }

std::vector<std::string> ObjectSerializerRegistry::types() const {
  std::vector<std::string> out;
  out.reserve(serializers_.size());
  for (const auto& entry : serializers_) out.push_back(entry.first);
  std::sort(out.begin(), out.end());
  return out;
}

bool ObjectSerializerRegistry::save(const std::string& type, const GameObject& object, SaveValue& out) const {
  const auto found = serializers_.find(type);
  if (found == serializers_.end() || !found->second.save) return false;
  out = SaveValue::makeObject();
  found->second.save(object, out);
  return true;
}

bool ObjectSerializerRegistry::load(const std::string& type, GameObject& object, const SaveValue& value) const {
  const auto found = serializers_.find(type);
  if (found == serializers_.end() || !found->second.load) return false;
  return found->second.load(object, value);
}

ObjectSerializerRegistry& ObjectSerializerRegistry::defaults() {
  static ObjectSerializerRegistry registry;
  if (!registry.has("Sprite")) {
    registry.add(ObjectSerializer{
        "Sprite",
        [](const GameObject& object, SaveValue& out) {
          const auto* sprite = object.getComponent<SpriteComponent>();
          if (sprite == nullptr) return;
          out["texture"] = SaveValue::makeString(sprite->textureId());
          out["width"] = SaveValue::makeNumber(sprite->size().x);
          out["height"] = SaveValue::makeNumber(sprite->size().y);
        },
        [](GameObject& object, const SaveValue& value) {
          SpriteComponent* sprite = object.getComponent<SpriteComponent>();
          if (sprite == nullptr) sprite = object.addComponent<SpriteComponent>();
          if (sprite == nullptr) return false;
          applySprite(*sprite, value);
          return true;
        }});
  }
  if (!registry.has("Text")) {
    registry.add(ObjectSerializer{
        "Text",
        [](const GameObject& object, SaveValue& out) {
          const auto* text = object.getComponent<TextComponent>();
          if (text == nullptr) return;
          out["text"] = SaveValue::makeString(text->text());
          out["fontSize"] = SaveValue::makeNumber(text->style().fontSize);
        },
        [](GameObject& object, const SaveValue& value) {
          TextComponent* text = object.getComponent<TextComponent>();
          if (text == nullptr) text = object.addComponent<TextComponent>();
          if (text == nullptr) return false;
          applyText(*text, value);
          return true;
        }});
  }
  return registry;
}

SaveGameSystem::SaveGameSystem() { save_.setDirectory("saves"); }

void SaveGameSystem::setDirectory(std::string directory) { save_.setDirectory(std::move(directory)); }

std::string SaveGameSystem::extension() const {
  switch (format_) {
    case DataFormat::Xml: return ".xml";
    case DataFormat::Binary: return ".b2d";
    default: return ".json";
  }
}

std::string SaveGameSystem::pathFor(const std::string& slot) const { return save_.directory() + "/" + slot + extension(); }

bool SaveGameSystem::writeGame(const SaveGame& game, const std::string& path) const {
  std::error_code error;
  const std::filesystem::path target(path);
  if (target.has_parent_path()) std::filesystem::create_directories(target.parent_path(), error);
  return save_.save(game, path);
}

bool SaveGameSystem::readGame(SaveGame& game, const std::string& path) const { return save_.load(game, path); }

bool SaveGameSystem::saveGame(const Scene& scene, const SaveGameOptions& options) {
  return saveTo(scene, pathFor(options.slot), options);
}

bool SaveGameSystem::saveTo(const Scene& scene, const std::string& path, const SaveGameOptions& options) {
  SceneRecord record;
  SceneSerializer::saveObjects(scene, record);
  record.name = options.sceneName.empty() ? scene.name() : options.sceneName;
  if (!options.includePhysics) record.bodies.clear();
  record_ = record;
  game_ = SaveGame{};
  game_.header.version = 2u;
  game_.header.scene = record.name;
  game_.header.timestamp = options.timestamp;
  game_.root["scene"] = SaveValue::makeString(record.name);
  game_.root["objects"] = SaveValue::makeNumber(static_cast<double>(record.objects.size()));
  game_.root["payload"] = SaveValue::makeString(SceneSerializer::serialize(record, DataFormat::Json));
  if (options.includeUserState && userWriter_) userWriter_(game_);
  const bool stored = writeGame(game_, path);
  if (!stored) return false;
  if (format_ != DataFormat::Json) {
    SaveGame converted;
    converted.header = game_.header;
    if (!deserializeGame(SceneSerializer::serialize(record, format_), converted, format_)) return false;
    converted.root["payload"] = SaveValue::makeString(SceneSerializer::serialize(record, format_));
    if (options.includeUserState && userWriter_) userWriter_(converted);
    return writeGame(converted, path);
  }
  return true;
}

bool SaveGameSystem::loadFrom(Scene& scene, const std::string& path) {
  SaveGame loaded;
  if (!readGame(loaded, path)) return false;
  game_ = loaded;
  SceneRecord record;
  const std::string payload = game_.root["payload"].asString();
  if (payload.empty() || !SceneSerializer::deserialize(payload, record, DataFormat::Json)) return false;
  if (!SceneSerializer::loadObjects(scene, record)) return false;
  record_ = record;
  if (userReader_ && !userReader_(game_)) return false;
  return true;
}

bool SaveGameSystem::loadGame(Scene& scene, const std::string& slot) {
  const std::string path = pathFor(slot);
  SaveGame loaded;
  if (!readGame(loaded, path)) return false;
  if (format_ == DataFormat::Json) return loadFrom(scene, path);
  const std::string payload = loaded.root["payload"].asString();
  SceneRecord record;
  if (payload.empty() || !SceneSerializer::deserialize(payload, record, format_)) return false;
  if (!SceneSerializer::loadObjects(scene, record)) return false;
  game_ = loaded;
  record_ = record;
  if (userReader_ && !userReader_(game_)) return false;
  return true;
}

bool SaveGameSystem::savePhysics(const PhysicsSystem& physics, const std::string& slot) {
  SceneRecord record;
  SceneSerializer::savePhysics(physics, record);
  SaveGame game;
  game.header.scene = slot;
  game.root["physics"] = SaveValue::makeString(SceneSerializer::serialize(record, DataFormat::Json));
  return writeGame(game, pathFor(slot));
}

std::vector<std::string> SaveGameSystem::slots() const {
  std::vector<std::string> out;
  std::error_code error;
  const std::filesystem::path directory(save_.directory());
  if (!std::filesystem::exists(directory, error)) return out;
  const std::string suffix = extension();
  for (const auto& entry : std::filesystem::directory_iterator(directory, error)) {
    if (!entry.is_regular_file()) continue;
    std::string name = entry.path().filename().string();
    if (name.size() <= suffix.size()) continue;
    if (name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0) continue;
    out.push_back(name.substr(0, name.size() - suffix.size()));
  }
  std::sort(out.begin(), out.end());
  return out;
}

void CheckpointSystem::configure(const CheckpointOptions& options) {
  options_ = options;
  trim();
}

std::string CheckpointSystem::makeId() const {
  char buffer[32];
  std::snprintf(buffer, sizeof(buffer), "%06u", counter_ + 1u);
  return options_.prefix + buffer;
}

bool CheckpointSystem::capture(const Scene& scene, const std::string& label, std::uint64_t frame) {
  if (saves_ == nullptr) {
    owned_ = std::make_unique<SaveGameSystem>();
    saves_ = owned_.get();
  }
  const std::string id = makeId();
  ++counter_;
  SaveGameOptions options;
  options.slot = id;
  options.sceneName = scene.name();
  options.timestamp = static_cast<double>(frame);
  if (!saves_->saveGame(scene, options)) return false;
  CheckpointSlot slot;
  slot.id = id;
  slot.label = label;
  slot.timestamp = static_cast<double>(frame);
  slot.frame = frame;
  slot.scene = scene.name();
  slot.objects = scene.count();
  slot.bytes = 0;
  checkpoints_.push_back(slot);
  latest_ = id;
  trim();
  return true;
}

bool CheckpointSystem::restore(Scene& scene, const std::string& id) {
  if (saves_ == nullptr) return false;
  if (!saves_->loadGame(scene, id)) return false;
  latest_ = id;
  return true;
}

bool CheckpointSystem::restoreLatest(Scene& scene) {
  if (latest_.empty()) return false;
  return restore(scene, latest_);
}

bool CheckpointSystem::remove(const std::string& id) {
  const auto position = std::find_if(checkpoints_.begin(), checkpoints_.end(), [&id](const CheckpointSlot& slot) { return slot.id == id; });
  if (position == checkpoints_.end()) return false;
  checkpoints_.erase(position);
  if (saves_ != nullptr) (void)saves_->remove(id);
  if (latest_ == id) latest_ = checkpoints_.empty() ? std::string{} : checkpoints_.back().id;
  return true;
}

bool CheckpointSystem::has(const std::string& id) const {
  return std::find_if(checkpoints_.begin(), checkpoints_.end(), [&id](const CheckpointSlot& slot) { return slot.id == id; }) !=
         checkpoints_.end();
}

void CheckpointSystem::clear() {
  for (const auto& slot : checkpoints_) {
    if (saves_ != nullptr) (void)saves_->remove(slot.id);
  }
  checkpoints_.clear();
  latest_.clear();
}

void CheckpointSystem::trim() {
  const int capacity = options_.capacity < 1 ? 1 : options_.capacity;
  while (static_cast<int>(checkpoints_.size()) > capacity) {
    const CheckpointSlot oldest = checkpoints_.front();
    checkpoints_.erase(checkpoints_.begin());
    if (saves_ != nullptr) (void)saves_->remove(oldest.id);
    if (latest_ == oldest.id) latest_ = checkpoints_.empty() ? std::string{} : checkpoints_.back().id;
  }
}

SaveGameSystem& AutoSaveSystem::saves() {
  if (saves_ == nullptr) {
    owned_ = std::make_unique<SaveGameSystem>();
    saves_ = owned_.get();
  }
  return *saves_;
}

bool AutoSaveSystem::shouldSave() const {
  if (!options_.enabled || scene_ == nullptr) return false;
  if (!options_.onlyWhenChanged) return true;
  if (dirty_) return true;
  if (!snapshotProvider_) return false;
  return snapshotProvider_() != lastSnapshot_;
}

bool AutoSaveSystem::saveNow() {
  if (scene_ == nullptr) return false;
  SaveGameSystem& system = saves();
  SaveGameOptions options;
  options.slot = options_.slot;
  options.sceneName = scene_->name();
  options.timestamp = elapsed_;
  if (!system.saveGame(*scene_, options)) return false;
  ++savesCount_;
  dirty_ = false;
  lastSnapshot_ = snapshotProvider_ ? snapshotProvider_() : 0u;
  elapsed_ = 0.0;
  return true;
}

void AutoSaveSystem::update(double deltaTime) {
  if (!options_.enabled) return;
  if (deltaTime > 0.0) elapsed_ += deltaTime;
  if (elapsed_ < options_.intervalSeconds) return;
  if (!shouldSave()) return;
  (void)saveNow();
}

void AutoSaveSystem::triggerPause() {
  if (!options_.onPause) return;
  (void)saveNow();
}

void AutoSaveSystem::triggerFocusLost() {
  if (!options_.onFocusLost) return;
  (void)saveNow();
}

void AutoSaveSystem::reset() {
  elapsed_ = 0.0;
  dirty_ = true;
  lastSnapshot_ = 0u;
}

GameSettings::GameSettings() { registerDefaults(*this); }

void GameSettings::add(const GameSetting& setting) {
  if (setting.key.empty()) return;
  for (auto& entry : settings_) {
    if (entry.key == setting.key) {
      entry = setting;
      ++revision_;
      return;
    }
  }
  settings_.push_back(setting);
  ++revision_;
}

bool GameSettings::has(const std::string& key) const { return find(key) != nullptr; }

bool GameSettings::remove(const std::string& key) {
  const auto position = std::find_if(settings_.begin(), settings_.end(), [&key](const GameSetting& setting) { return setting.key == key; });
  if (position == settings_.end()) return false;
  settings_.erase(position);
  ++revision_;
  return true;
}

std::vector<std::string> GameSettings::keys() const {
  std::vector<std::string> out;
  out.reserve(settings_.size());
  for (const auto& entry : settings_) out.push_back(entry.key);
  return out;
}

std::vector<std::string> GameSettings::groups() const {
  std::vector<std::string> out;
  for (const auto& entry : settings_) {
    if (std::find(out.begin(), out.end(), entry.group) == out.end()) out.push_back(entry.group);
  }
  std::sort(out.begin(), out.end());
  return out;
}

std::vector<GameSetting> GameSettings::settingsIn(const std::string& group) const {
  std::vector<GameSetting> out;
  for (const auto& entry : settings_) {
    if (entry.group == group) out.push_back(entry);
  }
  return out;
}

const GameSetting* GameSettings::find(const std::string& key) const {
  for (const auto& entry : settings_) {
    if (entry.key == key) return &entry;
  }
  return nullptr;
}

SaveValue GameSettings::get(const std::string& key) const {
  const GameSetting* setting = find(key);
  return setting == nullptr ? SaveValue::makeNull() : setting->value;
}

double GameSettings::number(const std::string& key, double fallback) const { return get(key).asNumber(fallback); }

bool GameSettings::boolean(const std::string& key, bool fallback) const { return get(key).asBool(fallback); }

std::string GameSettings::text(const std::string& key, const std::string& fallback) const { return get(key).asString(fallback); }

bool GameSettings::set(const std::string& key, const SaveValue& value) {
  for (auto& entry : settings_) {
    if (entry.key != key) continue;
    SaveValue next = value;
    if (entry.type == SettingType::Number) {
      const double raw = value.asNumber(entry.value.asNumber(entry.fallback.asNumber(0.0)));
      next = SaveValue::makeNumber(clamp(static_cast<Scalar>(raw), static_cast<Scalar>(entry.minimum),
                                         static_cast<Scalar>(entry.maximum)));
    }
    entry.value = next;
    ++revision_;
    if (handler_) handler_(key, entry.value);
    return true;
  }
  return false;
}

bool GameSettings::setNumber(const std::string& key, double value) { return set(key, SaveValue::makeNumber(value)); }

bool GameSettings::setBool(const std::string& key, bool value) { return set(key, SaveValue::makeBool(value)); }

bool GameSettings::setText(const std::string& key, const std::string& value) { return set(key, SaveValue::makeString(value)); }

void GameSettings::resetDefaults() {
  for (auto& entry : settings_) entry.value = entry.fallback;
  ++revision_;
  if (handler_) handler_(std::string{}, SaveValue::makeNull());
}

void GameSettings::reset() {
  settings_.clear();
  registerDefaults(*this);
  ++revision_;
  if (handler_) handler_(std::string{}, SaveValue::makeNull());
}

void GameSettings::onChange(std::function<void()> handler) {
  handler_ = [callback = std::move(handler)](const std::string&, const SaveValue&) {
    if (callback) callback();
  };
}

SaveValue GameSettings::toValue() const {
  SaveValue root = SaveValue::makeObject();
  for (const auto& entry : settings_) root[entry.key] = entry.value;
  return root;
}

bool GameSettings::fromValue(const SaveValue& value) {
  if (!value.isObject()) return false;
  for (auto& entry : settings_) {
    if (value.has(entry.key)) entry.value = value[entry.key];
  }
  ++revision_;
  if (handler_) handler_(std::string{}, SaveValue::makeNull());
  return true;
}

bool GameSettings::save(const std::string& path) const {
  SaveGame game;
  game.header.scene = "settings";
  game.root = toValue();
  SaveSystem system;
  system.setDirectory(std::string{});
  return system.save(game, path);
}

bool GameSettings::load(const std::string& path) {
  SaveGame game;
  SaveSystem system;
  system.setDirectory(std::string{});
  if (!system.load(game, path)) return false;
  return fromValue(game.root);
}

std::string GameSettings::serialize(DataFormat format) const { return serializeValue(toValue(), format); }

bool GameSettings::deserialize(const std::string& text, DataFormat format) {
  SaveValue root;
  if (!deserializeValue(text, root, format)) return false;
  return fromValue(root);
}

bool GameSettings::applyAudio(AudioSystem& audio) const {
  audio.setMasterVolume(static_cast<Scalar>(number("audio.master", 1.0)));

  audio.setMuted(boolean("audio.muted", false));
  audio.setBusVolume("sfx", static_cast<Scalar>(number("audio.sfx", 1.0)));
  audio.setBusVolume("music", static_cast<Scalar>(number("audio.music", 0.8)));
  audio.setBusVolume("ui", static_cast<Scalar>(number("audio.ui", 1.0)));
  return true;
}

void GameSettings::registerDefaults(GameSettings& settings) {
  const auto numeric = [](const std::string& key, const std::string& label, double value, double minimum, double maximum,
                          const std::string& group) {
    GameSetting setting;
    setting.key = key;
    setting.label = label;
    setting.type = SettingType::Number;
    setting.value = SaveValue::makeNumber(value);
    setting.fallback = setting.value;
    setting.minimum = minimum;
    setting.maximum = maximum;
    setting.group = group;
    return setting;
  };
  const auto toggle = [](const std::string& key, const std::string& label, bool value, const std::string& group) {
    GameSetting setting;
    setting.key = key;
    setting.label = label;
    setting.type = SettingType::Bool;
    setting.value = SaveValue::makeBool(value);
    setting.fallback = setting.value;
    setting.group = group;
    return setting;
  };
  settings.add(numeric("audio.master", "Master volume", 1.0, 0.0, 1.0, "audio"));
  settings.add(numeric("audio.music", "Music volume", 0.8, 0.0, 1.0, "audio"));
  settings.add(numeric("audio.sfx", "Effects volume", 1.0, 0.0, 1.0, "audio"));
  settings.add(numeric("audio.ui", "Interface volume", 1.0, 0.0, 1.0, "audio"));
  settings.add(toggle("audio.muted", "Mute all", false, "audio"));
  settings.add(toggle("video.fullscreen", "Fullscreen", false, "video"));
  settings.add(toggle("video.vsync", "Vertical sync", true, "video"));
  settings.add(numeric("video.scale", "Render scale", 1.0, 0.5, 2.0, "video"));
  settings.add(toggle("game.showFps", "Show FPS counter", false, "game"));
  settings.add(toggle("game.debugDraw", "Debug drawing", false, "game"));
  settings.add(numeric("game.difficulty", "Difficulty", 1.0, 0.0, 3.0, "game"));
  settings.add(numeric("input.deadzone", "Gamepad deadzone", 0.2, 0.0, 1.0, "input"));
  settings.add(toggle("input.invertY", "Invert vertical axis", false, "input"));

  GameSetting language;
  language.key = "game.language";
  language.label = "Language";
  language.type = SettingType::Choice;
  language.value = SaveValue::makeString("pl");
  language.fallback = language.value;
  language.choices = {"pl", "en"};
  language.group = "game";
  settings.add(language);

  GameSetting key;
  key.key = "input.key.jump";
  key.label = "Jump";
  key.type = SettingType::Key;
  key.value = SaveValue::makeString("Space");
  key.fallback = key.value;
  key.group = "input";
  settings.add(key);
}

}
