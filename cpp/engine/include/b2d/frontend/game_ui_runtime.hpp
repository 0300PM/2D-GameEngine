#pragma once

#include "b2d/frontend/game_elements.hpp"
#include "b2d/frontend/markup_registry.hpp"
#include "b2d/frontend/ui_tree.hpp"
#include "b2d/math/color.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class UiSkinShape : std::uint8_t { Rect = 0, Circle = 1, Pill = 2, Diamond = 3, Polygon = 4, Line = 5 };

struct UiSkin {
  Color background = Color::transparent();
  Color border = Color::transparent();
  Color text = Color::white();
  Color accent = Color::transparent();
  Scalar borderWidth = Scalar{0};
  Scalar radius = Scalar{0};
  Scalar fontSize = Scalar{16};
  Scalar glyphWidthRatio = Scalar{0.58f};
  bool fill = true;
  bool stroke = true;
  UiSkinShape shape = UiSkinShape::Rect;
  int polygonSides = 6;
  std::vector<std::string> fonts;
  std::vector<std::string> sounds;
};

class UiSkinBuilder {
 public:
  [[nodiscard]] static UiSkin fromDocument(const GameDocument& document);
  [[nodiscard]] static UiSkin fromDocument(const GameDocument& document, const MarkupRegistry& registry);
  [[nodiscard]] static UiSkin fromTag(const Node* node, Scalar defaultFontSize);
  [[nodiscard]] static UiSkinShape shapeFromName(const std::string& name) noexcept;
  [[nodiscard]] static const char* shapeName(UiSkinShape shape) noexcept;
};

struct UiDrawList {
  void addRect(const Rect& area, const Color& color);
  void addRoundRect(const Rect& area, Scalar radius, const Color& color);
  void addCircle(const Vec2& center, Scalar radius, const Color& color);
  void addPolygon(const std::vector<Vec2>& points, const Color& color);
  void addLine(const Vec2& from, const Vec2& to, const Color& color, Scalar width);
  void addText(const std::string& value, const Vec2& position, Scalar size, const Color& color);

  [[nodiscard]] std::size_t commandCount() const noexcept { return commands_.size(); }
  [[nodiscard]] std::size_t textCount() const noexcept { return texts_.size(); }
  [[nodiscard]] std::size_t pixelCount() const noexcept;
  [[nodiscard]] const std::vector<std::string>& texts() const noexcept { return textIndex_; }
  void clear();
  void reset();

 private:
  struct Command {
    UiSkinShape shape = UiSkinShape::Rect;
    Rect area{};
    Vec2 from{};
    Vec2 to{};
    Scalar radius = Scalar{0};
    Scalar width = Scalar{1};
    Color color = Color::white();
    std::vector<Vec2> points;
  };

  struct TextCommand {
    std::string value;
    Vec2 position{};
    Scalar size = Scalar{16};
    Color color = Color::white();
  };

  std::vector<Command> commands_;
  std::vector<TextCommand> texts_;
  std::vector<std::string> textIndex_;
};

struct UiSnapshot {
  std::size_t nodes = 0;
  std::size_t rendered = 0;
  std::size_t shapes = 0;
  std::size_t texts = 0;
  std::size_t elements = 0;
  std::size_t liveElements = 0;
  std::size_t parseErrors = 0;
  std::size_t styleErrors = 0;
  Scalar width = Scalar{0};
  Scalar height = Scalar{0};
  std::uint64_t revision = 0;
  bool ok = false;
};

struct UiInput {
  Vec2 pointer{};
  bool pressed = false;
  bool released = false;
  bool down = false;
};

class GameUiRuntime {
 public:
  GameUiRuntime() = default;
  GameUiRuntime(const GameUiRuntime&) = delete;
  GameUiRuntime& operator=(const GameUiRuntime&) = delete;

  [[nodiscard]] bool load(const std::string& markup);
  [[nodiscard]] bool loadFile(const std::string& path);
  void reload();
  void setViewport(const Vec2& viewport);
  void update(Scalar deltaTime);
  void update(const InputManager& input, Scalar deltaTime);
  void update(const UiInput& input, Scalar deltaTime);
  void draw(UiDrawList& list);
  void reset();

  [[nodiscard]] bool ok() const noexcept;
  [[nodiscard]] UiSnapshot snapshot() const;
  [[nodiscard]] const UiSkin& skin() const noexcept { return skin_; }
  [[nodiscard]] const std::vector<std::string>& fonts() const noexcept { return skin_.fonts; }
  [[nodiscard]] const std::vector<std::string>& sounds() const noexcept { return skin_.sounds; }
  [[nodiscard]] const std::vector<UiSkin>& palette() const noexcept { return palette_; }
  [[nodiscard]] const std::vector<UiSkin>& texturePalette() const noexcept { return textures_; }
  [[nodiscard]] std::size_t clickCount(const std::string& selector) const;
  [[nodiscard]] std::vector<std::string> clickedSelectors() const;

  [[nodiscard]] FrontendRuntime& frontend() noexcept { return frontend_; }
  [[nodiscard]] const FrontendRuntime& frontend() const noexcept { return frontend_; }
  [[nodiscard]] GameDocument& document() noexcept { return frontend_.document(); }
  [[nodiscard]] const GameDocument& document() const noexcept { return frontend_.document(); }
  [[nodiscard]] const MarkupRegistry& registry() const noexcept { return registry_; }
  [[nodiscard]] const GameElements& elements() const noexcept { return elements_; }
  [[nodiscard]] GameElements& elements() noexcept { return elements_; }

  void setRegistry(MarkupRegistry registry);
  void setEmitDrawList(bool enabled) noexcept { emitDrawList_ = enabled; }
  [[nodiscard]] bool emitDrawList() const noexcept { return emitDrawList_; }
  [[nodiscard]] DrawList& drawList() noexcept { return drawList_; }
  [[nodiscard]] const DrawList& drawList() const noexcept { return drawList_; }

 private:
  void rebuild();
  void collectPalette();
  void bindEvents();

  FrontendRuntime frontend_;
  MarkupRegistry registry_;
  GameElements elements_;
  DrawList drawList_;
  std::vector<UiSkin> palette_;
  std::vector<UiSkin> textures_;
  std::unordered_map<std::string, std::size_t> clicks_;
  std::vector<std::string> clicked_;
  UiSkin skin_{};
  std::string source_{};
  Scalar elapsed_ = Scalar{0};
  bool emitDrawList_ = false;
  bool ok_ = false;
};

}
