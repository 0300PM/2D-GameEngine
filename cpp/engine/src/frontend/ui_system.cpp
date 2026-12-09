#include "b2d/frontend/ui_system.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

UiAnchor UiAnchor::preset(UiAnchorPreset value) {
  UiAnchor anchor;
  switch (value) {
    case UiAnchorPreset::TopLeft: anchor.minimum = Vec2{0, 0}; anchor.maximum = Vec2{0, 0}; anchor.pivot = Vec2{0, 0}; break;
    case UiAnchorPreset::TopCenter: anchor.minimum = Vec2{0.5f, 0}; anchor.maximum = Vec2{0.5f, 0}; anchor.pivot = Vec2{0.5f, 0}; break;
    case UiAnchorPreset::TopRight: anchor.minimum = Vec2{1, 0}; anchor.maximum = Vec2{1, 0}; anchor.pivot = Vec2{1, 0}; break;
    case UiAnchorPreset::MiddleLeft: anchor.minimum = Vec2{0, 0.5f}; anchor.maximum = Vec2{0, 0.5f}; anchor.pivot = Vec2{0, 0.5f}; break;
    case UiAnchorPreset::Center: anchor.minimum = Vec2{0.5f, 0.5f}; anchor.maximum = Vec2{0.5f, 0.5f}; anchor.pivot = Vec2{0.5f, 0.5f}; break;
    case UiAnchorPreset::MiddleRight: anchor.minimum = Vec2{1, 0.5f}; anchor.maximum = Vec2{1, 0.5f}; anchor.pivot = Vec2{1, 0.5f}; break;
    case UiAnchorPreset::BottomLeft: anchor.minimum = Vec2{0, 1}; anchor.maximum = Vec2{0, 1}; anchor.pivot = Vec2{0, 1}; break;
    case UiAnchorPreset::BottomCenter: anchor.minimum = Vec2{0.5f, 1}; anchor.maximum = Vec2{0.5f, 1}; anchor.pivot = Vec2{0.5f, 1}; break;
    case UiAnchorPreset::BottomRight: anchor.minimum = Vec2{1, 1}; anchor.maximum = Vec2{1, 1}; anchor.pivot = Vec2{1, 1}; break;
    case UiAnchorPreset::StretchHorizontal: anchor.minimum = Vec2{0, 0.5f}; anchor.maximum = Vec2{1, 0.5f}; anchor.pivot = Vec2{0.5f, 0.5f}; break;
    case UiAnchorPreset::StretchVertical: anchor.minimum = Vec2{0.5f, 0}; anchor.maximum = Vec2{0.5f, 1}; anchor.pivot = Vec2{0.5f, 0.5f}; break;
    case UiAnchorPreset::Stretch: anchor.minimum = Vec2{0, 0}; anchor.maximum = Vec2{1, 1}; anchor.pivot = Vec2{0.5f, 0.5f}; break;
  }
  return anchor;
}

UiAnchor UiAnchor::absolute(Scalar x, Scalar y, Scalar width, Scalar height) {
  UiAnchor anchor = preset(UiAnchorPreset::TopLeft);
  anchor.offsetMin = Vec2{x, y};
  anchor.offsetMax = Vec2{x + width, y + height};
  return anchor;
}

Rect UiAnchor::resolve(const Rect& parent) const {
  const Scalar x0 = parent.x + parent.width * minimum.x + offsetMin.x;
  const Scalar y0 = parent.y + parent.height * minimum.y + offsetMin.y;
  const Scalar x1 = parent.x + parent.width * maximum.x + offsetMax.x;
  const Scalar y1 = parent.y + parent.height * maximum.y + offsetMax.y;
  const Scalar width = x1 - x0;
  const Scalar height = y1 - y0;
  return Rect{x0 - width * pivot.x + width * pivot.x, y0, width, height};
}

Scalar UiScaleSettings::factor(const Vec2& resolution) const {
  if (referenceResolution.x <= Scalar{0} || referenceResolution.y <= Scalar{0}) return Scalar{1};
  const Scalar widthRatio = resolution.x / referenceResolution.x;
  const Scalar heightRatio = resolution.y / referenceResolution.y;
  Scalar result = Scalar{1};
  if (matchWidth && matchHeight) {
    result = widthRatio < heightRatio ? widthRatio : heightRatio;
  } else if (matchWidth) {
    result = widthRatio;
  } else if (matchHeight) {
    result = heightRatio;
  } else {
    result = widthRatio < heightRatio ? widthRatio : heightRatio;
  }
  if (integerScale) result = std::floor(result);
  if (result < minimumScale) result = minimumScale;
  if (result > maximumScale) result = maximumScale;
  return result;
}

