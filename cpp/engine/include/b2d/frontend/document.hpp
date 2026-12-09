#pragma once

#include "b2d/frontend/markup_parser.hpp"
#include "b2d/frontend/node.hpp"
#include "b2d/frontend/selector.hpp"
#include "b2d/frontend/style.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class SemanticTag : std::uint8_t {
  Unknown = 0,
  Game,
  Scene,
  Layer,
  Camera,
  View,
  Sprite,
  SpriteSheet,
  Animation,
  Shape,
  Text,
  Label,
  Button,
  Input,
  Slider,
  Progress,
  List,
  Item,
  Panel,
  Dialog,
  Hud,
  Menu,
  Timer,
  Spawn,
  Prefab,
  Group,
  Row,
  Column,
  Grid,
  Flex,
  Overlay,
  ParticleEmitter,
  Sound,
  Music,
  Script,
  Style,
  Template,
  Slot,
  Component
};

[[nodiscard]] SemanticTag semanticTagFromName(const std::string& tag) noexcept;
[[nodiscard]] const char* semanticTagName(SemanticTag tag) noexcept;
[[nodiscard]] bool isSemanticTag(const std::string& tag) noexcept;

struct DocumentDiagnostics {
  std::vector<ParseDiagnostic> parse;
  std::vector<std::string> style;
  std::size_t nodes = 0;
  std::size_t rules = 0;
  [[nodiscard]] bool ok() const noexcept;
  [[nodiscard]] std::string summary() const;
};

class GameDocument {
 public:
  GameDocument() = default;
  GameDocument(const GameDocument&) = delete;
  GameDocument& operator=(const GameDocument&) = delete;

  [[nodiscard]] bool load(const std::string& source);
  [[nodiscard]] bool loadFile(const std::string& path);
  void clear();

  [[nodiscard]] Document& document() noexcept { return document_; }
  [[nodiscard]] const Document& document() const noexcept { return document_; }
  [[nodiscard]] const StyleResolver& styles() const noexcept { return resolver_; }
  [[nodiscard]] StyleResolver& styles() noexcept { return resolver_; }
  [[nodiscard]] const DocumentDiagnostics& diagnostics() const noexcept { return diagnostics_; }
  [[nodiscard]] const std::string& source() const noexcept { return source_; }

  [[nodiscard]] Node* query(const std::string& selector) const;
  [[nodiscard]] std::vector<Node*> queryAll(const std::string& selector) const;
  [[nodiscard]] Node* root() const noexcept;

  [[nodiscard]] ComputedStyle computeStyle(const Node* node) const;
  void refreshStyles();

  void setViewport(const Vec2& viewport);
  [[nodiscard]] Vec2 viewport() const noexcept { return viewport_; }

  [[nodiscard]] std::vector<Node*> semanticNodes(SemanticTag tag) const;
  [[nodiscard]] std::size_t nodeCount() const noexcept { return document_.nodeCount(); }

 private:
  void collectStyleSources();

  Document document_;
  StyleResolver resolver_;
  DocumentDiagnostics diagnostics_;
  std::string source_;
  Vec2 viewport_{1280, 720};
  std::unordered_map<const Node*, ComputedStyle> computed_;
  mutable bool computedDirty_ = true;
};

}
