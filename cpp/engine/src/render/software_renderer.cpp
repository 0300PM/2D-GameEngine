#include "b2d/render/software_renderer.hpp"

#include "b2d/math/geometry.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace b2d {

SoftwareRenderer::SoftwareRenderer(int width, int height) { resize(width, height); }

void SoftwareRenderer::resize(int width, int height) {
  width_ = width < 1 ? 1 : width;
  height_ = height < 1 ? 1 : height;
  frameBuffer_.assign(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_), 0u);
}

bool SoftwareRenderer::supports(const char* feature) const noexcept {
  if (feature == nullptr) return false;
  const std::string_view name(feature);
  return name == "software" || name == "culling" || name == "readback";
}

std::uint32_t SoftwareRenderer::pixel(int x, int y) const {
  if (x < 0 || y < 0 || x >= width_ || y >= height_) return 0u;
  return frameBuffer_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)];
}

void SoftwareRenderer::setPixel(int x, int y, const Color& color) {
  if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
  frameBuffer_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)] = Color::packRgba(color);
}

void SoftwareRenderer::blendPixel(int x, int y, const Color& color) {
  if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
  if (color.a >= Scalar{1} - epsilon) {
    setPixel(x, y, color);
    return;
  }
  const std::size_t index = static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x);
  const Color destination = Color::unpackRgba(frameBuffer_[index]);
  frameBuffer_[index] = Color::packRgba(destination.lerped(color, clamp01(color.a)));
}

void SoftwareRenderer::plot(int x, int y, const Color& color) {
  if (antialiasing_) {
    blendPixel(x, y, color);
  } else {
    setPixel(x, y, color);
  }
}

void SoftwareRenderer::clear(const Color& color) {
  const std::uint32_t packed = Color::packRgba(color);
  std::fill(frameBuffer_.begin(), frameBuffer_.end(), packed);
  background_ = color;
}

void SoftwareRenderer::beginFrame(const Camera& camera, const RenderTarget& target) {
  if (target.width > 0 && target.height > 0 && (target.width != width_ || target.height != height_)) resize(target.width, target.height);
  view_ = camera.data().viewMatrix();
  viewBounds_ = camera.data().visibleBounds();
  stats_ = RenderStats{};
  stats_.textures = textures_.size();
  clear(camera.backgroundColor());
}

void SoftwareRenderer::submit(const DrawCommand& command) {
  if (!command.visible || command.alpha <= epsilon) return;
  ++stats_.submitted;
  switch (command.type) {
    case DrawCommandType::Sprite:
    case DrawCommandType::SpriteFrame:
    case DrawCommandType::NineSlice:
      drawSpriteCommand(command);
      break;
    case DrawCommandType::Rect:
    case DrawCommandType::RoundRect:
    case DrawCommandType::Circle:
    case DrawCommandType::Ellipse:
    case DrawCommandType::Polygon:
    case DrawCommandType::Line:
    case DrawCommandType::Polyline:
      drawShapeCommand(command);
      break;
    case DrawCommandType::Text:
    case DrawCommandType::TextRun:
      drawTextCommand(command);
      break;
    default:
      break;
  }
  ++stats_.drawCalls;
  ++stats_.drawn;
}

void SoftwareRenderer::endFrame() {
  ++stats_.frame;
  stats_.batches = stats_.drawCalls;
}

