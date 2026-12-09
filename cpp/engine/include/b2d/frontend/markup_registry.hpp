#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class MarkupCategory : std::uint8_t {
  Unknown = 0,
  Semantic,
  Layout,
  Text,
  Widget,
  Control,
  Data,
  Style,
  Custom
};

struct MarkupTagDefinition {
  std::string name;
  MarkupCategory category = MarkupCategory::Custom;
  bool voidTag = false;
  bool rawText = false;
  bool replacesContent = false;
  std::vector<std::string> aliases;
};

class MarkupRegistry {
 public:
  MarkupRegistry();

  [[nodiscard]] bool define(MarkupTagDefinition definition);
  [[nodiscard]] bool undefine(const std::string& name);
  [[nodiscard]] bool has(const std::string& name) const;
  [[nodiscard]] const MarkupTagDefinition* find(const std::string& name) const;
  [[nodiscard]] MarkupCategory category(const std::string& name) const;

  [[nodiscard]] const std::vector<MarkupTagDefinition>& definitions() const noexcept { return definitions_; }
  [[nodiscard]] std::size_t customCount() const noexcept { return customCount_; }

  void setLowercaseTags(bool value) noexcept { lowercaseTags_ = value; }
  [[nodiscard]] bool lowercaseTags() const noexcept { return lowercaseTags_; }

  [[nodiscard]] std::vector<std::string> voidTags() const;
  [[nodiscard]] std::vector<std::string> rawTextTags() const;
  [[nodiscard]] std::vector<std::string> selfClosingTags() const;

  [[nodiscard]] static MarkupRegistry withBuiltins();

 private:
  void addBuiltin(MarkupTagDefinition definition);
  [[nodiscard]] std::string normalize(const std::string& name) const;

  std::vector<MarkupTagDefinition> definitions_;
  std::unordered_map<std::string, std::size_t> index_;
  std::size_t customCount_ = 0;
  bool lowercaseTags_ = true;
};

}
