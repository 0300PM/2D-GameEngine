#include "b2d/frontend/game_ui_runtime.hpp"

#include "b2d/frontend/game_elements.hpp"
#include "b2d/frontend/markup_registry.hpp"

#include <algorithm>
#include <cctype>
#include <unordered_set>

namespace b2d {

namespace {

std::string lowerText(const std::string& value) {
  std::string out = value;
  std::transform(out.begin(), out.end(), out.begin(), [](char character) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
  });
  return out;
}

std::string trimmedText(const std::string& value) {
  std::size_t start = 0;
  std::size_t end = value.size();
  while (start < end && std::isspace(static_cast<unsigned char>(value[start])) != 0) ++start;
  while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) --end;
  return value.substr(start, end - start);
}

std::vector<std::string> splitNames(const std::string& value) {
  std::vector<std::string> names;
  std::string current;
  for (char character : value) {
    if (character == ',' || std::isspace(static_cast<unsigned char>(character)) != 0) {
      if (!current.empty()) names.push_back(trimmedText(current));
      current.clear();
      continue;
    }
    current.push_back(character);
  }
  if (!current.empty()) names.push_back(trimmedText(current));
  return names;
}

bool isCustomElement(const Node* node, const MarkupRegistry& registry) {
  if (node == nullptr || !node->isElement()) return false;
  if (node->hasAttribute("texture")) return true;
  return registry.category(node->tag()) == MarkupCategory::Custom;
}

bool isEmptyPaint(const Color& color) { return color.a <= Scalar{0.001f}; }

void appendOutline(UiDrawList& list, const Rect& frame, Scalar width, const Color& color) {
  list.addRect(Rect{frame.x, frame.y, frame.width, width}, color);
  list.addRect(Rect{frame.x, frame.bottom() - width, frame.width, width}, color);
  list.addRect(Rect{frame.x, frame.y, width, frame.height}, color);
  list.addRect(Rect{frame.right() - width, frame.y, width, frame.height}, color);
}

}

UiSkin UiSkinBuilder::fromDocument(const GameDocument& document) { return fromDocument(document, MarkupRegistry{}); }

UiSkin UiSkinBuilder::fromDocument(const GameDocument& document, const MarkupRegistry& registry) {
  (void)registry;
  const Node* root = document.root();
  if (root == nullptr) return UiSkin{};
  std::vector<const Node*> stack{root};
  while (!stack.empty()) {
    const Node* node = stack.back();
    stack.pop_back();
    for (const Node* child : node->children()) stack.push_back(child);
    if (node == nullptr || !node->isElement()) continue;
    if (!node->hasAttribute("skin") && !node->hasAttribute("fonts") && !node->hasAttribute("sounds")) continue;
    return fromTag(node, Scalar{16});
  }
  return fromTag(root, Scalar{16});
}

UiSkin UiSkinBuilder::fromTag(const Node* node, Scalar defaultFontSize) {
  UiSkin skin;
  skin.fontSize = defaultFontSize;
  if (node == nullptr) return skin;
  skin.background = parseColor(node->attribute("background"), Color::transparent());
  skin.border = parseColor(node->attribute("border"), Color::transparent());
  skin.text = parseColor(node->attribute("text"), Color::white());
  skin.accent = parseColor(node->attribute("accent"), skin.text);
  skin.borderWidth = node->numberAttribute("border-width", node->hasAttribute("border") ? Scalar{1} : Scalar{0});
  skin.radius = node->numberAttribute("radius", Scalar{0});
  skin.fontSize = node->numberAttribute("font-size", defaultFontSize);
  skin.fill = node->boolAttribute("fill", true);
  skin.stroke = node->boolAttribute("stroke", true);
  skin.shape = shapeFromName(node->attribute("shape"));
  skin.polygonSides = static_cast<int>(node->numberAttribute("sides", Scalar{6}));
  skin.fonts = splitNames(node->attribute("fonts"));
  skin.sounds = splitNames(node->attribute("sounds"));
  return skin;
}

UiSkinShape UiSkinBuilder::shapeFromName(const std::string& name) noexcept {
  const std::string lowered = lowerText(name);
  if (lowered == "circle") return UiSkinShape::Circle;
  if (lowered == "pill") return UiSkinShape::Pill;
  if (lowered == "diamond") return UiSkinShape::Diamond;
  if (lowered == "polygon") return UiSkinShape::Polygon;
  if (lowered == "line") return UiSkinShape::Line;
  return UiSkinShape::Rect;
}

const char* UiSkinBuilder::shapeName(UiSkinShape shape) noexcept {
  switch (shape) {
    case UiSkinShape::Circle: return "circle";
    case UiSkinShape::Pill: return "pill";
    case UiSkinShape::Diamond: return "diamond";
    case UiSkinShape::Polygon: return "polygon";
    case UiSkinShape::Line: return "line";
    default: return "rect";
  }
}

