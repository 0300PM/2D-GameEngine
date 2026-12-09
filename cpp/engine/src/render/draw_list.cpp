#include "b2d/render/renderer.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

void DrawList::clear() noexcept {
  commands_.clear();
  visibleCount_ = 0;
  orderCounter_ = 0;
}

void DrawList::reserve(std::size_t count) { commands_.reserve(count); }

DrawCommand& DrawList::begin(DrawCommandType type) {
  DrawCommand command;
  command.type = type;
  command.order = orderCounter_++;
  commands_.push_back(command);
  return commands_.back();
}

void DrawList::push(const DrawCommand& command) {
  DrawCommand copy = command;
  copy.order = orderCounter_++;
  commands_.push_back(copy);
}

void DrawList::sortByDepth() {
  std::stable_sort(commands_.begin(), commands_.end(), [](const DrawCommand& left, const DrawCommand& right) {
    if (left.layer != right.layer) return left.layer < right.layer;
    if (left.depth != right.depth) return left.depth < right.depth;
    return left.order < right.order;
  });
}

void DrawList::sortByLayer() {
  std::stable_sort(commands_.begin(), commands_.end(), [](const DrawCommand& left, const DrawCommand& right) {
    if (left.layer != right.layer) return left.layer < right.layer;
    return left.order < right.order;
  });
}

void DrawList::sprite(const std::string& textureId, const Transform& transform, const Rect& destination, const Color& tint) {
  DrawCommand& command = begin(DrawCommandType::Sprite);
  command.transform = transform;
  command.tint = tint;
  command.sprite.textureId = textureId;
  command.sprite.destination = destination;
  command.name = textureId;
}

void DrawList::spriteFrame(const std::string& textureId, const std::string& frame, const Transform& transform, const Rect& destination) {
  DrawCommand& command = begin(DrawCommandType::SpriteFrame);
  command.transform = transform;
  command.sprite.textureId = textureId;
  command.sprite.frame = frame;
  command.sprite.destination = destination;
  command.name = textureId + ":" + frame;
}

void DrawList::rect(const Rect& area, const Color& fill, const Transform& transform) {
  DrawCommand& command = begin(DrawCommandType::Rect);
  command.transform = transform;
  command.shape.rect = area;
  command.shape.fill = fill;
}

void DrawList::roundRect(const Rect& area, Scalar radius, const Color& fill) {
  DrawCommand& command = begin(DrawCommandType::RoundRect);
  command.shape.rect = area;
  command.shape.radius = radius;
  command.shape.fill = fill;
}

void DrawList::circle(const Vec2& center, Scalar radius, const Color& fill) {
  DrawCommand& command = begin(DrawCommandType::Circle);
  command.shape.rect = Rect::fromCenter(center.x, center.y, radius * Scalar{2}, radius * Scalar{2});
  command.shape.radius = radius;
  command.shape.fill = fill;
}

void DrawList::ellipse(const Vec2& center, Scalar radiusX, Scalar radiusY, const Color& fill) {
  DrawCommand& command = begin(DrawCommandType::Ellipse);
  command.shape.rect = Rect::fromCenter(center.x, center.y, radiusX * Scalar{2}, radiusY * Scalar{2});
  command.shape.radius = radiusY;
  command.shape.fill = fill;
}

void DrawList::line(const Vec2& from, const Vec2& to, const Color& color, Scalar width) {
  DrawCommand& command = begin(DrawCommandType::Line);
  command.line.points = {from, to};
  command.line.color = color;
  command.line.width = width;
}

void DrawList::polyline(const std::vector<Vec2>& points, const Color& color, Scalar width, bool closed) {
  if (points.size() < 2) return;
  DrawCommand& command = begin(DrawCommandType::Polyline);
  command.line.points = points;
  command.line.color = color;
  command.line.width = width;
  command.line.closed = closed;
}

void DrawList::polygon(const std::vector<Vec2>& points, const Color& fill, const Color& stroke) {
  if (points.size() < 3) return;
  DrawCommand& command = begin(DrawCommandType::Polygon);
  command.shape.points = points;
  command.shape.fill = fill;
  command.shape.stroke = stroke;
}

void DrawList::text(const std::string& value, const Vec2& position, const TextStyle& style, const Transform& transform) {
  DrawCommand& command = begin(DrawCommandType::Text);
  command.transform = transform;
  command.text.text = value;
  command.text.position = position;
  command.text.style = style;
}

void DrawList::nineSlice(const NineSliceData& data) {
  DrawCommand& command = begin(DrawCommandType::NineSlice);
  command.nineSlice = data;
}

void DrawList::tilemap(const TileDrawData& data) {
  DrawCommand& command = begin(DrawCommandType::TileMap);
  command.tile = data;
}

