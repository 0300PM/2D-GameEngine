#include "b2d/frontend/style.hpp"

#include "b2d/frontend/node.hpp"
#include "b2d/frontend/selector.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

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

std::string lower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](char character) { return static_cast<char>(std::tolower(static_cast<unsigned char>(character))); });
  return value;
}

std::vector<std::string> splitTopLevel(const std::string& source, char separator) {
  std::vector<std::string> parts;
  int depth = 0;
  std::size_t start = 0;
  for (std::size_t index = 0; index < source.size(); ++index) {
    const char character = source[index];
    if (character == '(' || character == '[') ++depth;
    if (character == ')' || character == ']') --depth;
    if (character != separator || depth != 0) continue;
    parts.push_back(trimmed(source.substr(start, index - start)));
    start = index + 1;
  }
  parts.push_back(trimmed(source.substr(start)));
  return parts;
}

bool isPercentage(const std::string& value) { return !value.empty() && value.back() == '%'; }

Scalar percentValue(const std::string& value) { return static_cast<Scalar>(std::strtod(value.c_str(), nullptr)); }

bool startsWith(const std::string& value, const char* prefix) { return value.rfind(prefix, 0) == 0; }

DisplayMode displayFromName(const std::string& name) {
  if (name == "flex") return DisplayMode::Flex;
  if (name == "grid") return DisplayMode::Grid;
  if (name == "none") return DisplayMode::None;
  if (name == "inline") return DisplayMode::Inline;
  if (name == "absolute") return DisplayMode::Absolute;
  if (name == "fixed") return DisplayMode::Fixed;
  if (name == "contents") return DisplayMode::Contents;
  return DisplayMode::Block;
}

JustifyContent justifyFromName(const std::string& name) {
  if (name == "center") return JustifyContent::Center;
  if (name == "end" || name == "flex-end") return JustifyContent::End;
  if (name == "space-between") return JustifyContent::SpaceBetween;
  if (name == "space-around") return JustifyContent::SpaceAround;
  if (name == "space-evenly") return JustifyContent::SpaceEvenly;
  return JustifyContent::Start;
}

AlignItems alignFromName(const std::string& name) {
  if (name == "center") return AlignItems::Center;
  if (name == "end" || name == "flex-end") return AlignItems::End;
  if (name == "stretch") return AlignItems::Stretch;
  if (name == "baseline") return AlignItems::Baseline;
  return AlignItems::Start;
}

Length parseEdgeValue(const std::string& value) { return parseLength(value, Length::px(Scalar{0})); }

EdgeLengths parseEdges(const std::string& value) {
  const auto parts = splitTopLevel(value, ' ');
  EdgeLengths edges{};
  if (parts.empty()) return edges;
  if (parts.size() == 1) {
    const Length all = parseEdgeValue(parts[0]);
    return EdgeLengths::uniform(all);
  }
  if (parts.size() == 2) return EdgeLengths::symmetric(parseEdgeValue(parts[0]), parseEdgeValue(parts[1]));
  if (parts.size() == 3) {
    edges.top = parseEdgeValue(parts[0]);
    edges.right = parseEdgeValue(parts[1]);
    edges.bottom = parseEdgeValue(parts[2]);
    edges.left = edges.right;
    return edges;
  }
  edges.top = parseEdgeValue(parts[0]);
  edges.right = parseEdgeValue(parts[1]);
  edges.bottom = parseEdgeValue(parts[2]);
  edges.left = parseEdgeValue(parts[3]);
  return edges;
}

}

Scalar Length::resolve(Scalar reference) const noexcept {
  switch (unit) {
    case LengthUnit::Pixels: return value;
    case LengthUnit::Percent: return reference * value * Scalar{0.01f};
    case LengthUnit::ViewportWidth: return reference * value * Scalar{0.01f};
    case LengthUnit::ViewportHeight: return reference * value * Scalar{0.01f};
    case LengthUnit::ViewportMin: return reference * value * Scalar{0.01f};
    case LengthUnit::ViewportMax: return reference * value * Scalar{0.01f};
    default: return Scalar{0};
  }
}

