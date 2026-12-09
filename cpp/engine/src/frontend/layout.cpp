#include "b2d/frontend/layout.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

namespace {

bool isLayoutTag(const std::string& tag) { return tag != "style" && tag != "script" && tag != "template"; }

Scalar resolveEdge(const Length& length, Scalar reference, const Vec2& viewport) {
  if (length.isAuto()) return Scalar{0};
  return length.resolve(reference, viewport);
}

}

LayoutNode* LayoutEngine::createNode(const Node* source, const GameDocument& document) {
  LayoutNode* node = new LayoutNode();
  node->source = source;
  node->style = document.computeStyle(source);
  pool_.push_back(node);
  index_[source] = node;
  return node;
}

LayoutNode* LayoutEngine::build(const GameDocument& document) {
  clear();
  const Node* rootSource = document.root();
  if (rootSource == nullptr) return nullptr;
  root_ = createNode(rootSource, document);
  std::vector<LayoutNode*> stack{root_};
  while (!stack.empty()) {
    LayoutNode* node = stack.back();
    stack.pop_back();
    const Node* source = node->source;
    if (source == nullptr || !isLayoutTag(source->tag())) continue;
    for (const Node* child : source->children()) {
      if (child->isText()) {
        LayoutNode* textNode = createNode(child, document);
        textNode->style.paint.textColor = node->style.paint.textColor;
        textNode->style.paint.fontSize = node->style.paint.fontSize;
        textNode->style.layout.display = DisplayMode::Block;
        node->children.push_back(textNode);
        textNode->parent = node;
        continue;
      }
      if (!child->isElement()) continue;
      if (child->tag() == "style" || child->tag() == "script") continue;
      LayoutNode* childNode = createNode(child, document);
      childNode->parent = node;
      node->children.push_back(childNode);
      stack.push_back(childNode);
    }
  }
  return root_;
}

void LayoutEngine::clear() {
  for (LayoutNode* node : pool_) delete node;
  pool_.clear();
  flat_.clear();
  index_.clear();
  root_ = nullptr;
}

void LayoutEngine::layout(LayoutNode* root, const Vec2& viewport) {
  if (root == nullptr) return;
  viewport_ = viewport;
  root->frame = Rect{0, 0, viewport.x, viewport.y};
  computeContentBox(root);
  layoutChildren(root, root->content.size());
  root->frame = Rect{0, 0, viewport.x, viewport.y};
  flat_.clear();
  collect(root);
  sortByLayer();
}

void LayoutEngine::collect(LayoutNode* node) {
  flat_.push_back(node);
  for (LayoutNode* child : node->children) collect(child);
}

void LayoutEngine::sortByLayer() {
  std::stable_sort(flat_.begin(), flat_.end(), [](const LayoutNode* left, const LayoutNode* right) {
    if (left->layer != right->layer) return left->layer < right->layer;
    return left->order < right->order;
  });
  for (std::size_t index = 0; index < flat_.size(); ++index) flat_[index]->order = index;
}

void LayoutEngine::computeContentBox(LayoutNode* node) {
  const Scalar borderWidth = node->style.paint.borderWidth;
  node->border = EdgeOffsets{borderWidth, borderWidth, borderWidth, borderWidth};
  node->content = Rect{node->frame.x + node->padding.left + node->border.left, node->frame.y + node->padding.top + node->border.top,
                       maxOf(node->frame.width - node->padding.horizontal() - node->border.horizontal(), Scalar{0}),
                       maxOf(node->frame.height - node->padding.vertical() - node->border.vertical(), Scalar{0})};
}

void LayoutEngine::resolveEdges(LayoutNode* node, const Vec2& reference) {
  const auto& box = node->style.box;
  node->padding = EdgeOffsets{resolveEdge(box.padding.top, reference.y, viewport_), resolveEdge(box.padding.right, reference.x, viewport_),
                              resolveEdge(box.padding.bottom, reference.y, viewport_),
                              resolveEdge(box.padding.left, reference.x, viewport_)};
  node->style.resolved.margin =
      EdgeOffsets{resolveEdge(box.margin.top, reference.y, viewport_), resolveEdge(box.margin.right, reference.x, viewport_),
                  resolveEdge(box.margin.bottom, reference.y, viewport_), resolveEdge(box.margin.left, reference.x, viewport_)};
  node->style.resolved.padding = node->padding;
}

