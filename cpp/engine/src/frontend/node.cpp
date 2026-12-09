#include "b2d/frontend/node.hpp"

#include "b2d/frontend/selector.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace b2d {

void Node::addClass(std::string value) {
  if (value.empty()) return;
  if (std::find(classes_.begin(), classes_.end(), value) != classes_.end()) return;
  classes_.push_back(std::move(value));
}

void Node::removeClass(const std::string& value) {
  classes_.erase(std::remove(classes_.begin(), classes_.end(), value), classes_.end());
}

void Node::addAttribute(std::string name, std::string value) {
  for (auto& attribute : attributes_) {
    if (attribute.name != name) continue;
    attribute.value = std::move(value);
    return;
  }
  attributes_.push_back(Attribute{std::move(name), std::move(value)});
}

void Node::addChild(Node* child) {
  if (child == nullptr) return;
  children_.push_back(child);
  child->setParent(this);
}

bool Node::hasClass(const std::string& name) const noexcept {
  return std::find(classes_.begin(), classes_.end(), name) != classes_.end();
}

bool Node::hasAttribute(const std::string& name) const noexcept {
  for (const auto& attribute : attributes_) {
    if (attribute.name == name) return true;
  }
  return false;
}

const std::string& Node::attribute(const std::string& name) const noexcept {
  static const std::string empty;
  for (const auto& attribute : attributes_) {
    if (attribute.name == name) return attribute.value;
  }
  return empty;
}

std::string Node::attributeOr(const std::string& name, std::string fallback) const {
  for (const auto& attribute : attributes_) {
    if (attribute.name == name) return attribute.value;
  }
  return fallback;
}

Scalar Node::numberAttribute(const std::string& name, Scalar fallback) const noexcept {
  for (const auto& attribute : attributes_) {
    if (attribute.name != name) continue;
    if (attribute.value.empty()) return fallback;
    char* end = nullptr;
    const double value = std::strtod(attribute.value.c_str(), &end);
    if (end == attribute.value.c_str()) return fallback;
    return static_cast<Scalar>(value);
  }
  return fallback;
}

bool Node::boolAttribute(const std::string& name, bool fallback) const noexcept {
  for (const auto& attribute : attributes_) {
    if (attribute.name != name) continue;
    const std::string& value = attribute.value;
    if (value.empty() || value == "true" || value == "1" || value == "yes") return true;
    if (value == "false" || value == "0" || value == "no") return false;
    return fallback;
  }
  return fallback;
}

Node* Node::firstChild() const noexcept { return children_.empty() ? nullptr : children_.front(); }

Node* Node::nextSibling() const noexcept {
  if (parent_ == nullptr) return nullptr;
  const auto& siblings = parent_->children();
  for (std::size_t index = 0; index < siblings.size(); ++index) {
    if (siblings[index] != this) continue;
    return index + 1 < siblings.size() ? siblings[index + 1] : nullptr;
  }
  return nullptr;
}

Node* Node::previousSibling() const noexcept {
  if (parent_ == nullptr) return nullptr;
  const auto& siblings = parent_->children();
  for (std::size_t index = 0; index < siblings.size(); ++index) {
    if (siblings[index] != this) continue;
    return index > 0 ? siblings[index - 1] : nullptr;
  }
  return nullptr;
}

std::size_t Node::depth() const noexcept {
  std::size_t total = 0;
  const Node* node = parent_;
  while (node != nullptr) {
    ++total;
    node = node->parent_;
  }
  return total;
}

std::vector<Node*> Node::descendants() const {
  std::vector<Node*> out;
  out.reserve(children_.size() * 4u);
  std::vector<Node*> stack(children_.rbegin(), children_.rend());
  while (!stack.empty()) {
    Node* node = stack.back();
    stack.pop_back();
    out.push_back(node);
    for (auto iterator = node->children_.rbegin(); iterator != node->children_.rend(); ++iterator) stack.push_back(*iterator);
  }
  return out;
}

std::string Node::innerText() const {
  std::string out;
  for (const Node* node : children_) {
    if (node->isText()) {
      out += node->text();
      continue;
    }
    if (!node->isElement()) continue;
    out += node->innerText();
  }
  return out;
}

std::string Node::selectorPath() const {
  std::string path = tag_;
  if (!id_.empty()) path += "#" + id_;
  for (const auto& name : classes_) path += "." + name;
  return path;
}

bool ParseResult::ok() const noexcept {
  for (const auto& diagnostic : diagnostics) {
    if (diagnostic.fatal) return false;
  }
  return true;
}

Node* ParseResult::first(const std::string& selector) const {
  for (Node* root : roots) {
    if (matchesSelector(root, selector)) return root;
    Node* found = root->query(selector);
    if (found != nullptr) return found;
  }
  return nullptr;
}

std::vector<Node*> ParseResult::all(const std::string& selector) const {
  std::vector<Node*> out;
  for (Node* root : roots) {
    if (matchesSelector(root, selector)) out.push_back(root);
    const auto nested = root->queryAll(selector);
    out.insert(out.end(), nested.begin(), nested.end());
  }
  return out;
}

Document::Document(Document&& other) noexcept
    : nodes_(std::move(other.nodes_)), diagnostics_(std::move(other.diagnostics_)), root_(other.root_) {
  other.nodes_.clear();
  other.diagnostics_.clear();
  other.root_ = nullptr;
}

Document& Document::operator=(Document&& other) noexcept {
  if (this == &other) return *this;
  destroyAll();
  nodes_ = std::move(other.nodes_);
  diagnostics_ = std::move(other.diagnostics_);
  root_ = other.root_;
  other.nodes_.clear();
  other.diagnostics_.clear();
  other.root_ = nullptr;
  return *this;
}

Document::~Document() { destroyAll(); }

void Document::destroyAll() {
  for (Node* node : nodes_) delete node;
  nodes_.clear();
  diagnostics_.clear();
  root_ = nullptr;
}

void Document::clear() { destroyAll(); }

Node* Document::createNode(NodeType type) {
  Node* node = new Node(type);
  nodes_.push_back(node);
  return node;
}

std::size_t Document::memoryUsage() const noexcept { return nodes_.size() * sizeof(Node) + diagnostics_.size() * sizeof(ParseDiagnostic); }

Node* Document::query(const std::string& selector) const { return root_ == nullptr ? nullptr : root_->query(selector); }

std::vector<Node*> Document::queryAll(const std::string& selector) const {
  if (root_ == nullptr) return {};
  std::vector<Node*> out;
  if (matchesSelector(root_, selector)) out.push_back(root_);
  const auto nested = root_->queryAll(selector);
  out.insert(out.end(), nested.begin(), nested.end());
  return out;
}

}
