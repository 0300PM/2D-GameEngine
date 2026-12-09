#include "b2d/frontend/markup_parser.hpp"

#include <algorithm>
#include <cctype>

namespace b2d {

namespace {

bool isSpace(char character) { return std::isspace(static_cast<unsigned char>(character)) != 0; }

std::string trimmed(const std::string& value) {
  std::size_t start = 0;
  std::size_t end = value.size();
  while (start < end && isSpace(value[start])) ++start;
  while (end > start && isSpace(value[end - 1])) --end;
  return value.substr(start, end - start);
}

std::string collapsed(const std::string& value) {
  std::string out;
  out.reserve(value.size());
  bool previousSpace = false;
  for (const char character : value) {
    const bool space = isSpace(character);
    if (space) {
      if (previousSpace) continue;
      out.push_back(' ');
      previousSpace = true;
      continue;
    }
    out.push_back(character);
    previousSpace = false;
  }
  return out;
}

std::string lower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](char character) { return static_cast<char>(std::tolower(static_cast<unsigned char>(character))); });
  return value;
}

const char* const voidTags[] = {"area", "base",  "br",   "col",  "embed", "hr",  "img", "input", "link", "meta", "param",
                                "source", "track", "wbr", "sprite", "image", "sound", "audio-source", "texture"};

}

bool MarkupParser::isVoidTag(const std::string& tag) noexcept {
  for (const char* name : voidTags) {
    if (tag == name) return true;
  }
  return false;
}

void MarkupParser::setSelfClosingTags(std::vector<std::string> tags) {
  selfClosing_ = std::move(tags);
  if (!lowercaseTags_) return;
  for (auto& tag : selfClosing_) tag = lower(tag);
}

char MarkupParser::peek(std::size_t ahead) const noexcept {
  if (source_ == nullptr) return '\0';
  const std::size_t index = cursor_ + ahead;
  return index >= source_->size() ? '\0' : (*source_)[index];
}

char MarkupParser::advance() {
  if (source_ == nullptr || cursor_ >= source_->size()) return '\0';
  const char character = (*source_)[cursor_++];
  if (character == '\n') {
    ++line_;
    column_ = 1;
  } else {
    ++column_;
  }
  return character;
}

void MarkupParser::skipWhitespace() {
  while (!atEnd() && isSpace(peek())) advance();
}

void MarkupParser::addDiagnostic(std::string message, bool fatal) {
  if (result_ == nullptr) return;
  result_->diagnostics.emplace_back(std::move(message), line_, column_, fatal);
}

void MarkupParser::flushText() {
  if (textBuffer_.empty() || document_ == nullptr) return;
  const std::string value = collapseWhitespace_ ? collapsed(textBuffer_) : textBuffer_;
  textBuffer_.clear();
  if (trimmed(value).empty() && collapseWhitespace_) return;
  Node* node = document_->createNode(NodeType::Text);
  node->setText(value);
  commitNode(node);
}

void MarkupParser::commitNode(Node* node) {
  if (node == nullptr) return;
  if (stack_.empty()) {
    if (result_ != nullptr) result_->roots.push_back(node);
    return;
  }
  stack_.back()->addChild(node);
}

void MarkupParser::openTag(const std::string& name, bool selfClosing) {
  if (document_ == nullptr) return;
  Node* node = document_->createNode(NodeType::Element);
  node->setTag(name);
  node->setPosition(line_, column_);
  bool closingSlash = false;
  readAttributes(node, closingSlash);
  if (result_ != nullptr) ++result_->nodeCount;
  if (stack_.empty()) {
    if (result_ != nullptr) result_->roots.push_back(node);
  } else {
    stack_.back()->addChild(node);
  }
  const bool listed = std::find(selfClosing_.begin(), selfClosing_.end(), name) != selfClosing_.end();
  if (selfClosing || closingSlash || isVoidTag(name) || listed) return;
  stack_.push_back(node);
}

void MarkupParser::closeTag(const std::string& name) {
  if (stack_.empty()) {
    addDiagnostic("unexpected closing tag </" + name + ">", false);
    return;
  }
  if (stack_.back()->tag() == name) {
    stack_.pop_back();
    return;
  }
  addDiagnostic("mismatched closing tag </" + name + ">, expected </" + stack_.back()->tag() + ">", false);
  const auto match = std::find_if(stack_.rbegin(), stack_.rend(), [&name](const Node* node) { return node->tag() == name; });
  if (match == stack_.rend()) return;
  stack_.erase(std::next(match).base(), stack_.end());
}

