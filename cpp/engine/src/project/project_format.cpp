#include "b2d/project/project_format.hpp"

#include "b2d/frontend/markup_parser.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>

namespace b2d {

namespace {

std::string currentTimestamp() {
  const std::time_t now = std::time(nullptr);
  char buffer[32];
  std::tm local{};
#if defined(_WIN32)
  localtime_s(&local, &now);
#else
  localtime_r(&now, &local);
#endif
  std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &local);
  return buffer;
}

SaveValue encodeVector(const Vec2& value) {
  SaveValue array = SaveValue::makeArray();
  array.push(SaveValue::makeNumber(value.x));
  array.push(SaveValue::makeNumber(value.y));
  return array;
}

SaveValue encodeColor(const Color& color) {
  SaveValue array = SaveValue::makeArray();
  array.push(SaveValue::makeNumber(color.r));
  array.push(SaveValue::makeNumber(color.g));
  array.push(SaveValue::makeNumber(color.b));
  array.push(SaveValue::makeNumber(color.a));
  return array;
}

Vec2 decodeVector(const SaveValue& value, const Vec2& fallback) {
  if (!value.isArray() || value.array.size() < 2) return fallback;
  return Vec2{static_cast<Scalar>(value.array[0].asNumber(fallback.x)), static_cast<Scalar>(value.array[1].asNumber(fallback.y))};
}

Color decodeColor(const SaveValue& value, const Color& fallback) {
  if (!value.isArray() || value.array.size() < 3) return fallback;
  return Color{static_cast<Scalar>(value.array[0].asNumber(fallback.r)), static_cast<Scalar>(value.array[1].asNumber(fallback.g)),
               static_cast<Scalar>(value.array[2].asNumber(fallback.b)),
               static_cast<Scalar>(value.array.size() > 3 ? value.array[3].asNumber(fallback.a) : fallback.a)};
}

[[maybe_unused]] std::string escapeMarkup(const std::string& value) {
  std::string out;
  out.reserve(value.size());
  for (const char character : value) {
    if (character == '<') {
      out += "&lt;";
      continue;
    }
    if (character == '>') {
      out += "&gt;";
      continue;
    }
    if (character == '&') {
      out += "&amp;";
      continue;
    }
    out += character;
  }
  return out;
}

}

SceneNode* SceneDocument::find(std::uint32_t id) {
  for (auto& node : nodes) {
    if (node.id == id) return &node;
  }
  return nullptr;
}

const SceneNode* SceneDocument::find(std::uint32_t id) const {
  for (const auto& node : nodes) {
    if (node.id == id) return &node;
  }
  return nullptr;
}

SceneNode* SceneDocument::findByName(const std::string& name) {
  for (auto& node : nodes) {
    if (node.name == name) return &node;
  }
  return nullptr;
}

std::vector<SceneNode*> SceneDocument::findByTag(const std::string& tag) {
  std::vector<SceneNode*> out;
  for (auto& node : nodes) {
    if (std::find(node.tags.begin(), node.tags.end(), tag) != node.tags.end()) out.push_back(&node);
  }
  return out;
}

std::vector<std::uint32_t> SceneDocument::roots() const {
  std::vector<std::uint32_t> out;
  for (const auto& node : nodes) {
    if (node.parent == 0u) out.push_back(node.id);
  }
  return out;
}

std::uint32_t SceneDocument::add(SceneNode node, std::uint32_t parent) {
  if (node.id == 0u) node.id = nextId++;
  node.parent = parent;
  const std::uint32_t id = node.id;
  nodes.push_back(std::move(node));
  if (parent != 0u) {
    SceneNode* parentNode = find(parent);
    if (parentNode != nullptr) parentNode->children.push_back(id);
  }
  return id;
}

bool SceneDocument::remove(std::uint32_t id) {
  const auto iterator = std::find_if(nodes.begin(), nodes.end(), [id](const SceneNode& node) { return node.id == id; });
  if (iterator == nodes.end()) return false;
  const std::uint32_t parent = iterator->parent;
  const auto children = iterator->children;
  for (const std::uint32_t child : children) (void)remove(child);
  nodes.erase(iterator);
  if (parent != 0u) {
    SceneNode* parentNode = find(parent);
    if (parentNode != nullptr) parentNode->children.erase(std::remove(parentNode->children.begin(), parentNode->children.end(), id), parentNode->children.end());
  }
  return true;
}

