#include "b2d/core/serialization.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <utility>

namespace b2d {

namespace {

constexpr std::uint8_t tagNull = 0u;
constexpr std::uint8_t tagBool = 1u;
constexpr std::uint8_t tagNumber = 2u;
constexpr std::uint8_t tagString = 3u;
constexpr std::uint8_t tagArray = 4u;
constexpr std::uint8_t tagObject = 5u;

void appendNumber(std::string& out, double value) {
  if (std::isfinite(value)) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.17g", value);
    out += buffer;
    return;
  }
  out += "0";
}

void writeUtf8(std::string& out, std::uint32_t code) {
  if (code < 0x80u) {
    out += static_cast<char>(code);
    return;
  }
  if (code < 0x800u) {
    out += static_cast<char>(0xC0u | (code >> 6u));
    out += static_cast<char>(0x80u | (code & 0x3Fu));
    return;
  }
  if (code < 0x10000u) {
    out += static_cast<char>(0xE0u | (code >> 12u));
    out += static_cast<char>(0x80u | ((code >> 6u) & 0x3Fu));
    out += static_cast<char>(0x80u | (code & 0x3Fu));
    return;
  }
  out += static_cast<char>(0xF0u | (code >> 18u));
  out += static_cast<char>(0x80u | ((code >> 12u) & 0x3Fu));
  out += static_cast<char>(0x80u | ((code >> 6u) & 0x3Fu));
  out += static_cast<char>(0x80u | (code & 0x3Fu));
}

[[nodiscard]] std::string pad(int depth, int indent) {
  if (indent <= 0 || depth <= 0) return {};
  return std::string(static_cast<std::size_t>(depth) * static_cast<std::size_t>(indent), ' ');
}

[[nodiscard]] bool xmlNameChar(char character) {
  const bool alpha = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
  const bool digit = character >= '0' && character <= '9';
  return alpha || digit || character == '_' || character == '-' || character == '.' || character == ':';
}

[[nodiscard]] bool isSpace(char character) noexcept {
  return character == ' ' || character == '\t' || character == '\n' || character == '\r';
}

struct XmlNode {
  std::string name;
  std::string text;
  std::vector<XmlNode> children;
};

class XmlParser {
 public:
  explicit XmlParser(const std::string& source) : source_(source) {}

  [[nodiscard]] bool parse(XmlNode& root) {
    skipProlog();
    if (!readNode(root)) return false;
    skipSpace();
    return true;
  }

 private:
  void skipSpace() {
    while (cursor_ < source_.size() && isSpace(source_[cursor_])) ++cursor_;
  }

  void skipProlog() {
    skipSpace();
    while (cursor_ < source_.size() && source_[cursor_] == '<') {
      if (source_.compare(cursor_, 4, "<!--") == 0) {
        const std::size_t end = source_.find("-->", cursor_);
        cursor_ = end == std::string::npos ? source_.size() : end + 3;
        skipSpace();
        continue;
      }
      if (source_.compare(cursor_, 2, "<?") == 0) {
        const std::size_t end = source_.find("?>", cursor_);
        cursor_ = end == std::string::npos ? source_.size() : end + 2;
        skipSpace();
        continue;
      }
      if (source_.compare(cursor_, 2, "<!") == 0) {
        const std::size_t end = source_.find('>', cursor_);
        cursor_ = end == std::string::npos ? source_.size() : end + 1;
        skipSpace();
        continue;
      }
      return;
    }
  }

  [[nodiscard]] std::string readName() {
    std::string name;
    while (cursor_ < source_.size() && xmlNameChar(source_[cursor_])) name += source_[cursor_++];
    return name;
  }

