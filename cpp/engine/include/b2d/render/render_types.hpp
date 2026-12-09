#pragma once

#include "b2d/math/color.hpp"
#include "b2d/math/mat3.hpp"
#include "b2d/math/scalar.hpp"
#include "b2d/math/transform.hpp"
#include "b2d/math/vec.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class DrawCommandType : std::uint8_t {
  Sprite = 0,
  SpriteFrame = 1,
  Rect = 2,
  RoundRect = 3,
  Circle = 4,
  Ellipse = 5,
  Line = 6,
  Polyline = 7,
  Polygon = 8,
  Text = 9,
  TextRun = 10,
  NineSlice = 11,
  TileMap = 12,
  Particle = 13,
  Mesh = 14,
  Custom = 15
};

enum class BlendMode : std::uint8_t { Normal = 0, Additive = 1, Multiply = 2, Screen = 3, Overlay = 4, None = 5 };

struct BitmapFont {
  std::string id;
  std::string textureId;
  int glyphWidth = 8;
  int glyphHeight = 8;
  int firstCodepoint = 32;
  int columns = 16;
  Scalar lineHeight = Scalar{1};
  bool monospaced = true;
  std::unordered_map<char, Rect> glyphs;

  [[nodiscard]] Rect glyphRect(char character) const;
  [[nodiscard]] Scalar measure(const std::string& value, Scalar scale = Scalar{1}) const;
};

struct TextStyle {
  std::string fontId;
  std::string fontFamily;
  Scalar fontSize = Scalar{16};
  Scalar lineHeight = Scalar{1.2f};
  Scalar letterSpacing = Scalar{0};
  Color color = Color::white();
  Color shadowColor = Color::transparent();
  Vec2 shadowOffset{1, 1};
  Color strokeColor = Color::transparent();
  Scalar strokeWidth = Scalar{0};
  int align = 0;
  bool bold = false;
  bool italic = false;
  bool wordWrap = false;
  Scalar wrapWidth = Scalar{0};
};

struct SpriteDrawData {
  std::string textureId;
  std::string frame;
  Rect source{};
  Rect destination{};
  bool useSource = false;
  bool flipX = false;
  bool flipY = false;
  Scalar pivotX = Scalar{0.5f};
  Scalar pivotY = Scalar{0.5f};
};

struct ShapeDrawData {
  Rect rect{};
  Scalar radius = Scalar{0};
  Color fill = Color::white();
  Color stroke = Color::transparent();
  Scalar strokeWidth = Scalar{0};
  std::vector<Vec2> points;
};

struct TextDrawData {
  std::string text;
  Vec2 position{};
  TextStyle style{};
  Scalar maxWidth = Scalar{0};
};

struct LineDrawData {
  std::vector<Vec2> points;
  Color color = Color::white();
  Scalar width = Scalar{1};
  bool closed = false;
};

struct NineSliceData {
  std::string textureId;
  Rect source{};
  Rect destination{};
  Scalar left = Scalar{0};
  Scalar right = Scalar{0};
  Scalar top = Scalar{0};
  Scalar bottom = Scalar{0};
};

struct TileDrawData {
  std::string textureId;
  Rect source{};
  Rect destination{};
  int columns = 1;
  int rows = 1;
  Scalar tileWidth = Scalar{32};
  Scalar tileHeight = Scalar{32};
};

struct ParticleDrawData {
  std::string textureId;
  Vec2 position{};
  Scalar size = Scalar{8};
  Scalar rotation = Scalar{0};
  Color tint = Color::white();
};

struct DrawCommand {
  DrawCommandType type = DrawCommandType::Rect;
  Transform transform{};
  Color tint = Color::white();
  Scalar alpha = Scalar{1};
  int layer = 0;
  Scalar depth = Scalar{0};
  std::uint64_t order = 0;
  bool visible = true;
  BlendMode blend = BlendMode::Normal;
  std::string name;
  SpriteDrawData sprite{};
  ShapeDrawData shape{};
  TextDrawData text{};
  LineDrawData line{};
  NineSliceData nineSlice{};
  TileDrawData tile{};
  ParticleDrawData particle{};
};

struct CameraEffect {
  enum class Type : std::uint8_t { None = 0, Shake = 1, Fade = 2, Flash = 3, Zoom = 4, Pan = 5 };

  Type type = Type::None;
  Scalar duration = Scalar{0};
  Scalar elapsed = Scalar{0};
  Scalar intensity = Scalar{1};
  Scalar frequency = Scalar{24};
  Vec2 target{};
  Color color = Color::white();
  bool additive = false;