bool SceneDocument::move(std::uint32_t id, std::uint32_t parent) {
  SceneNode* node = find(id);
  if (node == nullptr || id == parent) return false;
  if (parent != 0u) {
    const SceneNode* target = find(parent);
    if (target == nullptr) return false;
    std::uint32_t cursor = parent;
    while (cursor != 0u) {
      if (cursor == id) return false;
      const SceneNode* current = find(cursor);
      if (current == nullptr) break;
      cursor = current->parent;
    }
  }
  if (node->parent != 0u) {
    SceneNode* previous = find(node->parent);
    if (previous != nullptr) {
      previous->children.erase(std::remove(previous->children.begin(), previous->children.end(), id), previous->children.end());
    }
  }
  node->parent = parent;
  if (parent != 0u) {
    SceneNode* target = find(parent);
    if (target != nullptr) target->children.push_back(id);
  }
  return true;
}

void SceneDocument::clear() {
  metadata = SceneMetadata{};
  nodes.clear();
  prefabs.clear();
  markup.clear();
  stylesheet.clear();
  nextId = 1;
}

SceneDocument ProjectFormat::createDefault(const std::string& name) const {
  SceneDocument scene;
  scene.metadata.name = name;
  scene.metadata.createdAt = currentTimestamp();
  scene.metadata.modifiedAt = scene.metadata.createdAt;

  SceneNode root;
  root.name = "root";
  root.tag = "game";
  root.size = scene.metadata.viewport;
  const std::uint32_t rootId = scene.add(root);

  SceneNode sceneNode;
  sceneNode.name = "main";
  sceneNode.tag = "scene";
  sceneNode.size = scene.metadata.viewport;
  const std::uint32_t sceneId = scene.add(sceneNode, rootId);

  SceneNode camera;
  camera.name = "camera";
  camera.tag = "camera";
  camera.properties["zoom"] = "1";
  (void)scene.add(camera, sceneId);

  SceneNode hud;
  hud.name = "hud";
  hud.tag = "hud";
  hud.layer = 100;
  (void)scene.add(hud, sceneId);

  scene.markup =
      "<game>\n"
      "  <scene id=\"main\">\n"
      "    <camera id=\"camera\" zoom=\"1\"></camera>\n"
      "    <hud id=\"hud\" layer=\"100\"></hud>\n"
      "  </scene>\n"
      "</game>\n";
  return scene;
}

SaveValue ProjectFormat::encode(const SceneDocument& scene) const {
  SaveValue root = SaveValue::makeObject();
  root["format"] = SaveValue::makeString("b2d-scene");
  root["version"] = SaveValue::makeNumber(static_cast<double>(version_));

  SaveValue metadata = SaveValue::makeObject();
  metadata["name"] = SaveValue::makeString(scene.metadata.name);
  metadata["author"] = SaveValue::makeString(scene.metadata.author);
  metadata["description"] = SaveValue::makeString(scene.metadata.description);
  metadata["createdAt"] = SaveValue::makeString(scene.metadata.createdAt);
  metadata["modifiedAt"] = SaveValue::makeString(scene.metadata.modifiedAt);
  metadata["viewport"] = encodeVector(scene.metadata.viewport);
  metadata["background"] = encodeColor(scene.metadata.background);
  SaveValue tags = SaveValue::makeArray();
  for (const auto& tag : scene.metadata.tags) tags.push(SaveValue::makeString(tag));
  metadata["tags"] = std::move(tags);
  root["metadata"] = std::move(metadata);

  SaveValue nodes = SaveValue::makeArray();
  for (const auto& node : scene.nodes) {
    SaveValue entry = SaveValue::makeObject();
    entry["id"] = SaveValue::makeNumber(static_cast<double>(node.id));
    entry["parent"] = SaveValue::makeNumber(static_cast<double>(node.parent));
    entry["name"] = SaveValue::makeString(node.name);
    entry["tag"] = SaveValue::makeString(node.tag);
    entry["prefab"] = SaveValue::makeString(node.prefab);
    entry["texture"] = SaveValue::makeString(node.texture);
    SaveValue transform = SaveValue::makeObject();
    transform["position"] = encodeVector(node.transform.position);
    transform["rotation"] = SaveValue::makeNumber(node.transform.rotation);
    transform["scale"] = encodeVector(node.transform.scale);
    entry["transform"] = std::move(transform);
    entry["size"] = encodeVector(node.size);
    entry["tint"] = encodeColor(node.tint);
    entry["layer"] = SaveValue::makeNumber(static_cast<double>(node.layer));
    entry["active"] = SaveValue::makeBool(node.active);
    entry["visible"] = SaveValue::makeBool(node.visible);
    entry["locked"] = SaveValue::makeBool(node.locked);
    SaveValue nodeTags = SaveValue::makeArray();
    for (const auto& tag : node.tags) nodeTags.push(SaveValue::makeString(tag));
    entry["tags"] = std::move(nodeTags);
    SaveValue components = SaveValue::makeObject();
    for (const auto& [key, value] : node.components) components[key] = value;
    entry["components"] = std::move(components);
    SaveValue properties = SaveValue::makeObject();
    for (const auto& [key, value] : node.properties) properties[key] = SaveValue::makeString(value);
    entry["properties"] = std::move(properties);
    nodes.push(std::move(entry));
  }
  root["nodes"] = std::move(nodes);

  SaveValue prefabs = SaveValue::makeArray();
  for (const auto& prefab : scene.prefabs) {
    SaveValue entry = SaveValue::makeObject();
    entry["id"] = SaveValue::makeString(prefab.id);
    entry["name"] = SaveValue::makeString(prefab.name);
    entry["source"] = SaveValue::makeString(prefab.source);
    entry["abstract"] = SaveValue::makeBool(prefab.abstract);
    prefabs.push(std::move(entry));
  }
  root["prefabs"] = std::move(prefabs);
  root["markup"] = SaveValue::makeString(scene.markup);
  root["stylesheet"] = SaveValue::makeString(scene.stylesheet);
  root["nextId"] = SaveValue::makeNumber(static_cast<double>(scene.nextId));
  return root;
}