Rect UiScaleSettings::virtualViewport(const Vec2& resolution) const {
  const Scalar scaleValue = factor(resolution);
  const Scalar width = resolution.x / scaleValue;
  const Scalar height = resolution.y / scaleValue;
  return Rect{0, 0, width, height};
}

UiTheme UiTheme::dark() {
  UiTheme theme;
  theme.name = "dark";
  return theme;
}

UiTheme UiTheme::light() {
  UiTheme theme;
  theme.name = "light";
  theme.panel = Color{0.94f, 0.95f, 0.97f, 0.96f};
  theme.panelBorder = Color{0.78f, 0.81f, 0.86f, 1.0f};
  theme.button = Color{0.88f, 0.90f, 0.94f, 1.0f};
  theme.buttonHover = Color{0.80f, 0.86f, 0.95f, 1.0f};
  theme.buttonPressed = Color{0.70f, 0.78f, 0.90f, 1.0f};
  theme.buttonDisabled = Color{0.85f, 0.86f, 0.88f, 1.0f};
  theme.text = Color{0.10f, 0.12f, 0.16f, 1.0f};
  theme.textMuted = Color{0.40f, 0.44f, 0.50f, 1.0f};
  theme.accent = Color{0.16f, 0.45f, 0.86f, 1.0f};
  theme.overlay = Color{0.0f, 0.0f, 0.0f, 0.35f};
  return theme;
}

UiTheme UiTheme::neon() {
  UiTheme theme;
  theme.name = "neon";
  theme.panel = Color{0.04f, 0.02f, 0.10f, 0.94f};
  theme.panelBorder = Color{0.42f, 0.16f, 0.86f, 1.0f};
  theme.button = Color{0.12f, 0.04f, 0.26f, 1.0f};
  theme.buttonHover = Color{0.24f, 0.08f, 0.48f, 1.0f};
  theme.buttonPressed = Color{0.08f, 0.02f, 0.18f, 1.0f};
  theme.text = Color{0.85f, 0.95f, 1.0f, 1.0f};
  theme.textMuted = Color{0.55f, 0.60f, 0.85f, 1.0f};
  theme.accent = Color{0.20f, 0.95f, 0.95f, 1.0f};
  theme.health = Color{1.0f, 0.24f, 0.55f, 1.0f};
  theme.mana = Color{0.28f, 0.72f, 1.0f, 1.0f};
  return theme;
}

Scalar UiBarState::normalized() const {
  if (maximum <= Scalar{0}) return Scalar{0};
  return clamp01(displayed / maximum);
}

void UiBarState::setMaximum(Scalar newMaximum) {
  const Scalar clamped = newMaximum <= Scalar{0} ? Scalar{1} : newMaximum;
  const Scalar ratio = maximum > Scalar{0} ? displayed / maximum : Scalar{1};
  maximum = clamped;
  displayed = ratio * clamped;
  if (value > clamped) value = clamped;
}

void UiBarState::setValue(Scalar newValue) {
  const Scalar previousMaximum = maximum;
  const Scalar clamped = newValue < Scalar{0} ? Scalar{0} : (newValue > previousMaximum ? previousMaximum : newValue);
  value = clamped;
  if (smoothing <= Scalar{0} || displayed > previousMaximum) displayed = clamped;
}

void UiBarState::update(Scalar deltaTime) {
  if (smoothing <= Scalar{0}) {
    displayed = value;
    return;
  }
  const Scalar step = smoothing * deltaTime;
  const Scalar difference = value - displayed;
  if (difference > step) {
    displayed += step;
  } else if (difference < -step) {
    displayed -= step;
  } else {
    displayed = value;
  }
}

void UiDocument::setResolution(const Vec2& resolution) {
  resolution_ = resolution;
  uiScale_ = scale_.factor(resolution);
  if (!rootEnsured_) {
    rootEnsured_ = true;
    UiWidget rootWidget;
    rootWidget.id = root_;
    rootWidget.kind = UiWidgetKind::Panel;
    rootWidget.anchor = UiAnchor::absolute(0, 0, resolution.x, resolution.y);
    widgets_[root_] = rootWidget;
    if (std::find(order_.begin(), order_.end(), root_) == order_.end()) order_.push_back(root_);
  }
  layout();
}

std::string UiDocument::add(const UiWidget& widget) {
  if (widget.id.empty()) return {};
  if (widgets_.find(widget.id) == widgets_.end()) order_.push_back(widget.id);
  widgets_[widget.id] = widget;
  if (!widget.parent.empty()) {
    const auto parent = widgets_.find(widget.parent);
    if (parent != widgets_.end()) {
      auto& children = parent->second.children;
      if (std::find(children.begin(), children.end(), widget.id) == children.end()) children.push_back(widget.id);
    }
  }
  return widget.id;
}