  [[nodiscard]] Scalar progress() const noexcept;
  [[nodiscard]] bool finished() const noexcept { return duration <= Scalar{0} || elapsed >= duration; }
};

class Camera2D {
 public:
  Camera2D() = default;
  explicit Camera2D(Vec2 viewportSize) : viewportSize_(viewportSize) {}

  void setPosition(const Vec2& position) noexcept { position_ = position; dirty_ = true; }
  [[nodiscard]] const Vec2& position() const noexcept { return position_; }

  void setZoom(Scalar zoom) noexcept;
  [[nodiscard]] Scalar zoom() const noexcept { return zoom_; }

  void setRotation(Scalar radians) noexcept { rotation_ = radians; dirty_ = true; }
  [[nodiscard]] Scalar rotation() const noexcept { return rotation_; }

  void setViewportSize(const Vec2& size) noexcept;
  [[nodiscard]] const Vec2& viewportSize() const noexcept { return viewportSize_; }

  void setBounds(const Aabb& bounds) noexcept;
  void clearBounds() noexcept { hasBounds_ = false; dirty_ = true; }
  [[nodiscard]] bool hasBounds() const noexcept { return hasBounds_; }
  [[nodiscard]] const Aabb& bounds() const noexcept { return bounds_; }

  void setAnchor(const Vec2& anchor) noexcept;
  [[nodiscard]] const Vec2& anchor() const noexcept { return anchor_; }

  void setBackgroundColor(const Color& color) noexcept { backgroundColor_ = color; }
  [[nodiscard]] const Color& backgroundColor() const noexcept { return backgroundColor_; }

  void move(const Vec2& delta) noexcept { position_ += delta; dirty_ = true; }
  void lookAt(const Vec2& target) noexcept;

  [[nodiscard]] const Mat3& viewMatrix() const;
  [[nodiscard]] Mat3 inverseMatrix() const;
  [[nodiscard]] Aabb visibleBounds() const;
  [[nodiscard]] Vec2 worldToScreen(const Vec2& world) const;
  [[nodiscard]] Vec2 screenToWorld(const Vec2& screen) const;
  [[nodiscard]] bool isVisible(const Aabb& box) const;
  [[nodiscard]] Vec2 screenSize() const noexcept { return viewportSize_; }

  [[nodiscard]] static Camera2D createFollow(Scalar smoothing = Scalar{8}, const Aabb& bounds = Aabb{});
  void setSmoothing(Scalar smoothing) noexcept { smoothing_ = maxOf(smoothing, Scalar{0}); }
  [[nodiscard]] Scalar smoothing() const noexcept { return smoothing_; }
  void follow(const Vec2& target, Scalar deltaTime);

  void shake(Scalar intensity, Scalar duration, Scalar frequency = Scalar{24});
  void flash(const Color& color, Scalar duration);
  void fade(const Color& color, Scalar duration);
  void zoomTo(Scalar zoom, Scalar duration);
  void panTo(const Vec2& target, Scalar duration);
  void stopEffects();
  [[nodiscard]] bool hasActiveEffects() const noexcept { return !effects_.empty(); }
  [[nodiscard]] const std::vector<CameraEffect>& effects() const noexcept { return effects_; }
  [[nodiscard]] Vec2 shakeOffset() const noexcept { return shakeOffset_; }
  [[nodiscard]] Color overlayColor() const noexcept { return overlay_; }
  void updateEffects(Scalar deltaTime);

 private:
  void clampToBounds();
  void markDirty() noexcept { dirty_ = true; }

  Vec2 position_{};
  Vec2 viewportSize_{1280, 720};
  Vec2 anchor_{0.5f, 0.5f};
  Scalar zoom_ = Scalar{1};
  Scalar rotation_ = Scalar{0};
  Scalar smoothing_ = Scalar{0};
  Aabb bounds_{};
  bool hasBounds_ = false;
  Color backgroundColor_ = Color::rgb(0x101820);
  mutable Mat3 view_{};
  mutable Mat3 inverse_{};
  mutable bool dirty_ = true;
  std::vector<CameraEffect> effects_;
  Vec2 shakeOffset_{};
  Color overlay_ = Color::transparent();
  Scalar zoomTarget_ = Scalar{0};
  Scalar zoomStart_ = Scalar{0};
  Vec2 panTarget_{};
  Vec2 panStart_{};
};

class Camera : public Camera2D {
 public:
  Camera() = default;
  explicit Camera(Vec2 viewportSize) : Camera2D(viewportSize) {}

  [[nodiscard]] const Camera2D& data() const noexcept { return *this; }
  [[nodiscard]] Camera2D& data() noexcept { return *this; }
};

}