bool ProjectFormat::decode(SceneDocument& scene, const SaveValue& root) const {
  if (!root.isObject()) {
    lastError_ = "scene root is not an object";
    return false;
  }
  scene.clear();
  const SaveValue& metadata = root["metadata"];
  if (metadata.isObject()) {
    scene.metadata.name = metadata["name"].asString("untitled");
    scene.metadata.author = metadata["author"].asString();
    scene.metadata.description = metadata["description"].asString();
    scene.metadata.createdAt = metadata["createdAt"].asString();
    scene.metadata.modifiedAt = metadata["modifiedAt"].asString();
    scene.metadata.viewport = decodeVector(metadata["viewport"], Vec2{1280, 720});
    scene.metadata.background = decodeColor(metadata["background"], Color::rgb(0x101820));
    for (const auto& tag : metadata["tags"].array) scene.metadata.tags.push_back(tag.asString());
  }
  const SaveValue& nodes = root["nodes"];
  for (const auto& entry : nodes.array) {
    SceneNode node;
    node.id = static_cast<std::uint32_t>(entry["id"].asNumber());
    node.parent = static_cast<std::uint32_t>(entry["parent"].asNumber());
    node.name = entry["name"].asString();
    node.tag = entry["tag"].asString();
    node.prefab = entry["prefab"].asString();
    node.texture = entry["texture"].asString();
    const SaveValue& transform = entry["transform"];
    node.transform.position = decodeVector(transform["position"], Vec2{});
    node.transform.rotation = static_cast<Scalar>(transform["rotation"].asNumber());
    node.transform.scale = decodeVector(transform["scale"], Vec2{1, 1});
    node.size = decodeVector(entry["size"], Vec2{32, 32});
    node.tint = decodeColor(entry["tint"], Color::white());
    node.layer = static_cast<int>(entry["layer"].asNumber());
    node.active = entry["active"].asBool(true);
    node.visible = entry["visible"].asBool(true);
    node.locked = entry["locked"].asBool(false);
    for (const auto& tag : entry["tags"].array) node.tags.push_back(tag.asString());
    for (const auto& [key, value] : entry["components"].object) node.components[key] = value;
    for (const auto& [key, value] : entry["properties"].object) node.properties[key] = value.asString();
    scene.nodes.push_back(std::move(node));
  }
  for (auto& node : scene.nodes) {
    for (const auto& other : scene.nodes) {
      if (other.parent != node.id) continue;
      node.children.push_back(other.id);
    }
  }
  for (const auto& entry : root["prefabs"].array) {
    PrefabDefinition prefab;
    prefab.id = entry["id"].asString();
    prefab.name = entry["name"].asString();
    prefab.source = entry["source"].asString();
    prefab.abstract = entry["abstract"].asBool(false);
    scene.prefabs.push_back(std::move(prefab));
  }
  scene.markup = root["markup"].asString();
  scene.stylesheet = root["stylesheet"].asString();
  scene.nextId = static_cast<std::uint32_t>(root["nextId"].asNumber(1.0));
  if (scene.nextId == 0u) scene.nextId = 1;
  for (const auto& node : scene.nodes) scene.nextId = maxOf(scene.nextId, node.id + 1u);
  return true;
}

