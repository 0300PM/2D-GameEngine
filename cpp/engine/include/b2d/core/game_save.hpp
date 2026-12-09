#pragma once

#include "b2d/core/save_system.hpp"
#include "b2d/core/serialization.hpp"
#include "b2d/math/transform.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/physics/physics_world.hpp"
#include "b2d/physics/physics_system.hpp"
#include "b2d/scene/game_object.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

class ResourceManager;
class SceneManager;
class AudioSystem;
class NavGrid;

using ObjectId = std::uint32_t;

inline constexpr ObjectId nullObject = 0u;

struct ComponentRecord {
  std::string type;
  SaveValue data = SaveValue::makeObject();
};

struct ObjectRecord {
  ObjectId id = nullObject;
  ObjectId parent = nullObject;
  std::string name;
  std::string prefab;
  Transform transform{};
  bool active = true;
  bool visible = true;
  std::vector<std::string> tags;
  std::vector<std::string> groups;
  std::vector<ComponentRecord> components;
};

struct ObjectReference {
  ObjectId id = nullObject;
  bool valid = false;
};

class ObjectRegistry;

class SerializedObject {
 public:
  SerializedObject() = default;
  SerializedObject(ObjectRegistry* registry, ObjectId id) : registry_(registry), id_(id) {}

  [[nodiscard]] ObjectId id() const noexcept { return id_; }
  [[nodiscard]] bool valid() const noexcept;
  [[nodiscard]] explicit operator bool() const noexcept { return valid(); }
  [[nodiscard]] const ObjectRecord* record() const noexcept;
  [[nodiscard]] const std::string& name() const;
  [[nodiscard]] Vec2 position() const;
  void setPosition(const Vec2& value);
  [[nodiscard]] bool active() const noexcept;
  void setActive(bool value);
  [[nodiscard]] bool visible() const noexcept;
  void setVisible(bool value);
  [[nodiscard]] bool hasTag(const std::string& tag) const;
  [[nodiscard]] bool addTag(const std::string& tag);
  [[nodiscard]] bool removeTag(const std::string& tag);
  [[nodiscard]] bool addToGroup(const std::string& group);
  [[nodiscard]] std::vector<std::string> groups() const;
  [[nodiscard]] SerializedObject parent() const;
  [[nodiscard]] std::vector<SerializedObject> children() const;
  [[nodiscard]] bool setParent(const SerializedObject& parent);
  [[nodiscard]] bool destroy();

  [[nodiscard]] const ComponentRecord* component(const std::string& type) const;
  [[nodiscard]] bool hasComponent(const std::string& type) const;
  [[nodiscard]] ComponentRecord& setComponent(const std::string& type);
  [[nodiscard]] bool removeComponent(const std::string& type);
  [[nodiscard]] std::vector<std::string> componentTypes() const;

  [[nodiscard]] bool sameAs(const SerializedObject& other) const noexcept { return registry_ == other.registry_ && id_ == other.id_; }

 private:
  ObjectRegistry* registry_ = nullptr;
  ObjectId id_ = nullObject;
};

class ObjectRegistry {
 public:
  ObjectRegistry() = default;

  [[nodiscard]] SerializedObject create(const std::string& name, const Transform& transform = Transform{}, ObjectId parent = nullObject);
  [[nodiscard]] SerializedObject wrap(ObjectId id);
  [[nodiscard]] bool contains(ObjectId id) const noexcept;
  [[nodiscard]] bool destroy(ObjectId id);
  void clear();

  [[nodiscard]] const ObjectRecord* find(ObjectId id) const noexcept;
  [[nodiscard]] ObjectRecord* find(ObjectId id) noexcept;
  [[nodiscard]] ObjectId idOf(const std::string& name) const;
  [[nodiscard]] std::vector<ObjectId> ids() const;
  [[nodiscard]] std::vector<ObjectId> roots() const;
  [[nodiscard]] std::vector<ObjectId> findByTag(const std::string& tag) const;
  [[nodiscard]] std::vector<ObjectId> findByGroup(const std::string& group) const;
  [[nodiscard]] std::vector<ObjectId> childrenOf(ObjectId id) const;
  [[nodiscard]] std::size_t size() const noexcept { return objects_.size(); }

