#pragma once

#include "b2d/math/scalar.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace b2d {

enum class NodeType : std::uint8_t { Element = 0, Text = 1, Comment = 2 };

struct Attribute {
  std::string name;
  std::string value;
};

class Node {
 public:
  Node() = default;
  explicit Node(NodeType type) : type_(type) {}

  [[nodiscard]] NodeType type() const noexcept { return type_; }
  [[nodiscard]] bool isElement() const noexcept { return type_ == NodeType::Element; }
  [[nodiscard]] bool isText() const noexcept { return type_ == NodeType::Text; }
  [[nodiscard]] bool isComment() const noexcept { return type_ == NodeType::Comment; }

  [[nodiscard]] const std::string& tag() const noexcept { return tag_; }
  [[nodiscard]] const std::string& id() const noexcept { return id_; }
  [[nodiscard]] const std::vector<std::string>& classes() const noexcept { return classes_; }
  [[nodiscard]] const std::string& text() const noexcept { return text_; }
  [[nodiscard]] const std::vector<Attribute>& attributes() const noexcept { return attributes_; }
  [[nodiscard]] const std::vector<Node*>& children() const noexcept { return children_; }
  [[nodiscard]] Node* parent() const noexcept { return parent_; }
  [[nodiscard]] std::size_t line() const noexcept { return line_; }
  [[nodiscard]] std::size_t column() const noexcept { return column_; }

  void setTag(std::string value) { tag_ = std::move(value); }
  void setId(std::string value) { id_ = std::move(value); }
  void setText(std::string value) { text_ = std::move(value); }
  void setParent(Node* value) noexcept { parent_ = value; }
  void setPosition(std::size_t line, std::size_t column) noexcept {
    line_ = line;
    column_ = column;
  }
  void addClass(std::string value);
  void removeClass(const std::string& value);
  void addAttribute(std::string name, std::string value);
  void addChild(Node* child);

  [[nodiscard]] bool hasClass(const std::string& name) const noexcept;
  [[nodiscard]] bool hasAttribute(const std::string& name) const noexcept;
  [[nodiscard]] const std::string& attribute(const std::string& name) const noexcept;
  [[nodiscard]] std::string attributeOr(const std::string& name, std::string fallback) const;
  [[nodiscard]] Scalar numberAttribute(const std::string& name, Scalar fallback) const noexcept;
  [[nodiscard]] bool boolAttribute(const std::string& name, bool fallback) const noexcept;

  [[nodiscard]] Node* firstChild() const noexcept;
  [[nodiscard]] Node* nextSibling() const noexcept;
  [[nodiscard]] Node* previousSibling() const noexcept;
  [[nodiscard]] std::size_t childCount() const noexcept { return children_.size(); }
  [[nodiscard]] std::size_t depth() const noexcept;

  [[nodiscard]] std::vector<Node*> descendants() const;
  [[nodiscard]] std::vector<Node*> descendants(const std::string& selector) const;
  [[nodiscard]] Node* query(const std::string& selector) const;
  [[nodiscard]] std::vector<Node*> queryAll(const std::string& selector) const;

  [[nodiscard]] std::string innerText() const;
  [[nodiscard]] std::string selectorPath() const;

 private:
  NodeType type_ = NodeType::Element;
  std::string tag_;
  std::string id_;
  std::string text_;
  std::vector<std::string> classes_;
  std::vector<Attribute> attributes_;
  std::vector<Node*> children_;
  Node* parent_ = nullptr;
  std::size_t line_ = 0;
  std::size_t column_ = 0;
};

struct ParseDiagnostic {
  ParseDiagnostic() = default;
  ParseDiagnostic(std::string text, std::size_t lineNumber, std::size_t columnNumber, bool fatalError)
      : message(std::move(text)), line(lineNumber), column(columnNumber), fatal(fatalError) {}

  std::string message;
  std::size_t line = 0;
  std::size_t column = 0;
  bool fatal = false;
};

struct ParseResult {
  std::vector<Node*> roots;
  std::vector<ParseDiagnostic> diagnostics;
  std::size_t nodeCount = 0;

  [[nodiscard]] bool ok() const noexcept;
  [[nodiscard]] Node* first(const std::string& selector) const;
  [[nodiscard]] std::vector<Node*> all(const std::string& selector) const;
};

class Document {
 public:
  Document() = default;
  Document(const Document&) = delete;
  Document& operator=(const Document&) = delete;
  Document(Document&& other) noexcept;
  Document& operator=(Document&& other) noexcept;
  ~Document();

  [[nodiscard]] ParseResult parse(const std::string& source);
  [[nodiscard]] ParseResult parseFile(const std::string& path);
  void clear();

  [[nodiscard]] Node* root() const noexcept { return root_; }
  void setRoot(Node* node) noexcept { root_ = node; }
  [[nodiscard]] Node* query(const std::string& selector) const;
  [[nodiscard]] std::vector<Node*> queryAll(const std::string& selector) const;
  [[nodiscard]] const std::vector<ParseDiagnostic>& diagnostics() const noexcept { return diagnostics_; }
  [[nodiscard]] std::size_t nodeCount() const noexcept { return nodes_.size(); }
  [[nodiscard]] std::size_t memoryUsage() const noexcept;

 private:
  Node* createNode(NodeType type);
  void destroyAll();

  friend class MarkupParser;

  std::vector<Node*> nodes_;
  std::vector<ParseDiagnostic> diagnostics_;
  Node* root_ = nullptr;
};

}
