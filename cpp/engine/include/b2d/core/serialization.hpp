#pragma once

#include "b2d/core/save_system.hpp"
#include "b2d/math/transform.hpp"
#include "b2d/math/vec.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace b2d {

enum class DataFormat : std::uint8_t { Json = 0, Xml = 1, Binary = 2, Count = 3 };

[[nodiscard]] constexpr const char* dataFormatName(DataFormat format) noexcept {
  switch (format) {
    case DataFormat::Json: return "json";
    case DataFormat::Xml: return "xml";
    case DataFormat::Binary: return "binary";
    default: return "unknown";
  }
}

[[nodiscard]] DataFormat parseDataFormat(std::string_view text) noexcept;

class DataWriter {
 public:
  virtual ~DataWriter() = default;
  virtual void beginObject(const std::string& key) = 0;
  virtual void endObject() = 0;
  virtual void beginArray(const std::string& key) = 0;
  virtual void endArray() = 0;
  virtual void writeNull(const std::string& key) = 0;
  virtual void writeBool(const std::string& key, bool value) = 0;
  virtual void writeNumber(const std::string& key, double value) = 0;
  virtual void writeString(const std::string& key, const std::string& value) = 0;
};

class DataReader {
 public:
  virtual ~DataReader() = default;
};

class JsonWriter final : public DataWriter {
 public:
  void setIndent(int spaces) noexcept { indent_ = spaces < 0 ? 0 : spaces; }
  void beginObject(const std::string& key) override;
  void endObject() override;
  void beginArray(const std::string& key) override;
  void endArray() override;
  void writeNull(const std::string& key) override;
  void writeBool(const std::string& key, bool value) override;
  void writeNumber(const std::string& key, double value) override;
  void writeString(const std::string& key, const std::string& value) override;

  [[nodiscard]] const std::string& result() const noexcept { return out_; }

 private:
  void separator();
  void newline();
  void key(const std::string& name);

  std::string out_;
  std::vector<bool> first_;
  std::vector<bool> object_;
  int indent_ = 2;
};

class XmlWriter final : public DataWriter {
 public:
  XmlWriter();
  void setRoot(const std::string& name);
  void setIndent(int spaces) noexcept { indent_ = spaces < 0 ? 0 : spaces; }
  void beginObject(const std::string& key) override;
  void endObject() override;
  void beginArray(const std::string& key) override;
  void endArray() override;
  void writeNull(const std::string& key) override;
  void writeBool(const std::string& key, bool value) override;
  void writeNumber(const std::string& key, double value) override;
  void writeString(const std::string& key, const std::string& value) override;

  [[nodiscard]] const std::string& result() const noexcept { return out_; }

 private:
  struct Frame {
    std::string name;
    bool array = false;
    std::size_t index = 0;
  };

  void openTag(const std::string& name);
  void newline();
  void value(const std::string& name, const std::string& text);

  std::string out_;
  std::string root_ = "root";
  std::vector<Frame> stack_;
  int indent_ = 2;
  bool open_ = false;
};

class BinaryWriter final : public DataWriter {
 public:
  void beginObject(const std::string& key) override;
  void endObject() override;
  void beginArray(const std::string& key) override;
  void endArray() override;
  void writeNull(const std::string& key) override;
  void writeBool(const std::string& key, bool value) override;
  void writeNumber(const std::string& key, double value) override;
  void writeString(const std::string& key, const std::string& value) override;

  [[nodiscard]] const std::string& result() const noexcept { return out_; }

 private:
  void field(const std::string& key, std::uint8_t type);
  void u32(std::uint32_t value);

  std::string out_;
};

class JsonReader {
 public:
  [[nodiscard]] static bool parse(const std::string& text, SaveValue& out);
};

class XmlReader {
 public:
  [[nodiscard]] static bool parse(const std::string& text, SaveValue& out);
};

class BinaryReader {
 public:
  [[nodiscard]] static bool parse(const std::string& text, SaveValue& out);
};

[[nodiscard]] std::string serializeValue(const SaveValue& value, DataFormat format, int indent = 2);
[[nodiscard]] bool deserializeValue(const std::string& text, SaveValue& value, DataFormat format);
[[nodiscard]] std::string serializeGame(const SaveGame& game, DataFormat format, int indent = 2);
[[nodiscard]] bool deserializeGame(const std::string& text, SaveGame& game, DataFormat format);

[[nodiscard]] std::string escapeJson(const std::string& value);
[[nodiscard]] std::string escapeXml(const std::string& value);
[[nodiscard]] std::string unescapeXml(const std::string& value);

class DataSerializer {
 public:
  virtual ~DataSerializer() = default;
  [[nodiscard]] virtual const char* typeName() const noexcept = 0;
  virtual void save(DataWriter& writer) const = 0;
  virtual bool load(const SaveValue& value) = 0;
};

}