  [[nodiscard]] bool readNode(XmlNode& node) {
    skipSpace();
    if (cursor_ >= source_.size() || source_[cursor_] != '<') return false;
    ++cursor_;
    node.name = readName();
    if (node.name.empty()) return false;
    bool selfClosing = false;
    while (cursor_ < source_.size()) {
      if (source_[cursor_] == '/') {
        selfClosing = true;
        ++cursor_;
        continue;
      }
      if (source_[cursor_] == '>') {
        ++cursor_;
        break;
      }
      ++cursor_;
    }
    if (selfClosing) return true;
    std::string text;
    while (cursor_ < source_.size()) {
      if (source_[cursor_] == '<') {
        if (source_.compare(cursor_, 2, "</") == 0) {
          cursor_ += 2;
          const std::string closing = readName();
          const std::size_t end = source_.find('>', cursor_);
          cursor_ = end == std::string::npos ? source_.size() : end + 1;
          node.text = trim(text);
          return closing == node.name;
        }
        if (source_.compare(cursor_, 4, "<!--") == 0) {
          const std::size_t end = source_.find("-->", cursor_);
          cursor_ = end == std::string::npos ? source_.size() : end + 3;
          continue;
        }
        XmlNode child;
        if (!readNode(child)) return false;
        node.children.push_back(std::move(child));
        continue;
      }
      text += source_[cursor_++];
    }
    return false;
  }

  [[nodiscard]] static std::string trim(const std::string& value) {
    std::size_t begin = 0;
    std::size_t end = value.size();
    while (begin < end && isSpace(value[begin])) ++begin;
    while (end > begin && isSpace(value[end - 1])) --end;
    return value.substr(begin, end - begin);
  }

  const std::string& source_;
  std::size_t cursor_ = 0;
};

void xmlToValue(const XmlNode& node, SaveValue& out) {
  if (!node.children.empty()) {
    bool list = true;
    for (const auto& child : node.children) {
      if (child.name != node.children.front().name) {
        list = false;
        break;
      }
    }
    if (list) {
      out.type = SaveValue::Type::Array;
      out.array.clear();
      for (const auto& child : node.children) {
        SaveValue nested;
        xmlToValue(child, nested);
        out.array.push_back(std::move(nested));
      }
      return;
    }
    out.type = SaveValue::Type::Object;
    out.object.clear();
    for (const auto& child : node.children) {
      SaveValue nested;
      xmlToValue(child, nested);
      out.object[child.name] = std::move(nested);
    }
    return;
  }
  const std::string text = unescapeXml(node.text);
  if (text.empty()) {
    out.type = SaveValue::Type::Null;
    return;
  }
  if (text == "true" || text == "false") {
    out.type = SaveValue::Type::Bool;
    out.boolean = text == "true";
    return;
  }
  char* end = nullptr;
  const double number = std::strtod(text.c_str(), &end);
  if (end != nullptr && *end == '\0') {
    out.type = SaveValue::Type::Number;
    out.number = number;
    return;
  }
  out.type = SaveValue::Type::String;
  out.string = text;
}

void writeJson(std::string& out, const SaveValue& value, int depth, int indent) {
  switch (value.type) {
    case SaveValue::Type::Null: out += "null"; break;
    case SaveValue::Type::Bool: out += value.boolean ? "true" : "false"; break;
    case SaveValue::Type::Number: appendNumber(out, value.number); break;
    case SaveValue::Type::String: out += escapeJson(value.string); break;
    case SaveValue::Type::Array: {
      if (value.array.empty()) {
        out += "[]";
        break;
      }
      out += '[';
      for (std::size_t index = 0; index < value.array.size(); ++index) {
        if (index > 0) out += ',';
        if (indent > 0) out += '\n' + pad(depth + 1, indent);
        writeJson(out, value.array[index], depth + 1, indent);
      }
      if (indent > 0) out += '\n' + pad(depth, indent);
      out += ']';
      break;
    }
    case SaveValue::Type::Object: {
      if (value.object.empty()) {
        out += "{}";
        break;
      }
      std::vector<std::string> keys;
      keys.reserve(value.object.size());
      for (const auto& entry : value.object) keys.push_back(entry.first);
      std::sort(keys.begin(), keys.end());
      out += '{';
      for (std::size_t index = 0; index < keys.size(); ++index) {
        if (index > 0) out += ',';
        if (indent > 0) out += '\n' + pad(depth + 1, indent);
        out += escapeJson(keys[index]);
        out += indent > 0 ? ": " : ":";
        writeJson(out, value.object.at(keys[index]), depth + 1, indent);
      }
      if (indent > 0) out += '\n' + pad(depth, indent);
      out += '}';
      break;
    }
    default: out += "null"; break;
  }
}

[[nodiscard]] std::string xmlScalarText(const SaveValue& value) {
  switch (value.type) {
    case SaveValue::Type::Bool: return value.boolean ? "true" : "false";
    case SaveValue::Type::Number: {
      std::string text;
      appendNumber(text, value.number);
      return text;
    }
    case SaveValue::Type::String: return escapeXml(value.string);
    default: return {};
  }
}

void writeXmlBody(std::string& out, const SaveValue& value, const std::string& name, int depth, int indent) {
  const std::string tag = name.empty() ? "item" : name;
  switch (value.type) {
    case SaveValue::Type::Null:
      out += pad(depth, indent) + "<" + tag + "/>";
      break;
    case SaveValue::Type::Array: {
      out += pad(depth, indent) + "<" + tag + ">";
      for (const auto& nested : value.array) writeXmlBody(out, nested, "item", depth + 1, indent);
      out += pad(depth, indent) + "</" + tag + ">";
      break;
    }
    case SaveValue::Type::Object: {
      std::vector<std::string> keys;
      keys.reserve(value.object.size());
      for (const auto& entry : value.object) keys.push_back(entry.first);
      std::sort(keys.begin(), keys.end());
      if (keys.empty()) {
        out += pad(depth, indent) + "<" + tag + "/>";
        break;
      }
      out += pad(depth, indent) + "<" + tag + ">";
      for (const auto& key : keys) writeXmlBody(out, value.object.at(key), key, depth + 1, indent);
      out += pad(depth, indent) + "</" + tag + ">";
      break;
    }
    default: {
      const std::string text = xmlScalarText(value);
      out += pad(depth, indent) + "<" + tag + ">" + text + "</" + tag + ">";
      break;
    }
  }
  if (indent > 0) out += '\n';
}

}

