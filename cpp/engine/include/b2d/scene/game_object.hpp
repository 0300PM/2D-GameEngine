#pragma once

#include "b2d/ecs/component.hpp"
#include "b2d/ecs/components.hpp"
#include "b2d/ecs/entity.hpp"
#include "b2d/ecs/world.hpp"
#include "b2d/math/transform.hpp"
#include "b2d/math/vec.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace b2d {

class Scene;

template <typename T>
[[nodiscard]] constexpr const char* typeNameOf() noexcept {
  if constexpr (std::is_same_v<T, SpriteComponent>) return "Sprite";
  else if constexpr (std::is_same_v<T, TextComponent>) return "Text";
  else if constexpr (std::is_same_v<T, ShapeComponent>) return "Shape";
  else if constexpr (std::is_same_v<T, RigidBodyComponent>) return "RigidBody";
  else if constexpr (std::is_same_v<T, AnimatorComponent>) return "Animator";
  else if constexpr (std::is_same_v<T, TweenComponent>) return "Tween";
  else if constexpr (std::is_same_v<T, ScriptComponent>) return "Script";
  else return "Component";
}
class PrefabLibrary;

using GroupId = std::uint32_t;
inline constexpr GroupId nullGroup = 0u;

class GameObject {
 public:
  GameObject() = default;
  GameObject(World* world, EntityId entity) : world_(world), entity_(entity) {}

  [[nodiscard]] bool valid() const noexcept { return world_ != nullptr && world_->alive(entity_); }
  [[nodiscard]] EntityId id() const noexcept { return entity_; }
  [[nodiscard]] World* world() const noexcept { return world_; }
  explicit operator bool() const noexcept { return valid(); }

  [[nodiscard]] std::string name() const;
  void setName(const std::string& value);

  [[nodiscard]] Vec2 position() const;
  void setPosition(const Vec2& value);
  void setPosition(Scalar x, Scalar y);
  void translate(const Vec2& delta);

  [[nodiscard]] Scalar rotation() const;
  void setRotation(Scalar radians);
  void rotate(Scalar radians);

  [[nodiscard]] Vec2 scale() const;
  void setScale(const Vec2& value);
  void setScale(Scalar uniform);

  [[nodiscard]] Transform localTransform() const;
  void setLocalTransform(const Transform& value);
  [[nodiscard]] Transform worldTransform() const;

  [[nodiscard]] Vec2 worldPosition() const;
  [[nodiscard]] bool active() const;
  void setActive(bool value);
  [[nodiscard]] bool visible() const;
  void setVisible(bool value);

  [[nodiscard]] GameObject parent() const;
  [[nodiscard]] std::vector<GameObject> children() const;
  [[nodiscard]] GameObject child(const std::string& childName) const;
  [[nodiscard]] bool setParent(const GameObject& parent);
  [[nodiscard]] bool detach();
  [[nodiscard]] bool isDescendantOf(const GameObject& ancestor) const;

  [[nodiscard]] bool addTag(const std::string& tag);
  [[nodiscard]] bool removeTag(const std::string& tag);
  [[nodiscard]] bool hasTag(const std::string& tag) const;
  [[nodiscard]] std::vector<std::string> tags() const;

  [[nodiscard]] bool addToGroup(const std::string& group);
  [[nodiscard]] bool removeFromGroup(const std::string& group);
  [[nodiscard]] bool inGroup(const std::string& group) const;
  [[nodiscard]] std::vector<std::string> groups() const;

  [[nodiscard]] bool setTexture(const std::string& textureId);
  [[nodiscard]] std::string texture() const;

  template <typename T, typename... Args>
  T* addComponent(Args&&... args) {
    if (!valid()) return nullptr;
    return world_->add<T>(entity_, std::forward<Args>(args)...);
  }

  template <typename T>
  [[nodiscard]] T* getComponent() const {
    if (!valid()) return nullptr;
    for (Component* component : world_->components(entity_)) {
      if (component != nullptr && std::string_view(component->typeName()) == std::string_view(typeNameOf<T>())) {
        return static_cast<T*>(component);
      }
    }
    return nullptr;
  }

  template <typename T>
  [[nodiscard]] bool hasComponent() const {
    return getComponent<T>() != nullptr;
  }

