#pragma once

#include "b2d/math/color.hpp"
#include "b2d/math/transform.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/render/render_types.hpp"
#include "b2d/render/renderer.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct RenderLayer {
  std::string name;
  int order = 0;
  Scalar opacity = Scalar{1};
  Color tint = Color::white();
  BlendMode blend = BlendMode::Normal;
  bool visible = true;
};

struct SpriteSheetCell {
  int column = 0;
  int row = 0;
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;

  [[nodiscard]] Rect rect() const noexcept {
    return Rect{static_cast<Scalar>(x), static_cast<Scalar>(y), static_cast<Scalar>(width), static_cast<Scalar>(height)};
  }
};

struct SpriteSheet {
  std::string textureId;
  int cellWidth = 32;
  int cellHeight = 32;
  int columns = 1;
  int rows = 1;
  int margin = 0;
  int spacing = 0;
  int offsetX = 0;
  int offsetY = 0;
  bool flipX = false;
  bool flipY = false;

  [[nodiscard]] int frameCount() const noexcept;
  [[nodiscard]] SpriteSheetCell cell(int index) const;
  [[nodiscard]] SpriteSheetCell cell(int column, int row) const;
  [[nodiscard]] Rect frameRect(int index) const;
};

struct SpriteAnimation {
  std::string name;
  std::vector<int> frames;
  Scalar frameDuration = Scalar{0.1f};
  bool loop = true;
  bool yoyo = false;
  Scalar speed = Scalar{1};

  [[nodiscard]] bool empty() const noexcept { return frames.empty(); }
  [[nodiscard]] std::size_t size() const noexcept { return frames.size(); }
  [[nodiscard]] Scalar duration() const noexcept { return frameDuration * static_cast<Scalar>(frames.size()); }
};

class SpriteSheetLibrary {
 public:
  [[nodiscard]] bool addSheet(const std::string& id, const SpriteSheet& sheet);
  [[nodiscard]] bool removeSheet(const std::string& id);
  [[nodiscard]] const SpriteSheet* sheet(const std::string& id) const;
  [[nodiscard]] SpriteSheet* sheet(const std::string& id);
  [[nodiscard]] bool hasSheet(const std::string& id) const;
  [[nodiscard]] std::vector<std::string> sheetIds() const;
  [[nodiscard]] std::size_t sheetCount() const noexcept { return sheets_.size(); }

  [[nodiscard]] bool addAnimation(const std::string& sheetId, const SpriteAnimation& animation);
  [[nodiscard]] const SpriteAnimation* animation(const std::string& sheetId, const std::string& name) const;
  [[nodiscard]] std::vector<std::string> animationNames(const std::string& sheetId) const;

  [[nodiscard]] static SpriteSheet fromGrid(const std::string& textureId, int cellWidth, int cellHeight, int columns, int rows);
  [[nodiscard]] static SpriteAnimation sequence(const std::string& name, int first, int last, Scalar frameDuration = Scalar{0.1f});
  [[nodiscard]] static SpriteAnimation fromRows(const std::string& name, int row, int count, Scalar frameDuration = Scalar{0.1f});
  [[nodiscard]] static SpriteSheetLibrary createDefault();

  void clear();

 private:
  struct Entry {
    SpriteSheet sheet;
    std::vector<SpriteAnimation> animations;
  };

  std::unordered_map<std::string, Entry> sheets_;
};

class SpriteAnimator {
 public:
  void play(const std::string& name, bool restart = false);
  void stop();
  void pause() noexcept { paused_ = true; }
  void resume() noexcept { paused_ = false; }
  void update(Scalar deltaTime);

  void setLibrary(const SpriteSheetLibrary* library) noexcept { library_ = library; }
  void setSheet(const std::string& sheetId);
  [[nodiscard]] const std::string& sheet() const noexcept { return sheetId_; }
  [[nodiscard]] const std::string& current() const noexcept { return current_; }
  [[nodiscard]] bool playing() const noexcept { return playing_; }
  [[nodiscard]] bool paused() const noexcept { return paused_; }
  [[nodiscard]] bool finished() const noexcept { return finished_; }
  [[nodiscard]] int frame() const noexcept { return frame_; }
  [[nodiscard]] int frameIndex() const;
  [[nodiscard]] Scalar progress() const;
  [[nodiscard]] Rect sourceRect() const;

 private:
  const SpriteAnimation* clip() const;

