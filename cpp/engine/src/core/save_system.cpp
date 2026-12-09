#include "b2d/core/save_system.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <sstream>

namespace b2d {

namespace {

std::uint32_t checksum(const std::string& payload) {
  std::uint32_t hash = 0x811c9dc5u;
  for (const char character : payload) {
    hash ^= static_cast<std::uint32_t>(static_cast<unsigned char>(character));
    hash *= 0x01000193u;
  }
  return hash;
}

void writeString(std::string& out, const std::string& value) {
  out += '"';
  for (const char character : value) {
    if (character == '"' || character == '\\') out += '\\';
    if (character == '\n') {
      out += "\\n";
      continue;
    }
    out += character;
  }
  out += '"';
}

void writeValue(std::string& out, const SaveValue& value) {
  switch (value.type) {
    case SaveValue::Type::Null: out += "null"; break;
    case SaveValue::Type::Bool: out += value.boolean ? "true" : "false"; break;
    case SaveValue::Type::Number: {
      char buffer[64];
      std::snprintf(buffer, sizeof(buffer), "%.17g", value.number);
      out += buffer;
      break;
    }
    case SaveValue::Type::String: writeString(out, value.string); break;
    case SaveValue::Type::Array: {
      out += '[';
      for (std::size_t index = 0; index < value.array.size(); ++index) {
        if (index > 0) out += ',';
        writeValue(out, value.array[index]);
      }
      out += ']';
      break;
    }
    case SaveValue::Type::Object: {
      out += '{';
      bool first = true;
      for (const auto& [key, nested] : value.object) {
        if (!first) out += ',';
        first = false;
        writeString(out, key);
        out += ':';
        writeValue(out, nested);
      }
      out += '}';
      break;
    }
    default: out += "null"; break;
  }
}

class ValueParser {
 public:
  explicit ValueParser(const std::string& source) : source_(source) {}

  [[nodiscard]] bool parse(SaveValue& out) {
    skip();
    const bool success = readValue(out);
    skip();
    return success && cursor_ == source_.size();
  }

 private:
  void skip() {
    while (cursor_ < source_.size() && std::isspace(static_cast<unsigned char>(source_[cursor_])) != 0) ++cursor_;
  }

  [[nodiscard]] bool readValue(SaveValue& out) {
    if (cursor_ >= source_.size()) return false;
    const char character = source_[cursor_];
    if (character == '{') return readObject(out);
    if (character == '[') return readArray(out);
    if (character == '"') {
      out.type = SaveValue::Type::String;
      return readString(out.string);
    }
    if (std::strncmp(source_.c_str() + cursor_, "true", 4) == 0) {
      cursor_ += 4;
      out.type = SaveValue::Type::Bool;
      out.boolean = true;
      return true;
    }
    if (std::strncmp(source_.c_str() + cursor_, "false", 5) == 0) {
      cursor_ += 5;
      out.type = SaveValue::Type::Bool;
      out.boolean = false;
      return true;
    }
    if (std::strncmp(source_.c_str() + cursor_, "null", 4) == 0) {
      cursor_ += 4;
      out.type = SaveValue::Type::Null;
      return true;
    }
    char* end = nullptr;
    const double number = std::strtod(source_.c_str() + cursor_, &end);
    if (end == source_.c_str() + cursor_) return false;
    cursor_ = static_cast<std::size_t>(end - source_.c_str());
    out.type = SaveValue::Type::Number;
    out.number = number;
    return true;
  }

  [[nodiscard]] bool readString(std::string& out) {
    if (cursor_ >= source_.size() || source_[cursor_] != '"') return false;
    ++cursor_;
    out.clear();
    while (cursor_ < source_.size()) {
      const char character = source_[cursor_++];
      if (character == '"') return true;
      if (character != '\\') {
        out += character;
        continue;
      }
      if (cursor_ >= source_.size()) return false;
      const char escaped = source_[cursor_++];
      out += escaped == 'n' ? '\n' : escaped;
    }
    return false;
  }

  [[nodiscard]] bool readObject(SaveValue& out) {
    if (cursor_ >= source_.size() || source_[cursor_] != '{') return false;
    ++cursor_;
    out.type = SaveValue::Type::Object;
    out.object.clear();
    skip();
    if (cursor_ < source_.size() && source_[cursor_] == '}') {
      ++cursor_;
      return true;
    }
    while (cursor_ < source_.size()) {
      skip();
      std::string key;
      if (!readString(key)) return false;
      skip();
      if (cursor_ >= source_.size() || source_[cursor_] != ':') return false;
      ++cursor_;
      skip();
      SaveValue nested;
      if (!readValue(nested)) return false;
      out.object[key] = std::move(nested);
      skip();
      if (cursor_ >= source_.size()) return false;
      if (source_[cursor_] == ',') {
        ++cursor_;
        continue;
      }
      if (source_[cursor_] == '}') {
        ++cursor_;
        return true;
      }
      return false;
    }
    return false;
  }