std::string UiDocument::addPanel(const std::string& id, const std::string& parent, const UiAnchor& anchor) {
  UiWidget widget;
  widget.id = id;
  widget.parent = parent;
  widget.kind = UiWidgetKind::Panel;
  widget.anchor = anchor;
  widget.style.background = theme_.panel;
  widget.style.border = theme_.panelBorder;
  widget.style.borderWidth = Scalar{1};
  widget.style.cornerRadius = theme_.cornerRadius;
  widget.style.padding = theme_.padding;
  return add(widget);
}

std::string UiDocument::addLabel(const std::string& id, const std::string& parent, const std::string& text, const UiAnchor& anchor) {
  UiWidget widget;
  widget.id = id;
  widget.parent = parent;
  widget.kind = UiWidgetKind::Label;
  widget.anchor = anchor;
  widget.text = text;
  widget.interactable = false;
  widget.style.foreground = theme_.text;
  return add(widget);
}

std::string UiDocument::addButton(const std::string& id, const std::string& parent, const std::string& text, const UiAnchor& anchor) {
  UiWidget widget;
  widget.id = id;
  widget.parent = parent;
  widget.kind = UiWidgetKind::Button;
  widget.anchor = anchor;
  widget.text = text;
  widget.style.background = theme_.button;
  widget.style.foreground = theme_.text;
  widget.style.cornerRadius = theme_.cornerRadius;
  return add(widget);
}

std::string UiDocument::addImage(const std::string& id, const std::string& parent, const std::string& textureId, const UiAnchor& anchor) {
  UiWidget widget;
  widget.id = id;
  widget.parent = parent;
  widget.kind = UiWidgetKind::Image;
  widget.anchor = anchor;
  widget.textureId = textureId;
  widget.interactable = false;
  return add(widget);
}

std::string UiDocument::addBar(const std::string& id, const std::string& parent, const UiAnchor& anchor) {
  UiWidget widget;
  widget.id = id;
  widget.parent = parent;
  widget.kind = UiWidgetKind::Bar;
  widget.anchor = anchor;
  widget.interactable = false;
  widget.style.drawBackground = false;
  widget.bar.fill = theme_.health;
  widget.bar.displayed = widget.bar.value;
  return add(widget);
}

bool UiDocument::remove(const std::string& id) {
  const auto found = widgets_.find(id);
  if (found == widgets_.end()) return false;
  for (const std::string& child : found->second.children) (void)remove(child);
  const std::string parent = found->second.parent;
  if (!parent.empty()) {
    const auto parentWidget = widgets_.find(parent);
    if (parentWidget != widgets_.end()) {
      auto& children = parentWidget->second.children;
      children.erase(std::remove(children.begin(), children.end(), id), children.end());
    }
  }
  widgets_.erase(found);
  order_.erase(std::remove(order_.begin(), order_.end(), id), order_.end());
  return true;
}

void UiDocument::clear() {
  widgets_.clear();
  order_.clear();
  rootEnsured_ = false;
  hovered_.clear();
  pressed_.clear();
  focused_.clear();
}

bool UiDocument::has(const std::string& id) const { return widgets_.find(id) != widgets_.end(); }

UiWidget* UiDocument::widget(const std::string& id) {
  const auto found = widgets_.find(id);
  return found == widgets_.end() ? nullptr : &found->second;
}

const UiWidget* UiDocument::widget(const std::string& id) const {
  const auto found = widgets_.find(id);
  return found == widgets_.end() ? nullptr : &found->second;
}

std::vector<std::string> UiDocument::ids() const { return order_; }

void UiDocument::setRoot(const std::string& id) {
  if (widgets_.find(id) != widgets_.end()) root_ = id;
}

void UiDocument::setVisible(const std::string& id, bool visible) {
  UiWidget* target = widget(id);
  if (target != nullptr) target->visible = visible;
}

bool UiDocument::visible(const std::string& id) const {
  const UiWidget* target = widget(id);
  return target != nullptr && target->visible;
}

void UiDocument::setEnabled(const std::string& id, bool enabled) {
  UiWidget* target = widget(id);
  if (target != nullptr) target->enabled = enabled;
}

bool UiDocument::enabled(const std::string& id) const {
  const UiWidget* target = widget(id);
  return target != nullptr && target->enabled;
}

void UiDocument::setText(const std::string& id, const std::string& text) {
  UiWidget* target = widget(id);
  if (target != nullptr) target->text = text;
}

std::string UiDocument::text(const std::string& id) const {
  const UiWidget* target = widget(id);
  return target == nullptr ? std::string{} : target->text;
}

void UiDocument::setBarValue(const std::string& id, Scalar value) {
  UiWidget* target = widget(id);
  if (target != nullptr) target->bar.setValue(value);
}

