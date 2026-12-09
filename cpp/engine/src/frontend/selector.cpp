#include "b2d/frontend/selector.hpp"

#include "b2d/frontend/node.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace b2d {

namespace {

bool isIdentifierStart(char character) {
  return std::isalpha(static_cast<unsigned char>(character)) != 0 || character == '_' || character == '-' || character == '*';
}

bool isIdentifierChar(char character) {
  return std::isalnum(static_cast<unsigned char>(character)) != 0 || character == '_' || character == '-';
}

bool readIdentifier(std::string_view source, std::size_t& cursor, std::string& out) {
  const std::size_t start = cursor;
  while (cursor < source.size() && isIdentifierChar(source[cursor])) ++cursor;
  if (cursor == start) return false;
  out.assign(source.substr(start, cursor - start));
  return true;
}

bool readName(std::string_view source, std::size_t& cursor, std::string& out) {
  const std::size_t start = cursor;
  while (cursor < source.size()) {
    const char character = source[cursor];
    if (std::isalnum(static_cast<unsigned char>(character)) == 0 && character != '_' && character != '-') break;
    ++cursor;
  }
  if (cursor == start) return false;
  out.assign(source.substr(start, cursor - start));
  return true;
}

bool matchesPseudo(const Node* node, const std::string& pseudo) {
  if (node == nullptr) return false;
  if (pseudo == "first-child") return node->previousSibling() == nullptr;
  if (pseudo == "last-child") return node->nextSibling() == nullptr;
  if (pseudo == "only-child") return node->previousSibling() == nullptr && node->nextSibling() == nullptr;
  if (pseudo == "empty") return node->childCount() == 0;
  if (pseudo == "text") return node->isText();
  if (pseudo == "element") return node->isElement();
  if (pseudo == "root") return node->parent() == nullptr;
  if (pseudo.rfind("nth-child(", 0) == 0) {
    const auto close = pseudo.find(')');
    if (close == std::string::npos) return false;
    const std::string number = pseudo.substr(10, close - 10);
    const int index = std::atoi(number.c_str());
    if (index <= 0) return false;
    const Node* sibling = node;
    int position = 1;
    while (true) {
      sibling = sibling->previousSibling();
      if (sibling == nullptr) break;
      ++position;
    }
    return position == index;
  }
  return false;
}

}

int CompoundSelector::specificity() const noexcept {
  int score = 0;
  if (!id.empty()) score += 100;
  score += static_cast<int>(classes.size()) * 10;
  score += static_cast<int>(attributes.size()) * 10;
  score += static_cast<int>(pseudo.size()) * 10;
  if (!tag.empty() && tag != "*") score += 1;
  return score;
}

std::string CompoundSelector::key() const {
  std::string out = tag;
  if (!id.empty()) out += "#" + id;
  for (const auto& name : classes) out += "." + name;
  return out;
}

int Selector::specificity() const noexcept {
  int score = 0;
  for (const auto& step : steps) score += step.compound.specificity();
  return score;
}

const CompoundSelector& Selector::subject() const {
  static const CompoundSelector empty;
  return steps.empty() ? empty : steps.back().compound;
}

bool parseSelector(const std::string& source, Selector& out) {
  out.steps.clear();
  std::string_view text(source);
  std::size_t cursor = 0;
  while (cursor < text.size() && std::isspace(static_cast<unsigned char>(text[cursor])) != 0) ++cursor;
  if (cursor >= text.size()) return false;
  SelectorStep step;
  step.combinator = Combinator::None;
  bool pendingDescendant = false;
  while (cursor < text.size()) {
    const char character = text[cursor];
    if (std::isspace(static_cast<unsigned char>(character)) != 0) {
      ++cursor;
      if (!step.compound.empty()) {
        out.steps.push_back(step);
        step = SelectorStep{};
        step.combinator = Combinator::Descendant;
      }
      pendingDescendant = true;
      continue;
    }
    if (character == '>' || character == '+' || character == '~') {
      ++cursor;
      if (!step.compound.empty()) {
        out.steps.push_back(step);
        step = SelectorStep{};
      }
      step.combinator = character == '>' ? Combinator::Child : (character == '+' ? Combinator::Adjacent : Combinator::Sibling);
      pendingDescendant = false;
      continue;
    }
    if (character == '#') {
      ++cursor;
      std::string name;
      if (!readName(text, cursor, name)) return false;
      step.compound.id = name;
      pendingDescendant = false;
      continue;
    }
    if (character == '.') {
      ++cursor;
      std::string name;
      if (!readIdentifier(text, cursor, name)) return false;
      step.compound.classes.push_back(name);
      pendingDescendant = false;
      continue;
    }
    if (character == ':') {
      ++cursor;
      const std::size_t start = cursor;
      while (cursor < text.size() && text[cursor] != ')' && std::isspace(static_cast<unsigned char>(text[cursor])) == 0) ++cursor;
      if (cursor < text.size() && text[cursor] == ')') ++cursor;
      step.compound.pseudo.emplace_back(text.substr(start, cursor - start));
      pendingDescendant = false;
      continue;
    }
    if (character == '[') {
      ++cursor;
      std::string name;
      if (!readName(text, cursor, name)) return false;
      std::string value;
      if (cursor < text.size() && text[cursor] == '=') {
        ++cursor;
        const char quote = cursor < text.size() && (text[cursor] == '"' || text[cursor] == '\'') ? text[cursor] : '\0';
        if (quote != '\0') ++cursor;
        const std::size_t start = cursor;
        while (cursor < text.size() && text[cursor] != ']' && (quote == '\0' || text[cursor] != quote)) ++cursor;
        value.assign(text.substr(start, cursor - start));
        if (quote != '\0' && cursor < text.size()) ++cursor;
      }
      while (cursor < text.size() && text[cursor] != ']') ++cursor;
      if (cursor < text.size()) ++cursor;
      step.compound.attributes.emplace_back(name, value);
      pendingDescendant = false;
      continue;
    }
    if (character == '*') {
      ++cursor;
      step.compound.tag = "*";
      pendingDescendant = false;
      continue;
    }
    if (isIdentifierStart(character)) {
      std::string name;
      if (!readIdentifier(text, cursor, name)) return false;
      if (step.compound.tag.empty()) {
        step.compound.tag = name;
      } else {
        step.compound.tag += name;
      }
      pendingDescendant = false;
      continue;
    }
    return false;
  }
  (void)pendingDescendant;
  if (!step.compound.empty()) out.steps.push_back(step);
  return !out.steps.empty();
}