void SoftwareRenderer::loadTexture(const std::string& id, const void* pixels, int width, int height) {
  if (id.empty() || pixels == nullptr || width <= 0 || height <= 0) return;
  Texture texture;
  texture.width = width;
  texture.height = height;
  texture.pixels.assign(static_cast<const std::uint32_t*>(pixels), static_cast<const std::uint32_t*>(pixels) + static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
  textures_[id] = std::move(texture);
}

void SoftwareRenderer::unloadTexture(const std::string& id) { textures_.erase(id); }

void SoftwareRenderer::drawLine(const Vec2& from, const Vec2& to, const Color& color, Scalar width) {
  const Scalar half = maxOf(width * Scalar{0.5f}, Scalar{0.5f});
  const Vec2 delta = to - from;
  const Scalar length = delta.length();
  if (length <= epsilon) {
    drawFilledCircle(from, half, color);
    return;
  }
  const Vec2 normal = Vec2{-delta.y, delta.x} / length * half;
  const Vec2 a = from + normal;
  const Vec2 b = from - normal;
  const Vec2 c = to - normal;
  const Vec2 d = to + normal;
  fillTriangle(a, b, c, color);
  fillTriangle(a, c, d, color);
}

void SoftwareRenderer::drawRect(const Rect& area, const Color& color) {
  const int startX = static_cast<int>(std::floor(area.x));
  const int startY = static_cast<int>(std::floor(area.y));
  const int endX = static_cast<int>(std::ceil(area.right()));
  const int endY = static_cast<int>(std::ceil(area.bottom()));
  for (int y = startY; y < endY; ++y) {
    for (int x = startX; x < endX; ++x) plot(x, y, color);
  }
}

void SoftwareRenderer::drawFilledCircle(const Vec2& center, Scalar radius, const Color& color) {
  const int startX = static_cast<int>(std::floor(center.x - radius));
  const int startY = static_cast<int>(std::floor(center.y - radius));
  const int endX = static_cast<int>(std::ceil(center.x + radius));
  const int endY = static_cast<int>(std::ceil(center.y + radius));
  const Scalar radiusSquared = radius * radius;
  for (int y = startY; y < endY; ++y) {
    for (int x = startX; x < endX; ++x) {
      const Scalar dx = static_cast<Scalar>(x) + Scalar{0.5f} - center.x;
      const Scalar dy = static_cast<Scalar>(y) + Scalar{0.5f} - center.y;
      if (dx * dx + dy * dy > radiusSquared) continue;
      plot(x, y, color);
    }
  }
}

void SoftwareRenderer::fillTriangle(const Vec2& a, const Vec2& b, const Vec2& c, const Color& color) {
  const Scalar minX = minOf(a.x, minOf(b.x, c.x));
  const Scalar maxX = maxOf(a.x, maxOf(b.x, c.x));
  const Scalar minY = minOf(a.y, minOf(b.y, c.y));
  const Scalar maxY = maxOf(a.y, maxOf(b.y, c.y));
  const int startX = maxOf(static_cast<int>(std::floor(minX)), 0);
  const int startY = maxOf(static_cast<int>(std::floor(minY)), 0);
  const int endX = minOf(static_cast<int>(std::ceil(maxX)), width_);
  const int endY = minOf(static_cast<int>(std::ceil(maxY)), height_);
  for (int y = startY; y < endY; ++y) {
    for (int x = startX; x < endX; ++x) {
      const Vec2 point{static_cast<Scalar>(x) + Scalar{0.5f}, static_cast<Scalar>(y) + Scalar{0.5f}};
      if (!pointInTriangle(point, a, b, c)) continue;
      plot(x, y, color);
    }
  }
}

void SoftwareRenderer::drawTexture(const std::string& id, const Rect& source, const Rect& destination, const Color& tint) {
  const auto iterator = textures_.find(id);
  if (iterator == textures_.end()) return;
  const Texture& texture = iterator->second;
  const int startX = maxOf(static_cast<int>(std::floor(destination.x)), 0);
  const int startY = maxOf(static_cast<int>(std::floor(destination.y)), 0);
  const int endX = minOf(static_cast<int>(std::ceil(destination.right())), width_);
  const int endY = minOf(static_cast<int>(std::ceil(destination.bottom())), height_);
  const Scalar scaleX = destination.width <= epsilon ? Scalar{1} : source.width / destination.width;
  const Scalar scaleY = destination.height <= epsilon ? Scalar{1} : source.height / destination.height;
  for (int y = startY; y < endY; ++y) {
    for (int x = startX; x < endX; ++x) {
      const int sourceX = static_cast<int>(source.x + (static_cast<Scalar>(x) + Scalar{0.5f} - destination.x) * scaleX);
      const int sourceY = static_cast<int>(source.y + (static_cast<Scalar>(y) + Scalar{0.5f} - destination.y) * scaleY);
      if (sourceX < 0 || sourceY < 0 || sourceX >= texture.width || sourceY >= texture.height) continue;
      const std::uint32_t packed = texture.pixels[static_cast<std::size_t>(sourceY) * static_cast<std::size_t>(texture.width) + static_cast<std::size_t>(sourceX)];
      Color sampled = Color::unpackRgba(packed);
      if (!sampled.isVisible()) continue;
      sampled = sampled.multiplied(tint);
      blendPixel(x, y, sampled);
    }
  }
}

void SoftwareRenderer::applyCamera(const DrawCommand& command, Rect& destination) const {
  const Vec2 topLeft = view_.transformPoint(Vec2{destination.x, destination.y});
  const Vec2 bottomRight = view_.transformPoint(Vec2{destination.right(), destination.bottom()});
  destination = Rect::fromMinMax(minOf(topLeft.x, bottomRight.x), minOf(topLeft.y, bottomRight.y), maxOf(topLeft.x, bottomRight.x),
                                 maxOf(topLeft.y, bottomRight.y));
  if (std::fabs(command.transform.rotation) > epsilon) {
    const Vec2 center = destination.center();
    const Scalar half = maxOf(destination.width, destination.height) * Scalar{0.5f};
    destination = Rect::fromCenter(center.x, center.y, half * Scalar{2}, half * Scalar{2});
  }
}

void SoftwareRenderer::drawSpriteCommand(const DrawCommand& command) {
  Rect destination = command.sprite.destination;
  applyCamera(command, destination);
  const auto iterator = textures_.find(command.sprite.textureId);
  if (iterator == textures_.end()) {
    drawRect(destination, Color::rgba(0xff00ff, Scalar{0.35f}));
    return;
  }
  const Texture& texture = iterator->second;
  Rect source = command.sprite.useSource ? command.sprite.source : Rect{0, 0, static_cast<Scalar>(texture.width), static_cast<Scalar>(texture.height)};
  Color tint = command.tint.withAlpha(command.tint.a * command.alpha);
  drawTexture(command.sprite.textureId, source, destination, tint);
}

void SoftwareRenderer::drawShapeCommand(const DrawCommand& command) {
  const auto toScreen = [this, &command](const Vec2& point) {
    return view_.transformPoint(command.transform.apply(point));
  };
  Color fill = command.shape.fill.withAlpha(command.shape.fill.a * command.alpha);
  switch (command.type) {
    case DrawCommandType::Rect:
    case DrawCommandType::RoundRect: {
      const Vec2 topLeft = toScreen(Vec2{command.shape.rect.x, command.shape.rect.y});
      const Vec2 bottomRight = toScreen(Vec2{command.shape.rect.right(), command.shape.rect.bottom()});
      drawRect(Rect::fromMinMax(topLeft.x, topLeft.y, bottomRight.x, bottomRight.y), fill);
      break;
    }
    case DrawCommandType::Circle:
    case DrawCommandType::Ellipse: {
      const Vec2 center = toScreen(command.shape.rect.center());
      const Vec2 scale = view_.transformVector(Vec2{command.shape.rect.width * Scalar{0.5f}, command.shape.rect.height * Scalar{0.5f}});
      if (command.type == DrawCommandType::Circle) {
        drawFilledCircle(center, std::fabs(scale.x), fill);
      } else {
        const int startX = static_cast<int>(center.x - std::fabs(scale.x));
        const int endX = static_cast<int>(center.x + std::fabs(scale.x));
        const int startY = static_cast<int>(center.y - std::fabs(scale.y));
        const int endY = static_cast<int>(center.y + std::fabs(scale.y));
        for (int y = startY; y < endY; ++y) {
          for (int x = startX; x < endX; ++x) {
            const Scalar nx = (static_cast<Scalar>(x) - center.x) / maxOf(std::fabs(scale.x), epsilon);
            const Scalar ny = (static_cast<Scalar>(y) - center.y) / maxOf(std::fabs(scale.y), epsilon);
            if (nx * nx + ny * ny > Scalar{1}) continue;
            plot(x, y, fill);
          }
        }
      }
      break;
    }
    case DrawCommandType::Line:
    case DrawCommandType::Polyline: {
      const auto& points = command.line.points;
      if (points.size() < 2) break;
      const Color color = command.line.color.withAlpha(command.line.color.a * command.alpha);
      for (std::size_t index = 0; index + 1 < points.size(); ++index) {
        drawLine(toScreen(points[index]), toScreen(points[index + 1]), color, command.line.width);
      }
      if (command.line.closed) drawLine(toScreen(points.back()), toScreen(points.front()), color, command.line.width);
      break;
    }
    case DrawCommandType::Polygon: {
      const auto& points = command.shape.points;
      if (points.size() < 3) break;
      const Vec2 first = toScreen(points[0]);
      for (std::size_t index = 1; index + 1 < points.size(); ++index) {
        fillTriangle(first, toScreen(points[index]), toScreen(points[index + 1]), fill);
      }
      break;
    }
    default:
      break;
  }
}

void SoftwareRenderer::drawTextCommand(const DrawCommand& command) {
  const Scalar size = static_cast<Scalar>(command.text.style.fontSize);
  const Scalar glyphWidth = size * Scalar{0.6f};
  const Scalar glyphHeight = size;
  const Vec2 origin = view_.transformPoint(command.transform.apply(command.text.position));
  const Vec2 scale = view_.transformVector(Vec2{glyphWidth, glyphHeight});
  const Color color = command.text.style.color.withAlpha(command.text.style.color.a * command.alpha);
  Scalar cursorX = origin.x;
  Scalar cursorY = origin.y;
  for (const char character : command.text.text) {
    if (character == '\n') {
      cursorX = origin.x;
      cursorY += std::fabs(scale.y) * command.text.style.lineHeight;
      continue;
    }
    if (character != ' ') drawRect(Rect{cursorX, cursorY, std::fabs(scale.x), std::fabs(scale.y)}, color);
    cursorX += std::fabs(scale.x);
  }
}

std::uint32_t SoftwareRenderer::checksum() const noexcept {
  std::uint32_t hash = 0x811c9dc5u;
  for (const std::uint32_t value : frameBuffer_) {
    hash ^= value;
    hash *= 0x01000193u;
  }
  return hash;
}

void SoftwareRenderer::savePpm(const std::string& path) const {
  std::FILE* file = std::fopen(path.c_str(), "wb");
  if (file == nullptr) return;
  std::fprintf(file, "P6\n%d %d\n255\n", width_, height_);
  std::vector<unsigned char> row(static_cast<std::size_t>(width_) * 3u);
  for (int y = 0; y < height_; ++y) {
    for (int x = 0; x < width_; ++x) {
      const Color color = Color::unpackRgba(frameBuffer_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)]);
      row[static_cast<std::size_t>(x) * 3u + 0u] = static_cast<unsigned char>(clamp01(color.r) * 255.0f);
      row[static_cast<std::size_t>(x) * 3u + 1u] = static_cast<unsigned char>(clamp01(color.g) * 255.0f);
      row[static_cast<std::size_t>(x) * 3u + 2u] = static_cast<unsigned char>(clamp01(color.b) * 255.0f);
    }
    std::fwrite(row.data(), 1, row.size(), file);
  }
  std::fclose(file);
}

}