void UiDrawList::addRect(const Rect& area, const Color& color) {
  if (isEmptyPaint(color)) return;
  Command command;
  command.shape = UiSkinShape::Rect;
  command.area = area;
  command.color = color;
  commands_.push_back(std::move(command));
}

void UiDrawList::addRoundRect(const Rect& area, Scalar radius, const Color& color) {
  if (isEmptyPaint(color)) return;
  Command command;
  command.shape = radius >= minOf(area.width, area.height) * Scalar{0.5f} ? UiSkinShape::Pill : UiSkinShape::Rect;
  command.area = area;
  command.radius = radius;
  command.color = color;
  commands_.push_back(std::move(command));
}

void UiDrawList::addCircle(const Vec2& center, Scalar radius, const Color& color) {
  if (isEmptyPaint(color) || radius <= Scalar{0}) return;
  Command command;
  command.shape = UiSkinShape::Circle;
  command.area = Rect{center.x - radius, center.y - radius, radius * Scalar{2}, radius * Scalar{2}};
  command.radius = radius;
  command.color = color;
  commands_.push_back(std::move(command));
}

void UiDrawList::addPolygon(const std::vector<Vec2>& points, const Color& color) {
  if (isEmptyPaint(color) || points.size() < 3) return;
  Command command;
  command.shape = UiSkinShape::Polygon;
  command.points = points;
  command.color = color;
  commands_.push_back(std::move(command));
}

void UiDrawList::addLine(const Vec2& from, const Vec2& to, const Color& color, Scalar width) {
  if (isEmptyPaint(color)) return;
  Command command;
  command.shape = UiSkinShape::Line;
  command.from = from;
  command.to = to;
  command.width = maxOf(width, Scalar{1});
  command.color = color;
  commands_.push_back(std::move(command));
}

void UiDrawList::addText(const std::string& value, const Vec2& position, Scalar size, const Color& color) {
  if (value.empty() || isEmptyPaint(color)) return;
  TextCommand command;
  command.value = value;
  command.position = position;
  command.size = size;
  command.color = color;
  texts_.push_back(std::move(command));
  textIndex_.push_back(value);
}

std::size_t UiDrawList::pixelCount() const noexcept {
  std::size_t pixels = 0;
  for (const Command& command : commands_) {
    pixels += static_cast<std::size_t>(maxOf(command.area.width * command.area.height, Scalar{0}));
  }
  for (const TextCommand& text : texts_) {
    pixels += static_cast<std::size_t>(maxOf(static_cast<Scalar>(text.value.size()) * text.size * Scalar{0.6f}, Scalar{0}));
  }
  return pixels;
}

void UiDrawList::clear() {
  commands_.clear();
  texts_.clear();
  textIndex_.clear();
}

void UiDrawList::reset() { clear(); }

bool GameUiRuntime::load(const std::string& markup) {
  source_ = markup;
  ok_ = frontend_.load(markup);
  rebuild();
  return ok_;
}

bool GameUiRuntime::loadFile(const std::string& path) {
  ok_ = frontend_.loadFile(path);
  source_ = frontend_.document().source();
  rebuild();
  return ok_;
}

void GameUiRuntime::rebuild() {
  elements_.detach();
  frontend_.reset();
  clicks_.clear();
  clicked_.clear();
  if (!source_.empty()) ok_ = frontend_.load(source_);
  frontend_.captureBase();
  const bool attached = elements_.attach(frontend_.document());
  (void)attached;
  collectPalette();
  bindEvents();
  skin_ = UiSkinBuilder::fromDocument(frontend_.document(), registry_);
}

void GameUiRuntime::reload() { rebuild(); }

void GameUiRuntime::setViewport(const Vec2& viewport) { frontend_.setViewport(viewport); }

void GameUiRuntime::update(Scalar deltaTime) {
  elapsed_ += deltaTime;
  InputManager manager;
  elements_.update(manager, deltaTime);
}

void GameUiRuntime::update(const InputManager& input, Scalar deltaTime) {
  elapsed_ += deltaTime;
  frontend_.update(input, deltaTime);
  elements_.update(input, deltaTime);
}

void GameUiRuntime::update(const UiInput& input, Scalar deltaTime) {
  elapsed_ += deltaTime;
  InputManager manager;
  manager.injectPointerMove(input.pointer.x, input.pointer.y);
  if (input.pressed) manager.injectPointerDown(MouseButton::Left, input.pointer.x, input.pointer.y);
  if (input.released) manager.injectPointerUp(MouseButton::Left, input.pointer.x, input.pointer.y);
  frontend_.update(manager, deltaTime);
  elements_.update(manager, deltaTime);
}

