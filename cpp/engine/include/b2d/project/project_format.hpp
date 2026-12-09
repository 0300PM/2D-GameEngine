#pragma once

#include "b2d/core/save_system.hpp"
#include "b2d/frontend/document.hpp"
#include "b2d/math/vec.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct SceneNode {
  std::uint32_t id = 0;
  std::uint32_t parent = 0;
  std::string name;
  std::string tag;
  std::string prefab;
  std::string texture;
  Transform transform{};
  Vec2 size{32, 32};
  Color tint = Color::white();
  int layer = 0;
  bool active = true;
  bool visible = true;
  bool locked = false;
  std::vector<std::string> tags;
  std::vector<std::uint32_t> children;
  std::unordered_map<std::string, SaveValue> components;
  std::unordered_map<std::string, std::string> properties;
};

struct SceneMetadata {
  std::string name = "untitled";
  std::string author;
  std::string description;
  std::string createdAt;
  std::string modifiedAt;
  Vec2 viewport{1280, 720};
  Color background = Color::rgb(0x101820);
  std::vector<std::string> tags;
  std::unordered_map<std::string, std::string> custom;
};

struct PrefabDefinition {
  std::string id;
  std::string name;
  std::string source;
  std::vector<std::string> parameters;
  bool abstract = false;
};

struct SceneDocument {
  SceneMetadata metadata;
  std::vector<SceneNode> nodes;
  std::vector<PrefabDefinition> prefabs;
  std::string markup;
  std::string stylesheet;
  std::uint32_t nextId = 1;

  [[nodiscard]] SceneNode* find(std::uint32_t id);
  [[nodiscard]] const SceneNode* find(std::uint32_t id) const;
  [[nodiscard]] SceneNode* findByName(const std::string& name);
  [[nodiscard]] std::vector<SceneNode*> findByTag(const std::string& tag);
  [[nodiscard]] std::vector<std::uint32_t> roots() const;
  [[nodiscard]] std::uint32_t add(SceneNode node, std::uint32_t parent = 0);
  [[nodiscard]] bool remove(std::uint32_t id);
  [[nodiscard]] bool move(std::uint32_t id, std::uint32_t parent);
  [[nodiscard]] std::size_t count() const noexcept { return nodes.size(); }
  void clear();
};

class ProjectFormat {
 public:
  ProjectFormat() = default;

  [[nodiscard]] SceneDocument createDefault(const std::string& name) const;
  [[nodiscard]] bool save(const SceneDocument& scene, const std::string& path) const;
  [[nodiscard]] bool load(SceneDocument& scene, const std::string& path) const;
  [[nodiscard]] std::string serialize(const SceneDocument& scene) const;
  [[nodiscard]] bool deserialize(SceneDocument& scene, const std::string& payload) const;

  [[nodiscard]] bool saveBinary(const SceneDocument& scene, const std::string& path) const;
  [[nodiscard]] bool loadBinary(SceneDocument& scene, const std::string& path) const;

  [[nodiscard]] bool importMarkup(SceneDocument& scene, const std::string& markup) const;
  [[nodiscard]] std::string exportMarkup(const SceneDocument& scene) const;

  [[nodiscard]] std::string lastError() const noexcept { return lastError_; }
  void setVersion(std::uint32_t version) noexcept { version_ = version; }
  [[nodiscard]] std::uint32_t version() const noexcept { return version_; }

  [[nodiscard]] static std::string extension() noexcept { return "b2dscene"; }

 private:
  [[nodiscard]] SaveValue encode(const SceneDocument& scene) const;
  [[nodiscard]] bool decode(SceneDocument& scene, const SaveValue& root) const;

  std::uint32_t version_ = 1;
  mutable std::string lastError_;
};

}