  void setNextId(ObjectId id) noexcept { nextId_ = id < 1u ? 1u : id; }
  [[nodiscard]] ObjectId nextId() const noexcept { return nextId_; }
  [[nodiscard]] bool setParent(ObjectId child, ObjectId parent);

  void forEach(const std::function<void(ObjectRecord&)>& visitor);
  void forEach(const std::function<void(const ObjectRecord&)>& visitor) const;

 private:
  std::vector<ObjectRecord> objects_;
  std::unordered_map<ObjectId, std::size_t> indexById_;
  ObjectId nextId_ = 1u;
};

struct ObjectSerializer {
  std::string type;
  std::function<void(const GameObject&, SaveValue&)> save;
  std::function<bool(GameObject&, const SaveValue&)> load;
};

struct PhysicsBodyRecord {
  std::uint32_t id = 0u;
  std::string owner;
  bool kinematic = false;
  bool trigger = false;
  bool staticBody = false;
  RigidbodySettings settings{};
  ColliderSettings collider{};
  Vec2 position{};
  Scalar rotation = Scalar{0};
};

struct SceneRecord {
  std::string name;
  std::uint64_t seed = 0;
  std::vector<ObjectRecord> objects;
  std::vector<PhysicsBodyRecord> bodies;
  SaveValue user = SaveValue::makeObject();
};

struct SceneSerializer {
  static void saveObjects(const Scene& scene, SceneRecord& record);
  static bool loadObjects(Scene& scene, const SceneRecord& record);
  static void savePhysics(const PhysicsSystem& physics, SceneRecord& record);
  static bool loadPhysics(PhysicsSystem& physics, const SceneRecord& record);
  [[nodiscard]] static std::string serialize(const SceneRecord& record, DataFormat format);
  [[nodiscard]] static bool deserialize(const std::string& text, SceneRecord& record, DataFormat format);
};

class ObjectSerializerRegistry {
 public:
  void add(ObjectSerializer serializer);
  [[nodiscard]] bool has(const std::string& type) const;
  [[nodiscard]] std::vector<std::string> types() const;
  [[nodiscard]] bool save(const std::string& type, const GameObject& object, SaveValue& out) const;
  [[nodiscard]] bool load(const std::string& type, GameObject& object, const SaveValue& value) const;
  [[nodiscard]] static ObjectSerializerRegistry& defaults();

 private:
  std::unordered_map<std::string, ObjectSerializer> serializers_;
};

struct SaveGameOptions {
  std::string slot = "slot-1";
  std::string sceneName;
  double timestamp = 0.0;
  bool includePhysics = true;
  bool includeUserState = true;
};

class SaveGameSystem {
 public:
  SaveGameSystem();

  void setDirectory(std::string directory);
  [[nodiscard]] const std::string& directory() const noexcept { return save_.directory(); }
  void setCompression(bool enabled) noexcept { save_.setCompression(enabled); }
  void setEncryptionKey(std::string key) { save_.setEncryptionKey(std::move(key)); }
  void setFormat(DataFormat format) noexcept { format_ = format; }
  [[nodiscard]] DataFormat format() const noexcept { return format_; }
  void setUserState(std::function<void(SaveGame&)> writer) { userWriter_ = std::move(writer); }
  void setUserStateLoader(std::function<bool(const SaveGame&)> reader) { userReader_ = std::move(reader); }

  [[nodiscard]] bool saveGame(const Scene& scene, const SaveGameOptions& options = {});
  [[nodiscard]] bool loadGame(Scene& scene, const std::string& slot = "slot-1");
  [[nodiscard]] bool saveTo(const Scene& scene, const std::string& path, const SaveGameOptions& options = {});
  [[nodiscard]] bool loadFrom(Scene& scene, const std::string& path);
  [[nodiscard]] bool savePhysics(const PhysicsSystem& physics, const std::string& slot = "slot-1");

