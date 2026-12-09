#pragma once

#include "b2d/math/transform.hpp"
#include "b2d/math/vec.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct SaveHeader {
  std::string magic = "B2DSAVE";
  std::uint32_t version = 1;
  std::uint32_t checksum = 0;
  std::size_t payloadSize = 0;
  std::string scene;
  double timestamp = 0.0;
};

struct SaveValue {
  enum class Type : std::uint8_t { Null = 0, Bool = 1, Number = 2, String = 3, Array = 4, Object = 5 };

  Type type = Type::Null;
  bool boolean = false;
  double number = 0.0;
  std::string string;
  std::vector<SaveValue> array;
  std::unordered_map<std::string, SaveValue> object;

  [[nodiscard]] static SaveValue makeBool(bool value);
  [[nodiscard]] static SaveValue makeNumber(double value);
  [[nodiscard]] static SaveValue makeString(std::string value);
  [[nodiscard]] static SaveValue makeArray();
  [[nodiscard]] static SaveValue makeObject();
  [[nodiscard]] static SaveValue makeNull() { return SaveValue{}; }

  [[nodiscard]] bool isNull() const noexcept { return type == Type::Null; }
  [[nodiscard]] bool isObject() const noexcept { return type == Type::Object; }
  [[nodiscard]] bool isArray() const noexcept { return type == Type::Array; }
  [[nodiscard]] bool isNumber() const noexcept { return type == Type::Number; }
  [[nodiscard]] bool isString() const noexcept { return type == Type::String; }

  [[nodiscard]] SaveValue& operator[](const std::string& key);
  [[nodiscard]] const SaveValue& operator[](const std::string& key) const;
  [[nodiscard]] bool has(const std::string& key) const;
  [[nodiscard]] double asNumber(double fallback = 0.0) const noexcept;
  [[nodiscard]] bool asBool(bool fallback = false) const noexcept;
  [[nodiscard]] std::string asString(const std::string& fallback = {}) const;
  void push(SaveValue value);
};

struct SaveGame {
  SaveHeader header;
  SaveValue root = SaveValue::makeObject();

  void set(const std::string& key, SaveValue value) { root[key] = std::move(value); }
  void setNumber(const std::string& key, double value) { root[key] = SaveValue::makeNumber(value); }
  void setString(const std::string& key, std::string value) { root[key] = SaveValue::makeString(std::move(value)); }
  void setBool(const std::string& key, bool value) { root[key] = SaveValue::makeBool(value); }
  void setVector(const std::string& key, const Vec2& value);
  void setTransform(const std::string& key, const Transform& value);

  [[nodiscard]] double number(const std::string& key, double fallback = 0.0) const { return root.has(key) ? root[key].asNumber(fallback) : fallback; }
  [[nodiscard]] std::string text(const std::string& key, const std::string& fallback = {}) const {
    return root.has(key) ? root[key].asString(fallback) : fallback;
  }
  [[nodiscard]] bool boolean(const std::string& key, bool fallback = false) const { return root.has(key) ? root[key].asBool(fallback) : fallback; }
  [[nodiscard]] Vec2 vector(const std::string& key, const Vec2& fallback = Vec2{}) const;
  [[nodiscard]] Transform transform(const std::string& key, const Transform& fallback = Transform{}) const;
  void clear() {
    header = SaveHeader{};
    root = SaveValue::makeObject();
  }
};

class SaveSystem {
 public:
  SaveSystem() = default;

  [[nodiscard]] bool save(const SaveGame& game, const std::string& path) const;
  [[nodiscard]] bool load(SaveGame& game, const std::string& path) const;
  [[nodiscard]] bool saveSlot(const SaveGame& game, const std::string& slot) const;
  [[nodiscard]] bool loadSlot(SaveGame& game, const std::string& slot) const;
  [[nodiscard]] bool exists(const std::string& slot) const;
  [[nodiscard]] bool removeSlot(const std::string& slot) const;
  [[nodiscard]] std::vector<std::string> slots() const;

  void setDirectory(std::string directory) { directory_ = std::move(directory); }
  [[nodiscard]] const std::string& directory() const noexcept { return directory_; }
  void setCompression(bool enabled) noexcept { compression_ = enabled; }
  void setEncryptionKey(std::string key) { key_ = std::move(key); }
  [[nodiscard]] std::string lastError() const noexcept { return lastError_; }

  [[nodiscard]] static std::string serialize(const SaveGame& game);
  [[nodiscard]] static bool deserialize(SaveGame& game, const std::string& payload);
  [[nodiscard]] static std::string writePayload(const SaveValue& value);
  [[nodiscard]] static bool readPayload(const std::string& text, SaveValue& value);
  [[nodiscard]] static std::string writeFile(const SaveGame& game);
  [[nodiscard]] static bool readFile(const std::string& content, SaveGame& game);
  [[nodiscard]] static std::uint32_t hashPayload(const std::string& payload);

 private:
  [[nodiscard]] std::string resolve(const std::string& slot) const;

  std::string directory_ = "saves";
  std::string key_;
  bool compression_ = false;
  mutable std::string lastError_;
};

}