  [[nodiscard]] bool readArray(SaveValue& out) {
    if (cursor_ >= source_.size() || source_[cursor_] != '[') return false;
    ++cursor_;
    out.type = SaveValue::Type::Array;
    out.array.clear();
    skip();
    if (cursor_ < source_.size() && source_[cursor_] == ']') {
      ++cursor_;
      return true;
    }
    while (cursor_ < source_.size()) {
      skip();
      SaveValue nested;
      if (!readValue(nested)) return false;
      out.array.push_back(std::move(nested));
      skip();
      if (cursor_ >= source_.size()) return false;
      if (source_[cursor_] == ',') {
        ++cursor_;
        continue;
      }
      if (source_[cursor_] == ']') {
        ++cursor_;
        return true;
      }
      return false;
    }
    return false;
  }

  const std::string& source_;
  std::size_t cursor_ = 0;
};

}

SaveValue SaveValue::makeBool(bool value) {
  SaveValue out;
  out.type = Type::Bool;
  out.boolean = value;
  return out;
}

SaveValue SaveValue::makeNumber(double value) {
  SaveValue out;
  out.type = Type::Number;
  out.number = value;
  return out;
}

SaveValue SaveValue::makeString(std::string value) {
  SaveValue out;
  out.type = Type::String;
  out.string = std::move(value);
  return out;
}

SaveValue SaveValue::makeArray() {
  SaveValue out;
  out.type = Type::Array;
  return out;
}

SaveValue SaveValue::makeObject() {
  SaveValue out;
  out.type = Type::Object;
  return out;
}

SaveValue& SaveValue::operator[](const std::string& key) {
  if (type != Type::Object) type = Type::Object;
  return object[key];
}

const SaveValue& SaveValue::operator[](const std::string& key) const {
  static const SaveValue empty;
  const auto iterator = object.find(key);
  return iterator == object.end() ? empty : iterator->second;
}

bool SaveValue::has(const std::string& key) const { return object.find(key) != object.end(); }

double SaveValue::asNumber(double fallback) const noexcept { return type == Type::Number ? number : fallback; }

bool SaveValue::asBool(bool fallback) const noexcept { return type == Type::Bool ? boolean : fallback; }

std::string SaveValue::asString(const std::string& fallback) const { return type == Type::String ? string : fallback; }

void SaveValue::push(SaveValue value) {
  if (type != Type::Array) type = Type::Array;
  array.push_back(std::move(value));
}

void SaveGame::setVector(const std::string& key, const Vec2& value) {
  SaveValue array = SaveValue::makeArray();
  array.push(SaveValue::makeNumber(value.x));
  array.push(SaveValue::makeNumber(value.y));
  root[key] = std::move(array);
}

void SaveGame::setTransform(const std::string& key, const Transform& value) {
  SaveValue object = SaveValue::makeObject();
  object["x"] = SaveValue::makeNumber(value.position.x);
  object["y"] = SaveValue::makeNumber(value.position.y);
  object["rotation"] = SaveValue::makeNumber(value.rotation);
  object["scaleX"] = SaveValue::makeNumber(value.scale.x);
  object["scaleY"] = SaveValue::makeNumber(value.scale.y);
  root[key] = std::move(object);
}

Vec2 SaveGame::vector(const std::string& key, const Vec2& fallback) const {
  const SaveValue& value = root[key];
  if (!value.isArray() || value.array.size() < 2) return fallback;
  return Vec2{static_cast<Scalar>(value.array[0].asNumber(fallback.x)), static_cast<Scalar>(value.array[1].asNumber(fallback.y))};
}

Transform SaveGame::transform(const std::string& key, const Transform& fallback) const {
  const SaveValue& value = root[key];
  if (!value.isObject()) return fallback;
  Transform out = fallback;
  out.position = Vec2{static_cast<Scalar>(value["x"].asNumber(fallback.position.x)), static_cast<Scalar>(value["y"].asNumber(fallback.position.y))};
  out.rotation = static_cast<Scalar>(value["rotation"].asNumber(fallback.rotation));
  out.scale = Vec2{static_cast<Scalar>(value["scaleX"].asNumber(fallback.scale.x)), static_cast<Scalar>(value["scaleY"].asNumber(fallback.scale.y))};
  return out;
}

std::string SaveSystem::resolve(const std::string& slot) const {
  if (directory_.empty()) return slot;
  return directory_ + "/" + slot;
}

bool SaveSystem::save(const SaveGame& game, const std::string& path) const {
  const std::string output = writeFile(game);
  std::FILE* file = std::fopen(path.c_str(), "wb");
  if (file == nullptr) {
    lastError_ = "cannot open " + path;
    return false;
  }
  std::fwrite(output.data(), 1, output.size(), file);
  std::fclose(file);
  lastError_.clear();
  return true;
}

bool SaveSystem::load(SaveGame& game, const std::string& path) const {
  std::FILE* file = std::fopen(path.c_str(), "rb");
  if (file == nullptr) {
    lastError_ = "cannot open " + path;
    return false;
  }
  std::string content;
  char buffer[8192];
  std::size_t read = 0;
  while ((read = std::fread(buffer, 1, sizeof(buffer), file)) > 0) content.append(buffer, read);
  std::fclose(file);
  const auto firstBreak = content.find('\n');
  if (firstBreak == std::string::npos || content.substr(0, firstBreak) != "B2DSAVE") {
    lastError_ = "invalid save header";
    return false;
  }
  const auto versionEnd = content.find('\n', firstBreak + 1);
  const auto sceneEnd = content.find('\n', versionEnd + 1);
  const auto checksumEnd = content.find('\n', sceneEnd + 1);
  if (versionEnd == std::string::npos || sceneEnd == std::string::npos || checksumEnd == std::string::npos) {
    lastError_ = "truncated save";
    return false;
  }
  const std::string payload = content.substr(checksumEnd + 1);
  const std::uint32_t expected = static_cast<std::uint32_t>(std::strtoul(content.substr(sceneEnd + 1, checksumEnd - sceneEnd - 1).c_str(), nullptr, 10));
  if (expected != checksum(payload)) {
    lastError_ = "checksum mismatch";
    return false;
  }
  ValueParser parser(payload);
  SaveValue root;
  if (!parser.parse(root)) {
    lastError_ = "malformed payload";
    return false;
  }
  game.header.scene = content.substr(versionEnd + 1, sceneEnd - versionEnd - 1);
  game.header.version = static_cast<std::uint32_t>(std::atoi(content.substr(firstBreak + 1, versionEnd - firstBreak - 1).c_str()));
  game.header.checksum = expected;
  game.header.payloadSize = payload.size();
  game.root = std::move(root);
  lastError_.clear();
  return true;
}

bool SaveSystem::saveSlot(const SaveGame& game, const std::string& slot) const { return save(game, resolve(slot)); }

bool SaveSystem::loadSlot(SaveGame& game, const std::string& slot) const { return load(game, resolve(slot)); }

bool SaveSystem::exists(const std::string& slot) const {
  std::FILE* file = std::fopen(resolve(slot).c_str(), "rb");
  if (file == nullptr) return false;
  std::fclose(file);
  return true;
}

bool SaveSystem::removeSlot(const std::string& slot) const { return std::remove(resolve(slot).c_str()) == 0; }

std::vector<std::string> SaveSystem::slots() const {
  std::vector<std::string> out;
  std::error_code error;
  const std::filesystem::path root(directory_.empty() ? "." : directory_);
  if (!std::filesystem::exists(root, error)) return out;
  for (const auto& entry : std::filesystem::directory_iterator(root, error)) {
    if (!entry.is_regular_file()) continue;
    out.push_back(entry.path().filename().string());
  }
  std::sort(out.begin(), out.end());
  return out;
}

std::string SaveSystem::serialize(const SaveGame& game) {
  std::string payload;
  writeValue(payload, game.root);
  return payload;
}

std::string SaveSystem::writePayload(const SaveValue& value) {
  std::string payload;
  writeValue(payload, value);
  return payload;
}

bool SaveSystem::readPayload(const std::string& text, SaveValue& value) {
  ValueParser parser(text);
  SaveValue root;
  if (!parser.parse(root)) return false;
  value = std::move(root);
  return true;
}

std::uint32_t SaveSystem::hashPayload(const std::string& payload) { return checksum(payload); }

std::string SaveSystem::writeFile(const SaveGame& game) {
  std::string payload;
  writeValue(payload, game.root);
  std::string output = "B2DSAVE\n";
  output += std::to_string(game.header.version);
  output += "\n";
  output += game.header.scene;
  output += "\n";
  output += std::to_string(checksum(payload));
  output += "\n";
  output += payload;
  return output;
}

bool SaveSystem::readFile(const std::string& content, SaveGame& game) {
  const auto firstBreak = content.find('\n');
  if (firstBreak == std::string::npos || content.substr(0, firstBreak) != "B2DSAVE") return false;
  const auto versionEnd = content.find('\n', firstBreak + 1);
  const auto sceneEnd = content.find('\n', versionEnd + 1);
  const auto checksumEnd = content.find('\n', sceneEnd + 1);
  if (versionEnd == std::string::npos || sceneEnd == std::string::npos || checksumEnd == std::string::npos) return false;
  const std::string payload = content.substr(checksumEnd + 1);
  const std::uint32_t expected =
      static_cast<std::uint32_t>(std::strtoul(content.substr(sceneEnd + 1, checksumEnd - sceneEnd - 1).c_str(), nullptr, 10));
  if (expected != checksum(payload)) return false;
  ValueParser parser(payload);
  SaveValue root;
  if (!parser.parse(root)) return false;
  game.header.scene = content.substr(versionEnd + 1, sceneEnd - versionEnd - 1);
  game.header.version = static_cast<std::uint32_t>(std::atoi(content.substr(firstBreak + 1, versionEnd - firstBreak - 1).c_str()));
  game.header.checksum = expected;
  game.header.payloadSize = payload.size();
  game.root = std::move(root);
  return true;
}

bool SaveSystem::deserialize(SaveGame& game, const std::string& payload) {
  ValueParser parser(payload);
  SaveValue root;
  if (!parser.parse(root)) return false;
  game.root = std::move(root);
  return true;
}

}
