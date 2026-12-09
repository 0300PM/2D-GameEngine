#pragma once

#include "b2d/math/color.hpp"
#include "b2d/math/transform.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/render/render_types.hpp"
#include "b2d/render/renderer.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace b2d {

enum class LightType : std::uint8_t { Point = 0, Directional = 1, Ambient = 2, Spot = 3, Area = 4 };

enum class LightFalloff : std::uint8_t { Linear = 0, InverseSquare = 1, Quadratic = 2, Smooth = 3, None = 4 };

struct Light {
  LightType type = LightType::Point;
  LightFalloff falloff = LightFalloff::Smooth;
  Vec2 position{};
  Vec2 direction{0, 1};
  Scalar radius = Scalar{256};
  Scalar innerAngle = Scalar{0.35f};
  Scalar outerAngle = Scalar{0.9f};
  Color color = Color::white();
  Scalar intensity = Scalar{1};
  Scalar ambientBoost = Scalar{0};
  Scalar falloffPower = Scalar{2};
  int layerMask = 0x7fffffff;
  bool enabled = true;
  bool castsShadows = false;
  std::string name;

  [[nodiscard]] static Light point(const Vec2& position, Scalar radius, const Color& color, Scalar intensity = Scalar{1});
  [[nodiscard]] static Light directional(const Vec2& direction, const Color& color, Scalar intensity = Scalar{1});
  [[nodiscard]] static Light ambientLight(const Color& color, Scalar intensity = Scalar{1});
  [[nodiscard]] static Light spot(const Vec2& position, const Vec2& direction, Scalar radius, const Color& color,
                                  Scalar intensity = Scalar{1});
};

struct LightAttenuation {
  [[nodiscard]] static Scalar evaluate(LightFalloff falloff, Scalar normalizedDistance, Scalar power) noexcept;
};

struct LightOccluder {
  std::vector<Vec2> vertices;
  bool closed = true;
};

struct LightmapConfig {
  int width = 0;
  int height = 0;
  Color ambient{Color::rgb(0x101318)};
  Scalar ambientIntensity = Scalar{1};
  bool softShadows = false;
  int shadowSteps = 16;
  bool halfResolution = false;
};

struct LightStats {
  std::size_t lights = 0;
  std::size_t activeLights = 0;
  std::size_t occluders = 0;
  std::size_t litPixels = 0;
  double bakeMs = 0.0;
};

class Lightmap {
 public:
  Lightmap() = default;

  void resize(int width, int height);
  [[nodiscard]] int width() const noexcept { return width_; }
  [[nodiscard]] int height() const noexcept { return height_; }
  [[nodiscard]] bool empty() const noexcept { return width_ <= 0 || height_ <= 0; }
  [[nodiscard]] std::size_t pixelCount() const noexcept { return pixels_.size(); }

  [[nodiscard]] const std::vector<Color>& pixels() const noexcept { return pixels_; }
  [[nodiscard]] std::vector<Color>& pixels() noexcept { return pixels_; }
  [[nodiscard]] const Color& at(int x, int y) const noexcept;
  [[nodiscard]] Color sample(Scalar u, Scalar v) const noexcept;
  [[nodiscard]] Color sampleWorld(const Vec2& point, const Aabb& bounds) const noexcept;
  [[nodiscard]] std::uint32_t checksum() const noexcept;

  void fill(const Color& color);

 private:
  int width_ = 0;
  int height_ = 0;
  std::vector<Color> pixels_;
};

class LightSystem {
 public:
  void configure(const LightmapConfig& config);
  [[nodiscard]] const LightmapConfig& config() const noexcept { return config_; }
  [[nodiscard]] LightmapConfig& config() noexcept { return config_; }

  [[nodiscard]] std::uint32_t addLight(const Light& light);
  [[nodiscard]] bool removeLight(std::uint32_t id);
  void clearLights() noexcept;
  [[nodiscard]] Light* light(std::uint32_t id) noexcept;
  [[nodiscard]] const Light* light(std::uint32_t id) const noexcept;
  [[nodiscard]] std::size_t lightCount() const noexcept { return lights_.size(); }

  [[nodiscard]] std::uint32_t addOccluder(const std::vector<Vec2>& vertices);
  [[nodiscard]] bool removeOccluder(std::uint32_t id);
  void clearOccluders() noexcept;
  [[nodiscard]] std::size_t occluderCount() const noexcept { return occluders_.size(); }

  void setViewport(const Aabb& bounds);
  [[nodiscard]] const Aabb& viewport() const noexcept { return viewport_; }

  [[nodiscard]] const Lightmap& bake(bool force = false);

  void submit(DrawList& list, const Aabb& view) const;

  [[nodiscard]] const LightStats& stats() const noexcept { return stats_; }
  [[nodiscard]] std::uint32_t revision() const noexcept { return revision_; }

 private:
  struct Occluder {
    std::uint32_t id = 0;
    std::vector<Vec2> vertices;
  };

  [[nodiscard]] Color accumulate(const Vec2& worldPoint, int layer) const;
  [[nodiscard]] bool blocked(const Vec2& from, const Vec2& to) const;

  LightmapConfig config_{};
  Lightmap lightmap_{};
  Aabb viewport_{};
  std::vector<std::pair<std::uint32_t, Light>> lights_;
  std::vector<Occluder> occluders_;
  LightStats stats_{};
  std::uint32_t nextId_ = 1;
  std::uint32_t revision_ = 0;
  bool dirty_ = true;
};

}