  const SpriteSheetLibrary* library_ = nullptr;
  std::string sheetId_;
  std::string current_;
  Scalar time_ = Scalar{0};
  int frame_ = 0;
  bool playing_ = false;
  bool paused_ = false;
  bool finished_ = false;
  bool reverse_ = false;
};

class LayerStack {
 public:
  [[nodiscard]] int add(const std::string& name, int order = 0);
  [[nodiscard]] bool remove(const std::string& name);
  [[nodiscard]] RenderLayer* find(const std::string& name);
  [[nodiscard]] const RenderLayer* find(const std::string& name) const;
  [[nodiscard]] int orderOf(const std::string& name) const;
  [[nodiscard]] bool setOrder(const std::string& name, int order);
  [[nodiscard]] bool setOpacity(const std::string& name, Scalar opacity);
  [[nodiscard]] bool setTint(const std::string& name, const Color& tint);
  [[nodiscard]] bool setBlend(const std::string& name, BlendMode blend);
  [[nodiscard]] bool setVisible(const std::string& name, bool visible);
  [[nodiscard]] std::vector<RenderLayer> layers() const;
  [[nodiscard]] std::size_t size() const noexcept { return layers_.size(); }
  [[nodiscard]] int layerFor(const std::string& name) const;
  [[nodiscard]] std::string nameFor(int layer) const;
  [[nodiscard]] Color tintFor(int layer) const;
  [[nodiscard]] Scalar opacityFor(int layer) const;
  [[nodiscard]] BlendMode blendFor(int layer) const;
  [[nodiscard]] bool visible(int layer) const;
  [[nodiscard]] bool has(const std::string& name) const;

  [[nodiscard]] static LayerStack createDefault();

  void clear();

 private:
  void sort();

  std::vector<RenderLayer> layers_;
};

class CameraShake {
 public:
  void start(Scalar intensity, Scalar duration, Scalar frequency = Scalar{24});
  void stop();
  void update(Scalar deltaTime);
  [[nodiscard]] Vec2 offset() const noexcept { return offset_; }
  [[nodiscard]] Scalar intensity() const noexcept { return intensity_; }
  [[nodiscard]] bool active() const noexcept { return remaining_ > Scalar{0}; }
  [[nodiscard]] Scalar progress() const;

 private:
  Scalar intensity_ = Scalar{0};
  Scalar duration_ = Scalar{0};
  Scalar remaining_ = Scalar{0};
  Scalar frequency_ = Scalar{24};
  Scalar time_ = Scalar{0};
  Vec2 offset_{};
};

class CameraController {
 public:
  void setCamera(Camera2D* camera) noexcept { camera_ = camera; }
  [[nodiscard]] Camera2D* camera() noexcept { return camera_; }

  void setBounds(const Aabb& bounds);
  void clearBounds() noexcept;
  void setSmoothing(Scalar smoothing) noexcept;
  void setZoomLimits(Scalar minimum, Scalar maximum) noexcept;

  void follow(const Vec2& target, Scalar deltaTime);
  void move(const Vec2& delta);
  void zoomBy(Scalar factor);
  void setZoom(Scalar zoom);
  void zoomToFit(const Aabb& area, Scalar padding = Scalar{0});
  void centerOn(const Vec2& point);
  void snapTo(const Vec2& point);

  [[nodiscard]] Scalar zoom() const noexcept;
  [[nodiscard]] Vec2 position() const noexcept;
  [[nodiscard]] Vec2 target() const noexcept { return target_; }
  [[nodiscard]] Scalar smoothing() const noexcept { return smoothing_; }
  [[nodiscard]] Scalar minZoom() const noexcept { return minZoom_; }
  [[nodiscard]] Scalar maxZoom() const noexcept { return maxZoom_; }

  void update(Scalar deltaTime);
  [[nodiscard]] CameraShake& shake() noexcept { return shake_; }
  [[nodiscard]] const CameraShake& shake() const noexcept { return shake_; }

 private:
  void clamp();

  Camera2D* camera_ = nullptr;
  Vec2 target_{};
  Scalar smoothing_ = Scalar{8};
  Scalar minZoom_ = Scalar{0.25f};
  Scalar maxZoom_ = Scalar{8};
  Aabb bounds_{};
  bool hasBounds_ = false;
  CameraShake shake_{};
};

struct TintEffect {
  Color color = Color::white();
  Scalar amount = Scalar{0};
};