Scalar UiDocument::barValue(const std::string& id) const {
  const UiWidget* target = widget(id);
  return target == nullptr ? Scalar{0} : target->bar.value;
}

void UiDocument::setOpacity(const std::string& id, Scalar opacity) {
  UiWidget* target = widget(id);
  if (target != nullptr) target->opacity = clamp01(opacity);
}

void UiDocument::setAnchor(const std::string& id, const UiAnchor& anchor) {
  UiWidget* target = widget(id);
  if (target != nullptr) {
    target->anchor = anchor;
    layout();
  }
}

void UiDocument::setLayer(const std::string& id, int layer) {
  UiWidget* target = widget(id);
  if (target != nullptr) target->layer = layer;
}

void UiDocument::layout() {
  const Rect viewport = scale_.virtualViewport(resolution_);
  const auto root = widgets_.find(root_);
  if (root != widgets_.end()) {
    root->second.absolute = viewport;
    root->second.rect = viewport;
    for (const std::string& child : root->second.children) {
      const auto found = widgets_.find(child);
      if (found != widgets_.end()) layoutWidget(found->second, viewport, root->second.visible);
    }
  }
  for (auto& entry : widgets_) {
    if (entry.second.parent.empty() && entry.first != root_) {
      entry.second.absolute = Rect{viewport.x + entry.second.rect.x, viewport.y + entry.second.rect.y, entry.second.rect.width,
                                   entry.second.rect.height};
    }
  }
}

void UiDocument::layoutWidget(UiWidget& target, const Rect& parent, bool parentVisible) {
  target.absolute = target.anchor.resolve(parent);
  target.rect = Rect{target.absolute.x - parent.x, target.absolute.y - parent.y, target.absolute.width, target.absolute.height};
  const bool visible = parentVisible && target.visible;
  if (target.layout == UiLayoutMode::Vertical || target.layout == UiLayoutMode::Horizontal || target.layout == UiLayoutMode::Grid) {
    const Scalar padding = resolvePadding(target);
    Scalar cursorX = target.absolute.x + padding;
    Scalar cursorY = target.absolute.y + padding;
    const Scalar available = target.layout == UiLayoutMode::Horizontal ? target.absolute.width - padding * Scalar{2}
                                                                       : target.absolute.height - padding * Scalar{2};
    int column = 0;
    for (const std::string& child : target.children) {
      const auto found = widgets_.find(child);
      if (found == widgets_.end()) continue;
      UiWidget& item = found->second;
      if (target.layout == UiLayoutMode::Vertical) {
        item.anchor = UiAnchor::absolute(cursorX - target.absolute.x, cursorY - target.absolute.y, item.rect.width, item.rect.height);
        cursorY += item.rect.height + target.layoutSpacing;
      } else if (target.layout == UiLayoutMode::Horizontal) {
        item.anchor = UiAnchor::absolute(cursorX - target.absolute.x, cursorY - target.absolute.y, item.rect.width, item.rect.height);
        cursorX += item.rect.width + target.layoutSpacing;
      } else {
        const Scalar cellWidth = target.layoutCell.x > Scalar{0} ? target.layoutCell.x : item.rect.width;
        const Scalar cellHeight = target.layoutCell.y > Scalar{0} ? target.layoutCell.y : item.rect.height;
        const int perRow = cellWidth > Scalar{0} ? static_cast<int>((target.absolute.width - padding * Scalar{2} + target.layoutSpacing) / (cellWidth + target.layoutSpacing)) : 1;
        if (perRow > 0 && column > 0 && column % perRow == 0) {
          cursorX = target.absolute.x + padding;
          cursorY += cellHeight + target.layoutSpacing;
        }
        item.anchor = UiAnchor::absolute(cursorX - target.absolute.x, cursorY - target.absolute.y, cellWidth, cellHeight);
        cursorX += cellWidth + target.layoutSpacing;
        ++column;
      }
      layoutWidget(item, target.absolute, visible);
    }
    (void)available;
    return;
  }
  for (const std::string& child : target.children) {
    const auto found = widgets_.find(child);
    if (found != widgets_.end()) layoutWidget(found->second, target.absolute, visible);
  }
}

void UiDocument::update(Scalar deltaTime) {
  for (const std::string& id : order_) {
    const auto found = widgets_.find(id);
    if (found != widgets_.end() && found->second.kind == UiWidgetKind::Bar) found->second.bar.update(deltaTime);
  }
  layout();
}

void UiDocument::collectDrawOrder(const std::string& id, std::vector<const UiWidget*>& order) const {
  const UiWidget* target = widget(id);
  if (target == nullptr || !target->visible) return;
  order.push_back(target);
  std::vector<const UiWidget*> children;
  for (const std::string& child : target->children) {
    const UiWidget* found = widget(child);
    if (found != nullptr && found->visible) children.push_back(found);
  }
  std::stable_sort(children.begin(), children.end(), [](const UiWidget* left, const UiWidget* right) {
    if (left->layer != right->layer) return left->layer < right->layer;
    return left->zIndex < right->zIndex;
  });
  for (const UiWidget* child : children) collectDrawOrder(child->id, order);
}