void GameUiRuntime::draw(UiDrawList& list) {
  if (emitDrawList_) {
    drawList_.clear();
    frontend_.render(drawList_);
    elements_.render(drawList_);
  }
  for (const LayoutNode* node : frontend_.layout().flat()) {
    if (node->source == nullptr || !node->style.paint.visible) continue;
    if (node->style.layout.display == DisplayMode::None) continue;
    const PaintStyle& paint = node->style.paint;
    if (paint.background.a > Scalar{0}) {
      if (paint.borderRadius > Scalar{0}) {
        list.addRoundRect(node->frame, paint.borderRadius, paint.background);
      } else {
        list.addRect(node->frame, paint.background);
      }
    }
    if (paint.borderWidth > Scalar{0} && paint.borderColor.a > Scalar{0}) appendOutline(list, node->frame, paint.borderWidth, paint.borderColor);
    if (!isCustomElement(node->source, registry_)) continue;
    const std::string shape = node->source->attribute("shape");
    if (shape == "circle") {
      list.addCircle(node->frame.center(), minOf(node->frame.width, node->frame.height) * Scalar{0.5f}, paint.background);
      continue;
    }
    if (shape == "pill") {
      list.addRoundRect(node->frame, minOf(node->frame.width, node->frame.height) * Scalar{0.5f}, paint.background);
      continue;
    }
    if (shape != "line") continue;
    list.addLine(Vec2{node->frame.x, node->frame.y}, Vec2{node->frame.right(), node->frame.bottom()}, paint.borderColor, paint.borderWidth);
  }
  for (const LayoutNode* node : frontend_.layout().flat()) {
    if (node->source == nullptr || !node->source->isText()) continue;
    if (!node->style.paint.visible) continue;
    list.addText(node->source->text(), Vec2{node->frame.x, node->frame.y}, node->style.paint.fontSize, node->style.paint.textColor);
  }
}

void GameUiRuntime::reset() {
  clicked_.clear();
  clicks_.clear();
  elapsed_ = Scalar{0};
  drawList_.clear();
  elements_.reset();
}

bool GameUiRuntime::ok() const noexcept {
  const DocumentDiagnostics& diagnostics = frontend_.document().diagnostics();
  return ok_ && diagnostics.parse.empty() && diagnostics.style.empty() && diagnostics.nodes > 0;
}

UiSnapshot GameUiRuntime::snapshot() const {
  UiSnapshot snapshot;
  const DocumentDiagnostics& diagnostics = frontend_.document().diagnostics();
  snapshot.nodes = frontend_.nodeCount();
  snapshot.rendered = frontend_.nodeCount();
  snapshot.elements = elements_.elements().size();
  snapshot.liveElements = elements_.liveCount();
  snapshot.parseErrors = diagnostics.parse.size();
  snapshot.styleErrors = diagnostics.style.size();
  snapshot.width = frontend_.viewport().x;
  snapshot.height = frontend_.viewport().y;
  snapshot.revision = frontend_.revision();
  snapshot.ok = ok();
  return snapshot;
}

std::size_t GameUiRuntime::clickCount(const std::string& selector) const {
  const auto found = clicks_.find(selector);
  return found == clicks_.end() ? 0 : found->second;
}

std::vector<std::string> GameUiRuntime::clickedSelectors() const { return clicked_; }

void GameUiRuntime::setRegistry(MarkupRegistry registry) {
  registry_ = std::move(registry);
  rebuild();
}

void GameUiRuntime::collectPalette() {
  palette_.clear();
  textures_.clear();
  const Node* root = frontend_.document().root();
  if (root == nullptr) return;
  std::vector<const Node*> stack{root};
  while (!stack.empty()) {
    const Node* node = stack.back();
    stack.pop_back();
    for (const Node* child : node->children()) stack.push_back(child);
    if (!isCustomElement(node, registry_)) continue;
    const UiSkin skin = UiSkinBuilder::fromTag(node, Scalar{16});
    if (node->hasAttribute("texture")) {
      textures_.push_back(skin);
      continue;
    }
    palette_.push_back(skin);
  }
}

void GameUiRuntime::bindEvents() {
  const Node* root = frontend_.document().root();
  if (root == nullptr) return;
  std::vector<const Node*> stack{root};
  while (!stack.empty()) {
    const Node* node = stack.back();
    stack.pop_back();
    for (const Node* child : node->children()) stack.push_back(child);
    if (node == nullptr || !node->isElement()) continue;
    if (!node->boolAttribute("action", true)) continue;
    const std::string selector = node->id().empty() ? node->tag() : "#" + node->id();
    frontend_.addClickListener(selector, [this, selector] {
      ++clicks_[selector];
      clicked_.push_back(selector);
    });
  }
}

}