Scalar Length::resolve(Scalar reference, const Vec2& viewport) const noexcept {
  switch (unit) {
    case LengthUnit::Pixels: return value;
    case LengthUnit::Percent: return reference * value * Scalar{0.01f};
    case LengthUnit::ViewportWidth: return viewport.x * value * Scalar{0.01f};
    case LengthUnit::ViewportHeight: return viewport.y * value * Scalar{0.01f};
    case LengthUnit::ViewportMin: return minOf(viewport.x, viewport.y) * value * Scalar{0.01f};
    case LengthUnit::ViewportMax: return maxOf(viewport.x, viewport.y) * value * Scalar{0.01f};
    default: return Scalar{0};
  }
}

std::string Length::toString() const {
  switch (unit) {
    case LengthUnit::Pixels: return std::to_string(value) + "px";
    case LengthUnit::Percent: return std::to_string(value) + "%";
    case LengthUnit::ViewportWidth: return std::to_string(value) + "vw";
    case LengthUnit::ViewportHeight: return std::to_string(value) + "vh";
    case LengthUnit::ViewportMin: return std::to_string(value) + "vmin";
    case LengthUnit::ViewportMax: return std::to_string(value) + "vmax";
    default: return "auto";
  }
}

Length parseLength(const std::string& raw, Length fallback) {
  const std::string value = lower(trimmed(raw));
  if (value.empty() || value == "auto" || value == "none") return fallback.isAuto() ? fallback : Length::autoValue();
  if (isPercentage(value)) return Length::percent(percentValue(value.substr(0, value.size() - 1)));
  if (value.size() > 2 && value.compare(value.size() - 2, 2, "px") == 0)
    return Length::px(static_cast<Scalar>(std::strtod(value.substr(0, value.size() - 2).c_str(), nullptr)));
  if (value.size() > 2 && value.compare(value.size() - 2, 2, "vw") == 0)
    return Length::vw(static_cast<Scalar>(std::strtod(value.substr(0, value.size() - 2).c_str(), nullptr)));
  if (value.size() > 2 && value.compare(value.size() - 2, 2, "vh") == 0)
    return Length::vh(static_cast<Scalar>(std::strtod(value.substr(0, value.size() - 2).c_str(), nullptr)));
  if (value.size() > 4 && value.compare(value.size() - 4, 4, "vmin") == 0)
    return Length::vmin(static_cast<Scalar>(std::strtod(value.substr(0, value.size() - 4).c_str(), nullptr)));
  if (value.size() > 4 && value.compare(value.size() - 4, 4, "vmax") == 0)
    return Length::vmax(static_cast<Scalar>(std::strtod(value.substr(0, value.size() - 4).c_str(), nullptr)));
  if (value.size() > 2 && value.compare(value.size() - 2, 2, "em") == 0)
    return Length::px(static_cast<Scalar>(std::strtod(value.substr(0, value.size() - 2).c_str(), nullptr)) * Scalar{16});
  if (value.size() > 2 && value.compare(value.size() - 2, 2, "pt") == 0)
    return Length::px(static_cast<Scalar>(std::strtod(value.substr(0, value.size() - 2).c_str(), nullptr)) * Scalar{1.333f});
  char* end = nullptr;
  const double number = std::strtod(value.c_str(), &end);
  if (end == value.c_str()) return fallback;
  return Length::px(static_cast<Scalar>(number));
}

Scalar parseNumber(const std::string& raw, Scalar fallback) {
  const std::string value = trimmed(raw);
  if (value.empty()) return fallback;
  if (isPercentage(value)) return percentValue(value.substr(0, value.size() - 1)) * Scalar{0.01f};
  char* end = nullptr;
  const double number = std::strtod(value.c_str(), &end);
  if (end == value.c_str()) return fallback;
  return static_cast<Scalar>(number);
}

