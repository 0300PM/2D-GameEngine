#include "b2d/render/lighting.hpp"

#include "b2d/math/geometry.hpp"
#include "b2d/math/scalar.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace b2d {

Light Light::point(const Vec2& position, Scalar radius, const Color& color, Scalar intensity) {
  Light light;
  light.type = LightType::Point;
  light.position = position;
  light.radius = maxOf(radius, Scalar{1});
  light.color = color;
  light.intensity = intensity;
  return light;
}

Light Light::directional(const Vec2& direction, const Color& color, Scalar intensity) {
  Light light;
  light.type = LightType::Directional;
  light.direction = direction.normalized();
  light.color = color;
  light.intensity = intensity;
  light.radius = Scalar{0};
  return light;
}

Light Light::ambientLight(const Color& color, Scalar intensity) {
  Light light;
  light.type = LightType::Ambient;
  light.color = color;
  light.intensity = intensity;
  return light;
}

Light Light::spot(const Vec2& position, const Vec2& direction, Scalar radius, const Color& color, Scalar intensity) {
  Light light = Light::point(position, radius, color, intensity);
  light.type = LightType::Spot;
  light.direction = direction.normalized();
  return light;
}

Scalar LightAttenuation::evaluate(LightFalloff falloff, Scalar normalizedDistance, Scalar power) noexcept {
  const Scalar d = clamp01(normalizedDistance);
  switch (falloff) {
    case LightFalloff::Linear: return Scalar{1} - d;
    case LightFalloff::InverseSquare: return Scalar{1} / (Scalar{1} + d * d * Scalar{4});
    case LightFalloff::Quadratic: return (Scalar{1} - d) * (Scalar{1} - d);
    case LightFalloff::Smooth: {
      const Scalar t = Scalar{1} - d;
      return t * t * t;
    }
    case LightFalloff::None: return Scalar{1};
  }
  (void)power;
  return Scalar{0};
}

void Lightmap::resize(int width, int height) {
  width_ = maxOf(width, 0);
  height_ = maxOf(height, 0);
  pixels_.assign(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_), Color::black());
}

void Lightmap::fill(const Color& color) {
  std::fill(pixels_.begin(), pixels_.end(), color);
}

const Color& Lightmap::at(int x, int y) const noexcept {
  static const Color empty = Color::black();
  if (x < 0 || y < 0 || x >= width_ || y >= height_) return empty;
  return pixels_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)];
}

Color Lightmap::sample(Scalar u, Scalar v) const noexcept {
  if (empty()) return Color::white();
  const Scalar x = clamp01(u) * static_cast<Scalar>(width_ - 1);
  const Scalar y = clamp01(v) * static_cast<Scalar>(height_ - 1);
  const int x0 = static_cast<int>(x);
  const int y0 = static_cast<int>(y);
  const int x1 = minOf(x0 + 1, width_ - 1);
  const int y1 = minOf(y0 + 1, height_ - 1);
  const Scalar fx = x - static_cast<Scalar>(x0);
  const Scalar fy = y - static_cast<Scalar>(y0);
  const Color top = lerp(at(x0, y0), at(x1, y0), fx);
  const Color bottom = lerp(at(x0, y1), at(x1, y1), fx);
  return lerp(top, bottom, fy);
}

Color Lightmap::sampleWorld(const Vec2& point, const Aabb& bounds) const noexcept {
  const Scalar spanX = bounds.max.x - bounds.min.x;
  const Scalar spanY = bounds.max.y - bounds.min.y;
  if (spanX <= epsilon || spanY <= epsilon) return sample(Scalar{0.5f}, Scalar{0.5f});
  return sample((point.x - bounds.min.x) / spanX, (point.y - bounds.min.y) / spanY);
}

std::uint32_t Lightmap::checksum() const noexcept {
  std::uint32_t hash = 2166136261u;
  for (const Color& color : pixels_) {
    const std::uint32_t packed = Color::packRgba(color);
    hash ^= packed;
    hash *= 16777619u;
  }
  return hash;
}