std::vector<Selector> parseSelectorList(const std::string& source) {
  std::vector<Selector> out;
  std::size_t start = 0;
  for (std::size_t index = 0; index <= source.size(); ++index) {
    if (index < source.size() && source[index] != ',') continue;
    const std::string part = source.substr(start, index - start);
    Selector selector;
    if (parseSelector(part, selector)) out.push_back(selector);
    start = index + 1;
  }
  return out;
}

bool matchesCompound(const Node* node, const CompoundSelector& compound) {
  if (node == nullptr) return false;
  if (!compound.tag.empty() && compound.tag != "*" && node->tag() != compound.tag) return false;
  if (!compound.id.empty() && node->id() != compound.id) return false;
  for (const auto& name : compound.classes) {
    if (!node->hasClass(name)) return false;
  }
  for (const auto& [name, value] : compound.attributes) {
    if (!node->hasAttribute(name)) return false;
    if (!value.empty() && node->attribute(name) != value) return false;
  }
  for (const auto& pseudo : compound.pseudo) {
    if (!matchesPseudo(node, pseudo)) return false;
  }
  return true;
}

namespace {

bool matchFrom(const Node* node, const Selector& selector, std::size_t index) {
  if (node == nullptr) return false;
  const SelectorStep& step = selector.steps[index];
  if (!matchesCompound(node, step.compound)) return false;
  if (index == 0) return true;
  const SelectorStep& previous = selector.steps[index - 1];
  switch (step.combinator) {
    case Combinator::None:
    case Combinator::Descendant: {
      const Node* ancestor = node->parent();
      while (ancestor != nullptr) {
        if (matchFrom(ancestor, selector, index - 1)) return true;
        ancestor = ancestor->parent();
      }
      return false;
    }
    case Combinator::Child: return matchFrom(node->parent(), selector, index - 1);
    case Combinator::Adjacent: return matchFrom(node->previousSibling(), selector, index - 1);
    case Combinator::Sibling: {
      const Node* sibling = node->previousSibling();
      while (sibling != nullptr) {
        if (matchFrom(sibling, selector, index - 1)) return true;
        sibling = sibling->previousSibling();
      }
      return false;
    }
    default: return false;
  }
}

}

bool matchesSelector(const Node* node, const Selector& selector) {
  if (node == nullptr || selector.empty()) return false;
  return matchFrom(node, selector, selector.steps.size() - 1);
}

bool matchesSelector(const Node* node, const std::string& selector) {
  if (node == nullptr) return false;
  Selector parsed;
  if (!parseSelector(selector, parsed)) return false;
  return matchesSelector(node, parsed);
}

bool selectorIsSimple(const std::string& selector) noexcept {
  return selector.find(' ') == std::string::npos && selector.find('>') == std::string::npos && selector.find('+') == std::string::npos &&
         selector.find('~') == std::string::npos;
}

std::vector<Node*> Node::descendants(const std::string& selector) const {
  std::vector<Node*> out;
  Selector parsed;
  if (!parseSelector(selector, parsed)) return out;
  for (Node* node : descendants()) {
    if (matchesSelector(node, parsed)) out.push_back(node);
  }
  return out;
}

Node* Node::query(const std::string& selector) const {
  Selector parsed;
  if (!parseSelector(selector, parsed)) return nullptr;
  for (Node* node : descendants()) {
    if (matchesSelector(node, parsed)) return node;
  }
  return nullptr;
}

std::vector<Node*> Node::queryAll(const std::string& selector) const {
  std::vector<Node*> out;
  Selector parsed;
  if (!parseSelector(selector, parsed)) return out;
  for (Node* node : descendants()) {
    if (matchesSelector(node, parsed)) out.push_back(node);
  }
  return out;
}

}