Color parseColor(const std::string& raw, Color fallback) {
  const std::string value = lower(trimmed(raw));
  if (value.empty()) return fallback;
  if (value == "transparent") return Color::transparent();
  if (value == "white") return Color::white();
  if (value == "black") return Color::black();
  if (value == "red") return Color::red();
  if (value == "green") return Color::green();
  if (value == "blue") return Color::blue();
  if (value == "yellow") return Color::yellow();
  if (value == "cyan") return Color::cyan();
  if (value == "magenta") return Color::magenta();
  if (value == "gray" || value == "grey") return Color::rgb(0x808080);
  if (value == "orange") return Color::rgb(0xffa500);
  if (value == "purple") return Color::rgb(0x800080);
  if (value == "pink") return Color::rgb(0xffc0cb);
  if (value == "lime") return Color::rgb(0x00ff00);
  if (value == "navy") return Color::rgb(0x000080);
  if (value == "teal") return Color::rgb(0x008080);
  if (value[0] == '#') {
    const std::string hex = value.substr(1);
    const auto component = [&hex](std::size_t index, std::size_t width) {
      const std::string part = hex.substr(index, width);
      const unsigned long parsed = std::strtoul(part.c_str(), nullptr, 16);
      const Scalar normalized = width == 1 ? static_cast<Scalar>(parsed) / Scalar{15} : static_cast<Scalar>(parsed) / Scalar{255};
      return clamp01(normalized);
    };
    if (hex.size() == 3 || hex.size() == 4) {
      return Color{component(0, 1), component(1, 1), component(2, 1), hex.size() == 4 ? component(3, 1) : Scalar{1}};
    }
    if (hex.size() == 6 || hex.size() == 8) {
      return Color{component(0, 2), component(2, 2), component(4, 2), hex.size() == 8 ? component(6, 2) : Scalar{1}};
    }
    return fallback;
  }
  if (startsWith(value, "rgb(") || startsWith(value, "rgba(")) {
    const auto open = value.find('(');
    const auto close = value.find(')');
    if (open == std::string::npos || close == std::string::npos) return fallback;
    const auto parts = splitTopLevel(value.substr(open + 1, close - open - 1), ',');
    if (parts.size() < 3) return fallback;
    const Scalar red = clamp01(parseNumber(parts[0]) / Scalar{255});
    const Scalar green = clamp01(parseNumber(parts[1]) / Scalar{255});
    const Scalar blue = clamp01(parseNumber(parts[2]) / Scalar{255});
    const Scalar alpha = parts.size() > 3 ? clamp01(parseNumber(parts[3], Scalar{1})) : Scalar{1};
    return Color{red, green, blue, alpha};
  }
  if (startsWith(value, "hsl(") || startsWith(value, "hsla(")) {
    const auto open = value.find('(');
    const auto close = value.find(')');
    if (open == std::string::npos || close == std::string::npos) return fallback;
    const auto parts = splitTopLevel(value.substr(open + 1, close - open - 1), ',');
    if (parts.size() < 3) return fallback;
    const Scalar hue = parseNumber(parts[0]) * Scalar{0.0027777778f};
    const Scalar saturation = clamp01(parseNumber(parts[1]) * Scalar{0.01f});
    const Scalar lightness = clamp01(parseNumber(parts[2]) * Scalar{0.01f});
    const Scalar alpha = parts.size() > 3 ? clamp01(parseNumber(parts[3], Scalar{1})) : Scalar{1};
    return Color::fromHsl(hue, saturation, lightness, alpha);
  }
  return fallback;
}

std::string colorToString(const Color& color) {
  const int red = static_cast<int>(clamp01(color.r) * 255.0f);
  const int green = static_cast<int>(clamp01(color.g) * 255.0f);
  const int blue = static_cast<int>(clamp01(color.b) * 255.0f);
  const int alpha = static_cast<int>(clamp01(color.a) * 255.0f);
  char buffer[16];
  std::snprintf(buffer, sizeof(buffer), "#%02x%02x%02x%02x", red, green, blue, alpha);
  return buffer;
}

LengthKeyword parseLengthKeyword(const std::string& raw) noexcept {
  const std::string value = lower(trimmed(raw));
  if (value == "start" || value == "flex-start" || value == "left" || value == "top") return LengthKeyword::Start;
  if (value == "center") return LengthKeyword::Center;
  if (value == "end" || value == "flex-end" || value == "right" || value == "bottom") return LengthKeyword::End;
  if (value == "stretch") return LengthKeyword::Stretch;
  if (value == "space-between") return LengthKeyword::SpaceBetween;
  if (value == "space-around") return LengthKeyword::SpaceAround;
  if (value == "space-evenly") return LengthKeyword::SpaceEvenly;
  return LengthKeyword::None;
}