DataFormat parseDataFormat(std::string_view text) noexcept {
  if (text == "xml") return DataFormat::Xml;
  if (text == "binary" || text == "bin") return DataFormat::Binary;
  return DataFormat::Json;
}

std::string escapeJson(const std::string& value) {
  std::string out;
  out.reserve(value.size() + 2);
  out += '"';
  for (const char character : value) {
    switch (character) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      case '\b': out += "\\b"; break;
      case '\f': out += "\\f"; break;
      default:
        if (static_cast<unsigned char>(character) < 0x20u) {
          char buffer[8];
          std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(character)));
          out += buffer;
        } else {
          out += character;
        }
        break;
    }
  }
  out += '"';
  return out;
}

std::string escapeXml(const std::string& value) {
  std::string out;
  out.reserve(value.size());
  for (const char character : value) {
    switch (character) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&apos;"; break;
      default: out += character; break;
    }
  }
  return out;
}

std::string unescapeXml(const std::string& value) {
  std::string out;
  out.reserve(value.size());
  std::size_t index = 0;
  while (index < value.size()) {
    if (value[index] != '&') {
      out += value[index++];
      continue;
    }
    const std::size_t end = value.find(';', index);
    if (end == std::string::npos) {
      out += value[index++];
      continue;
    }
    const std::string entity = value.substr(index + 1, end - index - 1);
    if (entity == "amp") {
      out += '&';
    } else if (entity == "lt") {
      out += '<';
    } else if (entity == "gt") {
      out += '>';
    } else if (entity == "quot") {
      out += '"';
    } else if (entity == "apos") {
      out += '\'';
    } else if (entity.size() > 1 && entity[0] == '#') {
      const bool hex = entity[1] == 'x' || entity[1] == 'X';
      const std::string digits = hex ? entity.substr(2) : entity.substr(1);
      const std::uint32_t code = static_cast<std::uint32_t>(std::strtoul(digits.c_str(), nullptr, hex ? 16 : 10));
      writeUtf8(out, code);
    } else {
      out += value.substr(index, end - index + 1);
    }
    index = end + 1;
  }
  return out;
}

void JsonWriter::separator() {
  if (first_.empty()) return;
  if (!first_.back()) out_ += ',';
  first_.back() = false;
  if (indent_ > 0) out_ += '\n';
}

void JsonWriter::newline() {
  if (indent_ > 0) out_ += '\n';
}