  [[nodiscard]] const SaveGame& lastSave() const noexcept { return game_; }
  [[nodiscard]] const SceneRecord& lastScene() const noexcept { return record_; }
  [[nodiscard]] std::string lastError() const { return save_.lastError(); }
  [[nodiscard]] bool exists(const std::string& slot) const { return save_.exists(slot + extension()); }
  [[nodiscard]] bool remove(const std::string& slot) const { return save_.removeSlot(slot + extension()); }
  [[nodiscard]] std::vector<std::string> slots() const;
  [[nodiscard]] std::string pathFor(const std::string& slot) const;

 private:
  [[nodiscard]] std::string extension() const;
  [[nodiscard]] bool writeGame(const SaveGame& game, const std::string& path) const;
  [[nodiscard]] bool readGame(SaveGame& game, const std::string& path) const;

  SaveSystem save_{};
  SaveGame game_{};
  SceneRecord record_{};
  DataFormat format_ = DataFormat::Json;
  std::function<void(SaveGame&)> userWriter_;
  std::function<bool(const SaveGame&)> userReader_;
};

struct CheckpointSlot {
  std::string id;
  std::string label;
  double timestamp = 0.0;
  std::uint64_t frame = 0;
  std::size_t bytes = 0;
  std::size_t objects = 0;
  std::string scene;
};

struct CheckpointOptions {
  std::string prefix = "checkpoint-";
  int capacity = 8;
  bool compress = true;
};

class CheckpointSystem {
 public:
  struct CheckpointSystemTag {};
 public:
 public:

  CheckpointSystem() = default;

  void configure(const CheckpointOptions& options);
  [[nodiscard]] const CheckpointOptions& options() const noexcept { return options_; }

  [[nodiscard]] bool capture(const Scene& scene, const std::string& label = {}, std::uint64_t frame = 0);
  [[nodiscard]] bool restore(Scene& scene, const std::string& id);
  [[nodiscard]] bool restoreLatest(Scene& scene);
  [[nodiscard]] bool remove(const std::string& id);
  [[nodiscard]] bool has(const std::string& id) const;
  void clear();

  [[nodiscard]] const std::vector<CheckpointSlot>& checkpoints() const noexcept { return checkpoints_; }
  [[nodiscard]] const std::string& latest() const noexcept { return latest_; }
  [[nodiscard]] std::size_t count() const noexcept { return checkpoints_.size(); }

  void setSaveSystem(SaveGameSystem* saves) noexcept { saves_ = saves; }
  [[nodiscard]] SaveGameSystem* saveSystem() const noexcept { return saves_; }

 private:
  [[nodiscard]] std::string makeId() const;
  void trim();

  CheckpointOptions options_{};
  std::vector<CheckpointSlot> checkpoints_;
  std::string latest_;
  SaveGameSystem* saves_ = nullptr;
  std::unique_ptr<SaveGameSystem> owned_;
  std::uint32_t counter_ = 0;
};

struct AutoSaveOptions {
  bool enabled = true;
  double intervalSeconds = 60.0;
  std::string slot = "autosave";
  bool onlyWhenChanged = true;
  int capacity = 3;
  bool onPause = true;
  bool onFocusLost = true;
};

class AutoSaveSystem {
 public:
  AutoSaveSystem() = default;

  void configure(const AutoSaveOptions& options) { options_ = options; }
  [[nodiscard]] const AutoSaveOptions& options() const noexcept { return options_; }

  void setSaveSystem(SaveGameSystem* saves) noexcept { saves_ = saves; }
  [[nodiscard]] SaveGameSystem* saveSystem() const noexcept { return saves_; }
  [[nodiscard]] SaveGameSystem& saves();

