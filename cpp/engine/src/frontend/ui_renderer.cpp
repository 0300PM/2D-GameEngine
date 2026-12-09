#include "b2d/frontend/ui_renderer.hpp"

#include <cmath>

namespace b2d {

Transform UiRenderer::buildTransform(const LayoutNode* node, const Transform& parent) const {
  const Vec2 position = node->frame.position();
  Transform local;
  local.position = position + node->style.transform.translate;
  local.rotation = node->style.transform.rotation;
  local.scale = node->style.transform.scale;
  return compose(parent, local);
}

void UiRenderer::render(const LayoutEngine& layout, DrawList& list, const Transform& parentTransform) {
  resetStats();
  const auto& nodes = layout.flat();
  for (const LayoutNode* node : nodes) {
    if (node->parent != nullptr) continue;
    renderNode(node, list, parentTransform, Scalar{1});
  }
}

void UiRenderer::renderNode(const LayoutNode* node, DrawList& list, const Transform& parentTransform, Scalar inheritedAlpha) {
  if (node == nullptr) return;
  if (!node->style.paint.visible || node->style.layout.display == DisplayMode::None) {
    ++skipped_;
    return;
  }
  const Scalar alpha = inheritedAlpha * node->style.paint.opacity;
  if (alpha <= epsilon) {
    ++skipped_;
    return;
  }
  const Transform transform = buildTransform(node, parentTransform);
  drawBackground(node, list, transform, alpha);
  drawBorder(node, list, transform, alpha);
  drawShapeTag(node, list, transform, alpha);
  drawText(node, list, transform, alpha);
  ++rendered_;
  for (const LayoutNode* child : node->children) renderNode(child, list, transform, alpha);
}

void UiRenderer::drawBackground(const LayoutNode* node, DrawList& list, const Transform& transform, Scalar alpha) {
  if (!options_.drawBackgrounds) return;
  const Color background = node->style.paint.background.withAlpha(node->style.paint.background.a * alpha);
  if (background.a <= epsilon) return;
  if (options_.drawShadows && options_.shadowColor.a > epsilon) {
    const Rect shadowRect{node->frame.x + options_.shadowOffset.x, node->frame.y + options_.shadowOffset.y, node->frame.width, node->frame.height};
    const Color shadow = options_.shadowColor.withAlpha(options_.shadowColor.a * alpha);
    if (node->style.paint.borderRadius > epsilon) {
      list.roundRect(shadowRect, node->style.paint.borderRadius, shadow);
    } else {
      list.rect(shadowRect, shadow, transform);
    }
  }
  if (!node->style.paint.backgroundImage.empty()) {
    const Rect destination{node->frame.x, node->frame.y, node->frame.width, node->frame.height};
    list.sprite(node->style.paint.backgroundImage, transform, destination, background);
    return;
  }
  if (node->style.paint.borderRadius > epsilon) {
    list.roundRect(node->frame, node->style.paint.borderRadius, background);
    return;
  }
  list.rect(node->frame, background, transform);
}

void UiRenderer::drawBorder(const LayoutNode* node, DrawList& list, const Transform& transform, Scalar alpha) {
  if (!options_.drawBorders) return;
  const Scalar width = node->style.paint.borderWidth;
  if (width <= epsilon) return;
  const Color color = node->style.paint.borderColor.withAlpha(node->style.paint.borderColor.a * alpha);
  if (color.a <= epsilon) return;
  const Rect& frame = node->frame;
  list.rect(Rect{frame.x, frame.y, frame.width, width}, color, transform);
  list.rect(Rect{frame.x, frame.bottom() - width, frame.width, width}, color, transform);
  list.rect(Rect{frame.x, frame.y, width, frame.height}, color, transform);
  list.rect(Rect{frame.right() - width, frame.y, width, frame.height}, color, transform);
}

void UiRenderer::drawShapeTag(const LayoutNode* node, DrawList& list, const Transform& transform, Scalar alpha) {
  (void)transform;
  if (node->source == nullptr || !node->source->isElement()) return;
  const std::string& tag = node->source->tag();
  if (tag == "circle") {
    const Scalar radius = minOf(node->frame.width, node->frame.height) * Scalar{0.5f};
    list.circle(node->frame.center(), radius, node->style.paint.background.withAlpha(node->style.paint.background.a * alpha));
    return;
  }
  if (tag == "line") {
    const Scalar x1 = node->source->numberAttribute("x1", node->frame.x);
    const Scalar y1 = node->source->numberAttribute("y1", node->frame.y);
    const Scalar x2 = node->source->numberAttribute("x2", node->frame.right());
    const Scalar y2 = node->source->numberAttribute("y2", node->frame.bottom());
    list.line(Vec2{x1, y1}, Vec2{x2, y2}, node->style.paint.borderColor.withAlpha(node->style.paint.borderColor.a * alpha),
              maxOf(node->style.paint.borderWidth, Scalar{1}));
  }
}

void UiRenderer::drawText(const LayoutNode* node, DrawList& list, const Transform& transform, Scalar alpha) {
  if (!options_.drawText) return;
  if (node->source == nullptr || !node->source->isText()) return;
  const std::string& content = node->source->text();
  if (content.empty()) return;
  TextStyle style;
  style.fontSize = node->style.paint.fontSize;
  style.lineHeight = node->style.paint.lineHeight;
  style.letterSpacing = node->style.paint.letterSpacing;
  style.color = node->style.paint.textColor.withAlpha(node->style.paint.textColor.a * alpha);
  style.bold = node->style.paint.bold;
  style.italic = node->style.paint.italic;
  style.fontFamily = node->style.paint.fontFamily;
  style.fontId = node->style.paint.fontFamily;
  if (style.color.a <= epsilon) return;
  const Vec2 position{node->frame.x, node->frame.y};
  list.text(content, position, style, transform);
}

}