void UiDocument::draw(DrawList& list) const {
  drawCalls_ = 0;
  std::vector<const UiWidget*> order;
  collectDrawOrder(root_, order);
  for (const UiWidget* target : order) drawWidget(list, *target);
}

void UiDocument::drawWidget(DrawList& list, const UiWidget& target) const {
  if (target.absolute.width <= Scalar{0} || target.absolute.height <= Scalar{0}) return;
  if (target.opacity <= Scalar{0}) return;
  switch (target.kind) {
    case UiWidgetKind::Panel: {
      if (!target.style.drawBackground) break;
      const Color background = resolveBackground(target);
      const Scalar radius = resolveRadius(target);
      if (radius > Scalar{0}) {
        list.roundRect(target.absolute, radius, background);
      } else {
        list.rect(target.absolute, background);
      }
      if (target.style.borderWidth > Scalar{0}) {
        Color border = target.style.border;
        border.a *= target.opacity;
        list.rect(target.absolute, border);
      }
      ++drawCalls_;
      break;
    }
    case UiWidgetKind::Button: {
      const Color background = resolveBackground(target);
      const Scalar radius = resolveRadius(target);
      if (radius > Scalar{0}) {
        list.roundRect(target.absolute, radius, background);
      } else {
        list.rect(target.absolute, background);
      }
      ++drawCalls_;
      TextStyle style;
      style.fontId = theme_.fontId;
      style.fontSize = resolveFontSize(target);
      style.color = target.style.foreground;
      style.color.a *= target.opacity;
      style.align = 1;
      const Vec2 textPosition{target.absolute.x + target.absolute.width * Scalar{0.5f},
                              target.absolute.y + target.absolute.height * Scalar{0.5f} - style.fontSize * Scalar{0.5f}};
      list.text(target.text, textPosition, style);
      ++drawCalls_;
      break;
    }
    case UiWidgetKind::Label: {
      TextStyle style;
      style.fontId = theme_.fontId;
      style.fontSize = resolveFontSize(target);
      style.color = target.style.foreground;
      style.color.a *= target.opacity;
      list.text(target.text, Vec2{target.absolute.x, target.absolute.y}, style);
      ++drawCalls_;
      break;
    }
    case UiWidgetKind::Image: {
      if (target.textureId.empty()) break;
      Transform transform;
      transform.position = Vec2{target.absolute.x + target.absolute.width * Scalar{0.5f}, target.absolute.y + target.absolute.height * Scalar{0.5f}};
      transform.scale = Vec2{target.absolute.width, target.absolute.height};
      Color tint = target.style.foreground;
      tint.a *= target.opacity;
      list.sprite(target.textureId, transform, Rect{-0.5f, -0.5f, 1.0f, 1.0f}, tint);
      ++drawCalls_;
      break;
    }
    case UiWidgetKind::Bar: {
      const Scalar padding = resolveRadius(target);
      Color background = target.bar.background;
      background.a *= target.opacity;
      list.roundRect(target.absolute, padding, background);
      const Scalar ratio = target.bar.normalized();
      Rect fill = target.absolute;
      if (target.bar.vertical) {
        fill.height = target.absolute.height * ratio;
        fill.y = target.absolute.y + target.absolute.height - fill.height;
      } else {
        fill.width = target.absolute.width * ratio;
      }
      if (fill.width > Scalar{0} && fill.height > Scalar{0}) {
        Color fillColor = target.bar.fill;
        fillColor.a *= target.opacity;
        list.roundRect(fill, padding, fillColor);
      }
      if (target.bar.showLabel && !target.bar.label.empty()) {
        TextStyle style;
        style.fontId = theme_.fontId;
        style.fontSize = resolveFontSize(target) * Scalar{0.8f};
        style.color = theme_.text;
        style.align = 1;
        list.text(target.bar.label, Vec2{target.absolute.x + target.absolute.width * Scalar{0.5f},
                                         target.absolute.y + target.absolute.height * Scalar{0.5f} - style.fontSize * Scalar{0.5f}},
                  style);
      }
      drawCalls_ += 2;
      break;
    }
    default: break;
  }
}

Color UiDocument::resolveBackground(const UiWidget& target) const {
  Color background = target.style.background;
  if (target.kind == UiWidgetKind::Button) {
    if (!target.enabled) {
      background = theme_.buttonDisabled;
    } else if (target.pressed) {
      background = theme_.buttonPressed;
    } else if (target.hovered || target.focused) {
      background = theme_.buttonHover;
    }
  }
  background.a *= target.opacity;
  return background;
}