  void setScene(Scene* scene) noexcept { scene_ = scene; }
  void setSnapshotProvider(std::function<std::uint64_t()> provider) { snapshotProvider_ = std::move(provider); }

  void update(double deltaTime);
  void markDirty() noexcept { dirty_ = true; }
  [[nodiscard]] bool dirty() const noexcept { return dirty_; }
  [[nodiscard]] double elapsed() const noexcept { return elapsed_; }
  [[nodiscard]] std::uint64_t savesCount() const noexcept { return savesCount_; }
  [[nodiscard]] bool saveNow();
  void triggerPause();
  void triggerFocusLost();
  void reset();

 private:
  [[nodiscard]] bool shouldSave() const;

  AutoSaveOptions options_{};
  SaveGameSystem* saves_ = nullptr;
  std::unique_ptr<SaveGameSystem> owned_;
  Scene* scene_ = nullptr;
  std::function<std::uint64_t()> snapshotProvider_;
  double elapsed_ = 0.0;
  std::uint64_t savesCount_ = 0;
  std::uint64_t lastSnapshot_ = 0;
  bool dirty_ = true;
};

enum class SettingType : std::uint8_t { Bool = 0, Number = 1, Text = 2, Choice = 3, Key = 4 };

struct GameSetting {
  std::string key;
  std::string label;
  SettingType type = SettingType::Number;
  SaveValue value = SaveValue::makeNumber(0.0);
  SaveValue fallback = SaveValue::makeNumber(0.0);
  double minimum = 0.0;
  double maximum = 1.0;
  std::vector<std::string> choices;
  std::string group = "general";
};

class GameSettings {
 public:
  GameSettings();

  void add(const GameSetting& setting);
  [[nodiscard]] bool has(const std::string& key) const;
  [[nodiscard]] bool remove(const std::string& key);
  [[nodiscard]] std::vector<std::string> keys() const;
  [[nodiscard]] std::vector<std::string> groups() const;
  [[nodiscard]] std::vector<GameSetting> settingsIn(const std::string& group) const;
  [[nodiscard]] std::size_t size() const noexcept { return settings_.size(); }

  [[nodiscard]] const GameSetting* find(const std::string& key) const;
  [[nodiscard]] SaveValue get(const std::string& key) const;
  [[nodiscard]] double number(const std::string& key, double fallback = 0.0) const;
  [[nodiscard]] bool boolean(const std::string& key, bool fallback = false) const;
  [[nodiscard]] std::string text(const std::string& key, const std::string& fallback = {}) const;

  [[nodiscard]] bool set(const std::string& key, const SaveValue& value);
  [[nodiscard]] bool setNumber(const std::string& key, double value);
  [[nodiscard]] bool setBool(const std::string& key, bool value);
  [[nodiscard]] bool setText(const std::string& key, const std::string& value);
  void resetDefaults();
  void reset();

  void onChange(std::function<void(const std::string&, const SaveValue&)> handler) { handler_ = std::move(handler); }
  void onChange(std::function<void()> handler);

  [[nodiscard]] SaveValue toValue() const;
  [[nodiscard]] bool fromValue(const SaveValue& value);
  [[nodiscard]] bool save(const std::string& path) const;
  [[nodiscard]] bool load(const std::string& path);
  [[nodiscard]] std::string serialize(DataFormat format = DataFormat::Json) const;
  [[nodiscard]] bool deserialize(const std::string& text, DataFormat format = DataFormat::Json);
  [[nodiscard]] bool applyAudio(AudioSystem& audio) const;
  void setRevision(std::uint64_t revision) noexcept { revision_ = revision; }
  [[nodiscard]] std::uint64_t revision() const noexcept { return revision_; }

  static void registerDefaults(GameSettings& settings);

 private:
  std::vector<GameSetting> settings_;
  std::function<void(const std::string&, const SaveValue&)> handler_;
  std::uint64_t revision_ = 0;
};

}
