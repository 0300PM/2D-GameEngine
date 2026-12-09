#pragma once

#include "b2d/frontend/layout.hpp"
#include "b2d/render/renderer.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct UiRenderOptions {
  bool drawBackgrounds = true;
  bool drawBorders = true;
  bool drawText = true;
  bool drawShadows = true;
  bool debugFrames = false;
  bool debugOverflow = false;
  Color debugColor = Color::rgba(0x00ff88, Scalar{0.5f});
  Color shadowColor = Color::rgba(0x000000, Scalar{0.35f});
  Vec2 shadowOffset{0, 2};
  Scalar shadowBlur = Scalar{0};
};

class UiRenderer {
 public:
  UiRenderer() = default;

  void setOptions(const UiRenderOptions& options) noexcept { options_ = options; }
  [[nodiscard]] const UiRenderOptions& options() const noexcept { return options_; }
  [[nodiscard]] UiRenderOptions& options() noexcept { return options_; }

  void render(const LayoutEngine& layout, DrawList& list, const Transform& parentTransform = Transform{});
  void renderNode(const LayoutNode* node, DrawList& list, const Transform& parentTransform, Scalar inheritedAlpha);

  [[nodiscard]] std::size_t renderedNodes() const noexcept { return rendered_; }
  [[nodiscard]] std::size_t skippedNodes() const noexcept { return skipped_; }

  void resetStats() noexcept {
    rendered_ = 0;
    skipped_ = 0;
  }

  void setGlyphTexture(const std::string& id) { glyphTexture_ = id; }
  [[nodiscard]] const std::string& glyphTexture() const noexcept { return glyphTexture_; }

 private:
  Transform buildTransform(const LayoutNode* node, const Transform& parent) const;
  void drawBackground(const LayoutNode* node, DrawList& list, const Transform& transform, Scalar alpha);
  void drawBorder(const LayoutNode* node, DrawList& list, const Transform& transform, Scalar alpha);
  void drawText(const LayoutNode* node, DrawList& list, const Transform& transform, Scalar alpha);
  void drawShapeTag(const LayoutNode* node, DrawList& list, const Transform& transform, Scalar alpha);

  UiRenderOptions options_{};
  std::size_t rendered_ = 0;
  std::size_t skipped_ = 0;
  std::string glyphTexture_;
};

}