  template <typename T>
  [[nodiscard]] bool removeComponent() const {
    if (!valid()) return false;
    return world_->remove<T>(entity_);
  }

  [[nodiscard]] bool destroy();
  [[nodiscard]] bool sameAs(const GameObject& other) const noexcept { return world_ == other.world_ && entity_ == other.entity_; }

 private:
  World* world_ = nullptr;
  EntityId entity_ = nullEntity;
};

class GroupRegistry {
 public:
  [[nodiscard]] GroupId add(const std::string& name);
  [[nodiscard]] bool remove(const std::string& name);
  [[nodiscard]] bool has(const std::string& name) const;
  [[nodiscard]] GroupId id(const std::string& name) const;
  [[nodiscard]] std::string name(GroupId id) const;
  [[nodiscard]] std::vector<std::string> names() const;
  [[nodiscard]] std::size_t size() const noexcept { return groups_.size(); }
  void clear();

  [[nodiscard]] static std::string prefix() { return "group:"; }

 private:
  struct Entry {
    GroupId id = nullGroup;
    std::string name;
  };

  std::vector<Entry> groups_;
  GroupId nextId_ = 1;
};

struct PrefabComponentRecord {
  std::string typeName;
  std::unordered_map<std::string, std::string> properties;
};

struct PrefabNode {
  std::string name;
  Transform transform{};
  std::string textureId;
  Rect source{};
  bool useSource = false;
  bool active = true;
  bool visible = true;
  std::vector<std::string> tags;
  std::vector<std::string> groups;
  std::vector<PrefabComponentRecord> components;
  std::vector<PrefabNode> children;
};

struct Prefab {
  std::string id;
  std::string name;
  std::vector<std::string> parameters;
  PrefabNode root{};
  bool abstract = false;
  std::unordered_map<std::string, std::string> defaults;

  [[nodiscard]] bool valid() const noexcept { return !id.empty(); }
};

class PrefabLibrary {
 public:
  [[nodiscard]] bool add(const Prefab& prefab);
  [[nodiscard]] bool remove(const std::string& id);
  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] const Prefab* find(const std::string& id) const;
  [[nodiscard]] std::vector<std::string> ids() const;
  [[nodiscard]] std::size_t size() const noexcept { return prefabs_.size(); }
  void clear();

  [[nodiscard]] static Prefab sprite(const std::string& id, const std::string& textureId, Scalar width = Scalar{32}, Scalar height = Scalar{32});
  [[nodiscard]] static Prefab label(const std::string& id, const std::string& text, Scalar fontSize = Scalar{16});
  [[nodiscard]] static PrefabLibrary createDefault();

 private:
  std::unordered_map<std::string, Prefab> prefabs_;
};

struct PrefabInstanceOptions {
  std::string name;
  Vec2 position{};
  Scalar rotation = Scalar{0};
  Vec2 scale{Scalar{1}, Scalar{1}};
  EntityId parent = nullEntity;
  bool applyPosition = true;
  std::unordered_map<std::string, std::string> overrides;
};

class GameObjectFactory {
 public:
  GameObjectFactory() = default;
  explicit GameObjectFactory(World* world) : world_(world) {}

  void setWorld(World* world) noexcept { world_ = world; }
  [[nodiscard]] World* world() const noexcept { return world_; }

  [[nodiscard]] GameObject create(const std::string& name, const Transform& transform = Transform{}, EntityId parent = nullEntity);
  [[nodiscard]] GameObject createSprite(const std::string& name, const std::string& textureId, const Vec2& position, EntityId parent = nullEntity);
  [[nodiscard]] GameObject duplicate(const GameObject& source, EntityId parent = nullEntity);

  [[nodiscard]] bool destroy(const GameObject& object);
  [[nodiscard]] std::size_t destroyTagged(const std::string& tag);
  [[nodiscard]] std::size_t destroyGroup(const std::string& group);
  [[nodiscard]] std::size_t destroyChildren(const GameObject& parent);

  [[nodiscard]] GameObject instantiate(const Prefab& prefab, const PrefabInstanceOptions& options = {});
  [[nodiscard]] GameObject instantiate(const std::string& prefabId, const PrefabLibrary& library, const PrefabInstanceOptions& options = {});

