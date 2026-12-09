#include "b2d/frontend/document.hpp"

#include <algorithm>
#include <cstdio>

namespace b2d {

namespace {

struct TagMapping {
  const char* name;
  SemanticTag tag;
};

const TagMapping tagTable[] = {{"game", SemanticTag::Game},
                               {"scene", SemanticTag::Scene},
                               {"layer", SemanticTag::Layer},
                               {"camera", SemanticTag::Camera},
                               {"view", SemanticTag::View},
                               {"sprite", SemanticTag::Sprite},
                               {"spritesheet", SemanticTag::SpriteSheet},
                               {"sprite-sheet", SemanticTag::SpriteSheet},
                               {"animation", SemanticTag::Animation},
                               {"shape", SemanticTag::Shape},
                               {"rect", SemanticTag::Shape},
                               {"circle", SemanticTag::Shape},
                               {"polygon", SemanticTag::Shape},
                               {"line", SemanticTag::Shape},
                               {"text", SemanticTag::Text},
                               {"label", SemanticTag::Label},
                               {"button", SemanticTag::Button},
                               {"input", SemanticTag::Input},
                               {"slider", SemanticTag::Slider},
                               {"progress", SemanticTag::Progress},
                               {"list", SemanticTag::List},
                               {"item", SemanticTag::Item},
                               {"panel", SemanticTag::Panel},
                               {"dialog", SemanticTag::Dialog},
                               {"hud", SemanticTag::Hud},
                               {"menu", SemanticTag::Menu},
                               {"timer", SemanticTag::Timer},
                               {"spawn", SemanticTag::Spawn},
                               {"prefab", SemanticTag::Prefab},
                               {"group", SemanticTag::Group},
                               {"row", SemanticTag::Row},
                               {"column", SemanticTag::Column},
                               {"grid", SemanticTag::Grid},
                               {"flex", SemanticTag::Flex},
                               {"overlay", SemanticTag::Overlay},
                               {"particles", SemanticTag::ParticleEmitter},
                               {"particle-emitter", SemanticTag::ParticleEmitter},
                               {"sound", SemanticTag::Sound},
                               {"music", SemanticTag::Music},
                               {"script", SemanticTag::Script},
                               {"style", SemanticTag::Style},
                               {"template", SemanticTag::Template},
                               {"slot", SemanticTag::Slot},
                               {"component", SemanticTag::Component}};

}

SemanticTag semanticTagFromName(const std::string& tag) noexcept {
  for (const auto& mapping : tagTable) {
    if (tag == mapping.name) return mapping.tag;
  }
  return SemanticTag::Unknown;
}

const char* semanticTagName(SemanticTag tag) noexcept {
  for (const auto& mapping : tagTable) {
    if (mapping.tag == tag) return mapping.name;
  }
  return "unknown";
}

bool isSemanticTag(const std::string& tag) noexcept { return semanticTagFromName(tag) != SemanticTag::Unknown; }

bool DocumentDiagnostics::ok() const noexcept {
  for (const auto& diagnostic : parse) {
    if (diagnostic.fatal) return false;
  }
  return style.empty();
}

std::string DocumentDiagnostics::summary() const {
  char buffer[256];
  std::snprintf(buffer, sizeof(buffer), "nodes=%zu rules=%zu parse=%zu style=%zu", nodes, rules, parse.size(), style.size());
  return buffer;
}

bool GameDocument::load(const std::string& source) {
  source_ = source;
  MarkupParser parser;
  parser.setCollapseWhitespace(true);
  diagnostics_.parse.clear();
  diagnostics_.style.clear();
  computed_.clear();
  computedDirty_ = true;

  ParseResult result = parser.parse(document_, source);
  diagnostics_.parse = std::move(result.diagnostics);
  diagnostics_.nodes = result.nodeCount;

  collectStyleSources();
  diagnostics_.rules = resolver_.styleSheet().ruleCount();
  return diagnostics_.ok();
}

bool GameDocument::loadFile(const std::string& path) {
  std::FILE* file = std::fopen(path.c_str(), "rb");
  if (file == nullptr) {
    diagnostics_.style.push_back("cannot open document: " + path);
    return false;
  }
  std::string content;
  char buffer[8192];
  std::size_t read = 0;
  while ((read = std::fread(buffer, 1, sizeof(buffer), file)) > 0) content.append(buffer, read);
  std::fclose(file);
  return load(content);
}

void GameDocument::clear() {
  document_.clear();
  resolver_.setStyleSheet(StyleSheet{});
  diagnostics_ = DocumentDiagnostics{};
  source_.clear();
  computed_.clear();
  computedDirty_ = true;
}

Node* GameDocument::query(const std::string& selector) const { return document_.query(selector); }

std::vector<Node*> GameDocument::queryAll(const std::string& selector) const { return document_.queryAll(selector); }

Node* GameDocument::root() const noexcept { return document_.root(); }

void GameDocument::collectStyleSources() {
  std::string css;
  const auto styleNodes = document_.queryAll("style");
  for (const Node* node : styleNodes) css += node->innerText() + "\n";
  StyleSheet sheet = css.empty() ? StyleSheet{} : parseStyleSheet(css);
  for (const auto& attributeSheet : document_.queryAll("[style-sheet]")) {
    const std::string& inlineSheet = attributeSheet->attribute("style-sheet");
    if (inlineSheet.empty()) continue;
    StyleSheet extra = parseStyleSheet(inlineSheet);
    for (auto& rule : extra.rules) sheet.addRule(std::move(rule));
  }
  resolver_.setStyleSheet(std::move(sheet));
  resolver_.setViewport(viewport_);
}

void GameDocument::refreshStyles() {
  computed_.clear();
  computedDirty_ = true;
}

ComputedStyle GameDocument::computeStyle(const Node* node) const {
  if (node == nullptr) return ComputedStyle{};
  if (computedDirty_) return resolver_.compute(node);
  const auto iterator = computed_.find(node);
  if (iterator != computed_.end()) return iterator->second;
  return resolver_.compute(node);
}

void GameDocument::setViewport(const Vec2& viewport) {
  viewport_ = viewport;
  resolver_.setViewport(viewport);
  computedDirty_ = true;
}

std::vector<Node*> GameDocument::semanticNodes(SemanticTag tag) const {
  std::vector<Node*> out;
  const Node* rootNode = document_.root();
  if (rootNode == nullptr) return out;
  std::vector<const Node*> stack{rootNode};
  while (!stack.empty()) {
    const Node* node = stack.back();
    stack.pop_back();
    if (node->isElement() && semanticTagFromName(node->tag()) == tag) out.push_back(const_cast<Node*>(node));
    for (const Node* child : node->children()) stack.push_back(child);
  }
  return out;
}

}