Scalar UiDocument::resolveRadius(const UiWidget& target) const { return target.style.cornerRadius >= Scalar{0} ? target.style.cornerRadius : theme_.cornerRadius; }

Scalar UiDocument::resolvePadding(const UiWidget& target) const { return target.style.padding >= Scalar{0} ? target.style.padding : theme_.padding; }

Scalar UiDocument::resolveFontSize(const UiWidget& target) const { return target.style.fontSize > Scalar{0} ? target.style.fontSize : theme_.fontSize; }

Rect UiDocument::absoluteRect(const std::string& id) const {
  const UiWidget* target = widget(id);
  return target == nullptr ? Rect{} : target->absolute;
}

std::string UiDocument::hitTest(const Vec2& point) const {
  std::vector<const UiWidget*> order;
  collectDrawOrder(root_, order);
  for (auto it = order.rbegin(); it != order.rend(); ++it) {
    const UiWidget& target = **it;
    if (!target.interactable || !target.enabled) continue;
    const Rect box = target.absolute;
    if (point.x < box.x || point.y < box.y || point.x > box.x + box.width || point.y > box.y + box.height) continue;
    return target.id;
  }
  return {};
}

bool UiDocument::handlePointer(const Vec2& position, bool down, bool pressed, bool released) {
  const Vec2 local = position * (Scalar{1} / (uiScale_ > Scalar{0} ? uiScale_ : Scalar{1}));
  const std::string hit = hitTest(local);
  if (hit != hovered_) {
    const auto previous = widgets_.find(hovered_);
    if (previous != widgets_.end()) previous->second.hovered = false;
    const auto current = widgets_.find(hit);
    if (current != widgets_.end()) current->second.hovered = true;
    hovered_ = hit;
    if (!hit.empty() && onHover_) onHover_(hit);
  }
  if (pressed && !hit.empty()) {
    pressed_ = hit;
    const auto current = widgets_.find(hit);
    if (current != widgets_.end()) current->second.pressed = true;
    if (focused_ != hit) {
      const auto previous = widgets_.find(focused_);
      if (previous != widgets_.end()) previous->second.focused = false;
      const auto now = widgets_.find(hit);
      if (now != widgets_.end()) now->second.focused = true;
      focused_ = hit;
      if (onFocus_) onFocus_(hit);
    }
    return true;
  }
  if (released) {
    const auto current = widgets_.find(pressed_);
    if (current != widgets_.end()) {
      current->second.pressed = false;
      const bool activated = pressed_ == hit;
      const UiWidgetKind kind = current->second.kind;
      const std::string id = pressed_;
      pressed_.clear();
      if (activated) {
        if (kind == UiWidgetKind::Button && onButton_) onButton_(id);
        if (kind == UiWidgetKind::Toggle) {
          current->second.toggled = !current->second.toggled;
          if (onValueChange_) onValueChange_(id, current->second.toggled ? Scalar{1} : Scalar{0});
        }
        if (kind == UiWidgetKind::Slider && onValueChange_) {
          const Rect box = current->second.absolute;
          const Scalar ratio = box.width > Scalar{0} ? clamp01((local.x - box.x) / box.width) : Scalar{0};
          current->second.bar.value = ratio;
          onValueChange_(id, ratio);
        }
      }
      return activated;
    }
    (void)down;
  }
  return !hit.empty();
}

bool UiDocument::handleKey(KeyCode key) {
  if (key != KeyCode::Tab) return false;
  std::vector<std::string> focusable;
  for (const std::string& id : order_) {
    const UiWidget* target = widget(id);
    if (target != nullptr && target->interactable && target->enabled && target->visible) focusable.push_back(id);
  }
  if (focusable.empty()) return false;
  auto found = std::find(focusable.begin(), focusable.end(), focused_);
  std::size_t next = 0;
  if (found == focusable.end()) {
    next = 0;
  } else {
    next = static_cast<std::size_t>(found - focusable.begin()) + 1;
    if (next >= focusable.size()) next = 0;
  }
  const auto previous = widgets_.find(focused_);
  if (previous != widgets_.end()) previous->second.focused = false;
  focused_ = focusable[next];
  const auto current = widgets_.find(focused_);
  if (current != widgets_.end()) current->second.focused = true;
  if (onFocus_) onFocus_(focused_);
  return true;
}

std::size_t UiDocument::visibleCount() const {
  std::size_t total = 0;
  for (const auto& entry : widgets_) {
    if (entry.second.visible) ++total;
  }
  return total;
}