void JsonWriter::key(const std::string& name) {
  if (name.empty()) return;
  out_ += escapeJson(name);
  out_ += indent_ > 0 ? ": " : ":";
}

void JsonWriter::beginObject(const std::string& keyName) {
  separator();
  key(keyName);
  out_ += '{';
  first_.push_back(true);
  object_.push_back(true);
}

void JsonWriter::endObject() {
  const bool empty = first_.empty() ? true : first_.back();
  if (!first_.empty()) first_.pop_back();
  if (!object_.empty()) object_.pop_back();
  if (!empty) newline();
  if (!empty && indent_ > 0) out_ += pad(static_cast<int>(first_.size()), indent_);
  out_ += '}';
}

void JsonWriter::beginArray(const std::string& keyName) {
  separator();
  key(keyName);
  out_ += '[';
  first_.push_back(true);
  object_.push_back(false);
}

void JsonWriter::endArray() {
  const bool empty = first_.empty() ? true : first_.back();
  if (!first_.empty()) first_.pop_back();
  if (!object_.empty()) object_.pop_back();
  if (!empty) newline();
  if (!empty && indent_ > 0) out_ += pad(static_cast<int>(first_.size()), indent_);
  out_ += ']';
}

void JsonWriter::writeNull(const std::string& keyName) {
  separator();
  key(keyName);
  out_ += "null";
}

void JsonWriter::writeBool(const std::string& keyName, bool value) {
  separator();
  key(keyName);
  out_ += value ? "true" : "false";
}

void JsonWriter::writeNumber(const std::string& keyName, double value) {
  separator();
  key(keyName);
  appendNumber(out_, value);
}

void JsonWriter::writeString(const std::string& keyName, const std::string& value) {
  separator();
  key(keyName);
  out_ += escapeJson(value);
}