Scalar LayoutEngine::measureText(const std::string& text, const ComputedStyle& style) const {
  if (text.empty()) return Scalar{0};
  return static_cast<Scalar>(text.size()) * style.paint.fontSize * options_.glyphWidthRatio + static_cast<Scalar>(text.size()) * style.paint.letterSpacing;
}

Vec2 LayoutEngine::measureNode(LayoutNode* node, const Vec2& available) {
  if (node == nullptr) return Vec2{};
  resolveEdges(node, available);
  if (node->source != nullptr && node->source->isText()) {
    const Scalar width = measureText(node->source->text(), node->style);
    const Scalar height = node->style.paint.fontSize * node->style.paint.lineHeight;
    return Vec2{width, height};
  }
  Scalar width = Scalar{0};
  Scalar height = Scalar{0};
  const bool horizontal = node->style.layout.direction == FlexDirection::Row || node->style.layout.direction == FlexDirection::RowReverse;
  for (LayoutNode* child : node->children) {
    if (child->style.layout.position == PositionType::Absolute || child->style.layout.position == PositionType::Fixed) continue;
    const Vec2 childSize = measureNode(child, available);
    const Scalar childWidth = childSize.x + child->style.resolved.margin.horizontal();
    const Scalar childHeight = childSize.y + child->style.resolved.margin.vertical();
    if (horizontal) {
      width += childWidth + node->style.layout.gap;
      height = maxOf(height, childHeight);
    } else {
      width = maxOf(width, childWidth);
      height += childHeight + node->style.layout.gap;
    }
  }
  if (horizontal) width = maxOf(width - node->style.layout.gap, Scalar{0});
  else height = maxOf(height - node->style.layout.gap, Scalar{0});
  width += node->padding.horizontal();
  height += node->padding.vertical();
  return Vec2{width, height};
}

void LayoutEngine::applySize(LayoutNode* node, const Vec2& available) {
  const auto& box = node->style.box;
  Scalar width = box.width.isAuto() ? Scalar{0} : box.width.resolve(available.x, viewport_);
  Scalar height = box.height.isAuto() ? Scalar{0} : box.height.resolve(available.y, viewport_);
  if (!box.minWidth.isAuto()) width = maxOf(width, box.minWidth.resolve(available.x, viewport_));
  if (!box.maxWidth.isAuto()) width = minOf(width, box.maxWidth.resolve(available.x, viewport_));
  if (!box.minHeight.isAuto()) height = maxOf(height, box.minHeight.resolve(available.y, viewport_));
  if (!box.maxHeight.isAuto()) height = minOf(height, box.maxHeight.resolve(available.y, viewport_));
  if (!box.width.isAuto()) node->measuredWidth = width;
  if (!box.height.isAuto()) node->measuredHeight = height;
}

void LayoutEngine::layoutChildren(LayoutNode* node, const Vec2& available) {
  if (node->children.empty()) return;
  switch (node->style.layout.display) {
    case DisplayMode::Flex: layoutFlex(node, available); break;
    case DisplayMode::Grid: layoutGrid(node, available); break;
    default: layoutBlock(node, available); break;
  }
}

void LayoutEngine::layoutBlock(LayoutNode* node, const Vec2& available) {
  Scalar cursorY = node->content.y;
  Scalar flowWidth = node->content.width;
  const Scalar gap = node->style.layout.gap;
  for (LayoutNode* child : node->children) {
    if (child->style.layout.position == PositionType::Absolute || child->style.layout.position == PositionType::Fixed) {
      positionAbsolute(child);
      continue;
    }
    resolveEdges(child, available);
    const auto& margin = child->style.resolved.margin;
    const Vec2 childAvailable{maxOf(flowWidth - margin.horizontal(), Scalar{0}), maxOf(node->content.height - (cursorY - node->content.y), Scalar{0})};
    applySize(child, childAvailable);
    Vec2 size = measureNode(child, childAvailable);
    if (!child->style.box.width.isAuto()) size.x = child->measuredWidth;
    if (!child->style.box.height.isAuto()) size.y = child->measuredHeight;
    const Scalar x = node->content.x + margin.left;
    const Scalar width = child->style.box.width.isAuto() ? maxOf(childAvailable.x - margin.horizontal(), Scalar{0}) : size.x;
    child->frame = Rect{x, cursorY + margin.top, width, size.y};
    computeContentBox(child);
    layoutChildren(child, child->content.size());
    cursorY += child->frame.height + margin.vertical() + gap;
  }
  const Scalar totalHeight = maxOf(cursorY - node->content.y, Scalar{0});
  if (node->style.box.height.isAuto() && node->parent != nullptr) {
    const Scalar extra = totalHeight + node->padding.vertical() - node->frame.height;
    if (extra > Scalar{0}) {
      node->frame.height += extra;
      computeContentBox(node);
    }
  }
  (void)flowWidth;
}