void Hud::build(const UiTheme& theme) {
  if (document_ == nullptr) return;
  document_->setTheme(theme);
  UiWidget root;
  root.id = rootId_;
  root.kind = UiWidgetKind::Panel;
  root.anchor = UiAnchor::preset(UiAnchorPreset::Stretch);
  root.style.drawBackground = false;
  root.interactable = false;
  (void)document_->add(root);
  document_->setRoot(rootId_);
  entries_.clear();
}

void Hud::addStat(const std::string& id, const std::string& label, const Color& color) {
  if (document_ == nullptr) return;
  const Scalar offset = Scalar{24} + static_cast<Scalar>(entries_.size()) * Scalar{44};
  const std::string panelId = rootId_ + "." + id;
  UiAnchor anchor = UiAnchor::absolute(24, offset, 280, 32);
  (void)document_->addPanel(panelId, rootId_, anchor);
  document_->widget(panelId)->style.drawBackground = false;
  document_->widget(panelId)->style.borderWidth = Scalar{0};
  (void)document_->addLabel(panelId + ".label", panelId, label, UiAnchor::absolute(0, -2, 80, 20));
  UiWidget barWidget;
  barWidget.id = panelId + ".bar";
  barWidget.parent = panelId;
  barWidget.kind = UiWidgetKind::Bar;
  barWidget.anchor = UiAnchor::absolute(84, 8, 190, 16);
  barWidget.bar.fill = color;
  barWidget.bar.maximum = Scalar{1};
  barWidget.bar.value = Scalar{1};
  barWidget.bar.displayed = Scalar{1};
  barWidget.interactable = false;
  (void)document_->add(barWidget);
  HudEntry entry;
  entry.id = id;
  entry.label = label;
  entry.color = color;
  entries_.push_back(entry);
}

void Hud::setStat(const std::string& id, Scalar value, Scalar maximum) {
  if (document_ == nullptr) return;
  for (HudEntry& entry : entries_) {
    if (entry.id != id) continue;
    entry.value = value;
    entry.maximum = maximum;
    UiWidget* bar = document_->widget(rootId_ + "." + id + ".bar");
    if (bar != nullptr) {
      bar->bar.maximum = maximum <= Scalar{0} ? Scalar{1} : maximum;
      bar->bar.setValue(value);
    }
    return;
  }
}

Scalar Hud::stat(const std::string& id) const {
  for (const HudEntry& entry : entries_) {
    if (entry.id == id) return entry.value;
  }
  return Scalar{0};
}

void Hud::setHealth(Scalar value, Scalar maximum) { setStat("health", value, maximum); }

Scalar Hud::health() const { return stat("health"); }

void Hud::setMana(Scalar value, Scalar maximum) { setStat("mana", value, maximum); }

Scalar Hud::mana() const { return stat("mana"); }

void Hud::setStamina(Scalar value, Scalar maximum) { setStat("stamina", value, maximum); }

Scalar Hud::stamina() const { return stat("stamina"); }

void Hud::setText(const std::string& id, const std::string& text) {
  if (document_ != nullptr) document_->setText(rootId_ + "." + id, text);
}

void Hud::setVisible(bool visible) {
  if (document_ != nullptr) document_->setVisible(rootId_, visible);
}

bool Hud::visible() const { return document_ != nullptr && document_->visible(rootId_); }

void Hud::update(Scalar deltaTime) {
  if (document_ == nullptr) return;
  for (const HudEntry& entry : entries_) {
    UiWidget* bar = document_->widget(rootId_ + "." + entry.id + ".bar");
    if (bar == nullptr) continue;
    bar->bar.update(deltaTime);
  }
}

void Hud::draw(DrawList& list) const {
  if (document_ != nullptr) document_->draw(list);
}

void GameMenu::build(const std::string& title, const std::vector<MenuItem>& items, const UiTheme& theme) {
  if (document_ == nullptr) return;
  items_ = items;
  title_ = title;
  document_->setTheme(theme);
  const std::string overlayId = "menu.overlay";
  UiWidget overlay;
  overlay.id = overlayId;
  overlay.kind = UiWidgetKind::Panel;
  overlay.anchor = UiAnchor::preset(UiAnchorPreset::Stretch);
  overlay.style.background = theme.overlay;
  overlay.visible = false;
  overlay.layer = 100;
  (void)document_->add(overlay);

  const std::string panelId = "menu.panel";
  (void)document_->addPanel(panelId, overlayId, UiAnchor::absolute(-220, -200, 440, 400));
  document_->widget(panelId)->anchor = [] {
    UiAnchor anchor = UiAnchor::preset(UiAnchorPreset::Center);
    anchor.offsetMin = Vec2{-220, -200};
    anchor.offsetMax = Vec2{220, 200};
    anchor.pivot = Vec2{0, 0};
    return anchor;
  }();
  (void)document_->addLabel(panelId + ".title", panelId, title, [&] {
    UiAnchor anchor = UiAnchor::preset(UiAnchorPreset::TopCenter);
    anchor.offsetMin = Vec2{0, 24};
    anchor.offsetMax = Vec2{0, 64};
    anchor.pivot = Vec2{0.5f, 0};
    return anchor;
  }());
  document_->widget(panelId + ".title")->style.fontSize = Scalar{32};

  for (std::size_t index = 0; index < items_.size(); ++index) {
    const std::string buttonId = "menu.item." + items_[index].id;
    (void)document_->addButton(buttonId, panelId, items_[index].label, [&] {
      UiAnchor anchor = UiAnchor::preset(UiAnchorPreset::TopCenter);
      const Scalar y = 96 + static_cast<Scalar>(index) * 56;
      anchor.offsetMin = Vec2{0, y};
      anchor.offsetMax = Vec2{0, y + 44};
      anchor.pivot = Vec2{0.5f, 0};
      return anchor;
    }());
    document_->widget(buttonId)->data["action"] = std::to_string(static_cast<int>(items_[index].action));
  }
  selection_ = 0;
  refreshSelection();
}

