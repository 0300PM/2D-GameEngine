#pragma once

#include "b2d/math/transform.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

using EntityId = std::uint32_t;
inline constexpr EntityId nullEntity = 0u;
inline constexpr std::size_t maxHierarchyDepth = 64u;

struct NameTag {
  std::string value;
};

struct TagSet {
  std::vector<std::string> values;

  [[nodiscard]] bool has(const std::string& tag) const { return std::find(values.begin(), values.end(), tag) != values.end(); }

  [[nodiscard]] bool add(const std::string& tag) {
    if (has(tag)) return false;
    values.push_back(tag);
    return true;
  }

  [[nodiscard]] bool remove(const std::string& tag) {
    const auto iterator = std::find(values.begin(), values.end(), tag);
    if (iterator == values.end()) return false;
    values.erase(iterator);
    return true;
  }
};

struct Visibility {
  bool visible = true;
  bool active = true;
};

struct SpriteRef {
  std::string textureId;
  std::string frame;
  Scalar displayWidth = Scalar{0};
  Scalar displayHeight = Scalar{0};
  Scalar originX = Scalar{0.5f};
  Scalar originY = Scalar{0.5f};
};

struct Component;

struct Entity {
  EntityId id = nullEntity;
  EntityId parent = nullEntity;
  std::uint32_t depth = 0;
  std::uint32_t generation = 1;
  bool alive = false;
  bool activeInHierarchy = true;
  bool worldDirty = true;
  Transform local{};
  Transform world{};
  NameTag name{};
  TagSet tags{};
  Visibility visibility{};
  std::vector<EntityId> children;
  std::vector<std::unique_ptr<Component>> components;
  std::uint32_t renderRevision = 0;
  std::uint32_t dirtyFlags = 0xffffffffu;
  std::string prefabId;
  std::unordered_map<std::string, std::string> userData;

  Entity() = default;
  ~Entity() = default;
  Entity(Entity&&) noexcept = default;
  Entity& operator=(Entity&&) noexcept = default;
  Entity(const Entity&) = delete;
  Entity& operator=(const Entity&) = delete;
};

enum class DirtyFlag : std::uint32_t {
  Transform = 1u << 0u,
  Render = 1u << 1u,
  Activation = 1u << 2u,
  Components = 1u << 3u,
  Hierarchy = 1u << 4u,
  All = 0xffffffffu
};

[[nodiscard]] constexpr std::uint32_t dirtyBit(DirtyFlag flag) noexcept { return static_cast<std::uint32_t>(flag); }

}