void LayoutEngine::layoutFlex(LayoutNode* node, const Vec2& available) {
  const bool horizontal = node->style.layout.direction == FlexDirection::Row || node->style.layout.direction == FlexDirection::RowReverse;
  const bool reversed = node->style.layout.direction == FlexDirection::RowReverse || node->style.layout.direction == FlexDirection::ColumnReverse;
  std::vector<LayoutNode*> flow;
  flow.reserve(node->children.size());
  for (LayoutNode* child : node->children) {
    if (child->style.layout.position == PositionType::Absolute || child->style.layout.position == PositionType::Fixed) {
      positionAbsolute(child);
      continue;
    }
    resolveEdges(child, available);
    flow.push_back(child);
  }
  std::stable_sort(flow.begin(), flow.end(), [](const LayoutNode* left, const LayoutNode* right) {
    return left->style.layout.order < right->style.layout.order;
  });
  if (reversed) std::reverse(flow.begin(), flow.end());

  const Scalar gap = node->style.layout.gap;
  const Scalar mainExtent = horizontal ? node->content.width : node->content.height;
  const Scalar crossExtent = horizontal ? node->content.height : node->content.width;
  Scalar usedMain = Scalar{0};
  Scalar totalGrow = Scalar{0};
  std::vector<Vec2> sizes(flow.size());
  for (std::size_t index = 0; index < flow.size(); ++index) {
    LayoutNode* child = flow[index];
    const auto& margin = child->style.resolved.margin;
    const Vec2 childAvailable{horizontal ? maxOf(mainExtent - margin.horizontal(), Scalar{0}) : crossExtent,
                              horizontal ? crossExtent : maxOf(mainExtent - margin.vertical(), Scalar{0})};
    applySize(child, childAvailable);
    Vec2 size = measureNode(child, childAvailable);
    if (!child->style.box.width.isAuto()) size.x = child->measuredWidth;
    if (!child->style.box.height.isAuto()) size.y = child->measuredHeight;
    sizes[index] = size;
    usedMain += (horizontal ? size.x + margin.horizontal() : size.y + margin.vertical());
    totalGrow += child->style.layout.flexGrow;
  }
  usedMain += gap * static_cast<Scalar>(flow.empty() ? 0u : flow.size() - 1u);
  const Scalar freeSpace = mainExtent - usedMain;
  if (freeSpace > Scalar{0} && totalGrow > Scalar{0}) {
    for (std::size_t index = 0; index < flow.size(); ++index) {
      const Scalar grow = flow[index]->style.layout.flexGrow;
      if (grow <= Scalar{0}) continue;
      const Scalar share = freeSpace * (grow / totalGrow);
      if (horizontal) {
        sizes[index].x += share;
      } else {
        sizes[index].y += share;
      }
    }
  } else if (freeSpace < Scalar{0} && flow.size() > 1) {
    Scalar totalShrink = Scalar{0};
    for (const LayoutNode* child : flow) totalShrink += child->style.layout.flexShrink;
    if (totalShrink > Scalar{0}) {
      for (std::size_t index = 0; index < flow.size(); ++index) {
        const Scalar shrink = flow[index]->style.layout.flexShrink;
        if (shrink <= Scalar{0}) continue;
        const Scalar share = freeSpace * (shrink / totalShrink);
        if (horizontal) {
          sizes[index].x = maxOf(sizes[index].x + share, Scalar{0});
        } else {
          sizes[index].y = maxOf(sizes[index].y + share, Scalar{0});
        }
      }
    }
  }

  Scalar mainUsed = Scalar{0};
  for (std::size_t index = 0; index < flow.size(); ++index) {
    mainUsed += horizontal ? sizes[index].x + flow[index]->style.resolved.margin.horizontal()
                           : sizes[index].y + flow[index]->style.resolved.margin.vertical();
  }
  mainUsed += gap * static_cast<Scalar>(flow.empty() ? 0u : flow.size() - 1u);
  const Scalar remaining = maxOf(mainExtent - mainUsed, Scalar{0});
  Scalar offset = Scalar{0};
  Scalar spacing = gap;
  switch (node->style.layout.justify) {
    case JustifyContent::Center: offset = remaining * Scalar{0.5f}; break;
    case JustifyContent::End: offset = remaining; break;
    case JustifyContent::SpaceBetween:
      spacing = flow.size() > 1 ? gap + remaining / static_cast<Scalar>(flow.size() - 1u) : gap;
      break;
    case JustifyContent::SpaceAround: {
      const Scalar each = flow.empty() ? Scalar{0} : remaining / static_cast<Scalar>(flow.size());
      offset = each * Scalar{0.5f};
      spacing = gap + each;
      break;
    }
    case JustifyContent::SpaceEvenly: {
      const Scalar each = remaining / static_cast<Scalar>(flow.size() + 1u);
      offset = each;
      spacing = gap + each;
      break;
    }
    default: break;
  }

  Scalar cursor = (horizontal ? node->content.x : node->content.y) + offset;
  for (std::size_t index = 0; index < flow.size(); ++index) {
    LayoutNode* child = flow[index];
    const auto& margin = child->style.resolved.margin;
    const Scalar crossSize = horizontal ? node->content.height : node->content.width;
    const Scalar childCross = horizontal ? sizes[index].y + margin.vertical() : sizes[index].x + margin.horizontal();
    Scalar crossOffset = Scalar{0};
    switch (node->style.layout.align) {
      case AlignItems::Center: crossOffset = (crossSize - childCross) * Scalar{0.5f}; break;
      case AlignItems::End: crossOffset = crossSize - childCross; break;
      case AlignItems::Stretch: {
        if (horizontal && child->style.box.height.isAuto()) sizes[index].y = maxOf(crossSize - margin.vertical(), Scalar{0});
        if (!horizontal && child->style.box.width.isAuto()) sizes[index].x = maxOf(crossSize - margin.horizontal(), Scalar{0});
        break;
      }
      default: break;
    }
    if (horizontal) {
      const Scalar x = cursor + margin.left;
      const Scalar y = node->content.y + crossOffset + margin.top;
      child->frame = Rect{x, y, sizes[index].x, sizes[index].y};
      cursor += sizes[index].x + margin.horizontal() + spacing;
    } else {
      const Scalar y = cursor + margin.top;
      const Scalar x = node->content.x + crossOffset + margin.left;
      child->frame = Rect{x, y, sizes[index].x, sizes[index].y};
      cursor += sizes[index].y + margin.vertical() + spacing;
    }
    computeContentBox(child);
    layoutChildren(child, child->content.size());
  }
  if (node->style.box.height.isAuto() && !horizontal && node->parent != nullptr) {
    const Scalar totalHeight = cursor - node->content.y;
    if (totalHeight > node->content.height) {
      node->frame.height += totalHeight - node->content.height;
      computeContentBox(node);
    }
  }
}