std::string ProjectFormat::serialize(const SceneDocument& scene) const {
  SaveGame game;
  game.root = encode(scene);
  return SaveSystem::serialize(game);
}

bool ProjectFormat::deserialize(SceneDocument& scene, const std::string& payload) const {
  SaveGame game;
  if (!SaveSystem::deserialize(game, payload)) {
    lastError_ = "cannot parse scene payload";
    return false;
  }
  return decode(scene, game.root);
}

bool ProjectFormat::save(const SceneDocument& scene, const std::string& path) const {
  const std::string payload = serialize(scene);
  std::FILE* file = std::fopen(path.c_str(), "wb");
  if (file == nullptr) {
    lastError_ = "cannot open " + path;
    return false;
  }
  std::fwrite(payload.data(), 1, payload.size(), file);
  std::fclose(file);
  lastError_.clear();
  return true;
}

bool ProjectFormat::load(SceneDocument& scene, const std::string& path) const {
  std::FILE* file = std::fopen(path.c_str(), "rb");
  if (file == nullptr) {
    lastError_ = "cannot open " + path;
    return false;
  }
  std::string payload;
  char buffer[8192];
  std::size_t read = 0;
  while ((read = std::fread(buffer, 1, sizeof(buffer), file)) > 0) payload.append(buffer, read);
  std::fclose(file);
  return deserialize(scene, payload);
}

bool ProjectFormat::saveBinary(const SceneDocument& scene, const std::string& path) const {
  return save(scene, path);
}

bool ProjectFormat::loadBinary(SceneDocument& scene, const std::string& path) const {
  return load(scene, path);
}

bool ProjectFormat::importMarkup(SceneDocument& scene, const std::string& markup) const {
  Document document;
  MarkupParser parser;
  ParseResult result = parser.parse(document, markup);
  if (!result.ok()) {
    lastError_ = "markup contains fatal errors";
    return false;
  }
  scene.markup = markup;
  scene.nodes.clear();
  scene.nextId = 1;
  const Node* root = document.root();
  if (root == nullptr) return false;
  std::vector<std::pair<const Node*, std::uint32_t>> stack{{root, 0u}};
  while (!stack.empty()) {
    const auto [source, parent] = stack.back();
    stack.pop_back();
    SceneNode node;
    node.tag = source->tag();
    node.name = source->id().empty() ? source->tag() : source->id();
    node.parent = parent;
    node.layer = static_cast<int>(source->numberAttribute("layer", Scalar{0}));
    node.size = Vec2{source->numberAttribute("width", Scalar{32}), source->numberAttribute("height", Scalar{32})};
    node.transform.position = Vec2{source->numberAttribute("x", Scalar{0}), source->numberAttribute("y", Scalar{0})};
    for (const auto& [name, value] : source->attributes()) node.properties[name] = value;
    const std::uint32_t id = scene.add(node, parent);
    for (const Node* child : source->children()) {
      if (!child->isElement()) continue;
      stack.emplace_back(child, id);
    }
  }
  return true;
}

std::string ProjectFormat::exportMarkup(const SceneDocument& scene) const {
  std::string out;
  const auto emit = [&out, &scene](std::uint32_t id, int depth, auto&& self) -> void {
    const SceneNode* node = scene.find(id);
    if (node == nullptr) return;
    const std::string indent(static_cast<std::size_t>(depth) * 2u, ' ');
    out += indent + "<" + node->tag;
    if (!node->name.empty()) out += " id=\"" + node->name + "\"";
    if (node->layer != 0) out += " layer=\"" + std::to_string(node->layer) + "\"";
    if (node->transform.position.x != Scalar{0}) out += " x=\"" + std::to_string(node->transform.position.x) + "\"";
    if (node->transform.position.y != Scalar{0}) out += " y=\"" + std::to_string(node->transform.position.y) + "\"";
    if (node->children.empty()) {
      out += " />\n";
      return;
    }
    out += ">\n";
    for (const std::uint32_t child : node->children) self(child, depth + 1, self);
    out += indent + "</" + node->tag + ">\n";
  };
  for (const std::uint32_t id : scene.roots()) emit(id, 0, emit);
  return out;
}

}
