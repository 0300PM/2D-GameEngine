#pragma once

#include "b2d/render/render_types.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct RenderStats {
  std::size_t submitted = 0;
  std::size_t drawn = 0;
  std::size_t culled = 0;
  std::size_t batches = 0;
  std::size_t drawCalls = 0;
  std::size_t textures = 0;
  double lastFrameMs = 0.0;
  std::uint32_t frame = 0;
};

struct RenderTarget {
  int width = 0;
  int height = 0;
  Scalar devicePixelRatio = Scalar{1};
  bool premultipliedAlpha = false;
};

class Renderer {
 public:
  virtual ~Renderer() = default;

  [[nodiscard]] virtual const char* name() const noexcept = 0;
  virtual void beginFrame(const Camera& camera, const RenderTarget& target) = 0;
  virtual void submit(const DrawCommand& command) = 0;
  virtual void endFrame() = 0;
  virtual void clear(const Color& color) = 0;

  virtual void loadTexture(const std::string& id, const void* pixels, int width, int height) {
    (void)id;
    (void)pixels;
    (void)width;
    (void)height;
  }

  virtual void unloadTexture(const std::string& id) { (void)id; }
  virtual void setTextureData(const std::string& id, const void* pixels, int width, int height) {
    (void)id;
    (void)pixels;
    (void)width;
    (void)height;
  }

  virtual void resize(int width, int height) {
    (void)width;
    (void)height;
  }

  [[nodiscard]] virtual const RenderStats& stats() const noexcept = 0;
  [[nodiscard]] virtual bool supports(const char* feature) const noexcept {
    (void)feature;
    return false;
  }

  void setProfiling(bool enabled) noexcept { profiling_ = enabled; }
  [[nodiscard]] bool profiling() const noexcept { return profiling_; }

 protected:
  bool profiling_ = false;
};

class DrawList {
 public:
  void clear() noexcept;
  void reserve(std::size_t count);

  [[nodiscard]] DrawCommand& begin(DrawCommandType type);
  void push(const DrawCommand& command);
  void sortByDepth();
  void sortByLayer();

  [[nodiscard]] const std::vector<DrawCommand>& commands() const noexcept { return commands_; }
  [[nodiscard]] std::vector<DrawCommand>& commands() noexcept { return commands_; }
  [[nodiscard]] std::size_t size() const noexcept { return commands_.size(); }
  [[nodiscard]] bool empty() const noexcept { return commands_.empty(); }

  void sprite(const std::string& textureId, const Transform& transform, const Rect& destination, const Color& tint = Color::white());
  void spriteFrame(const std::string& textureId, const std::string& frame, const Transform& transform, const Rect& destination);
  void rect(const Rect& area, const Color& fill, const Transform& transform = Transform{});
  void roundRect(const Rect& area, Scalar radius, const Color& fill);
  void circle(const Vec2& center, Scalar radius, const Color& fill);
  void ellipse(const Vec2& center, Scalar radiusX, Scalar radiusY, const Color& fill);
  void line(const Vec2& from, const Vec2& to, const Color& color, Scalar width = Scalar{1});
  void polyline(const std::vector<Vec2>& points, const Color& color, Scalar width = Scalar{1}, bool closed = false);
  void polygon(const std::vector<Vec2>& points, const Color& fill, const Color& stroke = Color::transparent());
  void text(const std::string& value, const Vec2& position, const TextStyle& style, const Transform& transform = Transform{});
  void nineSlice(const NineSliceData& data);
  void tilemap(const TileDrawData& data);

  void cull(const Aabb& view);

  [[nodiscard]] std::size_t visibleCount() const noexcept { return visibleCount_; }

 private:
  std::vector<DrawCommand> commands_;
  std::size_t visibleCount_ = 0;
  std::uint32_t orderCounter_ = 0;
};

class TextureCache {
 public:
  struct Texture {
    std::string id;
    int width = 0;
    int height = 0;
    std::vector<std::uint32_t> pixels;
    bool dirty = false;
    std::uint32_t revision = 0;
  };

  void set(const std::string& id, int width, int height, std::vector<std::uint32_t> pixels);
  [[nodiscard]] const Texture* get(const std::string& id) const;
  [[nodiscard]] Texture* get(const std::string& id);
  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] bool remove(const std::string& id);
  [[nodiscard]] std::vector<std::string> ids() const;
  [[nodiscard]] std::size_t count() const noexcept { return textures_.size(); }
  [[nodiscard]] std::size_t memoryUsage() const noexcept;
  void clear();
  [[nodiscard]] bool consumeDirty(const std::string& id);

  [[nodiscard]] static std::vector<std::uint32_t> generateCheckerboard(int width, int height, std::uint32_t colorA,
                                                                       std::uint32_t colorB, int cellSize = 8);
  [[nodiscard]] static std::vector<std::uint32_t> generateCircle(int diameter, std::uint32_t color);
  [[nodiscard]] static std::vector<std::uint32_t> generateRect(int width, int height, std::uint32_t color);

 private:
  std::unordered_map<std::string, Texture> textures_;
};

}
