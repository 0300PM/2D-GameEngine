#pragma once

#include "b2d/frontend/node.hpp"

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

class MarkupParser {
 public:
  MarkupParser() = default;
  MarkupParser(const MarkupParser&) = delete;
  MarkupParser& operator=(const MarkupParser&) = delete;

  [[nodiscard]] ParseResult parse(Document& document, const std::string& source);

  void setLowercaseTags(bool value) noexcept { lowercaseTags_ = value; }
  [[nodiscard]] bool lowercaseTags() const noexcept { return lowercaseTags_; }
  void setCollapseWhitespace(bool value) noexcept { collapseWhitespace_ = value; }
  [[nodiscard]] bool collapseWhitespace() const noexcept { return collapseWhitespace_; }
  void setSelfClosingTags(std::vector<std::string> tags);
  void setCaseSensitiveAttributes(bool value) noexcept { caseSensitiveAttributes_ = value; }

  [[nodiscard]] static bool isVoidTag(const std::string& tag) noexcept;

 private:
  enum class Mode : std::uint8_t { Data = 0, Tag = 1, EndTag = 2, Attribute = 3, AttributeValue = 4, Comment = 5, RawText = 6 };

  void flushText();
  void commitNode(Node* node);
  void openTag(const std::string& name, bool selfClosing);
  void closeTag(const std::string& name);
  void addDiagnostic(std::string message, bool fatal);
  void readAttributes(Node* node, bool& selfClosing);
  void readTagName(std::string& out);
  void skipWhitespace();

  [[nodiscard]] char peek(std::size_t ahead = 0) const noexcept;
  [[nodiscard]] bool atEnd() const noexcept { return source_ == nullptr || cursor_ >= source_->size(); }
  char advance();

  const std::string* source_ = nullptr;
  Document* document_ = nullptr;
  std::size_t cursor_ = 0;
  std::size_t line_ = 1;
  std::size_t column_ = 1;
  std::vector<Node*> stack_;
  std::string textBuffer_;
  std::string rawTag_;
  bool lowercaseTags_ = true;
  bool collapseWhitespace_ = true;
  bool caseSensitiveAttributes_ = false;
  std::vector<std::string> selfClosing_;
  ParseResult* result_ = nullptr;
};

}