void LightSystem::configure(const LightmapConfig& config) {
  config_ = config;
  int width = config_.width;
  int height = config_.height;
  if (width <= 0 || height <= 0) {
    width = 256;
    height = 256;
  }
  if (config_.halfResolution) {
    width = maxOf(width / 2, 1);
    height = maxOf(height / 2, 1);
  }
  lightmap_.resize(width, height);
  dirty_ = true;
  ++revision_;
}

std::uint32_t LightSystem::addLight(const Light& light) {
  const std::uint32_t id = nextId_++;
  lights_.emplace_back(id, light);
  dirty_ = true;
  ++revision_;
  return id;
}

bool LightSystem::removeLight(std::uint32_t id) {
  const auto iterator = std::find_if(lights_.begin(), lights_.end(), [id](const auto& entry) { return entry.first == id; });
  if (iterator == lights_.end()) return false;
  lights_.erase(iterator);
  dirty_ = true;
  ++revision_;
  return true;
}

void LightSystem::clearLights() noexcept {
  lights_.clear();
  dirty_ = true;
  ++revision_;
}

Light* LightSystem::light(std::uint32_t id) noexcept {
  for (auto& entry : lights_) {
    if (entry.first == id) return &entry.second;
  }
  return nullptr;
}

const Light* LightSystem::light(std::uint32_t id) const noexcept {
  for (const auto& entry : lights_) {
    if (entry.first == id) return &entry.second;
  }
  return nullptr;
}

std::uint32_t LightSystem::addOccluder(const std::vector<Vec2>& vertices) {
  const std::uint32_t id = nextId_++;
  occluders_.push_back(Occluder{id, vertices});
  dirty_ = true;
  ++revision_;
  return id;
}

bool LightSystem::removeOccluder(std::uint32_t id) {
  const auto iterator = std::find_if(occluders_.begin(), occluders_.end(), [id](const Occluder& entry) { return entry.id == id; });
  if (iterator == occluders_.end()) return false;
  occluders_.erase(iterator);
  dirty_ = true;
  ++revision_;
  return true;
}

void LightSystem::clearOccluders() noexcept {
  occluders_.clear();
  dirty_ = true;
  ++revision_;
}

void LightSystem::setViewport(const Aabb& bounds) {
  if (bounds.min.x == viewport_.min.x && bounds.min.y == viewport_.min.y && bounds.max.x == viewport_.max.x &&
      bounds.max.y == viewport_.max.y) {
    return;
  }
  viewport_ = bounds;
  dirty_ = true;
  ++revision_;
}

bool LightSystem::blocked(const Vec2& from, const Vec2& to) const {
  for (const Occluder& occluder : occluders_) {
    const std::size_t count = occluder.vertices.size();
    if (count < 2) continue;
    for (std::size_t index = 0; index < count; ++index) {
      const Vec2& a = occluder.vertices[index];
      const Vec2& b = occluder.vertices[(index + 1) % count];
      if (segmentsIntersect(from, to, a, b)) return true;
    }
  }
  return false;
}