struct VisualEffects {
  Color tint = Color::white();
  Scalar tintAmount = Scalar{0};
  Scalar glowRadius = Scalar{0};
  Scalar glowIntensity = Scalar{0};
  Color glowColor = Color::white();
  Scalar blurRadius = Scalar{0};
  Scalar opacity = Scalar{1};
  BlendMode blend = BlendMode::Normal;

  [[nodiscard]] bool empty() const noexcept;
  [[nodiscard]] Color applyTint(const Color& base) const;
  [[nodiscard]] static VisualEffects glow(const Color& color, Scalar radius, Scalar intensity);
  [[nodiscard]] static VisualEffects blur(Scalar radius);
  [[nodiscard]] static VisualEffects tinted(const Color& color, Scalar amount);
};

struct ShaderUniform {
  enum class Type : std::uint8_t { Float = 0, Vec2 = 1, Color = 2, Texture = 3 };

  std::string name;
  Type type = Type::Float;
  Scalar floatValue = Scalar{0};
  Vec2 vecValue{};
  Color colorValue = Color::white();
  std::string textureValue;
};

struct ShaderProgram {
  std::string name;
  std::string vertexSource;
  std::string fragmentSource;
  std::vector<ShaderUniform> uniforms;
  BlendMode blend = BlendMode::Normal;
  bool enabled = true;

  void setFloat(const std::string& name, Scalar value);
  void setVec2(const std::string& name, const Vec2& value);
  void setColor(const std::string& name, const Color& value);
  void setTexture(const std::string& name, const std::string& textureId);
  [[nodiscard]] const ShaderUniform* uniform(const std::string& name) const;
  [[nodiscard]] bool valid() const noexcept { return !name.empty() && !fragmentSource.empty(); }
};

class ShaderLibrary {
 public:
  [[nodiscard]] bool add(const ShaderProgram& program);
  [[nodiscard]] bool remove(const std::string& name);
  [[nodiscard]] ShaderProgram* find(const std::string& name);
  [[nodiscard]] const ShaderProgram* find(const std::string& name) const;
  [[nodiscard]] bool has(const std::string& name) const;
  [[nodiscard]] std::vector<std::string> names() const;
  [[nodiscard]] std::size_t size() const noexcept { return programs_.size(); }

  [[nodiscard]] static ShaderProgram glowProgram();
  [[nodiscard]] static ShaderProgram blurProgram();
  [[nodiscard]] static ShaderProgram tintProgram();

  void clear();

 private:
  std::unordered_map<std::string, ShaderProgram> programs_;
};

class SceneGraph2D {
 public:
  struct Node {
    int id = 0;
    int parent = -1;
    std::string name;
    std::string textureId;
    Transform transform{};
    Rect source{};
    bool useSource = false;
    bool flipX = false;
    bool flipY = false;
    Vec2 pivot{0.5f, 0.5f};
    Color tint = Color::white();
    Scalar alpha = Scalar{1};
    BlendMode blend = BlendMode::Normal;
    int layer = 0;
    Scalar zIndex = Scalar{0};
    VisualEffects effects{};
    bool visible = true;
  };

  [[nodiscard]] int createNode(const std::string& name = {});
  [[nodiscard]] bool removeNode(int id);
  [[nodiscard]] bool attach(int child, int parent);
  [[nodiscard]] Node* node(int id);
  [[nodiscard]] const Node* node(int id) const;
  [[nodiscard]] bool has(int id) const;
  [[nodiscard]] std::size_t size() const noexcept { return nodes_.size(); }
  [[nodiscard]] int root() const noexcept { return root_; }
  [[nodiscard]] std::vector<int> children(int id) const;

  [[nodiscard]] Transform worldTransform(int id) const;
  [[nodiscard]] Rect bounds(int id) const;
  [[nodiscard]] bool visibleInHierarchy(int id) const;

  void setZIndex(int id, Scalar zIndex);
  void setLayer(int id, int layer);
  void bringToFront(int id);
  void sendToBack(int id);

  void submit(DrawList& list) const;
  void submit(DrawList& list, const Camera2D& camera) const;
  [[nodiscard]] std::vector<int> sortedDrawOrder() const;

  void clear();

 private:

  std::unordered_map<int, Node> nodes_;
  std::vector<int> order_;
  int root_ = -1;
  int nextId_ = 1;
};

}