void DrawList::cull(const Aabb& view) {
  visibleCount_ = 0;
  for (auto& command : commands_) {
    if (!command.visible) continue;
    Aabb bounds;
    switch (command.type) {
      case DrawCommandType::Circle:
      case DrawCommandType::Ellipse:
      case DrawCommandType::Rect:
      case DrawCommandType::RoundRect:
        bounds = Aabb{Vec2{command.shape.rect.x, command.shape.rect.y},
                      Vec2{command.shape.rect.right(), command.shape.rect.bottom()}};
        break;
      case DrawCommandType::Sprite:
      case DrawCommandType::SpriteFrame:
      case DrawCommandType::NineSlice:
        bounds = Aabb{Vec2{command.sprite.destination.x, command.sprite.destination.y},
                      Vec2{command.sprite.destination.right(), command.sprite.destination.bottom()}};
        break;
      case DrawCommandType::Text: {
        const Scalar approximateWidth = static_cast<Scalar>(command.text.text.size()) * static_cast<Scalar>(command.text.style.fontSize) * Scalar{0.6f};
        const Scalar approximateHeight = static_cast<Scalar>(command.text.style.fontSize) * Scalar{1.2f};
        bounds = Aabb{command.text.position, command.text.position + Vec2{approximateWidth, approximateHeight}};
        break;
      }
      default: {
        command.visible = true;
        ++visibleCount_;
        continue;
      }
    }
    const Aabb transformed = Aabb{command.transform.apply(bounds.min), command.transform.apply(bounds.max)};
    command.visible = transformed.overlaps(view) || transformed.width() < Scalar{0} || transformed.height() < Scalar{0};
    if (command.visible) ++visibleCount_;
  }
}

void TextureCache::set(const std::string& id, int width, int height, std::vector<std::uint32_t> pixels) {
  if (id.empty() || width <= 0 || height <= 0) return;
  Texture texture;
  texture.id = id;
  texture.width = width;
  texture.height = height;
  texture.pixels = std::move(pixels);
  texture.dirty = true;
  texture.revision = 1;
  const auto iterator = textures_.find(id);
  if (iterator != textures_.end()) texture.revision = iterator->second.revision + 1;
  textures_[id] = std::move(texture);
}

const TextureCache::Texture* TextureCache::get(const std::string& id) const {
  const auto iterator = textures_.find(id);
  return iterator == textures_.end() ? nullptr : &iterator->second;
}

TextureCache::Texture* TextureCache::get(const std::string& id) {
  const auto iterator = textures_.find(id);
  return iterator == textures_.end() ? nullptr : &iterator->second;
}

bool TextureCache::has(const std::string& id) const { return textures_.find(id) != textures_.end(); }

bool TextureCache::remove(const std::string& id) { return textures_.erase(id) > 0u; }

std::vector<std::string> TextureCache::ids() const {
  std::vector<std::string> out;
  out.reserve(textures_.size());
  for (const auto& [id, texture] : textures_) out.push_back(id);
  return out;
}

std::size_t TextureCache::memoryUsage() const noexcept {
  std::size_t total = 0;
  for (const auto& [id, texture] : textures_) total += texture.pixels.size() * sizeof(std::uint32_t);
  return total;
}

void TextureCache::clear() { textures_.clear(); }

bool TextureCache::consumeDirty(const std::string& id) {
  auto* texture = get(id);
  if (texture == nullptr || !texture->dirty) return false;
  texture->dirty = false;
  return true;
}

std::vector<std::uint32_t> TextureCache::generateCheckerboard(int width, int height, std::uint32_t colorA, std::uint32_t colorB, int cellSize) {
  std::vector<std::uint32_t> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), colorA);
  const int cell = cellSize < 1 ? 1 : cellSize;
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      if (((x / cell) + (y / cell)) % 2 == 0) continue;
      pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)] = colorB;
    }
  }
  return pixels;
}

std::vector<std::uint32_t> TextureCache::generateCircle(int diameter, std::uint32_t color) {
  const int size = diameter < 2 ? 2 : diameter;
  std::vector<std::uint32_t> pixels(static_cast<std::size_t>(size) * static_cast<std::size_t>(size), 0u);
  const Scalar radius = static_cast<Scalar>(size) * Scalar{0.5f};
  const Scalar center = radius - Scalar{0.5f};
  for (int y = 0; y < size; ++y) {
    for (int x = 0; x < size; ++x) {
      const Scalar distanceX = static_cast<Scalar>(x) - center;
      const Scalar distanceY = static_cast<Scalar>(y) - center;
      if (distanceX * distanceX + distanceY * distanceY > radius * radius) continue;
      pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(size) + static_cast<std::size_t>(x)] = color;
    }
  }
  return pixels;
}

std::vector<std::uint32_t> TextureCache::generateRect(int width, int height, std::uint32_t color) {
  const int safeWidth = width < 1 ? 1 : width;
  const int safeHeight = height < 1 ? 1 : height;
  return std::vector<std::uint32_t>(static_cast<std::size_t>(safeWidth) * static_cast<std::size_t>(safeHeight), color);
}

}
