#pragma once

#include "b2d/frontend/document.hpp"
#include "b2d/frontend/style.hpp"
#include "b2d/math/vec.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct LayoutNode {
  const Node* source = nullptr;
  ComputedStyle style{};
  Rect frame{};
  Rect content{};
  EdgeOffsets padding{};
  EdgeOffsets border{};
  Scalar measuredWidth = Scalar{0};
  Scalar measuredHeight = Scalar{0};
  bool absolute = false;
  bool positioned = false;
  bool visible = true;
  int layer = 0;
  std::size_t order = 0;
  std::vector<LayoutNode*> children;
  LayoutNode* parent = nullptr;

  [[nodiscard]] Vec2 position() const noexcept { return frame.position(); }
  [[nodiscard]] Vec2 size() const noexcept { return frame.size(); }
  [[nodiscard]] bool contains(const Vec2& point) const noexcept { return frame.contains(point); }
};

struct LayoutOptions {
  Scalar defaultFontSize = Scalar{16};
  Scalar defaultLineHeight = Scalar{1.2f};
  Scalar glyphWidthRatio = Scalar{0.6f};
  Scalar defaultGap = Scalar{0};
  Scalar rootPadding = Scalar{0};
};

class LayoutEngine {
 public:
  LayoutEngine() = default;

  [[nodiscard]] LayoutNode* build(const GameDocument& document);
  void layout(LayoutNode* root, const Vec2& viewport);
  void clear();

  [[nodiscard]] LayoutNode* root() const noexcept { return root_; }
  [[nodiscard]] const std::vector<LayoutNode*>& flat() const noexcept { return flat_; }
  [[nodiscard]] LayoutNode* hitTest(const Vec2& point) const;
  [[nodiscard]] std::vector<LayoutNode*> hitTestAll(const Vec2& point) const;
  [[nodiscard]] LayoutNode* bySource(const Node* node) const;
  [[nodiscard]] LayoutNode* bySelector(const GameDocument& document, const std::string& selector) const;

  void setOptions(const LayoutOptions& options) noexcept { options_ = options; }
  [[nodiscard]] const LayoutOptions& options() const noexcept { return options_; }

  [[nodiscard]] Scalar measureText(const std::string& text, const ComputedStyle& style) const;
  [[nodiscard]] Vec2 measureNode(LayoutNode* node, const Vec2& available);
  void sortByLayer();

 private:
  LayoutNode* createNode(const Node* source, const GameDocument& document);
  void layoutBlock(LayoutNode* node, const Vec2& available);
  void layoutFlex(LayoutNode* node, const Vec2& available);
  void layoutGrid(LayoutNode* node, const Vec2& available);
  void layoutChildren(LayoutNode* node, const Vec2& available);
  void positionAbsolute(LayoutNode* node);
  void resolveEdges(LayoutNode* node, const Vec2& reference);
  void applySize(LayoutNode* node, const Vec2& available);
  void computeContentBox(LayoutNode* node);
  void collect(LayoutNode* node);

  LayoutNode* root_ = nullptr;
  std::vector<LayoutNode*> flat_;
  std::unordered_map<const Node*, LayoutNode*> index_;
  std::vector<LayoutNode*> pool_;
  LayoutOptions options_{};
  Vec2 viewport_{1280, 720};
};

}
