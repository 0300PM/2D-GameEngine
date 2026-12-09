#include "b2d/frontend/ui_tree.hpp"

#include <algorithm>
#include <cstdio>

namespace b2d {

bool FrontendRuntime::load(const std::string& markup) {
  const bool ok = document_.load(markup);
  document_.setViewport(viewport_);
  rebuild();
  return ok;
}

bool FrontendRuntime::loadFile(const std::string& path) {
  const bool ok = document_.loadFile(path);
  document_.setViewport(viewport_);
  rebuild();
  return ok;
}

void FrontendRuntime::captureBase() {
  base_.clear();
  collectClasses(document_.root());
}

void FrontendRuntime::collectClasses(const Node* node) {
  if (node == nullptr) return;
  if (!node->isText()) base_[const_cast<Node*>(node)] = node->classes();
  for (const Node* child : node->children()) collectClasses(child);
}

void FrontendRuntime::clear() {
  document_.clear();
  layout_.clear();
  listeners_.clear();
  for (auto& list : anyListeners_) list.clear();
  hovered_ = nullptr;
  focused_ = nullptr;
  pressed_ = nullptr;
  ++revision_;
}

void FrontendRuntime::setViewport(const Vec2& viewport) {
  viewport_ = viewport;
  document_.setViewport(viewport);
  (void)layout_.build(document_);
  layout_.layout(layout_.root(), viewport_);
}

void FrontendRuntime::reset() {
  clear();
  viewport_ = Vec2{1280, 720};
  document_.setViewport(viewport_);
}

void FrontendRuntime::rebuild() {
  (void)layout_.build(document_);
  layout_.layout(layout_.root(), viewport_);
  ++structureRevision_;
  hovered_ = nullptr;
  focused_ = nullptr;
  pressed_ = nullptr;
  ++revision_;
}

Vec2 FrontendRuntime::toLocal(const Vec2& screen) const {
  return Vec2{(screen.x - origin_.x) / scale_, (screen.y - origin_.y) / scale_};
}

void FrontendRuntime::update(const InputManager& input, Scalar deltaTime) {
  elapsed_ += deltaTime;
  if (!visible_) return;
  handleInput(input);
}

LayoutNode* FrontendRuntime::eventTarget(LayoutNode* node) const {
  LayoutNode* current = node;
  while (current != nullptr) {
    if (current->source != nullptr && current->source->isElement()) return current;
    current = current->parent;
  }
  return node;
}

void FrontendRuntime::handleInput(const InputManager& input) {
  const Vec2 pointer = toLocal(input.pointer().position);
  pointer_ = pointer;
  LayoutNode* target = hitTest(pointer);
  if (target != hovered_) {
    if (hovered_ != nullptr) {
      dispatch(hovered_, UiEventType::PointerLeave, pointer);
      if (hovered_->source != nullptr) const_cast<Node*>(hovered_->source)->removeClass("hover");
    }
    hovered_ = target;
    if (hovered_ != nullptr) {
      if (hovered_->source != nullptr) const_cast<Node*>(hovered_->source)->addClass("hover");
      dispatch(hovered_, UiEventType::PointerEnter, pointer);
    }
  }
  if (input.isMousePressed(MouseButton::Left)) {
    pressed_ = eventTarget(target);
    if (pressed_ != nullptr) {
      if (pressed_->source != nullptr) const_cast<Node*>(pressed_->source)->addClass("active");
      dispatch(pressed_, UiEventType::PointerDown, pointer);
    }
  }
  if (input.isMouseReleased(MouseButton::Left)) {
    if (pressed_ != nullptr) {
      if (pressed_->source != nullptr) const_cast<Node*>(pressed_->source)->removeClass("active");
      dispatch(pressed_, UiEventType::PointerUp, pointer);
      if (eventTarget(target) == pressed_) dispatch(pressed_, UiEventType::Click, pointer);
      pressed_ = nullptr;
    }
  }
}

void FrontendRuntime::dispatch(LayoutNode* node, UiEventType type, const Vec2& position) {
  UiEvent event;
  event.type = type;
  event.target = node;
  event.position = position;
  if (node != nullptr && node->source != nullptr && node->source->isText()) event.value = node->source->text();
  for (const auto& listener : listeners_) {
    if (listener.type != type || node == nullptr) continue;
    const Node* source = node->source;
    if (source == nullptr) continue;
    if (!matchesSelector(source, listener.selector)) continue;
    if (listener.handler) listener.handler(event);
  }
  const auto index = static_cast<std::size_t>(type);
  if (index < 7u) {
    for (const auto& handler : anyListeners_[index]) {
      if (handler) handler(event);
    }
  }
}

void FrontendRuntime::render(DrawList& list) {
  if (!visible_) return;
  renderer_.setOptions(renderer_.options());
  UiRenderOptions options = renderer_.options();
  options.debugFrames = debug_;
  renderer_.setOptions(options);
  const Transform base = Transform{Vec2{origin_.x, origin_.y}, Scalar{0}, Vec2{scale_, scale_}};
  renderer_.render(layout_, list, base);
  if (!debug_) return;
  for (const LayoutNode* node : layout_.flat()) {
    list.rect(node->frame, Color::rgba(0x00ff88, Scalar{0.08f}), base);
    list.line(Vec2{node->frame.x, node->frame.y}, Vec2{node->frame.right(), node->frame.y}, Color::rgba(0x00ff88, Scalar{0.4f}), Scalar{1});
    list.line(Vec2{node->frame.x, node->frame.bottom()}, Vec2{node->frame.right(), node->frame.bottom()}, Color::rgba(0x00ff88, Scalar{0.4f}),
              Scalar{1});
  }
}

void FrontendRuntime::on(const std::string& selector, UiEventType type, std::function<void(const UiEvent&)> handler) {
  Listener listener;
  listener.selector = selector;
  listener.type = type;
  listener.handler = std::move(handler);
  listeners_.push_back(std::move(listener));
}

void FrontendRuntime::onAny(UiEventType type, std::function<void(const UiEvent&)> handler) {
  const auto index = static_cast<std::size_t>(type);
  if (index >= 7u) return;
  anyListeners_[index].push_back(std::move(handler));
}

void FrontendRuntime::setClass(LayoutNode* node, const std::string& name, bool enabled) {
  if (node == nullptr || node->source == nullptr) return;
  Node* source = const_cast<Node*>(node->source);
  if (source->hasClass(name) == enabled) return;
  if (enabled) {
    source->addClass(name);
  } else {
    source->removeClass(name);
  }
  if (name == "hover" || name == "active") {
    ++revision_;
    return;
  }
  rebuild();
}

void FrontendRuntime::toggleClass(LayoutNode* node, const std::string& name) {
  if (node == nullptr || node->source == nullptr) return;
  setClass(node, name, !node->source->hasClass(name));
}

bool FrontendRuntime::hasClass(const LayoutNode* node, const std::string& name) const {
  return node != nullptr && node->source != nullptr && node->source->hasClass(name);
}

LayoutNode* FrontendRuntime::find(const std::string& selector) const { return layout_.bySelector(document_, selector); }

std::vector<LayoutNode*> FrontendRuntime::findAll(const std::string& selector) const {
  std::vector<LayoutNode*> out;
  for (const Node* node : document_.queryAll(selector)) {
    LayoutNode* mapped = layout_.bySource(node);
    if (mapped != nullptr) out.push_back(mapped);
  }
  return out;
}

LayoutNode* FrontendRuntime::hitTest(const Vec2& point) const { return layout_.hitTest(point); }

std::string FrontendRuntime::textOf(const LayoutNode* node) const {
  if (node == nullptr) return {};
  if (node->source == nullptr) return {};
  if (node->source->isText()) return node->source->text();
  return node->source->innerText();
}

void FrontendRuntime::setText(const std::string& selector, const std::string& text) {
  LayoutNode* node = find(selector);
  if (node == nullptr || node->source == nullptr) return;
  Node* source = const_cast<Node*>(node->source);
  for (Node* child : source->children()) {
    if (!child->isText()) continue;
    child->setText(text);
    ++revision_;
    return;
  }
  Node* textNode = new Node(NodeType::Text);
  textNode->setText(text);
  source->addChild(textNode);
  ++revision_;
}

void FrontendRuntime::setAttribute(const std::string& selector, const std::string& name, const std::string& value) {
  LayoutNode* node = find(selector);
  if (node == nullptr || node->source == nullptr) return;
  const_cast<Node*>(node->source)->addAttribute(name, value);
  ++revision_;
}

void FrontendRuntime::addClickListener(const std::string& selector, std::function<void()> handler) {
  on(selector, UiEventType::Click, [handler = std::move(handler)](const UiEvent&) {
    if (handler) handler();
  });
}

void FrontendRuntime::addHoverHandler(const std::string& selector, std::function<void(bool)> handler) {
  on(selector, UiEventType::PointerEnter, [handler](const UiEvent&) {
    if (handler) handler(true);
  });
  on(selector, UiEventType::PointerLeave, [handler](const UiEvent&) {
    if (handler) handler(false);
  });
}

void FrontendRuntime::setDebug(bool enabled) noexcept { debug_ = enabled; }

}