XmlWriter::XmlWriter() { out_ = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"; }

void XmlWriter::setRoot(const std::string& name) {
  if (!name.empty()) root_ = name;
}

void XmlWriter::newline() {
  if (indent_ > 0) out_ += '\n';
}

void XmlWriter::openTag(const std::string& name) {
  out_ += pad(static_cast<int>(stack_.size()) + 1, indent_) + "<" + name + ">";
  newline();
}

void XmlWriter::beginObject(const std::string& keyName) {
  if (stack_.empty()) {
    out_ += "<" + root_ + ">";
    newline();
    stack_.push_back(Frame{root_, false, 0});
    return;
  }
  const std::string name = keyName.empty() ? "item" : keyName;
  openTag(name);
  stack_.push_back(Frame{name, false, 0});
}

void XmlWriter::endObject() {
  if (stack_.empty()) return;
  const Frame frame = stack_.back();
  stack_.pop_back();
  out_ += pad(static_cast<int>(stack_.size()) + 1, indent_) + "</" + frame.name + ">";
  newline();
  if (stack_.empty()) open_ = true;
}

void XmlWriter::beginArray(const std::string& keyName) {
  if (stack_.empty()) {
    out_ += "<" + root_ + ">";
    newline();
    stack_.push_back(Frame{root_, false, 0});
    return;
  }
  const std::string name = keyName.empty() ? "items" : keyName;
  openTag(name);
  stack_.push_back(Frame{name, true, 0});
}

void XmlWriter::endArray() { endObject(); }

void XmlWriter::value(const std::string& name, const std::string& text) {
  const std::string tag = name.empty() ? "item" : name;
  out_ += pad(static_cast<int>(stack_.size()) + 1, indent_) + "<" + tag + ">" + text + "</" + tag + ">";
  newline();
  open_ = true;
}

void XmlWriter::writeNull(const std::string& keyName) {
  out_ += pad(static_cast<int>(stack_.size()) + 1, indent_) + "<" + (keyName.empty() ? "item" : keyName) + "/>";
  newline();
}

void XmlWriter::writeBool(const std::string& keyName, bool flag) { value(keyName, flag ? "true" : "false"); }

void XmlWriter::writeNumber(const std::string& keyName, double number) {
  std::string text;
  appendNumber(text, number);
  value(keyName, text);
}

void XmlWriter::writeString(const std::string& keyName, const std::string& text) { value(keyName, escapeXml(text)); }

void BinaryWriter::u32(std::uint32_t value) {
  out_ += static_cast<char>(value & 0xFFu);
  out_ += static_cast<char>((value >> 8u) & 0xFFu);
  out_ += static_cast<char>((value >> 16u) & 0xFFu);
  out_ += static_cast<char>((value >> 24u) & 0xFFu);
}

void BinaryWriter::field(const std::string& keyName, std::uint8_t type) {
  u32(static_cast<std::uint32_t>(keyName.size()));
  out_ += keyName;
  out_ += static_cast<char>(type);
}

void BinaryWriter::beginObject(const std::string& keyName) { field(keyName, tagObject); }

void BinaryWriter::endObject() { out_ += static_cast<char>(0xFFu); }

void BinaryWriter::beginArray(const std::string& keyName) { field(keyName, tagArray); }

void BinaryWriter::endArray() { out_ += static_cast<char>(0xFFu); }

void BinaryWriter::writeNull(const std::string& keyName) { field(keyName, tagNull); }

void BinaryWriter::writeBool(const std::string& keyName, bool value) {
  field(keyName, tagBool);
  out_ += static_cast<char>(value ? 1u : 0u);
}

void BinaryWriter::writeNumber(const std::string& keyName, double value) {
  field(keyName, tagNumber);
  std::uint64_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  for (int index = 0; index < 8; ++index) out_ += static_cast<char>((bits >> (index * 8)) & 0xFFu);
}

void BinaryWriter::writeString(const std::string& keyName, const std::string& value) {
  field(keyName, tagString);
  u32(static_cast<std::uint32_t>(value.size()));
  out_ += value;
}

bool JsonReader::parse(const std::string& text, SaveValue& out) {
  SaveGame game;
  if (!SaveSystem::deserialize(game, text)) return false;
  out = std::move(game.root);
  return true;
}

bool XmlReader::parse(const std::string& text, SaveValue& out) {
  XmlParser parser(text);
  XmlNode root;
  if (!parser.parse(root)) return false;
  if (root.children.size() == 1) {
    xmlToValue(root.children.front(), out);
    return true;
  }
  xmlToValue(root, out);
  return true;
}

bool BinaryReader::parse(const std::string& text, SaveValue& out) {
  struct Cursor {
    const std::string& text;
    std::size_t position = 0;

    [[nodiscard]] bool u32(std::uint32_t& value) {
      if (position + 4u > text.size()) return false;
      value = static_cast<std::uint32_t>(static_cast<unsigned char>(text[position])) |
              (static_cast<std::uint32_t>(static_cast<unsigned char>(text[position + 1u])) << 8u) |
              (static_cast<std::uint32_t>(static_cast<unsigned char>(text[position + 2u])) << 16u) |
              (static_cast<std::uint32_t>(static_cast<unsigned char>(text[position + 3u])) << 24u);
      position += 4u;
      return true;
    }

    [[nodiscard]] bool byte(std::uint8_t& value) {
      if (position >= text.size()) return false;
      value = static_cast<std::uint8_t>(static_cast<unsigned char>(text[position++]));
      return true;
    }
  };

  Cursor cursor{text};
  const std::function<bool(std::string&, SaveValue&)> readNode = [&](std::string& name, SaveValue& value) {
    std::uint32_t nameSize = 0;
    if (!cursor.u32(nameSize)) return false;
    if (cursor.position + nameSize > text.size()) return false;
    name = text.substr(cursor.position, nameSize);
    cursor.position += nameSize;
    std::uint8_t type = 0;
    if (!cursor.byte(type)) return false;
    switch (type) {
      case tagNull:
        value.type = SaveValue::Type::Null;
        return true;
      case tagBool: {
        std::uint8_t raw = 0;
        if (!cursor.byte(raw)) return false;
        value.type = SaveValue::Type::Bool;
        value.boolean = raw != 0;
        return true;
      }
      case tagNumber: {
        if (cursor.position + 8u > text.size()) return false;
        std::uint64_t bits = 0;
        for (int index = 0; index < 8; ++index) {
          bits |= static_cast<std::uint64_t>(static_cast<unsigned char>(text[cursor.position + static_cast<std::size_t>(index)])) << (index * 8);
        }
        cursor.position += 8u;
        std::memcpy(&value.number, &bits, sizeof(bits));
        value.type = SaveValue::Type::Number;
        return true;
      }
      case tagString: {
        std::uint32_t length = 0;
        if (!cursor.u32(length)) return false;
        if (cursor.position + length > text.size()) return false;
        value.type = SaveValue::Type::String;
        value.string = text.substr(cursor.position, length);
        cursor.position += length;
        return true;
      }
      case tagArray: {
        value.type = SaveValue::Type::Array;
        value.array.clear();
        while (cursor.position < text.size() && static_cast<unsigned char>(text[cursor.position]) != 0xFFu) {
          std::string ignored;
          SaveValue nested;
          if (!readNode(ignored, nested)) return false;
          value.array.push_back(std::move(nested));
        }
        if (cursor.position >= text.size()) return false;
        ++cursor.position;
        return true;
      }
      case tagObject: {
        value.type = SaveValue::Type::Object;
        value.object.clear();
        while (cursor.position < text.size() && static_cast<unsigned char>(text[cursor.position]) != 0xFFu) {
          std::string key;
          SaveValue nested;
          if (!readNode(key, nested)) return false;
          value.object[key] = std::move(nested);
        }
        if (cursor.position >= text.size()) return false;
        ++cursor.position;
        return true;
      }
      default: return false;
    }
  };

  SaveValue root;
  root.type = SaveValue::Type::Object;
  while (cursor.position < text.size() && static_cast<unsigned char>(text[cursor.position]) != 0xFFu) {
    std::string key;
    SaveValue nested;
    if (!readNode(key, nested)) return false;
    root.object[key] = std::move(nested);
  }
  out = std::move(root);
  return true;
}

std::string serializeValue(const SaveValue& value, DataFormat format, int indent) {
  std::string out;
  switch (format) {
    case DataFormat::Json: writeJson(out, value, 0, indent); break;
    case DataFormat::Xml:
      out = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
      writeXmlBody(out, value, "root", 0, indent);
      break;
    case DataFormat::Binary: {
      BinaryWriter writer;
      const std::function<void(const SaveValue&, const std::string&)> write = [&writer, &write](const SaveValue& node,
                                                                                                const std::string& name) {
        switch (node.type) {
          case SaveValue::Type::Null: writer.writeNull(name); break;
          case SaveValue::Type::Bool: writer.writeBool(name, node.boolean); break;
          case SaveValue::Type::Number: writer.writeNumber(name, node.number); break;
          case SaveValue::Type::String: writer.writeString(name, node.string); break;
          case SaveValue::Type::Array:
            writer.beginArray(name);
            for (const auto& nested : node.array) write(nested, std::string{});
            writer.endArray();
            break;
          case SaveValue::Type::Object: {
            writer.beginObject(name);
            std::vector<std::string> keys;
            keys.reserve(node.object.size());
            for (const auto& entry : node.object) keys.push_back(entry.first);
            std::sort(keys.begin(), keys.end());
            for (const auto& key : keys) write(node.object.at(key), key);
            writer.endObject();
            break;
          }
          default: writer.writeNull(name); break;
        }
      };
      if (value.type == SaveValue::Type::Object) {
        std::vector<std::string> keys;
        keys.reserve(value.object.size());
        for (const auto& entry : value.object) keys.push_back(entry.first);
        std::sort(keys.begin(), keys.end());
        for (const auto& key : keys) write(value.object.at(key), key);
      } else {
        write(value, "value");
      }
      out = writer.result();
      break;
    }
    default: break;
  }
  return out;
}

bool deserializeValue(const std::string& text, SaveValue& value, DataFormat format) {
  switch (format) {
    case DataFormat::Json: return JsonReader::parse(text, value);
    case DataFormat::Xml: return XmlReader::parse(text, value);
    case DataFormat::Binary: return BinaryReader::parse(text, value);
    default: return false;
  }
}

std::string serializeGame(const SaveGame& game, DataFormat format, int indent) { return serializeValue(game.root, format, indent); }

bool deserializeGame(const std::string& text, SaveGame& game, DataFormat format) {
  SaveValue root;
  if (!deserializeValue(text, root, format)) return false;
  game.root = std::move(root);
  return true;
}

}