void MarkupParser::readTagName(std::string& out) {
  out.clear();
  while (!atEnd()) {
    const char character = peek();
    if (isSpace(character) || character == '>' || character == '/') break;
    out.push_back(advance());
  }
  if (lowercaseTags_) out = lower(out);
}

void MarkupParser::readAttributes(Node* node, bool& selfClosing) {
  selfClosing = false;
  while (!atEnd()) {
    skipWhitespace();
    if (atEnd()) break;
    const char character = peek();
    if (character == '/') {
      advance();
      if (peek() == '>') {
        advance();
        selfClosing = true;
        return;
      }
      continue;
    }
    if (character == '>') {
      advance();
      return;
    }
    std::string name;
    while (!atEnd()) {
      const char current = peek();
      if (isSpace(current) || current == '=' || current == '>' || current == '/') break;
      name.push_back(advance());
    }
    if (name.empty()) {
      advance();
      continue;
    }
    if (!caseSensitiveAttributes_) name = lower(name);
    skipWhitespace();
    std::string value;
    if (peek() == '=') {
      advance();
      skipWhitespace();
      const char quote = peek();
      if (quote == '"' || quote == '\'') {
        advance();
        while (!atEnd() && peek() != quote) value.push_back(advance());
        if (peek() == quote) advance();
      } else {
        while (!atEnd()) {
          const char current = peek();
          if (isSpace(current) || current == '>') break;
          value.push_back(advance());
        }
      }
    }
    if (node == nullptr) continue;
    if (name == "class") {
      std::size_t start = 0;
      const std::string collapsedValue = collapsed(value);
      for (std::size_t index = 0; index <= collapsedValue.size(); ++index) {
        if (index < collapsedValue.size() && collapsedValue[index] != ' ') continue;
        if (index > start) node->addClass(collapsedValue.substr(start, index - start));
        start = index + 1;
      }
      node->addAttribute(name, collapsedValue);
      continue;
    }
    if (name == "id") {
      node->setId(value);
      node->addAttribute(name, value);
      continue;
    }
    node->addAttribute(name, value);
  }
}

ParseResult MarkupParser::parse(Document& document, const std::string& source) {
  document.clear();
  ParseResult result;
  result_ = &result;
  document_ = &document;
  source_ = &source;
  cursor_ = 0;
  line_ = 1;
  column_ = 1;
  stack_.clear();
  textBuffer_.clear();
  rawTag_.clear();

  while (!atEnd()) {
    const char character = peek();
    if (character != '<') {
      textBuffer_.push_back(advance());
      continue;
    }
    if (peek(1) == '!' && peek(2) == '-' && peek(3) == '-') {
      flushText();
      advance();
      advance();
      advance();
      advance();
      std::string comment;
      while (!atEnd()) {
        if (peek() == '-' && peek(1) == '-' && peek(2) == '>') {
          advance();
          advance();
          advance();
          break;
        }
        comment.push_back(advance());
      }
      Node* node = document.createNode(NodeType::Comment);
      node->setText(trimmed(comment));
      commitNode(node);
      ++result.nodeCount;
      continue;
    }
    if (peek(1) == '!') {
      flushText();
      while (!atEnd() && peek() != '>') advance();
      if (!atEnd()) advance();
      continue;
    }
    if (peek(1) == '/') {
      flushText();
      advance();
      advance();
      std::string name;
      readTagName(name);
      skipWhitespace();
      if (peek() == '>') advance();
      closeTag(name);
      continue;
    }
    flushText();
    advance();
    std::string name;
    readTagName(name);
    if (name.empty()) {
      addDiagnostic("empty tag name", false);
      continue;
    }
    openTag(name, false);
  }

  flushText();
  if (!stack_.empty()) {
    for (const Node* node : stack_) addDiagnostic("unclosed tag <" + node->tag() + ">", false);
    stack_.clear();
  }
  if (!result.roots.empty()) document.setRoot(result.roots.front());
  document_ = nullptr;
  source_ = nullptr;
  result_ = nullptr;
  return result;
}

}
