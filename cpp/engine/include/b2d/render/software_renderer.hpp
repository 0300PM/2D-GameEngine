#pragma once

#include "b2d/render/renderer.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace b2d {

class SoftwareRenderer final : public Renderer {
 public:
  SoftwareRenderer(int width, int height);
  SoftwareRenderer(const SoftwareRenderer&) = delete;
  SoftwareRenderer& operator=(const SoftwareRenderer&) = delete;

  [[nodiscard]] const char* name() const noexcept override { return "software"; }

  void beginFrame(const Camera& camera, const RenderTarget& target) override;
  void submit(const DrawCommand& command) override;
  void endFrame() override;
  void clear(const Color& color) override;

  void loadTexture(const std::string& id, const void* pixels, int width, int height) override;
  void unloadTexture(const std::string& id) override;

  void resize(int width, int height) override;
  [[nodiscard]] const RenderStats& stats() const noexcept override { return stats_; }
  [[nodiscard]] bool supports(const char* feature) const noexcept override;

  [[nodiscard]] int width() const noexcept { return width_; }
  [[nodiscard]] int height() const noexcept { return height_; }
  [[nodiscard]] const std::vector<std::uint32_t>& frameBuffer() const noexcept { return frameBuffer_; }
  [[nodiscard]] std::vector<std::uint32_t>& frameBuffer() noexcept { return frameBuffer_; }
  [[nodiscard]] std::uint32_t pixel(int x, int y) const;
  void setPixel(int x, int y, const Color& color);
  void blendPixel(int x, int y, const Color& color);

  void drawLine(const Vec2& from, const Vec2& to, const Color& color, Scalar width);
  void drawRect(const Rect& area, const Color& color);
  void drawFilledCircle(const Vec2& center, Scalar radius, const Color& color);
  void drawTexture(const std::string& id, const Rect& source, const Rect& destination, const Color& tint);

  void setAntialiasing(bool enabled) noexcept { antialiasing_ = enabled; }
  [[nodiscard]] bool antialiasing() const noexcept { return antialiasing_; }
  void setVSyncHint(bool enabled) noexcept { vsync_ = enabled; }
  [[nodiscard]] bool vsyncHint() const noexcept { return vsync_; }

  [[nodiscard]] std::uint32_t checksum() const noexcept;
  void savePpm(const std::string& path) const;

 private:
  struct Texture {
    int width = 0;
    int height = 0;
    std::vector<std::uint32_t> pixels;
  };

  void plot(int x, int y, const Color& color);
  void fillTriangle(const Vec2& a, const Vec2& b, const Vec2& c, const Color& color);
  void applyCamera(const DrawCommand& command, Rect& destination) const;
  void drawSpriteCommand(const DrawCommand& command);
  void drawShapeCommand(const DrawCommand& command);
  void drawTextCommand(const DrawCommand& command);

  int width_ = 0;
  int height_ = 0;
  std::vector<std::uint32_t> frameBuffer_;
  std::unordered_map<std::string, Texture> textures_;
  RenderStats stats_{};
  Mat3 view_{};
  Aabb viewBounds_{};
  Color background_{};
  bool antialiasing_ = false;
  bool vsync_ = false;
};

}