void StyleSheet::clear() {
  rules.clear();
  variables.clear();
}

void StyleSheet::addRule(StyleRule rule) {
  rule.order = rules.size();
  rules.push_back(std::move(rule));
  std::stable_sort(rules.begin(), rules.end(), [](const StyleRule& left, const StyleRule& right) {
    if (left.specificity != right.specificity) return left.specificity < right.specificity;
    return left.order < right.order;
  });
}

void StyleResolver::applyDeclaration(ComputedStyle& style, const std::string& property, const std::string& value) {
  if (property.empty()) return;
  style.custom[property] = value;
  const std::string lowered = lower(trimmed(value));
  if (property == "width") style.box.width = parseLength(value);
  else if (property == "height") style.box.height = parseLength(value);
  else if (property == "min-width") style.box.minWidth = parseLength(value);
  else if (property == "max-width") style.box.maxWidth = parseLength(value);
  else if (property == "min-height") style.box.minHeight = parseLength(value);
  else if (property == "max-height") style.box.maxHeight = parseLength(value);
  else if (property == "left") style.box.left = parseLength(value);
  else if (property == "top") style.box.top = parseLength(value);
  else if (property == "right") style.box.right = parseLength(value);
  else if (property == "bottom") style.box.bottom = parseLength(value);
  else if (property == "x") style.box.x = parseLength(value);
  else if (property == "y") style.box.y = parseLength(value);
  else if (property == "margin") style.box.margin = parseEdges(value);
  else if (property == "padding") style.box.padding = parseEdges(value);
  else if (property == "display") style.layout.display = displayFromName(lowered);
  else if (property == "position") {
    style.layout.position = lowered == "absolute"   ? PositionType::Absolute
                            : lowered == "fixed"    ? PositionType::Fixed
                            : lowered == "static"   ? PositionType::Static
                                                    : PositionType::Relative;
    style.box.absolute = style.layout.position == PositionType::Absolute || style.layout.position == PositionType::Fixed;
  } else if (property == "flex-direction") {
    style.layout.direction = lowered == "column"          ? FlexDirection::Column
                             : lowered == "column-reverse" ? FlexDirection::ColumnReverse
                             : lowered == "row-reverse"    ? FlexDirection::RowReverse
                                                           : FlexDirection::Row;
  } else if (property == "justify-content") style.layout.justify = justifyFromName(lowered);
  else if (property == "align-items") style.layout.align = alignFromName(lowered);
  else if (property == "gap") style.layout.gap = parseLength(value).resolve(Scalar{0}) != Scalar{0} ? parseLength(value).value : parseNumber(value);
  else if (property == "flex-grow") style.layout.flexGrow = parseNumber(value);
  else if (property == "flex-shrink") style.layout.flexShrink = parseNumber(value);
  else if (property == "flex-basis") style.layout.flexBasis = parseLength(value);
  else if (property == "order") style.layout.order = static_cast<int>(parseNumber(value));
  else if (property == "flex-wrap") style.layout.wrap = lowered != "nowrap";
  else if (property == "float") style.layout.floating = lowered == "left" || lowered == "right";
  else if (property == "text-align") {
    style.layout.textAlign = lowered == "center" ? TextAlign::Center
                             : lowered == "right" ? TextAlign::Right
                             : lowered == "justify" ? TextAlign::Justify
                                                   : TextAlign::Left;
  } else if (property == "background" || property == "background-color") style.paint.background = parseColor(value);
  else if (property == "color") style.paint.textColor = parseColor(value);
  else if (property == "border-color") style.paint.borderColor = parseColor(value);
  else if (property == "border-width") style.paint.borderWidth = parseLength(value).resolve(Scalar{0}) != Scalar{0} ? parseLength(value).value : parseNumber(value);
  else if (property == "border-radius") style.paint.borderRadius = parseLength(value).value;
  else if (property == "opacity") style.paint.opacity = clamp01(parseNumber(value, Scalar{1}));
  else if (property == "font-size") style.paint.fontSize = parseLength(value).resolve(Scalar{0}) != Scalar{0} ? parseLength(value).value : parseNumber(value, Scalar{16});
  else if (property == "line-height") style.paint.lineHeight = parseNumber(value, Scalar{1.2f});
  else if (property == "letter-spacing") style.paint.letterSpacing = parseNumber(value);
  else if (property == "font-weight") {
    style.paint.fontWeight = static_cast<int>(parseNumber(value, Scalar{400}));
    style.paint.bold = style.paint.fontWeight >= 600;
  } else if (property == "font-family") style.paint.fontFamily = value;
  else if (property == "font-style") style.paint.italic = lowered == "italic" || lowered == "oblique";
  else if (property == "visibility") style.paint.visible = lowered != "hidden";
  else if (property == "pointer-events") style.paint.pointerEvents = lowered != "none";
  else if (property == "overflow") style.layout.overflow = lowered == "hidden" ? OverflowMode::Hidden : (lowered == "scroll" ? OverflowMode::Scroll : (lowered == "clip" ? OverflowMode::Clip : OverflowMode::Visible));
  else if (property == "clip") style.paint.clip = lowered == "true" || lowered == "yes";
  else if (property == "z-index") style.paint.layer = static_cast<int>(parseNumber(value));
  else if (property == "layer") style.paint.layer = static_cast<int>(parseNumber(value));
  else if (property == "background-image") style.paint.backgroundImage = value;
  else if (property == "cursor") style.paint.cursor = value;
  else if (property == "blend-mode") style.paint.blendMode = value;
  else if (property == "rotation" || property == "rotate") style.transform.rotation = parseNumber(value) * Scalar{0.0174532925f};
  else if (property == "scale") {
    const auto parts = splitTopLevel(value, ' ');
    if (parts.size() == 1) {
      const Scalar factor = parseNumber(parts[0], Scalar{1});
      style.transform.scale = Vec2{factor, factor};
    } else if (parts.size() >= 2) {
      style.transform.scale = Vec2{parseNumber(parts[0], Scalar{1}), parseNumber(parts[1], Scalar{1})};
    }
  } else if (property == "scale-x") style.transform.scale.x = parseNumber(value, Scalar{1});
  else if (property == "scale-y") style.transform.scale.y = parseNumber(value, Scalar{1});
  else if (property == "translate-x") style.transform.translate.x = parseNumber(value);
  else if (property == "translate-y") style.transform.translate.y = parseNumber(value);
  else if (property == "origin") {
    const auto parts = splitTopLevel(value, ' ');
    if (parts.size() >= 2) {
      style.transform.origin = Vec2{parseNumber(parts[0], Scalar{0.5f}), parseNumber(parts[1], Scalar{0.5f})};
    }
  } else if (property == "skew-x") style.transform.skewX = parseNumber(value) * Scalar{0.0174532925f};
  else if (property == "skew-y") style.transform.skewY = parseNumber(value) * Scalar{0.0174532925f};
}