void LayoutEngine::layoutGrid(LayoutNode* node, const Vec2& available) {
  const Scalar gap = node->style.layout.gap;
  int columns = static_cast<int>(node->source == nullptr ? 1 : node->source->numberAttribute("columns", Scalar{1}));
  if (columns < 1) columns = 1;
  const Scalar cellWidth = (node->content.width - gap * static_cast<Scalar>(columns - 1)) / static_cast<Scalar>(columns);
  Scalar cursorX = node->content.x;
  Scalar cursorY = node->content.y;
  Scalar rowHeight = Scalar{0};
  int column = 0;
  for (LayoutNode* child : node->children) {
    if (child->style.layout.position == PositionType::Absolute || child->style.layout.position == PositionType::Fixed) {
      positionAbsolute(child);
      continue;
    }
    resolveEdges(child, available);
    const auto& margin = child->style.resolved.margin;
    const Vec2 cell{maxOf(cellWidth - margin.horizontal(), Scalar{0}), node->content.height};
    applySize(child, cell);
    Vec2 size = measureNode(child, cell);
    if (!child->style.box.width.isAuto()) size.x = child->measuredWidth;
    if (!child->style.box.height.isAuto()) size.y = child->measuredHeight;
    child->frame = Rect{cursorX + margin.left, cursorY + margin.top, child->style.box.width.isAuto() ? cell.x : size.x, size.y};
    computeContentBox(child);
    layoutChildren(child, child->content.size());
    rowHeight = maxOf(rowHeight, child->frame.height + margin.vertical());
    ++column;
    if (column >= columns) {
      column = 0;
      cursorX = node->content.x;
      cursorY += rowHeight + gap;
      rowHeight = Scalar{0};
    } else {
      cursorX += cellWidth + gap;
    }
  }
}