Color LightSystem::accumulate(const Vec2& worldPoint, int layer) const {
  Color result = config_.ambient;
  result.r *= config_.ambientIntensity;
  result.g *= config_.ambientIntensity;
  result.b *= config_.ambientIntensity;
  for (const auto& entry : lights_) {
    const Light& light = entry.second;
    if (!light.enabled) continue;
    if ((light.layerMask & (1 << layer)) == 0) continue;
    Scalar attenuation = Scalar{1};
    if (light.type == LightType::Directional || light.type == LightType::Ambient) {
      attenuation = Scalar{1};
    } else {
      const Vec2 delta = worldPoint - light.position;
      const Scalar distance = delta.length();
      if (distance > light.radius) continue;
      attenuation = LightAttenuation::evaluate(light.falloff, distance / maxOf(light.radius, Scalar{1}), light.falloffPower);
      if (light.type == LightType::Spot) {
        const Scalar cosine = delta.normalized().dot(light.direction);
        const Scalar angle = std::acos(clamp(cosine, Scalar{-1}, Scalar{1}));
        if (angle > light.outerAngle) continue;
        if (angle > light.innerAngle) {
          const Scalar span = maxOf(light.outerAngle - light.innerAngle, epsilon);
          attenuation *= Scalar{1} - (angle - light.innerAngle) / span;
        }
      }
      if (light.castsShadows && attenuation > Scalar{0} && blocked(light.position, worldPoint)) continue;
    }
    const Scalar strength = attenuation * light.intensity;
    result.r += light.color.r * strength;
    result.g += light.color.g * strength;
    result.b += light.color.b * strength;
  }
  result.r = clamp01(result.r);
  result.g = clamp01(result.g);
  result.b = clamp01(result.b);
  result.a = Scalar{1};
  return result;
}

const Lightmap& LightSystem::bake(bool force) {
  if (!force && !dirty_ && !lightmap_.empty()) return lightmap_;
  const auto start = std::chrono::steady_clock::now();
  if (lightmap_.empty()) {
    const int width = config_.width > 0 ? config_.width : 256;
    const int height = config_.height > 0 ? config_.height : 256;
    lightmap_.resize(config_.halfResolution ? maxOf(width / 2, 1) : width,
                     config_.halfResolution ? maxOf(height / 2, 1) : height);
  }
  const int width = lightmap_.width();
  const int height = lightmap_.height();
  Aabb bounds = viewport_;
  if (bounds.max.x <= bounds.min.x || bounds.max.y <= bounds.min.y) {
    bounds = Aabb{Vec2{0, 0}, Vec2{static_cast<Scalar>(width), static_cast<Scalar>(height)}};
  }
  const Scalar spanX = maxOf(bounds.max.x - bounds.min.x, epsilon);
  const Scalar spanY = maxOf(bounds.max.y - bounds.min.y, epsilon);
  std::size_t lit = 0;
  std::size_t active = 0;
  for (const auto& entry : lights_) {
    if (entry.second.enabled) ++active;
  }
  auto& pixels = lightmap_.pixels();
  std::fill(pixels.begin(), pixels.end(), Color::black());
  for (int y = 0; y < height; ++y) {
    const Scalar worldY = bounds.min.y + (static_cast<Scalar>(y) + Scalar{0.5f}) / static_cast<Scalar>(height) * spanY;
    for (int x = 0; x < width; ++x) {
      const Scalar worldX = bounds.min.x + (static_cast<Scalar>(x) + Scalar{0.5f}) / static_cast<Scalar>(width) * spanX;
      Color color = accumulate(Vec2{worldX, worldY}, 0);
      color.a = Scalar{1};
      pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)] = color;
      if (color.r > Scalar{0.01f} || color.g > Scalar{0.01f} || color.b > Scalar{0.01f}) ++lit;
    }
  }
  const auto end = std::chrono::steady_clock::now();
  stats_.lights = lights_.size();
  stats_.activeLights = active;
  stats_.occluders = occluders_.size();
  stats_.litPixels = lit;
  stats_.bakeMs = std::chrono::duration<double, std::milli>(end - start).count();
  dirty_ = false;
  return lightmap_;
}

void LightSystem::submit(DrawList& list, const Aabb& view) const {
  if (lightmap_.empty()) return;
  for (const auto& entry : lights_) {
    const Light& light = entry.second;
    if (!light.enabled) continue;
    if (light.type != LightType::Point && light.type != LightType::Spot) continue;
    if (!view.overlaps(Aabb{Vec2{light.position.x - light.radius, light.position.y - light.radius},
                            Vec2{light.position.x + light.radius, light.position.y + light.radius}})) {
      continue;
    }
    Color glow = light.color;
    glow.a = clamp01(Scalar{0.08f} * light.intensity);
    list.circle(light.position, light.radius, glow);
  }
}

}