void StyleResolver::applyClassRules(ComputedStyle& style, const Node* node) const {
  for (const auto& rule : sheet_.rules) {
    bool matched = false;
    for (const auto& selector : rule.selectors) {
      if (!matchesSelector(node, selector)) continue;
      matched = true;
      break;
    }
    if (!matched) continue;
    for (const auto& [property, value] : rule.raw) applyDeclaration(style, property, value);
  }
}

void StyleResolver::applyInline(ComputedStyle& style, const Node* node) const {
  if (node == nullptr) return;
  const std::string& inlineStyle = node->attribute("style");
  if (!inlineStyle.empty()) {
    for (const auto& [property, value] : parseDeclarations(inlineStyle)) applyDeclaration(style, property, value);
  }
  if (node->hasAttribute("width")) style.box.width = parseLength(node->attribute("width"));
  if (node->hasAttribute("height")) style.box.height = parseLength(node->attribute("height"));
  if (node->hasAttribute("x")) style.box.x = parseLength(node->attribute("x"));
  if (node->hasAttribute("y")) style.box.y = parseLength(node->attribute("y"));
  if (node->hasAttribute("fill")) style.paint.background = parseColor(node->attribute("fill"), style.paint.background);
  if (node->hasAttribute("color")) style.paint.textColor = parseColor(node->attribute("color"), style.paint.textColor);
  if (node->hasAttribute("stroke")) style.paint.borderColor = parseColor(node->attribute("stroke"), style.paint.borderColor);
  if (node->hasAttribute("opacity")) style.paint.opacity = clamp01(parseNumber(node->attribute("opacity"), Scalar{1}));
  if (node->hasAttribute("rotation")) style.transform.rotation = parseNumber(node->attribute("rotation")) * Scalar{0.0174532925f};
  if (node->hasAttribute("scale")) {
    const Scalar factor = parseNumber(node->attribute("scale"), Scalar{1});
    style.transform.scale = Vec2{factor, factor};
  }
  if (node->hasAttribute("layer")) style.paint.layer = static_cast<int>(parseNumber(node->attribute("layer")));
  if (node->hasAttribute("hidden")) style.paint.visible = false;
}