  [[nodiscard]] std::vector<GameObject> find(const std::string& name) const;
  [[nodiscard]] std::vector<GameObject> findByTag(const std::string& tag) const;
  [[nodiscard]] std::vector<GameObject> findByGroup(const std::string& group) const;
  [[nodiscard]] std::vector<GameObject> all() const;

 private:
  [[nodiscard]] EntityId instantiateNode(const PrefabNode& node, EntityId parent, const PrefabInstanceOptions& options, bool isRoot);

  World* world_ = nullptr;
};

class Scene {
 public:
  explicit Scene(std::string name = "scene", std::size_t capacity = 256);
  Scene(const Scene&) = delete;
  Scene& operator=(const Scene&) = delete;

  [[nodiscard]] const std::string& name() const noexcept { return name_; }
  void setName(std::string name) { name_ = std::move(name); }

  [[nodiscard]] World& world() noexcept { return world_; }
  [[nodiscard]] const World& world() const noexcept { return world_; }
  [[nodiscard]] GameObjectFactory& factory() noexcept { return factory_; }
  [[nodiscard]] GroupRegistry& groups() noexcept { return groups_; }
  [[nodiscard]] const GroupRegistry& groups() const noexcept { return groups_; }

  [[nodiscard]] GameObject create(const std::string& objectName, const Transform& transform = Transform{}, EntityId parent = nullEntity);
  [[nodiscard]] GameObject instantiate(const Prefab& prefab, const PrefabInstanceOptions& options = {});
  [[nodiscard]] GameObject instantiate(const std::string& prefabId, const PrefabLibrary& library, const PrefabInstanceOptions& options = {});

  [[nodiscard]] std::size_t groupSize(const std::string& groupName);
  [[nodiscard]] std::vector<GameObject> tagged(const std::string& tag) const;
  [[nodiscard]] std::vector<GameObject> grouped(const std::string& groupName) const;
  [[nodiscard]] std::vector<GameObject> roots() const;
  [[nodiscard]] GameObject find(const std::string& objectName) const;

  void update(Scalar deltaTime);
  void fixedUpdate(Scalar fixedDelta);
  void clear();

  [[nodiscard]] std::size_t count() const noexcept { return world_.count(); }

 private:
  std::string name_;
  World world_;
  GameObjectFactory factory_;
  GroupRegistry groups_;
};

struct SceneTransition {
  std::string from;
  std::string to;
  Scalar duration = Scalar{0.25f};
  Scalar elapsed = Scalar{0};
  bool active = false;

  [[nodiscard]] Scalar progress() const noexcept { return duration <= epsilon ? Scalar{1} : clamp01(elapsed / duration); }
};

class SceneStack {
 public:
  [[nodiscard]] bool registerScene(std::unique_ptr<Scene> scene);
  [[nodiscard]] bool unregisterScene(const std::string& name);
  [[nodiscard]] bool has(const std::string& name) const;
  [[nodiscard]] std::vector<std::string> names() const;
  [[nodiscard]] std::size_t size() const noexcept { return scenes_.size(); }

  [[nodiscard]] bool push(const std::string& name);
  [[nodiscard]] bool pop();
  [[nodiscard]] bool replace(const std::string& name, Scalar duration = Scalar{0.25f});
  [[nodiscard]] bool popTo(const std::string& name);
  void clearStack();

  [[nodiscard]] Scene* active() noexcept;
  [[nodiscard]] const Scene* active() const noexcept;
  [[nodiscard]] const std::string& activeName() const noexcept;
  [[nodiscard]] const std::vector<std::string>& stack() const noexcept { return stack_; }
  [[nodiscard]] bool transitioning() const noexcept { return transition_.active; }
  [[nodiscard]] const SceneTransition& transition() const noexcept { return transition_; }

  void update(Scalar deltaTime);
  [[nodiscard]] Scalar transitionAlpha() const;

 private:
  void beginTransition(const std::string& to, Scalar duration);
  void applyPending();

  std::unordered_map<std::string, std::unique_ptr<Scene>> scenes_;
  std::vector<std::string> stack_;
  std::string pending_;
  SceneTransition transition_{};
};

}