void LayoutEngine::positionAbsolute(LayoutNode* node) {
  const auto& box = node->style.box;
  LayoutNode* parent = node->parent;
  const Rect reference = parent == nullptr ? Rect{0, 0, viewport_.x, viewport_.y} : parent->content;
  resolveEdges(node, reference.size());
  Scalar width = box.width.isAuto() ? Scalar{0} : box.width.resolve(reference.width, viewport_);
  Scalar height = box.height.isAuto() ? Scalar{0} : box.height.resolve(reference.height, viewport_);
  Scalar x = reference.x;
  Scalar y = reference.y;
  if (!box.left.isAuto()) x = reference.x + box.left.resolve(reference.width, viewport_);
  else if (!box.right.isAuto()) x = reference.right() - box.right.resolve(reference.width, viewport_) - width;
  if (!box.top.isAuto()) y = reference.y + box.top.resolve(reference.height, viewport_);
  else if (!box.bottom.isAuto()) y = reference.bottom() - box.bottom.resolve(reference.height, viewport_) - height;
  if (!box.x.isAuto()) x = box.x.resolve(viewport_.x, viewport_);
  if (!box.y.isAuto()) y = box.y.resolve(viewport_.y, viewport_);
  if (box.width.isAuto() && !box.left.isAuto() && !box.right.isAuto()) {
    width = reference.right() - box.right.resolve(reference.width, viewport_) - x;
  }
  if (box.height.isAuto() && !box.top.isAuto() && !box.bottom.isAuto()) {
    height = reference.bottom() - box.bottom.resolve(reference.height, viewport_) - y;
  }
  if (box.width.isAuto()) width = measureNode(node, reference.size()).x;
  if (box.height.isAuto()) height = measureNode(node, reference.size()).y;
  node->frame = Rect{x, y, width, height};
  node->absolute = true;
  node->positioned = true;
  computeContentBox(node);
  layoutChildren(node, node->content.size());
}

LayoutNode* LayoutEngine::hitTest(const Vec2& point) const {
  for (auto iterator = flat_.rbegin(); iterator != flat_.rend(); ++iterator) {
    LayoutNode* node = *iterator;
    if (!node->visible || !node->style.paint.pointerEvents) continue;
    if (!node->frame.contains(point)) continue;
    return node;
  }
  return nullptr;
}

std::vector<LayoutNode*> LayoutEngine::hitTestAll(const Vec2& point) const {
  std::vector<LayoutNode*> out;
  for (auto iterator = flat_.rbegin(); iterator != flat_.rend(); ++iterator) {
    LayoutNode* node = *iterator;
    if (!node->visible || !node->style.paint.pointerEvents) continue;
    if (!node->frame.contains(point)) continue;
    out.push_back(node);
  }
  return out;
}

LayoutNode* LayoutEngine::bySource(const Node* node) const {
  const auto iterator = index_.find(node);
  return iterator == index_.end() ? nullptr : iterator->second;
}

LayoutNode* LayoutEngine::bySelector(const GameDocument& document, const std::string& selector) const {
  const Node* node = document.query(selector);
  return node == nullptr ? nullptr : bySource(node);
}

}