ComputedStyle StyleResolver::compute(const Node* node) const {
  ComputedStyle style;
  style.paint.fontSize = defaultFontSize_;
  style.paint.textColor = Color::black();
  const bool flexTag = node != nullptr && (node->tag() == "flex" || node->tag() == "row" || node->tag() == "column");
  style.layout.display = flexTag ? DisplayMode::Flex : DisplayMode::Block;
  if (node != nullptr) {
    if (node->tag() == "row") style.layout.direction = FlexDirection::Row;
    if (node->tag() == "column") style.layout.direction = FlexDirection::Column;
    if (node->tag() == "absolute") style.layout.position = PositionType::Absolute;
    if (node->tag() == "fixed") style.layout.position = PositionType::Fixed;
  }
  applyClassRules(style, node);
  applyInline(style, node);
  if (node != nullptr) {
    for (const auto& [name, value] : node->attributes()) {
      if (startsWith(name, "data-")) style.custom[name.substr(5)] = value;
    }
  }
  return style;
}

std::vector<std::pair<std::string, std::string>> parseDeclarations(const std::string& source) {
  std::vector<std::pair<std::string, std::string>> declarations;
  for (const auto& chunk : splitTopLevel(source, ';')) {
    if (chunk.empty()) continue;
    const auto colon = chunk.find(':');
    if (colon == std::string::npos) continue;
    const std::string name = lower(trimmed(chunk.substr(0, colon)));
    const std::string value = trimmed(chunk.substr(colon + 1));
    if (name.empty() || value.empty()) continue;
    declarations.emplace_back(name, value);
  }
  return declarations;
}

StyleSheet parseStyleSheet(const std::string& source) {
  StyleSheet sheet;
  std::size_t cursor = 0;
  while (cursor < source.size()) {
    const auto open = source.find('{', cursor);
    if (open == std::string::npos) break;
    const auto close = source.find('}', open);
    if (close == std::string::npos) break;
    const std::string header = trimmed(source.substr(cursor, open - cursor));
    const std::string body = source.substr(open + 1, close - open - 1);
    cursor = close + 1;
    if (header.empty()) continue;
    if (header[0] == '@') continue;
    if (startsWith(header, ":root")) {
      for (const auto& [name, value] : parseDeclarations(body)) {
        if (startsWith(name, "--")) sheet.variables[name.substr(2)] = parseColor(value);
      }
      continue;
    }
    StyleRule rule;
    rule.selectorText = header;
    rule.selectors = parseSelectorList(header);
    if (rule.selectors.empty()) continue;
    rule.specificity = 0;
    for (const auto& selector : rule.selectors) rule.specificity = maxOf(rule.specificity, selector.specificity());
    rule.raw = [&body] {
      std::unordered_map<std::string, std::string> map;
      for (const auto& [name, value] : parseDeclarations(body)) map[name] = value;
      return map;
    }();
    sheet.addRule(std::move(rule));
  }
  return sheet;
}

}