void GameMenu::open() {
  if (document_ == nullptr) return;
  open_ = true;
  document_->setVisible("menu.overlay", true);
  document_->layout();
  refreshSelection();
}

void GameMenu::close() {
  if (document_ == nullptr) return;
  open_ = false;
  document_->setVisible("menu.overlay", false);
}

void GameMenu::toggle() {
  if (open_) {
    close();
  } else {
    open();
  }
}

void GameMenu::select(int index) {
  if (items_.empty()) return;
  selection_ = index < 0 ? 0 : (index >= static_cast<int>(items_.size()) ? static_cast<int>(items_.size()) - 1 : index);
  refreshSelection();
}

void GameMenu::selectNext() {
  if (items_.empty()) return;
  selection_ = (selection_ + 1) % static_cast<int>(items_.size());
  refreshSelection();
}

void GameMenu::selectPrevious() {
  if (items_.empty()) return;
  selection_ = (selection_ - 1 + static_cast<int>(items_.size())) % static_cast<int>(items_.size());
  refreshSelection();
}

void GameMenu::setEnabled(const std::string& id, bool enabled) {
  for (MenuItem& item : items_) {
    if (item.id != id) continue;
    item.enabled = enabled;
    if (document_ != nullptr) document_->setEnabled("menu.item." + id, enabled);
  }
}

MenuAction GameMenu::activate() {
  if (items_.empty() || selection_ < 0 || selection_ >= static_cast<int>(items_.size())) return MenuAction::None;
  const MenuItem& item = items_[static_cast<std::size_t>(selection_)];
  if (!item.enabled) return MenuAction::None;
  if (onAction_) onAction_(item.action, item.id);
  if (item.action == MenuAction::Resume || item.action == MenuAction::Quit) close();
  return item.action;
}

void GameMenu::handleInput(const InputSystem& input) {
  if (!open_) return;
  if (input.actionPressed("MenuUp") || input.manager().isKeyPressed(KeyCode::ArrowUp)) selectPrevious();
  if (input.actionPressed("MenuDown") || input.manager().isKeyPressed(KeyCode::ArrowDown)) selectNext();
  if (input.manager().isKeyPressed(confirmKey_) || input.actionPressed("MenuConfirm")) (void)activate();
  if (input.manager().isKeyPressed(KeyCode::Escape) || input.actionPressed("MenuCancel")) close();
}

void GameMenu::draw(DrawList& list) const {
  if (!open_ || document_ == nullptr) return;
  document_->draw(list);
}

void GameMenu::refreshSelection() {
  if (document_ == nullptr) return;
  for (std::size_t index = 0; index < items_.size(); ++index) {
    UiWidget* button = document_->widget("menu.item." + items_[index].id);
    if (button == nullptr) continue;
    button->focused = static_cast<int>(index) == selection_;
    button->style.foreground = static_cast<int>(index) == selection_ ? document_->theme().accent : document_->theme().text;
  }
}

void UiSystem::setResolution(const Vec2& resolution) {
  if (document_ != nullptr) document_->setResolution(resolution);
}

void UiSystem::setTheme(const UiTheme& theme) {
  if (document_ != nullptr) document_->setTheme(theme);
}

void UiSystem::update(Scalar deltaTime) {
  if (document_ != nullptr) document_->update(deltaTime);
  if (hud_ != nullptr) hud_->update(deltaTime);
}

void UiSystem::draw(DrawList& list) const {
  if (document_ != nullptr) document_->draw(list);
}

bool UiSystem::processInput(const Vec2& pointer, bool down, bool pressed, bool released) {
  (void)down;
  if (document_ == nullptr) return false;
  return document_->handlePointer(pointer, down, pressed, released);
}

}
