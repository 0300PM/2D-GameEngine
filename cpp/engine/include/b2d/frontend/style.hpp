#pragma once

#include "b2d/math/color.hpp"
#include "b2d/math/scalar.hpp"
#include "b2d/math/transform.hpp"
#include "b2d/frontend/selector.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/math/vec2.hpp"

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace b2d {

enum class LengthUnit : std::uint8_t { Auto = 0, Pixels = 1, Percent = 2, ViewportWidth = 3, ViewportHeight = 4, ViewportMin = 5, ViewportMax = 6 };

struct Length {
  Scalar value = Scalar{0};
  LengthUnit unit = LengthUnit::Auto;

  [[nodiscard]] static Length px(Scalar pixels) { return Length{pixels, LengthUnit::Pixels}; }
  [[nodiscard]] static Length percent(Scalar percent) { return Length{percent, LengthUnit::Percent}; }
  [[nodiscard]] static Length vw(Scalar value) { return Length{value, LengthUnit::ViewportWidth}; }
  [[nodiscard]] static Length vh(Scalar value) { return Length{value, LengthUnit::ViewportHeight}; }
  [[nodiscard]] static Length vmin(Scalar value) { return Length{value, LengthUnit::ViewportMin}; }
  [[nodiscard]] static Length vmax(Scalar value) { return Length{value, LengthUnit::ViewportMax}; }
  [[nodiscard]] static Length autoValue() { return Length{}; }

  [[nodiscard]] bool isAuto() const noexcept { return unit == LengthUnit::Auto; }
  [[nodiscard]] bool isRelative() const noexcept { return unit != LengthUnit::Pixels && unit != LengthUnit::Auto; }
  [[nodiscard]] Scalar resolve(Scalar reference) const noexcept;
  [[nodiscard]] Scalar resolve(Scalar reference, const Vec2& viewport) const noexcept;
  [[nodiscard]] std::string toString() const;
};

[[nodiscard]] Length parseLength(const std::string& value, Length fallback = Length{});
[[nodiscard]] Scalar parseNumber(const std::string& value, Scalar fallback = Scalar{0});
[[nodiscard]] Color parseColor(const std::string& value, Color fallback = Color::white());
[[nodiscard]] std::string colorToString(const Color& color);

enum class LengthKeyword : std::uint8_t { None = 0, Start, Center, End, Stretch, SpaceBetween, SpaceAround, SpaceEvenly };

[[nodiscard]] LengthKeyword parseLengthKeyword(const std::string& value) noexcept;

struct EdgeLengths {
  Length top{};
  Length right{};
  Length bottom{};
  Length left{};

  [[nodiscard]] static EdgeLengths uniform(Length value) { return EdgeLengths{value, value, value, value}; }
  [[nodiscard]] static EdgeLengths symmetric(Length vertical, Length horizontal) {
    return EdgeLengths{vertical, horizontal, vertical, horizontal};
  }
};

struct EdgeOffsets {
  Scalar top = Scalar{0};
  Scalar right = Scalar{0};
  Scalar bottom = Scalar{0};
  Scalar left = Scalar{0};

  [[nodiscard]] Scalar horizontal() const noexcept { return left + right; }
  [[nodiscard]] Scalar vertical() const noexcept { return top + bottom; }
  [[nodiscard]] Vec2 topLeft() const noexcept { return Vec2{left, top}; }
};

struct BoxStyle {
  Length width{};
  Length height{};
  Length minWidth{};
  Length maxWidth{};
  Length minHeight{};
  Length maxHeight{};
  EdgeLengths margin{};
  EdgeLengths padding{};
  Length left{};
  Length top{};
  Length right{};
  Length bottom{};
  Length x{};
  Length y{};
  bool absolute = false;
};

enum class DisplayMode : std::uint8_t { Block = 0, Inline = 1, Flex = 2, Grid = 3, None = 4, Absolute = 5, Fixed = 6, Contents = 7 };
enum class FlexDirection : std::uint8_t { Row = 0, RowReverse = 1, Column = 2, ColumnReverse = 3 };
enum class JustifyContent : std::uint8_t { Start = 0, Center = 1, End = 2, SpaceBetween = 3, SpaceAround = 4, SpaceEvenly = 5 };
enum class AlignItems : std::uint8_t { Start = 0, Center = 1, End = 2, Stretch = 3, Baseline = 4 };
enum class PositionType : std::uint8_t { Relative = 0, Absolute = 1, Fixed = 2, Static = 3 };
enum class OverflowMode : std::uint8_t { Visible = 0, Hidden = 1, Scroll = 2, Clip = 3 };
enum class TextAlign : std::uint8_t { Left = 0, Center = 1, Right = 2, Justify = 3 };

struct LayoutStyle {
  DisplayMode display = DisplayMode::Block;
  FlexDirection direction = FlexDirection::Row;
  JustifyContent justify = JustifyContent::Start;
  AlignItems align = AlignItems::Stretch;
  PositionType position = PositionType::Relative;
  OverflowMode overflow = OverflowMode::Visible;
  Scalar gap = Scalar{0};
  Scalar flexGrow = Scalar{0};
  Scalar flexShrink = Scalar{1};
  Length flexBasis{};
  int order = 0;
  bool wrap = false;
  bool floating = false;
  TextAlign textAlign = TextAlign::Left;
};

struct PaintStyle {
  Color background = Color::transparent();
  Color borderColor = Color::transparent();
  Color textColor = Color::black();
  Scalar borderWidth = Scalar{0};
  Scalar borderRadius = Scalar{0};
  Scalar opacity = Scalar{1};
  Scalar fontSize = Scalar{16};
  Scalar lineHeight = Scalar{1.2f};
  Scalar letterSpacing = Scalar{0};
  int fontWeight = 400;
  int layer = 0;
  bool bold = false;
  bool italic = false;
  bool visible = true;
  bool pointerEvents = true;
  bool clip = false;
  std::string backgroundImage;
  std::string fontFamily;
  std::string cursor;
  std::string blendMode;
};

struct TransformStyle {
  Scalar rotation = Scalar{0};
  Vec2 scale{1, 1};
  Vec2 translate{};
  Vec2 origin{0.5f, 0.5f};
  Scalar skewX = Scalar{0};
  Scalar skewY = Scalar{0};
};

struct ResolvedLayout {
  Rect frame{};
  Rect content{};
  EdgeOffsets padding{};
  EdgeOffsets margin{};
  bool positioned = false;
};

struct StyleRule {
  std::string selectorText;
  std::vector<Selector> selectors;
  int specificity = 0;
  std::size_t order = 0;
  BoxStyle box{};
  LayoutStyle layout{};
  PaintStyle paint{};
  TransformStyle transform{};
  std::unordered_map<std::string, std::string> raw;
};

struct ComputedStyle {
  BoxStyle box{};
  LayoutStyle layout{};
  PaintStyle paint{};
  TransformStyle transform{};
  ResolvedLayout resolved{};
  std::unordered_map<std::string, std::string> custom;
};

struct StyleSheet {
  std::vector<StyleRule> rules;
  std::unordered_map<std::string, Color> variables;
  std::size_t ruleCount() const noexcept { return rules.size(); }
  void clear();
  void addRule(StyleRule rule);
};

class StyleResolver {
 public:
  StyleResolver() = default;

  void setStyleSheet(StyleSheet sheet) { sheet_ = std::move(sheet); }
  [[nodiscard]] const StyleSheet& styleSheet() const noexcept { return sheet_; }
  [[nodiscard]] StyleSheet& styleSheet() noexcept { return sheet_; }

  [[nodiscard]] ComputedStyle compute(const Node* node) const;
  void applyInline(ComputedStyle& style, const Node* node) const;
  void applyClassRules(ComputedStyle& style, const Node* node) const;

  [[nodiscard]] static void applyDeclaration(ComputedStyle& style, const std::string& property, const std::string& value);

  void setViewport(const Vec2& viewport) noexcept { viewport_ = viewport; }
  [[nodiscard]] const Vec2& viewport() const noexcept { return viewport_; }
  void setDefaultFontSize(Scalar size) noexcept { defaultFontSize_ = size; }
  [[nodiscard]] Scalar defaultFontSize() const noexcept { return defaultFontSize_; }

 private:
  StyleSheet sheet_;
  Vec2 viewport_{1280, 720};
  Scalar defaultFontSize_ = Scalar{16};
};

[[nodiscard]] StyleSheet parseStyleSheet(const std::string& source);
[[nodiscard]] std::vector<std::pair<std::string, std::string>> parseDeclarations(const std::string& source);

}
